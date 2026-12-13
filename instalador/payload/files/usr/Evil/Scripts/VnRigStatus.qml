// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "VnRigStatusSettings.js" as Setting

Item {
    id: status

    readonly property var pedal: Evil.getProperty("/Engine/GlobalPedalCtrl/PedalAssignment")
    readonly property var tempo: Evil.getProperty("/Engine/TempoCtrl/Tempo")
    readonly property var pedalState: pedal && pedal.translator ? pedal.translator.state : undefined
    readonly property real bpm: tempo && tempo.translator ? Number(tempo.translator.unnormalized) : 0
    readonly property bool hasTempo: isFinite(bpm) && bpm > 0
    property bool beat: false
    property string mode: Setting.read(Evil)
    readonly property bool showStatus: mode !== "off"
    readonly property bool canTap: mode === "tap" && !!(tempo && tempo.translator)
    property double lastTap: 0
    property var intervals: []

    onHasTempoChanged: if (!hasTempo) status.beat = false
    onModeChanged: resetTaps()
    onVisibleChanged: {
        resetTaps();
        if (visible)
            mode = Setting.read(Evil);
    }

    function resetTaps() {
        lastTap = 0;
        intervals = [];
    }

    function tap(now) {
        if (!canTap)
            return;
        var gap = now - lastTap;
        if (!lastTap || gap > 2000 || gap < 0) {
            intervals = [];
        } else {
            if (gap < 250)
                return;
            var recent = intervals.concat([gap]).slice(-4);
            intervals = recent;
            var total = recent.reduce(function (sum, interval) { return sum + interval; }, 0);
            tempo.translator.unnormalized = Math.round(60000 * recent.length / total);
        }
        lastTap = now;
        if (pulseTimer.running)
            pulseTimer.restart();
        beat = true;
        beatOff.restart();
    }

    Timer {
        running: status.visible
        repeat: true
        interval: 250
        onTriggered: status.mode = Setting.read(Evil)
    }

    Timer {
        id: pulseTimer
        running: status.visible && status.showStatus && status.hasTempo
        repeat: true
        interval: status.hasTempo ? Math.round(60000 / status.bpm) : 1000
        onTriggered: {
            status.beat = true;
            beatOff.restart();
        }
    }

    Timer {
        id: beatOff
        interval: 85
        onTriggered: status.beat = false
    }

    Rectangle {
        anchors.fill: parent
        visible: status.showStatus
        color: "#202020"
        radius: 4

        Text {
            x: 27
            y: 1
            width: 29
            height: 12
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            text: "EXP"
            color: "#D2D6D2"
            font.pixelSize: 10
            font.bold: true
        }

        Text {
            x: 56
            y: -3
            width: 35
            height: 34
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: status.pedalState === true ? "B" : status.pedalState === false ? "A" : "–"
            // A amarelo, B vermelho: da para ver de longe qual pedal esta ativo
            color: status.pedalState === true ? "#FF3B30" : "#FFBF24"
            font.pixelSize: 36
            font.bold: true
        }

        Text {
            x: 3
            y: 12
            width: 53
            height: 29
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            text: status.hasTempo ? String(Math.round(status.bpm)) : "–"
            color: "#FFFFFF"
            font.pixelSize: 27
            font.bold: true
        }

        Text {
            x: 58
            y: 28
            width: 28
            height: 12
            verticalAlignment: Text.AlignVCenter
            text: "BPM"
            color: "#D2D6D2"
            font.pixelSize: 10
            font.bold: true
        }

        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 3
            anchors.top: parent.top
            anchors.topMargin: 3
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 3
            width: 10
            radius: 3
            color: status.beat ? "#44F511" : "#505650"
            visible: status.hasTempo
        }

        MouseArea {
            anchors.fill: parent
            enabled: status.canTap
            onClicked: status.tap(Date.now())
        }
    }
}
