// Qt file adapter. Validate the previous snapshot before replacing a good backup.
#include "storage.hpp"
#include "snapshot.hpp"
#include <QDateTime>
#include <QFile>
#include <QSaveFile>

namespace coach {
namespace {
QByteArray readFile(const QString& path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Cannot read " + path.toStdString());
    auto data = file.readAll();
    require(file.error() == QFileDevice::NoError, "Unable to read the entire data file.");
    return data;
}
void writeFile(const QString& path, const QByteArray& bytes) {
    QSaveFile file(path);
    require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit(),
            "Could not write " + path.toStdString() + ". Check permissions and free space.");
}
} // namespace

void exportLedger(const std::vector<Log>& entries,const QString& file) {
    std::string out="date,time,operator,order_id,service_id,event,channel,amount_pence,note\n";
    static const std::vector<std::string> kinds{"Hold","Sale","Release","Refund","Exchange","CheckIn","Export","Join",
        "Withdraw","Promotion","Disruption","QueueClosed","Cancel","PartialRefund","UndoCheckIn","Delay"};
    static const std::vector<std::string> channels{"None","Cash","Card","Self-service","Standby"};
    for(const auto& e:entries) {
        out+=dateStamp(e.when)+","+timeStamp(e.when)+","+protectCsv(e.actor)+","+std::to_string(e.order)+","+
            std::to_string(e.service)+","+kinds.at(int(e.kind))+","+channels.at(int(e.method))+","+
            std::to_string(e.amount)+","+protectCsv(e.note)+"\n";
    }
    writeFile(file,QByteArray::fromStdString(out));
}

void exportReport(const State& s, const DailyReport& report, const QString& file) {
    QString text = "date,service,start,capacity,boardings,peak_occupied,through_seats,waiting_people,waiting_groups,confirmed_pence,segment_occupancy\n";
    for (const auto& load : report.services) {
        const auto& service = s.shift(load.shift);
        QStringList segments;
        for (int occupied : load.segments) segments << QString::number(occupied);
        text += QStringList{dateOf(service.start).toString(Qt::ISODate),qs(service.number),
            timeOf(service.start).toString("HH:mm"),QString::number(service.capacity),
            QString::number(load.boardings),QString::number(load.peak),QString::number(load.through),
            QString::number(load.waiting),QString::number(load.groups),QString::number(load.revenue),
            qs(protectCsv(str(segments.join(" "))))}.join(',') + "\n";
    }
    writeFile(file,text.toUtf8());
}

Minute clockNow() {
    const auto now = QDateTime::currentDateTime();
    return at(now.date(),now.time());
}
State decode(const QByteArray& bytes) { return parseSnapshot(bytes.toStdString()); }
QByteArray encode(const State& state) { return QByteArray::fromStdString(snapshot(state)); }
State sample(QDate today) {
    return starter(readFile(":/network.json").toStdString(),at(today),true);
}
Storage::Storage(const QString& directory) : dir_(directory), lock_(dir_.filePath("desk.lock")) {
    require(!directory.isEmpty() && dir_.mkpath("."), "Cannot create the application data directory.");
    lock_.setStaleLockTime(0);
    require(lock_.tryLock() && !dir_.exists("console.lock"), "Could not lock station data. Close other instances and check permissions.");
}
State Storage::load(QDate today, bool includeExamples) {
    const auto path = dir_.filePath("desk.json");
    if (!QFile::exists(path)) {
        require(!canRecover(), "Primary data file is missing.");
        auto initial = sample(today);
        if (!includeExamples) initial.orders.clear();
        save(initial);
        return initial;
    }
    auto state = decode(readFile(path));
    projections(state);
    return state;
}
void Storage::save(const State& state) {
    state.validate();
    const auto path = dir_.filePath("desk.json");
    if (QFile::exists(path)) {
        const auto old = readFile(path);
        decode(old); // never replace a valid backup with malformed external edits
        writeFile(dir_.filePath("previous.json"),old);
    }
    const auto bytes=encode(state);
    decode(bytes); // Refuse invalid UTF-8 before replacing the primary file.
    writeFile(path,bytes);
    projections(state);
}
State Storage::inspectBackup(const QString& path) const {
    require(path.endsWith(".json",Qt::CaseInsensitive),"Select a station JSON backup.");
    return decode(readFile(path));
}
bool Storage::canRecover() const { return dir_.exists("previous.json"); }
State Storage::recover() {
    auto state = decode(readFile(dir_.filePath("previous.json")));
    const auto path = dir_.filePath("desk.json");
    if (QFile::exists(path)) {
        const auto name = QString("damaged-%1.json").arg(QDateTime::currentMSecsSinceEpoch());
        require(QFile::copy(path,dir_.filePath(name)), "Cannot preserve damaged file. Recovery stopped.");
    }
    const auto bytes=encode(state);
    decode(bytes); // Refuse invalid UTF-8 before replacing the primary file.
    writeFile(path,bytes);
    projections(state);
    return state;
}
void Storage::projections(const State& s) {
    warning_.clear();
    try {
        writeFile(dir_.filePath("shifts.csv"),QByteArray::fromStdString(shiftsCsv(s)));
        writeFile(dir_.filePath("waitlist.csv"),QByteArray::fromStdString(queueCsv(s)));
    } catch (const Error& e) {
        warning_ = "Station data saved. CSV export failed. " + QString::fromUtf8(e.what());
    }
}
} // namespace coach
