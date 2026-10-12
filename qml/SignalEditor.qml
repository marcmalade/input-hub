import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import InputHub.Diagnostics
Window {
    id: editor; objectName: "signalEditor"; title: "INPUT HUB — This data · " + (creative.selected.friendlyName || creative.selectedPath); width: 800; height: 810; minimumWidth: 650; minimumHeight: 560; color: "#101010"
    signal helpRequested(string topic)
    property string editingPath: ""
    property bool wasAutoLearning: false
    function syncRange() { editingPath = creative.selectedPath; minimum.text = String(creative.selected.rangeMin === undefined ? 0 : creative.selected.rangeMin); maximum.text = String(creative.selected.rangeMax === undefined ? 1 : creative.selected.rangeMax) }
    function openData(path) { creative.selectSignal(path); syncRange(); editor.show(); editor.raise(); editor.requestActivate() }
    Connections { target: creative; function onChanged() { if(editor.editingPath !== creative.selectedPath || (editor.wasAutoLearning && !creative.selected.autoLearning)) editor.syncRange(); editor.wasAutoLearning = creative.selected.autoLearning === true; transfer.requestPaint() } }
    component Hint: Label { color: "#aaaaaa"; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
    ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 10
        RowLayout { Label { text: "THIS DATA · INDIVIDUAL CONTROLS"; color: "#ffffff"; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true }
            PanelButton { text: "Help"; onClicked: editor.helpRequested("shaping") }
            PanelButton { text: "Close"; onClicked: editor.close() }
        }
        Label { text: creative.selected.friendlyName || creative.selectedPath; color: "#ffffff"; font.pixelSize: 19; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
        Hint { text: creative.selectedPath + "\nThese settings belong to this data and apply to all its OSC / MIDI routes. Saved with the project." }
        ScrollView { id: controlsScroll; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            ColumnLayout { width: controlsScroll.availableWidth - 10; spacing: 10
                enabled: creative.selected.scalar === true
                RowLayout { Layout.fillWidth: true
                    PanelButton { objectName: "editorAutoButton"; text: creative.selected.autoLearning ? "Auto ● learning · click to keep" : "Auto · learn highest"; checked: creative.selected.autoLearning === true; enabled: creative.selected.autoEligible === true; onClicked: creative.toggleAutoHighest() }
                    Hint { text: "Highest value: " + Number(creative.selected.highestValue || 0).toPrecision(5) }
                }
                Hint { text: creative.selected.autoLearning ? "Listening · peak " + Number(creative.selected.autoPeak || 0).toPrecision(5) + " · " + (creative.selected.autoSamples || 0) + " samples. Click Auto again when your sequence is complete." : "Click Auto, perform your sequence, then click Auto again. Every accepted numeric sample is measured, including brief peaks between screen updates. Signed data learns the largest absolute amplitude." }
                RowLayout { Layout.fillWidth: true
                    PanelButton { objectName: "editorNormalizeButton"; text: "Normalize observed range"; onClicked: { creative.normalizeSignal(); editor.syncRange() } }
                    PanelButton { text: creative.selected.normalize ? "Normalization ON" : "Normalization OFF"; onClicked: creative.setNormalize(!creative.selected.normalize) }
                    PanelButton { text: "Learn range · 3 s"; onClicked: creative.learnRange() }
                }
                RowLayout { Layout.fillWidth: true
                    Hint { text: "Input minimum"; Layout.preferredWidth: 105; Layout.fillWidth: false }
                    PanelEntry { id: minimum; objectName: "editorRangeMin"; Layout.fillWidth: true; placeholderText: "Minimum" }
                    Hint { text: "maximum"; Layout.preferredWidth: 70; Layout.fillWidth: false }
                    PanelEntry { id: maximum; objectName: "editorRangeMax"; Layout.fillWidth: true; placeholderText: "Maximum" }
                    PanelButton { objectName: "editorSetRange"; text: "Apply range"; enabled: Number.isFinite(Number(minimum.text)) && Number.isFinite(Number(maximum.text)) && Number(maximum.text) > Number(minimum.text); onClicked: creative.setRange(Number(minimum.text),Number(maximum.text)) }
                }
                RowLayout { Hint { text: "Output range"; Layout.fillWidth: false; Layout.preferredWidth: 110 }
                    PanelButton { text: "0 … 1"; checked: !creative.selected.signed; onClicked: creative.setSignedRange(false) }
                    PanelButton { text: "−1 … +1"; checked: creative.selected.signed === true; onClicked: creative.setSignedRange(true) }
                    PanelButton { text: creative.selected.invert ? "Invert ON" : "Invert OFF"; checked: creative.selected.invert === true; onClicked: creative.setInvert(!creative.selected.invert) }
                }
                Hint { text: "1 · Gain and response curve. Values remain bounded to the chosen output range." }
                RowLayout { Hint { text: "Gain"; Layout.fillWidth: false; Layout.preferredWidth: 105 }
                    Slider { objectName: "gainSlider"; from: 0; to: 4; value: creative.selected.gain === undefined ? 1 : creative.selected.gain; Layout.fillWidth: true; enabled: !creative.selected.event; onMoved: creative.setGain(value) }
                    Hint { text: Number(creative.selected.gain || 0).toFixed(2) + "×"; Layout.fillWidth: false; Layout.preferredWidth: 55 }
                }
                RowLayout { Hint { text: "Curve exponent"; Layout.fillWidth: false; Layout.preferredWidth: 105 }
                    Slider { objectName: "curveSlider"; from: .25; to: 4; value: creative.selected.curve || 1; Layout.fillWidth: true; enabled: !creative.selected.event; onMoved: creative.setCurve(value) }
                    Hint { text: Number(creative.selected.curve || 1).toFixed(2); Layout.fillWidth: false; Layout.preferredWidth: 55 }
                    PanelButton { text: "Linear"; onClicked: creative.setCurve(1) }
                }
                Hint { text: "< 1: amplify small values · 1: linear · > 1: keep small values lower and emphasize strong gestures. Signed curves preserve the sign." }
                Canvas { id: transfer; objectName: "transferCurve"; Layout.fillWidth: true; Layout.preferredHeight: 140
                    onPaint: { var ctx = getContext("2d"); ctx.fillStyle = "#181818"; ctx.fillRect(0,0,width,height); ctx.strokeStyle = "#414141"; ctx.lineWidth = 1;
                        for(var k=0;k<=4;k++) { ctx.beginPath(); ctx.moveTo(k*width/4,0); ctx.lineTo(k*width/4,height); ctx.stroke(); ctx.beginPath(); ctx.moveTo(0,k*height/4); ctx.lineTo(width,k*height/4); ctx.stroke() }
                        var low=creative.selected.signed ? -1 : 0; ctx.strokeStyle = "#eeeeee"; ctx.lineWidth = 2; ctx.beginPath();
                        for(var i=0;i<=160;i++) { var input=low+(1-low)*i/160; var v=Math.max(low,Math.min(1,input*(creative.selected.gain === undefined ? 1 : creative.selected.gain))); v=Math.sign(v)*Math.pow(Math.abs(v),creative.selected.curve || 1); if(creative.selected.invert) v=low+1-v; if(creative.selected.gate && Math.abs(v)<creative.selected.gateThreshold) v=0; var py=height-(v-low)/(1-low)*height; if(i===0)ctx.moveTo(0,py);else ctx.lineTo(i*width/160,py) } ctx.stroke();
                    }
                }
                Hint { text: "Horizontal: normalized input · vertical: shaped output. This curve excludes temporal smoothing." }
                RowLayout { Hint { text: "2 · Smooth"; Layout.fillWidth: false; Layout.preferredWidth: 105 }
                    Slider { objectName: "editorSmoothSlider"; from: 0; to: 2; value: creative.selected.smooth || 0; Layout.fillWidth: true; enabled: !creative.selected.event; onMoved: creative.setSmooth(value) }
                    Hint { text: Number(creative.selected.smooth || 0).toFixed(2) + " s"; Layout.fillWidth: false; Layout.preferredWidth: 55 }
                }
                RowLayout { PanelButton { objectName: "gateButton"; text: creative.selected.gate ? "3 · Noise gate ON" : "3 · Noise gate OFF"; checked: creative.selected.gate === true; enabled: !creative.selected.event; onClicked: creative.setGate(!creative.selected.gate,creative.selected.gateThreshold) }
                    Slider { objectName: "gateSlider"; from: 0; to: 1; value: creative.selected.gateThreshold === undefined ? .05 : creative.selected.gateThreshold; Layout.fillWidth: true; enabled: !creative.selected.event; onMoved: creative.setGate(creative.selected.gate,value) }
                    Hint { text: Number(creative.selected.gateThreshold || 0).toFixed(2); Layout.fillWidth: false; Layout.preferredWidth: 55 }
                }
                Hint { text: "Gate: values whose absolute output is below this threshold become a valid zero. It does not stop the OSC route or invent events." }
                RowLayout { Label { text: "OUT " + (creative.selected.outputValue === undefined ? "—" : Number(creative.selected.outputValue).toFixed(3)) + (creative.selected.outputHeld ? " · HELD" : ""); color: "#ffffff"; font.pixelSize: 21; font.bold: true; Layout.fillWidth: true }
                    PanelButton { text: "Reset this data"; onClicked: { creative.resetShaping(); editor.syncRange() } }
                }
                HistoryTrace { Layout.fillWidth: true; Layout.preferredHeight: 50; samples: creative.selected.history || [] }
            }
        }
        Hint { visible: !creative.selected.scalar; text: "Choose a numeric data channel. Vector/text values need a numeric component before shaping." }
        Hint { visible: creative.selected.event === true; text: "Event timing is preserved. Gain, curve, smoothing and gate are disabled for events." }
    }
}
