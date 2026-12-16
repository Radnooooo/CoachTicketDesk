// Strict reader for the subset emitted by the two desk clients.
// Reject ambiguous duplicate keys, excessive nesting and trailing garbage.
#include "json.hpp"
#include "desk.hpp"
#include <charconv>
#include <string_view>

namespace coach {
namespace {
void valid(bool ok) { require(ok,"Unreadable JSON in the selected data file."); }
void unicode(std::string& s,unsigned n) {
    valid(n<=0x10ffff && !(n>=0xd800 && n<=0xdfff));
    if(n<128) {s+=char(n);return;}
    const int count=n<2048?1:n<65536?2:3;
    s+=char((count==1?0xc0:count==2?0xe0:0xf0) | (n>>(count*6)));
    for(int i=count-1;i>=0;--i)s+=char(0x80 | ((n>>(i*6))&63));
}
struct Reader {
    std::string_view in;
    char peek() const {return in.empty()?'\0':in.front();}
    char take(){valid(!in.empty());const auto c=in.front();in.remove_prefix(1);return c;}
    void spaces(){while(peek()==' ' || peek()=='\t' || peek()=='\n' || peek()=='\r')take();}
    bool accept(char c){spaces();if(peek()!=c)return false;take();return true;}
    unsigned hex() {
        unsigned n=0;
        for(int i=0;i<4;++i) {
            const char c=take();
            const int v=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;
            valid(v>=0);n=n*16+unsigned(v);
        }
        return n;
    }
    std::string string() {
        valid(accept('"'));
        std::string result;
        while(true) {
            const auto c=static_cast<unsigned char>(take());
            valid(c>=32);
            if(c=='"')return result;
            if(c=='\\') {
                const char esc=take();
                if(esc=='u') {
                    auto u=hex();
                    if(u>=0xd800 && u<=0xdbff) {
                        valid(take()=='\\' && take()=='u');
                        const auto low=hex();valid(low>=0xdc00 && low<=0xdfff);
                        u=0x10000+((u-0xd800)<<10)+(low-0xdc00);
                    }
                    unicode(result,u);
                } else {
                    const auto i=std::string_view("\"\\/bfnrt").find(esc);
                    valid(i!=std::string_view::npos);result+="\"\\/\b\f\n\r\t"[i];
                }
            } else if(c<128)result+=char(c);
            else {
                valid(c>=0xc2 && c<=0xf4);
                const int count=c<0xe0?1:c<0xf0?2:3;
                unsigned u=c & (0x3fu>>count);
                for(int i=0;i<count;++i) {
                    const auto next=static_cast<unsigned char>(take());
                    valid((next&0xc0)==0x80);u=(u<<6)+(next&63);
                }
                valid(u>=(count==1?128u:count==2?2048u:65536u));
                unicode(result,u);
            }
        }
    }
    Json value(int depth=0) {
        valid(depth<24);
        if(accept('{')) {
            Json::Object obj;
            if(!accept('}')) {
                do {
                    auto name=string();valid(accept(':'));
                    valid(obj.emplace(std::move(name),value(depth+1)).second);
                }while(accept(','));
                valid(accept('}'));
            }
            return Json(std::move(obj));
        }
        if(accept('[')) {
            Json::List list;
            if(!accept(']')) {
                do {list.push_back(value(depth+1));}while(accept(','));
                valid(accept(']'));
            }
            return Json(std::move(list));
        }
        if(peek()=='"')return string();
        if(in.substr(0,4)=="true"){in.remove_prefix(4);return true;}
        if(in.substr(0,5)=="false"){in.remove_prefix(5);return false;}
        int number=0;
        const auto converted=std::from_chars(in.data(),in.data()+in.size(),number);
        valid(converted.ec==std::errc{});
        const auto length=size_t(converted.ptr-in.data());
        const auto first=peek()=='-'?1u:0u;
        valid(in[first]!='0' || length==first+1);
        in.remove_prefix(length);
        return number;
    }
};
std::string quotedString(const std::string& value) {
    constexpr char hex[]="0123456789abcdef";
    std::string s="\"";
    for(unsigned char c:value) {
        if(c=='"' || c=='\\')s+='\\';
        if(c<32) {s+="\\u00";s+=hex[c>>4];s+=hex[c&15];}
        else s+=char(c);
    }
    s+='"';return s;
}
} // namespace

Json Json::parse(const std::string& input) {
    Reader reader{input};
    auto out=reader.value();
    reader.spaces();valid(reader.in.empty());
    return out;
}
const Json& Json::operator[](const std::string& key) const {
    const auto& map=fields();
    const auto iter=map.find(key);
    require(iter!=map.end(),"Missing field: "+key);
    return iter->second;
}
bool Json::has(const std::string& key) const {return fields().count(key)!=0;}
int Json::number() const {valid(std::holds_alternative<int>(value_));return std::get<int>(value_);}
bool Json::flag() const {valid(std::holds_alternative<bool>(value_));return std::get<bool>(value_);}
const std::string& Json::text() const {valid(std::holds_alternative<std::string>(value_));return std::get<std::string>(value_);}
const Json::List& Json::items() const {valid(std::holds_alternative<List>(value_));return std::get<List>(value_);}
const Json::Object& Json::fields() const {valid(std::holds_alternative<Object>(value_));return std::get<Object>(value_);}
std::string Json::dump() const {
    if(auto b=std::get_if<bool>(&value_))return *b?"true":"false";
    if(auto n=std::get_if<int>(&value_))return std::to_string(*n);
    if(auto s=std::get_if<std::string>(&value_))return quotedString(*s);
    if(auto v=std::get_if<List>(&value_)) {
        std::string out="[";
        for(const auto& child:*v) {if(out.size()>1)out+=',';out+=child.dump();}
        return out+"]";
    }
    std::string out="{";
    for(const auto& [key,child]:fields()) {
        if(out.size()>1)out+=',';
        out+=quotedString(key);out+=':';out+=child.dump();
    }
    return out+"}";
}
} // namespace coach
