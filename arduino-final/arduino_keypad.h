#ifndef ARDUINO_KEYPAD_H
#define ARDUINO_KEYPAD_H

#include <QByteArray>
#include <QSerialPort>
#include <QString>

// Carte Arduino du keypad 4x4 + LCD 16x2.
// Le port COM est fourni par PortsArduino::detecter() (plus de COM4 en dur).
class ArduinoKeypad
{
public:
    ArduinoKeypad();
    ~ArduinoKeypad();

    // 0 = connecte, 1 = port occupe / ouverture impossible, 2 = port inconnu (carte non detectee)
    int connect_arduino(const QString &portName);
    int close_arduino();
    int write_to_arduino(const QByteArray &d);
    QByteArray read_from_arduino();
    QSerialPort *getserial();
    QString getarduino_port_name() const;

private:
    ArduinoKeypad(const ArduinoKeypad &) = delete;
    ArduinoKeypad &operator=(const ArduinoKeypad &) = delete;

    QSerialPort *serial;
    QString arduino_port_name;
};

#endif // ARDUINO_KEYPAD_H
