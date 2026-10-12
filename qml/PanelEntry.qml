import QtQuick
import QtQuick.Controls
TextField { color: "#eeeeee"; selectionColor: "#777777"; font.pixelSize: 12; implicitHeight: 32
    background: Rectangle { color: "#151515"; border.color: parent.activeFocus ? "#bbbbbb" : "#444444" }
}
