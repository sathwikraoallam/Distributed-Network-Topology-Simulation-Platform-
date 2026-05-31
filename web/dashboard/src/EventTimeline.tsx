export interface TimelineEvent {
  id: number;
  time: number;
  type: string;
  description: string;
}

interface Props {
  events: TimelineEvent[];
}

export default function EventTimeline({ events }: Props) {
  return (
    <div className="event-timeline">
      <h3>Event Timeline</h3>
      <div className="timeline-list">
        {events.length === 0 && <p className="muted">No events yet</p>}
        {events.map((ev) => (
          <div key={ev.id} className={`timeline-item type-${ev.type}`}>
            <span className="time">{ev.time.toFixed(1)}s</span>
            <span className="type">{ev.type}</span>
            <span className="desc">{ev.description}</span>
          </div>
        ))}
      </div>
    </div>
  );
}
