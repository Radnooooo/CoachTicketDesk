// Validate the entire persisted graph, including historical tickets and cross-order seat conflicts.
#include "desk.hpp"
#include <algorithm>
#include <cctype>
#include <set>
#include <tuple>

namespace coach {
void require(bool ok, const std::string& message) {
    if (!ok) throw Error(message);
}

namespace {
template<class T, class Match>
const T& lookup(const std::vector<T>& items, Match match, const char* kind) {
    auto it = std::find_if(items.begin(), items.end(), match);
    if (it == items.end()) throw Error(std::string("Unknown ") + kind + ".");
    return *it;
}
bool validCode(const std::string& code) {
    return !code.empty() && code.size() <= 12 &&
           std::all_of(code.begin(), code.end(), [](unsigned char c) {
               return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
           }) && code.front() != '-';
}
bool validLabel(const std::string& name) {
    return !name.empty() && name.size() <= 96 && name.front() != ' ' && name.back() != ' ' &&
           std::none_of(name.begin(), name.end(), [](unsigned char c) {
               return c < 32 || c == 127;
           });
}
std::string folded(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
} // namespace

const Route& State::route(const std::string& code) const {
    return lookup(routes, [&](const Route& r){ return r.code == code; }, "route");
}
const Shift& State::shift(int id) const {
    auto it=std::lower_bound(shifts.begin(),shifts.end(),id,[](const Shift& s,int key){return s.id<key;});
    require(it!=shifts.end() && it->id==id,"Unknown service.");
    return *it;
}
const Order& State::order(int id) const {
    auto it=std::lower_bound(orders.begin(),orders.end(),id,[](const Order& o,int key){return o.id<key;});
    require(it!=orders.end() && it->id==id,"Unknown booking.");
    return *it;
}
const std::vector<Stop>& State::stops(int id) const { return route(shift(id).route).stops; }
Minute State::depart(const Leg& l) const { return shift(l.shift).expected() + stops(l.shift).at(l.from).departure; }
Minute State::arrive(const Leg& l) const { return shift(l.shift).expected() + stops(l.shift).at(l.to).arrival; }
int State::fare(const Trip& trip) const {
    int total = 0;
    for (const auto& leg : trip) {
        const auto& line = stops(leg.shift);
        total += line.at(leg.to).fare - line.at(leg.from).fare;
    }
    return total;
}

static void validateTrip(const State& s, const Trip& trip, Minute now, int party, bool historical,bool recorded=true) {
    // A late coach must not retroactively invalidate the sale or make the
    // complete data file unreadable. New commands always use the live clock.
    auto drift=[&](const Leg& l){return recorded?l.bookedDelay-s.shift(l.shift).delay:0;};
    require(party >= 1 && party <= maxParty, "Choose between 1 and 8 passengers.");
    require(trip.size() == 1 || trip.size() == 2, "Choose a direct journey or one change.");
    for (const auto& leg : trip) {
        const auto& line = s.stops(leg.shift);
        require(leg.from >= 0 && leg.to > leg.from && leg.to < int(line.size()),
                "Choose two stops in travel order.");
        require(historical || !s.shift(leg.shift).cancelled, "This service was cancelled.");
        require(leg.bookedDelay>=0 && leg.bookedDelay<=720,"Invalid original departure.");
        require(s.depart(leg)+drift(leg) > now, "This shift has departed");
        require(s.shift(leg.shift).capacity >= party, "The group exceeds coach capacity.");
    }
    const auto& a = trip.front();
    const auto& b = trip.back();
    require(s.stops(a.shift)[a.from].station != s.stops(b.shift)[b.to].station,
            "Choose a different destination.");
    if (trip.size() == 2) {
        const auto gap = s.depart(b)+drift(b)-s.arrive(a)-drift(a);
        require(a.shift != b.shift && s.stops(a.shift)[a.to].station == s.stops(b.shift)[b.from].station,
                "The services must connect at the same station.");
        require(gap >= minChange && gap <= maxChange, "Allow 20 to 180 minutes for a change.");
    }
}

void checkTrip(const State& s, const Trip& trip, Minute now, int party) {
    validateTrip(s,trip,now,party,false,false);
}

void State::validate() const {
    std::set<std::string> names, codes;
    for (const auto& station : stations) {
        require(validLabel(station), "Enter a station name of up to 96 UTF-8 bytes.");
        require(names.insert(folded(station)).second, "This station already exists.");
    }
    for (const auto& r : routes) {
        require(validCode(r.code), "Use 1–12 uppercase letters, numbers or hyphens for the route.");
        require(codes.insert(r.code).second, "This route code already exists.");
        require(r.stops.size() >= 2 && r.stops.size() <= 30, "A route needs 2 to 30 stops.");
        int lastDeparture = -1, lastFare = -1;
        std::set<std::string> visited;
        for (const auto& stop : r.stops) {
            require(std::find(stations.begin(), stations.end(), stop.station) != stations.end(),
                    "Select an existing station.");
            require(visited.insert(stop.station).second, "A route cannot repeat a station.");
            require(stop.arrival > lastDeparture && stop.departure >= stop.arrival &&
                    stop.departure <= 2880, "Check stop times. Each arrival must follow the last departure.");
            require(stop.fare > lastFare && stop.fare <= 1000000, "Cumulative fares must increase at each stop.");
            lastDeparture = stop.departure;
            lastFare = stop.fare;
        }
        const auto& first = r.stops.front();
        require(first.arrival == 0 && first.departure == 0 && first.fare == 0,
                "The first stop must start at minute 0 with zero fare.");
    }
    std::set<std::pair<std::string, Minute>> timetable;
    int lastId = 0;
    for (const auto& service : shifts) {
        require(service.id > lastId && service.id <= 100000000, "Invalid or duplicate service ID.");
        lastId = service.id;
        require(validCode(service.number), "Use 1–12 uppercase letters, numbers or hyphens for the service.");
        require(service.delay>=0 && service.delay<=720,"Choose a delay from 0 to 720 minutes.");
        require(service.start > 0 && service.start < 100000000, "Invalid departure date.");
        require(timetable.emplace(service.number, service.start / day).second,
                "This service number already runs on this date.");
        require(codes.count(service.route), "Select an existing route.");
        require(service.capacity >= 1 && service.capacity <= maxSeats, "Capacity must be 1 to 80.");
    }
    lastId = 0;
    // An A-to-B and a B-to-C ticket may reuse one seat. Only the same
    // (service, traversed segment, seat) may never be sold twice.
    std::set<std::tuple<int,int,int>> occupied;
    std::set<std::tuple<int,int,int,std::string,std::string>> queued;
    std::set<int> replacements;
    for (const auto& o : orders) {
        require(o.id > lastId && o.id <= 100000000, "Invalid or duplicate order ID.");
        lastId = o.id;
        require(o.status>=Status::Confirmed && o.status<=Status::Voided,"Unknown order state.");
        require(o.owner.empty() || validLabel(o.owner), "Invalid owner.");
        require(validLabel(o.name), "Enter a passenger name of up to 96 UTF-8 bytes.");
        require(o.created > 0, "Invalid order time.");
        const bool historical = !o.occupied() && o.status!=Status::Waiting;
        validateTrip(*this, o.trip, o.created, o.party, historical);
        const bool standby = o.status == Status::Waiting || o.status == Status::Withdrawn || o.status == Status::Closed;
        if (o.status==Status::Disrupted || o.status==Status::Closed)
            require(std::any_of(o.trip.begin(),o.trip.end(),[&](const Leg& l){return shift(l.shift).cancelled;}),
                    "A disrupted booking must reference a cancelled service.");
        if (o.status==Status::Rebooked) {
            const auto& next = order(o.replacement);
            const auto people=o.travelling();
            require(!people.empty() && next.id>o.id && next.party==int(people.size()) && next.name==people.front().name &&
                    next.owner==o.owner && !next.trip.empty() && next.riders.size()==people.size() &&
                    std::equal(people.begin(),people.end(),next.riders.begin(),[](const Rider& a,const Rider& b){
                        return a.name==b.name && a.type==b.type;
                    }) &&
                    (next.status==Status::Confirmed || next.status==Status::Refunded ||
                     next.status==Status::Rebooked || next.status==Status::Disrupted) &&
                    replacements.insert(next.id).second, "Invalid replacement order.");
            validateTrip(*this,next.trip,next.created,next.party,true);
            require(sameEndpoints(*this,o.trip,next.trip),"A replacement must preserve the original journey.");
        } else require(o.replacement==0, "Unexpected replacement reference.");
        require(!standby || (o.trip.size() == 1 && !o.promoted), "Invalid waitlist record.");
        for (const auto& l : o.trip) {
            require(int(l.seats.size()) == (standby ? 0 : o.party), "Incorrect number of seats.");
            std::set<int> distinct;
            require(o.riders.size()==size_t(o.party),"Invalid traveller count.");
            for (size_t index=0;index<l.seats.size();++index) {
                const int seat=l.seats[index];
                require(seat >= 1 && seat <= shift(l.shift).capacity && distinct.insert(seat).second,
                        "Invalid or duplicate seat.");
                if (o.occupied() && !o.riders[index].refunded) {
                    for (int i = l.from; i < l.to; ++i)
                        require(occupied.emplace(l.shift, i, seat).second, "Seat conflict on this segment.");
                }
            }
            if (o.status == Status::Waiting)
                require(queued.emplace(l.shift,l.from,l.to,folded(o.name),o.owner).second,
                        "This passenger is already waiting for this journey.");
        }
    }
    // Validate links only after checking both directions' stop and seat bounds.
    for(const auto& o:orders) {
        require(o.partner || !o.inbound,"Unpaired return direction.");
        if(!o.partner)continue;
        const auto& back=order(o.partner);
        require(back.partner==o.id && back.inbound!=o.inbound && o.owner==back.owner &&
                (o.status==Status::Pending)==(back.status==Status::Pending) && o.holdUntil==back.holdUntil,
                "Inconsistent linked booking.");
        require(o.status==Status::Pending || o.status==Status::Confirmed || o.status==Status::Disrupted ||
                o.status==Status::Refunded || o.status==Status::Voided,"Unexpected linked ticket state.");
        const auto& a=o.trip.front();const auto& b=back.trip.back();
        require(stops(a.shift)[a.from].station==stops(b.shift)[b.to].station,
                "A return trip must reverse the stations.");
        if(o.status==Status::Pending) {
            require(o.party==back.party && o.created==back.created && fitsPartner(*this,o,o.trip),
                    "Return seats must be held together and in travel order.");
            for(int i=0;i<o.party;++i)require(o.riders[i].name==back.riders[i].name && o.riders[i].type==back.riders[i].type,
                  "Return passengers must match.");
        }
    }
    validateSales(*this);
}
} // namespace coach
