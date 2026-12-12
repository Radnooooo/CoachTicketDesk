#include "ui.hpp"
#include <QFileDialog>
#include <QStandardPaths>

namespace ui {
void Window::cancelService(int id) {
    try {
        const auto plan = impact(data(),id,now_());
        const auto service = data().shift(id);
        const auto& stops = data().stops(id);
        const auto summary = QString("%1   %2   %3\n%4 → %5\n\nBookings to refund or rebook    %6  (%7 travellers)\n"
            "Waiting list requests to close    %8  (%9 travellers)\n\nThis closes sales and releases every affected leg. "
            "The service cannot be reopened.")
            .arg(qs(service.number),dateText(service.start),timeText(service.start),
                 qs(stops.front().station),qs(stops.back().station),
                 QString::number(plan.bookings),QString::number(plan.travellers),
                 QString::number(plan.groups),QString::number(plan.waiting));
        confirm("Cancel this service?",summary,"Cancel service",[=]{
            desk_.cancel(id,now_());
            shiftDay_=dateOf(service.start);
            orderFilter_.clear();routeFilter_.clear();orderDay_=QDate();orderStatus_=0;selectedOrder_=0;
            unresolvedOnly_=plan.bookings>0;
            showPage(unresolvedOnly_?Page::Orders:Page::Shifts,
                     qs(service.number)+" cancelled. Affected bookings: "+QString::number(plan.bookings)+".");
        });
    } catch (const Error& e) { notifyError(e); }
}

void Window::replan(int id) {
    const auto original = desk_.view(id);
    const auto trips = alternatives(data(),id,now_());
    if (trips.empty()) {
        notifyError(Error("No replacement fits this group on the travel day or the next day. You can still issue a full refund."));
        return;
    }
    QStringList options;
    for (const auto& t : trips) {
        QStringList codes;
        for (const auto& l : t) codes << qs(data().shift(l.shift).number);
        options << dateText(data().depart(t.front()))+"    "+timeText(data().depart(t.front()))+" – "+
                   timeText(data().arrive(t.back()))+"    "+codes.join(" + ")+"    "+money(data().fare(t)*original.party);
    }
    auto* choices = combo(options);
    choices->setObjectName("replacements");
    choices->setMinimumWidth(445);
    formDialog(this,"Replace "+ref(id),"Confirm replacement",[&](QVBoxLayout* v){
        v->addWidget(label("Closest departures first. All travellers move together.","muted"));
        v->addWidget(field("New journey",choices));
        auto* timeline = column(nullptr);
        v->addLayout(timeline);
        auto* fare = label({},"success");
        fare->setWordWrap(true);
        v->addWidget(fare);
        auto refresh = [=]{
            auto trip = trips.at(choices->currentIndex());
            if (auto* item=timeline->count()?timeline->takeAt(0):nullptr) { delete item->widget(); delete item; }
            for (auto& l : trip)
                l.seats=recommendSeats(data(),l,original.party,Strategy::LowFragmentation,Preference::Together);
            auto* area = new QScrollArea;
            area->setWidgetResizable(true);
            area->setWidget(itinerary(trip,true));
            area->setMinimumHeight(235);
            timeline->addWidget(area);
            const int before=data().fare(original.trip)*original.party;
            const int after=data().fare(trip)*original.party;
            const auto difference=after==before ? QString("Same fare") : after>before ?
                money(after-before)+" more" : money(before-after)+" less";
            fare->setText(QString("Original %1    New %2    %3").arg(money(before),money(after),difference));
        };
        refresh();
        connect(choices,&QComboBox::currentIndexChanged,choices,refresh);
    },[&]{
        const auto newId=desk_.rebook(id,trips.at(choices->currentIndex()),now_());
        unresolvedOnly_=false;
        orderFilter_.clear();routeFilter_.clear();orderDay_=QDate();orderStatus_=0;selectedOrder_=newId;
        showPage(page_,ref(id)+" rebooked as "+ref(newId)+".");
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
        showPage(page_,"Ticket saved to "+path);
    } catch(const Error& e) { notifyError(e); }
}
} // namespace ui
