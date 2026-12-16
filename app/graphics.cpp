// Scalable, local Qt painter artwork shared by navigation and itinerary cards.
#include "ui.hpp"
#include <QPainter>
#include <QPainterPath>

namespace ui {
namespace {
void drawCoach(QPainter& p) {
    p.drawRoundedRect(QRectF(4,3,16,16),4,4);
    p.drawLine(4,12,20,12);
    p.drawLine(9,6,15,6);
    p.drawLine(7,19,7,21);
    p.drawLine(17,19,17,21);
    p.drawPoint(8,15);
    p.drawPoint(16,15);
}
class Track final : public QWidget {
    bool change_;
public:
    explicit Track(bool change) : change_(change) {
        setMinimumSize(95,16);
        setMaximumHeight(16);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#83b6af"),1.6));
        p.drawLine(6,8,width()-6,8);
        p.setBrush(Qt::white);
        p.setPen(QPen(QColor("#12826e"),2));
        p.drawEllipse(QPoint(6,8),4,4);
        if (change_) p.drawEllipse(QPoint(width()/2,8),4,4);
        p.setBrush(QColor("#12826e"));
        p.drawEllipse(QPoint(width()-6,8),4,4);
    }
};

// Vector scenery stays crisp on fractional Windows scaling and Retina displays.
class Landscape final : public QWidget {
public:
    Landscape() { setMinimumSize(225,99); setMaximumHeight(99); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double ratio = std::min(1.0,width()/382.0);
        p.translate(width()-382*ratio, (1-ratio)*52);
        p.scale(ratio,ratio);
        const auto fill = [&](const char* color) { p.setPen(Qt::NoPen); p.setBrush(QColor(color)); };
        fill("#ffca77"); p.drawEllipse(235,6,58,58);
        fill("#d2e5e3");
        p.drawPolygon(QPolygonF{{25,79},{91,47},{108,50},{156,19},{208,61},{238,42},{275,55},{308,31},{375,82}});
        fill("#accdca");
        p.drawPolygon(QPolygonF{{93,76},{155,19},{147,37},{181,42},{183,54},{223,76}});
        fill("#f4f7f7");
        p.drawPolygon(QPolygonF{{131,35},{156,18},{176,37},{157,29},{147,34},{144,31}});
        fill("#7cb4aa");
        QPainterPath slope;
        slope.moveTo(9,82); slope.cubicTo(134,13,182,103,297,47); slope.quadTo(336,33,374,78);
        slope.lineTo(310,87); slope.lineTo(18,87); slope.closeSubpath();
        p.drawPath(slope);
        fill("#438a7e");
        p.drawPolygon(QPolygonF{{100,87},{257,68},{285,72},{333,52},{370,87}});
        auto pine = [&](int x, int y, double scale, const char* color) {
            p.save(); p.translate(x,y); p.scale(scale,scale); fill(color);
            p.drawPolygon(QPolygonF{{0,-54},{-10,-30},{-6,-30},{-14,-14},{-9,-14},{-18,0},{18,0},
                                    {9,-14},{14,-14},{6,-30},{10,-30}});
            p.restore();
        };
        pine(301,84,0.67,"#236759"); pine(316,84,1.03,"#155049"); pine(340,84,0.68,"#246e60");
        pine(78,84,0.76,"#408473"); pine(98,84,1.08,"#1a6357"); pine(114,84,0.62,"#235951");
        fill("#abc9c4"); p.drawRoundedRect(15,84,360,3,2,2);
        fill("#a3c6bf"); p.drawEllipse(110,85,188,6);
        p.translate(135,34);
        fill("#0a6d61"); p.drawRoundedRect(0,1,146,48,8,8);
        fill("#173e43"); p.drawRoundedRect(4,4,138,28,5,5);
        fill("#e7f4ef");
        for(int x=7;x<112;x+=19) p.drawRoundedRect(x,8,16,19,2,2);
        fill("#8cc6be");
        for(int x=7;x<112;x+=19)
            p.drawPolygon(QPolygonF{{double(x),27},{double(x+16),11},{double(x+16),27}});
        fill("#cce9e3"); p.drawRoundedRect(122,7,18,22,3,3);
        fill("#e2f5e9"); p.drawRoundedRect(0,32,146,13,2,2);
        fill("#ffc774"); p.drawRect(0,32,146,4);
        fill("#fff3c2"); p.drawRect(139,38,7,4);
        fill("#092c32"); p.drawRoundedRect(117,7,3,37,1,1);
        for(int x : {22,120}) {
            fill("#153438"); p.drawEllipse(QPoint(x,47),9,9);
            fill("#f0f5ed"); p.drawEllipse(QPoint(x,47),4,4);
        }
    }
};
} // namespace
QWidget* landscape() { return new Landscape; }
QWidget* track(bool change) { return new Track(change); }
QIcon icon(const QString& type, const QString& color) {
    QPixmap image(72,72);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(3,3);
    p.setPen(QPen(QColor(color),1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if (type == "bus") drawCoach(p);
    else if(type=="check") {p.drawEllipse(3,3,18,18);p.drawLine(7,12,11,16);p.drawLine(11,16,17,9);}
    else if(type=="history") {p.drawLine(4,5,20,5);p.drawLine(4,12,20,12);p.drawLine(4,19,14,19);}
    else if(type=="chart") {p.drawLine(3,20,21,20);p.drawLine(5,16,5,10);p.drawLine(12,16,12,4);p.drawLine(19,16,19,8);}
    else if(type=="settings") {
        for(int i:{6,13,20}){ const int x=i==13?16:8; p.drawLine(3,i,x-3,i);p.drawLine(x+3,i,21,i);p.drawEllipse(QPoint(x,i),2,2); }
    }
    else if(type=="logout") {
        p.drawLine(11,4,4,4);p.drawLine(4,4,4,20);p.drawLine(4,20,11,20);
        p.drawLine(10,12,21,12);p.drawLine(17,8,21,12);p.drawLine(17,16,21,12);
    }
    else if (type == "search") { p.drawEllipse(3,3,14,14); p.drawLine(15,15,21,21); }
    else if (type == "ticket") {
        QPainterPath ticket; ticket.moveTo(2,5); ticket.lineTo(22,5); ticket.lineTo(22,10);
        ticket.cubicTo(18,10,18,14,22,14); ticket.lineTo(22,19); ticket.lineTo(2,19);
        ticket.lineTo(2,14); ticket.cubicTo(6,14,6,10,2,10); ticket.closeSubpath();
        p.drawPath(ticket); p.drawLine(15,8,15,10); p.drawLine(15,14,15,16);
    } else if (type == "clock") { p.drawEllipse(3,3,18,18); p.drawLine(12,7,12,12); p.drawLine(12,12,16,14); }
    else if (type == "swap") {
        for(int i = 0; i<2; ++i) {
            p.drawLine(3,8,20,8); p.drawLine(16,4,20,8);
            p.translate(24,24); p.rotate(180);
        }
    } else if (type == "dash") {
        for(int x : {3,14}) for (int y : {3,14}) p.drawRoundedRect(x,y,7,7,2,2);
    } else if (type == "route") {
        p.drawEllipse(2,4,5,5); p.drawEllipse(17,15,5,5);
        QPainterPath line; line.moveTo(7,6); line.lineTo(17,6); line.cubicTo(21,6,21,12,17,12);
        line.lineTo(7,12); line.cubicTo(3,12,3,18,7,18); line.lineTo(17,18); p.drawPath(line);
    } else if (type == "station") {
        QPainterPath pin; pin.moveTo(12,22); pin.cubicTo(9,19,4,14,4,10); pin.cubicTo(4,0,20,0,20,10);
        pin.cubicTo(20,14,15,19,12,22); p.drawPath(pin); p.drawEllipse(9,7,6,6);
    }
    return QIcon(image);
}
} // namespace ui
