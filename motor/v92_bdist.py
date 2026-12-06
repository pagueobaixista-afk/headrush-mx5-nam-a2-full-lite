# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2 (B Dist 7000 -> B7K Ultra Edition): substitui o DSP do pedal "B Dist 7000" (classe EvilDSPs::DarkGlassDist)
pelo motor autoral com mistura paralela e EQ calibrados em bancada (revisao 4).

Vtable de EvilDSPs::DarkGlassDist no Evil: 0x17edcd8 (slot 8 process = 0x303fe8, slot 12 prepare = 0x30537c).
Controles (offsets exatos verificados no Evil):
  +0x26b bypass (byte) | +0x2b0 sampleRate (float)
  +0x940 DistLev (0..1) | +0x954 Drive (0..1) | +0x960 Blend (0..1) | +0x974 Master (0..1)
  +0x988 Bass (-12..+12 dB) | +0x99c LoMids (-12..+12 dB) | +0x9b0 HiMids (-12..+12 dB) | +0x9c4 Treble (-20..+20 dB)
  +0x9d8 LoMidFreq (250..1000 Hz) | +0x9ec HiMidFreq (750..3000 Hz)
  +0xa00 Bite (0=Flat, 1=Emph, 2=De-Emph) | +0xa03 Growl (0=Lo-Emph, 1=Flat, 2=Hi-Emph)

A/B instantaneo ao vivo: criar /tmp/bdist_original volta para o B Dist 7000 original sem reiniciar.
Kill-switch de boot: criar NAM/nam_bdist_off.txt desliga o hook completamente.
uso (WSL): python3 v92_bdist.py <build>/patch/nam_hook.cpp   (precisa de bdist_b7k.h ao lado)
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'namespace bdistx' in s:
    sys.exit('v92_bdist: ja aplicado')

s += r'''

// ---------------------------------------------------------------------------------------
// [mx5-v92] B Dist 7000 -> B7K Ultra Edition (bdist_b7k.h)
#include "bdist_b7k.h"
namespace bdistx
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17edcd8;
constexpr uint32_t kOrigProcess = 0x303fe8;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};
std::atomic<uint32_t> g_us_sum{0}, g_us_n{0}, g_us_max{0};
std::atomic<bool> g_use_orig{false};

struct Inst
{
  std::atomic<void*> key{nullptr};
  uint64_t last_use = 0;
  bdist_b7k::Channel ch[2];
  bool was_off = true;
};

Inst g_inst[6]; // 6 slots com reciclagem LRU (suporta trocas infinitas de rig)
uint64_t g_use_seq = 0;

inline float rf(const uint8_t* m, int off)
{
  float v = 0.f;
  std::memcpy(&v, m + off, sizeof v);
  return v;
}

Inst* inst_for(void* key)
{
  const uint64_t seq = ++g_use_seq;
  for (auto& I : g_inst)
    if (I.key.load(std::memory_order_acquire) == key)
    {
      I.last_use = seq;
      return &I;
    }
  for (auto& I : g_inst)
  {
    void* expected = nullptr;
    if (I.key.compare_exchange_strong(expected, key, std::memory_order_acq_rel))
    {
      I.ch[0].reset(48000.f);
      I.ch[1].reset(48000.f);
      I.was_off = true;
      I.last_use = seq;
      return &I;
    }
  }
  Inst* victim = &g_inst[0];
  for (auto& I : g_inst)
    if (I.last_use < victim->last_use)
      victim = &I;
  victim->ch[0].reset(48000.f);
  victim->ch[1].reset(48000.f);
  victim->was_off = true;
  victim->last_use = seq;
  victim->key.store(key, std::memory_order_release);
  return victim;
}

inline void read_params(const uint8_t* m, bdist_b7k::Params& p, float& fs)
{
  const float sr = rf(m, 0x2b0);
  fs = (sr >= 22050.f && sr <= 192000.f) ? sr : 48000.f;

  p.dist_lev = std::clamp(rf(m, 0x940), 0.f, 1.f);
  p.drive = std::clamp(rf(m, 0x954), 0.f, 1.f);
  p.blend = std::clamp(rf(m, 0x960), 0.f, 1.f);
  p.master = std::clamp(rf(m, 0x974), 0.f, 1.f);

  // Bass / LoMids / HiMids: -12..+12 dB; Treble: -20..+20 dB
  p.bass_db = std::clamp(rf(m, 0x988), -12.f, 12.f);
  p.lomid_db = std::clamp(rf(m, 0x99c), -12.f, 12.f);
  p.himid_db = std::clamp(rf(m, 0x9b0), -12.f, 12.f);
  p.treb_db = std::clamp(rf(m, 0x9c4), -20.f, 20.f);

  const float lfq = rf(m, 0x9d8);
  const float hfq = rf(m, 0x9ec);
  p.lomid_hz = (lfq <= 1.5f) ? (250.f + 750.f * std::clamp(lfq, 0.f, 1.f)) : std::clamp(lfq, 250.f, 1000.f);
  p.himid_hz = (hfq <= 1.5f) ? (750.f + 2250.f * std::clamp(hfq, 0.f, 1.f)) : std::clamp(hfq, 750.f, 3000.f);

  p.bite = static_cast<int>(m[0xa00]);
  p.growl = static_cast<int>(m[0xa03]);
}

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      sleep(1);
      g_use_orig.store(access("/tmp/bdist_original", F_OK) == 0, std::memory_order_relaxed);
      const bool dbg = access("/tmp/bdist_dbg", F_OK) == 0;
      const uint32_t n = g_us_n.exchange(0), sum = g_us_sum.exchange(0), mx = g_us_max.exchange(0);
      if (dbg)
      {
        if (FILE* o = std::fopen("/tmp/bdist_cpu.txt", "w"))
        {
          std::fprintf(o, "blocos %u media %.1f us max %u us total %u\n", n, n ? sum / (double)n : 0.0, mx, g_blocks.load());
          std::fclose(o);
        }
      }
    }
  });
}

void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (!I || m[0x26b] != 0 || g_use_orig.load(std::memory_order_relaxed))
  {
    if (I)
      I->was_off = true;
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }

  timespec t0, t1;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  flush_denormals_to_zero();

  bdist_b7k::Params p;
  float fs = 48000.f;
  read_params(m, p, fs);

  if (I->was_off || I->ch[0].fs != fs)
  {
    I->ch[0].reset(fs);
    I->ch[1].reset(fs);
    I->was_off = false;
  }

  // Regra critica MX5: canais <= 2 SEMPRE (Evil pode passar nch=6 com ponteiros invalidos em 2..5)
  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  for (uint32_t c = 0; c < n2; ++c)
  {
    if (!in[c] || !out[c])
      continue;
    I->ch[c].process_block(in[c], out[c], nf, p);
  }

  g_blocks.fetch_add(1, std::memory_order_relaxed);
  clock_gettime(CLOCK_MONOTONIC, &t1);
  const uint32_t us = static_cast<uint32_t>((t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_nsec - t0.tv_nsec) / 1000);
  g_us_sum.fetch_add(us, std::memory_order_relaxed);
  g_us_n.fetch_add(1, std::memory_order_relaxed);
  uint32_t mx = g_us_max.load(std::memory_order_relaxed);
  while (us > mx && !g_us_max.compare_exchange_weak(mx, us)) {}
}

__attribute__((constructor)) void install()
{
  char exe[256];
  const ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (n <= 0)
    return;
  exe[n] = 0;
  if (std::strcmp(exe, "/usr/Evil/Evil") != 0)
    return;
  std::error_code ec;
  if (std::filesystem::exists(model_dir() / "nam_bdist_off.txt", ec))
  {
    nam_a2_log("bdist: desligado (nam_bdist_off.txt), fica o B Dist 7000 original");
    return;
  }
  uint32_t w[16] = {0};
  const int fd = open("/proc/self/mem", O_RDONLY);
  if (fd < 0)
    return;
  const ssize_t r = pread(fd, w, sizeof w, static_cast<off_t>(kVtable));
  close(fd);
  if (r != static_cast<ssize_t>(sizeof w) || w[8] != kOrigProcess || w[2] != 0x6e218 || w[13] != 0x44073c)
  {
    nam_a2_log("bdist: tabela do B Dist 7000 diferente do esperado (%x), fica o original", w[8]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0)
  {
    nam_a2_log("bdist: mprotect falhou, fica o original");
    return;
  }
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  watcher();
  nam_a2_log("bdist: B7K Ultra Edition instalado no B Dist 7000");
}
} // namespace bdistx
'''

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok v92_bdist')
