import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
Window {
    id: help; objectName: "helpWindow"; title: "INPUT HUB — Help / Tutoriel"; width: 1040; height: 800; minimumWidth: 780; minimumHeight: 500; color: "#101010"
    property string topic: "start"
    property var topics: ["start","selection","shaping","cadence","grid","flow","vision","audio","leap","routing","sessions","troubleshooting","all"]
    function openTopic(value) { topic = topics.indexOf(value) >= 0 ? value : "all"; help.show(); help.raise(); help.requestActivate(); helpScroll.contentItem.contentY = 0 }
    ColumnLayout { anchors.fill: parent; anchors.margins: 18; spacing: 10
        RowLayout { Layout.fillWidth: true
            Label { text: "HELP · MODE D’EMPLOI"; font.bold: true; font.pixelSize: 18; color: "#ffffff"; Layout.fillWidth: true }
            PanelButton { text: "Guide complet / navigateur"; onClicked: Qt.openUrlExternally(creative.helpBaseUrl) }
            PanelButton { text: "Fermer"; onClicked: help.close() }
        }
        ComboBox { Layout.fillWidth: true; model: ["Premiers pas","Sélection et listes","Réglages de chaque donnée","Cadence et profils","Grid / zones spatiales","Optical Flow","Analyse vidéo / particularités","Audio","Leap, MIDI, OSC, gamepad","Sorties et Monitor out","Projets et lecture","Dépannage","Guide complet"]
            currentIndex: help.topics.indexOf(help.topic); onActivated: { help.topic = help.topics[currentIndex]; helpScroll.contentItem.contentY = 0 }
        }
        ScrollView { id: helpScroll; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            Text { id: helpText; width: helpScroll.availableWidth - 20; padding: 10; color: "#dddddd"; font.pixelSize: 14; wrapMode: Text.Wrap; textFormat: Text.RichText; baseUrl: creative.helpBaseUrl; text: creative.helpText(help.topic)
                onLinkActivated: function(link) { if(link.indexOf("ihhelp:") === 0) help.openTopic(link.substring(7)); else Qt.openUrlExternally(link) }
            }
        }
    }
}
