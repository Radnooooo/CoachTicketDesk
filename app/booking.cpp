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
    top->addWidget(tag(standby_?"Standby":"1   Journey     /     2   Seats     /     3   Ticket","mint"));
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
    auto* name = new QLineEdit;
    connect(name,&QLineEdit::textChanged,this,[this](const QString&){dirty_=true;});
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
                    dirty_=true;update();checkGroup();
                });
            }
        }
        auto recommend = [=]{
            preference_ = Preference(preference->currentIndex());
            explanation->setText("Select any free seat to change the recommendation.");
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
            checkGroup();
        };
        connect(autoPick,&QPushButton::clicked,this,recommend);
        connect(preference,&QComboBox::activated,this,recommend);
        recommend();
    }
    auto* total = row();
    const QString price = money(data().fare(trip_)*query_.party);
    total->addWidget(label(QString("%1 traveller%2").arg(query_.party).arg(query_.party==1?"":"s"),"strong"));
    total->addStretch(); total->addWidget(label(price,"price"));
    summary->addLayout(total);
    auto* done = button(standby_?"Join waiting list":"Issue "+QString(query_.party==1?"ticket":"tickets")+"   ·   "+price,"primary","confirmBooking");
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
            dirty_=false;passenger_.clear();selectedOrder_=id;orderFilter_.clear();routeFilter_.clear();
            orderDay_=QDate();orderStatus_=0;unresolvedOnly_=false;
            const auto to=user().staff()?(standby_?Page::Standby:Page::Orders):(standby_?Page::Queue:Page::Bookings);
            showPage(to,ref(id) + (standby_?" added to the waiting list.":" confirmed. Your seats are reserved."));
        } catch(const std::exception& e) {
            error->setText(QString::fromUtf8(e.what())); error->show();
        }
    });
}

} // namespace ui
