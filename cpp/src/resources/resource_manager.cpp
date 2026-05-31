#include "sim/resources/resource_manager.hpp"

namespace sim::resources {

ResourceManager::ResourceManager(double congestion_threshold)
    : congestion_threshold_(congestion_threshold) {}

FlowResult ResourceManager::allocate_flow(const FlowRequest& request,
                                          const routing::RouteResult& route,
                                          const graph::NetworkGraph::Snapshot& graph) {
    FlowResult result;
    if (!route.reachable || route.path.size() < 2) {
        result.reason = "no route";
        record_drop();
        return result;
    }

    // Check capacity along path
    for (std::size_t i = 0; i + 1 < route.path.size(); ++i) {
        NodeId src = route.path[i];
        NodeId dst = route.path[i + 1];

        auto adj_it = graph.adjacency.find(src);
        if (adj_it == graph.adjacency.end()) {
            result.reason = "missing adjacency";
            record_drop();
            return result;
        }

        bool found = false;
        for (const auto& entry : adj_it->second) {
            if (entry.neighbor == dst) {
                found = true;
                double avail = available_bandwidth(entry.edge_id, graph);
                if (avail < request.bandwidth_mbps) {
                    result.reason = "insufficient bandwidth on edge " +
                                    std::to_string(entry.edge_id);
                    record_drop();
                    return result;
                }
                update_queue_depth(entry.edge_id, request.bandwidth_mbps * 0.01);
                break;
            }
        }
        if (!found) {
            result.reason = "edge not found in path";
            record_drop();
            return result;
        }
    }

    result.accepted = true;
    result.path = route.path;
    result.allocated_bandwidth = request.bandwidth_mbps;
    return result;
}

bool ResourceManager::reserve_bandwidth(EdgeId edge, double mbps, std::uint32_t priority,
                                        SimTime expires_at) {
    (void)priority;
    (void)expires_at;
    reserved_bandwidth_[edge] += mbps;
    return true;
}

void ResourceManager::release_reservation(EdgeId edge, double mbps) {
    auto it = reserved_bandwidth_.find(edge);
    if (it != reserved_bandwidth_.end()) {
        it->second = std::max(0.0, it->second - mbps);
    }
}

QueueState ResourceManager::queue_state(EdgeId edge) const {
    auto it = queues_.find(edge);
    if (it == queues_.end())
        return {edge, 0.0, 0.0, 0.0};
    return it->second;
}

std::vector<EdgeId> ResourceManager::congested_links() const {
    std::vector<EdgeId> result;
    for (const auto& [edge, state] : queues_) {
        if (state.pressure >= congestion_threshold_)
            result.push_back(edge);
    }
    return result;
}

bool ResourceManager::is_congested(EdgeId edge) const {
    auto it = queues_.find(edge);
    if (it == queues_.end())
        return false;
    return it->second.pressure >= congestion_threshold_;
}

void ResourceManager::update_queue_depth(EdgeId edge, double delta) {
    auto& state = queues_[edge];
    state.edge_id = edge;
    state.depth += delta;
    if (state.capacity <= 0.0)
        state.capacity = 1000.0;
    state.pressure = state.depth / state.capacity;
}

void ResourceManager::set_link_capacity(EdgeId edge, double capacity) {
    auto& state = queues_[edge];
    state.edge_id = edge;
    state.capacity = capacity;
    if (state.capacity > 0.0)
        state.pressure = state.depth / state.capacity;
}

void ResourceManager::reset() {
    queues_.clear();
    reserved_bandwidth_.clear();
    dropped_packets_.store(0);
}

double ResourceManager::available_bandwidth(
    EdgeId edge, const graph::NetworkGraph::Snapshot& graph) const {
    auto edge_it = graph.edges.find(edge);
    if (edge_it == graph.edges.end())
        return 0.0;

    double total = edge_it->second.link.bandwidth_mbps;
    double reserved = 0.0;
    auto res_it = reserved_bandwidth_.find(edge);
    if (res_it != reserved_bandwidth_.end())
        reserved = res_it->second;

    double utilized = edge_it->second.link.utilized_bandwidth;
    return std::max(0.0, total - reserved - utilized);
}

CongestionDetector::CongestionDetector(double threshold) : threshold_(threshold) {}

bool CongestionDetector::check(const QueueState& state) const {
    return state.pressure >= threshold_;
}

std::vector<EdgeId> CongestionDetector::detect(const ResourceManager& rm) const {
    return rm.congested_links();
}

} // namespace sim::resources
