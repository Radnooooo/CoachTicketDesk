// Authentication boundary for the desktop profiles. The initial manager provisions the local desk.
#pragma once
#include "storage.hpp"
#include <QJsonArray>

namespace coach {
struct AccountInfo {
    QString name;
    Role role=Role::Passenger;
    bool enabled=false;
};
QString roleTitle(Role role);

// Local access control. Accounts never travel in exported timetable backups.
class Accounts {
public:
    explicit Accounts(const QString& directory);
    bool empty() const { return entries_.isEmpty(); }
    Session setup(const QString& user, const QString& password);
    Session registerPassenger(const QString& user,const QString& password);
    Session login(const QString& user, const QString& password) const;
    std::vector<AccountInfo> list(const Session&) const;
    void add(const Session&,const QString& user,Role role,const QString& password);
    void reset(const Session&,const QString& user,const QString& newPassword);
    QStringList resetHistory(const Session&) const;
    void enable(const Session&,const QString& user,bool active);
    void change(const Session&,const QString& current,const QString& next);
private:
    QString file_;
    QJsonArray entries_, resets_;
    void checkManager(const Session&) const;
    void write(const QJsonArray&,const QJsonArray* history=nullptr);
    int find(const QString&) const;
};
} // namespace coach
