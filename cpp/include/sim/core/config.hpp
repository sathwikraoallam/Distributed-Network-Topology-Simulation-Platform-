#pragma once

#include "sim/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace sim::core {

struct SimConfig {
    SimMode mode{SimMode::Deterministic};
    std::uint64_t seed{42};
    std::uint32_t worker_threads{4};
    double tick_rate_hz{100.0};
    std::uint32_t max_queue_size{10000};
    std::string routing_algorithm{"dijkstra"};
    std::string log_level{"info"};
    bool enable_chaos{false};
    double chaos_failure_rate{0.01};
    bool enable_replay_recording{false};
    std::string replay_output_path{};
    std::uint32_t routing_timeout_ms{5000};
};

struct ChaosConfig {
    bool enabled{false};
    double node_failure_rate{0.005};
    double link_failure_rate{0.01};
    double traffic_spike_rate{0.02};
    SimTime interval_ns{1'000'000'000}; // 1s
};

struct ScenarioEvent {
    SimTime timestamp_ns{0};
    EventType type{EventType::Custom};
    std::string payload_json;
    EventPriority priority{EventPriority::Normal};
};

struct Scenario {
    std::string name;
    SimTime duration_ns{0};
    std::vector<ScenarioEvent> events;
    ChaosConfig chaos;
};

class ConfigLoader {
public:
    static SimConfig load_sim_config(const std::string& path);
    static Scenario load_scenario(const std::string& path);
    static SimConfig parse_sim_config_json(const std::string& json_str);
};

} // namespace sim::core
