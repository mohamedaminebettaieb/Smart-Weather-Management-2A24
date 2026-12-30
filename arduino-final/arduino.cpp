#include "arduino.h"
#include "portsarduino.h"
#include "rfidarduino.h"

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <cmath>

Arduino::Arduino(QObject *parent)
    : QObject(parent),
      m_serialPort(new QSerialPort(this)),
      m_timeoutTimer(new QTimer(this)),
      m_readPending(false)
{
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, [this]() {
        finishWithError(QStringLiteral("Lecture impossible : aucune température valide reçue."));
    });
    connect(m_serialPort, &QSerialPort::readyRead,
            this, &Arduino::handleReadyRead);
    connect(m_serialPort, &QSerialPort::errorOccurred, this,
            [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError && m_readPending)
            finishWithError(QStringLiteral("Erreur de communication série : ")
                            + m_serialPort->errorString());
    });
}

void Arduino::requestTemperature()
{
    if (m_readPending) {
        emit readFailed(QStringLiteral("Lecture du capteur déjà en cours."));
        return;
    }

    // Plan B : RFID + capteur sur la meme carte. Le port est deja ouvert par RfidArduino,
    // on reprend donc la derniere temperature qu'il a recue.
    if (PortsArduino::temperatureSurPortRfid()) {
        double t = 0.0;
        if (RfidArduino::derniereTemperature(t) && t >= 0.0 && t <= 50.0) {
            QTimer::singleShot(0, this, [this, t]() { emit temperatureReceived(t); });
        } else {
            emit readFailed(QStringLiteral("Aucune température récente reçue : vérifiez le capteur DHT11."));
        }
        return;
    }

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    if (ports.isEmpty()) {
        emit readFailed(QStringLiteral("Arduino non connecté : aucun port série détecté."));
        return;
    }

    // Port de la carte temperature identifie au demarrage (PortsArduino)
    QString arduinoPort = PortsArduino::portTemperature();
    if (arduinoPort.isEmpty() && PortsArduino::dejaDetecte()) {
        emit readFailed(QStringLiteral("Carte température non détectée : vérifiez le câble USB du capteur DHT11."));
        return;
    }
    for (const QSerialPortInfo &info : ports) {
        if (!arduinoPort.isEmpty())
            break;
        const QString identity = (info.portName() + QLatin1Char(' ')
                                  + info.description() + QLatin1Char(' ')
                                  + info.manufacturer()).toLower();
        const quint16 vendorId = info.hasVendorIdentifier() ? info.vendorIdentifier() : 0;
        if (identity.contains(QStringLiteral("arduino"))
            || identity.contains(QStringLiteral("ch340"))
            || identity.contains(QStringLiteral("usb serial"))
            || identity.contains(QStringLiteral("ftdi"))
            || vendorId == 0x2341 || vendorId == 0x2A03
            || vendorId == 0x1A86 || vendorId == 0x0403) {
            arduinoPort = info.portName();
            break;
        }
    }

    if (arduinoPort.isEmpty() && ports.size() == 1)
        arduinoPort = ports.first().portName();
    if (arduinoPort.isEmpty()) {
        emit readFailed(QStringLiteral("Arduino introuvable parmi les ports série."));
        return;
    }

    m_serialPort->setPortName(arduinoPort);
    m_serialPort->setBaudRate(QSerialPort::Baud9600);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);
    m_buffer.clear();

    if (!m_serialPort->open(QIODevice::ReadOnly)) {
        emit readFailed(QStringLiteral("Port série indisponible : ")
                        + m_serialPort->errorString());
        return;
    }

    m_readPending = true;
    m_timeoutTimer->start(7000);
}

void Arduino::handleReadyRead()
{
    if (!m_readPending)
        return;

    m_buffer.append(QString::fromLatin1(m_serialPort->readAll()));
    if (m_buffer.size() > 4096)
        m_buffer = m_buffer.right(1024);

    int newline = -1;
    while ((newline = m_buffer.indexOf(QLatin1Char('\n'))) >= 0) {
        const QString line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);

        if (line == QStringLiteral("ERR:SENSOR")) {
            finishWithError(QStringLiteral("Lecture invalide : vérifiez le capteur DHT11."));
            return;
        }
        if (!line.startsWith(QStringLiteral("TEMP:")))
            continue;

        bool ok = false;
        const double temperatureC = line.mid(5).trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(temperatureC)
            || temperatureC < 0.0 || temperatureC > 50.0) {
            finishWithError(QStringLiteral("Valeur invalide reçue du capteur DHT11."));
            return;
        }

        m_timeoutTimer->stop();
        closePort();
        emit temperatureReceived(temperatureC);
        return;
    }
}

void Arduino::finishWithError(const QString &message)
{
    if (!m_readPending)
        return;
    m_timeoutTimer->stop();
    closePort();
    emit readFailed(message);
}

void Arduino::closePort()
{
    m_readPending = false;
    m_buffer.clear();
    if (m_serialPort->isOpen())
        m_serialPort->close();
}
