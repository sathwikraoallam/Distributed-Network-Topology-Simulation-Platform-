# Distributed Network Topology Simulation Platform — Implementation Plan

## Overview

Production-grade real-time distributed network simulation platform with a C++23 core engine,
Python control plane, and React visualization dashboard. The system separates simulation logic
from API/UI layers and supports deterministic and real-time execution modes.

## Architecture Layers

```
┌─────────────────────────────────────────────────────────────────┐
│  Web Dashboard (React + Cytoscape.js)                         │
├─────────────────────────────────────────────────────────────────┤
│  Python Control Plane (FastAPI) + pybind11 bindings             │
├─────────────────────────────────────────────────────────────────┤
│  API Layer (gRPC + REST gateway + Prometheus metrics)           │
├─────────────────────────────────────────────────────────────────┤
│  Simulation Orchestrator (scenarios, replay, snapshot, chaos)    │
├─────────────────────────────────────────────────────────────────┤
│  Event Engine (thread pool, queues, backpressure, shutdown)     │
├─────────────────────────────────────────────────────────────────┤
│  Routing + Resource Allocation (pluggable algorithms)           │
├─────────────────────────────────────────────────────────────────┤
│  Graph Engine (topology load/generate, thread-safe mutations)   │
└─────────────────────────────────────────────────────────────────┘
```

## Module Breakdown

### 1. Core (`sim/core/`)
- **Config**: YAML/JSON loading with validation
- **Clock**: Simulation time vs wall-clock for real-time mode
- **Simulation**: Main orchestrator tying graph, routing, events, metrics
- **Scenario**: YAML-driven scenario scripting
- **ChaosEngine**: Randomized failures and traffic spikes
- **ComparisonMode**: Dual routing strategy what-if runs

### 2. Graph (`sim/graph/`)
- **NetworkGraph**: Adjacency-list graph with node/edge attributes
- **TopologyLoader**: JSON/YAML/GraphML-like file ingestion
- **TopologyGenerator**: Ring, star, mesh, Erdős–Rényi, Barabási–Albert, fat-tree DC
- **GraphMutex**: Reader-writer lock for thread-safe mutations

### 3. Routing (`sim/routing/`)
- **IRoutingAlgorithm**: Pluggable interface with hot-swap support
- **Dijkstra**, **BellmanFord**, **EcmpRouting**, **LatencyAware**, **CongestionAware**
- **RoutingTable**: Cached next-hop tables with invalidation on topology change
- **RoutingPluginRegistry**: Dynamic algorithm registration

### 4. Events (`sim/events/`)
- **Event**: Typed event hierarchy (failures, traffic, routing updates)
- **EventQueue**: Bounded thread-safe queue with backpressure
- **EventEngine**: Worker pool with `std::jthread` + `std::stop_token`
- **EventRecorder/Replayer**: Deterministic event stream capture and replay

### 5. Resources (`sim/resources/`)
- **ResourceManager**: Bandwidth reservation, priority queues
- **QueueTracker**: Per-link queue depth and pressure
- **CongestionDetector**: Threshold-based congestion signaling

### 6. Metrics (`sim/metrics/`)
- **MetricsRegistry**: Counter, gauge, histogram primitives
- **PrometheusExporter**: `/metrics` HTTP endpoint
- **TelemetryExporter**: CSV/Parquet export for ML pipelines

### 7. API (`sim/api/`)
- **GrpcService**: Simulation control RPCs (protobuf)
- **RestGateway**: HTTP JSON endpoints mirroring gRPC
- **WebSocketServer**: Live topology/metrics push (optional phase)

### 8. Python (`python/`)
- **bindings/**: pybind11 module exposing Simulation, Graph, Events
- **api/**: FastAPI server for start/stop/inject/query
- **dashboard/**: Helper utilities for the web UI

### 9. Web (`web/dashboard/`)
- React + Vite + Cytoscape.js live topology
- Metrics charts (latency, throughput, queue depth)
- Event timeline, pause/resume/reset controls

## Data Model

| Entity | Key Fields |
|--------|-----------|
| Node | id, name, state (active/failed), cpu_capacity, memory |
| Edge/Link | src, dst, bandwidth, latency_ms, packet_loss, capacity, queue_depth |
| Route | source, destination, path[], cost, algorithm |
| Event | type, timestamp, payload, priority |
| Metric | name, labels, value, timestamp |

## Concurrency Model

- **Graph**: `std::shared_mutex` — shared reads for routing, exclusive writes for mutations
- **Event queue**: Mutex + condition variable bounded queue; drop policy on overload
- **Worker pool**: N `std::jthread` workers polling event queue
- **Metrics**: Atomic counters/gauges; snapshot under shared graph lock
- **Shutdown**: Cooperative via `std::stop_token`; drain queue with timeout

## Determinism

- Seeded RNG (`std::mt19937_64`) threaded through generators and chaos engine
- Deterministic mode: events processed in timestamp order on single logical clock
- Real-time mode: wall-clock pacing with configurable tick rate

## Build & Dependencies (vcpkg)

| Package | Purpose |
|---------|---------|
| spdlog | Structured logging |
| fmt | Formatting |
| yaml-cpp | Config/scenario files |
| nlohmann-json | Topology JSON |
| protobuf + grpc | RPC + serialization |
| gtest | Unit tests |
| pybind11 | Python bindings |
| httplib | Lightweight REST/metrics HTTP |
| arrow (optional) | Parquet export |

## Testing Strategy

- **Unit tests**: Every major component (graph, routing, events, resources, metrics)
- **Integration tests**: End-to-end scenario execution
- **Property tests**: Graph invariants, routing correctness on random topologies
- **Edge case tests**: Empty graph, disconnected, zero capacity, duplicate IDs
- **Fuzz tests**: Topology loader with malformed input

## Implementation Phases

| Phase | Deliverable | Status |
|-------|------------|--------|
| 1 | Repo skeleton, CMake, vcpkg | Current |
| 2 | Graph engine + topology I/O | Current |
| 3 | Routing algorithms | Current |
| 4 | Event engine + simulation | Current |
| 5 | Metrics + logging | Current |
| 6 | Python + pybind11 | Current |
| 7 | React dashboard | Current |
| 8 | Tests + examples + README | Current |

## Edge Case Handling Matrix

| Case | Handling |
|------|----------|
| Empty topology | Valid; routing returns empty paths |
| Single node | Valid; only self-routes |
| Disconnected graph | Routing returns unreachable |
| Zero/negative weights | Reject on insert; Bellman-Ford detects negative cycles |
| Zero capacity | Link rejects traffic; congestion flagged |
| Duplicate IDs | Reject with error |
| Event queue overload | Backpressure: block or drop low-priority |
| Shutdown during processing | Stop token + join with drain timeout |
| Invalid config | Parse error with line context |
| Metrics during mutation | Snapshot under shared lock |

## File Layout

See repository root — matches the prescribed `distributed-network-sim/` structure with
`cpp/`, `python/`, `web/`, `proto/`, `configs/`, `examples/`.
