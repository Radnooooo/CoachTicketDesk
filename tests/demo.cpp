// Optional recording tool. It drives the same widgets as the interface test in a
// fixed, in-memory station and writes RGB frames to stdout for an external encoder.
#include "ui.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QPainter>
#include <QTabWidget>
#include <QTimer>
#include <iostream>

using namespace ui;
namespace {
class Recorder {
    Window& w;
    QFile stream;
    QPointF cursor{825,185};
    QString chapter, caption;
    QImage image;
    QPoint dialogOffset;
    void settle() {
        for (int i=0;i<3;++i) {
            QApplication::processEvents();
            QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        }
    }
    void render() {
        image=QImage(1240,892,QImage::Format_RGB32);
        QPainter p(&image);
        p.drawPixmap(0,0,w.grab());
        if (auto* modal=QApplication::activeModalWidget()) {
            p.fillRect(w.rect(),QColor(0,20,24,85));
            dialogOffset=w.rect().center()-modal->rect().center();
            p.drawPixmap(dialogOffset,modal->grab());
        }
        p.fillRect(QRect(0,824,1240,68),QColor("#0b242a"));
        QFont font=p.font(); font.setPixelSize(16); font.setBold(true); p.setFont(font);
        p.setPen(QColor("#8ae5c5"));
        p.drawText(28,864,chapter);
        font.setPixelSize(20);font.setBold(false);p.setFont(font);p.setPen(Qt::white);
        p.drawText(217,865,caption);
    }
    void frame(double pulse=0) {
        auto shot=image.copy();
        QPainter p(&shot);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(cursor);
        if (pulse>0) {
            p.setPen(QPen(QColor("#f7a93d"),3));
            p.setBrush(QColor(255,195,101,72));
            p.drawEllipse(QPointF(0,0),pulse*24,pulse*24);
        }
        p.setBrush(QColor("#132f33"));
        p.setPen(QPen(Qt::white,1.6));
        p.drawPolygon(QPolygon{{0,0},{2,22},{7,17},{12,26},{16,24},{11,15},{19,14}});
        p.end();
        const auto rgb=shot.convertToFormat(QImage::Format_RGB888);
        if (stream.write(reinterpret_cast<const char*>(rgb.constBits()),rgb.sizeInBytes())!=rgb.sizeInBytes())
            throw Error("Frame write failed.");
    }
public:
    explicit Recorder(Window& window):w(window) {
        require(stream.open(stdout,QIODevice::WriteOnly),"Cannot open video pipe.");
    }
    void tell(QString topic,QString text,int frames=34) {
        chapter=topic; caption=text;
        hold(frames);
    }
    void hold(int frames) {
        settle();
        render();
        for(int i=0;i<frames;++i) frame();
    }
    template<class T> T* target(QString name) {
        auto* root=QApplication::activeModalWidget();
        if (!root) root=&w;
        auto* widget=root->findChild<T*>(name);
        require(widget && widget->isVisible() && widget->isEnabled(),"Unavailable control "+str(name));
        return widget;
    }
    void move(QWidget* item,QPoint local={}) {
        auto* modal=QApplication::activeModalWidget();
        if(local.isNull()) local=item->rect().center();
        QPointF dest=modal ? dialogOffset+item->mapTo(modal,local) : item->mapTo(&w,local);
        const auto start=cursor;
        render();
        for(int i=1;i<=10;++i) {
            const double t=i/10.0;
            cursor=start+(dest-start)*(t*t*(3-2*t));
            frame();
        }
        for(int i=1;i<=4;++i) frame(i/4.0);
    }
    void click(QString id) {
        auto* b=target<QPushButton>(id);
        move(b);
        b->click();
        settle();
    }
    void dialog(QString trigger,QString title,QString text) {
        bool handled=false;
        QTimer::singleShot(40,[&]{
            if (auto* modal=QApplication::activeModalWidget()) {
                if(auto* check=modal->findChild<QCheckBox*>("approveChange"))check->setChecked(true);
                tell(title,text,56);
                auto* accept=modal->findChild<QPushButton*>("accept");
                move(accept);
                accept->click();
                handled=!modal->isVisible();
                if (!handled) modal->close();
            }
        });
        click(trigger);
        require(handled,"Dialog could not be confirmed.");
    }
    void type(QString field,QString text) {
        auto* input=target<QLineEdit>(field);
        move(input);
        input->setFocus();
        input->clear();
        for(auto c:text) { input->insert(c);hold(2); }
    }
};
} // namespace
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    app.setStyleSheet(theme());
    try {
        const QDate day(2026,12,12);
        Desk desk(sample(day),[](const State&){},{Role::Manager,"test.operator"});
        Window window(desk,[=]{return at(day,QTime(10,0));});
        window.show();
        Recorder r(window);
        r.hold(10);
        r.click("navSearch");
        r.click("day1");
        r.tell("01   JOURNEY","Compare tomorrow’s coaches from Edinburgh to Aberdeen.",46);
        auto* party=r.target<QSpinBox>("party");
        r.move(party); party->setValue(2); r.hold(9);
        r.click("search");
        r.tell("01   JOURNEY","The price includes both travellers. Sort by total fare.",30);
        auto* sort=r.target<QComboBox>("sort");
        r.move(sort); sort->setCurrentIndex(1); sort->activated(1);
        r.tell("01   JOURNEY","The lowest fare is £36 for two, with a 35-minute change in Dundee.",46);
        r.click("choose");
        r.tell("02   SEATS","The desk recommends seats together on each coach.",42);
        r.click("seat_0_8");
        r.tell("02   SEATS","Choose another seat on the first leg. The second leg stays intact.",42);
        auto* tabs=r.target<QTabWidget>("coaches");
        r.move(tabs,QPoint(283,16)); tabs->setCurrentIndex(1); r.hold(19);
        r.type("passenger","Taylor Quinn");r.type("passenger1","Riley Quinn");
        r.tell("02   SEATS","Confirm both legs in one transaction.",29);
        r.click("confirmBooking");r.hold(30);r.click("issue");
        r.tell("03   BOOKING","One reference covers both services. Save a PDF or refund before boarding.",54);
        r.click("navAdmin");
        r.target<QDateEdit>("reportDate")->setDate(day.addDays(1));
        r.hold(5);
        r.tell("04   OPERATIONS","X42 is full. One passenger is waiting.",42);
        auto* capacity=r.target<QSpinBox>("proposedCapacity");
        r.move(capacity); capacity->setValue(5);
        r.tell("04   OPERATIONS","Preview one extra seat. The live queue is unchanged until confirmation.",48);
        r.dialog("reviewCapacity","04   OPERATIONS","Confirm the increase to book the next eligible passenger.");
        r.tell("04   OPERATIONS","All five seats are occupied. Nobody is left waiting.",44);
        r.click("inspect1");
        r.tell("04   OPERATIONS","C101 has different seat loads on each segment of its route.",45);
        r.click("navShifts");
        r.target<QDateEdit>("serviceDate")->setDate(day.addDays(1));r.hold(6);
        r.tell("05   DISRUPTIONS","Select X20 to see which journeys a cancellation would affect.",32);
        auto* services=r.target<QTableWidget>("services");
        const auto matches=services->findItems("X20",Qt::MatchExactly);
        require(!matches.isEmpty(),"X20 is missing.");
        r.move(services->viewport(),services->visualItemRect(matches.front()).center());
        services->selectRow(matches.front()->row()); r.hold(12);
        r.dialog("cancelService","05   DISRUPTIONS","Review the impact before closing sales.");
        r.tell("05   DISRUPTIONS","The affected group can take a full refund or choose another departure.",43);
        r.dialog("replan","06   REBOOKING","Check the new seats and the fare difference for all five passengers.");
        r.tell("06   REBOOKING","The new ticket is confirmed and linked to the previous reference.",60);
        require(desk.data().order(4).status==Status::Rebooked && desk.data().order(8).promoted,"Demo outcomes");
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
