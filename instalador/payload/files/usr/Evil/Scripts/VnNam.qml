// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// NAM A2 Pro (no 8-Bit Crush): modelo em destaque, 9 ajustes, MODE e EQ PRE/POST.
import QtQuick 2.2
VnPanel {
    id: p
    accent: "#ff6a55"
    property string mod: blockPage && blockPage.moduleTypeProp && blockPage.moduleTypeProp.translator ? blockPage.moduleTypeProp.translator.string : "8-Bit Crush"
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

    property int nModels: parseInt(Evil.getTextFromFile("/tmp/mx5_nam_cnt") || "0")
    function info(line) { var s = (Evil.getTextFromFile("/tmp/mx5_nam.txt") || "").split("\n"); return s.length > line ? s[line] : ""; }
    function modelRaw() { return Math.round(u("Resampling") * 1000) - 3; }
    // [v15] o encoder nao tem fim: acima do ultimo modelo a tela fica no ultimo (o motor ja fazia isso) e o valor volta para ele
    function model() { var n = p.modelRaw(); return p.nModels > 0 ? Math.max(0, Math.min(p.nModels - 1, n)) : n; }
    Timer { interval: 400; repeat: true; running: p.visible && p.nModels > 0; onTriggered: if (p.modelRaw() > p.nModels - 1) p.setModel(p.nModels - 1) }
    // [v10] dois NAM no rig: /tmp/mx5_nam.txt guarda so o ULTIMO modelo carregado (de qualquer pedal).
    // O nome vem da lista do nam-sync (/tmp/mx5_nam_lista.txt) pelo numero deste pedal; os detalhes so se forem dele.
    // [v15] nome pela POSICAO na lista (a mesma ordem do motor), nao pelo numero do arquivo: numeros repetidos ou com buraco nao atrapalham
    function linha(n) { var l = (Evil.getTextFromFile("/tmp/mx5_nam_lista.txt") || "").split("\n"); return n >= 0 && n < l.length ? l[n].replace(/\r$/, "").replace(/\.nam\s*$/i, "") : ""; }
    function nomeDe(n) { return p.linha(n).replace(/^\d+\s*-\s*/, ""); }
    function meu() { var a = p.info(1).replace(/~$/, ""); return a !== "" && p.linha(p.model()).indexOf(a) === 0; }
    function setModel(n) { var t = c("Resampling"); if (t) t.value = Math.max(0, Math.min(1, ((n + 3) / 1000 - 1 / 300) / (1 - 1 / 300))); }
    function m() { var t = c("Mode"); return t ? t.index : 1; }
    rows: [
        { h: 84, wsum: 5, items: [
            { kind: "step", label: "MODEL NAM", w: 3, slot: 6,
              text: function () { var nm = p.nomeDe(p.model()) || (p.meu() ? p.info(1).replace(/^\d+\s*-\s*/, "") : ""); return nm !== "" ? nm : ("MODELO #" + p.model()); },
              sub: function () { return p.info(1) === "" && p.nomeDe(p.model()) === "" ? "ligue o bloco para ver o nome" : "#" + p.model() + (p.nModels > 0 ? " de " + p.nModels : "") + (p.meu() ? "  ·  " + p.info(0) : ""); },
              prev: function () { p.setModel(Math.max(0, p.model() - 1)); }, next: function () { p.setModel(p.nModels > 0 ? Math.min(p.nModels - 1, p.model() + 1) : p.model() + 1); } },
            { kind: "switch", label: "MODE", w: 2, options: ["LITE", "AUTO", "FULL"],
              index: function () { var x = p.m() % 4; return x === 3 ? 0 : x === 0 ? 1 : 2; },
              pick: function (i) { var t = p.c("Mode"); if (t) t.index = (p.m() & 4) | [3, 0, 1][i]; } } ] },
        { h: 74, wsum: 4, items: [
            k("INPUT", "Drive", function (v) { return p.db(2 * v - 12); }, 1, 1),
            k("OUTPUT", "FXOut", function (v) { return p.db(v + 12); }, 1, 2),
            k("BLEND", "Mix", function (v) { return Math.round(v) + "%"; }, 1, 3),
            k("GATE", "ThresholdExp", function (v) { return v <= -59 ? "OFF" : (v - 30).toFixed(0) + " dB"; }, 1, 8) ] },
        { h: 74, wsum: 6.4, items: [
            k("BASS", "BitGainScale", function (v) { return p.db(0.24 * v - 12); }, 1, 5),
            k("MID", "ThresholdComp", function (v) { return p.db(0.8 * v + 12); }, 1, 9),
            k("MID FREQ", "Freq", null, 1, 10),
            k("LOW CUT", "Q", function (v, t) { var n = t.value; return n < 0.02 ? "OFF" : Math.round(20 * Math.pow(6, (n - 0.02) / 0.98)) + " Hz"; }, 1, 11),
            k("TREBLE", "AntiAliasing", function (v) { return p.db(0.24 * v - 12); }, 1, 7),
            { kind: "switch", label: "EQ", w: 1.4, options: ["PRE", "POST"],
              index: function () { return p.m() > 3 ? 0 : 1; },
              pick: function (i) { var x = p.m(); if ((x > 3) !== (i === 0)) { var t = p.c("Mode"); if (t) t.index = (x === 2 ? 1 : x) ^ 4; } } } ] }
    ]
    // [v10b] limite seguro de modelos (medido em 06/12: reserva de 68 modelos x 3 niveis = ~92 MB, ~545 MB livres;
    // 150 deixa folga grande). Fica na faixa de baixo, entre DELETE e CANCEL.
    readonly property int namLimite: 150
    Text {
        x: -18; y: 280; width: 430; height: 24
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        font.pixelSize: 16; font.letterSpacing: 0.8
        color: p.nModels > p.namLimite ? p.accent : "#9a9ca0"
        text: (p.nModels > 0 ? p.nModels + " / " + p.namLimite : "ATE " + p.namLimite) + " MODELOS (LIMITE SEGURO)"
    }
    // [v10b] carregamento da reserva (troca de modelo sem espera): le reserva=N do /tmp/nam_a2_stats.txt (2 s)
    property int namProntos: -1
    Timer {
        interval: 1000; repeat: true; running: true; triggeredOnStart: true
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
