#include "sim/core/clock.hpp"

#include <thread>

namespace sim::core {

SimulationClock::SimulationClock(SimMode mode, double tick_rate_hz)
    : mode_(mode), tick_rate_hz_(tick_rate_hz),
      tick_ns_(static_cast<SimTime>(1'000'000'000.0 / tick_rate_hz)),
      wall_start_(std::chrono::steady_clock::now()) {}

SimTime SimulationClock::now() const {
    if (mode_ == SimMode::RealTime) {
        auto elapsed = std::chrono::steady_clock::now() - wall_start_;
        return static_cast<SimTime>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
    }
    return sim_time_ns_;
}

void SimulationClock::advance(SimTime delta_ns) {
    if (mode_ == SimMode::Deterministic) {
        sim_time_ns_ += delta_ns;
    }
}

void SimulationClock::set_time(SimTime t) { sim_time_ns_ = t; }

void SimulationClock::reset() {
    sim_time_ns_ = 0;
    wall_start_ = std::chrono::steady_clock::now();
}

void SimulationClock::wait_for_next_tick() {
    if (mode_ != SimMode::RealTime)
        return;
    auto target = wall_start_ +
                  std::chrono::nanoseconds(sim_time_ns_ + tick_ns_);
    auto now = std::chrono::steady_clock::now();
    if (target > now) {
        std::this_thread::sleep_until(target);
    }
    sim_time_ns_ += tick_ns_;
}

} // namespace sim::core
