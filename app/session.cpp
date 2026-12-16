// Keep account administration and practice sessions separate from passenger sales.
#include "ui.hpp"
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
    auto* list=table({"Username","Workspace","Access","Action"},int(users.size()),0);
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
        }
        ++i;
    }
    if (!store_) return;
    auto* storage=panel();auto* s=column(storage,18);
    auto* h=row();h->addWidget(label("Station data","heading"));h->addStretch();
    auto* backup=button("Save backup","secondary","backup");
    h->addWidget(backup);s->addLayout(h);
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
} // namespace ui
