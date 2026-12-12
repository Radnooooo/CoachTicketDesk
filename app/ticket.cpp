#include "ui.hpp"
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>

namespace ui {
// Keep every ticket on one page with a logical canvas independent of printer DPI.
void exportTicket(const State& state, int id, Minute now, const QString& path) {
    const auto& o = state.order(id);
    require(o.status==Status::Confirmed && state.depart(o.trip.front())>now,
            "Only a current confirmed booking can be exported.");
    require(path.endsWith(".pdf",Qt::CaseInsensitive),"Use a file with a .pdf extension.");
    QSaveFile output(path);
    require(output.open(QIODevice::WriteOnly),"Cannot open this destination for writing.");
    {
        QPdfWriter pdf(&output);
        pdf.setTitle("Coach ticket "+ref(id));
        pdf.setCreator("CoachTicketDesk");
        const int height = o.trip.size()==1 ? 638 : 934;
        pdf.setPageSize(QPageSize(QSizeF(180,height/4.0),QPageSize::Millimeter));
        pdf.setPageMargins(QMarginsF(0,0,0,0));
        pdf.setResolution(144);
        QPainter p(&pdf);
        require(p.isActive(),"Could not create the PDF.");
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(pdf.width()/720.0,pdf.height()/double(height));
        const QColor ink("#102f33"), accent("#087868"), muted("#486565");
        auto text = [&](const QString& value, QRect rect, int size, QColor color, bool bold=false,
                        Qt::Alignment align=Qt::AlignLeft | Qt::AlignVCenter) {
            QFont font = p.font();
            font.setBold(bold);
            const int flags = int(align)|int(Qt::TextWrapAnywhere);
            do {
                font.setPixelSize(size--);
                p.setFont(font);
            } while (size>10 && p.boundingRect(rect,flags,value).height()>rect.height());
            p.setPen(color);
            p.drawText(rect,flags,value);
            return p.boundingRect(rect,flags,value).height();
        };
        p.fillRect(0,0,720,96,ink);
        text("Coach",QRect(36,14,280,62),38,Qt::white,true);
        text("TRAVEL TICKET",QRect(390,18,290,22),14,QColor("#9fe5d0"),true,Qt::AlignRight);
        text(ref(id),QRect(370,40,310,42),28,Qt::white,true,Qt::AlignRight);
        text("LEAD PASSENGER",QRect(36,112,340,22),14,muted,true);
        text(qs(o.name),QRect(36,137,460,61),23,ink,true,Qt::AlignLeft|Qt::AlignTop);
        text("TRAVELLERS",QRect(522,112,165,22),14,muted,true);
        text(QString::number(o.party),QRect(522,134,150,39),27,ink,true);
        int y=208;
        Minute last=0;
        for (const auto& leg : o.trip) {
            const auto start=state.depart(leg), finish=state.arrive(leg);
            const auto& stops=state.stops(leg.shift);
            if (last) {
                text(duration(start-last)+" connection",QRect(38,y,630,48),18,accent,true);
                y+=48;
            }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#edf6f3"));
            p.drawRoundedRect(34,y,652,244,15,15);
            text(qs(state.shift(leg.shift).number),QRect(54,y+10,190,34),21,accent,true);
            text("Seats   "+seatsText(leg),QRect(249,y+14,415,32),18,ink,true,Qt::AlignRight);
            p.setPen(QPen(QColor("#75afa0"),2));
            p.drawLine(151,y+67,151,y+176);
            p.setBrush(Qt::white); p.drawEllipse(QPoint(151,y+68),6,6);
            p.setBrush(accent); p.drawEllipse(QPoint(151,y+173),6,6);
            const auto stop = [&](Minute atStop, int n, int offset) {
                text(timeText(atStop),QRect(54,y+offset,92,36),25,ink,true);
                const int lines = text(qs(stops[n].station),QRect(176,y+offset+2,480,58),22,ink,true,Qt::AlignLeft|Qt::AlignTop);
                text(dateText(atStop),QRect(176,y+offset+lines+5,480,22),15,muted);
            };
            stop(start,leg.from,50);
            stop(finish,leg.to,155);
            y+=248;
            last=finish;
        }
        text("Group fare",QRect(38,y+12,250,42),20,ink,true);
        text(money(state.fare(o.trip)*o.party),QRect(366,y+15,313,44),29,accent,true,Qt::AlignRight);
        p.setPen(QPen(QColor("#bbd3cf"),1,Qt::DashLine));
        p.drawLine(38,y+74,680,y+74);
        text("Check the current booking before departure. All times are local.",
             QRect(38,y+86,640,29),16,muted);
        text("Demo timetable. This document is not valid for real travel.",
             QRect(38,y+116,640,28),15,muted);
        require(p.end(),"Could not finish rendering the ticket.");
    }
    require(output.commit(),"Could not save the PDF. Check free space and permissions.");
}
} // namespace ui
