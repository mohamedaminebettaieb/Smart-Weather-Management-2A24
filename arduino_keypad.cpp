#include "arduino_keypad.h"

ArduinoKeypad::ArduinoKeypad()
    : serial(new QSerialPort),
    arduino_port_name("COM4"),
    arduino_is_available(true)
{
}

ArduinoKeypad::~ArduinoKeypad()
{
    close_arduino();
    delete serial;
}

int ArduinoKeypad::connect_arduino()
{
    arduino_port_name = "COM4";
    arduino_is_available = true;

    if (serial->isOpen())
        serial->close();

    serial->setPortName(arduino_port_name);

    if (!serial->open(QSerialPort::ReadWrite))
        return 1;

    serial->setBaudRate(QSerialPort::Baud9600);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::OneStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);

    return 0;
}

int ArduinoKeypad::close_arduino()
{
    if (serial->isOpen())
    {
        serial->close();
        return 0;
    }

    return 1;
}

int ArduinoKeypad::write_to_arduino(const QByteArray &d)
{
    if (serial->isWritable())
        return static_cast<int>(serial->write(d));

    return -1;
}

QByteArray ArduinoKeypad::read_from_arduino()
{
    if (serial->isReadable())
        return serial->readAll();

    return QByteArray();
}

QSerialPort *ArduinoKeypad::getserial()
{
    return serial;
}

QString ArduinoKeypad::getarduino_port_name() const
{
    return arduino_port_name;
}
