# MX5 VENENO (MX5 NAM A2b) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026.
# Clean-room upgrade do player NAM A2 na MX5 (inspirado no comportamento de headroom/calibracao/loudness
# observado no player TONE3000, sobre o motor MIT NeuralAmpModelerCore + tone-3000/embedded).
"""v9.2i (NAM A2b):
1. Headroom flutuante real (sem hard-clip digital +-1.0f) na entrada do NAM, EQ Pre e saida do NAM:
   - Substitui clamp +-1.0f por guarda IEEE-754 anti-NaN/Inf (segura sob -ffast-math) + teto +-16.0f (+24 dBFS).
   - Permite empurrar o NAM com INPUT (+12 dB), boost anterior ou EQ Pre sem ceifamento digital duro antes da rede.
2. Calibracao opt-in de metadata.input_level_dbu (TONE3000-compatible):
   - OFF por padrao (1.000000f exato = 100% NAM cru preservado).
   - Ativa ao gravar a referencia dBu da MX5 em /tmp/nam_cal_dbu (ex.: "12.0"), aplicando
     10^((ref_dbu - model.input_level_dbu)/20) com rampa suavizada por amostra antes do NAM.
3. Normalizacao de Loudness segura sob -ffast-math:
   - Substitui std::isfinite(ld) por checagem bit-a-bit IEEE-754 + faixa [-100, 0] dB.
   - Clamp de compensacao em [-12, +12] dB (evita picos de +24 dB em captures baixos).
4. Flag A/B instantanea (/tmp/nam_a2b_off) e telemetria "A2b FULL/LITE/AUTO" em /tmp/mx5_nam.txt.
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_nam_a2b: trecho %dx (esperado %d): %r' % (c, n, velho[:100]))
    s = s.replace(velho, novo)


# 1) Atomicos leves de controle A2b + helpers IEEE-754 seguros sob -ffast-math
troca(
    'std::atomic<int> g_dbg_act{-9}, g_dbg_fade{-9}, g_dbg_idx{-9}, g_dbg_nm{-9}, g_dbg_rd{-9}, g_dbg_mode{1}, g_dbg_mono{1};',
    '''std::atomic<int> g_dbg_act{-9}, g_dbg_fade{-9}, g_dbg_idx{-9}, g_dbg_nm{-9}, g_dbg_rd{-9}, g_dbg_mode{1}, g_dbg_mono{1};
std::atomic<bool> g_a2b_on{true};
std::atomic<bool> g_cal_dbu_en{false};
std::atomic<float> g_cal_dbu_ref{12.0f};
std::atomic<bool> g_dc_on{false};''',
)

troca(
    'inline float blend(void* o) { return std::clamp(f(o, 0x54c), 0.f, 1.f); }',
    '''inline float blend(void* o) { return std::clamp(f(o, 0x54c), 0.f, 1.f); }
inline bool f32_finite(float x)
{
  uint32_t u = 0;
  std::memcpy(&u, &x, sizeof u);
  return (u & 0x7f800000u) != 0x7f800000u;
}
inline float a2b_limit(float x, bool a2b_on)
{
  if (!f32_finite(x)) return 0.f;
  const float lim = a2b_on ? 16.0f : 1.0f;
  return x > lim ? lim : (x < -lim ? -lim : x);
}''',
)

# 1b) Estado do DC Blocker pos-NAM (~5 Hz, R=0.99935 a 48 kHz) em pro::Extra
troca(
    '  int gate_hold = 0; // [mx5-v92g] hold 40 ms para subgrave (Drop F0 = 45.8 ms)',
    '''  int gate_hold = 0; // [mx5-v92g] hold 40 ms para subgrave (Drop F0 = 45.8 ms)
  double dc_x1[2] = {0.0, 0.0}, dc_y1[2] = {0.0, 0.0}; // [mx5-v92i] DC blocker ~5 Hz em double (zero drift em float32)''',
)

# 2) Entrada do NAM: calibracao opt-in de input_level_dbu + headroom flutuante (+-16.0f)
troca(
    '''  // [mx5-v92e] smoothing por amostra no INPUT (snap exato em repouso para manter NAM cru)
  if (!px.sm_init)
  {
    px.sm_in = in_gain;''',
    '''  // [mx5-v92i] NAM A2b: headroom flutuante (+-16.0f) + calibracao opt-in de input_level_dbu
  const bool a2b_on = g_a2b_on.load(std::memory_order_relaxed);
  float cal_gain = 1.f;
  if (a2b_on && g_cal_dbu_en.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire))
  {
    const int ai_cal = s.active_index.load(std::memory_order_relaxed);
    if (ai_cal >= 0 && ai_cal < static_cast<int>(g_cached_models.size()))
    {
      const float md_dbu = g_cached_models[static_cast<size_t>(ai_cal)].in_dbu;
      if (pro::f32_finite(md_dbu) && md_dbu >= -60.f && md_dbu <= 60.f)
      {
        const float ref_dbu = g_cal_dbu_ref.load(std::memory_order_relaxed);
        cal_gain = std::pow(10.f, std::clamp(ref_dbu - md_dbu, -24.f, 24.f) / 20.f);
      }
    }
  }
  const float in_target = in_gain * cal_gain;
  // [mx5-v92e] smoothing por amostra no INPUT (snap exato em repouso para manter NAM cru)
  if (!px.sm_init)
  {
    px.sm_in = in_target;''',
)

troca(
    '''    float g_in = px.sm_in;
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
    px.sm_in = (std::fabs(in_gain - g_in) < 1e-6f) ? in_gain : g_in;''',
    '''    float g_in = px.sm_in;
    const bool in_moving = std::fabs(in_target - g_in) > 1e-6f;
    for (int32_t i = 0; i < numFrames; ++i)
    {
      if (in_moving)
        g_in += (in_target - g_in) * kSmCoef;
      else
        g_in = in_target;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch] && output[ch])
          output[ch][i] = pro::a2b_limit((ch < 2 && i < 512 ? px.dry[ch][i] : input[ch][i]) * g_in, a2b_on);
    }
    px.sm_in = (std::fabs(in_target - g_in) < 1e-6f) ? in_target : g_in;''',
)

# 3) EQ Pre-NAM: manter headroom flutuante em vez de ceifar em +-1.0f
troca(
    '          output[ch][i] = std::clamp(w + (ew - w) * cur_eq, -1.0f, 1.0f);',
    '          output[ch][i] = pro::a2b_limit(w + (ew - w) * cur_eq, a2b_on);',
)

# 3b) DC Blocker pos-NAM (~5 Hz, R=0.99935f): remove DC offset de captures A2 Full assimetricos
#     sem atenuar subgrave (Drop F0 = 23 Hz -> -0.04 dB) e com guarda anti-NaN sob -ffast-math
troca(
    '    // [mx5-v92h] Pos-NAM: aplica EQ somente se !eq_is_pre; BLEND com crossover LR2 140 Hz sempre no final',
    '''    // [mx5-v92i] DC Blocker ~5 Hz pos-NAM em double (opt-in via /tmp/nam_dc_on; OFF no NAM cru para fidelidade -131 dB)
    if (a2b_on && g_dc_on.load(std::memory_order_relaxed))
    {
      constexpr double kDcR = 0.99935; // fc ~ 5.0 Hz a 48 kHz
      for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
      {
        if (!input[ch] || !output[ch]) continue;
        float* o = output[ch];
        double x1 = px.dc_x1[ch], y1 = px.dc_y1[ch];
        for (int32_t i = 0; i < numFrames; ++i)
        {
          const double x = static_cast<double>(pro::a2b_limit(o[i], true));
          const double y = x - x1 + kDcR * y1;
          x1 = x;
          y1 = y;
          o[i] = static_cast<float>(y);
        }
        px.dc_x1[ch] = pro::f32_finite(static_cast<float>(x1)) ? x1 : 0.0;
        px.dc_y1[ch] = pro::f32_finite(static_cast<float>(y1)) ? y1 : 0.0;
      }
    }
    // [mx5-v92h] Pos-NAM: aplica EQ somente se !eq_is_pre; BLEND com crossover LR2 140 Hz sempre no final''',
)

# 4) Loudness (fix -ffast-math isfinite + clamp +-12 dB) + Saida do NAM sem hard-clip +-1.0f
troca(
    '''      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (std::isfinite(ld))
        lt = std::pow(10.f, std::clamp(-18.f - ld, -24.f, 24.f) / 20.f);''',
    '''      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (pro::f32_finite(ld) && ld >= -100.f && ld <= 0.f)
      {
        const float llim = a2b_on ? 12.f : 24.f;
        lt = std::pow(10.f, std::clamp(-18.f - ld, -llim, llim) / 20.f);
      }''',
)

troca(
    '          output[ch][i] = std::clamp(output[ch][i] * g_out, -1.0f, 1.0f);',
    '          output[ch][i] = pro::a2b_limit(output[ch][i] * g_out, a2b_on);',
)

# 5) Thread de fundo painel::laco: ler /tmp/nam_a2b_off e /tmp/nam_cal_dbu + exibir A2b em /tmp/mx5_nam.txt
troca(
    '      const char* mstr = md == 0 ? "A2 LITE" : md == 1 ? "A2 FULL" : "A2 AUTO";',
    '''      static bool s_a2b_logged = false;
      const bool a2b_en = (::access("/tmp/nam_a2b_off", F_OK) != 0);
      g_a2b_on.store(a2b_en, std::memory_order_relaxed);
      const bool dc_en = (::access("/tmp/nam_dc_on", F_OK) == 0);
      g_dc_on.store(dc_en, std::memory_order_relaxed);
      if (!s_a2b_logged)
      {
        s_a2b_logged = true;
        std::fprintf(stderr, "[nam_a2b] NAM A2b pronto (headroom +-16.0, loud +-12dB, cal=/tmp/nam_cal_dbu, dc5Hz=/tmp/nam_dc_on, A/B=/tmp/nam_a2b_off)\\n");
      }
      bool cal_en = false;
      if (std::FILE* cf = std::fopen("/tmp/nam_cal_dbu", "r"))
      {
        float v = 12.0f;
        if (std::fscanf(cf, "%f", &v) == 1 && pro::f32_finite(v) && v >= -30.f && v <= 30.f)
        {
          g_cal_dbu_ref.store(v, std::memory_order_relaxed);
          cal_en = true;
        }
        std::fclose(cf);
      }
      g_cal_dbu_en.store(cal_en, std::memory_order_relaxed);
      const char* mstr = a2b_en
          ? (md == 0 ? "A2b LITE" : md == 1 ? "A2b FULL" : "A2b AUTO")
          : (md == 0 ? "A2 LITE" : md == 1 ? "A2 FULL" : "A2 AUTO");''',
)

troca(
    '        if (f_ok(cm.in_dbu, -60.f, 60.f) && mp < static_cast<int>(sizeof meta))\n          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | %.0fdBu", cm.in_dbu);',
    '''        if (f_ok(cm.in_dbu, -60.f, 60.f) && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), cal_en ? " | CAL %.0fdBu" : " | %.0fdBu", cm.in_dbu);''',
)

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_nam_a2b ok (NAM A2b headroom +-16.0 + cal dBu opt-in + loud +-12dB + A/B flag)')
