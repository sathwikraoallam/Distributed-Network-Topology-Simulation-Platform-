#pragma once

#include "sim/events/event.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>

namespace sim::events {

enum class QueuePolicy { Block, DropLowPriority, DropOldest };

class EventQueue {
public:
    explicit EventQueue(std::size_t max_size = 10000,
                        QueuePolicy policy = QueuePolicy::Block);

    bool push(Event event);
    std::optional<Event> try_pop();
    std::optional<Event> pop_wait(std::chrono::milliseconds timeout);

    std::size_t size() const;
    bool empty() const;
    std::size_t dropped_count() const { return dropped_.load(); }
    void shutdown();
    void clear();
    bool is_shutdown() const { return shutdown_.load(); }

private:
    std::size_t max_size_;
    QueuePolicy policy_;
    mutable std::mutex mutex_;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::deque<Event> queue_;
    std::atomic<bool> shutdown_{false};
    std::atomic<std::size_t> dropped_{0};

    bool should_drop_incoming(const Event& event) const;
    void evict_one();
};

} // namespace sim::events
