#include "sim/events/replay.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace sim::events {

EventRecorder::EventRecorder(std::string output_path) : output_path_(std::move(output_path)) {
    stream_.open(output_path_, std::ios::out | std::ios::trunc);
    if (!stream_.is_open())
        throw std::runtime_error("Cannot open replay file: " + output_path_);
    stream_ << "[\n";
}

void EventRecorder::record(const Event& event) {
    std::lock_guard lock(mutex_);
    buffer_.push_back(event);

    nlohmann::json j;
    j["id"] = event.id;
    j["type"] = to_string(event.type);
    j["timestamp_ns"] = event.timestamp_ns;
    j["priority"] = static_cast<int>(event.priority);

    if (!buffer_.empty() && buffer_.size() > 1)
        stream_ << ",\n";
    stream_ << j.dump(2);
    stream_.flush();
}

void EventRecorder::flush() {
    std::lock_guard lock(mutex_);
    stream_ << "\n]\n";
    stream_.flush();
}

std::size_t EventRecorder::count() const {
    std::lock_guard lock(mutex_);
    return buffer_.size();
}

std::vector<Event> EventReplayer::load(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open())
        throw std::runtime_error("Cannot open replay file: " + path);

    auto j = nlohmann::json::parse(file);
    std::vector<Event> events;
    for (const auto& item : j) {
        Event ev;
        ev.id = item.value("id", 0ULL);
        ev.timestamp_ns = item.value("timestamp_ns", 0ULL);
        ev.priority = static_cast<EventPriority>(item.value("priority", 1));
        std::string type_str = item.value("type", "custom");
        if (type_str == "node_failure")
            ev.type = EventType::NodeFailure;
        else if (type_str == "link_failure")
            ev.type = EventType::LinkFailure;
        else if (type_str == "traffic_spike")
            ev.type = EventType::TrafficSpike;
        else if (type_str == "packet_flow")
            ev.type = EventType::PacketFlow;
        events.push_back(std::move(ev));
    }
    std::sort(events.begin(), events.end(),
              [](const Event& a, const Event& b) { return a.timestamp_ns < b.timestamp_ns; });
    return events;
}

void EventReplayer::load_events(std::vector<Event> events) {
    events_ = std::move(events);
    cursor_ = 0;
}

std::vector<Event> EventReplayer::next_batch(SimTime until_ns) {
    std::vector<Event> batch;
    while (cursor_ < events_.size() && events_[cursor_].timestamp_ns <= until_ns) {
        batch.push_back(events_[cursor_++]);
    }
    return batch;
}

void EventReplayer::reset() { cursor_ = 0; }

bool EventReplayer::exhausted() const { return cursor_ >= events_.size(); }

} // namespace sim::events
