#include "stationwindow.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFormLayout>

#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QVector>

#include <QMessageBox>
#include <QFileDialog>
#include <QPdfWriter>
#include <QPageLayout>
#include <QPageSize>

#include <QHeaderView>
#include <QAbstractItemView>
#include <QTableWidgetItem>

#include <QDate>
#include <QDateTime>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

namespace {
QString stationOrderColumn(const QString &sortOption)
{
    if (sortOption == QStringLiteral("Nom"))
        return QStringLiteral("UPPER(NOM_STATION)");
    if (sortOption == QStringLiteral("Localisation"))
        return QStringLiteral("UPPER(LOCALISATION_STATION)");
    if (sortOption == QStringLiteral("Date d'installation"))
        return QStringLiteral("DATE_INSTALLATION_STATION");
    if (sortOption == QStringLiteral("Statut"))
        return QStringLiteral("UPPER(STATUT_STATION)");
    return QStringLiteral("ID_STATION");
}

QString stationSearchPattern(QString search)
{
    search.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    search.replace(QStringLiteral("%"), QStringLiteral("\\%"));
    search.replace(QStringLiteral("_"), QStringLiteral("\\_"));
    return QLatin1Char('%') + search + QLatin1Char('%');
}
}


// ============================================================
// STATISTICS WIDGET
// ============================================================

StatisticsWidget::StatisticsWidget(QWidget *parent)
    : QWidget(parent),
    m_actifs(0),
    m_maintenance(0),
    m_horsService(0)
{
    setMinimumHeight(170);
}


void StatisticsWidget::setStatistics(int actifs,
                                     int maintenance,
                                     int horsService)
{
    m_actifs = actifs;
    m_maintenance = maintenance;
    m_horsService = horsService;

    update();
}


void StatisticsWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const int total = m_actifs + m_maintenance + m_horsService;

    // ========================================================
    // Géométrie : [ donut ]  [ légende ]  centré dans le widget
    // ========================================================

    const QFont legendFont("Arial", 9);
    const QFontMetrics fm(legendFont);

    struct Item { QColor color; QString text; };
    QVector<Item> items;

    if (total == 0)
    {
        items.append({ QColor("#DCE8F5"), "Aucune station" });
    }
    else
    {
        auto pct = [total](int n) {
            return static_cast<double>(n) / total * 100.0;
        };

        items.append({ QColor("#16A765"),
                      QString("Actifs : %1 (%2%)")
                          .arg(m_actifs).arg(pct(m_actifs), 0, 'f', 1) });

        items.append({ QColor("#FF9F43"),
                      QString("Maintenance : %1 (%2%)")
                          .arg(m_maintenance).arg(pct(m_maintenance), 0, 'f', 1) });

        items.append({ QColor("#EF4444"),
                      QString("Hors service : %1 (%2%)")
                          .arg(m_horsService).arg(pct(m_horsService), 0, 'f', 1) });
    }

    int textWidth = 0;
    for (const Item &it : items)
        textWidth = std::max(textWidth, fm.horizontalAdvance(it.text));

    const int dot = 10;          // diamètre de la pastille
    const int dotGap = 8;        // pastille -> texte
    const int gap = 24;          // donut -> légende
    const int legendWidth = dot + dotGap + textWidth;

    // Diamètre du donut : s'adapte à la hauteur et à la largeur disponibles
    int diameter = std::min(height() - 10, 150);
    diameter = std::min(diameter, width() - legendWidth - gap - 10);
    diameter = std::max(diameter, 60);

    const int blockWidth = diameter + gap + legendWidth;
    const double x0 = (width() - blockWidth) / 2.0;
    const double y0 = (height() - diameter) / 2.0;

    const QRectF pieRect(x0, y0, diameter, diameter);
    const double holeSize = diameter * 0.62;
    const QRectF holeRect(
        pieRect.center().x() - holeSize / 2.0,
        pieRect.center().y() - holeSize / 2.0,
        holeSize,
        holeSize
        );

    // ========================================================
    // Diagramme circulaire
    // ========================================================

    if (total == 0)
    {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#DCE8F5"), 12));
        painter.drawEllipse(pieRect.adjusted(6, 6, -6, -6));
    }
    else
    {
        const int startAngle = 90 * 16;

        const int actifAngle =
            qRound(static_cast<double>(m_actifs) / total * 360 * 16);

        const int maintenanceAngle =
            qRound(static_cast<double>(m_maintenance) / total * 360 * 16);

        const int horsServiceAngle =
            360 * 16 - actifAngle - maintenanceAngle;

        painter.setPen(Qt::NoPen);

        painter.setBrush(QColor("#16A765"));
        painter.drawPie(pieRect, startAngle, -actifAngle);

        painter.setBrush(QColor("#FF9F43"));
        painter.drawPie(pieRect, startAngle - actifAngle, -maintenanceAngle);

        painter.setBrush(QColor("#EF4444"));
        painter.drawPie(pieRect,
                        startAngle - actifAngle - maintenanceAngle,
                        -horsServiceAngle);

        // Trou central
        painter.setBrush(Qt::white);
        painter.drawEllipse(holeRect);
    }

    // ========================================================
    // Texte au centre du donut
    // ========================================================

    painter.setPen(QColor("#173B6C"));

    QFont numberFont("Arial", 22, QFont::Bold);
    painter.setFont(numberFont);

    painter.drawText(
        QRectF(holeRect.left(), holeRect.center().y() - 28, holeRect.width(), 32),
        Qt::AlignCenter,
        QString::number(total)
        );

    painter.setFont(QFont("Arial", 9));

    painter.drawText(
        QRectF(holeRect.left(), holeRect.center().y() + 4, holeRect.width(), 20),
        Qt::AlignCenter,
        "stations"
        );

    // ========================================================
    // Légende à droite du donut
    // ========================================================

    painter.setFont(legendFont);

    const int rowHeight = 28;
    const double legendX = x0 + diameter + gap;
    double rowY = height() / 2.0 - (items.size() * rowHeight) / 2.0;

    for (const Item &it : items)
    {
        const double cy = rowY + rowHeight / 2.0;

        painter.setPen(Qt::NoPen);
        painter.setBrush(it.color);
        painter.drawEllipse(QRectF(legendX, cy - dot / 2.0, dot, dot));

        painter.setPen(QColor("#234A78"));
        painter.drawText(
            QRectF(legendX + dot + dotGap, rowY, textWidth + 4, rowHeight),
            Qt::AlignVCenter | Qt::AlignLeft,
            it.text
            );

        rowY += rowHeight;
    }
}


// ============================================================
// STATION WINDOW
// ============================================================

StationWindow::StationWindow(QWidget *parent)
    : QMainWindow(parent),
      geocodingNetwork(nullptr),
      geocodingReply(nullptr),
      geocodingDebounceTimer(nullptr),
      geocodingGeneration(0),
      lastGeocodingRequestMs(0),
      temperatureSerialPort(new QSerialPort(this)),
      temperatureTimeoutTimer(new QTimer(this)),
      temperatureStatusLabel(nullptr)
{
    setWindowTitle(
        "SmartWeather - Gestion des stations"
        );

    resize(1450, 850);

    setMinimumSize(1200, 700);

    setupUI();

    geocodingNetwork = new QNetworkAccessManager(this);
    geocodingDebounceTimer = new QTimer(this);
    geocodingDebounceTimer->setSingleShot(true);
    connect(geocodingDebounceTimer, &QTimer::timeout,
            this, &StationWindow::requestGeocoding);

    setupStyle();

    loadBureauxFromDatabase();

    loadStationsFromDatabase();

    refreshTable();

    updateStatistics();

    updateLocationList();
}


// ============================================================
// SETUP UI
// ============================================================

void StationWindow::setupUI()
{
    centralWidget = new QWidget(this);

    setCentralWidget(centralWidget);

    QHBoxLayout *mainLayout =
        new QHBoxLayout(centralWidget);

    mainLayout->setContentsMargins(
        0,
        0,
        0,
        0
        );

    mainLayout->setSpacing(0);


    // ========================================================
    // SIDEBAR
    // ========================================================

    QWidget *sidebar = createSidebar();

    sidebar->setFixedWidth(235);

    mainLayout->addWidget(sidebar);


    // ========================================================
    // PARTIE DROITE
    // ========================================================

    QWidget *content = new QWidget;

    QVBoxLayout *contentLayout =
        new QVBoxLayout(content);

    contentLayout->setContentsMargins(
        0,
        0,
        0,
        15
        );

    contentLayout->setSpacing(12);


    // Header
    contentLayout->addWidget(
        createHeader()
        );


    QWidget *body = new QWidget;
    QVBoxLayout *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(20, 0, 20, 0);
    bodyLayout->setSpacing(12);


    // Formulaire
    bodyLayout->addWidget(
        createStationForm()
        );


    // Barre d'actions
    bodyLayout->addWidget(
        createActionBar()
        );


    // ========================================================
    // PARTIE CENTRALE
    // ========================================================

    QHBoxLayout *bottomLayout =
        new QHBoxLayout;

    bottomLayout->setSpacing(12);


    // Liste
    QGroupBox *listBox =
        createStationList();

    bottomLayout->addWidget(
        listBox,
        7
        );


    // Colonne droite
    QVBoxLayout *rightColumn =
        new QVBoxLayout;

    rightColumn->setSpacing(12);


    QGroupBox *statsBox =
        createStatistics();

    rightColumn->addWidget(
        statsBox,
        5
        );


    QGroupBox *locationBox =
        createLocationBox();

    rightColumn->addWidget(
        locationBox,
        4
        );


    bottomLayout->addLayout(
        rightColumn,
        3
        );


    bodyLayout->addLayout(
        bottomLayout,
        1
        );

    contentLayout->addWidget(body, 1);


    mainLayout->addWidget(
        content,
        1
        );
}


// ============================================================
// SIDEBAR
// ============================================================

QWidget *StationWindow::createSidebar()
{
    QWidget *sidebar =
        new QWidget;

    sidebar->setObjectName(
        "sidebar"
        );


    QVBoxLayout *layout =
        new QVBoxLayout(sidebar);

    layout->setContentsMargins(
        10,
        25,
        10,
        20
        );

    layout->setSpacing(8);


    // Logo soleil
    QLabel *logo =
        new QLabel("☀");

    logo->setAlignment(
        Qt::AlignCenter
        );

    logo->setStyleSheet(
        "font-size: 48px;"
        "color: #FFD21F;"
        );

    layout->addWidget(logo);


    // Nom
    QLabel *title =
        new QLabel(
            "SMART WEATHER\nMANAGEMENT"
            );

    title->setAlignment(
        Qt::AlignCenter
        );

    title->setStyleSheet(
        "color: white;"
        "font-size: 18px;"
        "font-weight: bold;"
        "padding-bottom: 30px;"
        );

    layout->addWidget(title);


    // Accueil
    QPushButton *home =
        new QPushButton(
            "⌂   Accueil"
            );

    home->setObjectName(
        "sideButton"
        );

    layout->addWidget(home);


    // Gestion stations
    QPushButton *stationsButton =
        new QPushButton(
            "☁   Gestion des stations"
            );

    stationsButton->setObjectName(
        "sideButtonActive"
        );

    layout->addWidget(
        stationsButton
        );


    // Équipements
    QPushButton *office =
        new QPushButton(
            "Bureau   Gestion de bureau"
            );

    office->setObjectName(
        "sideButton"
        );

    layout->addWidget(
        office
        );


    QPushButton *equipment =
        new QPushButton(
            "⚙   Gestion des équipements"
            );

    equipment->setObjectName(
        "sideButton"
        );

    layout->addWidget(
        equipment
        );


    // Techniciens
    QPushButton *technicians =
        new QPushButton(
            "♟   Gestion des techniciens"
            );

    technicians->setObjectName(
        "sideButton"
        );

    layout->addWidget(
        technicians
        );

    // Utilisateurs
    QPushButton *users =
        new QPushButton(
            "♟   Gestion des utilisateurs"
            );

    users->setObjectName(
        "sideButton"
        );

    layout->addWidget(
        users
        );


    layout->addStretch();


    QPushButton *settings =
        new QPushButton(
            "⚙   Paramètres"
            );

    settings->setObjectName(
        "sideButton"
        );

    layout->addWidget(
        settings
        );


    return sidebar;
}


// ============================================================
// HEADER
// ============================================================

QWidget *StationWindow::createHeader()
{
    QWidget *header =
        new QWidget;

    header->setObjectName(
        "header"
        );

    header->setFixedHeight(82);


    QHBoxLayout *layout =
        new QHBoxLayout(header);

    layout->setContentsMargins(
        25,
        8,
        25,
        8
        );


    QVBoxLayout *titles =
        new QVBoxLayout;

    QLabel *title =
        new QLabel(
            "Gestion des stations"
            );

    title->setObjectName(
        "headerTitle"
        );


    QLabel *subtitle =
        new QLabel(
            "Gérez les stations météorologiques et leurs informations"
            );

    subtitle->setObjectName(
        "headerSubtitle"
        );


    titles->addWidget(title);

    titles->addWidget(subtitle);


    layout->addLayout(
        titles
        );

    layout->addStretch();


    QLabel *date =
        new QLabel(
            QDate::currentDate()
                .toString("dd/MM/yyyy")
            );

    date->setStyleSheet(
        "color: white;"
        "font-weight: bold;"
        "font-size: 14px;"
        );


    QLabel *separator =
        new QLabel("  •  ");

    separator->setStyleSheet(
        "color: white;"
        );


    QLabel *admin =
        new QLabel(
            "Administrateur ▼"
            );

    admin->setStyleSheet(
        "color: white;"
        "font-weight: bold;"
        );


    layout->addWidget(date);

    layout->addWidget(separator);

    layout->addWidget(admin);


    return header;
}


// ============================================================
// FORMULAIRE STATION
// ============================================================

QGroupBox *StationWindow::createStationForm()
{
    QGroupBox *box =
        new QGroupBox(
            "☁   Informations de la station"
            );


    QGridLayout *layout =
        new QGridLayout(box);

    layout->setContentsMargins(
        20,
        25,
        20,
        18
        );

    layout->setHorizontalSpacing(12);

    layout->setVerticalSpacing(10);


    // ========================================================
    // ID
    // ========================================================

    QLabel *idLabel =
        new QLabel("ID Station :");

    idEdit =
        new QSpinBox;

    idEdit->setRange(
        1,
        999999
        );

    idEdit->setValue(1);


    // ========================================================
    // NOM
    // ========================================================

    QLabel *nomLabel =
        new QLabel("Nom :");

    nomEdit =
        new QLineEdit;

    nomEdit->setPlaceholderText(
        "Nom de la station"
        );


    // ========================================================
    // LOCALISATION
    // ========================================================

    QLabel *localisationLabel =
        new QLabel("Localisation :");

    localisationEdit =
        new QLineEdit;

    localisationEdit->setPlaceholderText(
        "Ville / localisation"
        );


    // ========================================================
    // LATITUDE
    // ========================================================

    QLabel *latitudeLabel =
        new QLabel("Latitude :");

    latitudeEdit =
        new QDoubleSpinBox;

    latitudeEdit->setRange(
        -90,
        90
        );

    latitudeEdit->setDecimals(4);

    latitudeEdit->setSingleStep(
        0.0001
        );


    // ========================================================
    // LONGITUDE
    // ========================================================

    QLabel *longitudeLabel =
        new QLabel("Longitude :");

    longitudeEdit =
        new QDoubleSpinBox;

    longitudeEdit->setRange(
        -180,
        180
        );

    longitudeEdit->setDecimals(4);

    longitudeEdit->setSingleStep(
        0.0001
        );


    // ========================================================
    // DATE
    // ========================================================

    QLabel *dateLabel =
        new QLabel(
            "Date d'installation :"
            );

    dateInstallationEdit =
        new QDateEdit;

    dateInstallationEdit->setCalendarPopup(
        true
        );

    dateInstallationEdit->setDate(
        QDate::currentDate()
        );

    dateInstallationEdit->setDisplayFormat(
        "dd/MM/yyyy"
        );


    // ========================================================
    // TYPE
    // ========================================================

    QLabel *typeLabel =
        new QLabel(
            "Type de station :"
            );

    typeCombo =
        new QComboBox;

    typeCombo->addItems(
        QStringList()
        << "Automatique"
        << "Manuelle"
        << "Hybride"
        );


    // ========================================================
    // ETAT
    // ========================================================

    QLabel *etatLabel =
        new QLabel(
            "Statut :"
            );

    etatCombo =
        new QComboBox;

    etatCombo->addItems(
        QStringList()
        << "Actif"
        << "Maintenance"
        << "Hors service"
        );

    QLabel *bureauLabel = new QLabel("Bureau :");
    comboBoxBureau = new QComboBox;
    comboBoxBureau->setObjectName("comboBoxBureau");
    comboBoxBureau->addItem("Sélectionnez un bureau", QVariant());
    QPushButton *recommendBureauButton = new QPushButton("Recommander un bureau");
    bureauRecommendationLabel = new QLabel;
    bureauRecommendationLabel->setWordWrap(true);
    bureauRecommendationLabel->setObjectName("bureauRecommendationLabel");
    bureauRecommendationLabel->setStyleSheet("color: #486581; font-size: 12px;");
    connect(recommendBureauButton, &QPushButton::clicked,
            this, &StationWindow::recommendBureau);
    QLabel *osmAttributionLabel = new QLabel(
        "Géocodage : <a href=\"https://www.openstreetmap.org/copyright\">© OpenStreetMap contributors</a> / Nominatim");
    osmAttributionLabel->setOpenExternalLinks(true);
    osmAttributionLabel->setTextFormat(Qt::RichText);
    osmAttributionLabel->setStyleSheet("color: #718096; font-size: 10px;");
    geocodingStatusLabel = new QLabel("Saisissez une localité tunisienne pour rechercher ses coordonnées.");
    geocodingStatusLabel->setWordWrap(true);
    geocodingStatusLabel->setStyleSheet("color: #718096; font-size: 11px;");

    connect(localisationEdit, &QLineEdit::textEdited,
            this, &StationWindow::scheduleGeocoding);
    connect(localisationEdit, &QLineEdit::editingFinished, this, [this]() {
        if (localisationEdit->text().trimmed().isEmpty())
            return;
        geocodingDebounceTimer->stop();
        requestGeocoding();
    });


    // ========================================================
    // Placement
    // ========================================================

    layout->addWidget(
        idLabel,
        0,
        0
        );

    layout->addWidget(
        idEdit,
        0,
        1
        );


    layout->addWidget(
        nomLabel,
        0,
        2
        );

    layout->addWidget(
        nomEdit,
        0,
        3
        );


    layout->addWidget(
        localisationLabel,
        1,
        0
        );

    layout->addWidget(
        localisationEdit,
        1,
        1
        );


    layout->addWidget(
        latitudeLabel,
        1,
        2
        );

    layout->addWidget(
        latitudeEdit,
        1,
        3
        );


    layout->addWidget(
        longitudeLabel,
        2,
        0
        );

    layout->addWidget(
        longitudeEdit,
        2,
        1
        );


    layout->addWidget(
        dateLabel,
        2,
        2
        );

    layout->addWidget(
        dateInstallationEdit,
        2,
        3
        );


    layout->addWidget(
        typeLabel,
        3,
        0
        );

    layout->addWidget(
        typeCombo,
        3,
        1
        );


    layout->addWidget(
        etatLabel,
        3,
        2
        );

    layout->addWidget(
        etatCombo,
        3,
        3
        );

    layout->addWidget(bureauLabel, 4, 0);
    layout->addWidget(comboBoxBureau, 4, 1, 1, 2);
    layout->addWidget(recommendBureauButton, 4, 3);
    layout->addWidget(bureauRecommendationLabel, 5, 1, 1, 3);
    layout->addWidget(osmAttributionLabel, 6, 1, 1, 3);
    layout->addWidget(geocodingStatusLabel, 7, 1, 1, 3);


    layout->setColumnStretch(
        1,
        1
        );

    layout->setColumnStretch(
        3,
        2
        );


    return box;
}


// ============================================================
// BARRE ACTIONS
// ============================================================

QGroupBox *StationWindow::createActionBar()
{
    QGroupBox *box =
        new QGroupBox;

    QHBoxLayout *layout =
        new QHBoxLayout(box);

    layout->setContentsMargins(
        12,
        10,
        12,
        10
        );


    QPushButton *addButton =
        new QPushButton(
            "＋  Ajouter"
            );

    addButton->setObjectName(
        "primaryButton"
        );


    QPushButton *modifyButton =
        new QPushButton(
            "✎  Modifier"
            );


    QPushButton *deleteButton =
        new QPushButton(
            "▣  Supprimer"
            );

    deleteButton->setObjectName(
        "deleteButton"
        );


    QPushButton *clearButton =
        new QPushButton(
            "↻  Vider"
            );

    QPushButton *temperatureButton = new QPushButton("Température actuelle");
    temperatureButton->setToolTip("Lire la température mesurée par le capteur DHT11");

    temperatureStatusLabel = new QLabel("Température : —");
    temperatureStatusLabel->setToolTip("Température mesurée physiquement par le capteur DHT11");


    layout->addWidget(
        addButton
        );

    layout->addWidget(
        modifyButton
        );

    layout->addWidget(
        deleteButton
        );

    layout->addWidget(
        clearButton
        );

    layout->addWidget(temperatureButton);
    layout->addWidget(temperatureStatusLabel);


    layout->addSpacing(20);


    QLabel *sortLabel =
        new QLabel(
            "Trier par"
            );

    sortCombo =
        new QComboBox;

    sortCombo->addItems(
        QStringList()
        << "Nom"
        << "ID"
        << "Localisation"
        << "Date d'installation"
        << "Statut"
        );

    sortCombo->setMinimumWidth(
        160
        );


    QPushButton *sortButton =
        new QPushButton(
            "Trier"
            );


    layout->addWidget(
        sortLabel
        );

    layout->addWidget(
        sortCombo
        );

    layout->addWidget(
        sortButton
        );


    layout->addStretch();


    searchEdit =
        new QLineEdit;

    searchEdit->setPlaceholderText(
        "Rechercher une station..."
        );

    searchEdit->setMinimumWidth(
        220
        );


    QPushButton *searchButton =
        new QPushButton(
            "🔍"
            );

    searchButton->setFixedWidth(
        50
        );


    QPushButton *exportButton =
        new QPushButton(
            "Exporter en PDF"
            );


    layout->addWidget(
        searchEdit
        );

    layout->addWidget(
        searchButton
        );

    layout->addWidget(
        exportButton
        );


    // ========================================================
    // Connections
    // ========================================================

    connect(
        addButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            addStation();
        }
        );


    connect(
        modifyButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            modifyStation();
        }
        );


    connect(
        deleteButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            deleteStation();
        }
        );


    connect(
        clearButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            clearForm();
        }
        );

    connect(temperatureButton, &QPushButton::clicked,
            this, &StationWindow::readSensorTemperature);


    connect(
        sortButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            sortStations();
        }
        );


    connect(
        searchButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            searchStations();
        }
        );


    connect(
        searchEdit,
        &QLineEdit::returnPressed,
        this,
        [this]()
        {
            searchStations();
        }
        );


    connect(
        exportButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            exportStations();
        }
        );

    temperatureTimeoutTimer->setSingleShot(true);
    connect(temperatureTimeoutTimer, &QTimer::timeout, this, [this]() {
        finishTemperatureRead("Lecture impossible : aucune température valide reçue du capteur.");
    });
    connect(temperatureSerialPort, &QSerialPort::readyRead,
            this, &StationWindow::handleTemperatureSerialData);
    connect(temperatureSerialPort, &QSerialPort::errorOccurred, this,
            [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError && temperatureSerialPort->isOpen())
            finishTemperatureRead("Erreur de communication série : " + temperatureSerialPort->errorString());
    });


    return box;
}

void StationWindow::readSensorTemperature()
{
    if (temperatureSerialPort->isOpen()) {
        temperatureStatusLabel->setText("Lecture du capteur en cours…");
        return;
    }

    QString arduinoPort;
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        const QString identity = (info.portName() + QLatin1Char(' ') + info.description()
                                  + QLatin1Char(' ') + info.manufacturer()).toLower();
        const quint16 vendorId = info.hasVendorIdentifier() ? info.vendorIdentifier() : 0;
        if (identity.contains("arduino") || identity.contains("ch340")
            || identity.contains("usb serial") || identity.contains("ftdi")
            || vendorId == 0x2341 || vendorId == 0x2A03
            || vendorId == 0x1A86 || vendorId == 0x0403) {
            arduinoPort = info.portName();
            break;
        }
    }

    if (ports.isEmpty()) {
        temperatureStatusLabel->setText("Arduino non connecté");
        return;
    }
    if (arduinoPort.isEmpty() && ports.size() == 1)
        arduinoPort = ports.first().portName();
    if (arduinoPort.isEmpty()) {
        temperatureStatusLabel->setText("Arduino introuvable");
        temperatureStatusLabel->setToolTip("Vérifiez la connexion USB et le pilote de l'Arduino.");
        return;
    }

    temperatureSerialPort->setPortName(arduinoPort);
    temperatureSerialPort->setBaudRate(QSerialPort::Baud9600);
    temperatureSerialPort->setDataBits(QSerialPort::Data8);
    temperatureSerialPort->setParity(QSerialPort::NoParity);
    temperatureSerialPort->setStopBits(QSerialPort::OneStop);
    temperatureSerialPort->setFlowControl(QSerialPort::NoFlowControl);
    temperatureSerialBuffer.clear();

    if (!temperatureSerialPort->open(QIODevice::ReadOnly)) {
        temperatureStatusLabel->setText("Port indisponible : " + temperatureSerialPort->errorString());
        return;
    }

    temperatureStatusLabel->setText("Lecture en cours…");
    temperatureTimeoutTimer->start(7000);
}

void StationWindow::handleTemperatureSerialData()
{
    temperatureSerialBuffer.append(QString::fromLatin1(temperatureSerialPort->readAll()));
    if (temperatureSerialBuffer.size() > 4096)
        temperatureSerialBuffer = temperatureSerialBuffer.right(1024);

    int newline = -1;
    while ((newline = temperatureSerialBuffer.indexOf(QLatin1Char('\n'))) >= 0) {
        const QString line = temperatureSerialBuffer.left(newline).trimmed();
        temperatureSerialBuffer.remove(0, newline + 1);
        if (!line.startsWith(QStringLiteral("TEMP:"))) {
            if (line == QStringLiteral("ERR:SENSOR")) {
                finishTemperatureRead("Lecture invalide : vérifiez le capteur DHT11.");
                return;
            }
            continue;
        }

        bool ok = false;
        const double value = line.mid(5).trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(value) || value < 0.0 || value > 50.0) {
            finishTemperatureRead("Valeur invalide reçue du capteur DHT11.");
            return;
        }
        finishTemperatureRead(QString("Température : %1 °C")
                                  .arg(value, 0, 'f', 1));
        return;
    }
}

void StationWindow::finishTemperatureRead(const QString &message)
{
    temperatureTimeoutTimer->stop();
    if (temperatureSerialPort->isOpen())
        temperatureSerialPort->close();
    temperatureSerialBuffer.clear();
    temperatureStatusLabel->setText(message);
}


// ============================================================
// LISTE STATIONS
// ============================================================

QGroupBox *StationWindow::createStationList()
{
    QGroupBox *box =
        new QGroupBox(
            "▤   Liste des stations"
            );


    QVBoxLayout *layout =
        new QVBoxLayout(box);

    layout->setContentsMargins(
        15,
        15,
        15,
        12
        );


    QLabel *instruction =
        new QLabel(
            "Sélectionnez une ligne pour modifier les informations"
            );

    instruction->setAlignment(
        Qt::AlignRight
        );

    instruction->setStyleSheet(
        "color: #7B8CA5;"
        "font-size: 11px;"
        );


    layout->addWidget(
        instruction
        );


    table =
        new QTableWidget;

    table->setColumnCount(8);

    table->setHorizontalHeaderLabels(
        QStringList()
        << "ID"
        << "Nom"
        << "Localisation"
        << "Latitude"
        << "Longitude"
        << "Date d'installation"
        << "Type"
        << "Statut"
        );


    table->setSelectionBehavior(
        QAbstractItemView::SelectRows
        );

    table->setSelectionMode(
        QAbstractItemView::SingleSelection
        );

    table->setEditTriggers(
        QAbstractItemView::NoEditTriggers
        );

    table->setAlternatingRowColors(
        true
        );

    table->verticalHeader()->setVisible(
        true
        );

    table->horizontalHeader()
        ->setStretchLastSection(true);

    table->horizontalHeader()
        ->setSectionResizeMode(
            QHeaderView::Interactive
            );

    table->setColumnWidth(0, 55);
    table->setColumnWidth(1, 145);
    table->setColumnWidth(2, 120);
    table->setColumnWidth(3, 85);
    table->setColumnWidth(4, 85);
    table->setColumnWidth(5, 125);
    table->setColumnWidth(6, 105);


    layout->addWidget(
        table
        );


    totalLabel =
        new QLabel(
            "0 station(s) trouvée(s)"
            );

    totalLabel->setStyleSheet(
        "font-weight: bold;"
        "color: #173B6C;"
        );


    layout->addWidget(
        totalLabel
        );


    connect(
        table,
        &QTableWidget::cellClicked,
        this,
        [this](int row, int)
        {
            Q_UNUSED(row);

            fillFormFromSelectedRow();
        }
        );


    return box;
}


// ============================================================
// STATISTIQUES
// ============================================================

QGroupBox *StationWindow::createStatistics()
{
    QGroupBox *box = new QGroupBox;


    QVBoxLayout *layout =
        new QVBoxLayout(box);

    layout->setContentsMargins(
        10,
        10,
        10,
        10
        );

    QLabel *title = new QLabel("📊  Statistiques des stations");
    title->setObjectName("cardTitle");
    layout->addWidget(title);

    statisticsWidget =
        new StatisticsWidget;


    layout->addWidget(
        statisticsWidget
        );


    return box;
}


// ============================================================
// LOCALISATION
// ============================================================

QGroupBox *StationWindow::createLocationBox()
{
    QGroupBox *box = new QGroupBox;


    QVBoxLayout *layout =
        new QVBoxLayout(box);

    layout->setContentsMargins(
        12,
        10,
        12,
        12
        );

    QLabel *boxTitle =
        new QLabel("📍  Localisation géographique – Tunisie");
    boxTitle->setObjectName("cardTitle");
    layout->addWidget(boxTitle);


    QLabel *locationTitle =
        new QLabel(
            "Stations installées"
            );

    locationTitle->setStyleSheet(
        "font-size: 14px;"
        "font-weight: bold;"
        "color: #173B6C;"
        );


    layout->addWidget(
        locationTitle
        );


    QLabel *locationList =
        new QLabel;

    locationList->setObjectName(
        "locationList"
        );

    locationList->setWordWrap(
        true
        );

    locationList->setAlignment(
        Qt::AlignTop
        );

    layout->addWidget(
        locationList
        );


    return box;
}


// ============================================================
// STYLE
// ============================================================

void StationWindow::setupStyle()
{
    QString style = R"(
        QMainWindow {
            background: #F4F7FB;
        }

        QWidget {
            font-family: Arial;
            font-size: 13px;
            color: #173B6C;
        }

        #sidebar {
            background: #174481;
        }

        #sideButton,
        #sideButtonActive {
            border: none;
            border-radius: 7px;
            padding: 12px;
            text-align: left;
            font-size: 13px;
        }

        #sideButton {
            background: transparent;
            color: white;
        }

        #sideButton:hover {
            background: #24589A;
        }

        #sideButtonActive {
            background: #2E7BD6;
            color: white;
            font-weight: bold;
        }

        #header {
            background: #287ACB;
            border-bottom-left-radius: 2px;
            border-bottom-right-radius: 2px;
        }

        #headerTitle {
            color: white;
            font-size: 25px;
            font-weight: bold;
        }

        #headerSubtitle {
            color: #E5F1FF;
            font-size: 12px;
        }

        #cardTitle {
            color: #173B6C;
            font-size: 15px;
            font-weight: bold;
        }

        QGroupBox {
            background: white;
            border: 1px solid #D5E1EF;
            border-radius: 9px;
            margin-top: 5px;
            font-weight: bold;
            font-size: 15px;
            color: #173B6C;
        }

        QGroupBox::title {
            subcontrol-origin: margin;
            left: 14px;
            padding: 0 7px;
            background: white;
        }

        QLineEdit,
        QSpinBox,
        QDoubleSpinBox,
        QDateEdit,
        QComboBox {
            background: white;
            border: 1px solid #C9D8E9;
            border-radius: 6px;
            padding: 8px;
            min-height: 20px;
        }

        QLineEdit:focus,
        QSpinBox:focus,
        QDoubleSpinBox:focus,
        QDateEdit:focus,
        QComboBox:focus {
            border: 2px solid #287ACB;
        }

        QPushButton {
            background: white;
            color: #173B6C;
            border: 1px solid #C7D7E9;
            border-radius: 6px;
            padding: 9px 15px;
            min-height: 20px;
        }

        QPushButton:hover {
            background: #EEF6FF;
            border-color: #287ACB;
        }

        #primaryButton {
            background: #246FD0;
            color: white;
            border: none;
            font-weight: bold;
        }

        #primaryButton:hover {
            background: #195FB9;
        }

        #deleteButton {
            color: #E53935;
        }

        QTableWidget {
            background: white;
            border: 1px solid #D5E1EF;
            gridline-color: #E0E7EF;
            selection-background-color: #DCEEFF;
            selection-color: #173B6C;
            alternate-background-color: #F8FAFD;
        }

        QHeaderView::section {
            background: #EDF3F9;
            color: #173B6C;
            font-weight: bold;
            border: none;
            border-right: 1px solid #DCE5EF;
            border-bottom: 1px solid #DCE5EF;
            padding: 9px;
        }

        QTableWidget::item {
            padding: 6px;
        }

        #locationList {
            background: #EAF5FD;
            border-radius: 8px;
            padding: 15px;
            color: #315A83;
        }
    )";

    setStyleSheet(style);
}


// ============================================================
// DEMO DATA
// ============================================================

bool StationWindow::loadStationsFromDatabase(const QString &search,
                                             const QString &sortOption)
{
    QVector<Station> loadedStations;

    QSqlQuery query(QSqlDatabase::database());
    QString sql =
        "SELECT ID_STATION, NOM_STATION, LOCALISATION_STATION, LATITUDE, LONGITUDE, "
        "DATE_INSTALLATION_STATION, TYPE_STATION, STATUT_STATION, ID_BUREAU "
        "FROM STATIONS";
    const QString trimmedSearch = search.trimmed();
    if (!trimmedSearch.isEmpty())
    {
        sql += " WHERE UPPER(TO_CHAR(ID_STATION)) LIKE UPPER(?) ESCAPE '\\' "
               "OR UPPER(NOM_STATION) LIKE UPPER(?) ESCAPE '\\' "
               "OR UPPER(LOCALISATION_STATION) LIKE UPPER(?) ESCAPE '\\' "
               "OR UPPER(TYPE_STATION) LIKE UPPER(?) ESCAPE '\\' "
               "OR UPPER(STATUT_STATION) LIKE UPPER(?) ESCAPE '\\'";
    }
    sql += " ORDER BY " + stationOrderColumn(sortOption);

    const bool prepared = query.prepare(sql);
    if (prepared && !trimmedSearch.isEmpty())
    {
        const QString pattern = stationSearchPattern(trimmedSearch);
        for (int i = 0; i < 5; ++i)
            query.addBindValue(pattern);
    }
    if (!prepared || !query.exec())
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "Impossible de charger les stations depuis la base de données.\n"
                + query.lastError().text()
            );
        return false;
    }

    while (query.next())
    {
        Station station;
        station.setId(query.value(0).toString().toInt());
        station.setNom(query.value(1).toString());
        station.setLocalisation(query.value(2).toString());
        station.setLatitude(query.value(3).toDouble());
        station.setLongitude(query.value(4).toDouble());

        const QVariant dateValue = query.value(5);
        station.setDateInstallation(dateValue.toDate());
        if (!station.getDateInstallation().isValid())
            station.setDateInstallation(dateValue.toDateTime().date());

        station.setType(query.value(6).toString());
        station.setEtat(query.value(7).toString());
        station.setBureauId(query.value(8).toInt());
        loadedStations.append(station);
    }
    stations = std::move(loadedStations);
    return true;
}

void StationWindow::loadBureauxFromDatabase()
{
    comboBoxBureau->clear();
    comboBoxBureau->addItem("Sélectionnez un bureau", QVariant());

    QSqlQuery query(QSqlDatabase::database());
    if (!query.exec("SELECT ID_BUREAU, LOCALISATION_BUREAU FROM BUREAUX ORDER BY ID_BUREAU"))
    {
        comboBoxBureau->setEnabled(false);
        QMessageBox::warning(this, "Bureaux indisponibles",
                             "Impossible de charger les bureaux. Le champ Bureau est désactivé.\n"
                                 + query.lastError().text());
        return;
    }

    while (query.next())
        comboBoxBureau->addItem(query.value(1).toString(), query.value(0));

    comboBoxBureau->setEnabled(comboBoxBureau->count() > 1);
}

void StationWindow::scheduleGeocoding(const QString &location)
{
    ++geocodingGeneration;
    lastRequestedGeocodingLocation.clear();
    geocodingDebounceTimer->stop();

    if (geocodingReply)
    {
        QNetworkReply *oldReply = geocodingReply;
        geocodingReply = nullptr;
        oldReply->abort();
        oldReply->deleteLater();
    }

    if (location.trimmed().isEmpty())
    {
        latitudeEdit->setValue(0.0);
        longitudeEdit->setValue(0.0);
        geocodingStatusLabel->setText("Saisissez une localité tunisienne pour rechercher ses coordonnées.");
        return;
    }

    // Avoid leaving coordinates for the previous location while a new lookup is pending.
    latitudeEdit->setValue(0.0);
    longitudeEdit->setValue(0.0);
    geocodingStatusLabel->setText("Recherche des coordonnées…");
    geocodingDebounceTimer->start(1300);
}

void StationWindow::requestGeocoding()
{
    const QString location = localisationEdit->text().trimmed();
    if (location.isEmpty())
        return;

    const QString cacheKey = location.toCaseFolded();
    const quint64 requestGeneration = geocodingGeneration;
    const auto cached = geocodingCache.constFind(cacheKey);
    if (cached != geocodingCache.cend())
    {
        latitudeEdit->setValue(cached.value().first);
        longitudeEdit->setValue(cached.value().second);
        geocodingStatusLabel->setText("Coordonnées récupérées depuis le cache OpenStreetMap.");
        return;
    }

    if (lastRequestedGeocodingLocation == cacheKey)
        return;

    // Public Nominatim allows at most one request per second; keep a small safety margin.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 waitMs = 1100 - (now - lastGeocodingRequestMs);
    if (lastGeocodingRequestMs > 0 && waitMs > 0)
    {
        geocodingDebounceTimer->start(static_cast<int>(waitMs));
        return;
    }

    QUrl url("https://nominatim.openstreetmap.org/search");
    QUrlQuery query;
    query.addQueryItem("format", "jsonv2");
    query.addQueryItem("q", location + ", Tunisia");
    query.addQueryItem("countrycodes", "tn");
    query.addQueryItem("limit", "1");
    query.addQueryItem("addressdetails", "0");
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      "SmartWeather/1.0 (Qt station management application)");
    request.setRawHeader("Accept-Language", "fr,en;q=0.8");
    request.setTransferTimeout(10000);

    lastGeocodingRequestMs = now;
    lastRequestedGeocodingLocation = cacheKey;
    geocodingReply = geocodingNetwork->get(request);
    QNetworkReply *reply = geocodingReply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, location, cacheKey, requestGeneration]() {
        const QByteArray payload = reply->readAll();
        const QNetworkReply::NetworkError networkError = reply->error();
        if (geocodingReply == reply)
            geocodingReply = nullptr;
        reply->deleteLater();

        // Discard any response for an older location or a programmatically changed form.
        if (requestGeneration != geocodingGeneration
            || localisationEdit->text().trimmed() != location)
            return;

        if (networkError != QNetworkReply::NoError)
        {
            geocodingStatusLabel->setText(
                "Géolocalisation indisponible. Vous pouvez saisir les coordonnées manuellement.");
            return;
        }

        const QJsonDocument document = QJsonDocument::fromJson(payload);
        const QJsonArray results = document.array();
        if (results.isEmpty() || !results.first().isObject())
        {
            geocodingStatusLabel->setText(
                QString("Aucune coordonnée trouvée pour « %1 ». Saisie manuelle possible.").arg(location));
            return;
        }

        const QJsonObject result = results.first().toObject();
        bool latitudeOk = false;
        bool longitudeOk = false;
        const double latitude = result.value("lat").toString().toDouble(&latitudeOk);
        const double longitude = result.value("lon").toString().toDouble(&longitudeOk);
        if (!latitudeOk || !longitudeOk || latitude < -90.0 || latitude > 90.0
            || longitude < -180.0 || longitude > 180.0)
        {
            geocodingStatusLabel->setText(
                "La réponse de géolocalisation est invalide. Saisie manuelle possible.");
            return;
        }

        geocodingCache.insert(cacheKey, qMakePair(latitude, longitude));
        latitudeEdit->setValue(latitude);
        longitudeEdit->setValue(longitude);
        geocodingStatusLabel->setText(
            QString("Coordonnées trouvées pour « %1 ».").arg(location));
    });
}

void StationWindow::recommendBureau()
{
    struct BureauCandidate
    {
        QVariant id;
        QString location;
        qlonglong stationCount;
        double distanceKm = -1.0;
    };

    QSqlQuery query(QSqlDatabase::database());
    const QString sql =
        "SELECT b.ID_BUREAU, b.LOCALISATION_BUREAU, b.STATUT_BUREAU, COUNT(s.ID_STATION) "
        "FROM BUREAUX b LEFT JOIN STATIONS s ON s.ID_BUREAU = b.ID_BUREAU "
        "GROUP BY b.ID_BUREAU, b.LOCALISATION_BUREAU, b.STATUT_BUREAU "
        "ORDER BY b.ID_BUREAU";
    if (!query.exec(sql))
    {
        QMessageBox::critical(this, "Erreur de base de données",
                              "Impossible de calculer les recommandations de bureau.\n"
                                  + query.lastError().text());
        return;
    }

    QVector<BureauCandidate> eligible;
    while (query.next())
    {
        // Bureau status rules in Gestion des bureaux define only Actif/Inactif.
        if (query.value(2).toString() != "Actif")
            continue;

        BureauCandidate candidate;
        candidate.id = query.value(0);
        candidate.location = query.value(1).toString();
        candidate.stationCount = query.value(3).toLongLong();
        eligible.append(candidate);
    }

    if (eligible.isEmpty())
    {
        bureauRecommendationLabel->clear();
        QMessageBox::information(this, "Aucun bureau éligible",
                                 "Aucun bureau actif n'est disponible pour une recommandation.");
        return;
    }

    const double stationLatitude = latitudeEdit->value();
    const double stationLongitude = longitudeEdit->value();
    if (stationLatitude == 0.0 && stationLongitude == 0.0)
    {
        QMessageBox::information(this, "Coordonnées de station requises",
                                 "Géolocalisez la station ou saisissez ses coordonnées avant de demander une recommandation.");
        return;
    }

    bureauRecommendationLabel->setText("Géolocalisation temporaire des bureaux…");
    struct RecommendationRun {
        QVector<BureauCandidate> candidates;
        int next = 0;
        double stationLatitude = 0.0;
        double stationLongitude = 0.0;
        qint64 lastRequestMs = 0;
        bool geocodingFailed = false;
    };
    const auto run = std::make_shared<RecommendationRun>();
    run->candidates = eligible;
    run->stationLatitude = stationLatitude;
    run->stationLongitude = stationLongitude;
    const auto geocodeNext = std::make_shared<std::function<void()>>();
    *geocodeNext = [this, run, geocodeNext]() {
        if (run->next >= run->candidates.size())
        {
            *geocodeNext = std::function<void()>();
            QVector<const BureauCandidate *> geocoded;
            for (const BureauCandidate &candidate : run->candidates)
                if (candidate.distanceKm >= 0.0)
                    geocoded.append(&candidate);
            if (run->geocodingFailed || geocoded.size() != run->candidates.size())
            {
                bureauRecommendationLabel->clear();
                QMessageBox::warning(this, "Géolocalisation indisponible",
                                     "Impossible de géolocaliser tous les bureaux actifs. Vérifiez leurs localisations et réessayez.");
                return;
            }

            double closestKm = geocoded.first()->distanceKm;
            for (const BureauCandidate *candidate : geocoded)
                closestKm = qMin(closestKm, candidate->distanceKm);
            constexpr double practicalTieKm = 0.001; // one metre
            const BureauCandidate *recommendation = nullptr;
            int tieCount = 0;
            for (const BureauCandidate *candidate : geocoded)
            {
                if (candidate->distanceKm > closestKm + practicalTieKm)
                    continue;
                ++tieCount;
                if (!recommendation || candidate->stationCount < recommendation->stationCount
                    || (candidate->stationCount == recommendation->stationCount
                        && candidate->id.toLongLong() < recommendation->id.toLongLong()))
                    recommendation = candidate;
            }

            const int comboIndex = comboBoxBureau->findData(recommendation->id);
            if (comboIndex < 0)
            {
                QMessageBox::warning(this, "Bureau indisponible",
                                     "Le bureau recommandé n'est pas présent dans la liste. Rechargez le module.");
                return;
            }
            comboBoxBureau->setCurrentIndex(comboIndex);
            QString explanation = QString("Bureau actif le plus proche (%1 km) ; %2 station(s) associée(s).")
                                      .arg(recommendation->distanceKm, 0, 'f', 2)
                                      .arg(recommendation->stationCount);
            if (tieCount > 1)
                explanation += " Distance pratiquement égale : le moins chargé est choisi, puis l'ID le plus faible.";
            bureauRecommendationLabel->setText(QString("Recommandation : %1 — %2")
                                                   .arg(recommendation->location, explanation));
            return;
        }

        const int index = run->next++;
        const QString location = run->candidates.at(index).location.trimmed();
        if (location.isEmpty())
        {
            run->geocodingFailed = true;
            QTimer::singleShot(0, this, *geocodeNext);
            return;
        }
        const QString cacheKey = location.toCaseFolded();
        const auto calculateDistance = [run, index](double bureauLatitude, double bureauLongitude) {
            const double radians = 3.14159265358979323846 / 180.0;
            const double lat1 = run->stationLatitude * radians;
            const double lat2 = bureauLatitude * radians;
            const double deltaLat = (bureauLatitude - run->stationLatitude) * radians;
            const double deltaLon = (bureauLongitude - run->stationLongitude) * radians;
            const double a = std::sin(deltaLat / 2.0) * std::sin(deltaLat / 2.0)
                + std::cos(lat1) * std::cos(lat2)
                      * std::sin(deltaLon / 2.0) * std::sin(deltaLon / 2.0);
            const double boundedA = qBound(0.0, a, 1.0);
            run->candidates[index].distanceKm = 6371.0 * 2.0
                * std::atan2(std::sqrt(boundedA), std::sqrt(1.0 - boundedA));
        };
        const auto cached = geocodingCache.constFind(cacheKey);
        if (cached != geocodingCache.cend())
        {
            calculateDistance(cached.value().first, cached.value().second);
            QTimer::singleShot(0, this, *geocodeNext);
            return;
        }

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const int waitMs = run->lastRequestMs > 0
            ? qMax(0, static_cast<int>(1100 - (now - run->lastRequestMs))) : 0;
        QTimer::singleShot(waitMs, this, [this, run, index, location, cacheKey, calculateDistance, geocodeNext]() {
            QUrl url("https://nominatim.openstreetmap.org/search");
            QUrlQuery query;
            query.addQueryItem("format", "jsonv2");
            query.addQueryItem("q", location + ", Tunisia");
            query.addQueryItem("countrycodes", "tn");
            query.addQueryItem("limit", "1");
            query.addQueryItem("addressdetails", "0");
            url.setQuery(query);
            QNetworkRequest request(url);
            request.setHeader(QNetworkRequest::UserAgentHeader,
                              "SmartWeather/1.0 (Qt station management application)");
            request.setRawHeader("Accept-Language", "fr,en;q=0.8");
            request.setTransferTimeout(10000);
            run->lastRequestMs = QDateTime::currentMSecsSinceEpoch();
            QNetworkReply *reply = geocodingNetwork->get(request);
            connect(reply, &QNetworkReply::finished, this,
                    [this, reply, run, index, cacheKey, calculateDistance, geocodeNext]() {
                const QByteArray payload = reply->readAll();
                const bool success = reply->error() == QNetworkReply::NoError;
                reply->deleteLater();
                if (success)
                {
                    const QJsonArray results = QJsonDocument::fromJson(payload).array();
                    if (!results.isEmpty() && results.first().isObject())
                    {
                        const QJsonObject result = results.first().toObject();
                        bool latOk = false, lonOk = false;
                        const double lat = result.value("lat").toString().toDouble(&latOk);
                        const double lon = result.value("lon").toString().toDouble(&lonOk);
                        if (latOk && lonOk && lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0)
                        {
                            geocodingCache.insert(cacheKey, qMakePair(lat, lon));
                            calculateDistance(lat, lon);
                        }
                    }
                }
                if (run->candidates[index].distanceKm < 0.0)
                    run->geocodingFailed = true;
                QTimer::singleShot(0, this, *geocodeNext);
            });
        });
    };
    (*geocodeNext)();
}

void StationWindow::loadDemoData()
{
    stations.clear();


    Station s1;

    s1.setId(1);
    s1.setNom("Station Tunis");
    s1.setLocalisation("Tunis");
    s1.setLatitude(36.8065);
    s1.setLongitude(10.1815);
    s1.setDateInstallation(QDate(2025, 3, 12));
    s1.setType("Automatique");
    s1.setEtat("Actif");

    stations.append(s1);


    Station s2;

    s2.setId(2);
    s2.setNom("Station Sfax");
    s2.setLocalisation("Sfax");
    s2.setLatitude(34.7406);
    s2.setLongitude(10.7603);
    s2.setDateInstallation(QDate(2025, 5, 20));
    s2.setType("Automatique");
    s2.setEtat("Actif");

    stations.append(s2);


    Station s3;

    s3.setId(3);
    s3.setNom("Station Sousse");
    s3.setLocalisation("Sousse");
    s3.setLatitude(35.8256);
    s3.setLongitude(10.6370);
    s3.setDateInstallation(QDate(2024, 10, 10));
    s3.setType("Hybride");
    s3.setEtat("Maintenance");

    stations.append(s3);


    Station s4;

    s4.setId(4);
    s4.setNom("Station Bizerte");
    s4.setLocalisation("Bizerte");
    s4.setLatitude(37.2746);
    s4.setLongitude(9.8739);
    s4.setDateInstallation(QDate(2024, 7, 15));
    s4.setType("Automatique");
    s4.setEtat("Actif");

    stations.append(s4);


    Station s5;

    s5.setId(5);
    s5.setNom("Station Kairouan");
    s5.setLocalisation("Kairouan");
    s5.setLatitude(35.6781);
    s5.setLongitude(10.0963);
    s5.setDateInstallation(QDate(2023, 8, 9));
    s5.setType("Manuelle");
    s5.setEtat("Hors service");

    stations.append(s5);


    Station s6;

    s6.setId(6);
    s6.setNom("Station Gabès");
    s6.setLocalisation("Gabès");
    s6.setLatitude(33.8815);
    s6.setLongitude(10.0982);
    s6.setDateInstallation(QDate(2025, 1, 25));
    s6.setType("Automatique");
    s6.setEtat("Actif");

    stations.append(s6);


    Station s7;

    s7.setId(7);
    s7.setNom("Station Gafsa");
    s7.setLocalisation("Gafsa");
    s7.setLatitude(34.4250);
    s7.setLongitude(8.7842);
    s7.setDateInstallation(QDate(2024, 4, 18));
    s7.setType("Hybride");
    s7.setEtat("Maintenance");

    stations.append(s7);


    Station s8;

    s8.setId(8);
    s8.setNom("Station Nabeul");
    s8.setLocalisation("Nabeul");
    s8.setLatitude(36.4510);
    s8.setLongitude(10.7350);
    s8.setDateInstallation(QDate(2025, 2, 9));
    s8.setType("Automatique");
    s8.setEtat("Actif");

    stations.append(s8);
}


// ============================================================
// REFRESH TABLE
// ============================================================

void StationWindow::refreshTable()
{
    if (!loadStationsFromDatabase(searchEdit ? searchEdit->text() : QString(),
                                  sortCombo ? sortCombo->currentText() : QStringLiteral("ID")))
        return;

    table->setRowCount(0);

    for (const Station &station : stations)
    {
        int row =
            table->rowCount();

        table->insertRow(row);


        table->setItem(
            row,
            0,
            new QTableWidgetItem(
                QString::number(station.getId())
                )
            );


        table->setItem(
            row,
            1,
            new QTableWidgetItem(
                station.getNom()
                )
            );


        table->setItem(
            row,
            2,
            new QTableWidgetItem(
                station.getLocalisation()
                )
            );


        table->setItem(
            row,
            3,
            new QTableWidgetItem(
                QString::number(
                    station.getLatitude(),
                    'f',
                    4
                    )
                )
            );


        table->setItem(
            row,
            4,
            new QTableWidgetItem(
                QString::number(
                    station.getLongitude(),
                    'f',
                    4
                    )
                )
            );


        table->setItem(
            row,
            5,
            new QTableWidgetItem(
                station.getDateInstallation()
                    .toString("dd/MM/yyyy")
                )
            );


        table->setItem(
            row,
            6,
            new QTableWidgetItem(
                station.getType()
                )
            );


        QTableWidgetItem *statusItem =
            new QTableWidgetItem(
                station.getEtat()
                );


        if (station.getEtat() == "Actif")
        {
            statusItem->setForeground(
                QColor("#16A765")
                );
        }
        else if (station.getEtat() == "Maintenance")
        {
            statusItem->setForeground(
                QColor("#F39C12")
                );
        }
        else
        {
            statusItem->setForeground(
                QColor("#E53935")
                );
        }


        statusItem->setFont(
            QFont(
                "Arial",
                10,
                QFont::Bold
                )
            );


        table->setItem(
            row,
            7,
            statusItem
            );
    }


    totalLabel->setText(
        QString("%1 station(s) trouvée(s)")
            .arg(table->rowCount())
        );
}


// ============================================================
// UPDATE STATISTICS
// ============================================================

void StationWindow::updateStatistics()
{
    int actifs = 0;
    int maintenance = 0;
    int horsService = 0;


    for (const Station &station : stations)
    {
        if (station.getEtat() == "Actif")
        {
            actifs++;
        }
        else if (station.getEtat() == "Maintenance")
        {
            maintenance++;
        }
        else if (station.getEtat() == "Hors service")
        {
            horsService++;
        }
    }


    statisticsWidget->setStatistics(
        actifs,
        maintenance,
        horsService
        );
}


// ============================================================
// ADD
// ============================================================

void StationWindow::addStation()
{
    if (nomEdit->text().trimmed().isEmpty())
    {
        QMessageBox::warning(
            this,
            "SmartWeather",
            "Veuillez saisir le nom de la station."
            );

        return;
    }


    for (const Station &station : stations)
    {
        if (station.getId() == idEdit->value())
        {
            QMessageBox::warning(
                this,
                "SmartWeather",
                "Cet ID de station existe déjà."
                );

            return;
        }
    }


    Station station;

    station.setId(idEdit->value());

    station.setNom(nomEdit->text().trimmed());

    station.setLocalisation(localisationEdit->text().trimmed());

    station.setLatitude(latitudeEdit->value());

    station.setLongitude(longitudeEdit->value());

    station.setDateInstallation(dateInstallationEdit->date());

    station.setType(typeCombo->currentText());

    station.setEtat(etatCombo->currentText());
    if (comboBoxBureau->currentIndex() <= 0 || !comboBoxBureau->currentData().isValid())
    {
        QMessageBox::warning(
            this,
            "Bureau requis",
            comboBoxBureau->count() <= 1
                ? "Aucun bureau disponible. Créez un bureau avant d'ajouter une station."
                : "Veuillez sélectionner un bureau pour la station."
            );
        return;
    }
    const QVariant bureauId = comboBoxBureau->currentData();
    station.setBureauId(bureauId.toInt());

    QSqlQuery query(QSqlDatabase::database());
    if (!query.prepare(
        "INSERT INTO STATIONS (ID_STATION, NOM_STATION, LOCALISATION_STATION, LATITUDE, LONGITUDE, "
        "DATE_INSTALLATION_STATION, TYPE_STATION, STATUT_STATION, ID_BUREAU) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"
        ))
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "Impossible de préparer l'ajout de la station.\n"
                + query.lastError().text()
            );
        return;
    }
    query.addBindValue(station.getId());
    query.addBindValue(station.getNom());
    query.addBindValue(station.getLocalisation());
    // LATITUDE and LONGITUDE are NUMBER columns in the supplied schema.
    query.addBindValue(station.getLatitude());
    query.addBindValue(station.getLongitude());
    query.addBindValue(station.getDateInstallation());
    query.addBindValue(station.getType());
    query.addBindValue(station.getEtat());
    query.addBindValue(bureauId);

    if (!query.exec())
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "La station n'a pas été enregistrée dans la base de données.\n"
                + query.lastError().text()
            );
        return;
    }

    stations.append(
        station
        );


    refreshTable();

    updateStatistics();

    updateLocationList();

    clearForm();


    QMessageBox::information(
        this,
        "SmartWeather",
        "La station a été ajoutée avec succès."
        );
}


// ============================================================
// MODIFY
// ============================================================

void StationWindow::modifyStation()
{
    int row =
        selectedRow();


    if (row < 0)
    {
        QMessageBox::warning(
            this,
            "SmartWeather",
            "Veuillez sélectionner une station dans le tableau."
            );

        return;
    }


    int id =
        table->item(row, 0)
            ->text()
            .toInt();

    Station updatedStation;
    updatedStation.setId(id);
    updatedStation.setNom(nomEdit->text().trimmed());
    updatedStation.setLocalisation(localisationEdit->text().trimmed());
    updatedStation.setLatitude(latitudeEdit->value());
    updatedStation.setLongitude(longitudeEdit->value());
    updatedStation.setDateInstallation(dateInstallationEdit->date());
    updatedStation.setType(typeCombo->currentText());
    updatedStation.setEtat(etatCombo->currentText());
    if (comboBoxBureau->currentIndex() <= 0 || !comboBoxBureau->currentData().isValid())
    {
        QMessageBox::warning(this, "Bureau requis",
                             comboBoxBureau->count() <= 1
                                 ? "Aucun bureau disponible. Créez un bureau avant de modifier une station."
                                 : "Veuillez sélectionner un bureau pour la station.");
        return;
    }
    updatedStation.setBureauId(comboBoxBureau->currentData().toInt());

    QSqlQuery query(QSqlDatabase::database());
    if (!query.prepare(
        "UPDATE STATIONS SET NOM_STATION = ?, LOCALISATION_STATION = ?, LATITUDE = ?, "
        "LONGITUDE = ?, DATE_INSTALLATION_STATION = ?, TYPE_STATION = ?, "
        "STATUT_STATION = ?, ID_BUREAU = ? WHERE ID_STATION = ?"
        ))
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "Impossible de préparer la modification de la station.\n"
                + query.lastError().text()
            );
        return;
    }
    query.addBindValue(updatedStation.getNom());
    query.addBindValue(updatedStation.getLocalisation());
    query.addBindValue(updatedStation.getLatitude());
    query.addBindValue(updatedStation.getLongitude());
    query.addBindValue(updatedStation.getDateInstallation());
    query.addBindValue(updatedStation.getType());
    query.addBindValue(updatedStation.getEtat());
    query.addBindValue(updatedStation.getBureauId());
    query.addBindValue(id);

    if (!query.exec())
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "La modification n'a pas été enregistrée dans la base de données.\n"
                + query.lastError().text()
            );
        return;
    }

    if (query.numRowsAffected() == 0)
    {
        QMessageBox::warning(
            this,
            "Station introuvable",
            "Aucune station correspondante n'a été modifiée dans la base de données."
            );
        return;
    }

    for (int i = 0;
         i < stations.size();
         ++i)
    {
        if (stations[i].getId() == id)
        {
            stations[i].setNom(nomEdit->text().trimmed());

            stations[i].setLocalisation(localisationEdit->text().trimmed());

            stations[i].setLatitude(latitudeEdit->value());

            stations[i].setLongitude(longitudeEdit->value());

            stations[i].setDateInstallation(dateInstallationEdit->date());

            stations[i].setType(typeCombo->currentText());

            stations[i].setEtat(etatCombo->currentText());
            stations[i].setBureauId(updatedStation.getBureauId());

            break;
        }
    }


    refreshTable();

    updateStatistics();

    updateLocationList();


    QMessageBox::information(
        this,
        "SmartWeather",
        "La station a été modifiée."
        );
}


// ============================================================
// DELETE
// ============================================================

void StationWindow::deleteStation()
{
    int row =
        selectedRow();


    if (row < 0)
    {
        QMessageBox::warning(
            this,
            "SmartWeather",
            "Veuillez sélectionner une station."
            );

        return;
    }


    int id =
        table->item(row, 0)
            ->text()
            .toInt();


    QMessageBox::StandardButton answer =
        QMessageBox::question(
            this,
            "Supprimer",
            "Voulez-vous vraiment supprimer cette station ?",
            QMessageBox::Yes |
                QMessageBox::No
            );


    if (answer != QMessageBox::Yes)
        return;

    QSqlQuery query(QSqlDatabase::database());
    if (!query.prepare("DELETE FROM STATIONS WHERE ID_STATION = ?"))
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "Impossible de préparer la suppression de la station.\n"
                + query.lastError().text()
            );
        return;
    }
    query.addBindValue(id);

    if (!query.exec())
    {
        QMessageBox::critical(
            this,
            "Erreur de base de données",
            "La station n'a pas été supprimée de la base de données.\n"
                + query.lastError().text()
            );
        return;
    }

    if (query.numRowsAffected() == 0)
    {
        QMessageBox::warning(
            this,
            "Station introuvable",
            "Aucune station correspondante n'a été supprimée de la base de données."
            );
        return;
    }


    for (int i = 0;
         i < stations.size();
         ++i)
    {
        if (stations[i].getId() == id)
        {
            stations.remove(i);
            break;
        }
    }


    refreshTable();

    updateStatistics();

    updateLocationList();

    clearForm();
}


// ============================================================
// SEARCH
// ============================================================

void StationWindow::searchStations()
{
    refreshTable();
}


// ============================================================
// SORT
// ============================================================

void StationWindow::sortStations()
{
    refreshTable();
}


// ============================================================
// CLEAR FORM
// ============================================================

void StationWindow::clearForm()
{
    int nextId = 1;


    for (const Station &station : stations)
    {
        if (station.getId() >= nextId)
        {
            nextId =
                station.getId() + 1;
        }
    }


    idEdit->setEnabled(true);
    idEdit->setValue(
        nextId
        );

    nomEdit->clear();

    localisationEdit->clear();

    latitudeEdit->setValue(
        36.8065
        );

    longitudeEdit->setValue(
        10.1815
        );

    dateInstallationEdit->setDate(
        QDate::currentDate()
        );

    typeCombo->setCurrentIndex(
        0
        );

    etatCombo->setCurrentIndex(
        0
        );

    comboBoxBureau->setCurrentIndex(0);


    table->clearSelection();
}


// ============================================================
// SELECTED ROW
// ============================================================

int StationWindow::selectedRow() const
{
    QList<QTableWidgetSelectionRange> ranges =
        table->selectedRanges();


    if (ranges.isEmpty())
        return -1;


    return ranges.first().topRow();
}


// ============================================================
// FILL FORM
// ============================================================

void StationWindow::fillFormFromSelectedRow()
{
    int row =
        selectedRow();


    if (row < 0)
        return;


    idEdit->setValue(
        table->item(row, 0)
            ->text()
            .toInt()
        );
    idEdit->setEnabled(false);


    nomEdit->setText(
        table->item(row, 1)
            ->text()
        );


    localisationEdit->setText(
        table->item(row, 2)
            ->text()
        );


    latitudeEdit->setValue(
        table->item(row, 3)
            ->text()
            .toDouble()
        );


    longitudeEdit->setValue(
        table->item(row, 4)
            ->text()
            .toDouble()
        );


    dateInstallationEdit->setDate(
        QDate::fromString(
            table->item(row, 5)
                ->text(),
            "dd/MM/yyyy"
            )
        );


    typeCombo->setCurrentText(
        table->item(row, 6)
            ->text()
        );


    etatCombo->setCurrentText(
        table->item(row, 7)
            ->text()
        );

    const int selectedStationId = table->item(row, 0)->text().toInt();
    int bureauId = 0;
    for (const Station &station : stations)
    {
        if (station.getId() == selectedStationId)
        {
            bureauId = station.getBureauId();
            break;
        }
    }
    int bureauIndex = comboBoxBureau->findData(bureauId);
    comboBoxBureau->setCurrentIndex(bureauIndex >= 0 ? bureauIndex : 0);
}


// ============================================================
// EXPORT PDF
// ============================================================

void StationWindow::exportStations()
{
    QString fileName = QFileDialog::getSaveFileName(
        this,
        "Exporter les stations en PDF",
        "stations.pdf",
        "Fichier PDF (*.pdf)");

    if (fileName.isEmpty())
        return;

    if (!fileName.endsWith(".pdf", Qt::CaseInsensitive))
        fileName += ".pdf";

    if (!loadStationsFromDatabase(QString(),
                                  sortCombo ? sortCombo->currentText() : QStringLiteral("ID")))
        return;

    QPdfWriter writer(fileName);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setResolution(120);
    writer.setTitle("Liste des stations SmartWeather");
    writer.setCreator("SmartWeather");
    writer.setPageMargins(QMarginsF(12, 12, 12, 14), QPageLayout::Millimeter);

    QPainter painter;
    if (!painter.begin(&writer))
    {
        QMessageBox::warning(this, "SmartWeather", "Impossible de créer le fichier PDF.");
        return;
    }

    const QRect page = writer.pageLayout().paintRectPixels(writer.resolution());
    const int left = page.left();
    const int contentWidth = page.width();
    const int titleHeight = 58;
    const int headerHeight = 34;
    const int footerHeight = 24;
    const QStringList headers = {
        "ID", "Nom", "Localisation", "Latitude", "Longitude",
        "Date d'installation", "Type", "Statut"
    };
    const QVector<int> columnWeights = {5, 15, 15, 10, 10, 17, 12, 16};
    QVector<int> columnWidths;
    int assignedWidth = 0;
    for (int weight : columnWeights)
    {
        const int width = contentWidth * weight / 100;
        columnWidths.append(width);
        assignedWidth += width;
    }
    columnWidths.last() += contentWidth - assignedWidth;

    const auto drawPageHeading = [&]() {
        painter.setPen(QColor("#17324D"));
        QFont titleFont("Arial", 17, QFont::Bold);
        painter.setFont(titleFont);
        painter.drawText(QRect(left, page.top(), contentWidth, 28),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         "Rapport des stations météorologiques");

        painter.setPen(QColor("#61758A"));
        QFont subtitleFont("Arial", 9);
        painter.setFont(subtitleFont);
        painter.drawText(QRect(left, page.top() + 30, contentWidth, 20),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QString("%1 station(s)  •  Généré le %2")
                             .arg(stations.size())
                             .arg(QDate::currentDate().toString("dd/MM/yyyy")));

        painter.setFont(QFont("Arial", 9, QFont::DemiBold));
        int x = left;
        const int y = page.top() + titleHeight;
        for (int column = 0; column < headers.size(); ++column)
        {
            const QRect cell(x, y, columnWidths[column], headerHeight);
            painter.fillRect(cell, QColor("#244C6A"));
            painter.setPen(Qt::white);
            painter.drawText(cell.adjusted(7, 0, -7, 0),
                             Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                             headers[column]);
            painter.setPen(QColor("#D7E1E8"));
            painter.drawRect(cell);
            x += columnWidths[column];
        }
    };

    int y = page.top() + titleHeight + headerHeight;
    int pageNumber = 1;
    drawPageHeading();
    painter.setFont(QFont("Arial", 9));

    for (int row = 0; row < stations.size(); ++row)
    {
        const Station &station = stations[row];
        const QStringList values = {
            QString::number(station.getId()),
            station.getNom(),
            station.getLocalisation(),
            QString::number(station.getLatitude(), 'f', 4),
            QString::number(station.getLongitude(), 'f', 4),
            station.getDateInstallation().toString("dd/MM/yyyy"),
            station.getType(),
            station.getEtat()
        };

        int rowHeight = 30;
        for (int column = 0; column < values.size(); ++column)
        {
            const QRect textRect = painter.fontMetrics().boundingRect(
                QRect(0, 0, columnWidths[column] - 14, 10000),
                Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                values[column]);
            rowHeight = qMax(rowHeight, textRect.height() + 12);
        }

        if (y + rowHeight > page.bottom() - footerHeight)
        {
            painter.setPen(QColor("#61758A"));
            painter.setFont(QFont("Arial", 8));
            painter.drawText(QRect(left, page.bottom() - footerHeight,
                                   contentWidth, footerHeight),
                             Qt::AlignRight | Qt::AlignVCenter,
                             QString("Page %1").arg(pageNumber));
            writer.newPage();
            ++pageNumber;
            drawPageHeading();
            painter.setFont(QFont("Arial", 9));
            y = page.top() + titleHeight + headerHeight;
        }

        int x = left;
        for (int column = 0; column < values.size(); ++column)
        {
            const QRect cell(x, y, columnWidths[column], rowHeight);
            painter.fillRect(cell, row % 2 == 0 ? QColor("#F2F6F9") : Qt::white);
            painter.setPen(QColor("#D5DEE5"));
            painter.drawRect(cell);
            painter.setPen(QColor("#263746"));
            painter.drawText(cell.adjusted(7, 5, -7, -5),
                             Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                             values[column]);
            x += columnWidths[column];
        }
        y += rowHeight;
    }

    painter.setPen(QColor("#61758A"));
    painter.setFont(QFont("Arial", 8));
    painter.drawText(QRect(left, page.bottom() - footerHeight, contentWidth, footerHeight),
                     Qt::AlignRight | Qt::AlignVCenter,
                     QString("Page %1").arg(pageNumber));
    painter.end();

    QMessageBox::information(this, "Export PDF",
                             "Les stations ont été exportées avec succès :\n" + fileName);
}


// ============================================================
// LOCATION LIST
// ============================================================

void StationWindow::updateLocationList()
{
    QLabel *label =
        findChild<QLabel *>(
            "locationList"
            );


    if (!label)
        return;


    QString text;


    for (const Station &station : stations)
    {
        QString symbol;


        if (station.getEtat() == "Actif")
        {
            symbol = "🟢";
        }
        else if (station.getEtat() == "Maintenance")
        {
            symbol = "🟠";
        }
        else
        {
            symbol = "🔴";
        }


        text +=
            symbol
            + "  "
            + station.getNom()
            + " — "
            + station.getLocalisation()
            + "\n";


        text +=
            "    "
            + QString::number(
                station.getLatitude(),
                'f',
                4
                )
            + " / "
            + QString::number(
                station.getLongitude(),
                'f',
                4
                )
            + "\n\n";
    }


    if (text.isEmpty())
    {
        text =
            "Aucune station enregistrée.";
    }


    label->setText(
        text
        );
}
