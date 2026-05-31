#pragma once

#include "sim/types.hpp"

#include <functional>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace sim::graph {

struct Node {
    NodeId id{kInvalidNodeId};
    std::string name;
    NodeState state{NodeState::Active};
    NodeMetrics metrics;
};

struct Edge {
    EdgeId id{kInvalidEdgeId};
    NodeId src{kInvalidNodeId};
    NodeId dst{kInvalidNodeId};
    LinkMetrics link;
    LinkState state{LinkState::Active};
    std::uint32_t priority{0};
};

struct AdjacencyEntry {
    EdgeId edge_id{kInvalidEdgeId};
    NodeId neighbor{kInvalidNodeId};
    double weight{0.0};
    LinkMetrics link;
    LinkState state{LinkState::Active};
};

class NetworkGraph {
public:
    NetworkGraph() = default;
    NetworkGraph(NetworkGraph&& other) noexcept;
    NetworkGraph& operator=(NetworkGraph&& other) noexcept;
    NetworkGraph(const NetworkGraph&) = delete;
    NetworkGraph& operator=(const NetworkGraph&) = delete;

    // Node operations
    bool add_node(Node node);
    bool remove_node(NodeId id);
    std::optional<Node> get_node(NodeId id) const;
    std::vector<Node> nodes() const;
    std::size_t node_count() const;

    // Edge operations — directed by default; pass bidirectional=true for undirected
    bool add_edge(Edge edge, bool bidirectional = false);
    bool remove_edge(EdgeId id);
    std::optional<Edge> get_edge(EdgeId id) const;
    std::vector<Edge> edges() const;
    std::size_t edge_count() const;

    // Graph queries
    std::vector<AdjacencyEntry> neighbors(NodeId id) const;
    bool has_node(NodeId id) const;
    bool has_edge(NodeId src, NodeId dst) const;
    bool is_connected() const;
    std::vector<std::vector<NodeId>> connected_components() const;

    // Mutations with state changes
    bool set_node_state(NodeId id, NodeState state);
    bool set_link_state(EdgeId id, LinkState state);
    bool update_link_metrics(EdgeId id, const LinkMetrics& metrics);

    // Thread-safe snapshot for routing/metrics
    struct Snapshot {
        std::unordered_map<NodeId, Node> nodes;
        std::unordered_map<EdgeId, Edge> edges;
        std::unordered_map<NodeId, std::vector<AdjacencyEntry>> adjacency;
    };
    Snapshot snapshot() const;

    // Reader-writer lock access for external callers
    template <typename Func>
    auto with_read_lock(Func&& func) const -> decltype(func()) {
        std::shared_lock lock(mutex_);
        return func();
    }

    template <typename Func>
    auto with_write_lock(Func&& func) -> decltype(func()) {
        std::unique_lock lock(mutex_);
        return func();
    }

    void clear();

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<NodeId, Node> nodes_;
    std::unordered_map<EdgeId, Edge> edges_;
    std::unordered_map<NodeId, std::vector<AdjacencyEntry>> adjacency_;
    EdgeId next_edge_id_{1};

    bool validate_edge(const Edge& edge) const;
    void rebuild_adjacency_for_node(NodeId id);
};

} // namespace sim::graph
