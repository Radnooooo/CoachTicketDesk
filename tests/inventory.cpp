// Rebuild an independent seat-by-segment grid after each transaction.
// This catches disagreements between search, sales, queues and daily totals.
#include "analytics.hpp"
#include "snapshot.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <random>

using namespace coach;
namespace {
constexpr Minute now=30000000;
constexpr int capacity=16, segments=6;
using Grid=std::array<std::array<int,capacity>,segments>;

void verify(const State& state) {
    // Independent oracle. This fixture charges 100 pence per section.
    // The grid stores 1 for a paid ticket and 2 for a temporary reservation.
    Grid grid{};
    int boarded=0,used=0,expectedFare=0,net=0;
    for(const auto& e:state.log)net+=e.amount;
    for(const auto& o:state.orders) {
        const bool paid=o.status==Status::Confirmed;
        if(!paid && o.status!=Status::Pending)continue;
        for(const auto& leg:o.trip)for(int i=0;i<o.party;++i) {
            const auto& person=o.riders.at(i);
            if(person.refunded)continue;
            if(paid)++boarded;
            for(int part=leg.from;part<leg.to;++part) {
                auto& cell=grid.at(part).at(leg.seats.at(i)-1);
                require(cell==0,"Duplicate seat in oracle");
                cell=paid?1:2;
                if(paid) {
                    ++used;
                    expectedFare+=person.type==FareType::Child?50:person.type==FareType::Student?80:100;
                }
            }
        }
    }
    require(net==expectedFare,"Net ledger differs from independent passenger calculation");
    int sold=0,occupied=0;
    for (int from=0;from<segments;++from) {
        const int paid=int(std::count(grid[from].begin(),grid[from].end(),1));
        require(booked(state,1,from)==paid,"Segment total");
        sold=std::max(sold,paid);
        occupied=std::max(occupied,capacity-int(std::count(grid[from].begin(),grid[from].end(),0)));
        for (int to=from+1;to<=segments;++to) {
            std::vector<int> free;
            for (int seat=0;seat<capacity;++seat) {
                bool blocked=false;
                for (int n=from;n<to;++n) blocked |= grid[n][seat]!=0;
                if (!blocked) free.push_back(seat+1);
            }
            const Leg leg{1,from,to,{}};
            require(available(state,leg)==free,"Wrong continuous availability");
            const auto group=recommendSeats(state,leg,3,Strategy::LowFragmentation,Preference::Together);
            require(group.size()==(free.size()>=3?3u:0u),"Group size");
            require(std::includes(free.begin(),free.end(),group.begin(),group.end()),"Group availability");
        }
    }
    for (const auto& o : state.orders) if (o.status==Status::Waiting)
        require(int(available(state,o.trip.front()).size())<o.party,"A whole waiting group should have been promoted");
    const auto peak=peakLoad(state,1);
    require(peak.sold==sold && peak.occupied==occupied,"Paid and reserved peaks");
    const auto summary=report(state,now,now);
    require(summary.revenue==expectedFare,"Dashboard differs from independent fare total");
    require(summary.boardings==boarded && summary.occupied==used,"Dashboard totals");
}
}
int main() {
    try {
        std::mt19937 rng(157);
        int sales=0,queued=0,refunds=0,promotions=0,withdrawals=0;
        int holds=0,issues=0,releases=0,partial=0;
        for (int run=0;run<12;++run) {
            State initial;
            Route route{"A1",{}};
            for(int i=0;i<=segments;++i) {
                initial.stations.push_back(std::to_string(i));
                route.stops.push_back({initial.stations.back(),30*i,30*i,100*i});
            }
            initial.routes.push_back(route);
            initial.shifts.push_back({1,"B1","A1",now+15,capacity});
            Desk desk(initial,[](const State&){},{Role::Manager,"test.operator"});
            for (int step=0;step<100;++step) {
                std::vector<int> active, waiting, pending, groups;
                for (const auto& order : desk.data().orders) {
                    if(order.status==Status::Confirmed) {
                        active.push_back(order.id);
                        if(order.activeCount()>1)groups.push_back(order.id);
                    }
                    if(order.status==Status::Pending)pending.push_back(order.id);
                    if (order.status==Status::Waiting) waiting.push_back(order.id);
                }
                const int action=int(rng()%10);
                if(action==2 && !groups.empty()) {
                    const auto& group=desk.view(groups[rng()%groups.size()]);
                    int slot=int(rng()%group.party);
                    while(group.riders[slot].refunded)slot=(slot+1)%group.party;
                    const auto moved=desk.refundRiders(group.id,{slot},now);
                    promotions+=int(moved.size());
                    ++partial;
                } else if(action==4 && !pending.empty()) {
                    int id=pending[rng()%pending.size()];
                    if(rng()%2){desk.settle(id,Method::Card,now);++issues;}
                    else {desk.release(id,now);++releases;}
                } else if (action<3 && !active.empty()) {
                    const auto moved=desk.refund(active.at(rng()%active.size()),now);
                    promotions+=int(moved.size());
                    ++refunds;
                } else if (action==3 && !waiting.empty()) {
                    desk.withdraw(waiting.at(rng()%waiting.size()),now);
                    ++withdrawals;
                } else {
                    int i=int(rng()%segments);
                    int j=i+1+int(rng()%unsigned(segments-i));
                    Leg leg{1,i,j,{}};
                    int party=1+int(rng()%4);
                    const auto name=std::to_string(step);
                    if (int(available(desk.data(),leg).size())>=party) {
                        if(action==5 || action==6) {
                            std::vector<Rider> riders;
                            for(int n=0;n<party;++n)riders.push_back({name+"-"+std::to_string(n),FareType(rng()%3)});
                            desk.hold({leg},riders,now);
                            ++holds;
                        } else {
                            desk.buy({leg},party,name,now,Strategy(run%3));
                            ++sales;
                        }
                    } else {
                        desk.join(leg,party,name,now);
                        ++queued;
                    }
                }
                verify(desk.data());
                if(step%10==9) {
                    const auto bytes=snapshot(desk.data());
                    const auto reloaded=parseSnapshot(bytes);
                    require(snapshot(reloaded)==bytes,"Round-trip changed the saved state");
                    verify(reloaded);
                }
            }
        }
        require(holds && issues && releases && partial && promotions,"Exercise every mutation family");
        std::cout << "PASS  1200 mutations: " << sales << " sales, " << queued << " queued, "
                  << refunds << " refunds, " << withdrawals << " withdrawals, " << promotions << " promotions on refund, "
                  << holds << " holds, " << issues << " issues, " << releases << " releases, "
                  << partial << " partial refunds and 120 reloads\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
