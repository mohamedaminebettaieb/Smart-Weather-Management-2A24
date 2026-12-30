#include "dashboardpage.h"
#include <QApplication>

#include <QDateTime>
#include <QFile>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QSqlQuery>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace {

QFrame *creerCarte(const QString &nom, const QString &titre, QVBoxLayout **contenu)
{
    QFrame *carte = new QFrame;
    carte->setObjectName(nom);
    QVBoxLayout *layout = new QVBoxLayout(carte);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(8);
    if (!titre.isEmpty())
    {
        QLabel *t = new QLabel(titre);
        t->setObjectName("titre");
        layout->addWidget(t);
    }
    *contenu = layout;
    return carte;
}

QLabel *creerTexte(const QString &nom, const QString &texte = QString())
{
    QLabel *l = new QLabel(texte);
    l->setObjectName(nom);
    l->setWordWrap(true);
    return l;
}

void ajouterOmbre(QWidget *w)
{
    auto *ombre = new QGraphicsDropShadowEffect(w);
    ombre->setBlurRadius(28);
    ombre->setOffset(0, 6);
    ombre->setColor(QColor(27, 42, 65, 28));
    w->setGraphicsEffect(ombre);
}

}

DashboardPage::DashboardPage(QWidget *parent)
    : QWidget(parent), m_reseau(new QNetworkAccessManager(this))
{
    setAttribute(Qt::WA_StyledBackground, true);
    setObjectName("accueil");

    QVBoxLayout *racine = new QVBoxLayout(this);
    racine->setContentsMargins(0, 0, 0, 0);
    QScrollArea *defilement = new QScrollArea;
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    racine->addWidget(defilement);

    QWidget *fond = new QWidget;
    fond->setObjectName("fond");
    defilement->setWidget(fond);

    QGridLayout *grille = new QGridLayout(fond);
    grille->setContentsMargins(16, 12, 16, 12);
    grille->setSpacing(12);

    m_bienvenue = creerTexte("grandTitre");
    m_profil = creerTexte("discret");
    m_date = creerTexte("date");
    m_date->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QVBoxLayout *salut = new QVBoxLayout;
    salut->addWidget(m_bienvenue);
    salut->addWidget(m_profil);
    grille->addLayout(salut, 0, 0, 1, 3);
    grille->addWidget(m_date, 0, 3);

    QVBoxLayout *v = nullptr;

    // Ciel anime + alertes
    m_ciel = new CielMeteo;
    grille->addWidget(m_ciel, 1, 0, 1, 3);
    QFrame *alertes = creerCarte("carte", "⚠  Alertes", &v);
    m_alertes = creerTexte("texte");
    v->addWidget(m_alertes, 1);
    v->addWidget(creerTexte("discret", "Seuils de l'application,\npas des avis officiels."));
    grille->addWidget(alertes, 1, 3);
    m_cartes << alertes;

    // Statistiques Oracle
    const QStringList titres = { "🏢  Bureaux", "👷  Techniciens", "📡  Stations", "🔧  Équipements" };
    for (int i = 0; i < 4; ++i)
    {
        QFrame *stat = creerCarte("carte", titres.at(i), &v);
        m_nombres[i] = creerTexte("nombre", "—");
        // Titre et nombre sur une seule ligne (carte compacte)
        v->setContentsMargins(14, 8, 14, 8);
        auto *ligne = new QHBoxLayout;
        QWidget *titreStat = v->itemAt(0)->widget();
        v->removeWidget(titreStat);
        ligne->addWidget(titreStat, 1);
        ligne->addWidget(m_nombres[i]);
        v->addLayout(ligne);
        grille->addWidget(stat, 2, i);
        m_cartes << stat;
    }

    // Carte de la Tunisie
    QFrame *carte = creerCarte("carte", "📍  Stations en Tunisie", &v);
    m_carte = new CarteStations;
    m_carte->surClic = [this](int i) { choisirStation(i); };
    v->addWidget(m_carte, 1);
    v->addWidget(creerTexte("discret",
                            "Cliquez sur une station pour sa météo."));
    grille->addWidget(carte, 3, 0);
    m_cartes << carte;

    // Previsions
    QFrame *previsions = creerCarte("carte", "📈  Prévisions sur 7 jours", &v);
    m_courbe = new CourbePrevisions;
    v->addWidget(m_courbe, 1);
    QLabel *source = creerTexte("discret",
        "Orange : max · Turquoise : min · Barres : pluie · "
        "<a href='https://open-meteo.com/'>Weather data by Open-Meteo.com</a>");
    source->setOpenExternalLinks(true);
    v->addWidget(source);
    grille->addWidget(previsions, 3, 1, 1, 2);
    m_cartes << previsions;

    // Activite
    QFrame *activite = creerCarte("nuit", "🕒  Activité récente (utilisateurs)", &v);
    m_activite = creerTexte("texte");
    v->addWidget(m_activite, 1);
    grille->addWidget(activite, 3, 3);
    m_cartes << activite;

    for (int i = 0; i < 4; ++i)
        grille->setColumnStretch(i, 1);
    grille->setRowStretch(1, 4);
    grille->setRowStretch(3, 5);
    // Les listes (alertes, activite) ne doivent pas agrandir la page
    for (QLabel *liste : { m_alertes, m_activite })
    {
        liste->setWordWrap(true);
        liste->setMinimumWidth(0);
        liste->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        liste->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    }

    setStyleSheet(
        "QWidget#accueil, QWidget#fond { background: #FFFFFF; }"
        "QLabel { background: transparent; color: #1B2A41; font-size: 13px; }"
        "QFrame#carte { background: white; border: 1px solid #E8EEF3; border-radius: 20px; }"
        "QFrame#nuit { background: #1B2A41; border-radius: 20px; }"
        "QFrame#nuit QLabel { color: white; }"
        "QLabel#titre { font-size: 15px; font-weight: bold; }"
        "QLabel#grandTitre { font-size: 24px; font-weight: bold; }"
        "QLabel#date { background: #F5F8FA; border-radius: 14px; padding: 10px 16px; }"
        "QLabel#nombre { font-size: 26px; font-weight: bold; color: #117A8A; }"
        "QLabel#discret { font-size: 11px; color: #7B8A9E; }");

    QTimer *horloge = new QTimer(this);
    connect(horloge, &QTimer::timeout, this, [this]() { majHorloge(); });
    horloge->start(1000);
    majHorloge();

    // Actualisation de la meteo toutes les 15 minutes, page visible seulement
    QTimer *actualisation = new QTimer(this);
    connect(actualisation, &QTimer::timeout, this, [this]() { if (isVisible()) chargerMeteo(); });
    actualisation->start(15 * 60 * 1000);
}

void DashboardPage::rafraichir(const QString &prenom, const QString &role)
{
    m_bienvenue->setText(prenom.isEmpty() ? QString("Bienvenue 👋") : "Bonjour " + prenom + " 👋");
    m_profil->setText("Rôle connecté : " + role);

    chargerCompteurs();
    chargerStations();
    chargerActivite();
    chargerMeteo();
    animerEntree();
}

void DashboardPage::majHorloge()
{
    m_date->setText(QLocale(QLocale::French).toString(
        QDateTime::currentDateTime(), QStringLiteral("dddd d MMMM yyyy  ·  HH:mm")));
}

// Apparition progressive des cartes
void DashboardPage::animerEntree()
{
    for (int i = 0; i < m_cartes.size(); ++i)
    {
        QPointer<QFrame> carte = m_cartes.at(i);
        auto *opacite = new QGraphicsOpacityEffect(carte);
        opacite->setOpacity(0.0);
        carte->setGraphicsEffect(opacite); // remplace l'effet precedent

        auto *anim = new QPropertyAnimation(opacite, "opacity", opacite);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setDuration(450);
        connect(anim, &QPropertyAnimation::finished, this, [carte]()
        {
            // Un widget n'accepte qu'un effet : l'ombre revient apres le fondu
            QTimer::singleShot(0, carte, [carte]() { if (carte) ajouterOmbre(carte); });
        });
        QTimer::singleShot(70 * i, anim, [anim]() { anim->start(); });
    }
}

void DashboardPage::chargerCompteurs()
{
    const QStringList tables = { "BUREAUX", "TECHNICIENS", "STATIONS", "EQUIPEMENTS" };
    for (int i = 0; i < 4; ++i)
    {
        QSqlQuery q;
        if (!q.exec("SELECT COUNT(*) FROM " + tables.at(i)) || !q.next())
        {
            m_nombres[i]->setText("—");
            continue;
        }
        auto *anim = new QVariantAnimation(m_nombres[i]);
        anim->setStartValue(0);
        anim->setEndValue(q.value(0).toInt());
        anim->setDuration(900);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        QLabel *label = m_nombres[i];
        connect(anim, &QVariantAnimation::valueChanged, label,
                [label](const QVariant &v) { label->setText(QString::number(v.toInt())); });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void DashboardPage::chargerStations()
{
    m_stations.clear();
    QSqlQuery q;
    if (q.exec("SELECT NOM_STATION, LOCALISATION_STATION, STATUT_STATION, "
               "LATITUDE, LONGITUDE FROM STATIONS ORDER BY ID_STATION"))
    {
        while (q.next())
        {
            CarteStations::Point s;
            s.nom = q.value(0).toString();
            s.lieu = q.value(1).toString();
            s.etat = q.value(2).toString();
            s.latitude = q.value(3).toDouble();
            s.longitude = q.value(4).toDouble();
            if (s.latitude != 0.0 || s.longitude != 0.0)
                m_stations.append(s);
        }
    }
    m_carte->setStations(m_stations);

    if (m_stations.isEmpty())
    {
        m_station = -1;
        m_latitude = 36.8065;
        m_longitude = 10.1815;
        m_ciel->setLieu("Tunis (aucune station localisée)");
        m_carte->setSelection(-1);
        return;
    }
    const int i = (m_station >= 0 && m_station < m_stations.size()) ? m_station : 0;
    m_station = i;
    m_latitude = m_stations.at(i).latitude;
    m_longitude = m_stations.at(i).longitude;
    m_ciel->setLieu(m_stations.at(i).nom + " · " + m_stations.at(i).lieu);
    m_carte->setSelection(i);
}

void DashboardPage::choisirStation(int index)
{
    if (index < 0 || index >= m_stations.size())
        return;
    m_station = index;
    m_latitude = m_stations.at(index).latitude;
    m_longitude = m_stations.at(index).longitude;
    m_ciel->setLieu(m_stations.at(index).nom + " · " + m_stations.at(index).lieu);
    m_carte->setSelection(index);
    chargerMeteo();
}

void DashboardPage::chargerMeteo()
{
    QUrl url("https://api.open-meteo.com/v1/forecast");
    QUrlQuery params;
    params.addQueryItem("latitude", QString::number(m_latitude, 'f', 4));
    params.addQueryItem("longitude", QString::number(m_longitude, 'f', 4));
    params.addQueryItem("current", "temperature_2m,apparent_temperature,relative_humidity_2m,"
                                   "is_day,weather_code,wind_speed_10m,pressure_msl,visibility");
    params.addQueryItem("daily", "weather_code,temperature_2m_max,temperature_2m_min,"
                                 "precipitation_probability_max,precipitation_sum,"
                                 "wind_speed_10m_max,sunset");
    params.addQueryItem("timezone", "auto");
    url.setQuery(params);

    QNetworkRequest requete(url);
    requete.setTransferTimeout(12000);

    const int numero = ++m_requete;
    QNetworkReply *reponse = m_reseau->get(requete);
    connect(reponse, &QNetworkReply::finished, this, [this, reponse, numero]()
    {
        reponse->deleteLater();
        if (numero != m_requete)
            return;

        const QJsonObject racine = QJsonDocument::fromJson(reponse->readAll()).object();
        const QJsonObject c = racine.value("current").toObject();
        const QJsonObject d = racine.value("daily").toObject();
        if (reponse->error() != QNetworkReply::NoError || c.isEmpty() || d.isEmpty())
        {
            m_ciel->setIndisponible("Météo indisponible (vérifiez Internet)");
            m_courbe->setJours({});
            afficherAlertes({});
            return;
        }

        Meteo m;
        m.temperature = c.value("temperature_2m").toDouble();
        m.ressenti = c.value("apparent_temperature").toDouble();
        m.humidite = c.value("relative_humidity_2m").toDouble();
        m.vent = c.value("wind_speed_10m").toDouble();
        m.code = c.value("weather_code").toInt(-1);
        if (c.value("pressure_msl").isDouble())
            m.pression = c.value("pressure_msl").toDouble();
        if (c.value("visibility").isDouble())
            m.visibiliteKm = c.value("visibility").toDouble() / 1000.0;

        // Fin de journee : moins d'une heure avant le coucher du soleil
        const QDateTime maintenant = QDateTime::fromString(c.value("time").toString(), Qt::ISODate);
        const QDateTime coucher = QDateTime::fromString(
            d.value("sunset").toArray().at(0).toString(), Qt::ISODate);
        const qint64 reste = maintenant.secsTo(coucher);
        const Ambiance ambiance = ambiancePour(m.code, c.value("is_day").toInt() == 1,
                                               reste >= 0 && reste <= 3600);
        m_ciel->setMeteo(m, ambiance);
        // Les bandeaux des autres pages reprennent cette ambiance
        qApp->setProperty("ambiance", int(ambiance));

        const QJsonArray dates = d.value("time").toArray();
        QVector<Jour> jours;
        for (int i = 0; i < dates.size(); ++i)
        {
            const auto valeur = [&](const char *cle) { return d.value(cle).toArray().at(i).toDouble(); };
            Jour j;
            j.nom = i == 0 ? QString("Auj.")
                           : QLocale(QLocale::French).toString(
                                 QDate::fromString(dates.at(i).toString(), Qt::ISODate), "ddd");
            j.tMax = valeur("temperature_2m_max");
            j.tMin = valeur("temperature_2m_min");
            j.pluieProba = valeur("precipitation_probability_max");
            j.pluieMm = valeur("precipitation_sum");
            j.ventMax = valeur("wind_speed_10m_max");
            j.code = int(valeur("weather_code"));
            jours.append(j);
        }
        m_courbe->setJours(jours);
        afficherAlertes(jours);
    });
}

// Seuils sur les 3 prochains jours + etat des stations
void DashboardPage::afficherAlertes(const QVector<Jour> &jours)
{
    QStringList critiques, attentions;
    for (int i = 0; i < jours.size() && i < 3; ++i)
    {
        const Jour &j = jours.at(i);
        const QString quand = " — " + j.nom;
        if (j.code >= 95) critiques << "Orage" + quand;
        if (j.ventMax >= 60) critiques << "Vent très fort" + quand;
        else if (j.ventMax >= 40) attentions << "Vent fort" + quand;
        if (j.pluieMm >= 30) critiques << "Pluie intense" + quand;
        else if (j.pluieMm >= 10) attentions << "Forte pluie" + quand;
        if (j.tMax >= 40) critiques << "Canicule" + quand;
        else if (j.tMax >= 35) attentions << "Forte chaleur" + quand;
    }
    for (const CarteStations::Point &s : m_stations)
    {
        if (s.etat == "Hors service") critiques << s.nom.toHtmlEscaped() + " hors service";
        else if (s.etat == "Maintenance") attentions << s.nom.toHtmlEscaped() + " en maintenance";
    }

    QString html;
    for (const QString &a : critiques.mid(0, 5))
        html += "<p><span style='color:#D64545;'>●</span> <b>" + a + "</b></p>";
    for (const QString &a : attentions.mid(0, 5))
        html += "<p><span style='color:#F9822F;'>●</span> " + a + "</p>";
    if (jours.isEmpty())
        html += "<p>Alertes météo indisponibles.</p>";
    else if (html.isEmpty())
        html = "<p>Aucune alerte.</p>";
    m_alertes->setText(html);
}

void DashboardPage::chargerActivite()
{
    QFile fichier("journal_actions.txt");
    QStringList lignes;
    if (fichier.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        QTextStream flux(&fichier);
        while (!flux.atEnd())
        {
            lignes.prepend(flux.readLine().toHtmlEscaped());
            if (lignes.size() > 5)
                lignes.removeLast();
        }
    }
    m_activite->setText(lignes.isEmpty() ? QString("Aucune activité enregistrée.")
                                         : lignes.join("<br>"));
}
