// ARMv7 NEON QEMU regression test for Drop Starcz (Drop F djent) & Synth Starcz (Dubstep/Phonk)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include "drop_tune.h"
#include "v91_tchug.inc"
#include "synth_starcz.h"

static bool finite_buf(const std::vector<float>& v)
{
  for (float x : v)
    if (!std::isfinite(x) || std::fabs(x) > 10.f)
      return false;
  return true;
}

static float rms_range(const std::vector<float>& v, size_t a, size_t b)
{
  double s = 0.0;
  for (size_t i = a; i < b && i < v.size(); ++i) s += double(v[i]) * v[i];
  return float(std::sqrt(s / std::max<size_t>(1, b - a)));
}

static int test_drop()
{
  const int SR = 48000;
  const int N = SR * 2; // 2 s
  std::vector<float> in(N, 0.f), out(N, 0.f);
  // 34" bass B0 (30.87 Hz) + harmonics + pick transient at t=0.05s and t=0.8s
  for (int i = 0; i < N; ++i)
  {
    const double t = double(i) / SR;
    double env = 0.0;
    if (t >= 0.05 && t < 0.75) env = std::exp(-(t - 0.05) * 1.5);
    else if (t >= 0.80) env = std::exp(-(t - 0.80) * 1.5);
    double pick = 0.0;
    if ((t >= 0.05 && t < 0.06) || (t >= 0.80 && t < 0.81))
      pick = 0.35 * std::sin(2.0 * M_PI * 2200.0 * t);
    in[i] = float(env * (0.55 * std::sin(2.0 * M_PI * 30.87 * t)
                       + 0.30 * std::sin(2.0 * M_PI * 61.74 * t)
                       + 0.15 * std::sin(2.0 * M_PI * 92.61 * t)) + pick);
  }

  DropTune dt;
  Tchug tch;
  Tight tg;
  dt.set_semitones(-6.f); // B0 -> F0 (21.83 Hz)
  dt.punch = 1.25f;
  dt.set_tone(1.0f);
  tch.set(0.75f);
  tg.set(0.35f);

  for (int pos = 0; pos < N; pos += 48)
  {
    int nf = std::min(48, N - pos);
    dt.process(&in[pos], &out[pos], nf);
    tch.run(&out[pos], nf);
    tg.run(&out[pos], nf);
  }
  if (!finite_buf(out)) { std::printf("FAIL DROP: NaN/Inf/explode\n"); return 1; }
  float r = rms_range(out, SR / 4, SR * 3 / 4);
  if (r < 0.05f) { std::printf("FAIL DROP: output silent (rms=%.4f)\n", r); return 1; }
  std::printf("PASS DROP-F: rms=%.4f onsets=%u splices=%u forced=%u\n", r, dt.st.onsets, dt.st.splices, dt.st.forced);

  // Test 220 Hz mud cut in Tchug (220 Hz sine must drop when TCHUG=1 vs TCHUG=0)
  std::vector<float> s220(4800), s2k(4800);
  for (int i = 0; i < 4800; ++i)
  {
    s220[i] = 0.2f * std::sin(2.f * 3.14159265f * 220.f * i / 48000.f);
    s2k[i]  = 0.2f * std::sin(2.f * 3.14159265f * 2000.f * i / 48000.f);
  }
  Tchug t1, t2;
  t1.set(1.f); t2.set(1.f);
  for (int pos = 0; pos < 4800; pos += 48) { t1.run(&s220[pos], 48); t2.run(&s2k[pos], 48); }
  float r220 = rms_range(s220, 2400, 4800), r2k = rms_range(s2k, 2400, 4800);
  float db220 = 20.f * std::log10(r220 / (0.2f * 0.7071f));
  float db2k  = 20.f * std::log10(r2k / (0.2f * 0.7071f));
  if (db220 > -1.5f || db2k < 1.5f) { std::printf("FAIL TCHUG EQ: 220Hz=%.2f dB, 2kHz=%.2f dB\n", db220, db2k); return 1; }
  std::printf("PASS TCHUG-EQ: 220Hz=%.2f dB (mud cut), 2kHz=%+.2f dB (clank)\n", db220, db2k);
  return 0;
}

static int test_synth()
{
  const int SR = 48000;
  // 1) Test tracking on Drop G0 (24.5 Hz) and E1 (41.2 Hz)
  starcz::SynthStarcz syn;
  syn.init(float(SR));
  syn.c.bank = 1; // DUBSTEP
  syn.c.patch = 12; // 808 Drop
  syn.c.lowest_hz = 22.f;

  const int N = SR; // 1 s
  std::vector<float> in(N, 0.f), out(N, 0.f);
  for (int i = 0; i < N; ++i)
  {
    const double t = double(i) / SR;
    in[i] = t < 0.02 ? 0.f : float(0.45 * std::sin(2.0 * M_PI * 24.5 * t) + 0.15 * std::sin(2.0 * M_PI * 49.0 * t));
  }
  for (int pos = 0; pos < N; pos += 48)
    syn.process(&in[pos], &out[pos], std::min(48, N - pos));

  if (!finite_buf(out)) { std::printf("FAIL SYNTH 808: NaN/Inf\n"); return 1; }
  float f_lock = syn.sounding_freq();
  float r808 = rms_range(out, SR / 4, SR - 1000);
  if (std::fabs(f_lock - 24.5f) > 1.2f || r808 < 0.05f)
  {
    std::printf("FAIL SYNTH 808 Drop G0: lock=%.2f Hz (exp 24.5), rms=%.4f\n", f_lock, r808);
    return 1;
  }
  std::printf("PASS SYNTH-808-DROPG: lock=%.2f Hz, rms=%.4f\n", f_lock, r808);

  // 2) Sweep all 42 patches (3 banks x 14 patches) with knob movement
  std::vector<float> e1(4800, 0.f), eo(4800, 0.f);
  for (int i = 0; i < 4800; ++i)
    e1[i] = float(0.4 * std::sin(2.0 * M_PI * 41.2 * i / SR) + 0.2 * std::sin(2.0 * M_PI * 82.4 * i / SR));

  for (int b = 0; b < 3; ++b)
    for (int p = 0; p < 14; ++p)
    {
      syn.c.bank = b;
      syn.c.patch = p;
      syn.c.freq = 0.3f + 0.4f * (p / 13.f);
      syn.c.res = 0.5f;
      syn.c.ctrl = 0.6f;
      syn.c.sub = (b == 1 && p == 12) ? 0.4f : 0.f;
      for (int pos = 0; pos < 4800; pos += 48)
        syn.process(&e1[pos], &eo[pos], 48);
      if (!finite_buf(eo))
      {
        std::printf("FAIL SYNTH bank=%d patch=%d: NaN/Inf\n", b, p);
        return 1;
      }
    }
  std::printf("PASS SYNTH-ALL-42: 0 NaN/Inf across all 3 banks x 14 patches\n");
  return 0;
}

int main()
{
  if (test_drop() != 0) return 1;
  if (test_synth() != 0) return 1;
  std::printf("ALL DROP + SYNTH TESTS PASSED\n");
  return 0;
}
