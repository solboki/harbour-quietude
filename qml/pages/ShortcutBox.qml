import QtQuick 2.6
import Sailfish.Silica 1.0

// Chooses the action of one touch surface among those the earbuds accept.
ComboBox {
    id: box

    // Identifier of the touch surface: 4 is the left earbud, 3 the right one.
    property int button
    property int shown: earbuds.shortcutAction(button)
    property var actions: usable(earbuds.shortcutActions(button))

    // The voice assistant (1) and Spotify (16) actions only ask the Bose
    // application to act; nothing reaches a phone without it, so they are
    // not offered.
    function usable(all) {
        var kept = []
        for (var i = 0; i < all.length; i++) {
            if (all[i] !== 1 && all[i] !== 16)
                kept.push(all[i])
        }
        return kept
    }

    function actionName(action) {
        switch (action) {
        case 1: return qsTr("Voice assistant")
        case 3: return qsTr("Battery level")
        case 8: return qsTr("Switch device")
        case 14: return qsTr("Disabled")
        case 16: return qsTr("Spotify")
        case 17: return qsTr("Cycle listening modes")
        case 19: return qsTr("Immersive audio")
        }
        return qsTr("Action %1").arg(action)
    }

    function sync() {
        var current = earbuds.shortcutAction(button)
        var row = -1
        for (var i = 0; i < actions.length; i++) {
            if (actions[i] === current) {
                row = i
                break
            }
        }
        currentIndex = row
    }

    label: button === 4 ? qsTr("Left earbud")
         : button === 3 ? qsTr("Right earbud")
         : qsTr("Button %1").arg(button)
    currentIndex: -1
    // An action set elsewhere and not offered here is still named.
    value: currentItem ? currentItem.text : actionName(shown)
    menu: ContextMenu {
        Repeater {
            model: box.actions
            MenuItem { text: box.actionName(modelData) }
        }
        // Only a choice made by hand is sent to the earbuds.
        onActivated: {
            var chosen = box.actions[index]
            if (chosen !== undefined && chosen !== earbuds.shortcutAction(box.button))
                earbuds.setShortcut(box.button, chosen)
        }
    }

    Connections {
        target: earbuds
        onShortcutsChanged: {
            box.actions = box.usable(earbuds.shortcutActions(box.button))
            box.shown = earbuds.shortcutAction(box.button)
            box.sync()
        }
    }

    Component.onCompleted: sync()
}
