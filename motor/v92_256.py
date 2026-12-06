# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2d (Dalia): remove a trava herdada de 101 modelos (Drive 0..100 do Anxiety OD) e expande
para 256 modelos (0..255, Resampling 0.003..0.258 no 8-Bit Crush), mantendo 100% compatibilidade
com rigs e presets existentes (modelo N continua em (N+3)/1000).
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_256: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)


troca('constexpr int kKnobSteps = 101;', 'constexpr int kKnobSteps = 256; // [mx5-v92] 0..255 no Resampling')
troca(
    'const int n = std::min(static_cast<int>(g_cached_models.size()), 101);',
    'const int n = std::min(static_cast<int>(g_cached_models.size()), 256);',
)
troca(
    'return idx / 100.f; // knob_value_to_index usa 101 passos: idx/100 -> idx',
    'return idx / 255.f; // [mx5-v92] knob_value_to_index usa 256 passos: idx/255 -> idx',
)
troca('constexpr int kPoolMax = 128;', 'constexpr int kPoolMax = 256;')

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_256 ok (256 modelos)')
