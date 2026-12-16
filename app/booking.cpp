// Collect passengers and one seat per coach before requesting a time-limited hold.
#include "ui.hpp"
#include <QTabWidget>
#include <QCheckBox>
#include <algorithm>

namespace ui {
void Window::checkout() {
    auto* back = button(returnPage_==Page::Today?"‹   Ticket desk":"‹   Back to journeys","secondary","back");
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
    auto* v = column(left,20,12);
    h->addWidget(left,1,Qt::AlignTop);
    auto* right = panel();
    auto* summary = column(right,20,13);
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
        line->addWidget(label(QString::number(i+1),"caption"));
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
        auto* autoPick = button("Recommend seats","secondary","autoPick");
        auto* bar = row();
        bar->addWidget(field("Preference",preference),4);
        bar->addWidget(autoPick,0,Qt::AlignBottom);
        v->addLayout(bar);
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
        std::vector<QLabel*> seatLabels;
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
            auto* seats=column(coachBody,15,12);
            auto* front=label("   ENTRY        FRONT        DRIVER   ","frontGlass");
            front->setAlignment(Qt::AlignCenter);seats->addWidget(front);
            space->addWidget(coachBody,0,Qt::AlignHCenter);
            space->addStretch();
            auto* grid = new QGridLayout;
            grid->setHorizontalSpacing(9);
            grid->setVerticalSpacing(7);
            grid->setColumnMinimumWidth(2,30);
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
                    dirty_=true;update();checkGroup();
                });
            }
        }
        auto applySeats = [=](bool keep){
            preference_ = Preference(preference->currentIndex());
            explanation->setText("Select any free seat to change the recommendation.");
            for (int i = 0; i<int(trip_.size()); ++i) {
                auto& l = trip_[i];
                auto free = keep && !l.seats.empty() ? l.seats :
                            recommendSeats(data(),l,query_.party,strategy_,preference_);
                l.seats = free;
                for (int n=1; n<=data().shift(l.shift).capacity; ++n) {
                    auto* seat = tabs->findChild<QPushButton*>(QString("seat_%1_%2").arg(i).arg(n));
                    seat->setChecked(std::find(free.begin(),free.end(),n)!=free.end());
                }
                seatLabels[i]->setText(qs(data().shift(l.shift).number)+"   ·   "+QString::number(free.size())+
                                       "/"+QString::number(query_.party)+" selected     "+seatsText(l));
            }
            checkGroup();
        };
        auto recommend=[=]{applySeats(false);};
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
