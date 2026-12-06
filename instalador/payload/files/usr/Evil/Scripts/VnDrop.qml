// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Drop Starcz (no Panner): DROP em destaque e os 4 ajustes.
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#7dff5a"
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "Panner"
    function c(n) { var e = Evil.getProperty("/Engine/Patch/" + mod + "/" + n); return e && e.translator ? e.translator : null; }
    function u(n) { var t = c(n); return t ? Number(t.unnormalized !== undefined ? t.unnormalized : t.value) : 0; }
    function k(label, n, fmt, w, slot) { return { kind: "knob", label: label, w: w || 1, slot: slot === undefined ? -1 : slot,
        text: function () { var t = c(n); return !t ? "--" : fmt ? fmt(u(n), t) : String(t.string); },
        pos: function () { var t = c(n); return t ? t.value : 0; },
        set: function (v) { var t = c(n); if (!t) return;
            if (t.editable !== false) { t.value = v; return; }
            // [v9.4] TCHUG (Pan do Panner) vem com editable=false quando o DROP (Depth) > 0: o Evil recusa
            // a escrita direta. O espelho do encoder (ParamRedirected<slot>) aceita; so escreve se ele
            // mostra o mesmo parametro (mesmo texto), para nunca mexer em outro controle.
            var r = slot >= 0 ? Evil.getProperty("/Engine/RedirCtrl/ParamRedirected" + slot) : null;
            r = r && r.translator;
            if (r && r.editable !== false && String(r.string) === String(t.string)) r.value = v; } }; }
    function sw(label, n, opts, w, map) { return { kind: "switch", label: label, w: w || 1, options: opts,
        index: function () { var t = c(n); return !t ? -1 : map ? map.indexOf(t.index) : t.index; },
        pick: function (i) { var t = c(n); if (t) t.index = map ? map[i] : i; } }; }
    function db(v) { var x = Math.abs(v) < 0.05 ? 0 : v; return (x > 0 ? "+" : "") + x.toFixed(1) + " dB"; }

    function semis() { return 1 + Math.round(u("Depth") * 0.11); }
    function setSemis(s) { var t = c("Depth"); if (t) t.value = Math.max(0, Math.min(1, (s - 1) / 11)); }
    rows: [
        { h: 112, wsum: 3, items: [
            { kind: "step", label: "DROP", w: 2, slot: 5,
              text: function () { return "-" + p.semis() + " SEMITONS"; },
              sub: function () { return ["","1/2 tom","1 tom","1 tom e 1/2","2 tons","2 tons e 1/2","3 tons","3 tons e 1/2","4 tons","4 tons e 1/2","5 tons","5 tons e 1/2","1 oitava"][p.semis()]; },
              prev: function () { p.setSemis(Math.max(1, p.semis() - 1)); }, next: function () { p.setSemis(Math.min(12, p.semis() + 1)); } },
            k("LEVEL", "Delay", function (v) { return p.db(v / 2500); }, 1, 3) ] },
        { h: 112, wsum: 3, items: [
            k("TIMBRE", "Shape", function (v) { return Math.round(v) + "%"; }, 1, 4),
            k("TCHUG", "Pan", function (v) { return Math.round(v / 2 + 50) + "%"; }, 1, 1),
            k("TIGHT", "Rate", function (v) { return v > 0.1001 ? Math.round(Math.log(v * 10) / 0.047875) + "%" : "OFF"; }, 1, 2) ] }
    ]
}
