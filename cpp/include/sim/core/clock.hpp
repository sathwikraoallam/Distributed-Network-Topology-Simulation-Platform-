#pragma once

#include "sim/types.hpp"

#include <chrono>
#include <cstdint>

namespace sim::core {

class SimulationClock {
public:
    explicit SimulationClock(SimMode mode = SimMode::Deterministic, double tick_rate_hz = 100.0);

    SimTime now() const;
    SimTime tick() const { return tick_ns_; }
    void advance(SimTime delta_ns);
    void set_time(SimTime t);
    void reset();

    SimMode mode() const { return mode_; }
    double tick_rate_hz() const { return tick_rate_hz_; }

    // Real-time mode: sleep until next tick boundary
    void wait_for_next_tick();

private:
    SimMode mode_;
    double tick_rate_hz_;
    SimTime sim_time_ns_{0};
    SimTime tick_ns_;
    std::chrono::steady_clock::time_point wall_start_;
};

} // namespace sim::core
