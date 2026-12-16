// Calendar conversions and file access for the desktop client.
#pragma once
#include "analytics.hpp"
#include <QDate>
#include <QDir>
#include <QLockFile>
#include <QTime>

namespace coach {
inline QString qs(const std::string& s) { return QString::fromStdString(s); }
inline std::string str(const QString& s) { return s.trimmed().toStdString(); }
inline Minute at(QDate d, QTime t = QTime(0,0)) {
    return QDate(1970,1,1).daysTo(d) * day + t.hour()*60 + t.minute();
}
inline QDate dateOf(Minute m) { return QDate(1970,1,1).addDays(m / day); }
inline QTime timeOf(Minute m) { return QTime(int(m%day)/60, int(m%60)); }
Minute clockNow();
void exportLedger(const std::vector<Log>& entries,const QString& file);
void exportReport(const State&,const DailyReport&,const QString& file);
State sample(QDate today);
QByteArray encode(const State& state);
State decode(const QByteArray& bytes);

class Storage {
public:
    explicit Storage(const QString& directory);
    State load(QDate today, bool includeExamples = true);
    void save(const State& state);
    State inspectBackup(const QString& path) const;
    bool canRecover() const;
    State recover();
    const QString& warning() const { return warning_; }
    QString path() const { return dir_.absolutePath(); }
private:
    QDir dir_;
    QLockFile lock_;
    QString warning_;
    void projections(const State& state);
};
} // namespace coach
