# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.6 (Tri Fuzz -> Bass Big Muff Starcz). Base: v92_bass_big_muff.py do Gemini (28/11). Mudancas do Claude (30/11):
 - modo guardado em /media/az01-internal/Evil/mx5mod_bbm_mode ("0" NORM, "1" BASS BOOST, "2" DRY; padrao DRY), escrito
   pela tela VnBigMuff (o Tri Fuzz so tem Sustain/Tone/Volume: nao ha parametro para o modo; vale para todos os rigs);
 - DSP v9.6 (bass_big_muff.h): DRY = limpo inteiro como no pedal real, niveis medidos, DC bloqueado, troca de modo suave.

(texto original) v9.2 (Tri Fuzz -> Bass Big Muff Starcz): substitui o DSP do pedal "Tri Fuzz" (classe EvilDSPs::TriKnobFuzz)
pelo motor Bass Big Muff (bass_big_muff.h): 4 estagios Green Russian @ 4x OS + Tone Stack analitico + LR2 140 Hz.

Vtable de EvilDSPs::TriKnobFuzz no Evil: 0x17edc5c
  - slot 1 (+0x04): 0x23d31c (~TriKnobFuzz + delete)
  - slot 8 (+0x20): 0x306240 (process — alvo do hook)
  - slot 12 (+0x30): 0x305e48 (prepare)

Controles nativos do Tri Fuzz (offsets exatos verificados em 0x3665d4..0x366ea4 no Evil):
  +0x26b bypass (byte) | +0x2b0 sampleRate (float)
  +0x350 Volume (float 0..1) | +0x364 Sustain (float 0..1) | +0x370 Tone (float 0..1)

A/B instantaneo ao vivo: criar /tmp/bbm_original volta para o Tri Fuzz original sem reiniciar.
Modo (v9.6): /media/az01-internal/Evil/mx5mod_bbm_mode contendo '0' (NORM), '1' (BASS_BOOST) ou '2' (DRY, padrao).
Kill-switch de boot: criar NAM/nam_bbm_off.txt desliga o hook completamente.
uso (WSL): python3 v92_bass_big_muff.py <build>/patch/nam_hook.cpp   (precisa de bass_big_muff.h ao lado)
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'namespace bbmx' in s:
    sys.exit('v96_bbm: ja aplicado')

s += r'''

// ---------------------------------------------------------------------------------------
// [mx5-v9.6] Tri Fuzz -> Bass Big Muff Starcz (bass_big_muff.h)
#include "bass_big_muff.h"
namespace bbmx
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17edc5c;
constexpr uint32_t kOrigProcess = 0x306240;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};
std::atomic<bool> g_use_orig{false};
std::atomic<int> g_mode{starcz::BassBigMuff::MODE_DRY};

struct Inst
{
  std::atomic<void*> key{nullptr};
  uint64_t last_use = 0;
  starcz::BassBigMuff ch[2];
  float fs = 48000.f;
  bool was_off = true;
};

Inst g_inst[6];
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
    if (I.key.load(std::memory_order_acquire) == key) { I.last_use = seq; return &I; }
  for (auto& I : g_inst)
  {
    void* expected = nullptr;
    if (I.key.compare_exchange_strong(expected, key, std::memory_order_acq_rel))
    {
      I.ch[0].init(48000.f); I.ch[1].init(48000.f);
      I.fs = 48000.f; I.was_off = true; I.last_use = seq;
      return &I;
    }
  }
  Inst* victim = &g_inst[0];
  for (auto& I : g_inst) if (I.last_use < victim->last_use) victim = &I;
  victim->ch[0].init(48000.f); victim->ch[1].init(48000.f);
  victim->fs = 48000.f; victim->was_off = true; victim->last_use = seq;
  victim->key.store(key, std::memory_order_release);
  return victim;
}

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      sleep(1);
      g_use_orig.store(access("/tmp/bbm_original", F_OK) == 0, std::memory_order_relaxed);
      if (FILE* f = std::fopen("/media/az01-internal/Evil/mx5mod_bbm_mode", "r"))
      {
        int m = starcz::BassBigMuff::MODE_DRY;
        if (std::fscanf(f, "%d", &m) == 1 && m >= 0 && m <= 2)
          g_mode.store(m, std::memory_order_relaxed);
        std::fclose(f);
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
    if (I) I->was_off = true;
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }

  flush_denormals_to_zero();
  const float sr = rf(m, 0x2b0);
  const float fs = (sr >= 22050.f && sr <= 192000.f) ? sr : 48000.f;
  if (I->was_off || I->fs != fs)
  {
    I->ch[0].init(fs); I->ch[1].init(fs);
    I->fs = fs; I->was_off = false;
  }

  // Offsets exatos dos 3 knobs do TriKnobFuzz (verificados em 0x366cfc/0x366d54/0x366ea4)
  const float vol = std::clamp(rf(m, 0x350), 0.f, 1.f);
  const float sus = std::clamp(rf(m, 0x364), 0.f, 1.f);
  const float ton = std::clamp(rf(m, 0x370), 0.f, 1.f);
  const int mode = g_mode.load(std::memory_order_relaxed);

  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  for (uint32_t c = 0; c < n2; ++c)
  {
    if (!in[c] || !out[c]) continue;
    I->ch[c].p.volume = vol;
    I->ch[c].p.sustain = sus;
    I->ch[c].p.tone = ton;
    I->ch[c].p.mode = mode;
    I->ch[c].p.dry_blend = 0.45f;
    I->ch[c].process(in[c], out[c], nf);
  }
  g_blocks.fetch_add(1, std::memory_order_relaxed);
}

__attribute__((constructor)) void install()
{
  char exe[256];
  const ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (n <= 0) return;
  exe[n] = 0;
  if (std::strcmp(exe, "/usr/Evil/Evil") != 0) return;
  std::error_code ec;
  if (std::filesystem::exists(model_dir() / "nam_bbm_off.txt", ec))
  {
    nam_a2_log("bbm: desligado (nam_bbm_off.txt), fica o Tri Fuzz original");
    return;
  }
  uint32_t w[16] = {0};
  const int fd = open("/proc/self/mem", O_RDONLY);
  if (fd < 0) return;
  const ssize_t r = pread(fd, w, sizeof w, static_cast<off_t>(kVtable));
  close(fd);
  if (r != static_cast<ssize_t>(sizeof w) || w[8] != kOrigProcess || w[2] != 0x6e218 || w[13] != 0x44073c)
  {
    nam_a2_log("bbm: tabela do Tri Fuzz diferente do esperado (%x), fica o original", w[8]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0) return;
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  watcher();
  nam_a2_log("bbm: Bass Big Muff Starcz instalado no Tri Fuzz");
}
} // namespace bbmx
'''

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v96_bbm ok (Tri Fuzz -> Bass Big Muff Starcz, modo em mx5mod_bbm_mode)')
