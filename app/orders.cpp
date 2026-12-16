// Role-filtered order search and ticket actions. Desk rechecks permissions at commit time.
#include "ui.hpp"
#include <QHeaderView>
#include <QTableView>
#include <QTabWidget>
#include <QTextDocument>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QAbstractTableModel>
#include <algorithm>

namespace ui {
QWidget* Window::bookingDetail(int id) {
    // Copy the order once. A command may replace every object in the domain.
    const auto o=desk_.view(id);
    const auto& leg=o.trip.front();
    const bool queue=page_==Page::Queue || page_==Page::Standby;
    const auto start=data().depart(leg);
    const bool future=start>now_();
    const bool confirmed=o.status==Status::Confirmed;
    const bool disrupted=o.status==Status::Disrupted;
    const bool risk=atRisk(data(),o);
    const bool clash=confirmed && !fitsPartner(data(),o,o.trip);
    auto* card=panel();card->setObjectName("orderCard");
    auto* v=column(card,14,9);
    auto* top=row();
    top->addWidget(label(ref(id),"strong"));
    auto* status=tag(ticketState(data(),o,now_()),disrupted || queue || risk || clash?"amber":confirmed?"mint":"slate");
    top->addWidget(status);
    top->addStretch();
    auto* value=label(money(data().remaining(o)),"price");top->addWidget(value);
    value->setToolTip(o.status==Status::Refunded?"Amount returned":queue?"Quoted fare":"Ticket value");
    auto* trail=button("History","link","receipt");
    connect(trail,&QPushButton::clicked,this,[=]{receipt(id);});
    v->addLayout(top);
    auto* title=label(endpoints(data(),o.trip),"heading");
    title->setWordWrap(true);v->addWidget(title);
    QStringList codes;
    for(const auto& l:o.trip)codes<<qs(data().shift(l.shift).number);
    const auto end=data().arrive(o.trip.back());
    const auto extra=dateOf(start).daysTo(dateOf(end));
    auto* info=label(dateText(start)+"    "+timeText(start)+" → "+timeText(end)+
                     (extra?QString(" +%1").arg(extra):"")+"\\n"+codes.join(" + "),"caption");
    info->setWordWrap(true);
    auto* timing=row();timing->addWidget(info,1);timing->addWidget(trail);v->addLayout(timing);
    if(risk || clash) {
        const auto gap=risk?data().depart(o.trip.back())-data().arrive(o.trip.front()):0;
        auto text=clash?QString("The outward journey now overlaps the return. Change one direction."):
                        QString("Transfer at %1    ·    %2 min available, 20 min required.")
                          .arg(qs(data().stops(leg.shift).at(leg.to).station)).arg(std::max<Minute>(0,gap));
        const auto options=risk?connections(data(),id,now_()):std::vector<Trip>{};
        if(risk && options.empty())text+=" No later connection fits.";
        if(future && !o.scanned())text+=" Change or refund before departure.";
        auto* warning=label(text,"callout");warning->setObjectName("riskBanner");warning->setWordWrap(true);
        v->addWidget(warning);
        if(!options.empty()) {
            auto* reroute=button("Replace second coach   →","primary","replaceConnection");
            connect(reroute,&QPushButton::clicked,this,[=]{replaceConnection(id);});
            v->addWidget(reroute);
        }
    }
    if(o.partner) {
        const auto& other=desk_.view(o.partner);
        auto* open=button((o.inbound?"Outward   ":"Return   ")+ref(other.id)+"    ·    "+
                          dateText(data().depart(other.trip.front()))+"    ·    "+ticketState(data(),other,now_()),"link","linkedTrip");
        connect(open,&QPushButton::clicked,this,[=]{showResult(o.partner,{});});
        v->addWidget(open,0,Qt::AlignLeft);
    }
    if(o.promoted)v->addWidget(tag("Promoted from standby","mint"));
    if(o.status==Status::Rebooked) {
        auto* go=button("Open replacement   "+ref(o.replacement),"secondary","openReplacement");
        connect(go,&QPushButton::clicked,this,[=]{showResult(o.replacement,{});});
        v->addWidget(go);
    }
    if(o.status==Status::Closed)v->addWidget(label("Closed without issuing tickets.","caption"));
    if(disrupted) {
        auto* note=label("Service cancelled. Choose a replacement or refund the unused fare.","error");
        note->setWordWrap(true);v->addWidget(note);
    }
    if(queue && o.status==Status::Waiting && future) {
        const auto ahead=queuePosition(data(),o,now_())-1;
        auto* rank=tag(ahead==0?"First in line":QString("%1 earlier request%2").arg(ahead).arg(ahead==1?"":"s"),"amber");
        rank->setProperty("positionLabel",true);v->addWidget(rank);
    }
    if(o.status==Status::Pending) {
        auto* resume=button("Review hold   ·   until "+timeText(o.holdUntil),"primary","resume");
        connect(resume,&QPushButton::clicked,this,[=]{
            selectedOrder_=id;
            if(data().order(id).status==Status::Pending)showPage(Page::Review);
        });
        v->addWidget(resume);
    }
    if(!currentPasses(data(),o,now_()).empty()) {
        auto* show=button(risk?"First coach passes":"Boarding passes",risk?"secondary":"primary","showPass");
        connect(show,&QPushButton::clicked,this,[=]{ticketBook(id);});
        auto* pdf=button("Save PDF","secondary","saveTicket");
        connect(pdf,&QPushButton::clicked,this,[=]{saveTicket(id);});
        auto* files=row();files->addWidget(show,1);files->addWidget(pdf);v->addLayout(files);
        for(const auto& segment:o.trip)onDeparture(card,data().depart(segment),[=]{
            if(currentPasses(data(),desk_.view(id),now_()).empty()){show->setDisabled(true);pdf->setDisabled(true);}
        });
    }

    auto* tabs=new QTabWidget;
    tabs->setObjectName("bookingTabs");tabs->setDocumentMode(true);
    auto* people=new QWidget;
    auto* list=column(people,6,9);
    for(int i=0;i<o.party;++i) {
        const auto& rider=o.riders[i];
        auto* nameLine=row();
        auto* name=label(qs(rider.name),"strong");name->setWordWrap(true);
        name->setObjectName("orderRider"+QString::number(i));
        nameLine->addWidget(name,1);nameLine->addWidget(label(fareTitle(rider.type),"caption"));
        if(rider.refunded)nameLine->addWidget(tag("Refunded","slate"));
        else nameLine->addWidget(label(money(data().groupFare(o.trip,{rider})),"caption"));
        list->addLayout(nameLine);
        if(rider.refunded)continue;
        QStringList parts,details;
        for(int j=0;j<int(o.trip.size());++j) {
            const auto& l=o.trip[j];
            if(l.seats.empty())continue;
            QString part=qs(data().shift(l.shift).number)+"  ·  Seat "+QString::number(l.seats[i]);
            if(confirmed) {
                const auto& pass=o.passes[j*o.party+i];
                part+=pass.checked?"  ✓ In":data().depart(l)<=now_()?"  · Missed":
                      risk && j>0?"  · At risk":"  · Expected";
                details<<qs(pass.code);
            }
            parts<<part;
        }
        if(!parts.isEmpty()) {
            auto* detail=label(parts.join("   /   "),"muted");
            detail->setWordWrap(true);
            detail->setToolTip(details.join("\n"));list->addWidget(detail);
        }
    }
    list->addStretch();
    auto wrap=[](QWidget* contents) {
        auto* area=new QScrollArea;
        area->setStyleSheet("QScrollArea {background:white;border:none;}");
        area->setWidgetResizable(true);area->setWidget(contents);
        area->setMinimumHeight(128);return area;
    };
    tabs->addTab(wrap(people),QString("Travellers (%1)").arg(o.activeCount()));
    tabs->addTab(wrap(itinerary(o.activeTrip(),confirmed)),"Itinerary");
    tabs->setFixedHeight(o.party>2?231:o.party==2?191:168);
    v->addWidget(tabs);
    auto* actions=row();
    if(exchangeable(data(),o,now_())) {
        auto* change=button(disrupted?"Find alternatives":"Change journey",disrupted?"primary":"secondary","replan");
        connect(change,&QPushButton::clicked,this,[=]{
            try {replan(id);}catch(const std::exception& e){notifyError(e);}
        });
        actions->addWidget(change,1);
    }
    bool eligible=false;
    for(int i=0;i<o.party;++i)if(!o.riders[i].refunded && !o.boarded(i))eligible=true;
    if(disrupted || (confirmed && future && eligible)) {
        auto* refund=button(o.activeCount()>1 && !disrupted?"Refund tickets":"Refund booking","danger","refund");
        connect(refund,&QPushButton::clicked,this,[=]{refundDialog(id);});
        actions->addWidget(refund,1);
    }
    if(queue && o.status==Status::Waiting && future) {
        auto* cancel=button("Leave queue","danger","withdraw");
        connect(cancel,&QPushButton::clicked,this,[=]{
            confirm("Leave the waiting list?",ref(id)+"   "+endpoints(data(),o.trip)+"\nThis releases your place.","Leave queue",[=]{
                desk_.withdraw(id,now_());showPage(page_,ref(id)+" removed from the waiting list.");
            });
        });
        actions->addWidget(cancel);
    }
    // isEmpty() includes visibility and is true before a new card is shown.
    if(actions->count()==0)delete actions;
    else v->insertLayout(v->count()-1,actions);
    if((confirmed || queue) && future)onDeparture(card,start,[=]{
        status->setText(ticketState(data(),desk_.view(id),now_()));
        for(auto* b:card->findChildren<QPushButton*>())
            if(b->objectName()=="refund" || b->objectName()=="replan" || b->objectName()=="withdraw")b->setDisabled(true);
        for(auto* l:card->findChildren<QLabel*>())if(l->property("positionLabel").toBool())l->hide();
    });
    if(confirmed)onDeparture(card,data().arrive(o.trip.back()),[=]{status->setText(ticketState(data(),desk_.view(id),now_()));});
    return card;
}

void Window::refundDialog(int id) {
    const auto o=desk_.view(id);
    auto* method=combo({"Simulated cash","Simulated card"});
    for(const auto& entry:data().log)if(entry.order==id && entry.kind==Activity::Sale)
        method->setCurrentIndex(entry.method==Method::Card?1:0);
    const bool wholeOnly=o.status==Status::Disrupted || o.activeCount()==1;
    std::vector<std::pair<int,QCheckBox*>> choices;
    auto selected=[&] {
        std::vector<int> indices;
        for(auto [i,check]:choices)if(check->isChecked())indices.push_back(i);
        return indices;
    };
    auto* total=label("","heading");total->setObjectName("refundAmount");
    auto refresh=[&] {
        int sum=0;
        auto chosen=selected();
        for(auto i:chosen)sum+=data().groupFare(o.trip,{o.riders[i]});
        total->setText(QString("Refund %1    ·    %2 of %3 travellers").arg(money(sum)).arg(chosen.size()).arg(o.activeCount()));
    };
    formDialog(this,wholeOnly?"Refund booking?":"Choose tickets to refund","Record refund",[&](QVBoxLayout* layout){
        auto* name=label(ref(id)+"    "+endpoints(data(),o.trip),"strong");
        name->setWordWrap(true);name->setMaximumWidth(435);layout->addWidget(name);
        for(int i=0;i<o.party;++i) {
            const auto& person=o.riders[i];
            if(person.refunded)continue;
            const bool used=o.boarded(i);
            auto* check=new QCheckBox;
            auto title=qs(person.name)+"    ·    "+fareTitle(person.type);
            check->setText(check->fontMetrics().elidedText(title.replace("&","&&"),Qt::ElideRight,260));
            check->setToolTip(qs(person.name));check->setChecked(!used);check->setDisabled(used || wholeOnly);
            check->setObjectName("refundPerson"+QString::number(i));
            choices.emplace_back(i,check);
            auto* h=row();h->addWidget(check,1);
            h->addWidget(label(used?"Already checked in":money(data().groupFare(o.trip,{person})),"muted"));
            layout->addLayout(h);
            connect(check,&QCheckBox::toggled,check,refresh);
        }
        refresh();layout->addWidget(total);
        if(user().staff())layout->addWidget(field("Refund method",method));
        else {method->setParent(layout->parentWidget());method->hide();}
        auto* warning=label(o.partner?"Only this direction will be refunded. The linked booking stays unchanged.":
                             "Selected passes will be void on all legs. The refund is simulated.","muted");
        warning->setWordWrap(true);layout->addWidget(warning);
    },[&]{
        const auto ids=selected();
        require(!ids.empty(),"Select at least one traveller.");
        auto tender=method->currentIndex()==1?Method::Card:Method::Cash;
        auto promoted=int(ids.size())==o.activeCount()?desk_.refund(id,now_(),tender):desk_.refundRiders(id,ids,now_(),tender);
        auto message=ref(id)+"    ·    "+total->text();
        if(user().staff())for(int next:promoted)message+="    "+ref(next)+" promoted.";
        showResult(id,message);
    });
}

namespace {
// Only visible cells are created by Qt. The view never keeps a reference into
// the active order vector, which is replaced as a whole on every transaction.
class OrderModel final : public QAbstractTableModel {
public:
    std::vector<QStringList> rows;
    std::vector<int> ids;
    bool compact=false;
    explicit OrderModel(QObject* parent):QAbstractTableModel(parent){}
    int rowCount(const QModelIndex& parent={}) const override {return parent.isValid()?0:int(ids.size());}
    int columnCount(const QModelIndex& parent={}) const override {return parent.isValid()?0:4;}
    QVariant data(const QModelIndex& idx,int role) const override {
        if(!idx.isValid() || idx.row()>=rowCount())return {};
        const auto& r=rows.at(idx.row());
        if(role==Qt::DisplayRole && compact) {
            if(idx.column()==1)return r.at(0)+"\n"+r.at(1);
            if(idx.column()==3)return r.at(2)+"\n"+r.at(3);
        }
        if (role==Qt::DisplayRole)return r.at(idx.column());
        if (role==Qt::ToolTipRole)return Qt::convertFromPlainText(r.join("   "));
        if (role==Qt::ForegroundRole && idx.column()==3)
            return QColor(r.at(3)=="Confirmed"?"#087868":(r.at(3)=="Disrupted" || r.at(3).contains("risk"))?"#b34025":"#586f73");
        return {};
    }
    QVariant headerData(int i,Qt::Orientation side,int role) const override {
        if(side!=Qt::Horizontal || role!=Qt::DisplayRole)return {};
        if(compact)return i==1?"Booking":"Journey";
        return QStringList{"Reference","Lead passenger","Departure","Status"}.value(i);
    }
};
// Compact mode keeps all four fields, stacking them in two columns. Avoid
// shrinking the traveller name to a few letters beside the detail panel.
class OrderTable final : public QTableView {
    OrderModel* rows_;
public:
    explicit OrderTable(OrderModel* model):rows_(model) {setModel(model);}
    void resizeEvent(QResizeEvent* e) override {
        QTableView::resizeEvent(e);
        const bool small=width()<465;
        if(small==rows_->compact)return;
        rows_->compact=small;
        setColumnHidden(0,small);setColumnHidden(2,small);
        verticalHeader()->setDefaultSectionSize(small?57:45);
        horizontalHeader()->setSectionResizeMode(3,small?QHeaderView::Fixed:QHeaderView::ResizeToContents);
        if(small)setColumnWidth(3,143);
        emit rows_->headerDataChanged(Qt::Horizontal,0,3);
        emit rows_->dataChanged(rows_->index(0,0),rows_->index(rows_->rowCount()-1,3));
    }
};
}

void Window::orders(bool queue,bool staff) {
    header(queue?"Waiting list":staff?"Bookings":"My tickets",
           staff?"Select a record to check its journey, fare and available actions.":"Only journeys booked with this account are shown.");
    auto* searchBar=row(nullptr,0,8);
    auto* filter=new QLineEdit(orderFilter_);filter->setMaxLength(96);filter->setObjectName("orderFilter");
    filter->setToolTip("Search by any traveller, booking reference or ticket number");filter->setPlaceholderText("Name, ref or ticket");filter->setAccessibleName("Booking search");
    auto* code=new QLineEdit(routeFilter_);code->setMaxLength(12);code->setMaximumWidth(109);code->setObjectName("orderService");
    code->setPlaceholderText("Service");code->setAccessibleName("Service");
    auto* display=combo(queue?QStringList{"All requests","Waiting","Expired","Withdrawn","Closed"}:
                       QStringList{"All statuses","Confirmed","On hold","Released","Disrupted","Rebooked","Refunded","Checked in","Boarding","In transit","No-show","Missed","Completed","Partial trip","Connection at risk","Return at risk"});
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
    if(!queue && justIssued_)
        summary->addWidget(steps(4));
    auto* count=label("","caption");summary->addWidget(count);summary->addStretch();
    auto* affected=new QCheckBox("Needs attention");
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
        if(!queue && unresolvedOnly_ && o.status!=Status::Disrupted &&
           !(o.status==Status::Confirmed && (atRisk(data(),o) || !fitsPartner(data(),o,o.trip))))continue;
        const auto matches=[&](const QString& text){return text.contains(orderFilter_,Qt::CaseInsensitive);};
        if(!matches(ref(o.id)) && !std::any_of(o.riders.begin(),o.riders.end(),[&](const Rider& r){return matches(qs(r.name));}) &&
           !std::any_of(o.passes.begin(),o.passes.end(),[&](const Pass& pass){return matches(qs(pass.code));}))continue;
        if(o.status==Status::Voided && !display->currentIndex() && orderFilter_.isEmpty() && selectedOrder_!=o.id)continue;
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

    auto* split=row(nullptr,0,14);
    auto* grid=new OrderTable(model);
    grid->setWordWrap(false);grid->setObjectName("orderGrid");
    grid->setSelectionMode(QAbstractItemView::SingleSelection);grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setShowGrid(false);grid->verticalHeader()->hide();grid->verticalHeader()->setDefaultSectionSize(45);
    grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    grid->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    grid->horizontalHeader()->setMinimumSectionSize(76);
    grid->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    grid->setMinimumHeight(386);grid->setMinimumWidth(254);
    auto* detail=column(nullptr,0,0);
    split->addWidget(grid,5);split->addLayout(detail,5);body_->addLayout(split);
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
