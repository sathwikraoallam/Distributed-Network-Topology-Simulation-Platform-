import {
  LineChart,
  Line,
  XAxis,
  YAxis,
  CartesianGrid,
  Tooltip,
  ResponsiveContainer,
  Legend,
} from 'recharts';

interface DataPoint {
  time: number;
  latency: number;
  throughput: number;
  queueDepth: number;
  dropped: number;
  events: number;
}

interface Props {
  data: DataPoint[];
}

export default function MetricsChart({ data }: Props) {
  return (
    <div className="metrics-chart">
      <ResponsiveContainer width="100%" height={220}>
        <LineChart data={data}>
          <CartesianGrid strokeDasharray="3 3" stroke="#334155" />
          <XAxis dataKey="time" stroke="#94a3b8" tickFormatter={(v) => `${v}s`} />
          <YAxis stroke="#94a3b8" />
          <Tooltip
            contentStyle={{ background: '#1e293b', border: '1px solid #334155' }}
          />
          <Legend />
          <Line type="monotone" dataKey="latency" stroke="#818cf8" dot={false} name="Latency (ms)" />
          <Line type="monotone" dataKey="throughput" stroke="#34d399" dot={false} name="Packets" />
          <Line type="monotone" dataKey="events" stroke="#a78bfa" dot={false} name="Events" />
          <Line type="monotone" dataKey="queueDepth" stroke="#fbbf24" dot={false} name="Queue depth" />
          <Line type="monotone" dataKey="dropped" stroke="#f87171" dot={false} name="Dropped" />
        </LineChart>
      </ResponsiveContainer>
    </div>
  );
}
