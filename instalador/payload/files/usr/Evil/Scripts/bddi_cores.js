// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// A cor do bloco dirige tambem o LED fisico atribuido a ele.
function instances(engine) {
    var present = {};
    for (var slot = 1; slot <= 11; ++slot) {
        var prop = engine.getProperty("/Engine/Patch/Chain/ModuleType" + slot);
        if (prop && prop.translator)
            present[prop.translator.string] = true;
    }
    return present;
}

function choose(engine, page, panel, level, item) {
    // O seletor pode confirmar o novo bloco ao escolher o tipo ou seu preset.
    // O nivel dos presets funciona tambem para presets renomeados pelo usuario.
    var adding = item >= 0 && (level === 2 || panel.ix("Pitch Delay") === item ||
                               panel.ix("Pitch Delay 2") === item);
    var previous = adding ? instances(engine) : null;
    page.itemSelected(level, item);
    if (!adding)
        return;
    Qt.callLater(function () {
        var current = instances(engine);
        ["Pitch Delay", "Pitch Delay 2"].forEach(function (name) {
            if (current[name] && !previous[name]) {
                var colour = engine.getProperty("/Engine/Patch/" + name + "/Colour");
                if (colour && colour.translator)
                    colour.translator.index = 3;  // Yellow na paleta nativa da MX5.
            }
        });
    });
}
