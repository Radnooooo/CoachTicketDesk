#pragma once
// Small JSON subset for the desk's own files. No floating point or null fields.
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace coach {
class Json {
public:
    using List=std::vector<Json>;
    using Object=std::map<std::string,Json>;
    Json(int i) : value_(i) {}
    Json(bool b) : value_(b) {}
    Json(std::string s) : value_(std::move(s)) {}
    Json(const char* s) : Json(std::string(s)) {}
    Json(List list) : value_(std::move(list)) {}
    Json(Object object) : value_(std::move(object)) {}
    const Json& operator[](const std::string& key) const;
    bool has(const std::string& key) const;
    int number() const;
    bool flag() const;
    const std::string& text() const;
    const List& items() const;
    const Object& fields() const;
    std::string dump() const;
    static Json parse(const std::string& input);
private:
    std::variant<bool,int,std::string,List,Object> value_;
};
} // namespace coach
