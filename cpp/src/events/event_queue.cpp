#include "sim/events/event_queue.hpp"

namespace sim::events {

EventQueue::EventQueue(std::size_t max_size, QueuePolicy policy)
    : max_size_(max_size), policy_(policy) {}

bool EventQueue::push(Event event) {
    std::unique_lock lock(mutex_);
    if (shutdown_.load())
        return false;

    if (queue_.size() >= max_size_) {
        switch (policy_) {
        case QueuePolicy::Block:
            not_full_.wait(lock, [this] { return queue_.size() < max_size_ || shutdown_.load(); });
            if (shutdown_.load())
                return false;
            break;
        case QueuePolicy::DropLowPriority:
            if (should_drop_incoming(event)) {
                ++dropped_;
                return false;
            }
            evict_one();
            break;
        case QueuePolicy::DropOldest:
            evict_one();
            break;
        }
    }

    queue_.push_back(std::move(event));
    not_empty_.notify_one();
    return true;
}

std::optional<Event> EventQueue::try_pop() {
    std::lock_guard lock(mutex_);
    if (queue_.empty())
        return std::nullopt;
    Event event = std::move(queue_.front());
    queue_.pop_front();
    not_full_.notify_one();
    return event;
}

std::optional<Event> EventQueue::pop_wait(std::chrono::milliseconds timeout) {
    std::unique_lock lock(mutex_);
    if (!not_empty_.wait_for(lock, timeout,
                             [this] { return !queue_.empty() || shutdown_.load(); })) {
        return std::nullopt;
    }
    if (queue_.empty())
        return std::nullopt;
    Event event = std::move(queue_.front());
    queue_.pop_front();
    not_full_.notify_one();
    return event;
}

std::size_t EventQueue::size() const {
    std::lock_guard lock(mutex_);
    return queue_.size();
}

bool EventQueue::empty() const {
    std::lock_guard lock(mutex_);
    return queue_.empty();
}

void EventQueue::shutdown() {
    shutdown_.store(true);
    not_empty_.notify_all();
    not_full_.notify_all();
}

bool EventQueue::should_drop_incoming(const Event& event) const {
    if (queue_.empty())
        return false;
    return static_cast<int>(event.priority) <= static_cast<int>(EventPriority::Low);
}

void EventQueue::evict_one() {
    if (queue_.empty())
        return;
    queue_.pop_front();
    ++dropped_;
}

void EventQueue::clear() {
    std::lock_guard lock(mutex_);
    queue_.clear();
    shutdown_.store(false);
    dropped_.store(0);
}

} // namespace sim::events
