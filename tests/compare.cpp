#include "desk.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>

using namespace coach;

int main() {
    std::cout << "strategy,accepted,requests,long_accepted,long_requests,seat_segments,capacity_segments,elapsed_ms\n";
    for (auto strategy : {Strategy::FirstFit,Strategy::BestFit,Strategy::LowFragmentation}) {
        std::mt19937 sample(7719);
        int accepted = 0, longTrips = 0, longAccepted = 0, used = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int dayIndex=0; dayIndex<50; ++dayIndex) {
            Route route{"LINE",{}};
            State state;
            for (int i=0; i<=8; ++i) {
                const auto station = std::to_string(i);
                state.stations.push_back(station);
                route.stops.push_back({station,i*20,i*20,i*250});
            }
            state.routes.push_back(route);
            state.shifts.push_back({1,"C1","LINE",30000100,12});
            Desk desk(state,[](const State&){},{Role::Manager,"test.operator"});
            for (int i=0; i<55; ++i) {
                const int from = int(sample()%8);
                const int to = from+1+int(sample()%unsigned(8-from));
                const int length = to-from;
                const Leg leg{1,from,to,{}};
                longTrips += length>=4;
                if (available(desk.data(),leg).empty()) continue;
                desk.buy({leg},1,"Rider",30000000,strategy);
                ++accepted;
                longAccepted += length>=4;
                used += length;
            }
        }
        const auto elapsed = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start);
        constexpr const char* labels[] = {"First fit","Best fit","Reduce fragmentation"};
        std::cout<<labels[int(strategy)]<<','<<accepted<<",2750,"<<longAccepted<<','<<longTrips<<','
                 <<used<<",4800,"<<std::fixed<<std::setprecision(2)<<elapsed.count()<<'\n';
    }
}
