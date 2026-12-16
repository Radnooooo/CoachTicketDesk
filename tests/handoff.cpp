// End-to-end handoff with real account checks, exclusive writer locks,
// persistent data and two independently built storage adapters.
#include "accounts.hpp"
#include "../cli/storage.hpp"
#include "snapshot.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <iostream>

namespace {
using namespace coach;
template<class F> void reject(F command) {
    try{command();}catch(const Error&){return;}
    throw Error("Expected a rejected transaction.");
}
void exercise(const QString& folder) {
    const auto path=std::filesystem::u8path(folder.toStdString());
    const QDate start(2026,12,31);
    const auto now=at(start,QTime(23,38));
    const auto departure=now+42; // New Year's Day at 00:20, inside the gate window
    const Leg ride{1,0,1,{}};
    int order=0,standby=0;
    std::string boarded,unused,replacement;
    {
        Storage store(folder);
        Accounts users(folder);
        const auto manager=users.setup("office","sample-manager-pass");
        users.add(manager,"gate",Role::Clerk,"sample-gate-pass");
        users.registerPassenger("rider","sample-rider-pass");
        users.registerPassenger("next","sample-next-pass");
        Desk desk({},[&](const State& s){store.save(s);},manager);
        desk.station("Start");
        desk.station("City");
        desk.route({"R",{{"Start",0,0,0},{"City",45,45,1001}}});
        require(desk.schedule({0,"N11","R",departure,2},now)==1,"Seed one coach");
    }
    {
        console::Files files(path);
        auto rider=files.login("rider","sample-rider-pass");
        Desk client(files.load(at(start)),[&](const State& s){files.save(s);},rider);
        order=client.hold({ride},{{"Jo"},{"Lin",FareType::Student}},now+1);
        client.settle(order,Method::Cash,now+2);
        boarded=client.view(order).passes[0].code;
        unused=client.view(order).passes[1].code;
        require(client.data().log.back().amount==1802 && client.data().log.back().method==Method::SelfService,
                "Passenger sale and student fare");
        reject([&]{client.checkIn(1,boarded,now+3);});
    }
    {
        Storage store(folder);
        auto next=Accounts(folder).login("next","sample-next-pass");
        Desk client(store.load(start),[&](const State& s){store.save(s);},next);
        reject([&]{client.view(order);});
        standby=client.join(ride,1,"Kim",now+4);
        require(queuePosition(client.data(),client.view(standby),now+4)==1,"Full group is waiting");
    }
    {
        Storage store(folder);
        auto clerk=Accounts(folder).login("gate","sample-gate-pass");
        Desk gate(store.load(start),[&](const State& s){store.save(s);},clerk);
        gate.checkIn(1,boarded,now+6);
        reject([&]{gate.checkIn(1,boarded,now+7);});
    }
    {
        console::Files files(path);
        auto rider=files.login("rider","sample-rider-pass");
        Desk client(files.load(at(start)),[&](const State& s){files.save(s);},rider);
        require(client.view(order).passes.front().checked==now+6,"CLI sees desktop check-in");
        reject([&]{client.refund(order,now+8);});
        require(client.refundRiders(order,{1},now+9)==std::vector<int>{standby},
                "Release just the student seat and promote exactly one party");
        reject([&]{client.view(standby);});
        require(queueCsv(client.data()).find("Kim")==std::string::npos,"Resolved queue entry leaves the CSV");
    }
    {
        Storage store(folder);
        auto next=Accounts(folder).login("next","sample-next-pass");
        Desk client(store.load(start.addDays(1)),[&](const State& s){store.save(s);},next);
        const auto& o=client.view(standby);
        replacement=o.passes.at(0).code;
        require(o.promoted && replacement!=unused && o.status==Status::Confirmed,
                "Waiting passenger has a newly issued ticket after reopening");
    }
    {
        Storage store(folder);
        auto clerk=Accounts(folder).login("gate","sample-gate-pass");
        Desk gate(store.load(start.addDays(1)),[&](const State& s){store.save(s);},clerk);
        reject([&]{gate.checkIn(1,unused,now+25);});
        gate.checkIn(1,replacement,now+26);
        reject([&]{gate.undoCheckIn(1,boarded,departure);});
        reject([&]{gate.refund(standby,departure);});
        const auto first=at(start);
        const auto totals=periodReport(gate.data(),first,first+day,departure+1).total;
        // 1802 paid, 801 returned, 1001 promoted. Two travellers actually boarded.
        require(totals.collected==2803 && totals.returned==801 && totals.fares==2002 &&
                totals.due==2 && totals.missed==0 && totals.occupied==2,"Cross-year ledger and boarding totals");
        require(store.warning().isEmpty(),"CSV mirrors available");
    }
}
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    try {
        QTemporaryDir dir;
        coach::require(dir.isValid(),"Temporary account folder unavailable");
        exercise(dir.path());
        std::cout<<"PASS  console and Qt handoff across users, check-in, refund, promotion and New Year\n";
    }catch(const std::exception& e){std::cerr<<"FAIL  "<<e.what()<<'\n';return 1;}
}
