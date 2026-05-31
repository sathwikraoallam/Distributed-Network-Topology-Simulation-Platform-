#include "sim/core/simulation.hpp"
#include "sim/graph/topology_loader.hpp"
#include "sim/routing/algorithms.hpp"
#include "sim/util/logging.hpp"

#include <nlohmann/json.hpp>

namespace sim::core {

ChaosEngine::ChaosEngine(ChaosConfig config, std::uint64_t seed)
    : config_(std::move(config)), rng_(seed) {}

std::vector<events::Event> ChaosEngine::generate_events(SimTime current_time) {
    std::vector<events::Event> generated;
    if (!config_.enabled)
        return generated;
    if (current_time - last_generation_ < config_.interval_ns)
        return generated;

    last_generation_ = current_time;
    std::uniform_real_distribution<double> dist(0.0, 1.0);

    if (dist(rng_) < config_.node_failure_rate) {
        events::Event ev;
        ev.type = EventType::NodeFailure;
        ev.timestamp_ns = current_time;
        ev.priority = EventPriority::High;
        events::NodeFailurePayload p;
        p.node_id = rng_() % 100;
        ev.payload = p;
        generated.push_back(std::move(ev));
    }

    if (dist(rng_) < config_.traffic_spike_rate) {
        events::Event ev;
        ev.type = EventType::TrafficSpike;
        ev.timestamp_ns = current_time;
        ev.priority = EventPriority::Normal;
        events::TrafficSpikePayload p;
        p.source = rng_() % 50;
        p.destination = rng_() % 50;
        p.bandwidth_mbps = 100.0 + dist(rng_) * 900.0;
        p.duration_ns = 1'000'000'000;
        ev.payload = p;
        generated.push_back(std::move(ev));
    }

    return generated;
}

Simulation::Simulation(SimConfig config) : config_(std::move(config)) {
    routing::register_builtin_algorithms();
    util::init_logging(config_.log_level);

    auto algo = routing::RoutingPluginRegistry::instance().create(config_.routing_algorithm);
    if (!algo) {
        util::log_warn("Unknown routing algorithm '{}', falling back to dijkstra",
                       config_.routing_algorithm);
        algo = routing::RoutingPluginRegistry::instance().create("dijkstra");
    }
    routing_ = std::make_unique<routing::RoutingTable>(std::move(algo));

    if (config_.enable_chaos) {
        ChaosConfig chaos_cfg;
        chaos_cfg.enabled = true;
        chaos_cfg.node_failure_rate = config_.chaos_failure_rate;
        chaos_ = std::make_unique<ChaosEngine>(chaos_cfg, config_.seed);
    }

    setup_engine();
}

Simulation::~Simulation() { stop(); }

void Simulation::setup_engine() {
    events::EventEngine::Config ecfg;
    ecfg.worker_threads = config_.worker_threads;
    ecfg.max_queue_size = config_.max_queue_size;
    ecfg.mode = config_.mode;
    ecfg.tick_rate_hz = config_.tick_rate_hz;

    event_engine_ = std::make_unique<events::EventEngine>(graph_, *routing_, resources_, metrics_,
                                                          ecfg);
}

void Simulation::load_topology(const std::string& path) {
    graph_ = graph::TopologyLoader::load_from_file(path);
    routing_->invalidate_cache();
    util::log_info("Loaded topology from {} ({} nodes, {} edges)", path, graph_.node_count(),
                   graph_.edge_count());
}

void Simulation::load_topology_from_graph(graph::NetworkGraph graph) {
    graph_ = std::move(graph);
    routing_->invalidate_cache();
}

void Simulation::load_scenario(const Scenario& scenario) {
    schedule_scenario_events(scenario);
    if (scenario.chaos.enabled) {
        chaos_ = std::make_unique<ChaosEngine>(scenario.chaos, config_.seed);
    }
}

void Simulation::schedule_scenario_events(const Scenario& scenario) {
    for (const auto& se : scenario.events) {
        events::Event ev;
        ev.id = next_event_id_++;
        ev.type = se.type;
        ev.timestamp_ns = se.timestamp_ns;
        ev.priority = se.priority;

        try {
            auto j = nlohmann::json::parse(se.payload_json);
            switch (se.type) {
            case EventType::NodeFailure: {
                events::NodeFailurePayload p;
                p.node_id = j.value("node_id", 0ULL);
                ev.payload = p;
                break;
            }
            case EventType::NodeRecovery: {
                events::NodeRecoveryPayload p;
                p.node_id = j.value("node_id", 0ULL);
                ev.payload = p;
                break;
            }
            case EventType::LinkFailure: {
                events::LinkFailurePayload p;
                p.edge_id = j.value("edge_id", kInvalidEdgeId);
                p.src = j.value("src", kInvalidNodeId);
                p.dst = j.value("dst", kInvalidNodeId);
                ev.payload = p;
                break;
            }
            case EventType::TrafficSpike: {
                events::TrafficSpikePayload p;
                p.source = j.value("source", 0ULL);
                p.destination = j.value("destination", 0ULL);
                p.bandwidth_mbps = j.value("bandwidth_mbps", 100.0);
                p.duration_ns = j.value("duration_ns", 1'000'000'000ULL);
                ev.payload = p;
                break;
            }
            case EventType::PacketFlow: {
                events::PacketFlowPayload p;
                p.source = j.value("source", 0ULL);
                p.destination = j.value("destination", 0ULL);
                p.packet_count = j.value("packet_count", 1ULL);
                p.priority = j.value("priority", 0U);
                ev.payload = p;
                break;
            }
            case EventType::RoutingUpdate: {
                events::RoutingUpdatePayload p;
                p.algorithm = j.value("algorithm", "dijkstra");
                ev.payload = p;
                break;
            }
            default:
                events::CustomPayload p;
                p.data = se.payload_json;
                ev.payload = p;
                break;
            }
        } catch (...) {
            events::CustomPayload p;
            p.data = se.payload_json;
            ev.payload = p;
        }

        event_engine_->submit(std::move(ev));
    }
}

void Simulation::start() {
    if (state_.load() == SimulationState::Running)
        return;
    event_engine_->start();
    state_.store(SimulationState::Running);
    util::log_info("Simulation started");
}

void Simulation::stop() {
    if (state_.load() == SimulationState::Stopped)
        return;
    event_engine_->stop();
    if (recorder_)
        recorder_->flush();
    state_.store(SimulationState::Stopped);
    util::log_info("Simulation stopped");
}

void Simulation::pause() {
    event_engine_->pause();
    state_.store(SimulationState::Paused);
}

void Simulation::resume() {
    event_engine_->resume();
    state_.store(SimulationState::Running);
}

void Simulation::reset() {
    stop();
    graph_.clear();
    resources_.reset();
    metrics_.reset();
    routing_->invalidate_cache();
    setup_engine();
    state_.store(SimulationState::Created);
}

bool Simulation::inject_event(events::Event event) {
    event.id = next_event_id_++;
    if (recorder_)
        recorder_->record(event);
    return event_engine_->submit(std::move(event));
}

routing::RouteResult Simulation::route(NodeId source, NodeId destination) {
    routing::RoutingContext ctx{graph_.snapshot(), current_time()};
    auto start = std::chrono::steady_clock::now();
    auto result = routing_->route(source, destination, ctx);
    auto end = std::chrono::steady_clock::now();
    metrics_.record_routing_time(std::chrono::duration<double>(end - start).count());
    return result;
}

void Simulation::set_routing_algorithm(const std::string& name) {
    auto algo = routing::RoutingPluginRegistry::instance().create(name);
    if (algo)
        routing_->set_algorithm(std::move(algo));
}

SimulationSnapshot Simulation::snapshot_state() const {
    SimulationSnapshot snap;
    snap.graph = graph_.snapshot();
    snap.sim_time = current_time();
    snap.processed_events = event_engine_->processed_count();
    snap.routing_algorithm = routing_->algorithm().name();
    return snap;
}

void Simulation::restore_state(const SimulationSnapshot& snap) {
    graph_.clear();
    for (const auto& [id, node] : snap.graph.nodes) {
        graph_.add_node(node);
    }
    for (const auto& [id, edge] : snap.graph.edges) {
        graph_.add_edge(edge);
    }
    routing_->invalidate_cache();
}

void Simulation::enable_replay_recording(const std::string& path) {
    recorder_ = std::make_unique<events::EventRecorder>(path);
}

void Simulation::replay_from_file(const std::string& path) {
    auto events = events::EventReplayer::load(path);
    replayer_ = std::make_unique<events::EventReplayer>();
    replayer_->load_events(std::move(events));
    for (const auto& ev : events::EventReplayer::load(path)) {
        inject_event(ev);
    }
}

SimTime Simulation::current_time() const {
    return event_engine_ ? event_engine_->clock().now() : 0;
}

Simulation::ComparisonResult Simulation::compare_algorithms(const std::string& topology_path,
                                                            const Scenario& scenario,
                                                            const std::string& algo_a,
                                                            const std::string& algo_b,
                                                            std::uint64_t seed) {
    ComparisonResult result;
    result.algorithm_a = algo_a;
    result.algorithm_b = algo_b;

    auto run_with_algo = [&](const std::string& algo) {
        SimConfig cfg;
        cfg.seed = seed;
        cfg.routing_algorithm = algo;
        cfg.worker_threads = 1;
        cfg.mode = SimMode::Deterministic;

        Simulation sim(cfg);
        sim.load_topology(topology_path);
        sim.load_scenario(scenario);
        sim.start();

        // Process synchronously by waiting briefly
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        sim.stop();

        return std::make_pair(sim.metrics().counter("sim_packets_dropped_total").value(),
                              sim.event_engine().processed_count());
    };

    auto [drops_a, processed_a] = run_with_algo(algo_a);
    auto [drops_b, processed_b] = run_with_algo(algo_b);
    result.drops_a = static_cast<std::uint64_t>(drops_a);
    result.drops_b = static_cast<std::uint64_t>(drops_b);
    result.events_processed = processed_a;
    return result;
}

} // namespace sim::core
