// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Painel unico no estilo do BDDI v2. Cada tela de pedal passa "rows": linhas de controles.
// Controle: {kind:"knob"|"switch"|"step", label, w, text(), pos(), set(p), options[], index(), pick(i), prev(), next(), sub()}
import QtQuick 2.2

Item {
    id: panel
    width: 570
    height: 274
    property var blockPage
    property color accent: "#ffd352"
    property var rows: []
    property int navIndex: -1
    property int selected: -1
    property int editing: -1
    property int tick: 0
    property real fs: 1.0   // [v11] escala das letras (Tynder usa maior)
    // lista plana dos controles (ordem de navegacao do encoder)
    function flat() { var a = []; for (var r = 0; r < rows.length; ++r) for (var i = 0; i < rows[r].items.length; ++i) a.push(rows[r].items[i]); return a; }
    function rowStart(r) { var s = 0; for (var i = 0; i < r; ++i) s += rows[i].items.length; return s; }
    function hasSlot(c) { return c.slot !== undefined && c.slot >= 0; }
    function selectEdit(i) {
        var c = flat()[i]; selected = i;
        if (blockPage && hasSlot(c)) { editing = i; blockPage.parameterClicked(i, c.slot, false); }
    }
    function activate(i) {
        var a = flat(); if (i < 0 || i >= a.length) return -1;
        var c = a[i]; selected = i;
        if ((c.kind === "knob" || c.kind === "step") && hasSlot(c)) {
            if (editing === i) editing = -1; else selectEdit(i);
        } else {
            editing = -1;
            if (blockPage) blockPage.parameterClicked(i, 0, true);
            if (c.kind === "switch") c.pick((c.index() + 1) % c.options.length);
            else if (c.kind === "step") c.next();
        }
        if (editing === -1 && blockPage) blockPage.cppPage.editParameter(-1);
        tick++;
        return editing;
    }
    function attach() {
        if (!blockPage) return;
        blockPage.subPageLoaded(0);
        blockPage.parametersAreLoaded({
            items: function () { return panel.flat().length; },
            pe_item: function (i) { panel.selected = i; if (i === -1) panel.editing = -1; return i; },
            pe_press: function (i) { return panel.activate(i); }
        });
    }
    onBlockPageChanged: attach()
    Timer { interval: 150; running: panel.visible; repeat: true; onTriggered: panel.tick++ }

    Rectangle {
        y: 9; width: 570; height: 262; radius: 7
        color: "#141518"; border.color: "#34363a"
        Column {
            x: 8; y: 8; spacing: 6
            Repeater {
                model: panel.rows.length
                Row {
                    id: rowItem
                    property var row: panel.rows[index]
                    property int rowIndex: index
                    spacing: 5
                    Repeater {
                        model: rowItem.row.items.length
                        Rectangle {
                            id: tile
                            property var c: rowItem.row.items[index]
                            property int uid: panel.rowStart(rowItem.rowIndex) + index
                            property bool chosen: panel.selected === uid
                            property int t: panel.tick
                            width: (554 - 5 * (rowItem.row.items.length - 1)) * (c.w || 1) / rowItem.row.wsum
                            height: rowItem.row.h
                            radius: 5
                            color: chosen ? Qt.darker(panel.accent, 5.5) : "#202124"
                            border.color: panel.editing === uid ? "#fff0c9" : chosen ? panel.accent : "#3e4044"
                            border.width: chosen ? 2 : 1

                            property bool strip: !!rowItem.row.strip   // [v11] tira na largura toda: nome a esquerda, valor a direita
                            // [v11] letras ~2x, ajustadas ao tamanho de cada quadro (encolhem sozinhas se nao couber)
                            property real ls: strip ? 14 * panel.fs : Math.max(14, Math.min(28, height * 0.24))
                            property real vs: strip ? 20 * panel.fs : Math.max(20, Math.min(44, height * 0.40))
                            property real ly: strip ? (height - ls) / 2 - 4 : height > 80 ? 8 : 5
                            Text {
                                x: tile.strip ? 14 : 4; width: tile.strip ? tile.width * 0.4 : tile.width - 8
                                y: tile.ly; height: tile.ls + 2
                                horizontalAlignment: tile.strip ? Text.AlignLeft : Text.AlignHCenter
                                fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
                                text: tile.c.label
                                color: "#eee9dc"; font.pixelSize: tile.ls; font.bold: true
                            }
                            Text {
                                visible: tile.c.kind === "knob"
                                x: tile.strip ? tile.width * 0.4 : 4
                                y: tile.strip ? (tile.height - height) / 2 - 4 : tile.ly + tile.ls + 1
                                width: tile.strip ? tile.width * 0.6 - 14 : tile.width - 8; height: tile.vs + 4
                                horizontalAlignment: tile.strip ? Text.AlignRight : Text.AlignHCenter
                                fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
                                text: tile.t >= 0 && tile.c.kind === "knob" ? tile.c.text() : ""
                                color: panel.accent; font.pixelSize: tile.vs
                            }
                            Rectangle {
                                visible: tile.c.kind === "knob"
                                x: 10; y: tile.height - 12; width: tile.width - 20; height: 6; radius: 3; color: "#44464a"
                                Rectangle { height: 6; radius: 3; color: panel.accent
                                    width: parent.width * Math.max(0, Math.min(1, tile.t >= 0 && tile.c.kind === "knob" ? tile.c.pos() : 0)) }
                            }
                            Row {
                                visible: tile.c.kind === "switch"
                                x: tile.strip ? tile.width * 0.3 : (tile.width - width) / 2
                                y: tile.strip ? 7 : tile.height - height - 6
                                spacing: 3
                                Repeater {
                                    model: tile.c.kind === "switch" ? tile.c.options.length : 0
                                    Rectangle {
                                        property bool on: tile.t >= 0 && tile.c.index() === index
                                        width: ((tile.strip ? tile.width * 0.7 : tile.width) - 14 - 3 * (tile.c.options.length - 1)) / tile.c.options.length
                                        height: tile.strip ? tile.height - 14 : Math.max(26, tile.height - tile.ls - 20); radius: 4
                                        color: on ? panel.accent : "#303237"
                                        Text { anchors.centerIn: parent; width: parent.width - 6; height: parent.height; horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 9; text: tile.c.options[index]
                                            color: parent.on ? "#151515" : "#e6e4de"; font.pixelSize: Math.min(26, parent.height * 0.55); font.bold: parent.on }
                                        MouseArea { anchors.fill: parent; onClicked: { panel.selected = tile.uid; tile.c.pick(index); panel.tick++ } }
                                    }
                                }
                            }
                            Item {
                                visible: tile.c.kind === "step"
                                anchors.fill: parent
                                property real ss: Math.max(20, Math.min(40, tile.height * 0.34))
                                Text { x: 46; width: tile.width - 92; y: tile.ly + tile.ls + 1; horizontalAlignment: Text.AlignHCenter
                                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 15; height: parent.ss + 4
                                    elide: Text.ElideRight; text: tile.t >= 0 && tile.c.kind === "step" ? tile.c.text() : ""
                                    color: panel.accent; font.pixelSize: parent.ss }
                                Text { x: 46; width: tile.width - 92; y: tile.ly + tile.ls + parent.ss + 6; horizontalAlignment: Text.AlignHCenter
                                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11; height: Math.min(20, tile.height * 0.18) + 2
                                    elide: Text.ElideRight; visible: !!tile.c.sub
                                    text: tile.t >= 0 && tile.c.sub ? tile.c.sub() : ""; color: "#9a978f"; font.pixelSize: Math.min(20, tile.height * 0.18) }
                                Repeater {
                                    model: tile.c.kind === "step" ? 2 : 0
                                    Rectangle { x: index ? tile.width - 44 : 6; y: (tile.height - 38) / 2 + 6; width: 38; height: 38; radius: 4
                                        color: "#303237"
                                        Text { anchors.centerIn: parent; text: index ? ">" : "<"; color: panel.accent; font.pixelSize: 30; font.bold: true }
                                        MouseArea { anchors.fill: parent; onClicked: { panel.selected = tile.uid; if (index) tile.c.next(); else tile.c.prev(); panel.tick++ } } }
                                }
                            }
                            MouseArea {
                                // [v9.4] knob e step: no step o centro seleciona para o encoder (antes so as setas respondiam)
                                enabled: tile.c.kind === "knob" || tile.c.kind === "step"
                                anchors.fill: parent
                                property real sx: 0; property real sp: 0; property bool drag: false
                                onPressed: { sx = mouse.x; sp = tile.c.kind === "knob" ? tile.c.pos() : 0; drag = false }
                                onPositionChanged: {
                                    if (tile.c.kind !== "knob") return;
                                    if (!drag && Math.abs(mouse.x - sx) > 4) { drag = true; panel.selectEdit(tile.uid) }
                                    if (drag) { tile.c.set(Math.max(0, Math.min(1, sp + (mouse.x - sx) / (tile.width - 12)))); panel.tick++ }
                                }
                                onClicked: {
                                    if (drag) return;
                                    if (tile.c.kind === "step" && (mouse.x < 46 || mouse.x > tile.width - 46)) {
                                        panel.selected = tile.uid;
                                        if (mouse.x < 46) tile.c.prev(); else tile.c.next();
                                        panel.tick++;
                                        return;
                                    }
                                    panel.activate(tile.uid)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
