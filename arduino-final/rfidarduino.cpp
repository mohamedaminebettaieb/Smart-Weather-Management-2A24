#include "rfidarduino.h"

#include <QSerialPortInfo>
#include <QSqlQuery>
#include <QSqlError>
#include <QRegularExpression>
#include <QDebug>
#include <QElapsedTimer>

namespace {
double s_derniereTemp = 0.0;
bool s_tempValide = false;
QElapsedTimer s_tempHeure;
}

bool RfidArduino::derniereTemperature(double &temperatureC)
{
    if (!s_tempValide || s_tempHeure.elapsed() > 8000)
        return false;
    temperatureC = s_derniereTemp;
    return true;
}

RfidArduino::RfidArduino(QObject *parent)
    : QObject(parent)
{
    connect(&m_port, &QSerialPort::readyRead, this, &RfidArduino::onReadyRead);
    connect(&m_port, &QSerialPort::errorOccurred, this, &RfidArduino::onErreurPort);
}

RfidArduino::~RfidArduino()
{
    fermer();
}

QString RfidArduino::detecterPortArduino()
{
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        // 0x2341 = Arduino officiel, 0x1A86 = CH340 (clones), 0x0403 = FTDI
        if (info.vendorIdentifier() == 0x2341
            || info.vendorIdentifier() == 0x1A86
            || info.vendorIdentifier() == 0x0403
            || info.description().contains("Arduino", Qt::CaseInsensitive)
            || info.description().contains("CH340", Qt::CaseInsensitive)) {
            return info.portName();
        }
    }
    return QString();
}

bool RfidArduino::ouvrir(const QString &nomPort, qint32 baudRate)
{
    fermer();

    QString nom = nomPort.isEmpty() ? detecterPortArduino() : nomPort;
    if (nom.isEmpty()) {
        emit erreur("Aucun Arduino detecte. Verifiez le cable USB.");
        return false;
    }

    m_port.setPortName(nom);
    m_port.setBaudRate(baudRate);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_port.open(QIODevice::ReadWrite)) {
        emit erreur("Impossible d'ouvrir " + nom + " : " + m_port.errorString()
                    + " (le moniteur serie d'Arduino IDE est-il ferme ?)");
        return false;
    }

    m_buffer.clear();
    return true;
}

void RfidArduino::fermer()
{
    if (m_port.isOpen())
        m_port.close();
    m_buffer.clear();
}

bool RfidArduino::estOuvert() const
{
    return m_port.isOpen();
}

void RfidArduino::onReadyRead()
{
    m_buffer.append(m_port.readAll());

    int pos;
    while ((pos = m_buffer.indexOf('\n')) != -1) {
        QString uid = QString::fromUtf8(m_buffer.left(pos)).trimmed().toUpper();
        m_buffer.remove(0, pos + 1);

        // Plan B : la carte envoie aussi "TEMP:23.5" toutes les 2 s
        if (uid.startsWith("TEMP:")) {
            bool ok = false;
            const double t = uid.mid(5).toDouble(&ok);
            if (ok) {
                s_derniereTemp = t;
                s_tempHeure.start();
                s_tempValide = true;
            }
            continue;
        }

        // On ne garde que des UID valides (hexadecimal, 8 a 20 caracteres)
        static const QRegularExpression regexUid("^[0-9A-F]{8,20}$");
        if (!regexUid.match(uid).hasMatch())
            continue;

        emit uidRecu(uid);

        if (uidExisteEnBase(uid)) {
            repondre(true);
            emit accesAccorde(uid);
        } else {
            repondre(false);
            emit accesRefuse(uid);
        }
    }
}

bool RfidArduino::uidExisteEnBase(const QString &uid) const
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM UTILISATEURS WHERE UPPER(UID_BADGE) = :uid");
    query.bindValue(":uid", uid);

    if (!query.exec()) {
        qDebug() << "Erreur SQL (verification badge) :" << query.lastError().text();
        return false;
    }
    return query.next() && query.value(0).toInt() > 0;
}

void RfidArduino::repondre(bool ok)
{
    if (!m_port.isOpen())
        return;
    m_port.write(ok ? "OK\n" : "NO\n");
    m_port.flush();
}

void RfidArduino::onErreurPort(QSerialPort::SerialPortError e)
{
    if (e == QSerialPort::NoError)
        return;
    if (e == QSerialPort::ResourceError)
        emit erreur("Arduino deconnecte (cable USB debranche ?)");
    else
        emit erreur("Erreur port serie : " + m_port.errorString());
}
