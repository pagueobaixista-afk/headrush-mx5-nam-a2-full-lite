// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Bass Big Muff Starcz (no Tri Fuzz). v9.6: o Tri Fuzz so tem Sustain, Tone e Volume; o MODE fica num arquivo
// (/media/az01-internal/Evil/mx5mod_bbm_mode, vale para todos os rigs) que o motor le a cada 1 s. Sem DRY BLEND
// (o pedal real tambem nao tem: a chave Dry mistura o limpo em nivel fixo).
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#d58cff"
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "Tri Fuzz"
    function c(n) { var e = Evil.getProperty("/Engine/Patch/" + mod + "/" + n); return e && e.translator ? e.translator : null; }
    function u(n) { var t = c(n); return t ? Number(t.unnormalized !== undefined ? t.unnormalized : t.value) : 0; }
    function k(label, n, fmt, w) { return { kind: "knob", label: label, w: w || 1,
        text: function () { var t = c(n); return !t ? "--" : fmt ? fmt(u(n), t) : String(t.string); },
        pos: function () { var t = c(n); return t ? t.value : 0; },
        set: function (v) { var t = c(n); if (t && t.editable !== false) t.value = v; } }; }
    function sw(label, n, opts, w, map) { return { kind: "switch", label: label, w: w || 1, options: opts,
        index: function () { var t = c(n); return !t ? -1 : map ? map.indexOf(t.index) : t.index; },
        pick: function (i) { var t = c(n); if (t) t.index = map ? map[i] : i; } }; }
    function db(v) { var x = Math.abs(v) < 0.05 ? 0 : v; return (x > 0 ? "+" : "") + x.toFixed(1) + " dB"; }

    readonly property string mf: "/media/az01-internal/Evil/mx5mod_bbm_mode"
    // ordem na tela: NORMAL, DRY, BASS BOOST; no motor: 0 NORM, 1 BASS BOOST, 2 DRY (padrao DRY)
    property int modo: { var v = parseInt(Evil.getTextFromFile(mf) || "2"); return v === 0 ? 0 : v === 1 ? 2 : 1; }
    function poeModo(i) { modo = i; Evil.writeToFile(mf, String([0, 2, 1][i])); }
    rows: [
        { h: 120, wsum: 3, items: [
            k("SUSTAIN", "Sustain", function (v) { return Math.round(v) + "%"; }),
            k("TONE", "Tone", function (v) { return v < 45 ? "DARK " + Math.round(v) + "%" : v > 55 ? "BRIGHT " + Math.round(v) + "%" : "SCOOP " + Math.round(v) + "%"; }),
            k("VOLUME", "Volume", function (v) { return Math.round(v) + "%"; }) ] },
        { h: 112, wsum: 3, items: [
            { kind: "switch", label: "MODE (ALL RIGS)", w: 3, options: ["NORMAL", "DRY", "BASS BOOST"],
              index: function () { return p.modo; }, pick: function (i) { p.poeModo(i); } } ] }
    ]
}