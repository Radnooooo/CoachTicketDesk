// The complete order, seat and event graph is committed as one JSON snapshot.
// Older snapshots receive deterministic rider/pass data before validation.
#include "snapshot.hpp"
#include "json.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace coach {
namespace {
const std::vector<std::string> statuses{"confirmed","waiting","refunded","withdrawn","disrupted","rebooked","closed","pending","voided"};
int statusIndex(const std::string& value) {
    auto it=std::find(statuses.begin(),statuses.end(),value);
    require(it!=statuses.end(),"Invalid booking status.");
    return int(it-statuses.begin());
}
} // namespace
State parseSnapshot(const std::string& bytes,Minute offset) {
    const auto root=Json::parse(bytes);
    const int schema=root["schema"].number();
    require(schema>=1 && schema<=7,"Unsupported ticket file version.");
    State state;
    for (const auto& item : root["stations"].items()) state.stations.push_back(item.text());
    for (const auto& item : root["routes"].items()) {
        const auto& r=item;
        Route route{r["code"].text(),{}};
        for (const auto& station : r["stops"].items()) {
            const auto& stop=station;
            route.stops.push_back({stop["station"].text(), stop["arrival"].number(),
                                   stop["departure"].number(), stop["fare"].number()});
        }
        state.routes.push_back(route);
    }
    for (const auto& item : root["shifts"].items()) {
        const auto& v=item;
        state.shifts.push_back({v["id"].number(),v["number"].text(),v["route"].text(),
                                v["start"].number()+offset,v["capacity"].number(),schema>=2 && v["cancelled"].flag(),schema>=7?v["delay"].number():0});
    }
    for (const auto& item : root["orders"].items()) {
        const auto& v=item;
        const int status = statusIndex(v["status"].text());
        require(status >= 0 && (schema>=4 || status<7) && (schema>=2 || status<4), "Invalid booking status.");
        Order o{v["id"].number(),v["name"].text(),v["party"].number(),
                v["created"].number()+offset,{},Status(status),v["promoted"].flag(),schema>=2?v["replacement"].number():0};
        if (schema>=3) o.owner=v["owner"].text();
        for (const auto& part : v["trip"].items()) {
            const auto& l=part;
            Leg leg{l["shift"].number(),l["from"].number(),l["to"].number(),{}};
            if(schema>=7)leg.bookedDelay=l["bookedDelay"].number();
            for (const auto& seat : l["seats"].items()) leg.seats.push_back(seat.number());
            o.trip.push_back(leg);
        }
        if(schema>=4) {
            for(const auto& value:v["people"].items()) {
                const auto& person=value;
                o.riders.push_back({person["name"].text(),FareType(person["type"].number()),schema>=5 && person["refunded"].flag()});
            }
            for(const auto& value:v["passes"].items()) {
                const auto& pass=value;
                o.passes.push_back({pass["code"].text(),pass["checked"].number()});
            }
            o.holdUntil=v["until"].number();
        } else migrateRiders(o);
        if(schema>=6){o.partner=v["partner"].number();o.inbound=v["inbound"].flag();}
        state.orders.push_back(o);
    }
    if(schema>=4)for(const auto& item:root["history"].items()) {
        const auto& e=item;
        state.log.push_back({e["when"].number(),e["actor"].text(),Activity(e["kind"].number()),
                  e["order"].number(),e["service"].number(),e["amount"].number(),Method(e["method"].number()),e["note"].text(),schema>=5?e["rider"].number():-1});
    }
    state.validate();
    return state;
}

std::string snapshot(const State& s) {
    Json::List stations, routes, shifts, orders, history;
    for (const auto& name : s.stations) stations.push_back(name);
    for (const auto& r : s.routes) {
        Json::List stops;
        for (const auto& t : r.stops)
            stops.push_back(Json::Object{{"station",t.station},{"arrival",t.arrival},{"departure",t.departure},{"fare",t.fare}});
        routes.push_back(Json::Object{{"code",r.code},{"stops",stops}});
    }
    for (const auto& v : s.shifts)
        shifts.push_back(Json::Object{{"id",v.id},{"number",v.number},{"route",v.route},
                             {"start",int(v.start)},{"capacity",v.capacity},{"cancelled",v.cancelled},{"delay",v.delay}});
    for (const auto& o : s.orders) {
        Json::List trip;
        for (const auto& l : o.trip) {
            Json::List seats;
            for (int seat : l.seats) seats.push_back(seat);
            trip.push_back(Json::Object{{"shift",l.shift},{"from",l.from},{"to",l.to},{"seats",seats},{"bookedDelay",l.bookedDelay}});
        }
        Json::List people,passes;
        for(const auto& r:o.riders)people.push_back(Json::Object{{"name",r.name},{"type",int(r.type)},{"refunded",r.refunded}});
        for(const auto& p:o.passes)passes.push_back(Json::Object{{"code",p.code},{"checked",int(p.checked)}});
        orders.push_back(Json::Object{{"people",people},{"passes",passes},{"until",int(o.holdUntil)},{"partner",o.partner},{"inbound",o.inbound},{"id",o.id},{"name",o.name},{"party",o.party},{"created",int(o.created)},
                             {"trip",trip},{"status",statuses.at(int(o.status))},{"promoted",o.promoted},{"replacement",o.replacement},{"owner",o.owner}});
    }
    for(const auto& e:s.log)history.push_back(Json::Object{{"when",int(e.when)},{"actor",e.actor},{"kind",int(e.kind)},
        {"order",e.order},{"service",e.service},{"amount",e.amount},{"method",int(e.method)},{"note",e.note},{"rider",e.rider}});
    return Json(Json::Object{{"schema",7},{"history",history},{"stations",stations},{"routes",routes},
                                {"shifts",shifts},{"orders",orders}}).dump()+"\n";
}

State starter(const std::string& network,Minute midnight,bool examples) {
    auto s=parseSnapshot(network,midnight+day);
    // Relative sample dates are resolved exactly once, on first launch.
    const auto first = s.shifts;
    for (int d : {-2,-1,1,2,3,4,5,6}) {
        for (auto shift : first) {
            shift.id = int(s.shifts.size()) + 1;
            shift.start += d * day;
            s.shifts.push_back(shift);
        }
    }
    if(!examples)s.orders.clear();
    s.validate();
    return s;
}
State practiceDesk(State example,Minute now) {
    // Two reproducible exercises at any time of day. This copy is never saved
    // to the user's data folder, even when a real desk is already configured.
    for(auto& o:example.orders)if(o.name=="Alex")o.owner="Alex";
    Desk manager(std::move(example),[](const State&){},{Role::Manager,"practice",true});
    const auto tomorrow=(now/day+1)*day;
    const int gate=manager.schedule({0,"D01","EXPRESS",now+30,12},now);
    manager.schedule({0,"N26","NORTH",tomorrow+730,24},now);
    Desk passenger(manager.data(),[](const State&){},{Role::Passenger,"Alex",true});
    passenger.buy({{gate,0,1,{}}},2,"Alex",now);
    int first=0,second=0;
    for(const auto& s:passenger.data().shifts)if(s.start/day==tomorrow/day) {
        if(s.number=="T14")first=s.id;
        if(s.number=="N25")second=s.id;
    }
    passenger.buy({{first,0,2,{}},{second,0,1,{}}},1,"Alex",now);
    return passenger.data();
}
} // namespace coach
