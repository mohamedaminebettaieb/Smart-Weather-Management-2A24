#ifndef SMARTWEATHERWINDOW_H
#define SMARTWEATHERWINDOW_H

#include <QMainWindow>
#include <QString>

class QPushButton;
class QFrame;
class QStackedWidget;
class QWidget;
class GBureaux;
class Gutilisateur;
class StationWindow;
class Technicienne;
class WeatherWiseTest;
class AssistantWindow;
class QEvent;
class RfidArduino;
class QLabel;
class QTimer;

class SmartWeatherWindow : public QMainWindow
{
public:
    explicit SmartWeatherWindow(QWidget *parent = nullptr);

private:
    QFrame *createSidebar();
    QPushButton *createNavigationButton(const QString &text);
    void preparePage(QWidget *page);
    void showPage(QWidget *page, QPushButton *activeButton);
    void updateActiveButton(QPushButton *activeButton);
    void openAssistant();
    void afficherBadge(const QString &texte, const QString &couleurFond);
    bool eventFilter(QObject *watched, QEvent *event) override;

    QStackedWidget *stack;
    QPushButton *bureauButton;
    QPushButton *equipmentButton;
    QPushButton *stationsButton;
    QPushButton *techniciensButton;
    QPushButton *usersButton;
    StationWindow *stationWindow;
    Technicienne *technicienneWindow;
    GBureaux *bureauxWindow;
    WeatherWiseTest *equipmentWindow;
    Gutilisateur *usersWindow;
    AssistantWindow *assistantWindow;
    QPushButton *assistantFloatingButton;
    QWidget *assistantPanel;
    QString currentInterfaceName;
    RfidArduino *rfid;
    QLabel *badgeLabel;
    QTimer *badgeTimer;
};

#endif // SMARTWEATHERWINDOW_H
