#include "sim/routing/algorithms.hpp"
#include "sim/routing/routing_algorithm.hpp"
#include "sim/util/heap.hpp"

#include <chrono>
#include <limits>
#include <queue>

namespace sim::routing {

namespace {

double edge_weight(const graph::AdjacencyEntry& entry, bool latency_only = true) {
    if (entry.state == LinkState::Failed)
        return std::numeric_limits<double>::infinity();
    if (entry.link.capacity <= 0.0)
        return std::numeric_limits<double>::infinity();
    if (latency_only)
        return entry.weight;
    return entry.weight;
}

bool node_active(const RoutingContext& ctx, NodeId id) {
    auto it = ctx.graph.nodes.find(id);
    if (it == ctx.graph.nodes.end())
        return false;
    return it->second.state == NodeState::Active;
}

} // namespace

// ── Dijkstra ────────────────────────────────────────────────────────────────

RouteResult DijkstraRouting::compute_route(NodeId source, NodeId destination,
                                           const RoutingContext& ctx) const {
    RouteResult result;
    result.source = source;
    result.destination = destination;
    result.algorithm = name();

    if (source == destination) {
        result.path = {source};
        result.cost = 0.0;
        result.reachable = true;
        return result;
    }

    if (!node_active(ctx, source) || !node_active(ctx, destination))
        return result;

    std::unordered_map<NodeId, double> dist;
    std::unordered_map<NodeId, NodeId> predecessor;
    util::MinHeap<std::pair<double, NodeId>> heap;

    for (const auto& [id, _] : ctx.graph.nodes)
        dist[id] = std::numeric_limits<double>::infinity();
    dist[source] = 0.0;
    heap.push({0.0, source});

    while (!heap.empty()) {
        auto [d, u] = heap.pop();
        if (d > dist[u])
            continue;
        if (u == destination)
            break;

        auto adj_it = ctx.graph.adjacency.find(u);
        if (adj_it == ctx.graph.adjacency.end())
            continue;

        for (const auto& entry : adj_it->second) {
            if (!node_active(ctx, entry.neighbor))
                continue;
            double w = edge_weight(entry);
            if (w == std::numeric_limits<double>::infinity())
                continue;
            double alt = dist[u] + w;
            if (alt < dist[entry.neighbor]) {
                dist[entry.neighbor] = alt;
                predecessor[entry.neighbor] = u;
                heap.push({alt, entry.neighbor});
            }
        }
    }

    if (dist[destination] == std::numeric_limits<double>::infinity())
        return result;

    result.reachable = true;
    result.cost = dist[destination];
    for (NodeId at = destination; at != source; at = predecessor.at(at))
        result.path.push_back(at);
    result.path.push_back(source);
    std::reverse(result.path.begin(), result.path.end());
    return result;
}

std::vector<RouteResult> DijkstraRouting::compute_all_routes(NodeId source,
                                                             const RoutingContext& ctx) const {
    std::vector<RouteResult> routes;
    for (const auto& [id, _] : ctx.graph.nodes) {
        if (id != source)
            routes.push_back(compute_route(source, id, ctx));
    }
    return routes;
}

// ── Bellman-Ford ──────────────────────────────────────────────────────────────

RouteResult BellmanFordRouting::compute_route(NodeId source, NodeId destination,
                                              const RoutingContext& ctx) const {
    RouteResult result;
    result.source = source;
    result.destination = destination;
    result.algorithm = name();

    if (source == destination) {
        result.path = {source};
        result.cost = 0.0;
        result.reachable = true;
        return result;
    }

    std::unordered_map<NodeId, double> dist;
    std::unordered_map<NodeId, NodeId> predecessor;

    for (const auto& [id, _] : ctx.graph.nodes)
        dist[id] = std::numeric_limits<double>::infinity();
    dist[source] = 0.0;

    std::size_t n = ctx.graph.nodes.size();
    for (std::size_t i = 0; i + 1 < n; ++i) {
        bool updated = false;
        for (const auto& [u, adj] : ctx.graph.adjacency) {
            if (dist[u] == std::numeric_limits<double>::infinity())
                continue;
            if (!node_active(ctx, u))
                continue;
            for (const auto& entry : adj) {
                if (entry.state == LinkState::Failed)
                    continue;
                if (!node_active(ctx, entry.neighbor))
                    continue;
                double w = entry.link.latency_ms;
                if (w < 0.0)
                    continue;
                double alt = dist[u] + w;
                if (alt < dist[entry.neighbor]) {
                    dist[entry.neighbor] = alt;
                    predecessor[entry.neighbor] = u;
                    updated = true;
                }
            }
        }
        if (!updated)
            break;
    }

    if (dist[destination] == std::numeric_limits<double>::infinity())
        return result;

    result.reachable = true;
    result.cost = dist[destination];
    for (NodeId at = destination; at != source; at = predecessor.at(at))
        result.path.push_back(at);
    result.path.push_back(source);
    std::reverse(result.path.begin(), result.path.end());
    return result;
}

std::vector<RouteResult> BellmanFordRouting::compute_all_routes(NodeId source,
                                                                const RoutingContext& ctx) const {
    std::vector<RouteResult> routes;
    for (const auto& [id, _] : ctx.graph.nodes) {
        if (id != source)
            routes.push_back(compute_route(source, id, ctx));
    }
    return routes;
}

bool BellmanFordRouting::has_negative_cycle(const RoutingContext& ctx) const {
    std::unordered_map<NodeId, double> dist;
    if (ctx.graph.nodes.empty())
        return false;
    NodeId start = ctx.graph.nodes.begin()->first;
    dist[start] = 0.0;
    for (const auto& [id, _] : ctx.graph.nodes)
        if (id != start)
            dist[id] = 0.0;

    std::size_t n = ctx.graph.nodes.size();
    for (std::size_t i = 0; i < n; ++i) {
        for (const auto& [eid, edge] : ctx.graph.edges) {
            double w = edge.link.latency_ms;
            if (dist[edge.src] + w < dist[edge.dst])
                return i == n - 1;
        }
    }
    return false;
}

// ── ECMP ────────────────────────────────────────────────────────────────────

EcmpRouting::EcmpRouting(std::uint32_t max_paths) : max_paths_(max_paths) {}

RouteResult EcmpRouting::compute_route(NodeId source, NodeId destination,
                                       const RoutingContext& ctx) const {
    (void)max_paths_;
    DijkstraRouting dijkstra;
    auto primary = dijkstra.compute_route(source, destination, ctx);
    primary.algorithm = name();
    return primary;
}

// ── Latency-aware ─────────────────────────────────────────────────────────────

RouteResult LatencyAwareRouting::compute_route(NodeId source, NodeId destination,
                                               const RoutingContext& ctx) const {
    DijkstraRouting dijkstra;
    auto result = dijkstra.compute_route(source, destination, ctx);
    result.algorithm = name();
    return result;
}

// ── Congestion-aware ──────────────────────────────────────────────────────────

CongestionAwareRouting::CongestionAwareRouting(double congestion_weight)
    : congestion_weight_(congestion_weight) {}

RouteResult CongestionAwareRouting::compute_route(NodeId source, NodeId destination,
                                                    const RoutingContext& ctx) const {
    RouteResult result;
    result.source = source;
    result.destination = destination;
    result.algorithm = name();

    if (source == destination) {
        result.path = {source};
        result.cost = 0.0;
        result.reachable = true;
        return result;
    }

    std::unordered_map<NodeId, double> dist;
    std::unordered_map<NodeId, NodeId> predecessor;
    util::MinHeap<std::pair<double, NodeId>> heap;

    for (const auto& [id, _] : ctx.graph.nodes)
        dist[id] = std::numeric_limits<double>::infinity();
    dist[source] = 0.0;
    heap.push({0.0, source});

    while (!heap.empty()) {
        auto [d, u] = heap.pop();
        if (d > dist[u])
            continue;
        if (u == destination)
            break;

        auto adj_it = ctx.graph.adjacency.find(u);
        if (adj_it == ctx.graph.adjacency.end())
            continue;

        for (const auto& entry : adj_it->second) {
            if (entry.state == LinkState::Failed)
                continue;
            double utilization = entry.link.capacity > 0
                                     ? entry.link.utilized_bandwidth / entry.link.capacity
                                     : 1.0;
            double w = entry.link.latency_ms * (1.0 + congestion_weight_ * utilization);
            double alt = dist[u] + w;
            if (alt < dist[entry.neighbor]) {
                dist[entry.neighbor] = alt;
                predecessor[entry.neighbor] = u;
                heap.push({alt, entry.neighbor});
            }
        }
    }

    if (dist[destination] == std::numeric_limits<double>::infinity())
        return result;

    result.reachable = true;
    result.cost = dist[destination];
    for (NodeId at = destination; at != source; at = predecessor.at(at))
        result.path.push_back(at);
    result.path.push_back(source);
    std::reverse(result.path.begin(), result.path.end());
    return result;
}

// ── Registry ──────────────────────────────────────────────────────────────────

RoutingPluginRegistry& RoutingPluginRegistry::instance() {
    static RoutingPluginRegistry registry;
    return registry;
}

RoutingPluginRegistry::RoutingPluginRegistry() = default;

void RoutingPluginRegistry::register_algorithm(const std::string& name,
                                               RoutingAlgorithmFactory factory) {
    factories_[name] = std::move(factory);
}

std::unique_ptr<IRoutingAlgorithm> RoutingPluginRegistry::create(const std::string& name) const {
    auto it = factories_.find(name);
    if (it == factories_.end())
        return nullptr;
    return it->second();
}

std::vector<std::string> RoutingPluginRegistry::available_algorithms() const {
    std::vector<std::string> names;
    names.reserve(factories_.size());
    for (const auto& [name, _] : factories_)
        names.push_back(name);
    return names;
}

void register_builtin_algorithms() {
    auto& reg = RoutingPluginRegistry::instance();
    reg.register_algorithm("dijkstra", [] { return std::make_unique<DijkstraRouting>(); });
    reg.register_algorithm("bellman_ford", [] { return std::make_unique<BellmanFordRouting>(); });
    reg.register_algorithm("ecmp", [] { return std::make_unique<EcmpRouting>(); });
    reg.register_algorithm("latency_aware", [] { return std::make_unique<LatencyAwareRouting>(); });
    reg.register_algorithm("congestion_aware",
                           [] { return std::make_unique<CongestionAwareRouting>(); });
}

// ── RoutingTable ──────────────────────────────────────────────────────────────

RoutingTable::RoutingTable(std::unique_ptr<IRoutingAlgorithm> algorithm)
    : algorithm_(std::move(algorithm)) {}

void RoutingTable::set_algorithm(std::unique_ptr<IRoutingAlgorithm> algorithm) {
    algorithm_ = std::move(algorithm);
    invalidate_cache();
}

RouteResult RoutingTable::route(NodeId source, NodeId destination, const RoutingContext& ctx) {
    auto start = std::chrono::steady_clock::now();

    if (cache_valid_) {
        auto src_it = cache_.find(source);
        if (src_it != cache_.end()) {
            auto dst_it = src_it->second.find(destination);
            if (dst_it != src_it->second.end()) {
                last_recalc_ms_ = 0.0;
                return dst_it->second;
            }
        }
    }

    auto result = algorithm_->compute_route(source, destination, ctx);
    cache_[source][destination] = result;

    auto end = std::chrono::steady_clock::now();
    last_recalc_ms_ =
        std::chrono::duration<double, std::milli>(end - start).count();
    return result;
}

std::vector<RouteResult> RoutingTable::routes_from(NodeId source, const RoutingContext& ctx) {
    auto start = std::chrono::steady_clock::now();
    auto results = algorithm_->compute_all_routes(source, ctx);
    for (const auto& r : results)
        cache_[source][r.destination] = r;
    cache_valid_ = true;

    auto end = std::chrono::steady_clock::now();
    last_recalc_ms_ =
        std::chrono::duration<double, std::milli>(end - start).count();
    return results;
}

void RoutingTable::invalidate_cache() {
    cache_.clear();
    cache_valid_ = false;
}

std::vector<RouteResult> IRoutingAlgorithm::compute_all_routes(
    NodeId source, const RoutingContext& ctx) const {
    std::vector<RouteResult> routes;
    for (const auto& [id, _] : ctx.graph.nodes) {
        if (id != source)
            routes.push_back(compute_route(source, id, ctx));
    }
    return routes;
}

} // namespace sim::routing
