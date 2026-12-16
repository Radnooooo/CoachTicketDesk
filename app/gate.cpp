// Check a boarding number against the selected dated coach and display its manifest.
#include "ui.hpp"
#include <QHeaderView>
#include <algorithm>

namespace ui {
void Window::gate() {
    header("Check-in",user().practice?"Try D01. Select Check in on a row, or enter the number shown on a boarding pass.":
           "Choose the departure, then scan a ticket or check in a traveller from the list.");
    auto* toolbar=row();
    auto* dayPicker=dateEdit(gateDay_);dayPicker->setDisplayFormat("ddd dd MMM yyyy");dayPicker->setCalendarPopup(true);
    dayPicker->setObjectName("gateDay");toolbar->addWidget(field("Service start date",dayPicker));
    auto* services=combo({});services->setObjectName("gateService");
    std::vector<const Shift*> dayServices;
    for(const auto& s:data().shifts)if(!s.cancelled && dateOf(s.expected())==gateDay_)dayServices.push_back(&s);
    std::sort(dayServices.begin(),dayServices.end(),[](auto a,auto b){return a->expected()<b->expected();});
    bool selected=false;
    for(const auto* s:dayServices) {
        const auto& route=data().stops(s->id);
        services->addItem(timeText(s->expected())+"   "+qs(s->number)+"     "+qs(route.front().station)+" → "+qs(route.back().station),s->id);
        if(s->id==gateShift_ || (!gateShift_ && !selected && s->expected()>=now_())) {
            services->setCurrentIndex(services->count()-1);selected=true;
        }
    }
    toolbar->addWidget(field("Departure",services),1);body_->addLayout(toolbar);
    connect(dayPicker,&QDateEdit::dateChanged,this,[this](QDate d){gateDay_=d;gateShift_=0;scanResult_.clear();showPage(Page::Gate);});
    if(!services->count()){body_->addWidget(label("No active services for this day.","muted"));return;}
    gateShift_=services->currentData().toInt();
    connect(services,&QComboBox::activated,this,[=]{gateShift_=services->currentData().toInt();scanResult_.clear();showPage(Page::Gate);});
    auto* tools=row();auto* input=new QLineEdit;input->setMaxLength(36);
    input->setAccessibleName("Ticket number");input->setPlaceholderText("Ticket number");input->setObjectName("scan");
    auto* confirm=button("Check in","primary","checkIn");tools->addWidget(input,1);tools->addWidget(confirm);body_->addLayout(tools);
    auto* result=label(scanResult_.isEmpty()?"Check-in opens 60 minutes before each traveller’s boarding time.":scanResult_,
                        scanResult_.isEmpty()?"muted":scanError_?"error":"success");
    result->setWordWrap(true);result->setObjectName("gateResult");
    result->setProperty("state",scanResult_.isEmpty()?"info":scanError_?"error":"ok");
    result->setProperty("failed",!scanResult_.isEmpty() && scanError_);body_->addWidget(result);
    auto board=[=](const std::string& code){
        try {
            const auto found=desk_.checkIn(gateShift_,code,now_());
            const auto& order=data().order(found.order);
            scanResult_="Checked in    ·    "+qs(order.riders.at(found.rider).name)+"    ·    Seat "+
                    QString::number(order.trip.at(found.leg).seats.at(found.rider))+"    ·    "+ref(found.order);
            scanError_=false;
        } catch(const Error& e){scanResult_=QString::fromUtf8(e.what());scanError_=true;}
        showPage(Page::Gate);
    };
    auto scan=[=]{board(str(input->text().toUpper()));};
    connect(confirm,&QPushButton::clicked,this,scan);connect(input,&QLineEdit::returnPressed,this,scan);
    QTimer::singleShot(0,input,[input]{input->setFocus();});
    auto* totals=label("","heading");body_->addWidget(totals);
    auto* grid=table({"Seat","Traveller","Boarding stop","Departure","Booking","Status","Action"},0,1);
    grid->horizontalHeader()->setSectionResizeMode(6,QHeaderView::Fixed);grid->setColumnWidth(6,122);
    grid->setObjectName("manifest");grid->setMinimumHeight(std::clamp(height()-334,300,560));body_->addWidget(grid);
    auto update=[=]{
        int checks=0;
        grid->setRowCount(0);
        for(const auto& o:data().orders)if(o.status==Status::Confirmed) {
            for(int j=0;j<int(o.trip.size());++j) {
                const auto& leg=o.trip.at(j);
                if(leg.shift!=gateShift_)continue;
                const auto dep=data().depart(leg);
                for(int i=0;i<o.party;++i) {
                    if(o.riders[i].refunded)continue;
                    const auto& p=o.passes.at(j*o.party+i);
                    const int row=grid->rowCount();grid->insertRow(row);
                    const auto status=p.checked?"In  "+timeText(p.checked):dep<=now_()?QString("No-show"):dep-60>now_()?QString("Not open"):QString("Expected");
                    const bool risk=j && atRisk(data(),o);
                    const bool connection=j && (risk || !o.passes.at(i).checked || data().arrive(o.trip.front())>now_());
                    if(p.checked)++checks;
                    cells(grid,row,{QString::number(leg.seats.at(i)),qs(o.riders.at(i).name),qs(data().stops(leg.shift).at(leg.from).station),
                                   dateOf(dep).toString("dd MMM ")+timeText(dep),ref(o.id),connection && !p.checked && dep>now_()?(risk?"At risk":"Awaiting transfer"):status});
                    if(dep<=now_() || (!p.checked && (dep-60>now_() || connection)))continue;
                    const bool undo=p.checked!=0;
                    auto* action=button(undo?"Undo":"Check in",undo?"secondary":"primary",
                                         QString(undo?"undo_%1_%2":"board_%1_%2").arg(o.id).arg(i));
                    action->setProperty("manifestAction",true);
                    action->setAccessibleName(action->text()+" "+qs(o.riders[i].name));
                    auto* cell=new QWidget;
                    ui::row(cell,5)->addWidget(action);
                    grid->setCellWidget(row,6,cell);
                    const auto code=p.code;
                    const auto person=qs(o.riders[i].name);
                    connect(action,&QPushButton::clicked,this,[=]{
                        if(!undo){board(code);return;}
                        this->confirm("Undo check-in?",person+" will return to the expected list. This will be recorded.","Undo",[=]{
                            desk_.undoCheckIn(gateShift_,code,now_());
                            scanResult_="Check-in undone    ·    "+person;
                            scanError_=false;showPage(Page::Gate);
                        });
                    });
                }
            }
        }
        totals->setText(QString("Manifest    ·    %1 of %2 checked in").arg(checks).arg(grid->rowCount()));
    };
    update();
    connect(&clock_,&QTimer::timeout,grid,[this,update,last=now_()]()mutable{
        if(last!=now_()){last=now_();update();}
    });
}
} // namespace ui
