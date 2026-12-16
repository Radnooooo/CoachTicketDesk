// Public domain model. IDs survive persistence, while references expire after a successful Desk command.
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
    int delay=0;
    Minute expected() const {return start+delay;} // start stays the published service key
};
std::vector<Shift> recurring(const Shift& first,Minute lastDate,unsigned weekdays);

struct Leg {
    int shift = 0;
    int from = 0, to = 0; // half-open segment range [from, to)
    std::vector<int> seats;
    int bookedDelay=0; // immutable offset at sale, distinct from today's prediction
};
using Trip = std::vector<Leg>;
enum class Status { Confirmed, Waiting, Refunded, Withdrawn, Disrupted, Rebooked, Closed, Pending, Voided };
enum class Strategy { FirstFit, BestFit, LowFragmentation };
enum class Preference { Together, Window, Aisle, Any };
enum class Sort { Earliest, Cheapest, FewestChanges };
enum class Role { Passenger, Clerk, Manager };
struct Session {
    Role role=Role::Passenger;
    std::string user;
    bool practice = false;
    bool staff() const { return role != Role::Passenger; }
    bool manager() const { return role == Role::Manager; }
};
enum class FareType { Adult, Student, Child };
// A void rider stays in the original slot so the remaining printed tickets
// keep their passenger, seat and code. Rebooking copies only active riders.
struct Rider { std::string name; FareType type = FareType::Adult; bool refunded=false; };
struct Pass { std::string code; Minute checked = 0; };
enum class Method { None, Cash, Card, SelfService, Standby };
enum class Activity { Hold, Sale, Release, Refund, Exchange, CheckIn, Export,
                      Join, Withdraw, Promotion, Disruption, QueueClosed, Cancel, PartialRefund, UndoCheckIn, Delay };
struct Log {
    Minute when = 0;
    std::string actor;
    Activity kind = Activity::Sale;
    int order = 0, service = 0, amount = 0; // signed simulated pence
    Method method = Method::None;
    std::string note{};
    int rider=-1; // index in the original group for a partial refund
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
    std::vector<Rider> riders{};
    std::vector<Pass> passes{}; // leg-major, then passenger
    Minute holdUntil = 0;
    int partner=0; // reciprocal reference to the other direction of a return booking
    bool inbound=false;
    bool occupied() const {return status==Status::Confirmed || status==Status::Pending;}
    bool scanned() const;
    bool boarded(int rider) const;
    int activeCount() const;
    std::vector<Rider> travelling() const;
    Trip activeTrip() const;
};
struct State {
    std::vector<std::string> stations;
    std::vector<Route> routes;
    std::vector<Shift> shifts;
    std::vector<Order> orders;
    std::vector<Log> log{};
    const Route& route(const std::string& code) const;
    const Shift& shift(int id) const;
    const Order& order(int id) const;
    const std::vector<Stop>& stops(int shiftId) const;
    Minute depart(const Leg& leg) const;
    Minute arrive(const Leg& leg) const;
    int fare(const Trip& trip) const;
    int total(const Order& order) const; // original sale
    int remaining(const Order& order) const; // original less per-passenger refunds
    int groupFare(const Trip& trip,const std::vector<Rider>& riders) const;
    // Throws Error for any invalid reference, fare, seat assignment or ticket history.
    void validate() const;
};
std::vector<Minute> conflicts(const State&,const std::vector<Shift>&,Minute now);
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
    int bookings = 0, travellers = 0, groups = 0, waiting = 0, held = 0;
};
Impact impact(const State&, int shiftId, Minute now);
bool atRisk(const State&,const Order&);
// Leg-major indices into Order::passes that are still usable for this journey.
std::vector<int> currentPasses(const State&,const Order&,Minute now);
std::vector<Trip> connections(const State&,int id,Minute now);
bool fitsPartner(const State&,const Order&,const Trip&);
bool sameJourney(const Trip&,const Trip&);
bool exchangeable(const State&,const Order&,Minute now);
State exchangeInventory(const State&,int orderId);
std::vector<Trip> alternatives(const State&, int orderId, Minute now,Minute onDay=0);
bool sameEndpoints(const State&, const Trip& a, const Trip& b);
void require(bool ok, const std::string& message);
void checkTrip(const State&, const Trip&, Minute now, int party);
bool overlaps(const Leg&, const Leg&);
std::vector<int> available(const State&, const Leg&, Strategy = Strategy::FirstFit);
std::vector<int> recommendSeats(const State&, const Leg&, int party, Strategy, Preference);
Results search(const State&, const Query&, Minute now);
// Each peak is taken independently over physical route sections.
struct SeatLoad { int sold=0, occupied=0; };
SeatLoad peakLoad(const State&,int shiftId);
int booked(const State&, int shiftId, int segment);
std::string statusText(const Shift&, Minute now);

int priceFor(int fare,FareType type);
void migrateRiders(Order& order);
void issuePasses(Order&);
void validateSales(const State& state);
struct Scan { int order,leg,rider; };
Scan locate(const State&,const std::string& code);

class Desk {
public:
    using Save = std::function<void(const State&)>;
    Desk(State state, Save save, Session session);
    const Session& session() const { return session_; }
    bool visible(const Order& o) const;
    const Order& view(int id) const;
    const State& data() const { return state_; }
    // Replace a local timetable only after validating and expiring stale holds in isolation.
    void restore(State snapshot,Minute now);
    void station(const std::string& name, const std::string& previous = {});
    void route(Route value, const std::string& previous = {});
    int schedule(Shift value, Minute now);
    void scheduleMany(const std::vector<Shift>&,Minute now);
    void removeStation(const std::string&);
    void removeRoute(const std::string&);
    void removeShift(int id);
    int buy(Trip trip, int party, const std::string& name, Minute now,
            Strategy strategy = Strategy::LowFragmentation);
    int join(Leg leg, int party, const std::string& name, Minute now,std::vector<Rider> people={});
    // Held seats count against availability. No pass is issued until settlement.
    int hold(Trip trip,std::vector<Rider> people,Minute now);
    int holdReturn(Trip outbound,Trip inbound,const std::vector<Rider>& people,Minute now);
    void settle(int id,Method method,Minute now);
    void release(int id,Minute now);
    bool expire(Minute now);
    Scan checkIn(int service,const std::string& pass,Minute now);
    void undoCheckIn(int service,const std::string& pass,Minute now);
    void recordExport(int order,Minute now);
    // Returns the IDs promoted from standby by this same transaction.
    std::vector<int> refund(int id, Minute now, Method method=Method::Cash);
    std::vector<int> refundRiders(int id,const std::vector<int>& indices,Minute now,Method method=Method::Cash);
    void withdraw(int id, Minute now);
    Impact cancel(int shiftId, Minute now);
    std::vector<int> delay(int shiftId,int minutes,Minute now);
    int rebook(int id, Trip replacement, Minute now, Method method=Method::Cash);
private:
    Session session_;
    State state_;
    Save save_;
    void commit(State next);
    int book(Trip trip,std::vector<Rider> people,Minute now,Strategy strategy,bool pending);
    std::vector<int> promote(State& next,Minute now) const;
    Method channel(Method method) const;
};
} // namespace coach
