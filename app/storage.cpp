#include "storage.hpp"
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <limits>

namespace coach {
namespace {
using Object = QJsonObject;
using Array = QJsonArray;
const QStringList statuses{"confirmed","waiting","refunded","withdrawn","disrupted","rebooked","closed","pending","voided"};
int number(QJsonValue value) {
    const int result = value.toInt(std::numeric_limits<int>::min());
    require(result != std::numeric_limits<int>::min(), "Missing or invalid integer in data file.");
    return result;
}
std::string string(QJsonValue value) {
    require(value.isString(), "Invalid text field in data file.");
    return value.toString().toStdString();
}
Array array(QJsonValue value) {
    require(value.isArray(), "Missing or invalid list in data file.");
    return value.toArray();
}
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
QString csv(QString value) {
    if (!value.isEmpty() && QString("=+-@").contains(value.front())) value.prepend(QChar(39));
    return "\"" + value.replace("\"","\"\"") + "\"";
}
State parse(const QByteArray& bytes, Minute offset) {
    QJsonParseError error;
    const auto root = QJsonDocument::fromJson(bytes,&error).object();
    const int schema = root["schema"].toInt();
    require(error.error == QJsonParseError::NoError && (schema >= 1 && schema <= 4),
            "Unreadable or unsupported ticket file.");
    State state;
    for (const auto item : array(root["stations"])) state.stations.push_back(string(item));
    for (const auto item : array(root["routes"])) {
        auto r = item.toObject();
        Route route{string(r["code"]),{}};
        for (const auto station : array(r["stops"])) {
            auto stop = station.toObject();
            route.stops.push_back({string(stop["station"]), number(stop["arrival"]),
                                   number(stop["departure"]), number(stop["fare"])});
        }
        state.routes.push_back(route);
    }
    for (const auto item : array(root["shifts"])) {
        auto v = item.toObject();
        require(schema==1 || v["cancelled"].isBool(),"Invalid service status.");
        state.shifts.push_back({number(v["id"]),string(v["number"]),string(v["route"]),
                                number(v["start"])+offset,number(v["capacity"]),schema>=2 && v["cancelled"].toBool()});
    }
    for (const auto item : array(root["orders"])) {
        auto v = item.toObject();
        const auto status = statuses.indexOf(v["status"].toString());
        require(status >= 0 && (schema>=4 || status<7) && (schema>=2 || status<4) && v["promoted"].isBool(), "Invalid booking status.");
        Order o{number(v["id"]),string(v["name"]),number(v["party"]),
                number(v["created"])+offset,{},Status(status),v["promoted"].toBool(),schema>=2?number(v["replacement"]):0};
        if (schema>=3) o.owner=string(v["owner"]);
        for (const auto part : array(v["trip"])) {
            auto l = part.toObject();
            Leg leg{number(l["shift"]),number(l["from"]),number(l["to"]),{}};
            for (auto seat : array(l["seats"])) leg.seats.push_back(number(seat));
            o.trip.push_back(leg);
        }
        if(schema>=4) {
            for(const auto value:array(v["people"])) {
                auto person=value.toObject();
                o.riders.push_back({string(person["name"]),FareType(number(person["type"]))});
            }
            for(const auto value:array(v["passes"])) {
                auto pass=value.toObject();
                o.passes.push_back({string(pass["code"]),number(pass["checked"])});
            }
            o.holdUntil=number(v["until"]);
        } else migrateRiders(o);
        state.orders.push_back(o);
    }
    if(schema>=4)for(const auto item:array(root["history"])) {
        const auto e=item.toObject();
        state.log.push_back({number(e["when"]),string(e["actor"]),Activity(number(e["kind"])),
                  number(e["order"]),number(e["service"]),number(e["amount"]),Method(number(e["method"])),string(e["note"])});
    }
    state.validate();
    return state;
}
} // namespace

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
            csv(segments.join(" "))}.join(',') + "\n";
    }
    writeFile(file,text.toUtf8());
}

Minute clockNow() {
    const auto now = QDateTime::currentDateTime();
    return at(now.date(),now.time());
}
State decode(const QByteArray& bytes) { return parse(bytes,0); }
QByteArray encode(const State& s) {
    Array stations, routes, shifts, orders, history;
    for (const auto& name : s.stations) stations.append(qs(name));
    for (const auto& r : s.routes) {
        Array stops;
        for (const auto& t : r.stops)
            stops.append(Object{{"station",qs(t.station)},{"arrival",t.arrival},{"departure",t.departure},{"fare",t.fare}});
        routes.append(Object{{"code",qs(r.code)},{"stops",stops}});
    }
    for (const auto& v : s.shifts)
        shifts.append(Object{{"id",v.id},{"number",qs(v.number)},{"route",qs(v.route)},
                             {"start",int(v.start)},{"capacity",v.capacity},{"cancelled",v.cancelled}});
    for (const auto& o : s.orders) {
        Array trip;
        for (const auto& l : o.trip) {
            Array seats;
            for (int seat : l.seats) seats.append(seat);
            trip.append(Object{{"shift",l.shift},{"from",l.from},{"to",l.to},{"seats",seats}});
        }
        Array people,passes;
        for(const auto& r:o.riders)people.append(Object{{"name",qs(r.name)},{"type",int(r.type)}});
        for(const auto& p:o.passes)passes.append(Object{{"code",qs(p.code)},{"checked",int(p.checked)}});
        orders.append(Object{{"people",people},{"passes",passes},{"until",int(o.holdUntil)},{"id",o.id},{"name",qs(o.name)},{"party",o.party},{"created",int(o.created)},
                             {"trip",trip},{"status",statuses.at(int(o.status))},{"promoted",o.promoted},{"replacement",o.replacement},{"owner",qs(o.owner)}});
    }
    for(const auto& e:s.log)history.append(Object{{"when",int(e.when)},{"actor",qs(e.actor)},{"kind",int(e.kind)},
        {"order",e.order},{"service",e.service},{"amount",e.amount},{"method",int(e.method)},{"note",qs(e.note)}});
    return QJsonDocument(Object{{"schema",4},{"history",history},{"stations",stations},{"routes",routes},
                                {"shifts",shifts},{"orders",orders}}).toJson();
}

State sample(QDate today) {
    auto s = parse(readFile(":/network.json"), at(today.addDays(1)));
    // Relative sample dates are resolved exactly once, on first launch.
    const auto first = s.shifts;
    for (int d : {-2,-1,1,2,3,4,5,6}) {
        for (auto shift : first) {
            shift.id = int(s.shifts.size()) + 1;
            shift.start += d * day;
            s.shifts.push_back(shift);
        }
    }
    s.validate();
    return s;
}
Storage::Storage(const QString& directory) : dir_(directory), lock_(dir_.filePath("desk.lock")) {
    require(!directory.isEmpty() && dir_.mkpath("."), "Cannot create the application data directory.");
    lock_.setStaleLockTime(0);
    require(lock_.tryLock(), "Could not lock station data. Close other instances and check permissions.");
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
    writeFile(path,encode(state));
    projections(state);
}
bool Storage::canRecover() const { return dir_.exists("previous.json"); }
State Storage::recover() {
    auto state = decode(readFile(dir_.filePath("previous.json")));
    const auto path = dir_.filePath("desk.json");
    if (QFile::exists(path)) {
        const auto name = QString("damaged-%1.json").arg(QDateTime::currentMSecsSinceEpoch());
        require(QFile::copy(path,dir_.filePath(name)), "Cannot preserve damaged file. Recovery stopped.");
    }
    writeFile(path,encode(state));
    projections(state);
    return state;
}
void Storage::projections(const State& s) {
    warning_.clear();
    try {
        QString shifts = "id,date,number,departure,origin,terminal,journey_minutes,capacity,booked_peak,cancelled\n";
        for (const auto& v : s.shifts) {
            const auto& stops = s.stops(v.id);
            int peak = 0;
            for (int i = 0; i+1 < int(stops.size()); ++i) peak = std::max(peak,booked(s,v.id,i));
            shifts += QStringList{QString::number(v.id),dateOf(v.start).toString(Qt::ISODate),qs(v.number),
                     timeOf(v.start).toString("HH:mm"),csv(qs(stops.front().station)),csv(qs(stops.back().station)),
                     QString::number(stops.back().arrival),QString::number(v.capacity),QString::number(peak),v.cancelled?"yes":"no"}.join(',') + "\n";
        }
        QString queue = "order_id,shift_id,passenger,from_stop,to_stop,party\n";
        for (const auto& o : s.orders) if (o.status == Status::Waiting) {
            const auto& l = o.trip.front();
            queue += QStringList{QString::number(o.id),QString::number(l.shift),csv(qs(o.name)),
                     csv(qs(s.stops(l.shift)[l.from].station)),csv(qs(s.stops(l.shift)[l.to].station)),
                     QString::number(o.party)}.join(',') + "\n";
        }
        writeFile(dir_.filePath("shifts.csv"),shifts.toUtf8());
        writeFile(dir_.filePath("waitlist.csv"),queue.toUtf8());
    } catch (const Error& e) {
        warning_ = "Station data saved. CSV export failed. " + QString::fromUtf8(e.what());
    }
}
} // namespace coach
