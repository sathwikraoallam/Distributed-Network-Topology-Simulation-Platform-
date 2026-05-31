#pragma once

#include "sim/core/simulation.hpp"

#include <httplib.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace sim::api {

class RestServer {
public:
    struct Config {
        std::string host{"0.0.0.0"};
        int port{8080};
        int metrics_port{9090};
    };

    explicit RestServer(Config config);
    ~RestServer();

    void register_simulation(const std::string& id, std::shared_ptr<core::Simulation> sim);
    void unregister_simulation(const std::string& id);
    void start();
    void stop();

private:
    Config config_;
    httplib::Server http_server_;
    httplib::Server metrics_server_;
    std::thread http_thread_;
    std::thread metrics_thread_;
    std::mutex sims_mutex_;
    std::unordered_map<std::string, std::shared_ptr<core::Simulation>> simulations_;

    void setup_routes();
    void setup_metrics_routes();
    static std::string generate_id();
};

} // namespace sim::api
