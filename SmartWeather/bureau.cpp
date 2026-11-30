#include "bureau.h"

#include <QDebug>
#include <QObject>
#include <QSqlError>
#include <utility>
#include "connection.h"

// Toutes les requêtes utilisent des requêtes préparées :
// prepare() + bindValue() + exec()  ->  protection contre l'injection SQL.
//
// La date est liée sous forme de texte et convertie côté Oracle avec
// TO_DATE : c'est plus fiable avec le pilote ODBC qu'un QDate lié directement.

bureau::bureau(int id, QString localisation, QDate dateOuverture, QString statut, QString utilisateur)
{
    this->id = id;
    this->localisation = localisation;
    this->dateOuverture = dateOuverture;
    this->statut = statut;
    this->utilisateur = utilisateur;
}


bool bureau::valider(QString *message) const
{
    QString erreur;

    if (id <= 0)
        erreur = QString::fromUtf8("L'id doit être un entier positif.");
    else if (localisation.trimmed().isEmpty())
        erreur = QString::fromUtf8("La localisation est obligatoire.");
    else if (localisation.trimmed().size() >
             (Connection::longueurColonne("BUREAUX", "LOCALISATION_BUREAU") > 0
                  ? Connection::longueurColonne("BUREAUX", "LOCALISATION_BUREAU") : 50))
        erreur = QString::fromUtf8("La localisation ne doit pas dépasser %1 caractères.")
                     .arg(Connection::longueurColonne("BUREAUX", "LOCALISATION_BUREAU") > 0
                              ? Connection::longueurColonne("BUREAUX", "LOCALISATION_BUREAU") : 50);
    else if (!dateOuverture.isValid())
        erreur = QString::fromUtf8("La date d'ouverture est invalide.");
    else if (dateOuverture > QDate::currentDate())
        erreur = QString::fromUtf8("La date d'ouverture ne peut pas être dans le futur.");
    else if (statut != "Actif" && statut != "Inactif")
        erreur = QString::fromUtf8("Le statut doit être « Actif » ou « Inactif ».");
    else if (utilisateur != "Administrateur" && utilisateur != "Technicien")
        erreur = QString::fromUtf8("L'utilisateur doit être « Administrateur » ou « Technicien ».");

    if (message)
        *message = erreur;
    return erreur.isEmpty();
}


// ---------------------------------------------------------------- CREATE
bool bureau::ajouter()
{
    erreurSql.clear();
    if (!valider(&erreurSql))
        return false;

    QSqlQuery query;
    query.prepare("insert into bureaux (ID_BUREAU, LOCALISATION_BUREAU, DATE_OUVERTURE, "
                  "STATUT_BUREAU, UTILISATEUR_BUREAU) "
                  "values (:id, :loc, TO_DATE(:date, 'YYYY-MM-DD'), :statut, :user)");
    query.bindValue(":id", id);
    query.bindValue(":loc", localisation.trimmed());
    query.bindValue(":date", dateOuverture.toString("yyyy-MM-dd"));
    query.bindValue(":statut", statut);
    query.bindValue(":user", utilisateur);

    if (!query.exec()) {
        erreurSql = query.lastError().text();
        qDebug() << "bureau::ajouter :" << erreurSql;
        return false;
    }
    return true;
}


// ---------------------------------------------------------------- READ
QSqlQueryModel *bureau::afficher(QObject *parent)
{
    QSqlQueryModel *model = new QSqlQueryModel(parent);

    model->setQuery("select ID_BUREAU, LOCALISATION_BUREAU, DATE_OUVERTURE, "
                    "STATUT_BUREAU, UTILISATEUR_BUREAU "
                    "from bureaux order by ID_BUREAU");

    if (model->lastError().isValid())
        qDebug() << "bureau::afficher :" << model->lastError().text();

    model->setHeaderData(0, Qt::Horizontal, QObject::tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Localisation"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Date d'ouverture"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Statut"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Utilisateur"));

    return model;
}


// ---------------------------------------------------------------- UPDATE
bool bureau::modifier()
{
    erreurSql.clear();
    if (!valider(&erreurSql))
        return false;

    QSqlQuery query;
    query.prepare("update bureaux set LOCALISATION_BUREAU = :loc, "
                  "DATE_OUVERTURE = TO_DATE(:date, 'YYYY-MM-DD'), "
                  "STATUT_BUREAU = :statut, "
                  "UTILISATEUR_BUREAU = :user "
                  "where ID_BUREAU = :id");
    query.bindValue(":loc", localisation.trimmed());
    query.bindValue(":date", dateOuverture.toString("yyyy-MM-dd"));
    query.bindValue(":statut", statut);
    query.bindValue(":user", utilisateur);
    query.bindValue(":id", id);

    if (!query.exec()) {
        erreurSql = query.lastError().text();
        qDebug() << "bureau::modifier :" << erreurSql;
        return false;
    }
    if (query.numRowsAffected() <= 0) {
        erreurSql = QString::fromUtf8("Aucun bureau avec l'ID %1.").arg(id);
        return false;
    }
    return true;
}


// ---------------------------------------------------------------- DELETE
bool bureau::supprimer(int id)
{
    erreurSql.clear();
    if (id <= 0) {
        erreurSql = QString::fromUtf8("L'id doit être un entier positif.");
        return false;
    }

    QSqlQuery query;
    query.prepare("delete from bureaux where ID_BUREAU = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        erreurSql = query.lastError().text();
        qDebug() << "bureau::supprimer :" << erreurSql;
        if (erreurSql.contains("ORA-02292"))   // clés étrangères STATIONS / GERER -> BUREAUX
            erreurSql = QString::fromUtf8("Ce bureau est utilisé par des stations ou des utilisateurs "
                                          "(tables STATIONS / GÉRER) : supprimez ou déplacez-les d'abord.");
        return false;
    }
    if (query.numRowsAffected() <= 0) {
        erreurSql = QString::fromUtf8("Aucun bureau avec l'ID %1.").arg(id);
        return false;
    }
    return true;
}


// ---------------------------------------------------------------- MÉTIERS

static const char *kSelectBureaux =
    "select ID_BUREAU, LOCALISATION_BUREAU, DATE_OUVERTURE, "
    "STATUT_BUREAU, UTILISATEUR_BUREAU from bureaux ";

// Champ choisi dans l'interface -> clause ORDER BY.
// Liste fermée : le texte de l'interface n'est jamais collé tel quel dans la requête.
// ID_BUREAU en second critère : ordre stable quand deux bureaux sont à égalité.
static QString ordreTri(const QString &champTri)
{
    if (champTri == "Date d'ouverture")
        return "order by DATE_OUVERTURE, ID_BUREAU";
    if (champTri == "Localisation")   // NLSSORT : accents triés comme en français (Béja, Gabès...)
        return "order by NLSSORT(LOCALISATION_BUREAU, 'NLS_SORT=FRENCH'), ID_BUREAU";
    return "order by ID_BUREAU";
}

// ---------------------------------------------------------------- TRI
QSqlQueryModel *bureau::trier(const QString &champTri, QObject *parent)
{
    QSqlQueryModel *model = new QSqlQueryModel(parent);
    model->setQuery(QString(kSelectBureaux) + ordreTri(champTri));

    if (model->lastError().isValid())
        qDebug() << "bureau::trier :" << model->lastError().text();
    return model;
}

// ---------------------------------------------------------------- RECHERCHE
// Par ID (l'ID contient le texte) ou par statut (le statut commence par le texte) :
// "act" ne trouve que les bureaux actifs, "in" les inactifs.
QSqlQueryModel *bureau::rechercher(const QString &texte, const QString &champTri, QObject *parent)
{
    const QString t = texte.trimmed();

    QSqlQuery query;
    query.prepare(QString(kSelectBureaux)
                  + "where TO_CHAR(ID_BUREAU) like :id "
                    "or UPPER(STATUT_BUREAU) like UPPER(:statut) "
                  + ordreTri(champTri));
    query.bindValue(":id", "%" + t + "%");
    query.bindValue(":statut", t + "%");

    if (!query.exec())
        qDebug() << "bureau::rechercher :" << query.lastError().text();

    // Qt 6 : QSqlQuery ne se copie pas, on le déplace dans le modèle
    QSqlQueryModel *model = new QSqlQueryModel(parent);
    model->setQuery(std::move(query));

    if (model->lastError().isValid())
        qDebug() << "bureau::rechercher (modèle) :" << model->lastError().text();
    return model;
}