import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import InputHub.Diagnostics

ApplicationWindow {
    id: window
    visible: true
    width: 1280
    height: 930
    minimumWidth: 1180
    minimumHeight: 750
    title: "INPUT HUB — Creative instrument"
    color: "#080808"
    property bool showSources: false
    property bool showRoutes: false
    property bool creativeMode: true
    HelpWindow { id: advancedHelp }
    Loader {
        anchors.fill: parent
        active: window.creativeMode
        source: "Creative.qml"
        onLoaded: item.hostWindow = window
    }
    property int previewTick: 0
    Timer { interval: Math.round(1000 / creative.previewFps); running: !window.creativeMode; repeat: true; onTriggered: window.previewTick++ }
    component PreviewTile: Rectangle {
        required property string caption
        required property string stream
        property string inputId: "video_analysis"
        property bool streamRunning: diagnostics.sources.some(function(s) { return s.id === inputId && s.running })
            && (inputId !== "face_analysis" || perception.faceEnabled)
            && (stream !== "image://perception/grid" || perception.detailedData)
        Layout.fillWidth: true; Layout.preferredHeight: 145
        color: "#111111"; border.color: "#383838"
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 7; spacing: 5
            Label { text: caption; color: "#bbbbbb"; font.pixelSize: 10; font.letterSpacing: 1 }
            Image { Layout.fillWidth: true; Layout.fillHeight: true; fillMode: Image.PreserveAspectFit; cache: false; asynchronous: true; sourceSize.width: 320; sourceSize.height: 180; source: !window.creativeMode && streamRunning ? stream + "?" + window.previewTick : "" }
        }
    }
    component MonoButton: Button {
        id: control
        implicitHeight: 25
        leftPadding: 9; rightPadding: 9
        contentItem: Text {
            text: control.text.toUpperCase()
            color: control.enabled ? "#d7d7d7" : "#555555"
            font.pixelSize: 10; font.bold: true; font.letterSpacing: 1
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: control.down ? "#393939" : control.hovered ? "#282828" : "#151515"
            border.color: control.hovered ? "#8a8a8a" : "#474747"
            border.width: 1
        }
    }
    ColumnLayout {
        visible: !window.creativeMode
        anchors.fill: parent
        anchors.margins: 20
        spacing: 9
        RowLayout {
            ColumnLayout {
                Label { text: "INPUT HUB"; color: "#eeeeee"; font.pixelSize: 23; font.bold: true; font.letterSpacing: 1.5 }
                Label { text: "ADVANCED MONITOR"; color: "#929292"; font.pixelSize: 10; font.letterSpacing: 1.0 }
            }
            Item { Layout.fillWidth: true }
            Label { text: "SEVENTH MOON LABS"; color: "#929292"; font.pixelSize: 10; font.letterSpacing: 1.1 }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#555555" }
        Label { text: diagnostics.engineSummary; color: "#bbbbbb" }
        RowLayout {
            MonoButton { text: "Creative view"; onClicked: window.creativeMode = true }
            MonoButton { objectName: "advancedSelectedOnly"; text: creative.dataFolded ? "Show all data" : "Hide unselected data"; onClicked: creative.dataFolded=!creative.dataFolded }
            MonoButton { text: "Help"; onClicked: advancedHelp.openTopic("selection") }
            MonoButton { text: "Perception"; onClicked: { window.showSources = false; window.showRoutes = false } }
            MonoButton { text: "Sources"; onClicked: { window.showSources = true; window.showRoutes = false } }
            MonoButton { text: "Routes"; onClicked: { window.showSources = false; window.showRoutes = true } }
            Repeater {
                model: ["ECO", "BALANCED", "FULL"]
                MonoButton { required property string modelData; required property int index; text: (perception.profile === index ? "● " : "") + modelData; onClicked: perception.profile = index }
            }
            Item { Layout.fillWidth: true }
            MonoButton { text: "Flow " + (perception.flowEnabled ? "ON" : "OFF"); onClicked: perception.flowEnabled = !perception.flowEnabled }
            MonoButton { text: "Face " + (perception.faceEnabled ? "ON" : "OFF"); onClicked: perception.faceEnabled = !perception.faceEnabled }
            MonoButton { text: "Learn background"; onClicked: perception.learnBackground() }
        }
        GridLayout {
            visible: window.showSources
            columns: 3
            columnSpacing: 8
            rowSpacing: 8
            Repeater {
                model: diagnostics.sourceModel
                Rectangle {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredHeight: 87
                    color: "#141414"
                    border.color: "#303030"
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        RowLayout {
                            Label {
                                text: modelData.label.toUpperCase() + "   ·   " + (modelData.connected ? "ONLINE" : "OFFLINE")
                                color: modelData.connected ? "#dedede" : "#777777"
                                font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.5
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            MonoButton { text: modelData.running ? "ON" : "OFF"; onClicked: creative.setSourceEnabled(modelData.id, !modelData.running) }
                            MonoButton { text: "Reset"; onClicked: diagnostics.reconnectSource(modelData.sourceIndex) }
                        }
                        Label { text: modelData.hz.toFixed(1) + " Hz   /   " + modelData.drops + " DROP" + (modelData.latency >= 0 ? "   /   " + modelData.latency.toFixed(1) + " ms" : ""); color: "#929292"; font.pixelSize: 10 }
                        Label { text: modelData.error.length ? modelData.error : "ACQUISITION READY"; color: modelData.error.length ? "#aaaaaa" : "#666666"; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                }
            }
        }
        RowLayout {
            visible: window.showSources
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 120 : 0
            Layout.maximumHeight: 130
            Layout.fillHeight: false
            spacing: 8
            Rectangle {
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                Layout.maximumHeight: 120
                color: "#141414"
                border.color: "#303030"
                Image {
                    id: videoPreview
                    anchors.fill: parent
                    anchors.margins: 6
                    fillMode: Image.PreserveAspectFit
                    cache: false
                    asynchronous: true; sourceSize.width: 320; sourceSize.height: 180
                    source: !window.creativeMode && window.showSources && diagnostics.sources.some(function(s) { return s.id === "camera" && s.running }) ? "image://video/frame?" + window.previewTick : ""
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Label { text: "CAMERA / LIVE FRAME"; color: "#dddddd"; font.bold: true; font.pixelSize: 10; font.letterSpacing: 1 }
                Label { text: "Native acquisition frames, timestamped in the shared clock."; color: "#929292"; wrapMode: Text.Wrap; Layout.fillWidth: true }
                Label { text: "OSC :9000   /   MIDI ALL INPUTS   /   WINDOWS GAMEINPUT"; color: "#929292"; font.pixelSize: 10; wrapMode: Text.Wrap; Layout.fillWidth: true }
                Label { text: "Device adapters reconnect independently when available."; color: "#929292"; font.pixelSize: 10; wrapMode: Text.Wrap; Layout.fillWidth: true }
            }
        }
        GridLayout {
            visible: !window.showSources && !window.showRoutes
            Layout.fillWidth: true; columns: 4; columnSpacing: 8; rowSpacing: 8
            PreviewTile { caption: "CAMERA / ORIGINAL"; stream: "image://video/frame"; inputId: "camera" }
            PreviewTile { caption: "CHANGE / ~50 MS"; stream: "image://perception/motion" }
            PreviewTile { caption: "MOTION / PERSISTENCE"; stream: "image://perception/persistence" }
            PreviewTile { caption: "FOREGROUND / LEARN ROOM FIRST"; stream: "image://perception/foreground" }
            PreviewTile { caption: "SPATIAL GRID / ENERGY"; stream: "image://perception/grid" }
            PreviewTile { caption: "AUDIO / SPECTRUM 0 → NYQUIST"; stream: "image://perception/spectrum"; inputId: "audio_analysis" }
            PreviewTile { caption: "LEAP / INDEXED HAND A & B"; stream: "image://perception/leap"; inputId: "leap_analysis" }
            PreviewTile { caption: "FACE / OPTIONAL LANDMARKS"; stream: "image://perception/face"; inputId: "face_analysis" }
        }
        RowLayout {
            visible: !window.showSources && !window.showRoutes
            Label { text: "SPATIAL GRID"; color: "#888888"; font.pixelSize: 10 }
            MonoButton { text: "3×3"; onClicked: perception.setGrid(3,3) }
            MonoButton { text: "4×4"; onClicked: perception.setGrid(4,4) }
            MonoButton { text: "8×4"; onClicked: perception.setGrid(8,4) }
            Label { text: "CHANGE THRESHOLD"; color: "#888888"; font.pixelSize: 10 }
            Slider {
                id: threshold; from: 0.01; to: 0.3; value: 0.08; Layout.preferredWidth: 140
                onMoved: perception.setThreshold(value)
                background: Rectangle { x: threshold.leftPadding; y: threshold.topPadding + threshold.availableHeight / 2 - 1; width: threshold.availableWidth; height: 2; color: "#666666" }
                handle: Rectangle { x: threshold.leftPadding + threshold.visualPosition * (threshold.availableWidth - width); y: threshold.topPadding + threshold.availableHeight / 2 - height / 2; width: 5; height: 12; color: "#dddddd" }
            }
            Label { text: threshold.value.toFixed(2); color: "#bbbbbb" }
            Label { text: "Learn 20 stable frames · profile or grid change resets calibration"; color: "#777777"; Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 10 }
        }
        Rectangle {
            visible: window.showRoutes
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 62 : 0
            color: "#151515"; border.color: "#444444"
            RowLayout {
                anchors.fill: parent; anchors.margins: 9
                Label { text: "DATA ROUTES / LIVE"; color: "#dddddd"; font.bold: true; Layout.fillWidth: true }
                Label { text: "OSC 9010 + 9011   ·   OSCQuery 5678   ·   MIDI OUT   ·   SPOUT"; color: "#999999"; font.pixelSize: 11 }
            }
        }
        Repeater {
            model: window.showRoutes ? diagnostics.routeModel : null
            Rectangle {
                required property var modelData
                Layout.fillWidth: true; Layout.preferredHeight: 59
                color: "#141414"; border.color: "#303030"
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 7; spacing: 2
                    RowLayout {
                        Label { text: modelData.id.toUpperCase(); color: "#dddddd"; font.pixelSize: 11; font.bold: true; Layout.preferredWidth: 200 }
                        Label { text: modelData.source + "  →  " + modelData.address; color: "#aaaaaa"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideMiddle }
                        Label { text: modelData.connected ? "READY" : "OFFLINE"; color: modelData.connected ? "#dddddd" : "#777777"; font.pixelSize: 10 }
                    }
                    Label { text: "RAW " + modelData.raw + "    →    PROCESSED " + modelData.processed + "    →    OUT " + modelData.output + "     /     " + modelData.hz.toFixed(1) + " Hz     /     " + modelData.updates + " sent     /     " + modelData.errors + " errors     /     " + modelData.drops + " drops     /     " + (modelData.error || modelData.state); color: "#929292"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                }
            }
        }
        Repeater {
            model: window.showRoutes ? diagnostics.mediaRows : []
            Rectangle {
                required property var modelData
                Layout.fillWidth: true; Layout.preferredHeight: 30
                color: "#111111"; border.color: "#303030"
                Label { anchors.fill: parent; anchors.leftMargin: 8; verticalAlignment: Text.AlignVCenter; text: "SPOUT / " + modelData.sender + "    /    " + (modelData.connected ? "LIVE" : "OFFLINE") + "    /    " + modelData.frames + " frames    /    " + modelData.hz.toFixed(1) + " Hz    /    " + modelData.failures + " failures    /    " + modelData.error; color: "#aaaaaa"; font.pixelSize: 10; elide: Text.ElideRight }
            }
        }
        Rectangle {
            visible: window.showRoutes
            Layout.fillWidth: true; Layout.preferredHeight: visible ? 1 : 0; color: "#555555"
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            color: "#1a1a1a"
            border.color: "#303030"
            Label { anchors.centerIn: parent; text: "EVENT STREAM    /    " + diagnostics.eventSummary; color: "#d2d2d2"; font.pixelSize: 11; font.letterSpacing: 0.5 }
        }
        RowLayout {
            visible: !window.showRoutes
            Label { text: "SIGNALS"; color: "#dddddd"; font.bold: true }
            Repeater {
                model: [{label:"Audio",key:"audio_analysis"},{label:"Video",key:"video_analysis"},{label:"Camera",key:"camera"},{label:"MIDI / CC",key:"midi"},{label:"OSC",key:"udp"},{label:"Leap A/B",key:"leap_analysis"},{label:"Gamepad",key:"gamepad"},{label:"Face",key:"face_analysis"},{label:"Grid",key:"/grid/"},{label:"Blobs",key:"/blob/"},{label:"All",key:""}]
                MonoButton { required property var modelData; text: modelData.label; onClicked: diagnostics.setFilter(modelData.key) }
            }
        }
        RowLayout {
            visible: !window.showRoutes
            Layout.fillWidth: true
            Label { text: "PUBLIC PATH"; color: "#777777"; Layout.fillWidth: true }
            Label { text: "VALUE / RAW"; color: "#777777"; Layout.preferredWidth: 170 }
            Label { text: "HISTORY"; color: "#777777"; Layout.preferredWidth: 100 }
            Label { text: "Hz"; color: "#777777"; Layout.preferredWidth: 48 }
            Label { text: "VALID"; color: "#777777"; Layout.preferredWidth: 64 }
            Label { text: "CONF."; color: "#777777"; Layout.preferredWidth: 60 }
            Label { text: "AGE"; color: "#777777"; Layout.preferredWidth: 64 }
        }
        ListView {
            objectName: "advancedSignalList"
            visible: !window.showRoutes
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: diagnostics.signalModel
            spacing: 2
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 27
                color: index % 2 ? "#171717" : "#111111"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 8
                    Label { text: modelData.path; color: modelData.event ? "#eeeeee" : "#dddddd"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideMiddle }
                    Label { text: modelData.value + " / " + modelData.raw; color: "#dddddd"; font.pixelSize: 12; Layout.preferredWidth: 170; elide: Text.ElideRight }
                    HistoryTrace {
                        Layout.preferredWidth: 100; Layout.preferredHeight: 22
                        samples: modelData.history
                    }                    Label { text: modelData.hz.toFixed(1); color: "#929292"; Layout.preferredWidth: 48 }
                    Label { text: modelData.valid ? "yes" : "no"; color: modelData.valid ? "#d9d9d9" : "#777777"; Layout.preferredWidth: 64 }
                    Label { text: modelData.confidence.toFixed(2); color: "#929292"; Layout.preferredWidth: 60 }
                    Label { text: modelData.age.toFixed(0); color: "#929292"; Layout.preferredWidth: 64 }
                }
            }
        }
        ListView {
            visible: window.showRoutes
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            model: diagnostics.policyModel
            spacing: 2; ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: ListView.view.width; height: 48
                color: index % 2 ? "#171717" : "#111111"
                ColumnLayout { anchors.fill: parent; anchors.margins: 5; spacing: 0
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "INTERACTION / " + modelData.name + "    =    " + modelData.value + "    /    " + modelData.strategy + "    /    active " + modelData.selected; color: "#dedede"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideMiddle }
                        MonoButton { text: "Policy ↻"; onClicked: diagnostics.nextPolicy(modelData.name) }
                        MonoButton { text: "Source ↻"; onClicked: diagnostics.nextCandidate(modelData.name) }
                    }
                    Label { text: modelData.candidates; color: "#777777"; font.pixelSize: 9; Layout.fillWidth: true; elide: Text.ElideMiddle }
                }
            }
        }
        Label { text: "CPU perception · timestamp-based comparisons · empirical descriptors · AI optional · short histories autoscale"; color: "#777777"; font.pixelSize: 12 }
    }
}


