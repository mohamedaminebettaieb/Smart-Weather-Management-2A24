#include "smartweatherwindow.h"

#include "gbureaux.h"
#include "gutilisateur.h"
#include "stationwindow.h"
#include "technicienne.h"
#include "weatherwisetest.h"
#include "assistantwindow.h"

#include <QFrame>
#include <QDebug>
#include <QSerialPort>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QEvent>
#include <QColor>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>

// 1 = saute la connexion (développement), 0 = connexion normale.
// Remettre à 0 avant de pousser sur GitHub.
#define SKIP_LOGIN_DEV 0

SmartWeatherWindow::SmartWeatherWindow(QWidget *parent)
    : QMainWindow(parent),
    stack(new QStackedWidget(this)),
    bureauButton(nullptr),
    equipmentButton(nullptr),
    stationsButton(nullptr),
    techniciensButton(nullptr),
    usersButton(nullptr),
    stationWindow(new StationWindow),
    technicienneWindow(new Technicienne),
    bureauxWindow(new GBureaux),
    equipmentWindow(new WeatherWiseTest),
    usersWindow(new Gutilisateur),
    assistantWindow(new AssistantWindow),
    assistantFloatingButton(nullptr),
    assistantPanel(nullptr),
    currentInterfaceName(QStringLiteral("Gestion des utilisateurs")),
    lblArduinoEtat(nullptr),
    lblArduinoId(nullptr),
    lblArduinoResultat(nullptr)
{
    setWindowTitle("SmartWeather");
    resize(1450, 850);
    setMinimumSize(1200, 700);

    QWidget *central = new QWidget(this);

    QHBoxLayout *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(createSidebar());
    layout->addWidget(stack, 1);

    setCentralWidget(central);

    central->installEventFilter(this);
    assistantPanel = new QFrame(central);
    assistantPanel->setObjectName(QStringLiteral("assistantFloatingPanel"));
    assistantPanel->setStyleSheet(QStringLiteral(
        "QWidget#assistantFloatingPanel { background:white; border:1px solid #D5E1EF; border-radius:14px; }"));
    auto *panelLayout = new QVBoxLayout(assistantPanel);
    panelLayout->setContentsMargins(1, 1, 1, 1);
    panelLayout->addWidget(assistantWindow);
    auto *shadow = new QGraphicsDropShadowEffect(assistantPanel);
    shadow->setBlurRadius(24);
    shadow->setOffset(0, 6);
    shadow->setColor(QColor(15, 45, 80, 55));
    assistantPanel->setGraphicsEffect(shadow);
    assistantPanel->hide();
    connect(assistantWindow, &AssistantWindow::closeRequested,
            assistantPanel, &QWidget::hide);

    assistantFloatingButton = new QPushButton(QStringLiteral("💬"), central);
    assistantFloatingButton->setObjectName(QStringLiteral("assistantFloatingButton"));
    assistantFloatingButton->setToolTip(tr("Ouvrir l'assistant SmartWeather"));
    assistantFloatingButton->setCursor(Qt::PointingHandCursor);
    assistantFloatingButton->setFixedSize(56, 56);
    assistantFloatingButton->setStyleSheet(QStringLiteral(
        "QPushButton#assistantFloatingButton { background:#246FD0; color:white; border:0; "
        "border-radius:28px; font-size:22px; font-weight:bold; padding:0; }"
        "QPushButton#assistantFloatingButton:hover { background:#195FB9; }"));
    connect(assistantFloatingButton, &QPushButton::clicked, this, [this]() {
        if (assistantPanel->isVisible())
            assistantPanel->hide();
        else
            openAssistant();
    });

    preparePage(stationWindow);
    preparePage(technicienneWindow);
    preparePage(bureauxWindow);
    preparePage(equipmentWindow);
    preparePage(usersWindow);

    stack->addWidget(stationWindow);
    stack->addWidget(technicienneWindow);
    stack->addWidget(bureauxWindow);
    stack->addWidget(equipmentWindow);
    stack->addWidget(usersWindow);

    connect(technicienneWindow, &Technicienne::equipementsModifies,
            equipmentWindow, &WeatherWiseTest::reloadFromOracle);

    // Start on the login page and lock every other page
    showPage(usersWindow, usersButton);
    assistantFloatingButton->move(central->width() - assistantFloatingButton->width() - 22,
                                  central->height() - assistantFloatingButton->height() - 22);
    assistantPanel->resize(420, 560);
    assistantPanel->move(central->width() - assistantPanel->width() - 22,
                         central->height() - assistantFloatingButton->height() - assistantPanel->height() - 36);
    assistantPanel->raise();
    assistantFloatingButton->raise();

    QFrame *sidebar = findChild<QFrame *>("mainSidebar");
    const QList<QPushButton *> navButtons =
        sidebar ? sidebar->findChildren<QPushButton *>("navButton")
                : QList<QPushButton *>();

    for (QPushButton *button : navButtons)
        button->setEnabled(button == usersButton);
    assistantFloatingButton->setEnabled(false);

    // Unlock the sidebar only when the login page reports a successful login
    connect(usersWindow, &Gutilisateur::loginSucceeded, this,
            [this, navButtons]()
            {
                for (QPushButton *button : navButtons)
                    button->setEnabled(true);
                assistantFloatingButton->setEnabled(true);

                showPage(stationWindow, stationsButton);
            });

    // Lock the sidebar again when the user logs out
    connect(usersWindow, &Gutilisateur::loggedOut, this,
            [this, navButtons]()
            {
                for (QPushButton *button : navButtons)
                    button->setEnabled(button == usersButton);
                assistantFloatingButton->setEnabled(false);
                assistantPanel->hide();

                showPage(usersWindow, usersButton);
            });

#if SKIP_LOGIN_DEV
    // Mode développement : pas de connexion, tout le menu est débloqué
    for (QPushButton *button : navButtons)
        button->setEnabled(true);
    assistantFloatingButton->setEnabled(true);

    showPage(equipmentWindow, equipmentButton);
#endif

    // Connexion du clavier Arduino
    connect(arduinoKeypad.getserial(), &QSerialPort::readyRead, this,
            [this]() { lireArduino(); });
    connecterArduino();
}

QFrame *SmartWeatherWindow::createSidebar()
{
    QFrame *sidebar = new QFrame(this);

    sidebar->setObjectName("mainSidebar");
    sidebar->setFixedWidth(285);

    QVBoxLayout *layout = new QVBoxLayout(sidebar);

    layout->setContentsMargins(8, 22, 8, 16);
    layout->setSpacing(8);

    QLabel *logo = new QLabel("*", sidebar);
    logo->setObjectName("mainLogo");
    logo->setAlignment(Qt::AlignCenter);

    QLabel *title = new QLabel("SMART WEATHER\nMANAGEMENT", sidebar);
    title->setObjectName("mainTitle");
    title->setAlignment(Qt::AlignCenter);

    layout->addWidget(logo);
    layout->addWidget(title);
    layout->addSpacing(22);

    QPushButton *homeButton = createNavigationButton("Accueil");
    bureauButton = createNavigationButton("Gestion de bureau");
    equipmentButton = createNavigationButton("Gestion des equipements");
    techniciensButton = createNavigationButton("Gestion des techniciens");
    stationsButton = createNavigationButton("Gestion des stations");
    usersButton = createNavigationButton("Gestion des utilisateurs");

    layout->addWidget(homeButton);
    layout->addWidget(bureauButton);
    layout->addWidget(equipmentButton);
    layout->addWidget(techniciensButton);
    layout->addWidget(stationsButton);
    layout->addWidget(usersButton);
    layout->addStretch();
    layout->addWidget(createArduinoPanel(sidebar));

    connect(bureauButton, &QPushButton::clicked, this,
            [this]() { showPage(bureauxWindow, bureauButton); });

    connect(equipmentButton, &QPushButton::clicked, this,
            [this]() { showPage(equipmentWindow, equipmentButton); });

    connect(stationsButton, &QPushButton::clicked, this,
            [this]() { showPage(stationWindow, stationsButton); });

    connect(techniciensButton, &QPushButton::clicked, this,
            [this]() { showPage(technicienneWindow, techniciensButton); });

    connect(usersButton, &QPushButton::clicked, this,
            [this]() { showPage(usersWindow, usersButton); });


    sidebar->setStyleSheet(R"(
        #mainSidebar {
            background: #17467D;
        }

        #mainLogo {
            color: #FFD21F;
            font-size: 48px;
            font-weight: bold;
            background: transparent;
        }

        #mainTitle {
            color: white;
            font-size: 18px;
            font-weight: bold;
            background: transparent;
        }

        QPushButton#navButton {
            min-height: 48px;
            border: none;
            border-radius: 7px;
            padding-left: 22px;
            text-align: left;
            color: white;
            background: transparent;
            font-size: 14px;
        }

        QPushButton#navButton:hover {
            background: #2468B4;
        }

        QPushButton#navButton:disabled {
            color: rgba(255, 255, 255, 0.35);
            background: transparent;
        }

        QPushButton#navButton[active="true"] {
            background: #2F83D8;
            font-weight: bold;
        }
    )");

    return sidebar;
}

QPushButton *SmartWeatherWindow::createNavigationButton(const QString &text)
{
    QPushButton *button = new QPushButton(text, this);

    button->setObjectName("navButton");
    button->setProperty("active", false);
    button->setCursor(Qt::PointingHandCursor);

    return button;
}

void SmartWeatherWindow::preparePage(QWidget *page)
{
    QWidget *sidebar = page->findChild<QWidget *>("sidebar");

    if (sidebar)
    {
        sidebar->hide();
        sidebar->setFixedWidth(0);
    }

    QWidget *menu = page->findChild<QWidget *>("menu");

    if (menu)
    {
        menu->hide();
        menu->setFixedWidth(0);
    }
}

void SmartWeatherWindow::showPage(QWidget *page, QPushButton *activeButton)
{
    stack->setCurrentWidget(page);
    updateActiveButton(activeButton);
    if (page == stationWindow)
        currentInterfaceName = tr("Gestion des stations");
    else if (page == bureauxWindow)
        currentInterfaceName = tr("Gestion des bureaux");
    else if (page == equipmentWindow)
        currentInterfaceName = tr("Gestion des équipements");
    else if (page == technicienneWindow)
        currentInterfaceName = tr("Gestion des techniciens");
    else if (page == usersWindow)
        currentInterfaceName = tr("Gestion des utilisateurs");
    assistantWindow->setCurrentInterface(currentInterfaceName);
}

void SmartWeatherWindow::openAssistant()
{
    assistantWindow->setCurrentInterface(currentInterfaceName);
    assistantPanel->show();
    assistantPanel->raise();
    assistantFloatingButton->raise();
}

bool SmartWeatherWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == centralWidget() && event->type() == QEvent::Resize && assistantFloatingButton) {
        const int margin = 22;
        const int panelWidth = qMin(420, qMax(300, centralWidget()->width() - 32));
        const int panelHeight = qMin(560, qMax(360, centralWidget()->height() - 100));
        assistantPanel->resize(panelWidth, panelHeight);
        assistantPanel->move(centralWidget()->width() - panelWidth - margin,
                             centralWidget()->height() - assistantFloatingButton->height() - panelHeight - 36);
        assistantFloatingButton->move(centralWidget()->width() - assistantFloatingButton->width() - margin,
                                      centralWidget()->height() - assistantFloatingButton->height() - margin);
        if (assistantPanel->isVisible())
            assistantPanel->raise();
        assistantFloatingButton->raise();
    }
    return QMainWindow::eventFilter(watched, event);
}

void SmartWeatherWindow::updateActiveButton(QPushButton *activeButton)
{
    QPushButton *buttons[] = {
        bureauButton,
        equipmentButton,
        stationsButton,
        techniciensButton,
        usersButton,
    };

    for (QPushButton *button : buttons)
    {
        if (!button)
            continue;

        button->setProperty("active", button == activeButton);
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->update();
    }
}
//
// Protocole serie (9600 bauds, une ligne = un message termine par '\n') :
//   Arduino -> Qt :  "KEY:5"      chiffre tape sur le clavier
//                    "CLR"        saisie effacee (touche *)
//                    "ID:123"     saisie validee (touche #)
//   Qt -> Arduino :  "MSG:ligne1|ligne2"   texte a afficher sur le LCD

namespace {

// Le LCD HD44780 ne gere pas les accents : on les retire, on limite a 16 caracteres.
QString pourLcd(const QString &texte)
{
    QString propre;
    const QString decompose = texte.normalized(QString::NormalizationForm_D);
    for (const QChar &ch : decompose) {
        if (ch.category() == QChar::Mark_NonSpacing)
            continue;                                   // accent isole
        if (ch == QChar('|') || ch == QChar('\n') || ch == QChar('\r'))
            propre += ' ';
        else if (ch.unicode() >= 32 && ch.unicode() < 127)
            propre += ch;
        else
            propre += '?';
    }
    return propre.left(16);
}

}

QFrame *SmartWeatherWindow::createArduinoPanel(QWidget *parent)
{
    QFrame *panel = new QFrame(parent);
    panel->setObjectName("arduinoPanel");

    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(4);

    QLabel *titre = new QLabel("Technicien", panel);
    titre->setObjectName("arduinoTitle");

    lblArduinoEtat = new QLabel("Arduino : non connecte", panel);
    lblArduinoEtat->setObjectName("arduinoState");

    lblArduinoId = new QLabel("ID saisi : -", panel);
    lblArduinoId->setObjectName("arduinoId");

    lblArduinoResultat = new QLabel("En attente de saisie...", panel);
    lblArduinoResultat->setObjectName("arduinoResult");
    lblArduinoResultat->setWordWrap(true);

    QPushButton *reconnecter = new QPushButton("Reconnecter", panel);
    reconnecter->setObjectName("arduinoButton");
    reconnecter->setCursor(Qt::PointingHandCursor);
    connect(reconnecter, &QPushButton::clicked, this, [this]() { connecterArduino(); });

    layout->addWidget(titre);
    layout->addWidget(lblArduinoEtat);
    layout->addWidget(lblArduinoId);
    layout->addWidget(lblArduinoResultat);
    layout->addWidget(reconnecter);

    panel->setStyleSheet(R"(
        #arduinoPanel {
            background: #0F3560;
            border-radius: 8px;
        }
        #arduinoTitle {
            color: #FFD21F;
            font-weight: bold;
            font-size: 13px;
            background: transparent;
        }
        #arduinoState, #arduinoId, #arduinoResult {
            color: white;
            font-size: 12px;
            background: transparent;
        }
        #arduinoId {
            font-size: 16px;
            font-weight: bold;
        }
        QPushButton#arduinoButton {
            min-height: 26px;
            border: 1px solid rgba(255, 255, 255, 0.5);
            border-radius: 5px;
            color: white;
            background: transparent;
        }
        QPushButton#arduinoButton:hover {
            background: #2468B4;
        }
    )");

    return panel;
}

void SmartWeatherWindow::connecterArduino()
{
    arduinoKeypad.close_arduino();
    serialBuffer.clear();
    saisieId.clear();
    lblArduinoId->setText("ID saisi : -");

    switch (arduinoKeypad.connect_arduino()) {
    case 0:
        lblArduinoEtat->setText("Arduino : connecte (" + arduinoKeypad.getarduino_port_name() + ")");
        lblArduinoEtat->setStyleSheet("color: #7CFC9A;");
        break;
    case 1:
        lblArduinoEtat->setText("Arduino : port " + arduinoKeypad.getarduino_port_name()
                                + " occupe (fermez le moniteur serie de l'IDE Arduino)");
        lblArduinoEtat->setStyleSheet("color: #FFB347;");
        lblArduinoEtat->setWordWrap(true);
        break;
    default:
        lblArduinoEtat->setText("Arduino : carte introuvable (branchez le cable USB)");
        lblArduinoEtat->setStyleSheet("color: #FF7B7B;");
        lblArduinoEtat->setWordWrap(true);
        break;
    }
}

void SmartWeatherWindow::lireArduino()
{
    serialBuffer.append(arduinoKeypad.read_from_arduino());

    // Un message complet se termine par '\n' ; un message coupe attend la suite.
    int fin;
    while ((fin = serialBuffer.indexOf('\n')) != -1) {
        const QString ligne = QString::fromUtf8(serialBuffer.left(fin)).trimmed();
        serialBuffer.remove(0, fin + 1);

        if (!ligne.isEmpty())
            traiterLigneArduino(ligne);
    }
}

void SmartWeatherWindow::traiterLigneArduino(const QString &ligne)
{
    if (ligne.startsWith("KEY:")) {
        saisieId += ligne.mid(4).left(1);
        lblArduinoId->setText("ID saisi : " + saisieId);
    }
    else if (ligne == "CLR") {
        saisieId.clear();
        lblArduinoId->setText("ID saisi : -");
        lblArduinoResultat->setStyleSheet("");
        lblArduinoResultat->setText("En attente de saisie...");
    }
    else if (ligne.startsWith("ID:")) {
        saisieId = ligne.mid(3).trimmed();
        lblArduinoId->setText("ID saisi : " + saisieId);
        verifierTechnicien(saisieId);
    }
    // "READY" (demarrage de la carte) et toute autre ligne : ignorees
}

void SmartWeatherWindow::verifierTechnicien(const QString &idSaisi)
{
    // ID_TECHNICIEN est un VARCHAR2 enregistre sans zeros devant ("7", pas "007")
    QString id = idSaisi;
    bool numerique = false;
    const qlonglong valeur = idSaisi.toLongLong(&numerique);
    if (numerique)
        id = QString::number(valeur);

    // 1) le technicien existe-t-il ? quel est son statut ?
    QSqlQuery q;
    q.prepare("SELECT STATUT_TECHNICIEN FROM TECHNICIENS WHERE ID_TECHNICIEN = :id");
    q.bindValue(":id", id);

    if (!q.exec()) {
        qDebug() << "Arduino - requete technicien :" << q.lastError().text();
        afficherResultat("Erreur base", "de donnees", "#FF7B7B");
        return;
    }

    if (!q.next()) {
        afficherResultat("Technicien", "n'existe pas", "#FF7B7B");
        return;
    }

    const QString statut = q.value(0).toString().trimmed();

    // 2) technicien inactif
    if (statut.compare("Actif", Qt::CaseInsensitive) != 0) {
        afficherResultat("Technicien", "inactif", "#FFB347");
        return;
    }

    // 3) technicien actif : a-t-il un equipement "En maintenance" (table MAINTENIR) ?
    QSqlQuery qe;
    qe.prepare("SELECT E.TYPE_EQUIPEMENT "
               "FROM EQUIPEMENTS E "
               "JOIN MAINTENIR M ON M.ID_EQUIPEMENT = E.ID_EQUIPEMENT "
               "WHERE M.ID_TECHNICIEN = :id "
               "AND UPPER(TRIM(E.STATUT_EQUIPEMENT)) = 'EN MAINTENANCE' "
               "ORDER BY E.ID_EQUIPEMENT");
    qe.bindValue(":id", id);

    if (!qe.exec()) {
        qDebug() << "Arduino - requete equipements :" << qe.lastError().text();
        afficherResultat("Erreur base", "de donnees", "#FF7B7B");
        return;
    }

    QStringList types;
    while (qe.next())
        types << qe.value(0).toString().trimmed();

    if (types.isEmpty()) {
        afficherResultat("Technicien sans", "equipement", "#7CFC9A");
        return;
    }

    // Plusieurs equipements : le LCD n'a que 16 colonnes -> premier type + "(+N)"
    QString ligne2 = types.first();
    if (types.size() > 1) {
        const QString suffixe = QString(" (+%1)").arg(types.size() - 1);
        ligne2 = ligne2.left(16 - suffixe.size()) + suffixe;
    }
    afficherResultat("En maintenance:", ligne2, "#7CFC9A");
}

void SmartWeatherWindow::afficherResultat(const QString &ligne1, const QString &ligne2,
                                          const QString &couleur)
{
    // Interface Qt
    lblArduinoResultat->setStyleSheet("color: " + couleur + "; font-weight: bold;");
    lblArduinoResultat->setText(ligne1 + "\n" + ligne2);

    // Afficheur LCD
    envoyerVersLcd(ligne1, ligne2);
}

void SmartWeatherWindow::envoyerVersLcd(const QString &ligne1, const QString &ligne2)
{
    const QString message = "MSG:" + pourLcd(ligne1) + "|" + pourLcd(ligne2) + "\n";
    arduinoKeypad.write_to_arduino(message.toUtf8());
}