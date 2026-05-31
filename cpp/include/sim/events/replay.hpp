#pragma once

#include "sim/events/event.hpp"

#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace sim::events {

class EventRecorder {
public:
    explicit EventRecorder(std::string output_path);

    void record(const Event& event);
    void flush();
    std::size_t count() const;

private:
    std::string output_path_;
    mutable std::mutex mutex_;
    std::vector<Event> buffer_;
    std::ofstream stream_;
};

class EventReplayer {
public:
    static std::vector<Event> load(const std::string& path);

    void load_events(std::vector<Event> events);
    std::vector<Event> next_batch(SimTime until_ns);
    void reset();
    bool exhausted() const;

private:
    std::vector<Event> events_;
    std::size_t cursor_{0};
};

} // namespace sim::events
