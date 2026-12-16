// Treat the snapshot as an external input. Alter the encoded data independently
// of Desk, then check that no malformed record reaches either user interface.
#include "snapshot.hpp"
#include "json.hpp"
#include <iostream>

using namespace coach;
namespace {
int rejected=0;
template<class F> void reject(F command) {
    try{command();}catch(const Error&){++rejected;return;}
    throw Error("Invalid input unexpectedly accepted.");
}
std::string replaceOnce(std::string value,const std::string& old,const std::string& updated) {
    const auto pos=value.find(old);
    require(pos!=std::string::npos,"Fixture no longer contains "+old);
    return value.replace(pos,old.size(),updated);
}
void rejectJson(const std::string& value){reject([&]{Json::parse(value);});}
}
int main() {
    try {
        for(const char* invalid:{"","null","[1,]","{}true","01","-01","1.0","1e3","2147483648",
             "-2147483649",R"({"key":0,"key":1})",R"("\uD800")",R"("\uD800\u0041")",R"("\uDC00")",
             R"("\q")","\"A\nB\"","\"\xc0\x80\"","\"\xed\xa0\x80\"","\"\xf4\x90\x80\x80\""})rejectJson(invalid);
        rejectJson(std::string(25,'[')+"1"+std::string(25,']'));
        require(Json::parse(R"("\ud83d\ude8c")").text()==u8"\U0001F68C","Unicode surrogate pair");
        const auto special=std::string("St. \"A\",\\ \t\n")+u8"车站";
        require(Json::parse(Json(special).dump()).text()==special,"Escaping must preserve text");
        reject([]{civilDate(2100,2,29);});
        require(dateStamp(civilDate(2000,2,29)+day)=="2000-03-01","Gregorian century rules");
        const auto t=civilDate(2027,1,1);
        State seed{{"A","B"},{{"R",{{"A",0,0,0},{"B",60,60,800}}}},
                   {{1,"N1","R",t+600,5}},{}};
        Desk sale(seed,[](const State&){},{Role::Manager,"manager"});
        int id=sale.hold({{1,0,1,{}}},{{"Ava"},{"Kim",FareType::Student}},t);
        sale.settle(id,Method::Card,t+1);
        const auto bytes=snapshot(sale.data());
        const auto& codes=sale.view(id).passes;
        auto corrupt=[&](const std::string& old,const std::string& value) {
            const auto bad=replaceOnce(bytes,old,value);
            reject([&]{parseSnapshot(bad);});
        };
        corrupt("\"schema\":7","\"schema\":8");
        corrupt("\"schema\":7","\"schema\":false");
        corrupt("\"status\":\"confirmed\"","\"status\":\"unknown\"");
        corrupt("\"party\":2","\"party\":99");
        corrupt("\"from\":0","\"from\":-1");
        corrupt("\"to\":1","\"to\":9999");
        corrupt("\"seats\":[1,2]","\"seats\":[1,1]");
        corrupt("\"bookedDelay\":0","\"bookedDelay\":721");
        corrupt("\"partner\":0","\"partner\":1");
        corrupt("\"partner\":0","\"partner\":9");
        corrupt("\"amount\":1440","\"amount\":1441");
        corrupt("\"refunded\":false","\"refunded\":true");
        corrupt("\"checked\":0","\"checked\":1");
        corrupt(codes[0].code,codes[1].code);
        auto duplicate=sale.data();
        duplicate.log.push_back(duplicate.log.back());
        reject([&]{parseSnapshot(snapshot(duplicate));});
        sale.refund(id,t+2);
        duplicate=sale.data();
        duplicate.log.push_back(duplicate.log.back());
        reject([&]{parseSnapshot(snapshot(duplicate));});
        const auto refunded=snapshot(sale.data());
        // Real v4 records predate refund flags, linked directions and delays.
        auto old=bytes;
        old=replaceOnce(old,"\"schema\":7","\"schema\":4");
        for(const std::string field:{"\"bookedDelay\":0,","\"delay\":0,","\"inbound\":false,",
                                    "\"partner\":0,","\"refunded\":false,","\"rider\":-1,"}) {
            require(old.find(field)!=std::string::npos,"Expected a v7-only field");
            while(old.find(field)!=std::string::npos)old=replaceOnce(old,field,"");
        }
        require(snapshot(parseSnapshot(old))==bytes,"Upgrade a v4 sale without renumbering tickets");
        require(snapshot(sale.data())==refunded,"Invalid backups must not change live state");
        std::cout<<"PASS  v4 migration, Unicode, round trip and "<<rejected<<" invalid inputs\n";
    }catch(const std::exception& e){std::cerr<<"FAIL  "<<e.what()<<'\n';return 1;}
}
