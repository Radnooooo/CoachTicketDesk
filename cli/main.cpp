// Interactive console entry. All changes go through Desk so GUI and console
// apply the same ownership, inventory, time and validation rules.
#include "storage.hpp"
#include "analytics.hpp"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace coach::console {
namespace {
using std::cout;
using std::string;
struct EndInput {};
Minute now() {
    const auto t=std::time(nullptr);
    std::tm local{};
#ifdef _MSC_VER
    require(localtime_s(&local,&t)==0,"Clock unavailable.");
#else
    const auto* value=std::localtime(&t);
    require(value!=nullptr,"Clock unavailable.");
    local=*value;
#endif
    return civilDate(local.tm_year+1900,local.tm_mon+1,local.tm_mday)+local.tm_hour*60+local.tm_min;
}
Minute today(){return now()/day*day;}
string line(const string& prompt,bool secret=false) {
    cout<<prompt<<": "<<std::flush;
    string text;
    if(!std::getline(std::cin,text))throw EndInput{};
    require(text.size()<=512,"Input too long.");
    if(secret)return text;
    auto first=text.find_first_not_of(" \t\r");
    return first==string::npos?"":text.substr(first,text.find_last_not_of(" \t\r")-first+1);
}
int integer(const string& s,int lo,int hi) {
    int n=0;
    auto parsed=std::from_chars(s.data(),s.data()+s.size(),n);
    require(parsed.ec==std::errc{} && parsed.ptr==s.data()+s.size() && n>=lo && n<=hi,
            "Use a whole number between "+std::to_string(lo)+" and "+std::to_string(hi)+".");
    return n;
}
int ask(const string& label,int lo=1,int hi=100000000){return integer(line(label),lo,hi);}
Minute date() {
    const auto text=line("Date YYYY-MM-DD (blank = tomorrow)");
    if(text.empty())return today()+day;
    require(text.size()==10 && text[4]=='-' && text[7]=='-',"Use YYYY-MM-DD.");
    return civilDate(integer(text.substr(0,4),1970,2160),integer(text.substr(5,2),1,12),integer(text.substr(8),1,31));
}
int clockTime() {
    const auto s=line("Departure HH:MM");
    require(s.size()==5 && s[2]==':',"Use HH:MM.");
    return integer(s.substr(0,2),0,23)*60+integer(s.substr(3),0,59);
}
string lower(string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
bool confirm(){return lower(line("Confirm [y/N]"))=="y";}
string money(std::int64_t pence) {
    std::ostringstream out;
    if(pence<0){out<<'-';pence=-pence;}
    out<<"GBP "<<pence/100<<'.'<<std::setw(2)<<std::setfill('0')<<pence%100;
    return out.str();
}
void timetable(const State& s,const string& term={}) {
    const auto clock=now();
    auto shifts=s.shifts;
    std::stable_sort(shifts.begin(),shifts.end(),[](const auto& a,const auto& b){return a.expected()<b.expected();});
    int matches=0;
    for(const auto& service:shifts) {
        const auto& stops=s.stops(service.id);
        if(lower(service.number).find(term)==string::npos && lower(stops.back().station).find(term)==string::npos)continue;
        const auto peak=peakLoad(s,service.id);
        ++matches;
        cout<<"#"<<service.id<<"  "<<service.number<<"  "<<dateStamp(service.expected())<<" "<<timeStamp(service.expected())
            <<"  "<<stops.front().station<<" -> "<<stops.back().station<<"  "<<stops.back().arrival<<" min"
            <<"  booked "<<peak.sold<<'/'<<service.capacity<<"  occupied "<<peak.occupied<<"  "<<statusText(service,clock)<<'\n';
    }
    if(!matches)cout<<"No matching services.\n";
}
void describe(const State& s,const Trip& trip) {
    for(const auto& l:trip) {
        cout<<s.shift(l.shift).number<<" "<<dateStamp(s.depart(l))<<" "<<timeStamp(s.depart(l))
            <<" "<<s.stops(l.shift)[l.from].station<<" -> "<<s.stops(l.shift)[l.to].station<<" "<<timeStamp(s.arrive(l));
        if(!l.seats.empty())cout<<" seats";
        for(int n:l.seats)cout<<" "<<n;
        cout<<" | ";
    }
}
void display(const Desk& desk,const Order& order) {
    const auto& s=desk.data();
    static const char* states[]={"Confirmed","Waiting","Refunded","Withdrawn","Disrupted","Rebooked","Closed","Held","Released"};
    cout<<"Order "<<order.id<<"  "<<states[int(order.status)]<<"  "<<order.name<<" x"<<order.activeCount()<<"  ";
    describe(s,order.activeTrip());cout<<money(s.remaining(order))<<'\n';
    if(order.partner)cout<<(order.inbound?"Outward":"Return")<<" order: "<<order.partner<<'\n';
    if(atRisk(s,order))cout<<"Connection at risk. Use Change journey for another coach.\n";
    if(order.status==Status::Waiting)cout<<"Queue position: "<<queuePosition(s,order,now())<<'\n';
    for(const auto i:currentPasses(s,order,now())) {
        const auto& ticket=order.passes[i];
        cout<<"   P"<<i%order.party+1<<"  "<<order.riders[i%order.party].name<<" | "
            <<s.shift(order.trip[i/order.party].shift).number<<"  "
            <<ticket.code<<(ticket.checked?" checked in":"")<<'\n';
    }
}
void orders(const Desk& desk,bool queue=false) {
    int count=0;
    for(const auto& o:desk.data().orders)if(desk.visible(o) && (o.status==Status::Waiting)==queue) {
        display(desk,o);++count;
    }
    if(!count)cout<<"No records.\n";
}
void sell(Desk& desk) {
    const auto& s=desk.data();
    const int service=ask("Service ID (0 = search by stop)",0);
    Trip trip;
    int party=1;
    bool standby=false;
    if(service) {
        const auto& stops=s.stops(service);
        trip={{service,0,int(stops.size())-1,{}}};
        checkTrip(s,trip,now(),1);
        party=ask("Travellers",1,maxParty);
        checkTrip(s,trip,now(),party);
        standby=int(available(s,trip[0]).size())<party;
    } else {
        for(const auto& name:s.stations)cout<<name<<"  ";
        cout<<'\n';
        auto station=[&](const string& prompt) {
            const auto key=lower(line(prompt));
            for(const auto& name:s.stations)if(lower(name)==key)return name;
            throw Error("Unknown station.");
        };
        const auto from=station("From");
        const auto to=station("To");
        const auto start=date();
        party=ask("Travellers",1,maxParty);
        auto results=search(s,{from,to,start,start+day,party,Sort::Earliest},now());
        auto& options=results.journeys;
        const auto free=options.size();
        options.insert(options.end(),results.standby.begin(),results.standby.end());
        require(!options.empty(),"No journeys on that date.");
        for(size_t i=0;i<options.size();++i) {
            cout<<i+1<<(i<free?"  ":"  WAITING LIST  ");describe(s,options[i]);
            cout<<"adult "<<money(s.fare(options[i]))<<'\n';
        }
        auto choice=ask("Journey (0 to return)",0,int(options.size()));
        if(!choice)return;
        standby=size_t(choice)>free;
        trip=options[choice-1];
    }
    if(standby)cout<<"Not enough seats. Join the waiting list for the whole group.\n";
    std::vector<Rider> people;
    for(int i=0;i<party;++i) {
        const auto name=line("Traveller "+std::to_string(i+1));
        require(!name.empty(),"Enter every name.");
        people.push_back({name,FareType(ask("1 Adult / 2 Student / 3 Child",1,3)-1)});
    }
    if(!standby)for(auto& l:trip)l.seats=recommendSeats(s,l,party,Strategy::LowFragmentation,Preference::Together);
    describe(s,trip);
    cout<<(standby?"If promoted: ":"Total: ")<<money(s.groupFare(trip,people))<<'\n';
    if(!confirm())return;
    const int id=standby?desk.join(trip.front(),party,people.front().name,now(),people):desk.hold(trip,people,now());
    if(!standby)desk.settle(id,Method::Cash,now());
    display(desk,desk.view(id));
}
void manage(Desk& desk) {
    require(desk.session().manager(),"Manager access required.");
    const int option=ask("1 Add station / 2 Add route / 3 Add service / 4 Capacity / 5 Cancel service\n"
                         "6 Repeat service / 7 Set delay",1,7);
    if(option==1)desk.station(line("New station"));
    else if(option==2) {
        Route r{line("Route code"),{}};
        int n=ask("Number of stops",2,30);
        for(int i=0;i<n;++i) {
            Stop stop{line("Station")};
            if(i) {
                stop.arrival=ask("Arrival minutes from start",1,2880);
                stop.departure=i==n-1?stop.arrival:ask("Departure minutes from start",stop.arrival,2880);
                stop.fare=ask("Cumulative fare in pence",1,1000000);
            }
            r.stops.push_back(stop);
        }
        desk.route(r);
    } else if(option==3 || option==6) {
        for(const auto& r:desk.data().routes)cout<<r.code<<"  "<<r.stops.front().station<<" -> "<<r.stops.back().station<<'\n';
        Shift shift;
        shift.route=line("Route code");shift.number=line("Service number");
        shift.start=date();shift.start+=clockTime();
        shift.capacity=ask("Seat capacity",1,maxSeats);
        if(option==6) {
            cout<<"Last date (inclusive)\n";
            const auto last=date();
            const auto frequency=ask("1 Every day / 2 Weekdays / 3 Weekends",1,3);
            auto batch=recurring(shift,last,frequency==1?127u:frequency==2?31u:96u);
            auto rejected=conflicts(desk.data(),batch,now());
            cout<<batch.size()<<" services proposed. Conflicts: "<<rejected.size()<<'\n';
            for(auto t:rejected)cout<<"  "<<dateStamp(t)<<'\n';
            require(rejected.empty(),"Change the dates or service number. No services added.");
            if(confirm()){
                desk.scheduleMany(batch,now());
                cout<<batch.size()<<" services added.\n";
            }
            return;
        }
        const int id=desk.schedule(shift,now());cout<<"Service ID "<<id<<'\n';
    } else {
        auto service=desk.data().shift(ask("Service ID"));
        if(option==7) {
            const int delay=ask("Delay from scheduled departure in minutes",0,720);
            cout<<service.number<<" expected at "<<dateStamp(service.start+delay)<<" "<<timeStamp(service.start+delay)<<'\n';
            if(!confirm())return;
            auto affected=desk.delay(service.id,delay,now());
            cout<<affected.size()<<" bookings at risk.\n";
        } else if(option==4) {
            service.capacity=ask("New capacity",1,maxSeats);desk.schedule(service,now());
        } else {
            auto affected=impact(desk.data(),service.id,now());
            cout<<"Affected travellers: "<<affected.travellers<<"; waiting: "<<affected.waiting<<'\n';
            if(!confirm())return;
            desk.cancel(service.id,now());
        }
    }
    cout<<"Schedule updated.\n";
}
void refund(Desk& desk) {
    const int id=ask("Order ID");
    const auto& order=desk.view(id);
    display(desk,order);
    const bool group=order.status==Status::Confirmed && order.activeCount()>1;
    const auto answer=lower(line(group?"Refund all [y], one traveller [P number, e.g. P2] or cancel [N]":
                                      "Refund this booking [y/N]"));
    std::vector<int> promoted;
    if(answer=="y")promoted=desk.refund(id,now());
    else if(group && answer.size()>1 && answer[0]=='p') {
        int i=integer(answer.substr(1),1,order.party)-1;
        const auto& rider=order.riders[i];
        require(!rider.refunded && !order.boarded(i),"Select an unused active ticket.");
        cout<<"Refund "<<rider.name<<"  "<<money(desk.data().groupFare(order.trip,{rider}))<<'\n';
        if(!confirm())return;
        promoted=desk.refundRiders(id,{i},now());
    } else {
        require(answer.empty() || answer=="n","Enter y, n or an available P number.");
        return;
    }
    cout<<"Refunded. "<<promoted.size()<<" groups promoted.\n";
}
void run(Desk& desk,Files* files) {
    const auto& who=desk.session();
    while(true) {
        desk.expire(now());
        cout<<"\n"<<who.user<<"   1 Timetable   2 Find number/terminal   3 Buy or join queue\n"
              "4 Orders   5 Refund   6 Waiting list   7 Change journey   8 Held seats\n";
        if(who.staff())cout<<"9 Check in or undo\n";
        if(who.manager())cout<<"10 Services   11 Daily report"<<(files?"   12 Add ticket agent":"")<<'\n';
        cout<<"0 Sign out\n";
        try {
            int action=ask("Choose",0,who.manager()?(files?12:11):who.staff()?9:8);
            if(!action)return;
            if(action==1)timetable(desk.data());
            else if(action==2)timetable(desk.data(),lower(line("Service number or terminal")));
            else if(action==3)sell(desk);
            else if(action==4)orders(desk);
            else if(action==5)refund(desk);
            else if(action==6) {
                orders(desk,true);
                const auto id=ask("Withdraw request by order ID (0 = back)",0);
                if(id && confirm())desk.withdraw(id,now());
            } else if(action==7) {
                const int id=ask("Order ID");
                const auto& old=desk.view(id);
                // A delayed connection can be repaired even with the first leg already used.
                auto choices=atRisk(desk.data(),old)?connections(desk.data(),id,now()):std::vector<Trip>{};
                if(exchangeable(desk.data(),old,now())) {
                    for(const auto& option:alternatives(desk.data(),id,now())) {
                        if(std::none_of(choices.begin(),choices.end(),[&](const Trip& c){return sameJourney(c,option);}))
                            choices.push_back(option);
                    }
                }
                require(!choices.empty(),"No replacement found.");
                for(size_t i=0;i<choices.size();++i) {
                    cout<<i+1<<"  ";describe(desk.data(),choices[i]);
                    cout<<"Difference: "<<money(desk.data().groupFare(choices[i],old.travelling())-desk.data().remaining(old))<<'\n';
                }
                const int choice=ask("Journey (0 = back)",0,int(choices.size()));
                if(choice && confirm()) {
                    int ref=desk.rebook(id,choices[choice-1],now());
                    display(desk,desk.view(ref));
                }
            } else if(action==8) {
                const auto id=ask("Held order ID");
                display(desk,desk.view(id));
                const auto move=ask("1 Issue / 2 Release / 0 Back",0,2);
                if(move==1)desk.settle(id,Method::Cash,now());
                if(move==2)desk.release(id,now());
            } else if(action==9) {
                const int service=ask("Service ID");
                auto code=line("Ticket number (or type undo)");
                if(lower(code)=="undo") {
                    code=line("Checked-in ticket number");
                    if(confirm()){desk.undoCheckIn(service,code,now());cout<<"Check-in reversed.\n";}
                    continue;
                }
                auto scan=desk.checkIn(service,code,now());
                cout<<"Checked in: "<<desk.view(scan.order).riders[scan.rider].name<<'\n';
            } else if(action==10)manage(desk);
            else if(action==11) {
                auto data=report(desk.data(),date(),now());
                cout<<"Boardings "<<data.boardings<<"  Waiting "<<data.waiting<<"  Fare "<<money(data.revenue)
                    <<"  Occupancy "<<data.utilization()<<"%\n";
            } else if(action==12 && files) {
                const auto user=line("Agent username");
                files->create(user,line("Passphrase (visible)",true),Role::Clerk,&who);
                cout<<"Ticket agent added.\n";
            }
        }catch(const std::exception& error){cout<<"Cannot complete: "<<error.what()<<'\n';}
    }
}
void practice() {
    Desk demo(practiceDesk(example(today(),true),now()),[](const State&){},{Role::Manager,"practice",true});
    cout<<"Practice desk. Changes are discarded on exit.\n";
    run(demo,nullptr);
}
void start(const std::filesystem::path& root) {
    Files files(root);
    while(true) {
        const bool setup=files.firstRun();
        cout<<(setup?"1 Set up manager":"1 Sign in   2 Register passenger")<<"   3 Practice   0 Exit\n";
        try {
            const auto action=ask("Choose",0,3);
            if(!action)return;
            if(action==3){practice();continue;}
            require(!setup || action==1,"Set up the first manager.");
            auto name=line("Username");
            auto pw=line("Passphrase (visible)",true);
            Session user=setup?files.create(name,pw,Role::Manager):
                action==2?files.create(name,pw,Role::Passenger):files.login(name,pw);
            Desk desk(files.load(today()),[&](const State& state){files.save(state);},user);
            run(desk,&files);
        }catch(const std::exception& e){cout<<"Cannot open desk: "<<e.what()<<'\n';}
    }
}
} // namespace
} // namespace coach::console

int main(int argc,char** argv) {
    using namespace coach::console;
    try {
        std::cout<<"Coach Ticket Desk | Local simulation | "<<coach::dateStamp(now())<<'\n';
        if(argc==1)start("data");
        else if(argc==2 && std::string(argv[1])=="--practice")practice();
        else if(argc==3 && std::string(argv[1])=="--data-dir")start(std::filesystem::u8path(argv[2]));
        else {
            std::cerr<<"Usage: coach_cli [--practice | --data-dir DIRECTORY]\n";
            return 2;
        }
    }catch(const EndInput&) {std::cout<<"\nClosed.\n";}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
    return 0;
}
