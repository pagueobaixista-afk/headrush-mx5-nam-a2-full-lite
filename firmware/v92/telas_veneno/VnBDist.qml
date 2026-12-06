// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// B Dist 7000 (DG 7000, motor B7K Ultra): os 12 controles numa tela, na ordem do pedal.
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#8fd0ff"
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "B Dist 7000"
    function c(n) { var e = Evil.getProperty("/Engine/Patch/" + mod + "/" + n); return e && e.translator ? e.translator : null; }
    function u(n) { var t = c(n); return t ? Number(t.unnormalized !== undefined ? t.unnormalized : t.value) : 0; }
    function k(label, n, fmt, w, slot) { return { kind: "knob", label: label, w: w || 1, slot: slot === undefined ? -1 : slot,
        text: function () { var t = c(n); return !t ? "--" : fmt ? fmt(u(n), t) : String(t.string); },
        pos: function () { var t = c(n); return t ? t.value : 0; },
        set: function (v) { var t = c(n); if (t && t.editable !== false) t.value = v; } }; }
    function sw(label, n, opts, w, map) { return { kind: "switch", label: label, w: w || 1, options: opts,
        index: function () { var t = c(n); return !t ? -1 : map ? map.indexOf(t.index) : t.index; },
        pick: function (i) { var t = c(n); if (t) t.index = map ? map[i] : i; } }; }
    function db(v) { var x = Math.abs(v) < 0.05 ? 0 : v; return (x > 0 ? "+" : "") + x.toFixed(1) + " dB"; }

    rows: [
        { h: 84, wsum: 4, items: [k("DRIVE", "Drive", null, 1, 1), k("BLEND", "Blend", null, 1, 3), k("LEVEL", "DistLev", null, 1, 2), k("MASTER", "Master", null, 1, 4)] },
        { h: 72, wsum: 6, items: [k("BASS", "Bass", null, 1, 5), k("LO MID", "LoMids", null, 1, 6), k("LO FREQ", "LoMidFreq", null, 1, 7),
                                   k("HI MID", "HiMids", null, 1, 8), k("HI FREQ", "HiMidFreq", null, 1, 9), k("TREBLE", "Treble", null, 1, 10)] },
        { h: 76, wsum: 2, items: [sw("ATTACK", "Bite", ["CUT", "FLAT", "BOOST"], 1, [2, 0, 1]), sw("GRUNT", "Growl", ["LOW", "FLAT", "HIGH"])] }
    ]
}
