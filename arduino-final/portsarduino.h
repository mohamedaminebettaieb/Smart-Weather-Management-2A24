#ifndef PORTSARDUINO_H
#define PORTSARDUINO_H

#include <QString>

// Identifie quelle carte Arduino est sur quel port COM, sans numero de port en dur.
// Chaque port serie est ecoute ~4 secondes (l'ouverture redemarre la carte) :
//   - "TEMP:..." ou "ERR:SENSOR"  -> carte temperature (DHT11)
//   - "READY"                     -> carte keypad + LCD
//   - port silencieux             -> carte RFID (elle n'envoie un UID que quand on passe un badge)
class PortsArduino
{
public:
    struct Ports
    {
        QString rfid;
        QString temperature;
        QString keypad;
    };

    // Sonde les ports libres, memorise ce qui est trouve et le renvoie.
    // Un port deja ouvert par l'application est ignore : l'ancienne valeur est conservee.
    static Ports detecter();

    static Ports derniers();
    static bool dejaDetecte();
    static QString portTemperature();

    // Plan B : le RFID et le capteur de temperature sont sur la meme carte
    static bool temperatureSurPortRfid();
};

#endif // PORTSARDUINO_H
