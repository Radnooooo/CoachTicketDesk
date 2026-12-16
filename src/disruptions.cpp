// Calculate the effect of a cancellation before the manager confirms it.
#include "desk.hpp"
#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace coach {
Impact impact(const State& s, int shiftId, Minute now) {
    const auto& service = s.shift(shiftId);
    require(!service.cancelled,"Service already cancelled.");
    require(service.expected()>now,"This shift has departed");
    Impact result;
    for (const auto& o : s.orders) {
        const auto uses = [=](const Leg& l){return l.shift==shiftId;};
        if (std::none_of(o.trip.begin(),o.trip.end(),uses)) continue;
        if (o.status==Status::Confirmed) {
            require(!o.scanned(),"Checked-in passengers are already boarding. Cancellation is blocked.");
            require(s.depart(o.trip.front())>now,"A connecting passenger is already travelling. This service cannot be cancelled.");
            result.bookings++;
            result.travellers+=o.activeCount();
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

bool atRisk(const State& s,const Order& o) {
    if(o.status!=Status::Confirmed && o.status!=Status::Pending)return false;
    return o.trip.size()==2 && s.depart(o.trip.back())-s.arrive(o.trip.front())<minChange;
}
std::vector<Trip> connections(const State& s,int id,Minute now) {
    const auto& o=s.order(id);
    require(atRisk(s,o),"No connection needs replacing.");
    const auto& first=o.trip.front();
    const auto& second=o.trip.back();
    if(s.depart(first)<=now && !o.scanned())return {};
    const auto arrival=s.arrive(first);
    const auto& stops=s.stops(second.shift);
    Query q{stops.at(second.from).station,stops.at(second.to).station,arrival+minChange,
            arrival+maxChange+1,o.activeCount(),Sort::Earliest,true};
    std::vector<Trip> result;
    const auto departures=search(s,q,now);
    for(const auto& option:departures.journeys) {
        Trip path{first,option.front()};
        if(path[0].shift!=path[1].shift && fitsPartner(s,o,path))result.push_back(path);
    }
    return result;
}

std::vector<int> Desk::delay(int id,int minutes,Minute now) {
    require(session_.manager(),"Manager access required.");
    const auto& old=state_.shift(id);
    require(!old.cancelled && old.expected()>now,"Only an active future coach may be updated.");
    require(minutes>=0 && minutes<=720 && old.start+minutes>now,"Use 0 to 720 minutes and keep the departure in the future.");
    require(old.delay!=minutes,"This is already the expected time.");
    State next=state_;
    for(auto& v:next.shifts)if(v.id==id)v.delay=minutes;
    next.log.push_back({now,session_.user,Activity::Delay,0,id,0,Method::None,
                       std::to_string(old.delay)+" to "+std::to_string(minutes)+" min"});
    std::vector<int> affected,release;
    for(const auto& o:next.orders) {
        if(!o.occupied())continue;
        const bool uses=std::any_of(o.trip.begin(),o.trip.end(),[=](const auto& leg){return leg.shift==id;});
        if(!uses)continue;
        const bool lost=atRisk(next,o) || !fitsPartner(next,o,o.trip);
        if(o.status==Status::Confirmed && lost)affected.push_back(o.id);
        // Holds carry no payment. Release an impossible connection or an
        // invalidated time limit, including any linked return reservation.
        if(o.status==Status::Pending && (lost || next.depart(o.trip.front())<o.holdUntil ||
            (o.trip.size()==2 && next.depart(o.trip[1])-next.arrive(o.trip[0])>maxChange))) {
            release.push_back(o.id);
            if(o.partner)release.push_back(o.partner);
        }
    }
    for(auto& o:next.orders)if(std::find(release.begin(),release.end(),o.id)!=release.end()) {
        o.status=Status::Voided;o.holdUntil=0;
        next.log.push_back({now,session_.user,Activity::Release,o.id,id,0,Method::None,"Timetable changed"});
    }
    promote(next,now);
    commit(std::move(next));
    return affected;
}

bool fitsPartner(const State& s,const Order& order,const Trip& trip) {
    if(!order.partner)return true;
    const auto& partner=s.order(order.partner);
    if(partner.status==Status::Refunded || partner.status==Status::Disrupted)return true;
    return order.inbound?s.arrive(partner.trip.back())<s.depart(trip.front()):
                         s.arrive(trip.back())<s.depart(partner.trip.front());
}
bool sameJourney(const Trip& a,const Trip& b) {
    return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](const Leg& x,const Leg& y){
        return x.shift==y.shift && x.from==y.from && x.to==y.to;
    });
}
bool exchangeable(const State& s,const Order& o,Minute now) {
    return !o.scanned() && (o.status==Status::Disrupted ||
        (o.status==Status::Confirmed && s.depart(o.trip.front())>now));
}
State exchangeInventory(const State& s,int orderId) {
    // A new trip may reuse an old leg that is sold out. Release the old
    // seats only inside this simulation, leaving the actual ticket valid.
    State view=s;
    for(auto& order:view.orders)if(order.id==orderId)order.status=Status::Rebooked;
    return view;
}
std::vector<Trip> alternatives(const State& s, int orderId, Minute now,Minute onDay) {
    const auto& original = s.order(orderId);
    require(exchangeable(s,original,now),"Only unused tickets can be exchanged before departure.");
    const auto& a = original.trip.front();
    const auto& b = original.trip.back();
    const auto target = s.depart(a);
    const auto start = onDay?onDay/day*day:(std::max(target,now)/day)*day;
    Query q{s.stops(a.shift)[a.from].station,s.stops(b.shift)[b.to].station,start,
            start+(onDay?day:2*day),original.activeCount()};
    auto options=search(exchangeInventory(s,orderId),q,now).journeys;
    options.erase(std::remove_if(options.begin(),options.end(),[&](const Trip& t){
        return sameJourney(original.trip,t) || !fitsPartner(s,original,t);
    }),options.end());
    auto score = [&](const Trip& t) {
        return std::make_tuple(std::abs(s.depart(t.front())-target),s.arrive(t.back()),s.fare(t));
    };
    std::stable_sort(options.begin(),options.end(),[&](const Trip& x, const Trip& y){ return score(x)<score(y); });
    return options;
}
} // namespace coach
