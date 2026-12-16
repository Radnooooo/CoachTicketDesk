#pragma once
// One versioned file format for standard C++ and Qt. Projections are disposable.
#include "desk.hpp"

namespace coach {
State parseSnapshot(const std::string& bytes,Minute offset=0);
std::string snapshot(const State&);
State starter(const std::string& network,Minute midnight,bool examples);
State practiceDesk(State example,Minute now);
std::string protectCsv(std::string value);
std::string shiftsCsv(const State&);
std::string queueCsv(const State&);
std::string dateStamp(Minute time);
std::string timeStamp(Minute time);
Minute civilDate(int year,int month,int date);
} // namespace coach
