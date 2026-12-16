// Optional recording tool. It drives the same widgets as the interface test in a
// fixed, in-memory station and writes RGB frames to stdout for an external encoder.
#include "ui.hpp"
#include "snapshot.hpp"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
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
        while(p.fontMetrics().horizontalAdvance(caption)>988 && font.pixelSize()>16) {
            font.setPixelSize(font.pixelSize()-1);p.setFont(font);
        }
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
#ifdef _WIN32
        require(_setmode(_fileno(stdout),_O_BINARY)!=-1,"Video requires a binary stream.");
#endif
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
    void dialog(QString trigger,QString title,QString text,
                std::function<void(QWidget*)> edit={},QString finish="accept") {
        bool handled=false;
        QTimer::singleShot(40,[&]{
            if (auto* modal=QApplication::activeModalWidget()) {
                if(edit)edit(modal);
                tell(title,text,76);
                auto* accept=modal->findChild<QPushButton*>(finish);
                if(!accept || !accept->isEnabled()){modal->close();return;}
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
    QLocale::setDefault(QLocale(QLocale::English,QLocale::UnitedKingdom));
    app.setStyleSheet(theme());
    try {
        const QDate sampleDay(2026,12,12);
        const auto now=at(sampleDay,QTime(10,0));
        Desk desk(practiceDesk(sample(sampleDay),now),[](const State&){},{Role::Manager,"Casey",true});
        Window window(desk,[=]{return now;});
        window.setFixedSize(1240,824);
        window.show();
        Recorder r(window);
        r.tell("01   STATION","Practice desk    /    Manage services, issue tickets and check in travellers.",65);
        r.click("navShifts");
        r.tell("01   STATION","Every service shows the route, departure, journey time and booked seats.",56);
        r.dialog("newService","01   STATION","Create K515 on five weekdays after checking the dates.",[](QWidget* d){
            d->findChild<QLineEdit*>("serviceNumber")->setText("K515");
            d->findChild<QComboBox*>("frequency")->setCurrentIndex(2);
        });
        require(desk.data().shifts.size()==88,"Schedule failed");
        r.type("serviceFilter","K515");
        auto* all=r.target<QCheckBox>("allDates");
        if(!all->isChecked()){r.move(all);all->click();}
        r.click("filterServices");
        r.tell("01   STATION","One service number can run on several dates.",52);
        require(r.target<QTableWidget>("services")->rowCount()==5,"Expected five results");
        r.type("serviceFilter","C101");r.click("filterServices");
        r.tell("02   TIMETABLE","C101 has departed today. Tomorrow's service can still be sold.",64);
        require(r.target<QTableWidget>("services")->item(0,6)->text()=="This shift has departed","Departure status");
        r.click("navToday");r.click("newSale");
        r.tell("03   JOURNEY","Find two seats from Edinburgh to Aberdeen.",44);
        auto* party=r.target<QSpinBox>("party");
        r.move(party);party->setValue(2);r.hold(10);
        r.click("search");
        r.tell("03   JOURNEY","Choose D01. The total shown covers both adults.",50);
        r.click("choose");
        r.type("passenger","Taylor Quinn");r.type("passenger1","Riley Quinn");
        auto* fare=r.target<QComboBox>("fareType1");
        r.move(fare);fare->setCurrentIndex(1);r.hold(14);
        r.tell("04   SEATS","Riley travels on a student fare. Each seat is tied to one passenger.",56);
        auto* who=r.target<QComboBox>("assignTo");
        r.move(who);who->setCurrentIndex(1);r.click("seat_0_8");
        r.tell("04   SEATS","Move P2 to seat 8. P1 keeps the original seat.",54);
        r.click("confirmBooking");
        const auto id=desk.data().orders.back().id;
        const auto& held=desk.view(id);
        require(held.status==Status::Pending && desk.data().shift(held.trip.front().shift).number=="D01" &&
                held.trip.front().seats.at(1)==8,"Demonstrated hold");
        r.tell("05   REVIEW","Review the fare and the five-minute hold. No real money changes hands.",62);
        r.click("issue");
        r.tell("05   TICKETS","One booking now contains two independent boarding passes.",56);
        r.dialog("showPass","05   TICKETS","The gate looks up the ticket code in the local register.",{},"closePass");
        r.click("navGate");
        r.tell("06   CHECK-IN","Boarding opens 60 minutes before departure. Select Taylor on D01.",55);
        r.click("board_"+QString::number(id)+"_0");
        require(desk.view(id).passes.front().checked,"Boarding not recorded");
        r.tell("06   CHECK-IN","Taylor is on board. A repeat scan would be rejected.",60);
        r.click("navToday");r.type("deskLookup","Taylor Quinn");r.click("lookup");
        r.dialog("refund","07   REFUND","Only Riley's unused ticket is eligible. Taylor keeps the checked-in seat.");
        require(desk.view(id).activeCount()==1 && desk.view(id).riders[1].refunded,"Companion refund failed");
        r.tell("07   REFUND","The booking retains both names and the individual refund status.",58);
        r.click("navToday");r.click("tryStandby");
        r.tell("08   STANDBY","A different coach, X42, is full. Sam is waiting for a seat.",56);
        r.dialog("refund","08   STANDBY","Release Alex's group before departure to clear space on X42.");
        require(desk.view(8).promoted,"Waiting party not promoted");
        r.type("orderFilter","Sam");r.click("findOrders");
        r.tell("08   STANDBY","Sam has been promoted automatically and can now open the ticket.",60);
        r.click("navToday");
        r.dialog("tryDelay","09   DELAY","A 25-minute delay on T14 threatens one connecting booking.",[](QWidget* d){
            d->findChild<QSpinBox*>("delayMinutes")->setValue(25);
        });
        require(atRisk(desk.data(),desk.view(11)),"Missed connection not detected");
        r.tell("09   DELAY","Only 10 minutes remain in Dundee. The minimum transfer is 20 minutes.",65);
        r.dialog("replaceConnection","10   EXCHANGE","Keep T14, choose the later N26 and confirm the fare difference.",[](QWidget* d){
            d->findChild<QCheckBox*>("approveConnection")->setChecked(true);
        });
        require(desk.view(11).status==Status::Rebooked,"Rebooking failed");
        r.tell("10   EXCHANGE","The replacement ticket is ready. The original ticket has been voided.",60);
        r.click("navHistory");
        r.tell("11   ACTIVITY","Sales, boarding, refunds, promotions and exchanges stay on one ledger.",78);
        require(desk.view(id).scanned() && desk.view(8).promoted,"Missing desk outcome");
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
