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

std::vector<int> promote(State& next, Minute now) {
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
        promoted.push_back(order.id);
    }
    return promoted;
}
} // namespace

Desk::Desk(State state, Save save) : state_(std::move(state)), save_(std::move(save)) {
    state_.validate();
}
void Desk::commit(State next) {
    // No observable mutation until *all* legs validate and durable storage succeeds.
    next.validate();
    save_(next);
    state_ = std::move(next);
}
void Desk::station(std::string name, const std::string& previous) {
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
    require(value.start > now, "Choose a future departure.");
    State next = state_;
    if (!value.id) {
        value.id = next.shifts.empty() ? 1 : next.shifts.back().id + 1;
        next.shifts.push_back(value);
    } else {
        const auto& old = state_.shift(value.id);
        require(old.start > now, "This shift has departed");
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
    checkTrip(state_, trip, now, party);
    for (auto& leg : trip) {
        const auto free = available(state_, leg, strategy);
        require(int(free.size()) >= party, "Insufficient seats for this group.");
        if (leg.seats.empty()) leg.seats.assign(free.begin(), free.begin() + party);
        require(int(leg.seats.size()) == party, "Choose one seat per person on every coach.");
        for (int seat : leg.seats)
            require(std::find(free.begin(), free.end(), seat) != free.end(), "This seat is unavailable.");
    }
    State next = state_;
    const int id = nextOrder(next);
    next.orders.push_back({id, name, party, now, std::move(trip), Status::Confirmed, false});
    commit(std::move(next));
    return id;
}
int Desk::join(Leg leg, int party, const std::string& name, Minute now) {
    checkTrip(state_, {leg}, now, party);
    require(int(available(state_, leg).size()) < party, "Seats are available. Book directly.");
    require(leg.seats.empty(), "Waitlist requests cannot reserve a seat.");
    State next = state_;
    const int id = nextOrder(next);
    next.orders.push_back({id, name, party, now, {leg}, Status::Waiting, false});
    commit(std::move(next));
    return id;
}
std::vector<int> Desk::refund(int id, Minute now) {
    State next = state_;
    auto& order = editOrder(next, id);
    require(order.status == Status::Confirmed, "Only a confirmed ticket can be refunded.");
    require(next.depart(order.trip.front()) > now, "This shift has departed");
    order.status = Status::Refunded;
    auto promoted = promote(next, now);
    commit(std::move(next));
    return promoted;
}
void Desk::withdraw(int id, Minute now) {
    State next = state_;
    auto& order = editOrder(next, id);
    require(order.status == Status::Waiting, "This request is no longer waiting.");
    require(next.depart(order.trip.front()) > now, "This shift has departed");
    order.status = Status::Withdrawn;
    commit(std::move(next));
}
} // namespace coach
