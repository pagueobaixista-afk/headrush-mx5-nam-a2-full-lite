# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""[mx5-v92u] BLEND do NAM A2 Pro volta a ser a mistura linear wet/dry.

Problema medido (27/11, simulacao com os coeficientes exatos do hook): a versao Esmeralda misturava
a soma simples com um crossover LR2 de 140 Hz em polaridade invertida. Entre 10% e 90% (fora 50%)
o grave se cancela: -13,6 dB em 30 Hz com wet=dry e ate -22 dB com 2 ms de atraso no wet.
Em 0%, 50% e 100% nao havia cancelamento. Esta correcao usa so a mistura linear (padrao NAM/SansAmp/B7U).
uso: python3 v92_blend_fix.py nam_hook.cpp
"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
old = '            w = raw_mix * (1.f - xover_amt) + xover * xover_amt;'
new = '            w = raw_mix; (void)xover; (void)xover_amt; // [mx5-v92u] mistura linear (o crossover cancelava o grave)'
assert s.count(old) == 1, 'trecho do BLEND nao encontrado'
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_blend_fix ok (BLEND linear)')
