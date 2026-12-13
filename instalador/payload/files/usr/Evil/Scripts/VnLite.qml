// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// [v16] NAM LITE (no Ring Mod): mesmo motor do NAM A2 PRO travado em LITE, sem EQ/gate/blend.
// Layout do Tynder. Rate = MODEL (1 passo = 1 modelo, igual ao PRO), Mix = IN GAIN, Tone = OUT GAIN (+-12 dB, meio = 0 dB).
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#3fd0c9"
    fs: 1.6
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "Ring Mod"
    function c(n) { var e = Evil.getProperty("/Engine/Patch/" + mod + "/" + n); return e && e.translator ? e.translator : null; }
    function db(v) { var x = Math.abs(v) < 0.05 ? 0 : v; return (x > 0 ? "+" : "") + x.toFixed(1) + " dB"; }
    function g(label, n, slot) { return { kind: "knob", label: label, w: 1, slot: slot,
        text: function () { var t = c(n); return !t ? "--" : p.db((t.value - 0.5) * 24); },
        pos: function () { var t = c(n); return t ? t.value : 0; },
        set: function (v) { var t = c(n); if (t && t.editable !== false) t.value = v; } }; }
    property int nModels: parseInt(Evil.getTextFromFile("/tmp/mx5_nam_cnt") || "0")
    function linha(n) { var l = (Evil.getTextFromFile("/tmp/mx5_nam_lista.txt") || "").split("\n"); return n >= 0 && n < l.length ? l[n].replace(/\r$/, "").replace(/\.nam\s*$/i, "") : ""; }
    function nomeDe(n) { return p.linha(n).replace(/^\d+\s*-\s*/, ""); }
    // [v16c] mesma conta do motor: Rate em Hz, 200 Hz = modelo 0, 1 Hz (1 clique do encoder) = 1 modelo, preso no ultimo
    function modelRaw() { var t = c("Rate"); if (!t) return 0; var hz = t.unnormalized !== undefined ? Number(t.unnormalized) : 200 + t.value * 1800; return Math.max(0, Math.round(hz - 200)); }
    function model() { var n = p.modelRaw(); return p.nModels > 0 ? Math.max(0, Math.min(p.nModels - 1, n)) : n; }
    function setModel(n) { var t = c("Rate"); if (t) t.value = Math.max(0, Math.min(1, n / 1800)); }
    Timer { interval: 400; repeat: true; running: p.visible && p.nModels > 0; onTriggered: if (p.modelRaw() > p.nModels - 1) p.setModel(p.nModels - 1) }
    rows: [
        { h: 84, wsum: 1, items: [
            { kind: "step", label: "MODEL", w: 1, slot: 1,   // [v16c] slots nativos do Ring Mod: 1 Rate, 2 Mix, 3 Tone
              text: function () { var nm = p.nomeDe(p.model()); return nm !== "" ? nm : ("MODELO #" + p.model()); },
              sub: function () { return "#" + p.model() + (p.nModels > 0 ? " de " + p.nModels : "") + "  ·  LITE"; },
              prev: function () { p.setModel(Math.max(0, p.model() - 1)); },
              next: function () { p.setModel(p.nModels > 0 ? Math.min(p.nModels - 1, p.model() + 1) : p.model() + 1); } } ] },
        { h: 56, wsum: 1, strip: true, items: [ g("IN GAIN", "Mix", 2) ] },
        { h: 56, wsum: 1, strip: true, items: [ g("OUT GAIN", "Tone", 3) ] }
    ]
    // [v16c] mesmo aviso do NAM A2 PRO: modelos carregados na reserva (troca sem espera), lido do /tmp/nam_a2_stats.txt
    property int namProntos: -1
    Timer {
        interval: 1000; repeat: true; running: p.visible; triggeredOnStart: true
        onTriggered: { var t = Evil.getTextFromFile("/tmp/nam_a2_stats.txt") || ""; var m = /reserva=(\d+)/.exec(t); p.namProntos = m ? parseInt(m[1]) : -1; }
    }
    Text {
        x: -18; y: 306; width: 430; height: 22
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        font.pixelSize: 15; font.letterSpacing: 0.8
        visible: p.nModels > 0 && p.namProntos >= 0
        color: p.namProntos >= p.nModels ? "#6fcf7a" : "#ffd352"
        text: p.namProntos >= p.nModels ? "MODELOS PRONTOS: " + p.nModels + "/" + p.nModels
              : "CARREGANDO MODELOS: " + p.namProntos + "/" + p.nModels + " (~" + Math.max(1, Math.ceil((p.nModels - p.namProntos) * 0.4)) + " S)"
    }
}
