// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// harness_troca.c (v9.4): grava a saida do NAM A2 Pro durante uma troca de MODEL (modelo 0 -> 1)
// para medir o estalo. Uso: harness_troca <libnam_hook.so> <out.f32>  (NAM_MODEL_DIR com 000 e 001)
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void (*gonk_fn)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
enum { N = 48, THIS_SIZE = 0x800 };
static gonk_fn fn;
static uint32_t flags = 0;

static uint8_t* new_bitdist(int model_idx)
{
  uint8_t* t = (uint8_t*)calloc(1, THIS_SIZE);
  *(float*)(t + 0x588) = (float)(model_idx + 3) / 1000.0f;
  *(float*)(t + 0x524) = 1.9952623f;
  *(float*)(t + 0x538) = 0.25118864f;
  *(float*)(t + 0x54c) = 1.0f;
  *(float*)(t + 0x5b0) = 0.0f;
  *(float*)(t + 0x5c8) = 0.5f;
  *(float*)(t + 0x59c) = 0.5f;
  *(float*)(t + 0x5bc) = 0.17782794f;
  *(float*)(t + 0x560) = 500.0f;
  *(float*)(t + 0x574) = 0.0f;
  t[0x26b] = 0;
  memset(t + 0x5d0, 0, 0x20);
  t[0x5d7] = 3; t[0x5e0] = 2; t[0x5e3] = 2; t[0x5e6] = 2; /* FULL */
  return t;
}

static void gen(float* buf, long s0)
{
  for (int i = 0; i < N; i++) {
    double t = (double)(s0 + i) / 48000.0;
    double env = (s0 + i < 480) ? ((double)(s0 + i) / 480.0) : 1.0;
    buf[i] = (float)(env * (0.22 * sin(2 * M_PI * 41.2034 * t) + 0.12 * sin(2 * M_PI * 82.4069 * t)
                            + 0.06 * sin(2 * M_PI * 164.8138 * t) + 0.03 * sin(2 * M_PI * 329.6276 * t)));
  }
}

int main(int argc, char** argv)
{
  if (argc < 3) return 2;
  void* lib = dlopen(argv[1], RTLD_NOW);
  if (!lib) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
  fn = (gonk_fn)dlsym(lib, "nam_process_gonk");
  if (!fn) return 1;
  uint8_t* t = new_bitdist(0);
  float bl[N];
  float* bufs[1] = {bl};
  long smp = 0;
  /* espera o modelo 0 carregar (saida diferente da entrada) */
  int ok = 0;
  for (int tries = 0; tries < 4000 && !ok; tries++, smp += N) {
    float in[N];
    gen(bl, smp); memcpy(in, bl, sizeof in);
    fn(t, 0, bufs, 1, bufs, N, &flags, NULL);
    double d = 0; for (int i = 0; i < N; i++) d += fabs(bl[i] - in[i]);
    if (tries > 3 && d > 1e-3) ok = 1;
    usleep(5000);
  }
  if (!ok) { fprintf(stderr, "modelo 0 nao carregou\n"); return 3; }
  FILE* f = fopen(argv[2], "wb");
  /* 1 s com o modelo 0, troca para o 1, mais 2 s */
  for (int b = 0; b < 3000; b++, smp += N) {
    if (b == 500) { *(float*)(t + 0x588) = (float)(1 + 3) / 1000.0f; fprintf(stderr, "troca no bloco %d\n", b); }
    gen(bl, smp);
    fn(t, 0, bufs, 1, bufs, N, &flags, NULL);
    fwrite(bl, sizeof(float), N, f);
    usleep(1000);
  }
  fclose(f);
  return 0;
}
