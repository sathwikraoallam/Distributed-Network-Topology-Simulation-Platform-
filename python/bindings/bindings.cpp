#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "sim/core/config.hpp"
#include "sim/core/simulation.hpp"
#include "sim/graph/topology_generator.hpp"
#include "sim/graph/topology_loader.hpp"
#include "sim/routing/algorithms.hpp"

namespace py = pybind11;

PYBIND11_MODULE(sim_engine, m) {
    m.doc() = "Distributed Network Topology Simulation Platform — Python bindings";

    py::enum_<sim::SimMode>(m, "SimMode")
        .value("Deterministic", sim::SimMode::Deterministic)
        .value("RealTime", sim::SimMode::RealTime);

    py::enum_<sim::NodeState>(m, "NodeState")
        .value("Active", sim::NodeState::Active)
        .value("Failed", sim::NodeState::Failed)
        .value("Recovering", sim::NodeState::Recovering);

    py::class_<sim::core::SimConfig>(m, "SimConfig")
        .def(py::init<>())
        .def_readwrite("mode", &sim::core::SimConfig::mode)
        .def_readwrite("seed", &sim::core::SimConfig::seed)
        .def_readwrite("worker_threads", &sim::core::SimConfig::worker_threads)
        .def_readwrite("tick_rate_hz", &sim::core::SimConfig::tick_rate_hz)
        .def_readwrite("max_queue_size", &sim::core::SimConfig::max_queue_size)
        .def_readwrite("routing_algorithm", &sim::core::SimConfig::routing_algorithm)
        .def_readwrite("log_level", &sim::core::SimConfig::log_level)
        .def_readwrite("enable_chaos", &sim::core::SimConfig::enable_chaos);

    py::class_<sim::routing::RouteResult>(m, "RouteResult")
        .def_readonly("source", &sim::routing::RouteResult::source)
        .def_readonly("destination", &sim::routing::RouteResult::destination)
        .def_readonly("path", &sim::routing::RouteResult::path)
        .def_readonly("cost", &sim::routing::RouteResult::cost)
        .def_readonly("reachable", &sim::routing::RouteResult::reachable)
        .def_readonly("algorithm", &sim::routing::RouteResult::algorithm);

    py::class_<sim::graph::GeneratorParams>(m, "GeneratorParams")
        .def(py::init<>())
        .def_readwrite("type", &sim::graph::GeneratorParams::type)
        .def_readwrite("node_count", &sim::graph::GeneratorParams::node_count)
        .def_readwrite("er_probability", &sim::graph::GeneratorParams::er_probability)
        .def_readwrite("ba_edges_per_node", &sim::graph::GeneratorParams::ba_edges_per_node)
        .def_readwrite("fat_tree_k", &sim::graph::GeneratorParams::fat_tree_k)
        .def_readwrite("seed", &sim::graph::GeneratorParams::seed);

    py::enum_<sim::graph::TopologyType>(m, "TopologyType")
        .value("Ring", sim::graph::TopologyType::Ring)
        .value("Star", sim::graph::TopologyType::Star)
        .value("Mesh", sim::graph::TopologyType::Mesh)
        .value("ErdosRenyi", sim::graph::TopologyType::ErdosRenyi)
        .value("BarabasiAlbert", sim::graph::TopologyType::BarabasiAlbert)
        .value("FatTree", sim::graph::TopologyType::FatTree);

    py::class_<sim::graph::TopologyGenerator>(m, "TopologyGenerator")
        .def(py::init<std::uint64_t>(), py::arg("seed") = 42)
        .def("generate_ring", &sim::graph::TopologyGenerator::generate_ring,
             py::arg("n"), py::arg("bw") = 1000.0, py::arg("lat") = 1.0)
        .def("generate_star", &sim::graph::TopologyGenerator::generate_star,
             py::arg("n"), py::arg("bw") = 1000.0, py::arg("lat") = 1.0)
        .def("generate_mesh", &sim::graph::TopologyGenerator::generate_mesh,
             py::arg("n"), py::arg("bw") = 1000.0, py::arg("lat") = 1.0)
        .def("generate_erdos_renyi", &sim::graph::TopologyGenerator::generate_erdos_renyi,
             py::arg("n"), py::arg("p"), py::arg("bw") = 1000.0, py::arg("lat") = 1.0)
        .def("generate_barabasi_albert", &sim::graph::TopologyGenerator::generate_barabasi_albert,
             py::arg("n"), py::arg("m"), py::arg("bw") = 1000.0, py::arg("lat") = 1.0)
        .def("generate_fat_tree", &sim::graph::TopologyGenerator::generate_fat_tree,
             py::arg("k"), py::arg("bw") = 10000.0, py::arg("lat") = 0.5)
        .def("generate", &sim::graph::TopologyGenerator::generate);

    py::class_<sim::core::Simulation>(m, "Simulation")
        .def(py::init<sim::core::SimConfig>())
        .def("load_topology", &sim::core::Simulation::load_topology)
        .def("load_scenario", [](sim::core::Simulation& self, const std::string& path) {
            self.load_scenario(sim::core::ConfigLoader::load_scenario(path));
        })
        .def("start", &sim::core::Simulation::start)
        .def("stop", &sim::core::Simulation::stop)
        .def("pause", &sim::core::Simulation::pause)
        .def("resume", &sim::core::Simulation::resume)
        .def("reset", &sim::core::Simulation::reset)
        .def("route", &sim::core::Simulation::route)
        .def("set_routing_algorithm", &sim::core::Simulation::set_routing_algorithm)
        .def("node_count", [](const sim::core::Simulation& self) {
            return self.graph().node_count();
        })
        .def("edge_count", [](const sim::core::Simulation& self) {
            return self.graph().edge_count();
        })
        .def("export_metrics",
             [](const sim::core::Simulation& self) { return self.metrics().export_prometheus(); })
        .def("export_metrics_csv", [](sim::core::Simulation& self, const std::string& path) {
            self.metrics().export_csv(path);
        })
        .def("enable_replay_recording", &sim::core::Simulation::enable_replay_recording)
        .def("replay_from_file", &sim::core::Simulation::replay_from_file);

    m.def("load_topology", &sim::graph::TopologyLoader::load_from_file);
    m.def("register_algorithms", &sim::routing::register_builtin_algorithms);
    m.def("available_algorithms", []() {
        sim::routing::register_builtin_algorithms();
        return sim::routing::RoutingPluginRegistry::instance().available_algorithms();
    });
}
