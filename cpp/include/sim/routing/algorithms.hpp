#pragma once

#include "sim/routing/routing_algorithm.hpp"

namespace sim::routing {

class DijkstraRouting : public IRoutingAlgorithm {
public:
    std::string name() const override { return "dijkstra"; }
    RouteResult compute_route(NodeId source, NodeId destination,
                              const RoutingContext& ctx) const override;
    std::vector<RouteResult> compute_all_routes(NodeId source,
                                                const RoutingContext& ctx) const override;
};

class BellmanFordRouting : public IRoutingAlgorithm {
public:
    std::string name() const override { return "bellman_ford"; }
    RouteResult compute_route(NodeId source, NodeId destination,
                              const RoutingContext& ctx) const override;
    std::vector<RouteResult> compute_all_routes(NodeId source,
                                                const RoutingContext& ctx) const override;

    bool has_negative_cycle(const RoutingContext& ctx) const;
};

class EcmpRouting : public IRoutingAlgorithm {
public:
    explicit EcmpRouting(std::uint32_t max_paths = 4);
    std::string name() const override { return "ecmp"; }
    RouteResult compute_route(NodeId source, NodeId destination,
                              const RoutingContext& ctx) const override;

private:
    std::uint32_t max_paths_;
};

class LatencyAwareRouting : public IRoutingAlgorithm {
public:
    std::string name() const override { return "latency_aware"; }
    RouteResult compute_route(NodeId source, NodeId destination,
                              const RoutingContext& ctx) const override;
};

class CongestionAwareRouting : public IRoutingAlgorithm {
public:
    explicit CongestionAwareRouting(double congestion_weight = 2.0);
    std::string name() const override { return "congestion_aware"; }
    RouteResult compute_route(NodeId source, NodeId destination,
                              const RoutingContext& ctx) const override;

private:
    double congestion_weight_;
};

void register_builtin_algorithms();

} // namespace sim::routing
