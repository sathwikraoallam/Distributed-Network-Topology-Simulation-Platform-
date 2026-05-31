#include <gtest/gtest.h>

#include "sim/graph/topology_generator.hpp"
#include "sim/routing/algorithms.hpp"

using namespace sim;
using namespace sim::graph;
using namespace sim::routing;

class RoutingTest : public ::testing::Test {
protected:
    void SetUp() override { register_builtin_algorithms(); }

    routing::RoutingContext make_ctx(const NetworkGraph& g) {
        return {g.snapshot(), 0};
    }
};

TEST_F(RoutingTest, DijkstraSimplePath) {
    NetworkGraph g;
    g.add_node({0, "a"});
    g.add_node({1, "b"});
    g.add_node({2, "c"});
    Edge e1{1, 0, 1, {}, LinkState::Active};
    e1.link.latency_ms = 1.0;
    e1.link.bandwidth_mbps = 100.0;
    Edge e2{2, 1, 2, {}, LinkState::Active};
    e2.link.latency_ms = 2.0;
    e2.link.bandwidth_mbps = 100.0;
    g.add_edge(e1);
    g.add_edge(e2);

    DijkstraRouting dijkstra;
    auto result = dijkstra.compute_route(0, 2, make_ctx(g));
    EXPECT_TRUE(result.reachable);
    EXPECT_EQ(result.path.size(), 3u);
    EXPECT_DOUBLE_EQ(result.cost, 3.0);
}

TEST_F(RoutingTest, UnreachableNode) {
    NetworkGraph g;
    g.add_node({0, "a"});
    g.add_node({1, "b"});
    DijkstraRouting dijkstra;
    auto result = dijkstra.compute_route(0, 1, make_ctx(g));
    EXPECT_FALSE(result.reachable);
}

TEST_F(RoutingTest, UnreachableDueToFailure) {
    NetworkGraph g;
    g.add_node({0, "a"});
    g.add_node({1, "b"});
    Edge e{1, 0, 1, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    g.add_edge(e);
    g.set_node_state(1, NodeState::Failed);

    DijkstraRouting dijkstra;
    auto result = dijkstra.compute_route(0, 1, make_ctx(g));
    EXPECT_FALSE(result.reachable);
}

TEST_F(RoutingTest, SelfRoute) {
    NetworkGraph g;
    g.add_node({0, "a"});
    DijkstraRouting dijkstra;
    auto result = dijkstra.compute_route(0, 0, make_ctx(g));
    EXPECT_TRUE(result.reachable);
    EXPECT_EQ(result.path.size(), 1u);
    EXPECT_DOUBLE_EQ(result.cost, 0.0);
}

TEST_F(RoutingTest, BellmanFordMatchesDijkstra) {
    TopologyGenerator gen(42);
    auto g = gen.generate_mesh(5);

    DijkstraRouting dijkstra;
    BellmanFordRouting bf;
    auto ctx = make_ctx(g);

    for (NodeId src = 0; src < 5; ++src) {
        for (NodeId dst = 0; dst < 5; ++dst) {
            auto d = dijkstra.compute_route(src, dst, ctx);
            auto b = bf.compute_route(src, dst, ctx);
            EXPECT_EQ(d.reachable, b.reachable);
            if (d.reachable)
                EXPECT_NEAR(d.cost, b.cost, 1e-9);
        }
    }
}

TEST_F(RoutingTest, PluginRegistry) {
    auto& reg = RoutingPluginRegistry::instance();
    auto algo = reg.create("dijkstra");
    ASSERT_NE(algo, nullptr);
    EXPECT_EQ(algo->name(), "dijkstra");

    auto unknown = reg.create("nonexistent");
    EXPECT_EQ(unknown, nullptr);
}

TEST_F(RoutingTest, RoutingTableCache) {
    TopologyGenerator gen(42);
    auto g = gen.generate_ring(6);
    auto ctx = make_ctx(g);

    RoutingTable table(std::make_unique<DijkstraRouting>());
    auto r1 = table.route(0, 3, ctx);
    auto r2 = table.route(0, 3, ctx);
    EXPECT_TRUE(r1.reachable);
    EXPECT_EQ(r1.path, r2.path);
}

TEST_F(RoutingTest, CongestionAwareRouting) {
    NetworkGraph g;
    g.add_node({0, "a"});
    g.add_node({1, "b"});
    g.add_node({2, "c"});

    Edge e1{1, 0, 1, {}, LinkState::Active};
    e1.link.latency_ms = 1.0;
    e1.link.bandwidth_mbps = 1000.0;
    e1.link.capacity = 1000.0;
    e1.link.utilized_bandwidth = 900.0;

    Edge e2{2, 0, 2, {}, LinkState::Active};
    e2.link.latency_ms = 5.0;
    e2.link.bandwidth_mbps = 1000.0;

    Edge e3{3, 1, 2, {}, LinkState::Active};
    e3.link.latency_ms = 1.0;
    e3.link.bandwidth_mbps = 1000.0;

    Edge e4{4, 0, 2, {}, LinkState::Active};
    e4.link.latency_ms = 2.0;
    e4.link.bandwidth_mbps = 1000.0;

    g.add_edge(e1);
    g.add_edge(e2);
    g.add_edge(e3);
    g.add_edge(e4);

    CongestionAwareRouting ca(2.0);
    auto result = ca.compute_route(0, 2, make_ctx(g));
    EXPECT_TRUE(result.reachable);
}
