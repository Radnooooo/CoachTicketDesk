// Local credentials, roles and account changes are separate from timetables and ticket backups.
#include "accounts.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

namespace coach {
namespace {
constexpr int rounds = 600000;
QString canonical(const QString& user) { return user.trimmed().toLower(); }
bool validUsername(const QString& name) {
    static const QRegularExpression pattern("^[a-z0-9][a-z0-9._-]{2,31}$");
    return name!="system" && pattern.match(name).hasMatch();
}
QByteArray derive(const QString& password, const QByteArray& salt) {
    auto key = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,password.toUtf8(),salt,rounds,32);
    require(key.size()==32,"Could not protect the passphrase.");
    return key;
}
QJsonObject entry(const QString& name,Role role,const QString& password) {
    require(validUsername(name),"Use 3–32 letters, numbers, periods, underscores or hyphens. Start with a letter or number.");
    require(password.trimmed().size()>=10 && password.size()<=128,"Use a passphrase of 10–128 characters.");
    require(role==Role::Manager || role==Role::Clerk || role==Role::Passenger,"Choose a workspace.");
    QByteArray salt(16,Qt::Uninitialized);
    for (auto& byte : salt) byte=static_cast<char>(QRandomGenerator::system()->bounded(256));
    return {{"name",name},{"role",int(role)},{"enabled",true},{"salt",QString::fromLatin1(salt.toHex())},
            {"key",QString::fromLatin1(derive(password,salt).toHex())}};
}
}
QString roleTitle(Role role) {
    return role==Role::Manager?"Manager":role==Role::Clerk?"Ticket agent":"Passenger";
}
Accounts::Accounts(const QString& directory) : file_(QDir(directory).filePath("accounts.json")) {
    QFile f(file_);
    if (!f.exists()) return;
    require(f.open(QIODevice::ReadOnly),"Cannot open the local account directory.");
    const auto obj=QJsonDocument::fromJson(f.readAll()).object();
    entries_=obj["accounts"].toArray();
    require(!obj.contains("resets") || obj["resets"].isArray(),"Invalid reset history.");
    resets_=obj["resets"].toArray();
    require(obj["format"]=="pbkdf2-sha256-600000-v1" && !entries_.isEmpty(),
            "The account directory needs recovery. Sign-in is locked.");
    QSet<QString> names;
    bool manager=false;
    for (const auto item : entries_) {
        const auto v=item.toObject();
        const auto name=v["name"].toString();
        const auto role=v["role"].toInt(-1);
        require(validUsername(name) && !names.contains(name) && role>=0 && role<=int(Role::Manager)
                && v["enabled"].isBool() && QByteArray::fromHex(v["salt"].toString().toLatin1()).size()==16
                && QByteArray::fromHex(v["key"].toString().toLatin1()).size()==32, "Invalid local account record.");
        names.insert(name);
        manager|=v["enabled"].toBool() && role==int(Role::Manager);
    }
    require(manager,"No active manager. Restore the local account directory.");
}
void Accounts::write(const QJsonArray& next,const QJsonArray* history) {
    QSaveFile file(file_);
    const auto bytes=QJsonDocument(QJsonObject{{"format","pbkdf2-sha256-600000-v1"},{"accounts",next},{"resets",history?*history:resets_}}).toJson();
    require(file.open(QIODevice::WriteOnly),"Cannot open account file.");
#ifndef Q_OS_WIN
    require(file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner),"Cannot restrict local account file permissions.");
#endif
    require(file.write(bytes)==bytes.size() && file.commit(),"Cannot save accounts. No changes applied.");
    entries_=next;
    if(history)resets_=*history;
}
int Accounts::find(const QString& user) const {
    const auto name=canonical(user);
    for (int i=0;i<entries_.size();++i) if (entries_.at(i).toObject()["name"]==name) return i;
    return -1;
}
Session Accounts::setup(const QString& user,const QString& password) {
    require(empty() && !QFile::exists(file_),"This desk has already been set up.");
    const auto name=canonical(user);
    write({entry(name,Role::Manager,password)});
    return {Role::Manager,str(name)};
}
Session Accounts::registerPassenger(const QString& user,const QString& password) {
    require(!empty() && find(user)<0,"This username is unavailable.");
    auto next=entries_;
    next.append(entry(canonical(user),Role::Passenger,password));
    write(next);
    return {Role::Passenger,str(canonical(user))};
}
Session Accounts::login(const QString& user,const QString& password) const {
    const auto i=find(user);
    const auto v=i<0?QJsonObject{}:entries_.at(i).toObject();
    const auto salt=i<0?QByteArray(16,0):QByteArray::fromHex(v["salt"].toString().toLatin1());
    const auto expected=i<0?QByteArray(32,0):QByteArray::fromHex(v["key"].toString().toLatin1());
    require(password.size()<=128,"Check your username and passphrase.");
    const auto actual=derive(password,salt);
    // Compare all derived bytes, including on an unsuccessful lookup.
    unsigned int delta=0;
    for(int j=0;j<32;++j) delta|=unsigned(static_cast<unsigned char>(actual.at(j)^expected.at(j)));
    require(i>=0 && delta==0 && v["enabled"].toBool(),"Check your username and passphrase or contact the desk manager.");
    return {Role(v["role"].toInt()),str(v["name"].toString())};
}
void Accounts::checkManager(const Session& who) const {
    const int i=find(qs(who.user));
    require(who.manager() && !who.practice && i>=0 && entries_.at(i).toObject()["enabled"].toBool() &&
            entries_.at(i).toObject()["role"].toInt()==int(Role::Manager),"Manager access required.");
}
std::vector<AccountInfo> Accounts::list(const Session& who) const {
    checkManager(who);
    std::vector<AccountInfo> result;
    for (const auto item: entries_) {
        const auto v=item.toObject();
        result.push_back({v["name"].toString(),Role(v["role"].toInt()),v["enabled"].toBool()});
    }
    return result;
}
void Accounts::add(const Session& who,const QString& user,Role role,const QString& password) {
    checkManager(who);
    require(find(user)<0,"This username is already taken.");
    auto next=entries_;
    next.append(entry(canonical(user),role,password));
    write(next);
}
void Accounts::reset(const Session& who,const QString& user,const QString& newPassword) {
    checkManager(who);
    const int i=find(user);
    require(i>=0 && canonical(user)!=qs(who.user),"Choose a different account.");
    auto previous=entries_.at(i).toObject();
    auto record=entry(canonical(user),Role(previous["role"].toInt()),newPassword);
    record["enabled"]=previous["enabled"];
    auto next=entries_,history=resets_;
    next.replace(i,record);
    // Credential and audit entry are committed together, outside ticket backups.
    history.append(QJsonObject{{"when",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                               {"actor",qs(who.user)},{"user",canonical(user)}});
    write(next,&history);
}
QStringList Accounts::resetHistory(const Session& who) const {
    checkManager(who);
    QStringList result;
    for(const auto item:resets_) {
        const auto record=item.toObject();
        result.prepend(record["when"].toString()+"    "+record["actor"].toString()+" reset "+record["user"].toString());
    }
    return result;
}
void Accounts::enable(const Session& who,const QString& user,bool active) {
    checkManager(who);
    const int i=find(user);
    require(i>=0 && canonical(user)!=qs(who.user),"You cannot change your own access.");
    auto next=entries_;
    auto v=next.at(i).toObject(); v["enabled"]=active; next.replace(i,v); write(next);
}
void Accounts::change(const Session& who,const QString& current,const QString& password) {
    require(!who.practice,"Practice sessions do not use accounts.");
    const auto verified=login(qs(who.user),current);
    auto next=entries_;
    next.replace(find(qs(who.user)),entry(qs(who.user),verified.role,password)); write(next);
}
} // namespace coach
