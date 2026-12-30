#include "portsarduino.h"

#include <QByteArray>
#include <QDebug>
#include <QEventLoop>
#include <QList>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QThread>
#include <QStringList>
#include <QTimer>

namespace {

PortsArduino::Ports s_ports;
bool s_detecte = false;

bool ressembleAUnArduino(const QSerialPortInfo &info)
{
    const QString identite = (info.portName() + QLatin1Char(' ')
                              + info.description() + QLatin1Char(' ')
                              + info.manufacturer()).toLower();
    const quint16 vendeur = info.hasVendorIdentifier() ? info.vendorIdentifier() : 0;

    // Windows en francais : "Peripherique serie USB" -> on accepte tout port serie
    // sauf le Bluetooth (les cartes non reconnues etaient ignorees avant)
    if (identite.contains(QStringLiteral("bluetooth")))
        return false;
    return true;

    return identite.contains(QStringLiteral("arduino"))
           || identite.contains(QStringLiteral("ch340"))
           || identite.contains(QStringLiteral("usb serial"))
           || identite.contains(QStringLiteral("ftdi"))
           || vendeur == 0x2341 || vendeur == 0x2A03
           || vendeur == 0x1A86 || vendeur == 0x0403;
}

struct Sonde
{
    QString nom;
    QSerialPort *port;
    QByteArray recu;
};

} // namespace

PortsArduino::Ports PortsArduino::detecter()
{
    QList<Sonde> sondes;

    // Trace : tous les ports serie vus par Windows
    const QList<QSerialPortInfo> tous = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : tous)
        qDebug() << "[PortsArduino] port vu :" << info.portName() << "|" << info.description()
                 << "| vendeur" << QString::number(info.vendorIdentifier(), 16)
                 << "| produit" << QString::number(info.productIdentifier(), 16);

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        if (!ressembleAUnArduino(info))
            continue;

        QSerialPort *port = new QSerialPort(info);
        port->setBaudRate(QSerialPort::Baud9600);
        port->setDataBits(QSerialPort::Data8);
        port->setParity(QSerialPort::NoParity);
        port->setStopBits(QSerialPort::OneStop);
        port->setFlowControl(QSerialPort::NoFlowControl);

        // Port deja utilise (par l'application ou un autre programme) : on l'ignore
        if (!port->open(QIODevice::ReadOnly)) {
            delete port;
            continue;
        }
        // Ligne DTR basse : prepare un redemarrage force de la carte
        port->setDataTerminalReady(false);
        port->setRequestToSend(false);
        sondes.append(Sonde{info.portName(), port, QByteArray()});
    }

    // Toutes les cartes redemarrent en meme temps : on ecoute 4 s en parallele
    // Front montant sur DTR : toutes les cartes redemarrent (et renvoient READY / TEMP:)
    QThread::msleep(200);
    for (Sonde &s : sondes) {
        s.port->setDataTerminalReady(true);
        s.port->setRequestToSend(true);
    }

    QEventLoop boucle;
    for (int i = 0; i < sondes.size(); ++i) {
        QObject::connect(sondes[i].port, &QSerialPort::readyRead, &boucle,
                         [&sondes, i]() { sondes[i].recu.append(sondes[i].port->readAll()); });
    }
    QTimer::singleShot(4000, &boucle, &QEventLoop::quit);
    boucle.exec();

    Ports trouves;
    QStringList silencieux;

    for (Sonde &s : sondes) {
        qDebug() << "[PortsArduino]" << s.nom << "a envoye :" << s.recu.left(120);
        s.port->close();

        if (s.recu.contains("COMBO:RFID_TEMP")) {
            // Plan B : RFID + capteur de temperature sur la meme carte
            trouves.rfid = s.nom;
            trouves.temperature = s.nom;
        } else if (s.recu.contains("TEMP:") || s.recu.contains("ERR:SENSOR")) {
            if (trouves.temperature.isEmpty())
                trouves.temperature = s.nom;
        } else if (s.recu.contains("READY") || s.recu.contains("KEY:")
                   || s.recu.contains("ID:") || s.recu.contains("CLR")) {
            if (trouves.keypad.isEmpty())
                trouves.keypad = s.nom;
        } else {
            silencieux << s.nom;
        }
        delete s.port;
    }

    // Une seule carte silencieuse : c'est le lecteur RFID
    if (trouves.rfid.isEmpty() && silencieux.size() == 1)
        trouves.rfid = silencieux.first();

    if (!trouves.rfid.isEmpty())
        s_ports.rfid = trouves.rfid;
    if (!trouves.temperature.isEmpty())
        s_ports.temperature = trouves.temperature;
    if (!trouves.keypad.isEmpty())
        s_ports.keypad = trouves.keypad;
    s_detecte = true;

    return trouves;
}

PortsArduino::Ports PortsArduino::derniers()
{
    return s_ports;
}

bool PortsArduino::dejaDetecte()
{
    return s_detecte;
}

bool PortsArduino::temperatureSurPortRfid()
{
    return !s_ports.rfid.isEmpty() && s_ports.rfid == s_ports.temperature;
}

QString PortsArduino::portTemperature()
{
    return s_ports.temperature;
}
