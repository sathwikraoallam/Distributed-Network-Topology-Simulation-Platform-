#include "sim/graph/graph.hpp"

#include <queue>
#include <stdexcept>
#include <unordered_set>

namespace sim::graph {

NetworkGraph::NetworkGraph(NetworkGraph&& other) noexcept
    : nodes_(std::move(other.nodes_)), edges_(std::move(other.edges_)),
      adjacency_(std::move(other.adjacency_)), next_edge_id_(other.next_edge_id_) {
    other.next_edge_id_ = 1;
}

NetworkGraph& NetworkGraph::operator=(NetworkGraph&& other) noexcept {
    if (this != &other) {
        std::unique_lock lock(mutex_);
        std::unique_lock other_lock(other.mutex_);
        nodes_ = std::move(other.nodes_);
        edges_ = std::move(other.edges_);
        adjacency_ = std::move(other.adjacency_);
        next_edge_id_ = other.next_edge_id_;
        other.next_edge_id_ = 1;
    }
    return *this;
}

bool NetworkGraph::add_node(Node node) {
    if (node.id == kInvalidNodeId)
        return false;
    std::unique_lock lock(mutex_);
    if (nodes_.contains(node.id))
        return false;
    nodes_.emplace(node.id, std::move(node));
    adjacency_[node.id] = {};
    return true;
}

bool NetworkGraph::remove_node(NodeId id) {
    std::unique_lock lock(mutex_);
    if (!nodes_.contains(id))
        return false;

    // Remove all edges involving this node
    std::vector<EdgeId> to_remove;
    for (const auto& [eid, edge] : edges_) {
        if (edge.src == id || edge.dst == id)
            to_remove.push_back(eid);
    }
    for (EdgeId eid : to_remove)
        edges_.erase(eid);

    nodes_.erase(id);
    adjacency_.erase(id);

    // Clean adjacency of neighbors
    for (auto& [nid, adj] : adjacency_) {
        std::erase_if(adj, [id](const AdjacencyEntry& e) { return e.neighbor == id; });
    }
    return true;
}

std::optional<Node> NetworkGraph::get_node(NodeId id) const {
    std::shared_lock lock(mutex_);
    auto it = nodes_.find(id);
    if (it == nodes_.end())
        return std::nullopt;
    return it->second;
}

std::vector<Node> NetworkGraph::nodes() const {
    std::shared_lock lock(mutex_);
    std::vector<Node> result;
    result.reserve(nodes_.size());
    for (const auto& [_, node] : nodes_)
        result.push_back(node);
    return result;
}

std::size_t NetworkGraph::node_count() const {
    std::shared_lock lock(mutex_);
    return nodes_.size();
}

bool NetworkGraph::validate_edge(const Edge& edge) const {
    if (edge.src == edge.dst)
        return false;
    if (!nodes_.contains(edge.src) || !nodes_.contains(edge.dst))
        return false;
    if (edge.link.latency_ms < 0.0)
        return false;
    if (edge.link.bandwidth_mbps < 0.0)
        return false;
    if (edge.link.capacity < 0.0)
        return false;
    // Check duplicate
    for (const auto& [_, e] : edges_) {
        if (e.src == edge.src && e.dst == edge.dst)
            return false;
    }
    return true;
}

bool NetworkGraph::add_edge(Edge edge, bool bidirectional) {
    std::unique_lock lock(mutex_);
    if (!validate_edge(edge))
        return false;

    if (edge.id == kInvalidEdgeId)
        edge.id = next_edge_id_++;
    else if (edges_.contains(edge.id))
        return false;

    edge.link.capacity = edge.link.capacity > 0.0 ? edge.link.capacity : edge.link.bandwidth_mbps;
    double weight = edge.link.latency_ms;

    edges_.emplace(edge.id, edge);
    adjacency_[edge.src].push_back(
        {edge.id, edge.dst, weight, edge.link, edge.state});

    if (bidirectional) {
        Edge reverse = edge;
        reverse.id = next_edge_id_++;
        reverse.src = edge.dst;
        reverse.dst = edge.src;
        edges_.emplace(reverse.id, reverse);
        adjacency_[reverse.src].push_back(
            {reverse.id, reverse.dst, weight, reverse.link, reverse.state});
    }
    return true;
}

bool NetworkGraph::remove_edge(EdgeId id) {
    std::unique_lock lock(mutex_);
    auto it = edges_.find(id);
    if (it == edges_.end())
        return false;

    NodeId src = it->second.src;
    NodeId dst = it->second.dst;
    edges_.erase(it);

    auto& adj = adjacency_[src];
    std::erase_if(adj, [id, dst](const AdjacencyEntry& e) {
        return e.edge_id == id || e.neighbor == dst;
    });
    return true;
}

std::optional<Edge> NetworkGraph::get_edge(EdgeId id) const {
    std::shared_lock lock(mutex_);
    auto it = edges_.find(id);
    if (it == edges_.end())
        return std::nullopt;
    return it->second;
}

std::vector<Edge> NetworkGraph::edges() const {
    std::shared_lock lock(mutex_);
    std::vector<Edge> result;
    result.reserve(edges_.size());
    for (const auto& [_, edge] : edges_)
        result.push_back(edge);
    return result;
}

std::size_t NetworkGraph::edge_count() const {
    std::shared_lock lock(mutex_);
    return edges_.size();
}

std::vector<AdjacencyEntry> NetworkGraph::neighbors(NodeId id) const {
    std::shared_lock lock(mutex_);
    auto it = adjacency_.find(id);
    if (it == adjacency_.end())
        return {};
    return it->second;
}

bool NetworkGraph::has_node(NodeId id) const {
    std::shared_lock lock(mutex_);
    return nodes_.contains(id);
}

bool NetworkGraph::has_edge(NodeId src, NodeId dst) const {
    std::shared_lock lock(mutex_);
    auto it = adjacency_.find(src);
    if (it == adjacency_.end())
        return false;
    for (const auto& entry : it->second) {
        if (entry.neighbor == dst)
            return true;
    }
    return false;
}

bool NetworkGraph::is_connected() const {
    std::shared_lock lock(mutex_);
    if (nodes_.empty())
        return true;
    if (nodes_.size() == 1)
        return true;

    NodeId start = nodes_.begin()->first;
    std::unordered_set<NodeId> visited;
    std::queue<NodeId> q;
    q.push(start);
    visited.insert(start);

    while (!q.empty()) {
        NodeId current = q.front();
        q.pop();
        auto it = adjacency_.find(current);
        if (it == adjacency_.end())
            continue;
        for (const auto& entry : it->second) {
            if (entry.state == LinkState::Failed)
                continue;
            if (!visited.contains(entry.neighbor)) {
                visited.insert(entry.neighbor);
                q.push(entry.neighbor);
            }
        }
        // Also check reverse edges
        for (const auto& [nid, adj] : adjacency_) {
            for (const auto& entry : adj) {
                if (entry.neighbor == current && entry.state != LinkState::Failed) {
                    if (!visited.contains(nid)) {
                        visited.insert(nid);
                        q.push(nid);
                    }
                }
            }
        }
    }
    return visited.size() == nodes_.size();
}

std::vector<std::vector<NodeId>> NetworkGraph::connected_components() const {
    std::shared_lock lock(mutex_);
    std::unordered_set<NodeId> global_visited;
    std::vector<std::vector<NodeId>> components;

    for (const auto& [id, _] : nodes_) {
        if (global_visited.contains(id))
            continue;

        std::vector<NodeId> component;
        std::queue<NodeId> q;
        q.push(id);
        global_visited.insert(id);

        while (!q.empty()) {
            NodeId current = q.front();
            q.pop();
            component.push_back(current);

            auto it = adjacency_.find(current);
            if (it != adjacency_.end()) {
                for (const auto& entry : it->second) {
                    if (entry.state != LinkState::Failed && !global_visited.contains(entry.neighbor)) {
                        global_visited.insert(entry.neighbor);
                        q.push(entry.neighbor);
                    }
                }
            }
            for (const auto& [nid, adj] : adjacency_) {
                for (const auto& entry : adj) {
                    if (entry.neighbor == current && entry.state != LinkState::Failed &&
                        !global_visited.contains(nid)) {
                        global_visited.insert(nid);
                        q.push(nid);
                    }
                }
            }
        }
        components.push_back(std::move(component));
    }
    return components;
}

bool NetworkGraph::set_node_state(NodeId id, NodeState state) {
    std::unique_lock lock(mutex_);
    auto it = nodes_.find(id);
    if (it == nodes_.end())
        return false;
    it->second.state = state;
    return true;
}

bool NetworkGraph::set_link_state(EdgeId id, LinkState state) {
    std::unique_lock lock(mutex_);
    auto it = edges_.find(id);
    if (it == edges_.end())
        return false;
    it->second.state = state;

    auto& adj = adjacency_[it->second.src];
    for (auto& entry : adj) {
        if (entry.edge_id == id)
            entry.state = state;
    }
    return true;
}

bool NetworkGraph::update_link_metrics(EdgeId id, const LinkMetrics& metrics) {
    std::unique_lock lock(mutex_);
    auto it = edges_.find(id);
    if (it == edges_.end())
        return false;
    it->second.link = metrics;

    auto& adj = adjacency_[it->second.src];
    for (auto& entry : adj) {
        if (entry.edge_id == id) {
            entry.link = metrics;
            entry.weight = metrics.latency_ms;
        }
    }
    return true;
}

NetworkGraph::Snapshot NetworkGraph::snapshot() const {
    std::shared_lock lock(mutex_);
    return {nodes_, edges_, adjacency_};
}

void NetworkGraph::clear() {
    std::unique_lock lock(mutex_);
    nodes_.clear();
    edges_.clear();
    adjacency_.clear();
    next_edge_id_ = 1;
}

} // namespace sim::graph
