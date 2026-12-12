#include "ui.hpp"
#include <QTimer>
#include <QFileDialog>
#include <QProgressBar>
#include <QStandardPaths>
#include <algorithm>

namespace ui {
namespace {
QWidget* statCard(QString title, QString value, QString hint) {
    auto* card = panel();
    auto* v = column(card,15,7);
    v->addWidget(label(title,"caption"));
    auto* number = label(value,value.size()>12?"strong":"time");
    number->setToolTip(value);
    v->addWidget(number);
    auto* detail = label(hint,"muted");
    detail->setWordWrap(true);
    v->addWidget(detail);
    return card;
}
QProgressBar* bar(int seats,int capacity) {
    auto* progress = new QProgressBar;
    progress->setRange(0,capacity);
    progress->setValue(seats);
    progress->setTextVisible(false);
    progress->setFixedHeight(9);
    progress->setAccessibleName(QString("%1 out of %2 seats sold").arg(seats).arg(capacity));
    progress->setProperty("critical",seats*10>=capacity*9);
    return progress;
}
} // namespace

void Window::dashboard() {
    const auto daily = report(data(),at(reportDay_),now_());
    header("Operations overview","Daily performance by service departure date.");
    const auto open = std::count_if(data().orders.begin(),data().orders.end(),[](const auto& o){
        return o.status==Status::Disrupted;
    });
    if (open) {
        auto* alert = button(QString("Review disrupted bookings (%1)   →").arg(open),"danger","reviewDisrupted");
        connect(alert,&QPushButton::clicked,this,[=]{
            orderFilter_.clear(); unresolvedOnly_=true; showPage(Page::Orders);
        });
        body_->addWidget(alert);
    }
    auto* tools = row();
    auto* dayInput = new QDateEdit(reportDay_);
    dayInput->setCalendarPopup(true);
    dayInput->setDisplayFormat("ddd dd MMM yyyy");
    dayInput->setObjectName("reportDate");
    dayInput->setAccessibleName("Report date");
    auto* today = button("Today","secondary","today");
    auto* exportButton = button("Export CSV","secondary","export");
    auto* add = button("Add service","primary","newService");
    exportButton->setEnabled(!daily.services.empty());
    tools->addWidget(dayInput); tools->addWidget(today); tools->addStretch();
    tools->addWidget(exportButton); tools->addWidget(add);
    body_->addLayout(tools);
    connect(today,&QPushButton::clicked,this,[=]{ dayInput->setDate(dateOf(now_())); });
    connect(dayInput,&QDateEdit::dateChanged,this,[=](QDate date){
        reportDay_=date; reportShift_=0; showPage(Page::Dashboard);
    });
    connect(add,&QPushButton::clicked,this,[=]{ shiftDay_=reportDay_; editShift(); });
    connect(exportButton,&QPushButton::clicked,this,[=]{
        const auto dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const auto path = QFileDialog::getSaveFileName(this,"Export daily summary",
                 QDir(dir).filePath("services-"+reportDay_.toString(Qt::ISODate)+".csv"), "CSV (*.csv)");
        if (path.isEmpty()) return;
        try {
            require(path.endsWith(".csv",Qt::CaseInsensitive),"Please choose a CSV file.");
            if (store_) require(QFileInfo(path).absoluteDir().canonicalPath()!=QDir(store_->path()).canonicalPath(),
                                "Save the report outside the live station data folder.");
            exportReport(data(),report(data(),at(reportDay_),now_()),path);
            showPage(Page::Dashboard,"Saved "+path);
        } catch (const Error& e) { notifyError(e); }
    });
    auto* stats = row(nullptr,0,12);
    stats->addWidget(statCard("Boardings",QString::number(daily.boardings),
                            QString("%1 scheduled services").arg(daily.services.size())),1);
    stats->addWidget(statCard("Seat utilization",QString::number(daily.utilization(),'f',1)+"%",
                            QString("%1 / %2 seat segments").arg(daily.occupied).arg(daily.offered)),1);
    stats->addWidget(statCard("Confirmed fares",money(daily.revenue),"Excludes refunds"),1);
    stats->addWidget(statCard("Waiting",QString::number(daily.waiting),
                            QString("%1 active request%2").arg(daily.groups).arg(daily.groups==1?"":"s")),1);
    body_->addLayout(stats);
    if (daily.services.empty()) {
        body_->addWidget(label("No services start on this date. Choose another day or add a service.","muted"));
    } else {
        auto* split = row(nullptr,0,14);
        auto* services = panel();
        auto* list = column(services,17,12);
        list->addWidget(label("Peak occupancy","heading"));
        list->addWidget(label("Waiting demand first, then busiest services.","muted"));
        auto* area = new QScrollArea;
        area->setWidgetResizable(true); area->setMinimumHeight(318);
        area->setStyleSheet("QScrollArea { background:white; border:0; }");
        auto* rows = new QWidget;
        rows->setObjectName("rows");
        auto* contents = column(rows,0,6);
        area->setWidget(rows); list->addWidget(area);
        auto selected = std::find_if(daily.services.begin(),daily.services.end(),[&](const auto& s){return s.shift==reportShift_;});
        if (selected==daily.services.end()) selected = daily.services.begin();
        QPushButton* current = nullptr;
        for (const auto& load : daily.services) {
            const auto& s = data().shift(load.shift);
            auto* line = row();
            auto* choose = button(qs(s.number),selected->shift==load.shift?"dateOn":"dateOff",
                                  "inspect"+QString::number(s.id));
            choose->setMinimumWidth(70);
            if (selected->shift==s.id) current = choose;
            choose->setToolTip("View segments on "+qs(s.number));
            connect(choose,&QPushButton::clicked,this,[=]{
                reportShift_ = s.id; showPage(Page::Dashboard);
            });
            line->addWidget(choose);
            line->addWidget(label(timeText(s.start),"muted"));
            line->addWidget(bar(load.peak,s.capacity),1);
            auto* ratio = label(QString("%1 / %2").arg(load.peak).arg(s.capacity),"caption");
            ratio->setMinimumWidth(49); ratio->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
            line->addWidget(ratio);
            contents->addLayout(line);
        }
        contents->addStretch();
        if (current) {
            QTimer::singleShot(0,area,[=]{ area->ensureWidgetVisible(current,0,2); });
        }
        const auto& service = data().shift(selected->shift);
        const auto& line = data().stops(selected->shift);
        auto* detail = panel();
        auto* segments = column(detail,18,12);
        auto* title = row();
        title->addWidget(label("Segment load","heading"));
        title->addStretch();
        title->addWidget(tag(qs(service.number)));
        segments->addLayout(title);
        segments->addWidget(label(QString("%1 seats available end to end").arg(selected->through),"muted"));
        for (int i=0; i<int(selected->segments.size()); ++i) {
            auto* h = row();
            auto* path = label(qs(line[i].station)+" → "+qs(line[i+1].station),"caption");
            path->setWordWrap(true);
            h->addWidget(path,1);
            h->addWidget(label(QString("%1 / %2").arg(selected->segments[i]).arg(service.capacity),"caption"));
            segments->addLayout(h);
            segments->addWidget(bar(selected->segments[i],service.capacity));
        }
        auto* insight = label(selected->waiting>0 ?
            QString("%1 waiting. Review capacity before the next departure.").arg(selected->waiting):
            selected->peak==service.capacity ? "One or more segments are full." : "No outstanding requests for this service.",
            selected->waiting>0 ? "amber" : "mint");
        insight->setWordWrap(true);
        segments->addWidget(insight);
        if (service.start>now_() && service.capacity<maxSeats) {
            segments->addWidget(label("Capacity preview","strong"));
            auto* controls = row();
            auto* capacity = spin(service.capacity+1,maxSeats,service.capacity+4);
            capacity->setObjectName("proposedCapacity");
            capacity->setAccessibleName("Proposed capacity");
            auto* apply = button("Review change","secondary","reviewCapacity");
            auto* forecast = label("","muted");
            forecast->setObjectName("forecast");
            forecast->setWordWrap(true);
            auto preview = [=]{
                auto trial = service;
                trial.capacity = capacity->value();
                try {
                    Desk sandbox(data(),[](const State&){});
                    sandbox.schedule(trial,now_());
                    int count = 0;
                    for (const auto& o : data().orders)
                        if (o.status==Status::Waiting && o.trip[0].shift==service.id &&
                            sandbox.data().order(o.id).status==Status::Confirmed) count+=o.party;
                    const auto seats = available(sandbox.data(),{service.id,0,int(line.size())-1,{}}).size();
                    forecast->setText(QString("%1 promoted, %2 end-to-end seats left. No changes saved.").arg(count).arg(seats));
                    apply->setEnabled(true);
                } catch(const Error& e) { forecast->setText(QString::fromUtf8(e.what())); apply->setEnabled(false); }
            };
            connect(capacity,&QSpinBox::valueChanged,this,preview);
            connect(apply,&QPushButton::clicked,this,[=]{
                auto change = service;
                change.capacity = capacity->value();
                confirm("Increase capacity?",QString("%1 will have %2 seats. Eligible groups will be booked immediately.")
                        .arg(qs(service.number)).arg(change.capacity),"Save capacity",[=]{
                    desk_.schedule(change,now_());
                    reportShift_ = service.id;
                    showPage(Page::Dashboard,"Capacity updated for "+qs(service.number)+".");
                });
            });
            controls->addWidget(label("Seats","caption")); controls->addWidget(capacity,1); controls->addWidget(apply);
            segments->addLayout(controls);
            segments->addWidget(forecast);
            preview();
        }
        auto* manage = button("View service","secondary","openService");
        connect(manage,&QPushButton::clicked,this,[=]{
            shiftDay_ = reportDay_; shiftFilter_ = qs(service.number); showPage(Page::Shifts);
        });
        segments->addStretch();
        segments->addWidget(manage);
        split->addWidget(services,1); split->addWidget(detail,1);
        body_->addLayout(split);
    }
    if (store_) {
        auto* path = label("Data folder    "+store_->path(),"muted");
        path->setWordWrap(true);
        path->setTextInteractionFlags(Qt::TextSelectableByMouse);
        body_->addWidget(path);
    }
}
} // namespace ui
