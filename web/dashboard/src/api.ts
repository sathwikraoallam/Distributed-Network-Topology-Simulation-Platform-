const API_BASE = '/api/v1';

export interface NodeData {
  id: number;
  name: string;
  state?: string;
  active?: boolean;
}

export interface EdgeData {
  id: number;
  src: number;
  dst: number;
  bandwidth_mbps?: number;
  latency_ms?: number;
  state?: string;
  queue_depth?: number;
}

export interface Topology {
  nodes: NodeData[];
  edges: EdgeData[];
}

export interface SimConfig {
  mode: string;
  seed: number;
  worker_threads: number;
  routing_algorithm: string;
  enable_chaos: boolean;
}

export interface CreateSimulationOptions {
  topologyPath: string;
  scenarioPath?: string;
  config?: Partial<SimConfig>;
}

export async function createSimulation(
  topologyPath: string,
  config: Partial<SimConfig> = {},
  scenarioPath?: string
): Promise<{ simulation_id: string }> {
  const body: Record<string, unknown> = {
    config: {
      mode: 'deterministic',
      seed: 42,
      worker_threads: 4,
      routing_algorithm: 'congestion_aware',
      ...config,
    },
    topology_path: topologyPath,
  };
  if (scenarioPath) {
    body.scenario_path = scenarioPath;
  }

  const resp = await fetch(`${API_BASE}/simulations`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(body),
  });
  if (!resp.ok) throw new Error(await resp.text());
  return resp.json();
}

export async function getTopology(simId: string): Promise<Topology> {
  const resp = await fetch(`${API_BASE}/simulations/${simId}/topology`);
  if (!resp.ok) throw new Error(await resp.text());
  return resp.json();
}

/** C++ server returns text/plain Prometheus; FastAPI wraps JSON. */
export async function getMetrics(simId: string): Promise<string> {
  const resp = await fetch(`${API_BASE}/simulations/${simId}/metrics`);
  if (!resp.ok) throw new Error(await resp.text());
  const contentType = resp.headers.get('content-type') ?? '';
  if (contentType.includes('json')) {
    const data = await resp.json();
    return typeof data === 'string' ? data : (data.prometheus ?? '');
  }
  return resp.text();
}

export async function injectEvent(
  simId: string,
  event: {
    type: string;
    priority?: number;
    payload?: Record<string, unknown>;
  }
): Promise<boolean> {
  const resp = await fetch(`${API_BASE}/simulations/${simId}/events`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({
      type: event.type,
      priority: event.priority ?? 1,
      payload: event.payload ?? {},
    }),
  });
  if (!resp.ok) return false;
  const data = await resp.json();
  return data.accepted === true;
}

export async function pauseSimulation(simId: string): Promise<void> {
  await fetch(`${API_BASE}/simulations/${simId}/pause`, { method: 'POST' });
}

export async function resumeSimulation(simId: string): Promise<void> {
  await fetch(`${API_BASE}/simulations/${simId}/resume`, { method: 'POST' });
}

export async function stopSimulation(simId: string): Promise<void> {
  await fetch(`${API_BASE}/simulations/${simId}`, { method: 'DELETE' });
}

export async function resetSimulation(simId: string): Promise<void> {
  await fetch(`${API_BASE}/simulations/${simId}/reset`, { method: 'POST' });
}

export interface ParsedMetrics {
  packetsTotal: number;
  packetsDropped: number;
  eventsProcessed: number;
  queueDepth: number;
  routingLatencyMs: number;
  ticksTotal: number;
}

export function parsePrometheusMetrics(text: string): ParsedMetrics {
  const gauges: Record<string, number> = {};
  const counters: Record<string, number> = {};
  let routingSum = 0;
  let routingCount = 0;
  let tickSum = 0;
  let tickCount = 0;

  for (const line of text.split('\n')) {
    if (line.startsWith('#') || !line.trim()) continue;
    if (line.includes('_bucket{')) continue;

    const match = line.match(/^([a-z_0-9]+)(?:\{[^}]*\})?\s+([0-9.e+-]+)/);
    if (!match) continue;

    const name = match[1];
    const value = parseFloat(match[2]);

    if (name.endsWith('_sum')) {
      if (name.startsWith('sim_routing_duration_seconds'))
        routingSum = value;
      else if (name.startsWith('sim_tick_duration_seconds'))
        tickSum = value;
    } else if (name.endsWith('_count')) {
      if (name.startsWith('sim_routing_duration_seconds'))
        routingCount = value;
      else if (name.startsWith('sim_tick_duration_seconds'))
        tickCount = value;
    } else if (
      name.includes('total') ||
      name.includes('dropped') ||
      name.includes('processed')
    ) {
      counters[name] = value;
    } else {
      gauges[name] = value;
    }
  }

  const routingLatencyMs =
    routingCount > 0 ? (routingSum / routingCount) * 1000 : tickCount > 0 ? (tickSum / tickCount) * 1000 : 0;

  return {
    packetsTotal: counters['sim_packets_total'] ?? 0,
    packetsDropped: counters['sim_packets_dropped_total'] ?? 0,
    eventsProcessed: counters['sim_events_processed_total'] ?? 0,
    queueDepth: gauges['sim_queue_depth'] ?? 0,
    routingLatencyMs,
    ticksTotal: counters['sim_ticks_total'] ?? 0,
  };
}
