import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root
    property string summaryText: "TM: --"

    preferredRepresentation: compactRepresentation

    Plasma5Support.DataSource {
        id: executable
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName, data) {
            const out = (data["stdout"] || "").trim();
            if (out.length > 0) {
                root.summaryText = out;
            } else {
                root.summaryText = "TM: offline";
            }
            disconnectSource(sourceName);
        }
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            executable.connectSource(
                "qdbus6 org.trafficmonitor.Daemon /org/trafficmonitor/Daemon org.trafficmonitor.Daemon.GetSummary"
            );
        }
    }

    compactRepresentation: RowLayout {
        spacing: 4
        PlasmaComponents.Label {
            text: root.summaryText
            verticalAlignment: Text.AlignVCenter
        }
    }
}
