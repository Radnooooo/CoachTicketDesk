// Preview affected passengers and compare replacement journeys with their exact fare change.
#include "ui.hpp"
#include <QFileDialog>
#include <QHeaderView>
#include <QCheckBox>
#include <cstdlib>
#include <QStandardPaths>

namespace ui {
void Window::cancelService(int id) {
    try {
        const auto plan = impact(data(),id,now_());
        const auto service = data().shift(id);
        const auto& stops = data().stops(id);
        const auto summary = QString("%1   %2   %3\n%4 → %5\n\nBookings to refund or rebook    %6  (%7 travellers)\n"
            "Waiting list requests to close    %8  (%9 travellers)\nPending holds to release    %10\n\nThis closes sales and releases every affected leg. "
            "The service cannot be reopened.")
            .arg(qs(service.number),dateText(service.expected()),timeText(service.expected()),
                 qs(stops.front().station),qs(stops.back().station),
                 QString::number(plan.bookings),QString::number(plan.travellers),
                 QString::number(plan.groups),QString::number(plan.waiting)).arg(plan.held);
        confirm("Cancel this service?",summary,"Cancel service",[=]{
            desk_.cancel(id,now_());
            shiftDay_=dateOf(service.expected());
            orderFilter_.clear();routeFilter_.clear();orderDay_=QDate();orderStatus_=0;selectedOrder_=0;
            unresolvedOnly_=plan.bookings>0;
            showPage(unresolvedOnly_?Page::Orders:Page::Shifts,
                     qs(service.number)+" cancelled. Affected bookings: "+QString::number(plan.bookings)+".");
        });
    } catch (const Error& e) { notifyError(e); }
}

void Window::replan(int id) {
    const auto original = desk_.view(id);
    const auto inventory=exchangeInventory(data(),id);
    const auto people=original.travelling();
    const auto baseline=std::max(now_(),data().depart(original.trip.front()));
    auto* date=dateEdit(dateOf(baseline));date->setMinimumDate(dateOf(now_()));
    date->setObjectName("exchangeDate");
    std::vector<Trip> trips;
    auto* choices=table({"Depart","Arrive","Service","Journey","Group fare"},0,3);
    choices->setObjectName("replacements");choices->setMinimumSize(665,164);choices->setMaximumHeight(185);
    choices->verticalHeader()->setDefaultSectionSize(42);
    choices->setSelectionMode(QAbstractItemView::SingleSelection);
    const auto before=data().remaining(original);
    const auto first=data().depart(original.trip.front());
    const auto arrival=data().arrive(original.trip.back());
    auto* fare=label({},"strong");fare->setObjectName("priceChange");
    auto* seats=label({},"muted");seats->setWordWrap(true);seats->setMaximumWidth(660);
    auto* method=combo({"Simulated cash","Simulated card"});
    method->setMinimumWidth(173);
    auto* approve=new QCheckBox;approve->setObjectName("approveChange");
    auto populate=[&]{
        choices->setRowCount(0);
        trips=alternatives(data(),id,now_(),at(date->date()));
        approve->setChecked(false);
        approve->setEnabled(!trips.empty());
        fare->setText(trips.empty()?"No suitable services. Choose another date.":"");
        seats->clear();
        for(const auto& t:trips) {
            const int r=choices->rowCount();choices->insertRow(r);
            const auto boarding=data().depart(t.front()), end=data().arrive(t.back());
            QStringList codes;for(const auto& l:t)codes<<qs(data().shift(l.shift).number);
            const auto change=t.size()==1?"Direct":"Via "+qs(data().stops(t.front().shift).at(t.front().to).station);
            cells(choices,r,{dateOf(boarding).toString("dd MMM ")+timeText(boarding),
                    timeText(end)+(dateOf(end)==dateOf(boarding)?"":"  +"+QString::number(dateOf(boarding).daysTo(dateOf(end)))),
                    codes.join(" + "),change,money(data().groupFare(t,people))});
        }
        if(!trips.empty())choices->setCurrentCell(0,0);
    };
    auto refresh=[&]{
        const auto index=choices->currentRow();if(index<0)return;
        const auto& trip=trips.at(index);
        const auto after=data().groupFare(trip,people);
        const auto delta=after-before;
        QStringList details;
        for(const auto& l:trip) {
            auto assigned=l;
            assigned.seats=recommendSeats(inventory,l,original.activeCount(),Strategy::LowFragmentation,Preference::Together);
            details<<qs(data().shift(l.shift).number)+" seats "+seatsText(assigned);
        }
        const auto change=data().arrive(trip.back())-arrival;
        details<<(!change?"Same arrival":QString("Arrive %1 %2").arg(duration(std::abs(change)),change>0?"later":"earlier"));
        if(trip.size()==2)details<<duration(data().depart(trip.back())-data().arrive(trip.front()))+" transfer";
        seats->setText(details.join("    ·    "));
        fare->setText("Original   "+money(before)+"       New   "+money(after)+"       "+
                    (delta==0?QString("No fare change"):delta>0?"Extra fare   "+money(delta):"Refund due   "+money(-delta)));
        method->setEnabled(delta!=0);
        approve->setChecked(false);
        approve->setText(delta==0?"Void the original and reissue all tickets":
                            "Record the simulated "+QString(delta<0?"refund of ":"extra fare of ")+money(std::abs(delta))+" and void the original tickets");
    };
    formDialog(this,"Replace "+ref(id)+"    ·    "+QString::number(original.activeCount())+" travellers","Record && reissue",
        [&](QVBoxLayout* v){
            auto* old=label(endpoints(data(),original.trip),"strong");old->setMaximumWidth(665);old->setWordWrap(true);v->addWidget(old);
            v->addWidget(label(dateText(first)+"    ·    "+qs(data().shift(original.trip.front().shift).number)+
                         "    "+timeText(first)+" → "+timeText(arrival)+(original.status==Status::Disrupted?"     /     Cancelled":"     /     Current tickets"),"callout"));
            auto* dates=row();dates->addWidget(label("New travel date","caption"));dates->addWidget(date);dates->addStretch();
            v->addLayout(dates);
            v->addWidget(choices);v->addWidget(seats);v->addWidget(fare);
            auto* summary=row();
            if(user().staff())summary->addWidget(method);
            else{method->setParent(choices);method->hide();}
            summary->addWidget(label("Simulation only. No money moves.","muted"),1);v->addLayout(summary);
            v->addWidget(approve);
            connect(choices,&QTableWidget::itemSelectionChanged,choices,refresh);
            connect(date,&QDateEdit::dateChanged,choices,populate);
            populate();refresh();
        },[&]{
            require(choices->currentRow()>=0 && approve->isChecked(),"Select a replacement and confirm the adjustment.");
            const int newId=desk_.rebook(id,trips.at(choices->currentRow()),now_(),method->currentIndex()?Method::Card:Method::Cash);
            showResult(newId,ref(id)+" voided. Group reissued as "+ref(newId)+".");
        });
}
void Window::replaceConnection(int id) {
    const auto o=desk_.view(id);
    const auto options=connections(data(),id,now_());
    if(options.empty()){notifyError(Error("No matching connection is available."));return;}
    auto* tableView=table({"Coach","Transfer","Depart","Arrive","Fare change"},0,1);
    tableView->setObjectName("connectionOptions");tableView->setMinimumSize(570,170);
    tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    const auto people=o.travelling();
    for(const auto& t:options) {
        const auto& second=t.back();
        const auto n=tableView->rowCount();tableView->insertRow(n);
        const auto diff=data().groupFare(t,people)-data().remaining(o);
        cells(tableView,n,{qs(data().shift(second.shift).number),duration(data().depart(second)-data().arrive(t.front())),
                  dateOf(data().depart(second)).toString("dd MMM ")+timeText(data().depart(second)),
                  timeText(data().arrive(second)),diff?signedAmount(diff):"No change"});
    }
    auto* consent=new QCheckBox("Reissue tickets and record the selected fare difference.");
    consent->setObjectName("approveConnection");
    auto* method=combo({"Simulated cash","Simulated card"});
    formDialog(this,"Replace the second coach","Reissue",[&](QVBoxLayout* v){
        v->addWidget(label("Keep "+qs(data().shift(o.trip.front().shift).number)+" and the existing first-leg seats.","strong"));
        v->addWidget(tableView);tableView->selectRow(0);
        if(user().staff())v->addWidget(method);else{method->setParent(tableView);method->hide();}
        connect(tableView,&QTableWidget::itemSelectionChanged,consent,[=]{consent->setChecked(false);});
        v->addWidget(consent);
    },[&]{
        require(tableView->currentRow()>=0 && consent->isChecked(),"Choose a service and confirm the change.");
        const auto change=desk_.rebook(id,options.at(tableView->currentRow()),now_(),method->currentIndex()?Method::Card:Method::Cash);
        showResult(change,"Connection updated. Use the new passes in "+ref(change)+".");
    });
}

void Window::saveTicket(int id) {
    desk_.view(id);
    const auto dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const auto path = QFileDialog::getSaveFileName(this,"Save ticket PDF",
                       QDir(dir).filePath(ref(id)+".pdf"), "PDF (*.pdf)");
    if (path.isEmpty()) return;
    try {
        exportTicket(data(),id,now_(),path);
        try{desk_.recordExport(id,now_());}
        catch(const Error& e){notifyError(Error(std::string("PDF saved, but history could not be updated. ")+e.what()));return;}
        showPage(page_,"Ticket saved to "+path);
    } catch(const Error& e) { notifyError(e); }
}
} // namespace ui
