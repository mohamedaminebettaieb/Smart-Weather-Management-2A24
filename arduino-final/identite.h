#ifndef IDENTITE_H
#define IDENTITE_H

#include <QPixmap>

class QPainter;
class QPointF;
class QWidget;

// Identite visuelle : logo SmartWeather / Nimbus et page de connexion.
namespace Identite
{
    void dessinerLogo(QPainter &p, const QPointF &centre, double rayon);
    QPixmap logo(int taille);
    // Habille la page de connexion existante (memes champs, memes signaux)
    void habillerConnexion(QWidget *fenetreUtilisateurs);
    // Fenetre modale : vrai si l'utilisateur choisit « Se deconnecter »
    bool confirmerDeconnexion(QWidget *fenetre);
}

#endif // IDENTITE_H
