#ifndef SMARTWEATHERWINDOW_H
#define SMARTWEATHERWINDOW_H

#include <QByteArray>
#include <QMainWindow>
#include <QString>
#include "arduino_keypad.h"

class QPushButton;
class QFrame;
class QLabel;
class QStackedWidget;
class QWidget;
class GBureaux;
class Gutilisateur;
class StationWindow;
class Technicienne;
class WeatherWiseTest;
class AssistantWindow;
class QEvent;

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
    bool eventFilter(QObject *watched, QEvent *event) override;

    // Arduino : clavier 4x4 et LCD 16x2
    QFrame *createArduinoPanel(QWidget *parent);
    void connecterArduino();
    void lireArduino();
    void traiterLigneArduino(const QString &ligne);
    void verifierTechnicien(const QString &idSaisi);
    void afficherResultat(const QString &ligne1, const QString &ligne2, const QString &couleur);
    void envoyerVersLcd(const QString &ligne1, const QString &ligne2);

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

    ArduinoKeypad arduinoKeypad;
    QByteArray serialBuffer;
    QString saisieId;
    QLabel *lblArduinoEtat;
    QLabel *lblArduinoId;
    QLabel *lblArduinoResultat;
};

#endif // SMARTWEATHERWINDOW_H
