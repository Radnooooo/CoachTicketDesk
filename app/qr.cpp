// Encode the opaque boarding reference only. Personal details stay in the desk records.
#include "ui.hpp"
#include <QPainter>
#include <array>
#include <algorithm>

namespace ui {
namespace {
constexpr int size=21;
using Grid=std::array<std::array<bool,size>,size>;
using Bytes=std::array<int,26>;

int product(int a,int b) {
    int value=0;
    while(b) {
        if(b&1)value^=a;
        a<<=1;
        if(a>=256)a^=0x11d;
        b>>=1;
    }
    return value;
}
// Version 1-L uses one block with 19 data and 7 Reed-Solomon check bytes.
Bytes encodeId(const std::string& id) {
    const std::string alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    require(!id.empty() && id.size()<=25 && id.find_first_not_of(alphabet)==std::string::npos,"Invalid ticket symbol.");
    Bytes data{};
    int bits=0;
    auto write=[&](int value,int count) {
        for(int i=count-1;i>=0;--i){
            data.at(bits/8)|=((value>>i)&1)<<(7-bits%8);
            ++bits;
        }
    };
    write(2,4);write(int(id.size()),9);
    for(size_t i=0;i<id.size();i+=2) {
        const auto n=int(alphabet.find(id[i]));
        if(i+1==id.size())write(n,6);
        else write(n*45+int(alphabet.find(id[i+1])),11);
    }
    const int used=(std::min(152,bits+4)+7)/8;
    for(int i=used;i<19;++i)data[i]=(i-used)%2?0x11:0xec;
    std::array<int,8> generator{1};
    int factor=1;
    for(int degree=1;degree<=7;++degree){
        for(int j=degree;j>0;--j)generator[j]^=product(generator[j-1],factor);
        factor=product(factor,2);
    }
    // Polynomial division over GF(256). Append the seven remaining bytes
    // after the payload so a scanner can correct damaged symbols.
    auto remainder=data;
    for(int i=0;i<19;++i) {
        const int lead=remainder[i];
        for(int j=0;j<=7;++j)remainder[i+j]^=product(lead,generator[j]);
    }
    std::copy(remainder.begin()+19,remainder.end(),data.begin()+19);
    return data;
}

Grid symbol(const std::string& id) {
    auto bytes=encodeId(id);
    Grid cells{},reserved{};
    auto mark=[&](int x,int y,bool black) {
        if(x>=0 && y>=0 && x<size && y<size){cells[y][x]=black;reserved[y][x]=true;}
    };
    for(int i=0;i<size;++i){mark(i,6,i%2==0);mark(6,i,i%2==0);}
    auto finder=[&](int x,int y) {
        for(int dy=-4;dy<=4;++dy)for(int dx=-4;dx<=4;++dx) {
            const int ring=std::max(std::abs(dx),std::abs(dy));
            mark(x+dx,y+dy,ring==3 || ring<2);
        }
    };
    finder(3,3);finder(17,3);finder(3,17);
    // Error level L and mask zero. Bit order follows the two format strips.
    auto format=[](int i){return ((0x77c4>>i)&1)!=0;};
    for(int i=0;i<6;++i)mark(8,i,format(i));
    mark(8,7,format(6));mark(8,8,format(7));mark(7,8,format(8));
    for(int i=9;i<15;++i)mark(14-i,8,format(i));
    for(int i=0;i<8;++i)mark(20-i,8,format(i));
    for(int i=8;i<15;++i)mark(8,6+i,format(i));
    mark(8,13,true);
    int bit=0;
    bool upwards=true;
    for(int edge=20;edge>0;edge-=2) {
        if(edge==6)--edge;
        for(int row=0;row<size;++row) {
            const int y=upwards?20-row:row;
            for(int x=edge;x>=edge-1;--x) {
                if(reserved[y][x])continue;
                const bool dark=(bytes.at(bit/8)>>(7-bit%8))&1;
                cells[y][x]=dark!=((x+y)%2==0);
                ++bit;
            }
        }
        upwards=!upwards;
    }
    require(bit==208,"Incomplete ticket symbol.");
    return cells;
}
} // namespace
QImage ticketSymbol(const std::string& id,int unit) {
    require(unit>=1 && unit<=32,"Invalid QR scale.");
    const auto grid=symbol(id);
    QImage image(29*unit,29*unit,QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x)
        if(grid[y][x])painter.fillRect((x+4)*unit,(y+4)*unit,unit,unit,Qt::black);
    painter.end();return image;
}
} // namespace ui
