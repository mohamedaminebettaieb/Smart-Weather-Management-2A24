#include "oraclereadrepository.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSet>
#include <QStringList>
#include <QVariant>
#include <QDebug>
#include <QRegularExpression>

namespace {
constexpr int MaxRows = 50;

QJsonObject unavailable(const QString &reason)
{
    return {{QStringLiteral("available"), false},
            {QStringLiteral("reason"), reason},
            {QStringLiteral("records"), QJsonArray()}};
}

QJsonObject queryRows(QSqlQuery &query, const QStringList &columns)
{
    if (!QSqlDatabase::database().isOpen())
        return unavailable(QStringLiteral("La connexion Oracle existante n'est pas ouverte."));
    if (!query.exec()) {
        qWarning() << "OracleReadRepository query failed:" << query.lastError().text();
        return unavailable(QStringLiteral("La lecture Oracle a échoué."));
    }

    QJsonArray records;
    int rowsRead = 0;
    bool hasMore = false;
    while (query.next()) {
        if (rowsRead >= MaxRows) {
            hasMore = true;
            break;
        }
        QJsonObject row;
        for (int i = 0; i < columns.size(); ++i) {
            const QVariant value = query.value(i);
            row.insert(columns.at(i), value.isNull() ? QJsonValue(QJsonValue::Null)
                                                      : QJsonValue::fromVariant(value));
        }
        records.append(row);
        ++rowsRead;
    }
    return {{QStringLiteral("available"), true},
            {QStringLiteral("records"), records},
            {QStringLiteral("limit"), MaxRows},
            {QStringLiteral("limited"), hasMore}};
}

QStringList searchTerms(const QString &search)
{
    QString folded;
    const QString decomposed = search.left(200).normalized(QString::NormalizationForm_D);
    for (const QChar ch : decomposed) {
        if (ch.category() != QChar::Mark_NonSpacing)
            folded.append(ch);
    }

    static const QSet<QString> stopWords = {
        "A", "AU", "AUX", "AVEC", "CE", "CES", "CETTE", "COMBIEN", "D", "DANS",
        "DE", "DES", "DU", "EN", "EST", "ET", "LA", "LE", "LES", "LISTE",
        "MAINTENANT", "MOI", "MON", "OU", "ONT", "PAR", "POUR", "QUEL", "QUELLE",
        "QUELLES", "QUELS", "QUI", "SONT", "SUR", "UN", "UNE", "THE", "A", "AN",
        "AND", "ARE", "DO", "DOES", "FIND", "FOR", "FROM", "GET", "HAVE", "HAS", "HOW", "IS",
        "LIST", "ME", "NOW", "OF", "PLEASE", "SHOW", "THE", "WHAT", "WHEN", "WHICH",
        "WHO", "WITH", "STATUS", "STATUT", "STATE", "ETAT", "OFFICE", "OFFICES",
        "BUREAU", "BUREAUX", "STATION", "STATIONS",
        "TECHNICIEN", "TECHNICIENS", "TECHNICIAN", "TECHNICIANS", "EQUIPEMENT",
        "EQUIPEMENTS", "EQUIPMENT", "EQUIPMENTS", "UTILISATEUR", "UTILISATEURS"
    };

    QStringList terms = folded.toUpper().split(QRegularExpression(QStringLiteral("[^A-Z0-9]+")),
                                                Qt::SkipEmptyParts);
    QStringList usefulTerms;
    for (QString term : terms) {
        if (stopWords.contains(term))
            continue;
        if (term == QStringLiteral("INACTIFS") || term == QStringLiteral("INACTIVE")
            || term == QStringLiteral("INACTIVES"))
            term = QStringLiteral("INACTIF");
        else if (term == QStringLiteral("ACTIFS") || term == QStringLiteral("ACTIVE")
                 || term == QStringLiteral("ACTIVES"))
            term = QStringLiteral("ACTIF");
        usefulTerms.append(term);
    }
    return usefulTerms;
}

void prepareSearch(QSqlQuery &query, QString sql, const QString &search,
                   const QStringList &columns)
{
    const QStringList terms = searchTerms(search);
    QString predicate;
    for (const QString &term : terms) {
        predicate += QStringLiteral(" AND (");
        for (int i = 0; i < columns.size(); ++i) {
            if (i)
                predicate += QStringLiteral(" OR ");
            predicate += columns.at(i) + QStringLiteral(" LIKE ?");
        }
        predicate += QLatin1Char(')');
    }
    sql.replace(QStringLiteral("/*SEARCH*/"), terms.isEmpty() ? QStringLiteral("1=1") : predicate.mid(5));
    query.prepare(sql);
    for (const QString &term : terms) {
        const QString pattern = QLatin1Char('%') + term + QLatin1Char('%');
        for (int i = 0; i < columns.size(); ++i)
            query.addBindValue(pattern);
    }
}

QJsonObject toolError(const QString &reason)
{
    return unavailable(reason);
}
}

QJsonObject OracleReadRepository::execute(const QString &operation,
                                          const QJsonObject &arguments) const
{
    const QString search = arguments.value(QStringLiteral("search")).toString();
    if (operation == QStringLiteral("read_stations")) return readStations(search);
    if (operation == QStringLiteral("read_bureaux")) return readBureaux(search);
    if (operation == QStringLiteral("read_technicians")) return readTechnicians(search);
    if (operation == QStringLiteral("read_equipments")) return readEquipments(search);
    if (operation == QStringLiteral("read_technician_equipment")) return readTechnicianEquipment(search);
    if (operation == QStringLiteral("summarize_records"))
        return summarizeRecords(arguments.value(QStringLiteral("module")).toString());
    return toolError(QStringLiteral("Fonction de lecture non autorisée."));
}

QJsonObject OracleReadRepository::readStations(const QString &search) const
{
    QSqlQuery q;
    prepareSearch(q, QStringLiteral(
        "SELECT * FROM (SELECT s.ID_STATION, s.NOM_STATION, s.LOCALISATION_STATION, "
        "s.LATITUDE, s.LONGITUDE, s.DATE_INSTALLATION_STATION, s.TYPE_STATION, "
        "s.STATUT_STATION, s.ID_BUREAU, b.LOCALISATION_BUREAU "
        "FROM STATIONS s LEFT JOIN BUREAUX b ON b.ID_BUREAU = s.ID_BUREAU "
        "WHERE /*SEARCH*/ ORDER BY s.ID_STATION) WHERE ROWNUM <= 51"), search,
        {"UPPER(s.NOM_STATION)", "UPPER(s.LOCALISATION_STATION)", "UPPER(b.LOCALISATION_BUREAU)",
         "UPPER(s.STATUT_STATION)", "UPPER(s.TYPE_STATION)",
         "TO_CHAR(s.DATE_INSTALLATION_STATION, 'DD/MM/YYYY')", "TO_CHAR(s.ID_STATION)"});
    return queryRows(q, {"id_station", "nom", "localisation", "latitude", "longitude",
                         "date_installation", "type", "statut", "id_bureau", "bureau_localisation"});
}

QJsonObject OracleReadRepository::readBureaux(const QString &search) const
{
    QSqlQuery q;
    prepareSearch(q, QStringLiteral(
        "SELECT * FROM (SELECT ID_BUREAU, LOCALISATION_BUREAU, DATE_OUVERTURE, "
        "STATUT_BUREAU, UTILISATEUR_BUREAU FROM BUREAUX "
        "WHERE /*SEARCH*/ ORDER BY ID_BUREAU) WHERE ROWNUM <= 51"), search,
        {"UPPER(LOCALISATION_BUREAU)", "UPPER(STATUT_BUREAU)", "UPPER(UTILISATEUR_BUREAU)",
         "TO_CHAR(DATE_OUVERTURE, 'DD/MM/YYYY')", "TO_CHAR(ID_BUREAU)"});
    return queryRows(q, {"id_bureau", "localisation", "date_ouverture", "statut", "utilisateur"});
}

QJsonObject OracleReadRepository::readTechnicians(const QString &search) const
{
    QSqlQuery q;
    prepareSearch(q, QStringLiteral(
        "SELECT * FROM (SELECT ID_TECHNICIEN, NOM_TECHNICIEN, PRENOM_TECHNICIEN, "
        "TEL_TECHNICIEN, EMAIL_TECHNICIEN, FORMATION, EXPERIENCE, SPECIALITE, "
        "COMPETENCES, STATUT_TECHNICIEN, DATE_INTEGRATION FROM TECHNICIENS "
        "WHERE /*SEARCH*/ ORDER BY ID_TECHNICIEN) WHERE ROWNUM <= 51"), search,
        {"UPPER(NOM_TECHNICIEN)", "UPPER(PRENOM_TECHNICIEN)", "UPPER(SPECIALITE)",
         "UPPER(COMPETENCES)", "UPPER(FORMATION)", "UPPER(EMAIL_TECHNICIEN)",
         "UPPER(STATUT_TECHNICIEN)", "TO_CHAR(DATE_INTEGRATION, 'DD/MM/YYYY')", "TO_CHAR(ID_TECHNICIEN)"});
    return queryRows(q, {"id_technicien", "nom", "prenom", "telephone", "email", "formation",
                         "experience", "specialite", "competences", "statut", "date_integration"});
}

QJsonObject OracleReadRepository::readEquipments(const QString &search) const
{
    QSqlQuery q;
    prepareSearch(q, QStringLiteral(
        "SELECT * FROM (SELECT e.ID_EQUIPEMENT, e.NOM_EQUIPEMENT, e.LOCALISATION_EQUIPEMENT, "
        "e.STATUT_EQUIPEMENT, e.DATE_INSTALLATION_EQUIPEMENT, e.TYPE_EQUIPEMENT, "
        "e.ID_STATION, s.NOM_STATION, s.ID_BUREAU, b.LOCALISATION_BUREAU "
        "FROM EQUIPEMENTS e "
        "LEFT JOIN STATIONS s ON s.ID_STATION = e.ID_STATION "
        "LEFT JOIN BUREAUX b ON b.ID_BUREAU = s.ID_BUREAU "
        "WHERE /*SEARCH*/ ORDER BY e.ID_EQUIPEMENT) WHERE ROWNUM <= 51"), search,
        {"UPPER(e.NOM_EQUIPEMENT)", "UPPER(e.LOCALISATION_EQUIPEMENT)", "UPPER(e.STATUT_EQUIPEMENT)",
         "UPPER(e.TYPE_EQUIPEMENT)", "UPPER(s.NOM_STATION)", "UPPER(b.LOCALISATION_BUREAU)",
         "TO_CHAR(e.DATE_INSTALLATION_EQUIPEMENT, 'DD/MM/YYYY')", "TO_CHAR(e.ID_EQUIPEMENT)"});
    return queryRows(q, {"id_equipement", "nom", "localisation", "statut", "date_installation",
                         "type", "id_station", "station_nom", "id_bureau", "bureau_localisation"});
}

QJsonObject OracleReadRepository::readTechnicianEquipment(const QString &search) const
{
    // The repository verifies both relation columns in Oracle metadata before
    // using this fixed, read-only join. It never assumes the link table schema.
    QSqlQuery metadata;
    metadata.prepare(QStringLiteral(
        "SELECT fkcol.COLUMN_NAME, pk.TABLE_NAME, pkcol.COLUMN_NAME "
        "FROM USER_CONSTRAINTS fk "
        "JOIN USER_CONS_COLUMNS fkcol ON fkcol.CONSTRAINT_NAME = fk.CONSTRAINT_NAME "
        "JOIN USER_CONSTRAINTS pk ON pk.CONSTRAINT_NAME = fk.R_CONSTRAINT_NAME "
        "JOIN USER_CONS_COLUMNS pkcol ON pkcol.CONSTRAINT_NAME = pk.CONSTRAINT_NAME "
        "AND pkcol.POSITION = fkcol.POSITION "
        "WHERE fk.TABLE_NAME = 'MAINTENIR' AND fk.CONSTRAINT_TYPE = 'R' "
        "AND pk.TABLE_NAME IN ('TECHNICIENS', 'EQUIPEMENTS')"));
    if (!metadata.exec()) {
        qWarning() << "Unable to inspect MAINTENIR metadata:" << metadata.lastError().text();
        return unavailable(QStringLiteral("Le schéma de la relation technicien-équipement est indisponible."));
    }
    bool technicianForeignKey = false;
    bool equipmentForeignKey = false;
    while (metadata.next()) {
        const QString relationColumn = metadata.value(0).toString().toUpper();
        const QString parentTable = metadata.value(1).toString().toUpper();
        const QString parentColumn = metadata.value(2).toString().toUpper();
        technicianForeignKey |= relationColumn == QStringLiteral("ID_TECHNICIEN")
                                && parentTable == QStringLiteral("TECHNICIENS")
                                && parentColumn == QStringLiteral("ID_TECHNICIEN");
        equipmentForeignKey |= relationColumn == QStringLiteral("ID_EQUIPEMENT")
                               && parentTable == QStringLiteral("EQUIPEMENTS")
                               && parentColumn == QStringLiteral("ID_EQUIPEMENT");
    }
    if (!technicianForeignKey || !equipmentForeignKey)
        return unavailable(QStringLiteral("Oracle ne confirme pas les deux clés étrangères de la relation MAINTENIR."));

    QSqlQuery q;
    prepareSearch(q, QStringLiteral(
        "SELECT * FROM (SELECT t.ID_TECHNICIEN, t.NOM_TECHNICIEN, t.PRENOM_TECHNICIEN, "
        "e.ID_EQUIPEMENT, e.NOM_EQUIPEMENT, e.STATUT_EQUIPEMENT, "
        "s.ID_STATION, s.NOM_STATION, b.ID_BUREAU, b.LOCALISATION_BUREAU "
        "FROM MAINTENIR m JOIN TECHNICIENS t ON t.ID_TECHNICIEN = m.ID_TECHNICIEN "
        "JOIN EQUIPEMENTS e ON e.ID_EQUIPEMENT = m.ID_EQUIPEMENT "
        "LEFT JOIN STATIONS s ON s.ID_STATION = e.ID_STATION "
        "LEFT JOIN BUREAUX b ON b.ID_BUREAU = s.ID_BUREAU "
        "WHERE /*SEARCH*/ ORDER BY t.ID_TECHNICIEN, e.ID_EQUIPEMENT) WHERE ROWNUM <= 51"), search,
        {"UPPER(t.NOM_TECHNICIEN)", "UPPER(t.PRENOM_TECHNICIEN)", "UPPER(e.NOM_EQUIPEMENT)",
         "UPPER(s.NOM_STATION)", "UPPER(b.LOCALISATION_BUREAU)", "TO_CHAR(t.ID_TECHNICIEN)",
         "TO_CHAR(e.ID_EQUIPEMENT)"});
    return queryRows(q, {"id_technicien", "technicien_nom", "technicien_prenom",
                         "id_equipement", "equipement_nom", "equipement_statut", "id_station",
                         "station_nom", "id_bureau", "bureau_localisation"});
}

QJsonObject OracleReadRepository::summarizeRecords(const QString &module) const
{
    QString table;
    QString statusColumn;
    if (module == QStringLiteral("stations")) { table = "STATIONS"; statusColumn = "STATUT_STATION"; }
    else if (module == QStringLiteral("bureaux")) { table = "BUREAUX"; statusColumn = "STATUT_BUREAU"; }
    else if (module == QStringLiteral("techniciens")) { table = "TECHNICIENS"; statusColumn = "STATUT_TECHNICIEN"; }
    else if (module == QStringLiteral("equipements")) { table = "EQUIPEMENTS"; statusColumn = "STATUT_EQUIPEMENT"; }
    else return unavailable(QStringLiteral("Module de synthèse non autorisé."));

    // Identifiers come exclusively from the fixed allowlist above.
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT %1, COUNT(*) FROM %2 GROUP BY %1 ORDER BY %1")
                  .arg(statusColumn, table));
    if (!QSqlDatabase::database().isOpen())
        return unavailable(QStringLiteral("La connexion Oracle existante n'est pas ouverte."));
    if (!q.exec()) {
        qWarning() << "OracleReadRepository summary failed:" << q.lastError().text();
        return unavailable(QStringLiteral("La synthèse Oracle a échoué."));
    }
    QJsonArray counts;
    qint64 total = 0;
    while (q.next()) {
        const qint64 count = q.value(1).toLongLong();
        total += count;
        counts.append(QJsonObject{{QStringLiteral("status"), q.value(0).toString()},
                                  {QStringLiteral("count"), static_cast<double>(count)}});
    }
    return {{QStringLiteral("available"), true},
            {QStringLiteral("module"), module},
            {QStringLiteral("total"), static_cast<double>(total)},
            {QStringLiteral("by_status"), counts}};
}
