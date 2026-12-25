import QtQuick 2.6
import Sailfish.Silica 1.0

// Creates a custom listening mode, or edits one when modeIndex is set.
Dialog {
    id: dialog

    // Slot of the mode being edited, -1 for a new mode.
    property int modeIndex: -1
    property string initialName
    // Noise level on the earbuds' own scale (0 cancels the most).
    property int initialNoise
    property int initialSpatial
    // Recording the earbuds play when the shortcut reaches the mode.
    property int initialPrompt

    // The earbuds only speak names from their own list of recordings, in
    // their own voice language; the identifiers are theirs.
    property var prompts: [
        { id: 0, name: qsTr("None") },
        { id: 6, name: qsTr("Comfort") },
        { id: 7, name: qsTr("Commute") },
        { id: 8, name: qsTr("Outdoor") },
        { id: 9, name: qsTr("Workout") },
        { id: 10, name: qsTr("Home") },
        { id: 11, name: qsTr("Work") },
        { id: 12, name: qsTr("Music") },
        { id: 13, name: qsTr("Focus") },
        { id: 14, name: qsTr("Relax") },
        { id: 15, name: qsTr("Flight") },
        { id: 16, name: qsTr("Airport") },
        { id: 17, name: qsTr("Driving") },
        { id: 18, name: qsTr("Training") },
        { id: 19, name: qsTr("Gym") },
        { id: 20, name: qsTr("Run") },
        { id: 21, name: qsTr("Walk") },
        { id: 22, name: qsTr("Hike") },
        { id: 23, name: qsTr("Talk") },
        { id: 24, name: qsTr("Call") },
        { id: 25, name: qsTr("Whisper") },
        { id: 26, name: qsTr("Hearing") },
        { id: 27, name: qsTr("Learn") },
        { id: 28, name: qsTr("Podcast") },
        { id: 29, name: qsTr("Audiobook") },
        { id: 30, name: qsTr("Calm") },
        { id: 31, name: qsTr("Sleep") },
        { id: 32, name: qsTr("Meditate") },
        { id: 33, name: qsTr("Yoga") },
        { id: 5, name: qsTr("Masking") }
    ]

    allowedOrientations: Orientation.All
    canAccept: earbuds.connected && earbuds.modeNameAllowed(nameField.text, modeIndex)

    onAccepted: earbuds.saveMode(modeIndex, nameField.text,
                                 10 - noiseSlider.value, spatialBox.currentIndex,
                                 prompts[promptBox.currentIndex].id)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width

            DialogHeader {
                title: dialog.modeIndex < 0 ? qsTr("New mode") : qsTr("Edit mode")
                acceptText: qsTr("Save")
            }

            TextField {
                id: nameField

                width: parent.width
                label: text.trim().length > 0 && !dialog.canAccept
                       ? qsTr("This name is already used") : qsTr("Name")
                placeholderText: qsTr("Name")
                text: dialog.initialName
                maximumLength: 31
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }

            Slider {
                id: noiseSlider

                width: parent.width
                label: qsTr("Noise cancellation")
                minimumValue: 0
                maximumValue: 10
                stepSize: 1
                value: 10 - dialog.initialNoise
                valueText: value
            }

            ComboBox {
                id: spatialBox

                label: qsTr("Immersive audio")
                currentIndex: dialog.initialSpatial
                menu: ContextMenu {
                    MenuItem { text: qsTr("Off") }
                    MenuItem { text: qsTr("Still") }
                    MenuItem { text: qsTr("Motion") }
                }
            }

            ComboBox {
                id: promptBox

                label: qsTr("Spoken name")
                description: qsTr("What the earbuds say when the touch shortcut reaches this mode. They can only say the names of this list.")
                menu: ContextMenu {
                    Repeater {
                        model: dialog.prompts
                        MenuItem { text: modelData.name }
                    }
                }
                Component.onCompleted: {
                    for (var i = 0; i < dialog.prompts.length; i++) {
                        if (dialog.prompts[i].id === dialog.initialPrompt) {
                            currentIndex = i
                            return
                        }
                    }
                    currentIndex = 0
                }
            }
        }

        VerticalScrollDecorator { }
    }
}
