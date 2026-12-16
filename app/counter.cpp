// Staff landing page with service pressure and shortcuts to the affected records.
#include "ui.hpp"
#include <QHeaderView>
#include <algorithm>

namespace ui {
void Window::today() {
    const auto now=now_();
    const auto dayStart=at(dateOf(now));
    auto* head=row();
    auto* text=column(nullptr,0,4);
    text->addWidget(label(dateText(now).toUpper()+"     /     "+timeText(now),"eyebrow"));
    text->addWidget(label("Ticket desk","title"));
    head->addLayout(text,1);
    auto* sale=button("New sale","primary","newSale");sale->setIcon(icon("ticket","#ffffff"));
    sale->setMinimumHeight(43);sale->setToolTip("Start a clean sale · "+QKeySequence(QKeySequence::New).toString(QKeySequence::NativeText));
    connect(sale,&QPushButton::clicked,this,[this]{newSale();});
    head->addWidget(sale);body_->addLayout(head);

    std::vector<const Shift*> departures;
    int todayCount=0, reserved=0, needs=0, waiting=0;
    for(const auto& shift:data().shifts) if(!shift.cancelled && shift.expected()>now) {
        departures.push_back(&shift);
        if(shift.expected()<dayStart+day)++todayCount;
    }
    for(const auto& o:data().orders) {
        if(o.status==Status::Disrupted)++needs;
        if(o.status==Status::Waiting && data().depart(o.trip.front())>now)waiting+=o.party;
        if(o.status==Status::Confirmed)
            for(const auto& leg:o.trip)if(data().depart(leg)/day==now/day)reserved+=o.activeCount();
    }
    std::stable_sort(departures.begin(),departures.end(),[](auto a,auto b){return a->expected()<b->expected();});
    auto* strip=panel();auto* metrics=row(strip,17,15);
    auto metric=[&](QString title,int value,QString hint){
        auto* group=column(nullptr,0,3);
        group->addWidget(label(title,"caption"));group->addWidget(label(QString::number(value),"metric"));
        auto* note=label(hint,"muted");note->setWordWrap(true);group->addWidget(note);
        metrics->addLayout(group,1);
    };
    metric("Departures left",todayCount,"Today");
    metric("Seats booked",reserved,"Today · per boarding");
    metric("On standby",waiting,"Upcoming travellers");
    metric("Needs rebooking",needs,"Open cases");
    body_->addWidget(strip);
    auto* lookup=row(nullptr,0,8);
    auto* query=new QLineEdit;query->setPlaceholderText("Find a booking by reference or lead name");
    query->setObjectName("deskLookup");query->setAccessibleName("Look up a booking");
    auto* find=button("Find booking","secondary","lookup");
    auto submit=[=] {
        orderFilter_=query->text().trimmed();unresolvedOnly_=false;selectedOrder_=0;orderStatus_=0;
        orderDay_=QDate();routeFilter_.clear();showPage(Page::Orders);
    };
    connect(find,&QPushButton::clicked,this,submit);
    connect(query,&QLineEdit::returnPressed,this,submit);
    lookup->addWidget(query,1);lookup->addWidget(find);
    if(needs) {
        auto* changes=button(QString("Review %1 disrupted").arg(needs),"danger","reviewDisrupted");
        connect(changes,&QPushButton::clicked,this,[this]{
            orderFilter_.clear();selectedOrder_=0;unresolvedOnly_=true;orderDay_=QDate();routeFilter_.clear();orderStatus_=0;
            showPage(Page::Orders);
        });
        lookup->addWidget(changes);
    }
    body_->addLayout(lookup);
    auto* title=row();
    title->addWidget(label("Next departures","heading"));title->addStretch();
    title->addWidget(label("Whole route availability","muted"));body_->addLayout(title);
    if(departures.empty()) {
        body_->addWidget(label(user().manager()?"No upcoming departures. Add a service in Services.":"No upcoming departures. Ask the station manager to add a service.","muted"));
        return;
    }
    auto* t=table({"Departure","Service","From  →  To","Duration","Seats",""},0,2);
    t->setObjectName("departures");t->setMinimumHeight(335);
    t->horizontalHeader()->setSectionResizeMode(5,QHeaderView::Fixed);
    t->setColumnWidth(5,123);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->verticalHeader()->setDefaultSectionSize(49);
    t->setMinimumHeight(std::max(335,height()-335));
    body_->addWidget(t);
    for(const auto* service:departures) {
        const auto& s=*service;
        const auto& line=data().stops(s.id);
        const Leg leg{s.id,0,int(line.size())-1,{}};
        const int free=int(available(data(),leg).size());
        const int i=t->rowCount();t->insertRow(i);
        const auto when=dateOf(s.expected())==dateOf(now)?timeText(s.expected()):
                dateOf(s.expected()).toString("dd MMM  ")+timeText(s.expected());
        cells(t,i,{when,qs(s.number),qs(line.front().station)+"  →  "+qs(line.back().station),
                   duration(line.back().arrival),free?QString::number(free)+" left":"Full"});
        if(free<=4)t->item(i,4)->setForeground(QColor("#9b550d"));
        if(s.expected()-now<31)t->item(i,0)->setForeground(QColor("#af4729"));
        auto* action=button(free?"Sell ticket":"Join list","compact","quickSale"+QString::number(s.id));
        auto* container=new QWidget;row(container,5)->addWidget(action);t->setCellWidget(i,5,container);
        connect(action,&QPushButton::clicked,this,[this,leg,free]{
            if(data().depart(leg)<=now_()){showPage(Page::Today);return;}
            const auto& stops=data().stops(leg.shift);
            const auto date=at(dateOf(data().depart(leg)));
            query_={stops.front().station,stops.back().station,date,date+day,1};
            passenger_.clear();outwardLegs_=0;trip_={leg};standby_=!free;returnPage_=Page::Today;
            showPage(Page::Seats);
        });
        if(i==29)break;
    }
    connect(&clock_,&QTimer::timeout,t,[=]{
        if(now_()!=now && page_==Page::Today && query->text().isEmpty() && !query->hasFocus())showPage(Page::Today);
    });
}
} // namespace ui
