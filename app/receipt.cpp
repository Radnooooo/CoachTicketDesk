// Review a held itinerary, issue tickets and make recorded desk activity inspectable.
#include "ui.hpp"
#include <QHeaderView>
#include <QCheckBox>
#include <QFileDialog>
#include <QDialogButtonBox>
#include <algorithm>
#include <cstdlib>

namespace ui {
QString fareTitle(FareType type){return QStringList{"Adult","Student","Child"}.at(int(type));}
QString actionTitle(Activity a){
    return QStringList{"Seat hold","Ticket issued","Hold released","Refund","Replacement","Checked in","PDF exported",
                       "Standby joined","Withdrawn","Standby issued","Disruption","Queue closed","Cancelled service","Passenger refund","Check-in undone","Delay update"}.at(int(a));
}
QString methodTitle(Method type){return QStringList{"—","Cash","Card","Self-service","Auto standby"}.at(int(type));}
QString signedAmount(int amount){return amount<0?QString("−")+money(-amount):amount?QString("+")+money(amount):"—";}
QString ticketState(const State& s,const Order& o,Minute now) {
    if(o.status==Status::Waiting && s.depart(o.trip.front())<=now)return "Expired";
    if(o.status==Status::Confirmed) {
        if(atRisk(s,o) && s.depart(o.trip.back())>now)return "Connection at risk";
        if(!fitsPartner(s,o,o.trip) && s.depart(o.trip.back())>now)return "Return at risk";
        const auto n=std::count_if(o.passes.begin(),o.passes.end(),[](const auto& p){return p.checked;});
        if(s.arrive(o.trip.back())<=now) {
            if(n==0)return "No-show";
            return size_t(n)==o.trip.size()*o.activeCount()?"Completed":"Partial trip";
        }
        if(s.depart(o.trip.front())<=now)return n?"In transit":"Missed";
        if(n)return size_t(n)==o.trip.size()*o.activeCount()?"Checked in":"Boarding";
    }
    return QStringList{"Confirmed","Waiting","Refunded","Withdrawn","Disrupted","Rebooked","Closed","On hold","Released"}.at(int(o.status));
}
void Window::showResult(int id,const QString& message) {
    const auto& order=desk_.view(id);
    selectedOrder_=id;orderDay_=QDate();orderStatus_=0;orderFilter_.clear();routeFilter_.clear();unresolvedOnly_=false;
    const bool waiting=order.status==Status::Waiting;
    auto where=user().staff()?(waiting?Page::Standby:Page::Orders):(waiting?Page::Queue:Page::Bookings);
    justIssued_=page_==Page::Review && order.status==Status::Confirmed;
    showPage(where,message);
    justIssued_=false;
}
void Window::review() {
    auto o=desk_.view(selectedOrder_);
    if(o.inbound)o=desk_.view(o.partner);
    auto allLegs=o.trip;
    if(o.partner) {
        const auto& back=desk_.view(o.partner);
        allLegs.insert(allLegs.end(),back.trip.begin(),back.trip.end());
    }
    body_->addWidget(steps(3),0,Qt::AlignLeft);
    header("Review booking",o.partner?"Both directions are held together. After issue you can change each direction separately.":
                                        "Check journey, traveller names and seats before issuing tickets.");
    auto* columns=row(nullptr,0,14);
    auto* trip=panel();auto* left=column(trip,18,10);
    left->addWidget(label(o.partner?"Outward":"Journey","heading"));
    left->addWidget(itinerary(o.trip,true));
    left->addWidget(tag(ref(o.id),"slate"));
    if(o.partner){
        left->addWidget(label("Return","heading"));
        left->addWidget(itinerary(desk_.view(o.partner).trip,true));
        left->addWidget(tag(ref(o.partner),"slate"));
    }
    left->addStretch();
    columns->addWidget(trip,9,Qt::AlignTop);
    auto* sheet=panel();auto* v=column(sheet,18,12);
    auto* h=row();h->addWidget(label("Fare breakdown","heading"));h->addStretch();
    h->addWidget(tag("Held until "+timeText(o.holdUntil),"amber"));v->addLayout(h);
    for(int i=0;i<o.party;++i) {
        const auto& rider=o.riders.at(i);
        auto* line=row();auto* person=column(nullptr,0,3);
        auto* name=label(qs(rider.name),"strong");name->setWordWrap(true);person->addWidget(name);
        QStringList seats;
        for(const auto& l:allLegs)seats<<qs(data().shift(l.shift).number)+" · "+QString::number(l.seats.at(i));
        auto* seatInfo=label(fareTitle(rider.type)+"     "+seats.join("   /   "),"muted");
        seatInfo->setWordWrap(true);person->addWidget(seatInfo);
        line->addLayout(person,1);line->addWidget(label(money(data().groupFare(allLegs,{rider})),"strong"));
        v->addLayout(line);
    }
    const auto amount=money(data().groupFare(allLegs,o.riders));
    auto* line=row();line->addWidget(label("Total","heading"));line->addStretch();line->addWidget(label(amount,"price"));v->addLayout(line);
    auto* type=combo({"Simulated cash","Simulated card"});type->setObjectName("tender");
    if(user().staff())v->addWidget(field("Record as",type));
    else {type->setParent(sheet);type->hide();}
    auto* note=label("No money will be collected. This desk records a simulated transaction only.","muted");
    note->setWordWrap(true);v->addWidget(note);
    auto* submit=button(o.party==1 && !o.partner?"Issue ticket   ·   "+amount:"Issue tickets   ·   "+amount,"primary","issue");
    submit->setMinimumHeight(44);v->addWidget(submit);
    auto* release=button("Release seats","secondary","release");
    auto* edit=button("Edit details","secondary","editDetails");
    auto* actions=row();
    actions->addWidget(edit);actions->addWidget(release);v->addLayout(actions);
    connect(edit,&QPushButton::clicked,this,[=]{
        try {
            // Release first. A standby promotion can consume seats from this hold.
            desk_.release(o.id,now_());
            trip_=allLegs;outwardLegs_=o.partner?int(o.trip.size()):0;
            returnSearch_=o.partner!=0;
            if(o.partner)returnDay_=dateOf(data().depart(trip_[outwardLegs_]));
            editing_=o.riders;standby_=false;returnPage_=Page::Search;
            query_.party=o.party;
            query_.from=data().stops(trip_.front().shift).at(trip_.front().from).station;
            query_.to=data().stops(o.trip.back().shift).at(o.trip.back().to).station;
            query_.earliest=at(dateOf(data().depart(trip_.front())));
            query_.until=query_.earliest+day;
            bool changed=false;
            for(auto& leg:trip_) {
                const auto free=available(data(),leg);
                if(std::any_of(leg.seats.begin(),leg.seats.end(),[&](int seat){
                    return std::find(free.begin(),free.end(),seat)==free.end();
                })) {leg.seats.clear();changed=true;}
            }
            showPage(Page::Seats,changed?"Seats changed after release. Check availability or choose another journey.":
                                        "Hold released. Review your changes to reserve seats again.");
        } catch(const Error& e){notifyError(e);}
    });
    columns->addWidget(sheet,11,Qt::AlignTop);body_->addLayout(columns);
    connect(submit,&QPushButton::clicked,this,[=]{
        try{
            desk_.settle(o.id,type->currentIndex()?Method::Card:Method::Cash,now_());
            showResult(o.id,ref(o.id)+(o.partner?" + "+ref(o.partner):"")+" issued    ·    "+amount+" recorded in the simulation.");
        }catch(const Error& e){notifyError(e);}
    });
    connect(release,&QPushButton::clicked,this,[=]{
        try{desk_.release(o.id,now_());showPage(Page::Search,"Hold released. No transaction recorded.");}
        catch(const Error& e){notifyError(e);}
    });
}
void Window::ticketBook(int id) {
    const auto o=desk_.view(id);
    require(o.status==Status::Confirmed,"Only current bookings have valid tickets.");
    QDialog d(this);d.setWindowTitle("Boarding passes");d.setMinimumWidth(430);
    auto* v=column(&d,20,9);
    auto* top=row();top->addWidget(label("Boarding pass","heading"));top->addStretch();top->addWidget(tag(ref(id)));v->addLayout(top);
    QStringList entries;
    const auto slotsByRow=currentPasses(data(),o,now_());
    if(slotsByRow.empty()){notifyError(Error("No current boarding passes. Check the order status."));return;}
    for(const int slot:slotsByRow) {
        const auto& l=o.trip[slot/o.party];
        const int i=slot%o.party;
        entries<<qs(data().shift(l.shift).number)+"    /    "+qs(o.riders.at(i).name)+"    /    Seat "+QString::number(l.seats.at(i));
    }
    if(atRisk(data(),o))v->addWidget(label("First coach only. Replace the connection.","callout"));
    auto* select=combo(entries);select->setObjectName("passList");select->setAccessibleName("Traveller and coach");v->addWidget(select);
    auto* title=label("","strong");title->setWordWrap(true);title->setMaximumWidth(395);
    auto* times=label("","caption");v->addWidget(title);v->addWidget(times);
    auto* qr=label("");qr->setAlignment(Qt::AlignCenter);v->addWidget(qr);
    auto* code=label("","strong");code->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* checked=label("","caption");v->addWidget(code,0,Qt::AlignCenter);v->addWidget(checked,0,Qt::AlignCenter);
    auto refresh=[=]{
        const int i=slotsByRow.at(select->currentIndex());const auto& l=o.trip.at(i/o.party);
        const auto& p=o.passes.at(i);
        title->setText(endpoints(data(),{l}));
        times->setText(dateText(data().depart(l))+"    "+timeText(data().depart(l))+" → "+timeText(data().arrive(l)));
        const auto usable=currentPasses(data(),o,now_());
        if(std::find(usable.begin(),usable.end(),i)==usable.end()) {
            qr->clear();code->clear();checked->setText("No longer valid for boarding");return;
        }
        qr->setPixmap(QPixmap::fromImage(ticketSymbol(p.code,7)));
        code->setText(qs(p.code));
        checked->setText(p.checked?"Checked in at "+timeText(p.checked):data().depart(l)<=now_()?"Departed":"Local simulation · not valid for travel");
    };
    refresh();connect(select,&QComboBox::currentIndexChanged,&d,refresh);
    for(const auto& leg:o.trip)onDeparture(&d,data().depart(leg),refresh);
    auto* close=button("Close","secondary","closePass");v->addWidget(close);
    connect(close,&QPushButton::clicked,&d,&QDialog::accept);d.exec();
}
void Window::receipt(int id) {
    const auto& o=desk_.view(id);
    QDialog d(this);d.setWindowTitle(ref(id)+" · History");d.resize(660,390);
    auto* v=column(&d,18,12);v->addWidget(label(ref(id)+"    ·    Booking history","heading"));
    auto* t=table({"Entry","When","Event","Method","Change"},0,2);t->setMinimumHeight(235);
    const auto& events=data().log;
    for(size_t i=0;i<events.size();++i) {
        const auto& e=events[i];
        if(e.order!=o.id && !(e.kind==Activity::Exchange && data().order(e.order).replacement==id))continue;
        int row=t->rowCount();t->insertRow(row);
        cells(t,row,{QString("#%1").arg(i+1),dateOf(e.when).toString("dd MMM ")+timeText(e.when),actionTitle(e.kind),methodTitle(e.method),signedAmount(e.amount)});
    }
    if(t->rowCount())v->addWidget(t);else{delete t;v->addWidget(label("No recorded events. Imported bookings have no earlier ledger.","muted"));}
    v->addWidget(label("All entries are simulated. No payments have been taken.","muted"));
    auto* close=button("Done","secondary","closeReceipt");connect(close,&QPushButton::clicked,&d,&QDialog::accept);v->addWidget(close);
    d.exec();
}
void Window::history() {
    header("Activity","Station history and simulated entries by transaction date.");
    auto* tools=row();auto* date=dateEdit(historyDay_);
    date->setCalendarPopup(true);date->setDisplayFormat("ddd dd MMM yyyy");date->setObjectName("ledgerDay");
    auto* all=new QCheckBox("All dates");all->setChecked(historyAll_);date->setDisabled(historyAll_);
    auto* filter=new QLineEdit;filter->setPlaceholderText("Reference, agent or event");filter->setObjectName("logFilter");
    tools->addWidget(date);tools->addWidget(all);tools->addStretch();tools->addWidget(filter,1);body_->addLayout(tools);
    auto* totals=label("","strong");totals->setWordWrap(true);
    auto* actions=row();actions->addWidget(totals,1);
    auto* reconcileButton=button("Shift summary","secondary","closeout");
    auto* download=button("Export CSV","secondary","ledgerExport");
    actions->addWidget(reconcileButton);actions->addWidget(download);body_->addLayout(actions);
    auto* t=table({"ID","Time","Agent","Booking","Event","Method","Change"},0,4);
    t->setObjectName("ledger");t->setMinimumHeight(445);body_->addWidget(t);
    // Export exactly the events visible to this role and current filter.
    auto visible=std::make_shared<std::vector<Log>>();
    auto update=[=]{
        visible->clear();
        historyDay_=date->date();historyAll_=all->isChecked();date->setDisabled(historyAll_);
        t->setRowCount(0);
        std::int64_t issued=0,refunded=0;
        const auto& events=data().log;
        for(int i=int(events.size())-1;i>=0;--i) {
            const auto& e=events.at(i);
            if(!historyAll_ && dateOf(e.when)!=historyDay_)continue;
            if(!user().manager() && e.actor!=user().user)continue;
            const auto event=actionTitle(e.kind)+(e.note.empty()?"":" · "+qs(e.note));
            const auto booking=e.order?ref(e.order):e.service?qs(data().shift(e.service).number):"—";
            if(!(booking+" "+event+" "+qs(e.actor)).contains(filter->text().trimmed(),Qt::CaseInsensitive))continue;
            visible->push_back(e);
            if(e.amount>0)issued+=e.amount;else refunded-=e.amount;
            const int row=t->rowCount();t->insertRow(row);
            cells(t,row,{QString("#%1").arg(i+1),dateOf(e.when).toString("dd MMM ")+timeText(e.when),qs(e.actor),booking,
                         event,methodTitle(e.method),signedAmount(e.amount)});
        }
        download->setEnabled(!visible->empty());
        reconcileButton->setEnabled(!visible->empty());
        const auto net=issued-refunded;
        totals->setText("Recorded  "+money(issued)+"         Refunded  "+money(refunded)+"         Net  "+
                        (net<0?"−"+money(-net):money(net))+"        ·    "+QString::number(t->rowCount())+" events");
    };
    connect(date,&QDateEdit::dateChanged,t,update);connect(all,&QCheckBox::toggled,t,update);
    connect(filter,&QLineEdit::textChanged,t,update);update();
    connect(reconcileButton,&QPushButton::clicked,this,[=]{
        QDialog d(this);d.setWindowTitle("Shift summary");d.resize(690,438);
        auto* v=column(&d,18,12);
        v->addWidget(label("Shift summary","heading"));
        auto* context=label("Current filters only    ·    "+totals->text(),"caption");
        context->setWordWrap(true);v->addWidget(context);
        auto rows=reconcile(*visible);
        auto* sheet=table({"Operator","Channel","Collected","Returned","Net"},int(rows.size()),0);
        sheet->setObjectName("summaryGrid");sheet->setMinimumHeight(230);
        int n=0;
        for(const auto& entry:rows) {
            const auto net=entry.in-entry.out;
            cells(sheet,n++,{qs(entry.actor),methodTitle(entry.method),money(entry.in),money(entry.out),
                             net<0?"−"+money(-net):money(net)});
        }
        if(rows.empty())v->addWidget(label("No monetary entries in this selection.","muted"));
        v->addWidget(sheet);
        auto* close=button("Done","secondary","closeSummary");v->addWidget(close,0,Qt::AlignRight);
        connect(close,&QPushButton::clicked,&d,&QDialog::accept);d.exec();
    });
    connect(download,&QPushButton::clicked,this,[=]{
        const auto path=QFileDialog::getSaveFileName(this,"Export visible activity",
                        "activity-"+historyDay_.toString(Qt::ISODate)+".csv","CSV (*.csv)");
        if(path.isEmpty())return;
        try {
            require(path.endsWith(".csv",Qt::CaseInsensitive),"Choose a CSV file.");
            if(store_)require(QFileInfo(path).absoluteDir().canonicalPath()!=QDir(store_->path()).canonicalPath(),
                               "Save the CSV outside the live station data folder.");
            exportLedger(*visible,path);
            totals->setToolTip(path);
            download->setText("Exported");
        }catch(const Error& e){notifyError(e);}
    });
}
} // namespace ui
