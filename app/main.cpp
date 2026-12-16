// Select the data directory, establish a session and isolate demonstration data.
#include "ui.hpp"
#include "snapshot.hpp"
#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>
#include <iostream>
#ifdef Q_OS_MACOS
#include "macplugins.hpp"
#endif

int main(int argc, char** argv) {
    const bool smoke = std::any_of(argv + 1, argv + argc, [](const char* arg) {
        return qstrcmp(arg, "--smoke") == 0;
    });
#ifdef Q_OS_MACOS
    // Keep the private plugin directory alive until after QApplication shuts down.
    std::optional<QTemporaryDir> macPlugins;
    if (!prepareMacPlugins(macPlugins)) {
        std::cerr << "Cannot prepare the bundled Qt plugins. Extract a fresh copy of CoachTicketDesk.\n";
        if (!smoke) showMacPluginError();
        return 1;
    }
#endif
    QApplication app(argc,argv);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
    app.setApplicationName("CoachTicketDesk");
    app.setOrganizationName("Coach");
    app.setApplicationVersion(COACH_VERSION);
    app.setStyleSheet(ui::theme());
    app.setWindowIcon(QIcon(":/resources/coach.png"));
    try {
        std::unique_ptr<QTemporaryDir> temp;
        if (smoke) {
            temp=std::make_unique<QTemporaryDir>();
            coach::require(temp->isValid(),"Temporary directory unavailable.");
        }
        const auto base=smoke?temp->path():QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        coach::require(!base.isEmpty(),"Unable to locate the application data folder.");
        // Keep the installed desktop profile unless a portable desk was requested.
        auto folder=QDir(base).filePath("data");
        const auto index=app.arguments().indexOf("--data-dir");
        if (!smoke && index>=0) {
            folder=app.arguments().value(index+1);
            coach::require(!folder.trimmed().isEmpty() && !folder.startsWith("--"),
                           "Use --data-dir followed by a directory.");
        }
        coach::Storage store(folder);
        coach::Accounts accounts(store.path());
        for (;;) {
            app.setQuitOnLastWindowClosed(false);
            auto session=smoke?std::optional<coach::Session>{{coach::Role::Manager,"smoke",true}}:ui::signIn(accounts);
            if (!session) return 0;
            coach::State state;
            if (session->practice) {
                const auto now=coach::clockNow();
                state=coach::practiceDesk(coach::sample(coach::dateOf(now)),now);
            } else {
                try { state=store.load(QDate::currentDate(),false); }
                catch(const coach::Error&) {
                    if(!store.canRecover())throw;
                    if(QMessageBox::question(nullptr,"Recover station data",
                       "The current data file is missing or damaged. Restore the previous snapshot? "
                       "The damaged file will be kept. Your latest change may be lost.",
                       QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return 1;
                    coach::require(session->manager(),"A manager must recover station data.");
                    state=store.recover();
                }
            }
            coach::Desk desk(std::move(state),[&](const coach::State& next){
                if(!session->practice)store.save(next);
            },*session);
            ui::Window window(desk,coach::clockNow,session->practice?nullptr:&store,session->practice?nullptr:&accounts);
            app.setQuitOnLastWindowClosed(true);
            window.show();
            if (smoke) QTimer::singleShot(350,&window,[&]{
                app.exit(window.isVisible() && !window.grab().isNull() && window.findChild<QPushButton*>("newSale") ? 0 : 2);
            });
            const int code=app.exec();
            if(smoke || !window.signedOut())return code;
        }
    } catch(const std::exception& e) {
        if(smoke)std::cerr<<e.what()<<'\n';
        else QMessageBox::critical(nullptr,"Cannot start CoachTicketDesk",QString::fromUtf8(e.what()));
        return 1;
    }
}
