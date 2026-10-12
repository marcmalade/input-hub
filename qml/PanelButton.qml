import QtQuick
import QtQuick.Controls
Button {
    id: control
    implicitHeight: 32; leftPadding: 10; rightPadding: 10
    contentItem: Text { text: control.text; color: control.enabled ? "#eeeeee" : "#777777"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
    background: Rectangle { color: control.down || control.checked ? "#393939" : control.hovered ? "#2b2b2b" : "#1a1a1a"; border.color: control.checked ? "#dddddd" : "#555555" }
}
