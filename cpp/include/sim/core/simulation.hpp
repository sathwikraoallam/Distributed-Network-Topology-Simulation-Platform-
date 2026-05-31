#pragma once

#include "sim/core/clock.hpp"
#include "sim/core/config.hpp"
#include "sim/events/event_engine.hpp"
#include "sim/events/replay.hpp"
#include "sim/graph/graph.hpp"
#include "sim/metrics/metrics_registry.hpp"
#include "sim/resources/resource_manager.hpp"
#include "sim/routing/routing_algorithm.hpp"

#include <atomic>
#include <memory>
#include <random>
#include <string>
#include <thread>

namespace sim::core {

enum class SimulationState { Created, Running, Paused, Stopped };

class ChaosEngine {
public:
    explicit ChaosEngine(ChaosConfig config, std::uint64_t seed = 42);

    std::vector<events::Event> generate_events(SimTime current_time);

private:
    ChaosConfig config_;
    std::mt19937_64 rng_;
    SimTime last_generation_{0};
};

struct SimulationSnapshot {
    graph::NetworkGraph::Snapshot graph;
    SimTime sim_time{0};
    std::uint64_t processed_events{0};
    std::string routing_algorithm;
    std::vector<events::Event> pending_events;
};

class Simulation {
public:
    explicit Simulation(SimConfig config);
    ~Simulation();

    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    // Lifecycle
    void load_topology(const std::string& path);
    void load_topology_from_graph(graph::NetworkGraph graph);
    void load_scenario(const Scenario& scenario);
    void start();
    void stop();
    void pause();
    void resume();
    void reset();

    // Event injection
    bool inject_event(events::Event event);

    // Routing
    routing::RouteResult route(NodeId source, NodeId destination);
    void set_routing_algorithm(const std::string& name);

    // Snapshot / restore
    SimulationSnapshot snapshot_state() const;
    void restore_state(const SimulationSnapshot& snap);

    // Replay
    void enable_replay_recording(const std::string& path);
    void replay_from_file(const std::string& path);

    // Accessors
    SimulationState state() const { return state_.load(); }
    const graph::NetworkGraph& graph() const { return graph_; }
    graph::NetworkGraph& graph() { return graph_; }
    metrics::MetricsRegistry& metrics() { return metrics_; }
    const metrics::MetricsRegistry& metrics() const { return metrics_; }
    events::EventEngine& event_engine() { return *event_engine_; }
    SimTime current_time() const;
    SimConfig config() const { return config_; }

    // Comparison mode helper
    struct ComparisonResult {
        std::string algorithm_a;
        std::string algorithm_b;
        double avg_latency_a{0.0};
        double avg_latency_b{0.0};
        std::uint64_t drops_a{0};
        std::uint64_t drops_b{0};
        std::uint64_t events_processed{0};
    };

    static ComparisonResult compare_algorithms(const std::string& topology_path,
                                               const Scenario& scenario,
                                               const std::string& algo_a,
                                               const std::string& algo_b,
                                               std::uint64_t seed = 42);

private:
    SimConfig config_;
    graph::NetworkGraph graph_;
    metrics::MetricsRegistry metrics_;
    resources::ResourceManager resources_;
    std::unique_ptr<routing::RoutingTable> routing_;
    std::unique_ptr<events::EventEngine> event_engine_;
    std::unique_ptr<events::EventRecorder> recorder_;
    std::unique_ptr<ChaosEngine> chaos_;
    std::unique_ptr<events::EventReplayer> replayer_;

    std::atomic<SimulationState> state_{SimulationState::Created};
    std::uint64_t next_event_id_{1};

    void setup_engine();
    void schedule_scenario_events(const Scenario& scenario);
};

} // namespace sim::core
