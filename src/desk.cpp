// Authorised changes run against a private copy and publish only after durable save.
#include "desk.hpp"
#include <algorithm>
#include <utility>

namespace coach {
namespace {
int nextOrder(const State& s) { return s.orders.empty() ? 1 : s.orders.back().id + 1; }
Order& editOrder(State& s, int id) {
    for (auto& order : s.orders) if (order.id == id) return order;
    throw Error("Booking not found.");
}

} // namespace

std::vector<int> Desk::promote(State& next, Minute now) const {
    std::vector<int> promoted;
    // Stable order IDs give FIFO among requests that can fit as a whole.
    for (auto& order : next.orders) {
        if (order.status != Status::Waiting) continue;
        auto& leg = order.trip.front();
        if (next.depart(leg) <= now) continue;
        auto seats = available(next, leg, Strategy::LowFragmentation);
        if (int(seats.size()) < order.party) continue;
        leg.seats.assign(seats.begin(), seats.begin() + order.party);
        order.status = Status::Confirmed;
        order.promoted = true;
        issuePasses(order);
        next.log.push_back({now,"system",Activity::Promotion,order.id,leg.shift,next.total(order),Method::Standby});
        promoted.push_back(order.id);
    }
    return promoted;
}
bool Desk::visible(const Order& o) const {
    return session_.staff() || (!o.owner.empty() && o.owner == session_.user);
}
const Order& Desk::view(int id) const {
    const auto& o = state_.order(id);
    require(visible(o), "This booking is not available to your account.");
    return o;
}
Desk::Desk(State state, Save save, Session session)
    : session_(std::move(session)), state_(std::move(state)), save_(std::move(save)) {
    require(!session_.user.empty() && (session_.role==Role::Manager || session_.role==Role::Clerk ||
            session_.role==Role::Passenger), "Sign in to continue.");
    state_.validate();
}
void Desk::commit(State next) {
    // No observable mutation until *all* legs validate and durable storage succeeds.
    next.validate();
    save_(next);
    state_ = std::move(next);
}
void Desk::restore(State snapshot,Minute now) {
    require(session_.manager() && !session_.practice,"A local manager is required.");
    Desk preview(std::move(snapshot),[](const State&){},session_);
    preview.expire(now);
    commit(preview.data());
}
void Desk::station(const std::string& name, const std::string& previous) {
    require(session_.manager(), "Manager access required.");
    State next = state_;
    if (previous.empty()) next.stations.push_back(name);
    else {
        auto it = std::find(next.stations.begin(), next.stations.end(), previous);
        require(it != next.stations.end(), "Station not found.");
        *it = name;
        for (auto& r : next.routes)
            for (auto& stop : r.stops) if (stop.station == previous) stop.station = name;
    }
    commit(std::move(next));
}
void Desk::route(Route value, const std::string& previous) {
    require(session_.manager(), "Manager access required.");
    State next = state_;
    if (previous.empty()) next.routes.push_back(std::move(value));
    else {
        for (const auto& service : next.shifts)
            require(service.route != previous, "Scheduled routes are locked. Create a new route instead.");
        next.route(previous);
        for (auto& r : next.routes) if (r.code == previous) r = value;
    }
    commit(std::move(next));
}
int Desk::schedule(Shift value, Minute now) {
    require(session_.manager(), "Manager access required.");
    require(!value.cancelled, "Use the service cancellation command.");
    if(!value.id)require(value.delay==0,"Add the published time before reporting delays.");
    else value.delay=state_.shift(value.id).delay;
    require(value.expected() > now, "Choose a future departure.");
    State next = state_;
    if (!value.id) {
        value.id = next.shifts.empty() ? 1 : next.shifts.back().id + 1;
        next.shifts.push_back(value);
    } else {
        const auto& old = state_.shift(value.id);
        require(!old.cancelled, "Cancelled services are closed.");
        require(old.expected() > now, "This shift has departed");
        for (const auto& order : state_.orders)
            for (const auto& leg : order.trip)
                if (leg.shift == value.id)
                    require(value.route == old.route && value.start == old.start && value.number == old.number,
                            "A service with orders can only change capacity.");
        for (auto& service : next.shifts) if (service.id == value.id) service = value;
        require(value.capacity >= 1 && value.capacity <= maxSeats, "Capacity must be 1 to 80.");
        next.validate();
        promote(next, now);
    }
    commit(std::move(next));
    return value.id;
}
int Desk::buy(Trip trip, int party, const std::string& name, Minute now, Strategy strategy) {
    require(party>0 && party<=maxParty,"Choose between 1 and 8 passengers.");
    std::vector<Rider> people{{name}};
    for(int i=1;i<party;++i)people.push_back({"Guest "+std::to_string(i+1)});
    return book(std::move(trip),std::move(people),now,strategy,false);
}
int Desk::hold(Trip trip,std::vector<Rider> people,Minute now) {
    return book(std::move(trip),std::move(people),now,Strategy::LowFragmentation,true);
}
int Desk::holdReturn(Trip outbound,Trip inbound,const std::vector<Rider>& people,Minute now) {
    // Reuse both one-way validations without ever publishing a half-booking.
    Desk temp(state_,[](const State&){},session_);
    const int out=temp.hold(std::move(outbound),people,now);
    const int back=temp.hold(std::move(inbound),people,now);
    auto& a=editOrder(temp.state_,out);
    auto& b=editOrder(temp.state_,back);
    a.partner=back;b.partner=out;b.inbound=true;
    b.holdUntil=a.holdUntil;
    require(fitsPartner(temp.state_,a,a.trip),"Choose a return after the outward arrival.");
    commit(std::move(temp.state_));
    return out;
}
int Desk::book(Trip trip,std::vector<Rider> people,Minute now,Strategy strategy,bool pending) {
    const int party=int(people.size());
    checkTrip(state_, trip, now, party);
    const auto name=people.front().name;
    for (auto& leg : trip) {
        leg.bookedDelay=state_.shift(leg.shift).delay;
        const auto free = available(state_, leg, strategy);
        require(int(free.size()) >= party, "Insufficient seats for this group.");
        if (leg.seats.empty()) leg.seats.assign(free.begin(), free.begin() + party);
        require(int(leg.seats.size()) == party, "Choose one seat per person on every coach.");
        for (int seat : leg.seats)
            require(std::find(free.begin(), free.end(), seat) != free.end(), "This seat is unavailable.");
    }
    State next = state_;
    const int id = nextOrder(next);
    Order order{id,name,party,now,std::move(trip),pending?Status::Pending:Status::Confirmed,false,0,
                session_.staff()?"":session_.user,std::move(people)};
    if(pending) {
        order.holdUntil=std::min(now+5,next.depart(order.trip.front()));
        next.log.push_back({now,session_.user,Activity::Hold,id});
    } else {
        issuePasses(order);
        next.log.push_back({now,session_.user,Activity::Sale,id,0,next.total(order),channel(Method::Cash)});
    }
    next.orders.push_back(std::move(order));
    commit(std::move(next));
    return id;
}
int Desk::join(Leg leg, int party, const std::string& name, Minute now,std::vector<Rider> people) {
    checkTrip(state_, {leg}, now, party);
    leg.bookedDelay=state_.shift(leg.shift).delay;
    require(int(available(state_, leg).size()) < party, "Seats are available. Book directly.");
    require(leg.seats.empty(), "Waitlist requests cannot reserve a seat.");
    State next = state_;
    const int id = nextOrder(next);
    next.orders.push_back({id, name, party, now, {leg}, Status::Waiting, false, 0,
                           session_.staff()?"":session_.user,std::move(people)});
    migrateRiders(next.orders.back());
    next.log.push_back({now,session_.user,Activity::Join,id,leg.shift});
    commit(std::move(next));
    return id;
}
std::vector<int> Desk::refund(int id, Minute now,Method method) {
    State next = state_;
    view(id);
    auto& order = editOrder(next, id);
    require(order.status == Status::Confirmed || order.status == Status::Disrupted, "This ticket cannot be refunded.");
    require(order.status == Status::Disrupted || next.depart(order.trip.front()) > now, "This shift has departed");
    require(!order.scanned(),"A checked-in ticket cannot be refunded.");
    order.status = Status::Refunded;
    next.log.push_back({now,session_.user,Activity::Refund,id,0,-next.remaining(order),channel(method)});
    auto promoted = promote(next, now);
    commit(std::move(next));
    return promoted;
}
std::vector<int> Desk::refundRiders(int id,const std::vector<int>& indices,Minute now,Method method) {
    const auto& original=view(id);
    require(original.status==Status::Confirmed && state_.depart(original.trip.front())>now,
            "Select an upcoming confirmed booking.");
    require(!indices.empty() && int(indices.size())<original.activeCount(),
            "Select some travellers or use Refund booking to refund everyone.");
    State next=state_;
    auto& order=editOrder(next,id);
    for(const int i:indices) {
        require(i>=0 && i<order.party && !order.riders[i].refunded,"Select an active passenger once.");
        require(!order.boarded(i),"A checked-in passenger cannot be refunded.");
        const auto amount=next.groupFare(order.trip,{order.riders[i]});
        order.riders[i].refunded=true;
        next.log.push_back({now,session_.user,Activity::PartialRefund,id,0,-amount,channel(method),
                            "Traveller "+std::to_string(i+1),i});
    }
    // Promote after *all* requested seats are released, so groups get a fair chance.
    auto promoted=promote(next,now);
    commit(std::move(next));
    return promoted;
}
void Desk::withdraw(int id, Minute now) {
    State next = state_;
    view(id);
    auto& order = editOrder(next, id);
    require(order.status == Status::Waiting, "This request is no longer waiting.");
    require(next.depart(order.trip.front()) > now, "This shift has departed");
    order.status = Status::Withdrawn;
    next.log.push_back({now,session_.user,Activity::Withdraw,id});
    commit(std::move(next));
}
Impact Desk::cancel(int shiftId, Minute now) {
    require(session_.manager(), "Manager access required.");
    const auto affected = impact(state_,shiftId,now);
    State next = state_;
    next.log.push_back({now,session_.user,Activity::Cancel,0,shiftId});
    for (auto& service : next.shifts) if (service.id==shiftId) service.cancelled=true;
    for (auto& o : next.orders) {
        for (const auto& leg : o.trip) if (leg.shift==shiftId) {
            if (o.status==Status::Confirmed) {
                o.status=Status::Disrupted;
                next.log.push_back({now,session_.user,Activity::Disruption,o.id,shiftId});
            } else if (o.status==Status::Waiting) {
                o.status=Status::Closed;
                next.log.push_back({now,session_.user,Activity::QueueClosed,o.id,shiftId});
            } else if(o.status==Status::Pending) {
                o.status=Status::Voided;o.holdUntil=0;
                next.log.push_back({now,session_.user,Activity::Release,o.id,shiftId});
            }
        }
    }
    // A hold across two directions is indivisible. Issued directions stay
    // independently usable if the other coach is subsequently cancelled.
    for(auto& o:next.orders)if(o.status==Status::Pending && o.partner &&
            next.order(o.partner).status==Status::Voided) {
        o.status=Status::Voided;o.holdUntil=0;
        next.log.push_back({now,session_.user,Activity::Release,o.id,shiftId});
    }
    // Release all legs of disrupted tickets before processing other coaches.
    promote(next,now);
    commit(std::move(next));
    return affected;
}

int Desk::rebook(int id, Trip replacement, Minute now,Method method) {
    const auto& original = view(id);
    // A protected transfer replaces only the second coach. Its first seats
    // and actual boarding times are carried forward, even while in transit.
    bool protect=false;
    if(atRisk(state_,original)) {
        auto choices=connections(state_,id,now);
        protect=std::any_of(choices.begin(),choices.end(),[&](const auto& t){return sameJourney(t,replacement);});
    }
    require(protect || exchangeable(state_,original,now),"Only an unused booking can be changed before departure.");
    require(!sameJourney(original.trip,replacement),"Choose a different service or date.");
    auto people=original.travelling();
    const auto created=protect?original.created:now;
    checkTrip(state_,replacement,created,int(people.size()));
    require(sameEndpoints(state_,original.trip,replacement),"Choose the original boarding and destination stations.");
    require(fitsPartner(state_,original,replacement),"Choose a journey that fits the linked direction.");
    State next = exchangeInventory(state_,id);
    auto& old = editOrder(next,id);
    const int reference = nextOrder(next);
    for (auto& l : replacement) {
        l.bookedDelay=next.shift(l.shift).delay;
        if(protect && &l==&replacement.front()) {
            l.seats=original.activeTrip().front().seats;
            continue;
        }
        l.seats = recommendSeats(next,l,int(people.size()),Strategy::LowFragmentation,Preference::Together);
        require(!l.seats.empty(),"This option is no longer available for the entire group.");
    }
    old.replacement = reference;
    old.partner=0;old.inbound=false;
    next.orders.push_back({reference,people.front().name,int(people.size()),created,std::move(replacement),Status::Confirmed,false,0,original.owner,people});
    if(original.partner) {
        auto& fresh=next.orders.back();
        fresh.partner=original.partner;fresh.inbound=original.inbound;
        editOrder(next,original.partner).partner=reference;
    }
    issuePasses(next.orders.back());
    if(protect) {
        size_t slot=0;
        for(int i=0;i<original.party;++i)if(!original.riders[i].refunded)
            next.orders.back().passes[slot++].checked=original.passes[i].checked;
    }
    const int change=next.total(next.orders.back())-state_.remaining(original);
    next.log.push_back({now,session_.user,Activity::Exchange,id,0,change,change?channel(method):Method::None,
                        (protect?"Connection replaced ":"Replacement ")+std::to_string(reference)});
    promote(next,now);
    commit(std::move(next));
    return reference;
}
} // namespace coach
