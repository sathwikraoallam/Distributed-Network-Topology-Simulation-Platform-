#pragma once

#include "sim/graph/graph.hpp"

#include <cstdint>
#include <random>

namespace sim::graph {

enum class TopologyType {
    Ring,
    Star,
    Mesh,
    ErdosRenyi,
    BarabasiAlbert,
    FatTree
};

struct GeneratorParams {
    TopologyType type{TopologyType::Ring};
    std::uint32_t node_count{10};
    double er_probability{0.3};       // Erdős–Rényi edge probability
    std::uint32_t ba_edges_per_node{2}; // Barabási–Albert m parameter
    std::uint32_t fat_tree_k{4};      // Fat-tree radix (must be even)
    double default_bandwidth_mbps{1000.0};
    double default_latency_ms{1.0};
    double default_packet_loss{0.0};
    std::uint64_t seed{42};
};

class TopologyGenerator {
public:
    explicit TopologyGenerator(std::uint64_t seed = 42);

    NetworkGraph generate(const GeneratorParams& params) const;
    NetworkGraph generate_ring(std::uint32_t n, double bw = 1000.0, double lat = 1.0) const;
    NetworkGraph generate_star(std::uint32_t n, double bw = 1000.0, double lat = 1.0) const;
    NetworkGraph generate_mesh(std::uint32_t n, double bw = 1000.0, double lat = 1.0) const;
    NetworkGraph generate_erdos_renyi(std::uint32_t n, double p, double bw = 1000.0,
                                      double lat = 1.0) const;
    NetworkGraph generate_barabasi_albert(std::uint32_t n, std::uint32_t m, double bw = 1000.0,
                                          double lat = 1.0) const;
    NetworkGraph generate_fat_tree(std::uint32_t k, double bw = 10000.0,
                                   double lat = 0.5) const;

private:
    mutable std::mt19937_64 rng_;

    Edge make_edge(NodeId src, NodeId dst, EdgeId id, double bw, double lat,
                   double loss = 0.0) const;
};

} // namespace sim::graph
