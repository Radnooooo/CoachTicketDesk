#include "ui.hpp"
#include <QTabWidget>
#include <QCheckBox>
#include <algorithm>

namespace ui {
void Window::checkout() {
    auto* back = button("‹   Back to journeys","secondary","back");
    connect(back,&QPushButton::clicked,this,[=]{ showPage(Page::Search); });
    auto* top = row();
    top->addWidget(back);
    top->addStretch();
    top->addWidget(label(dateText(data().depart(trip_.front())),"caption"));
    body_->addLayout(top);
    header(standby_ ? "Join the waiting list" : "Choose your seats",endpoints(data(),trip_));
    auto* h = row(nullptr,0,18);
    body_->addLayout(h);
    auto* left = panel();
    auto* v = column(left,20,12);
    h->addWidget(left,1,Qt::AlignTop);
    auto* right = panel();
    auto* summary = column(right,20,13);
    h->addWidget(right,1,Qt::AlignTop);
    summary->addWidget(label("Journey details","heading"));
    summary->addWidget(itinerary(trip_,false));
    auto* name = new QLineEdit(passenger_);
    name->setPlaceholderText("Full name");
    name->setMaxLength(96);
    name->setObjectName("passenger");
    summary->addWidget(field("Lead passenger",name));
    if (standby_) {
        v->addWidget(label("How the list works","heading"));
        auto* note = label("If enough seats open up before boarding, the entire group will be booked automatically. Check Waiting list or My bookings for updates. You can leave the queue before departure.");
        note->setWordWrap(true);
        v->addWidget(note);
    } else {
        auto* preference = combo({"Sit together","Window seats","Aisle seats","No preference"});
        preference->setObjectName("preference");
        preference->setCurrentIndex(int(preference_));
        auto* mode = combo({"Reduce fragmentation","Best fit","First fit"});
        mode->setCurrentIndex(2-int(strategy_));
        mode->setMinimumWidth(168);
        mode->setAccessibleName("Seat allocation method");
        mode->setObjectName("strategy");
        auto* autoPick = button("Auto-select","secondary","autoPick");
        auto* bar = row();
        bar->addWidget(field("Preference",preference),4);
        bar->addWidget(field("Allocation",mode),5);
        v->addLayout(bar);
        auto* explanation = label("","muted"); explanation->setWordWrap(true);
        auto* advise = row();
        advise->addWidget(explanation,1);
        advise->addWidget(autoPick);
        v->addLayout(advise);
        auto* tabs = new QTabWidget;
        tabs->setObjectName("coaches");
        tabs->setDocumentMode(true);
        v->addWidget(tabs);
        auto* legend = row();
        legend->addStretch();
        legend->addWidget(tag("Free","mint"));
        legend->addWidget(tag("Selected","selected"));
        legend->addWidget(tag("Taken","slate"));
        legend->addStretch();
        v->addLayout(legend);
        std::vector<QLabel*> seatLabels;
        for (int i=0; i<int(trip_.size()); ++i) {
            auto& leg = trip_[i];
            const auto& service = data().shift(leg.shift);
            const auto free = available(data(),leg);
            auto* cabin = new QWidget;
            auto* seatArea = new QScrollArea;
            seatArea->setWidgetResizable(true);
            seatArea->setMinimumHeight(325);
            seatArea->setWidget(cabin);
            auto* seats = column(cabin,12,10);
            seats->addWidget(label("FRONT","caption"),0,Qt::AlignCenter);
            auto* grid = new QGridLayout;
            grid->setHorizontalSpacing(9);
            grid->setVerticalSpacing(7);
            grid->setColumnMinimumWidth(2,30);
            for (int j=0; j*4<service.capacity; ++j)
                grid->addWidget(label(QString::number(j+1),"muted"),j,2,Qt::AlignCenter);
            seats->addLayout(grid);
            seats->setAlignment(grid,Qt::AlignHCenter);
            seats->addStretch();
            tabs->addTab(seatArea,qs(service.number) + "   " + endpoints(data(),{leg}));
            auto* selected = label("","caption");
            selected->setObjectName("seatSummary"+QString::number(i));
            selected->setWordWrap(true);
            summary->addWidget(selected);
            seatLabels.push_back(selected);
            auto update = [=]{
                selected->setText(qs(service.number)+"   ·   "+QString::number(trip_[i].seats.size())+
                                  "/"+QString::number(query_.party)+" selected     "+seatsText(trip_[i]));
            };
            for (int n = 1; n<=service.capacity; ++n) {
                auto* seat = button(QString::number(n),"seat",QString("seat_%1_%2").arg(i).arg(n));
                seat->setCheckable(true);
                seat->setFixedSize(45,37);
                seat->setEnabled(std::find(free.begin(),free.end(),n)!=free.end());
                seat->setAccessibleName("Seat "+QString::number(n)+" on "+qs(service.number));
                seat->setToolTip(seat->isEnabled()?"Available for your whole segment":"Occupied on part of this journey");
                const int c = (n-1)%4;
                grid->addWidget(seat,(n-1)/4,c + (c>=2 ? 1 : 0));
                connect(seat,&QPushButton::clicked,this,[=](bool checked){
                    auto& chosen = trip_[i].seats;
                    if (checked) {
                        if (int(chosen.size()) >= query_.party) {
                            const int old = chosen.front();
                            chosen.erase(chosen.begin());
                            cabin->findChild<QPushButton*>(QString("seat_%1_%2").arg(i).arg(old))->setChecked(false);
                        }
                        chosen.push_back(n);
                    } else chosen.erase(std::remove(chosen.begin(),chosen.end(),n),chosen.end());
                    update();
                });
            }
        }
        auto recommend = [=]{
            preference_ = Preference(preference->currentIndex());
            strategy_ = Strategy(2-mode->currentIndex());
            explanation->setText(QStringList{
                "Keeps longer stretches free for future passengers.",
                "Uses the shortest free stretch that fits your trip.",
                "Selects the lowest available seat numbers."}.at(mode->currentIndex()));
            for (int i = 0; i<int(trip_.size()); ++i) {
                auto& l = trip_[i];
                auto free = recommendSeats(data(),l,query_.party,strategy_,preference_);
                l.seats = free;
                for (int n=1; n<=data().shift(l.shift).capacity; ++n) {
                    auto* seat = tabs->findChild<QPushButton*>(QString("seat_%1_%2").arg(i).arg(n));
                    seat->setChecked(std::find(free.begin(),free.end(),n)!=free.end());
                }
                seatLabels[i]->setText(qs(data().shift(l.shift).number)+"   ·   "+QString::number(free.size())+
                                       "/"+QString::number(query_.party)+" selected     "+seatsText(l));
            }
        };
        connect(autoPick,&QPushButton::clicked,this,recommend);
        connect(mode,&QComboBox::activated,this,recommend);
        connect(preference,&QComboBox::activated,this,recommend);
        recommend();
    }
    auto* total = row();
    const QString price = money(data().fare(trip_)*query_.party);
    total->addWidget(label(QString("%1 traveller%2").arg(query_.party).arg(query_.party==1?"":"s"),"strong"));
    total->addStretch(); total->addWidget(label(price,"price"));
    summary->addLayout(total);
    auto* done = button(standby_?"Join waiting list":"Confirm booking","primary","confirmBooking");
    done->setMinimumHeight(44);
    summary->addWidget(done);
    auto* error = label({},"error"); error->setWordWrap(true); error->hide();
    summary->addWidget(error);
    onDeparture(done,data().depart(trip_.front()),[=]{
        done->setEnabled(false);
        error->setText("This shift has departed");
        error->show();
    });
    connect(done,&QPushButton::clicked,this,[=]{
        try {
            const auto lead = name->text().trimmed();
            if (!standby_)
                for (const auto& l : trip_) require(int(l.seats.size())==query_.party,"Choose a seat for every passenger on each coach.");
            const int id = standby_ ? desk_.join(trip_.front(),query_.party,str(lead),now_()) :
                                      desk_.buy(trip_,query_.party,str(lead),now_(),strategy_);
            passenger_ = lead;
            showPage(standby_?Page::Queue:Page::Bookings,ref(id) + (standby_?" added to the waiting list.":" confirmed. Your seats are reserved."));
        } catch(const std::exception& e) {
            error->setText(QString::fromUtf8(e.what())); error->show();
        }
    });
}

void Window::orders(bool queue, bool admin) {
    header(queue ? (admin?"Manage queue":"Waiting list") : (admin?"All bookings":"My bookings"),
           admin?"Search this desk by name or booking reference.":"Enter the lead passenger’s name to see records on this device.");
    auto* controls = row();
    auto* filter = new QLineEdit(admin?orderFilter_:passenger_);
    filter->setObjectName("orderFilter");
    filter->setAccessibleName("Passenger or reference");
    filter->setPlaceholderText(admin?"Name or booking reference":"Full passenger name, e.g. Alex");
    auto* apply = button("Find","primary","findOrders");
    auto searchOrders = [=]{
        (admin?orderFilter_:passenger_) = filter->text().trimmed();
        showPage(page_);
    };
    connect(apply,&QPushButton::clicked,this,searchOrders);
    connect(filter,&QLineEdit::returnPressed,this,searchOrders);
    controls->addWidget(filter,1); controls->addWidget(apply); controls->addStretch();
    if (admin && !queue) {
        auto* affected = new QCheckBox("Needs rebooking");
        affected->setChecked(unresolvedOnly_);
        affected->setObjectName("affectedOnly");
        controls->addWidget(affected);
        connect(affected,&QCheckBox::clicked,this,[=](bool checked){
            unresolvedOnly_=checked;
            searchOrders();
        });
    }
    body_->addLayout(controls);
    if (!admin && passenger_.isEmpty()) {
        body_->addWidget(label(queue?"Try Sam to view a sample request.":"Try Alex to view a sample booking.","muted"));
        return;
    }
    int count = 0;
    const auto& list = data().orders;
    for (int index=0; index<int(list.size()); ++index) {
        const auto& o = list[queue ? index : int(list.size())-1-index];
        const auto id = o.id;
        const auto& leg = o.trip.front();
        if (queue != (o.status == Status::Waiting || o.status == Status::Withdrawn || o.status == Status::Closed)) continue;
        if (admin && !queue && unresolvedOnly_ && o.status!=Status::Disrupted) continue;
        if (admin && !(qs(o.name)+" "+ref(id)).contains(orderFilter_,Qt::CaseInsensitive)) continue;
        if (!admin && qs(o.name).compare(passenger_,Qt::CaseInsensitive)!=0) continue;
        ++count;
        const bool future = data().depart(leg)>now_();
        const bool active = o.status == Status::Confirmed || o.status == Status::Waiting;
        auto* card = panel();
        auto* v = column(card,18,12);
        auto* head = row();
        head->addWidget(label(ref(id),"strong"));
        auto* name = label(qs(o.name),"caption"); name->setWordWrap(true);
        head->addWidget(name,1);
        QString state = QStringList{"Confirmed","Waiting","Refunded","Withdrawn","Service cancelled","Rebooked","Queue closed"}.at(int(o.status));
        if (active && !future) state = queue?"Expired":"Departed";
        if (o.promoted) head->addWidget(tag("From waiting list","mint"));
        auto* status = tag(state,o.status==Status::Disrupted?"amber":active && future ? (queue?"amber":"mint") : "slate");
        head->addWidget(status);
        if (active && future) onDeparture(card,data().depart(leg),[=]{
            status->setText(queue?"Expired":"Departed");
            for (auto* b : card->findChildren<QPushButton*>()) b->setDisabled(true);
            for (auto* l : card->findChildren<QLabel*>()) if (l->property("positionLabel").toBool()) l->hide();
        });
        head->addWidget(label(money(data().fare(o.trip)*o.party),"price"));
        v->addLayout(head);
        if (o.status==Status::Disrupted) {
            auto* note = label("This trip was cancelled. Choose a new journey for the entire group or request a full refund.","error");
            note->setWordWrap(true);
            v->addWidget(note);
        }
        if (o.status==Status::Rebooked) v->addWidget(label("Replaced by "+ref(o.replacement),"caption"));
        if (o.status==Status::Closed) v->addWidget(label("The service was cancelled. No seats were issued.","caption"));
        v->addWidget(itinerary(o.trip,o.status==Status::Confirmed));
        auto* actions = row();
        actions->addWidget(label(QString("%1 traveller%2").arg(o.party).arg(o.party==1?"":"s"),"muted"));
        actions->addStretch();
        if (queue && active && future) {
            const auto ahead = queuePosition(data(),o,now_())-1;
            auto* rank = tag(ahead==0?"First in line":QString("%1 earlier overlapping requests").arg(ahead),"amber");
            rank->setProperty("positionLabel",true);
            actions->addWidget(rank);
        }
        if (o.status==Status::Confirmed && future) {
            auto* pdf = button("Save ticket PDF","secondary","saveTicket");
            connect(pdf,&QPushButton::clicked,this,[=]{saveTicket(id);});
            actions->addWidget(pdf);
        }
        if (o.status==Status::Disrupted) {
            auto* switchTrip = button("Find alternatives","primary","replan");
            connect(switchTrip,&QPushButton::clicked,this,[=]{ replan(id); });
            actions->addWidget(switchTrip);
        }
        if ((active && future) || o.status==Status::Disrupted) {
            auto* cancel = button(queue?"Leave queue":"Refund booking","danger",queue?"withdraw":"refund");
            connect(cancel,&QPushButton::clicked,this,[=]{
                confirm(queue?"Leave the waiting list?":"Refund the entire booking?",
                        ref(id)+"   "+endpoints(data(),o.trip)+"\n"+(queue?"This releases your place.":"Refund "+money(data().fare(o.trip)*o.party)+" for all passengers and legs."),
                        queue?"Leave queue":"Refund",[=]{
                    QString message;
                    if (queue) { desk_.withdraw(id,now_()); message = ref(id)+" removed from the waiting list."; }
                    else {
                        auto promoted = desk_.refund(id,now_());
                        message = ref(id)+" refunded.";
                        for (int next : promoted) message += " "+ref(next)+" booked from the waiting list.";
                    }
                    showPage(page_,message);
                });
            });
            actions->addWidget(cancel);
        }
        v->addLayout(actions);
        body_->addWidget(card);
    }
    if (!count) body_->addWidget(label("No matching records.","muted"));
}
} // namespace ui
