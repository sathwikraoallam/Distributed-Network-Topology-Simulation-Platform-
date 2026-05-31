#include "sim/api/rest_server.hpp"
#include "sim/core/config.hpp"
#include "sim/util/logging.hpp"

#include <atomic>
#include <csignal>
#include <thread>

static std::atomic<bool> g_running{true};

static void signal_handler(int) { g_running.store(false); }

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    sim::util::init_logging("info");

    std::string config_path = "configs/default.yaml";
    if (argc > 1)
        config_path = argv[1];

    sim::api::RestServer::Config server_cfg;
    try {
        auto sim_cfg = sim::core::ConfigLoader::load_sim_config(config_path);
        sim::util::init_logging(sim_cfg.log_level);
    } catch (const std::exception& e) {
        sim::util::log_warn("Could not load config {}: {}", config_path, e.what());
    }

    sim::api::RestServer server(server_cfg);
    server.start();

    sim::util::log_info("Distributed Network Simulation Platform running");
    sim::util::log_info("  REST API:    http://{}:{}", server_cfg.host, server_cfg.port);
    sim::util::log_info("  Metrics:     http://{}:{}/metrics", server_cfg.host,
                        server_cfg.metrics_port);

    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    sim::util::log_info("Shutting down...");
    server.stop();
    return 0;
}
