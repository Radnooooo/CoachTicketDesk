// Regression cases for order-level and rider-level actions on shared inventory.
#include "snapshot.hpp"
#include "analytics.hpp"
#include <iostream>
#include <set>

using namespace coach;
namespace {
template<class F> void denied(F f) {
    try {f();}catch(const Error&){return;}
    throw Error("An invalid operation was accepted.");
}
int ledger(const State& s){int n=0;for(const auto& e:s.log)n+=e.amount;return n;}
}
int main() {
    try {
        constexpr Minute now=30000000;
        State seed{{"A","B","C"},{{"R",{{"A",0,0,0},{"B",25,30,1001},{"C",60,60,1752}}},
            {"EXP",{{"A",0,0,0},{"C",40,40,2300}}}},
            {{1,"N1","R",now+90,3},{2,"N2","R",now+120,3},{3,"X1","EXP",now+150,6},{4,"N3","R",now+160,3}},{}};
        const std::vector<Rider> group{{"Ava"},{"Bo",FareType::Student},{"Cal",FareType::Child}};
        const Trip trip{{1,0,1,{}},{2,1,2,{}}};
        bool fail=false;
        Desk desk(seed,[&](const State&){require(!fail,"Save failed");},{Role::Clerk,"agent"});
        const auto id=desk.hold(trip,group,now);
        require(booked(desk.data(),1,0)==0 && peakLoad(desk.data(),1).occupied==3 &&
                available(desk.data(),trip.front()).empty(),"A full hold reserves inventory without inflating sales");
        desk.settle(id,Method::Card,now);
        require(peakLoad(desk.data(),1).sold==3 && peakLoad(desk.data(),1).occupied==3,
                "Settlement converts a hold to a sale exactly once");
        const auto tickets=desk.view(id).passes;
        std::set<std::string> codes;
        for(const auto& p:tickets)codes.insert(p.code);
        require(codes.size()==6 && ledger(desk.data())==1752+801+601+501+376,"TC-06: six unique codes and per-leg rounding");
        const auto queued=desk.join(trip[0],1,"Next",now);
        denied([&]{desk.checkIn(1,tickets[0].code,now+29);});
        desk.checkIn(1,tickets[0].code,now+31);
        denied([&]{desk.refundRiders(id,{0},now+32);});
        denied([&]{desk.refundRiders(id,{1,1},now+32);});
        denied([&]{desk.rebook(id,{{3,0,1,{}}},now+32);});
        auto original=snapshot(desk.data());
        fail=true;denied([&]{desk.refundRiders(id,{1},now+32);});fail=false;
        require(snapshot(desk.data())==original,"Rollback passenger refund and release");
        const auto promoted=desk.refundRiders(id,{1},now+32,Method::Card);
        require(promoted==std::vector<int>{queued} && desk.view(queued).promoted && booked(desk.data(),1,0)==3 &&
                booked(desk.data(),2,1)==2 && available(desk.data(),trip[1]).size()==1,"TC-07: promote on first leg only");
        require(desk.view(id).passes.at(2).code==tickets[2].code && desk.data().remaining(desk.view(id))==2629,
                "Unaffected passes and remaining amount");
        denied([&]{desk.checkIn(1,tickets[1].code,now+33);});
        denied([&]{desk.refundRiders(id,{1},now+33);});
        auto restored=parseSnapshot(snapshot(desk.data()));
        require(restored.order(id).riders[1].refunded && ledger(restored)==3630,"Persist partial refund and promotion");
        const auto range=periodReport(restored,now/day*day,now/day*day+6*day,now+100);
        const auto dailyReport=report(restored,now/day*day,now+100);
        require(range.days.size()==7 && range.total.fares==dailyReport.revenue &&
                range.total.fares==3630 && range.total.offered==dailyReport.offered &&
                range.total.occupied==5 && range.total.active==5 && range.total.refunded==2 &&
                range.total.missed==2 && range.total.due==3 && range.total.returned==1402 &&
                range.total.collected-range.total.returned==ledger(restored),"TC-11: compare seven-day totals with seats, logs and fares");
        auto balance=reconcile(restored.log);
        require(balance.size()==2 && balance[0].in-balance[0].out+balance[1].in-balance[1].out==3630,
                "TC-11: per-agent and method closeout");
        denied([&]{periodReport(restored,now/day*day,now/day*day-day,now);});
        Desk passenger(restored,[](const State&){},{Role::Passenger,"other"});
        denied([&]{passenger.refundRiders(id,{2},now+34);});
        denied([&]{passenger.undoCheckIn(1,tickets[0].code,now+34);});
        denied([&]{desk.undoCheckIn(2,tickets[0].code,now+34);});
        denied([&]{desk.undoCheckIn(1,tickets[0].code,now+90);});
        desk.undoCheckIn(1,tickets[0].code,now+34);
        require(!desk.view(id).scanned() && desk.data().log.back().kind==Activity::UndoCheckIn,"TC-09: undo with audit");
        denied([&]{desk.undoCheckIn(1,tickets[0].code,now+34);});
        original=snapshot(desk.data());
        fail=true;denied([&]{desk.rebook(id,{{3,0,1,{}}},now+35);});fail=false;
        require(snapshot(desk.data())==original,"Rollback replacement and ledger");
        denied([&]{desk.rebook(id,trip,now+35);});
        const auto replacement=desk.rebook(id,{{3,0,1,{}}},now+35);
        require(desk.view(id).status==Status::Rebooked && desk.view(replacement).party==2 &&
                desk.view(replacement).riders[1].name=="Cal" && desk.data().log.back().amount==821 &&
                desk.data().log.back().kind==Activity::Exchange,"TC-08: exchange remaining travellers, exact supplement");
        denied([&]{desk.checkIn(1,tickets[0].code,now+37);});
        desk.refund(replacement,now+38);desk.refund(queued,now+38);
        require(ledger(desk.data())==0,"All active fares refunded exactly once");
        Desk other(seed,[](const State&){},{Role::Manager,"manager"});
        auto first=other.buy(trip,3,"Lead",now);
        auto next=other.rebook(first,{{1,0,1,{}},{4,1,2,{}}},now+1);
        require(booked(other.data(),1,0)==3 && booked(other.data(),2,1)==0 && booked(other.data(),4,1)==3,
                "Reuse a full shared first leg");
        other.refundRiders(next,{0,2},now+2);
        require(other.data().remaining(other.view(next))==1752,"Refund multiple travellers including the lead");
        other.refund(next,now+3);
        require(ledger(other.data())==0,"Whole refund excludes previously refunded people");
        const auto monday=civilDate(2030,1,7);
        const auto weekdays=recurring({0,"C201","R",monday+480,36},monday+6*day,31);
        require(weekdays.size()==5 && weekdays.back().start==monday+4*day+480,"Five inclusive weekdays");
        auto daily=recurring({0,"C202","R",monday+480,36},monday+6*day,31);
        Desk planner(seed,[](const State&){},{Role::Manager,"manager"});
        auto existing=planner.schedule(weekdays[2],now);
        const auto initial=snapshot(planner.data());
        require(conflicts(planner.data(),weekdays,now).size()==1,"One conflict in the preview");
        denied([&]{planner.scheduleMany(weekdays,now);});
        denied([&]{desk.scheduleMany(daily,now);});
        require(snapshot(planner.data())==initial,"TC-04: reject the entire batch");
        planner.scheduleMany(daily,now);
        require(planner.data().shifts.size()==seed.shifts.size()+6,"All five services created");
        denied([&]{planner.removeStation("A");});denied([&]{planner.removeRoute("R");});
        denied([&]{other.removeShift(1);});
        denied([&]{desk.removeShift(3);});
        planner.removeShift(existing);
        planner.station("New");
        planner.route({"TEMP",{{"New",0,0,0},{"A",20,20,450}}});
        planner.removeRoute("TEMP");planner.removeStation("New");
        require(planner.data().shifts.size()==seed.shifts.size()+5 && planner.data().stations==seed.stations,
                "TC-03: remove unreferenced records");
        State both=seed;
        both.routes.push_back({"BACK",{{"C",0,0,0},{"A",80,80,1700}}});
        both.shifts.push_back({5,"BACK1","BACK",now+300,3});
        both.shifts.push_back({6,"BACK2","BACK",now+320,3});
        both.shifts.push_back({7,"EARLY","BACK",now+100,3});
        Desk pair(both,[&](const State&){require(!fail,"No save");},{Role::Manager,"operator"});
        const Trip back{{5,0,1,{}}};
        const auto beforePair=snapshot(pair.data());
        denied([&]{pair.holdReturn(trip,trip,group,now);});
        denied([&]{pair.holdReturn(trip,{{7,0,1,{}}},group,now);});
        fail=true;denied([&]{pair.holdReturn(trip,back,group,now);});fail=false;
        require(snapshot(pair.data())==beforePair,"No isolated half of a return");
        auto a=pair.holdReturn(trip,back,group,now);
        auto b=pair.view(a).partner;
        pair.release(b,now+1);
        require(!pair.view(a).occupied() && !pair.view(b).occupied(),"Release from either direction");
        a=pair.holdReturn(trip,back,group,now+1);b=pair.view(a).partner;
        pair.expire(now+6);
        require(pair.view(a).status==Status::Voided && pair.view(b).status==Status::Voided,"Expire together");
        a=pair.holdReturn(trip,back,group,now+7);b=pair.view(a).partner;
        fail=true;denied([&]{pair.settle(b,Method::Cash,now+8);});fail=false;
        require(pair.view(a).passes.empty() && pair.view(b).passes.empty(),"Failed pair settlement rolls back both");
        pair.settle(b,Method::Cash,now+8);
        require(pair.view(a).passes.size()==6 && pair.view(b).passes.size()==3,"All nine passes issued");
        auto newBack=pair.rebook(b,{{6,0,1,{}}},now+9);
        auto saved=parseSnapshot(snapshot(pair.data()));
        require(saved.order(a).partner==newBack && saved.order(newBack).partner==a &&
                saved.order(newBack).inbound && saved.order(b).partner==0,"Restore linked replacement");
        pair.refund(newBack,now+10);
        require(pair.view(a).status==Status::Confirmed && ledger(pair.data())==pair.data().total(pair.view(a)),
                "Each direction remains usable independently");
        pair.refund(a,now+11);
        a=pair.holdReturn(trip,back,group,now+12);b=pair.view(a).partner;
        pair.cancel(5,now+13);
        require(!pair.view(a).occupied() && !pair.view(b).occupied(),"Cancelled return releases both holds");
        // TC-10: T14 arrives at 11:00, N25 leaves at 11:35, plus a later rescue service.
        const auto date=civilDate(2030,1,7);
        State network{{"Edinburgh","Dundee","Aberdeen"},
            {{"TAY",{{"Edinburgh",0,0,0},{"Dundee",100,100,850}}},
             {"NORTH",{{"Dundee",0,0,0},{"Aberdeen",94,94,950}}}},
            {{1,"T14","TAY",date+560,4},{2,"N25","NORTH",date+695,4},{3,"N26","NORTH",date+730,4}},{}};
        Desk delayed(network,[&](const State&){require(!fail,"Cannot save");},{Role::Manager,"mgr"});
        const Trip direct{{1,0,1,{}},{2,0,1,{}}};
        const auto ticket=delayed.buy(direct,2,"Cameron",date);
        const auto pending=delayed.hold(direct,{{"Em"}},date+1);
        denied([&]{delayed.delay(1,721,date+2);});
        denied([&]{desk.delay(2,30,now+1);});
        auto beforeDelay=snapshot(delayed.data());
        fail=true;denied([&]{delayed.delay(1,25,date+2);});fail=false;
        require(snapshot(delayed.data())==beforeDelay,"Failed delay rolls back");
        require(delayed.delay(1,25,date+2)==std::vector<int>{ticket} &&
                delayed.view(pending).status==Status::Voided && atRisk(delayed.data(),delayed.view(ticket)) &&
                delayed.data().depart(direct[1])-delayed.data().arrive(direct[0])==10,"TC-10: 35 -> 10 minutes");
        require(currentPasses(delayed.data(),delayed.view(ticket),date+2)==std::vector<int>({0,1}),
                "At-risk tickets include only the valid first coach");
        require(currentPasses(delayed.data(),delayed.view(ticket),date+585).empty(),
                "Do not offer a missed transfer");
        auto late=parseSnapshot(snapshot(delayed.data()));
        denied([&]{delayed.buy(direct,1,"Too late",date+3);});
        Desk refund(late,[](const State&){},{Role::Manager,"mgr"});
        refund.refund(ticket,date+3);
        require(ledger(refund.data())==0,"Unused delay refund in full");
        delayed.delay(1,15,date+4);
        require(!atRisk(delayed.data(),delayed.view(ticket)),"20 minutes is a valid connection");
        delayed.delay(1,25,date+5);
        auto oldPass=delayed.view(ticket).passes[0].code;
        delayed.checkIn(1,oldPass,date+540);
        auto choices=connections(delayed.data(),ticket,date+590);
        require(choices.size()==1 && choices[0][1].shift==3,"Offer valid second leg only");
        const auto rescued=delayed.rebook(ticket,choices.front(),date+590);
        require(delayed.view(rescued).passes[0].checked==date+540 && booked(delayed.data(),1,0)==2 &&
                booked(delayed.data(),2,0)==0 && booked(delayed.data(),3,0)==2 && ledger(delayed.data())==3600,
                "Retain prior boarding, free only the second leg");
        denied([&]{delayed.checkIn(1,oldPass,date+550);});
        require(currentPasses(delayed.data(),delayed.view(rescued),date+700)==std::vector<int>({2}),
                "Only the first rider boarded and may present the replacement pass");
        delayed.checkIn(3,delayed.view(rescued).passes[2].code,date+700);
        require(parseSnapshot(snapshot(delayed.data())).order(rescued).passes[2].checked==date+700,
                "Complete the recovered connection");
        std::cout<<"PASS  TC-06..09 mixed fares, partial refund, standby, exchange, undo, rollback and ledger\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
