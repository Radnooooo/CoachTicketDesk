#include "analytics.hpp"
#include <iostream>
#include <stdexcept>
#include <utility>

using namespace coach;
namespace {
constexpr Minute now = 30000000;
State fixture() {
    return {{"A","B","C","D"},
            {{"R1", {{"A",0,0,0},{"B",50,55,500},{"C",100,100,900}}},
             {"R2", {{"B",0,0,0},{"C",40,45,200},{"D",80,80,650}}}},
            {{1,"C1","R1",now+10,2},{2,"C2","R2",now+80,1},{3,"C3","R2",now+79,8}}, {}};
}
int checks = 0;
void ok(bool pass, const char* test) {
    if (!pass) throw std::runtime_error(test);
    std::cout << "PASS  " << test << '\n';
    ++checks;
}
template<class Fn>
void rejects(Fn f, const char* test) {
    try { f(); } catch (const Error&) { ok(true, test); return; }
    ok(false, test);
}
void sales() {
    auto ignore = [](const State&){};
    Desk shop(fixture(),ignore,{Role::Manager,"test.operator"});
    const Leg ab{1,0,1,{1}}, bc{1,1,2,{1}}, ac{1,0,2,{}};
    shop.buy({ab},1,"Ada",now);
    shop.buy({bc},1,"Bert",now);
    ok(available(shop.data(),ac) == std::vector<int>{2}, "reuse one seat across a stop");
    rejects([&]{shop.buy({ab},1,"Cora",now);}, "reject overlapping seat");
    rejects([&]{shop.buy({{1,0,1,{2,2}}},2,"Cora",now);}, "no duplicate seats");
    rejects([&]{shop.buy({ac},1,"",now);}, "reject empty passenger");
    rejects([&]{shop.buy({ac},0,"E",now);}, "no empty group");
    rejects([&]{shop.buy({{1,2,1,{}}},1,"A",now);}, "reject reversed segment");
    rejects([&]{shop.buy({ac},1,"A",now+10);}, "no sale at departure");
    rejects([&]{shop.refund(1,now+10);}, "no refund at departure");
    ok(statusText(shop.data().shift(1),now+11) == "This shift has departed", "exact departure message");
    rejects([&]{shop.join(ac,1,"Amy",now);}, "no standby with inventory");
    int sold = shop.buy({ac},1,"Jane",now);
    int wait = shop.join(ac,1,"Sam",now);
    rejects([&]{shop.join(ac,1,"SAM",now);}, "duplicate standby");
    int later = shop.join(ac,1,"Jo",now);
    shop.refund(1,now);
    ok(shop.data().order(wait).status == Status::Waiting, "partial release cannot seat a through passenger");
    ok(shop.refund(sold,now) == std::vector<int>{wait}, "first eligible passenger promoted");
    ok(shop.data().order(wait).promoted && shop.data().order(later).status == Status::Waiting, "promotion provenance");
    shop.withdraw(later,now);
    rejects([&]{shop.refund(sold,now);}, "reject repeat refund");
    ok(shop.refund(wait,now).empty(), "withdrawn requests stay withdrawn");
    shop.buy({{1,1,2,{}}},1,"Ali",now+11);
    ok(booked(shop.data(),1,1) == 2, "intermediate stop still open");
}
void planning() {
    Desk shop(fixture(),[](const State&){},{Role::Manager,"test.operator"});
    Query q{"A","C",now,now+60,1};
    const auto r = search(shop.data(),q,now);
    ok(r.journeys.size() == 2 && r.journeys.front().size() == 1, "20-minute transfer accepted, 19-minute rejected");
    q.sort = Sort::Cheapest;
    const auto cheapest = search(shop.data(),q,now).journeys.at(0);
    ok(cheapest.size() == 2 && shop.data().fare(cheapest) == 700, "minimum fare for connections");
    q.sort = Sort::FewestChanges;
    ok(search(shop.data(),q,now).journeys.at(0).size() == 1, "direct first by fewest changes");
    shop.buy({cheapest.back()},1,"Jo",now);
    rejects([&]{shop.buy(cheapest,1,"Sam",now);}, "sold-out connection fails as a unit");
    ok(booked(shop.data(),1,0) == 0 && shop.data().orders.size() == 1, "no partial order");
    ok(search(shop.data(),q,now).journeys.size() == 1, "full connection hidden");
    shop.refund(1,now);
    int id = shop.buy(cheapest,1,"Sam",now);
    ok(booked(shop.data(),1,0)==1 && booked(shop.data(),2,0)==1, "reserve both legs");
    shop.refund(id,now);
    ok(booked(shop.data(),1,0)==0 && booked(shop.data(),2,0)==0, "refund both legs");
    shop.buy({{1,0,1,{2}}},1,"Test",now);
    const Leg tail{1,1,2,{}};
    ok(available(shop.data(),tail,Strategy::FirstFit).front()==1 &&
       available(shop.data(),tail,Strategy::BestFit).front()==2 &&
       available(shop.data(),tail,Strategy::LowFragmentation).front()==2, "preserve a long free seat run");
}
void groups() {
    auto s=fixture();
    s.shifts[0].capacity=9;
    Desk shop(s,[](const State&){},{Role::Manager,"test.operator"});
    const Leg ac{1,0,2,{}};
    shop.buy({{1,0,2,{1,4}}},2,"Occupant",now);
    auto seats = [&](int n,Preference p) {
        return recommendSeats(shop.data(),ac,n,Strategy::FirstFit,p);
    };
    ok(seats(2,Preference::Together)==std::vector<int>({5,6}),"prefer a pair over opposite sides of aisle");
    ok(seats(2,Preference::Window)==std::vector<int>({5,8}),"prefer windows");
    ok(seats(2,Preference::Aisle)==std::vector<int>({2,3}),"prefer aisles");
    ok(seats(4,Preference::Together)==std::vector<int>({5,6,7,8}),"share one complete row");
    ok(seats(7,Preference::Together).size()==7,"partial last row is safe");
    ok(seats(8,Preference::Together).empty(),"no partial group suggestion");
    Query q{"A","C",now,now+60,1,Sort::Cheapest,true};
    ok(search(shop.data(),q,now).journeys.size()==1,"direct filter excludes cheaper connections");
}
void statistics() {
    Desk shop(fixture(),[](const State&){},{Role::Manager,"test.operator"});
    auto empty = report(shop.data(),now+day,now);
    ok(empty.services.empty() && empty.utilization()==0,"no divide by zero on unscheduled day");
    auto& s = shop.data();
    shop.buy({{1,0,1,{1}}},1,"A",now);
    shop.buy({{1,1,2,{2}}},1,"B",now);
    int first = shop.join({1,0,2,{}},1,"C",now);
    int second = shop.join({1,0,2,{}},1,"D",now);
    const auto r = report(s,now,now);
    ok(r.boardings==2 && r.occupied==2 && r.offered==22 && r.revenue==900,"segment load and confirmed fare");
    ok(r.services[0].through==0 && r.services[0].peak==1,"fragmented inventory reported separately");
    ok(r.groups==2 && r.waiting==2 && queuePosition(s,s.order(second),now)==2,"queued groups and position");
    shop.withdraw(first,now);
    ok(queuePosition(s,s.order(second),now)==1 && report(s,now,now+10).waiting==0,"exclude expired and withdrawn riders");
    shop.refund(1,now);
    const auto after = report(s,now,now);
    ok(after.revenue==1300 && after.waiting==0 && after.occupied==3,"promotion and refund change totals together");
}
void disruptions() {
    bool fail=false;
    Desk desk(fixture(),[&](const State&){if(fail) throw Error("Write failed");},{Role::Manager,"test.operator"});
    const auto& s=desk.data();
    const Leg ab{1,0,1,{}}, bc{2,0,1,{}};
    int id=desk.buy({ab,bc},1,"Ada",now);
    int wait=desk.join(bc,1,"Bea",now);
    desk.buy({ab},1,"Ben",now);
    int other=desk.join(ab,1,"New",now);
    auto preview=impact(s,2,now);
    ok(preview.bookings==1 && preview.waiting==1 && !s.shift(2).cancelled,"cancellation preview is read only");
    rejects([&]{desk.cancel(2,now+10);},"protect in-progress connection");
    fail=true;
    rejects([&]{desk.cancel(2,now);},"cancellation write failure");
    ok(!s.shift(2).cancelled && s.order(id).status==Status::Confirmed,"no partial cancellation");
    fail=false;
    desk.cancel(2,now);
    ok(s.shift(2).cancelled && s.order(id).status==Status::Disrupted && s.order(wait).status==Status::Closed,
       "close queue and preserve disrupted ticket");
    ok(s.order(other).promoted,"release other leg for its waiting list");
    rejects([&]{desk.cancel(2,now);},"no repeated cancellation");
    rejects([&]{desk.buy({bc},1,"Ada",now);},"block sales on cancelled services");
    rejects([&]{desk.join(bc,1,"Bo",now);},"block standby on cancelled services");
    ok(alternatives(s,id,now).empty(),"no unrealistic replacement with insufficient inventory");
    const int spare=desk.schedule({0,"X5","R1",now+5,1},now);
    auto trip=alternatives(s,id,now).at(0);
    ok(trip.front().shift==spare,"valid direct replacement offered");
    int rival=desk.buy(trip,1,"Other",now);
    rejects([&]{desk.rebook(id,trip,now);},"replacement sold before confirmation");
    ok(s.order(id).status==Status::Disrupted,"lost seat leaves original unresolved");
    desk.refund(rival,now);
    rejects([&]{desk.rebook(id,{ab},now);},"replacement must preserve endpoints");
    fail=true;
    rejects([&]{desk.rebook(id,trip,now);},"rebooking write failure");
    ok(s.order(id).status==Status::Disrupted && booked(s,spare,0)==0,"no partial rebooking");
    fail=false;
    int replacement=desk.rebook(id,trip,now);
    ok(s.order(id).replacement==replacement && s.order(replacement).name=="Ada" &&
       s.order(replacement).status==Status::Confirmed,"replacement history linked");
    rejects([&]{desk.rebook(id,trip,now);},"old record cannot be reused");
    desk.cancel(spare,now);
    desk.refund(replacement,now+day);
    ok(s.order(replacement).status==Status::Refunded,"honour involuntary refund after original time");
}
void administration() {
    bool fail = false;
    Desk shop(fixture(),[&](const State&){ if(fail) throw Error("disk full"); },{Role::Manager,"test.operator"});
    rejects([&]{shop.station("a");}, "unique station names");
    shop.station("北京","B");
    ok(shop.data().stops(1)[1].station == "北京" && shop.data().stops(2)[0].station == "北京", "rename station in all routes");
    rejects([&]{shop.schedule({0,"C1","R1",now+20,4},now);}, "duplicate service number on a date");
    rejects([&]{shop.schedule({0,"C4","R1",now+20,81},now);}, "capacity limit");
    rejects([&]{shop.schedule({0,"C4","R1",now,1},now);}, "no past departure");
    const int id = shop.schedule({0,"C1","R1",now+day,1},now);
    shop.buy({{id,0,2,{}}},1,"J",now);
    int waiting = shop.join({id,0,2,{}},1,"K",now);
    shop.schedule({id,"C1","R1",now+day,2},now);
    ok(shop.data().order(waiting).promoted, "capacity increase processes queue");
    rejects([&]{shop.schedule({id,"C1","R1",now+day,1},now);}, "do not displace sold seats");
    fail = true;
    rejects([&]{shop.refund(waiting,now);}, "report storage failure");
    ok(shop.data().order(waiting).status == Status::Confirmed, "rollback on failed save");
}
} // namespace
int main() {
    try {
        sales(); planning(); groups(); statistics(); disruptions(); administration();
        std::cout << checks << " checks passed\n";
    } catch (const std::exception& e) { std::cerr << "FAIL  " << e.what() << '\n'; return 1; }
}
