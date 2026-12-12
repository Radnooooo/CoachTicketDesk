#include "ui.hpp"
#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

int main(int argc, char** argv) {
    QApplication app(argc,argv);
    QApplication::setApplicationName("CoachTicketDesk");
    QApplication::setOrganizationName("Coach");
    app.setStyleSheet(ui::theme());
    QApplication::setWindowIcon(QIcon(":/resources/coach.png"));
    const bool smoke = app.arguments().contains("--smoke");
    try {
        std::unique_ptr<QTemporaryDir> temp;
        if (smoke) {
            temp = std::make_unique<QTemporaryDir>();
            coach::require(temp->isValid(),"Temporary directory unavailable.");
        }
        const auto base = smoke ? temp->path() : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        coach::require(!base.isEmpty(),"Unable to locate the application data folder.");
        coach::Storage store(QDir(base).filePath("data"));
        coach::State state;
        try { state = store.load(QDate::currentDate()); }
        catch (const coach::Error&) {
            if (smoke || !store.canRecover()) throw;
            if (QMessageBox::question(nullptr,"Recover station data",
                "The current data file is missing or damaged. Restore the previous snapshot? "
                "The damaged file will be kept. Your latest change may be lost.",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return 1;
            state = store.recover();
        }
        coach::Desk desk(std::move(state),[&](const coach::State& next){store.save(next);});
        ui::Window window(desk,coach::clockNow,&store);
        window.show();
        if (smoke) QTimer::singleShot(350,&app,[&]{
            app.exit(window.isVisible() && !window.grab().isNull() && window.findChild<QPushButton*>("choose") ? 0 : 2);
        });
        return app.exec();
    } catch(const std::exception& e) {
        if (smoke) std::cerr << e.what() << '\n';
        else QMessageBox::critical(nullptr,"Cannot start CoachTicketDesk",QString::fromUtf8(e.what()));
        return 1;
    }
}
