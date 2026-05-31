#include <gtest/gtest.h>

#include "sim/graph/graph.hpp"

using namespace sim;
using namespace sim::graph;

class GraphTest : public ::testing::Test {
protected:
    NetworkGraph graph;
};

TEST_F(GraphTest, EmptyGraph) {
    EXPECT_EQ(graph.node_count(), 0u);
    EXPECT_EQ(graph.edge_count(), 0u);
    EXPECT_TRUE(graph.is_connected());
}

TEST_F(GraphTest, SingleNode) {
    graph.add_node({1, "solo"});
    EXPECT_EQ(graph.node_count(), 1u);
    EXPECT_TRUE(graph.is_connected());
    auto route_ctx = graph.snapshot();
    EXPECT_TRUE(route_ctx.nodes.contains(1));
}

TEST_F(GraphTest, DuplicateNodeRejected) {
    EXPECT_TRUE(graph.add_node({1, "a"}));
    EXPECT_FALSE(graph.add_node({1, "b"}));
}

TEST_F(GraphTest, DuplicateEdgeRejected) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 100.0;
    EXPECT_TRUE(graph.add_edge(e));
    Edge e2{2, 1, 2, {}, LinkState::Active};
    e2.link.latency_ms = 2.0;
    EXPECT_FALSE(graph.add_edge(e2));
}

TEST_F(GraphTest, SelfLoopRejected) {
    graph.add_node({1, "a"});
    Edge e{1, 1, 1, {}, LinkState::Active};
    EXPECT_FALSE(graph.add_edge(e));
}

TEST_F(GraphTest, ZeroCapacityEdgeAllowed) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 0.0;
    e.link.capacity = 0.0;
    EXPECT_TRUE(graph.add_edge(e));
}

TEST_F(GraphTest, NegativeLatencyRejected) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = -1.0;
    EXPECT_FALSE(graph.add_edge(e));
}

TEST_F(GraphTest, DisconnectedGraph) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    graph.add_node({3, "c"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 100.0;
    graph.add_edge(e);
    EXPECT_FALSE(graph.is_connected());
    auto components = graph.connected_components();
    EXPECT_EQ(components.size(), 2u);
}

TEST_F(GraphTest, NodeFailure) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 100.0;
    graph.add_edge(e);
    EXPECT_TRUE(graph.set_node_state(1, NodeState::Failed));
    auto node = graph.get_node(1);
    ASSERT_TRUE(node.has_value());
    EXPECT_EQ(node->state, NodeState::Failed);
}

TEST_F(GraphTest, ThreadSafeSnapshot) {
    for (NodeId i = 0; i < 100; ++i) {
        graph.add_node({i, "node-" + std::to_string(i)});
    }
    auto snap = graph.snapshot();
    EXPECT_EQ(snap.nodes.size(), 100u);
}

TEST_F(GraphTest, RemoveNodeRemovesEdges) {
    graph.add_node({1, "a"});
    graph.add_node({2, "b"});
    Edge e{1, 1, 2, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 100.0;
    graph.add_edge(e);
    EXPECT_TRUE(graph.remove_node(1));
    EXPECT_EQ(graph.edge_count(), 0u);
}
