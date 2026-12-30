#ifndef DASHBOARDPAGE_H
#define DASHBOARDPAGE_H

#include <QList>
#include <QString>
#include <QVector>
#include <QWidget>

#include "weatherwidgets.h"

class QFrame;
class QLabel;
class QNetworkAccessManager;

// Page d'accueil (tableau de bord)
class DashboardPage : public QWidget
{
public:
    explicit DashboardPage(QWidget *parent = nullptr);
    void rafraichir(const QString &prenom, const QString &role);

private:
    void majHorloge();
    void chargerCompteurs();
    void chargerStations();
    void chargerActivite();
    void choisirStation(int index);
    void chargerMeteo();
    void afficherAlertes(const QVector<Jour> &jours);
    void animerEntree();

    QLabel *m_bienvenue, *m_profil, *m_date;
    QLabel *m_nombres[4];
    QLabel *m_alertes, *m_activite;
    CielMeteo *m_ciel;
    CourbePrevisions *m_courbe;
    CarteStations *m_carte;
    QList<QFrame *> m_cartes;

    QNetworkAccessManager *m_reseau;
    QVector<CarteStations::Point> m_stations;
    int m_station = -1;
    int m_requete = 0;   // ignore les reponses perimees
    double m_latitude = 36.8065, m_longitude = 10.1815; // Tunis par defaut
};

#endif // DASHBOARDPAGE_H
