#pragma once
#include "snapshot.hpp"
#include <filesystem>

namespace coach::console {
// An active Qt desk and a console must never overwrite each other's snapshot.
class Files {
public:
    explicit Files(std::filesystem::path directory);
    ~Files();
    Files(const Files&)=delete;
    Files& operator=(const Files&)=delete;
    bool firstRun() const;
    Session create(std::string user,const std::string& password,Role role,const Session* manager=nullptr);
    Session login(std::string user,const std::string& password) const;
    State load(Minute midnight);
    void save(const State&);
private:
    std::filesystem::path root_;
    void project(const State&) const;
};
State example(Minute midnight,bool withOrders);
} // namespace coach::console
