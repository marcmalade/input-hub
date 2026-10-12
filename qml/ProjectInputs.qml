import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Popup {
    id: setup; objectName: "inputSetup"; parent: Overlay.overlay; anchors.centerIn: parent
    width: Math.min(parent.width - 40,940); height: Math.min(parent.height - 40,780); modal: true; focus: true; padding: 18
    signal chooseVideo(); signal helpRequested(string topic)
    property int tab: 0
    function source(id) { return diagnostics.sources.find(function(s){ return s.id === id }) || {running:false,connected:false,hz:0,error:"Unavailable"} }
    function familyOn(ids) { return ids.every(function(id){ return source(id).running }) }
    function use(ids,on) { ids.forEach(function(id){ creative.setSourceEnabled(id,on) }) }
    component Hint: Label { color: "#aaaaaa"; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
    background: Rectangle { color: "#111111"; border.color: "#777777" }
    ColumnLayout { anchors.fill: parent; spacing: 12
        RowLayout { Layout.fillWidth: true
            Label { text: "PROJECT INPUTS"; color: "#ffffff"; font.pixelSize: 21; font.bold: true; Layout.fillWidth: true }
            PanelButton { text: "Help"; onClicked: setup.helpRequested(tab===1 ? "cadence" : "selection") }
            PanelButton { text: "All inputs OFF"; onClicked: creative.stopAllSources() }
            PanelButton { objectName: "inputsDone"; text: "Done"; onClicked: setup.close() }
        }
        RowLayout { Layout.fillWidth: true
            Repeater { model: ["1 · Inputs","2 · Video analysis","3 · Data & outputs"]
                PanelButton { required property string modelData; required property int index; objectName: "setupTab" + index; text: modelData; checked: setup.tab===index; Layout.fillWidth: true; onClicked: setup.tab=index }
            }
        }
        ScrollView { id: settingsScroll; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            ColumnLayout { width: settingsScroll.availableWidth - 10; spacing: 12
                ColumnLayout { visible: setup.tab===0; Layout.fillWidth: true; spacing: 12
                    Hint { text: "Choose the inputs this project uses. Audio, Video and Leap buttons enable both acquisition and analysis. Save the project to keep these choices." }
                    GridLayout { columns: 2; Layout.fillWidth: true; columnSpacing: 10; rowSpacing: 10
                        Repeater { model: [
                            {label:"Audio in",ids:["microphone","audio_analysis"],hint:"Microphone / interface → peak, RMS, spectrum"},
                            {label:"Video / Camera in",ids:["camera","video_analysis"],hint:"Webcam or file → motion, color, spatial zones"},
                            {label:"Leap Motion in",ids:["orion","leap_analysis"],hint:"Controller → HAND A/B, pinch, position"},
                            {label:"MIDI / CC in",ids:["midi"],hint:"Notes, CC, pitch bend and other MIDI controls"},
                            {label:"OSC in",ids:["udp"],hint:"Discover incoming paths dynamically"},
                            {label:"Gamepad in",ids:["gamepad"],hint:"Connected gamepad axes and buttons"}]
                            Rectangle { required property var modelData; Layout.fillWidth: true; Layout.preferredHeight: 100; color: "#1a1a1a"; border.color: "#444444"
                                ColumnLayout { anchors.fill: parent; anchors.margins: 10; spacing: 4
                                    RowLayout { Label { text: modelData.label; color: "#ffffff"; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                                        PanelButton { objectName: "family_" + modelData.ids[0]; text: setup.familyOn(modelData.ids) ? "ON" : "OFF"; checked: setup.familyOn(modelData.ids); onClicked: setup.use(modelData.ids,!setup.familyOn(modelData.ids)) }
                                    }
                                    Hint { text: modelData.hint; font.pixelSize: 11 }
                                    Hint { text: modelData.ids.map(function(id){ var s=setup.source(id); return id+": "+(s.running ? s.connected ? s.hz.toFixed(1)+" Hz" : "waiting" : "off") }).join(" · "); font.pixelSize: 10 }
                                }
                            }
                        }
                    }
                    RowLayout { Layout.fillWidth: true
                        PanelButton { text: "Load video / image…"; onClicked: setup.chooseVideo() }
                        Hint { text: "Video: MP4 / MKV / MOV / AVI, with playback controls. Image: PNG / JPG / BMP, static brightness / color / Grid. Both enable Video in + analysis." }
                    }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 125; color: "#1a1a1a"; border.color: "#444444"
                        ColumnLayout { anchors.fill: parent; anchors.margins: 10; spacing: 5
                            RowLayout { Label { text: "Leap IR cameras · A / B"; color: "#ffffff"; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                                PanelButton { objectName: "leapIrButton"; text: creative.leapIrEnabled ? "ON" : "OFF"; checked: creative.leapIrEnabled; onClicked: creative.setLeapIrEnabled(!creative.leapIrEnabled) }
                            }
                            Hint { text: "Optional Orion package. Two monochrome infrared images → motion, brightness, Grid and persistence. IR A/B are camera slots, separate from HAND A/B; native lens distortion is preserved." }
                            RowLayout {
                                PanelButton { objectName: "irMotionSelect"; text: "Select IR motion A + B"; onClicked: { creative.setLeapIrEnabled(true); ["a","b"].forEach(function(side){ creative.checkData("/ih/v1/source/leap/orion/infrared/"+side+"/motion/energy",true) }) } }
                                PanelButton { text: "Open IR images"; onClicked: { creative.setLeapIrEnabled(true); creative.setPreview("leap_ir_a",true); creative.setPreview("leap_ir_b",true) } }
                            }
                        }
                    }
                    RowLayout { Layout.fillWidth: true
                        Hint { text: "Webcam format"; Layout.fillWidth: false; Layout.preferredWidth: 125 }
                        ComboBox { Layout.fillWidth: true; model: creative.cameraModes; textRole: "label"; onActivated: { var mode=model[currentIndex]; creative.setCameraMode(mode.width,mode.height,mode.fps) } }
                    }
                    Hint { text: "Choosing a webcam format returns from video-file mode to the webcam. Automatic uses the input's cadence; no forced FPS conversion." }
                    PanelButton { text: extraSources.visible ? "Hide individual adapters" : "Individual adapters / test generators…"; onClicked: extraSources.visible=!extraSources.visible }
                    ColumnLayout { id: extraSources; visible: false; Layout.fillWidth: true
                        Repeater { model: diagnostics.sources
                            RowLayout { required property var modelData; Layout.fillWidth: true
                                Hint { text: modelData.label; Layout.fillWidth: true }
                                PanelButton { text: modelData.running ? "ON" : "OFF"; checked: modelData.running; onClicked: creative.setSourceEnabled(modelData.id,!modelData.running) }
                            }
                        }
                    }
                }
                ColumnLayout { visible: setup.tab===1; Layout.fillWidth: true; spacing: 12
                    Label { text: "Input cadence and analysis cost"; color: "#ffffff"; font.pixelSize: 17; font.bold: true }
                    Hint { text: "Acquisition keeps the frames and timestamps supplied by the webcam / file. Profiles choose the smaller image used for analysis, plus Leap / Face budgets. They do not set camera FPS." }
                    RowLayout { Layout.fillWidth: true
                        Repeater { model: ["ECO · 160×90","BALANCED · 240×135","FULL · 320×180"]
                            PanelButton { required property string modelData; required property int index; objectName: "profileButton"+index; text: modelData; checked: perception.profile===index; Layout.fillWidth: true; onClicked: perception.profile=index }
                        }
                    }
                    Hint { text: "ECO: least CPU, coarser spatial detail. BALANCED: usual starting point. FULL: finer cells / small movement, more work. A smaller image may be enough even with a high-FPS input." }
                    PanelButton { objectName: "followInputButton"; text: perception.followInput ? "Cadence · follow input frames" : "Cadence · analysis budget ceiling"; checked: perception.followInput; onClicked: perception.followInput=!perception.followInput }
                    Hint { text: perception.followInput ? "Default: analyze fresh available frames at their source times. If processing falls behind, the newest frame wins; acquisition is never blocked." : "Optional CPU limit: analyze at most " + [15,25,30][perception.profile] + " Hz. A slower input remains slower. This does not resample or speed up acquisition." }
                    Label { text: creative.analysisSummary; color: "#eeeeee"; font.pixelSize: 13; Layout.fillWidth: true; wrapMode: Text.Wrap }
                    Label { text: "Image orientation"; color: "#ffffff"; font.pixelSize: 17; font.bold: true }
                    Repeater { model: [{key:"camera",label:"Video / Webcam / Image"},{key:"leap_ir_a",label:"Leap IR A"},{key:"leap_ir_b",label:"Leap IR B"}]
                        RowLayout { required property var modelData; Layout.fillWidth: true
                            Hint { text: modelData.label; Layout.fillWidth: false; Layout.preferredWidth: 190 }
                            PanelButton { objectName: "flipH_"+modelData.key; text: "Flip horizontal"; checked: (perception.imageFlips[modelData.key] || {}).horizontal === true; onClicked: { var f=perception.imageFlips[modelData.key]; perception.setImageFlip(modelData.key,!f.horizontal,f.vertical) } }
                            PanelButton { objectName: "flipV_"+modelData.key; text: "Flip vertical"; checked: (perception.imageFlips[modelData.key] || {}).vertical === true; onClicked: { var f=perception.imageFlips[modelData.key]; perception.setImageFlip(modelData.key,f.horizontal,!f.vertical) } }
                        }
                    }
                    Hint { text: "Applies to preview and analysis: positions, Grid and Flow follow the flipped image. Original pixels and timestamps remain intact. A camera flip clears its background calibration; learn the background again if used." }
                    RowLayout { Hint { text: "Persistence decay"; Layout.fillWidth: false; Layout.preferredWidth: 160 }
                        Slider { objectName: "persistenceSlider"; Layout.fillWidth: true; from: .05; to: 10; value: perception.persistenceSeconds; onMoved: perception.persistenceSeconds=value }
                        PanelEntry { objectName: "persistenceEntry"; Layout.preferredWidth: 80; text: Number(perception.persistenceSeconds).toFixed(2); onEditingFinished: { var seconds=Number(text); if(Number.isFinite(seconds) && seconds>=.05 && seconds<=10) perception.persistenceSeconds=seconds; text=Qt.binding(function(){return Number(perception.persistenceSeconds).toFixed(2)}) } }
                        Hint { text: "s"; Layout.fillWidth: false }
                    }
                    Hint { text: "0.05–10 s, for Camera and IR trails. Exponential decay: after this duration about 37% remains; there is no abrupt cutoff. Changes affect the next fresh frame without clearing the current trail. Output hold / smoothing are separate controls." }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#444444" }
                    RowLayout { Label { text: "Grid · spatial zones"; color: "#ffffff"; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true }
                        PanelButton { text: "Explain Grid"; onClicked: setup.helpRequested("grid") }
                    }
                    Hint { text: "Grid divides the image into cells. Each cell can report its own movement energy, presence, persistence, brightness or color. Useful for different areas of an installation. It does not detect people." }
                    RowLayout { ComboBox { model:["3×3 · 9 cells","4×4 · 16 cells","8×4 · 32 cells"]; currentIndex: perception.gridColumns===3 ? 0 : perception.gridColumns===4 ? 1 : 2; onActivated: { ["/ih/v1/source/video/camera/grid/","/ih/v1/source/leap/orion/infrared/a/grid/","/ih/v1/source/leap/orion/infrared/b/grid/"].forEach(function(prefix){creative.checkGroup(prefix,false)}); perception.setGrid([3,4,8][currentIndex],[3,4,4][currentIndex]) } }
                        PanelButton { text: "Select cell energies"; onClicked: { perception.detailedData=true; creative.checkGroup("/ih/v1/source/video/camera/grid/",true) } }
                        PanelButton { text: "Clear cells"; onClicked: creative.checkGroup("/ih/v1/source/video/camera/grid/",false) }
                    }
                    RowLayout { PanelButton { text: perception.detailedData ? "Grid / Blobs allowed" : "Grid / Blobs disabled"; checked: perception.detailedData; onClicked: perception.detailedData=!perception.detailedData }
                        PanelButton { text: "Learn background"; onClicked: creative.calibrate("camera") }
                    }
                    Hint { text: "Grid / Blobs permission only allows these analyses: cells and blobs are computed when selected or needed by an open preview. Changing the grid clears cell selection and pauses its routes; reselect the cells you need." }
                    RowLayout { Label { text: "Optional vision"; color: "#ffffff"; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true }
                        PanelButton { text: "Explain Optical Flow"; onClicked: setup.helpRequested("flow") }
                    }
                    RowLayout { PanelButton { text: perception.flowEnabled ? "Optical Flow allowed" : "Optical Flow OFF"; checked: perception.flowEnabled; onClicked: perception.flowEnabled=!perception.flowEnabled }
                        PanelButton { text: "Select Flow X / Y"; onClicked: { perception.flowEnabled=true; creative.checkData("/ih/v1/source/video/camera/flow/x",true); creative.checkData("/ih/v1/source/video/camera/flow/y",true) } }
                        PanelButton { text: perception.faceEnabled ? "Face allowed" : "Face OFF"; checked: perception.faceEnabled; onClicked: { perception.faceEnabled=!perception.faceEnabled; creative.setSourceEnabled("face_analysis",perception.faceEnabled) } }
                    }
                    Hint { text: "Optical Flow estimates image-motion direction from textured patches. Face measures landmarks / geometry, not identity or emotion. Both cost extra CPU and still need a selected data channel or open preview." }
                }
                ColumnLayout { visible: setup.tab===2; Layout.fillWidth: true; spacing: 12
                    Label { text: "Choose data, then control each channel"; color: "#ffffff"; font.pixelSize: 17; font.bold: true }
                    Hint { text: "The checkboxes in Signals define retained data. Unchecking pauses that data's existing OSC / MIDI routes. Show all data to choose more; hide unselected data to keep Creative and monitors short." }
                    RowLayout { PanelButton { objectName: "setupDataView"; text: creative.dataFolded ? "Showing selected data only" : "Showing full catalogue"; checked: creative.dataFolded; onClicked: creative.dataFolded=!creative.dataFolded }
                        PanelButton { text: "Clear selected data"; onClicked: creative.checkGroup("/ih/v1/",false) }
                    }
                    PanelButton { text: creative.selective ? "Analyze / publish only needed data · ON" : "Analyze / publish all data"; checked: creative.selective; onClicked: creative.selective=!creative.selective }
                    Hint { text: "Recommended ON: checked data, enabled routes and open previews determine the work performed. Showing the catalogue does not force full analysis. Learn temporarily listens for new OSC / MIDI controls." }
                    Label { text: creative.checkedPaths.length + " data selected · click a data or its Edit button for individual range / Normalize / curve / gain / smooth / gate."; color: "#dddddd"; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#444444" }
                    RowLayout { Hint { text: "Preview refresh"; Layout.fillWidth: false; Layout.preferredWidth: 140 }
                        Repeater { model:[5,15,30]; PanelButton { required property int modelData; text:modelData+" FPS"; checked:creative.previewFps===modelData; onClicked:creative.previewFps=modelData } }
                    }
                    Hint { text: "Only refreshes preview images. Signal observation is 10 Hz; acquisition and event timestamps stay independent. Close unnecessary previews to save image-processing work." }
                    RowLayout { Hint { text: "Continuous OSC ceiling"; Layout.fillWidth: false; Layout.preferredWidth: 165 }
                        Repeater { model:[10,20,30,60]; PanelButton { required property int modelData; text:modelData+" Hz"; checked:creative.outputHz===modelData; onClicked:creative.outputHz=modelData } }
                    }
                    Hint { text: "Maximum for changing continuous controls. Unchanged / held values use reminders up to 1 Hz. Discrete events keep their original timestamps and bypass this continuous-control ceiling." }
                }
            }
        }
        Hint { text: "All choices are stored by Save in the .ihub project. Data outputs (OSC / MIDI) and media previews (images / Spout) are separate." }
    }
}
