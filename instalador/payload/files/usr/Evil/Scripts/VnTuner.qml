// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Afinador LOW (camada sobre Pages/Tuner.qml): le /tmp/mx5_tuner.txt (libtunerlow, metodo McLeod) e desenha nota + oitava + medidor.
// Chave BASS (antes LOW) no canto: guarda em /media/az01-internal/Evil/mx5mod_tuner_low ("1" liga, "0" desliga; padrao liga).
// [v11 publica] chave ON PRESS retirada desta tela (ON PRESS e RIG HOLD ficam so na tela IN).
import QtQuick 2.2

Item {
    id: vt
    anchors.fill: parent
    readonly property string cfg: "/media/az01-internal/Evil/mx5mod_tuner_low"
    property bool low: (Evil.getTextFromFile(cfg) || "1").charAt(0) !== "0"
    property bool tem: false
    property string nota: ""
    property int oit: 0
    property real cents: 0
    property var refProp: Evil.getProperty("/Engine/FFTCtrl/TunerRef")
    property int liga: 0

    function le() {
        var t = Evil.getTextFromFile("/tmp/mx5_tuner.txt") || "";
        var ok = /ok=1/.test(t), m = /nota=(\S+) oit=(-?\d+) cents=([-+]?[\d.]+)/.exec(t);
        if (ok && m) { vt.nota = m[1]; vt.oit = parseInt(m[2]); vt.cents = parseFloat(m[3]); vt.tem = true; }
        else vt.tem = false;
    }
    Timer {
        interval: 50; repeat: true; running: vt.low && vt.visible
        onTriggered: {
            vt.le();
            if (++vt.liga % 10 == 1) {
                Evil.writeToFile("/tmp/mx5_tuner_on", "1");
                var r = vt.refProp && vt.refProp.translator ? vt.refProp.translator.unnormalized : 440;
                Evil.writeToFile("/tmp/mx5_tuner_ref", "" + r);
            }
        }
    }

    // cobre a nota e o medidor de fabrica (so com LOW ligado)
    Rectangle {
        visible: vt.low
        x: 0; y: 0; width: 800; height: 252; color: "#121314"
        MouseArea { anchors.fill: parent }

        Text { x: 12; y: 102; font.pixelSize: 21; color: "#FCD73F"; text: "-50" }
        Text { x: 748; y: 102; font.pixelSize: 21; color: "#FCD73F"; text: "+50" }

        Row {
            id: nt
            anchors.horizontalCenter: parent.horizontalCenter; y: 0; height: 100
            visible: vt.tem
            Text { text: vt.nota; font.pixelSize: 96; color: Math.abs(vt.cents) < 3 ? "#44F511" : "#FFFFFF"; anchors.bottom: parent.bottom }
            Text { text: "" + vt.oit; font.pixelSize: 36; color: "#9a9a9a"; anchors.bottom: parent.bottom; anchors.bottomMargin: 10 }
        }
        Text {
            visible: vt.tem
            anchors.left: nt.right; anchors.leftMargin: 26; y: 52
            font.pixelSize: 26; color: Math.abs(vt.cents) < 3 ? "#44F511" : "#FCD73F"
            text: (vt.cents >= 0 ? "+" : "") + vt.cents.toFixed(1) + " c"
        }
        Item { visible: vt.tem && Math.abs(vt.cents) < 3; x: 300; y: 102; width: 40; height: 30; clip: true
            Rectangle { x: -21; y: 0; width: 30; height: 30; rotation: 45; color: "#44F511" } }
        Item { visible: vt.tem && Math.abs(vt.cents) < 3; x: 460; y: 102; width: 40; height: 30; clip: true
            Rectangle { x: 31; y: 0; width: 30; height: 30; rotation: 45; color: "#44F511" } }

        Row {
            x: 15; y: 134; spacing: 8
            Repeater {
                model: 21
                Rectangle {
                    property int alvo: Math.max(0, Math.min(20, 10 + Math.round(vt.cents / 5)))
                    property bool aceso: vt.tem && index === alvo
                    width: 29; height: index === 10 ? 116 : 106; y: index === 10 ? -10 : 0; radius: 2
                    color: !aceso ? (index === 10 ? "#2b2c2e" : "#1f2022")
                         : (Math.abs(vt.cents) < 3 ? "#44F511" : (Math.abs(vt.cents) < 15 ? "#FCD73F" : "#FF4A3D"))
                }
            }
        }
    }

    // chave BASS / NORMAL
    Rectangle {
        x: 688; y: 4; width: 104; height: 40; radius: 4
        color: vt.low ? "#44F511" : "#3B3B3D"
        Text { anchors.centerIn: parent; text: vt.low ? "BASS" : "NORMAL"; font.pixelSize: 20; font.bold: true; color: vt.low ? "#000000" : "#FFFFFF" }
        MouseArea {
            anchors.fill: parent
            onClicked: { vt.low = !vt.low; Evil.writeToFile(vt.cfg, vt.low ? "1" : "0"); if (!vt.low) Evil.writeToFile("/tmp/mx5_tuner_on", "0"); }
        }
    }
}
