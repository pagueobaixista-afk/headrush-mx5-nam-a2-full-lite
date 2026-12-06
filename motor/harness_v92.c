// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026.
// harness_v92.c -- bateria automatizada de regressao DSP para libnam_hook.so (NAM A2 Pro no BitDist).
// Compilar ARMv7: arm-buildroot-linux-gnueabihf-gcc -O2 -Wall harness_v92.c -ldl -lm -o harness_v92
// Executar via qemu-arm ou nativamente na MX5.
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef void (*gonk_fn)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);

enum { N = 48, THIS_SIZE = 0x800 };
static gonk_fn fn;
static uint32_t flags = 0;

static void set_mode(uint8_t* t, int mode)
{
  memset(t + 0x5d0, 0, 0x20);
  if (mode == 1) { /* FULL */
    t[0x5d7] = 3; t[0x5e0] = 2; t[0x5e3] = 2; t[0x5e6] = 2;
  } else if (mode == 0) { /* LITE */
    t[0x5dd] = 2; t[0x5e6] = 2;
  }
  /* mode == 2 => AUTO (zeros) */
}

static uint8_t* new_bitdist(int model_idx, int mode)
{
  uint8_t* t = (uint8_t*)calloc(1, THIS_SIZE);
  *(float*)(t + 0x588) = (float)(model_idx + 3) / 1000.0f; /* Resampling = (N+3)/1000 */
  *(float*)(t + 0x524) = 1.9952623f;  /* INPUT 0.0 dB  -> in_gain = 1.0 */
  *(float*)(t + 0x538) = 0.25118864f; /* OUTPUT 0.0 dB -> out_gain = 1.0 */
  *(float*)(t + 0x54c) = 1.0f;        /* BLEND 100% NAM */
  *(float*)(t + 0x5b0) = 0.0f;        /* GATE OFF */
  *(float*)(t + 0x5c8) = 0.5f;        /* BASS 0.0 dB */
  *(float*)(t + 0x59c) = 0.5f;        /* TREBLE 0.0 dB */
  *(float*)(t + 0x5bc) = 0.17782794f; /* MID 0.0 dB */
  *(float*)(t + 0x560) = 500.0f;      /* MID FREQ */
  *(float*)(t + 0x574) = 0.0f;        /* MID Q (EQ OFF) */
  t[0x26b] = 0;                       /* ativo (nao bypass) */
  set_mode(t, mode);
  return t;
}

static void gen_bass_block(float* buf, long sample0)
{
  for (int i = 0; i < N; i++) {
    double t = (double)(sample0 + i) / 48000.0;
    /* Fundamental E1 (41.2 Hz) + harmonicos + envelope de ataque */
    double env = (sample0 + i < 480) ? ((double)(sample0 + i) / 480.0) : 1.0;
    double x = 0.22 * sin(2.0 * 3.141592653589793 * 41.2034 * t)
             + 0.12 * sin(2.0 * 3.141592653589793 * 82.4069 * t)
             + 0.06 * sin(2.0 * 3.141592653589793 * 164.8138 * t)
             + 0.03 * sin(2.0 * 3.141592653589793 * 329.6276 * t);
    buf[i] = (float)(env * x);
  }
}

static int wait_loaded(uint8_t* t, uint32_t nch)
{
  float bl[N], br[N], probe[N];
  float* bufs[6] = {bl, br, (float*)0xDEAD0000, (float*)0xDEAD0004, (float*)0xDEAD0008, (float*)0xDEAD000C};
  for (int i = 0; i < N; i++)
    probe[i] = 0.25f * sinf(6.2831853f * 1000.0f * (float)i / 48000.0f); /* 1 ciclo exato em 48 amostras */
  for (int tries = 0; tries < 4000; tries++) {
    memcpy(bl, probe, sizeof(bl));
    memcpy(br, probe, sizeof(br));
    fn(t, 0, bufs, nch, bufs, N, &flags, NULL);
    double diff = 0.0, energy = 0.0;
    for (int i = 0; i < N; i++) {
      diff += fabs((double)bl[i] - (double)probe[i]);
      energy += (double)bl[i] * (double)bl[i];
    }
    if (tries >= 3 && diff > 1e-3 && energy > 1e-5)
      return 1;
    usleep(5 * 1000);
  }
  return 0;
}

static void settle(uint8_t* t, uint32_t nch, int blocks)
{
  float bl[N], br[N];
  float* bufs[6] = {bl, br, (float*)0xDEAD0000, (float*)0xDEAD0004, (float*)0xDEAD0008, (float*)0xDEAD000C};
  for (int b = 0; b < blocks; b++) {
    memset(bl, 0, sizeof(bl));
    memset(br, 0, sizeof(br));
    fn(t, 0, bufs, nch, bufs, N, &flags, NULL);
  }
}

int main(int argc, char** argv)
{
  if (argc < 3) {
    fprintf(stderr, "uso: %s <libnam_hook.so> <modo: render|suite> [idx] [mode:0=L,1=F,2=A] [out.f32]\n", argv[0]);
    return 2;
  }
  void* lib = dlopen(argv[1], RTLD_NOW);
  if (!lib) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
  fn = (gonk_fn)dlsym(lib, "nam_process_gonk");
  if (!fn) { fprintf(stderr, "dlsym: %s\n", dlerror()); return 1; }

  const char* cmd = argv[2];
  if (strcmp(cmd, "render") == 0) {
    if (argc < 6) return 2;
    int idx = atoi(argv[3]);
    int mode = atoi(argv[4]);
    const char* outp = argv[5];
    uint8_t* t = new_bitdist(idx, mode);
    if (!wait_loaded(t, 6)) { fprintf(stderr, "FAIL render: modelo %d nao carregou\n", idx); return 3; }
    settle(t, 6, 300); /* 300 ms para assentar prewarm + fade-in */
    const int blocks = 250; /* 250 ms = 12000 amostras */
    float* out = (float*)malloc((size_t)blocks * N * sizeof(float));
    float bl[N], br[N];
    float* bufs[6] = {bl, br, (float*)0xDEAD0000, (float*)0xDEAD0004, (float*)0xDEAD0008, (float*)0xDEAD000C};
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int bad = 0;
    for (int b = 0; b < blocks; b++) {
      gen_bass_block(bl, (long)b * N);
      memcpy(br, bl, sizeof(br));
      fn(t, 0, bufs, 6, bufs, N, &flags, NULL);
      for (int i = 0; i < N; i++) {
        if (!isfinite(bl[i]) || fabsf(bl[i]) > 100.0f) bad = 1;
        out[b * N + i] = bl[i];
      }
      usleep(7000); /* evita blocos late no worker do Core 2 no QEMU */
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double us = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / 1e3 / (double)blocks;
    FILE* f = fopen(outp, "wb");
    if (!f) { perror(outp); return 1; }
    fwrite(out, sizeof(float), (size_t)blocks * N, f);
    fclose(f);
    printf("RENDER idx=%d mode=%d blocks=%d us_per_block=%.1f bad=%d\n", idx, mode, blocks, us, bad);
    fflush(stdout);
    free(out);
    _exit(bad ? 4 : 0);
  }

  if (strcmp(cmd, "suite") == 0) {
    /* 1) Teste 6 canais com ponteiros invalidos em [2..5] + offset +3 em idx=0,1,2 e idx=105 */
    int idxs[4] = {0, 1, 2, 105};
    for (int k = 0; k < 4; k++) {
      int idx = idxs[k];
      uint8_t* t = new_bitdist(idx, 1);
      if (!wait_loaded(t, 6)) {
        fprintf(stderr, "FAIL T-DSP2: modelo idx=%d (Resampling=%.3f) nao carregou\n", idx, (idx + 3) / 1000.0f);
        return 10 + k;
      }
      settle(t, 6, 80);
      printf("OK T-DSP1/2 idx=%d (6ch com ptrs invalidos em 2..5 + offset +3)\n", idx);
      free(t);
    }

    /* 2) Teste Mono padrao com L != R (numChannels=2) */
    {
      uint8_t* t = new_bitdist(0, 1);
      if (!wait_loaded(t, 2)) { fprintf(stderr, "FAIL T-DSP4: nao carregou\n"); return 20; }
      settle(t, 2, 120);
      float bl[N], br[N];
      float* bufs[2] = {bl, br};
      double max_lr_diff = 0.0;
      for (int b = 0; b < 40; b++) {
        gen_bass_block(bl, b * N);
        for (int i = 0; i < N; i++) br[i] = -0.35f * bl[i]; /* L != R */
        fn(t, 0, bufs, 2, bufs, N, &flags, NULL);
        for (int i = 0; i < N; i++) {
          double d = fabs((double)bl[i] - (double)br[i]);
          if (d > max_lr_diff) max_lr_diff = d;
        }
      }
      if (max_lr_diff > 1e-6) {
        fprintf(stderr, "FAIL T-DSP4: L != R na saida (max_diff=%.3e) -> nao colapsou para mono!\n", max_lr_diff);
        return 21;
      }
      printf("OK T-DSP4 mono padrao com L!=R (max_lr_diff=%.2e)\n", max_lr_diff);
      free(t);
    }

    /* 3) Teste 30 trocas de rig + varredura de knobs (INPUT/OUTPUT/BLEND/EQ) */
    {
      float bl[N], br[N];
      float* bufs[6] = {bl, br, (float*)0xDEAD0000, (float*)0xDEAD0004, (float*)0xDEAD0008, (float*)0xDEAD000C};
      for (int r = 0; r < 30; r++) {
        uint8_t* t = new_bitdist(r % 3, (r % 2) ? 1 : 0);
        for (int b = 0; b < 8; b++) {
          gen_bass_block(bl, (r * 8 + b) * N);
          memcpy(br, bl, sizeof(br));
          fn(t, 0, bufs, 6, bufs, N, &flags, NULL);
          for (int i = 0; i < N; i++) {
            if (!isfinite(bl[i]) || fabsf(bl[i]) > 100.0f) {
              fprintf(stderr, "FAIL T-DSP5: NaN/Inf na troca de rig %d\n", r);
              return 30;
            }
          }
        }
        free(t);
      }
      /* Varredura de knobs medindo maior salto amostra-a-amostra */
      uint8_t* t = new_bitdist(0, 1);
      if (!wait_loaded(t, 2)) { fprintf(stderr, "FAIL T-DSP5: varredura nao carregou\n"); return 31; }
      settle(t, 2, 120);
      float prev = 0.0f;
      double max_step = 0.0;
      for (int b = 0; b < 100; b++) {
        float p = (float)b / 99.0f;
        *(float*)(t + 0x524) = 1.0f + 2.0f * p;         /* INPUT sweep */
        *(float*)(t + 0x538) = 0.125f + 0.25f * p;      /* OUTPUT sweep */
        *(float*)(t + 0x54c) = 0.5f + 0.5f * p;         /* BLEND sweep */
        *(float*)(t + 0x5c8) = 0.25f + 0.5f * p;        /* BASS sweep */
        *(float*)(t + 0x59c) = 0.75f - 0.5f * p;        /* TREBLE sweep */
        *(float*)(t + 0x574) = 1.0f;                    /* EQ ON */
        gen_bass_block(bl, b * N);
        memcpy(br, bl, sizeof(br));
        fn(t, 0, bufs, 2, bufs, N, &flags, NULL);
        for (int i = 0; i < N; i++) {
          if (!isfinite(bl[i]) || fabsf(bl[i]) > 100.0f) {
            fprintf(stderr, "FAIL T-DSP5: NaN/Inf na varredura de knobs\n");
            return 32;
          }
          if (b > 0 || i > 0) {
            double st = fabs((double)bl[i] - (double)prev);
            if (st > max_step) max_step = st;
          }
          prev = bl[i];
        }
      }
      printf("OK T-DSP5 30 trocas de rig + varredura de knobs (zero NaN/crash, max_step=%.4f)\n", max_step);
      free(t);
    }

    /* 4) Teste T-DSP6: troca de modelo com crossfade real (sem mergulho de silencio) + degrau brusco de knob */
    {
      uint8_t* t = new_bitdist(0, 1);
      if (!wait_loaded(t, 1)) { fprintf(stderr, "FAIL T-DSP6: modelo 0 nao carregou\n"); return 40; }
      settle(t, 1, 120);
      float bl[N];
      float* bufs[1] = {bl};
      /* 4a) Aquece sinal continuo por 40 ms e mede RMS de referencia */
      double ref_sq = 0.0;
      long smp = 0;
      for (int b = 0; b < 40; b++, smp += N) {
        gen_bass_block(bl, smp);
        fn(t, 0, bufs, 1, bufs, N, &flags, NULL);
        for (int i = 0; i < N; i++) ref_sq += (double)bl[i] * bl[i];
      }
      double ref_rms = sqrt(ref_sq / (40.0 * N));

      /* 4b) Muda Resampling para modelo 2 e acompanha por 600 ms (janelas de 10 ms) */
      *(float*)(t + 0x588) = (float)(2 + 3) / 1000.0f;
      double min_win_rms = 1e9, max_step = 0.0;
      float prev = 0.0f;
      int have_prev = 0;
      for (int w = 0; w < 60; w++) {
        double wsq = 0.0;
        for (int b = 0; b < 10; b++, smp += N) {
          gen_bass_block(bl, smp);
          fn(t, 0, bufs, 1, bufs, N, &flags, NULL);
          for (int i = 0; i < N; i++) {
            if (!isfinite(bl[i]) || fabsf(bl[i]) > 100.0f) {
              fprintf(stderr, "FAIL T-DSP6: NaN/Inf durante crossfade\n");
              return 41;
            }
            wsq += (double)bl[i] * bl[i];
            if (have_prev) {
              double st = fabs((double)bl[i] - (double)prev);
              if (st > max_step) max_step = st;
            }
            prev = bl[i];
            have_prev = 1;
          }
          usleep(1000); /* 1 ms real para debounce + carga em segundo plano */
        }
        double wrms = sqrt(wsq / (10.0 * N));
        if (wrms < min_win_rms) min_win_rms = wrms;
      }
      double ratio = min_win_rms / (ref_rms > 1e-9 ? ref_rms : 1e-9);
      printf("OK T-DSP6 crossfade real 0->2 (ref_rms=%.4f, min_10ms_rms=%.4f, ratio=%.2f, max_step=%.4f)\n",
             ref_rms, min_win_rms, ratio, max_step);
      if (ratio < 0.35) {
        fprintf(stderr, "FAIL T-DSP6: mergulho de silencio detectado na troca (ratio=%.2f < 0.35)!\n", ratio);
        return 42;
      }

      /* 4c) Degrau brusco de INPUT/OUTPUT/EQ (pior caso de pedal de expressao) */
      double jump_max = 0.0;
      for (int b = 0; b < 40; b++, smp += N) {
        if (b == 10) {
          *(float*)(t + 0x524) = 3.98f; /* +12 dB instantaneo */
          *(float*)(t + 0x538) = 0.50f; /* +6 dB instantaneo */
          *(float*)(t + 0x5c8) = 0.85f; /* BASS alto */
          *(float*)(t + 0x574) = 1.0f;  /* liga EQ */
        } else if (b == 25) {
          *(float*)(t + 0x524) = 1.0f;  /* -12 dB instantaneo */
          *(float*)(t + 0x538) = 0.125f;
          *(float*)(t + 0x574) = 0.0f;  /* desliga EQ */
        }
        gen_bass_block(bl, smp);
        fn(t, 0, bufs, 1, bufs, N, &flags, NULL);
        for (int i = 0; i < N; i++) {
          if (!isfinite(bl[i])) { fprintf(stderr, "FAIL T-DSP6c: NaN no degrau de knob\n"); return 43; }
          double st = fabs((double)bl[i] - (double)prev);
          if (st > jump_max) jump_max = st;
          prev = bl[i];
        }
        usleep(4000); /* da tempo ao worker do Core 2 no QEMU */
      }
      printf("OK T-DSP6c smoothing em degrau brusco INPUT/OUTPUT/EQ (max_step=%.4f)\n", jump_max);
      if (jump_max > 0.25) {
        fprintf(stderr, "FAIL T-DSP6c: clique detectado no degrau de knob (max_step=%.4f > 0.25)\n", jump_max);
        return 44;
      }
      /* 5) Teste T-DSP7: Bass EQ 80Hz/2.8kHz desacoplado de MID Q + Crossover LR2 140Hz em BLEND 50% */
      {
      uint8_t* t7 = new_bitdist(0, 1); /* endereco garantidamente novo (t do T-DSP6 ainda alocado) */
      if (!wait_loaded(t7, 1)) { fprintf(stderr, "FAIL T-DSP7: nao carregou\n"); return 50; }
      settle(t7, 1, 120);
      float bl[N];
      float* bufs[1] = {bl};
      /* 5a) RMS com BASS+TREBLE -10 dB e MID Q = 0.0 usando seno de 55 Hz + 3500 Hz */
      *(float*)(t7 + 0x5c8) = 0.5f - 10.0f / 24.0f;
      *(float*)(t7 + 0x59c) = 0.5f - 10.0f / 24.0f;
      *(float*)(t7 + 0x574) = 0.0f;
      double cut_sq = 0.0;
      long smp = 0;
      for (int b = 0; b < 70; b++, smp += N) {
        for (int i = 0; i < N; i++) {
          double tt = (double)(smp + i) / 48000.0;
          bl[i] = (float)(0.20 * sin(2.0 * 3.141592653589793 * 55.0 * tt)
                        + 0.15 * sin(2.0 * 3.141592653589793 * 3500.0 * tt));
        }
        fn(t7, 0, bufs, 1, bufs, N, &flags, NULL);
        if (b >= 25) for (int i = 0; i < N; i++) cut_sq += (double)bl[i] * bl[i];
        usleep(4000); /* da tempo ao worker do Core 2 no emulador QEMU */
      }
      /* 5b) Sobe BASS+TREBLE para +10 dB mantendo MID Q = 0.0 -> TEM que agir! */
      *(float*)(t7 + 0x5c8) = 0.5f + 10.0f / 24.0f;
      *(float*)(t7 + 0x59c) = 0.5f + 10.0f / 24.0f;
      *(float*)(t7 + 0x574) = 0.0f;
      double boost_sq = 0.0;
      for (int b = 0; b < 70; b++, smp += N) {
        for (int i = 0; i < N; i++) {
          double tt = (double)(smp + i) / 48000.0;
          bl[i] = (float)(0.20 * sin(2.0 * 3.141592653589793 * 55.0 * tt)
                        + 0.15 * sin(2.0 * 3.141592653589793 * 3500.0 * tt));
        }
        fn(t7, 0, bufs, 1, bufs, N, &flags, NULL);
        if (b >= 25) for (int i = 0; i < N; i++) boost_sq += (double)bl[i] * bl[i];
        usleep(4000);
      }
      double gain_db = 10.0 * log10((boost_sq + 1e-12) / (cut_sq + 1e-12));
      if (gain_db < 1.0) {
        fprintf(stderr, "FAIL T-DSP7a: BASS+TREBLE -10/+10dB com MID Q=0 nao atuou (cut=%.5f boost=%.5f gain=%.2f dB, last_bl=%.4f)\n",
                sqrt(cut_sq / (80.0 * N)), sqrt(boost_sq / (80.0 * N)), gain_db, bl[0]);
        return 51;
      }
      /* 5c) BLEND 50% (Crossover LR2 140 Hz) com EQ plano */
      *(float*)(t7 + 0x5c8) = 0.5f;
      *(float*)(t7 + 0x59c) = 0.5f;
      *(float*)(t7 + 0x54c) = 0.5f;
      double xov_sq = 0.0;
      for (int b = 0; b < 40; b++, smp += N) {
        gen_bass_block(bl, smp);
        fn(t7, 0, bufs, 1, bufs, N, &flags, NULL);
        for (int i = 0; i < N; i++) {
          if (!isfinite(bl[i]) || fabsf(bl[i]) > 100.0f) { fprintf(stderr, "FAIL T-DSP7b: NaN no crossover LR2\n"); return 52; }
          if (b >= 20) xov_sq += (double)bl[i] * bl[i];
        }
        usleep(4000);
      }
      double xov_rms = sqrt(xov_sq / (20.0 * N));
      if (xov_rms < 0.02) {
        fprintf(stderr, "FAIL T-DSP7b: crossover LR2 50%% cancelou energia (rms=%.4f)\n", xov_rms);
        return 53;
      }
      printf("OK T-DSP7 Bass EQ 80Hz/2.8kHz desacoplado (+%.2f dB com Q=0) + Crossover LR2 140Hz BLEND 50%% (rms=%.4f)\n",
             gain_db, xov_rms);
      usleep(20 * 1000); /* deixa o worker do Core 2 terminar antes de encerrar */
      }
    }

    printf("ALL DSP REGRESSION TESTS PASSED\n");
    return 0;
  }

  fprintf(stderr, "comando invalido: %s\n", cmd);
  return 2;
}
