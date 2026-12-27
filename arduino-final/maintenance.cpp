#include "maintenance.h"

#include <QDebug>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSet>
#include <QHash>
#include <QVariant>

const QString MaintenanceDAO::STATUT_MAINTENANCE = QStringLiteral("En maintenance");
const QString MaintenanceDAO::STATUT_ACTIF = QStringLiteral("Actif");

namespace
{
struct OracleColumnType
{
    QString dataType;
    int precision = -1;
    int scale = -1;
};

bool checkSchema(QString *error)
{
    const QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        if (error) *error = QString::fromUtf8("La connexion Oracle n'est pas ouverte.");
        return false;
    }

    QSqlQuery columns(db);
    if (!columns.exec(QStringLiteral(
            "SELECT TABLE_NAME, COLUMN_NAME, DATA_TYPE, DATA_PRECISION, DATA_SCALE "
            "FROM USER_TAB_COLUMNS WHERE TABLE_NAME IN "
            "('EQUIPEMENTS', 'TECHNICIENS', 'MAINTENIR')"))) {
        if (error) *error = QString::fromUtf8("Vérification des colonnes Oracle impossible : ")
                            + columns.lastError().text();
        return false;
    }

    QHash<QString, OracleColumnType> known;
    while (columns.next()) {
        const QString table = columns.value(0).toString().toUpper();
        const QString column = columns.value(1).toString().toUpper();
        OracleColumnType type;
        type.dataType = columns.value(2).toString().toUpper();
        type.precision = columns.value(3).isNull() ? -1 : columns.value(3).toInt();
        type.scale = columns.value(4).isNull() ? -1 : columns.value(4).toInt();
        known.insert(table + QLatin1Char('.') + column, type);
    }

    const QStringList required = {
        "EQUIPEMENTS.ID_EQUIPEMENT", "EQUIPEMENTS.NOM_EQUIPEMENT",
        "EQUIPEMENTS.TYPE_EQUIPEMENT", "EQUIPEMENTS.LOCALISATION_EQUIPEMENT",
        "EQUIPEMENTS.STATUT_EQUIPEMENT", "TECHNICIENS.ID_TECHNICIEN",
        "MAINTENIR.ID_EQUIPEMENT", "MAINTENIR.ID_TECHNICIEN"
    };
    for (const QString &key : required) {
        if (!known.contains(key)) {
            if (error) *error = QString::fromUtf8("Schéma incompatible : colonne Oracle absente : ") + key;
            return false;
        }
    }

    const QString statusType = known.value(QStringLiteral("EQUIPEMENTS.STATUT_EQUIPEMENT")).dataType;
    if (statusType != QStringLiteral("CHAR") && statusType != QStringLiteral("VARCHAR2")
        && statusType != QStringLiteral("NCHAR") && statusType != QStringLiteral("NVARCHAR2")) {
        if (error) *error = QString::fromUtf8(
            "Schéma incompatible : EQUIPEMENTS.STATUT_EQUIPEMENT doit être une colonne texte.");
        return false;
    }

    const auto matchingIdType = [&known](const QString &relationKey, const QString &parentKey) {
        const OracleColumnType relationType = known.value(relationKey);
        const OracleColumnType parentType = known.value(parentKey);
        if (relationType.dataType != parentType.dataType)
            return false;
        if (relationType.dataType == QStringLiteral("NUMBER"))
            return relationType.precision == parentType.precision
                   && relationType.scale == parentType.scale;
        return true;
    };
    if (!matchingIdType(QStringLiteral("MAINTENIR.ID_EQUIPEMENT"),
                        QStringLiteral("EQUIPEMENTS.ID_EQUIPEMENT"))
        || !matchingIdType(QStringLiteral("MAINTENIR.ID_TECHNICIEN"),
                           QStringLiteral("TECHNICIENS.ID_TECHNICIEN"))) {
        if (error) *error = QString::fromUtf8(
            "Schéma incompatible : les types d'identifiant de MAINTENIR ne correspondent pas aux tables parentes.");
        return false;
    }

    QSqlQuery primaryKey(db);
    if (!primaryKey.exec(QStringLiteral(
            "SELECT cc.CONSTRAINT_NAME, cc.COLUMN_NAME "
            "FROM USER_CONSTRAINTS c JOIN USER_CONS_COLUMNS cc "
            "ON cc.CONSTRAINT_NAME = c.CONSTRAINT_NAME "
            "WHERE c.TABLE_NAME = 'MAINTENIR' AND c.CONSTRAINT_TYPE = 'P' "
            "ORDER BY cc.POSITION"))) {
        if (error) *error = QString::fromUtf8("Vérification de la clé primaire MAINTENIR impossible : ")
                            + primaryKey.lastError().text();
        return false;
    }
    QString primaryKeyName;
    QStringList primaryKeyColumns;
    while (primaryKey.next()) {
        const QString name = primaryKey.value(0).toString();
        if (primaryKeyName.isEmpty())
            primaryKeyName = name;
        if (name != primaryKeyName) {
            if (error) *error = QString::fromUtf8("Schéma incompatible : plusieurs clés primaires MAINTENIR.");
            return false;
        }
        primaryKeyColumns.append(primaryKey.value(1).toString().toUpper());
    }
    QSet<QString> primaryKeySet(primaryKeyColumns.cbegin(), primaryKeyColumns.cend());
    if (primaryKeySet != QSet<QString>{QStringLiteral("ID_EQUIPEMENT"), QStringLiteral("ID_TECHNICIEN")}) {
        if (error) *error = QString::fromUtf8(
            "Schéma incompatible : MAINTENIR doit avoir une clé primaire composée de ID_EQUIPEMENT et ID_TECHNICIEN.");
        return false;
    }

    QSqlQuery foreignKeys(db);
    if (!foreignKeys.exec(QStringLiteral(
            "SELECT fkcol.COLUMN_NAME, pk.TABLE_NAME, pkcol.COLUMN_NAME "
            "FROM USER_CONSTRAINTS fk "
            "JOIN USER_CONS_COLUMNS fkcol ON fkcol.CONSTRAINT_NAME = fk.CONSTRAINT_NAME "
            "JOIN USER_CONSTRAINTS pk ON pk.CONSTRAINT_NAME = fk.R_CONSTRAINT_NAME "
            "JOIN USER_CONS_COLUMNS pkcol ON pkcol.CONSTRAINT_NAME = pk.CONSTRAINT_NAME "
            "AND pkcol.POSITION = fkcol.POSITION "
            "WHERE fk.TABLE_NAME = 'MAINTENIR' AND fk.CONSTRAINT_TYPE = 'R' "
            "AND pk.TABLE_NAME IN ('TECHNICIENS', 'EQUIPEMENTS')"))) {
        if (error) *error = QString::fromUtf8("Vérification des clés étrangères MAINTENIR impossible : ")
                            + foreignKeys.lastError().text();
        return false;
    }
    bool equipmentForeignKey = false;
    bool technicianForeignKey = false;
    while (foreignKeys.next()) {
        const QString relationColumn = foreignKeys.value(0).toString().toUpper();
        const QString parentTable = foreignKeys.value(1).toString().toUpper();
        const QString parentColumn = foreignKeys.value(2).toString().toUpper();
        equipmentForeignKey |= relationColumn == QStringLiteral("ID_EQUIPEMENT")
                               && parentTable == QStringLiteral("EQUIPEMENTS")
                               && parentColumn == QStringLiteral("ID_EQUIPEMENT");
        technicianForeignKey |= relationColumn == QStringLiteral("ID_TECHNICIEN")
                                && parentTable == QStringLiteral("TECHNICIENS")
                                && parentColumn == QStringLiteral("ID_TECHNICIEN");
    }
    if (!equipmentForeignKey || !technicianForeignKey) {
        if (error) *error = QString::fromUtf8(
            "Schéma incompatible : Oracle ne confirme pas les deux clés étrangères de MAINTENIR.");
        return false;
    }

    if (error) error->clear();
    return true;
}
}

bool MaintenanceDAO::schemaCompatible(QString *erreur)
{
    return checkSchema(erreur);
}

QList<EquipementMaintenance> MaintenanceDAO::equipementsEnMaintenance(QString *erreur)
{
    QList<EquipementMaintenance> liste;

    if (!schemaCompatible(erreur))
        return liste;

    QSqlQuery q;
    q.prepare("SELECT ID_EQUIPEMENT, NOM_EQUIPEMENT, TYPE_EQUIPEMENT, "
              "LOCALISATION_EQUIPEMENT, STATUT_EQUIPEMENT "
              "FROM EQUIPEMENTS "
              "WHERE UPPER(TRIM(STATUT_EQUIPEMENT)) = UPPER(:statut) "
              "ORDER BY LENGTH(ID_EQUIPEMENT), ID_EQUIPEMENT");
    q.bindValue(":statut", STATUT_MAINTENANCE);

    if (!q.exec())
    {
        if (erreur) *erreur = q.lastError().text();
        qDebug() << "equipementsEnMaintenance :" << q.lastError().text();
        return liste;
    }

    while (q.next())
    {
        EquipementMaintenance e;
        e.id = q.value(0).toString();
        e.nom = q.value(1).toString();
        e.type = q.value(2).toString();
        e.localisation = q.value(3).toString();
        e.statut = q.value(4).toString().trimmed();
        liste.append(e);
    }
    return liste;
}

QList<EquipementMaintenance> MaintenanceDAO::tousLesEquipements(QString *erreur)
{
    QList<EquipementMaintenance> liste;

    if (!schemaCompatible(erreur))
        return liste;

    QSqlQuery q;
    q.prepare("SELECT ID_EQUIPEMENT, NOM_EQUIPEMENT, TYPE_EQUIPEMENT, "
              "LOCALISATION_EQUIPEMENT, STATUT_EQUIPEMENT "
              "FROM EQUIPEMENTS ORDER BY LENGTH(ID_EQUIPEMENT), ID_EQUIPEMENT");

    if (!q.exec())
    {
        if (erreur) *erreur = q.lastError().text();
        return liste;
    }

    while (q.next())
    {
        EquipementMaintenance e;
        e.id = q.value(0).toString();
        e.nom = q.value(1).toString();
        e.type = q.value(2).toString();
        e.localisation = q.value(3).toString();
        e.statut = q.value(4).toString().trimmed();
        liste.append(e);
    }
    return liste;
}

bool MaintenanceDAO::signalerMaintenance(const QString &idEquipement, QString &message)
{
    message.clear();
    if (!schemaCompatible(&message))
        return false;

    QSqlQuery q;
    q.prepare("UPDATE EQUIPEMENTS SET STATUT_EQUIPEMENT = :nouveau "
              "WHERE ID_EQUIPEMENT = :id AND UPPER(TRIM(STATUT_EQUIPEMENT)) = UPPER(:ancien)");
    q.bindValue(":nouveau", STATUT_MAINTENANCE);
    q.bindValue(":id", idEquipement);
    q.bindValue(":ancien", STATUT_ACTIF);

    if (!q.exec())
    {
        message = QString::fromUtf8("Mise à jour impossible :\n") + q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() != 1)
    {
        message = QString::fromUtf8("Seul un équipement « Actif » peut être passé en maintenance.");
        return false;
    }

    message = QString::fromUtf8("L'équipement %1 est maintenant « En maintenance ».").arg(idEquipement);
    return true;
}

QString MaintenanceDAO::statutReel(const QString &idEquipement, QString *erreur)
{
    if (!schemaCompatible(erreur))
        return QString();

    QSqlQuery q;
    q.prepare("SELECT STATUT_EQUIPEMENT FROM EQUIPEMENTS WHERE ID_EQUIPEMENT = :id");
    q.bindValue(":id", idEquipement);

    if (!q.exec())
    {
        if (erreur) *erreur = q.lastError().text();
        return QString();
    }
    if (q.next())
        return q.value(0).toString().trimmed();
    return QString();
}

bool MaintenanceDAO::associationExiste(const QString &idEquipement, int idTechnicien)
{
    if (!schemaCompatible())
        return false;

    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM MAINTENIR "
              "WHERE ID_EQUIPEMENT = :eq AND ID_TECHNICIEN = :tech");
    q.bindValue(":eq", idEquipement);
    q.bindValue(":tech", QString::number(idTechnicien));
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

bool MaintenanceDAO::prendreEnCharge(const QString &idEquipement, int idTechnicien, QString &message)
{
    message.clear();

    if (!schemaCompatible(&message))
        return false;

    QSqlDatabase db = QSqlDatabase::database();   // connexion Oracle ouverte par Connection
    if (!db.isOpen())
    {
        message = QString::fromUtf8("La connexion à la base Oracle n'est pas ouverte.");
        return false;
    }

    const QString idTech = QString::number(idTechnicien);

    if (!db.transaction())
    {
        message = QString::fromUtf8("Impossible de démarrer la transaction : ") + db.lastError().text();
        return false;
    }

    // Toute erreur : ROLLBACK + message
    auto echec = [&](const QString &texte, const QSqlError &err = QSqlError()) -> bool
    {
        message = texte;
        if (err.isValid() && !err.text().trimmed().isEmpty())
            message += "\n" + err.text();
        db.rollback();
        return false;
    };

    // 1) l'équipement existe ? statut réel (ligne verrouillée jusqu'au COMMIT / ROLLBACK)
    QSqlQuery q(db);
    q.prepare("SELECT STATUT_EQUIPEMENT FROM EQUIPEMENTS WHERE ID_EQUIPEMENT = :id FOR UPDATE");
    q.bindValue(":id", idEquipement);
    if (!q.exec())
        return echec(QString::fromUtf8("Lecture de l'équipement impossible."), q.lastError());
    if (!q.next())
        return echec(QString::fromUtf8("Cet équipement n'existe plus dans la base de données."));

    const QString statut = q.value(0).toString().trimmed();

    // Contrôle métier réalisé dans le code (pas seulement dans l'interface)
    if (statut.compare(STATUT_MAINTENANCE, Qt::CaseInsensitive) != 0)
        return echec(QString::fromUtf8("Cet équipement n'est pas actuellement en maintenance. "
                                       "Vous ne pouvez pas le prendre en charge."));

    // 2) le technicien existe ?
    QSqlQuery qt(db);
    qt.prepare("SELECT COUNT(*) FROM TECHNICIENS WHERE ID_TECHNICIEN = :id");
    qt.bindValue(":id", idTech);
    if (!qt.exec() || !qt.next())
        return echec(QString::fromUtf8("Lecture du technicien impossible."), qt.lastError());
    if (qt.value(0).toInt() == 0)
        return echec(QString::fromUtf8("Ce technicien n'existe plus dans la base de données."));

    // 3) relation MAINTENIR : jamais de doublon
    QSqlQuery qa(db);
    qa.prepare("SELECT COUNT(*) FROM MAINTENIR WHERE ID_EQUIPEMENT = :eq AND ID_TECHNICIEN = :tech");
    qa.bindValue(":eq", idEquipement);
    qa.bindValue(":tech", idTech);
    if (!qa.exec() || !qa.next())
        return echec(QString::fromUtf8("Vérification de la relation MAINTENIR impossible."), qa.lastError());

    const bool dejaAssocie = qa.value(0).toInt() > 0;

    if (!dejaAssocie)
    {
        QSqlQuery qi(db);
        qi.prepare("INSERT INTO MAINTENIR (ID_EQUIPEMENT, ID_TECHNICIEN) VALUES (:eq, :tech)");
        qi.bindValue(":eq", idEquipement);
        qi.bindValue(":tech", idTech);
        if (!qi.exec())
            return echec(QString::fromUtf8("Enregistrement de la relation MAINTENIR impossible."), qi.lastError());
    }

    // 4) l'équipement redevient "Actif" (même transaction)
    QSqlQuery qu(db);
    qu.prepare("UPDATE EQUIPEMENTS SET STATUT_EQUIPEMENT = :nouveau "
               "WHERE ID_EQUIPEMENT = :id AND UPPER(TRIM(STATUT_EQUIPEMENT)) = UPPER(:ancien)");
    qu.bindValue(":nouveau", STATUT_ACTIF);
    qu.bindValue(":id", idEquipement);
    qu.bindValue(":ancien", STATUT_MAINTENANCE);
    if (!qu.exec())
        return echec(QString::fromUtf8("Mise à jour du statut de l'équipement impossible."), qu.lastError());
    if (qu.numRowsAffected() != 1)
        return echec(QString::fromUtf8("Le statut de l'équipement n'a pas pu être modifié "
                                       "(il a peut-être été changé par un autre utilisateur)."));

    if (!db.commit())
        return echec(QString::fromUtf8("Validation de la transaction impossible."), db.lastError());

    message = dejaAssocie
        ? QString::fromUtf8("Ce technicien était déjà associé à cet équipement (aucun doublon créé dans MAINTENIR).\n"
                            "L'équipement est de nouveau « Actif ».")
        : QString::fromUtf8("Prise en charge enregistrée dans MAINTENIR.\nL'équipement est de nouveau « Actif ».");
    return true;
}
