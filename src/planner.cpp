// Find direct and one-change journeys using segment availability at the passenger boarding stop.
#include "desk.hpp"
#include <algorithm>
#include <map>
#include <tuple>

namespace coach {
bool overlaps(const Leg& a, const Leg& b) {
    return a.shift == b.shift && a.from < b.to && b.from < a.to;
}

namespace {
// A hold blocks a seat but is not a sale. Adjacent journeys can reuse that
// seat, so summing all tickets on a coach would overstate its busiest load.
std::vector<SeatLoad> sections(const State& state,int shiftId) {
    std::vector<SeatLoad> result(state.stops(shiftId).size()-1);
    for(const auto& order:state.orders) {
        if(!order.occupied())continue;
        for(const auto& l:order.trip)if(l.shift==shiftId) {
            const int people=order.activeCount();
            for(int i=l.from;i<l.to;++i) {
                auto& load=result.at(i);
                load.occupied+=people;
                if(order.status==Status::Confirmed)load.sold+=people;
            }
        }
    }
    return result;
}
} // namespace
SeatLoad peakLoad(const State& state,int shiftId) {
    SeatLoad peak;
    for(const auto& part:sections(state,shiftId)) {
        peak.sold=std::max(peak.sold,part.sold);
        peak.occupied=std::max(peak.occupied,part.occupied);
    }
    return peak;
}
int booked(const State& state,int shiftId,int segment) {
    auto parts=sections(state,shiftId);
    require(segment>=0 && segment<int(parts.size()),"Invalid route section.");
    return parts[segment].sold;
}

std::string statusText(const Shift& s, Minute now) {
    if (s.cancelled) return "Cancelled";
    if(s.expected()<=now)return "This shift has departed";
    return s.delay?"Delayed +"+std::to_string(s.delay)+" min":"Scheduled";
}

std::vector<int> available(const State& state, const Leg& request, Strategy strategy) {
    if (state.shift(request.shift).cancelled) return {};
    const int end = int(state.stops(request.shift).size()) - 1;
    require(request.from >= 0 && request.from < request.to && request.to <= end, "Invalid journey segment.");
    const int capacity = state.shift(request.shift).capacity;
    // Bound each seat's free run by the nearest assigned segments on either side.
    std::vector<int> left(capacity + 1), right(capacity + 1, end);
    std::vector<bool> taken(capacity + 1);
    for (const auto& order : state.orders) {
        if (!order.occupied()) continue;
        for (const auto& other : order.trip) {
            if (other.shift != request.shift) continue;
            for (size_t i=0;i<other.seats.size();++i) {
                if(i<order.riders.size() && order.riders[i].refunded)continue;
                const int seat=other.seats[i];
                if (overlaps(other, request)) taken[seat] = true;
                else if (other.to <= request.from) left[seat] = std::max(left[seat], other.to);
                else right[seat] = std::min(right[seat], other.from);
            }
        }
    }
    std::vector<int> seats;
    for (int i = 1; i <= capacity; ++i) if (!taken[i]) seats.push_back(i);
    if (strategy == Strategy::FirstFit) return seats;
    auto score = [&](int seat) {
        const int before = request.from - left[seat], after = right[seat] - request.to;
        // Prefer to leave one continuous interval, then preserve long free runs.
        const int pieces = strategy == Strategy::LowFragmentation ? (before > 0) + (after > 0) : 0;
        return std::make_tuple(pieces, before + after, seat);
    };
    std::sort(seats.begin(), seats.end(), [&](int a, int b){ return score(a) < score(b); });
    return seats;
}

Results search(const State& s, const Query& q, Minute now) {
    require(q.from != q.to, "Choose a different destination.");
    require(q.earliest < q.until, "Choose a valid departure window.");
    require(q.party >= 1 && q.party <= maxParty, "Choose between 1 and 8 passengers.");
    for (const auto& station : {q.from, q.to})
        require(std::find(s.stations.begin(), s.stations.end(), station) != s.stations.end(),
                "Choose a station from the list.");
    std::vector<Leg> first;
    std::map<std::string, Trip> finalLegs;
    Results results;
    for (const auto& service : s.shifts) {
        if (service.cancelled || service.capacity < q.party) continue;
        const auto& stops = s.stops(service.id);
        for (int i = 0; i + 1 < int(stops.size()); ++i) {
            const auto time = service.expected() + stops[i].departure;
            if (time <= now || time < q.earliest) continue;
            for (int j = i + 1; j < int(stops.size()); ++j) {
                const bool start = stops[i].station == q.from && time < q.until;
                const bool finish = stops[j].station == q.to;
                if (!start && !finish) continue;
                const Leg leg{service.id, i, j, {}};
                const bool fits = int(available(s, leg).size()) >= q.party;
                if (start && finish) {
                    (fits ? results.journeys : results.standby).push_back({leg});
                } else if (fits && start) first.push_back(leg);
                else if (fits) finalLegs[stops[i].station].push_back(leg);
            }
        }
    }
    if (!q.directOnly) for (const auto& a : first) {
        const auto& station = s.stops(a.shift)[a.to].station;
        for (const auto& b : finalLegs[station]) {
            const Minute gap = s.depart(b) - s.arrive(a);
            if (a.shift != b.shift && gap >= minChange && gap <= maxChange)
                results.journeys.push_back({a,b});
        }
    }
    auto rank = [&](const Trip& t) {
        const auto arrival = s.arrive(t.back());
        const Minute primary = q.sort == Sort::Cheapest ? s.fare(t) :
                               q.sort == Sort::FewestChanges ? Minute(t.size()) : arrival;
        return std::make_tuple(primary, arrival, t.size(), s.fare(t), s.depart(t.front()));
    };
    auto compare = [&](const Trip& a, const Trip& b){ return rank(a) < rank(b); };
    std::stable_sort(results.journeys.begin(), results.journeys.end(), compare);
    std::stable_sort(results.standby.begin(), results.standby.end(), compare);
    return results;
}
} // namespace coach
