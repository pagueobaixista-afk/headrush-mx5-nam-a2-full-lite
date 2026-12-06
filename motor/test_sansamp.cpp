// ARMv7 NEON QEMU / offline scientific verification for SansAmp Bass Driver DI V2
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <vector>
#include "sansamp_v2.h"

static constexpr float SR = 48000.f;

static float measure_sine_db(sansamp::SansAmpV2& dsp, float freq, float amp = 0.1f, int N = 9600) {
  std::vector<float> in(N), out(N);
  for (int i = 0; i < N; ++i)
    in[i] = amp * std::sin(2.f * sansamp::kPi * freq * i / SR);
  for (int pos = 0; pos < N; pos += 48) {
    int nf = std::min(48, N - pos);
    float* ip[1] = { &in[pos] };
    float* op[1] = { &out[pos] };
    dsp.process(ip, op, 1, nf);
  }
  double s_in = 0.0, s_out = 0.0;
  for (int i = N / 2; i < N; ++i) {
    s_in  += double(in[i]) * in[i];
    s_out += double(out[i]) * out[i];
  }
  return float(10.0 * std::log10(std::max(s_out, 1e-18) / std::max(s_in, 1e-18)));
}

// Mede magnitude dos harmonicos 1, 2, 3 de uma senoide pura via DFT exata
static void measure_harmonics(const std::vector<float>& y, float f0, float& h1, float& h2, float& h3) {
  const int a = int(y.size()) / 2;
  const int b = int(y.size());
  const int M = b - a;
  auto bin = [&](int k) {
    double re = 0.0, im = 0.0;
    const double w = 2.0 * M_PI * (f0 * k) / SR;
    for (int i = a; i < b; ++i) {
      re += y[i] * std::cos(w * i);
      im -= y[i] * std::sin(w * i);
    }
    return float(2.0 * std::sqrt(re * re + im * im) / M);
  };
  h1 = bin(1); h2 = bin(2); h3 = bin(3);
}

int main() {
  // Blend zero preserva as amostras, inclusive fase e subgrave, com EQ e LEVEL neutros.
  {
    sansamp::SansAmpV2 d;
    d.c.blend = 0.f; d.c.drive = 1.f; d.c.presence = 1.f; d.init(SR);
    float input[] = {0.17f, -0.19f, 0.01f, 0.f, 0.001f, -0.25f};
    float output[6]{};
    float* ip[] = {input}; float* op[] = {output};
    d.process(ip, op, 1, 6);
    if (!std::equal(input, input + 6, output)) {
      std::puts("FAIL DRY NULL");
      return 1;
    }
    d.c.bass = 1.f; d.c.level = 0.f; d.init(SR);
    const float level_and_eq = measure_sine_db(d, 80.f, 0.05f);
    if (std::fabs(level_and_eq + 12.f) > 0.2f) {
      std::printf("FAIL DRY POST-EQ + LEVEL: %.2f dB\n", level_and_eq);
      return 1;
    }
    std::puts("PASS DRY NULL + POST-EQ + LEVEL");
  }

  {
    sansamp::SansAmpV2 d;
    d.c.blend = 1.f; d.c.drive = 1.f; d.init(SR);
    float left[48]{}, right[48]{};
    float* stereo_in[] = {left, left};
    float* stereo_out[] = {left, right};
    d.process(stereo_in, stereo_out, 6, 48);
    for (int i = 0; i < 48; ++i) {
      if (left[i] != 0.f || right[i] != 0.f) {
        std::puts("FAIL SILENT START");
        return 1;
      }
    }
    d.c.blend = 0.f; d.c.level = 1.f; d.c.bass = 1.f; d.init(SR);
    for (int i = 0; i < 48; ++i) left[i] = 0.9f;
    d.process(stereo_in, stereo_out, 6, 48);
    if (!std::equal(left, left + 48, right) || left[47] <= 8.f) {
      std::puts("FAIL ALIASED INPUT / HEADROOM");
      return 1;
    }
    std::puts("PASS SILENT START + ALIASED INPUT + HEADROOM");
  }

  // 1) Teste de unidade Dry (Blend=0, EQ flat, Level=0.5) -> deve ser ~0.0 dB em 100 Hz e 1 kHz
  {
    sansamp::SansAmpV2 d;
    d.c.blend = 0.f; d.c.level = 0.5f; d.c.bass = 0.5f; d.c.mid = 0.5f; d.c.treble = 0.5f;
    d.init(SR);
    float g100 = measure_sine_db(d, 100.f, 0.2f);
    float g1k  = measure_sine_db(d, 1000.f, 0.2f);
    if (std::fabs(g100) > 0.3f || std::fabs(g1k) > 0.2f) {
      std::printf("FAIL DRY UNITY: 100Hz=%.2f dB, 1kHz=%.2f dB\n", g100, g1k);
      return 1;
    }
    std::printf("PASS DRY-UNITY: 100Hz=%+.2f dB, 1kHz=%+.2f dB\n", g100, g1k);
  }

  // 2) Teste de Bass Shift (40 Hz vs 80 Hz) com Bass=+12 dB (1.0)
  {
    sansamp::SansAmpV2 d80, d40;
    d80.c.blend = 0.f; d80.c.bass = 1.f; d80.c.bass_40hz = false; d80.init(SR);
    d40.c.blend = 0.f; d40.c.bass = 1.f; d40.c.bass_40hz = true;  d40.init(SR);
    float b80_at_80 = measure_sine_db(d80, 80.f, 0.05f);
    float b40_at_80 = measure_sine_db(d40, 80.f, 0.05f);
    float b40_at_35 = measure_sine_db(d40, 35.f, 0.05f);
    if (b80_at_80 < b40_at_80 + 2.0f || b40_at_35 < 5.5f) {
      std::printf("FAIL BASS-SHIFT: 80Hz_mode@80Hz=%.2f, 40Hz_mode@80Hz=%.2f, 40Hz_mode@35Hz=%.2f\n",
                  b80_at_80, b40_at_80, b40_at_35);
      return 1;
    }
    std::printf("PASS BASS-SHIFT: 80Hz_mode@80Hz=%+.2f dB, 40Hz_mode@80Hz=%+.2f dB, 40Hz_mode@35Hz=%+.2f dB\n",
                b80_at_80, b40_at_80, b40_at_35);
  }

  // 3) Teste de Mid Shift (500 Hz vs 1000 Hz) com Mid=+12 dB (1.0)
  {
    sansamp::SansAmpV2 m500, m1k;
    m500.c.blend = 0.f; m500.c.mid = 1.f; m500.c.voicing = sansamp::kV2_500;  m500.init(SR);
    m1k.c.blend  = 0.f; m1k.c.mid  = 1.f; m1k.c.voicing  = sansamp::kV2_1000; m1k.init(SR);
    float g500_500 = measure_sine_db(m500, 500.f, 0.05f);
    float g500_1k  = measure_sine_db(m500, 1000.f, 0.05f);
    float g1k_500  = measure_sine_db(m1k,  500.f, 0.05f);
    float g1k_1k   = measure_sine_db(m1k,  1000.f, 0.05f);
    if (g500_500 < 9.f || g1k_1k < 9.f || g500_500 <= g500_1k + 2.f || g1k_1k <= g1k_500 + 2.f) {
      std::printf("FAIL MID-SHIFT: 500@(500=%.1f,1k=%.1f) 1k@(500=%.1f,1k=%.1f)\n",
                  g500_500, g500_1k, g1k_500, g1k_1k);
      return 1;
    }
    std::printf("PASS MID-SHIFT: 500Hz=%+.2f dB (1k=%+.2f), 1kHz=%+.2f dB (500=%+.2f)\n",
                g500_500, g500_1k, g1k_1k, g1k_500);
  }

  // Curva de pequeno sinal da emulacao completa, normalizada em 70 Hz.
  {
    sansamp::SansAmpV2 d;
    d.c.blend = 1.f; d.c.presence = d.c.drive = 0.f; d.init(SR);
    const float low = measure_sine_db(d, 70.f, 0.001f, 48000);
    const float scoop = measure_sine_db(d, 785.f, 0.001f, 48000) - low;
    const float high = measure_sine_db(d, 2750.f, 0.001f, 48000) - low;
    const float top = measure_sine_db(d, 8000.f, 0.001f, 48000) - low;
    if (std::fabs(scoop + 33.f) > 2.f || std::fabs(high + 7.f) > 2.f ||
        std::fabs(top + 37.f) > 2.f) {
      std::printf("FAIL V2 CHARACTER: %.2f %.2f %.2f dB\n", scoop, high, top);
      return 1;
    }
    std::printf("PASS V2 CHARACTER: %.2f %.2f %.2f dB relative to 70 Hz\n", scoop, high, top);
  }

  // 4) Teste de Presence e Treble
  {
    sansamp::SansAmpV2 p0, p1;
    p0.c.blend = 1.f; p0.c.drive = 0.2f; p0.c.presence = 0.f; p0.init(SR);
    p1.c.blend = 1.f; p1.c.drive = 0.2f; p1.c.presence = 1.f; p1.init(SR);
    float gp0 = measure_sine_db(p0, 3500.f, 0.05f);
    float gp1 = measure_sine_db(p1, 3500.f, 0.05f);
    if (gp1 - gp0 < 8.f) {
      std::printf("FAIL PRESENCE: p0=%.2f dB, p1=%.2f dB\n", gp0, gp1);
      return 1;
    }
    std::printf("PASS PRESENCE: 0%%=%+.2f dB -> 100%%=%+.2f dB (delta %+.2f dB)\n", gp0, gp1, gp1 - gp0);
  }

  // 5) Fase coerente no BLEND = 50% em subgrave extremo (B0 = 30.87 Hz, E1 = 41.2 Hz, 80 Hz)
  {
    sansamp::SansAmpV2 d;
    d.c.blend = 0.5f; d.c.drive = 0.6f; d.c.level = 0.5f; d.init(SR);
    float gB0 = measure_sine_db(d, 30.87f, 0.15f, 14400);
    float gE1 = measure_sine_db(d, 41.2f,  0.15f, 14400);
    float g80 = measure_sine_db(d, 80.f,   0.15f, 9600);
    if (gB0 < -4.0f || gE1 < -3.0f || g80 < -3.0f ||
        std::max({gB0, gE1, g80}) > 6.f) {
      std::printf("FAIL SUB-PHASE BLEND 50%%: B0=%.2f dB, E1=%.2f dB, 80Hz=%.2f dB\n", gB0, gE1, g80);
      return 1;
    }
    std::printf("PASS SUB-PHASE BLEND 50%%: B0(30.9Hz)=%+.2f dB, E1(41.2Hz)=%+.2f dB, 80Hz=%+.2f dB\n", gB0, gE1, g80);
  }

  // 6) Geracao de 2o e 3o harmonicos (tube emulation assimetrica) em Drive = 0.75
  {
    sansamp::SansAmpV2 d;
    d.c.blend = 1.f; d.c.drive = 0.75f; d.c.voicing = sansamp::kV2_500; d.init(SR);
    const int N = 9600;
    std::vector<float> in(N), out(N);
    for (int i = 0; i < N; ++i) in[i] = 0.25f * std::sin(2.f * sansamp::kPi * 200.f * i / SR);
    for (int pos = 0; pos < N; pos += 48) {
      float* ip[1] = { &in[pos] }; float* op[1] = { &out[pos] };
      d.process(ip, op, 1, 48);
    }
    float h1, h2, h3;
    measure_harmonics(out, 200.f, h1, h2, h3);
    float r2 = 20.f * std::log10(std::max(h2, 1e-6f) / std::max(h1, 1e-6f));
    float r3 = 20.f * std::log10(std::max(h3, 1e-6f) / std::max(h1, 1e-6f));
    if (r2 < -40.f || r3 < -30.f) {
      std::printf("FAIL HARMONICS: H2=%.1f dB, H3=%.1f dB\n", r2, r3);
      return 1;
    }
    std::printf("PASS HARMONICS (Drive 75%%): H2=%+.1f dBc, H3=%+.1f dBc\n", r2, r3);
  }

  // Uma mudanca de controles deve renderizar igual com tamanhos de bloco diferentes.
  // Injetar NaN sob -ffast-math tambem testa a recuperacao real dos filtros.
  {
    constexpr int N = 576;
    sansamp::SansAmpV2 a, b;
    a.init(SR); b.init(SR);
    a.c.bass_40hz = true; a.c.bass = 0.95f; a.c.drive = 0.9f;
    a.c.voicing = sansamp::kV2_1000_Raw;
    b.c = a.c;
    float input[N], one_block[N]{}, split_blocks[N]{};
    for (int i = 0; i < N; ++i)
      input[i] = 0.18f * std::sin(2.f * sansamp::kPi * 96.f * i / SR);
    input[97] = std::numeric_limits<float>::quiet_NaN();
    float* ip[] = {input}; float* op[] = {one_block};
    a.process(ip, op, 1, N);
    for (int i = 0; i < N; i += 48) {
      float* in[] = {input + i}; float* out[] = {split_blocks + i};
      b.process(in, out, 1, 48);
    }
    for (int i = 0; i < N; ++i) {
      if (!sansamp::finite(one_block[i]) || std::fabs(one_block[i] - split_blocks[i]) > 1e-5f) {
        std::printf("FAIL FINITE / BLOCK PARTITION at sample %d\n", i);
        return 1;
      }
    }
    a.init(SR); b = {}; b.c = a.c; b.init(SR);
    float* first[] = {one_block}; float* second[] = {split_blocks};
    a.process(ip, first, 1, N); b.process(ip, second, 1, N);
    if (!std::equal(one_block, one_block + N, split_blocks)) {
      std::puts("FAIL REINIT: previous rig state persists");
      return 1;
    }
    std::puts("PASS FINITE + BLOCK PARTITION + REINIT");
  }

  // 7) Varredura rapida de todos os knobs + 6 voicings + benchmark de CPU (estereo 2 ch)
  {
    sansamp::SansAmpV2 d;
    d.init(SR);
    const int BLOCKS = 2000; // 2 segundos de audio em blocos de 48 frames
    std::vector<float> inL(48), inR(48), outL(48), outR(48);
    timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    float max_diff = 0.f, prev_y = 0.f;
    for (int b = 0; b < BLOCKS; ++b) {
      float ph = float(b) / BLOCKS;
      d.c.level    = 0.35f + 0.3f * ph;
      d.c.blend    = ph;
      d.c.drive    = ph;
      d.c.presence = 1.f - ph;
      d.c.bass     = 0.25f + 0.5f * ph;
      d.c.mid      = 0.75f - 0.5f * ph;
      d.c.treble   = 0.3f + 0.4f * ph;
      d.c.bass_40hz = (b & 512) != 0;
      d.c.voicing  = uint8_t((b / 333) % 6);
      for (int i = 0; i < 48; ++i) {
        float t = float(b * 48 + i) / SR;
        inL[i] = 0.3f * std::sin(2.f * sansamp::kPi * 82.4f * t);
        inR[i] = inL[i];
      }
      float* ip[2] = { inL.data(), inR.data() };
      float* op[2] = { outL.data(), outR.data() };
      d.process(ip, op, 2, 48);
      for (int i = 0; i < 48; ++i) {
        if (!sansamp::finite(outL[i]) || !sansamp::finite(outR[i]) ||
            std::fabs(outL[i]) > 5.f || std::fabs(outL[i] - outR[i]) > 1e-6f) {
          std::printf("FAIL SWEEP: NaN/Inf/explode at block %d\n", b);
          return 1;
        }
        float df = std::fabs(outL[i] - prev_y);
        if (b > 5 && df > max_diff) max_diff = df;
        prev_y = outL[i];
      }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (max_diff > 0.06f) {
      std::printf("FAIL SWEEP STEP: %.3f\n", max_diff);
      return 1;
    }
    double total_us = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) * 1e-3;
    std::printf("PASS SWEEP+BENCH (2ch stereo, %d blocks): avg=%.1f us/block, max_step=%.3f\n",
                BLOCKS, total_us / BLOCKS, max_diff);
  }

  std::printf("ALL SANSAMP V2 TESTS PASSED!\n");
  return 0;
}
