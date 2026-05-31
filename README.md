# Distributed Network Topology Simulation Platform

**A practice lab for computer networks — on your laptop.**

Imagine you run a small internet inside your computer: routers, links, traffic, and failures. You can watch packets move, break a link, recover a node, and see what happens — **without buying real hardware**.

This project is a **network simulation platform**. It lets students, engineers, and curious learners design a network, run traffic through it, inject problems (like a cable cut or overloaded link), and observe the results on a live dashboard.

---

## Quick Start (5 minutes)

Already have Git, CMake, a C++ compiler, and Node.js? Do this:

```bash
# 1. Clone
git clone <your-repo-url> network-sim-platform && cd network-sim-platform

# 2. Build (first run downloads vcpkg — may take 10–20 min)
chmod +x scripts/build.sh && ./scripts/build.sh

# 3. Install UI deps
cd web/dashboard && npm install && cd ../..

# 4. Terminal A — start the simulation server (from project root)
~/network-sim-build/cpp/sim_server configs/default.yaml

# 5. Terminal B — start the dashboard
cd web/dashboard && npm run dev
```

Open **http://localhost:3000** → click **Start** → wait ~15 seconds → metrics charts should move.

| Service | URL | Required? |
|---------|-----|-----------|
| Dashboard | http://localhost:3000 | Yes |
| C++ REST API | http://localhost:8080 | Yes |
| Prometheus metrics | http://localhost:9090/metrics | Optional |
| FastAPI (Python) | http://localhost:8000 | No — dashboard uses C++ API |

> **macOS tip:** If the build fails, your folder path may contain spaces. Use `./scripts/build.sh` (uses `~/vcpkg-sim` and `~/network-sim-build`) or rename the folder to `network-sim-platform`.

---

## Table of Contents

1. [Quick Start (5 minutes)](#quick-start-5-minutes)
2. [What problem does this solve?](#what-problem-does-this-solve)
3. [How this project solves it](#how-this-project-solves-it)
4. [What you get](#what-you-get)
5. [Architecture (how the pieces fit together)](#architecture-how-the-pieces-fit-together)
6. [End-to-end workflow](#end-to-end-workflow)
7. [Try your first experiment](#try-your-first-experiment)
8. [Prerequisites](#prerequisites)
9. [Clone and run on any machine](#clone-and-run-on-any-machine)
10. [Using the web dashboard](#using-the-web-dashboard)
11. [Using the REST API](#using-the-rest-api)
12. [Understanding metrics](#understanding-metrics)
13. [Configuration files](#configuration-files)
14. [Glossary (simple terms)](#glossary-simple-terms)
15. [FAQ](#faq)
16. [Screenshots](#screenshots)
17. [Project folder structure](#project-folder-structure)
18. [Running tests](#running-tests)
19. [Troubleshooting](#troubleshooting)
20. [License](#license)

---

## What problem does this solve?

### The problem (in plain words)

Real networks are expensive and risky to experiment on:

- You cannot easily **unplug a router in a data center** just to see what breaks.
- Network gear is costly, and mistakes can cause **outages**.
- Teaching routing, congestion, and failure recovery is hard when students only read diagrams on slides.

Teams need a **safe, repeatable sandbox** where they can:

| Need | Why it matters |
|------|----------------|
| Model a network as a graph (nodes + links) | Same idea as real routers and cables, but in software |
| Send simulated traffic | See load, delays, and drops before deploying |
| Trigger failures on demand | Test “what if node 3 dies?” or “what if this link is congested?” |
| Try different routing strategies | Compare shortest-path vs congestion-aware paths |
| Watch results live | Charts and topology view make behavior visible |

### Who is this for?

- **Students** learning networking, routing, or distributed systems  
- **Developers** building tools that need a fake network to test against  
- **Anyone curious** about how traffic flows when things go wrong  

---

## How this project solves it

This platform builds a **virtual network** in four layers:

1. **Simulation brain (C++)** — Stores the network graph, calculates routes, processes events (traffic, failures, recovery), and tracks metrics.
2. **Control API (C++ REST server)** — Starts/stops simulations and accepts commands over HTTP.
3. **Optional Python layer (FastAPI + bindings)** — Alternative control plane and scripting via Python.
4. **Visual dashboard (React)** — Draws the network and plots live metrics so you do not have to read raw numbers.

You describe a network in a **JSON file** (topology), optionally attach a **YAML scenario** (timed events like “at 5 seconds, fail node 3”), click **Start**, and the system runs the experiment while you watch.

---

## What you get

| Feature | What it means for you |
|---------|------------------------|
| **Graph engine** | Nodes and links with states (active, failed, congested) |
| **Topology loading** | Import networks from JSON/YAML; sample topologies included |
| **Topology generators** | Ring, star, mesh, random graphs, fat-tree, and more |
| **Routing algorithms** | Dijkstra, Bellman-Ford, ECMP, latency-aware, congestion-aware |
| **Event engine** | Multi-threaded queue processes traffic and failure events |
| **Resource model** | Bandwidth limits, queues, congestion |
| **Metrics** | Prometheus-style counters and gauges (packets, events, queue depth) |
| **Scenarios** | Script failures and traffic spikes on a timeline |
| **REST API** | Create simulations, inject events, fetch topology and metrics |
| **Web dashboard** | Live graph + charts + event timeline |
| **Tests** | Automated C++ tests for core behavior |

---

## Architecture (how the pieces fit together)

Think of the system like a **restaurant**:

- **Kitchen (C++ core)** — Does the real work: cooking = simulating the network.
- **Waiter (REST API)** — Takes your orders: start sim, inject failure, get metrics.
- **Menu board (Dashboard)** — Shows you what is happening in a friendly way.

### High-level diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                     YOU (Browser)                                │
│              http://localhost:3000                               │
└────────────────────────────┬────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│              WEB DASHBOARD (React + Cytoscape.js)                │
│  • Draws nodes and links                                         │
│  • Polls metrics every 2 seconds                                 │
│  • Sends Start / Pause / Stop / Inject traffic                   │
└────────────────────────────┬────────────────────────────────────┘
                             │  /api/*  (proxied by Vite)
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│              C++ REST SERVER  (sim_server)                       │
│              http://localhost:8080                               │
│  POST /api/v1/simulations          → create & start              │
│  GET  /api/v1/simulations/{id}/topology                          │
│  GET  /api/v1/simulations/{id}/metrics                           │
│  POST /api/v1/simulations/{id}/events  → inject traffic/failure  │
└────────────────────────────┬────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│                    SIMULATION CORE (sim_core)                    │
│                                                                  │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────────────┐   │
│  │ NetworkGraph │  │ RoutingTable │  │ ResourceManager      │   │
│  │ nodes/links  │  │ path finding │  │ bandwidth & queues   │   │
│  └──────┬───────┘  └──────┬───────┘  └──────────┬───────────┘   │
│         │                 │                      │               │
│         └─────────────────┼──────────────────────┘               │
│                           ▼                                      │
│                  ┌─────────────────┐                             │
│                  │  EventEngine    │  ← worker threads           │
│                  │  (event queue)  │                             │
│                  └────────┬────────┘                             │
│                           ▼                                      │
│                  ┌─────────────────┐                             │
│                  │ MetricsRegistry │  → Prometheus export         │
│                  └─────────────────┘                             │
└─────────────────────────────────────────────────────────────────┘
                             │
                             ▼
              Prometheus scrape: http://localhost:9090/metrics

Optional path (scripting / alternate API):

  Python FastAPI (:8000)  ──►  pybind11 module (sim_engine)  ──►  sim_core
```

### Main components explained simply

| Component | Technology | Role |
|-----------|------------|------|
| **sim_core** | C++23 | The engine: graph, routing, events, metrics |
| **sim_server** | C++ + cpp-httplib | HTTP API and metrics endpoint |
| **sim_engine** | pybind11 | Lets Python scripts call the C++ engine directly |
| **python/api** | FastAPI | Optional REST control plane (Python 3.10+) |
| **web/dashboard** | React, Vite, Cytoscape, Recharts | Visual control panel |
| **configs/** | YAML | Default settings and scripted scenarios |
| **examples/topologies/** | JSON | Sample networks to load |

### Data flow when you click “Start”

```
1. Dashboard sends POST /api/v1/simulations
      with topology_path + scenario_path

2. sim_server creates a Simulation object
      → loads JSON topology (nodes + edges)
      → loads YAML scenario (timed events)
      → starts EventEngine worker threads

3. Dashboard polls every 2s:
      → GET /topology  (refresh node/link colors)
      → GET /metrics   (Prometheus text → charts)
      → POST /events   (periodic packet_flow traffic)

4. EventEngine processes each event:
      → updates graph state (failures, recovery)
      → runs routing + resource allocation
      → increments metrics (packets, events, queue depth)
```

---

## End-to-end workflow

### Typical user journey (dashboard)

```mermaid
flowchart LR
    A[Install dependencies] --> B[Build C++ core]
    B --> C[Start sim_server]
    C --> D[Start npm dev dashboard]
    D --> E[Open localhost:3000]
    E --> F[Click Start]
    F --> G[Watch topology + metrics]
    G --> H{Experiment done?}
    H -->|Pause| I[Pause simulation]
    H -->|Stop| J[Stop and cleanup]
    H -->|Reset| K[Reset metrics/state]
    I --> G
    K --> G
```

**Step-by-step in words:**

1. **Build once** — Compile the C++ engine and install dashboard dependencies.
2. **Run the simulation server** — Keeps the API listening on port **8080**.
3. **Run the dashboard** — Opens the UI on port **3000**.
4. **Click Start** — Loads `small_datacenter.json` and the `link_failure` scenario.
5. **Observe** — Nodes/links update; charts show packets, events, queue depth, latency.
6. **Interact** — Pause, resume, reset, or stop from the header buttons.

### What the default scenario does

File: `configs/scenarios/link_failure.yaml`

| Time | Event | Effect |
|------|-------|--------|
| 1 s | Packet flow (0 → 5) | Sends 100 simulated packets |
| 5 s | Node failure (node 3) | Marks node 3 as failed |
| 10 s | Traffic spike (0 → 7) | Heavy traffic for 2 seconds |
| 15 s | Node recovery (node 3) | Brings node 3 back |
| 20 s | Routing update | Switches to congestion-aware routing |

The dashboard also injects extra `packet_flow` events every few seconds so metrics keep moving between scenario milestones.

---

## Try your first experiment

This walkthrough takes about **2 minutes** after the project is running. No networking background required.

### Experiment A — Watch a node fail (dashboard)

1. Make sure both terminals are running (`sim_server` + `npm run dev`).
2. Open http://localhost:3000 and click **Start**.
3. Watch the **Live Topology** panel — you have 8 nodes (routers, switches, hosts).
4. Around **5 seconds** into the run, **node 3** (`edge-switch-1`) should turn **red** (failed).
5. Check **Metrics** — the **Events** line goes up; **Dropped** may increase during the failure window.
6. Around **15 seconds**, node 3 should recover (green again).

**What you learned:** The simulator can break and fix parts of the network on a schedule, like a fire drill.

### Experiment B — Break something yourself (curl)

With a simulation running, copy the simulation ID from the dashboard header, then:

```bash
SIM_ID=<paste-id-here>

# Knock out node 3 manually
curl -X POST "http://localhost:8080/api/v1/simulations/$SIM_ID/events" \
  -H "Content-Type: application/json" \
  -d '{"type":"node_failure","payload":{"node_id":3}}'

# Send traffic from host-0 (node 0) to host-1 (node 5)
curl -X POST "http://localhost:8080/api/v1/simulations/$SIM_ID/events" \
  -H "Content-Type: application/json" \
  -d '{"type":"packet_flow","payload":{"source":0,"destination":5,"packet_count":200}}'

# Check metrics
curl -s "http://localhost:8080/api/v1/simulations/$SIM_ID/metrics" | grep sim_packets
```

**What you learned:** You control the network with simple HTTP commands — same idea as automation tools use in production.

### Experiment C — Change the routing algorithm

Edit the Start request (or use curl when creating a simulation):

```json
"config": { "routing_algorithm": "dijkstra" }
```

vs

```json
"config": { "routing_algorithm": "congestion_aware" }
```

Run the same scenario twice and compare latency and dropped packets. Congestion-aware routing tries to steer around busy links.

### Default network layout (`small_datacenter.json`)

```
        [0] core-router-0 ─────── [1] core-router-1
         │    \                      │
         │     \                     │
        [2] edge-switch-0      [3] edge-switch-1   ← node 3 fails in demo
        /  \                      /  \
     [4]   [5]                 [6]   [7]
   host-0 host-1             host-2 host-3
```

Nodes **0–1** are core routers, **2–3** are edge switches, **4–7** are hosts. Traffic in the demo usually flows between low-numbered and high-numbered hosts.

---

## Prerequisites

Install these **before** building:

| Tool | Minimum version | Why you need it |
|------|-----------------|-----------------|
| **Git** | any recent | Clone the repository |
| **C++ compiler** | Clang 16+ or GCC 13+ | C++23 support |
| **CMake** | 3.24+ | Build system |
| **vcpkg** | latest | Downloads C++ libraries (yaml-cpp, spdlog, etc.) |
| **Node.js** | 18+ | Web dashboard |
| **npm** | comes with Node | Dashboard dependencies |

**Optional:**

| Tool | Why |
|------|-----|
| Python 3.10+ | FastAPI control plane and `examples/run_scenario.py` |
| Homebrew (macOS) | autotools for vcpkg Python bindings |

**Important path note (especially macOS):**  
If your project folder path contains **spaces** (e.g. `Desktop/Distributed Network Topology Simulation Platform`), vcpkg/OpenSSL may fail to build. The provided `scripts/build.sh` works around this by using:

- vcpkg at `~/vcpkg-sim`
- build output at `~/network-sim-build`

You can rename the folder to remove spaces (e.g. `network-sim-platform`) for a simpler setup.

---

## Clone and run on any machine

### Step 1 — Clone the repository

```bash
git clone <your-repo-url> network-sim-platform
cd network-sim-platform
```

Replace `<your-repo-url>` with your actual Git remote. If you already have the folder locally, just `cd` into it.

---

### Step 2 — Install platform-specific tools

#### macOS

```bash
# Xcode Command Line Tools (compiler)
xcode-select --install

# CMake and Node (if not installed)
brew install cmake node git

# Required for Python bindings via vcpkg
brew install autoconf autoconf-archive automake libtool
```

#### Ubuntu / Debian Linux

```bash
sudo apt update
sudo apt install -y git cmake g++-13 build-essential nodejs npm curl zip unzip pkg-config
```

Use GCC 13+ or install a recent Clang. Adjust the compiler if your distro packages a different version.

#### Windows

1. Install [Git for Windows](https://git-scm.com/download/win)
2. Install [Visual Studio 2022](https://visualstudio.microsoft.com/) with **Desktop development with C++**
3. Install [CMake](https://cmake.org/download/)
4. Install [Node.js LTS](https://nodejs.org/)
5. Install [vcpkg](https://vcpkg.io/en/getting-started.html) and set `VCPKG_ROOT`

On Windows, prefer a clone path **without spaces**, e.g. `C:\dev\network-sim-platform`.

---

### Step 3 — Build the C++ core

**Recommended (macOS / Linux, handles vcpkg + space-free paths):**

```bash
chmod +x scripts/build.sh
./scripts/build.sh
```

This will:

1. Clone vcpkg to `~/vcpkg-sim` (first run only)
2. Configure CMake at `~/network-sim-build`
3. Build `sim_server`, `sim_tests`, and Python bindings
4. Run the test suite

**Manual build (any OS, customize paths):**

```bash
export VCPKG_ROOT="$HOME/vcpkg-sim"          # no spaces in path
export BUILD_DIR="$HOME/network-sim-build"   # no spaces in path

git clone https://github.com/microsoft/vcpkg.git "$VCPKG_ROOT"
"$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics

cmake -B "$BUILD_DIR" -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DSIM_BUILD_TESTS=ON \
  -DSIM_BUILD_PYTHON=ON

cmake --build "$BUILD_DIR" -j$(nproc 2>/dev/null || sysctl -n hw.ncpu)
"$BUILD_DIR/cpp/tests/sim_tests"
```

After a successful build:

| Binary | Location |
|--------|----------|
| REST server | `~/network-sim-build/cpp/sim_server` |
| Tests | `~/network-sim-build/cpp/tests/sim_tests` |
| Python module | `python/bindings/sim_engine*.so` |

---

### Step 4 — Install dashboard dependencies

```bash
cd web/dashboard
npm install
cd ../..
```

---

### Step 5 — Run the project (two terminals)

**Terminal 1 — Simulation server (required):**

```bash
cd network-sim-platform   # project root — topology paths are relative to here
~/network-sim-build/cpp/sim_server configs/default.yaml
```

You should see:

```
REST server listening on 0.0.0.0:8080
Metrics server listening on 0.0.0.0:9090
```

Quick health check:

```bash
curl http://localhost:8080/health
# {"status":"ok"}
```

**Terminal 2 — Web dashboard (required):**

```bash
cd web/dashboard
npm run dev
```

Open **http://localhost:3000** in your browser and click **Start**.

**Helper script (same as above, split by terminal):**

```bash
./scripts/run_dev.sh server   # Terminal 1
./scripts/run_dev.sh ui       # Terminal 2
```

---

### Step 6 — Optional: Python control plane

Only needed if you want FastAPI docs or Python scripting instead of the C++ server.

```bash
cd python
pip install -r requirements.txt
export PYTHONPATH="../python/bindings:$PYTHONPATH"
python3.12 -m uvicorn api.main:app --reload --port 8000
```

The dashboard is configured to talk to the **C++ server on port 8080** by default. You do not need FastAPI for the web UI.

**Optional: command-line scenario (Python bindings):**

```bash
export PYTHONPATH="python/bindings:$PYTHONPATH"
python3 examples/run_scenario.py \
  --topology examples/topologies/small_datacenter.json \
  --scenario configs/scenarios/link_failure.yaml \
  --algorithm congestion_aware \
  --duration 15
```

---

## Using the web dashboard

1. Open **http://localhost:3000**
2. Click **Start**
3. Watch three panels:

| Panel | What you see |
|-------|----------------|
| **Live Topology** | Circles = nodes, lines = links. Colors show active / failed / congested states |
| **Metrics** | Throughput, latency, queue depth, dropped packets, events processed |
| **Event Timeline** | Your actions (start, pause, stop) and scenario milestones |

**Controls:**

| Button | Action |
|--------|--------|
| Start | Creates a new simulation with default topology + scenario |
| Pause | Freezes event processing |
| Resume | Continues after pause |
| Reset | Clears metrics and restarts state |
| Stop | Stops and removes the simulation |

**Default files loaded on Start:**

- Topology: `examples/topologies/small_datacenter.json` (8 nodes)
- Scenario: `configs/scenarios/link_failure.yaml`

---

## Using the REST API

Base URL: **http://localhost:8080**

### Create a simulation

```bash
curl -X POST http://localhost:8080/api/v1/simulations \
  -H "Content-Type: application/json" \
  -d '{
    "topology_path": "examples/topologies/small_datacenter.json",
    "scenario_path": "configs/scenarios/link_failure.yaml",
    "config": {
      "routing_algorithm": "congestion_aware",
      "worker_threads": 4,
      "seed": 42
    }
  }'
```

Response example:

```json
{"simulation_id": "a1b2c3d4e5f6", "success": true}
```

Save the `simulation_id` for the next calls.

### Get live topology

```bash
curl http://localhost:8080/api/v1/simulations/{simulation_id}/topology
```

### Inject traffic or a failure

```bash
# Send packets from node 0 to node 5
curl -X POST http://localhost:8080/api/v1/simulations/{simulation_id}/events \
  -H "Content-Type: application/json" \
  -d '{
    "type": "packet_flow",
    "priority": 1,
    "payload": {
      "source": 0,
      "destination": 5,
      "packet_count": 100
    }
  }'

# Fail a node
curl -X POST http://localhost:8080/api/v1/simulations/{simulation_id}/events \
  -H "Content-Type: application/json" \
  -d '{"type": "node_failure", "payload": {"node_id": 3}}'
```

### Supported event types

| type | payload fields | Purpose |
|------|----------------|---------|
| `packet_flow` | `source`, `destination`, `packet_count` | Simulated traffic |
| `traffic_spike` | `source`, `destination`, `bandwidth_mbps`, `duration_ns` | Burst load |
| `node_failure` | `node_id` | Take a node offline |
| `node_recovery` | `node_id` | Restore a node |
| `link_failure` | `edge_id` or `src` + `dst` | Break a link |
| `routing_update` | `algorithm` | Change routing strategy |

### Stop a simulation

```bash
curl -X DELETE http://localhost:8080/api/v1/simulations/{simulation_id}
```

---

## Understanding metrics

Metrics are numbers the simulator updates as events run. **Starting a simulation alone does not create much traffic** — metrics grow when events process (scenario timeline, API injection, or dashboard auto-traffic).

| Metric name | Plain English |
|-------------|---------------|
| `sim_packets_total` | How many packet flows were handled |
| `sim_packets_dropped_total` | Packets that could not be delivered (congestion, failed path) |
| `sim_events_processed_total` | Total events handled (traffic, failures, routing updates) |
| `sim_queue_depth` | How many events are waiting in the queue right now |
| `sim_ticks_total` | How many event processing cycles completed |
| `sim_tick_duration_seconds` | How long each event took (used for latency charts) |
| `sim_node_health` | 1 = healthy, 0 = failed (per node) |
| `sim_link_health` | 1 = healthy, 0 = failed (per link) |

**Where to read them:**

```bash
# All running simulations (Prometheus format)
curl http://localhost:9090/metrics

# One simulation
curl http://localhost:8080/api/v1/simulations/{simulation_id}/metrics
```

On the dashboard, charts update every **2 seconds**. Allow **10–20 seconds** after clicking Start for the scenario and auto-traffic to populate the graphs.

---

## Configuration files

| File | Purpose |
|------|---------|
| `configs/default.yaml` | Simulation defaults (threads, routing algorithm, log level) |
| `configs/scenarios/link_failure.yaml` | Example timed failure + traffic scenario |
| `examples/topologies/small_datacenter.json` | 8-node sample network |
| `examples/topologies/ring_6.json` | Simple 6-node ring |

### Routing algorithms

| Name | When to use |
|------|-------------|
| `dijkstra` | Shortest path by latency (default, fast) |
| `bellman_ford` | Graphs that need negative-weight handling |
| `ecmp` | Multiple equal-cost paths |
| `latency_aware` | Optimizes for delay |
| `congestion_aware` | Avoids busy links (good for failure scenarios) |

### Example: write your own scenario

Create `configs/scenarios/my_test.yaml`:

```yaml
name: my_first_scenario
duration_ms: 10000

events:
  - time_ms: 0
    type: packet_flow
    payload:
      source: 4
      destination: 7
      packet_count: 50

  - time_ms: 3000
    type: link_failure
    payload:
      src: 2
      dst: 4

  - time_ms: 6000
    type: node_recovery
    payload:
      node_id: 3
```

Pass it when creating a simulation:

```bash
curl -X POST http://localhost:8080/api/v1/simulations \
  -H "Content-Type: application/json" \
  -d '{
    "topology_path": "examples/topologies/small_datacenter.json",
    "scenario_path": "configs/scenarios/my_test.yaml"
  }'
```

---

## Glossary (simple terms)

| Term | Plain English |
|------|---------------|
| **Topology** | A map of your network — which devices exist and how they connect |
| **Node** | One device in the network (router, switch, or host) |
| **Edge / Link** | A connection between two nodes (like a cable or Wi‑Fi link) |
| **Packet** | A chunk of data traveling through the network |
| **Routing** | Choosing which path packets take from source to destination |
| **Congestion** | Too much traffic for a link’s capacity — things slow down or drop |
| **Event** | Something that happens in the simulation (traffic, failure, recovery) |
| **Scenario** | A scripted list of events on a timeline |
| **Metrics** | Live numbers (packets sent, failures, queue size) exported for charts |
| **Deterministic mode** | Same inputs + same seed → same results every time (good for debugging) |
| **Prometheus** | A standard format for exposing metrics; many monitoring tools understand it |

---

## FAQ

**Do I need to know C++ to use this?**  
No. Use the web dashboard or curl commands. C++ is only needed if you want to change the engine itself.

**Do I need the Python / FastAPI server?**  
No. The dashboard talks directly to the C++ server on port 8080.

**Why are my metrics charts empty at first?**  
Metrics update when **events run** (traffic, failures). Click Start and wait 10–20 seconds. The default scenario and dashboard auto-traffic generate events automatically.

**Can I run this on Windows?**  
Yes, with Visual Studio, CMake, vcpkg, and Node.js. Use a project path **without spaces** (e.g. `C:\dev\network-sim-platform`).

**Why does build use `~/network-sim-build` instead of `./build`?**  
On macOS, OpenSSL (via vcpkg) often breaks when the source path contains spaces. The build script uses space-free paths for reliability.

**What is the difference between port 8080 and 9090?**  
- **8080** — REST API for controlling simulations (create, events, topology)  
- **9090** — Prometheus scrape endpoint for all metrics combined  

**How do I stop everything?**  
- Dashboard: click **Stop**, or close the browser tab  
- Server: `Ctrl+C` in the terminal running `sim_server`  
- UI dev server: `Ctrl+C` in the terminal running `npm run dev`  

**Can I add my own network?**  
Yes. Copy `examples/topologies/small_datacenter.json`, edit nodes and edges, and point `topology_path` to your file.

---

## Screenshots

Add screenshots to `docs/images/` to help new users (optional but recommended):

| File | What to capture |
|------|-----------------|
| `docs/images/dashboard-overview.png` | Full dashboard after clicking Start — topology + metrics + timeline |
| `docs/images/topology-node-failure.png` | Topology with a failed node highlighted in red |
| `docs/images/metrics-charts.png` | Metrics panel with lines moving |
| `docs/images/server-terminal.png` | Terminal showing `sim_server` listening on 8080 |

Example markdown once images exist:

```markdown
![Dashboard overview](docs/images/dashboard-overview.png)
```

To capture: run the project, take screenshots, save under `docs/images/`, and uncomment or add the image lines above.

---

## Project folder structure

```
network-sim-platform/
├── README.md                 ← You are here
├── CMakeLists.txt            Root build configuration
├── vcpkg.json                C++ dependency manifest
├── configs/                  YAML settings and scenarios
├── examples/
│   ├── topologies/           Sample network JSON files
│   └── run_scenario.py       CLI runner (Python bindings)
├── cpp/
│   ├── include/sim/          Public C++ headers
│   ├── src/
│   │   ├── graph/            Network graph engine
│   │   ├── routing/          Path-finding algorithms
│   │   ├── events/           Event queue and workers
│   │   ├── metrics/          Prometheus metrics
│   │   ├── resources/        Bandwidth and congestion
│   │   ├── core/             Simulation orchestration
│   │   └── api/              REST server
│   └── tests/                GoogleTest suites
├── python/
│   ├── api/                  FastAPI control plane (optional)
│   └── bindings/             pybind11 module output
├── web/dashboard/            React + Cytoscape UI
├── proto/                    Protobuf definitions
└── scripts/
    ├── build.sh              One-command build
    └── run_dev.sh            Start server or UI
```

---

## Running tests

```bash
~/network-sim-build/cpp/tests/sim_tests

# Run one test suite
~/network-sim-build/cpp/tests/sim_tests --gtest_filter=RoutingTest.*
~/network-sim-build/cpp/tests/sim_tests --gtest_filter=EventEngineTest.*
```

Tests verify graph operations, routing correctness, event processing, and metrics export.

---

## Troubleshooting

| Problem | Likely cause | Fix |
|---------|--------------|-----|
| Build fails on macOS with OpenSSL errors | Spaces in project path | Use `./scripts/build.sh` or rename folder to remove spaces |
| `ECONNREFUSED` on dashboard | `sim_server` not running | Start Terminal 1 with `sim_server` first |
| Metrics charts stay empty | No events processed yet | Wait 10–20 s after Start; check server logs for “Simulation started” |
| `curl :8080/health` fails | Wrong port or firewall | Confirm log says `listening on 0.0.0.0:8080` |
| `npm run dev` fails | Node not installed | Install Node 18+ and run `npm install` in `web/dashboard` |
| Python `sim_engine` import error | Bindings not built | Re-run `./scripts/build.sh` with `-DSIM_BUILD_PYTHON=ON` |
| FastAPI type errors on Python 3.9 | Python too old | Use Python 3.10+ or skip FastAPI (dashboard uses C++ API) |
| Topology not found | Wrong working directory | Run `sim_server` from **project root** so relative paths resolve |

**Rebuild after C++ code changes:**

```bash
cmake --build ~/network-sim-build -j8
# Then restart sim_server
```

---

## Design principles (for developers)

- **No global mutable state** — each `Simulation` owns its graph, engine, and metrics
- **Thread-safe graph** — readers and writers use proper locking
- **Deterministic mode** — same seed → reproducible runs for debugging
- **Clean boundaries** — core engine does not depend on React or FastAPI
- **Observable by default** — metrics and structured logging built in

For deeper technical design notes, see [IMPLEMENTATION_PLAN.md](IMPLEMENTATION_PLAN.md).

---

## License

MIT
