# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: o Evil nao aceita Resample abaixo de 0,003 (os 3 primeiros modelos ficavam inalcancaveis e os presets
000-003 tocavam o mesmo modelo). Modelo N passa a ficar em (N+3)/1000; o nam-sync migra rigs e presets uma vez."""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
a = 'std::lround(f(o, 0x588) * 1000.f)), 0,'
assert s.count(a) == 1, 'ofs3: trecho nao achado'
s = s.replace(a, 'std::lround(f(o, 0x588) * 1000.f)) - 3, 0, /* [mx5-v92] minimo do Evil = 0,003 */')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_ofs3 ok')
