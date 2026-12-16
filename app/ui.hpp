// Qt presentation layer. The window owns navigation state while Desk owns bookings.
#pragma once
#include "accounts.hpp"
#include <QPointer>
#include <QCloseEvent>
#include "analytics.hpp"
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QTimer>
#include <functional>

namespace ui {
using namespace coach;
using Action = std::function<void()>;
QLabel* label(const QString& text, const QString& role = "body");
QLabel* tag(const QString& text, const QString& kind = "mint");
QFrame* panel();
QPushButton* button(const QString& text, const QString& kind = "secondary", const QString& id = {});
QVBoxLayout* column(QWidget* parent, int inset = 0, int gap = 10);
QHBoxLayout* row(QWidget* parent = nullptr, int inset = 0, int gap = 10);
QWidget* field(const QString& caption, QWidget* input);
QComboBox* combo(const QStringList& options, const QString& value = {});
QDateEdit* dateEdit(QDate value);
QSpinBox* spin(int low, int high, int value);
QIcon icon(const QString& type, const QString& color = "#224e4c");
QWidget* landscape();
QWidget* track(bool change);
QString money(std::int64_t pence);
QString duration(Minute minutes);
QString timeText(Minute m);
QString dateText(Minute m);
QString ref(int id);
QString seatsText(const Leg&);
QStringList stations(const State&);
QString endpoints(const State&, const Trip&);
QString theme();
QImage ticketSymbol(const std::string& code,int unit=6);
QString fareTitle(FareType);
QString actionTitle(Activity);
QString methodTitle(Method);
QString signedAmount(int);
QString ticketState(const State&,const Order&,Minute);
void exportTicket(const State&, int id, Minute now, const QString& path);
void formDialog(QWidget* owner, const QString& title, const QString& action,
                const std::function<void(QVBoxLayout*)>& build, const Action& save);
QTableWidget* table(const QStringList& headers, int rows, int stretch);
void cells(QTableWidget* t, int index, const QStringList& values);

std::optional<Session> signIn(Accounts& accounts);
enum class Page { Today, Settings, Review, Gate, History, Search, Seats, Bookings, Queue, Dashboard, Stations, Routes, Shifts, Orders, Standby };
class Window final : public QMainWindow {
public:
    Window(Desk& desk, std::function<Minute()> now, Storage* store = nullptr, Accounts* accounts = nullptr);
    bool signedOut() const {return signedOut_;}
    void showPage(Page page, const QString& message = {});
private:
    Desk& desk_;
    std::function<Minute()> now_;
    Storage* store_;
    Accounts* accounts_;
    const Session& user() const { return desk_.session(); }
    bool signedOut_=false, dirty_=false;
    bool allowed(Page) const;
    bool canLeave();
    void closeEvent(QCloseEvent*) override;
    void navigate(Page);
    void today();
    void gate();
    void history();
    void review();
    void ticketBook(int id);
    void receipt(int id);
    void showResult(int id,const QString& message);
    int gateShift_=0;
    QDate gateDay_,historyDay_;
    QString scanResult_;
    bool scanError_=false;
    bool historyAll_=false;
    void settings();
    void restoreDialog();
    QWidget* bookingDetail(int id);
    void newSale();
    int selectedOrder_=0, orderStatus_=0;
    QDate orderDay_;
    QString routeFilter_;
    bool allShiftDays_=false;
    std::vector<std::pair<std::string,std::string>> recent_;
    Page returnPage_=Page::Today;
    QPointer<QLabel> notice_;
    QTimer clock_;
    Page page_ = Page::Search;
    QVBoxLayout* body_ = nullptr;
    QWidget* side_ = nullptr;
    QScrollArea* scroll_ = nullptr;
    QHBoxLayout* shell_ = nullptr;
    Query query_;
    Trip trip_;
    // The seat editor flattens both directions, splitting at this index on save.
    int outwardLegs_=0;
    bool returnSearch_=false;
    QDate returnDay_;
    void chooseReturn(Trip outbound);
    QWidget* steps(int current);
    bool standby_ = false;
    QString passenger_;
    std::vector<Rider> editing_;
    int serviceField_ = 0;
    Preference preference_ = Preference::Together;
    Strategy strategy_ = Strategy::LowFragmentation;
    QDate shiftDay_, reportDay_;
    int reportShift_ = 0;
    QString shiftFilter_, orderFilter_;
    bool unresolvedOnly_ = false;
    const State& data() const { return desk_.data(); }
    void onDeparture(QWidget* scope, Minute when, Action expire);
    void nav();
    void header(const QString& title, const QString& subtitle);
    void searchPage();
    QWidget* resultCard(Trip trip, bool standby,QString badge={});
    void checkout();
    QWidget* itinerary(const Trip& trip, bool withSeats);
    void orders(bool queue, bool admin);
    void dashboard();
    void periodDialog();
    void replan(int id);
    void refundDialog(int id);
    void saveTicket(int id);
    void cancelService(int id);
    void delayService(int id);
    void replaceConnection(int id);
    void manageStations();
    void manageRoutes();
    void shifts();
    void editStation(QString previous = {});
    void editRoute(QString previous = {});
    void editShift(int id = 0);
    void notifyError(const std::exception& e);
    void confirm(const QString& title, const QString& text, const QString& action, Action run);
};
} // namespace ui
