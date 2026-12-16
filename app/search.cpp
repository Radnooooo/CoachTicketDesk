// Translate the travel form into a half-open departure window and display live choices.
#include "ui.hpp"
#include <QTextDocument>
#include <algorithm>
#include <QCheckBox>
#include <QResizeEvent>
#include <QHeaderView>

namespace ui {
namespace {
class SearchForm final : public QFrame {
public:
    QBoxLayout* fields;
    SearchForm() {
        setObjectName("panel");
        fields = new QBoxLayout(QBoxLayout::TopToBottom,this);
        fields->setContentsMargins(16,16,16,16);
        fields->setSpacing(12);
    }
    QSize minimumSizeHint() const override {
        auto hint = QFrame::minimumSizeHint();
        hint.setWidth(500);
        return hint;
    }
    void resizeEvent(QResizeEvent* event) override {
        QFrame::resizeEvent(event);
        fields->setDirection(width()<875 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }
};
}
void Window::searchPage() {
    header(user().staff()?"Sell tickets":"Find a journey",user().staff()?
           "Choose a departure, assign seats and issue a ticket.":"Compare direct routes and connections across Scotland.");
    if(!user().staff()) {
        const Order* next=nullptr;
        int promoted=0,changes=0;
        for(const auto& o:data().orders)if(desk_.visible(o)) {
            if(o.status==Status::Disrupted || (o.status==Status::Confirmed && (atRisk(data(),o) || !fitsPartner(data(),o,o.trip))))++changes;
            if(o.status!=Status::Confirmed || data().depart(o.trip[0])<=now_())continue;
            if(o.promoted)++promoted;
            if(!next || data().depart(o.trip[0])<data().depart(next->trip[0]))next=&o;
        }
        if(next || changes) {
            const auto text=changes?QString("Review affected bookings   ·   %1").arg(changes):
                (promoted?"Standby seats confirmed   /   ":"Next trip   /   ")+endpoints(data(),next->trip)+
                "     "+dateText(data().depart(next->trip[0]))+"  "+timeText(data().depart(next->trip[0]));
            auto* jump=button(text,changes?"danger":"dateOn","upcoming");
            const auto upcoming=next?next->id:0;
            connect(jump,&QPushButton::clicked,this,[=]{
                if(!changes && upcoming){showResult(upcoming,{});return;}
                selectedOrder_=0;orderFilter_.clear();routeFilter_.clear();orderDay_=QDate();
                orderStatus_=0;unresolvedOnly_=true;showPage(Page::Bookings);
            });body_->addWidget(jump,0,Qt::AlignLeft);
        }
    }
    auto* controls=row();
    auto* way=combo({"One way","Return"});
    way->setObjectName("journeyType");way->setAccessibleName("Journey type");
    way->setMinimumWidth(112);way->setCurrentIndex(returnSearch_?1:0);
    auto* back=dateEdit(returnDay_.isValid()?returnDay_:dateOf(query_.earliest).addDays(1));
    back->setObjectName("returnDate");back->setDisplayFormat("dd MMM yyyy");
    back->setAccessibleName("Return date");back->setMinimumDate(dateOf(query_.earliest));
    auto* backLabel=label("Return on","caption");
    controls->addWidget(way);controls->addWidget(backLabel);controls->addWidget(back);controls->addStretch();
    controls->addWidget(steps(1));
    body_->addLayout(controls);
    auto showReturn=[=]{backLabel->setVisible(way->currentIndex()!=0);back->setVisible(way->currentIndex()!=0);};
    showReturn();
    connect(way,&QComboBox::currentIndexChanged,way,showReturn);
    auto* form = new SearchForm;
    auto* fields = row(nullptr,0,9);
    auto* from = combo(stations(data()),qs(query_.from));
    auto* to = combo(stations(data()),qs(query_.to));
    from->setObjectName("origin"); to->setObjectName("destination");
    from->setMinimumWidth(96); to->setMinimumWidth(96);
    auto* swap = button("","secondary","swap");
    swap->setIcon(icon("swap")); swap->setIconSize({19,19});
    swap->setFixedSize(36,40);
    swap->setAccessibleName("Swap stations");
    swap->setToolTip("Swap stations");
    connect(swap,&QPushButton::clicked,this,[=]{
        const auto prev = from->currentIndex();
        from->setCurrentIndex(to->currentIndex());
        to->setCurrentIndex(prev);
    });
    fields->addWidget(field("From",from),5);
    fields->addWidget(swap,0,Qt::AlignBottom);
    fields->addWidget(field("To",to),5);
    form->fields->addLayout(fields,5);
    fields = row(nullptr,0,10);
    auto* date = dateEdit(dateOf(query_.earliest));
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd MMM yyyy");
    date->setMinimumDate(dateOf(now_()));
    date->setObjectName("date");
    connect(date,&QDateEdit::dateChanged,back,[=](QDate d){back->setMinimumDate(d);});
    auto* time = new QTimeEdit(timeOf(query_.earliest));
    time->setDisplayFormat("HH:mm");
    time->setObjectName("time");
    auto* count = spin(1,maxParty,query_.party);
    count->setObjectName("party");
    fields->addWidget(field("Travel date",date),4);
    fields->addWidget(field("Earliest",time),3);
    fields->addWidget(field("Travellers",count),2);
    auto* find = button("Search","primary","search");
    find->setIcon(icon("search","#ffffff"));
    find->setMinimumHeight(40);
    fields->addWidget(find,0,Qt::AlignBottom);
    form->fields->addLayout(fields,6);
    body_->addWidget(form);
    auto* sort = combo({"Earliest arrival","Lowest price","Fewest changes"});
    sort->setCurrentIndex(int(query_.sort));
    sort->setMinimumWidth(157);
    sort->setObjectName("sort");
    sort->setAccessibleName("Sort journeys");
    auto* direct = new QCheckBox("Direct only");
    direct->setChecked(query_.directOnly);
    direct->setObjectName("directOnly");
    auto update = [=]{
        if (from->currentText()==to->currentText()) {
            notifyError(Error("Choose a different destination.")); return;
        }
        returnSearch_=way->currentIndex()!=0;returnDay_=back->date();
        query_ = {str(from->currentText()),str(to->currentText()),at(date->date(),time->time()),
                  at(date->date().addDays(1)),count->value(),Sort(sort->currentIndex()),direct->isChecked()};
        auto pair=std::make_pair(query_.from,query_.to);
        recent_.erase(std::remove(recent_.begin(),recent_.end(),pair),recent_.end());
        recent_.insert(recent_.begin(),pair); if(recent_.size()>3)recent_.resize(3);
        showPage(Page::Search);
    };
    connect(find,&QPushButton::clicked,this,update);
    connect(sort,&QComboBox::activated,this,update);
    if(!recent_.empty()) {
        auto* routes=row(nullptr,0,8);int shown=0;
        for(const auto& recent:recent_) {
            if((recent.first==query_.from && recent.second==query_.to) ||
               from->findText(qs(recent.first))<0 || to->findText(qs(recent.second))<0)continue;
            if(!shown++)routes->addWidget(label("Recent","muted"));
            auto* use=button(qs(recent.first)+" → "+qs(recent.second),"link");
            connect(use,&QPushButton::clicked,this,[=]{
                from->setCurrentText(qs(recent.first));to->setCurrentText(qs(recent.second));update();
            });
            routes->addWidget(use);
        }
        if(shown){routes->addStretch();body_->addLayout(routes);}else delete routes;
    }
    auto* dates = row(nullptr,0,8);
    const auto selectedDate = dateOf(query_.earliest);
    const auto firstDate = std::max(dateOf(now_()),selectedDate.addDays(-1));
    for (int d=0; d<3; ++d) {
        const auto pick = firstDate.addDays(d);
        const auto text = QLocale(QLocale::English).toString(pick,"ddd d MMM");
        auto daily=query_;
        daily.earliest=at(pick);daily.until=daily.earliest+day;
        int best=0;
        if(daily.from!=daily.to && !daily.from.empty()) {
            const auto departures=search(data(),daily,now_());
            for(const auto& trip:departures.journeys) {
                const auto fare=data().fare(trip)*daily.party;
                if(!best || fare<best)best=fare;
            }
        }
        auto* shortcut = button(text+(best?"   "+money(best):"   —"),pick==selectedDate?"dateOn":"dateOff","day"+QString::number(d));
        shortcut->setToolTip("Lowest available total on this date, all departure times");
        shortcut->setAccessibleName("Depart "+text);
        connect(shortcut,&QPushButton::clicked,this,[=]{ date->setDate(pick); update(); });
        dates->addWidget(shortcut);
    }
    dates->addStretch();
    dates->addWidget(direct);
    connect(direct,&QCheckBox::clicked,this,update);
    body_->addLayout(dates);
    Results results;
    try { results = search(data(),query_,now_()); }
    catch(const Error& e) { auto* l = label(e.what(),"error"); body_->addWidget(l); delete sort; return; }
    auto* options = row();
    options->addWidget(label(returnSearch_?"Choose outward journey":"Available journeys","heading"));
    options->addWidget(tag(QString::number(results.journeys.size()),"slate"));
    if (query_.party>1 || returnSearch_) {
        auto* guide=label(returnSearch_?"Outward adult fares":QString("For %1 adults").arg(query_.party),"muted");
        guide->setWordWrap(true);options->addWidget(guide);
    }
    options->addStretch();
    options->addWidget(label("Sort by","muted"));
    options->addWidget(sort);
    body_->addLayout(options);
    if (results.journeys.empty()) {
        auto* empty = panel();
        auto* h = row(empty,20);
        h->addWidget(label("No seats match this search. Try another day or time."));
        h->addStretch();
        auto* tomorrow = button("Next day","secondary","nextDay");
        connect(tomorrow,&QPushButton::clicked,this,[=]{
            date->setDate(date->date().addDays(1)); time->setTime(QTime(0,0)); update();
        });
        h->addWidget(tomorrow);
        body_->addWidget(empty);
    }
    int lowest=0;
    Minute quickest=0;
    for(const auto& trip:results.journeys) {
        const auto cost=data().fare(trip);
        const auto length=data().arrive(trip.back())-data().depart(trip.front());
        if(!lowest || cost<lowest)lowest=cost;
        if(!quickest || length<quickest)quickest=length;
    }
    bool markedCheap=false, markedFast=false;
    for (const auto& trip : results.journeys) {
        QString badge;
        if(!markedCheap && data().fare(trip)==lowest) { badge="Lowest fare";markedCheap=true; }
        else if(!markedFast && data().arrive(trip.back())-data().depart(trip.front())==quickest) {
            badge="Fastest";markedFast=true;
        }
        body_->addWidget(resultCard(trip,false,results.journeys.size()>1?badge:""));
    }
    if (!returnSearch_ && !results.standby.empty()) {
        body_->addSpacing(4);
        body_->addWidget(label("Waiting list available","heading"));
        for (const auto& trip : results.standby) body_->addWidget(resultCard(trip,true));
    }
    // A pending edit must never buy a stale result from the previous search.
    auto dirty = [=] {
        const bool same = returnSearch_==(way->currentIndex()!=0) && (!returnSearch_ || back->date()==returnDay_) &&
                          str(from->currentText())==query_.from && str(to->currentText())==query_.to &&
                          at(date->date(),time->time())==query_.earliest && count->value()==query_.party;
        for (auto* b : form->parentWidget()->findChildren<QPushButton*>())
            if (b->objectName()=="choose" || b->objectName()=="wait") b->setEnabled(same && !b->property("departed").toBool());
        find->setText(same?"Search":"Update");
    };
    connect(way,&QComboBox::currentIndexChanged,form,dirty);
    connect(back,&QDateEdit::dateChanged,form,dirty);
    connect(from,&QComboBox::currentIndexChanged,form,dirty);
    connect(to,&QComboBox::currentIndexChanged,form,dirty);
    connect(date,&QDateEdit::dateChanged,form,dirty);
    connect(time,&QTimeEdit::timeChanged,form,dirty);
    connect(count,&QSpinBox::valueChanged,form,dirty);
}
QWidget* Window::resultCard(Trip trip, bool standby,QString badge) {
    const auto& s = data();
    const auto& first = trip.front();
    const auto& last = trip.back();
    const auto a = s.depart(first), b = s.arrive(last);
    const bool change = trip.size() > 1;
    int free = maxSeats;
    QStringList codes, detail;
    for (const auto& l : trip) {
        free = std::min(free,int(available(s,l).size()));
        codes << qs(s.shift(l.shift).number)+(s.shift(l.shift).delay?QString(" +%1m").arg(s.shift(l.shift).delay):"");
        const auto& line = s.stops(l.shift);
        for (int i = l.from; i<=l.to; ++i)
            detail << timeText(s.shift(l.shift).expected()+(i==l.to ? line[i].arrival : line[i].departure)) + "  " + qs(line[i].station);
    }
    auto* card = panel();
    card->setToolTip(Qt::convertFromPlainText(detail.join("\n")));
    auto* stack=column(card,15,10);
    auto* h=row(nullptr,0,12);stack->addLayout(h);
    auto* service = column(nullptr,0,7);
    service->addWidget(tag(change ? "1 change" : "Direct",change ? "amber" : "mint"));
    service->addWidget(label(codes.join(" + "),"caption"));
    if(!badge.isEmpty())service->addWidget(label(badge,"highlight"));
    h->addLayout(service,2);
    auto end = [&](Minute minute, QString name, bool arrival) {
        auto* block = column(nullptr,0,4);
        auto* timestamp = label(timeText(minute) + (arrival && dateOf(a)!=dateOf(b) ?
                           QString(" +%1").arg(dateOf(a).daysTo(dateOf(b))) : ""),"time");
        block->addWidget(timestamp);
        auto* station = label(name,"muted"); station->setWordWrap(true);
        block->addWidget(station);
        h->addLayout(block,2);
    };
    end(a,qs(s.stops(first.shift)[first.from].station),false);
    auto* middle = column(nullptr,0,1);
    middle->addWidget(label(duration(b-a),"caption"),0,Qt::AlignCenter);
    middle->addWidget(track(change));
    const int n = first.to-first.from-1;
    const auto stops = change ? "via "+qs(s.stops(first.shift)[first.to].station) :
                      n==0 ? QString("Non-stop") : QString("%1 stop%2").arg(n).arg(n==1?"":"s");
    auto* more=button(stops+"   +","detail");
    more->setAccessibleName("View stops on "+codes.join(" and "));
    auto* stopsPanel=itinerary(trip,false);
    stopsPanel->hide();stack->addWidget(stopsPanel);
    connect(more,&QPushButton::clicked,card,[=]{
        const bool open=stopsPanel->isHidden();stopsPanel->setVisible(open);more->setText(stops+(open?"   −":"   +"));
    });
    middle->addWidget(more,0,Qt::AlignCenter);
    h->addLayout(middle,4);
    h->addSpacing(2);
    end(b,qs(s.stops(last.shift)[last.to].station),true);
    auto* price = column(nullptr,0,4);
    price->addWidget(label(money(s.fare(trip)*query_.party),"price"),0,Qt::AlignRight);
    price->addWidget(label(free==0 ? "Sold out" : QString("%1 seat%2 left").arg(free).arg(free==1?"":"s"),
                            free<=4?"limited":"muted"),0,Qt::AlignRight);
    h->addLayout(price,2);
    auto* choose = button(standby ? "Join list" : returnSearch_ ? "Return →" : "Select",standby?"secondary":"primary",standby?"wait":"choose");
    choose->setMinimumSize(95,39);
    choose->setAccessibleName(choose->text()+" "+codes.join(" and "));
    onDeparture(choose,a,[=]{
        choose->setProperty("departed",true);
        choose->setText("Departed");
        choose->setEnabled(false);
    });
    connect(choose,&QPushButton::clicked,this,[=]{
        if (now_()>=a) { showPage(Page::Search); return; }
        returnPage_=Page::Search;outwardLegs_=0;
        if(returnSearch_ && !standby){chooseReturn(trip);return;}
        trip_=trip;standby_=standby;showPage(Page::Seats);
    });
    if(standby) {
        int groups=0,people=0;
        for(const auto& o:data().orders)if(o.status==Status::Waiting && data().depart(o.trip.front())>now_() &&
                                           overlaps(o.trip.front(),first)) {++groups;people+=o.party;}
        stack->addWidget(label(QString("%1 groups   ·   %2 travellers waiting for overlapping sections").arg(groups).arg(people),"muted"));
    }
    h->addWidget(choose);
    return card;
}
void Window::chooseReturn(Trip outbound) {
    const auto arrival=data().arrive(outbound.back());
    auto* date=dateEdit(std::max(returnDay_,dateOf(arrival)));
    date->setMinimumDate(dateOf(arrival));date->setObjectName("returnPicker");
    auto* list=table({"Depart","Arrive","Service","Journey","Total"},0,3);
    list->setObjectName("returnOptions");list->setMinimumSize(640,204);list->setMaximumHeight(268);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    auto* summary=label("","caption");summary->setWordWrap(true);
    std::vector<Trip> options;
    auto refresh=[&]{
        list->setRowCount(0);
        const auto start=at(date->date());
        Query back{query_.to,query_.from,std::max(start,arrival+1),start+day,query_.party,query_.sort,query_.directOnly};
        options.clear();
        if(back.earliest<back.until)options=search(data(),back,now_()).journeys;
        for(const auto& trip:options) {
            auto n=list->rowCount();list->insertRow(n);
            QStringList codes;
            for(const auto& l:trip)codes<<qs(data().shift(l.shift).number);
            const auto via=trip.size()==1?QString("Direct"):"Via "+qs(data().stops(trip[0].shift)[trip[0].to].station);
            cells(list,n,{timeText(data().depart(trip.front())),timeText(data().arrive(trip.back())),
                         codes.join(" + "),via,money(query_.party*(data().fare(trip)+data().fare(outbound)))});
        }
        if(!options.empty())list->setCurrentCell(0,0);
        summary->setText(options.empty()?"No return seats after arrival. Try another date.":
                         "Totals include both directions at adult fares. Choose ticket types in the next step.");
    };
    formDialog(this,"Choose return   ·   "+qs(query_.to)+" → "+qs(query_.from),"Continue to seats",[&](QVBoxLayout* v){
        auto* line=row();
        line->addWidget(label("Outward arrival   "+dateText(arrival)+"   "+timeText(arrival),"strong"));
        line->addStretch();line->addWidget(date);
        v->addLayout(line);v->addWidget(list);v->addWidget(summary);
        connect(date,&QDateEdit::dateChanged,list,refresh);refresh();
    },[&]{
        require(list->currentRow()>=0,"Choose a return service.");
        const auto& back=options.at(list->currentRow());
        checkTrip(data(),outbound,now_(),query_.party);
        checkTrip(data(),back,now_(),query_.party);
        trip_=outbound;outwardLegs_=int(trip_.size());standby_=false;
        trip_.insert(trip_.end(),back.begin(),back.end());returnDay_=date->date();
        showPage(Page::Seats);
    });
}
QWidget* Window::itinerary(const Trip& trip, bool withSeats) {
    auto* part = new QWidget;
    auto* v = column(part,0,10);
    Minute arrival = 0;
    for (const auto& l : trip) {
        const auto& s = data();
        const auto& line = s.stops(l.shift);
        const auto& service = s.shift(l.shift);
        if (arrival) v->addWidget(tag((s.depart(l)<arrival+minChange?QString("Connection at risk"):
                          duration(s.depart(l)-arrival)+" change")+" at "+qs(line.at(l.from).station),"amber"));
        auto* top = row();
        top->addWidget(tag(qs(service.number)+(service.cancelled?"   Cancelled":service.delay?QString("   +%1 min").arg(service.delay):QString{}),
                           service.cancelled || service.delay?"amber":"mint"));
        top->addWidget(label(dateText(s.depart(l)),"caption"));
        top->addStretch();
        if (withSeats && !l.seats.empty()) top->addWidget(label((l.seats.size()>1?"Seats ":"Seat ")+seatsText(l),"strong"));
        v->addLayout(top);
        for (int i=l.from; i<=l.to; ++i) {
            const bool edge = i==l.from || i==l.to;
            auto* h = row(nullptr,0,12);
            const auto t = service.expected() + (i == l.to ? line[i].arrival : line[i].departure);
            auto* stamp = label(timeText(t),edge?"strong":"muted");
            stamp->setMinimumWidth(53);
            h->addWidget(stamp);
            h->addWidget(label(edge?"●":"│","caption"));
            auto* station = label(qs(line[i].station),edge?"strong":"muted");
            station->setWordWrap(true);
            h->addWidget(station,1);
            if (dateOf(t)!=dateOf(s.depart(l))) h->addWidget(label(dateText(t),"muted"));
            v->addLayout(h);
        }
        arrival = s.arrive(l);
    }
    return part;
}
} // namespace ui
