#include "sim/graph/topology_loader.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <yaml-cpp/yaml.h>

namespace sim::graph {

namespace {

NetworkGraph parse_topology_json(const nlohmann::json& j) {
    NetworkGraph graph;

    if (j.contains("nodes")) {
        for (const auto& nj : j["nodes"]) {
            Node node;
            node.id = nj["id"].get<NodeId>();
            node.name = nj.value("name", "node-" + std::to_string(node.id));
            if (nj.contains("state")) {
                auto s = nj["state"].get<std::string>();
                node.state = s == "failed" ? NodeState::Failed : NodeState::Active;
            }
            if (nj.contains("cpu_capacity"))
                node.metrics.cpu_capacity = nj["cpu_capacity"].get<double>();
            if (!graph.add_node(std::move(node)))
                throw std::runtime_error("Duplicate node ID: " + std::to_string(nj["id"].get<NodeId>()));
        }
    }

    if (j.contains("edges")) {
        for (const auto& ej : j["edges"]) {
            Edge edge;
            edge.id = ej.value("id", kInvalidEdgeId);
            edge.src = ej["src"].get<NodeId>();
            edge.dst = ej["dst"].get<NodeId>();
            if (ej.contains("bandwidth_mbps"))
                edge.link.bandwidth_mbps = ej["bandwidth_mbps"].get<double>();
            if (ej.contains("latency_ms"))
                edge.link.latency_ms = ej["latency_ms"].get<double>();
            if (ej.contains("packet_loss"))
                edge.link.packet_loss = ej["packet_loss"].get<double>();
            if (ej.contains("capacity"))
                edge.link.capacity = ej["capacity"].get<double>();
            else
                edge.link.capacity = edge.link.bandwidth_mbps;
            bool bidirectional = ej.value("bidirectional", false);
            if (!graph.add_edge(edge, bidirectional))
                throw std::runtime_error("Failed to add edge " + std::to_string(edge.src) + "->" +
                                         std::to_string(edge.dst));
        }
    }

    return graph;
}

} // namespace

NetworkGraph TopologyLoader::load_from_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open())
        throw std::runtime_error("Cannot open topology file: " + path);

    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());

    if (path.ends_with(".yaml") || path.ends_with(".yml"))
        return load_from_yaml(content);
    return load_from_json(content);
}

NetworkGraph TopologyLoader::load_from_json(const std::string& json_str) {
    try {
        auto j = nlohmann::json::parse(json_str);
        return parse_topology_json(j);
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string("Malformed topology JSON: ") + e.what());
    }
}

NetworkGraph TopologyLoader::load_from_yaml(const std::string& yaml_str) {
    try {
        YAML::Node node = YAML::Load(yaml_str);
        nlohmann::json j = nlohmann::json::parse(YAML::Dump(node));
        return parse_topology_json(j);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Malformed topology YAML: ") + e.what());
    }
}

void TopologyLoader::save_to_json(const NetworkGraph& graph, const std::string& path) {
    nlohmann::json j;
    j["nodes"] = nlohmann::json::array();
    for (const auto& node : graph.nodes()) {
        j["nodes"].push_back({{"id", node.id},
                              {"name", node.name},
                              {"state", to_string(node.state)},
                              {"cpu_capacity", node.metrics.cpu_capacity}});
    }
    j["edges"] = nlohmann::json::array();
    for (const auto& edge : graph.edges()) {
        j["edges"].push_back({{"id", edge.id},
                              {"src", edge.src},
                              {"dst", edge.dst},
                              {"bandwidth_mbps", edge.link.bandwidth_mbps},
                              {"latency_ms", edge.link.latency_ms},
                              {"packet_loss", edge.link.packet_loss},
                              {"capacity", edge.link.capacity}});
    }
    std::ofstream file(path);
    file << j.dump(2);
}

} // namespace sim::graph
