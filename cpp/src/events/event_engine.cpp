#include "sim/events/event_engine.hpp"
#include "sim/util/logging.hpp"

#include <chrono>

namespace sim::events {

EventEngine::EventEngine(graph::NetworkGraph& graph, routing::RoutingTable& routing,
                         resources::ResourceManager& resources, metrics::MetricsRegistry& metrics,
                         const Config& config)
    : graph_(graph), routing_(routing), resources_(resources), metrics_(metrics), config_(config),
      queue_(config.max_queue_size, config.queue_policy),
      clock_(config.mode, config.tick_rate_hz) {}

EventEngine::~EventEngine() { stop(); }

void EventEngine::start() {
    if (state_.load() == EngineState::Running)
        return;

    state_.store(EngineState::Running);
    stop_requested_.store(false);
    workers_.clear();
    workers_.reserve(config_.worker_threads);

    for (std::uint32_t i = 0; i < config_.worker_threads; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
    util::log_info("Event engine started with {} workers", config_.worker_threads);
}

void EventEngine::stop() {
    if (state_.load() == EngineState::Stopped || state_.load() == EngineState::Idle)
        return;

    state_.store(EngineState::Stopping);
    stop_requested_.store(true);
    queue_.shutdown();

    for (auto& worker : workers_) {
        if (worker.joinable())
            worker.join();
    }
    workers_.clear();
    stop_requested_.store(false);
    state_.store(EngineState::Stopped);
    util::log_info("Event engine stopped. Processed {} events, dropped {}", processed_.load(),
                   queue_.dropped_count());
}

void EventEngine::pause() {
    if (state_.load() == EngineState::Running)
        state_.store(EngineState::Paused);
}

void EventEngine::resume() {
    if (state_.load() == EngineState::Paused)
        state_.store(EngineState::Running);
}

void EventEngine::reset() {
    stop();
    processed_.store(0);
    clock_.reset();
    queue_.clear();
    state_.store(EngineState::Idle);
}

bool EventEngine::submit(Event event) {
    if (state_.load() == EngineState::Stopped)
        return false;
    metrics_.record_queue_depth(static_cast<double>(queue_.size()));
    return queue_.push(std::move(event));
}

void EventEngine::set_event_handler(EventHandler handler) { handler_ = std::move(handler); }

void EventEngine::worker_loop() {
    while (!stop_requested_.load()) {
        if (state_.load() == EngineState::Paused) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        auto event_opt = queue_.pop_wait(std::chrono::milliseconds(100));
        if (!event_opt)
            continue;

        auto tick_start = std::chrono::steady_clock::now();
        process_event(*event_opt);
        auto tick_end = std::chrono::steady_clock::now();

        double tick_seconds =
            std::chrono::duration<double>(tick_end - tick_start).count();
        metrics_.record_tick_duration(tick_seconds);
        metrics_.counter("sim_events_processed_total").inc();
        ++processed_;
    }
}

void EventEngine::process_event(const Event& event) {
    if (handler_) {
        handler_(event, graph_, routing_, resources_, metrics_);
    } else {
        default_handler(event);
    }
}

void EventEngine::default_handler(const Event& event) {
    clock_.advance(0); // Advance sim time to event timestamp in deterministic mode
    if (config_.mode == SimMode::Deterministic)
        clock_.set_time(event.timestamp_ns);

    std::visit(
        [this, &event](const auto& payload) {
            using T = std::decay_t<decltype(payload)>;
            if constexpr (std::is_same_v<T, NodeFailurePayload>) {
                graph_.set_node_state(payload.node_id, NodeState::Failed);
                metrics_.set_node_health(payload.node_id, false);
                routing_.invalidate_cache();
            } else if constexpr (std::is_same_v<T, NodeRecoveryPayload>) {
                graph_.set_node_state(payload.node_id, NodeState::Active);
                metrics_.set_node_health(payload.node_id, true);
                routing_.invalidate_cache();
            } else if constexpr (std::is_same_v<T, LinkFailurePayload>) {
                if (payload.edge_id != kInvalidEdgeId)
                    graph_.set_link_state(payload.edge_id, LinkState::Failed);
                metrics_.set_link_health(payload.edge_id, false);
                routing_.invalidate_cache();
            } else if constexpr (std::is_same_v<T, LinkRecoveryPayload>) {
                graph_.set_link_state(payload.edge_id, LinkState::Active);
                metrics_.set_link_health(payload.edge_id, true);
                routing_.invalidate_cache();
            } else if constexpr (std::is_same_v<T, TrafficSpikePayload>) {
                routing::RoutingContext ctx{graph_.snapshot(), event.timestamp_ns};
                auto route = routing_.route(payload.source, payload.destination, ctx);
                resources::FlowRequest req{payload.source, payload.destination,
                                         payload.bandwidth_mbps, payload.priority,
                                         payload.duration_ns};
                auto result = resources_.allocate_flow(req, route, ctx.graph);
                metrics_.record_packet_flow(result.accepted);
                if (!result.accepted)
                    resources_.record_drop();
            } else if constexpr (std::is_same_v<T, RoutingUpdatePayload>) {
                auto algo = routing::RoutingPluginRegistry::instance().create(payload.algorithm);
                if (algo)
                    routing_.set_algorithm(std::move(algo));
            } else if constexpr (std::is_same_v<T, BandwidthChangePayload>) {
                auto edge = graph_.get_edge(payload.edge_id);
                if (edge) {
                    LinkMetrics m = edge->link;
                    m.bandwidth_mbps = payload.new_bandwidth_mbps;
                    m.capacity = payload.new_bandwidth_mbps;
                    graph_.update_link_metrics(payload.edge_id, m);
                }
            } else if constexpr (std::is_same_v<T, PacketFlowPayload>) {
                routing::RoutingContext ctx{graph_.snapshot(), event.timestamp_ns};
                auto route = routing_.route(payload.source, payload.destination, ctx);
                resources::FlowRequest req{
                    payload.source, payload.destination,
                    payload.size_bytes * payload.packet_count * 8.0 / 1'000'000.0,
                    payload.priority, 0};
                auto result = resources_.allocate_flow(req, route, ctx.graph);
                metrics_.record_packet_flow(result.accepted);
            }
        },
        event.payload);
}

} // namespace sim::events
