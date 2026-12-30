#ifndef SMARTWEATHERWINDOW_H
#define SMARTWEATHERWINDOW_H

#include <QMainWindow>
#include <QByteArray>
#include <QString>
#include "arduino_keypad.h"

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
class DashboardPage;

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

    // Keypad 4x4 + LCD 16x2 (verification d'un technicien par son ID)
    QFrame *createArduinoPanel(QWidget *parent);
    void connecterArduino(const QString &port);
    void lireArduino();
    void traiterLigneArduino(const QString &ligne);
    void verifierTechnicien(const QString &idSaisi);
    void afficherResultat(const QString &ligne1, const QString &ligne2, const QString &couleur);
    void envoyerVersLcd(const QString &ligne1, const QString &ligne2);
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
    DashboardPage *dashboardPage;
    QPushButton *accueilButton;

    ArduinoKeypad arduinoKeypad;
    QByteArray serialBuffer;
    QString saisieId;
    QLabel *lblArduinoEtat;
    QLabel *lblArduinoId;
    QLabel *lblArduinoResultat;
};

#endif // SMARTWEATHERWINDOW_H
