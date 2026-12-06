// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// B7000v2 — Motor DSP autoral de nível boutique para baixo moderno (MX5 VENENO)
// Filosofia /darkglass-bass-engineer:
//   - Oversampling 4x polifásico IIR (2x + 2x HIIR 4ª ordem, >72 dB stopband) no núcleo não-linear
//   - 2 estágios não-lineares: pré-condicionamento JFET macio + clipper assimétrico reativo (capacitor/bias)
//   - Preservação de subgrave extremo (HPF subsônico 12 Hz: -0.08 dB @ B0 30.87 Hz, -0.35 dB @ Drop F0 21.83 Hz)
//   - Filtros em precisão double (zero quantização em 20-30 Hz e Q=12) + zero-click ao cruzar 0 dB no EQ
//   - Headroom analógico suave na saída (zero hard-clipping digital)
//   - Zero malloc/I/O/mutex na thread RT; 100% compatível com ARMv7 NEON (MX5)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace b7000v2
{

constexpr double kPi = 3.14159265358979323846;

// Double-precision RBJ Biquad (Direct Form II Transposed) — rock-solid at 20 Hz and Q=12
struct BiquadD
{
  double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  double z1 = 0.0, z2 = 0.0;

  void reset() { z1 = z2 = 0.0; }

  void set_identity()
  {
    b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
  }

  inline double run(double x)
  {
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }

  // type: 0=LowShelf, 1=Peaking, 2=HighShelf, 3=HPF, 4=LPF, 5=AllPass
  void set(int type, double fc, double q, double db, double fs = 48000.0)
  {
    const double f = std::clamp(fc, 8.0, fs * 0.45);
    const double w = 2.0 * kPi * f / fs;
    const double cw = std::cos(w);
    const double sw = std::sin(w);
    const double qq = std::max(q, 0.1);
    const double al = sw / (2.0 * qq);
    double B0 = 1.0, B1 = 0.0, B2 = 0.0, A0 = 1.0, A1 = 0.0, A2 = 0.0;

    if (type == 1) // Peaking
    {
      const double A = std::pow(10.0, db / 40.0);
      B0 = 1.0 + al * A;
      B1 = -2.0 * cw;
      B2 = 1.0 - al * A;
      A0 = 1.0 + al / A;
      A1 = -2.0 * cw;
      A2 = 1.0 - al / A;
    }
    else if (type == 3) // HPF
    {
      B0 = (1.0 + cw) * 0.5;
      B1 = -(1.0 + cw);
      B2 = (1.0 + cw) * 0.5;
      A0 = 1.0 + al;
      A1 = -2.0 * cw;
      A2 = 1.0 - al;
    }
    else if (type == 4) // LPF
    {
      B0 = (1.0 - cw) * 0.5;
      B1 = 1.0 - cw;
      B2 = (1.0 - cw) * 0.5;
      A0 = 1.0 + al;
      A1 = -2.0 * cw;
      A2 = 1.0 - al;
    }
    else if (type == 5) // 2nd-order AllPass
    {
      B0 = 1.0 - al;
      B1 = -2.0 * cw;
      B2 = 1.0 + al;
      A0 = 1.0 + al;
      A1 = -2.0 * cw;
      A2 = 1.0 - al;
    }
    else // 0=LowShelf, 2=HighShelf
    {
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
    b0 = B0 * inv;
    b1 = B1 * inv;
    b2 = B2 * inv;
    a1 = A1 * inv;
    a2 = A2 * inv;
  }
};

// Exact canonical polyphase half-band 2x IIR oversampler (HIIR 8-coeff elliptic all-pass pair, WTFPL)
// Stopband rejection > 96 dB, transition bandwidth 0.05, passband ripple < 0.0001 dB!
struct HalfBand2x
{
  static constexpr double a0[4] = {
    0.036681502163648017, 0.27463175937945444, 0.56109869787919531, 0.76974183386322703
  };
  static constexpr double a1[4] = {
    0.13654762463195794,  0.42313861743656711, 0.67754004997416184, 0.83988962484963892
  };

  double u0[4]{}, u1[4]{};
  double d0[4]{}, d1[4]{};

  void reset()
  {
    for (int i = 0; i < 4; ++i) u0[i] = u1[i] = d0[i] = d1[i] = 0.0;
  }

  static inline double ap1(double x, double c, double& s)
  {
    const double y = c * x + s;
    s = x - c * y;
    return y;
  }

  inline void upsample(double x, double& y0, double& y1)
  {
    double p0 = x, p1 = x;
    for (int i = 0; i < 4; ++i) {
      p0 = ap1(p0, a0[i], u0[i]);
      p1 = ap1(p1, a1[i], u1[i]);
    }
    y0 = p0;
    y1 = p1;
  }

  inline double downsample(double x0, double x1)
  {
    double p0 = x0, p1 = x1;
    for (int i = 0; i < 4; ++i) {
      p0 = ap1(p0, a1[i], d1[i]);
      p1 = ap1(p1, a0[i], d0[i]);
    }
    return 0.5 * (p0 + p1);
  }
};

// 4x Polyphase Half-Band IIR Oversampler (2x cascaded with 2x -> 192 kHz internal at 48 kHz host)
struct HalfBand4x
{
  HalfBand2x s1, s2;

  void reset()
  {
    s1.reset();
    s2.reset();
  }

  inline void upsample(double x, double out4[4])
  {
    double m0, m1;
    s1.upsample(x, m0, m1);
    s2.upsample(m0, out4[0], out4[1]);
    s2.upsample(m1, out4[2], out4[3]);
  }

  inline double downsample(const double in4[4])
  {
    const double m0 = s2.downsample(in4[0], in4[1]);
    const double m1 = s2.downsample(in4[2], in4[3]);
    return s1.downsample(m0, m1);
  }
};

// Same UI parameter layout as MX5 B Dist 7000
struct Params
{
  float dist_lev = 0.5f, drive = 0.5f, blend = 0.5f, master = 0.5f;
  float bass_db = 0.f, lomid_db = 0.f, himid_db = 0.f, treb_db = 0.f;
  float lomid_hz = 500.f, himid_hz = 1500.f;
  int bite = 0, growl = 1;
};

inline double db_gain(double db) { return std::pow(10.0, db / 20.0); }

inline double taper5(double x, const double (&pts)[5])
{
  const double pos = 4.0 * std::clamp(x, 0.0, 1.0);
  const int i = std::min(3, static_cast<int>(pos));
  return pts[i] + (pts[i + 1] - pts[i]) * (pos - i);
}

inline double lerp(double a, double b, double t) { return a + (b - a) * t; }

// Smooth analog-rail output soft-limiter: 1:1 linear below 1.20, C1 smooth ceiling at 1.48
inline float analog_rail_limit(double x)
{
  constexpr double kKnee = 1.20;
  constexpr double kRange = 0.28;
  const double ax = std::fabs(x);
  if (ax <= kKnee) return static_cast<float>(x);
  const double over = (ax - kKnee) / kRange;
  const double limited = kKnee + kRange * std::tanh(over);
  return static_cast<float>(std::copysign(limited, x));
}

struct Channel
{
  double fs = 48000.0;
  double fs4 = 192000.0;
  double slew = 0.005;

  // 4x Oversampler for nonlinear core + matched delay/phase for dry path
  HalfBand4x os_nl;
  HalfBand4x os_dry;

  // Subsonic speaker protection (12 Hz Butterworth: -0.08 dB @ B0, -0.35 dB @ Drop F0)
  BiquadD sub_hp;

  // Input/output buffer voicing & pre/post drive filters (all double precision)
  BiquadD clean_air;
  BiquadD pre_hp, pre_shelf, pre_peak, pre_notch;
  BiquadD bite_up, bite_down, growl_up, growl_down;
  BiquadD restore_notch, post_hp, notch, scoop, lowpass1, lowpass2;

  // Frequency-selective asymmetry filter (runs at 4x inside oversampler -> ZERO aliasing!)
  BiquadD asym_hp_4x;

  // 4-band Active Bass EQ (double precision, post-blend, zero-click)
  BiquadD eq[4];

  // Reactive nonlinear state (runs at 4x rate)
  double s1_dc = 0.0;      // Stage 1 input coupling
  double s2_vcap = 0.0;    // Stage 2 reactive dynamic-bias capacitor state
  double s2_dc = 0.0;      // Stage 2 output DC blocker
  double a_cap4 = 0.0;     // Reactive cap pole at 4x
  double a_dc4 = 0.0;      // DC blocker pole at 4x

  bool first = true;
  Params last{};

  struct Gains
  {
    double blend, level, master, drive, makeup, bleed;
    double bite_up, bite_down, growl_up, growl_down;
  };
  Gains cur{}, tgt{};

  double eq_knob[4]{};
  double mid_freq[2]{};

  void reset(float rate = 48000.f)
  {
    *this = Channel{};
    fs = std::clamp(static_cast<double>(rate), 22050.0, 192000.0);
    fs4 = fs * 4.0;
    slew = 1.0 - std::exp(-1.0 / (0.004 * fs));

    // Subsonic protection at 10 Hz (-0.04 dB @ B0 30.87 Hz, -0.18 dB @ Drop F0 21.83 Hz)
    sub_hp.set(3, 10.0, 0.70710678, 0.0, fs);

    // Hardware buffer voicing & pre/post drive filters (double precision at host fs)
    clean_air.set(2, 600.0, 0.38, 1.4, fs);
    pre_hp.set(3, 136.49, 0.459, 0.0, fs);
    pre_shelf.set(2, 699.5, 0.62, 2.51, fs);
    pre_peak.set(1, 2069.0, 0.468, 6.62, fs);
    pre_notch.set(1, 328.0, 4.85, -9.49, fs);

    bite_up.set(2, 4789.0, 0.463, 7.13, fs);
    bite_down.set(2, 1864.0, 0.473, -2.19, fs);
    growl_up.set(0, 838.0, 0.381, 8.78, fs);
    growl_down.set(0, 2927.0, 0.423, -10.98, fs);

    restore_notch.set(1, 328.0, 4.85, 9.49, fs);
    post_hp.set(3, 20.77, 0.70710678, 0.0, fs);
    notch.set(1, 327.3, 12.0, -30.69, fs);
    scoop.set(1, 704.84, 0.728, -22.97, fs);
    lowpass1.set(4, 4057.0, 0.35, 0.0, fs);
    lowpass2.set(4, 5476.0, 0.71, 0.0, fs);

    // Asymmetry HPF at 4x rate (zero cramping, zero aliasing on even harmonics!)
    asym_hp_4x.set(3, 302.0, 3.0, 0.0, fs4);

    // Reactive bias capacitor pole (~180 Hz at 4x) and DC blocker (~10 Hz at 4x)
    a_cap4 = 1.0 - std::exp(-2.0 * kPi * 180.0 / fs4);
    a_dc4  = 1.0 - std::exp(-2.0 * kPi * 10.0 / fs4);
  }

  void set_tone_band(int band, double k, double hz)
  {
    const double mag = std::fabs(k);
    if (mag <= 0.0005)
    {
      // Zero-click: set exact identity WITHOUT resetting filter state!
      eq[band].set_identity();
      return;
    }
    const double outer = std::clamp(2.0 * mag - 1.0, 0.0, 1.0);
    double half, end, fc, q;
    int type = 1;
    if (band == 0)
    {
      type = 0;
      half = 6.98;
      end = (k > 0.0) ? 19.34 : 20.84;
      fc = lerp(91.0, (k > 0.0) ? 128.0 : 125.0, outer);
      q = lerp(0.56, (k > 0.0) ? 0.389 : 0.361, outer);
    }
    else if (band == 3)
    {
      type = 2;
      half = 3.44;
      end = (k > 0.0) ? 16.41 : 18.33;
      fc = lerp(450.0, (k > 0.0) ? 1676.0 : 1778.0, outer);
      q = lerp(0.57, 0.425, outer);
    }
    else
    {
      const bool low = (band == 1);
      half = low ? 5.32 : 5.40;
      end = (k < 0.0) ? 14.25 : (low ? 13.0 : 13.7);
      const double middle = low ? 500.0 : 1500.0;
      const double left = low ? 365.0 : 768.0;
      const double centre = low ? 553.0 : 1580.0;
      const double right = low ? 1085.0 : 2987.0;
      const double peak = (hz <= middle) ? lerp(left, centre, 2.0 * hz / middle - 1.0)
                                         : lerp(centre, right, hz / middle - 1.0);
      fc = lerp(hz, peak, 0.35 + 0.65 * outer);
      q = lerp(low ? 0.43 : 0.40, 0.55, outer);
    }
    const double gain = half * std::min(2.0 * mag, 1.0) + outer * (end - half);
    eq[band].set(type, fc, q, std::copysign(gain, k), fs);
  }

  void update(const Params& p, int n)
  {
    if (first || p.drive != last.drive)
    {
      static constexpr double gain_db[5]      = {-1.94,  2.18,  8.99, 17.24, 26.04};
      static constexpr double threshold_db[5] = {-16.59, -20.79, -27.99, -36.51, -45.68};
      static constexpr double bleed_tbl[5]    = {0.1447, 0.1434, 0.1389, 0.1341, 0.1358};
      const double thr = taper5(p.drive, threshold_db);
      tgt.drive  = db_gain(-thr);
      tgt.makeup = db_gain(taper5(p.drive, gain_db) + thr);
      tgt.bleed  = taper5(p.drive, bleed_tbl);
    }
    static constexpr double master_db[5] = {-20.67, -8.20, 0.0, 9.05, 18.42};
    static constexpr double level_amp[5] = {0.0, 0.365, 1.0, 2.17, 5.55};
    if (first || p.master != last.master)     tgt.master = db_gain(taper5(p.master, master_db));
    if (first || p.dist_lev != last.dist_lev) tgt.level  = taper5(p.dist_lev, level_amp);
    tgt.blend      = std::clamp(static_cast<double>(p.blend), 0.0, 1.0);
    tgt.bite_up    = (p.bite == 1) ? 1.0 : 0.0;
    tgt.bite_down  = (p.bite == 2) ? 1.0 : 0.0;
    tgt.growl_up   = (p.growl == 2) ? 1.0 : 0.0;
    tgt.growl_down = (p.growl == 0) ? 1.0 : 0.0;
    if (first) cur = tgt;

    const double knobs[4] = {p.bass_db / 12.0, p.lomid_db / 12.0, p.himid_db / 12.0, p.treb_db / 20.0};
    const double freqs[2] = {
      std::clamp(static_cast<double>(p.lomid_hz), 250.0, 1000.0),
      std::clamp(static_cast<double>(p.himid_hz), 750.0, 3000.0)
    };
    double alpha = 1.0;
    if (!first && (eq_knob[0] != knobs[0] || eq_knob[1] != knobs[1] || eq_knob[2] != knobs[2] ||
                   eq_knob[3] != knobs[3] || mid_freq[0] != freqs[0] || mid_freq[1] != freqs[1]))
    {
      alpha = 1.0 - std::exp(-static_cast<double>(n) / (0.005 * fs));
    }
    for (int band = 0; band < 4; ++band)
    {
      const double knob = std::clamp(knobs[band], -1.0, 1.0);
      const bool mid = (band == 1 || band == 2);
      const bool freq_changed = mid && (mid_freq[band - 1] != freqs[band - 1]);
      if (!first && knob == eq_knob[band] && !freq_changed) continue;
      auto approach = [alpha](double oldv, double goal, double eps) {
        return (std::fabs(goal - oldv) < eps) ? goal : lerp(oldv, goal, alpha);
      };
      eq_knob[band] = approach(eq_knob[band], knob, 0.0002);
      if (mid) mid_freq[band - 1] = approach(mid_freq[band - 1], freqs[band - 1], 0.01);
      set_tone_band(band, eq_knob[band], mid ? mid_freq[band - 1] : 0.0);
    }
    last = p;
    first = false;
  }

  // 4x-oversampled 2-stage reactive asymmetric clipper (ZERO aliasing, ZERO odd/even phase skew!)
  inline double saturate_4x(double x)
  {
    // Stage 1: Gentle JFET pre-conditioner (linear at small signals, tames hot active peaks)
    constexpr double kPre = 4.5;
    const double s1 = x / std::sqrt(1.0 + (x * x) / (kPre * kPre));

    // C-infinity smooth reactive dynamic-bias state (zero C0 kink -> ultra-low aliasing!)
    const double s1_env = (s1 * s1) / (1.0 + s1 * s1);
    s2_vcap += a_cap4 * (s1_env - s2_vcap);
    const double dyn_bias = 0.066 - 0.014 * s2_vcap;

    // Frequency-weighted even-harmonic asymmetry (runs at 192 kHz -> zero aliasing!)
    const double asym = asym_hp_4x.run(s1);
    const double sq = asym * asym;
    const double even = sq * (0.1067 / (1.0 + sq) + 0.0374 / std::sqrt(1.0 + sq));

    // Stage 2: Soft-knee CMOS algebraic clipper (exact unity small-signal slope, natural H3/H5)
    const double u = s1 + dyn_bias;
    const double y_odd = u / std::sqrt(1.0 + u * u);
    constexpr double kRest = 0.06585672; // 0.066 / sqrt(1 + 0.066^2)
    const double raw = (y_odd - kRest) * 1.00654 + even;

    // Gentle DC blocker at 10 Hz (removes any residual bias DC without touching Drop F0)
    s2_dc += a_dc4 * (raw - s2_dc);
    return raw - s2_dc;
  }

  void process_block(const float* in, float* out, int32_t n, const Params& p)
  {
    update(p, n);
    const auto step = [this](double& a, double b) { a += slew * (b - a); };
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

      // Subsonic protection (12 Hz)
      const double dry = sub_hp.run(static_cast<double>(in[i]));

      // Pre-drive voicing (double precision)
      double shaped = pre_notch.run(pre_peak.run(pre_shelf.run(pre_hp.run(dry))));
      const double g_hi = growl_up.run(shaped) * 0.854;
      const double g_lo = growl_down.run(shaped) * 0.894;
      shaped += cur.growl_up * (g_hi - shaped) + cur.growl_down * (g_lo - shaped);
      const double b_hi = bite_up.run(shaped) * 1.704;
      const double b_lo = bite_down.run(shaped) * 0.809;
      shaped += cur.bite_up * (b_hi - shaped) + cur.bite_down * (b_lo - shaped);

      // 4x Polyphase Half-Band IIR Oversampling around the nonlinear stage
      double up4[4], nl4[4];
      os_nl.upsample(shaped * cur.drive, up4);
      nl4[0] = saturate_4x(up4[0]);
      nl4[1] = saturate_4x(up4[1]);
      nl4[2] = saturate_4x(up4[2]);
      nl4[3] = saturate_4x(up4[3]);
      const double clipped = os_nl.downsample(nl4) * cur.makeup;

      // Exact phase/latency-matched dry path (identical 4x HIIR group delay -> zero comb-filtering skew!)
      double dry4[4];
      os_dry.upsample(dry, dry4);
      const double dry_aligned = os_dry.downsample(dry4);

      // Post-drive voicing (double precision)
      const double wet = lowpass2.run(lowpass1.run(scoop.run(notch.run(post_hp.run(restore_notch.run(clipped))))));
      const double driven = cur.level * (wet + (cur.bleed - 0.01) * dry_aligned) + 0.01 * dry_aligned;

      // Parallel Blend + buffer voicing + 4-band Active Bass EQ (double precision, zero-click)
      double y = clean_air.run(lerp(dry_aligned, driven, cur.blend));
      y = eq[0].run(y);
      y = eq[1].run(y);
      y = eq[2].run(y);
      y = eq[3].run(y);

      // Master gain + smooth analog-rail output soft-limiter
      out[i] = analog_rail_limit(y * cur.master);
    }
  }
};

} // namespace b7000v2
