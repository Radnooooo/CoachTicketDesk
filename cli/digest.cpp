// Standalone C++17 adapter for the Qt profile's PBKDF2-HMAC-SHA256 format.
// SHA-256 compression (FIPS 180-4 §6.2), HMAC (RFC 2104), PBKDF2 (RFC 8018 §5.2).
// Verified in the cross-client test against Qt, including a multi-block password.
#include "digest.hpp"
#include "desk.hpp"
#include <array>
#include <algorithm>
#include <string_view>

namespace coach::console {
namespace {
using Word=std::uint32_t;
using Hash=std::array<Word,8>;
constexpr Hash initial{{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                         0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}};
constexpr Word constants[]{
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
Word rotate(Word v,unsigned n){return (v>>n)|(v<<(32-n));}
Hash compress(Hash state,const char* block) {
    Word w[64]{};
    for(int i=0;i<64;++i)w[i/4]=(w[i/4]<<8)|static_cast<unsigned char>(block[i]);
    for(int i=16;i<64;++i) {
        const auto x=w[i-15],y=w[i-2];
        w[i]=w[i-16]+(rotate(x,7)^rotate(x,18)^(x>>3))+w[i-7]+(rotate(y,17)^rotate(y,19)^(y>>10));
    }
    auto [a,b,c,d,e,f,g,h]=state;
    for(int i=0;i<64;++i) {
        const auto t=h+(rotate(e,6)^rotate(e,11)^rotate(e,25))+((e&f)^(~e&g))+constants[i]+w[i];
        const auto u=(rotate(a,2)^rotate(a,13)^rotate(a,22))+((a&b)^(b&c)^(a&c));
        h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;
    }
    const Hash v{a,b,c,d,e,f,g,h};
    for(int i=0;i<8;++i)state[i]+=v[i];
    return state;
}
std::string finish(Hash h,std::string tail,size_t prefix) {
    const auto bits=std::uint64_t(tail.size()+prefix)*8;
    tail+='\x80';
    while(tail.size()%64!=56)tail+=char(0);
    for(int i=7;i>=0;--i)tail+=char((bits>>(8*i))&255);
    for(size_t i=0;i<tail.size();i+=64)h=compress(h,tail.data()+i);
    std::string out;
    out.reserve(32);
    for(auto n:h)for(int shift=24;shift>=0;shift-=8)out+=char((n>>shift)&255);
    return out;
}
}

std::string toHex(const std::string& bytes) {
    constexpr char alphabet[]="0123456789abcdef";
    std::string result;
    for(unsigned char c:bytes){result+=alphabet[c>>4];result+=alphabet[c&15];}
    return result;
}
std::string fromHex(const std::string& hex) {
    std::string result;
    require(hex.size()%2==0,"Invalid key length.");
    auto digit=[](char c){
        auto value=std::string_view("0123456789abcdef").find(c);
        require(value!=std::string_view::npos,"Invalid key format.");
        return unsigned(value);
    };
    for(size_t i=0;i<hex.size();i+=2)result+=char((digit(hex[i])<<4)+digit(hex[i+1]));
    return result;
}
std::string passwordKey(const std::string& password,const std::string& salt) {
    auto key=password.size()>64?finish(initial,password,0):password;
    key.resize(64,0);
    // The padded key blocks are identical on every iteration.
    auto pad=[&](char mask){
        auto copy=key;
        for(char& c:copy)c^=mask;
        return compress(initial,copy.data());
    };
    const auto inner=pad(0x36),outer=pad(0x5c);
    auto hmac=[&](const std::string& msg){return finish(outer,finish(inner,msg,64),64);};
    auto part=hmac(salt+std::string("\0\0\0\1",4));
    auto result=part;
    for(int i=1;i<600000;++i) {
        part=hmac(part);
        for(size_t j=0;j<32;++j)result[j]^=part[j];
    }
    return toHex(result);
}
} // namespace coach::console
