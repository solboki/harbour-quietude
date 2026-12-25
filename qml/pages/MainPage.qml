import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    allowedOrientations: Orientation.All

    // The entry of the current mode in the list, or null outside any mode.
    function currentMode() {
        for (var i = 0; i < earbuds.modes.length; i++) {
            if (earbuds.modes[i].index === earbuds.mode)
                return earbuds.modes[i]
        }
        return null
    }

    property var shownMode: currentMode()

    // Selects the row of the combo box that matches the mode of the earbuds.
    function syncMode() {
        var row = -1
        for (var i = 0; i < earbuds.modes.length; i++) {
            if (earbuds.modes[i].index === earbuds.mode) {
                row = i
                break
            }
        }
        modeBox.currentIndex = row
    }

    Connections {
        target: earbuds
        onModeChanged: { page.syncMode(); page.shownMode = page.currentMode() }
        onModesChanged: { page.syncMode(); page.shownMode = page.currentMode() }
    }

    Component.onCompleted: syncMode()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh")
                onClicked: earbuds.refresh()
            }
            MenuItem {
                visible: earbuds.connected && !!page.shownMode && page.shownMode.editable
                text: qsTr("Delete current mode")
                onClicked: {
                    var index = page.shownMode.index
                    remorse.execute(qsTr("Deleting %1").arg(page.shownMode.name),
                                    function() { earbuds.deleteMode(index) })
                }
            }
            MenuItem {
                visible: earbuds.connected && !!page.shownMode && page.shownMode.editable
                text: qsTr("Edit current mode")
                onClicked: pageStack.push(Qt.resolvedUrl("ModeDialog.qml"), {
                    modeIndex: page.shownMode.index,
                    initialName: page.shownMode.name,
                    initialNoise: page.shownMode.noise,
                    initialSpatial: page.shownMode.spatial,
                    initialPrompt: page.shownMode.prompt
                })
            }
            MenuItem {
                visible: earbuds.connected && earbuds.canAddMode
                text: qsTr("New mode")
                onClicked: pageStack.push(Qt.resolvedUrl("ModeDialog.qml"), {
                    initialNoise: earbuds.noiseLevel,
                    initialSpatial: earbuds.spatial
                })
            }
        }

        ViewPlaceholder {
            enabled: !earbuds.connected
            text: qsTr("No earbuds connected")
            hintText: qsTr("Connect your Bose earbuds in Settings › Bluetooth")
        }

        Column {
            id: column

            width: parent.width
            visible: earbuds.connected

            PageHeader {
                title: earbuds.name
                description: earbuds.firmware.length > 0
                             ? qsTr("Firmware %1").arg(earbuds.firmware) : ""
            }

            SectionHeader { text: qsTr("Battery") }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x

                BatteryItem {
                    width: parent.width / 3
                    label: qsTr("Left")
                    level: earbuds.batteryLeft
                }
                BatteryItem {
                    width: parent.width / 3
                    label: qsTr("Right")
                    level: earbuds.batteryRight
                }
                BatteryItem {
                    width: parent.width / 3
                    label: qsTr("Case")
                    level: earbuds.batteryCase
                }
            }

            SectionHeader { text: qsTr("Listening mode") }

            ComboBox {
                id: modeBox

                label: qsTr("Mode")
                currentIndex: -1
                // The earbuds report no mode once a setting departs from
                // every mode they know.
                value: currentItem ? currentItem.text : qsTr("Custom settings")
                menu: ContextMenu {
                    Repeater {
                        model: earbuds.modes
                        MenuItem { text: modelData.name }
                    }
                    // Only a choice made by hand is sent to the earbuds.
                    onActivated: {
                        var chosen = earbuds.modes[index]
                        if (chosen && chosen.index !== earbuds.mode)
                            earbuds.setMode(chosen.index)
                    }
                }
            }

            Slider {
                id: noiseSlider

                // Shown the other way round from the earbuds' own scale, so
                // that sliding right cancels more noise.
                function sync() {
                    if (!down)
                        value = 10 - earbuds.noiseLevel
                }

                width: parent.width
                visible: earbuds.audioKnown
                label: qsTr("Noise cancellation")
                minimumValue: 0
                maximumValue: 10
                stepSize: 1
                valueText: value
                onReleased: earbuds.setNoiseLevel(10 - value)
                Component.onCompleted: sync()
            }

            ComboBox {
                id: spatialBox

                visible: earbuds.audioKnown
                label: qsTr("Immersive audio")
                currentIndex: earbuds.spatial
                menu: ContextMenu {
                    MenuItem { text: qsTr("Off") }
                    MenuItem { text: qsTr("Still") }
                    MenuItem { text: qsTr("Motion") }
                    // Only a choice made by hand is sent to the earbuds.
                    onActivated: {
                        if (index !== earbuds.spatial)
                            earbuds.setSpatial(index)
                    }
                }
            }

            Connections {
                target: earbuds
                onAudioChanged: {
                    noiseSlider.sync()
                    spatialBox.currentIndex = earbuds.spatial
                }
            }

            SectionHeader { text: qsTr("Equaliser") }

            TextSwitch {
                text: qsTr("Own equaliser for each mode")
                description: qsTr("Each listening mode remembers its bass, mid and treble. Keep Quiétude open so that it follows the mode changes made from the earbuds.")
                automaticCheck: false
                checked: earbuds.eqPerMode
                onClicked: earbuds.eqPerMode = !checked
            }

            EqSlider {
                band: 0
                label: qsTr("Bass")
                deviceValue: earbuds.bass
            }
            EqSlider {
                band: 1
                label: qsTr("Mid")
                deviceValue: earbuds.mid
            }
            EqSlider {
                band: 2
                label: qsTr("Treble")
                deviceValue: earbuds.treble
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Reset equaliser")
                enabled: earbuds.bass !== 0 || earbuds.mid !== 0 || earbuds.treble !== 0
                onClicked: {
                    earbuds.setEq(0, 0)
                    earbuds.setEq(1, 0)
                    earbuds.setEq(2, 0)
                }
            }

            SectionHeader {
                text: qsTr("Touch shortcuts")
                visible: earbuds.shortcutButtons.length > 0
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: earbuds.shortcutButtons.length > 0
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("Action started by touching and holding an earbud.")
            }

            Repeater {
                model: earbuds.shortcutButtons
                ShortcutBox { button: modelData }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: earbuds.favouriteMask >= 0
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("Modes the shortcut cycles through:")
            }

            Repeater {
                model: earbuds.favouriteMask >= 0 ? earbuds.modes : []
                TextSwitch {
                    text: modelData.name
                    automaticCheck: false
                    checked: (earbuds.favouriteMask >> modelData.index) & 1
                    onClicked: earbuds.setModeFavourite(modelData.index, !checked)
                }
            }
        }

        VerticalScrollDecorator { }
    }

    RemorsePopup {
        id: remorse
    }
}
