#include "desk.hpp"
#include <iostream>
using namespace coach;
namespace {
template<class F>void denied(F f) {
    try{f();}catch(const Error&){return;}
    throw Error("Expected command to be rejected");
}
}
int main() {
    try {
        constexpr Minute now=30000000;
        State s{{"A","B","C"},{{"R",{{"A",0,0,0},{"B",30,30,1051},{"C",60,60,1637}}}},
            {{1,"A1","R",now+30,3},{2,"B1","R",now+65,3},{3,"C1","R",now+55,6}},{}};
        bool fail=false;
        Desk desk(s,[&](const State&){require(!fail,"no save");},{Role::Manager,"admin"});
        const auto group=std::vector<Rider>{{"A"},{"B",FareType::Child},{"C",FareType::Student}};
        const Trip through{{1,0,1,{}},{2,1,2,{}}};
        const int total=1051+526+841+586+293+469;
        int hold=desk.hold(through,group,now);
        require(desk.view(hold).holdUntil==now+5 && desk.data().total(desk.view(hold))==total &&
                available(desk.data(),through.front()).empty() && desk.view(hold).passes.empty(),"Mixed fare and linked hold");
        denied([&]{desk.hold(through,group,now);});
        denied([&]{desk.settle(hold,Method::Card,now+5);});
        require(!desk.expire(now+4) && desk.expire(now+5) && !desk.expire(now+5),"Unique expiration");
        require(desk.view(hold).status==Status::Voided && available(desk.data(),through[1]).size()==3,"Release all legs");
        int other=desk.hold(through,group,now+6);desk.release(other,now+6);
        denied([&]{desk.settle(other,Method::Cash,now+6);});
        int id=desk.hold(through,group,now+7);
        fail=true;denied([&]{desk.settle(id,Method::Cash,now+8);});fail=false;
        require(desk.view(id).status==Status::Pending && desk.view(id).passes.empty(),"Atomic settlement");
        desk.settle(id,Method::Card,now+8);
        denied([&]{desk.settle(id,Method::Card,now+8);});
        const auto tickets=desk.view(id).passes;
        require(tickets.size()==6 && desk.data().log.back().amount==total,"Six valid passes");
        denied([&]{desk.checkIn(2,tickets[3].code,now+8);});
        denied([&]{desk.checkIn(2,tickets[0].code,now+8);});
        denied([&]{desk.checkIn(1,"UNKNOWN",now+8);});
        Desk visitor(desk.data(),[](const State&){},{Role::Passenger,"traveller"});
        denied([&]{visitor.checkIn(1,tickets[0].code,now+9);});
        desk.checkIn(1,tickets[0].code,now+9);
        denied([&]{desk.checkIn(1,tickets[0].code,now+10);});
        denied([&]{desk.refund(id,now+10);});denied([&]{desk.cancel(2,now+10);});
        denied([&]{desk.checkIn(1,tickets[1].code,now+30);});
        desk.checkIn(2,tickets[3].code,now+80);
        Desk change(s,[](const State&){},{Role::Manager,"admin"});
        int old=change.hold(through,group,now);change.settle(old,Method::Cash,now);
        const auto code=change.view(old).passes.front().code;
        change.cancel(1,now+1);
        int replacement=change.rebook(old,{{3,0,2,{}}},now+2);
        require(change.view(replacement).riders[1].type==FareType::Child,"Keep fare types");
        denied([&]{change.checkIn(1,code,now+3);});
        auto freshCode=change.view(replacement).passes.front().code;
        change.refund(replacement,now+4);denied([&]{change.refund(replacement,now+4);});
        denied([&]{change.checkIn(3,freshCode,now+5);});
        int sum=0;for(const auto& e:change.data().log)sum+=e.amount;
        require(sum==0,"Sale plus adjustment minus refund must settle to zero");
        Desk wait(s,[](const State&){},{Role::Clerk,"agent"});
        wait.hold(through,group,now+28);
        int q=wait.join(through[1],1,"Wait",now+28);
        wait.expire(now+30);
        require(wait.view(q).promoted && wait.view(q).passes.size()==1 && wait.data().log.back().kind==Activity::Promotion,
                "Departure expires holds and promotes the second coach queue");
        std::cout<<"PASS  holds, mixed fares, expiry, QR references, boarding checks, settlement, invalidation and balance\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
