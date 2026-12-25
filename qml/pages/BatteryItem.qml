import QtQuick 2.6
import Sailfish.Silica 1.0

// One battery reading: the level in large type above its caption.
Column {
    property string label
    // Percentage, or -1 when the earbuds do not report this part.
    property int level: -1

    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        text: level < 0 ? "–" : qsTr("%1 %").arg(level)
        font.pixelSize: Theme.fontSizeExtraLarge
        color: Theme.highlightColor
    }

    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        text: label
        font.pixelSize: Theme.fontSizeSmall
        color: Theme.secondaryHighlightColor
    }
}
