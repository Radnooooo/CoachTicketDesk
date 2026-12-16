// Role-filtered order search and ticket actions. Desk rechecks permissions at commit time.
#include "ui.hpp"
#include <QHeaderView>
#include <QTableView>
#include <QTextDocument>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QAbstractTableModel>
#include <algorithm>

namespace ui {
QWidget* Window::bookingDetail(int id) {
        const auto& o=desk_.view(id);
        const auto& leg=o.trip.front();
        const bool queue=page_==Page::Queue || page_==Page::Standby;
        const bool future=data().depart(leg)>now_();
        const bool active=o.status==Status::Confirmed || o.status==Status::Waiting;
        auto* card = panel();
        auto* v = column(card,18,12);
        auto* head = row();
        head->addWidget(label(ref(id),"strong"));
        auto* name = label(qs(o.name),"caption"); name->setWordWrap(true);
        head->addWidget(name,1);
        const auto state=ticketState(data(),o,now_());
        if (o.promoted) v->addWidget(tag("Promoted from standby","mint"));
        auto* status = tag(state,o.status==Status::Disrupted?"amber":active && future ? (queue?"amber":"mint") : "slate");
        v->addWidget(status);
        if (active && future) onDeparture(card,data().depart(leg),[=]{
            status->setText(ticketState(data(),desk_.view(id),now_()));
            for (auto* b : card->findChildren<QPushButton*>()) {
                if(b->objectName()=="refund" || b->objectName()=="withdraw" ||
                   ((b->objectName()=="showPass" || b->objectName()=="saveTicket") &&
                     data().depart(desk_.view(id).trip.back())<=now_()))b->setDisabled(true);
            }
            for (auto* l : card->findChildren<QLabel*>()) if (l->property("positionLabel").toBool()) l->hide();
        });
        head->addWidget(label(money(data().total(o)),"price"));
        v->insertLayout(0,head);
        if(o.status==Status::Confirmed)onDeparture(card,data().depart(o.trip.back()),[=]{
            for(auto* b:card->findChildren<QPushButton*>())
                if(b->objectName()=="showPass" || b->objectName()=="saveTicket")b->setDisabled(true);
        });
        if(o.status==Status::Confirmed)onDeparture(card,data().arrive(o.trip.back()),[=]{
            status->setText(ticketState(data(),desk_.view(id),now_()));
        });
        if (o.status==Status::Disrupted) {
            auto* note = label("This trip was cancelled. Choose a new journey for the entire group or request a full refund.","error");
            note->setWordWrap(true);
            v->addWidget(note);
        }
        if (o.status==Status::Rebooked) v->addWidget(label("Replaced by "+ref(o.replacement),"caption"));
        if (o.status==Status::Closed) v->addWidget(label("The service was cancelled. No seats were issued.","caption"));
        v->addWidget(itinerary(o.trip,o.status==Status::Confirmed));
        auto* actions = row(nullptr,0,6);
        v->addWidget(label(QString("%1 traveller%2").arg(o.party).arg(o.party==1?"":"s"),"muted"));
        actions->addStretch();
        if (queue && active && future) {
            const auto ahead = queuePosition(data(),o,now_())-1;
            auto* rank = tag(ahead==0?"First in line":QString("%1 earlier request%2").arg(ahead).arg(ahead==1?"":"s"),"amber");
            rank->setProperty("positionLabel",true);
            v->addWidget(rank);
        }
        if(o.status==Status::Pending) {
            v->addWidget(tag("Held until "+timeText(o.holdUntil),"amber"));
            auto* resume=button("Review hold","primary","resume");
            connect(resume,&QPushButton::clicked,this,[=]{
                selectedOrder_=id;
                if(data().order(id).status==Status::Pending)showPage(Page::Review);
            });
            actions->addWidget(resume);
        }
        if(o.status==Status::Confirmed && data().depart(o.trip.back())>now_()) {
            auto* show=button("Boarding passes","secondary","showPass");
            connect(show,&QPushButton::clicked,this,[=]{ticketBook(id);});
            auto* files=row();files->addWidget(show);
            auto* pdf = button("Save ticket PDF","secondary","saveTicket");
            connect(pdf,&QPushButton::clicked,this,[=]{saveTicket(id);});
            files->addWidget(pdf);v->addLayout(files);
        }
        if (o.status==Status::Disrupted) {
            auto* switchTrip = button("Find alternatives","primary","replan");
            connect(switchTrip,&QPushButton::clicked,this,[=]{ replan(id); });
            actions->addWidget(switchTrip);
        }
        auto* trail=button("History","link","receipt");
        connect(trail,&QPushButton::clicked,this,[=]{receipt(id);});actions->insertWidget(0,trail);
        if ((active && future && !o.scanned()) || o.status==Status::Disrupted) {
            auto* cancel = button(queue?"Leave queue":"Refund booking","danger",queue?"withdraw":"refund");
            connect(cancel,&QPushButton::clicked,this,[=]{
                if(queue) {
                    confirm("Leave the waiting list?",ref(id)+"   "+endpoints(data(),o.trip)+"\nThis releases your place.","Leave queue",[=]{
                        desk_.withdraw(id,now_());showPage(page_,ref(id)+" removed from the waiting list.");
                    });
                    return;
                }
                auto* method=combo({"Simulated cash","Simulated card"});
                for(const auto& entry:data().log)if(entry.order==id && entry.kind==Activity::Sale)
                    method->setCurrentIndex(entry.method==Method::Card?1:0);
                formDialog(this,"Refund the entire booking?","Record refund",[&](QVBoxLayout* layout){
                    auto* name=label(ref(id)+"    "+endpoints(data(),o.trip),"strong");
                    name->setWordWrap(true);name->setMaximumWidth(435);layout->addWidget(name);
                    layout->addWidget(label("All travellers and legs    ·    "+money(data().total(o)),"heading"));
                    if(user().staff())layout->addWidget(field("Refund method",method));
                    else {method->setParent(layout->parentWidget());method->hide();}
                    layout->addWidget(label("This voids all existing tickets. No money moves.","muted"));
                },[&]{
                    auto promoted=desk_.refund(id,now_(),method->currentIndex()==1?Method::Card:Method::Cash);
                    auto message=ref(id)+" refunded.";
                    if(user().staff())for(int next:promoted)message+=" "+ref(next)+" booked from standby.";
                    showPage(page_,message);
                });
            });
            actions->addWidget(cancel);
        }
        v->addLayout(actions);
        return card;
}

namespace {
// Only visible cells are created by Qt. The view never keeps a reference into
// the active order vector, which is replaced as a whole on every transaction.
class OrderModel final : public QAbstractTableModel {
public:
    std::vector<QStringList> rows;
    std::vector<int> ids;
    explicit OrderModel(QObject* parent):QAbstractTableModel(parent){}
    int rowCount(const QModelIndex& parent={}) const override {return parent.isValid()?0:int(ids.size());}
    int columnCount(const QModelIndex& parent={}) const override {return parent.isValid()?0:4;}
    QVariant data(const QModelIndex& idx,int role) const override {
        if(!idx.isValid() || idx.row()>=rowCount())return {};
        const auto& r=rows.at(idx.row());
        if (role==Qt::DisplayRole)return r.at(idx.column());
        if (role==Qt::ToolTipRole)return Qt::convertFromPlainText(r.join("   "));
        if (role==Qt::ForegroundRole && idx.column()==3)
            return QColor(r.at(3)=="Confirmed"?"#087868":r.at(3)=="Disrupted"?"#b34025":"#586f73");
        return {};
    }
    QVariant headerData(int i,Qt::Orientation side,int role) const override {
        if(side!=Qt::Horizontal || role!=Qt::DisplayRole)return {};
        return QStringList{"Reference","Lead passenger","Departure","Status"}.value(i);
    }
};
}

void Window::orders(bool queue,bool staff) {
    header(queue?"Waiting list":staff?"Bookings":"My tickets",
           staff?"Select a record to check its journey, fare and available actions.":"Only journeys booked with this account are shown.");
    auto* searchBar=row(nullptr,0,8);
    auto* filter=new QLineEdit(orderFilter_);filter->setMaxLength(96);filter->setObjectName("orderFilter");
    filter->setPlaceholderText(staff?"Name or reference":"Booking reference");filter->setAccessibleName("Booking search");
    auto* code=new QLineEdit(routeFilter_);code->setMaxLength(12);code->setMaximumWidth(109);code->setObjectName("orderService");
    code->setPlaceholderText("Service");code->setAccessibleName("Service");
    auto* display=combo(queue?QStringList{"All requests","Waiting","Expired","Withdrawn","Closed"}:
                       QStringList{"All statuses","Confirmed","On hold","Released","Disrupted","Rebooked","Refunded","Checked in","Boarding","In transit","No-show","Missed","Completed","Partial trip"});
    display->setCurrentIndex(orderStatus_<display->count()?orderStatus_:0);
    display->setObjectName("orderState");display->setMinimumWidth(125);display->setAccessibleName("Status");
    auto* date=dateEdit(orderDay_.isValid()?orderDay_:QDate(1900,1,1));
    date->setMinimumDate(QDate(1900,1,1));date->setSpecialValueText("All dates");date->setCalendarPopup(true);
    date->setDisplayFormat("dd MMM yy");date->setObjectName("orderDay");date->setAccessibleName("First departure date");
    date->calendarWidget()->setCurrentPage(dateOf(now_()).year(),dateOf(now_()).month());
    auto* find=button("Find","primary","findOrders");
    auto* clear=button("Clear","link","clearOrders");
    searchBar->addWidget(filter,1);searchBar->addWidget(code);searchBar->addWidget(display);
    searchBar->addWidget(date);searchBar->addWidget(find);searchBar->addWidget(clear);
    body_->addLayout(searchBar);
    auto* summary=row();
    auto* count=label("","caption");summary->addWidget(count);summary->addStretch();
    auto* affected=new QCheckBox("Needs rebooking");
    affected->setObjectName("affectedOnly");affected->setChecked(unresolvedOnly_);
    if(!queue) summary->addWidget(affected); else {affected->setParent(count);affected->hide();}
    body_->addLayout(summary);
    auto refresh=[=]{
        orderFilter_=filter->text().trimmed();routeFilter_=code->text().trimmed();
        orderStatus_=display->currentIndex();orderDay_=date->date()==date->minimumDate()?QDate():date->date();
        selectedOrder_=0;unresolvedOnly_=!queue && affected->isChecked();showPage(page_);
    };
    connect(find,&QPushButton::clicked,this,refresh);
    connect(filter,&QLineEdit::returnPressed,this,refresh);
    connect(code,&QLineEdit::returnPressed,this,refresh);
    connect(display,&QComboBox::activated,this,refresh);
    connect(affected,&QCheckBox::clicked,this,refresh);
    connect(clear,&QPushButton::clicked,this,[=]{
        filter->clear();code->clear();display->setCurrentIndex(0);
        date->setDate(date->minimumDate());affected->setChecked(false);refresh();
    });

    auto* model=new OrderModel(count);
    const auto now=now_();
    for(const auto& o:data().orders) {
        if(!desk_.visible(o))continue;
        if(queue!=(o.status==Status::Waiting || o.status==Status::Closed || o.status==Status::Withdrawn))continue;
        if(!queue && unresolvedOnly_ && o.status!=Status::Disrupted)continue;
        if(!(ref(o.id)+(staff?" "+qs(o.name):"")).contains(orderFilter_,Qt::CaseInsensitive))continue;
        const auto start=data().depart(o.trip.front());
        if(orderDay_.isValid() && dateOf(start)!=orderDay_)continue;
        if(!routeFilter_.isEmpty() && std::none_of(o.trip.begin(),o.trip.end(),[&](const auto& l){
            return qs(data().shift(l.shift).number).contains(routeFilter_,Qt::CaseInsensitive);
        }))continue;
        const auto status=ticketState(data(),o,now);
        if(display->currentIndex()>0 && display->currentText()!=status)continue;
        model->ids.push_back(o.id);
        model->rows.push_back({ref(o.id),qs(o.name),dateOf(start).toString("dd MMM")+"  "+timeText(start),status});
    }
    if(!queue){
        std::reverse(model->ids.begin(),model->ids.end());std::reverse(model->rows.begin(),model->rows.end());
    }
    count->setText(QString("%1 record%2").arg(model->rowCount()).arg(model->rowCount()==1?"":"s"));
    if(model->ids.empty()){
        auto* empty=panel();auto* v=column(empty,24);
        v->addWidget(label("No matching "+QString(queue?"requests":"bookings"),"heading"));
        v->addWidget(label("Check the reference or clear the filters to see all records.","muted"));
        auto* search=button(user().staff()?"New sale":"Find a journey","primary","emptySearch");
        connect(search,&QPushButton::clicked,this,[this]{newSale();});v->addWidget(search,0,Qt::AlignLeft);body_->addWidget(empty);
        return;
    }
    if(!staff) {
        for(int id:model->ids)body_->addWidget(bookingDetail(id));
        return;
    }
    auto* split=row(nullptr,0,14);
    auto* grid=new QTableView;
    grid->setModel(model);grid->setObjectName("orderGrid");
    grid->setSelectionMode(QAbstractItemView::SingleSelection);grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setShowGrid(false);grid->verticalHeader()->hide();grid->verticalHeader()->setDefaultSectionSize(45);
    grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    grid->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    grid->horizontalHeader()->setMinimumSectionSize(76);
    grid->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    grid->setMinimumHeight(434);grid->setMinimumWidth(320);
    auto* detail=column(nullptr,0,0);
    split->addWidget(grid,6);split->addLayout(detail,5);body_->addLayout(split);
    connect(grid->selectionModel(),&QItemSelectionModel::currentRowChanged,grid,[=](const QModelIndex& current){
        if(!current.isValid())return;
        selectedOrder_=model->ids.at(current.row());
        if(auto* item=detail->takeAt(0)) { item->widget()->hide(); item->widget()->deleteLater();delete item; }
        detail->insertWidget(0,bookingDetail(selectedOrder_),0,Qt::AlignTop);
    });
    const auto it=std::find(model->ids.begin(),model->ids.end(),selectedOrder_);
    const int position=it==model->ids.end()?0:int(it-model->ids.begin());
    grid->setCurrentIndex(model->index(position,0));
    grid->scrollTo(model->index(position,0));
    connect(&clock_,&QTimer::timeout,grid,[=,last=now]()mutable{
        if(last==now_())return;
        last=now_();
        for(int i=0;i<model->rowCount();++i) {
            auto& text=model->rows.at(i)[3];
            const auto status=ticketState(data(),data().order(model->ids.at(i)),last);
            if(status!=text){ text=status;emit model->dataChanged(model->index(i,3),model->index(i,3)); }
        }
    });
}
} // namespace ui
