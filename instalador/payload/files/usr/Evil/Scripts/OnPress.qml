// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2

Item {
    id: controls
    width: 312
    height: 50
    z: 8
    property bool showRigHold: true
    property bool showIoMeter: false
    property int buttonWidth: 152
    property string mode: ""
    property string hold: ""
    property string pending: ""
    property int pendingSince: 0
    property int requestId: 0

    function request(command) {
        Evil.writeToFile("/tmp/mx5p4_req", Date.now() + " " + command);
    }

    function choose(command, expected) {
        pending = expected;
        pendingSince = requestId;
        request(command);
    }

    function updateState() {
        ++requestId;
        var data = Evil.getTextFromFile("/tmp/mx5p4.txt") || "";
        var onPress = /(?:^|\n)onpress=(off|fs12|all)(?:\r?\n|$)/.exec(data);
        var rigHold = /(?:^|\n)righold=([01])(?:\r?\n|$)/.exec(data);
        if (onPress)
            mode = onPress[1];
        if (rigHold)
            hold = rigHold[1];
        if (pending === "mode:" + mode || pending === "hold:" + hold || requestId - pendingSince > 11)
            pending = "";
    }

    Component.onCompleted: request("view")
    Timer { interval: 250; repeat: true; running: controls.visible; triggeredOnStart: true; onTriggered: controls.updateState() }

    Loader {
        x: -160
        active: controls.showIoMeter
        source: "VnIoMeterButton.qml"
    }

    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        spacing: 8

        Repeater {
            model: controls.showRigHold ? 2 : 1
            Rectangle {
                id: control
                property bool isHold: index === 1
                property bool ready: isHold ? controls.hold !== "" : controls.mode !== ""
                property bool engaged: isHold ? controls.hold === "1" : controls.mode !== "" && controls.mode !== "off"
                property bool waiting: controls.pending.indexOf(isHold ? "hold:" : "mode:") === 0
                width: controls.buttonWidth
                height: 50
                radius: 5
                color: "#2B2D2E"
                border.width: 1
                border.color: engaged ? "#9FD481" : "#4D5051"
                opacity: ready ? 1 : 0.68

                Column {
                    anchors.centerIn: parent
                    width: parent.width - 16
                    spacing: 0
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: control.isHold ? "RIG HOLD" : "ON PRESS"
                        font.family: "Roboto Regular"
                        font.pixelSize: 29
                        minimumPixelSize: 22
                        fontSizeMode: Text.HorizontalFit
                        color: "#F7F7F7"
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: control.waiting || !control.ready ? "…" :
                            control.isHold ? (controls.hold === "1" ? "ON · HYBRID" : "OFF · HYBRID") :
                            controls.mode === "fs12" ? "FS1-2" : controls.mode.toUpperCase()
                        font.family: "Roboto Regular"
                        font.pixelSize: 14
                        font.bold: control.engaged
                        color: control.engaged ? "#9FD481" : "#C3C6C5"
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: parent.ready && controls.pending === ""
                    onClicked: {
                        if (parent.isHold) {
                            var wantOn = controls.hold !== "1";
                            controls.choose(wantOn ? "righold_on" : "righold_off", wantOn ? "hold:1" : "hold:0");
                        } else {
                            var next = controls.mode === "off" ? "fs12" : controls.mode === "fs12" ? "all" : "off";
                            controls.choose("onpress_" + next, "mode:" + next);
                        }
                    }
                }
            }
        }
    }
}
