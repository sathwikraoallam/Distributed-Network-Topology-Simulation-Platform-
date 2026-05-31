#pragma once

#include "sim/graph/graph.hpp"
#include "sim/resources/resource_manager.hpp"
#include "sim/routing/routing_algorithm.hpp"
#include "sim/types.hpp"

#include <cstdint>
#include <optional>
#include <queue>
#include <unordered_map>
#include <vector>

namespace sim::resources {

struct BandwidthReservation {
    EdgeId edge_id{kInvalidEdgeId};
    double reserved_mbps{0.0};
    std::uint32_t priority{0};
    SimTime expires_at{0};
};

struct QueueState {
    EdgeId edge_id{kInvalidEdgeId};
    double depth{0.0};
    double capacity{0.0};
    double pressure{0.0}; // depth / capacity
};

struct FlowRequest {
    NodeId source{kInvalidNodeId};
    NodeId destination{kInvalidNodeId};
    double bandwidth_mbps{0.0};
    std::uint32_t priority{0};
    SimTime duration_ns{0};
};

struct FlowResult {
    bool accepted{false};
    std::vector<NodeId> path;
    double allocated_bandwidth{0.0};
    std::string reason;
};

class ResourceManager {
public:
    explicit ResourceManager(double congestion_threshold = 0.8);

    FlowResult allocate_flow(const FlowRequest& request,
                             const routing::RouteResult& route,
                             const graph::NetworkGraph::Snapshot& graph);

    bool reserve_bandwidth(EdgeId edge, double mbps, std::uint32_t priority, SimTime expires_at);
    void release_reservation(EdgeId edge, double mbps);

    QueueState queue_state(EdgeId edge) const;
    std::vector<EdgeId> congested_links() const;
    bool is_congested(EdgeId edge) const;

    void update_queue_depth(EdgeId edge, double delta);
    void set_link_capacity(EdgeId edge, double capacity);

    double total_dropped_packets() const { return dropped_packets_; }
    void record_drop() { ++dropped_packets_; }
    void reset();

private:
    double congestion_threshold_;
    std::unordered_map<EdgeId, QueueState> queues_;
    std::unordered_map<EdgeId, double> reserved_bandwidth_;
    std::atomic<std::uint64_t> dropped_packets_{0};

    double available_bandwidth(EdgeId edge, const graph::NetworkGraph::Snapshot& graph) const;
};

class CongestionDetector {
public:
    explicit CongestionDetector(double threshold = 0.8);

    bool check(const QueueState& state) const;
    std::vector<EdgeId> detect(const ResourceManager& rm) const;

private:
    double threshold_;
};

} // namespace sim::resources
