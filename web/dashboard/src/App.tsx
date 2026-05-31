import { useCallback, useEffect, useState } from 'react';
import TopologyGraph from './TopologyGraph';
import MetricsChart from './MetricsChart';
import EventTimeline, { TimelineEvent } from './EventTimeline';
import {
  createSimulation,
  getTopology,
  getMetrics,
  injectEvent,
  pauseSimulation,
  resumeSimulation,
  stopSimulation,
  resetSimulation,
  parsePrometheusMetrics,
  Topology,
} from './api';

const TOPOLOGY_PATH = 'examples/topologies/small_datacenter.json';
const SCENARIO_PATH = 'configs/scenarios/link_failure.yaml';

export default function App() {
  const [simId, setSimId] = useState<string | null>(null);
  const [topology, setTopology] = useState<Topology | null>(null);
  const [running, setRunning] = useState(false);
  const [paused, setPaused] = useState(false);
  const [metricsHistory, setMetricsHistory] = useState<
    {
      time: number;
      latency: number;
      throughput: number;
      queueDepth: number;
      dropped: number;
      events: number;
    }[]
  >([]);
  const [events, setEvents] = useState<TimelineEvent[]>([]);
  const [error, setError] = useState<string | null>(null);
  const [elapsed, setElapsed] = useState(0);

  const startSim = useCallback(async () => {
    try {
      setError(null);
      const result = await createSimulation(
        TOPOLOGY_PATH,
        { routing_algorithm: 'congestion_aware' },
        SCENARIO_PATH
      );
      setSimId(result.simulation_id);
      setRunning(true);
      setPaused(false);
      setElapsed(0);
      setMetricsHistory([]);
      setEvents([]);
      addEvent('start', 'Simulation started with link_failure scenario');
    } catch (e) {
      setError(String(e));
    }
  }, []);

  const addEvent = (type: string, description: string) => {
    setEvents((prev) => [
      { id: prev.length + 1, time: elapsed, type, description },
      ...prev.slice(0, 49),
    ]);
  };

  useEffect(() => {
    if (!simId || !running || paused) return;

    let tick = 0;
    const interval = setInterval(async () => {
      try {
        tick += 2;
        const topo = await getTopology(simId);
        setTopology(topo);

        // Periodic traffic keeps metrics moving between scenario events
        if (tick % 6 === 0) {
          await injectEvent(simId, {
            type: 'packet_flow',
            payload: { source: 0, destination: 5, packet_count: 20, priority: 0 },
          });
        }

        const promText = await getMetrics(simId);
        const m = parsePrometheusMetrics(promText);
        setElapsed(tick);
        setMetricsHistory((prev) => [
          ...prev.slice(-29),
          {
            time: tick,
            latency: m.routingLatencyMs,
            throughput: m.packetsTotal,
            queueDepth: m.queueDepth,
            dropped: m.packetsDropped,
            events: m.eventsProcessed,
          },
        ]);
      } catch (e) {
        console.warn('poll error', e);
      }
    }, 2000);

    return () => clearInterval(interval);
  }, [simId, running, paused]);

  const handlePause = async () => {
    if (!simId) return;
    await pauseSimulation(simId);
    setPaused(true);
    addEvent('pause', 'Simulation paused');
  };

  const handleResume = async () => {
    if (!simId) return;
    await resumeSimulation(simId);
    setPaused(false);
    addEvent('resume', 'Simulation resumed');
  };

  const handleStop = async () => {
    if (!simId) return;
    await stopSimulation(simId);
    setRunning(false);
    setSimId(null);
    addEvent('stop', 'Simulation stopped');
  };

  const handleReset = async () => {
    if (!simId) return;
    await resetSimulation(simId);
    setMetricsHistory([]);
    setEvents([]);
    setElapsed(0);
    addEvent('reset', 'Simulation reset');
  };

  return (
    <div className="app">
      <header className="header">
        <h1>Network Topology Simulation</h1>
        <div className="controls">
          {!running ? (
            <button className="btn primary" onClick={startSim}>
              Start
            </button>
          ) : (
            <>
              {!paused ? (
                <button className="btn" onClick={handlePause}>
                  Pause
                </button>
              ) : (
                <button className="btn" onClick={handleResume}>
                  Resume
                </button>
              )}
              <button className="btn" onClick={handleReset}>
                Reset
              </button>
              <button className="btn danger" onClick={handleStop}>
                Stop
              </button>
            </>
          )}
          {simId && <span className="sim-id">ID: {simId}</span>}
          {running && (
            <span className={`status ${paused ? 'paused' : 'running'}`}>
              {paused ? 'Paused' : 'Running'}
            </span>
          )}
        </div>
      </header>

      {error && <div className="error-banner">{error}</div>}

      <main className="main-grid">
        <section className="panel topology-panel">
          <h2>Live Topology</h2>
          <TopologyGraph topology={topology} />
          <div className="legend">
            <span className="dot green" /> Active
            <span className="dot red" /> Failed
            <span className="dot orange" /> Congested
          </div>
        </section>

        <section className="panel metrics-panel">
          <h2>Metrics</h2>
          <MetricsChart data={metricsHistory} />
        </section>

        <section className="panel events-panel">
          <EventTimeline events={events} />
        </section>
      </main>
    </div>
  );
}
