#include "sim/graph/topology_generator.hpp"

#include <cmath>
#include <random>
#include <stdexcept>
#include <unordered_set>

namespace sim::graph {

namespace {

Node make_node(NodeId id, std::string name) {
    Node node;
    node.id = id;
    node.name = std::move(name);
    node.state = NodeState::Active;
    return node;
}

} // namespace

TopologyGenerator::TopologyGenerator(std::uint64_t seed) : rng_(seed) {}

Edge TopologyGenerator::make_edge(NodeId src, NodeId dst, EdgeId id, double bw, double lat,
                                  double loss) const {
    Edge edge;
    edge.id = id;
    edge.src = src;
    edge.dst = dst;
    edge.link.bandwidth_mbps = bw;
    edge.link.latency_ms = lat;
    edge.link.packet_loss = loss;
    edge.link.capacity = bw;
    return edge;
}

NetworkGraph TopologyGenerator::generate_ring(std::uint32_t n, double bw, double lat) const {
    if (n == 0)
        return {};
    NetworkGraph graph;
    for (std::uint32_t i = 0; i < n; ++i) {
        graph.add_node(make_node(i, "node-" + std::to_string(i)));
    }
    if (n == 1)
        return graph;
    EdgeId eid = 1;
    for (std::uint32_t i = 0; i < n; ++i) {
        graph.add_edge(make_edge(i, (i + 1) % n, eid++, bw, lat));
    }
    return graph;
}

NetworkGraph TopologyGenerator::generate_star(std::uint32_t n, double bw, double lat) const {
    if (n == 0)
        return {};
    NetworkGraph graph;
    for (std::uint32_t i = 0; i < n; ++i) {
        graph.add_node(make_node(i, i == 0 ? "hub" : "spoke-" + std::to_string(i)));
    }
    if (n == 1)
        return graph;
    EdgeId eid = 1;
    for (std::uint32_t i = 1; i < n; ++i) {
        graph.add_edge(make_edge(0, i, eid++, bw, lat), true);
    }
    return graph;
}

NetworkGraph TopologyGenerator::generate_mesh(std::uint32_t n, double bw, double lat) const {
    if (n == 0)
        return {};
    NetworkGraph graph;
    for (std::uint32_t i = 0; i < n; ++i) {
        graph.add_node(make_node(i, "node-" + std::to_string(i)));
    }
    EdgeId eid = 1;
    for (std::uint32_t i = 0; i < n; ++i) {
        for (std::uint32_t j = i + 1; j < n; ++j) {
            graph.add_edge(make_edge(i, j, eid++, bw, lat), true);
        }
    }
    return graph;
}

NetworkGraph TopologyGenerator::generate_erdos_renyi(std::uint32_t n, double p, double bw,
                                                     double lat) const {
    if (n == 0)
        return {};
    NetworkGraph graph;
    for (std::uint32_t i = 0; i < n; ++i) {
        graph.add_node(make_node(i, "node-" + std::to_string(i)));
    }
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    EdgeId eid = 1;
    for (std::uint32_t i = 0; i < n; ++i) {
        for (std::uint32_t j = i + 1; j < n; ++j) {
            if (dist(rng_) < p) {
                graph.add_edge(make_edge(i, j, eid++, bw, lat), true);
            }
        }
    }
    return graph;
}

NetworkGraph TopologyGenerator::generate_barabasi_albert(std::uint32_t n, std::uint32_t m,
                                                           double bw, double lat) const {
    if (n == 0)
        return {};
    if (m == 0)
        throw std::invalid_argument("Barabási–Albert m must be >= 1");
    if (n <= m) {
        return generate_mesh(n, bw, lat);
    }

    NetworkGraph graph;
    EdgeId eid = 1;

    // Initial clique of m+1 nodes
    std::uint32_t initial = m + 1;
    for (std::uint32_t i = 0; i < initial; ++i) {
        graph.add_node(make_node(i, "node-" + std::to_string(i)));
    }
    for (std::uint32_t i = 0; i < initial; ++i) {
        for (std::uint32_t j = i + 1; j < initial; ++j) {
            graph.add_edge(make_edge(i, j, eid++, bw, lat), true);
        }
    }

    // Track degree for preferential attachment
    std::vector<std::uint32_t> degree(n, 0);
    for (std::uint32_t i = 0; i < initial; ++i) {
        degree[i] = initial - 1;
    }

    for (std::uint32_t new_node = initial; new_node < n; ++new_node) {
        graph.add_node(make_node(new_node, "node-" + std::to_string(new_node)));

        std::uint32_t total_degree = 0;
        for (std::uint32_t i = 0; i < new_node; ++i)
            total_degree += degree[i];

        std::unordered_set<std::uint32_t> connected;
        while (connected.size() < m && connected.size() < new_node) {
            std::uniform_int_distribution<std::uint32_t> dist(0, total_degree - 1);
            std::uint32_t r = dist(rng_);
            std::uint32_t acc = 0;
            for (std::uint32_t i = 0; i < new_node; ++i) {
                acc += degree[i];
                if (acc > r && !connected.contains(i)) {
                    connected.insert(i);
                    graph.add_edge(make_edge(new_node, i, eid++, bw, lat), true);
                    degree[new_node]++;
                    degree[i]++;
                    total_degree += 2;
                    break;
                }
            }
        }
    }
    return graph;
}

NetworkGraph TopologyGenerator::generate_fat_tree(std::uint32_t k, double bw, double lat) const {
    if (k == 0 || k % 2 != 0)
        throw std::invalid_argument("Fat-tree k must be a positive even number");

    NetworkGraph graph;
    EdgeId eid = 1;
    NodeId next_id = 0;

    std::uint32_t pods = k;
    std::uint32_t half_k = k / 2;
    std::uint32_t hosts_per_edge = half_k;
    std::uint32_t hosts_per_pod = half_k * hosts_per_edge;

    // Simplified fat-tree: pods with edge switches connecting hosts, aggregation connecting edges
    std::vector<NodeId> host_ids;
    for (std::uint32_t pod = 0; pod < pods; ++pod) {
        for (std::uint32_t h = 0; h < hosts_per_pod; ++h) {
            NodeId id = next_id++;
            graph.add_node(make_node(id, "host-p" + std::to_string(pod) + "-h" + std::to_string(h)));
            host_ids.push_back(id);
        }
    }

    NodeId edge_switch_base = next_id;
    for (std::uint32_t pod = 0; pod < pods; ++pod) {
        for (std::uint32_t s = 0; s < half_k; ++s) {
            graph.add_node(make_node(next_id++, "edge-sw-p" + std::to_string(pod) + "-" + std::to_string(s)));
        }
    }

    NodeId agg_switch_base = next_id;
    for (std::uint32_t pod = 0; pod < pods; ++pod) {
        for (std::uint32_t s = 0; s < half_k; ++s) {
            graph.add_node(
                make_node(next_id++, "agg-sw-p" + std::to_string(pod) + "-" + std::to_string(s)));
        }
    }

    // Connect hosts to edge switches within each pod
    for (std::uint32_t pod = 0; pod < pods; ++pod) {
        for (std::uint32_t h = 0; h < hosts_per_pod; ++h) {
            NodeId host = host_ids[pod * hosts_per_pod + h];
            NodeId edge_sw = edge_switch_base + pod * half_k + (h / hosts_per_edge);
            graph.add_edge(make_edge(host, edge_sw, eid++, bw, lat), true);
        }
        // Connect edge switches to aggregation switches
        for (std::uint32_t e = 0; e < half_k; ++e) {
            for (std::uint32_t a = 0; a < half_k; ++a) {
                NodeId edge_sw = edge_switch_base + pod * half_k + e;
                NodeId agg_sw = agg_switch_base + pod * half_k + a;
                graph.add_edge(make_edge(edge_sw, agg_sw, eid++, bw, lat * 0.5), true);
            }
        }
    }

    return graph;
}

NetworkGraph TopologyGenerator::generate(const GeneratorParams& params) const {
    rng_.seed(params.seed);
    switch (params.type) {
    case TopologyType::Ring:
        return generate_ring(params.node_count, params.default_bandwidth_mbps,
                             params.default_latency_ms);
    case TopologyType::Star:
        return generate_star(params.node_count, params.default_bandwidth_mbps,
                             params.default_latency_ms);
    case TopologyType::Mesh:
        return generate_mesh(params.node_count, params.default_bandwidth_mbps,
                             params.default_latency_ms);
    case TopologyType::ErdosRenyi:
        return generate_erdos_renyi(params.node_count, params.er_probability,
                                    params.default_bandwidth_mbps, params.default_latency_ms);
    case TopologyType::BarabasiAlbert:
        return generate_barabasi_albert(params.node_count, params.ba_edges_per_node,
                                        params.default_bandwidth_mbps, params.default_latency_ms);
    case TopologyType::FatTree:
        return generate_fat_tree(params.fat_tree_k, params.default_bandwidth_mbps,
                                 params.default_latency_ms);
    }
    return {};
}

} // namespace sim::graph
