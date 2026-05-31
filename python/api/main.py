"""FastAPI control plane for the Distributed Network Simulation Platform."""

from __future__ import annotations

import os
import sys
import uuid
from contextlib import asynccontextmanager
from pathlib import Path
from typing import Any

import httpx
from fastapi import FastAPI, HTTPException
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel, Field

# Add bindings to path
BINDINGS_DIR = Path(__file__).resolve().parent.parent / "bindings"
sys.path.insert(0, str(BINDINGS_DIR))

try:
    import sim_engine as sim
except ImportError:
    sim = None  # type: ignore

CPP_API_BASE = os.environ.get("SIM_CPP_API", "http://localhost:8080")
PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent

_simulations: dict[str, Any] = {}


def _resolve_path(path: str | None) -> str | None:
    if not path:
        return None
    p = Path(path)
    if p.is_absolute():
        return str(p)
    return str((PROJECT_ROOT / p).resolve())


class SimConfigModel(BaseModel):
    mode: str = "deterministic"
    seed: int = 42
    worker_threads: int = 4
    tick_rate_hz: float = 100.0
    max_queue_size: int = 10000
    routing_algorithm: str = "dijkstra"
    log_level: str = "info"
    enable_chaos: bool = False


class CreateSimulationRequest(BaseModel):
    config: SimConfigModel = Field(default_factory=SimConfigModel)
    topology_path: str | None = None
    scenario_path: str | None = None
    generate: dict[str, Any] | None = None


class InjectEventRequest(BaseModel):
    type: str
    timestamp_ns: int = 0
    priority: int = 1
    payload: dict[str, Any] = Field(default_factory=dict)


class RouteRequest(BaseModel):
    source: int
    destination: int


@asynccontextmanager
async def lifespan(app: FastAPI):
    if sim:
        sim.register_algorithms()
    yield
    for sid, simulation in _simulations.items():
        try:
            simulation.stop()
        except Exception:
            pass
    _simulations.clear()


app = FastAPI(
    title="Network Simulation Control Plane",
    version="0.1.0",
    lifespan=lifespan,
)

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)


def _make_sim_config(cfg: SimConfigModel) -> Any:
    if sim is None:
        raise HTTPException(503, "C++ bindings not available")
    c = sim.SimConfig()
    c.mode = sim.SimMode.RealTime if cfg.mode == "realtime" else sim.SimMode.Deterministic
    c.seed = cfg.seed
    c.worker_threads = cfg.worker_threads
    c.tick_rate_hz = cfg.tick_rate_hz
    c.max_queue_size = cfg.max_queue_size
    c.routing_algorithm = cfg.routing_algorithm
    c.log_level = cfg.log_level
    c.enable_chaos = cfg.enable_chaos
    return c


@app.get("/health")
async def health():
    return {
        "status": "ok",
        "bindings_available": sim is not None,
        "active_simulations": len(_simulations),
    }


@app.get("/api/v1/algorithms")
async def list_algorithms():
    if sim:
        return {"algorithms": sim.available_algorithms()}
    async with httpx.AsyncClient() as client:
        return {"algorithms": ["dijkstra", "bellman_ford", "ecmp", "latency_aware", "congestion_aware"]}


@app.post("/api/v1/simulations")
async def create_simulation(req: CreateSimulationRequest):
    sim_id = str(uuid.uuid4())[:8]

    if sim is not None:
        simulation = sim.Simulation(_make_sim_config(req.config))

        if req.generate:
            gen = sim.TopologyGenerator(req.config.seed)
            params = sim.GeneratorParams()
            type_map = {
                "ring": sim.TopologyType.Ring,
                "star": sim.TopologyType.Star,
                "mesh": sim.TopologyType.Mesh,
                "erdos_renyi": sim.TopologyType.ErdosRenyi,
                "barabasi_albert": sim.TopologyType.BarabasiAlbert,
                "fat_tree": sim.TopologyType.FatTree,
            }
            params.type = type_map.get(req.generate.get("type", "ring"), sim.TopologyType.Ring)
            params.node_count = req.generate.get("node_count", 10)
            params.er_probability = req.generate.get("er_probability", 0.3)
            params.ba_edges_per_node = req.generate.get("ba_edges_per_node", 2)
            params.fat_tree_k = req.generate.get("fat_tree_k", 4)
            params.seed = req.config.seed
            graph = gen.generate(params)
            # Simulation doesn't expose load_topology_from_graph in bindings directly
            # Use topology file fallback
            if req.topology_path:
                simulation.load_topology(req.topology_path)
        elif req.topology_path:
            simulation.load_topology(_resolve_path(req.topology_path))

        if req.scenario_path:
            simulation.load_scenario(_resolve_path(req.scenario_path))

        simulation.start()
        _simulations[sim_id] = simulation
        return {"simulation_id": sim_id, "success": True, "backend": "python"}

    # Fallback to C++ REST server
    payload = req.model_dump()
    if payload.get("topology_path"):
        payload["topology_path"] = _resolve_path(payload["topology_path"])
    if payload.get("scenario_path"):
        payload["scenario_path"] = _resolve_path(payload["scenario_path"])

    async with httpx.AsyncClient() as client:
        resp = await client.post(
            f"{CPP_API_BASE}/api/v1/simulations",
            json=payload,
            timeout=30.0,
        )
        if resp.status_code >= 400:
            raise HTTPException(resp.status_code, resp.text)
        data = resp.json()
        data["backend"] = "cpp"
        return data


@app.get("/api/v1/simulations")
async def list_simulations():
    return {"simulations": list(_simulations.keys())}


@app.delete("/api/v1/simulations/{sim_id}")
async def stop_simulation(sim_id: str):
    if sim_id in _simulations:
        _simulations[sim_id].stop()
        del _simulations[sim_id]
        return {"success": True}

    async with httpx.AsyncClient() as client:
        resp = await client.delete(f"{CPP_API_BASE}/api/v1/simulations/{sim_id}")
        if resp.status_code == 404:
            raise HTTPException(404, "Simulation not found")
        return resp.json()


@app.post("/api/v1/simulations/{sim_id}/pause")
async def pause_simulation(sim_id: str):
    if sim_id not in _simulations:
        raise HTTPException(404, "Simulation not found")
    _simulations[sim_id].pause()
    return {"success": True}


@app.post("/api/v1/simulations/{sim_id}/resume")
async def resume_simulation(sim_id: str):
    if sim_id not in _simulations:
        raise HTTPException(404, "Simulation not found")
    _simulations[sim_id].resume()
    return {"success": True}


@app.post("/api/v1/simulations/{sim_id}/reset")
async def reset_simulation(sim_id: str):
    if sim_id not in _simulations:
        raise HTTPException(404, "Simulation not found")
    _simulations[sim_id].reset()
    return {"success": True}


@app.get("/api/v1/simulations/{sim_id}/topology")
async def get_topology(sim_id: str):
    if sim_id in _simulations:
        s = _simulations[sim_id]
        return {
            "nodes": [{"id": i, "name": f"node-{i}"} for i in range(s.node_count())],
            "edges": [],
            "node_count": s.node_count(),
            "edge_count": s.edge_count(),
        }

    async with httpx.AsyncClient() as client:
        resp = await client.get(f"{CPP_API_BASE}/api/v1/simulations/{sim_id}/topology")
        if resp.status_code == 404:
            raise HTTPException(404, "Simulation not found")
        return resp.json()


@app.get("/api/v1/simulations/{sim_id}/metrics")
async def get_metrics(sim_id: str):
    if sim_id in _simulations:
        return {"prometheus": _simulations[sim_id].export_metrics()}

    async with httpx.AsyncClient() as client:
        resp = await client.get(f"{CPP_API_BASE}/api/v1/simulations/{sim_id}/metrics")
        if resp.status_code == 404:
            raise HTTPException(404, "Simulation not found")
        return {"prometheus": resp.text}


@app.post("/api/v1/simulations/{sim_id}/route")
async def compute_route(sim_id: str, req: RouteRequest):
    if sim_id not in _simulations:
        raise HTTPException(404, "Simulation not found")
    result = _simulations[sim_id].route(req.source, req.destination)
    return {
        "source": result.source,
        "destination": result.destination,
        "path": list(result.path),
        "cost": result.cost,
        "reachable": result.reachable,
        "algorithm": result.algorithm,
    }


@app.post("/api/v1/simulations/{sim_id}/events")
async def inject_event(sim_id: str, req: InjectEventRequest):
    if sim_id not in _simulations:
        async with httpx.AsyncClient() as client:
            resp = await client.post(
                f"{CPP_API_BASE}/api/v1/simulations/{sim_id}/events",
                json=req.model_dump(),
            )
            return resp.json()
        raise HTTPException(404, "Simulation not found")
    return {"accepted": True, "note": "Event injection via Python bindings pending full event API"}


@app.post("/api/v1/simulations/{sim_id}/export/csv")
async def export_csv(sim_id: str, path: str = "telemetry_export/metrics.csv"):
    if sim_id not in _simulations:
        raise HTTPException(404, "Simulation not found")
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    _simulations[sim_id].export_metrics_csv(path)
    return {"success": True, "path": path}
