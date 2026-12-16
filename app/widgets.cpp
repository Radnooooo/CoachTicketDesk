// Shared accessible forms, tables, calendar controls and visual states.
#include "ui.hpp"
#include <QApplication>
#include <algorithm>
#include <QHeaderView>
#include <QLocale>
#include <QStyleFactory>

namespace ui {
QLabel* label(const QString& text, const QString& role) {
    auto* w = new QLabel;
    w->setTextFormat(Qt::PlainText);
    w->setText(text);
    w->setObjectName(role);
    return w;
}
QLabel* tag(const QString& text, const QString& kind) {
    auto* w = label(text,kind);
    w->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
    return w;
}
QFrame* panel() {
    auto* w = new QFrame;
    w->setObjectName("panel");
    return w;
}
QPushButton* button(const QString& text, const QString& kind, const QString& id) {
    auto* w = new QPushButton(text);
    w->setProperty("kind",kind);
    w->setObjectName(id);
    w->setCursor(Qt::PointingHandCursor);
    w->setMinimumHeight(kind=="detail"?20:(kind=="nav" || kind=="active")?30:36);
    return w;
}
QVBoxLayout* column(QWidget* parent, int inset, int gap) {
    auto* v = new QVBoxLayout(parent);
    v->setContentsMargins(inset,inset,inset,inset);
    v->setSpacing(gap);
    return v;
}
QHBoxLayout* row(QWidget* parent, int inset, int gap) {
    auto* h = new QHBoxLayout(parent);
    h->setContentsMargins(inset,inset,inset,inset);
    h->setSpacing(gap);
    return h;
}
QWidget* field(const QString& caption, QWidget* input) {
    auto* w = new QWidget;
    auto* v = column(w,0,6);
    auto* l = label(caption,"caption");
    input->setAccessibleName(caption);
    l->setBuddy(input);
    v->addWidget(l);
    v->addWidget(input);
    return w;
}
QComboBox* combo(const QStringList& options, const QString& value) {
    auto* c = new QComboBox;
    c->addItems(options);
    if (!value.isEmpty()) c->setCurrentText(value);
    c->setMinimumHeight(40);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setMinimumContentsLength(5);
    return c;
}
QDateEdit* dateEdit(QDate value) {
    // The English timetable must not inherit the OS language on mixed-locale PCs.
    auto* date=new QDateEdit(value);
    date->setLocale(QLocale(QLocale::English,QLocale::UnitedKingdom));
    date->setDisplayFormat("ddd dd MMM yyyy");
    date->setCalendarPopup(true);
    return date;
}
QSpinBox* spin(int low, int high, int value) {
    auto* s = new QSpinBox;
    s->setRange(low,high);
    s->setValue(value);
    s->setMinimumHeight(40);
    return s;
}
QString money(std::int64_t pence) {
    return QString("£%1.%2").arg(pence/100).arg(pence%100,2,10,QChar('0'));
}
QString duration(Minute minutes) {
    if (minutes < 60) return QString("%1 min").arg(minutes);
    return QString("%1h %2m").arg(minutes/60).arg(minutes%60,2,10,QChar('0'));
}
QString timeText(Minute m) { return timeOf(m).toString("HH:mm"); }
QString dateText(Minute m) { return QLocale(QLocale::English).toString(dateOf(m),"ddd, d MMM yyyy"); }
QString ref(int id) { return QString("CT%1").arg(id,5,10,QChar('0')); }
QString seatsText(const Leg& l) {
    QStringList numbers;
    for (auto n : l.seats) numbers << QString::number(n);
    return numbers.join(", ");
}
QStringList stations(const State& s) {
    QStringList options;
    for (const auto& name : s.stations) options << qs(name);
    options.sort(Qt::CaseInsensitive);
    return options;
}
QString endpoints(const State& s, const Trip& t) {
    const auto& a = t.front();
    const auto& b = t.back();
    return qs(s.stops(a.shift)[a.from].station) + "  →  " + qs(s.stops(b.shift)[b.to].station);
}
void formDialog(QWidget* owner, const QString& title, const QString& action,
                const std::function<void(QVBoxLayout*)>& build, const Action& save) {
    QDialog dlg(owner);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(420);
    auto* v = column(&dlg,24,14);
    v->addWidget(label(title,"heading"));
    build(v);
    auto* error = label({},"error");
    error->setWordWrap(true);
    error->hide();
    v->addWidget(error);
    auto* h = row();
    const bool cancelShift = action=="Cancel service";
    auto* cancel = button(cancelShift?"Keep service":"Cancel","secondary","dismiss");
    auto* done = button(action,cancelShift?"destructive":"primary","accept");
    h->addStretch(); h->addWidget(cancel); h->addWidget(done);
    v->addLayout(h);
    QObject::connect(cancel,&QPushButton::clicked,&dlg,&QDialog::reject);
    QObject::connect(done,&QPushButton::clicked,&dlg,[&]{
        try { save(); dlg.accept(); }
        catch (const std::exception& e) { error->setText(QString::fromUtf8(e.what())); error->show(); }
    });
    // On small or virtual displays QDialog may cap its initial size below
    // its contents unless we apply the computed minimum after adding fields.
    dlg.ensurePolished();
    dlg.setMinimumWidth(std::max(420,v->minimumSize().width()));
    dlg.exec();
}
QTableWidget* table(const QStringList& headers, int rows, int stretch) {
    auto* t = new QTableWidget(rows,int(headers.size()));
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(52);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(stretch,QHeaderView::Stretch);
    t->horizontalHeader()->setMinimumSectionSize(76);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(false);
    t->setMinimumHeight(350);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    return t;
}
void cells(QTableWidget* t, int index, const QStringList& values) {
    for (int i = 0; i < values.size(); ++i) {
        auto* item = new QTableWidgetItem(values.at(i));
        item->setToolTip(values.at(i));
        t->setItem(index,i,item);
    }
}
QString theme() {
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QPalette palette = QApplication::style()->standardPalette();
    palette.setColor(QPalette::Window,QColor("#f5f7f7"));
    palette.setColor(QPalette::Base,Qt::white);
    palette.setColor(QPalette::Text,QColor("#183332"));
    palette.setColor(QPalette::WindowText,QColor("#183332"));
    palette.setColor(QPalette::ButtonText,QColor("#183332"));
    palette.setColor(QPalette::PlaceholderText,QColor("#576b73"));
    palette.setColor(QPalette::Highlight,QColor("#087768"));
    palette.setColor(QPalette::HighlightedText,Qt::white);
    QApplication::setPalette(palette);
    return R"(
    QWidget { font-size: 14px; color: #173535; }
    QMainWindow, QDialog, #canvas, QScrollArea { background: #f4f7f7; border: 0; }
    QLabel { background: transparent; border: none; }
    QLabel#title { font-size: 26px; font-weight: 700; color: #122f32; }
    QLabel#heading { font-size: 20px; font-weight: 650; }
    QLabel#strong { font-size: 15px; font-weight: 600; }
    QLabel#caption { color: #466164; font-weight: 600; font-size: 13px; }
    QLabel#muted { color: #455f64; font-size: 13px; }
    QLabel#time { font-size: 24px; font-weight: 650; }
    QLabel#price { font-size: 21px; font-weight: 700; }
    QLabel#mint, QLabel#amber, QLabel#slate { border-radius: 6px; font-size: 12px; font-weight: 600; padding: 4px 8px; }
    QLabel#currentStep {color:white;background:#08685e;font-size:12px;font-weight:600;padding:4px 8px;border-radius:6px;}
    QLabel#mint { color: #00634e; background: #d9f4e9; }
    QLabel#amber { color: #88500d; background: #fff0cf; }
    QLabel#slate { color: #476068; background: #edf2f4; }
    QLabel#success, QLabel#error { padding: 10px 14px; border-radius: 8px; color: #065848; background: #d6f3e5; }
    QLabel#error { background: #fce9e4; color: #943d2a; }
    #rail, #welcomeRail { background: #102f33; }
    #welcome { background:#ffffff; }
    #wordmark { font-size:42px; color:white; font-weight:700; }
    #introTitle { font-size:19px; color:white; font-weight:600; }
    #railName { color:#fff; font-size:14px; font-weight:650; }
    #railText { font-size:13px; }
    #deskMetrics {background:#ffffff;border:1px solid #d3e3e2;border-radius:12px;}
    #metricDivider {background:#d5e2e1;}
    #metric { font-size:25px; font-weight:700; color:#073d3e; }
    #eyebrow { color:#517373; font-size:11px; letter-spacing:1px; font-weight:650; }
    #coachCabin { background:#f6faf9; border:2px solid #c8dcd8; border-radius:23px; }
    #frontGlass { border-top:4px solid #99b9b6; color:#486662; padding-top:4px; font-size:11px; }
    QCheckBox { color:#244847; spacing:8px; min-height:30px; }
    QCheckBox::indicator { width:16px; height:16px; border:2px solid #72918e; border-radius:5px; background:white; }
    QCheckBox::indicator:checked { background:#087565; border-color:#087565; image:url(:/resources/check.xpm); }
    QCheckBox::indicator:hover, QCheckBox::indicator:focus { border-color:#0c61aa; }
    QCheckBox::indicator:disabled { border-color:#bfcfce; background:#e4ecec; }
    QFrame#orderCard { background:white; border:1px solid #d6e4e2; border-radius:12px; }
    #gateResult { background:#e6eff6; color:#274a68; padding:12px; border-radius:8px; }
    #gateResult[state="ok"] {background:#def3eb; color:#075349;}
    #gateResult[state="error"] {background:#fce9e4;color:#943d2a;}
    #separation, #callout, #riskBanner { background:#fff3dd; color:#814907; padding:9px; border-radius:6px; }
    #rule { background:#dce7e6; }
    QPushButton[kind="link"] { background:transparent; border:0; color:#087868; padding:0 6px; }
    QPushButton[kind="link"]:hover { background:#e3f4ee; }
    QPushButton[kind="nav"],QPushButton[kind="active"] { min-height:32px; }
    QTableView { background:white; color:#173535; border:1px solid #dee7e7; border-radius:8px; }
    QTableView::item { padding:3px; border-bottom:1px solid #e5edec; }
    QTableView::item:selected { background:#def3ea; color:#0c5147; }
    #brand { color: white; font-size: 24px; font-weight: bold; }
    #section { color: #a7c8c5; font-size: 11px; font-weight: 600; letter-spacing: 1px; }
    #railText { color: #b5cecb; font-size: 13px; }
    #panel { background: white; border: 1px solid #dee7e7; border-radius: 10px; }
    QPushButton { border: 1px solid #cadaDA; background: #fff; color: #18534f; padding: 0 14px;
                  font-size: 14px; font-weight: 600; border-radius: 8px; }
    QPushButton:hover { background: #edf8f4; border-color: #73b2a5; }
    QPushButton[kind="dateOff"] { background: transparent; border-color: #d5e0e1; color: #536d6d; font-size: 13px; }
    QPushButton[kind="dateOff"]:hover { background: #fdfefe; }
    QPushButton[kind="dateOn"] { background: #d5f0e6; border-color: #81c4b2; color: #045c51; font-size: 13px; }
    QPushButton[kind="primary"] { background: #087868; color: white; border: 1px solid #087868; }
    QPushButton[kind="primary"]:hover { background: #056556; }
    QPushButton[kind="destructive"] { background: #ab4031; color: white; border: 1px solid #8e2c21; }
    QPushButton[kind="destructive"]:hover { background: #8e2c21; }
    QPushButton[kind="danger"] { color: #a23728; border-color: #efcbc5; }
    QPushButton[kind="danger"]:hover { background: #fff1ed; }
    QPushButton[kind="nav"], QPushButton[kind="active"] { color: #c5d9d7; text-align: left; border: 0;
                  padding: 2px 13px; font-weight: 500; background: transparent; min-height: 29px; }
    QPushButton[kind="nav"]:hover { background: #214449; }
    QPushButton[kind="active"] { background: #275351; color: #fff; font-weight: 600; }
    QPushButton:disabled { color: #586e72; border-color: #e0e9e9; background: #eef3f3; }
    QPushButton:focus { border: 2px solid #df9239; }
    QLineEdit, QComboBox, QAbstractSpinBox { min-height: 38px; background: white; border: 1px solid #a9c0c0;
                  border-radius: 8px; padding: 0 9px; selection-background-color: #087868; }
    QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus { border: 1px solid #087868; }
    QComboBox::drop-down, QDateEdit::drop-down { border: 0px; width: 23px; subcontrol-position: center right; subcontrol-origin: border; }
    QComboBox::down-arrow, QDateEdit::down-arrow, QSpinBox::down-arrow, QTimeEdit::down-arrow {
        image: url(:/resources/down.xpm); width: 10px; height: 6px; }
    QTimeEdit::up-arrow, QSpinBox::up-arrow { image: url(:/resources/up.xpm); width: 10px; height: 6px; }
    QTimeEdit::up-button, QTimeEdit::down-button, QSpinBox::up-button, QSpinBox::down-button {
        border: none; width: 21px; }
    QPushButton[kind="compact"] { padding: 0 6px; font-size: 13px; }
    QAbstractItemView { background: white; color: #183332; selection-background-color: #d9f2ea; selection-color: #123331; }
    QTableWidget { background: white; border: 1px solid #dce7e6; border-radius: 9px; }
    QHeaderView::section { background: #e5eeed; border: none; color: #2a4d50; font-size: 13px; font-weight: 600; padding: 10px; }
    QTableWidget::item { border-bottom: 1px solid #eaf0ef; padding-left: 9px; padding-right: 9px; }
    QScrollBar:vertical { width: 10px; background: transparent; }
    QScrollBar::handle:vertical { background: #bbcdcc; border-radius: 4px; min-height: 28px; }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QPushButton[kind="seat"] { padding: 0; font-size:12px; background: #e2f5eb; color: #136654;
        border: 1px solid #acdcce; border-bottom: 4px solid #a0d1c0; border-radius: 9px; }
    QPushButton[kind="seat"]:checked, QLabel#selected { background: #087868; color: white;
        border: 1px solid #076154; border-radius: 7px; }
    QLabel#selected { font-size: 12px; font-weight: 600; padding: 4px 8px; }
    QPushButton[kind="seat"]:disabled { color: #778789; background: #e7ebee; border: 1px solid #e7ebee; }
    #rows { background: white; }
    QProgressBar { background: #e5edec; border: 0; border-radius: 4px; }
    QProgressBar::chunk { background: #15977f; border-radius: 4px; }
    QProgressBar[critical="true"]::chunk { background: #e19b42; }
    QLabel#highlight { color:#087365;font-weight:600;font-size:12px; }
    QLabel#limited { color:#994715;font-weight:600;font-size:12px; }
    QPushButton[kind="detail"] {padding:0 4px;border:0;min-height:20px;max-height:22px;font-size:12px;color:#087365;}
    QPushButton[manifestAction="true"] {font-size:13px; padding:0 6px;}
    QPushButton[kind="nav"]:focus, QPushButton[kind="active"]:focus {border:1px solid #8ce9d3;}
    QTabBar::tab {border:none;color:#355958;font-weight:600;background:#e8efef;padding:9px 12px;}
    QTabBar::tab:selected {border-bottom:3px solid #087868;color:#074d46;background:white;}
    QLineEdit:disabled, QAbstractSpinBox:disabled, QComboBox:disabled { color:#576d70; background:#e9efef; }
    QToolTip { background: #173939; color: white; padding: 5px; }
    )";
}
} // namespace ui
