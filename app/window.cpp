#include "ui.hpp"
#include <QMessageBox>
#include <QScrollBar>
#include <QTimer>

namespace ui {
Window::Window(Desk& desk, std::function<Minute()> now, Storage* store)
    : desk_(desk), now_(std::move(now)), store_(store) {
    setWindowTitle("CoachTicketDesk");
    setMinimumSize(960,640);
    resize(1240,824);
    auto* root = new QWidget;
    setCentralWidget(root);
    shell_ = row(root,0,0);
    scroll_ = new QScrollArea;
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    shell_->addWidget(scroll_,1);
    const auto today = dateOf(now_());
    shiftDay_ = today.addDays(1);
    reportDay_ = shiftDay_;
    const auto& names = data().stations;
    query_ = {names.size() > 0 ? names[0] : "", names.size() > 1 ? names[1] : "",
              at(shiftDay_),at(shiftDay_.addDays(1)),1,Sort::Earliest};
    clock_.setObjectName("stationClock");
    clock_.setParent(this);
    clock_.start(1000);
    showPage(Page::Search);
}
void Window::onDeparture(QWidget* scope, Minute when, Action expire) {
    // Refresh the affected controls in place. Rebuilding the page would erase user input.
    connect(&clock_,&QTimer::timeout,scope,[this,when,expire=std::move(expire),expired=false]() mutable {
        if (!expired && now_()>=when) { expired=true; expire(); }
    });
}
void Window::nav() {
    if (side_) { shell_->removeWidget(side_); side_->hide(); side_->deleteLater(); }
    side_ = new QFrame;
    side_->setFixedWidth(203);
    side_->setObjectName("rail");
    auto* v = column(side_,15,6);
    v->setContentsMargins(14,27,14,22);
    auto* brand = row();
    brand->addSpacing(5);
    auto* logo = label("");
    logo->setPixmap(icon("bus","#7ee2c3").pixmap(35,35));
    brand->addWidget(logo);
    brand->addWidget(label("Coach","brand"));
    brand->addStretch();
    v->addLayout(brand);
    auto section = [&](QString name){
        v->addSpacing(27);
        auto* title = label(name,"section");
        title->setIndent(12);
        v->addWidget(title);
        v->addSpacing(3);
    };
    auto link = [&](Page to, QString symbol, QString name, QString id){
        const bool active = page_ == to || (to == Page::Search && page_ == Page::Seats);
        auto* b = button("  " + name,active ? "active":"nav",id);
        b->setIcon(icon(symbol,active ? "#8ce9c9" : "#bbd6d3"));
        b->setIconSize({20,20});
        b->setAccessibleName(name);
        connect(b,&QPushButton::clicked,this,[=]{ showPage(to); });
        v->addWidget(b);
    };
    section("PASSENGER");
    link(Page::Search,"search","Find a journey","navSearch");
    link(Page::Bookings,"ticket","My bookings","navBookings");
    link(Page::Queue,"clock","Waiting list","navQueue");
    section("OPERATIONS");
    link(Page::Dashboard,"dash","Overview","navAdmin");
    link(Page::Shifts,"bus","Services","navShifts");
    link(Page::Stations,"station","Stations","navStations");
    link(Page::Routes,"route","Routes","navRoutes");
    link(Page::Orders,"ticket","All bookings","navOrders");
    link(Page::Standby,"clock","Manage queue","navStandby");
    v->addStretch();
    auto* footer = label("   Local ticket desk","railText");
    if (store_) footer->setToolTip(store_->path());
    v->addWidget(footer);
    shell_->insertWidget(0,side_);
}
void Window::showPage(Page page, const QString& message) {
    page_ = page;
    nav();
    if (auto* old = scroll_->takeWidget()) { old->hide(); old->deleteLater(); }
    auto* canvas = new QWidget;
    canvas->setObjectName("canvas");
    body_ = column(canvas,0,16);
    body_->setContentsMargins(23,18,23,26);
    if (store_ && !store_->warning().isEmpty()) {
        auto* l = label(store_->warning(),"error"); l->setWordWrap(true); body_->addWidget(l);
    }
    if (!message.isEmpty()) {
        auto* l = label(message,"success");
        l->setWordWrap(true);
        body_->addWidget(l);
    }
    switch (page) {
    case Page::Search: searchPage(); break;
    case Page::Seats: checkout(); break;
    case Page::Bookings: case Page::Orders: case Page::Queue: case Page::Standby:
        orders(page == Page::Queue || page == Page::Standby, page == Page::Orders || page == Page::Standby); break;
    case Page::Dashboard: dashboard(); break;
    case Page::Shifts: shifts(); break;
    case Page::Stations: manageStations(); break;
    case Page::Routes: manageRoutes(); break;
    }
    body_->addStretch();
    scroll_->setWidget(canvas);
    scroll_->verticalScrollBar()->setValue(0);
}
void Window::header(const QString& title, const QString& subtitle) {
    auto* h = row();
    auto* v = column(nullptr,0,6);
    if (page_==Page::Search) v->addStretch();
    v->addWidget(label(title,"title"));
    auto* sub = label(subtitle,"muted");
    sub->setWordWrap(true);
    v->addWidget(sub);
    if (page_==Page::Search) v->addStretch();
    h->addLayout(v,1);
    if (page_ == Page::Search) h->addWidget(landscape(),1);
    body_->addLayout(h);
}
void Window::notifyError(const std::exception& e) {
    QMessageBox box(QMessageBox::Warning,"Check your details",QString::fromUtf8(e.what()),QMessageBox::Ok,this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}
void Window::confirm(const QString& title, const QString& text, const QString& action, Action run) {
    formDialog(this,title,action,[=](QVBoxLayout* v){
        auto* l = label(text);
        l->setWordWrap(true);
        l->setFixedWidth(450);
        l->setMinimumHeight(l->heightForWidth(450)+8);
        v->addWidget(l);
    },run);
}
} // namespace ui
