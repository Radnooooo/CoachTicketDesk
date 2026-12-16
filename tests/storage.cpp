#include "accounts.hpp"
#include "../cli/storage.hpp"
#include <QJsonDocument>
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>

using namespace coach;
int main(int argc, char** argv) {
    QCoreApplication app(argc,argv);
    try {
        QTemporaryDir temp;
        require(temp.isValid(),"Temporary storage");
        const auto dir = temp.filePath("ticket 数据/data");
        require(QDir().mkpath(dir),"Home directory");
        Accounts users(dir);
        const auto manager=users.setup("Manager.01","test-passphrase-m");
        const auto passenger=users.registerPassenger("rider.one","test-passphrase-p");
        users.add(manager,"agent",Role::Clerk,"test-passphrase-c");
        const auto agent=Accounts(dir).login("AGENT","test-passphrase-c");
        auto blockedCommand=[](auto command){
            try {command();}catch(const Error&){return true;}return false;
        };
        require(blockedCommand([&]{users.setup("others","test-passphrase-m");}) &&
                blockedCommand([&]{users.add(passenger,"other",Role::Manager,"test-passphrase");}) &&
                blockedCommand([&]{users.enable(manager,qs(manager.user),false);}),"Protect manager access");
        users.enable(manager,"agent",false);
        require(blockedCommand([&]{users.login("agent","test-passphrase-c");}),"Disabled account");
        users.enable(manager,"agent",true);
        users.change(agent,"test-passphrase-c","another-test-pass");
        require(blockedCommand([&]{users.login("agent","test-passphrase-c");}) &&
                users.login("agent","another-test-pass").role==Role::Clerk,"Change passphrase");
        QFile protectedFile(QDir(dir).filePath("accounts.json"));
        require(protectedFile.open(QIODevice::ReadOnly) && !protectedFile.readAll().contains("test-pass"),"No clear text password");
        protectedFile.close();
        require(blockedCommand([&]{users.registerPassenger("@bad","test-passphrase");}) &&
                blockedCommand([&]{users.registerPassenger("good.account","short");}) &&
                blockedCommand([&]{users.reset(agent,"manager.01","passphrase-12345");}) &&
                blockedCommand([&]{users.reset(manager,"manager.01","test-passphrase");}),"Reject unsafe changes");
        users.enable(manager,"agent",false);
        users.reset(manager,"agent","reset-passphrase-one");
        require(blockedCommand([&]{users.login("agent","reset-passphrase-one");}),"A password reset must keep disabled accounts disabled");
        users.enable(manager,"agent",true);
        require(blockedCommand([&]{users.login("agent","another-test-pass");}) &&
                Accounts(dir).login("agent","reset-passphrase-one").role==Role::Clerk &&
                Accounts(dir).resetHistory(manager).size()==1,"TC-02: credentials and reset history");
        require(protectedFile.open(QIODevice::ReadOnly) && !protectedFile.readAll().contains("reset-passphrase"),"Do not store plaintext");
        protectedFile.close();
        // Cross-check the Qt credential implementation against the standard C++ client.
        const auto shared=std::filesystem::u8path(dir.toStdString());
        {
            console::Files consoleDesk(shared);
            require(consoleDesk.login("agent","reset-passphrase-one").role==Role::Clerk,"Read Qt passphrase");
            consoleDesk.create("console01",std::string(88,'k'),Role::Passenger);
            require(blockedCommand([&]{Storage locked(dir);}),"Qt refuses a live console lock");
        }
        require(Accounts(dir).login("console01",QString(88,'k')).role==Role::Passenger,"Read console passphrase");
        const QDate dayOne(2026,12,31);
        QByteArray expected;
        {
            Storage store(dir);
            auto s = store.load(dayOne);
            require(!QJsonDocument::fromJson(encode(s)).isNull(),"Standard JSON readable by Qt");
            require(blockedCommand([&]{console::Files locked(shared);}),"Console refuses a live Qt lock");
            Desk self(s,[](const State&){},passenger);
            auto mine=self.buy({{1,0,4,{}}},1,"Alex",at(dayOne));
            require(self.view(mine).owner==passenger.user && blockedCommand([&]{self.view(7);}) &&
                    blockedCommand([&]{self.refund(7,at(dayOne));}) && blockedCommand([&]{self.cancel(1,at(dayOne));}),
                    "Account ownership even for identical names");
            Desk other(decode(encode(self.data())),[](const State&){},{Role::Passenger,"rider.two"});
            Desk worker(self.data(),[](const State&){},agent);
            require(blockedCommand([&]{other.refund(mine,at(dayOne));}) &&
                    blockedCommand([&]{worker.station("Other");}) && worker.view(mine).id==mine,"Desk permissions");
            int held=worker.hold({{1,0,4,{}}},{{"Lina",FareType::Student},{"Jun",FareType::Child}},at(dayOne));
            auto draft=decode(encode(worker.data()));
            require(draft.order(held).status==Status::Pending && draft.order(held).holdUntil==at(dayOne)+5,"Reload hold");
            worker.settle(held,Method::Card,at(dayOne)+1);
            const auto code=worker.view(held).passes.front().code;
            worker.checkIn(1,code,s.shift(1).start-8);
            auto checked=decode(encode(worker.data()));
            require(checked.order(held).passes.front().checked && locate(checked,code).order==held &&
                checked.log.back().kind==Activity::CheckIn && checked.total(checked.order(held))==2795,"Reload check-in and fare history");
            require(dateOf(s.shift(1).start) == QDate(2027,1,1), "Year rollover");
            require(encode(decode(encode(s))) == encode(s),"JSON round trip");
            Desk interrupted(s,[](const State&){},{Role::Manager,"test.operator"});
            interrupted.cancel(5,at(dayOne));
            int newId = interrupted.rebook(7,alternatives(interrupted.data(),7,at(dayOne)).at(0),at(dayOne));
            auto restored=decode(encode(interrupted.data()));
            require(restored.shift(5).cancelled && restored.order(7).replacement==newId &&
                    restored.order(8).status==Status::Closed,"Disruption history round trip");
            bool blocked = false;
            try { Storage again(dir); } catch (const Error&) { blocked = true; }
            require(blocked,"Second instance must not write");
            Desk shop(s,[&](const State& next){ store.save(next); },{Role::Manager,"test.operator"});
            shop.station("长沙, 南站");
            expected = encode(shop.data());
            shop.buy({{1,0,4,{}}},1,"林雨",at(dayOne));
            require(store.warning().isEmpty(), "CSV warning");
        }
        {
            console::Files portable(shared);
            auto s=portable.load(at(dayOne));
            require(s.orders.back().name=="林雨","Read Qt booking in CLI");
            Desk client(s,[&](const State& next){portable.save(next);},agent);
            expected=encode(s);
            client.buy({{1,0,4,{}}},1,"CLI interchange",at(dayOne));
        }
        Storage store(dir);
        auto reloaded = store.load(dayOne.addDays(3));
        require(reloaded.orders.back().name=="CLI interchange","Read CLI update in Qt");
        require(reloaded.orders.at(reloaded.orders.size()-2).name == "林雨" && dateOf(reloaded.shift(1).start) == dayOne.addDays(1),
                "Persistence across a new local date");
        for (const auto file : {"shifts.csv","waitlist.csv"}) {
            QFile csv(QDir(dir).filePath(file));
            require(csv.open(QIODevice::ReadOnly) && csv.readAll().count('\n')>1, "CSV contents");
        }
        const auto logPath=temp.filePath("ledger.csv");
        exportLedger({{at(dayOne),"=bad",Activity::Export,0,0,0,Method::None,"  @SUM(X1)"},reloaded.log.back()},logPath);
        QFile ledgerFile(logPath);
        require(ledgerFile.open(QIODevice::ReadOnly),"Open activity CSV");
        const auto ledgerText=ledgerFile.readAll();
        require(ledgerText.contains("'=bad") && ledgerText.contains("'  @SUM(X1)") && ledgerText.contains("Cash") &&
                !ledgerText.contains("passphrase") && !ledgerText.contains("CLI interchange"),"TC-11: escape formulas and omit passenger and password data");
        const auto path = temp.filePath("summary.csv");
        exportReport(reloaded,report(reloaded,at(dayOne.addDays(1)),at(dayOne)),path);
        QFile summary(path);
        require(summary.open(QIODevice::ReadOnly),"Export report");
        const auto text = summary.readAll();
        require(text.contains("X42") && !text.contains("Alex") && !text.contains("Sam") &&
                text.count('\n')==10,"Anonymous aggregate export");
        QFile broken(QDir(dir).filePath("desk.json"));
        require(broken.open(QIODevice::WriteOnly | QIODevice::Truncate),"File access");
        broken.write("{invalid}");
        broken.close();
        bool failed = false;
        try { store.load(dayOne); } catch (const Error&) { failed = true; }
        require(failed && store.canRecover(),"Reject damaged JSON");
        require(encode(store.recover())==expected,"Recover prior validated state");
        require(QDir(dir).entryList({"damaged-*.json"}).size()==1,"Preserve damaged file");
        Desk clerk(reloaded,[](const State&){},agent);
        require(blockedCommand([&]{clerk.restore(reloaded,at(dayOne));}),"Manager required to restore backups");
        std::cout << "PASS  startup, year boundary, lock, saved CSVs, UTF-8, restart, recovery\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
