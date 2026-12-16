// Coordinate role-aware navigation, unsaved inputs and minute-boundary refreshes.
#include "ui.hpp"
#include <QMessageBox>
#include <QScrollBar>
#include <QTimer>
#include <QShortcut>
#include <QStyle>
#include <QApplication>

namespace ui {
Window::Window(Desk& desk, std::function<Minute()> now, Storage* store, Accounts* accounts)
    : desk_(desk), now_(std::move(now)), store_(store), accounts_(accounts) {
    setWindowTitle("Coach Ticket Desk   /   "+roleTitle(user().role));
    setMinimumSize(960,640);
    resize(1240,824);
    auto* root = new QWidget;
    setCentralWidget(root);
    shell_ = row(root,0,0);
    scroll_ = new QScrollArea;
    scroll_->setObjectName("pageScroll");
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    shell_->addWidget(scroll_,1);
    const auto today = dateOf(now_());
    shiftDay_ = today;
    reportDay_ = shiftDay_;gateDay_=today;historyDay_=today;
    if(user().practice)for(const auto& s:data().shifts)if(s.number=="D01") {
        gateShift_=s.id;gateDay_=dateOf(s.expected());
    }
    desk_.expire(now_());
    const auto& names = data().stations;
    query_ = {names.size() > 0 ? names[0] : "", names.size() > 1 ? names[1] : "",
              at(shiftDay_),at(shiftDay_.addDays(1)),1,Sort::Earliest};
    clock_.setObjectName("stationClock");
    clock_.setParent(this);
    clock_.start(1000);
    connect(&clock_,&QTimer::timeout,this,[this,last=now_()]() mutable {
        if(last==now_() || QApplication::activeModalWidget())return;
        last=now_();
        try {
            if(desk_.expire(last) && page_!=Page::Seats && page_!=Page::Settings) {
                const bool expired=page_==Page::Review && data().order(selectedOrder_).status!=Status::Pending;
                showPage(expired?Page::Search:page_,expired?"Your hold expired. Seats were released.":"");
            }
        } catch(const Error& e){notifyError(e);}
    });
    auto shortcut=[&](const QKeySequence& key,Page page){
        auto* action=new QShortcut(key,this);
        connect(action,&QShortcut::activated,this,[=]{if(allowed(page))navigate(page);});
    };
    shortcut(QKeySequence::Find,Page::Search);
    shortcut(QKeySequence("Ctrl+J"),user().staff()?Page::Orders:Page::Bookings);
    shortcut(QKeySequence("Ctrl+,"),Page::Settings);
    auto* sale=new QShortcut(QKeySequence::New,this);
    connect(sale,&QShortcut::activated,this,[this]{ if(canLeave())newSale(); });
    showPage(user().staff()?Page::Today:Page::Search);
}
void Window::onDeparture(QWidget* scope, Minute when, Action expire) {
    // Refresh the affected controls in place. Rebuilding the page would erase user input.
    connect(&clock_,&QTimer::timeout,scope,[this,when,expire=std::move(expire),expired=false]() mutable {
        if (!expired && now_()>=when) { expired=true; expire(); }
    });
}
bool Window::allowed(Page to) const {
    switch(to) {
    case Page::Search: case Page::Settings: case Page::Shifts:return true;
    case Page::Seats:return !trip_.empty();
    case Page::Review:return selectedOrder_>0 && desk_.view(selectedOrder_).status==Status::Pending;
    case Page::Gate: case Page::History:return user().staff();
    case Page::Bookings: case Page::Queue:return !user().staff();
    case Page::Today: case Page::Orders: case Page::Standby:return user().staff();
    default:return user().manager();
    }
}
bool Window::canLeave() {
    if (!dirty_)return true;
    if (QMessageBox::question(this,"Leave checkout?","Discard this unfinished booking?",
          QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Discard)return false;
    dirty_=false;
    return true;
}
void Window::closeEvent(QCloseEvent* event) {
    if (canLeave())event->accept();
    else { signedOut_=false;event->ignore(); }
}
void Window::navigate(Page page) {
    if (!allowed(page) || !canLeave())return;
    if(page==Page::Orders || page==Page::Standby || page==Page::Bookings || page==Page::Queue) {
        selectedOrder_=0;
        if(page!=page_) { orderFilter_.clear();unresolvedOnly_=false;orderStatus_=0;orderDay_=QDate();routeFilter_.clear(); }
    }
    showPage(page);
}
void Window::newSale() {
    passenger_.clear();trip_.clear();dirty_=false;
    outwardLegs_=0;returnSearch_=false;returnDay_=QDate();
    query_.party=1;
    query_.earliest=at(dateOf(now_()));
    query_.until=query_.earliest+day;
    preference_=Preference::Together;
    showPage(Page::Search);
}
void Window::nav() {
    if(side_) {
        for(auto* b:side_->findChildren<QPushButton*>()) {
            if(!b->property("destination").isValid())continue;
            const auto target=Page(b->property("destination").toInt());
            const bool active=page_==target || ((page_==Page::Seats || page_==Page::Review) && target==Page::Search);
            b->setProperty("kind",active?"active":"nav");
            b->style()->unpolish(b); b->style()->polish(b); b->update();
        }
        return;
    }
    side_ = new QFrame;
    side_->setMinimumWidth(196);
    side_->setObjectName("rail");
    auto* v=column(side_,12,3);
    v->setContentsMargins(12,14,12,8);
    auto* brand=row(nullptr,0,8);
    brand->addSpacing(4);
    auto* logo=label("");
    logo->setPixmap(icon("bus","#90ead1").pixmap(34,34));
    brand->addWidget(logo);brand->addWidget(label("Coach","brand"));brand->addStretch();
    v->addLayout(brand);
    auto* descriptor=label(user().practice?"PRACTICE  /  OFFLINE":"LOCAL   /   OFFLINE","section");
    descriptor->setIndent(8);v->addWidget(descriptor);v->addSpacing(6);
    auto section=[&](QString name){
        v->addSpacing(11);
        auto* title=label(name,"section");title->setIndent(8);v->addWidget(title);v->addSpacing(1);
    };
    auto link=[&](Page to,QString symbol,QString name,QString id){
        if(!allowed(to))return;
        auto* b=button("  "+name,page_==to?"active":"nav",id);
        b->setIcon(icon(symbol,"#b9dfd9"));b->setIconSize({18,18});
        b->setProperty("destination",int(to));b->setAccessibleName(name);
        connect(b,&QPushButton::clicked,this,[=]{ navigate(to); });v->addWidget(b);
    };
    section(user().staff()?"TICKET DESK":"TRAVEL");
    link(Page::Today,"dash","Today","navToday");
    link(Page::Search,"search",user().staff()?"Sell tickets":"Find a journey","navSearch");
    if(!user().manager())link(Page::Shifts,"bus","Timetable","navShifts");
    link(Page::Bookings,"ticket","My tickets","navBookings");
    link(Page::Queue,"clock","Waiting list","navQueue");
    link(Page::Orders,"ticket","Bookings","navOrders");
    link(Page::Standby,"clock","Waiting list","navStandby");
    link(Page::Gate,"check","Check-in","navGate");
    link(Page::History,"history","Activity","navHistory");
    if(user().manager()){
        section("MANAGEMENT");
        link(Page::Dashboard,"chart","Reports","navAdmin");
        link(Page::Shifts,"bus","Services","navShifts");
        link(Page::Stations,"station","Stations","navStations");
        link(Page::Routes,"route","Routes","navRoutes");
    }
    v->addStretch();
    link(Page::Settings,"settings","Settings","navSettings");
    auto* who=label(qs(user().user),"railName");who->setIndent(9);
    who->setText(who->fontMetrics().elidedText(who->text(),Qt::ElideRight,146));
    auto* role=label(roleTitle(user().role),"railText");role->setIndent(9);
    v->addSpacing(6);v->addWidget(who);v->addWidget(role);
    auto* leave=button(user().practice?"  Exit practice":"  Sign out","nav","signOut");
    leave->setIcon(icon("logout","#b9dfd9"));v->addWidget(leave);
    connect(leave,&QPushButton::clicked,this,[this]{ signedOut_=true; close(); });
    // The sign-out button remains reachable on smaller or scaled displays.
    auto* rail=new QScrollArea;
    rail->setWidgetResizable(true);
    rail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rail->setFixedWidth(210);
    rail->setWidget(side_);
    shell_->insertWidget(0,rail);
}
void Window::showPage(Page page, const QString& message) {
    require(allowed(page),"This workspace is unavailable for your role.");
    const auto restore=page_==page ? scroll_->verticalScrollBar()->value():0;
    if(page!=Page::Seats)dirty_=false;
    page_ = page;
    nav();
    if (auto* old = scroll_->takeWidget()) { old->hide(); old->deleteLater(); }
    auto* canvas = new QWidget;
    canvas->setObjectName("canvas");
    body_ = column(canvas,0,14);
    body_->setContentsMargins(23,18,23,26);
    if (store_ && !store_->warning().isEmpty()) {
        auto* l = label(store_->warning(),"error"); l->setWordWrap(true); body_->addWidget(l);
    }
    if (!message.isEmpty()) {
        auto* l = label(message,"success");
        QTimer::singleShot(6500,l,[l]{ l->hide(); });
        l->setWordWrap(true);
        body_->addWidget(l);
    }
    switch (page) {
    case Page::Today: today(); break;
    case Page::Review: review(); break;
    case Page::Gate: gate(); break;
    case Page::History: history(); break;
    case Page::Settings: settings(); break;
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
    scroll_->verticalScrollBar()->setValue(restore);
    if(restore)QTimer::singleShot(0,canvas,[this,restore]{scroll_->verticalScrollBar()->setValue(restore);});
}
QWidget* Window::steps(int current) {
    auto* host=new QWidget;
    auto* line=row(host,0,5);
    const QStringList labels{"Journey","Seats","Review","Tickets"};
    for(int i=1;i<=4;++i) {
        auto* step=tag((i<current?QString("✓"):QString::number(i))+"  "+labels[i-1],
                       i==current?"currentStep":i<current?"mint":"slate");
        line->addWidget(step);
    }
    return host;
}
void Window::header(const QString& title, const QString& subtitle) {
    auto* h = row();
    auto* v = column(nullptr,0,6);
    if (page_==Page::Search && !user().staff()) v->addStretch();
    v->addWidget(label(title,"title"));
    auto* sub = label(subtitle,"muted");
    sub->setWordWrap(true);
    v->addWidget(sub);
    if (page_==Page::Search && !user().staff()) v->addStretch();
    h->addLayout(v,1);
    if (page_ == Page::Search && !user().staff()) h->addWidget(landscape(),1);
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
