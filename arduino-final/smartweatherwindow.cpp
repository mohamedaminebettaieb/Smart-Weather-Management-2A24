#include "smartweatherwindow.h"

#include "gbureaux.h"
#include "gutilisateur.h"
#include "stationwindow.h"
#include "technicienne.h"
#include "weatherwisetest.h"
#include "assistantwindow.h"
#include "rfidarduino.h"

#include <QDebug>
#include <QTimer>

#include <QFrame>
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
    rfid(new RfidArduino(this)),
    badgeLabel(nullptr),
    badgeTimer(new QTimer(this))
{
    setWindowTitle("SmartWeather");
    resize(1450, 850);
    setMinimumSize(1200, 700);

    QWidget *central = new QWidget(this);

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
    rfid->ouvrir(); // ou rfid->ouvrir("COM5") pour un port precis

#if SKIP_LOGIN_DEV
    // Mode développement : pas de connexion, tout le menu est débloqué
    for (QPushButton *button : navButtons)
        button->setEnabled(true);
    assistantFloatingButton->setEnabled(true);

    showPage(equipmentWindow, equipmentButton);
#endif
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
