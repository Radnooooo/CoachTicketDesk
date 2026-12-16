// Calculate fares in pence, validate issued tickets and enforce hold and boarding windows.
#include "desk.hpp"
#include <algorithm>
#include <random>
#include <set>
#include <utility>

namespace coach {
int priceFor(int amount,FareType type) {
    require(amount>=0 && amount<=2000000,"Invalid fare.");
    require(type==FareType::Adult || type==FareType::Student || type==FareType::Child,"Choose a fare type.");
    const int percent=type==FareType::Child?50:type==FareType::Student?80:100;
    return (amount*percent+50)/100;
}
int State::groupFare(const Trip& trip,const std::vector<Rider>& riders) const {
    int sum=0;
    for(const auto& l:trip) {
        const auto base=fare({l});
        for(const auto& passenger:riders)sum+=priceFor(base,passenger.type);
    }
    return sum;
}
int State::total(const Order& order) const {return groupFare(order.trip,order.riders);}
int State::remaining(const Order& order) const {return groupFare(order.trip,order.travelling());}
bool Order::boarded(int rider) const {
    require(rider>=0 && rider<party,"Unknown traveller.");
    for(size_t i=size_t(rider);i<passes.size();i+=party)if(passes[i].checked)return true;
    return false;
}
int Order::activeCount() const {
    return party-int(std::count_if(riders.begin(),riders.end(),[](const Rider& r){return r.refunded;}));
}
std::vector<Rider> Order::travelling() const {
    std::vector<Rider> result;
    for(const auto& p:riders)if(!p.refunded)result.push_back(p);
    return result;
}
Trip Order::activeTrip() const {
    Trip result=trip;
    for(auto& l:result) {
        std::vector<int> seats;
        for(size_t i=0;i<l.seats.size();++i)if(!riders.at(i).refunded)seats.push_back(l.seats[i]);
        l.seats=std::move(seats);
    }
    return result;
}
bool Order::scanned() const {
    return std::any_of(passes.begin(),passes.end(),[](const auto& p){return p.checked!=0;});
}

namespace {
bool issued(const Order& o) {
    return o.status==Status::Confirmed || o.status==Status::Rebooked ||
           o.status==Status::Refunded || o.status==Status::Disrupted;
}
std::string passId() {
    // No names or fare data in the symbol. A ticket is only valid against this desk's records.
    static thread_local std::random_device device;
    constexpr char alphabet[]="23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::uniform_int_distribution<int> symbol(0,31);
    std::string id="T";
    for(int i=0;i<16;++i) { if(i%4==0)id.push_back('-');id+=alphabet[symbol(device)]; }
    return id;
}
}
void issuePasses(Order& o) {
    require(o.passes.empty() && o.status==Status::Confirmed,"Tickets already issued or not confirmed.");
    for(size_t i=0;i<o.trip.size()*size_t(o.party);++i)o.passes.push_back({passId()});
}
void migrateRiders(Order& o) {
    require(o.party>0 && o.party<=maxParty,"Invalid group size.");
    if(o.riders.empty()) {
        o.riders.push_back({o.name});
        for(int i=1;i<o.party;++i)o.riders.push_back({"Guest "+std::to_string(i+1)});
    }
    if(issued(o) && o.passes.empty()) {
        // Pre-v4 snapshots had no individual passes. Keep their references stable.
        for(size_t i=0;i<o.trip.size()*size_t(o.party);++i)
            o.passes.push_back({"L-"+std::to_string(o.id)+"-"+std::to_string(i+1)});
    }
}

void validateSales(const State& s) {
    std::set<std::string> keys;
    std::set<std::pair<int,int>> refunds;
    for(const auto& o:s.orders) {
        require(o.riders.size()==size_t(o.party) && o.riders.front().name==o.name,"Check passenger details.");
        for(const auto& r:o.riders) {
            require(!r.name.empty() && r.name.size()<=96 && r.name.front()!=' ' && r.name.back()!=' ' &&
                    std::none_of(r.name.begin(),r.name.end(),[](unsigned char c){return c<32 || c==127;}),
                    "Enter a name for each traveller (up to 96 UTF-8 bytes).");
            priceFor(0,r.type);
        }
        require(o.activeCount()>0 && (issued(o) || o.activeCount()==o.party),"Invalid group refund.");
        for(int i=0;i<o.party;++i)if(o.riders[i].refunded) {
            require(!o.boarded(i),"A checked-in passenger cannot be refunded.");
            refunds.emplace(o.id,i);
        }
        require(o.status==Status::Pending ?
            o.holdUntil>o.created && o.holdUntil<=s.depart(o.trip.front()) && o.holdUntil<=o.created+5 :
            o.holdUntil==0,"Invalid seat hold.");
        require(o.passes.size()==(issued(o)?o.trip.size()*size_t(o.party):0),"Incomplete ticket set.");
        for(size_t i=0;i<o.passes.size();++i) {
            const auto& p=o.passes[i];
            require(!p.code.empty() && p.code.size()<=25 &&
                    p.code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==std::string::npos &&
                    keys.insert(p.code).second,"Invalid or duplicate ticket number.");
            if(!p.checked)continue;
            auto depart=s.depart(o.trip.at(i/size_t(o.party)));
            const int delay=s.shift(o.trip.at(i/size_t(o.party)).shift).delay;
            // An already scanned first leg can be retained when replacing a missed connection.
            require((o.status==Status::Confirmed || o.status==Status::Rebooked) &&
                    p.checked>=o.created && p.checked>=depart-delay-60 && p.checked<depart,
                    "Invalid check-in record.");
            if(i>=size_t(o.party))require(o.passes.at(i-o.party).checked!=0,"Missing first boarding.");
        }
    }
    // Do not double-count a replayed charge or refund on backup import.
    // Legacy tickets can have no sale event, but never two for one order.
    std::set<int> sales,returns,exchanges;
    for(const auto& e:s.log) {
        require(e.when>0 && e.when<100000000 && !e.actor.empty() && e.actor.size()<=96 &&
            e.kind>=Activity::Hold && e.kind<=Activity::Delay && e.method>=Method::None && e.method<=Method::Standby &&
            e.amount>=-16000000 && e.amount<=16000000 && e.note.size()<=256, "Invalid desk history.");
        if(e.order)s.order(e.order);
        if(e.service)s.shift(e.service);
        require(e.rider==-1 || e.kind==Activity::PartialRefund,"Unexpected traveller index.");
        if(e.kind==Activity::PartialRefund) {
            const auto& o=s.order(e.order);
            require(refunds.erase({o.id,e.rider})==1 && e.method!=Method::None &&
                    e.amount==-s.groupFare(o.trip,{o.riders.at(e.rider)}),"Invalid partial refund.");
        } else if(e.kind==Activity::Sale || e.kind==Activity::Promotion) {
            const auto& o=s.order(e.order);
            require(sales.insert(o.id).second && issued(o) && o.promoted==(e.kind==Activity::Promotion) &&
                    e.amount==s.total(o) && e.method!=Method::None,"Invalid simulated sale.");
        } else if(e.kind==Activity::Refund) {
            const auto& o=s.order(e.order);
            require(returns.insert(o.id).second && o.status==Status::Refunded &&
                    e.amount==-s.remaining(o) && e.method!=Method::None,"Invalid simulated refund.");
        } else if(e.kind==Activity::Exchange) {
            const auto& original=s.order(e.order);
            require(exchanges.insert(original.id).second && original.status==Status::Rebooked &&
                    e.amount==s.total(s.order(original.replacement))-s.remaining(original),"Invalid fare adjustment.");
        } else require(e.amount==0 && e.method==Method::None,"Unexpected monetary adjustment.");
    }
    require(refunds.empty(),"Missing passenger refund history.");
}

Method Desk::channel(Method method) const {
    if(!session_.staff())return Method::SelfService;
    require(method==Method::Cash || method==Method::Card,"Choose a simulated entry type.");
    return method;
}
void Desk::settle(int id,Method method,Minute now) {
    const auto& current=view(id);
    require(current.status==Status::Pending && current.created<=now && current.holdUntil>now,"Hold expired or already processed.");
    State next=state_;
    for(auto& o:next.orders)if(o.id==id || o.id==current.partner) {
        require(o.status==Status::Pending && o.holdUntil>now,"Hold expired or already processed.");
        checkTrip(state_,o.trip,now,o.party);
        require(fitsPartner(state_,o,o.trip),"Return times no longer fit.");
        o.status=Status::Confirmed;o.holdUntil=0;issuePasses(o);
        next.log.push_back({now,session_.user,Activity::Sale,o.id,0,next.total(o),channel(method)});
    }
    commit(std::move(next));
}
void Desk::release(int id,Minute now) {
    const auto& current=view(id);
    require(current.status==Status::Pending,"Only a pending booking can be released.");
    State next=state_;
    for(auto& o:next.orders)if(o.id==id || o.id==current.partner) {
        o.status=Status::Voided;o.holdUntil=0;
        next.log.push_back({now,session_.user,Activity::Release,o.id});
    }
    promote(next,now);commit(std::move(next));
}
bool Desk::expire(Minute now) {
    auto expired=[&](const auto& o){return o.status==Status::Pending && o.holdUntil<=now;};
    if(std::none_of(state_.orders.begin(),state_.orders.end(),expired))return false;
    State next=state_;
    for(auto& o:next.orders)if(expired(o)){
        o.status=Status::Voided;o.holdUntil=0;
        next.log.push_back({now,"system",Activity::Release,o.id,0,0,Method::None,"Timed out"});
    }
    promote(next,now);commit(std::move(next));
    return true;
}
Scan locate(const State& s,const std::string& code) {
    for(const auto& o:s.orders)for(int i=0;i<int(o.passes.size());++i)
        if(o.passes.at(i).code==code)return {o.id,i/o.party,i%o.party};
    throw Error("Ticket number not found at this desk.");
}
Scan Desk::checkIn(int service,const std::string& pass,Minute now) {
    require(session_.staff(),"Ticket agent access required.");
    const auto found=locate(state_,pass);
    const auto& order=view(found.order);
    require(order.status==Status::Confirmed && !order.riders[found.rider].refunded,"This ticket has been voided.");
    const auto& leg=order.trip.at(found.leg);
    require(leg.shift==service,"Wrong service or date. Check the selected departure.");
    const auto index=found.leg*order.party+found.rider;
    require(!order.passes.at(index).checked,"Already checked in. Do not board twice.");
    require(!found.leg || !atRisk(state_,order),"Connection at risk. Choose another coach before boarding.");
    require(!found.leg || order.passes.at(found.rider).checked,"First coach not checked in.");
    require(!found.leg || state_.arrive(order.trip.front())<=now,"First coach has not arrived yet.");
    require(state_.depart(leg)>now,"This shift has departed");
    require(state_.depart(leg)-60<=now,"Check-in opens 60 minutes before boarding.");
    State next=state_;
    for(auto& o:next.orders)if(o.id==found.order)o.passes.at(index).checked=now;
    next.log.push_back({now,session_.user,Activity::CheckIn,found.order,service,0,Method::None,
                        "Seat "+std::to_string(leg.seats.at(found.rider))});
    commit(std::move(next));return found;
}
void Desk::undoCheckIn(int service,const std::string& pass,Minute now) {
    require(session_.staff(),"Ticket agent access required.");
    const auto found=locate(state_,pass);
    const auto& original=view(found.order);
    const auto& leg=original.trip.at(found.leg);
    const int slot=found.leg*original.party+found.rider;
    const auto checked=original.passes.at(slot).checked;
    require(original.status==Status::Confirmed && leg.shift==service && checked && checked<=now,
            "Select a checked-in passenger on this service.");
    require(state_.depart(leg)>now,"This shift has departed");
    for(int i=slot+original.party;i<int(original.passes.size());i+=original.party)
        require(!original.passes[i].checked,"A later coach has already been boarded.");
    State next=state_;
    for(auto& o:next.orders)if(o.id==found.order)o.passes[slot].checked=0;
    next.log.push_back({now,session_.user,Activity::UndoCheckIn,found.order,service,0,Method::None,
                        "Seat "+std::to_string(leg.seats[found.rider])});
    commit(std::move(next));
}
std::vector<int> currentPasses(const State& s,const Order& o,Minute now) {
    std::vector<int> result;
    if(o.status!=Status::Confirmed)return result;
    const bool risky=atRisk(s,o);
    for(int leg=0;leg<int(o.trip.size());++leg) {
        if(s.depart(o.trip[leg])<=now || (leg && risky))continue;
        for(int i=0;i<o.party;++i) {
            if(o.riders[i].refunded)continue;
            // Before the first departure we can issue both passes. Afterwards
            // the second pass is useful only to riders who boarded the first.
            if(leg && s.depart(o.trip.front())<=now && !o.passes[i].checked)continue;
            result.push_back(leg*o.party+i);
        }
    }
    return result;
}
void Desk::recordExport(int order,Minute now) {
    require(!currentPasses(state_,view(order),now).empty(),"Only active tickets can be exported.");
    State next=state_;
    next.log.push_back({now,session_.user,Activity::Export,order});commit(std::move(next));
}
} // namespace coach
