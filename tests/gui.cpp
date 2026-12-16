#include "ui.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QScrollBar>
#include <QTabWidget>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <iostream>

using namespace ui;
namespace {
void settle() {
    for (int i=0; i<4; ++i) {
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    }
}
template<class T> T* get(QWidget* window, const QString& name) {
    auto* w = window->findChild<T*>(name);
    require(w && w->isEnabled(), "Missing or disabled control " + str(name));
    return w;
}
void click(QWidget* window, QString name) {
    get<QPushButton>(window,name)->click();
    settle();
}
bool dialogOk = false;
void acceptDialog(const std::function<void(QWidget*)>& fill = {}) {
    dialogOk = false;
    QTimer::singleShot(60,[=]{
        auto* d = QApplication::activeModalWidget();
        if (!d) return;
        try {
            if (fill) fill(d);
            get<QPushButton>(d,"accept")->click();
            dialogOk = !d->isVisible();
        } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; }
        if (!dialogOk) d->close();
    });
}
} // namespace
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    app.setStyleSheet(theme());
    try {
        const QDate today(2026,12,12);
        const auto now = at(today,QTime(10,30));
        Desk desk(sample(today),[](const State&){},{Role::Manager,"test.operator"});
        Window w(desk,[=]{return now;});
        w.show();
        auto shot = [&](const QString& name) {
            settle();
            if (argc>1) {
                QDir dir(QString::fromLocal8Bit(argv[1]));
                require(dir.mkpath(".") && w.grab().save(dir.filePath(name+".png")),"Save screenshot");
            }
        };
        shot("today");
        require(get<QPushButton>(&w,"newSale")!=nullptr,"Desk launch");
        QTemporaryDir home;require(home.isValid(),"Account root");
        Accounts profiles(home.path());
        QTimer::singleShot(40,[&]{
            if(auto* login=QApplication::activeModalWidget()) {
                if(argc>1)login->grab().save(QDir(QString::fromLocal8Bit(argv[1])).filePath("login.png"));
                get<QPushButton>(login,"practice")->click();
            }
        });
        const auto preview=signIn(profiles);
        require(preview && preview->practice && preview->role==Role::Clerk && profiles.empty(),"Isolated practice");
        Desk visitor(sample(today),[](const State&){},{Role::Passenger,"casey"});
        Window self(visitor,[=]{return now;}); self.show(); settle();
        require(!self.findChild<QPushButton*>("navOrders") && !self.findChild<QPushButton*>("navAdmin"),"Passenger isolation");
        // TC-05: viewing the public timetable grants no service management access.
        auto readOnly=[&](Window& window) {
            click(&window,"navShifts");
            auto* list=get<QTableWidget>(&window,"services");
            require(list->columnCount()==7 && !window.findChild<QPushButton*>("newService") &&
                    !window.findChild<QPushButton*>("cancelService"),"Timetable must be read-only");
            require(get<QDateEdit>(&window,"serviceDate")->locale().language()==QLocale::English,"English date editor");
            auto* term=get<QLineEdit>(&window,"serviceFilter");
            term->setText("Aberdeen");click(&window,"filterServices");
            require(list->rowCount()==4,"Read-only terminal query");
            term->setText("C101");click(&window,"filterServices");
            get<QCheckBox>(&window,"allDates")->click();
            require(list->rowCount()==9 && list->item(0,6)->text()=="This shift has departed","Public departure status");
            term->setText("Dundee");get<QComboBox>(&window,"serviceField")->setCurrentIndex(2);
            require(list->rowCount()==27,"Intermediate stops only");
        };
        readOnly(self);
        bool denied=false;try{self.showPage(Page::Routes);}catch(const Error&){denied=true;}
        require(denied,"Reject direct navigation outside role");
        click(&self,"navBookings");
        require(!self.findChild<QPushButton*>("refund"),"No unrelated orders");
        self.close();settle();
        click(&w,"navSearch");
        click(&w,"day1");
        shot("journeys");
        click(&w,"navAdmin");
        get<QDateEdit>(&w,"reportDate")->setDate(today.addDays(1));settle();
        get<QSpinBox>(&w,"proposedCapacity")->setValue(5);
        require(get<QLabel>(&w,"forecast")->text().startsWith("1 promoted, 0") && desk.data().shift(5).capacity==4 &&
                desk.data().order(8).status==Status::Waiting,"Preview leaves real inventory unchanged");
        shot("pressure");
        click(&w,"inspect1");
        shot("segments");
        click(&w,"openService");
        require(get<QTableWidget>(&w,"services")->rowCount()==1,"Inspect a service from overview");
        click(&w,"navAdmin");
        get<QDateEdit>(&w,"reportDate")->setDate(today.addDays(80));
        settle();
        require(!w.findChild<QPushButton*>("export")->isEnabled(),"No empty exports");
        get<QDateEdit>(&w,"reportDate")->setDate(today.addDays(1));
        settle();
        click(&w,"navSearch");
        w.resize(960,640);
        shot("compact");
        w.resize(1240,824);
        click(&w,"day2");
        require(get<QDateEdit>(&w,"date")->date()==today.addDays(2),"Move forward a day");
        click(&w,"day0");
        get<QCheckBox>(&w,"directOnly")->click();
        settle();
        require(w.findChildren<QPushButton*>("choose").size()==3,"Direct filter");
        get<QCheckBox>(&w,"directOnly")->click();
        settle();
        click(&w,"swap");
        require(get<QComboBox>(&w,"origin")->currentText()=="Aberdeen","Swap origin");
        click(&w,"swap");
        get<QSpinBox>(&w,"party")->setValue(2);
        click(&w,"search");
        auto* order = get<QComboBox>(&w,"sort");
        order->setCurrentIndex(1);
        order->activated(1);
        settle();
        click(&w,"choose");
        require(get<QTabWidget>(&w,"coaches")->count()==2,"Cheapest transfer shown");
        auto* preference=get<QComboBox>(&w,"preference");
        preference->setCurrentIndex(2); preference->activated(2);
        require(get<QPushButton>(&w,"seat_0_2")->isChecked() && get<QPushButton>(&w,"seat_0_3")->isChecked(),"Aisle selection");
        preference->setCurrentIndex(0); preference->activated(0);
        click(&w,"seat_0_8");
        get<QLineEdit>(&w,"passenger")->setText("Taylor Quinn");
        require(w.findChild<QLabel*>("separation")->isVisible(),"Warn when a pair is split");
        get<QLineEdit>(&w,"passenger1")->setText("Riley Quinn");
        shot("seats");
        click(&w,"confirmBooking");
        require(desk.data().orders.back().status==Status::Pending,"Seat hold");
        shot("review");
        const int firstHold=desk.data().orders.back().id;
        click(&w,"editDetails");
        require(desk.view(firstHold).status==Status::Voided && get<QPushButton>(&w,"seat_0_8")->isChecked() &&
                get<QLineEdit>(&w,"passenger1")->text()=="Riley Quinn","Edit hold retains travellers and seats");
        click(&w,"confirmBooking");
        click(&w,"issue");
        const auto id=desk.data().orders.back().id;
        require(desk.data().order(id).name=="Taylor Quinn" && desk.data().order(id).trip[0].seats.back()==8,"Manual selection persisted");
        shot("booking");
        click(&w,"navHistory");
        require(get<QTableWidget>(&w,"ledger")->rowCount()>=2,"Recorded simulated sale");
        shot("history");
        click(&w,"navOrders");
        QTemporaryDir pdfDir;
        require(pdfDir.isValid(),"Ticket directory");
        const auto dir=argc>1 ? QDir(QString::fromLocal8Bit(argv[1])) : QDir(pdfDir.path());
        const auto ticket=dir.filePath("ticket.pdf");
        exportTicket(desk.data(),id,now,ticket);
        QFile file(ticket);
        require(file.open(QIODevice::ReadOnly) && file.read(5)=="%PDF-" && file.size()>1000,"Generated ticket PDF");
        auto longNames=desk.data();
        longNames.orders.back().riders[0].name="周晓岚 · Taylor Quinn";
        for (auto& route : longNames.routes)
            for (auto& stop : route.stops) if (stop.station=="Edinburgh") stop.station=std::string(95,'W');
        exportTicket(longNames,id,now,dir.filePath("unicode.pdf"));
        exportTicket(desk.data(),1,now,dir.filePath("direct.pdf"));
        acceptDialog();
        click(&w,"refund");
        require(dialogOk && desk.data().order(id).status==Status::Refunded,"Refund from window");
        bool blocked=false;
        try { exportTicket(desk.data(),id,now,dir.filePath("refunded.pdf")); }
        catch (const Error&) { blocked=true; }
        require(blocked,"Do not re-export a refunded ticket");
        click(&w,"navSearch");
        click(&w,"wait");
        get<QLineEdit>(&w,"passenger")->setText("Bea Li");
        get<QLineEdit>(&w,"passenger1")->setText("Ren Li");
        click(&w,"confirmBooking");
        require(desk.data().orders.back().status==Status::Waiting,"Standby");
        shot("queue");
        acceptDialog();
        click(&w,"withdraw");
        require(dialogOk && desk.data().orders.back().status==Status::Withdrawn,"Withdraw");
        click(&w,"navOrders");
        get<QLineEdit>(&w,"orderFilter")->setText("Alex");
        click(&w,"findOrders");
        acceptDialog();
        click(&w,"refund");
        require(dialogOk && desk.data().order(8).promoted,"Promote Sam");
        click(&w,"navShifts");
        shot("services");
        get<QLineEdit>(&w,"serviceFilter")->setText("Aberdeen");
        click(&w,"filterServices");
        auto* table = get<QTableWidget>(&w,"services");
        require(table->rowCount()==4,"Query terminal");
        get<QLineEdit>(&w,"serviceFilter")->setText("C101");
        click(&w,"filterServices");
        require(table->rowCount()==1,"Query service number");
        get<QCheckBox>(&w,"allDates")->click();
        require(table->rowCount()==9 && table->item(0,6)->text()=="This shift has departed","Browse past timetable");
        acceptDialog([](QWidget* d){get<QLineEdit>(d,"serviceNumber")->setText("K515");});
        click(&w,"newService");
        require(dialogOk && desk.data().shifts.back().number=="K515","New service");
        click(&w,"navStations");
        acceptDialog([](QWidget* d){get<QLineEdit>(d,"stationName")->setText("长沙");});
        click(&w,"newStation");
        require(dialogOk && desk.data().stations.back()=="长沙","Add station");
        click(&w,"navRoutes");
        acceptDialog([](QWidget* d){get<QLineEdit>(d,"routeCode")->setText("L7");});
        click(&w,"newRoute");
        require(dialogOk && desk.data().routes.back().code=="L7","Add route");
        click(&w,"navAdmin");
        shot("dashboard");
        click(&w,"inspect1");
        get<QSpinBox>(&w,"proposedCapacity")->setValue(35);
        acceptDialog();
        click(&w,"reviewCapacity");
        require(dialogOk && desk.data().shift(1).capacity==35,"Confirmed capacity preview");
        click(&w,"navShifts");
        if(get<QCheckBox>(&w,"allDates")->isChecked())get<QCheckBox>(&w,"allDates")->click();
        get<QLineEdit>(&w,"serviceFilter")->setText("X20");
        click(&w,"filterServices");
        get<QTableWidget>(&w,"services")->selectRow(0);
        acceptDialog([&](QWidget* d){
            if (argc>1) d->grab().save(dir.filePath("impact.png"));
        });
        click(&w,"cancelService");
        require(dialogOk && desk.data().order(4).status==Status::Disrupted,"Cancellation from table");
        shot("disrupted");
        acceptDialog([&](QWidget* d){
            auto* list=get<QTableWidget>(d,"replacements");
            require(list->rowCount()>0 && get<QLabel>(d,"priceChange")->text().contains("22.50"),"Exact change for replacement");
            get<QCheckBox>(d,"approveChange")->click();
            if (argc>1) d->grab().save(dir.filePath("alternatives.png"));
        });
        click(&w,"replan");
        require(dialogOk && desk.data().order(4).status==Status::Rebooked &&
                desk.data().order(desk.data().order(4).replacement).party==5,"Confirmed replacement");
        shot("rebooked");
        Minute clock = at(today.addDays(1),QTime(7,59));
        Window timed(desk,[&]{return clock;});
        timed.show();
        settle();
        click(&timed,"navSearch");
        click(&timed,"choose");
        get<QLineEdit>(&timed,"passenger")->setText("Unsaved name");
        clock+=1;
        QMetaObject::invokeMethod(timed.findChild<QTimer*>("stationClock"),"timeout",Qt::DirectConnection);
        require(!timed.findChild<QPushButton*>("confirmBooking")->isEnabled() &&
                get<QLineEdit>(&timed,"passenger")->text()=="Unsaved name","Expire checkout in place");
        timed.showPage(Page::Shifts);settle();
        get<QDateEdit>(&timed,"serviceDate")->setDate(today.addDays(1));
        clock+=61;
        QMetaObject::invokeMethod(timed.findChild<QTimer*>("stationClock"),"timeout",Qt::DirectConnection);
        const auto* grid=get<QTableWidget>(&timed,"services");
        const auto cell=grid->findItems("K515",Qt::MatchExactly);
        require(!cell.isEmpty() && grid->item(cell.front()->row(),6)->text()=="This shift has departed",
                "Update open service table at departure");
        Desk gateDesk(sample(today),[](const State&){},{Role::Clerk,"morgan"});
        Window boarding(gateDesk,[&]{return at(today.addDays(1),QTime(7,35));});boarding.show();settle();
        readOnly(boarding);
        click(&boarding,"navGate");
        require(get<QLabel>(&boarding,"gateResult")->property("state")=="info","Neutral initial check-in");
        auto* gate=get<QComboBox>(&boarding,"gateService");
        gate->setCurrentIndex(gate->findData(1));gate->activated(gate->currentIndex());settle();
        const auto& booking=gateDesk.data().order(1);
        const auto code=qs(booking.passes.front().code);
        get<QLineEdit>(&boarding,"scan")->setText(code);click(&boarding,"checkIn");
        require(gateDesk.data().order(1).scanned(),"Check in from desk");
        if(argc>1)boarding.grab().save(dir.filePath("gate.png"));
        get<QLineEdit>(&boarding,"scan")->setText(code);click(&boarding,"checkIn");
        require(get<QLabel>(&boarding,"gateResult")->property("failed").toBool(),"Reject duplicate scan");
        std::cout<<"PASS  passenger booking, changes, manual seats, refund, standby and administration\n";
    } catch(const std::exception& e) { std::cerr<<"FAIL  "<<e.what()<<'\n'; return 1; }
}
