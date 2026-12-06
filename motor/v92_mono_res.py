# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2c:
1. NAM A2 Pro sempre processa em mono (1 rede neural, ~408 us, 0 estouros) por padrao:
   amps/pedais capturados em NAM sao mono. Quando L != R (ex.: looper ou efeito antes do NAM),
   soma (L+R)*0.5 num buffer local e copia a saida para L e R (evita dobrar para 928 us / 99% do Core 2).
   Se alguem quiser NAM estereo 2x, criar NAM/nam_estereo_on.txt.
2. Reserva (v82_reserva): aumenta estabilidade da carga de 600 ms para 3000 ms para evitar
   reconstruir os 204 modelos em loop durante trocas rapidas de rig.
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()

def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_mono_res: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)

# 1. Mono amp por padrao no NAM A2 Pro (opt-in estereo via NAM/nam_estereo_on.txt)
old_col = '''  const bool collapsed = numChannels >= 2 && input[0] && input[1] && output[0] && output[1] && input[0] != input[1]
                         && output[0] != output[1] && std::memcmp(input[0], input[1], bytes) == 0;'''

new_col = '''  static const bool g_allow_stereo = []() {
    std::error_code ec;
    return std::filesystem::exists(model_dir() / "nam_estereo_on.txt", ec);
  }();
  const bool exact_same = numChannels >= 2 && input[0] && input[1] && output[0] && output[1] && input[0] != input[1]
                          && output[0] != output[1] && std::memcmp(input[0], input[1], bytes) == 0;
  const bool force_mono = !g_allow_stereo && numChannels >= 2 && input[0] && input[1] && output[0] && output[1]
                          && input[0] != input[1] && output[0] != output[1] && numFrames <= 512;
  const bool collapsed = exact_same || force_mono;
  float mono_buf[512];
  float* mono_in[2] = {mono_buf, mono_buf};
  float** proc_in = input;
  if (force_mono && !exact_same)
  {
    for (int32_t i = 0; i < numFrames; ++i)
      mono_buf[i] = 0.5f * (input[0][i] + input[1][i]);
    proc_in = mono_in;
  }'''

troca(old_col, new_col)
troca('  nam_process_gonk_impl(this_, param2, input, collapsed ? 1u : numChannels, output, numFrames, flags, ctx);',
      '  nam_process_gonk_impl(this_, param2, proc_in, collapsed ? 1u : numChannels, output, numFrames, flags, ctx);')

# 2. Debounce mais firme na reserva (3000 ms em vez de 600 ms)
troca('if (now_ms() - cand_since >= 600)', 'if (now_ms() - cand_since >= 3000)')

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_mono_res ok')
