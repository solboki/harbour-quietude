import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    // Name of the current listening mode, empty when it is not in the list.
    function modeName() {
        for (var i = 0; i < earbuds.modes.length; i++) {
            if (earbuds.modes[i].index === earbuds.mode)
                return earbuds.modes[i].name
        }
        return ""
    }

    function percent(level) {
        return level < 0 ? "–" : qsTr("%1 %").arg(level)
    }

    CoverPlaceholder {
        visible: !earbuds.connected
        text: qsTr("No earbuds connected")
        icon.source: "image://theme/icon-m-headphone"
    }

    Column {
        visible: earbuds.connected
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.paddingLarge
        spacing: Theme.paddingMedium

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: modeName()
            color: Theme.highlightColor
            font.pixelSize: Theme.fontSizeLarge
            truncationMode: TruncationMode.Fade
        }

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: percent(earbuds.batteryLeft) + "  ·  " + percent(earbuds.batteryRight)
            font.pixelSize: Theme.fontSizeMedium
        }

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Case %1").arg(percent(earbuds.batteryCase))
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
    }
}
