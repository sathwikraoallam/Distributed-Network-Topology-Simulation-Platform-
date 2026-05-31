#pragma once

#include "sim/types.hpp"

#include <cstdint>
#include <string>
#include <variant>

namespace sim::events {

struct NodeFailurePayload {
    NodeId node_id{kInvalidNodeId};
};

struct NodeRecoveryPayload {
    NodeId node_id{kInvalidNodeId};
};

struct LinkFailurePayload {
    EdgeId edge_id{kInvalidEdgeId};
    NodeId src{kInvalidNodeId};
    NodeId dst{kInvalidNodeId};
};

struct LinkRecoveryPayload {
    EdgeId edge_id{kInvalidEdgeId};
};

struct TrafficSpikePayload {
    NodeId source{kInvalidNodeId};
    NodeId destination{kInvalidNodeId};
    double bandwidth_mbps{0.0};
    SimTime duration_ns{0};
    std::uint32_t priority{0};
};

struct RoutingUpdatePayload {
    std::string algorithm;
};

struct BandwidthChangePayload {
    EdgeId edge_id{kInvalidEdgeId};
    double new_bandwidth_mbps{0.0};
};

struct PacketFlowPayload {
    NodeId source{kInvalidNodeId};
    NodeId destination{kInvalidNodeId};
    std::uint64_t packet_count{1};
    std::uint32_t priority{0};
    double size_bytes{1500.0};
};

struct CustomPayload {
    std::string data;
};

using EventPayload = std::variant<NodeFailurePayload, NodeRecoveryPayload, LinkFailurePayload,
                                  LinkRecoveryPayload, TrafficSpikePayload, RoutingUpdatePayload,
                                  BandwidthChangePayload, PacketFlowPayload, CustomPayload>;

struct Event {
    std::uint64_t id{0};
    EventType type{EventType::Custom};
    SimTime timestamp_ns{0};
    EventPriority priority{EventPriority::Normal};
    EventPayload payload;

    bool operator<(const Event& other) const {
        if (timestamp_ns != other.timestamp_ns)
            return timestamp_ns > other.timestamp_ns; // min-heap: earlier first
        return static_cast<int>(priority) < static_cast<int>(other.priority);
    }
};

} // namespace sim::events
