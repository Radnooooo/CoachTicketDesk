// Keep account administration and practice sessions separate from passenger sales.
#include "ui.hpp"
#include <QCheckBox>
#include <algorithm>
#include <QHeaderView>
#include <QApplication>
#include <QFileDialog>
#include <QSaveFile>
#include <QFile>
#include <QMessageBox>
#include <QFileInfo>

namespace ui {
namespace {
QLineEdit* passwordBox(const QString& id) {
    auto* p=new QLineEdit;
    p->setObjectName(id);
    p->setEchoMode(QLineEdit::Password);
    p->setMaxLength(128);
    return p;
}
}
std::optional<Session> signIn(Accounts& accounts) {
    std::optional<Session> result;
    QDialog dialog;
    dialog.setWindowTitle("Coach Ticket Desk");
    dialog.setObjectName("welcome");
    dialog.resize(868,568);
    auto* layout=row(&dialog,0,0);
    auto* intro=new QFrame; intro->setObjectName("welcomeRail");
    auto* brand=column(intro,32,12);
    brand->addSpacing(10);
    auto* mark=label(""); mark->setPixmap(icon("bus","#94edd3").pixmap(40,40));
    brand->addWidget(mark);
    brand->addWidget(label("Coach","wordmark"));
    brand->addWidget(label("T I C K E T   D E S K","railText"));
    brand->addStretch();
    auto* art=landscape();
    brand->addWidget(art);
    brand->addSpacing(14);
    brand->addWidget(label("One station. Every journey.","introTitle"));
    auto* caption=label("Timetables, ticket sales and service changes in one local workspace.","railText");
    caption->setWordWrap(true); brand->addWidget(caption);
    brand->addSpacing(16);
    layout->addWidget(intro,9);
    auto* right=new QWidget;
    auto* form=column(right,32,13); layout->addWidget(right,11);
    form->addStretch();
    const bool bootstrap=accounts.empty();
    auto* heading=label(bootstrap?"Set up this desk":"Welcome back","title"); form->addWidget(heading);
    auto* hint=label(bootstrap?"Create the manager account for this device. Existing station records will be kept.":
                     "Sign in with your local account.","muted");
    hint->setWordWrap(true);form->addWidget(hint);
    auto* name=new QLineEdit;name->setMaxLength(32);name->setObjectName("username");
    auto* password=passwordBox("password");auto* repeat=passwordBox("repeat");
    auto* twice=field("Repeat passphrase",repeat);
    form->addWidget(field("Username",name));
    form->addWidget(field("Passphrase",password));
    form->addWidget(twice);twice->setVisible(bootstrap);
    if (bootstrap) password->setPlaceholderText("At least 10 characters");
    auto* error=label({},"error");error->hide();error->setWordWrap(true);form->addWidget(error);
    auto* enter=button(bootstrap?"Create manager account":"Sign in","primary","enter");
    enter->setDefault(true);enter->setMinimumHeight(44);form->addWidget(enter);
    bool registration=false;
    if (!bootstrap) {
        auto* registerLink=button("Create a passenger account","link","register");
        registerLink->setAutoDefault(false);form->addWidget(registerLink);
        QObject::connect(registerLink,&QPushButton::clicked,&dialog,[&registration,registerLink,twice,hint,heading,enter,password,repeat,error]{
            registration=!registration;
            twice->setVisible(registration);
            repeat->clear();password->clear();error->hide();
            password->setPlaceholderText(registration?"At least 10 characters":"");
            heading->setText(registration?"Passenger account":"Welcome back");
            hint->setText(registration?"View your own tickets on this device.":"Sign in with your local account.");
            enter->setText(registration?"Create account":"Sign in");
            registerLink->setText(registration?"Back to sign in":"Create a passenger account");
        });
    }
    auto* practice=row(nullptr,0,8);
    auto* role=combo({"Ticket agent","Manager","Passenger"});role->setObjectName("practiceRole");
    auto* tryIt=button("Open practice desk","secondary","practice");tryIt->setAutoDefault(false);
    form->addSpacing(6);form->addWidget(label("Practice with temporary data","caption"));
    practice->addWidget(role,1);practice->addWidget(tryIt);form->addLayout(practice);
    form->addStretch();
    QObject::connect(tryIt,&QPushButton::clicked,&dialog,[&]{
        const auto type=role->currentIndex()==0?Role::Clerk:role->currentIndex()==1?Role::Manager:Role::Passenger;
        result=Session{type,type==Role::Manager?"Casey":type==Role::Clerk?"Morgan":"Alex",true};
        dialog.accept();
    });
    QObject::connect(enter,&QPushButton::clicked,&dialog,[&]{
        try {
            const auto key=password->text();
            if (bootstrap || registration) require(key==repeat->text(),"The passphrases do not match.");
            result=bootstrap?accounts.setup(name->text(),key):
                   registration?accounts.registerPassenger(name->text(),key):accounts.login(name->text(),key);
            dialog.accept();
        } catch(const Error& e) {
            error->setText(QString::fromUtf8(e.what()));error->show();password->clear();repeat->clear();
            password->setFocus();
        }
    });
    dialog.exec();
    return result;
}

void Window::settings() {
    header("Settings","Account, workspace and local station files.");
    auto* account=panel();
    auto* userLine=row(account,18);
    userLine->addWidget(label(qs(user().user),"heading"));
    userLine->addWidget(tag(roleTitle(user().role))); userLine->addStretch();
    body_->addWidget(account);
    if (user().practice || !accounts_) {
        body_->addWidget(label("Practice data is discarded when you sign out. No changes reach the local station.","muted"));
        return;
    }
    auto* change=button("Change passphrase","secondary","changePass");
    userLine->addWidget(change);
    connect(change,&QPushButton::clicked,this,[this] {
        auto* current=passwordBox("currentPass");
        auto* next=passwordBox("newPass");
        auto* repeat=passwordBox("confirmPass");
        formDialog(this,"Change passphrase","Save change",[&](QVBoxLayout* v) {
            v->addWidget(field("Current passphrase",current));
            v->addWidget(field("New passphrase · 10 characters or more",next));
            v->addWidget(field("Repeat new passphrase",repeat));
        },[&]{
            require(next->text()==repeat->text(),"The passphrases do not match.");
            accounts_->change(user(),current->text(),next->text());
            showPage(Page::Settings,"Passphrase updated.");
        });
    });
    if (!user().manager()) return;
    auto* title=row();
    title->addWidget(label("Local accounts","heading"));title->addStretch();
    auto* add=button("Add account","primary","addUser");title->addWidget(add);body_->addLayout(title);
    connect(add,&QPushButton::clicked,this,[this] {
        auto* name=new QLineEdit;
        auto* secret=passwordBox("newPass");
        auto* role=combo({"Passenger","Ticket agent","Manager"});
        name->setObjectName("newUser");name->setMaxLength(32);role->setObjectName("newRole");role->setCurrentIndex(1);
        formDialog(this,"New account","Create account",[&](QVBoxLayout* v) {
            v->addWidget(field("Username",name));v->addWidget(field("Workspace",role));
            v->addWidget(field("Initial passphrase · 10 characters or more",secret));
        },[&]{
            accounts_->add(user(),name->text(),Role(role->currentIndex()),secret->text());
            showPage(Page::Settings,"Account created.");
        });
    });
    const auto users=accounts_->list(user());
    auto* list=table({"Username","Workspace","Access","Status","Passphrase"},int(users.size()),0);
    list->horizontalHeader()->setSectionResizeMode(4,QHeaderView::Fixed);
    list->setColumnWidth(4,142);
    list->setMinimumHeight(210);body_->addWidget(list);
    int i=0;
    for(const auto& entry:users) {
        cells(list,i,{entry.name,roleTitle(entry.role),entry.enabled?"Active":"Disabled"});
        if (entry.name!=qs(user().user)) {
            auto* toggle=button(entry.enabled?"Disable":"Enable","compact");
            connect(toggle,&QPushButton::clicked,this,[this,entry]{
                confirm("Change access",entry.name+"   ·   "+roleTitle(entry.role),entry.enabled?"Disable":"Enable",[this,entry]{
                    accounts_->enable(user(),entry.name,!entry.enabled);showPage(Page::Settings,"Access updated.");
                });
            });
            list->setCellWidget(i,3,toggle);
            auto* reset=button("Reset","compact","reset_"+entry.name);
            list->setCellWidget(i,4,reset);
            connect(reset,&QPushButton::clicked,this,[this,entry]{
                auto* key=passwordBox("resetPass");
                auto* again=passwordBox("resetRepeat");
                auto* consent=new QCheckBox("Invalidate the current passphrase for "+entry.name);
                consent->setObjectName("resetConsent");
                formDialog(this,"Reset passphrase","Reset",[&](QVBoxLayout* v){
                    v->addWidget(field("New passphrase · at least 10 characters",key));
                    v->addWidget(field("Repeat passphrase",again));v->addWidget(consent);
                },[&]{
                    require(consent->isChecked() && key->text()==again->text(),"Match the two entries and confirm the reset.");
                    accounts_->reset(user(),entry.name,key->text());
                    showPage(Page::Settings,"Passphrase replaced. Existing access settings were kept.");
                });
            });
        }
        ++i;
    }
    const auto events=accounts_->resetHistory(user());
    if(!events.isEmpty()) {
        auto* latest=label("Last reset    "+events.front(),"muted");
        latest->setToolTip(events.mid(0,10).join("\n"));latest->setWordWrap(true);body_->addWidget(latest);
    }
    if (!store_) return;
    auto* storage=panel();auto* s=column(storage,18);
    auto* h=row();h->addWidget(label("Station data","heading"));h->addStretch();
    auto* backup=button("Save backup","secondary","backup");
    auto* restore=button("Restore backup","secondary","restore");
    h->addWidget(backup);h->addWidget(restore);s->addLayout(h);
    connect(restore,&QPushButton::clicked,this,[this]{restoreDialog();});
    auto* path=label(store_->path(),"muted");path->setWordWrap(true);path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    s->addWidget(path);body_->addWidget(storage);
    connect(backup,&QPushButton::clicked,this,[this]{
        const auto path=QFileDialog::getSaveFileName(this,"Back up station records",
               "station-"+dateOf(now_()).toString(Qt::ISODate)+".json","Station backup (*.json)");
        if(path.isEmpty())return;
        try {
            require(path.endsWith(".json",Qt::CaseInsensitive) && QFileInfo(path).absoluteDir().canonicalPath()!=QDir(store_->path()).canonicalPath(),
                    "Choose a JSON file outside the station data folder.");
            QSaveFile file(path);
            const auto bytes=encode(data());
            require(file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size() && file.commit(),"Unable to write a backup.");
            showPage(Page::Settings,"Station records backed up. Accounts are separate.");
        } catch(const Error& e){ notifyError(e); }
    });
}
void Window::restoreDialog() {
    auto* path=new QLineEdit;
    path->setObjectName("restoreFile");path->setMinimumWidth(365);path->setPlaceholderText("Station JSON file");
    auto* browse=button("Browse","secondary","pickBackup");
    auto* preview=button("Check backup","secondary","checkBackup");
    auto* summary=label("Choose a backup from this station.","muted");
    summary->setObjectName("restorePreview");summary->setWordWrap(true);summary->setMaximumWidth(475);
    auto* consent=new QCheckBox("Replace station records and keep the previous snapshot");
    consent->setObjectName("restoreConsent");consent->setEnabled(false);
    std::optional<State> candidate;
    formDialog(this,"Restore station records","Restore",[&](QVBoxLayout* v){
        auto* files=row();files->addWidget(path);files->addWidget(browse);v->addLayout(files);
        v->addWidget(preview);v->addWidget(summary);
        auto* warning=label("Tickets issued after the backup may become invalid. Accounts and passphrases will stay unchanged.","callout");
        warning->setWordWrap(true);warning->setMaximumWidth(478);v->addWidget(warning);v->addWidget(consent);
        connect(browse,&QPushButton::clicked,path,[&]{
            const auto file=QFileDialog::getOpenFileName(this,"Select backup",{},"Station backup (*.json)");
            if(!file.isEmpty())path->setText(file);
        });
        connect(path,&QLineEdit::textChanged,path,[&]{
            candidate.reset();consent->setChecked(false);consent->setEnabled(false);summary->setText("Check the selected file.");
        });
        connect(preview,&QPushButton::clicked,path,[&]{
            consent->setChecked(false);consent->setEnabled(false);candidate.reset();
            try {
                auto data=store_->inspectBackup(path->text().trimmed());
                const auto profiles=accounts_->list(user());
                for(const auto& o:data.orders)if(!o.owner.empty()) {
                    require(std::any_of(profiles.begin(),profiles.end(),[&](const auto& p){
                        return p.role==Role::Passenger && p.name==qs(o.owner);
                    }),"A passenger account is missing on this desk.");
                }
                summary->setText(QString("%1 stations   ·   %2 services   ·   %3 bookings").arg(data.stations.size())
                                 .arg(data.shifts.size()).arg(data.orders.size()));
                candidate=std::move(data);consent->setEnabled(true);
            }catch(const std::exception& e){summary->setText(QString::fromUtf8(e.what()));}
        });
    },[&]{
        require(candidate.has_value() && consent->isChecked(),"Check the file and confirm the replacement.");
        // Commit the exact bytes reviewed, even if the external file changed meanwhile.
        desk_.restore(*candidate,now_());
        selectedOrder_=reportShift_=gateShift_=0;
        query_.from=data().stations.empty()?"":data().stations[0];
        query_.to=data().stations.size()>1?data().stations[1]:"";
        trip_.clear();recent_.clear();scanResult_.clear();editing_.clear();
        showPage(Page::Settings,"Station data restored. The previous records are in previous.json.");
    });
}
} // namespace ui
