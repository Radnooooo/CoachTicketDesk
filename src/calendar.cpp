// Local civil days, independent of time zones or daylight-saving transitions.
#include "snapshot.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace coach {
namespace {
int monthDays(int y,int m) {
    constexpr int days[]{0,31,28,31,30,31,30,31,31,30,31,30,31};
    return days[m]+(m==2 && y%4==0 && (y%100!=0 || y%400==0));
}
int yearDays(int y) {return 337+monthDays(y,2);}
std::string two(int n){return (n<10?"0":"")+std::to_string(n);}
}
Minute civilDate(int y,int m,int d) {
    require(y>=1970 && y<2161 && m>=1 && m<=12 && d>=1 && d<=monthDays(y,m),"Invalid calendar date.");
    Minute days=d-1;
    for(int i=1970;i<y;++i)days+=yearDays(i);
    for(int i=1;i<m;++i)days+=monthDays(y,i);
    return days*day;
}
std::string dateStamp(Minute time) {
    require(time>=0 && time<101000000,"Invalid timetable minute.");
    int days=int(time/day),y=1970,m=1;
    while(days>=yearDays(y)){days-=yearDays(y);++y;}
    while(days>=monthDays(y,m)){days-=monthDays(y,m);++m;}
    return std::to_string(y)+"-"+two(m)+"-"+two(days+1);
}
std::string timeStamp(Minute time){return two(int(time%day)/60)+":"+two(int(time%60));}

std::string protectCsv(std::string value) {
    // Quoting alone does not prevent spreadsheet applications interpreting formulas.
    const auto p=value.find_first_not_of(" \t\r\n");
    if(p!=std::string::npos && std::string("=+-@").find(value[p])!=std::string::npos)value.insert(0,"'");
    std::string out="\"";
    for(char c:value) {if(c=='"')out+='"';out+=c;}
    out+='"';return out;
}
std::string shiftsCsv(const State& s) {
    std::ostringstream csv;
    csv<<"id,date,number,departure,origin,terminal,journey_minutes,capacity,booked_peak,cancelled,delay_minutes,expected_date,expected_time\n";
    for(const auto& v:s.shifts) {
        const auto& stops=s.stops(v.id);
        int peak=0;
        for(int i=0;i+1<int(stops.size());++i)peak=std::max(peak,booked(s,v.id,i));
        csv<<v.id<<','<<dateStamp(v.start)<<','<<protectCsv(v.number)<<','<<timeStamp(v.start)<<','
           <<protectCsv(stops.front().station)<<','<<protectCsv(stops.back().station)<<','
           <<stops.back().arrival<<','<<v.capacity<<','<<peak<<','<<(v.cancelled?"yes":"no")<<','<<v.delay
           <<','<<dateStamp(v.expected())<<','<<timeStamp(v.expected())<<'\n';
    }
    return csv.str();
}
std::string queueCsv(const State& s) {
    std::ostringstream csv;
    csv<<"order_id,shift_id,passenger,from_stop,to_stop,party\n";
    for(const auto& o:s.orders)if(o.status==Status::Waiting) {
        const auto& l=o.trip.front();
        const auto& stops=s.stops(l.shift);
        csv<<o.id<<','<<l.shift<<','<<protectCsv(o.name)<<','<<protectCsv(stops[l.from].station)<<','
           <<protectCsv(stops[l.to].station)<<','<<o.party<<'\n';
    }
    return csv.str();
}
} // namespace coach
