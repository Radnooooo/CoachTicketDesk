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
struct PeriodDay {
    Minute date=0;
    std::int64_t offered=0, occupied=0, fares=0, active=0, refunded=0, due=0, missed=0;
    std::int64_t collected=0, returned=0;
};
struct RouteTotal {
    std::string route;
    std::int64_t boardings=0, fares=0;
};
struct PeriodReport {
    std::vector<PeriodDay> days;
    std::vector<RouteTotal> routes;
    PeriodDay total;
};
// Operating days follow coach starts. Money movements follow event dates.
PeriodReport periodReport(const State&,Minute first,Minute last,Minute now);
struct Takings {
    std::string actor;
    Method method=Method::None;
    std::int64_t in=0,out=0;
};
std::vector<Takings> reconcile(const std::vector<Log>& entries);
} // namespace coach
