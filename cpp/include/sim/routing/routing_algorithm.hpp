#pragma once

#include "sim/graph/graph.hpp"
#include "sim/types.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace sim::routing {

struct RouteResult {
    NodeId source{kInvalidNodeId};
    NodeId destination{kInvalidNodeId};
    std::vector<NodeId> path;
    double cost{std::numeric_limits<double>::infinity()};
    bool reachable{false};
    std::string algorithm;
};

struct RoutingContext {
    graph::NetworkGraph::Snapshot graph;
    SimTime timestamp{0};
};

class IRoutingAlgorithm {
public:
    virtual ~IRoutingAlgorithm() = default;

    virtual std::string name() const = 0;
    virtual RouteResult compute_route(NodeId source, NodeId destination,
                                      const RoutingContext& ctx) const = 0;
    virtual std::vector<RouteResult> compute_all_routes(NodeId source,
                                                        const RoutingContext& ctx) const;
    virtual void on_topology_change() {}
};

using RoutingAlgorithmFactory = std::function<std::unique_ptr<IRoutingAlgorithm>()>;

class RoutingPluginRegistry {
public:
    static RoutingPluginRegistry& instance();

    void register_algorithm(const std::string& name, RoutingAlgorithmFactory factory);
    std::unique_ptr<IRoutingAlgorithm> create(const std::string& name) const;
    std::vector<std::string> available_algorithms() const;

private:
    RoutingPluginRegistry();
    std::unordered_map<std::string, RoutingAlgorithmFactory> factories_;
};

class RoutingTable {
public:
    explicit RoutingTable(std::unique_ptr<IRoutingAlgorithm> algorithm);

    void set_algorithm(std::unique_ptr<IRoutingAlgorithm> algorithm);
    const IRoutingAlgorithm& algorithm() const { return *algorithm_; }

    RouteResult route(NodeId source, NodeId destination, const RoutingContext& ctx);
    std::vector<RouteResult> routes_from(NodeId source, const RoutingContext& ctx);

    void invalidate_cache();
    double last_recalc_ms() const { return last_recalc_ms_; }

private:
    std::unique_ptr<IRoutingAlgorithm> algorithm_;
    mutable double last_recalc_ms_{0.0};
    // Cache: source -> (destination -> route)
    mutable std::unordered_map<NodeId, std::unordered_map<NodeId, RouteResult>> cache_;
    mutable bool cache_valid_{false};
};

} // namespace sim::routing
