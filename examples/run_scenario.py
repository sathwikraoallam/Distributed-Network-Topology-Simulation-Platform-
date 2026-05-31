#!/usr/bin/env python3
"""Run a complete simulation scenario from the command line."""

import argparse
import json
import sys
import time
from pathlib import Path

try:
    import sim_engine as sim
except ImportError:
    print("sim_engine module not found. Build Python bindings first:", file=sys.stderr)
    print("  cmake --build build --target sim_python", file=sys.stderr)
    sys.exit(1)


def main():
    parser = argparse.ArgumentParser(description="Run a network simulation scenario")
    parser.add_argument("--topology", required=True, help="Path to topology JSON/YAML")
    parser.add_argument("--scenario", default=None, help="Path to scenario YAML")
    parser.add_argument("--algorithm", default="dijkstra", help="Routing algorithm")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--duration", type=float, default=5.0, help="Run duration in seconds")
    args = parser.parse_args()

    config = sim.SimConfig()
    config.seed = args.seed
    config.routing_algorithm = args.algorithm
    config.worker_threads = 2
    config.mode = sim.SimMode.Deterministic

    simulation = sim.Simulation(config)
    simulation.load_topology(args.topology)

    if args.scenario:
        simulation.load_scenario(args.scenario)

    simulation.start()
    print(f"Simulation started with algorithm={args.algorithm}")

    time.sleep(args.duration)

    simulation.stop()
    metrics = simulation.export_metrics()
    print(json.dumps(json.loads(metrics) if isinstance(metrics, str) else metrics, indent=2))


if __name__ == "__main__":
    main()
