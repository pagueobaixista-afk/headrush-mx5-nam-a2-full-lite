// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2

Rectangle {
    id: strip
    property real level: 0
    property real peak: 0
    property bool horizontal: false
    readonly property int segments: 10
    color: "#171819"
    radius: 1

    Grid {
        anchors.fill: parent
        anchors.margins: 1
        columns: strip.horizontal ? strip.segments : 1
        spacing: 1
        Repeater {
            model: strip.segments
            Rectangle {
                property int step: strip.horizontal ? index + 1 : strip.segments - index
                width: strip.horizontal ? (strip.width - strip.segments - 1) / strip.segments : strip.width - 2
                height: strip.horizontal ? strip.height - 2 : (strip.height - strip.segments - 1) / strip.segments
                color: strip.level > (step - 1) / strip.segments ? "#82C261" :
                    strip.peak > 0 && Math.ceil(strip.peak * strip.segments) === step ? "#FFBB4A" : "#3E4141"
            }
        }
    }
}
