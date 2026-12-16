// Choose a complete group of seats across four-seat rows, respecting the aisle.
#include "desk.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <tuple>

namespace coach {
namespace {
struct Group {
    int rows = 0;
    int pairs = 0;
    int cost = 0;
    std::vector<int> seats;
    auto score() const { return std::make_tuple(rows, -pairs, cost); }
};
} // namespace

std::vector<int> recommendSeats(const State& state, const Leg& leg, int party,
                                Strategy strategy, Preference preference) {
    require(party>=1 && party<=maxParty,"Choose between 1 and 8 passengers.");
    auto ranked = available(state,leg,strategy);
    if (int(ranked.size()) < party) return {};
    if (preference != Preference::Together || party == 1) {
        if (preference == Preference::Window || preference == Preference::Aisle) {
            std::stable_partition(ranked.begin(), ranked.end(), [=](int seat){
                const int col = (seat-1)%4;
                return (col==0 || col==3) == (preference==Preference::Window);
            });
        }
        ranked.resize(party);
        return ranked;
    }
    // Each row has two pairs separated by the aisle. Try its 16 possible
    // subsets, keeping only the best partial layout for each passenger count.
    std::array<int,maxSeats+1> rank;
    rank.fill(-1);
    for (int i=0; i<int(ranked.size()); ++i) rank[ranked[i]] = i;
    std::array<std::optional<Group>,maxParty+1> best{};
    best[0] = Group{};
    const int capacity = state.shift(leg.shift).capacity;
    for (int row=1; row<=capacity; row+=4) {
        auto next = best;
        for (int mask=1; mask<16; ++mask) {
            std::vector<int> seats;
            int cost = 0;
            bool valid = true;
            for (int c=0; c<4; ++c) if (mask & (1<<c)) {
                if (row+c>capacity || rank[row+c]<0) { valid=false; break; }
                seats.push_back(row+c);
                cost += rank[row+c];
            }
            if (!valid) continue;
            const int pairs = ((mask&3)==3) + ((mask&12)==12);
            const int count = int(seats.size());
            for (int k=count; k<=party; ++k) {
                if (!best[k-count]) continue;
                auto candidate = *best[k-count];
                candidate.rows++;
                candidate.pairs += pairs;
                candidate.cost += cost;
                if (next[k] && next[k]->score() <= candidate.score()) continue;
                candidate.seats.insert(candidate.seats.end(),seats.begin(),seats.end());
                next[k] = std::move(candidate);
            }
        }
        best = std::move(next);
    }
    return best.at(party)->seats;
}
} // namespace coach
