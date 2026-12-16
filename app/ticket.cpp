// Print only validated active tickets, keeping each passenger and leg on the correct pass.
#include "ui.hpp"
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <algorithm>

namespace ui {
// One boarding document per traveller per coach. Codes are resolved by
// the local ticket register. A printed page never authorizes boarding by itself.
void exportTicket(const State& state, int id, Minute now, const QString& path) {
    const auto& o=state.order(id);
    const auto usable=currentPasses(state,o,now);
    require(!usable.empty(),"No active boarding passes. Check the departure or replace the connection.");
    require(path.endsWith(".pdf",Qt::CaseInsensitive),"Use a file with a .pdf extension.");
    QSaveFile output(path);
    require(output.open(QIODevice::WriteOnly),"Cannot open this destination for writing.");
    {
        QPdfWriter pdf(&output);
        pdf.setTitle("Coach ticket "+ref(id));
        pdf.setCreator("Coach Ticket Desk");
        pdf.setPageSize(QPageSize(QSizeF(180,173),QPageSize::Millimeter));
        pdf.setPageMargins(QMarginsF(0,0,0,0));
        pdf.setResolution(203);
        QPainter p(&pdf);
        require(p.isActive(),"Could not create the PDF.");
        p.scale(pdf.width()/720.0,pdf.height()/692.0);
        const QColor ink("#102f33"), accent("#087868"), muted("#486565");
        constexpr auto left=Qt::AlignLeft|Qt::AlignVCenter;
        auto text=[&](const QString& value,QRect rect,int size,QColor color,bool bold=false,
                      Qt::Alignment align={}) {
            QFont font=p.font();font.setBold(bold);
            const int flags=int(align?align:left)|int(Qt::TextWrapAnywhere);
            do{font.setPixelSize(size--);p.setFont(font);}
            while(size>9 && p.boundingRect(rect,flags,value).height()>rect.height());
            p.setPen(color);p.drawText(rect,flags,value);
        };
        bool first=true;
        for(int j=0;j<int(o.trip.size());++j) {
            const auto& leg=o.trip[j];
            const auto onLeg=std::count_if(usable.begin(),usable.end(),[&](int slot){return slot/o.party==j;});
            if(!onLeg)continue;
            const auto& stops=state.stops(leg.shift);
            int printed=0;
            for(int i=0;i<o.party;++i) {
                if(!std::binary_search(usable.begin(),usable.end(),j*o.party+i))continue;
                ++printed;
                if(!first)require(pdf.newPage(),"Could not add a ticket page.");
                first=false;
                const auto& pass=o.passes.at(j*o.party+i);
                const auto& rider=o.riders.at(i);
                p.fillRect(0,0,720,88,ink);
                text("Coach",QRect(32,9,310,64),36,Qt::white,true);
                text(ref(id),QRect(396,10,292,38),24,Qt::white,true,Qt::AlignRight|Qt::AlignVCenter);
                text(QString("Traveller %1 of %2    /    Leg %3 of %4").arg(printed).arg(onLeg).arg(j+1).arg(o.trip.size()),
                     QRect(360,45,328,26),15,QColor("#99e6d2"),true,Qt::AlignRight|Qt::AlignVCenter);
                text(qs(rider.name),QRect(35,98,490,55),22,ink,true);
                text(fareTitle(rider.type)+"   ·   "+money(priceFor(state.fare({leg}),rider.type)),QRect(35,155,445,27),16,muted);
                text("Seat "+QString::number(leg.seats.at(i)),QRect(543,116,140,43),25,accent,true,Qt::AlignRight|Qt::AlignVCenter);
                p.setPen(Qt::NoPen);p.setBrush(QColor("#edf6f3"));p.drawRoundedRect(32,196,656,212,13,13);
                for(int pos=0;pos<2;++pos) {
                    const auto t=pos?state.arrive(leg):state.depart(leg);
                    const auto y=208+pos*99;
                    text(timeText(t),QRect(54,y+6,110,42),26,ink,true);
                    text(dateOf(t).toString("dd MMM yyyy"),QRect(54,y+51,130,25),14,muted);
                    text(qs(stops[pos?leg.to:leg.from].station),QRect(189,y,473,86),23,ink,true);
                }
                text(atRisk(state,o)?"FIRST COACH ONLY":"BOARDING PASS",QRect(35,431,350,30),15,accent,true);
                text("Service  "+qs(state.shift(leg.shift).number),QRect(35,462,407,38),22,ink,true);
                text(qs(pass.code),QRect(35,507,407,43),22,ink,true);
                text("Group fare     "+money(state.remaining(o)),QRect(35,567,405,30),17,muted);
                p.drawImage(QRect(469,415,203,203),ticketSymbol(pass.code,14));
                p.setPen(QPen(QColor("#bad7d1"),1,Qt::DashLine));p.drawLine(33,628,687,628);
                text("Local simulation only. Not valid for travel. Check status at the ticket desk.",
                     QRect(35,639,652,36),15,muted);
            }
        }
        require(p.end(),"Could not finish rendering the ticket.");
    }
    require(output.commit(),"Could not save the PDF. Check free space and permissions.");
}
} // namespace ui
