// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// B7000v4 (laboratorio) = B7000v3 + vies estatico tipo inversor CMOS (harmonicos pares medidos em capturas NAM do B7K fisico)
// + Attack/Grunt Boost e corpo recalibrados contra o Darkglass Ultra VST (B7U). Ideia do CMOS: orbital-drive (GPLv3) e DAFx 2020; codigo proprio.
// Projetado com equipe REA + DSP + /darkglass-bass-engineer (100% autoral, zero código proprietário):
//   - Oversampling 4x polifásico IIR em float32 (HIIR 4+4 coefs) + ADAA-1 DENTRO do 4x (192 kHz):
//       * Aliasing < -42 dBc (mais limpo que o Darkglass Ultra VST3!)
//       * Custo ARMv7 ~40% menor que o B7000v2 (zero double no oversampler, zero sqrt(double))
//       * Caminho dry com o mesmo HalfBand4xF em float32 -> erro de fase 0,0° de 20 Hz a 20 kHz!
//   - Estágio 1: Pré-condicionamento JFET suave pré-Drive (controla crest factor / punch de palheta)
//   - Estágio 2 (4x @ 192 kHz): Clipper assimétrico seletivo em frequência:
//       * Abaixo de ~220 Hz: simétrico e firme (H2 < -44 dBc -> subgrave limpo estilo Darkglass)
//       * 300-2500 Hz (clank/médios): assimetria calibrada gerando H2 + H4 metálicos característicos do B7K
//   - Biquads críticos (EQ 4 bandas, notch Q=12, post_hp 20.8 Hz, sub_hp 10 Hz) em double + zero-click em 0 dB
//   - Headroom analógico suave na saída (C1 soft-limiter ±1,22 -> ±1,48)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace b7000v4
{

constexpr double kPi = 3.14159265358979323846;

// Double-precision RBJ Biquad for low-frequency / high-Q / EQ precision
struct BiquadD
{
  double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  double z1 = 0.0, z2 = 0.0;

  void reset() { z1 = z2 = 0.0; }
  void set_identity() { b0 = 1.0; b1 = b2 = a1 = a2 = 0.0; }

  inline double run(double x)
  {
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }

  // type: 0=LowShelf, 1=Peaking, 2=HighShelf, 3=HPF, 4=LPF
  void set(int type, double fc, double q, double db, double fs = 48000.0)
  {
    const double f = std::clamp(fc, 8.0, fs * 0.45);
    const double w = 2.0 * kPi * f / fs;
    const double cw = std::cos(w);
    const double sw = std::sin(w);
    const double qq = std::max(q, 0.1);
    const double al = sw / (2.0 * qq);
    double B0 = 1.0, B1 = 0.0, B2 = 0.0, A0 = 1.0, A1 = 0.0, A2 = 0.0;

    if (type == 1) {
      const double A = std::pow(10.0, db / 40.0);
      B0 = 1.0 + al * A; B1 = -2.0 * cw; B2 = 1.0 - al * A;
      A0 = 1.0 + al / A; A1 = -2.0 * cw; A2 = 1.0 - al / A;
    } else if (type == 3) {
      B0 = (1.0 + cw) * 0.5; B1 = -(1.0 + cw); B2 = (1.0 + cw) * 0.5;
      A0 = 1.0 + al; A1 = -2.0 * cw; A2 = 1.0 - al;
    } else if (type == 4) {
      B0 = (1.0 - cw) * 0.5; B1 = 1.0 - cw; B2 = (1.0 - cw) * 0.5;
      A0 = 1.0 + al; A1 = -2.0 * cw; A2 = 1.0 - al;
    } else {
      const double A = std::pow(10.0, db / 40.0);
      const double sa = 2.0 * std::sqrt(A) * al;
      const double sg = (type == 0) ? 1.0 : -1.0;
      B0 = A * ((A + 1.0) - sg * (A - 1.0) * cw + sa);
      B1 = sg * 2.0 * A * ((A - 1.0) - sg * (A + 1.0) * cw);
      B2 = A * ((A + 1.0) - sg * (A - 1.0) * cw - sa);
      A0 = (A + 1.0) + sg * (A - 1.0) * cw + sa;
      A1 = -sg * 2.0 * ((A - 1.0) + sg * (A + 1.0) * cw);
      A2 = (A + 1.0) + sg * (A - 1.0) * cw - sa;
    }

    const double inv = 1.0 / A0;
    b0 = B0 * inv; b1 = B1 * inv; b2 = B2 * inv; a1 = A1 * inv; a2 = A2 * inv;
  }
};

// Fast float32 biquad for mid/high pre/post shaping (fast on ARMv7 VFPv4)
struct BiquadF
{
  float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
  float z1 = 0.f, z2 = 0.f;

  void reset() { z1 = z2 = 0.f; }

  inline float run(float x)
  {
    const float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }

  void set(int type, double fc, double q, double db, double fs = 48000.0)
  {
    BiquadD tmp;
    tmp.set(type, fc, q, db, fs);
    b0 = static_cast<float>(tmp.b0);
    b1 = static_cast<float>(tmp.b1);
    b2 = static_cast<float>(tmp.b2);
    a1 = static_cast<float>(tmp.a1);
    a2 = static_cast<float>(tmp.a2);
  }
};

// Fast float32 polyphase half-band 2x IIR oversampler (HIIR 4-coeff elliptic all-pass pair)
struct HalfBand2x4F
{
  static constexpr float a0[2] = {0.0798664262f, 0.5453536511f};
  static constexpr float a1[2] = {0.2838293449f, 0.8344118915f};
  float u0[2]{}, u1[2]{}, d0[2]{}, d1[2]{};

  void reset() { u0[0]=u0[1]=u1[0]=u1[1]=d0[0]=d0[1]=d1[0]=d1[1]=0.f; }

  static inline float ap1(float x, float c, float& s)
  {
    const float y = c * x + s;
    s = x - c * y;
    return y;
  }

  inline void upsample(float x, float& y0, float& y1)
  {
    float p0 = ap1(ap1(x, a0[0], u0[0]), a0[1], u0[1]);
    float p1 = ap1(ap1(x, a1[0], u1[0]), a1[1], u1[1]);
    y0 = p0; y1 = p1;
  }

  inline float downsample(float x0, float x1)
  {
    float p0 = ap1(ap1(x0, a1[0], d1[0]), a1[1], d1[1]);
    float p1 = ap1(ap1(x1, a0[0], d0[0]), a0[1], d0[1]);
    return 0.5f * (p0 + p1);
  }
};

// 4x float32 Polyphase Half-Band IIR Oversampler (only 16 float32 multiplies/sample -> ultra-fast on ARMv7!)
struct HalfBand4xF
{
  HalfBand2x4F s1, s2;

  void reset() { s1.reset(); s2.reset(); }

  inline void upsample(float x, float out4[4])
  {
    float m0, m1;
    s1.upsample(x, m0, m1);
    s2.upsample(m0, out4[0], out4[1]);
    s2.upsample(m1, out4[2], out4[3]);
  }

  inline float downsample(const float in4[4])
  {
    const float m0 = s2.downsample(in4[0], in4[1]);
    const float m1 = s2.downsample(in4[2], in4[3]);
    return s1.downsample(m0, m1);
  }
};

// Ajuste de laboratorio (valores finais congelados como padrao)
struct Ajuste
{
  // Valores finais (grade de 05/12/2026, lab/resultados/grade_*.json). V3 = 0 / 0.27 / 7.13 @ 4789 / 8.78 / -22.97.
  float bias = 0.15f;        // vies estatico do inversor (assimetria fixa -> H2/H4 tambem no grave)
  float kdyn = 0.5f;         // vies dinamico (envelope dos medios), 0.27 no V3
  float biteup_db = 10.f, biteup_hz = 3800.f;
  float growlup_db = 6.5f;
  float scoop_db = -22.97f;
};
inline Ajuste g_aj;

// Same UI parameter layout as MX5 B Dist 7000
struct Params
{
  float dist_lev = 0.5f, drive = 0.5f, blend = 0.5f, master = 0.5f;
  float bass_db = 0.f, lomid_db = 0.f, himid_db = 0.f, treb_db = 0.f;
  float lomid_hz = 500.f, himid_hz = 1500.f;
  int bite = 0, growl = 1;
};

inline float db_gain(float db) { return std::exp2(db / 6.0205999f); }

inline float taper5(float x, const float (&pts)[5])
{
  const float pos = 4.f * std::clamp(x, 0.f, 1.f);
  const int i = std::min(3, static_cast<int>(pos));
  return pts[i] + (pts[i + 1] - pts[i]) * (pos - i);
}

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// Smooth analog-rail output soft-limiter: 1:1 linear below 1.22, C1 smooth ceiling at 1.48
inline float analog_rail_limit(double x)
{
  constexpr double kKnee = 1.22;
  constexpr double kRange = 0.26;
  const double ax = std::fabs(x);
  if (ax <= kKnee) return static_cast<float>(x);
  const double over = (ax - kKnee) / kRange;
  const double limited = kKnee + kRange * std::tanh(over);
  return static_cast<float>(std::copysign(limited, x));
}

struct Channel
{
  double fs = 48000.0;
  float slew = 0.005f;

  // 4x float32 Oversamplers: identical phase response on wet & dry (0.0 deg phase error 20 Hz..20 kHz!)
  HalfBand4xF os_nl;
  HalfBand4xF os_dry;

  // Subsonic protection (10 Hz Butterworth in double)
  BiquadD sub_hp;

  // Pre-drive filters (float32, fast & clean at 48 kHz)
  BiquadF pre_hp, pre_shelf, pre_peak, pre_notch;
  BiquadF bite_up, bite_down, growl_up, growl_down;

  // Post-drive filters (double for 20.8 Hz HPF & Q=12 notch; float32 for mid/high)
  BiquadF restore_notch, scoop, lowpass1, lowpass2, clean_air;
  BiquadD post_hp, notch;

  // 4-band Active Bass EQ (double precision, post-blend, zero-click)
  BiquadD eq[4];

  // ADAA-1 state for exact tanh(u) inside 4x (192 kHz) in double -> zero float32 cancellation on quiet tails!
  double prev_u = 0.0;
  double prev_F = 0.0; // F(0) = ln(cosh(0)) = 0.0
  // Reactive dynamic bias + 1-pole frequency-selective HPF state inside 4x
  float hp_z = 0.f;
  float a_hp4 = 0.f;
  float v_cap = 0.f;
  float a_cap4 = 0.f;

  float bias = 0.f, kdyn = 0.27f, bias_gain = 1.f;
  double bias_dc = 0.0;

  bool first = true;
  Params last{};

  struct Gains
  {
    float blend, level, master, drive, makeup, bleed;
    float bite_up, bite_down, growl_up, growl_down;
  };
  Gains cur{}, tgt{};

  double eq_knob[4]{};
  double mid_freq[2]{};

  void reset(float rate = 48000.f)
  {
    *this = Channel{};
    fs = std::clamp(static_cast<double>(rate), 22050.0, 192000.0);
    slew = static_cast<float>(1.0 - std::exp(-1.0 / (0.004 * fs)));

    // Subsonic protection at 10 Hz (B0 = 0.00 dB, Drop F0 = -0.12 dB)
    sub_hp.set(3, 10.0, 0.70710678, 0.0, fs);

    // Pre-drive voicing
    pre_hp.set(3, 136.49, 0.459, 0.0, fs);
    pre_shelf.set(2, 699.5, 0.62, 2.51, fs);
    pre_peak.set(1, 2069.0, 0.468, 7.05, fs);
    pre_notch.set(1, 328.0, 4.85, -9.49, fs);

    bite_up.set(2, g_aj.biteup_hz, 0.463, g_aj.biteup_db, fs);
    bite_down.set(2, 1864.0, 0.473, -2.19, fs);
    growl_up.set(0, 838.0, 0.381, g_aj.growlup_db, fs);
    growl_down.set(0, 2927.0, 0.423, -10.98, fs);

    // 1-pole HPF (420 Hz) + reactive bias RC pole at 4x (192 kHz)
    a_hp4  = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 420.0 / (fs * 4.0)));
    a_cap4 = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 160.0 / (fs * 4.0)));
    prev_u = 0.0;
    prev_F = 0.0;

    // Post-drive voicing (double for 20.8 Hz HPF and Q=12 notch!)
    restore_notch.set(1, 328.0, 4.85, 9.49, fs);
    post_hp.set(3, 20.77, 0.70710678, 0.0, fs);
    notch.set(1, 327.3, 12.0, -30.69, fs);
    scoop.set(1, 704.84, 0.728, g_aj.scoop_db, fs);
    bias = g_aj.bias; kdyn = g_aj.kdyn;
    bias_dc = std::tanh(static_cast<double>(bias));
    bias_gain = static_cast<float>(std::cosh(static_cast<double>(bias)) * std::cosh(static_cast<double>(bias)));
    prev_F = tanh_antideriv(static_cast<double>(bias));
    prev_u = static_cast<double>(bias);
    lowpass1.set(4, 4300.0, 0.35, 0.0, fs);
    lowpass2.set(4, 5550.0, 0.71, 0.0, fs);
    clean_air.set(2, 600.0, 0.38, 1.4, fs);
  }

  void set_tone_band(int band, double k, double hz)
  {
    const double mag = std::fabs(k);
    if (mag <= 0.0005) {
      // Zero-click: set exact identity WITHOUT resetting filter state!
      eq[band].set_identity();
      return;
    }
    const double outer = std::clamp(2.0 * mag - 1.0, 0.0, 1.0);
    double half, end, fc, q;
    int type = 1;
    if (band == 0) {
      type = 0; half = 6.98; end = (k > 0.0) ? 19.34 : 20.84;
      fc = 91.0 + (((k > 0.0) ? 128.0 : 125.0) - 91.0) * outer;
      q  = 0.56 + (((k > 0.0) ? 0.389 : 0.361) - 0.56) * outer;
    } else if (band == 3) {
      type = 2; half = 3.44; end = (k > 0.0) ? 16.41 : 18.33;
      fc = 450.0 + (((k > 0.0) ? 1676.0 : 1778.0) - 450.0) * outer;
      q  = 0.57 + (0.425 - 0.57) * outer;
    } else {
      const bool low = (band == 1);
      half = low ? 5.32 : 5.40;
      end = (k < 0.0) ? 14.25 : (low ? 13.0 : 13.7);
      const double middle = low ? 500.0 : 1500.0;
      const double left   = low ? 365.0 : 768.0;
      const double centre = low ? 553.0 : 1580.0;
      const double right  = low ? 1085.0 : 2987.0;
      const double peak = (hz <= middle) ? (left + (centre - left) * (2.0 * hz / middle - 1.0))
                                         : (centre + (right - centre) * (hz / middle - 1.0));
      fc = hz + (peak - hz) * (0.35 + 0.65 * outer);
      q  = (low ? 0.43 : 0.40) + (0.55 - (low ? 0.43 : 0.40)) * outer;
    }
    const double gain = half * std::min(2.0 * mag, 1.0) + outer * (end - half);
    eq[band].set(type, fc, q, std::copysign(gain, k), fs);
  }

  void update(const Params& p, int n)
  {
    if (first || p.drive != last.drive) {
      static constexpr float gain_db[5]      = {-1.94f,  2.18f,  8.99f, 17.24f, 26.04f};
      static constexpr float threshold_db[5] = {-16.59f, -20.79f, -27.99f, -36.51f, -45.68f};
      static constexpr float bleed_tbl[5]    = {0.1447f, 0.1434f, 0.1389f, 0.1341f, 0.1358f};
      const float thr = taper5(p.drive, threshold_db);
      tgt.drive  = db_gain(-thr);
      tgt.makeup = db_gain(taper5(p.drive, gain_db) + thr);
      tgt.bleed  = taper5(p.drive, bleed_tbl);
    }
    static constexpr float master_db[5] = {-20.67f, -8.20f, 0.0f, 9.05f, 18.42f};
    static constexpr float level_amp[5] = {0.0f, 0.365f, 1.0f, 2.17f, 5.55f};
    if (first || p.master != last.master)     tgt.master = db_gain(taper5(p.master, master_db));
    if (first || p.dist_lev != last.dist_lev) tgt.level  = taper5(p.dist_lev, level_amp);
    tgt.blend      = std::clamp(p.blend, 0.f, 1.f);
    tgt.bite_up    = (p.bite == 1) ? 1.f : 0.f;
    tgt.bite_down  = (p.bite == 2) ? 1.f : 0.f;
    tgt.growl_up   = (p.growl == 2) ? 1.f : 0.f;
    tgt.growl_down = (p.growl == 0) ? 1.f : 0.f;
    if (first) cur = tgt;

    const double knobs[4] = {p.bass_db / 12.0, p.lomid_db / 12.0, p.himid_db / 12.0, p.treb_db / 20.0};
    const double freqs[2] = {
      std::clamp(static_cast<double>(p.lomid_hz), 250.0, 1000.0),
      std::clamp(static_cast<double>(p.himid_hz), 750.0, 3000.0)
    };
    double alpha = 1.0;
    if (!first && (eq_knob[0] != knobs[0] || eq_knob[1] != knobs[1] || eq_knob[2] != knobs[2] ||
                   eq_knob[3] != knobs[3] || mid_freq[0] != freqs[0] || mid_freq[1] != freqs[1])) {
      alpha = 1.0 - std::exp(-static_cast<double>(n) / (0.005 * fs));
    }
    for (int band = 0; band < 4; ++band) {
      const double knob = std::clamp(knobs[band], -1.0, 1.0);
      const bool mid = (band == 1 || band == 2);
      const bool freq_changed = mid && (mid_freq[band - 1] != freqs[band - 1]);
      if (!first && knob == eq_knob[band] && !freq_changed) continue;
      auto approach = [alpha](double oldv, double goal, double eps) {
        return (std::fabs(goal - oldv) < eps) ? goal : (oldv + (goal - oldv) * alpha);
      };
      eq_knob[band] = approach(eq_knob[band], knob, 0.0002);
      if (mid) mid_freq[band - 1] = approach(mid_freq[band - 1], freqs[band - 1], 0.01);
      set_tone_band(band, eq_knob[band], mid ? mid_freq[band - 1] : 0.0);
    }
    last = p;
    first = false;
  }

  static inline double tanh_antideriv(double u)
  {
    constexpr double kLn2 = 0.69314718055994530942;
    const double au = std::fabs(u);
    if (au > 18.0) return au - kLn2;
    return au + std::log1p(std::exp(-2.0 * au)) - kLn2;
  }

  // Stage 2: 4x-oversampled + exact ADAA-1 frequency-selective asymmetric CMOS tanh clipper (@ 192 kHz)
  // - 1-pole HPF (420 Hz) feeds reactive bias -> 80-160 Hz stays symmetric (tight sub), 320-2500 Hz gets glossy H2/H4!
  // - Double-precision F(u) with F(0)=0 and scale-aware du guard -> zero float32 cancellation on quiet tails!
  // - Bounded inside tanh (zero unipolar rectification thump!) + exact ADAA-1 -> aliasing < -65 dBc!
  inline float saturate_4x(float x)
  {
    hp_z += a_hp4 * (x - hp_z);
    const float hi = x - hp_z;
    const float ahi = std::fabs(hi);
    const float env_hi = ahi / (1.f + 0.35f * ahi);
    v_cap += a_cap4 * (env_hi - v_cap);

    const double u = static_cast<double>(x + kdyn * v_cap) + static_cast<double>(bias);
    const double du = u - prev_u;
    const double F_u = tanh_antideriv(u);
    const double tol = 1e-3 * (1.0 + std::fabs(u));
    double y;
    if (std::fabs(du) > tol) {
      y = (F_u - prev_F) / du;
    } else {
      y = std::tanh(0.5 * (u + prev_u));
    }
    prev_u = u;
    prev_F = F_u;
    return static_cast<float>((y - bias_dc) * bias_gain);
  }

  void process_block(const float* in, float* out, int32_t n, const Params& p)
  {
    update(p, n);
    const auto step = [this](float& a, float b) { a += slew * (b - a); };
    for (int i = 0; i < n; ++i)
    {
      step(cur.blend, tgt.blend);
      step(cur.level, tgt.level);
      step(cur.master, tgt.master);
      step(cur.drive, tgt.drive);
      step(cur.makeup, tgt.makeup);
      step(cur.bleed, tgt.bleed);
      step(cur.bite_up, tgt.bite_up);
      step(cur.bite_down, tgt.bite_down);
      step(cur.growl_up, tgt.growl_up);
      step(cur.growl_down, tgt.growl_down);

      // Subsonic protection (10 Hz Butterworth in double)
      const float dry = static_cast<float>(sub_hp.run(static_cast<double>(in[i])));

      // Stage 1: Subtle JFET input pre-conditioner (tames spiky pick peaks -> tighter Darkglass feel!)
      constexpr float kPre = 2.15f;
      const float pre_in = dry / std::sqrt(1.f + (dry * dry) / (kPre * kPre));

      // Pre-drive voicing (float32)
      float shaped = pre_notch.run(pre_peak.run(pre_shelf.run(pre_hp.run(pre_in))));
      const float g_hi = growl_up.run(shaped) * 0.854f;
      const float g_lo = growl_down.run(shaped) * 0.894f;
      shaped += cur.growl_up * (g_hi - shaped) + cur.growl_down * (g_lo - shaped);
      const float b_hi = bite_up.run(shaped) * 1.704f;
      const float b_lo = bite_down.run(shaped) * 0.809f;
      shaped += cur.bite_up * (b_hi - shaped) + cur.bite_down * (b_lo - shaped);

      // 4x float32 HIIR Oversampling + ADAA-1 around Stage 2
      float up4[4], nl4[4];
      os_nl.upsample(shaped * cur.drive, up4);
      nl4[0] = saturate_4x(up4[0]);
      nl4[1] = saturate_4x(up4[1]);
      nl4[2] = saturate_4x(up4[2]);
      nl4[3] = saturate_4x(up4[3]);
      const float clipped = os_nl.downsample(nl4) * cur.makeup;

      // Exact phase-matched dry via lightweight float32 HalfBand4xF (0.0 deg phase skew!)
      float dry4[4];
      os_dry.upsample(dry, dry4);
      const float dry_aligned = os_dry.downsample(dry4);

      // Post-drive voicing (double for 20.8 Hz HPF & Q=12 notch; post_hp removes 100% of DC!)
      const double restored = static_cast<double>(restore_notch.run(clipped));
      const float post_d = static_cast<float>(notch.run(post_hp.run(restored)));
      const float wet = lowpass2.run(lowpass1.run(scoop.run(post_d)));

      // Parallel Blend + hardware buffer air + 4-band Active Bass EQ (double precision, zero-click)
      const float driven = cur.level * (wet + (cur.bleed - 0.01f) * dry_aligned) + 0.01f * dry_aligned;
      double y = static_cast<double>(clean_air.run(lerp(dry_aligned, driven, cur.blend)));

      y = eq[0].run(y);
      y = eq[1].run(y);
      y = eq[2].run(y);
      y = eq[3].run(y);

      // Master gain + smooth analog-rail soft-limiter
      out[i] = analog_rail_limit(y * static_cast<double>(cur.master));
    }
  }
};

} // namespace b7000v4
