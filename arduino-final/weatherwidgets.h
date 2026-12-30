#ifndef WEATHERWIDGETS_H
#define WEATHERWIDGETS_H

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>

class QTimer;
class QVariantAnimation;

// Ambiance graphique selon la meteo reelle
enum class Ambiance { Secours, Soleil, Nuages, Pluie, Orage, Nuit, Couchant };

struct Meteo
{
    double temperature = 0, ressenti = 0, humidite = 0, vent = 0;
    double visibiliteKm = -1, pression = -1;
    int code = -1;
};

struct Jour
{
    QString nom;
    double tMax = 0, tMin = 0, pluieProba = 0, pluieMm = 0, ventMax = 0;
    int code = 0;
};

QString libelleMeteo(int code);
Ambiance ambiancePour(int code, bool jour, bool finDeJournee);

// Grand ciel anime
class CielMeteo : public QWidget
{
public:
    explicit CielMeteo(QWidget *parent = nullptr);
    void setLieu(const QString &lieu);
    void setMeteo(const Meteo &meteo, Ambiance ambiance);
    void setIndisponible(const QString &raison);

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    void changerAmbiance(Ambiance a);

    Meteo m_meteo;
    Ambiance m_ambiance = Ambiance::Secours;
    QString m_lieu, m_message = "Chargement de la météo…";
    bool m_valide = false;
    double m_phase = 0, m_tempAffichee = 0;
    QColor m_haut, m_bas, m_texte;
    QTimer *m_timer;
    QVariantAnimation *m_fondu, *m_compteur;
};

// Courbe des previsions (trace progressif)
class CourbePrevisions : public QWidget
{
public:
    explicit CourbePrevisions(QWidget *parent = nullptr);
    void setJours(const QVector<Jour> &jours);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<Jour> m_jours;
    double m_progres = 1.0;
    QVariantAnimation *m_anim;
};

// Carte de la Tunisie avec les stations cliquables
class CarteStations : public QWidget
{
public:
    struct Point
    {
        QString nom, lieu, etat;
        double latitude = 0, longitude = 0;
    };

    explicit CarteStations(QWidget *parent = nullptr);
    void setStations(const QVector<Point> &points);
    void setSelection(int index);
    std::function<void(int)> surClic;

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QPointF projeter(double latitude, double longitude) const;
    int stationSous(const QPointF &pos) const;
    QVector<Point> m_points;
    int m_selection = -1;
};

#endif // WEATHERWIDGETS_H
