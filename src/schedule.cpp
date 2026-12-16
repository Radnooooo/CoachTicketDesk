// A generated timetable is previewed and committed as a single transaction.
#include "desk.hpp"
#include <algorithm>
#include <set>

namespace coach {
std::vector<Shift> recurring(const Shift& first,Minute lastDate,unsigned weekdays) {
    const auto start=first.start/day;
    const auto end=lastDate/day;
    require(first.start>0 && first.start<100000000 && end>=start && end-start<366,
            "Choose an inclusive range of 1 to 366 days.");
    require(weekdays>0 && weekdays<128,"Choose at least one weekday.");
    std::vector<Shift> result;
    // 1970-01-01 was a Thursday. Bit zero represents Monday.
    for(auto n=start;n<=end;++n)if(weekdays & (1u<<((n+3)%7))) {
        auto service=first;
        service.start+=(n-start)*day;
        result.push_back(service);
    }
    require(!result.empty(),"No matching weekdays in the selected date range.");
    return result;
}
std::vector<Minute> conflicts(const State& s,const std::vector<Shift>& proposed,Minute now) {
    std::set<std::pair<std::string,Minute>> keys;
    for(const auto& v:s.shifts)keys.emplace(v.number,v.start/day);
    std::vector<Minute> rejected;
    for(const auto& v:proposed) {
        const bool unique=keys.emplace(v.number,v.start/day).second;
        if(!unique || v.start<=now)rejected.push_back(v.start);
    }
    return rejected;
}
void Desk::scheduleMany(const std::vector<Shift>& batch,Minute now) {
    require(session_.manager(),"Manager access required.");
    require(!batch.empty() && conflicts(state_,batch,now).empty(),"A departure has passed or the number is already in use. No services added.");
    State next=state_;
    int id=next.shifts.empty()?0:next.shifts.back().id;
    for(auto service:batch) {
        require(!service.id && !service.cancelled && !service.delay,"Use a new service for each date.");
        service.id=++id;
        next.shifts.push_back(service);
    }
    commit(std::move(next));
}
void Desk::removeStation(const std::string& name) {
    require(session_.manager(),"Manager access required.");
    for(const auto& r:state_.routes)for(const auto& stop:r.stops)
        require(stop.station!=name,"A route still uses this station.");
    State next=state_;
    const auto pos=std::find(next.stations.begin(),next.stations.end(),name);
    require(pos!=next.stations.end(),"Station not found.");
    next.stations.erase(pos);
    commit(std::move(next));
}
void Desk::removeRoute(const std::string& code) {
    require(session_.manager(),"Manager access required.");
    state_.route(code);
    for(const auto& service:state_.shifts)
        require(service.route!=code,"A service still uses this route.");
    State next=state_;
    next.routes.erase(std::remove_if(next.routes.begin(),next.routes.end(),
        [&](const Route& r){return r.code==code;}),next.routes.end());
    commit(std::move(next));
}
void Desk::removeShift(int id) {
    require(session_.manager(),"Manager access required.");
    state_.shift(id);
    for(const auto& order:state_.orders)for(const auto& leg:order.trip)
        require(leg.shift!=id,"A booking references this service. Use cancellation instead.");
    for(const auto& event:state_.log)
        require(event.service!=id,"A service with a recorded event must remain in history.");
    State next=state_;
    next.shifts.erase(std::remove_if(next.shifts.begin(),next.shifts.end(),
        [=](const Shift& service){return service.id==id;}),next.shifts.end());
    commit(std::move(next));
}
} // namespace coach
