// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Comprehensive C++ regression, Drop F0/B0, zero-click, aliasing & CPU test for B7000v2
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "bdist_b7000_v2.h"

using b7000v2::Params;
constexpr int rate = 48000;
constexpr double pi = 3.14159265358979323846;

static std::array<double, 5> harmonics(Params p, double freq, float level = 0.0316228f)
{
  b7000v2::Channel ch;
  ch.reset(rate);
  std::array<double, 5> re{}, im{}, db{};
  for (int pos = 0; pos < rate; pos += 48) {
    float buf[48];
    for (int i = 0; i < 48; ++i)
      buf[i] = level * static_cast<float>(std::sin(2.0 * pi * freq * (pos + i) / rate));
    ch.process_block(buf, buf, 48, p);
    if (pos < rate / 2) continue;
    for (int i = 0; i < 48; ++i)
      for (int h = 0; h < 5; ++h) {
        const double ph = 2.0 * pi * freq * (h + 1) * (pos + i) / rate;
        re[h] += buf[i] * std::cos(ph);
        im[h] += buf[i] * std::sin(ph);
      }
  }
  for (int h = 0; h < 5; ++h)
    db[h] = 20.0 * std::log10(std::max(1e-12, 4.0 * std::hypot(re[h], im[h]) / rate));
  return db;
}

int main()
{
  int failures = 0;
  auto near = [&](const char* name, double val, double ref, double tol) {
    const bool ok = std::isfinite(val) && std::abs(val - ref) <= tol;
    std::printf("%s %-26s: %7.2f (ref %6.2f, tol %.2f)\n", ok ? "PASS" : "FAIL", name, val, ref, tol);
    failures += !ok;
  };

  Params clean; clean.blend = 0.f;
  auto delta = [&](Params p, double freq) { return harmonics(p, freq)[0] - harmonics(clean, freq)[0]; };

  // 1. EQ accuracy
  Params eq = clean; eq.bass_db = 12.f;
  near("Bass +12 @ 30 Hz", delta(eq, 30.0), 17.1, 0.8);
  near("Bass +12 @ 60 Hz", delta(eq, 60.0), 14.2, 0.8);
  near("Drop F0 (21.83Hz) clean", harmonics(clean, 21.83)[0] - (-30.0), -0.35, 0.6);
  near("B0 (30.87Hz) clean", harmonics(clean, 30.87)[0] - (-30.0), -0.05, 0.3);
  eq = clean; eq.treb_db = 20.f;
  near("Treble +20 @ 4 kHz", delta(eq, 4000.0), 13.1, 0.8);
  eq = clean; eq.lomid_db = 12.f; eq.lomid_hz = 250.f;
  near("LoMid +12 @ 250 Hz", delta(eq, 250.0), 10.6, 1.0);
  eq = clean; eq.himid_db = 12.f;
  near("HiMid +12 @ 1500 Hz", delta(eq, 1500.0), 13.9, 1.0);

  // 2. Blend level-0 linearity
  Params p; p.dist_lev = 0.f;
  for (int f : {80, 1000}) {
    p.blend = 0.25f; near("Blend 25% (lev=0)", delta(p, f), -2.50, 0.35);
    p.blend = 0.50f; near("Blend 50% (lev=0)", delta(p, f), -6.02, 0.35);
    p.blend = 0.75f; near("Blend 75% (lev=0)", delta(p, f), -12.04, 0.35);
  }

  // 3. Wet curve & harmonics
  p = Params{}; p.blend = 1.f;
  near("Wet 80 Hz -30 dBFS", delta(p, 80.0), -5.15, 2.0);
  near("Wet 500 Hz -30 dBFS", delta(p, 500.0), -6.57, 2.0);
  near("Wet 3 kHz -30 dBFS", delta(p, 3000.0), 1.58, 2.5);
  near("Wet 12 kHz -30 dBFS", delta(p, 12000.0), -16.32, 2.5);

  // 4. Zero-click test sweeping Bass across 0 dB with active 55 Hz bass note
  {
    b7000v2::Channel ch; ch.reset(rate);
    Params sp = clean;
    double max_jump = 0.0;
    float prev_y = 0.f;
    for (int b = 0; b < 200; ++b) {
      float buf[48];
      for (int i = 0; i < 48; ++i)
        buf[i] = 0.25f * static_cast<float>(std::sin(2.0 * pi * 55.0 * (b * 48 + i) / rate));
      sp.bass_db = -3.0f + 6.0f * (b / 199.0f); // sweeps smoothly across 0.0 dB!
      ch.process_block(buf, buf, 48, sp);
      if (b > 10) {
        for (int i = 0; i < 48; ++i) {
          max_jump = std::max(max_jump, std::abs(static_cast<double>(buf[i] - prev_y)));
          prev_y = buf[i];
        }
      } else {
        prev_y = buf[47];
      }
    }
    const bool ok = max_jump < 0.015;
    std::printf("%s %-26s: max_step=%.6f (tol <0.015)\n", ok ? "PASS" : "FAIL", "EQ 0dB zero-click sweep", max_jump);
    failures += !ok;
  }

  // 5. Extreme stress test at 44.1 / 48 / 96 kHz
  b7000v2::Channel ch;
  for (int sr : {44100, 48000, 96000}) {
    ch.reset(static_cast<float>(sr));
    bool finite = true;
    for (int b = 0; b < 2000; ++b) {
      float buf[48];
      for (int i = 0; i < 48; ++i) buf[i] = 0.98f * std::sin(0.035f * (b * 48 + i));
      p.drive = (b % 31) / 30.f; p.blend = (b % 21) / 20.f; p.master = (b % 11) / 10.f;
      p.bite = b % 3; p.growl = (b / 3) % 3; p.bass_db = 12.f * std::sin(0.1f * b);
      p.himid_db = (b % 25) - 12.f; p.himid_hz = 750.f + (b % 2251); p.treb_db = (b % 41) - 20.f;
      ch.process_block(buf, buf, 48, p);
      for (float y : buf) finite &= std::isfinite(y) && std::abs(y) <= 1.5f;
    }
    std::printf("%s finite/bounded @ %d Hz\n", finite ? "PASS" : "FAIL", sr);
    failures += !finite;
  }

  // 6. CPU benchmark (2000 blocks of 48 samples = 2 seconds of audio)
  {
    ch.reset(48000.f);
    p = Params{}; p.drive = 0.7f; p.blend = 0.5f; p.bass_db = 6.f; p.treb_db = 6.f;
    float buf[48];
    for (int i = 0; i < 48; ++i) buf[i] = 0.2f * std::sin(0.05f * i);
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < 2000; ++b) ch.process_block(buf, buf, 48, p);
    const auto t1 = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / 2000.0;
    std::printf("INFO CPU avg per 48-sample block (1 ch): %.2f us\n", us);
  }

  return failures ? 1 : 0;
}
