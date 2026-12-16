// Public timetable plus manager-only maintenance of stations, stops and scheduled services.
#include "ui.hpp"
#include <QCheckBox>
#include <QHeaderView>
#include <algorithm>

namespace ui {
namespace {
QWidget* control(QPushButton* b) {
    b->setProperty("kind","compact");
    auto* w = new QWidget;
    auto* h = row(w,5);
    h->addWidget(b);
    return w;
}
QLineEdit* codeInput(const QString& value) {
    auto* edit = new QLineEdit(value);
    edit->setPlaceholderText("e.g. C101");
    edit->setMaxLength(12);
    return edit;
}
}
void Window::manageStations() {
    header("Stations","Renaming a station updates all routes that use it.");
    auto* add = button("Add station","primary","newStation");
    connect(add,&QPushButton::clicked,this,[=]{ editStation(); });
    body_->addWidget(add,0,Qt::AlignLeft);
    auto* t = table({"Station","Routes","Edit","Remove"},int(data().stations.size()),0);
    t->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Fixed);t->setColumnWidth(3,108);
    t->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Fixed);t->setColumnWidth(2,108);
    int i = 0;
    for (const auto& name : stations(data())) {
        int routes = 0;
        for (const auto& r : data().routes)
            for (const auto& stop : r.stops) if (qs(stop.station)==name) ++routes;
        cells(t,i,{name,QString::number(routes)});
        auto* edit = button("Rename");
        connect(edit,&QPushButton::clicked,this,[=]{ editStation(name); });
        t->setCellWidget(i,2,control(edit));
        auto* remove=button("Delete","compact","deleteStation"+QString::number(i));
        remove->setEnabled(!routes);
        if(routes)remove->setToolTip("Referenced by a route");
        connect(remove,&QPushButton::clicked,this,[=]{
            confirm("Delete station?",name+" will be permanently removed.","Delete",[=]{
                desk_.removeStation(str(name));
                if(query_.from==str(name))query_.from=data().stations.empty()?"":data().stations.front();
                if(query_.to==str(name))query_.to=data().stations.size()<2?"":data().stations[1];
                showPage(Page::Stations,"Station removed.");
            });
        });
        t->setCellWidget(i++,3,control(remove));
    }
    t->setMinimumHeight(500);
    body_->addWidget(t);
}
void Window::editStation(QString previous) {
    auto* input = new QLineEdit(previous);
    input->setObjectName("stationName");
    input->setMaxLength(96);
    formDialog(this,previous.isEmpty()?"Add station":"Rename station","Save",[&](QVBoxLayout* v){
        v->addWidget(field("Station name",input));
    },[&]{
        const auto name = str(input->text());
        desk_.station(name,str(previous));
        if (query_.from == str(previous)) query_.from = name;
        if (query_.to == str(previous)) query_.to = name;
        showPage(Page::Stations,"Station saved.");
    });
}
void Window::manageRoutes() {
    header("Routes","Each route can run on multiple dates. Duplicate a scheduled route to change its stops.");
    auto* add = button("Create route","primary","newRoute");
    connect(add,&QPushButton::clicked,this,[=]{ editRoute(); });
    body_->addWidget(add,0,Qt::AlignLeft);
    for (const auto& r : data().routes) {
        auto* card = panel();
        auto* h = row(card,14);
        auto* v = column(nullptr,0,6);
        v->addWidget(label(qs(r.code)+"    "+duration(r.stops.back().arrival)+"    "+money(r.stops.back().fare),"strong"));
        QStringList names;
        for (const auto& stop : r.stops) names << qs(stop.station);
        auto* path = label(names.join("   →   "),"muted"); path->setWordWrap(true);
        v->addWidget(path);
        h->addLayout(v,1);
        auto* edit = button("View / edit");
        connect(edit,&QPushButton::clicked,this,[=]{ editRoute(qs(r.code)); });
        h->addWidget(edit);
        const auto code=r.code;
        const auto& schedule=data().shifts;
        if(std::none_of(schedule.begin(),schedule.end(),[&](const Shift& s){return s.route==code;})) {
            auto* remove=button("Delete","danger","deleteRoute"+qs(code));h->addWidget(remove);
            connect(remove,&QPushButton::clicked,this,[=]{
                confirm("Delete route?",qs(code)+" will be permanently removed.","Delete",[=]{
                    desk_.removeRoute(code);showPage(Page::Routes,"Route removed.");
                });
            });
        }
        body_->addWidget(card);
    }
}
void Window::editRoute(QString previous) {
    Route old;
    bool locked = false;
    if (!previous.isEmpty()) {
        old = data().route(str(previous));
        for (const auto& s : data().shifts) if (s.route==old.code) locked = true;
    }
    auto* code = codeInput(locked ? "" : previous);
    code->setObjectName("routeCode");
    auto* stops = table({"Station","Arrival (min)","Depart (min)","Fare (pence)"},0,0);
    stops->setMinimumSize(650,310);
    stops->setObjectName("stopTable");
    auto append = [=](const Stop& t){
        int i = stops->rowCount();
        if (i>=30) return;
        stops->insertRow(i);
        stops->setCellWidget(i,0,combo(stations(data()),qs(t.station)));
        stops->setCellWidget(i,1,spin(0,2880,t.arrival));
        stops->setCellWidget(i,2,spin(0,2880,t.departure));
        stops->setCellWidget(i,3,spin(0,1000000,t.fare));
        if (!i) for (int col=1; col<=3; ++col) stops->cellWidget(i,col)->setEnabled(false);
        stops->scrollToBottom();
    };
    auto value = [=](int i,int col){ return static_cast<QSpinBox*>(stops->cellWidget(i,col))->value(); };
    if (old.stops.empty()) {
        const auto names = stations(data());
        append({names.value(0).toStdString(),0,0,0});
        append({names.value(1).toStdString(),60,60,1000});
    } else for (const auto& t : old.stops) append(t);
    formDialog(this,locked?"Duplicate "+previous:previous.isEmpty()?"Create route":"Edit route",
               locked?"Save as new route":"Save route",[&](QVBoxLayout* v){
        v->addWidget(field(locked?"New route code (the original has scheduled services)":"Route code",code));
        v->addWidget(label("Enter cumulative minutes and fares from the first station.","muted"));
        v->addWidget(stops);
        auto* add = button("Add stop","secondary","addStop");
        auto* remove = button("Remove last");
        connect(add,&QPushButton::clicked,stops,[=]{
            const int last = stops->rowCount()-1, t = value(last,2)+30;
            append({"",t,t,value(last,3)+500});
        });
        connect(remove,&QPushButton::clicked,stops,[=]{
            if (stops->rowCount()>2) stops->removeRow(stops->rowCount()-1);
        });
        auto* h = row(); h->addWidget(add); h->addWidget(remove); h->addStretch(); v->addLayout(h);
    },[&]{
        Route result{str(code->text().toUpper()),{}};
        for (int i=0; i<stops->rowCount(); ++i) {
            auto* stop = static_cast<QComboBox*>(stops->cellWidget(i,0));
            result.stops.push_back({str(stop->currentText()),value(i,1),value(i,2),value(i,3)});
        }
        desk_.route(result,locked?"":str(previous));
        showPage(Page::Routes,"Route saved.");
    });
}
void Window::shifts() {
    const bool manage=user().manager();
    header(manage?"Services":"Timetable","Booked shows peak ticket sales. Select a service for stops, temporary holds and through seats.");
    auto* h = row();
    auto* date = dateEdit(shiftDay_);
    date->setCalendarPopup(true); date->setDisplayFormat("dd MMM yyyy");
    date->setObjectName("serviceDate");
    auto* all = new QCheckBox("All dates");
    all->setObjectName("allDates");all->setChecked(allShiftDays_);
    auto* filter = new QLineEdit(shiftFilter_);
    filter->setPlaceholderText("Service number or terminal");
    filter->setObjectName("serviceFilter");
    auto* find = button("Filter","secondary","filterServices");
    auto* by=combo({"Number or terminal","Origin","Intermediate stop","Terminal","Number"});
    by->setObjectName("serviceField");by->setCurrentIndex(serviceField_);by->setMinimumWidth(182);
    by->setAccessibleName("Search field");filter->setAccessibleName("Search timetable");
    h->addWidget(date);h->addWidget(all);h->addSpacing(6);h->addWidget(by);h->addWidget(filter,1);h->addWidget(find);
    body_->addLayout(h);
    auto* tools=row();
    auto* count=label("","strong");tools->addWidget(count);tools->addStretch();
    QPushButton* cancel=nullptr;
    QPushButton* remove=nullptr;
    QPushButton* delay=nullptr;
    if(manage) {
        auto* add=button("Add service","primary","newService");
        cancel=button("Cancel service","danger","cancelService");
        cancel->setEnabled(false);
        cancel->setToolTip("Select a future service first.");
        remove=button("Delete unused","secondary","deleteService");
        remove->setEnabled(false);
        remove->setToolTip("Only services without any bookings or events can be deleted.");
        delay=button("Set delay","secondary","delayService");delay->setEnabled(false);
        tools->addWidget(delay);
        tools->addWidget(remove);tools->addWidget(cancel);tools->addWidget(add);
        connect(add,&QPushButton::clicked,this,[=]{ editShift(); });
    }
    body_->addLayout(tools);
    QStringList headings{"Service","Date","Time","Route","Duration","Booked","Status"};
    if(manage)headings<<"Edit";
    auto* t = table(headings,0,3);
    t->setObjectName("services");
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    auto selected = [=]{
        const auto indexes = t->selectionModel()->selectedRows();
        return indexes.isEmpty()?0:t->item(indexes.front().row(),0)->data(Qt::UserRole).toInt();
    };
    if(manage)connect(t,&QTableWidget::itemSelectionChanged,cancel,[=]{
        int id = selected();
        bool unused=id!=0;
        for(const auto& o:data().orders)for(const auto& l:o.trip)if(l.shift==id)unused=false;
        for(const auto& event:data().log)if(event.service==id)unused=false;
        remove->setEnabled(unused);
        cancel->setEnabled(id && !data().shift(id).cancelled && data().shift(id).expected()>now_());
        delay->setEnabled(cancel->isEnabled());
    });
    if(manage)connect(delay,&QPushButton::clicked,this,[=]{if(selected())delayService(selected());});
    if(manage)connect(remove,&QPushButton::clicked,this,[=]{
        const auto id=selected();if(!id)return;
        const auto service=data().shift(id);
        confirm("Delete unused service?",qs(service.number)+" on "+dateText(service.start)+" will be permanently removed.","Delete",[=]{
            desk_.removeShift(id);showPage(Page::Shifts,"Unused service removed.");
        });
    });
    if(manage)connect(cancel,&QPushButton::clicked,this,[=]{ if (selected()) cancelService(selected()); });
    auto* details=panel();auto* detailBox=column(details,12,7);
    auto* stops=label("","caption");stops->setWordWrap(true);stops->setObjectName("serviceStops");
    auto* line=row();auto* totals=label("","muted");totals->setWordWrap(true);line->addWidget(totals,1);
    auto* pick=button(user().staff()?"Sell this trip":"Book this trip","primary","bookSelected");
    line->addWidget(pick);detailBox->addWidget(stops);detailBox->addLayout(line);body_->addWidget(details);details->hide();
    auto refreshSelection=[=]{
        const auto id=selected();
        details->setVisible(id!=0);if(!id)return;
        const auto& route=data().stops(id);
        const auto& service=data().shift(id);
        QStringList items;
        for(const auto& stop:route)items<<qs(stop.station)+"  "+timeText(service.expected()+stop.departure);
        stops->setText(qs(service.number)+"    ·    "+items.join("   →   "));
        Leg through{id,0,int(route.size())-1,{}};
        const auto free=available(data(),through).size();
        const auto status=qs(statusText(service,now_()));
        const auto peak=peakLoad(data(),id);
        totals->setText(status+QString("    ·    Peak sold %1    ·    Peak including holds %2    ·    %3 through seats free    ·    %4 per adult")
                        .arg(peak.sold).arg(peak.occupied).arg(free).arg(money(data().fare({through}))));
        pick->setText(free?(user().staff()?"Sell this trip":"Book this trip"):"Join waiting list");
        pick->setVisible(!service.cancelled && service.expected()>now_());
    };
    connect(t,&QTableWidget::itemSelectionChanged,t,refreshSelection);
    connect(pick,&QPushButton::clicked,t,[=]{
        const int id=selected();if(!id)return;
        const auto& service=data().shift(id);
        if(service.cancelled || service.expected()<=now_()){refreshSelection();return;}
        const auto& route=data().stops(id);
        trip_={{id,0,int(route.size())-1,{}}};
        standby_=available(data(),trip_.front()).empty();
        returnSearch_=false;outwardLegs_=0;
        const auto start=at(dateOf(service.expected()));
        query_={route.front().station,route.back().station,start,start+day,1};
        returnPage_=Page::Shifts;showPage(Page::Seats);
    });
    t->setMinimumHeight(412);
    body_->addWidget(t);
    auto update = [=]{
        shiftDay_ = date->date();
        shiftFilter_ = filter->text().trimmed();
        serviceField_=by->currentIndex();
        filter->setPlaceholderText(QStringList{"Service number or terminal","Origin","Intermediate stop","Terminal","Service number"}.at(serviceField_));
        allShiftDays_=all->isChecked();date->setDisabled(allShiftDays_);
        t->clearSelection();
        t->setRowCount(0);
        auto sorted = data().shifts;
        std::sort(sorted.begin(),sorted.end(),[](const Shift& a, const Shift& b){ return a.expected()<b.expected(); });
        const auto now = now_();
        for (const auto& s : sorted) {
            const auto& line = data().stops(s.id);
            const auto dest = qs(line.back().station);
            if (!all->isChecked() && dateOf(s.expected())!=shiftDay_) continue;
            auto match=[&](const std::string& value){return qs(value).contains(shiftFilter_,Qt::CaseInsensitive);};
            if(!shiftFilter_.isEmpty()) {
                const bool found=serviceField_==1?match(line.front().station):
                    serviceField_==2?std::any_of(line.begin()+1,line.end()-1,[&](const Stop& a){return match(a.station);}):
                    serviceField_==3?match(line.back().station):serviceField_==4?match(s.number):
                    match(s.number) || match(line.back().station);
                if(!found)continue;
            }
            const auto peak=peakLoad(data(),s.id);
            const int i=t->rowCount();
            t->insertRow(i);
            QString status = qs(statusText(s,now));
            if (!s.cancelled && s.expected()>now && available(data(),{s.id,0,int(line.size())-1,{}}).empty()) status = s.delay?status+" · Full":"Full route sold out";
            cells(t,i,{qs(s.number),dateOf(s.expected()).toString("dd MMM yy"),timeText(s.expected()),
                      qs(line.front().station)+" → "+dest,duration(line.back().arrival),
                      QString("%1 / %2").arg(peak.sold).arg(s.capacity),status});
            t->item(i,0)->setData(Qt::UserRole,s.id);
            t->item(i,5)->setToolTip(QString("Peak including temporary holds   %1 / %2").arg(peak.occupied).arg(s.capacity));
            if (s.cancelled) t->item(i,6)->setForeground(QColor("#aa4035"));
            QStringList calls;
            for(const auto& stop:line)calls<<qs(stop.station);
            t->item(i,3)->setToolTip(calls.join(" → "));
            if(!manage)continue;
            auto* edit = button("Edit");
            edit->setEnabled(!s.cancelled && !s.delay && s.expected()>now);
            connect(edit,&QPushButton::clicked,this,[=]{ editShift(s.id); });
            t->setCellWidget(i,7,control(edit));
        }
        count->setText(t->rowCount()?QString("%1 service%2").arg(t->rowCount()).arg(t->rowCount()==1?"":"s"):"No matches");
    };
    connect(&clock_,&QTimer::timeout,t,[=,last=now_()]() mutable {
        const auto now=now_();
        if (now==last) return;
        last=now;
        refreshSelection();
        for (int i=0; i<t->rowCount(); ++i) {
            const int id=t->item(i,0)->data(Qt::UserRole).toInt();
            const auto& shift=data().shift(id);
            if (shift.expected()<=now && !shift.cancelled) {
                t->item(i,6)->setText(qs(statusText(shift,now)));
                if(!manage)continue;
                t->cellWidget(i,7)->setDisabled(true);
                if (selected()==id) {cancel->setEnabled(false);delay->setEnabled(false);}
            }
        }
    });
    connect(date,&QDateEdit::dateChanged,t,update);
    connect(all,&QCheckBox::toggled,t,update);
    connect(find,&QPushButton::clicked,t,update);
    connect(filter,&QLineEdit::returnPressed,t,update);
    connect(by,&QComboBox::currentIndexChanged,t,update);
    update();
}
void Window::delayService(int id) {
    const auto service=data().shift(id);
    auto* minutes=spin(0,720,service.delay);
    minutes->setSuffix(" min");minutes->setObjectName("delayMinutes");
    auto* preview=label("","callout");preview->setWordWrap(true);preview->setMaximumWidth(460);
    preview->setObjectName("delayPreview");
    auto refresh=[&]{
        auto expected=service.start+minutes->value();
        try {
            Desk sandbox(data(),[](const State&){},user());
            auto affected=sandbox.delay(id,minutes->value(),now_());
            int released=0;
            for(const auto& o:data().orders)if(o.status==Status::Pending &&
                      sandbox.data().order(o.id).status==Status::Voided)++released;
            preview->setText(QString("Expected %1   %2\nBookings at risk   %3     ·     Holds to release   %4")
                    .arg(dateText(expected),timeText(expected)).arg(affected.size()).arg(released));
        }catch(const Error& e){preview->setText(QString::fromUtf8(e.what()));}
    };
    formDialog(this,"Update "+qs(service.number),"Apply delay",[&](QVBoxLayout* v){
        v->addWidget(label("Scheduled   "+dateText(service.start)+"    "+timeText(service.start),"strong"));
        v->addWidget(field("Total delay from scheduled departure",minutes));
        v->addWidget(preview);connect(minutes,&QSpinBox::valueChanged,preview,refresh);refresh();
    },[&]{
        const auto affected=desk_.delay(id,minutes->value(),now_());
        shiftDay_=dateOf(data().shift(id).expected());
        if(affected.empty())showPage(Page::Shifts,"Expected time updated. No connections at risk.");
        else {
            orderFilter_.clear();routeFilter_=qs(service.number);orderStatus_=0;orderDay_=QDate();
            selectedOrder_=affected.front();unresolvedOnly_=true;
            showPage(Page::Orders,QString("%1 updated. Affected bookings   %2").arg(qs(service.number)).arg(affected.size()));
        }
    });
}
void Window::editShift(int id) {
    const auto shift = id ? data().shift(id) : Shift{0,{}, {},at(shiftDay_,QTime(9,0)),32};
    auto* number = codeInput(qs(shift.number));
    number->setObjectName("serviceNumber");
    QStringList codes;
    for (const auto& r : data().routes) codes << qs(r.code);
    auto* line = combo(codes,qs(shift.route));
    auto* date = dateEdit(dateOf(shift.start));
    date->setCalendarPopup(true); date->setDisplayFormat("dd MMM yyyy");
    date->setMinimumDate(dateOf(now_()));
    auto* time = new QTimeEdit(timeOf(shift.start));
    time->setDisplayFormat("HH:mm");
    auto* capacity = spin(1,maxSeats,shift.capacity);
    capacity->setObjectName("capacity");
    auto* frequency=combo({"Once","Every day","Weekdays","Weekends","Weekly"});
    frequency->setObjectName("frequency");
    auto* end=dateEdit(date->date().addDays(6));end->setObjectName("repeatUntil");
    auto* preview=label("","muted");preview->setWordWrap(true);preview->setMaximumWidth(455);
    preview->setObjectName("batchPreview");
    auto service=[&]{return Shift{id,str(number->text().toUpper()),str(line->currentText()),
                                  at(date->date(),time->time()),capacity->value()};};
    auto batch=[&]{
        unsigned mask[]={127,127,31,96,1u<<(date->date().dayOfWeek()-1)};
        return recurring(service(),at(end->date()),mask[frequency->currentIndex()]);
    };
    auto refresh=[&]{
        end->setDisabled(!frequency->currentIndex());
        if(!frequency->currentIndex()){preview->hide();return;}
        preview->show();
        try {
            auto plan=batch();
            auto invalid=conflicts(data(),plan,now_());
            QStringList dates;
            for(auto d:invalid)if(dates.size()<5)dates<<dateOf(d).toString("dd MMM");
            auto msg=QString("%1 departures    ·    %2 conflicts").arg(plan.size()).arg(invalid.size());
            if(!invalid.empty())msg+="\nPast or duplicate departures on "+dates.join(", ")+
                (invalid.size()>5?" …":"")+". No services will be added.";
            preview->setText(msg);
        }catch(const Error& e){preview->setText(QString::fromUtf8(e.what()));}
    };
    bool locked = false;
    for (const auto& o : data().orders) for (const auto& l : o.trip) if (l.shift==id) locked = true;
    formDialog(this,id?"Edit service":"Add service","Save service",[&](QVBoxLayout* v){
        v->addWidget(field("Service number",number));
        v->addWidget(field("Route",line));
        auto* h = row(); h->addWidget(field("Departure date",date)); h->addWidget(field("Time",time));
        v->addLayout(h);
        v->addWidget(field("Seat capacity",capacity));
        if(!id) {
            auto* options=row();options->addWidget(field("Repeat",frequency));options->addWidget(field("Through",end));
            v->addLayout(options);v->addWidget(preview);
            connect(date,&QDateEdit::dateChanged,preview,[&](QDate d){
                if(end->date()<d)end->setDate(d.addDays(6));
                refresh();
            });
            connect(number,&QLineEdit::textChanged,preview,refresh);
            connect(time,&QTimeEdit::timeChanged,preview,refresh);
            connect(frequency,&QComboBox::currentIndexChanged,preview,refresh);
            connect(end,&QDateEdit::dateChanged,preview,refresh);
            refresh();
        } else {
            // Hidden controls keep the dialog as parent and share its lifetime.
            for(QWidget* w:std::vector<QWidget*>{frequency,end,preview}){w->setParent(v->parentWidget());w->hide();}
        }
        if (locked) {
            number->setDisabled(true); line->setDisabled(true); date->setDisabled(true); time->setDisabled(true);
            v->addWidget(label("Existing orders lock this service’s route and departure.","muted"));
        }
    },[&]{
        int count=1;
        if(!id && frequency->currentIndex()) {
            const auto plan=batch();
            desk_.scheduleMany(plan,now_());count=int(plan.size());shiftDay_=dateOf(plan.front().start);
        } else {
            desk_.schedule(service(),now_());shiftDay_=date->date();
        }
        shiftFilter_.clear();serviceField_=0;allShiftDays_=false;
        showPage(Page::Shifts,count==1?"Service saved.":QString("%1 services added.").arg(count));
    });
}
} // namespace ui
