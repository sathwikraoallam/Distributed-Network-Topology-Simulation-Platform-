#include "sim/api/rest_server.hpp"
#include "sim/events/event.hpp"
#include "sim/util/logging.hpp"

#include <nlohmann/json.hpp>
#include <random>
#include <sstream>

namespace sim::api {

namespace {

events::Event parse_event_json(const nlohmann::json& body) {
    events::Event ev;
    ev.timestamp_ns = body.value("timestamp_ns", 0ULL);
    ev.priority = static_cast<EventPriority>(body.value("priority", 1));

    std::string type_str = body.value("type", "custom");
    nlohmann::json payload = body.contains("payload") ? body["payload"] : body;

    if (type_str == "node_failure") {
        ev.type = EventType::NodeFailure;
        events::NodeFailurePayload p;
        p.node_id = payload.value("node_id", 0ULL);
        ev.payload = p;
    } else if (type_str == "node_recovery") {
        ev.type = EventType::NodeRecovery;
        events::NodeRecoveryPayload p;
        p.node_id = payload.value("node_id", 0ULL);
        ev.payload = p;
    } else if (type_str == "link_failure") {
        ev.type = EventType::LinkFailure;
        events::LinkFailurePayload p;
        p.edge_id = payload.value("edge_id", kInvalidEdgeId);
        p.src = payload.value("src", kInvalidNodeId);
        p.dst = payload.value("dst", kInvalidNodeId);
        ev.payload = p;
    } else if (type_str == "traffic_spike") {
        ev.type = EventType::TrafficSpike;
        events::TrafficSpikePayload p;
        p.source = payload.value("source", 0ULL);
        p.destination = payload.value("destination", 0ULL);
        p.bandwidth_mbps = payload.value("bandwidth_mbps", 100.0);
        p.duration_ns = payload.value("duration_ns", 1'000'000'000ULL);
        p.priority = payload.value("priority", 0U);
        ev.payload = p;
    } else if (type_str == "packet_flow") {
        ev.type = EventType::PacketFlow;
        events::PacketFlowPayload p;
        p.source = payload.value("source", 0ULL);
        p.destination = payload.value("destination", 0ULL);
        p.packet_count = payload.value("packet_count", 1ULL);
        p.priority = payload.value("priority", 0U);
        p.size_bytes = payload.value("size_bytes", 1500.0);
        ev.payload = p;
    } else if (type_str == "routing_update") {
        ev.type = EventType::RoutingUpdate;
        events::RoutingUpdatePayload p;
        p.algorithm = payload.value("algorithm", "dijkstra");
        ev.payload = p;
    } else {
        ev.type = EventType::Custom;
        events::CustomPayload p;
        p.data = body.dump();
        ev.payload = p;
    }
    return ev;
}

} // namespace

RestServer::RestServer(Config config) : config_(std::move(config)) {
    setup_routes();
    setup_metrics_routes();
}

RestServer::~RestServer() { stop(); }

std::string RestServer::generate_id() {
    static std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<std::uint64_t> dist;
    std::ostringstream ss;
    ss << std::hex << dist(rng);
    return ss.str();
}

void RestServer::register_simulation(const std::string& id,
                                     std::shared_ptr<core::Simulation> sim) {
    std::lock_guard lock(sims_mutex_);
    simulations_[id] = std::move(sim);
}

void RestServer::unregister_simulation(const std::string& id) {
    std::lock_guard lock(sims_mutex_);
    simulations_.erase(id);
}

void RestServer::setup_routes() {
    http_server_.Get("/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"ok"})", "application/json");
    });

    http_server_.Post("/api/v1/simulations", [this](const httplib::Request& req,
                                                    httplib::Response& res) {
        try {
            auto body = nlohmann::json::parse(req.body);
            core::SimConfig cfg;
            if (body.contains("config"))
                cfg = core::ConfigLoader::parse_sim_config_json(body["config"].dump());

            auto sim = std::make_shared<core::Simulation>(cfg);
            if (body.contains("topology_path"))
                sim->load_topology(body["topology_path"].get<std::string>());
            if (body.contains("scenario_path"))
                sim->load_scenario(core::ConfigLoader::load_scenario(
                    body["scenario_path"].get<std::string>()));

            sim->start();
            std::string id = generate_id();
            register_simulation(id, sim);

            nlohmann::json response = {{"simulation_id", id}, {"success", true}};
            res.set_content(response.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 400;
            nlohmann::json response = {{"success", false}, {"error", e.what()}};
            res.set_content(response.dump(), "application/json");
        }
    });

    http_server_.Delete(R"(/api/v1/simulations/(\w+))",
                        [this](const httplib::Request& req, httplib::Response& res) {
                            std::string id = req.matches[1];
                            std::lock_guard lock(sims_mutex_);
                            auto it = simulations_.find(id);
                            if (it == simulations_.end()) {
                                res.status = 404;
                                return;
                            }
                            it->second->stop();
                            simulations_.erase(it);
                            res.set_content(R"({"success":true})", "application/json");
                        });

    http_server_.Post(R"(/api/v1/simulations/(\w+)/pause)",
                      [this](const httplib::Request& req, httplib::Response& res) {
                          std::lock_guard lock(sims_mutex_);
                          auto it = simulations_.find(req.matches[1]);
                          if (it == simulations_.end()) {
                              res.status = 404;
                              return;
                          }
                          it->second->pause();
                          res.set_content(R"({"success":true})", "application/json");
                      });

    http_server_.Post(R"(/api/v1/simulations/(\w+)/resume)",
                      [this](const httplib::Request& req, httplib::Response& res) {
                          std::lock_guard lock(sims_mutex_);
                          auto it = simulations_.find(req.matches[1]);
                          if (it == simulations_.end()) {
                              res.status = 404;
                              return;
                          }
                          it->second->resume();
                          res.set_content(R"({"success":true})", "application/json");
                      });

    http_server_.Get(R"(/api/v1/simulations/(\w+)/topology)",
                     [this](const httplib::Request& req, httplib::Response& res) {
                         std::lock_guard lock(sims_mutex_);
                         auto it = simulations_.find(req.matches[1]);
                         if (it == simulations_.end()) {
                             res.status = 404;
                             return;
                         }
                         const auto& graph = it->second->graph();
                         nlohmann::json j;
                         j["nodes"] = nlohmann::json::array();
                         for (const auto& node : graph.nodes()) {
                             j["nodes"].push_back(
                                 {{"id", node.id},
                                  {"name", node.name},
                                  {"state", to_string(node.state)},
                                  {"active", node.state == NodeState::Active}});
                         }
                         j["edges"] = nlohmann::json::array();
                         for (const auto& edge : graph.edges()) {
                             j["edges"].push_back(
                                 {{"id", edge.id},
                                  {"src", edge.src},
                                  {"dst", edge.dst},
                                  {"bandwidth_mbps", edge.link.bandwidth_mbps},
                                  {"latency_ms", edge.link.latency_ms},
                                  {"state", to_string(edge.state)},
                                  {"queue_depth", edge.link.queue_depth}});
                         }
                         res.set_content(j.dump(), "application/json");
                     });

    http_server_.Get(R"(/api/v1/simulations/(\w+)/metrics)",
                     [this](const httplib::Request& req, httplib::Response& res) {
                         std::lock_guard lock(sims_mutex_);
                         auto it = simulations_.find(req.matches[1]);
                         if (it == simulations_.end()) {
                             res.status = 404;
                             return;
                         }
                         res.set_content(it->second->metrics().export_prometheus(),
                                         "text/plain; version=0.0.4");
                     });

    http_server_.Post(R"(/api/v1/simulations/(\w+)/events)",
                      [this](const httplib::Request& req, httplib::Response& res) {
                          std::lock_guard lock(sims_mutex_);
                          auto it = simulations_.find(req.matches[1]);
                          if (it == simulations_.end()) {
                              res.status = 404;
                              return;
                          }
                          try {
                              auto body = nlohmann::json::parse(req.body);
                              auto ev = parse_event_json(body);
                              bool accepted = it->second->inject_event(std::move(ev));
                              nlohmann::json response = {{"accepted", accepted}};
                              res.set_content(response.dump(), "application/json");
                          } catch (const std::exception& e) {
                              res.status = 400;
                              res.set_content(nlohmann::json{{"error", e.what()}}.dump(),
                                              "application/json");
                          }
                      });
}

void RestServer::setup_metrics_routes() {
    metrics_server_.Get("/metrics", [this](const httplib::Request&, httplib::Response& res) {
        std::ostringstream combined;
        std::lock_guard lock(sims_mutex_);
        for (const auto& [id, sim] : simulations_) {
            combined << "# simulation_id=" << id << "\n";
            combined << sim->metrics().export_prometheus();
        }
        res.set_content(combined.str(), "text/plain; version=0.0.4");
    });
}

void RestServer::start() {
    http_thread_ = std::thread([this] {
        util::log_info("REST server listening on {}:{}", config_.host, config_.port);
        http_server_.listen(config_.host.c_str(), config_.port);
    });
    metrics_thread_ = std::thread([this] {
        util::log_info("Metrics server listening on {}:{}", config_.host, config_.metrics_port);
        metrics_server_.listen(config_.host.c_str(), config_.metrics_port);
    });
}

void RestServer::stop() {
    http_server_.stop();
    metrics_server_.stop();
    if (http_thread_.joinable())
        http_thread_.join();
    if (metrics_thread_.joinable())
        metrics_thread_.join();
}

} // namespace sim::api
