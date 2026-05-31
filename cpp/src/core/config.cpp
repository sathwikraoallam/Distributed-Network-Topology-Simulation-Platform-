#include "sim/core/config.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <yaml-cpp/yaml.h>

namespace sim::core {

namespace {

SimConfig parse_sim_config_yaml_node(const YAML::Node& node) {
    SimConfig cfg;
    if (node["mode"])
        cfg.mode = node["mode"].as<std::string>() == "realtime" ? SimMode::RealTime
                                                                : SimMode::Deterministic;
    if (node["seed"])
        cfg.seed = node["seed"].as<std::uint64_t>();
    if (node["worker_threads"])
        cfg.worker_threads = node["worker_threads"].as<std::uint32_t>();
    if (node["tick_rate_hz"])
        cfg.tick_rate_hz = node["tick_rate_hz"].as<double>();
    if (node["max_queue_size"])
        cfg.max_queue_size = node["max_queue_size"].as<std::uint32_t>();
    if (node["routing_algorithm"])
        cfg.routing_algorithm = node["routing_algorithm"].as<std::string>();
    if (node["log_level"])
        cfg.log_level = node["log_level"].as<std::string>();
    if (node["enable_chaos"])
        cfg.enable_chaos = node["enable_chaos"].as<bool>();
    if (node["chaos_failure_rate"])
        cfg.chaos_failure_rate = node["chaos_failure_rate"].as<double>();
    if (node["enable_replay_recording"])
        cfg.enable_replay_recording = node["enable_replay_recording"].as<bool>();
    if (node["replay_output_path"])
        cfg.replay_output_path = node["replay_output_path"].as<std::string>();
    if (node["routing_timeout_ms"])
        cfg.routing_timeout_ms = node["routing_timeout_ms"].as<std::uint32_t>();
    return cfg;
}

nlohmann::json yaml_node_to_json(const YAML::Node& node) {
    if (!node || node.IsNull())
        return nullptr;
    if (node.IsScalar()) {
        try {
            return node.as<std::int64_t>();
        } catch (...) {
        }
        try {
            return node.as<double>();
        } catch (...) {
        }
        try {
            return node.as<bool>();
        } catch (...) {
        }
        return node.as<std::string>();
    }
    if (node.IsSequence()) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& item : node)
            arr.push_back(yaml_node_to_json(item));
        return arr;
    }
    nlohmann::json obj = nlohmann::json::object();
    for (const auto& entry : node)
        obj[entry.first.as<std::string>()] = yaml_node_to_json(entry.second);
    return obj;
}

EventType parse_event_type(const std::string& s) {
    if (s == "node_failure")
        return EventType::NodeFailure;
    if (s == "node_recovery")
        return EventType::NodeRecovery;
    if (s == "link_failure")
        return EventType::LinkFailure;
    if (s == "link_recovery")
        return EventType::LinkRecovery;
    if (s == "traffic_spike")
        return EventType::TrafficSpike;
    if (s == "routing_update")
        return EventType::RoutingUpdate;
    if (s == "bandwidth_change")
        return EventType::BandwidthChange;
    if (s == "packet_flow")
        return EventType::PacketFlow;
    return EventType::Custom;
}

} // namespace

SimConfig ConfigLoader::load_sim_config(const std::string& path) {
    YAML::Node root = YAML::LoadFile(path);
    if (!root["simulation"])
        throw std::runtime_error("Config missing 'simulation' section: " + path);
    return parse_sim_config_yaml_node(root["simulation"]);
}

Scenario ConfigLoader::load_scenario(const std::string& path) {
    YAML::Node root = YAML::LoadFile(path);
    Scenario scenario;
    scenario.name = root["name"] ? root["name"].as<std::string>() : "unnamed";
    scenario.duration_ns =
        root["duration_ms"] ? root["duration_ms"].as<std::uint64_t>() * 1'000'000ULL : 0;

    if (root["chaos"]) {
        const YAML::Node& c = root["chaos"];
        scenario.chaos.enabled = c["enabled"] ? c["enabled"].as<bool>() : false;
        scenario.chaos.node_failure_rate =
            c["node_failure_rate"] ? c["node_failure_rate"].as<double>() : 0.005;
        scenario.chaos.link_failure_rate =
            c["link_failure_rate"] ? c["link_failure_rate"].as<double>() : 0.01;
        scenario.chaos.traffic_spike_rate =
            c["traffic_spike_rate"] ? c["traffic_spike_rate"].as<double>() : 0.02;
    }

    if (root["events"]) {
        for (const auto& ev : root["events"]) {
            ScenarioEvent se;
            se.timestamp_ns = ev["time_ms"].as<std::uint64_t>() * 1'000'000ULL;
            se.type = parse_event_type(ev["type"].as<std::string>());
            if (ev["priority"])
                se.priority = static_cast<EventPriority>(ev["priority"].as<int>());
            if (ev["payload"])
                se.payload_json = yaml_node_to_json(ev["payload"]).dump();
            scenario.events.push_back(std::move(se));
        }
    }
    return scenario;
}

SimConfig ConfigLoader::parse_sim_config_json(const std::string& json_str) {
    auto j = nlohmann::json::parse(json_str);
    SimConfig cfg;
    if (j.contains("mode"))
        cfg.mode = j["mode"].get<std::string>() == "realtime" ? SimMode::RealTime
                                                              : SimMode::Deterministic;
    if (j.contains("seed"))
        cfg.seed = j["seed"].get<std::uint64_t>();
    if (j.contains("worker_threads"))
        cfg.worker_threads = j["worker_threads"].get<std::uint32_t>();
    if (j.contains("tick_rate_hz"))
        cfg.tick_rate_hz = j["tick_rate_hz"].get<double>();
    if (j.contains("max_queue_size"))
        cfg.max_queue_size = j["max_queue_size"].get<std::uint32_t>();
    if (j.contains("routing_algorithm"))
        cfg.routing_algorithm = j["routing_algorithm"].get<std::string>();
    return cfg;
}

} // namespace sim::core
