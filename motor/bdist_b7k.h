// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace bdist_b7k
{

constexpr float kPi = 3.14159265358979323846f;

struct Biquad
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

  // type: 0=LowShelf, 1=Peaking, 2=HighShelf, 3=HPF, 4=LPF
  void set(int type, float fc, float q, float db, float fs = 48000.f)
  {
    const float f = std::clamp(fc, 10.f, fs * 0.45f);
    const float w = 2.f * kPi * f / fs;
    const float cw = std::cos(w);
    const float sw = std::sin(w);
    const float qq = std::max(q, 0.1f);
    const float al = sw / (2.f * qq);
    float B0 = 1.f, B1 = 0.f, B2 = 0.f, A0 = 1.f, A1 = 0.f, A2 = 0.f;

    if (type == 1) // Peaking
    {
      const float A = std::pow(10.f, db / 40.f);
      B0 = 1.f + al * A;
      B1 = -2.f * cw;
      B2 = 1.f - al * A;
      A0 = 1.f + al / A;
      A1 = -2.f * cw;
      A2 = 1.f - al / A;
    }
    else if (type == 3) // HPF
    {
      B0 = (1.f + cw) * 0.5f;
      B1 = -(1.f + cw);
      B2 = (1.f + cw) * 0.5f;
      A0 = 1.f + al;
      A1 = -2.f * cw;
      A2 = 1.f - al;
    }
    else if (type == 4) // LPF
    {
      B0 = (1.f - cw) * 0.5f;
      B1 = 1.f - cw;
      B2 = (1.f - cw) * 0.5f;
      A0 = 1.f + al;
      A1 = -2.f * cw;
      A2 = 1.f - al;
    }
    else // 0=LowShelf, 2=HighShelf (Q=0.7071 == Butterworth S=1.0)
    {
      const float A = std::pow(10.f, db / 40.f);
      const float sa = 2.f * std::sqrt(A) * al;
      const float sg = (type == 0) ? 1.f : -1.f;
      B0 = A * ((A + 1.f) - sg * (A - 1.f) * cw + sa);
      B1 = sg * 2.f * A * ((A - 1.f) - sg * (A + 1.f) * cw);
      B2 = A * ((A + 1.f) - sg * (A - 1.f) * cw - sa);
      A0 = (A + 1.f) + sg * (A - 1.f) * cw + sa;
      A1 = -sg * 2.f * ((A - 1.f) + sg * (A + 1.f) * cw);
      A2 = (A + 1.f) + sg * (A - 1.f) * cw - sa;
    }

    const float inv = 1.f / A0;
    b0 = B0 * inv;
    b1 = B1 * inv;
    b2 = B2 * inv;
    a1 = A1 * inv;
    a2 = A2 * inv;
  }
};

// Parallel clean/drive model calibrated at 48 kHz. UI values are in MX5 units.
struct Params
{
  float dist_lev = 0.5f, drive = 0.5f, blend = 0.5f, master = 0.5f;
  float bass_db = 0.f, lomid_db = 0.f, himid_db = 0.f, treb_db = 0.f;
  float lomid_hz = 500.f, himid_hz = 1500.f;
  int bite = 0, growl = 1;
};

inline float db_gain(float db) { return std::exp2(db / 6.0206f); }

inline float taper(float x, const float (&points)[5])
{
  const float pos = 4.f * std::clamp(x, 0.f, 1.f);
  const int i = std::min(3, static_cast<int>(pos));
  return points[i] + (points[i + 1] - points[i]) * (pos - i);
}

inline float interpolate(float a, float b, float t) { return a + (b - a) * t; }

struct Channel
{
  float fs = 48000.f, slew = .005f;
  Biquad clean_air, pre_hp, pre_shelf, pre_peak, post_hp, notch, scoop, lowpass1, lowpass2;
  Biquad pre_notch, restore_notch, asym_hp;
  Biquad bite_up, bite_down, growl_up, growl_down, eq[4];
  // Bias cancels analytically at rest. The divided difference avoids subtracting nearly equal roots.
  static constexpr float bias = .066f;
  float prev = bias, prev_root = std::sqrt(1.f + bias*bias);
  bool first = true;
  Params last{};
  struct Gains {
    float blend, level, master, drive, makeup, bleed, bite_up, bite_down, growl_up, growl_down;
  };
  Gains current{}, target{};
  float eq_knob[4]{}, mid_freq[2]{};
  bool eq_active[4]{};

  void reset(float rate = 48000.f)
  {
    *this = Channel{};
    fs = std::clamp(rate, 22050.f, 192000.f);
    slew = 1.f - std::exp(-1.f / (.004f * fs));
    clean_air.set(2, 600.f, .38f, 1.4f, fs);
    pre_hp.set(3, 136.49f, .459f, 0.f, fs);
    pre_shelf.set(2, 699.5f, .62f, 2.51f, fs);
    pre_peak.set(1, 2069.f, .468f, 6.62f, fs);
    post_hp.set(3, 20.77f, .707f, 0.f, fs);
    notch.set(1, 327.3f, 12.f, -30.69f, fs);
    scoop.set(1, 704.84f, .728f, -22.97f, fs);
    lowpass1.set(4, 4057.f, .35f, 0.f, fs);
    lowpass2.set(4, 5476.f, .71f, 0.f, fs);
    // Split the rejection around 328 Hz across the clipping stage. The inverse
    // restores the small-signal response while changing the harmonics of played notes.
    pre_notch.set(1,328.f,4.85f,-9.49f,fs);
    restore_notch.set(1,328.f,4.85f,9.49f,fs);
    asym_hp.set(3,302.f,3.f,0.f,fs);
    bite_up.set(2, 4789.f, .463f, 7.13f, fs);
    bite_down.set(2, 1864.f, .473f, -2.19f, fs);
    growl_up.set(0, 838.f, .381f, 8.78f, fs);
    growl_down.set(0, 2927.f, .423f, -10.98f, fs);
  }

  // Centre frequencies and widths vary with the tone pot as well as its gain.
  void tone(int band, float k, float hz)
  {
    const float mag = std::fabs(k), outer = std::clamp(2.f*mag - 1.f, 0.f, 1.f);
    eq_active[band] = mag > .0005f;
    if (!eq_active[band]) { eq[band].reset(); return; }
    float half, end, fc, q;
    int type = 1;
    if (band == 0) {
      type = 0; half = 6.98f; end = k > 0.f ? 19.34f : 20.84f;
      fc = interpolate(91.f, k > 0.f ? 128.f : 125.f, outer);
      q = interpolate(.56f, k > 0.f ? .389f : .361f, outer);
    } else if (band == 3) {
      type = 2; half = 3.44f; end = k > 0.f ? 16.41f : 18.33f;
      fc = interpolate(450.f, k > 0.f ? 1676.f : 1778.f, outer);
      q = interpolate(.57f, .425f, outer);
    } else {
      const bool low = band == 1;
      half = low ? 5.32f : 5.40f;
      end = k < 0.f ? 14.25f : (low ? 13.f : 13.7f);
      const float middle = low ? 500.f : 1500.f;
      const float left = low ? 365.f : 768.f, centre = low ? 553.f : 1580.f;
      const float right = low ? 1085.f : 2987.f;
      const float peak = hz <= middle ? interpolate(left, centre, 2.f*hz/middle - 1.f)
                                      : interpolate(centre, right, hz/middle - 1.f);
      fc = interpolate(hz, peak, .35f + .65f*outer);
      q = interpolate(low ? .43f : .40f, .55f, outer);
    }
    const float gain = half*std::min(2.f*mag, 1.f) + outer*(end-half);
    eq[band].set(type, fc, q, std::copysign(gain, k), fs);
  }

  void update(const Params& p, int n)
  {
    if (first || p.drive != last.drive) {
      static constexpr float gain_db[] = {-1.94f, 2.18f, 8.99f, 17.24f, 26.04f};
      static constexpr float threshold_db[] = {-16.59f, -20.79f, -27.99f, -36.51f, -45.68f};
      static constexpr float bleed[] = {.1447f,.1434f,.1389f,.1341f,.1358f};
      const float threshold = taper(p.drive, threshold_db);
      target.drive = db_gain(-threshold);
      target.makeup = db_gain(taper(p.drive, gain_db) + threshold);
      target.bleed = taper(p.drive, bleed);
    }
    static constexpr float master_db[] = {-20.67f,-8.20f,0.f,9.05f,18.42f};
    static constexpr float level_amp[] = {0.f,.365f,1.f,2.17f,5.55f};
    if (first || p.master != last.master) target.master = db_gain(taper(p.master, master_db));
    if (first || p.dist_lev != last.dist_lev) target.level = taper(p.dist_lev, level_amp);
    target.blend = std::clamp(p.blend,0.f,1.f);
    target.bite_up = p.bite == 1; target.bite_down = p.bite == 2;
    target.growl_up = p.growl == 2; target.growl_down = p.growl == 0;
    if (first) current = target;
    const float knobs[] = {p.bass_db/12.f,p.lomid_db/12.f,p.himid_db/12.f,p.treb_db/20.f};
    const float freqs[] = {std::clamp(p.lomid_hz,250.f,1000.f),std::clamp(p.himid_hz,750.f,3000.f)};
    // Smooth parameter changes across blocks; settled rigs skip coefficient calculations.
    float alpha = 1.f;
    if (!first && (eq_knob[0]!=knobs[0] || eq_knob[1]!=knobs[1] || eq_knob[2]!=knobs[2] ||
        eq_knob[3]!=knobs[3] || mid_freq[0]!=freqs[0] || mid_freq[1]!=freqs[1]))
      alpha = 1.f - std::exp(-n/(.005f*fs));
    for (int band=0; band<4; ++band) {
      const float knob = std::clamp(knobs[band],-1.f,1.f);
      const bool mid = band==1 || band==2;
      const bool freq_changed = mid && mid_freq[band-1]!=freqs[band-1];
      if (!first && knob==eq_knob[band] && !freq_changed) continue;
      auto approach = [alpha](float old, float goal, float eps) {
        return std::fabs(goal-old)<eps ? goal : interpolate(old,goal,alpha);
      };
      eq_knob[band] = approach(eq_knob[band],knob,.0002f);
      if (mid) mid_freq[band-1] = approach(mid_freq[band-1],freqs[band-1],.01f);
      tone(band,eq_knob[band],mid ? mid_freq[band-1] : 0.f);
    }
    last = p; first = false;
  }

  inline float saturate(float x)
  {
    const float asymmetric = asym_hp.run(x);
    const float square = asymmetric*asymmetric;
    const float even = square*(.1067f/(1.f+square) + .0374f/std::sqrt(1.f+square));
    const float u = x + bias, root = std::sqrt(1.f+u*u);
    const float y = (u+prev)/(root+prev_root);
    prev=u; prev_root=root;
    constexpr float rest = .06585672f;
    return (y-rest)*1.00654f + even;
  }

  void process_block(const float* in, float* out, int32_t n, const Params& p)
  {
    update(p,n);
    const auto step = [this](float& a,float b) { a += slew*(b-a); };
    for (int i=0; i<n; ++i) {
      step(current.blend,target.blend); step(current.level,target.level);
      step(current.master,target.master); step(current.drive,target.drive);
      step(current.makeup,target.makeup); step(current.bleed,target.bleed);
      step(current.bite_up,target.bite_up); step(current.bite_down,target.bite_down);
      step(current.growl_up,target.growl_up); step(current.growl_down,target.growl_down);
      const float dry = in[i];
      float shaped = pre_notch.run(pre_peak.run(pre_shelf.run(pre_hp.run(dry))));
      const float growl_hi = growl_up.run(shaped)*.854f, growl_lo = growl_down.run(shaped)*.894f;
      shaped += current.growl_up*(growl_hi-shaped) + current.growl_down*(growl_lo-shaped);
      const float bite_hi = bite_up.run(shaped)*1.704f, bite_lo = bite_down.run(shaped)*.809f;
      shaped += current.bite_up*(bite_hi-shaped) + current.bite_down*(bite_lo-shaped);
      const float clipped = saturate(shaped*current.drive)*current.makeup;
      const float wet = lowpass2.run(lowpass1.run(scoop.run(notch.run(post_hp.run(restore_notch.run(clipped))))));
      const float driven = current.level*(wet + (current.bleed-.01f)*dry) + .01f*dry;
      float y = clean_air.run(interpolate(dry,driven,current.blend));
      for (int band=0; band<4; ++band) if (eq_active[band]) y=eq[band].run(y);
      out[i] = std::clamp(y*current.master,-1.5f,1.5f);
    }
  }
};
} // namespace bdist_b7k
