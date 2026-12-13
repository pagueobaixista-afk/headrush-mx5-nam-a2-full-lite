// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2

Rectangle {
    id: button
    width: 144
    height: 50
    radius: 5
    property string title
    property string stateText
    property bool engaged: false
    property bool ready: true
    property color accent: "#9FD481"
    signal activated()

    color: hit.pressed ? "#353934" : "#2B2D2E"
    border.width: 1
    border.color: engaged ? accent : "#4D5051"
    opacity: ready ? 1 : 0.72

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        y: 1
        height: 30
        text: button.title
        color: "#F7F7F7"
        font.family: "Roboto Regular"
        font.pixelSize: 29
        minimumPixelSize: 22
        fontSizeMode: Text.HorizontalFit
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 29
        height: 17
        text: button.stateText
        color: button.engaged ? button.accent : "#C3C6C5"
        font.family: "Roboto Regular"
        font.pixelSize: 14
        font.bold: button.engaged
        verticalAlignment: Text.AlignVCenter
    }

    MouseArea {
        id: hit
        anchors.fill: parent
        enabled: button.ready
        onClicked: button.activated()
    }
}
