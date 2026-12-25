TARGET = harbour-quietude

CONFIG += sailfishapp sailfishapp_i18n c++11
QT += dbus

SOURCES += src/main.cpp src/earbuds.cpp
HEADERS += src/earbuds.h

DISTFILES += \
    qml/harbour-quietude.qml \
    qml/pages/MainPage.qml \
    qml/pages/BatteryItem.qml \
    qml/pages/EqSlider.qml \
    qml/pages/ShortcutBox.qml \
    qml/pages/ModeDialog.qml \
    qml/cover/CoverPage.qml \
    harbour-quietude.desktop \
    rpm/harbour-quietude.spec

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

TRANSLATIONS += translations/harbour-quietude-fr.ts
