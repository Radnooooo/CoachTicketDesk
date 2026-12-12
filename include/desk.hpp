#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace coach {

// Local timetable minutes since 1970-01-01. No system clock calls in the domain.
using Minute = std::int64_t;
constexpr int day = 1440;
constexpr int minChange = 20;
constexpr int maxChange = 180;
constexpr int maxParty = 8;
constexpr int maxSeats = 80;

struct Error : std::runtime_error { using runtime_error::runtime_error; };

struct Stop {
    std::string station;
    int arrival = 0, departure = 0; // offsets from the first departure
    int fare = 0;                  // cumulative pence, never floating point
};
struct Route {
    std::string code;
    std::vector<Stop> stops;
};
struct Shift {
    int id = 0;
    std::string number, route;
    Minute start = 0;
    int capacity = 0;
    bool cancelled = false;
};
struct Leg {
    int shift = 0;
    int from = 0, to = 0; // half-open segment range [from, to)
    std::vector<int> seats;
};
using Trip = std::vector<Leg>;
enum class Status { Confirmed, Waiting, Refunded, Withdrawn, Disrupted, Rebooked, Closed };
enum class Strategy { FirstFit, BestFit, LowFragmentation };
enum class Preference { Together, Window, Aisle, Any };
enum class Sort { Earliest, Cheapest, FewestChanges };
enum class Role { Passenger, Clerk, Manager };
struct Session {
    Role role;
    std::string user;
    bool practice = false;
    bool staff() const { return role != Role::Passenger; }
    bool manager() const { return role == Role::Manager; }
};
struct Order {
    int id = 0;
    std::string name;
    int party = 1;
    Minute created = 0;
    Trip trip;
    Status status = Status::Confirmed;
    bool promoted = false;
    int replacement = 0;
    std::string owner{};
};
struct State {
    std::vector<std::string> stations;
    std::vector<Route> routes;
    std::vector<Shift> shifts;
    std::vector<Order> orders;
    const Route& route(const std::string& code) const;
    const Shift& shift(int id) const;
    const Order& order(int id) const;
    const std::vector<Stop>& stops(int shiftId) const;
    Minute depart(const Leg& leg) const;
    Minute arrive(const Leg& leg) const;
    int fare(const Trip& trip) const;
    void validate() const;
};
struct Query {
    std::string from, to;
    Minute earliest = 0, until = 0; // exclusive upper bound for boarding
    int party = 1;
    Sort sort = Sort::Earliest;
    bool directOnly = false;
};
struct Results {
    std::vector<Trip> journeys;
    std::vector<Trip> standby; // full direct services, never sold as recommendations
};

struct Impact {
    int bookings = 0, travellers = 0, groups = 0, waiting = 0;
};
Impact impact(const State&, int shiftId, Minute now);
std::vector<Trip> alternatives(const State&, int orderId, Minute now);
bool sameEndpoints(const State&, const Trip& a, const Trip& b);
void require(bool ok, const std::string& message);
void checkTrip(const State&, const Trip&, Minute now, int party);
bool overlaps(const Leg&, const Leg&);
std::vector<int> available(const State&, const Leg&, Strategy = Strategy::FirstFit);
std::vector<int> recommendSeats(const State&, const Leg&, int party, Strategy, Preference);
Results search(const State&, const Query&, Minute now);
int booked(const State&, int shiftId, int segment);
std::string statusText(const Shift&, Minute now);

class Desk {
public:
    using Save = std::function<void(const State&)>;
    Desk(State state, Save save, Session session);
    const Session& session() const { return session_; }
    bool visible(const Order& o) const;
    const Order& view(int id) const;
    const State& data() const { return state_; }
    void station(std::string name, const std::string& previous = {});
    void route(Route value, const std::string& previous = {});
    int schedule(Shift value, Minute now);
    int buy(Trip trip, int party, const std::string& name, Minute now,
            Strategy strategy = Strategy::LowFragmentation);
    int join(Leg leg, int party, const std::string& name, Minute now);
    std::vector<int> refund(int id, Minute now);
    void withdraw(int id, Minute now);
    Impact cancel(int shiftId, Minute now);
    int rebook(int id, Trip replacement, Minute now);
private:
    Session session_;
    State state_;
    Save save_;
    void commit(State next);
};
} // namespace coach
