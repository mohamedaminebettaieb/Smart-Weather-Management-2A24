#include "weatherwidgets.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolTip>
#include <QVariantAnimation>
#include <QtMath>
#include <cmath>

QString libelleMeteo(int code)
{
    if (code == 0) return "Ciel dégagé";
    if (code <= 2) return "Partiellement nuageux";
    if (code == 3) return "Couvert";
    if (code == 45 || code == 48) return "Brouillard";
    if (code >= 51 && code <= 57) return "Bruine";
    if (code >= 61 && code <= 67) return "Pluie";
    if (code >= 71 && code <= 77) return "Neige";
    if (code >= 80 && code <= 82) return "Averses";
    if (code >= 85 && code <= 86) return "Averses de neige";
    if (code >= 95) return "Orage";
    return "Conditions inconnues";
}

Ambiance ambiancePour(int code, bool jour, bool finDeJournee)
{
    if (code < 0) return Ambiance::Secours;
    if (code >= 95) return Ambiance::Orage;
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return Ambiance::Pluie;
    if (!jour) return Ambiance::Nuit;
    if (finDeJournee) return Ambiance::Couchant;
    if (code <= 1) return Ambiance::Soleil;
    return Ambiance::Nuages;
}

namespace {

struct Couleurs { QColor haut, bas, texte; };

Couleurs couleursDe(Ambiance a)
{
    switch (a)
    {
    case Ambiance::Soleil:   return { "#8FD3F4", "#FFF0C7", "#10263F" };
    case Ambiance::Nuages:   return { "#A9BCCD", "#E6EEF4", "#10263F" };
    case Ambiance::Pluie:    return { "#123A5E", "#1F7A8C", "#FFFFFF" };
    case Ambiance::Orage:    return { "#141A2E", "#3A3F63", "#FFFFFF" };
    case Ambiance::Nuit:     return { "#0E1638", "#3B2F6B", "#FFFFFF" };
    case Ambiance::Couchant: return { "#5B3A78", "#E8835A", "#FFFFFF" };
    default:                 return { "#D6E6EE", "#F2F7F9", "#1B2A41" };
    }
}

QColor melange(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

void nuage(QPainter &p, double x, double y, double s, const QColor &c)
{
    QPainterPath f;
    f.setFillRule(Qt::WindingFill);
    f.addEllipse(QPointF(x, y), 34 * s, 26 * s);
    f.addEllipse(QPointF(x + 38 * s, y - 16 * s), 40 * s, 36 * s);
    f.addEllipse(QPointF(x + 80 * s, y), 34 * s, 25 * s);
    f.addRoundedRect(QRectF(x - 20 * s, y, 120 * s, 26 * s), 13 * s, 13 * s);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawPath(f.simplified());
}

}

// ================= CIEL =================

CielMeteo::CielMeteo(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(216);
    const Couleurs c = couleursDe(m_ambiance);
    m_haut = c.haut;
    m_bas = c.bas;
    m_texte = c.texte;

    // Animation seulement quand la page est visible (voir show/hideEvent)
    m_timer = new QTimer(this);
    m_timer->setInterval(40);
    connect(m_timer, &QTimer::timeout, this, [this]() { m_phase += 0.04; update(); });

    m_fondu = new QVariantAnimation(this);
    m_fondu->setStartValue(0.0);
    m_fondu->setEndValue(1.0);
    m_fondu->setDuration(1400);

    m_compteur = new QVariantAnimation(this);
    m_compteur->setDuration(900);
    m_compteur->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_compteur, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_tempAffichee = v.toDouble(); update(); });
}

void CielMeteo::showEvent(QShowEvent *) { m_timer->start(); }
void CielMeteo::hideEvent(QHideEvent *) { m_timer->stop(); }

void CielMeteo::setLieu(const QString &lieu)
{
    m_lieu = lieu;
    update();
}

void CielMeteo::changerAmbiance(Ambiance a)
{
    if (a == m_ambiance)
        return;
    m_ambiance = a;

    const Couleurs depart = { m_haut, m_bas, m_texte };
    const Couleurs cible = couleursDe(a);
    m_fondu->stop();
    m_fondu->disconnect(this);
    connect(m_fondu, &QVariantAnimation::valueChanged, this,
            [this, depart, cible](const QVariant &v)
            {
                const double t = v.toDouble();
                m_haut = melange(depart.haut, cible.haut, t);
                m_bas = melange(depart.bas, cible.bas, t);
                m_texte = t < 0.5 ? depart.texte : cible.texte;
                update();
            });
    m_fondu->start();
}

void CielMeteo::setMeteo(const Meteo &meteo, Ambiance ambiance)
{
    m_meteo = meteo;
    m_valide = true;
    changerAmbiance(ambiance);
    m_compteur->stop();
    m_compteur->setStartValue(m_tempAffichee);
    m_compteur->setEndValue(meteo.temperature);
    m_compteur->start();
    update();
}

void CielMeteo::setIndisponible(const QString &raison)
{
    m_valide = false;
    m_message = raison;
    changerAmbiance(Ambiance::Secours);
    update();
}

void CielMeteo::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QPainterPath forme;
    forme.addRoundedRect(rect(), 26, 26);
    p.setClipPath(forme);

    QLinearGradient fond(0, 0, width(), height());
    fond.setColorAt(0, m_haut);
    fond.setColorAt(1, m_bas);
    p.fillRect(rect(), fond);

    const double cx = width() - 170, cy = 105;

    if (m_ambiance == Ambiance::Nuit)
    {
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 45; ++i)
        {
            const int alpha = 90 + int(80 * qSin(m_phase * 2 + i));
            p.setBrush(QColor(255, 255, 255, alpha));
            p.drawEllipse(QPointF((i * 137) % qMax(1, width()), (i * 61) % 190), 1.5, 1.5);
        }
        p.setBrush(QColor("#F4F1D0"));
        QPainterPath lune, ombre;
        lune.addEllipse(QPointF(cx + 30, cy - 20), 36, 36);
        ombre.addEllipse(QPointF(cx + 46, cy - 32), 32, 32);
        p.drawPath(lune.subtracted(ombre));
    }

    if (m_ambiance == Ambiance::Soleil || m_ambiance == Ambiance::Couchant)
    {
        p.save();
        p.translate(cx + 40, cy);
        p.setPen(Qt::NoPen);
        for (int i = 3; i >= 1; --i)
        {
            p.setBrush(QColor(255, 205, 90, 35));
            const double r = 44 + i * 20 + 4 * qSin(m_phase * 1.5 + i);
            p.drawEllipse(QPointF(0, 0), r, r);
        }
        p.rotate(m_phase * 8);
        p.setPen(QPen(QColor("#F9B934"), 6, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 10; ++i)
        {
            p.rotate(36);
            p.drawLine(0, -58, 0, -72);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FBC64A"));
        p.drawEllipse(QPointF(0, 0), 44, 44);
        p.restore();
    }

    const bool mauvais = m_ambiance == Ambiance::Pluie || m_ambiance == Ambiance::Orage;
    if (mauvais || m_ambiance == Ambiance::Nuages || m_ambiance == Ambiance::Secours)
    {
        const double d = 22 * qSin(m_phase * 0.45);
        const int a = mauvais ? 90 : 215;
        nuage(p, cx - 90 + d, cy + 6, 1.15, QColor(255, 255, 255, a));
        nuage(p, cx + 20 - d, cy - 34, 0.85, QColor(255, 255, 255, a * 3 / 4));
        nuage(p, width() * 0.45 + d * 0.6, 58, 0.55, QColor(255, 255, 255, a / 2));
    }

    if (mauvais)
    {
        p.setPen(QPen(QColor(170, 225, 255, 150), 2, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 70; ++i)
        {
            const double y = std::fmod(i * 53 + m_phase * 260, double(height()));
            const double x = (i * 89 + i * i * 17) % qMax(1, width());
            p.drawLine(QPointF(x, y), QPointF(x - 4, y + 13));
        }
    }

    // Eclair bref, toutes les 6 secondes environ
    if (m_ambiance == Ambiance::Orage && std::fmod(m_phase, 6.0) < 0.2)
    {
        p.fillRect(rect(), QColor(255, 255, 255, 30));
        p.setPen(QPen(QColor("#FFE9A3"), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({ { cx, cy + 20 }, { cx - 18, cy + 70 },
                                   { cx + 4, cy + 68 }, { cx - 20, cy + 125 } }));
    }

    // ----- Textes -----
    QFont f = font();
    p.setPen(m_texte);
    f.setPixelSize(15);
    p.setFont(f);
    p.drawText(QPointF(30, 40), "📍 " + m_lieu);

    const bool compact = height() < 300;   // petite fenetre : textes resserres
    f.setPixelSize(compact ? 62 : 92);
    f.setWeight(QFont::Light);
    p.setFont(f);
    p.drawText(QPointF(26, compact ? 104 : 138), m_valide ? QString::number(qRound(m_tempAffichee)) + "°" : "--°");

    f.setPixelSize(compact ? 17 : 22);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.drawText(QPointF(30, compact ? 128 : 176), m_valide ? libelleMeteo(m_meteo.code) : m_message);

    if (m_valide)
    {
        f.setPixelSize(13);
        f.setWeight(QFont::Normal);
        p.setFont(f);
        p.drawText(QPointF(compact ? 190 : 30, compact ? 92 : 200), QString("Ressenti %1°").arg(qRound(m_meteo.ressenti)));
    }

    // ----- Pastilles en verre -----
    const QStringList titres = { "Humidité", "Vent", "Visibilité", "Pression" };
    const QStringList valeurs = {
        m_valide ? QString("%1 %").arg(qRound(m_meteo.humidite)) : "—",
        m_valide ? QString("%1 km/h").arg(qRound(m_meteo.vent)) : "—",
        m_valide && m_meteo.visibiliteKm >= 0 ? QString("%1 km").arg(qRound(m_meteo.visibiliteKm)) : "—",
        m_valide && m_meteo.pression >= 0 ? QString("%1 hPa").arg(qRound(m_meteo.pression)) : "—"
    };
    const bool clair = m_texte != QColor("#FFFFFF");
    const double w = (width() - 60 - 3 * 12) / 4.0;
    for (int i = 0; i < 4; ++i)
    {
        const QRectF r(30 + i * (w + 12), height() - (compact ? 68 : 90), w, compact ? 54 : 66);
        p.setPen(QPen(QColor(255, 255, 255, clair ? 210 : 70), 1));
        p.setBrush(QColor(255, 255, 255, clair ? 140 : 35));
        p.drawRoundedRect(r, 16, 16);
        p.setPen(m_texte);
        f.setPixelSize(12);
        f.setWeight(QFont::Normal);
        p.setFont(f);
        p.drawText(r.adjusted(14, compact ? 5 : 8, -6, compact ? -29 : -34), Qt::AlignLeft | Qt::AlignVCenter, titres.at(i));
        f.setPixelSize(19);
        f.setWeight(QFont::Bold);
        p.setFont(f);
        p.drawText(r.adjusted(14, compact ? 23 : 28, -6, compact ? -3 : -6), Qt::AlignLeft | Qt::AlignVCenter, valeurs.at(i));
    }
}

// ================= COURBE =================

CourbePrevisions::CourbePrevisions(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(140);
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setDuration(1200);
    m_anim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { m_progres = v.toDouble(); update(); });
}

void CourbePrevisions::setJours(const QVector<Jour> &jours)
{
    m_jours = jours;
    m_anim->stop();
    m_anim->start();
    update();
}

void CourbePrevisions::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);

    if (m_jours.isEmpty())
    {
        p.setPen(QColor("#7B8A9E"));
        p.drawText(rect(), Qt::AlignCenter, "Prévisions indisponibles");
        return;
    }

    double mini = m_jours.first().tMin, maxi = m_jours.first().tMax;
    for (const Jour &j : m_jours)
    {
        mini = qMin(mini, j.tMin);
        maxi = qMax(maxi, j.tMax);
    }

    const double pas = double(width()) / m_jours.size();
    const double haut = 58, bas = height() - 52;
    auto y = [&](double t) { return bas - (t - mini) / qMax(1.0, maxi - mini) * (bas - haut); };

    QPainterPath cMax, cMin;
    for (int i = 0; i < m_jours.size(); ++i)
    {
        const Jour &j = m_jours.at(i);
        const double x = pas * (i + 0.5);
        const QPointF a(x, y(j.tMax)), b(x, y(j.tMin));
        if (i == 0)
        {
            cMax.moveTo(a);
            cMin.moveTo(b);
        }
        else
        {
            const double m = x - pas / 2;
            const Jour &k = m_jours.at(i - 1);
            cMax.cubicTo(QPointF(m, y(k.tMax)), QPointF(m, a.y()), a);
            cMin.cubicTo(QPointF(m, y(k.tMin)), QPointF(m, b.y()), b);
        }

        p.setPen(QColor("#1B2A41"));
        p.drawText(QRectF(x - pas / 2, 0, pas, 18), Qt::AlignCenter, j.nom);
        p.setPen(QColor("#7B8A9E"));
        p.drawText(QRectF(x - pas / 2, 18, pas, 18), Qt::AlignCenter, libelleMeteo(j.code).section(' ', 0, 0));

        // Probabilite de pluie
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(61, 143, 209, 60));
        const double h = 18 * j.pluieProba / 100.0 * m_progres;
        p.drawRoundedRect(QRectF(x - 9, height() - 18 - h, 18, h), 4, 4);
        p.setPen(QColor("#3D8FD1"));
        p.drawText(QRectF(x - pas / 2, height() - 18, pas, 18), Qt::AlignCenter,
                   QString("%1 %").arg(qRound(j.pluieProba)));
    }

    p.save();
    p.setClipRect(QRectF(0, 0, width() * m_progres, height()));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#F9822F"), 3));
    p.drawPath(cMax);
    p.setPen(QPen(QColor("#1FA7B8"), 3));
    p.drawPath(cMin);
    for (int i = 0; i < m_jours.size(); ++i)
    {
        const double x = pas * (i + 0.5);
        p.setPen(QColor("#1B2A41"));
        p.drawText(QRectF(x - 30, y(m_jours.at(i).tMax) - 22, 60, 16), Qt::AlignCenter,
                   QString("%1°").arg(qRound(m_jours.at(i).tMax)));
        p.drawText(QRectF(x - 30, y(m_jours.at(i).tMin) + 5, 60, 16), Qt::AlignCenter,
                   QString("%1°").arg(qRound(m_jours.at(i).tMin)));
    }
    p.restore();
}

// ================= CARTE DE LA TUNISIE =================

CarteStations::CarteStations(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(170, 180);
    setMouseTracking(true);
}

void CarteStations::setStations(const QVector<Point> &points)
{
    m_points = points;
    update();
}

void CarteStations::setSelection(int index)
{
    m_selection = index;
    update();
}

// Zone affichee : longitude 7.3 a 11.8, latitude 30.1 a 37.6
QPointF CarteStations::projeter(double latitude, double longitude) const
{
    const double kx = qCos(qDegreesToRadians(34.0));
    const double largeur = (11.8 - 7.3) * kx;
    const double hauteur = 37.6 - 30.1;
    const double echelle = qMin((width() - 20) / largeur, (height() - 20) / hauteur);
    const double x0 = (width() - largeur * echelle) / 2.0;
    const double y0 = (height() - hauteur * echelle) / 2.0;
    return QPointF(x0 + (longitude - 7.3) * kx * echelle, y0 + (37.6 - latitude) * echelle);
}

void CarteStations::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#CDE9F5"));
    p.drawRoundedRect(rect(), 16, 16);

    // Contour simplifie de la Tunisie (longitude, latitude)
    static const double contour[][2] = {
        {8.62,36.94},{8.95,36.98},{9.21,37.23},{9.74,37.33},{9.87,37.25},{10.20,37.18},
        {10.18,37.06},{10.25,36.80},{10.57,36.83},{11.04,37.08},{11.10,36.89},{10.75,36.45},
        {10.55,36.35},{10.47,36.00},{10.64,35.83},{10.83,35.77},{11.06,35.50},{11.04,35.23},
        {10.76,34.74},{10.28,34.40},{10.03,34.10},{10.10,33.89},{10.45,33.65},{10.72,33.71},
        {10.90,33.50},{11.20,33.28},{11.57,33.17},{11.48,32.37},{10.95,32.14},{10.30,31.70},
        {10.12,31.47},{9.95,30.53},{9.55,30.23},{9.06,32.10},{8.35,32.53},{8.30,32.95},
        {7.83,33.21},{7.52,33.90},{7.70,34.20},{8.25,34.65},{8.40,35.30},{8.25,35.80},
        {8.45,36.45},{8.20,36.52}
    };

    QPainterPath pays;
    pays.moveTo(projeter(contour[0][1], contour[0][0]));
    for (const auto &c : contour)
        pays.lineTo(projeter(c[1], c[0]));
    pays.closeSubpath();

    p.setBrush(QColor(27, 42, 65, 25));
    p.drawPath(pays.translated(4, 6));
    p.setPen(QPen(QColor("#8CC9D3"), 1.5));
    p.setBrush(QColor("#FBFDF9"));
    p.drawPath(pays);
    p.drawEllipse(projeter(33.80, 10.89), 9, 6); // Djerba

    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    struct Ville { const char *nom; double lat, lon; };
    static const Ville villes[] = {
        {"Tunis",36.80,10.18},{"Sousse",35.83,10.60},{"Sfax",34.74,10.76},
        {"Kairouan",35.68,10.10},{"Gafsa",34.42,8.78},{"Tataouine",32.93,10.45}
    };
    for (const Ville &v : villes)
    {
        const QPointF pos = projeter(v.lat, v.lon);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#A9B7C6"));
        p.drawEllipse(pos, 2.5, 2.5);
        p.setPen(QColor("#7B8A9E"));
        const bool kairouan = QString(v.nom) == "Kairouan";
        p.drawText(pos + QPointF(kairouan ? -60 : -52, kairouan ? 10 : 0), QString::fromUtf8(v.nom));
    }

    for (int i = 0; i < m_points.size(); ++i)
    {
        const Point &s = m_points.at(i);
        QColor couleur("#D64545");
        if (s.etat == "Actif")
            couleur = QColor("#1FA7B8");
        else if (s.etat == "Maintenance")
            couleur = QColor("#F9822F");

        const QPointF pos = projeter(s.latitude, s.longitude);
        if (i == m_selection)
        {
            p.setPen(Qt::NoPen);
            QColor halo = couleur;
            halo.setAlpha(60);
            p.setBrush(halo);
            p.drawEllipse(pos, 17, 17);
        }
        p.setPen(QPen(Qt::white, 2.5));
        p.setBrush(couleur);
        p.drawEllipse(pos, 8, 8);
    }
}

int CarteStations::stationSous(const QPointF &pos) const
{
    for (int i = 0; i < m_points.size(); ++i)
        if ((pos - projeter(m_points.at(i).latitude, m_points.at(i).longitude)).manhattanLength() < 15)
            return i;
    return -1;
}

void CarteStations::mouseMoveEvent(QMouseEvent *event)
{
    const int i = stationSous(event->position());
    setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (i >= 0)
    {
        const Point &s = m_points.at(i);
        QToolTip::showText(event->globalPosition().toPoint(),
                           s.nom + "\n" + s.lieu + "\n" + s.etat, this);
    }
    else
        QToolTip::hideText();
}

void CarteStations::mousePressEvent(QMouseEvent *event)
{
    const int i = stationSous(event->position());
    if (i >= 0 && surClic)
        surClic(i);
}
