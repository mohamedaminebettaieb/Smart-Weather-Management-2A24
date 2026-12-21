
#ifndef ARDUINO_KEYPAD_H
#define ARDUINO_KEYPAD_H

#include <QByteArray>
#include <QSerialPort>
#include <QString>

class ArduinoKeypad
{
public:
    ArduinoKeypad();
    ~ArduinoKeypad();

    int connect_arduino();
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
    bool arduino_is_available;
};

#endif // ARDUINO_KEYPAD_H
