#ifndef ORACLEREADREPOSITORY_H
#define ORACLEREADREPOSITORY_H

#include <QJsonObject>
#include <QString>

// Fixed, read-only Oracle operations exposed to the local assistant.
class OracleReadRepository
{
public:
    QJsonObject execute(const QString &operation, const QJsonObject &arguments) const;

private:
    QJsonObject readStations(const QString &search) const;
    QJsonObject readBureaux(const QString &search) const;
    QJsonObject readTechnicians(const QString &search) const;
    QJsonObject readEquipments(const QString &search) const;
    QJsonObject readTechnicianEquipment(const QString &search) const;
    QJsonObject summarizeRecords(const QString &module) const;
};

#endif // ORACLEREADREPOSITORY_H
