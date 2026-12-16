// Collect passengers and one seat per coach before requesting a time-limited hold.
#include "ui.hpp"
#include <QTabWidget>
#include <QCheckBox>
#include <algorithm>

namespace ui {
void Window::checkout() {
    auto* back = button(returnPage_==Page::Today?"‹   Ticket desk":returnPage_==Page::Shifts?"‹   Timetable":"‹   Back to journeys","secondary","back");
    connect(back,&QPushButton::clicked,this,[=]{ navigate(returnPage_); });
    auto* top = row();
    top->addWidget(back);
    top->addStretch();
    top->addWidget(steps(2));
    top->addStretch();
    top->addWidget(label(dateText(data().depart(trip_.front())),"caption"));
    body_->addLayout(top);
    const Trip outward(trip_.begin(),outwardLegs_?trip_.begin()+outwardLegs_:trip_.end());
    header(standby_ ? "Join the waiting list" : "Seats & travellers",endpoints(data(),outward)+(outwardLegs_?"   ·   Return":""));
    auto* h = row(nullptr,0,18);
    body_->addLayout(h);
    auto* left = panel();
    auto* v = column(left,16,10);
    h->addWidget(left,1,Qt::AlignTop);
    auto* right = panel();
    auto* summary = column(right,16,11);
    h->addWidget(right,1,Qt::AlignTop);
    auto summaryRow=[&](const Trip& t,const QString& description){
        auto* h=row();
        h->addWidget(tag(description));
        auto* caption=label(dateOf(data().depart(t.front())).toString("dd MMM")+"    "+
            timeText(data().depart(t.front()))+" → "+timeText(data().arrive(t.back())),"strong");
        h->addWidget(caption,1);
        const auto changes=t.size()==1?QString("Direct"):"Via "+qs(data().stops(t.front().shift)[t.front().to].station);
        auto* via=label(changes,"muted");via->setWordWrap(true);h->addWidget(via);
        summary->addLayout(h);
    };
    summaryRow(outward,outwardLegs_?"Out":"Trip");
    if(outwardLegs_)summaryRow(Trip(trip_.begin()+outwardLegs_,trip_.end()),"Back");
    std::vector<QLineEdit*> names;
    std::vector<QComboBox*> types;
    auto* inputs=new QWidget;
    auto* passengers=column(inputs,0,6);
    summary->addWidget(label("Traveller details","strong"));
    for(int i=0;i<query_.party;++i) {
        auto* line=row(nullptr,0,7);
        auto* name=new QLineEdit;
        name->setMaxLength(96);name->setPlaceholderText(i==0?"Lead passenger":QString("Passenger %1").arg(i+1));
        name->setAccessibleName(name->placeholderText());
        name->setObjectName(i==0?"passenger":"passenger"+QString::number(i));
        auto* type=combo({"Adult","Student · 80%","Child · 50%"});
        type->setObjectName("fareType"+QString::number(i));type->setMinimumWidth(145);
        type->setAccessibleName(name->placeholderText()+" fare");
        if(i<int(editing_.size())) {
            name->setText(qs(editing_[i].name));
            type->setCurrentIndex(int(editing_[i].type));
        }
        names.push_back(name);types.push_back(type);
        line->addWidget(tag("P"+QString::number(i+1),"slate"));
        line->addWidget(name,1);line->addWidget(type);passengers->addLayout(line);
        connect(name,&QLineEdit::textChanged,this,[this]{dirty_=true;});
    }
    if(query_.party<=3)summary->addWidget(inputs);
    else {
        auto* area=new QScrollArea;area->setMinimumHeight(142);area->setWidgetResizable(true);
        area->setWidget(inputs);summary->addWidget(area);
    }
    auto travellers=[=]{
        std::vector<Rider> group;
        for(size_t i=0;i<names.size();++i)group.push_back({str(names[i]->text()),FareType(types[i]->currentIndex())});
        return group;
    };
    if (standby_) {
        v->addWidget(label("How the list works","heading"));
        auto* note = label("If enough seats open up before boarding, the entire group will be booked automatically. A simulated fare will be recorded on promotion. Check your tickets for updates. You can leave the queue before departure.");
        note->setWordWrap(true);
        v->addWidget(note);
    } else {
        auto* preference = combo({"Sit together","Window seats","Aisle seats","No preference"});
        preference->setObjectName("preference");
        preference->setCurrentIndex(int(preference_));
        auto* autoPick = button("Auto-select","secondary","autoPick");
        auto* bar = row();
        bar->addWidget(field("Preference",preference),4);
        bar->addWidget(autoPick,0,Qt::AlignBottom);
        v->addLayout(bar);
        // Keep the displayed passenger slot stable on every leg. Choosing an
        // occupied group seat swaps the two riders rather than ejecting one.
        auto* assign=combo({});assign->setObjectName("assignTo");
        assign->setAccessibleName("Traveller to move");
        for(int i=0;i<query_.party;++i) {
            auto updateName=[=]{
                const auto prefix="P"+QString::number(i+1)+"   ";
                const auto person=names[i]->text().trimmed();
                assign->setItemText(i,prefix+assign->fontMetrics().elidedText(person.isEmpty()?
                    names[i]->placeholderText():person,Qt::ElideRight,145));
            };
            assign->addItem("");updateName();
            connect(names[i],&QLineEdit::textChanged,assign,updateName);
        }
        if(query_.party>1) {
            auto* bind=row();
            bind->addWidget(label("Move traveller","caption"));bind->addWidget(assign,1);
            v->addLayout(bind);
        } else {assign->setParent(left);assign->hide();}
        auto* explanation = label("","muted"); explanation->setWordWrap(true);
        auto* advise = row();
        advise->addWidget(explanation,1);
        auto* warning=label("","callout");
        warning->setObjectName("separation");warning->hide();warning->setWordWrap(true);
        summary->addWidget(warning);
        auto checkGroup=[=]{
            bool split=false;
            if(preference->currentIndex()==0 && query_.party>=2) {
                for(const auto& l:trip_) {
                    auto chosen=l.seats;
                    if(int(chosen.size())!=query_.party)continue;
                    std::sort(chosen.begin(),chosen.end());
                    if(query_.party==2)split|=(chosen[0]-1)/2!=(chosen[1]-1)/2;
                    else split|=(chosen.back()-1)/4-(chosen.front()-1)/4+1>(query_.party+3)/4;
                }
            }
            warning->setVisible(split);
            warning->setText("Some seats are separated. Try recommending seats again or keep your selection.");
        };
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
        std::vector<Action> redraw;
        for (int i=0; i<int(trip_.size()); ++i) {
            auto& leg = trip_[i];
            const auto& service = data().shift(leg.shift);
            const auto free = available(data(),leg);
            auto* cabin = new QWidget;
            cabin->setObjectName("cabinHost");
            auto* seatArea = new QScrollArea;
            seatArea->setWidgetResizable(true);
            seatArea->setMinimumHeight(322);
            seatArea->setWidget(cabin);
            auto* space=column(cabin,9,0);
            auto* coachBody=new QFrame;
            coachBody->setObjectName("coachCabin");
            auto* seats=column(coachBody,10,10);
            auto* front=label("   ENTRY        FRONT        DRIVER   ","frontGlass");
            front->setAlignment(Qt::AlignCenter);seats->addWidget(front);
            space->addWidget(coachBody,0,Qt::AlignHCenter);
            space->addStretch();
            auto* grid = new QGridLayout;
            grid->setHorizontalSpacing(6);
            grid->setVerticalSpacing(7);
            grid->setColumnMinimumWidth(2,24);
            for (int j=0; j*4<service.capacity; ++j)
                grid->addWidget(label(QString::number(j+1),"muted"),j,2,Qt::AlignCenter);
            seats->addLayout(grid);
            seats->setAlignment(grid,Qt::AlignHCenter);
            seats->addStretch();
            auto tab=qs(service.number);
            if(outwardLegs_)tab=(i<outwardLegs_?"Out ":"Back ")+tab;
            tabs->addTab(seatArea,tab);
            tabs->setTabToolTip(i,endpoints(data(),{leg}));
            auto* selected = label("","caption");
            selected->setObjectName("seatSummary"+QString::number(i));
            selected->setWordWrap(true);
            summary->addWidget(selected);
            const auto number=qs(service.number);
            auto update = [=]{
                const auto& seats=trip_[i].seats;
                QStringList mapping;
                for(int j=0;j<int(seats.size());++j) {
                    mapping<<QString("P%1 → %2").arg(j+1).arg(seats[j]);
                }
                selected->setText(number+"     "+(mapping.isEmpty()?"No group available":mapping.join("     ")));
                for(auto* seat:cabin->findChildren<QPushButton*>()) {
                    const int n=seat->property("seatNo").toInt();
                    auto found=std::find(seats.begin(),seats.end(),n);
                    const bool active=found!=seats.end();
                    seat->setChecked(active);
                    const int rider=int(found-seats.begin());
                    const auto text=active?QString("P%1 · Seat %2").arg(rider+1).arg(n):"Seat "+QString::number(n);
                    seat->setAccessibleName(number+"   "+text);
                    seat->setToolTip(active?text:seat->isEnabled()?"Assign this seat":"Occupied on part of this journey");
                    seat->setText(active && query_.party>1?QString("%1 · P%2").arg(n).arg(rider+1):QString::number(n));
                }
            };
            redraw.push_back(update);
            for (int n = 1; n<=service.capacity; ++n) {
                auto* seat = button(QString::number(n),"seat",QString("seat_%1_%2").arg(i).arg(n));
                seat->setCheckable(true);
                seat->setProperty("seatNo",n);
                seat->setFixedSize(query_.party>1?52:46,36);
                seat->setEnabled(std::find(free.begin(),free.end(),n)!=free.end());
                seat->setAccessibleName("Seat "+QString::number(n)+" on "+qs(service.number));
                seat->setToolTip(seat->isEnabled()?"Available for your whole segment":"Occupied on part of this journey");
                const int c = (n-1)%4;
                grid->addWidget(seat,(n-1)/4,c + (c>=2 ? 1 : 0));
                connect(seat,&QPushButton::clicked,this,[=]{
                    auto& chosen=trip_[i].seats;
                    const int target=assign->currentIndex();
                    if(target<0 || int(chosen.size())!=query_.party) {update();return;}
                    auto position=std::find(chosen.begin(),chosen.end(),n);
                    if(position!=chosen.end())std::iter_swap(position,chosen.begin()+target);
                    else chosen[target]=n;
                    dirty_=true;update();checkGroup();
                });
            }
        }
        auto applySeats = [=](bool keep){
            preference_ = Preference(preference->currentIndex());
            explanation->setText(query_.party>1?"Choose a free seat to move this traveller, or a selected seat to swap.":
                                                        "Choose any available seat on each coach.");
            for (int i = 0; i<int(trip_.size()); ++i) {
                auto& l = trip_[i];
                auto free = keep && !l.seats.empty() ? l.seats :
                            recommendSeats(data(),l,query_.party,strategy_,preference_);
                l.seats = free;
                redraw[i]();
            }
            checkGroup();
        };
        auto recommend=[=]{dirty_=true;applySeats(false);};
        connect(autoPick,&QPushButton::clicked,this,recommend);
        connect(preference,&QComboBox::activated,this,recommend);
        applySeats(!editing_.empty());
    }
    dirty_=!editing_.empty();
    editing_.clear();
    auto* total = row();
    auto* price=label(money(data().groupFare(trip_,travellers())),"price");
    total->addWidget(label(QString("%1 traveller%2").arg(query_.party).arg(query_.party==1?"":"s"),"strong"));
    total->addStretch(); total->addWidget(price);
    summary->addLayout(total);
    for(auto* type:types)connect(type,&QComboBox::currentIndexChanged,this,[=]{
        dirty_=true;price->setText(money(data().groupFare(trip_,travellers())));
    });
    auto* done = button(standby_?"Join waiting list":"Review booking","primary","confirmBooking");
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
            const auto group=travellers();
            for(const auto& rider:group)require(!rider.name.empty(),"Enter every traveller’s name.");
            if (!standby_)
                for (const auto& l : trip_) require(int(l.seats.size())==query_.party,"Choose a seat for every passenger on each coach.");
            const int id=standby_ ? desk_.join(trip_.front(),query_.party,group.front().name,now_(),group) :
                outwardLegs_?desk_.holdReturn(Trip(trip_.begin(),trip_.begin()+outwardLegs_),
                                              Trip(trip_.begin()+outwardLegs_,trip_.end()),group,now_()):
                              desk_.hold(trip_,group,now_());
            dirty_=false;passenger_.clear();selectedOrder_=id;
            if(standby_)showResult(id,ref(id)+" added to the waiting list.");
            else showPage(Page::Review);
        } catch(const std::exception& e) {
            error->setText(QString::fromUtf8(e.what())); error->show();
        }
    });
}

} // namespace ui
