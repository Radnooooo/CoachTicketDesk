#include "ui.hpp"
#include "snapshot.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QScrollBar>
#include <QFontDatabase>
#include <QStandardPaths>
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
void checkWidth(Window& window,const std::string& page) {
    settle();
    auto* bar=get<QScrollArea>(&window,"pageScroll")->horizontalScrollBar();
    require(!bar->maximum(),page+" exceeds the viewport by "+std::to_string(bar->maximum())+" pixels");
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
    QLocale::setDefault(QLocale(QLocale::English,QLocale::UnitedKingdom));
#ifdef Q_OS_WIN
    // Some Qt offscreen builds start without a system font database.
    if(QFontDatabase::families().isEmpty()) {
        const QDir fonts(QStandardPaths::writableLocation(QStandardPaths::FontsLocation));
        for(const auto* file:{"segoeui.ttf","segoeuib.ttf","seguisb.ttf","msyh.ttc"})
            QFontDatabase::addApplicationFont(fonts.filePath(file));
        app.setFont(QFont("Segoe UI",9));
    }
#endif
    app.setStyleSheet(theme());
    try {
        const QDate today(2026,12,12);
        const auto now = at(today,QTime(10,30));
        Desk desk(sample(today),[](const State&){},{Role::Manager,"test.operator"});
        Window w(desk,[=]{return now;});
        w.show();
        auto shot = [&](const QString& name) {
            settle();
            if(name.startsWith("compact"))checkWidth(w,str(name));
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
        get<QComboBox>(&w,"assignTo")->setCurrentIndex(1);
        click(&w,"seat_0_8");
        require(get<QLabel>(&w,"seatSummary0")->text().contains("P2 → 8"),"Manual seat stays bound to P2");
        get<QLineEdit>(&w,"passenger")->setText("Taylor Quinn");
        require(w.findChild<QLabel*>("separation")->isVisible(),"Warn when a pair is split");
        get<QLineEdit>(&w,"passenger1")->setText("Riley Quinn");
        shot("seats");
        w.resize(960,640);shot("compact-seats");w.resize(1240,824);settle();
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
        w.resize(960,640);shot("compact-booking");w.resize(1240,824);settle();
        click(&w,"navHistory");
        require(get<QTableWidget>(&w,"ledger")->rowCount()>=2,"Recorded simulated sale");
        shot("history");
        dialogOk=false;
        QTimer::singleShot(50,[&]{
            auto* d=QApplication::activeModalWidget();if(!d)return;
            auto* summary=d->findChild<QTableWidget*>("summaryGrid");dialogOk=summary && summary->rowCount()>0;
            d->close();
        });
        click(&w,"closeout");require(dialogOk,"Inspect simulated cash summary");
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
        acceptDialog([](QWidget* d){
            get<QLineEdit>(d,"serviceNumber")->setText("Z21");
            get<QComboBox>(d,"frequency")->setCurrentIndex(2);
            require(get<QLabel>(d,"batchPreview")->text().contains("5 departures"),"Batch preview");
        });
        const auto before=desk.data().shifts.size();
        click(&w,"newService");
        require(dialogOk && desk.data().shifts.size()==before+5,"Weekly schedule from window");
        get<QLineEdit>(&w,"serviceFilter")->setText("Z21");click(&w,"filterServices");
        get<QTableWidget>(&w,"services")->selectRow(0);
        acceptDialog();click(&w,"deleteService");
        require(dialogOk && desk.data().shifts.size()==before+4,"Remove an unused service after confirmation");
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
        dialogOk=false;
        QTimer::singleShot(60,[&]{
            auto* d=QApplication::activeModalWidget();if(!d)return;
            auto* grid=d->findChild<QTableWidget*>("trends");
            dialogOk=grid && grid->rowCount()==7;
            if(argc>1)d->grab().save(dir.filePath("range.png"));
            d->close();
        });
        click(&w,"dateRange");require(dialogOk,"Inspect seven-day report");
        click(&w,"inspect1");
        get<QSpinBox>(&w,"proposedCapacity")->setValue(35);
        acceptDialog();
        click(&w,"reviewCapacity");
        require(dialogOk && desk.data().shift(1).capacity==35,"Confirmed capacity preview");
        click(&w,"navShifts");
        if(get<QCheckBox>(&w,"allDates")->isChecked())get<QCheckBox>(&w,"allDates")->click();
        get<QDateEdit>(&w,"serviceDate")->setDate(today.addDays(1));
        get<QLineEdit>(&w,"serviceFilter")->setText("X20");
        click(&w,"filterServices");
        get<QTableWidget>(&w,"services")->selectRow(0);
        require(get<QTableWidget>(&w,"services")->item(0,0)->data(Qt::UserRole).toInt()==2,"Target the dated service, not just X20");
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
        boarding.resize(960,640);checkWidth(boarding,"Gate");
        if(argc>1)boarding.grab().save(dir.filePath("compact-gate.png"));
        boarding.resize(1240,824);settle();
        get<QLineEdit>(&boarding,"scan")->setText(code);click(&boarding,"checkIn");
        require(get<QLabel>(&boarding,"gateResult")->property("failed").toBool(),"Reject duplicate scan");
        acceptDialog();click(&boarding,"undo_1_0");
        require(dialogOk && !gateDesk.view(1).scanned(),"Undo from manifest");
        click(&boarding,"board_1_0");
        require(gateDesk.view(1).scanned(),"Quick boarding from manifest");
        click(&boarding,"navOrders");
        get<QLineEdit>(&boarding,"orderFilter")->setText(code);click(&boarding,"findOrders");
        acceptDialog([&](QWidget* d){
            auto* first=d->findChild<QCheckBox*>("refundPerson0");
            require(first && !first->isEnabled() && !first->isChecked() &&
                    get<QCheckBox>(d,"refundPerson1")->isChecked(),"Exclude the boarded traveller");
            if(argc>1)d->grab().save(dir.filePath("partial.png"));
        });
        click(&boarding,"refund");
        require(dialogOk && gateDesk.view(1).activeCount()==1 && gateDesk.view(1).passes[0].checked,
                "Refund only unboarded passengers");
        Desk mixed(sample(today),[](const State&){},{Role::Passenger,"rider"});
        Window personal(mixed,[=]{return now;});personal.show();settle();
        click(&personal,"day1");
        get<QSpinBox>(&personal,"party")->setValue(3);click(&personal,"search");
        auto* cheapest=get<QComboBox>(&personal,"sort");cheapest->setCurrentIndex(1);cheapest->activated(1);settle();
        click(&personal,"choose");
        get<QLineEdit>(&personal,"passenger")->setText("Ava");
        get<QLineEdit>(&personal,"passenger1")->setText("Mira");
        get<QLineEdit>(&personal,"passenger2")->setText("Cal");
        get<QComboBox>(&personal,"fareType1")->setCurrentIndex(1);
        get<QComboBox>(&personal,"fareType2")->setCurrentIndex(2);
        click(&personal,"confirmBooking");click(&personal,"editDetails");
        require(get<QLineEdit>(&personal,"passenger1")->text()=="Mira" &&
                get<QComboBox>(&personal,"fareType2")->currentIndex()==2,"Restore mixed fare input");
        click(&personal,"seat_0_8");click(&personal,"confirmBooking");click(&personal,"issue");
        const auto sale=mixed.data().orders.back();
        require(sale.passes.size()==6 && mixed.data().total(sale)==4140,"Mixed fares on two coaches");
        exportTicket(mixed.data(),sale.id,now,dir.filePath("mixed.pdf"));
        get<QLineEdit>(&personal,"orderFilter")->setText("Mira");click(&personal,"findOrders");
        require(get<QLabel>(&personal,"orderRider1")->text()=="Mira","Find a companion");
        acceptDialog([&](QWidget* d){
            get<QCheckBox>(d,"refundPerson0")->click();
            get<QCheckBox>(d,"refundPerson2")->click();
            require(get<QLabel>(d,"refundAmount")->text().contains("14.40"),"Exact passenger refund preview");
        });
        click(&personal,"refund");
        require(dialogOk && mixed.data().remaining(mixed.view(sale.id))==2700,"Partial mixed refund");
        exportTicket(mixed.data(),sale.id,now,dir.filePath("partial.pdf"));
        QTimer::singleShot(50,[&]{
            auto* d=QApplication::activeModalWidget();
            if(!d)return;
            auto* passes=d->findChild<QComboBox*>("passList");
            dialogOk=passes && passes->count()==4 && !passes->itemText(1).contains("Mira");
            d->close();
        });
        dialogOk=false;click(&personal,"showPass");
        require(dialogOk,"Hide both refunded boarding passes");
        acceptDialog([&](QWidget* d){
            get<QDateEdit>(d,"exchangeDate")->setDate(today.addDays(2));
            get<QCheckBox>(d,"approveChange")->click();
        });
        click(&personal,"replan");
        require(dialogOk && mixed.view(sale.id).status==Status::Rebooked &&
                mixed.data().orders.back().party==2,"Passenger reschedules active group");
        Desk both(sample(today),[](const State&){},{Role::Passenger,"rider.two"});
        Window round(both,[=]{return now;});round.show();settle();
        click(&round,"day1");
        if(argc>1)round.grab().save(dir.filePath("passenger.png"));
        get<QComboBox>(&round,"journeyType")->setCurrentIndex(1);
        get<QDateEdit>(&round,"returnDate")->setDate(today.addDays(2));click(&round,"search");
        round.resize(960,640);checkWidth(round,"Return search");round.resize(1240,824);settle();
        acceptDialog([&](QWidget* d){
            require(get<QTableWidget>(d,"returnOptions")->rowCount()>=1,"Return journeys");
            if(argc>1)d->grab().save(dir.filePath("return-options.png"));
        });
        click(&round,"choose");
        require(dialogOk,"Select return from list");
        get<QLineEdit>(&round,"passenger")->setText("Jordan");click(&round,"confirmBooking");
        if(argc>1)round.grab().save(dir.filePath("return-review.png"));
        round.resize(960,640);checkWidth(round,"Return review");round.resize(1240,824);settle();
        click(&round,"editDetails");
        require(get<QLineEdit>(&round,"passenger")->text()=="Jordan" && get<QTabWidget>(&round,"coaches")->count()==2,
                "Retain both directions on edit");
        click(&round,"confirmBooking");click(&round,"issue");
        const auto last=both.data().orders.back();
        require(last.inbound && last.partner && both.view(last.partner).status==Status::Confirmed,"Issue both tickets");
        click(&round,"linkedTrip");
        require(get<QPushButton>(&round,"linkedTrip")->text().contains("Outward"),"Navigate between both orders");
        Desk disrupted(sample(today),[](const State&){},{Role::Manager,"operator"});
        const auto nextDay=at(today.addDays(1));
        const auto late=disrupted.schedule({0,"N26","NORTH",nextDay+730,12},now);
        const auto missed=disrupted.buy({{3,0,2,{}},{4,0,1,{}}},1,"Eli",now);
        Window recovery(disrupted,[&]{return now;});recovery.show();settle();
        click(&recovery,"navShifts");
        get<QDateEdit>(&recovery,"serviceDate")->setDate(today.addDays(1));
        get<QLineEdit>(&recovery,"serviceFilter")->setText("T14");click(&recovery,"filterServices");
        get<QTableWidget>(&recovery,"services")->selectRow(0);
        acceptDialog([&](QWidget* d){
            get<QSpinBox>(d,"delayMinutes")->setValue(25);
            require(get<QLabel>(d,"delayPreview")->text().contains("Bookings at risk   1"),"One connection impacted");
        });
        click(&recovery,"delayService");
        require(dialogOk && get<QLabel>(&recovery,"riskBanner")->text().contains("10 min"),"TC-10: actual transfer warning");
        if(argc>1)recovery.grab().save(dir.filePath("risk.png"));
        recovery.resize(960,640);checkWidth(recovery,"Connection risk");recovery.resize(1240,824);settle();
        exportTicket(disrupted.data(),missed,now,dir.filePath("risk.pdf"));
        QTimer::singleShot(60,[&]{
            auto* d=QApplication::activeModalWidget();
            if(!d)return;
            auto* available=d->findChild<QComboBox*>("passList");
            dialogOk=available && available->count()==1 && available->currentText().contains("T14");
            d->close();
        });
        dialogOk=false;click(&recovery,"showPass");
        require(dialogOk,"No boarding code for an invalid transfer");
        acceptDialog([&](QWidget* d){
            get<QCheckBox>(d,"approveConnection")->click();
            if(argc>1)d->grab().save(dir.filePath("rescue.png"));
        });
        click(&recovery,"replaceConnection");
        require(dialogOk && disrupted.view(disrupted.view(missed).replacement).trip.back().shift==late,
                "Replace second leg from risk banner");
        // The public practice buttons must lead to live data, even near midnight.
        const auto lateNow=at(today,QTime(23,47));
        Desk practice(practiceDesk(sample(today),lateNow),[](const State&){},{Role::Manager,"Casey",true});
        Window demo(practice,[&]{return lateNow;});demo.show();settle();
        if(argc>1)demo.grab().save(dir.filePath("practice.png"));
        demo.resize(960,640);checkWidth(demo,"Practice");demo.resize(1240,824);settle();
        click(&demo,"tryBoarding");
        require(get<QComboBox>(&demo,"gateService")->currentText().contains("D01") &&
                get<QTableWidget>(&demo,"manifest")->rowCount()==2,"Overnight practice boarding");
        click(&demo,"board_10_0");
        require(practice.view(10).scanned(),"Working practice check-in");
        click(&demo,"navToday");click(&demo,"tryStandby");
        require(get<QPushButton>(&demo,"refund")->isEnabled(),"Practice group can release seats");
        click(&demo,"navToday");
        acceptDialog([&](QWidget* d){get<QSpinBox>(d,"delayMinutes")->setValue(25);});
        click(&demo,"tryDelay");
        require(dialogOk && get<QPushButton>(&demo,"replaceConnection")->isVisible(),"Practice recovery");
        click(&demo,"navShifts");
        get<QDateEdit>(&demo,"serviceDate")->setDate(today.addDays(1));
        get<QLineEdit>(&demo,"serviceFilter")->setText("N26");click(&demo,"filterServices");
        get<QTableWidget>(&demo,"services")->selectRow(0);
        click(&demo,"bookSelected");
        require(get<QPushButton>(&demo,"confirmBooking")->isVisible(),"Timetable to seats");
        // TC-12: preview and commit through the real settings dialog.
        QTemporaryDir local;require(local.isValid(),"Isolated live profile");
        Storage storage(local.filePath("desk"));
        Accounts accounts(storage.path());
        auto manager=accounts.setup("station","manager-test-pass");
        auto initial=storage.load(today,false);
        Desk live(initial,[&](const State& s){storage.save(s);},manager);
        const auto backup=local.filePath("backup.json");
        require(QFile::copy(QDir(storage.path()).filePath("desk.json"),backup),"Backup test file");
        live.station("Extra");
        const auto beforeRestore=encode(live.data());
        Window setup(live,[=]{return now;},&storage,&accounts);
        setup.show();settle();click(&setup,"navSettings");
        const auto damaged=local.filePath("bad.json");
        QFile bad(damaged);require(bad.open(QIODevice::WriteOnly),"Invalid fixture");
        bad.write("{bad-file");bad.close();
        acceptDialog([&](QWidget* d){
            auto* edit=get<QLineEdit>(d,"restoreFile");
            edit->setText(damaged);get<QPushButton>(d,"checkBackup")->click();
            require(!d->findChild<QCheckBox*>("restoreConsent")->isEnabled() && encode(live.data())==beforeRestore,
                    "Invalid restore leaves desk unchanged");
            edit->setText(backup);get<QPushButton>(d,"checkBackup")->click();
            require(get<QLabel>(d,"restorePreview")->text().contains("81 services"),"Preview validated file");
            get<QCheckBox>(d,"restoreConsent")->click();
        });
        click(&setup,"restore");
        require(dialogOk && encode(live.data())==encode(initial) &&
                encode(storage.inspectBackup(QDir(storage.path()).filePath("previous.json")))==beforeRestore,
                "Restore keeps previous live snapshot");
        std::cout<<"PASS  passenger booking, changes, manual seats, refund, standby and administration\n";
    } catch(const std::exception& e) { std::cerr<<"FAIL  "<<e.what()<<'\n'; return 1; }
}
