#pragma once

#include <cstdint>
#include <limits>
#include <string>

namespace sim {

using NodeId = std::uint64_t;
using EdgeId = std::uint64_t;
using SimTime = std::uint64_t; // nanoseconds

constexpr NodeId kInvalidNodeId = std::numeric_limits<NodeId>::max();
constexpr EdgeId kInvalidEdgeId = std::numeric_limits<EdgeId>::max();
constexpr SimTime kInvalidSimTime = std::numeric_limits<SimTime>::max();

enum class NodeState : std::uint8_t { Active, Failed, Recovering };
enum class LinkState : std::uint8_t { Active, Failed, Congested };
enum class SimMode : std::uint8_t { Deterministic, RealTime };
enum class EventPriority : std::uint8_t { Low = 0, Normal = 1, High = 2, Critical = 3 };

enum class EventType : std::uint8_t {
    NodeFailure,
    NodeRecovery,
    LinkFailure,
    LinkRecovery,
    TrafficSpike,
    RoutingUpdate,
    BandwidthChange,
    PacketFlow,
    Custom
};

struct LinkMetrics {
    double bandwidth_mbps{0.0};
    double latency_ms{0.0};
    double packet_loss{0.0};
    double capacity{0.0};
    double queue_depth{0.0};
    double utilized_bandwidth{0.0};
};

struct NodeMetrics {
    double cpu_capacity{1.0};
    double memory_mb{0.0};
    std::uint64_t packets_processed{0};
};

inline std::string to_string(NodeState s) {
    switch (s) {
    case NodeState::Active: return "active";
    case NodeState::Failed: return "failed";
    case NodeState::Recovering: return "recovering";
    }
    return "unknown";
}

inline std::string to_string(LinkState s) {
    switch (s) {
    case LinkState::Active: return "active";
    case LinkState::Failed: return "failed";
    case LinkState::Congested: return "congested";
    }
    return "unknown";
}

inline std::string to_string(EventType t) {
    switch (t) {
    case EventType::NodeFailure: return "node_failure";
    case EventType::NodeRecovery: return "node_recovery";
    case EventType::LinkFailure: return "link_failure";
    case EventType::LinkRecovery: return "link_recovery";
    case EventType::TrafficSpike: return "traffic_spike";
    case EventType::RoutingUpdate: return "routing_update";
    case EventType::BandwidthChange: return "bandwidth_change";
    case EventType::PacketFlow: return "packet_flow";
    case EventType::Custom: return "custom";
    }
    return "unknown";
}

} // namespace sim
