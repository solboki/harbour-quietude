import QtQuick 2.6
import Sailfish.Silica 1.0

// One equaliser band. The value is sent when the finger lifts, and follows
// the earbuds whenever they report a change.
Slider {
    property int band
    property int deviceValue

    width: parent.width
    minimumValue: earbuds.eqMin
    maximumValue: earbuds.eqMax
    stepSize: 1
    valueText: (value > 0 ? "+" : "") + value

    onDeviceValueChanged: if (!down) value = deviceValue
    Component.onCompleted: value = deviceValue
    onReleased: earbuds.setEq(band, value)
}
