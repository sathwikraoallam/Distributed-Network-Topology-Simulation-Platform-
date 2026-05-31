#pragma once

#include "sim/core/clock.hpp"
#include "sim/events/event.hpp"
#include "sim/events/event_queue.hpp"
#include "sim/graph/graph.hpp"
#include "sim/metrics/metrics_registry.hpp"
#include "sim/resources/resource_manager.hpp"
#include "sim/routing/routing_algorithm.hpp"

#include <atomic>
#include <functional>
#include <thread>
#include <vector>

namespace sim::events {

using EventHandler = std::function<void(const Event&, graph::NetworkGraph&, routing::RoutingTable&,
                                        resources::ResourceManager&, metrics::MetricsRegistry&)>;

enum class EngineState { Idle, Running, Paused, Stopping, Stopped };

class EventEngine {
public:
    struct Config {
        std::uint32_t worker_threads{4};
        std::size_t max_queue_size{10000};
        QueuePolicy queue_policy{QueuePolicy::Block};
        SimMode mode{SimMode::Deterministic};
        double tick_rate_hz{100.0};
    };

    EventEngine(graph::NetworkGraph& graph, routing::RoutingTable& routing,
                resources::ResourceManager& resources, metrics::MetricsRegistry& metrics,
                const Config& config);

    ~EventEngine();

    EventEngine(const EventEngine&) = delete;
    EventEngine& operator=(const EventEngine&) = delete;

    void start();
    void stop();
    void pause();
    void resume();
    void reset();

    bool submit(Event event);
    EngineState state() const { return state_.load(); }
    std::size_t processed_count() const { return processed_.load(); }
    std::size_t dropped_count() const { return queue_.dropped_count(); }

    void set_event_handler(EventHandler handler);
    core::SimulationClock& clock() { return clock_; }

private:
    graph::NetworkGraph& graph_;
    routing::RoutingTable& routing_;
    resources::ResourceManager& resources_;
    metrics::MetricsRegistry& metrics_;
    Config config_;
    EventQueue queue_;
    core::SimulationClock clock_;
    EventHandler handler_;

    std::atomic<EngineState> state_{EngineState::Idle};
    std::atomic<std::size_t> processed_{0};
    std::atomic<bool> stop_requested_{false};
    std::vector<std::thread> workers_;

    void worker_loop();
    void process_event(const Event& event);
    void default_handler(const Event& event);
};

} // namespace sim::events
