#include "storage.hpp"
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
        const QDate dayOne(2026,12,31);
        QByteArray expected;
        {
            Storage store(dir);
            auto s = store.load(dayOne);
            require(dateOf(s.shift(1).start) == QDate(2027,1,1), "Year rollover");
            require(encode(decode(encode(s))) == encode(s),"JSON round trip");
            Desk interrupted(s,[](const State&){});
            interrupted.cancel(5,at(dayOne));
            int newId = interrupted.rebook(7,alternatives(interrupted.data(),7,at(dayOne)).at(0),at(dayOne));
            auto restored=decode(encode(interrupted.data()));
            require(restored.shift(5).cancelled && restored.order(7).replacement==newId &&
                    restored.order(8).status==Status::Closed,"Disruption history round trip");
            bool blocked = false;
            try { Storage again(dir); } catch (const Error&) { blocked = true; }
            require(blocked,"Second instance must not write");
            Desk shop(s,[&](const State& next){ store.save(next); });
            shop.station("长沙, 南站");
            expected = encode(shop.data());
            shop.buy({{1,0,4,{}}},1,"林雨",at(dayOne));
            require(store.warning().isEmpty(), "CSV warning");
        }
        Storage store(dir);
        auto reloaded = store.load(dayOne.addDays(3));
        require(reloaded.orders.back().name == "林雨" && dateOf(reloaded.shift(1).start) == dayOne.addDays(1),
                "Persistence across a new local date");
        for (const auto file : {"shifts.csv","waitlist.csv"}) {
            QFile csv(QDir(dir).filePath(file));
            require(csv.open(QIODevice::ReadOnly) && csv.readAll().count('\n')>1, "CSV contents");
        }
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
        std::cout << "PASS  startup, year boundary, lock, saved CSVs, UTF-8, restart, recovery\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
