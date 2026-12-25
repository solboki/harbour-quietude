import QtQuick 2.6
import Sailfish.Silica 1.0
import "pages"

ApplicationWindow {
    initialPage: Component { MainPage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    // Looking for the earbuds and reading the battery only happen while the
    // application is on screen, so nothing wakes the phone in the background.
    // Out of sight, the application lets go of the control channel, unless
    // it has an equaliser to apply at each mode change.
    Connections {
        target: Qt.application
        onActiveChanged: {
            if (Qt.application.active)
                earbuds.connectToDevice()
            else
                earbuds.release()
        }
    }

    Timer {
        interval: 5000
        repeat: true
        triggeredOnStart: true
        running: Qt.application.active && !earbuds.connected
        onTriggered: earbuds.connectToDevice()
    }

    Timer {
        interval: 60000
        repeat: true
        triggeredOnStart: true
        running: Qt.application.active && earbuds.connected
        onTriggered: earbuds.refreshBattery()
    }
}
