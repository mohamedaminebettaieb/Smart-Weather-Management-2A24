#ifndef UTILISATEUR_H
#define UTILISATEUR_H

#include <QString>
#include <QList>

class Utilisateur
{
private:
    int id;
    QString nom, prenom, tel, role, mdp, email;
    QString questionSecrete;   // question choisie à l'inscription
    QString reponseSecrete;    // réponse HACHEE (SHA-256), jamais en clair

public:
    Utilisateur();

    int getId() const;
    QString getNom() const;
    QString getPrenom() const;
    QString getTel() const;
    QString getRole() const;
    QString getMdp() const;
    QString getEmail() const;
    QString getQuestionSecrete() const;
    QString getReponseSecrete() const;

    void setId(int id);
    void setNom(const QString &nom);
    void setPrenom(const QString &prenom);
    void setTel(const QString &tel);
    void setRole(const QString &role);
    void setMdp(const QString &mdp);
    void setEmail(const QString &email);
    void setQuestionSecrete(const QString &question);
    void setReponseSecrete(const QString &reponseHachee);

    // ----- CRUD -----
    bool ajouter(QString *erreur = nullptr);
    bool modifier(QString *erreur = nullptr);
    static bool supprimer(int id, QString *erreur = nullptr);
    static QList<Utilisateur> afficher(QString *erreur = nullptr);
};

#endif