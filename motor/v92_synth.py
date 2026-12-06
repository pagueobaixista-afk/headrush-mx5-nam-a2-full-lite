# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: Synth Starcz (synth de baixo com rastreio de nota) no pedal "Smart Harm" (EvilDSPs::IntelHarmony).
uso (WSL): python3 v92_synth.py <build>/patch/nam_hook.cpp   (aplica por ultimo; precisa de synth_starcz.h ao lado)

Classe EvilDSPs::IntelHarmony: vtable 0x17e56fc, process no slot 8 (original 0x2d2cc0), mesma assinatura dos pedais
(achado pelo typeinfo "N8EvilDSPs12IntelHarmonyE"; conferido na memoria do Evil da v9.1).
Campos do objeto (medidos com memscan mudando um parametro por vez pelo Bridge):
  bypass +0x26b; Pitch1 (14 opcoes) byte +0x43f -> VOZ (o +0x440 e copia feita pelo processamento original); Pitch2 byte +0x442 -> MODO; Scale (15) byte +0x43c -> SWEEP;
  Key (12) byte +0x460 -> DRIVE; Detune1 0..1 +0x448 -> CUTOFF; Detune2 0..1 +0x454 -> RESO; Mix 0..1 +0x464 -> SYNTH;
  Pitch2Vol ganho linear +0x49c (0,001..1,995) -> DRY; Glide 0..1 +0x478 (0..800 ms); Delay1 ms +0x484 -> DECAY;
  Delay2 ms +0x490 -> ATTACK. Learn e momentaneo (nao guarda valor): sem uso.
Roda dentro da thread de audio do Evil (nucleo 1): sem atraso a mais. O NAM (nucleo 2) nao e tocado.
Diagnostico (so com o arquivo /tmp/synth_debug): /tmp/synth_campos.txt, /tmp/synth_cpu.txt e /tmp/synth_live.txt (4x por segundo).
Forcar o Smart Harm original sem reiniciar: criar /tmp/synth_original. Desligar de vez: nam_synth_off.txt na pasta NAM."""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'namespace synthz' in s:
    sys.exit('v92: ja aplicado')
s += r'''

// ---------------------------------------------------------------------------------------
// [mx5-v92] Synth Starcz no Smart Harm (ver synth_starcz.h)
#include <time.h>
#include "synth_starcz.h"
namespace synthz
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17e56fc;
constexpr uint32_t kOrigProcess = 0x2d2cc0;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};
std::atomic<bool> g_use_orig{false};
std::atomic<void*> g_first{nullptr};
std::atomic<uint32_t> g_us_sum{0}, g_us_max{0}, g_us_n{0};
std::atomic<float> g_in_pk{0.f}, g_out_pk{0.f}, g_syn_pk{0.f};
// ajustes extras ao vivo (arquivo /tmp/synth_over.txt, "chave=valor" por linha): gate, bpm, instant, lowest
std::atomic<float> g_ov_gate{-90.f}, g_ov_bpm{120.f}, g_ov_lowest{22.f};
std::atomic<int> g_ov_instant{1};

struct Inst
{
  std::atomic<void*> key{nullptr};
  uint64_t last_use = 0;
  bool inited = false;
  starcz::SynthStarcz syn;
  bool was_off = true;
  float synth_g = 0.8f, dry_g = 0.f;
};
Inst g_inst[6]; // [mx5-v92 Falcao] 6 slots + reciclagem LRU (antes 4 sem reciclagem -> parava apos 4 trocas de rig)
uint64_t g_use_seq = 0;

Inst* inst_for(void* key)
{
  const uint64_t now = ++g_use_seq;
  for (auto& i : g_inst)
    if (i.key.load(std::memory_order_relaxed) == key)
    {
      i.last_use = now;
      return &i;
    }
  for (auto& i : g_inst)
  {
    void* e = nullptr;
    if (i.key.compare_exchange_strong(e, key))
    {
      if (!i.inited) { i.syn.init(48000.f); i.inited = true; }
      i.last_use = now;
      i.was_off = true;
      return &i;
    }
  }
  Inst* victim = &g_inst[0];
  for (auto& i : g_inst)
    if (i.last_use < victim->last_use)
      victim = &i;
  victim->key.store(key, std::memory_order_relaxed);
  victim->syn.init(48000.f);
  victim->inited = true;
  victim->last_use = now;
  victim->was_off = true;
  return victim;
}

inline float rdf(const uint8_t* m, int off)
{
  float v;
  std::memcpy(&v, m + off, 4);
  return std::isfinite(v) ? v : 0.f;
}

void read_params(const uint8_t* m, starcz::Controls& C, float& synth_g, float& dry_g)
{
  // painel no estilo SYB-5 / Bass Mono Synth
  C.patch = std::min<int>(m[0x43f], 13);                                  // Pitch1  -> MODO
  C.bank = std::min<int>(m[0x442], 2);                                   // Pitch2 -> BANCO: 2nd CLASSIC, 3rd DUBSTEP, 4th em diante RIDDIM (um clique por banco)
  C.sens = std::min<int>(m[0x460], 3);                                    // Key    -> SENS do ataque: E MEDIA, F BAIXA, F# MINIMA, G em diante ALTA
  C.freq = std::clamp(rdf(m, 0x448), 0.f, 1.f);                           // Detune1 -> FREQ (0 na tela = do patch)
  C.res = std::clamp(rdf(m, 0x454), 0.f, 1.f);                            // Detune2 -> RES
  C.rate_ms = std::clamp(rdf(m, 0x484), 0.f, 4000.f);                     // Delay1  -> DECAY/RATE (Sync: divisoes do tempo do rig)
  C.ctrl = std::clamp(rdf(m, 0x478), 0.f, 1.f);                           // Glide   -> CTRL (o botao especial de cada modo)
  { const float ms = rdf(m, 0x490);                                       // Delay2  -> SUB (seno pesado 30-80 Hz); com Sync anda em
    C.sub = ms < 1.f ? 0.f : std::clamp(std::log2(ms / 15.6f) / 7.f, 0.05f, 1.f); }   // divisoes: 1/16 ~40 %, 1/8 ~57 %, 1/4 ~71 %, Bar = 100 %
  C.octave = std::clamp(m[0x43c] / 14.f, 0.f, 1.f);                       // Scale   -> OITAVA (camada -1 oitava; Maj = desligada)
  C.attack_ms = 0.f;                                                      // ATTACK e GLIDE: os de cada modo
  C.glide_ms = 0.f;
  C.drive = 0.f;                                                          // DRIVE extra saiu (cada modo tem o seu); o Key virou SENS
  const float g = g_ov_gate.load(std::memory_order_relaxed);
  C.gate_auto = g <= -89.f;                                               // /tmp/synth_over.txt gate=-90 (padrao) = automatico
  C.gate_db = g;
  C.bpm = g_ov_bpm.load(std::memory_order_relaxed);
  C.lowest_hz = g_ov_lowest.load(std::memory_order_relaxed);
  C.instant = g_ov_instant.load(std::memory_order_relaxed) != 0;
  synth_g = 2.f * std::clamp(rdf(m, 0x464), 0.f, 1.f);                     // Mix -> EFFECT (50 % = nivel do baixo)
  const float dg = rdf(m, 0x49c);                                          // Pitch2Vol -> DIRECT (-60 dB = desligado)
  dry_g = dg <= 0.0011f ? 0.f : std::clamp(dg, 0.f, 2.f);
}

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    static const int offs[] = {0x26b, 0x43f, 0x442, 0x43c, 0x460, 0x448, 0x44c, 0x454, 0x458, 0x464, 0x414, 0x49c, 0x3f4, 0x478, 0x47c, 0x484, 0x488, 0x490, 0x494};
    for (;;)
    {
      usleep(250000);
      const bool dbg = access("/tmp/synth_debug", F_OK) == 0;   // diagnostico so com /tmp/synth_debug
      g_use_orig.store(access("/tmp/synth_original", F_OK) == 0, std::memory_order_relaxed);
      if (FILE* o = std::fopen("/tmp/synth_over.txt", "r"))
      {
        char k[32];
        float v;
        while (std::fscanf(o, " %31[a-z]=%f", k, &v) == 2)
        {
          if (!std::strcmp(k, "gate")) g_ov_gate.store(std::clamp(v, -90.f, -10.f));   // -90 = automatico
          else if (!std::strcmp(k, "bpm")) g_ov_bpm.store(std::clamp(v, 40.f, 300.f));
          else if (!std::strcmp(k, "lowest")) g_ov_lowest.store(std::clamp(v, 20.f, 60.f));
          else if (!std::strcmp(k, "instant")) g_ov_instant.store(v > 0.5f ? 1 : 0);
        }
        std::fclose(o);
      }
      {
        const float ip = g_in_pk.exchange(0.f), op = g_out_pk.exchange(0.f), sp = g_syn_pk.exchange(0.f);
        auto db = [](float v) { return 20.f * std::log10(std::max(v, 1e-6f)); };
        const starcz::SynthStarcz& S = g_inst[0].syn;
        if (FILE* o = dbg ? std::fopen("/tmp/synth_live.txt", "a") : nullptr)
        {
          timespec ts;
          clock_gettime(CLOCK_REALTIME, &ts);
          std::fprintf(o, "%ld.%02ld entrada %6.1f dB | synth %6.1f dB | saida %6.1f dB | estado %d nota %6.1f Hz vca %.3f xf %.2f | ataques %u travas %u abafos %u | patch %d banco %d gate %.0f\n",
                       (long)ts.tv_sec % 1000, ts.tv_nsec / 10000000, db(ip), db(sp), db(op), S.state(), S.sounding_freq(), S.synth_gain(),
                       S.crossfade(), S.st.onsets, S.st.locks, S.st.damps, S.c.patch, S.c.bank, S.gate_level_db());
          std::fclose(o);
        }
      }
      void* f = g_first.load();
      if (f && dbg)
        if (FILE* o = std::fopen("/tmp/synth_campos.tmp", "w"))
        {
          const uint8_t* m = reinterpret_cast<const uint8_t*>(f);
          for (int off : offs)
          {
            float v;
            std::memcpy(&v, m + off, 4);
            std::fprintf(o, "+0x%x byte=%u float=%g\n", off, m[off], v);
          }
          std::fclose(o);
          std::rename("/tmp/synth_campos.tmp", "/tmp/synth_campos.txt");
        }
      const uint32_t n = g_us_n.exchange(0), sum = g_us_sum.exchange(0), mx = g_us_max.exchange(0);
      if (FILE* o = dbg ? std::fopen("/tmp/synth_cpu.txt", "w") : nullptr)
      {
        std::fprintf(o, "blocos %u media %.1f us max %u us total %u\n", n, n ? sum / (double)n : 0.0, mx, g_blocks.load());
        std::fclose(o);
      }
    }
  });
}

void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (!I || m[0x26b] != 0 || g_use_orig.load(std::memory_order_relaxed))
  { // desligado ou caso inesperado: comportamento original
    if (I)
      I->was_off = true;
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }
  timespec t0, t1;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  void* e = nullptr;
  g_first.compare_exchange_strong(e, this_);
  flush_denormals_to_zero();
  float sg, dg;
  read_params(m, I->syn.c, sg, dg);
  if (I->was_off)
  {
    I->synth_g = sg;
    I->dry_g = dg;
    I->was_off = false;
  }
  const size_t bytes = static_cast<size_t>(nf) * sizeof(float);
  float mono[1024], wet[1024];
  if (nch >= 2 && in[1] && in[1] != in[0])
    for (int32_t i = 0; i < nf; ++i) mono[i] = 0.5f * (in[0][i] + in[1][i]);
  else
    std::memcpy(mono, in[0], bytes);
  I->syn.process(mono, wet, nf);
  if (I == &g_inst[0])
  {
    float ip = 0.f, wp = 0.f;
    for (int32_t i = 0; i < nf; ++i)
    {
      ip = std::max(ip, std::fabs(mono[i]));
      wp = std::max(wp, std::fabs(wet[i]));
    }
    if (ip > g_in_pk.load(std::memory_order_relaxed)) g_in_pk.store(ip, std::memory_order_relaxed);
    if (wp > g_syn_pk.load(std::memory_order_relaxed)) g_syn_pk.store(wp, std::memory_order_relaxed);
  }
  const float s0 = I->synth_g, ds = (sg - s0) / nf, d0 = I->dry_g, dd = (dg - d0) / nf;
  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  for (uint32_t c = 0; c < n2; ++c)
  {
    if (!in[c] || !out[c])
      continue;
    float a = s0, b = d0;
    for (int32_t i = 0; i < nf; ++i)
    {
      out[c][i] = a * wet[i] + b * in[c][i];
      a += ds;
      b += dd;
    }
  }
  if (I == &g_inst[0])
  {
    float op = 0.f;
    for (int32_t i = 0; i < nf; ++i) op = std::max(op, std::fabs(out[0][i]));
    if (op > g_out_pk.load(std::memory_order_relaxed)) g_out_pk.store(op, std::memory_order_relaxed);
  }
  I->synth_g = sg;
  I->dry_g = dg;
  // [mx5-v92] canais acima do 2 NAO sao tocados: o Evil pode informar nch = 6 com so 2 ponteiros validos
  // (travava o app ao trocar de rig: memcpy com ponteiro lixo, achado pelo registrador de travamento em 22/11)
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
  if (std::filesystem::exists(model_dir() / "nam_synth_off.txt", ec))
  {
    nam_a2_log("synth: desligado (nam_synth_off.txt), fica o Smart Harm original");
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
    nam_a2_log("synth: tabela do Smart Harm diferente do esperado (%x), fica o original", w[8]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0)
  {
    nam_a2_log("synth: mprotect falhou, fica o original");
    return;
  }
  starcz::wavetables().build();   // ~56 ms, uma vez, antes de o audio usar
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  watcher();
  nam_a2_log("synth: Synth Starcz instalado no Smart Harm");
}
} // namespace synthz
'''
open(p, 'w', encoding='utf-8').write(s)
print('ok v92_synth')
