#pragma once

#include "sim/graph/graph.hpp"

#include <string>

namespace sim::graph {

class TopologyLoader {
public:
    static NetworkGraph load_from_file(const std::string& path);
    static NetworkGraph load_from_json(const std::string& json_str);
    static NetworkGraph load_from_yaml(const std::string& yaml_str);

    static void save_to_json(const NetworkGraph& graph, const std::string& path);
};

} // namespace sim::graph
