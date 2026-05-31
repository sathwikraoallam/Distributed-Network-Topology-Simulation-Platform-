#include <gtest/gtest.h>

#include "sim/core/simulation.hpp"
#include "sim/graph/topology_generator.hpp"
#include "sim/graph/topology_loader.hpp"

using namespace sim;
using namespace sim::core;
using namespace sim::graph;

TEST(TopologyGeneratorTest, Ring) {
    TopologyGenerator gen(42);
    auto g = gen.generate_ring(10);
    EXPECT_EQ(g.node_count(), 10u);
    EXPECT_EQ(g.edge_count(), 10u);
    EXPECT_TRUE(g.is_connected());
}

TEST(TopologyGeneratorTest, Star) {
    TopologyGenerator gen(42);
    auto g = gen.generate_star(7);
    EXPECT_EQ(g.node_count(), 7u);
    EXPECT_TRUE(g.is_connected());
}

TEST(TopologyGeneratorTest, Mesh) {
    TopologyGenerator gen(42);
    auto g = gen.generate_mesh(5);
    EXPECT_EQ(g.node_count(), 5u);
    EXPECT_EQ(g.edge_count(), 10u);
}

TEST(TopologyGeneratorTest, ErdosRenyi) {
    TopologyGenerator gen(42);
    auto g = gen.generate_erdos_renyi(20, 0.3);
    EXPECT_EQ(g.node_count(), 20u);
    EXPECT_GT(g.edge_count(), 0u);
}

TEST(TopologyGeneratorTest, BarabasiAlbert) {
    TopologyGenerator gen(42);
    auto g = gen.generate_barabasi_albert(15, 2);
    EXPECT_EQ(g.node_count(), 15u);
    EXPECT_GT(g.edge_count(), 0u);
}

TEST(TopologyGeneratorTest, FatTree) {
    TopologyGenerator gen(42);
    auto g = gen.generate_fat_tree(4);
    EXPECT_GT(g.node_count(), 0u);
}

TEST(TopologyGeneratorTest, DeterministicWithSeed) {
    TopologyGenerator gen1(123);
    TopologyGenerator gen2(123);
    auto g1 = gen1.generate_erdos_renyi(10, 0.5);
    auto g2 = gen2.generate_erdos_renyi(10, 0.5);
    EXPECT_EQ(g1.edge_count(), g2.edge_count());
}

TEST(SimulationTest, Lifecycle) {
    SimConfig cfg;
    cfg.worker_threads = 1;
    cfg.mode = SimMode::Deterministic;

    Simulation sim(cfg);
    TopologyGenerator gen(42);
    sim.load_topology_from_graph(gen.generate_ring(6));

    sim.start();
    EXPECT_EQ(sim.state(), SimulationState::Running);
    sim.pause();
    EXPECT_EQ(sim.state(), SimulationState::Paused);
    sim.resume();
    sim.stop();
    EXPECT_EQ(sim.state(), SimulationState::Stopped);
}

TEST(SimulationTest, RouteComputation) {
    SimConfig cfg;
    Simulation sim(cfg);
    TopologyGenerator gen(42);
    sim.load_topology_from_graph(gen.generate_ring(6));

    auto route = sim.route(0, 3);
    EXPECT_TRUE(route.reachable);
    EXPECT_GT(route.path.size(), 1u);
}

TEST(SimulationTest, SnapshotRestore) {
    SimConfig cfg;
    Simulation sim(cfg);
    TopologyGenerator gen(42);
    sim.load_topology_from_graph(gen.generate_mesh(4));

    auto snap = sim.snapshot_state();
    EXPECT_EQ(snap.graph.nodes.size(), 4u);

    sim.reset();
    EXPECT_EQ(sim.graph().node_count(), 0u);

    sim.restore_state(snap);
    EXPECT_EQ(sim.graph().node_count(), 4u);
}

TEST(ConfigLoaderTest, InvalidFileThrows) {
    EXPECT_THROW(ConfigLoader::load_sim_config("nonexistent.yaml"), std::exception);
}
