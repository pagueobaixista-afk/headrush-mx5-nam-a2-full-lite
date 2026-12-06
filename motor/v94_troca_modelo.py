# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.4: estalo na troca de MODEL NAM (teste do usuario 28/11: "da um estalo e muda para o proximo").

Causa: no crossfade real da v9.2e (fade_state 4) o modelo novo, aquecido em SILENCIO pela reserva, recebia
de uma vez o sinal cheio (o degrau que o fade-in classico evitava subindo a ENTRADA) e entrava em 15 ms,
rapido demais quando os dois modelos tem volume muito diferente.

Correcao:
1. Pre-roll de 4 ms: o modelo novo passa a receber o sinal real (entrada subindo em 4 ms) enquanto so o
   antigo e ouvido; o transitorio do estado frio acontece fora do audio.
2. Crossfade de 15 ms (raised-cosine) depois do pre-roll, como antes.
Custo: os dois modelos juntos por 19 ms (antes 15 ms), so na troca. Medido na MX5 (28/11): com 15 ms,
4-5 blocos passam de 1 ms (max 1,11 ms) sem atraso (folga de 1 bloco do nucleo proprio); 60 ms estouraria a folga.
"""
import sys

p = sys.argv[1]
s = open(p, encoding="utf-8").read()

velho = '''    constexpr int32_t kXfadeLenSamples = 720; // 15 ms a 48 kHz
    if (numChannels == 1u && input[0] && output[0] && numFrames <= 512 && s.dsp[0] && s.pending_dsp[0])
    {
      float xfade_in[512], xfade_new[512];
      std::memcpy(xfade_in, output[0], static_cast<size_t>(numFrames) * sizeof(float));
      float* old_in[1] = {output[0]};
      float* old_out[1] = {output[0]};
      s.dsp[0]->process(old_in, old_out, numFrames);
      float* new_in[1] = {xfade_in};
      float* new_out[1] = {xfade_new};
      s.pending_dsp[0]->process(new_in, new_out, numFrames);
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const float g = raised_cosine_ramp(s.fade_progress + i, kXfadeLenSamples);
        output[0][i] = output[0][i] * (1.0f - g) + xfade_new[i] * g;
      }
      s.fade_progress += numFrames;
      if (s.fade_progress >= kXfadeLenSamples)'''

novo = '''    constexpr int32_t kPreRollSamples = 192;   // [mx5-v94] 4 ms: modelo novo aquece com o sinal real
    constexpr int32_t kInRampSamples = 192;    // [mx5-v94] entrada do modelo novo sobe em 4 ms
    constexpr int32_t kXfadeLenSamples = 720;  // [mx5-v94] crossfade de 15 ms (igual a v9.2e)
    if (numChannels == 1u && input[0] && output[0] && numFrames <= 512 && s.dsp[0] && s.pending_dsp[0])
    {
      float xfade_in[512], xfade_new[512];
      std::memcpy(xfade_in, output[0], static_cast<size_t>(numFrames) * sizeof(float));
      for (int32_t i = 0; i < numFrames; ++i)
        xfade_in[i] *= raised_cosine_ramp(s.fade_progress + i, kInRampSamples);
      float* old_in[1] = {output[0]};
      float* old_out[1] = {output[0]};
      s.dsp[0]->process(old_in, old_out, numFrames);
      float* new_in[1] = {xfade_in};
      float* new_out[1] = {xfade_new};
      s.pending_dsp[0]->process(new_in, new_out, numFrames);
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const int32_t xp = s.fade_progress + i - kPreRollSamples;
        const float g = xp <= 0 ? 0.0f : raised_cosine_ramp(xp, kXfadeLenSamples);
        output[0][i] = output[0][i] * (1.0f - g) + xfade_new[i] * g;
      }
      s.fade_progress += numFrames;
      if (s.fade_progress >= kPreRollSamples + kXfadeLenSamples)'''

if s.count(velho) != 1:
    sys.exit("v94_troca_modelo: bloco do crossfade nao encontrado (%d)" % s.count(velho))
s = s.replace(velho, novo)
open(p, "w", encoding="utf-8", newline="\n").write(s)
print("v94_troca_modelo ok (pre-roll 4 ms + crossfade 15 ms)")
