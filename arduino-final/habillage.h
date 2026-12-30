#ifndef HABILLAGE_H
#define HABILLAGE_H

#include <QString>

class QWidget;

// Habillage commun des pages de gestion : presentation uniquement
// (couleurs, cartes, animations, pastilles de statut, carte des stations).
namespace Habillage
{
    void preparer(QWidget *page);   // une fois, au demarrage
    void afficher(QWidget *page);   // a chaque ouverture de la page
    // Meme style pour la gestion des utilisateurs (sans modifier son code)
    void preparerUtilisateurs(QWidget *fenetre);
    QString styleDialogues();       // style des boites de confirmation
}

#endif // HABILLAGE_H
