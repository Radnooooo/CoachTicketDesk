// Calculate the effect of a cancellation before the manager confirms it.
#include "desk.hpp"
#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace coach {
Impact impact(const State& s, int shiftId, Minute now) {
    const auto& service = s.shift(shiftId);
    require(!service.cancelled,"Service already cancelled.");
    require(service.start>now,"This shift has departed");
    Impact result;
    for (const auto& o : s.orders) {
        const auto uses = [=](const Leg& l){return l.shift==shiftId;};
        if (std::none_of(o.trip.begin(),o.trip.end(),uses)) continue;
        if (o.status==Status::Confirmed) {
            require(!o.scanned(),"Checked-in passengers are already boarding. Cancellation is blocked.");
            require(s.depart(o.trip.front())>now,"A connecting passenger is already travelling. This service cannot be cancelled.");
            result.bookings++;
            result.travellers+=o.party;
        } else if(o.status==Status::Pending) {++result.held;}
        else if (o.status==Status::Waiting) {
            result.groups++;
            result.waiting+=o.party;
        }
    }
    return result;
}

bool sameEndpoints(const State& s, const Trip& a, const Trip& b) {
    const auto origin = [&](const Trip& t){ return s.stops(t.front().shift).at(t.front().from).station; };
    const auto terminal = [&](const Trip& t){ return s.stops(t.back().shift).at(t.back().to).station; };
    return origin(a)==origin(b) && terminal(a)==terminal(b);
}

std::vector<Trip> alternatives(const State& s, int orderId, Minute now) {
    const auto& original = s.order(orderId);
    require(original.status==Status::Disrupted,"No replacement is needed.");
    const auto& a = original.trip.front();
    const auto& b = original.trip.back();
    const auto target = s.depart(a);
    const auto start = (std::max(target,now)/day)*day;
    Query q{s.stops(a.shift)[a.from].station,s.stops(b.shift)[b.to].station,start,start+2*day,original.party};
    auto options = search(s,q,now).journeys;
    auto score = [&](const Trip& t) {
        return std::make_tuple(std::abs(s.depart(t.front())-target),s.arrive(t.back()),s.fare(t));
    };
    std::stable_sort(options.begin(),options.end(),[&](const Trip& x, const Trip& y){ return score(x)<score(y); });
    return options;
}
} // namespace coach
