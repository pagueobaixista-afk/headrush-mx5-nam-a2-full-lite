// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "VnIoMeterSettings.js" as Setting

Item {
    id: meters
    anchors.fill: parent
    property bool edgePlacement: false
    property bool showMeters: false
    property var channels: []
    readonly property var routingProperty: Evil.getProperty("/Engine/Patch/Chain/Routing")
    readonly property int routing: routingProperty && routingProperty.translator ? routingProperty.translator.index : 0

    function configure() {
        var show = Setting.read(Evil);
        if (show && channels.length === 0) {
            channels = ["/Engine/InputMeter/", "/Engine/OutputMeterL/", "/Engine/OutputMeterR/"].map(
                function (path) { return [Evil.getProperty(path + "Current"), Evil.getProperty(path + "Peak")]; }
            );
        }
        showMeters = show;
        if (!show)
            channels = [];
    }

    function normalized(prop) {
        if (!prop || !prop.translator)
            return 0;
        var value = Number(prop.translator.value);
        return isFinite(value) ? Math.max(0, Math.min(1, value)) : 0;
    }

    function updateLevels() {
        for (var index = 0; index < channels.length; ++index) {
            var display = strips.itemAt(index);
            if (display) {
                display.level = normalized(channels[index][0]);
                display.peak = normalized(channels[index][1]);
            }
        }
    }

    Component.onCompleted: configure()
    Timer {
        interval: 400
        running: meters.visible
        repeat: true
        onTriggered: meters.configure()
    }
    Timer {
        interval: 100
        running: meters.visible && meters.showMeters
        repeat: true
        triggeredOnStart: true
        onTriggered: meters.updateLevels()
    }

    Repeater {
        id: strips
        model: 3
        VnMeterStrip {
            visible: meters.showMeters && meters.channels.length === 3 &&
                     !!meters.channels[index][0] && !!meters.channels[index][0].translator
            // Medidas da arte de fabrica (coordenadas de rigView, 44 px abaixo do topo).
            // Barra = altura (vertical) ou largura (horizontal) do corpo do IN/OUT,
            // logo depois do anel branco do IN e logo antes do anel branco do OUT.
            readonly property var g: meters.routing === 1 ?
                [[9, 63, 91, 12], [696, 270, 78, 8], [696, 280, 78, 8]] :
                meters.routing === 2 ?
                [[67, 129, 12, 95], [696, 270, 78, 8], [696, 280, 78, 8]] :
                [[67, 42, 12, 95], [715, 213, 8, 95], [725, 213, 8, 95]]
            horizontal: g[index][2] > g[index][3]
            x: g[index][0]
            y: g[index][1]
            width: g[index][2]
            height: g[index][3]
        }
    }
}
