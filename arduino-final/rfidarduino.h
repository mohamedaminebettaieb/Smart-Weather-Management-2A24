#ifndef RFIDARDUINO_H
#define RFIDARDUINO_H

#include <QObject>
#include <QSerialPort>
#include <QByteArray>
#include <QString>

// Communication Qt <-> Arduino (lecteur RFID) par le port serie.
// Arduino envoie "UID\n"  ->  Qt cherche l'UID dans la base  ->  Qt repond "OK\n" ou "NO\n"
class RfidArduino : public QObject
{
    Q_OBJECT

public:
    explicit RfidArduino(QObject *parent = nullptr);
    ~RfidArduino();

    // nomPort vide = detection automatique de l'Arduino (ex: "COM3")
    bool ouvrir(const QString &nomPort = QString(), qint32 baudRate = 9600);
    void fermer();
    bool estOuvert() const;

    static QString detecterPortArduino();

    // Plan B (RFID + DHT11 sur la meme carte) : derniere temperature recue, si elle a moins de 8 s
    static bool derniereTemperature(double &temperatureC);

signals:
    void uidRecu(const QString &uid);
    void accesAccorde(const QString &uid);   // UID trouve dans la base
    void accesRefuse(const QString &uid);    // UID inconnu
    void erreur(const QString &message);

private slots:
    void onReadyRead();
    void onErreurPort(QSerialPort::SerialPortError e);

private:
    bool uidExisteEnBase(const QString &uid) const;
    void repondre(bool ok);

    QSerialPort m_port;
    QByteArray m_buffer;
};

#endif // RFIDARDUINO_H
