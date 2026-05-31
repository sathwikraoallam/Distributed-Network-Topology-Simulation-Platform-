#include <gtest/gtest.h>

#include "sim/events/event_engine.hpp"
#include "sim/events/event_queue.hpp"
#include "sim/graph/topology_generator.hpp"
#include "sim/metrics/metrics_registry.hpp"
#include "sim/resources/resource_manager.hpp"
#include "sim/routing/algorithms.hpp"

using namespace sim;
using namespace sim::events;
using namespace sim::graph;
using namespace sim::routing;
using namespace sim::resources;
using namespace sim::metrics;

class EventEngineTest : public ::testing::Test {
protected:
    void SetUp() override {
        register_builtin_algorithms();
        TopologyGenerator gen(42);
        graph = gen.generate_ring(8);

        routing = std::make_unique<RoutingTable>(
            RoutingPluginRegistry::instance().create("dijkstra"));
        resources = std::make_unique<ResourceManager>();
        metrics = std::make_unique<MetricsRegistry>();
    }

    NetworkGraph graph;
    std::unique_ptr<RoutingTable> routing;
    std::unique_ptr<ResourceManager> resources;
    std::unique_ptr<MetricsRegistry> metrics;
};

TEST(EventQueueTest, PushPop) {
    EventQueue queue(100);
    Event ev;
    ev.id = 1;
    ev.type = EventType::NodeFailure;
    EXPECT_TRUE(queue.push(ev));
    auto popped = queue.try_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->id, 1u);
}

TEST(EventQueueTest, ShutdownRejectsPush) {
    EventQueue queue(100);
    queue.shutdown();
    Event ev;
    EXPECT_FALSE(queue.push(ev));
}

TEST(EventQueueTest, DropOldestPolicy) {
    EventQueue queue(2, QueuePolicy::DropOldest);
    Event ev;
    ev.id = 1;
    queue.push(ev);
    ev.id = 2;
    queue.push(ev);
    ev.id = 3;
    queue.push(ev);
    EXPECT_EQ(queue.dropped_count(), 1u);
    EXPECT_EQ(queue.size(), 2u);
}

TEST_F(EventEngineTest, StartStop) {
    EventEngine::Config cfg;
    cfg.worker_threads = 2;
    cfg.max_queue_size = 1000;
    cfg.mode = SimMode::Deterministic;

    EventEngine engine(graph, *routing, *resources, *metrics, cfg);
    engine.start();
    EXPECT_EQ(engine.state(), EngineState::Running);

    Event ev;
    ev.type = EventType::NodeFailure;
    ev.timestamp_ns = 1000;
    NodeFailurePayload p;
    p.node_id = 0;
    ev.payload = p;
    EXPECT_TRUE(engine.submit(ev));

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    engine.stop();
    EXPECT_EQ(engine.state(), EngineState::Stopped);
    EXPECT_GE(engine.processed_count(), 1u);
}

TEST_F(EventEngineTest, PauseResume) {
    EventEngine::Config cfg;
    cfg.worker_threads = 1;
    EventEngine engine(graph, *routing, *resources, *metrics, cfg);
    engine.start();
    engine.pause();
    EXPECT_EQ(engine.state(), EngineState::Paused);
    engine.resume();
    EXPECT_EQ(engine.state(), EngineState::Running);
    engine.stop();
}

TEST_F(EventEngineTest, NodeFailureEvent) {
    EventEngine::Config cfg;
    cfg.worker_threads = 1;
    EventEngine engine(graph, *routing, *resources, *metrics, cfg);
    engine.start();

    Event ev;
    ev.type = EventType::NodeFailure;
    NodeFailurePayload p;
    p.node_id = 3;
    ev.payload = p;
    engine.submit(ev);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    engine.stop();

    auto node = graph.get_node(3);
    ASSERT_TRUE(node.has_value());
    EXPECT_EQ(node->state, NodeState::Failed);
}

TEST(MetricsTest, CounterAndGauge) {
    MetricsRegistry registry;
    registry.counter("test_counter").inc(5.0);
    EXPECT_DOUBLE_EQ(registry.counter("test_counter").value(), 5.0);
    registry.gauge("test_gauge").set(42.0);
    EXPECT_DOUBLE_EQ(registry.gauge("test_gauge").value(), 42.0);
}

TEST(MetricsTest, PrometheusExport) {
    MetricsRegistry registry;
    registry.counter("sim_packets_total").inc(10.0);
    auto text = registry.export_prometheus();
    EXPECT_NE(text.find("sim_packets_total"), std::string::npos);
}

TEST(ResourceManagerTest, ZeroCapacityRejectsFlow) {
    ResourceManager rm;
    NetworkGraph g;
    g.add_node({0, "a"});
    g.add_node({1, "b"});
    Edge e{1, 0, 1, {}, LinkState::Active};
    e.link.latency_ms = 1.0;
    e.link.bandwidth_mbps = 0.0;
    e.link.capacity = 0.0;
    g.add_edge(e);

    DijkstraRouting dijkstra;
    RoutingContext ctx{g.snapshot(), 0};
    auto route = dijkstra.compute_route(0, 1, ctx);

    FlowRequest req{0, 1, 100.0, 0, 0};
    auto result = rm.allocate_flow(req, route, ctx.graph);
    EXPECT_FALSE(result.accepted);
}
