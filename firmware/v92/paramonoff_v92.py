# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
# --- ParamOnOff (v9.2): nas telas proprias (namPro) as chaves SYNC e LEARN ficam escondidas.
# Na tela do Synth Starcz (pagina com nm), o lugar da SYNC vira o botao SENS: o toque passa MEDIA -> BAIXA -> MINIMA -> ALTA
# e grava no Key do Smart Harm (o motor le o SENS do Key; o BANCO fica sozinho no Pitch2).
s, kind, L = src_of('/Groups/ParamOnOff.qml')
for _a in ('import QtQuick.Controls 1.2' + chr(10), 'import QtQuick.Layouts 1.1' + chr(10)):
    s = troca(s, _a, '')                                    # nada desses modulos e usado aqui
s = troca(s, 'font.letterSpacing: 1.0; ', '', 3)            # espaco para o botao SENS (diferenca visual minima)
N = chr(10)
s = troca(s, 'signal tapped()',
          'property var sk: { if (name.toUpperCase() != "SYNC") return null; for (var p = parent; p; p = p.parent) if (p.nm) return Evil.getProperty("/Engine/Patch/Smart Harm/Key").translator; return null }' + N +
          'property bool ds: { var u = name.toUpperCase(); if (sk || u != "SYNC" && u != "LEARN") return false; for (var p = parent; p; p = p.parent) if (p.namPro) return true; return false }' + N +
          'signal tapped()')
s = troca(s, 'property int inBord: 6', 'property int inBord: 6' + N + 'opacity: ds ? 0 : 1' + N + 'enabled: !ds')
s = troca(s, 'text: frame.name', 'text: frame.sk ? "SENS" : frame.name')
s = troca(s, 'radius: 6', 'radius: 6; visible: !frame.sk', 2)
for _k in ('0', '1'):                                         # nomes das 2 opcoes por uma propriedade so (espaco)
    s = troca(s, 'frame.prop && frame.prop.translator && frame.prop.translator.entries ? frame.prop.translator.entries[%s] : ""' % _k, 'frame.en ? frame.en[%s] : ""' % _k)
s = troca(s, 'signal tapped()', 'property var en: prop && prop.translator ? prop.translator.entries : 0' + N + 'signal tapped()')
s = troca(s, '// value select border',
          'Rectangle { visible: !!frame.sk; x: 129; y: inBord; width: 132; height: frame.height - 2*inBord; color: "#44F512"; radius: 6' + N +
          'ElevenText { anchors.centerIn: parent; font.pixelSize: 17; color: "black"; text: frame.sk ? ["MID","LOW","MIN","HIGH"][Math.min(3, frame.sk.index)] : "" }' + N +
          'MouseArea { anchors.fill: parent; onClicked: frame.sk.index = (Math.min(3, frame.sk.index) + 1) % 4 } }' + N +
          '')
s = N.join(l for l in s.split(N) if not l.strip().startswith('//'))   # comentarios do original (espaco)
telas['/Groups/ParamOnOff.qml'] = enxuga(s)
