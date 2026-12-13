// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Tynder (no Anxiety OD): overdrive de baixo moderno com crossover paralelo LR2 @ 140 Hz,
// saturacao dual-stage @ 4x OS e chave nativa Hi-Lo salva por rig (TIGHT LP / RAW HP).
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#ff8c2a"
    fs: 1.6   // [v11] letras maiores (pedido do usuario)
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "Anxiety OD"
    function c(n) { var e = Evil.getProperty("/Engine/Patch/" + mod + "/" + n); return e && e.translator ? e.translator : null; }
    function u(n) { var t = c(n); return t ? Number(t.unnormalized !== undefined ? t.unnormalized : t.value) : 0; }
    function k(label, n, fmt, w) { return { kind: "knob", label: label, w: w || 1,
        text: function () { var t = c(n); return !t ? "--" : fmt ? fmt(u(n), t) : String(t.string); },
        pos: function () { var t = c(n); return t ? t.value : 0; },
        set: function (v) { var t = c(n); if (t && t.editable !== false) t.value = v; } }; }
    function sw(label, n, opts, w, map) { return { kind: "switch", label: label, w: w || 1, options: opts,
        index: function () { var t = c(n); return !t ? -1 : map ? map.indexOf(t.index) : t.index; },
        pick: function (i) { var t = c(n); if (t) t.index = map ? map[i] : i; } }; }
    rows: [   // [v11] 3 tiras na largura toda (melhor no toque) + chave de modo
        { h: 56, wsum: 1, strip: true, items: [ k("DRIVE", "Drive", function (v) { return Math.round(v) + "%"; }) ] },
        { h: 56, wsum: 1, strip: true, items: [ k("TONE", "Tone", function (v) { return v < 45 ? "DARK " + Math.round(v) + "%" : v > 55 ? "CLANK " + Math.round(v) + "%" : "MID " + Math.round(v) + "%"; }) ] },
        { h: 56, wsum: 1, strip: true, items: [ k("LEVEL", "Level", function (v) { return Math.round(v) + "%"; }) ] },
        { h: 56, wsum: 1, strip: true, items: [ sw("MODE", "Hi-Lo", ["TIGHT (LP)", "RAW (HP)"], 1) ] }
    ]
}
