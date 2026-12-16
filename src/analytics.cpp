// Aggregate service loads by departure date. Count one boarding for each occupied coach leg.
#include "analytics.hpp"
#include <algorithm>
#include <numeric>
#include <unordered_map>

namespace coach {
DailyReport report(const State& s, Minute date, Minute now) {
    DailyReport result;
    std::unordered_map<int,size_t> byId;
    for (const auto& shift : s.shifts) {
        if (shift.cancelled || shift.start/day != date/day) continue;
        const auto segments = s.stops(shift.id).size()-1;
        byId[shift.id] = result.services.size();
        ServiceLoad load;
        load.shift = shift.id;
        load.segments.resize(segments);
        load.through = int(available(s,{shift.id,0,int(segments),{}}).size());
        result.offered += std::int64_t(segments)*shift.capacity;
        result.services.push_back(std::move(load));
    }
    for (const auto& order : s.orders) {
        for (const auto& leg : order.trip) {
            auto index = byId.find(leg.shift);
            if (index==byId.end()) continue;
            auto& load = result.services[index->second];
            if (order.status==Status::Confirmed) {
                load.boardings += order.party;
                load.revenue += s.groupFare({leg},order.riders);
                for (int i=leg.from; i<leg.to; ++i) load.segments[i]+=order.party;
            } else if (order.status==Status::Waiting && s.depart(leg)>now) {
                load.waiting += order.party;
                ++load.groups;
            }
        }
    }
    for (auto& load : result.services) {
        load.peak = *std::max_element(load.segments.begin(),load.segments.end());
        result.boardings += load.boardings;
        result.waiting += load.waiting;
        result.groups += load.groups;
        result.occupied += std::accumulate(load.segments.begin(),load.segments.end(),std::int64_t{0});
        result.revenue += load.revenue;
    }
    std::stable_sort(result.services.begin(), result.services.end(),[&](const ServiceLoad& a, const ServiceLoad& b){
        const auto& first = s.shift(a.shift);
        const auto& second = s.shift(b.shift);
        if (a.waiting!=b.waiting) return a.waiting>b.waiting;
        const int diff = a.peak*second.capacity-b.peak*first.capacity;
        return diff==0 ? first.start<second.start : diff>0;
    });
    return result;
}

int queuePosition(const State& s, const Order& target, Minute now) {
    if (target.status!=Status::Waiting || s.depart(target.trip.front())<=now) return 0;
    int position = 1;
    for (const auto& o : s.orders) {
        if (o.id>=target.id) break;
        if (o.status==Status::Waiting && s.depart(o.trip.front())>now &&
            overlaps(o.trip.front(),target.trip.front())) ++position;
    }
    return position;
}
} // namespace coach
