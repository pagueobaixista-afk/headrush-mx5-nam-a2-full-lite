# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2e (Esmeralda):
1. Smoothing por amostra nos controles do NAM A2 Pro (INPUT, OUTPUT, BLEND, Volume Igual e EQ):
   - Elimina zipper noise / estalos ao girar knobs rapido ou usar pedal de expressao.
   - Mantem NAM 100% cru (ganho exato 1.000000 quando parado em 0.0 dB / BLEND 100% / EQ OFF).
2. Crossfade REAL na troca de modelo NAM (padrao load -> prewarm -> crossfade de apresta/neural_tilde):
   - Em mono (padrao v9.2c+), quando o modelo novo ja esta pronto e aquecido, roda antigo + novo
     juntos por 15 ms (720 amostras, raised-cosine) sem mergulho de silencio de 60 ms.
   - Em estereo opt-in ou indo/vindo de silencio, mantem o fade-out/fade-in classico com seguranca.
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_smooth_xfade: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)


# 1) Campos de smoothing e filtro LPF LR2 em pro::Extra + suporte a LPF (type 4) em Biquad::set
troca(
    '''    else if (type == 3) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }''',
    '''    else if (type == 3) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }
    else if (type == 4) { B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }''',
)

troca(
    '''  Biquad lo, mid, hi, hp;
  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual
  float dry[2][512];''',
    '''  Biquad lo, mid, hi, hp, lp; // [mx5-v92e] hp+lp = crossover Linkwitz-Riley 140 Hz para baixo
  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual
  float dry[2][512];
  // [mx5-v92e] estados suavizados por amostra/bloco (evita zipper noise em knobs e expressao)
  bool sm_init = false;
  float sm_in = 1.f, sm_out = 1.f, sm_mix = 1.f, sm_eq_wet = 0.f;
  float sm_bass = 0.f, sm_treb = 0.f, sm_mid = 0.f, sm_fq = 500.f, sm_q = 0.7f;''',
)

troca(
    '''Extra g_extra[16];
Extra& extra_for(void* key)
{
  for (auto& e : g_extra) if (e.key == key) return e;
  for (auto& e : g_extra) if (!e.key) { e.key = key; return e; }
  return g_extra[15];
}''',
    '''Extra g_extra[64]; // [mx5-v92e] alinhado a kMaxInstances=64 (evita colisao apos 16 trocas de rig)
Extra& extra_for(void* key)
{
  for (auto& e : g_extra) if (e.key == key) return e;
  for (auto& e : g_extra) if (!e.key) { e.key = key; return e; }
  static int rr = 0;
  auto& e = g_extra[rr++ & 63];
  e = Extra{};
  e.key = key;
  return e;
}''',
)

# 2) Smoothing por amostra em INPUT (in_gain)
troca(
    '''  for (uint32_t ch = 0; ch < numChannels; ++ch)
    if (input[ch] && output[ch])
      for (int32_t i = 0; i < numFrames; ++i)
        output[ch][i] = std::clamp((ch < 2 && i < 512 ? px.dry[ch][i] : input[ch][i]) * in_gain, -1.0f, 1.0f);''',
    '''  // [mx5-v92e] smoothing por amostra no INPUT (snap exato em repouso para manter NAM cru)
  if (!px.sm_init)
  {
    px.sm_in = in_gain;
    px.sm_out = out_gain * px.lg;
    px.sm_mix = pro::blend(this_);
    px.sm_bass = (pro::f(this_, 0x5c8) - 0.5f) * 24.f;
    px.sm_treb = (pro::f(this_, 0x59c) - 0.5f) * 24.f;
    const float mg0 = pro::f(this_, 0x5bc);
    px.sm_mid = mg0 > 0.f ? ((20.f * std::log10(mg0) + 30.f) / 30.f - 0.5f) * 24.f : 0.f;
    px.sm_fq = pro::f(this_, 0x560);
    px.sm_q = std::max(pro::f(this_, 0x574), 0.7f);
    px.sm_eq_wet = (std::fabs(px.sm_bass) > 0.05f || std::fabs(px.sm_treb) > 0.05f || std::fabs(px.sm_mid) > 0.05f) ? 1.f : 0.f;
    px.sm_init = true;
  }
  {
    constexpr float kSmCoef = 0.005f; // ~4.2 ms a 48 kHz
    float g_in = px.sm_in;
    const bool in_moving = std::fabs(in_gain - g_in) > 1e-6f;
    for (int32_t i = 0; i < numFrames; ++i)
    {
      if (in_moving)
        g_in += (in_gain - g_in) * kSmCoef;
      else
        g_in = in_gain;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch] && output[ch])
          output[ch][i] = std::clamp((ch < 2 && i < 512 ? px.dry[ch][i] : input[ch][i]) * g_in, -1.0f, 1.0f);
    }
    px.sm_in = (std::fabs(in_gain - g_in) < 1e-6f) ? in_gain : g_in;
  }''',
)

# 3) Pickup: escolher crossfade real (fade_state == 4) quando mono e ambos os modelos ativos
troca(
    '''    else if (ready && fs_for_pickup == 0)
    {
      // [mx5-v81] modelo novo pronto e o antigo ainda tocando: fade-out curto
      s.fade_state.store(1, std::memory_order_relaxed);
      s.fade_progress = 0;
    }''',
    '''    else if (ready && fs_for_pickup == 0)
    {
      // [mx5-v92e] crossfade real (15 ms, sem mergulho de silencio) quando mono e ambos os modelos validos
      const bool can_xfade = (numChannels == 1u) && (s.active_index.load(std::memory_order_relaxed) >= 0)
                             && (s.pending_index >= 0) && (s.dsp[0] != nullptr) && (s.pending_dsp[0] != nullptr);
      s.fade_state.store(can_xfade ? 4 : 1, std::memory_order_relaxed);
      s.fade_progress = 0;
    }''',
)

# 4) Ramo fade_state == 4 (crossfade real 15 ms = 720 amostras)
troca(
    '''  else if (fade_state == 3) // muted: old model already ducked out, new one still loading''',
    '''  else if (fade_state == 4) // [mx5-v92e] crossfade real: antigo saindo + novo entrando (15 ms)
  {
    constexpr int32_t kXfadeLenSamples = 720; // 15 ms a 48 kHz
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
      if (s.fade_progress >= kXfadeLenSamples)
      {
        s.fade_progress = 0;
        v82_install(s);
        s.active_index.store(s.pending_index, std::memory_order_release);
        s.pending_ready.store(false, std::memory_order_release);
        s.fade_state.store(0, std::memory_order_relaxed);
        s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
        s.force_recalibrate = false;
      }
    }
    else
    {
      // Fallback seguro caso o estado mude no meio do caminho
      s.fade_progress = 0;
      s.fade_state.store(1, std::memory_order_relaxed);
    }
  }
  else if (fade_state == 3) // muted: old model already ducked out, new one still loading''',
)

# 5) Smoothing em EQ (parametros + wet ramp), BLEND e OUTPUT * Volume Igual
troca(
    '''  {
    // EQ (BASS = Bit Power, TREBLE = Res Smooth, MID = Crush Comp + Freq + Q) e BLEND (Mix)
    const float bass = (pro::f(this_, 0x5c8) - 0.5f) * 24.f, treb = (pro::f(this_, 0x59c) - 0.5f) * 24.f;
    const float midg = pro::f(this_, 0x5bc);
    const float mid = midg > 0.f ? ((20.f * std::log10(midg) + 30.f) / 30.f - 0.5f) * 24.f : 0.f;
    const float fq = pro::f(this_, 0x560), q = pro::f(this_, 0x574), mix = pro::blend(this_);
    const float now[6] = {bass, treb, mid, fq, q, mix};
    if (std::memcmp(now, px.last, sizeof now))
    {
      px.lo.set(0, 100.f, 0.707f, bass);
      px.hi.set(2, 4000.f, 0.707f, treb);
      px.mid.set(1, fq, q, mid);
      px.hp.set(3, 120.f, 0.707f, 0.f);
      px.eq_on = q > 0.85f && (std::fabs(bass) > 0.05f || std::fabs(treb) > 0.05f || std::fabs(mid) > 0.05f); // MID Q em 0% = EQ desligado
      std::memcpy(px.last, now, sizeof now);
    }
    const bool blend_on = mix < 0.995f;
    for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
    {
      if (!input[ch] || !output[ch]) continue;
      float* o = output[ch];
      for (int32_t i = 0; i < numFrames && i < 512; ++i)
      {
        float w = o[i];
        if (px.eq_on) w = px.hi.run(ch, px.mid.run(ch, px.lo.run(ch, w)));
        if (blend_on) w = px.hp.run(ch, w) * mix + px.dry[ch][i] * (1.f - mix); // grave do lado limpo
        o[i] = w;
      }
    }
  }
  {
    // [mx5-v92] volume igual: a troca de modelo acontece no silencio do fade; o ganho anda bloco a bloco
    float lt = 1.f;
    const int ai = s.active_index.load(std::memory_order_relaxed);
    if (g_loud_on.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire) && ai >= 0
        && ai < static_cast<int>(g_cached_models.size()))
    {
      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (std::isfinite(ld))
        lt = std::pow(10.f, std::clamp(-18.f - ld, -24.f, 24.f) / 20.f);
    }
    px.lg += (lt - px.lg) * 0.25f;
  }
  for (uint32_t ch = 0; ch < numChannels; ++ch)
    if (input[ch] && output[ch])
      for (int32_t i = 0; i < numFrames; ++i)
        output[ch][i] = std::clamp(output[ch][i] * out_gain * px.lg, -1.0f, 1.0f);''',
    '''  {
    // [mx5-v92e] Bass EQ (80 Hz / 2.8 kHz + MID parametrico desacoplado) + Crossover LR2 140 Hz no BLEND
    const float bass_t = (pro::f(this_, 0x5c8) - 0.5f) * 24.f, treb_t = (pro::f(this_, 0x59c) - 0.5f) * 24.f;
    const float midg = pro::f(this_, 0x5bc);
    const float mid_t = midg > 0.f ? ((20.f * std::log10(midg) + 30.f) / 30.f - 0.5f) * 24.f : 0.f;
    const float fq_t = pro::f(this_, 0x560), q_t = std::max(pro::f(this_, 0x574), 0.7f), mix_t = pro::blend(this_);
    auto step_blk = [](float& cur, float tgt) {
      if (std::fabs(tgt - cur) < 1e-4f) cur = tgt;
      else cur += (tgt - cur) * 0.18f;
    };
    step_blk(px.sm_bass, bass_t);
    step_blk(px.sm_treb, treb_t);
    step_blk(px.sm_mid, mid_t);
    step_blk(px.sm_fq, fq_t);
    step_blk(px.sm_q, q_t);
    const float now[6] = {px.sm_bass, px.sm_treb, px.sm_mid, px.sm_fq, px.sm_q, mix_t};
    if (std::memcmp(now, px.last, sizeof now))
    {
      px.lo.set(0, 80.f, 0.707f, px.sm_bass);    // Bass shelf 80 Hz (peso firme sem lama)
      px.hi.set(2, 2800.f, 0.707f, px.sm_treb);  // Treble shelf 2.8 kHz (clank/ataque de baixo)
      px.mid.set(1, px.sm_fq, px.sm_q, px.sm_mid);
      px.hp.set(3, 140.f, 0.5f, 0.f);            // LR2 HPF 140 Hz no NAM
      px.lp.set(4, 140.f, 0.5f, 0.f);            // LR2 LPF 140 Hz no limpo (sub-grave solido)
      px.eq_on = std::fabs(bass_t) > 0.05f || std::fabs(treb_t) > 0.05f || std::fabs(mid_t) > 0.05f;
      std::memcpy(px.last, now, sizeof now);
    }
    const float eq_wet_t = px.eq_on ? 1.f : 0.f;
    const bool run_eq = px.eq_on || px.sm_eq_wet > 1e-4f;
    const bool run_blend = mix_t < 0.995f || px.sm_mix < 0.995f;
    if (run_eq || run_blend)
    {
      constexpr float kSmCoef = 0.005f;
      float cur_eq = px.sm_eq_wet, cur_mix = px.sm_mix;
      for (int32_t i = 0; i < numFrames && i < 512; ++i)
      {
        cur_eq = (std::fabs(eq_wet_t - cur_eq) < 1e-5f) ? eq_wet_t : (cur_eq + (eq_wet_t - cur_eq) * kSmCoef);
        cur_mix = (std::fabs(mix_t - cur_mix) < 1e-5f) ? mix_t : (cur_mix + (mix_t - cur_mix) * kSmCoef);
        const float xover_amt = 1.f - std::fabs(2.f * cur_mix - 1.f); // pico 1.0 em BLEND 50%, 0.0 em 0% e 100%
        for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
        {
          if (!input[ch] || !output[ch]) continue;
          float w = output[ch][i];
          if (run_eq)
          {
            const float ew = px.hi.run(ch, px.mid.run(ch, px.lo.run(ch, w)));
            w = w + (ew - w) * cur_eq;
          }
          if (run_blend)
          {
            const float d = px.dry[ch][i];
            const float xover = px.hp.run(ch, w) - px.lp.run(ch, d); // LR2 complementar (soma plana em fase)
            const float raw_mix = w * cur_mix + d * (1.f - cur_mix);
            w = raw_mix * (1.f - xover_amt) + xover * xover_amt;
          }
          output[ch][i] = w;
        }
      }
      px.sm_eq_wet = cur_eq;
      px.sm_mix = cur_mix;
    }
    else
    {
      px.sm_eq_wet = eq_wet_t;
      px.sm_mix = mix_t;
    }
  }
  {
    // [mx5-v92e] OUTPUT * Volume Igual suavizados por amostra (snap exato em repouso)
    float lt = 1.f;
    const int ai = s.active_index.load(std::memory_order_relaxed);
    if (g_loud_on.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire) && ai >= 0
        && ai < static_cast<int>(g_cached_models.size()))
    {
      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (std::isfinite(ld))
        lt = std::pow(10.f, std::clamp(-18.f - ld, -24.f, 24.f) / 20.f);
    }
    px.lg += (lt - px.lg) * 0.25f;
    if (std::fabs(lt - px.lg) < 1e-6f) px.lg = lt;
    const float out_t = out_gain * px.lg;
    constexpr float kSmCoef = 0.005f;
    float g_out = px.sm_out;
    const bool out_moving = std::fabs(out_t - g_out) > 1e-6f;
    for (int32_t i = 0; i < numFrames; ++i)
    {
      if (out_moving)
        g_out += (out_t - g_out) * kSmCoef;
      else
        g_out = out_t;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch] && output[ch])
          output[ch][i] = std::clamp(output[ch][i] * g_out, -1.0f, 1.0f);
    }
    px.sm_out = (std::fabs(out_t - g_out) < 1e-6f) ? out_t : g_out;
  }''',
)

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_smooth_xfade ok (smoothing + crossfade 15 ms)')
