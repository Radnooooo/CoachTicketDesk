// Aggregate service loads by departure date. Count one boarding for each occupied coach leg.
#include "analytics.hpp"
#include <algorithm>
#include <numeric>
#include <map>
#include <unordered_map>

namespace coach {
DailyReport report(const State& s, Minute date, Minute now) {
    DailyReport result;
    std::unordered_map<int,size_t> byId;
    for (const auto& shift : s.shifts) {
        if (shift.cancelled || shift.start/day != date/day) continue;
        const auto segments = s.stops(shift.id).size()-1;
        byId[shift.id] = result.services.size();
        ServiceLoad load;
        load.shift = shift.id;
        load.segments.resize(segments);
        load.through = int(available(s,{shift.id,0,int(segments),{}}).size());
        result.offered += std::int64_t(segments)*shift.capacity;
        result.services.push_back(std::move(load));
    }
    for (const auto& order : s.orders) {
        for (const auto& leg : order.trip) {
            auto index = byId.find(leg.shift);
            if (index==byId.end()) continue;
            auto& load = result.services[index->second];
            if (order.status==Status::Confirmed) {
                load.boardings += order.activeCount();
                load.revenue += s.groupFare({leg},order.travelling());
                for (int i=leg.from; i<leg.to; ++i) load.segments[i]+=order.activeCount();
            } else if (order.status==Status::Waiting && s.depart(leg)>now) {
                load.waiting += order.party;
                ++load.groups;
            }
        }
    }
    for (auto& load : result.services) {
        load.peak = *std::max_element(load.segments.begin(),load.segments.end());
        result.boardings += load.boardings;
        result.waiting += load.waiting;
        result.groups += load.groups;
        result.occupied += std::accumulate(load.segments.begin(),load.segments.end(),std::int64_t{0});
        result.revenue += load.revenue;
    }
    std::stable_sort(result.services.begin(), result.services.end(),[&](const ServiceLoad& a, const ServiceLoad& b){
        const auto& first = s.shift(a.shift);
        const auto& second = s.shift(b.shift);
        if (a.waiting!=b.waiting) return a.waiting>b.waiting;
        const int diff = a.peak*second.capacity-b.peak*first.capacity;
        return diff==0 ? first.start<second.start : diff>0;
    });
    return result;
}

int queuePosition(const State& s, const Order& target, Minute now) {
    if (target.status!=Status::Waiting || s.depart(target.trip.front())<=now) return 0;
    int position = 1;
    for (const auto& o : s.orders) {
        if (o.id>=target.id) break;
        if (o.status==Status::Waiting && s.depart(o.trip.front())>now &&
            overlaps(o.trip.front(),target.trip.front())) ++position;
    }
    return position;
}
PeriodReport periodReport(const State& s,Minute first,Minute last,Minute now) {
    require(first>=0 && last>=first && last<101000000 && first%day==0 && last%day==0 &&
            last-first<366*day,"Choose between 1 and 366 days in chronological order.");
    PeriodReport report;
    std::map<std::string,RouteTotal> routes;
    for(auto date=first;date<=last;date+=day)report.days.push_back({date});
    auto within=[&](Minute time){return time>=first && time<last+day;};
    auto entry=[&](Minute time)->PeriodDay&{return report.days.at(size_t((time-first)/day));};
    for(const auto& service:s.shifts)if(!service.cancelled && within(service.start)) {
        entry(service.start).offered+=std::int64_t(service.capacity)*(int(s.stops(service.id).size())-1);
    }
    for(const auto& o:s.orders)for(size_t j=0;j<o.trip.size();++j) {
        const auto& leg=o.trip[j];
        const auto& v=s.shift(leg.shift);
        if(!within(v.start))continue;
        auto& item=entry(v.start);
        // Count refunded rider-legs once. An exchange itself is not a refund.
        item.refunded+=o.status==Status::Refunded?o.party:o.party-o.activeCount();
        if(o.status!=Status::Confirmed)continue;
        const int seats=o.activeCount();
        const auto fare=s.groupFare({leg},o.travelling());
        item.active+=seats;
        item.occupied+=seats*(leg.to-leg.from);
        item.fares+=fare;
        auto& route=routes[v.route];
        route.route=v.route;route.boardings+=seats;route.fares+=fare;
        if(s.depart(leg)<=now)for(int i=0;i<o.party;++i)if(!o.riders[i].refunded) {
            ++item.due;
            if(!o.passes.at(j*o.party+i).checked)++item.missed;
        }
    }
    for(const auto& e:s.log)if(within(e.when)) {
        auto& d=entry(e.when);
        if(e.amount>0)d.collected+=e.amount;
        else d.returned-=e.amount;
    }
    auto& sum=report.total;
    for(const auto& d:report.days) {
        sum.offered+=d.offered;sum.occupied+=d.occupied;sum.fares+=d.fares;
        sum.active+=d.active;sum.refunded+=d.refunded;sum.missed+=d.missed;sum.due+=d.due;
        sum.collected+=d.collected;sum.returned+=d.returned;
    }
    for(auto& pair:routes)report.routes.push_back(pair.second);
    std::stable_sort(report.routes.begin(),report.routes.end(),[](const auto& a,const auto& b){return a.boardings>b.boardings;});
    return report;
}
std::vector<Takings> reconcile(const std::vector<Log>& entries) {
    std::map<std::pair<std::string,Method>,Takings> grouped;
    for(const auto& e:entries)if(e.amount) {
        auto& row=grouped[{e.actor,e.method}];
        row.actor=e.actor;row.method=e.method;
        if(e.amount>0)row.in+=e.amount;
        else row.out-=e.amount;
    }
    std::vector<Takings> result;
    for(const auto& pair:grouped)result.push_back(pair.second);
    return result;
}
} // namespace coach
