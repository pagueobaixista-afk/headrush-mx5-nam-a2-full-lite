// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
.pragma library

var path = "/tmp/mx5_rig_status_bancada";

function read(api) {
    var mode = String(api.getTextFromFile(path) || "").trim();
    if (mode === "off" || mode === "0")
        return "off";
    return mode === "tap" ? "tap" : "on";
}

function advance(api) {
    var mode = read(api);
    var next = mode === "off" ? "on" : mode === "on" ? "tap" : "off";
    api.writeToFile(path, next);
    return read(api);
}
