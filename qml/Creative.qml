import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Window
import InputHub.Diagnostics

Item {
    id: root
    property var hostWindow
    property string sourceFilter: creative.sourceFilter
    property bool advancedVisible: creative.advanced
    property int previewTick: 0
    property bool showAllData: false
    property bool sourcesFolded: creative.sourcesFolded
    onSourcesFoldedChanged: diagnostics.setSourcesFolded(sourcesFolded)
    onSourceFilterChanged: diagnostics.setViewFilter(sourceFilter, signalSearch ? signalSearch.text : "")
    Component.onCompleted: {
        diagnostics.setFilter("")
        diagnostics.setRelevant(true)
        diagnostics.setSourcesFolded(sourcesFolded)
        diagnostics.setViewFilter(sourceFilter, signalSearch.text)
        if (creative.projectPath.length === 0 && !creative.demo && !creative.hasPlayback && creative.checkedPaths.length === 0) inputSetup.open()
    }
    Component.onDestruction: { diagnostics.setViewFilter("", ""); diagnostics.setRelevant(false) }
    HelpWindow { id: helpWindow }
    SignalEditor { id: signalEditor; onHelpRequested: function(topic) { helpWindow.openTopic(topic) } }
    Window {
        id: outputMonitor; objectName: "outputMonitor"; title: "INPUT HUB — Monitor out"; width: 1080; height: 620; minimumWidth: 650; minimumHeight: 300; color: "#090909"
        ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 10
            RowLayout { Caption { text: "MONITOR OUT"; Layout.fillWidth: true }
                PanelButton { objectName: "outputSelectedOnly"; text: creative.dataFolded ? "Show all routes" : "Hide unselected data"; checked: creative.dataFolded; onClicked: creative.dataFolded=!creative.dataFolded }
                PanelButton { text: "Help"; onClicked: helpWindow.openTopic("routing") }
                Label { text: diagnostics.routeModel.count + " ROUTES"; color: "#aaaaaa"; font.pixelSize: 11 }
            }
            Label { text: "Each data has its own range / gain / curve / invert / smooth / gate. Edit opens that data's controls. HELD keeps its last value."; color: "#aaaaaa"; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { visible: diagnostics.routeModel.count === 0; text: "Check your signals, then Send checked data to create output routes."; color: "#dddddd" }
            ListView { objectName: "outputList"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6; model: diagnostics.routeModel
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle { required property var modelData; width: ListView.view.width; height: 96; color: "#131313"; border.color: "#383838"
                    RowLayout { anchors.fill: parent; anchors.margins: 10; spacing: 14
                        ColumnLayout { Layout.preferredWidth: 320; Layout.minimumWidth: 0; Layout.maximumWidth: 320; Layout.fillHeight: true; spacing: 3
                            RowLayout { Layout.fillWidth: true
                                Label { text: creative.displayName(modelData.source,modelData.source.split("/").slice(-2).join(" / ")); color: "#ffffff"; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                PanelButton { text: "Edit"; implicitHeight: 25; onClicked: signalEditor.openData(modelData.source) }
                            }
                            Label { text: modelData.source + " → " + (modelData.address || "MIDI"); color: "#999999"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideMiddle }
                            Label { text: !modelData.enabled ? "PAUSED / data unchecked" : modelData.hasOutput ? Number(modelData.outputNumeric).toFixed(3) + "   ·   " + (modelData.event ? "EVENT / last sent" : modelData.held ? "HELD / input missing" : "LIVE") : "Waiting for a valid value"; color: modelData.held ? "#bbbbbb" : "#eeeeee"; font.pixelSize: 13 }
                            Label { text: (modelData.connected ? "READY" : "OFFLINE") + "  ·  " + modelData.updates + " sent  ·  " + modelData.drops + " drops"; color: "#888888"; font.pixelSize: 10 }
                        }
                        ColumnLayout { Layout.fillWidth: true; Layout.minimumWidth: 200; Layout.fillHeight: true; spacing: 2
                            Caption { text: modelData.minimum < 0 ? "−1 … +1" : "0 … 1" }
                            HistoryTrace { Layout.fillWidth: true; Layout.fillHeight: true; samples: modelData.history || []; autoRange: false; minimum: modelData.minimum; maximum: 1 }
                        }
                    }
                }
            }
        }
    }
    FileDialog { id: openDialog; title: "Open project, template, session or video"; nameFilters: ["INPUT HUB / Video (*.ihub *.ihrec *.mp4 *.mkv *.avi *.mov *.webm)", "All files (*)"]; onAccepted: creative.loadFile(selectedFile.toString()) }
    FileDialog { id: videoDialog; title: "Select video / image input"; nameFilters: ["Video (*.mp4 *.mkv *.avi *.mov *.webm)", "Image (*.png *.jpg *.jpeg *.bmp *.webp)", "All files (*)"]; onAccepted: creative.loadVideo(selectedFile.toString()) }
    FileDialog { id: saveDialog; title: "Save project / template"; fileMode: FileDialog.SaveFile; defaultSuffix: "ihub"; nameFilters: ["INPUT HUB project (*.ihub)"]; onAccepted: creative.saveProject(selectedFile.toString()) }
    FileDialog { id: recordDialog; title: "Record selected input data"; fileMode: FileDialog.SaveFile; defaultSuffix: "ihrec"; nameFilters: ["INPUT HUB session (*.ihrec)"]; onAccepted: creative.startRecording(selectedFile.toString()) }
    property var allPreviews: ["camera","motion","persistence","foreground","grid","flow","spectrum","leap","face","leap_ir_a","leap_ir_b","leap_ir_a_motion","leap_ir_b_motion","leap_ir_a_persistence","leap_ir_b_persistence","leap_ir_a_grid","leap_ir_b_grid"]
    function inputFor(stream) { if(stream.startsWith("leap_ir_a")) return "leap_ir_a_analysis"; if(stream.startsWith("leap_ir_b")) return "leap_ir_b_analysis"; return stream === "camera" ? "camera" : stream === "spectrum" ? "audio_analysis" : stream === "leap" ? "leap_analysis" : stream === "face" ? "face_analysis" : "video_analysis" }
    function previewUrl(stream) { return stream === "camera" ? "image://video/frame" : "image://perception/" + stream }
    Timer { interval: Math.round(1000 / creative.previewFps); running: root.visible; repeat: true; onTriggered: root.previewTick++ }
    component MonoButton: Button {
        id: control
        implicitHeight: 30
        leftPadding: 10; rightPadding: 10
        contentItem: Text {
            text: control.text.toUpperCase(); color: control.enabled ? "#eeeeee" : "#777777"
            font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.8
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle { color: control.down ? "#414141" : control.hovered ? "#2b2b2b" : "#1a1a1a"; border.color: "#555555" }
    }
    component Caption: Label { color: "#999999"; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1 }
    component Entry: TextField {
        color: "#eeeeee"; selectionColor: "#777777"; selectedTextColor: "#ffffff"
        font.pixelSize: 11; implicitHeight: 30
        background: Rectangle { color: "#151515"; border.color: parent.activeFocus ? "#bbbbbb" : "#444444" }
    }
    component Choice: ComboBox {
        implicitHeight: 30
        contentItem: Text { text: parent.displayText; color: "#dddddd"; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter; leftPadding: 8; rightPadding: 24; elide: Text.ElideRight }
        background: Rectangle { color: "#1a1a1a"; border.color: "#555555" }
        indicator: Text { x: parent.width - 20; y: 6; text: "⌄"; color: "#aaaaaa" }
        delegate: ItemDelegate { required property var modelData; width: ListView.view.width; text: typeof modelData === "object" ? modelData.label : String(modelData); contentItem: Text { text: parent.text; color: "#eeeeee"; font.pixelSize: 11 } background: Rectangle { color: parent.highlighted ? "#3a3a3a" : "#202020" } }
        popup.background: Rectangle { color: "#202020"; border.color: "#777777" }
    }
    component PreviewTile: Rectangle {
        required property string stream
        property bool detached: creative.floatingStreams.indexOf(stream) >= 0
        property bool streamRunning: diagnostics.sources.some(function(s) { return s.id === root.inputFor(stream) && s.running })
        width: 220; height: 140; color: "#121212"; border.color: "#343434"
        RowLayout { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 4; spacing: 2
            Caption { text: stream === "camera" ? "VIDEO INPUT" : stream.toUpperCase(); Layout.fillWidth: true }
            MonoButton { text: "‹"; implicitWidth: 24; onClicked: creative.movePreview(stream,-1) }
            MonoButton { text: "›"; implicitWidth: 24; onClicked: creative.movePreview(stream,1) }
            MonoButton { text: detached ? "Dock" : "↗"; implicitWidth: 36; onClicked: creative.floatPreview(stream,!detached) }
            MonoButton { text: "×"; implicitWidth: 24; onClicked: creative.setPreview(stream,false) }
        }
        Image { anchors.fill: parent; anchors.topMargin: 38; anchors.margins: 5; fillMode: Image.PreserveAspectFit; cache: false; asynchronous: true; sourceSize.width: 320; sourceSize.height: 180; source: streamRunning && !detached ? root.previewUrl(stream) + "?" + root.previewTick : "" }
        Label { anchors.centerIn: parent; visible: detached; text: "Floating window"; color: "#999999" }
        Window { id: floating; objectName: "preview_" + stream; visible: detached && root.visible; title: "INPUT HUB · " + stream; width: 480; height: 300; color: "#101010"; minimumWidth: 200; minimumHeight: 140
            function remember() { creative.storePreviewRect(stream,x,y,width,height) }
            Component.onCompleted: { var rect = creative.previewRect(stream); if (rect.width) { x = rect.x; y = rect.y; width = rect.width; height = rect.height } }
            Timer { interval: 300; running: floating.visible; repeat: true; onTriggered: floating.remember() }
            onClosing: function(close) { close.accepted = false; remember(); creative.setPreview(stream,false) }
            ColumnLayout { anchors.fill: parent; anchors.margins: 8
                RowLayout { Caption { text: stream.toUpperCase(); Layout.fillWidth: true }
                    MonoButton { text: "Dock"; onClicked: { floating.remember(); creative.floatPreview(stream,false) } }
                }
                Image { Layout.fillWidth: true; Layout.fillHeight: true; fillMode: Image.PreserveAspectFit; cache: false; asynchronous: true; sourceSize.width: 640; sourceSize.height: 360; source: floating.visible && streamRunning ? root.previewUrl(stream) + "?" + root.previewTick : "" }
            }
        }
    }
    Rectangle { anchors.fill: parent; color: "#090909" }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 16; spacing: 8
        RowLayout {
            ColumnLayout { spacing: 0
                Label { text: "INPUT HUB"; color: "#f0f0f0"; font.pixelSize: 22; font.bold: true; font.letterSpacing: 1.5 }
                Caption { text: "SOURCE  →  SIGNAL  →  DESTINATION" }
            }
            Item { Layout.fillWidth: true }
            MonoButton { text: "Synthetic demo"; onClicked: creative.startDemo() }
            MonoButton { text: "Project inputs"; onClicked: inputSetup.open() }
            MonoButton { objectName: "helpButton"; text: "Help / Tutorial"; onClicked: helpWindow.openTopic("start") }
            MonoButton { objectName: "monitorOutButton"; text: "Monitor out"; onClicked: { outputMonitor.show(); outputMonitor.raise(); outputMonitor.requestActivate() } }
            MonoButton { text: "Advanced monitor"; onClicked: root.hostWindow.creativeMode = false }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#555555" }
        Label { text: creative.message; color: "#cecece"; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8
            Rectangle {
                Layout.preferredWidth: 235; Layout.fillHeight: true; color: "#101010"; border.color: "#3a3a3a"
                ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 7
                    Caption { text: "01 / SOURCES" }
                    Label { text: "Where the data comes from"; color: "#bdbdbd"; font.pixelSize: 11 }
                    MonoButton { text: root.sourceFilter === "" ? "● All sources" : "All sources"; Layout.fillWidth: true; onClicked: creative.setSourceFilter("") }
                    MonoButton { text: "Load video input…"; Layout.fillWidth: true; onClicked: videoDialog.open() }
                    MonoButton { objectName: "foldSourcesButton"; text: creative.sourcesFolded ? "Show all sources" : "Fold · enabled sources"; Layout.fillWidth: true; onClicked: creative.sourcesFolded = !creative.sourcesFolded }
                    ListView { objectName: "sourceList"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 3
                        model: diagnostics.sourceModel; ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle { required property var modelData; required property int index
                            width: ListView.view.width; height: 65
                            color: root.sourceFilter === modelData.id ? "#2a2a2a" : "#171717"; border.color: "#444444"
                            ColumnLayout { anchors.fill: parent; anchors.margins: 7; spacing: 3
                                RowLayout { Layout.fillWidth: true
                                    Label { text: modelData.label.toUpperCase(); color: "#e4e4e4"; font.pixelSize: 10; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Label { text: modelData.connected ? "●" : "○"; color: modelData.connected ? "#ffffff" : "#777777" }
                                }
                                RowLayout { Layout.fillWidth: true
                                    Label { text: modelData.hz.toFixed(1) + " Hz  ·  " + modelData.drops + " drops" + (modelData.latency >= 0 ? "  ·  " + modelData.latency.toFixed(1) + " ms" : ""); color: "#999999"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                                    MonoButton { text: modelData.running ? "ON" : "OFF"; onClicked: creative.setSourceEnabled(modelData.id, !modelData.running) }
                                }
                            }
                            MouseArea { anchors.left: parent.left; anchors.top: parent.top; width: parent.width - 54; height: parent.height
                                onClicked: creative.setSourceFilter(modelData.id) }
                        }
                    }
                    Label { text: "Enable your input and its analysis, then check the data you need. Project saves your selection."; color: "#858585"; font.pixelSize: 10; wrapMode: Text.Wrap; Layout.fillWidth: true }
                }
            }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; color: "#101010"; border.color: "#3a3a3a"
                ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 7
                    Caption { text: "02 / SIGNALS" }
                    Label { text: "What INPUT HUB measures or perceives"; color: "#bdbdbd"; font.pixelSize: 11 }
                    Entry { id: signalSearch; Layout.fillWidth: true; placeholderText: "Search signal or OSC address"; onTextChanged: diagnostics.setViewFilter(root.sourceFilter, text) }
                    RowLayout { Layout.fillWidth: true
                        MonoButton { text: "OSC Learn"; onClicked: creative.beginLearn("osc") }
                        MonoButton { text: "MIDI Learn"; onClicked: creative.beginLearn("midi") }
                        MonoButton { objectName: "selectedDataButton"; text: creative.dataFolded ? "Show all data" : "Hide unselected data"; onClicked: creative.dataFolded = !creative.dataFolded }
                        MonoButton { text: root.showAllData ? "Hide technical" : "Technical"; onClicked: { root.showAllData = !root.showAllData; diagnostics.setRelevant(!root.showAllData) } }
                        Item { Layout.fillWidth: true }
                        Caption { text: creative.checkedPaths.length + " CHECKED" }
                    }
                    Label { visible: diagnostics.signalModel.count===0; text: creative.dataFolded ? "No selected data in this view. Show all data to choose channels, or clear the source / search filter." : "No data matches this source / search filter."; color: "#aaaaaa"; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    ListView { id: signalList; objectName: "signalList"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 2
                        model: diagnostics.signalModel
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle { required property var modelData
                            width: ListView.view.width; height: 47
                            color: creative.selectedPath === modelData.path ? "#333333" : "#171717"; border.color: modelData.event ? "#777777" : "#303030"
                            RowLayout { anchors.fill: parent; anchors.margins: 7; spacing: 6
                                CheckBox { checked: creative.checkedPaths.indexOf(modelData.path) >= 0; onClicked: creative.checkData(modelData.path,checked)
                                    indicator: Rectangle { width: 18; height: 18; x: 4; y: 6; color: "#171717"; border.color: "#777777"; Rectangle { anchors.fill: parent; anchors.margins: 4; color: parent.parent.checked ? "#eeeeee" : "transparent" } }
                                }
                                ColumnLayout { Layout.fillWidth: true; spacing: 0
                                    Label { text: creative.displayName(modelData.path,modelData.name).toUpperCase(); color: "#dddddd"; font.pixelSize: 10; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Label { text: modelData.path; color: "#888888"; font.pixelSize: 9; Layout.fillWidth: true; elide: Text.ElideMiddle }
                                }
                                Label { text: modelData.valid ? modelData.value : "—"; color: modelData.valid ? "#ffffff" : "#777777"; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 70; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight }
                                PanelButton { text: "Edit"; Layout.preferredWidth: 55; onClicked: signalEditor.openData(modelData.path) }
                            }
                            MouseArea { anchors.fill: parent; anchors.leftMargin: 48; anchors.rightMargin: 70; onClicked: creative.selectSignal(modelData.path) }
                        }
                    }
                }
            }
            Rectangle {
                Layout.preferredWidth: 278; Layout.fillHeight: true; color: "#101010"; border.color: "#3a3a3a"
                ColumnLayout { anchors.fill: parent; anchors.margins: 9; spacing: 7
                    Caption { text: "03 / ROUTES & OUTPUTS" }
                    Label { text: "Where the selected signal is sent"; color: "#bdbdbd"; font.pixelSize: 11 }
                    Caption { text: "OSC DATA DESTINATION" }
                    RowLayout { Entry { id: oscHost; text: "127.0.0.1"; Layout.fillWidth: true; placeholderText: "Host" }
                        Entry { id: oscPort; text: "9010"; Layout.preferredWidth: 56; inputMethodHints: Qt.ImhDigitsOnly; placeholderText: "Port" }
                    }
                    MonoButton { text: "Send checked data (" + creative.checkedPaths.length + ")"; Layout.fillWidth: true; enabled: creative.checkedPaths.length > 0; onClicked: creative.addCheckedOscRoutes(oscHost.text,Number(oscPort.text)) }
                    RowLayout { Caption { text: "OSC MAX Hz" }
                        Choice { model: [10,20,30,60]; currentIndex: model.indexOf(creative.outputHz); onActivated: creative.outputHz = Number(currentText) }
                    }
                    Entry { id: oscAddress; Layout.fillWidth: true; placeholderText: "Address: selected public path" }
                    MonoButton { text: "Send selected signal to OSC"; Layout.fillWidth: true; enabled: creative.selectedPath.length > 0
                        onClicked: creative.addOscRoute(oscHost.text, Number(oscPort.text), oscAddress.text) }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#333333" }
                    Caption { text: "MIDI CC DATA DESTINATION" }
                    RowLayout { Entry { id: midiPort; Layout.fillWidth: true; placeholderText: "Port name (or empty)" }
                        Entry { id: midiChannel; text: "1"; Layout.preferredWidth: 35; placeholderText: "Ch" }
                        Entry { id: midiCc; text: "20"; Layout.preferredWidth: 40; placeholderText: "CC" }
                    }
                    MonoButton { text: "Send selected signal to MIDI"; Layout.fillWidth: true; enabled: creative.selectedPath.length > 0
                        onClicked: creative.addMidiRoute(midiPort.text,Number(midiChannel.text),Number(midiCc.text)) }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#333333" }
                    Caption { text: "ACTIVE ROUTES" }
                    ListView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: diagnostics.routeModel; spacing: 3
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle { required property var modelData; width: ListView.view.width; height: 57
                            color: "#181818"; border.color: "#343434"
                            ColumnLayout { anchors.fill: parent; anchors.margins: 5; spacing: 0
                                RowLayout { Layout.fillWidth: true
                                    Label { text: modelData.id; color: "#dddddd"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                                    MonoButton { text: "×"; onClicked: creative.removeRoute(modelData.id) }
                                }
                                Label { text: modelData.source + " → " + (modelData.address || "MIDI"); color: "#999999"; font.pixelSize: 9; Layout.fillWidth: true; elide: Text.ElideMiddle }
                                Label { text: modelData.updates + " sent  ·  " + modelData.drops + " drops  ·  " + (modelData.connected ? "READY" : "OFFLINE"); color: "#999999"; font.pixelSize: 9 }
                            }
                        }
                    }
                }
            }
        }
        Rectangle { visible: creative.selectedPath.length > 0; Layout.fillWidth: true; Layout.preferredHeight: root.advancedVisible ? 250 : 201; color: "#111111"; border.color: "#3a3a3a"
            RowLayout { anchors.fill: parent; anchors.margins: 9; spacing: 12
                ColumnLayout { Layout.fillWidth: true; Layout.fillHeight: true; spacing: 5
                    Caption { text: "SIGNAL INSPECTOR" }
                    Label { text: creative.selected.friendlyName || "Select a signal to inspect it"; color: "#ffffff"; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                    Label { text: creative.selected.explanation || "See where the data comes from, how it changes, and where it goes."; color: "#b8b8b8"; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    RowLayout { Layout.fillWidth: true
                        Label { text: (creative.selected.valid ? creative.selected.value : "MISSING") + " " + (creative.selected.unit || ""); color: "#f4f4f4"; font.pixelSize: 20; font.bold: true; Layout.preferredWidth: 125 }
                        HistoryTrace { Layout.fillWidth: true; Layout.preferredHeight: 42; samples: creative.selected.history || [] }
                    }
                    Label { text: "SOURCE " + (creative.selected.source || "—") + "    ·    " + (creative.selected.hz ? creative.selected.hz.toFixed(1) : "0") + " Hz    ·    CONFIDENCE " + (creative.selected.confidence ? creative.selected.confidence.toFixed(2) : "0.00")
                        color: "#999999"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                    RowLayout { Layout.fillWidth: true
                        Entry { id: alias; Layout.fillWidth: true; placeholderText: "Friendly name"; text: creative.selected.friendlyName || ""; onEditingFinished: creative.renameSignal(text) }
                        Entry { id: role; Layout.fillWidth: true; placeholderText: "Semantic role"; text: creative.selected.role || ""; onEditingFinished: creative.setRole(text) }
                        MonoButton { text: "Learn range"; enabled: creative.selectedPath.length > 0; onClicked: creative.learnRange() }
                    }
                }
                Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: "#333333" }
                ColumnLayout { Layout.preferredWidth: 275; Layout.fillHeight: true; spacing: 5
                    Caption { text: "THIS DATA → ITS OUTPUT ROUTES" }
                    RowLayout {
                        MonoButton { objectName: "normalizeButton"; text: "Normalize"; onClicked: creative.normalizeSignal() }
                        MonoButton { text: creative.selected.invert ? "● Invert" : "○ Invert"; onClicked: creative.setInvert(!creative.selected.invert) }
                        MonoButton { objectName: "editDataButton"; text: "Controls…"; onClicked: signalEditor.openData(creative.selectedPath) }
                    }
                    MonoButton { objectName: "autoHighestButton"; text: creative.selected.autoLearning ? "Auto ● learning · click to keep" : "Auto · learn highest"; checked: creative.selected.autoLearning === true; enabled: creative.selected.autoEligible === true; onClicked: creative.toggleAutoHighest() }
                    RowLayout { Caption { text: "SMOOTH" }
                        Slider { id: smoothSlider; from: 0; to: 2; value: creative.selected.smooth || 0; Layout.fillWidth: true; onMoved: creative.setSmooth(value) }
                        Label { text: smoothSlider.value.toFixed(2) + " s"; color: "#bbbbbb"; font.pixelSize: 10 }
                    }
                    RowLayout {
                        Entry { id: rangeMin; text: String(creative.selected.rangeMin === undefined ? 0 : creative.selected.rangeMin); Layout.preferredWidth: 65; placeholderText: "Min" }
                        Entry { id: rangeMax; text: String(creative.selected.rangeMax === undefined ? 1 : creative.selected.rangeMax); Layout.preferredWidth: 65; placeholderText: "Max" }
                        MonoButton { text: "Set range"; onClicked: creative.setRange(Number(rangeMin.text),Number(rangeMax.text)) }
                    }
                    Label { text: "OUT " + (creative.selected.outputValue === undefined ? "—" : Number(creative.selected.outputValue).toFixed(3)) + (creative.selected.outputHeld ? " · HELD" : ""); color: "#dddddd"; font.pixelSize: 12 }
                    Caption { visible: root.advancedVisible; text: "CALIBRATION" }
                    RowLayout { visible: root.advancedVisible; MonoButton { text: "Room"; onClicked: creative.calibrate("camera") }
                        MonoButton { text: "Silence"; onClicked: creative.calibrate("microphone") }
                        MonoButton { text: "Leap area"; onClicked: creative.calibrate("leap") }
                    }
                    Item { Layout.fillHeight: true }
                }
                Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: "#333333" }
                ColumnLayout { Layout.preferredWidth: root.advancedVisible ? 280 : 90; Layout.fillHeight: true; spacing: 5
                    MonoButton { text: root.advancedVisible ? "Hide details" : "Details"; onClicked: creative.setAdvanced(!root.advancedVisible) }
                    Label { visible: root.advancedVisible; text: creative.selected.path || "—"; color: "#bbbbbb"; font.pixelSize: 10; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { visible: root.advancedVisible; text: "TYPE " + (creative.selected.type || "—") + "    ·    LEVEL " + (creative.selected.level || "—"); color: "#999999"; font.pixelSize: 10 }
                    Label { visible: root.advancedVisible; text: "RANGE " + (creative.selected.range || "—"); color: "#999999"; font.pixelSize: 10 }
                    Label { visible: root.advancedVisible; text: "AGE " + (creative.selected.age ? creative.selected.age.toFixed(0) : "0") + " ms    ·    RAW " + (creative.selected.raw || "—"); color: "#999999"; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                    Item { Layout.fillHeight: true }
                }
            }
        }
        RowLayout { Layout.fillWidth: true; spacing: 8
            Caption { text: "PROJECT" }
            Label { text: creative.projectPath || "Unsaved"; color: "#aaaaaa"; elide: Text.ElideMiddle; Layout.preferredWidth: 140 }
            MonoButton { text: "Save…"; onClicked: saveDialog.open() }
            MonoButton { text: "Open…"; onClicked: openDialog.open() }
            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 25; color: "#444444" }
            Caption { text: "SESSION" }
            
            MonoButton { text: creative.recording ? "Stop record" : "Record"; onClicked: creative.recording ? creative.stopRecording() : recordDialog.open() }
            MonoButton { text: "Load…"; onClicked: openDialog.open() }
            MonoButton { objectName: "playButton"; text: creative.playing && !creative.paused ? "Pause" : "Play"; enabled: creative.hasPlayback; onClicked: creative.playing ? creative.pause() : creative.play() }
            MonoButton { objectName: "stopButton"; text: "Stop"; enabled: creative.hasPlayback; onClicked: creative.stopReplay() }
            Item { Layout.fillWidth: true }
        }
        RowLayout { Layout.fillWidth: true
            Caption { text: creative.transportLabel }
            Slider { id: seekSlider; objectName: "seekSlider"; enabled: creative.hasPlayback; from: 0; to: Math.max(creative.duration,0.01); value: creative.position; Layout.fillWidth: true; onMoved: creative.seek(value) }
            Label { text: creative.position.toFixed(1) + " / " + creative.duration.toFixed(1) + " s"; color: "#aaaaaa"; font.pixelSize: 10 }
            MonoButton { id: speedButton; objectName: "speedButton"; property var speeds: [0.25,0.5,1,2,3,4]; enabled: creative.hasPlayback
                text: creative.speed + "×"; onClicked: creative.setSpeed(speeds[(speeds.indexOf(creative.speed) + 1) % speeds.length]) }
            MonoButton { objectName: "loopButton"; text: "Loop"; enabled: creative.hasPlayback; checkable: true; checked: creative.loop; onClicked: creative.setLoop(checked) }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#444444" }
        RowLayout { Layout.fillWidth: true
            Caption { text: "PREVIEWS" }
            MonoButton { text: "Open preview +"; onClicked: previewMenu.open()
                Menu { id: previewMenu
                    Repeater { model: root.allPreviews
                        MenuItem { required property string modelData; text: (creative.previewStreams.indexOf(modelData) >= 0 ? "● " : "") + modelData.toUpperCase(); onTriggered: creative.setPreview(modelData,creative.previewStreams.indexOf(modelData) < 0) }
                    }
                }
            }
            Label { text: "‹ › order · ↗ move / resize freely · × close"; color: "#888888"; font.pixelSize: 10 }
            Item { Layout.fillWidth: true }
        }
        ScrollView { Layout.fillWidth: true; Layout.preferredHeight: creative.previewStreams.length ? 155 : 0; visible: creative.previewStreams.length > 0; clip: true
            Row { spacing: 7
                Repeater { model: creative.previewStreams; delegate: PreviewTile { required property string modelData; stream: modelData } }
            }
        }
        RowLayout { Layout.fillWidth: true
            Caption { text: "EVENTS" }
            Label { visible: creative.activity.length === 0; text: "Waiting for a trigger"; color: "#aaaaaa"; font.pixelSize: 11 }
            Repeater { model: creative.activity.slice(0,2)
                Rectangle { required property var modelData; Layout.preferredWidth: 142; Layout.preferredHeight: 23
                    color: "#272727"; border.color: "#929292"
                    Label { anchors.centerIn: parent; text: modelData.name + " · " + modelData.source; color: "#f1f1f1"; font.pixelSize: 10; font.bold: true; elide: Text.ElideRight; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter }
                }
            }
            Item { Layout.fillWidth: true }
            Caption { text: diagnostics.engineSummary }
            Caption { text: "CPU " + creative.cpu.toFixed(0) + "% / core    ·    OSC SEND " + creative.oscSendHz.toFixed(0) + "/s" }
        }
    }
    ProjectInputs {
        id: inputSetup
        onChooseVideo: videoDialog.open()
        onHelpRequested: function(topic) { helpWindow.openTopic(topic) }
    }
}
