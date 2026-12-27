#ifndef ARDUINO_H
#define ARDUINO_H

#include <QObject>
#include <QString>

class QSerialPort;
class QTimer;

class Arduino : public QObject
{
    Q_OBJECT

public:
    explicit Arduino(QObject *parent = nullptr);
    void requestTemperature();

signals:
    void temperatureReceived(double temperatureC);
    void readFailed(const QString &message);

private:
    void handleReadyRead();
    void finishWithError(const QString &message);
    void closePort();

    QSerialPort *m_serialPort;
    QTimer *m_timeoutTimer;
    QString m_buffer;
    bool m_readPending;
};

#endif // ARDUINO_H
