# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: o NAM (nam_process_gonk) passa a olhar so os canais 0 e 1. O Evil pode informar mais canais do que os
ponteiros validos que entrega (no Drop isso travava o app ao trocar de rig; achado pelo registrador em 22/11)."""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
i = s.index('extern "C" void nam_process_gonk(void* this_')
j = s.index('\n{\n', i)
s = s[:j + 3] + '  numChannels = numChannels > 2u ? 2u : numChannels; // [mx5-v92] so os canais 0 e 1 tem ponteiro garantido\n' + s[j + 3:]
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok v92_canais')
