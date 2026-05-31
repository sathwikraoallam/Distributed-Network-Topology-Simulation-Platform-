import { useEffect, useRef } from 'react';
import cytoscape, { Core } from 'cytoscape';
import type { Topology } from './api';

interface Props {
  topology: Topology | null;
}

function nodeColor(state?: string, active?: boolean): string {
  if (state === 'failed' || active === false) return '#ef4444';
  if (state === 'recovering') return '#f59e0b';
  return '#22c55e';
}

function edgeColor(state?: string, queueDepth?: number): string {
  if (state === 'failed') return '#ef4444';
  if (state === 'congested' || (queueDepth && queueDepth > 50)) return '#f97316';
  return '#64748b';
}

export default function TopologyGraph({ topology }: Props) {
  const containerRef = useRef<HTMLDivElement>(null);
  const cyRef = useRef<Core | null>(null);

  useEffect(() => {
    if (!containerRef.current) return;

    if (!cyRef.current) {
      cyRef.current = cytoscape({
        container: containerRef.current,
        style: [
          {
            selector: 'node',
            style: {
              'background-color': 'data(color)',
              label: 'data(label)',
              'text-valign': 'center',
              'text-halign': 'center',
              color: '#f8fafc',
              'font-size': '10px',
              width: 36,
              height: 36,
            },
          },
          {
            selector: 'edge',
            style: {
              width: 'data(width)',
              'line-color': 'data(color)',
              'target-arrow-color': 'data(color)',
              'target-arrow-shape': 'triangle',
              'curve-style': 'bezier',
              label: 'data(label)',
              'font-size': '8px',
              color: '#94a3b8',
            },
          },
        ],
        layout: { name: 'cose', animate: true, padding: 40 },
      });
    }

    if (!topology) return;

    const elements = [
      ...topology.nodes.map((n) => ({
        data: {
          id: String(n.id),
          label: n.name || `n${n.id}`,
          color: nodeColor(n.state, n.active),
        },
      })),
      ...topology.edges.map((e) => ({
        data: {
          id: `e${e.id}`,
          source: String(e.src),
          target: String(e.dst),
          label: e.latency_ms ? `${e.latency_ms}ms` : '',
          color: edgeColor(e.state, e.queue_depth),
          width: Math.max(1, Math.min(6, (e.bandwidth_mbps ?? 100) / 500)),
        },
      })),
    ];

    cyRef.current!.elements().remove();
    cyRef.current!.add(elements);
    cyRef.current!.layout({ name: 'cose', animate: true, padding: 40 }).run();

    return () => {};
  }, [topology]);

  useEffect(() => {
    return () => {
      cyRef.current?.destroy();
      cyRef.current = null;
    };
  }, []);

  return <div ref={containerRef} className="topology-graph" />;
}
