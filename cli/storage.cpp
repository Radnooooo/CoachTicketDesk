// Portable filesystem adapter. The canonical JSON is replaced in one rename;
// regenerated CSVs are never used to reconstruct a partially saved booking.
#include "storage.hpp"
#include "digest.hpp"
#include "json.hpp"
#include "network.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <utility>

namespace coach::console {
namespace fs=std::filesystem;
namespace {
std::string read(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    require(bool(in),"Cannot open "+path.u8string());
    std::ostringstream data;data<<in.rdbuf();
    require(!in.bad() && bool(data),"Cannot read "+path.u8string());
    return data.str();
}
void replaceFile(fs::path path,const std::string& bytes,bool privateFile=false) {
    auto temp=path;temp+=".new";
    require(!fs::is_symlink(temp),"Unexpected link in data directory.");
    std::ofstream out(temp,std::ios::trunc | std::ios::binary);
    require(bool(out),"Cannot write "+temp.u8string());
    if(privateFile)fs::permissions(temp,fs::perms::owner_read | fs::perms::owner_write);
    out<<bytes;
    out.close();
    require(bool(out),"Cannot save "+path.u8string());
    fs::rename(temp,path);
}
std::string canonical(std::string user) {
    for(char& c:user)c=char(std::tolower(static_cast<unsigned char>(c)));
    return user;
}
bool validUser(const std::string& user) {
    const std::string alpha="abcdefghijklmnopqrstuvwxyz0123456789";
    return user!="system" && user.size()>=3 && user.size()<=32 && alpha.find(user[0])!=std::string::npos &&
           user.find_first_not_of(alpha+"._-")==std::string::npos;
}
constexpr auto format="pbkdf2-sha256-600000-v1";
Json directory(const fs::path& file) {
    auto root=Json::parse(read(file));
    require(root["format"].text()==format,"Unsupported account format.");
    bool active=false;
    std::set<std::string> names;
    for(const auto& v:root["accounts"].items()) {
        auto role=v["role"].number();
        const auto& name=v["name"].text();
        require(validUser(name) && names.insert(name).second && role>=0 && role<=int(Role::Manager) &&
                fromHex(v["salt"].text()).size()==16 && fromHex(v["key"].text()).size()==32,"Invalid account record.");
        active|=v["enabled"].flag() && role==int(Role::Manager);
    }
    require(active,"An active manager is required.");
    return root;
}
} // namespace

Files::Files(fs::path dir):root_(std::move(dir)) {
    require(!root_.empty(),"Choose a data directory.");
    fs::create_directories(root_);
    // Each client takes its own atomic lock before looking for the other lock.
    require(fs::create_directory(root_/"console.lock"),"Desk in use. Close the other console first.");
    try {require(!fs::exists(root_/"desk.lock"),"Close the desktop application before using this desk.");}
    catch(...) {std::error_code ec;fs::remove(root_/"console.lock",ec);throw;}
}
Files::~Files(){std::error_code ec;fs::remove(root_/"console.lock",ec);}
bool Files::firstRun() const {return !fs::exists(root_/"accounts.json");}

Session Files::create(std::string user,const std::string& password,Role role,const Session* manager) {
    user=canonical(std::move(user));
    require(validUser(user),"Use 3-32 letters, digits or ._- and start with a letter or digit.");
    auto first=password.find_first_not_of(" \t\r\n");
    auto last=password.find_last_not_of(" \t\r\n");
    const auto length=std::count_if(password.begin(),password.end(),[](unsigned char c){return (c&192)!=128;});
    require(first!=std::string::npos && length<=128 && length-int(first+password.size()-last-1)>=10,
            "Use a passphrase of 10-128 characters.");
    const auto file=root_/"accounts.json";
    auto root=firstRun()?Json(Json::Object{{"format",format},{"accounts",Json::List{}}}):directory(file);
    auto items=root["accounts"].items();
    bool authorised=false;
    for(const auto& v:items) {
        require(v["name"].text()!=user,"This username is unavailable.");
        if(manager && manager->manager() && !manager->practice && v["name"].text()==manager->user &&
           v["enabled"].flag() && v["role"].number()==int(Role::Manager))authorised=true;
    }
    require(items.empty()?role==Role::Manager:
            role==Role::Passenger || (authorised && (role==Role::Clerk || role==Role::Manager)),"Manager access required.");
    std::random_device random;
    std::uniform_int_distribution<unsigned> byte(0,255);
    std::string salt(16,0);
    for(char& c:salt)c=char(byte(random));
    items.push_back(Json::Object{{"name",user},{"role",int(role)},{"enabled",true},{"salt",toHex(salt)},
                                 {"key",passwordKey(password,salt)}});
    auto fields=root.fields();
    fields.insert_or_assign("accounts",Json(std::move(items)));
    replaceFile(file,Json(fields).dump()+"\n",true);
    return {role,user};
}
Session Files::login(std::string user,const std::string& password) const {
    user=canonical(std::move(user));
    require(password.size()<=512,"Check the username and passphrase.");
    const auto root=directory(root_/"accounts.json");
    const Json* found=nullptr;
    for(const auto& v:root["accounts"].items())if(v["name"].text()==user)found=&v;
    auto key=passwordKey(password,found?fromHex((*found)["salt"].text()):std::string(16,0));
    auto expected=found?(*found)["key"].text():std::string(64,'0');
    int diff=0;
    for(size_t i=0;i<64;++i)diff|=key[i]^expected[i];
    require(found && !diff && (*found)["enabled"].flag(),"Check the username and passphrase or contact the manager.");
    return {Role((*found)["role"].number()),user};
}
State example(Minute midnight,bool withOrders){return starter(network,midnight,withOrders);}
State Files::load(Minute midnight) {
    if(fs::exists(root_/"desk.json")) {
        auto state=parseSnapshot(read(root_/"desk.json"));
        project(state);
        return state;
    }
    require(!fs::exists(root_/"previous.json"),"Desk missing. Use desktop recovery to restore previous.json.");
    auto state=example(midnight,false);
    save(state);return state;
}
void Files::save(const State& s) {
    s.validate();
    const auto path=root_/"desk.json";
    if(fs::exists(path)) {
        const auto saved=read(path);
        parseSnapshot(saved);
        replaceFile(root_/"previous.json",saved);
    }
    const auto bytes=snapshot(s);
    parseSnapshot(bytes);
    replaceFile(path,bytes);
    project(s);
}
void Files::project(const State& s) const {
    try {
        replaceFile(root_/"shifts.csv",shiftsCsv(s));
        replaceFile(root_/"waitlist.csv",queueCsv(s));
    } catch(const std::exception& e) {
        std::cerr<<"Desk saved but CSV export failed: "<<e.what()<<'\n';
    }
}
} // namespace coach::console
