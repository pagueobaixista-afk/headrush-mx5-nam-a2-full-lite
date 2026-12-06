// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Synth Starcz (no Smart Harm): MODO e BANCO em destaque, 8 ajustes e SENS.
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#c58bff"
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "Smart Harm"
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

    property var nm: [["FUNK MOOG","ARP FUNK","PLUCK POP","LEAD 80S","NEW WAVE","GRAVE GLIDE","SAW SQUELCH","SQUARE+SUB","AUTO FILTRO","PWM","ACID 303","PAD ARCO","SUB GORDO","ONDA ANALOG"],["WOB REESE","WUB FRASE","HARDSTYLE","RAWSTYLE","TALK","YOI","GROWL","NEURO","SCREECH","WOOP","LAZER","SKRILLA","808 DROP","STUTTER"],["WIBBLER","VII WUB","FLANJET","FUTURE","APHEX","JUG","YOY","TEAR GUN","SUSTAIN","YOINK","COLOR YOINK","SQUARE","TEAR GROWL","FLG REESE"]]
    function ix(n) { var t = c(n); return t ? t.index : 0; }
    function bank() { return Math.min(2, Math.max(0, ix("Pitch2"))); }
    function setMode(i) { var t = c("Pitch1"); if (t) t.index = (i + 14) % 14; }
    rows: [
        { h: 84, wsum: 5, items: [
            { kind: "step", label: "MODO", w: 3, slot: 9,
              text: function () { return p.nm[p.bank()][Math.min(13, p.ix("Pitch1"))]; },
              sub: function () { return (p.ix("Pitch1") + 1) + " de 14"; },
              prev: function () { p.setMode(p.ix("Pitch1") - 1); }, next: function () { p.setMode(p.ix("Pitch1") + 1); } },
            { kind: "switch", label: "BANCO", w: 2, options: ["CLASSIC", "DUBSTEP", "STARCZ"],
              index: function () { return p.bank(); }, pick: function (i) { var t = p.c("Pitch2"); if (t) t.index = i; } } ] },
        { h: 74, wsum: 5, items: [
            k("EFFECT", "Mix", function (v, t) { return Math.round(v) + "%"; }, 1, 1),
            k("DIRECT", "Pitch2Vol", function (v) { return v <= -59.9 ? "OFF" : v.toFixed(0) + " dB"; }, 1, 2),
            k("OCTAVE", "Scale", function (v, t) { return t.index ? Math.round(t.index / 0.14) + "%" : "OFF"; }, 1, 12),
            k("SUB", "Delay2", function (v, t) { var s = String(t.string); if (v === 0 || /^0( ms)?$/.test(s)) return "OFF"; if (!/BAR|\//.test(s)) return s; var q = s.replace("T", "").split("/"), x = s === "BAR" ? 1 : q[0] / q[1] * (s.indexOf("T") > 0 ? 0.667 : 1); return Math.round(100 * Math.log(128 * x) / 4.852) + "%"; }, 1, 7),
            k("FREQ", "Detune1", null, 1, 3) ] },
        { h: 74, wsum: 5.6, items: [
            k("RES", "Detune2", null, 1, 4),
            k("DECAY", "Delay1", function (v, t) { return v === 0 || /^0( ms)?$/.test(String(t.string)) ? "AUTO" : String(t.string); }, 1, 6),
            k("CTRL", "Glide", function (v) { return Math.round(v / 8) + "%"; }, 1, 5),
            { kind: "switch", label: "SENS", w: 2.6, options: ["MIN", "BAIXA", "MED", "ALTA"],
              index: function () { return [2, 1, 0, 3].indexOf(Math.min(3, p.ix("Key"))); }, pick: function (i) { var t = p.c("Key"); if (t) t.index = [2, 1, 0, 3][i]; } } ] }
    ]
}
