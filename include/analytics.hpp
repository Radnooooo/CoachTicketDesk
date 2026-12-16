// Read-only projections of inventory, waiting groups and fare totals, with no UI dependencies.
#pragma once
#include "desk.hpp"

namespace coach {
struct ServiceLoad {
    int shift = 0;
    std::vector<int> segments;
    int peak = 0, through = 0, boardings = 0, waiting = 0, groups = 0;
    std::int64_t revenue = 0;
};
struct DailyReport {
    std::vector<ServiceLoad> services;
    std::int64_t boardings = 0, waiting = 0, groups = 0, revenue = 0;
    std::int64_t occupied = 0, offered = 0;
    double utilization() const { return offered ? 100.0*double(occupied)/double(offered) : 0.0; }
};
DailyReport report(const State& state, Minute date, Minute now);
int queuePosition(const State& state, const Order& order, Minute now);
} // namespace coach
