
QT += widgets printsupport sql network serialport

CONFIG += c++17
TEMPLATE = app
TARGET = SmartWeather

SOURCES += \
    gbureaux.cpp \
    gutilisateur.cpp \
    main.cpp \
    smartweatherwindow.cpp \
    stationwindow.cpp \
    arduino.cpp \
    arduino_keypad.cpp \
    portsarduino.cpp \
    rfidarduino.cpp \
    dashboardpage.cpp \
    weatherwidgets.cpp \
    habillage.cpp \
    identite.cpp \
    technicienne.cpp \
    weatherwisetest.cpp \
    connection.cpp \
    bureau.cpp \
    equipement.cpp \
    technicien.cpp \
    utilisateur.cpp \
    ollamaclient.cpp \
    oraclereadrepository.cpp \
    assistantwindow.cpp \
    qrcodegen.cpp \
    maintenance.cpp \
    maintenancedialog.cpp \
    recrutementcv.cpp \
    cvcore.cpp \
    cvanalyzer.cpp

HEADERS += \
    gbureaux.h \
    gutilisateur.h \
    smartweatherwindow.h \
    stationwindow.h \
    arduino.h \
    arduino_keypad.h \
    portsarduino.h \
    rfidarduino.h \
    dashboardpage.h \
    weatherwidgets.h \
    habillage.h \
    identite.h \
    technicienne.h \
    weatherwisetest.h \
    connection.h \
    bureau.h \
    equipement.h \
    technicien.h \
    utilisateur.h \
    ollamaclient.h \
    oraclereadrepository.h \
    assistantwindow.h \
    qrcodegen.hpp \
    maintenance.h \
    maintenancedialog.h \
    recrutementcv.h \
    cvcore.h \
    cvanalyzer.h

# Photo de fond de la connexion (degrade de secours si elle manque)
exists($$PWD/../graphique/ciel.jpg): RESOURCES += login.qrc
