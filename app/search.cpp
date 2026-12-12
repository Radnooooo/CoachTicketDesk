#include "ui.hpp"
#include <QTextDocument>
#include <algorithm>
#include <QCheckBox>
#include <QResizeEvent>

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
    header("Find a journey","Compare direct coaches and connections across Scotland.");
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
    auto* date = new QDateEdit(dateOf(query_.earliest));
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd MMM yyyy");
    date->setMinimumDate(dateOf(now_()));
    date->setLocale(QLocale(QLocale::English));
    date->setObjectName("date");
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
        query_ = {str(from->currentText()),str(to->currentText()),at(date->date(),time->time()),
                  at(date->date().addDays(1)),count->value(),Sort(sort->currentIndex()),direct->isChecked()};
        showPage(Page::Search);
    };
    connect(find,&QPushButton::clicked,this,update);
    connect(sort,&QComboBox::activated,this,update);
    auto* dates = row(nullptr,0,8);
    const auto selectedDate = dateOf(query_.earliest);
    const auto firstDate = std::max(dateOf(now_()),selectedDate.addDays(-1));
    for (int d=0; d<3; ++d) {
        const auto pick = firstDate.addDays(d);
        const auto text = QLocale(QLocale::English).toString(pick,"ddd d MMM");
        auto* shortcut = button(text,pick==selectedDate?"dateOn":"dateOff","day"+QString::number(d));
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
    options->addWidget(label("Available journeys","heading"));
    options->addWidget(tag(QString::number(results.journeys.size()),"slate"));
    if (query_.party>1) options->addWidget(label(QString("Total for %1 travellers").arg(query_.party),"muted"));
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
    for (const auto& trip : results.journeys) body_->addWidget(resultCard(trip,false));
    if (!results.standby.empty()) {
        body_->addSpacing(4);
        body_->addWidget(label("Waiting list available","heading"));
        for (const auto& trip : results.standby) body_->addWidget(resultCard(trip,true));
    }
    // A pending edit must never buy a stale result from the previous search.
    auto dirty = [=] {
        const bool same = str(from->currentText())==query_.from && str(to->currentText())==query_.to &&
                          at(date->date(),time->time())==query_.earliest && count->value()==query_.party;
        for (auto* b : form->parentWidget()->findChildren<QPushButton*>())
            if (b->objectName()=="choose" || b->objectName()=="wait") b->setEnabled(same && !b->property("departed").toBool());
        find->setText(same?"Search":"Update");
    };
    connect(from,&QComboBox::currentIndexChanged,form,dirty);
    connect(to,&QComboBox::currentIndexChanged,form,dirty);
    connect(date,&QDateEdit::dateChanged,form,dirty);
    connect(time,&QTimeEdit::timeChanged,form,dirty);
    connect(count,&QSpinBox::valueChanged,form,dirty);
}
QWidget* Window::resultCard(Trip trip, bool standby) {
    const auto& s = data();
    const auto& first = trip.front();
    const auto& last = trip.back();
    const auto a = s.depart(first), b = s.arrive(last);
    const bool change = trip.size() > 1;
    int free = maxSeats;
    QStringList codes, detail;
    for (const auto& l : trip) {
        free = std::min(free,int(available(s,l).size()));
        codes << qs(s.shift(l.shift).number);
        const auto& line = s.stops(l.shift);
        for (int i = l.from; i<=l.to; ++i)
            detail << timeText(s.shift(l.shift).start+(i==l.to ? line[i].arrival : line[i].departure)) + "  " + qs(line[i].station);
    }
    auto* card = panel();
    card->setToolTip(Qt::convertFromPlainText(detail.join("\n")));
    auto* h = row(card,19,15);
    auto* service = column(nullptr,0,7);
    service->addWidget(tag(change ? "1 change" : "Direct",change ? "amber" : "mint"));
    service->addWidget(label(codes.join(" + "),"caption"));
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
    middle->addWidget(label(stops,"muted"),0,Qt::AlignCenter);
    h->addLayout(middle,4);
    h->addSpacing(2);
    end(b,qs(s.stops(last.shift)[last.to].station),true);
    auto* price = column(nullptr,0,4);
    price->addWidget(label(money(s.fare(trip)*query_.party),"price"),0,Qt::AlignRight);
    price->addWidget(label(free==0 ? "Sold out" : QString("%1 seat%2 left").arg(free).arg(free==1?"":"s"),"muted"),0,Qt::AlignRight);
    h->addLayout(price,2);
    auto* choose = button(standby ? "Join list" : "Select",standby?"secondary":"primary",standby?"wait":"choose");
    choose->setMinimumSize(95,39);
    choose->setAccessibleName(choose->text()+" "+codes.join(" and "));
    onDeparture(choose,a,[=]{
        choose->setProperty("departed",true);
        choose->setText("Departed");
        choose->setEnabled(false);
    });
    connect(choose,&QPushButton::clicked,this,[=]{
        if (now_()>=a) { showPage(Page::Search); return; }
        trip_ = trip; standby_ = standby; showPage(Page::Seats);
    });
    h->addWidget(choose);
    return card;
}
QWidget* Window::itinerary(const Trip& trip, bool withSeats) {
    auto* part = new QWidget;
    auto* v = column(part,0,10);
    Minute arrival = 0;
    for (const auto& l : trip) {
        const auto& s = data();
        const auto& line = s.stops(l.shift);
        const auto& service = s.shift(l.shift);
        if (arrival) v->addWidget(tag(duration(s.depart(l)-arrival)+" change at "+qs(line.at(l.from).station),"amber"));
        auto* top = row();
        top->addWidget(tag(qs(service.number)+(service.cancelled?"   Cancelled":""),service.cancelled?"amber":"mint"));
        top->addWidget(label(dateText(s.depart(l)),"caption"));
        top->addStretch();
        if (withSeats && !l.seats.empty()) top->addWidget(label((l.seats.size()>1?"Seats ":"Seat ")+seatsText(l),"strong"));
        v->addLayout(top);
        for (int i=l.from; i<=l.to; ++i) {
            const bool edge = i==l.from || i==l.to;
            auto* h = row(nullptr,0,12);
            const auto t = service.start + (i == l.to ? line[i].arrival : line[i].departure);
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
