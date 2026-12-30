#include "smartweatherwindow.h"

#include "gbureaux.h"
#include "gutilisateur.h"
#include "stationwindow.h"
#include "technicienne.h"
#include "weatherwisetest.h"
#include "assistantwindow.h"
#include "rfidarduino.h"
#include "dashboardpage.h"
#include "habillage.h"
#include "identite.h"
#include "portsarduino.h"

#include <QSerialPort>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

#include <QDebug>
#include <QTimer>

#include <QFrame>
#include <QEvent>
#include <QColor>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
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
    rfid(new RfidArduino(this)),
    badgeLabel(nullptr),
    badgeTimer(new QTimer(this)),
    dashboardPage(new DashboardPage),
    lblArduinoEtat(nullptr),
    lblArduinoId(nullptr),
    lblArduinoResultat(nullptr),
    accueilButton(nullptr)
{
    setWindowTitle("SmartWeather");
    resize(1450, 850);
    setMinimumSize(1200, 700);

    QWidget *central = new QWidget(this);
    central->setObjectName("racine");
    central->setStyleSheet("QWidget#racine { background: #FFFFFF; }");

    QHBoxLayout *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(createSidebar());
    // Panneau de droite : bandeau badge (cache) + pages
    QWidget *rightPanel = new QWidget(central);
    QVBoxLayout *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    badgeLabel = new QLabel(rightPanel);
    badgeLabel->setAlignment(Qt::AlignCenter);
    badgeLabel->setMinimumHeight(50);
    badgeLabel->hide();

    badgeTimer->setSingleShot(true);
    connect(badgeTimer, &QTimer::timeout, badgeLabel, &QLabel::hide);

    rightLayout->addWidget(badgeLabel);
    rightLayout->addWidget(stack, 1);
    layout->addWidget(rightPanel, 1);

    setCentralWidget(central);

    central->installEventFilter(this);
    assistantPanel = new QFrame(central);
    assistantPanel->setObjectName(QStringLiteral("assistantFloatingPanel"));
    assistantPanel->setStyleSheet(QStringLiteral(
        "QFrame#assistantFloatingPanel { background:transparent; border:0; }"));
    auto *panelLayout = new QVBoxLayout(assistantPanel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->addWidget(assistantWindow);
    assistantPanel->hide();
    connect(assistantWindow, &AssistantWindow::closeRequested,
            assistantPanel, &QWidget::hide);

    assistantFloatingButton = new QPushButton(central);
    assistantFloatingButton->setIcon(QIcon(Identite::logo(56)));
    assistantFloatingButton->setIconSize(QSize(56, 56));
    assistantFloatingButton->setObjectName(QStringLiteral("assistantFloatingButton"));
    assistantFloatingButton->setToolTip(tr("Ouvrir l'assistant SmartWeather"));
    assistantFloatingButton->setCursor(Qt::PointingHandCursor);
    assistantFloatingButton->setFixedSize(56, 56);
    assistantFloatingButton->setStyleSheet(QStringLiteral(
        "QPushButton#assistantFloatingButton { background:transparent; border:0; "
        "border-radius:28px; padding:0; }"
        "QPushButton#assistantFloatingButton:hover { background:#DCF2F5; }"));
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
    Identite::habillerConnexion(usersWindow);
    Habillage::preparerUtilisateurs(usersWindow);

    // Nouveau design des quatre modules (la gestion des utilisateurs n'est pas touchee)
    Habillage::preparer(stationWindow);
    Habillage::preparer(technicienneWindow);
    Habillage::preparer(bureauxWindow);
    Habillage::preparer(equipmentWindow);

    stack->addWidget(stationWindow);
    stack->addWidget(technicienneWindow);
    stack->addWidget(bureauxWindow);
    stack->addWidget(equipmentWindow);
    stack->addWidget(usersWindow);
    stack->addWidget(dashboardPage);

    connect(technicienneWindow, &Technicienne::equipementsModifies,
            equipmentWindow, &WeatherWiseTest::reloadFromOracle);

    // Start on the login page and lock every other page
    showPage(usersWindow, usersButton);
    assistantPanel->raise();

    QFrame *sidebar = findChild<QFrame *>("mainSidebar");
    if (auto *menu = sidebar ? qobject_cast<QVBoxLayout *>(sidebar->layout()) : nullptr)
    {
        assistantFloatingButton->setObjectName(QStringLiteral("navButton"));
        assistantFloatingButton->setStyleSheet(QString());
        assistantFloatingButton->setText(QStringLiteral("  Nimbus, l'assistant"));
        assistantFloatingButton->setMinimumSize(0, 0);
        assistantFloatingButton->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        assistantFloatingButton->setIconSize(QSize(30, 30));
        menu->insertWidget(menu->count() - 1, assistantFloatingButton);   // au-dessus de Deconnexion
    }
    const QList<QPushButton *> navButtons =
        sidebar ? sidebar->findChildren<QPushButton *>("navButton")
                : QList<QPushButton *>();

    for (QPushButton *button : navButtons)
        button->setEnabled(button == usersButton);
    assistantFloatingButton->setEnabled(false);
    // Connexion en plein ecran : ni menu ni assistant avant l'authentification
    if (sidebar)
        sidebar->hide();

    // Unlock the sidebar only when the login page reports a successful login
    connect(usersWindow, &Gutilisateur::loginSucceeded, this,
            [this, navButtons, sidebar]()
            {
                if (sidebar)
                    sidebar->show();
                assistantFloatingButton->show();
                for (QPushButton *button : navButtons)
                    button->setEnabled(true);
                assistantFloatingButton->setEnabled(true);

                showPage(dashboardPage, accueilButton);
            });

    // Lock the sidebar again when the user logs out
    connect(usersWindow, &Gutilisateur::loggedOut, this,
            [this, navButtons, sidebar]()
            {
                if (sidebar)
                    sidebar->hide();
                assistantFloatingButton->hide();
                for (QPushButton *button : navButtons)
                    button->setEnabled(button == usersButton);
                assistantFloatingButton->setEnabled(false);
                assistantPanel->hide();

                showPage(usersWindow, usersButton);
            });

    // Lecteur RFID : UID recu -> recherche dans UTILISATEURS.UID_BADGE -> OK ou NO
    connect(rfid, &RfidArduino::accesAccorde, this,
            [this](const QString &uid)
            {
                qDebug() << "Badge autorise :" << uid;
                afficherBadge("✅ Badge autorisé : " + uid, "#2E9E5B");
            });
    connect(rfid, &RfidArduino::accesRefuse, this,
            [this](const QString &uid)
            {
                qDebug() << "Badge refuse :" << uid;
                afficherBadge("❌ Badge refusé : " + uid, "#D93A3A");
            });
    connect(rfid, &RfidArduino::erreur, this,
            [this](const QString &message)
            {
                qDebug() << "Arduino :" << message;
                afficherBadge("⚠ " + message, "#E08A00");
            });
    // Identification des 3 cartes (RFID, temperature, keypad) : ~4 s au demarrage.
    // Chaque carte est reconnue a ce qu'elle envoie, plus de numero COM en dur.
    const PortsArduino::Ports ports = PortsArduino::detecter();
    qDebug() << "[PortsArduino] RFID =" << ports.rfid
             << "| TEMP =" << ports.temperature
             << "| KEYPAD =" << ports.keypad;

    if (ports.rfid.isEmpty())
        afficherBadge("⚠ Lecteur RFID non détecté (câble USB de la carte RFID ?)", "#E08A00");
    else
        rfid->ouvrir(ports.rfid);

    // Keypad 4x4 + LCD 16x2
    connect(arduinoKeypad.getserial(), &QSerialPort::readyRead, this,
            [this]() { lireArduino(); });
    connecterArduino(ports.keypad);

#if SKIP_LOGIN_DEV
    // Mode développement : pas de connexion, tout le menu est débloqué
    for (QPushButton *button : navButtons)
        button->setEnabled(true);
    assistantFloatingButton->setEnabled(true);
    if (sidebar)
        sidebar->show();
    assistantFloatingButton->show();

    showPage(equipmentWindow, equipmentButton);
#endif
}

QFrame *SmartWeatherWindow::createSidebar()
{
    QFrame *sidebar = new QFrame(this);

    sidebar->setObjectName("mainSidebar");
    sidebar->setFixedWidth(236);

    QVBoxLayout *layout = new QVBoxLayout(sidebar);

    layout->setContentsMargins(12, 22, 12, 16);
    layout->setSpacing(8);

    QLabel *logo = new QLabel("⛅", sidebar);
    logo->setObjectName("mainLogo");
    logo->setAlignment(Qt::AlignCenter);

    QLabel *title = new QLabel("SMART WEATHER\nMANAGEMENT", sidebar);
    title->setObjectName("mainTitle");
    title->setAlignment(Qt::AlignCenter);

    layout->addWidget(logo);
    layout->addWidget(title);
    layout->addSpacing(22);

    QPushButton *homeButton = createNavigationButton("🏠   Accueil");
    bureauButton = createNavigationButton("🏢   Gestion des bureaux");
    equipmentButton = createNavigationButton("🔧   Gestion des équipements");
    techniciensButton = createNavigationButton("👷   Gestion des techniciens");
    stationsButton = createNavigationButton("📡   Gestion des stations");
    usersButton = createNavigationButton("👤   Gestion des utilisateurs");

    layout->addWidget(homeButton);
    accueilButton = homeButton;
    connect(accueilButton, &QPushButton::clicked, this,
            [this]() { showPage(dashboardPage, accueilButton); });
    layout->addWidget(bureauButton);
    layout->addWidget(equipmentButton);
    layout->addWidget(techniciensButton);
    layout->addWidget(stationsButton);
    layout->addWidget(usersButton);
    layout->addStretch();
    layout->addWidget(createArduinoPanel(sidebar));   // keypad + LCD (technicien)

    // Deconnexion : toujours en bas du menu, meme style que la navigation
    QPushButton *logoutButton = createNavigationButton("🚪   Déconnexion");
    layout->addWidget(logoutButton);
    connect(logoutButton, &QPushButton::clicked, this, [this]() {
        // Slot existant de la gestion des utilisateurs : il emet loggedOut()
        if (Identite::confirmerDeconnexion(this))
            QMetaObject::invokeMethod(usersWindow, "deconnecter");
    });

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
            background: #F5F8FA;
            border: none;
            border-radius: 24px;
            margin: 12px 0px 12px 12px;
        }

        #mainLogo {
            color: #F9B934;
            font-size: 46px;
            background: transparent;
        }

        #mainTitle {
            color: #1B2A41;
            font-size: 15px;
            font-weight: bold;
            background: transparent;
        }

        QPushButton#navButton {
            min-height: 46px;
            border: none;
            border-radius: 14px;
            padding-left: 14px;
            text-align: left;
            color: #5B6B7F;
            background: transparent;
            font-size: 13px;
        }

        QPushButton#navButton:hover {
            background: #EAF6F8;
            color: #1B2A41;
        }

        QPushButton#navButton:pressed {
            background: #D5EEF2;
        }

        QPushButton#navButton:disabled {
            color: #B6C2CF;
            background: transparent;
        }

        QPushButton#navButton[active="true"] {
            background: #DCF2F5;
            color: #117A8A;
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
    // Transition : une image de l'ancienne page s'efface sur la nouvelle
    QPixmap avant;
    if (stack->isVisible() && stack->currentWidget() != page)
        avant = stack->grab();

    stack->setCurrentWidget(page);
    updateActiveButton(activeButton);
    Habillage::afficher(page);

    if (!avant.isNull())
    {
        QLabel *voile = new QLabel(stack->parentWidget());
        voile->setAttribute(Qt::WA_TransparentForMouseEvents);
        voile->setPixmap(avant);
        voile->setGeometry(stack->geometry());
        auto *opacite = new QGraphicsOpacityEffect(voile);
        voile->setGraphicsEffect(opacite);
        voile->show();
        voile->raise();

        auto *fondu = new QPropertyAnimation(opacite, "opacity", voile);
        fondu->setStartValue(1.0);
        fondu->setEndValue(0.0);
        fondu->setDuration(280);
        connect(fondu, &QPropertyAnimation::finished, voile, &QObject::deleteLater);
        fondu->start();
    }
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
    else if (page == dashboardPage)
    {
        currentInterfaceName = tr("Accueil");
        dashboardPage->rafraichir(usersWindow->prenomConnecte(), usersWindow->roleConnecte());
    }
    assistantWindow->setCurrentInterface(currentInterfaceName);
}

void SmartWeatherWindow::afficherBadge(const QString &texte, const QString &couleurFond)
{
    badgeLabel->setText(texte);
    badgeLabel->setStyleSheet(
        QString("background: %1; color: white; font-size: 18px; font-weight: bold;")
            .arg(couleurFond));
    badgeLabel->show();
    badgeTimer->start(4000);
}

void SmartWeatherWindow::openAssistant()
{
    assistantWindow->setCurrentInterface(currentInterfaceName);
    const int largeur = qMin(390, centralWidget()->width() - 32);
    assistantPanel->resize(largeur, centralWidget()->height() - 24);
    assistantPanel->show();
    assistantPanel->raise();

    // Le panneau glisse depuis la droite
    auto *glisse = new QPropertyAnimation(assistantPanel, "pos", assistantPanel);
    glisse->setStartValue(QPoint(centralWidget()->width(), 12));
    glisse->setEndValue(QPoint(centralWidget()->width() - largeur - 12, 12));
    glisse->setDuration(260);
    glisse->setEasingCurve(QEasingCurve::OutCubic);
    glisse->start(QAbstractAnimation::DeleteWhenStopped);
}

bool SmartWeatherWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == centralWidget() && event->type() == QEvent::Resize && assistantFloatingButton) {
        const int panelWidth = qMin(390, centralWidget()->width() - 32);
        assistantPanel->resize(panelWidth, centralWidget()->height() - 24);
        assistantPanel->move(centralWidget()->width() - panelWidth - 12, 12);
        if (assistantPanel->isVisible())
            assistantPanel->raise();
    }
    return QMainWindow::eventFilter(watched, event);
}

// ======================================================================
// Keypad 4x4 + LCD 16x2 : verification d'un technicien par son ID
//
// Protocole serie (9600 bauds, une ligne = un message termine par '\n') :
//   Arduino -> Qt :  "KEY:5"      chiffre tape sur le clavier
//                    "CLR"        saisie effacee (touche *)
//                    "ID:123"     saisie validee (touche #)
//                    "READY"      demarrage de la carte (sert a l'identifier)
//   Qt -> Arduino :  "MSG:ligne1|ligne2"   texte a afficher sur le LCD
// ======================================================================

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

} // namespace

QFrame *SmartWeatherWindow::createArduinoPanel(QWidget *parent)
{
    QFrame *panel = new QFrame(parent);
    panel->setObjectName("arduinoPanel");

    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(4);

    QLabel *titre = new QLabel("Technicien (keypad)", panel);
    titre->setObjectName("arduinoTitle");

    lblArduinoEtat = new QLabel("Keypad : non connecté", panel);
    lblArduinoEtat->setObjectName("arduinoState");
    lblArduinoEtat->setWordWrap(true);

    lblArduinoId = new QLabel("ID saisi : -", panel);
    lblArduinoId->setObjectName("arduinoId");

    lblArduinoResultat = new QLabel("En attente de saisie...", panel);
    lblArduinoResultat->setObjectName("arduinoResult");
    lblArduinoResultat->setWordWrap(true);

    QPushButton *reconnecter = new QPushButton("Reconnecter", panel);
    reconnecter->setObjectName("arduinoButton");
    reconnecter->setCursor(Qt::PointingHandCursor);
    connect(reconnecter, &QPushButton::clicked, this, [this]() {
        arduinoKeypad.close_arduino();          // libere le port avant de re-sonder
        connecterArduino(PortsArduino::detecter().keypad);
    });

    layout->addWidget(titre);
    layout->addWidget(lblArduinoEtat);
    layout->addWidget(lblArduinoId);
    layout->addWidget(lblArduinoResultat);
    layout->addWidget(reconnecter);

    panel->setStyleSheet(R"(
        #arduinoPanel {
            background: #DCF2F5;
            border-radius: 14px;
        }
        #arduinoTitle {
            color: #117A8A;
            font-weight: bold;
            font-size: 12px;
            background: transparent;
        }
        #arduinoState, #arduinoResult {
            color: #1B2A41;
            font-size: 11px;
            background: transparent;
        }
        #arduinoId {
            color: #1B2A41;
            font-size: 15px;
            font-weight: bold;
            background: transparent;
        }
        QPushButton#arduinoButton {
            min-height: 26px;
            border: 1px solid #117A8A;
            border-radius: 8px;
            color: #117A8A;
            background: transparent;
        }
        QPushButton#arduinoButton:hover {
            background: #EAF6F8;
        }
    )");

    return panel;
}

void SmartWeatherWindow::connecterArduino(const QString &port)
{
    serialBuffer.clear();
    saisieId.clear();
    lblArduinoId->setText("ID saisi : -");

    switch (arduinoKeypad.connect_arduino(port)) {
    case 0:
        lblArduinoEtat->setText("Keypad : connecté (" + arduinoKeypad.getarduino_port_name() + ")");
        lblArduinoEtat->setStyleSheet("color: #1E8E5A;");
        break;
    case 1:
        lblArduinoEtat->setText("Keypad : port " + arduinoKeypad.getarduino_port_name()
                                + " occupé (fermez le moniteur série de l'IDE Arduino)");
        lblArduinoEtat->setStyleSheet("color: #C77700;");
        break;
    default:
        lblArduinoEtat->setText("Keypad : carte introuvable (câble USB ?)");
        lblArduinoEtat->setStyleSheet("color: #C0392B;");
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
        qDebug() << "Keypad - requete technicien :" << q.lastError().text();
        afficherResultat("Erreur base", "de donnees", "#C0392B");
        return;
    }

    if (!q.next()) {
        afficherResultat("Technicien", "n'existe pas", "#C0392B");
        return;
    }

    const QString statut = q.value(0).toString().trimmed();

    // 2) technicien inactif
    if (statut.compare("Actif", Qt::CaseInsensitive) != 0) {
        afficherResultat("Technicien", "inactif", "#C77700");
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
        qDebug() << "Keypad - requete equipements :" << qe.lastError().text();
        afficherResultat("Erreur base", "de donnees", "#C0392B");
        return;
    }

    QStringList types;
    while (qe.next())
        types << qe.value(0).toString().trimmed();

    if (types.isEmpty()) {
        afficherResultat("Technicien sans", "equipement", "#1E8E5A");
        return;
    }

    // Plusieurs equipements : le LCD n'a que 16 colonnes -> premier type + "(+N)"
    QString ligne2 = types.first();
    if (types.size() > 1) {
        const QString suffixe = QString(" (+%1)").arg(types.size() - 1);
        ligne2 = ligne2.left(16 - suffixe.size()) + suffixe;
    }
    afficherResultat("En maintenance:", ligne2, "#1E8E5A");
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

void SmartWeatherWindow::updateActiveButton(QPushButton *activeButton)
{
    QPushButton *buttons[] = {
        bureauButton,
        equipmentButton,
        stationsButton,
        techniciensButton,
        usersButton,
        accueilButton,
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
