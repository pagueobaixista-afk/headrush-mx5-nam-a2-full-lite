// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// v9.4: aba STARCZ no Model Selector (acima de Amp). Toque abre/fecha a lista dos pedais do mod;
// cada item usa o atalho do ListSelectorPanel (p.namGo: procura o bloco nativo nas categorias e abre a lista dele).
// v9.6: a aba passa a se chamar BASS; o NAM A2 PRO sai dela e vira um atalho proprio, acima da aba (toque direto).
// v10: atalho IR STARCZ entre o NAM A2 PRO e o BASS (tirado na v10b: abria Reverb).
// v16: atalho NAM LITE (Ring Mod) logo abaixo do NAM A2 PRO e acima do BASS (pedido do usuario 12/12).
// v10b: a categoria nativa Custom IR sobe para logo abaixo do BASS (a linha original dela e escondida no ListSelectorPanel).
import QtQuick 2.2

Column {
    id: aba
    property var p: null        // ListSelectorPanel (itemPanel)
    property real bh: 54        // altura do botao da lista
    property real sp: 3         // espaco entre botoes
    property bool aberta: false
    spacing: sp
    // altura explicita: o Loader do ListSelectorPanel usa item.height para empurrar o botao Amp
    height: 4 * bh + 3 * sp + (aberta ? pedais.length * (bh + sp) : 0)
    readonly property var todas: ["Distortion", "Modulation", "Expression", "Dynamics/EQ", "Reverb/Delay", "Pitch"]
    readonly property var nam: ["NAM A2 PRO", "8-Bit Crush", ["Distortion"]]
    readonly property var lite: ["NAM LITE", "Ring Mod", ["Modulation"]]
    readonly property string ci: "Custom IR"   // nome nativo da categoria
    readonly property var pedais: [
        ["DROP STARCZ", "Panner", ["Modulation", "Expression", "Dynamics/EQ"]],
        ["SYNTH STARCZ", "Smart Harm", ["Modulation"]],
        ["BD DI V3", "Pitch Delay", todas],
        ["B DIST 7000 VX", "B Dist 7000", ["Distortion"]],
        ["BASS BIG MUFFIN", "Tri Fuzz", ["Distortion"]],
        ["TYNDER", "Anxiety OD", ["Distortion"]]
    ]

    function botao(item, aperto) { return aperto ? "#44F511" : item ? "#2c2d30" : "#3b3b3d"; }

    // atalho proprio do NAM A2 PRO (fora da aba)
    MouseArea {
        id: atNam
        width: aba.width; height: aba.bh
        onClicked: if (aba.p) aba.p.namGo(aba.nam[1], aba.nam[2])
        Rectangle { anchors.fill: parent; color: aba.botao(false, atNam.pressed) }
        Rectangle { width: 6; height: parent.height; color: "#ff6a55"; visible: !atNam.pressed }
        Text {
            x: 20; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: aba.nam[0]; color: atNam.pressed ? "black" : "white"
            font.pixelSize: 28; font.letterSpacing: 1.8
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: ">"; color: atNam.pressed ? "black" : "white"; font.pixelSize: 26; font.bold: true
        }
    }

    // v16: atalho proprio do NAM LITE (Ring Mod), mesma cara do NAM A2 PRO, beirada na cor da tela dele
    MouseArea {
        id: atLite
        width: aba.width; height: aba.bh
        onClicked: if (aba.p) aba.p.namGo(aba.lite[1], aba.lite[2])
        Rectangle { anchors.fill: parent; color: aba.botao(false, atLite.pressed) }
        Rectangle { width: 6; height: parent.height; color: "#3fd0c9"; visible: !atLite.pressed }
        Text {
            x: 20; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: aba.lite[0]; color: atLite.pressed ? "black" : "white"
            font.pixelSize: 28; font.letterSpacing: 1.8
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: ">"; color: atLite.pressed ? "black" : "white"; font.pixelSize: 26; font.bold: true
        }
    }

    MouseArea {
        id: cab
        width: aba.width; height: aba.bh
        onClicked: aba.aberta = !aba.aberta
        Rectangle { anchors.fill: parent; color: aba.botao(false, cab.pressed) }
        Rectangle { width: 6; height: parent.height; color: "#44F511"; visible: !cab.pressed }
        Text {
            x: 20; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: "BASS"; color: cab.pressed ? "black" : "white"
            font.pixelSize: 28; font.letterSpacing: 1.8
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: aba.aberta ? "-" : "+"; color: cab.pressed ? "black" : "white"; font.pixelSize: 30; font.bold: true
        }
    }

    Repeater {
        model: aba.aberta ? aba.pedais.length : 0
        MouseArea {
            id: it
            width: aba.width; height: aba.bh
            onClicked: if (aba.p) aba.p.namGo(aba.pedais[index][1], aba.pedais[index][2])
            Rectangle { anchors.fill: parent; color: aba.botao(true, it.pressed) }
            Text {
                x: 44; height: parent.height; verticalAlignment: Text.AlignVCenter
                text: aba.pedais[index][0]; color: it.pressed ? "black" : "white"
                font.pixelSize: text.length > 13 ? 23 : 26; font.letterSpacing: text.length > 13 ? 1.0 : 1.8   // v10b: nomes longos nao encostam no ">"
            }
            Text {
                anchors.right: parent.right; anchors.rightMargin: 14; height: parent.height; verticalAlignment: Text.AlignVCenter
                text: ">"; color: it.pressed ? "black" : "white"; font.pixelSize: 26; font.bold: true
            }
        }
    }

    // v10b: Custom IR nativo, logo abaixo do BASS (e da lista dele, quando aberta)
    MouseArea {
        id: atCi
        width: aba.width; height: aba.bh
        onClicked: if (aba.p) { var i = aba.p.ix(aba.ci); if (i >= 0) aba.p.itemSelected(i) }
        Rectangle { anchors.fill: parent; color: aba.botao(false, atCi.pressed) }
        Rectangle { width: 6; height: parent.height; color: "#c8ff3a"; visible: !atCi.pressed }   // v10b: beirada colorida como NAM e BASS
        Text {
            x: 20; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: "CUSTOM IR"; color: atCi.pressed ? "black" : "white"
            font.pixelSize: 28; font.letterSpacing: 1.8
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; height: parent.height; verticalAlignment: Text.AlignVCenter
            text: ">"; color: atCi.pressed ? "black" : "white"; font.pixelSize: 26; font.bold: true
        }
    }
}
