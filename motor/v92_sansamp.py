# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited, or resold). Third-party licenses still apply.
"""Starcz BDDI V3C no pedal "Pitch Delay" (EvilDSPs::PitchDelay).
uso (WSL): python3 v92_sansamp.py <build>/patch/nam_hook.cpp   (precisa de sansamp_v2.h ao lado)

Classe EvilDSPs::PitchDelay: vtable 0x17df854, process no slot 8 (original 0x2b8ec8),
mesma assinatura dos pedais (achado pelo typeinfo "N8EvilDSPs10PitchDelayE").
Campos do objeto (verificados por engenharia reversa de PitchDelayController::createParameters e 0x1cec0c):
  +0x26b uint8  Bypass (0=ON, !=0=bypass)
  +0x2be uint8  Tails  (0/1)  -> BASS SHIFT (0=80 Hz, 1=40 Hz)
  +0x7bc uint8  Mode   (0..26)-> VOICING / MID SHIFT (0=V2 500Hz, 1=V2 1kHz, 2=V2 500 RAW, 3=V2 1k RAW, 4=V1 LATE, 5=V1 EARLY)
  +0x7c0 float  Detune (0..1) -> PRESENCE (0..100%)
  +0x7d8 float  Mix    (0..1) -> BLEND (0..100%)
  +0x7f8 float  Fdbk   (0..1) -> DRIVE (0..100%)
  +0x80c float  LowCut (20..500 Hz) -> BASS (-12..+12 dB)
  +0x820 float  HighCut (500..20000 Hz) -> TREBLE (-12..+12 dB)
  +0x834 float  Level  (0..1) -> LEVEL (-24..+12 dB, 0.909091 = 0 dB)
  +0x848 float  Width  (0..1) -> MID (-12..+12 dB)
Roda na thread de audio do Evil (nucleo 1), com medicao opcional em /tmp/sansamp_debug.
Forcar o Pitch Delay original sem reiniciar: criar /tmp/sansamp_original.
Desligar de vez: criar NAM/nam_sansamp_off.txt.
Diagnostico (so com /tmp/sansamp_debug): /tmp/sansamp_cpu.txt e /tmp/sansamp_campos.txt."""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'namespace sansampz' in s:
    sys.exit('v92_sansamp: ja aplicado')

s += r'''

// ---------------------------------------------------------------------------------------
// Starcz BDDI V3C no Pitch Delay (ver sansamp_v2.h)
#include <algorithm>
#include <atomic>
#include "sansamp_v2.h"
namespace sansampz
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17df854;
constexpr uint32_t kOrigProcess = 0x2b8ec8;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};
std::atomic<bool> g_use_orig{false};
std::atomic<bool> g_profile{false};
static_assert(std::atomic<uint32_t>::is_always_lock_free);
constexpr int kDebugOffsets[] = {0x26b, 0x2be, 0x7bc, 0x7c0, 0x7d8, 0x7f8, 0x80c, 0x820, 0x834, 0x848};
std::atomic<uint32_t> g_debug_values[sizeof kDebugOffsets / sizeof kDebugOffsets[0]]{};
constexpr uint32_t kProfileCapacity = 1024;
constexpr uint32_t kProfileMask = kProfileCapacity - 1;
uint32_t g_profile_us[kProfileCapacity]{};
std::atomic<uint32_t> g_profile_head{0}, g_profile_tail{0}, g_profile_dropped{0};

constexpr int kFadeFrames = 144;    // 3 ms a 48 kHz
constexpr int kScratchFrames = 48;
constexpr int kIdleFrames = 12000;  // Descarta somente estado parado por 250 ms.
constexpr uint32_t kIdleCallbacks = 256;

struct LogParam
{
  float hz = -1.f;
  float position = 0.5f;

  float read(float value, float low, float log_range)
  {
    if (value != hz)
    {
      hz = value;
      position = std::clamp(std::log(value / low) / log_range, 0.f, 1.f);
    }
    return position;
  }
};

struct Inst
{
  void* key = nullptr;
  uint32_t last_use = 0;
  bool initialized = false;
  int fade = 0;
  int idle_frames = 0;
  LogParam bass, treble;
  sansamp::SansAmpV2 dsp;

  void invalidate()
  {
    initialized = false;
    fade = idle_frames = 0;
  }
};

// Estado confinado ao callback de audio serializado. A ABI fornece this_,
// mas nao traz uma geracao de objeto. A idade ajuda a descartar slots antigos.
Inst g_inst[24];
uint32_t g_use_seq = 0;

Inst* inst_for(void* key)
{
  const uint32_t now = ++g_use_seq;
  Inst* victim = nullptr;
  for (auto& i : g_inst)
  {
    const uint32_t age = now - i.last_use;
    if (i.key == key)
    {
      if (age > kIdleCallbacks) i.invalidate();
      i.last_use = now;
      return &i;
    }
    if (!victim || (victim->key && (!i.key || age > now - victim->last_use)))
      victim = &i;
  }
  victim->key = key;
  victim->last_use = now;
  victim->invalidate();
  victim->bass = {};
  victim->treble = {};
  return victim;
}

inline float rdf(const uint8_t* m, int off, float fallback = 0.5f)
{
  float v;
  std::memcpy(&v, m + off, 4);
  return sansamp::finite(v) ? v : fallback;
}

void read_params(const uint8_t* m, Inst& inst)
{
  sansamp::Controls& C = inst.dsp.c;
  // Level (+0x834): 0..1 do Pitch Delay (0.909091 = 0 dB de fabrica).
  // Mapeia 0..0.9091 -> -24..0 dB e 0.9091..1.0 -> 0..+12 dB (evita susto ao abrir o bloco)
  const float raw_lv = std::clamp(rdf(m, 0x834, 0.909091f), 0.f, 1.f);
  const float lv_db = (raw_lv <= 0.909091f)
      ? (raw_lv / 0.909091f * 24.f - 24.f)
      : ((raw_lv - 0.909091f) / 0.090909f * 12.f);
  C.level     = 0.5f + lv_db / (lv_db < 0.f ? 48.f : 36.f);
  C.blend     = std::clamp(rdf(m, 0x7d8), 0.f, 1.f); // Mix     -> BLEND (0..100%)
  C.drive     = std::clamp(rdf(m, 0x7f8), 0.f, 1.f); // Fdbk    -> DRIVE (0..100%)
  C.presence  = std::clamp(rdf(m, 0x7c0), 0.f, 1.f); // Detune  -> PRESENCE (0..100%)
  // LowCut (+0x80c) vem em Hz (20..500 Hz logaritmico): 100 Hz (meio da barra) = 0.5 (0 dB)
  const float lc_hz = std::clamp(rdf(m, 0x80c, 100.f), 20.f, 500.f);
  C.bass      = inst.bass.read(lc_hz, 20.f, 3.2188758f);
  C.mid       = std::clamp(rdf(m, 0x848), 0.f, 1.f); // Width   -> MID (-12..+12 dB)
  // HighCut (+0x820) vem em Hz (500..20000 Hz logaritmico): 3162 Hz (meio da barra) = 0.5 (0 dB)
  const float hc_hz = std::clamp(rdf(m, 0x820, 3162.27766f), 500.f, 20000.f);
  C.treble    = inst.treble.read(hc_hz, 500.f, 3.6888795f);
  C.bass_40hz = (m[0x2be] != 0);                     // Tails   -> BASS SHIFT (Off=80Hz, On=40Hz)
  const uint8_t raw_mode = m[0x7bc];
  C.voicing = (raw_mode <= 5) ? raw_mode : static_cast<uint8_t>((raw_mode == 13) ? 0 : (raw_mode % 6));
}

void copy_dry(float** in, float** out, uint32_t nc, int32_t offset, int32_t frames)
{
  const bool has_right = nc > 1 && in[1] && out[1];
  // Como no fade, uma saida compartilhada tem o canal direito como dono.
  const bool left = out[0] != in[0] && (!has_right || out[0] != out[1]);
  const bool right = has_right && out[1] != in[1];
  if (left && right)
  {
    for (int32_t i = offset; i < offset + frames; ++i)
    {
      // O Evil pode entregar buffers compartilhados entre os canais.
      const float l = in[0][i], r = in[1][i];
      out[0][i] = l;
      out[1][i] = r;
    }
  }
  else if (left || right)
  {
    const uint32_t ch = right ? 1u : 0u;
    std::memmove(out[ch] + offset, in[ch] + offset, sizeof(float) * frames);
  }
}

void render(Inst& inst, float** in, float** out, uint32_t nc, int32_t nf, bool bypass)
{
  const int target = bypass ? 0 : kFadeFrames;
  const int direction = bypass ? -1 : 1;
  const int32_t fade_frames = std::min(nf, std::abs(target - inst.fade));
  const bool right = nc > 1 && in[1] && out[1];
  for (int32_t pos = 0; pos < fade_frames; pos += kScratchFrames)
  {
    const int32_t count = std::min(fade_frames - pos, kScratchFrames);
    float dry[2][kScratchFrames];
    float* ips[2] = {in[0] + pos, right ? in[1] + pos : nullptr};
    float* ops[2] = {out[0] + pos, right ? out[1] + pos : nullptr};
    for (uint32_t ch = 0; ch < nc; ++ch)
      if (ips[ch]) std::memcpy(dry[ch], ips[ch], sizeof(float) * count);

    inst.dsp.process(ips, ops, nc, count);
    // Se as duas saidas forem o mesmo buffer, preserva o ultimo canal escrito.
    const uint32_t first = right && ops[0] == ops[1] ? 1u : 0u;
    for (int32_t i = 0; i < count; ++i)
    {
      inst.fade += direction;
      if (inst.fade == kFadeFrames) continue;
      const float t = static_cast<float>(inst.fade) / kFadeFrames;
      const float mix = t * t * (3.f - 2.f * t);
      for (uint32_t ch = first; ch < nc; ++ch)
      {
        if (!ops[ch]) continue;
        const float x = dry[ch][i];
        const float dry_sample = sansamp::finite(x) ? x : 0.f;
        ops[ch][i] = dry_sample + mix * (ops[ch][i] - dry_sample);
      }
    }
  }

  if (fade_frames == nf) return;
  if (bypass)
  {
    copy_dry(in, out, nc, fade_frames, nf - fade_frames);
    inst.idle_frames = nf - fade_frames;
  }
  else if (fade_frames)
  {
    float* ips[2] = {in[0] + fade_frames, right ? in[1] + fade_frames : nullptr};
    float* ops[2] = {out[0] + fade_frames, right ? out[1] + fade_frames : nullptr};
    inst.dsp.process(ips, ops, nc, nf - fade_frames);
  }
  else
  {
    inst.dsp.process(in, out, nc, nf);
  }
}

void record_profile(uint32_t us)
{
  const uint32_t head = g_profile_head.load(std::memory_order_relaxed);
  const uint32_t next = (head + 1) & kProfileMask;
  if (next == g_profile_tail.load(std::memory_order_acquire))
  {
    g_profile_dropped.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  g_profile_us[head] = us;
  g_profile_head.store(next, std::memory_order_release);
}

void write_profile()
{
  uint32_t tail = g_profile_tail.load(std::memory_order_relaxed);
  const uint32_t head = g_profile_head.load(std::memory_order_acquire);
  uint32_t samples[kProfileCapacity];
  uint32_t n = 0, mx = 0;
  uint64_t sum = 0;
  while (tail != head)
  {
    const uint32_t us = g_profile_us[tail];
    samples[n++] = us;
    mx = std::max(mx, us);
    sum += us;
    tail = (tail + 1) & kProfileMask;
  }
  g_profile_tail.store(tail, std::memory_order_release);
  const uint32_t dropped = g_profile_dropped.exchange(0, std::memory_order_relaxed);
  uint32_t p99 = 0;
  if (n)
  {
    const uint32_t index = (99 * n + 99) / 100 - 1;
    std::nth_element(samples, samples + index, samples + n);
    p99 = samples[index];
  }
  if (FILE* o = std::fopen("/tmp/sansamp_cpu.txt", "w"))
  {
    std::fprintf(o, "blocos %u media %.1f us max %u us total %u p99 %u us descartados %u\n",
                 n, n ? sum / static_cast<double>(n) : 0.0, mx,
                 g_blocks.load(std::memory_order_relaxed), p99, dropped);
    std::fclose(o);
  }
}

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      usleep(250000);
      const bool dbg = access("/tmp/sansamp_debug", F_OK) == 0;
      g_profile.store(dbg, std::memory_order_relaxed);
      g_use_orig.store(access("/tmp/sansamp_original", F_OK) == 0, std::memory_order_relaxed);
      if (dbg)
      {
        if (FILE* o = std::fopen("/tmp/sansamp_campos.tmp", "w"))
        {
          for (size_t i = 0; i < sizeof kDebugOffsets / sizeof kDebugOffsets[0]; ++i)
          {
            const uint32_t bits = g_debug_values[i].load(std::memory_order_relaxed);
            float value;
            std::memcpy(&value, &bits, sizeof value);
            std::fprintf(o, "+0x%x byte=%u float=%g\n", kDebugOffsets[i], bits & 0xffu,
                         value);
          }
          std::fclose(o);
          std::rename("/tmp/sansamp_campos.tmp", "/tmp/sansamp_campos.txt");
        }
        write_profile();
      }
    }
  });
}

void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  if (!this_ || !in || !out || nch == 0 || nf <= 0 || nf > 1024 || !in[0] || !out[0])
  {
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }
  const auto* m = static_cast<const uint8_t*>(this_);
  const bool profile = g_profile.load(std::memory_order_relaxed);
  timespec t0{};
  const bool timed = profile && clock_gettime(CLOCK_MONOTONIC, &t0) == 0;
  Inst& inst = *inst_for(this_);
  if (g_use_orig.load(std::memory_order_relaxed))
  {
    // Escape de diagnostico para o Pitch Delay original, nao e o bypass do BDDI.
    inst.invalidate();
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }

  // REGRA CRITICA MX5: limitar a <= 2 canais (Evil pode informar nch=6 com apenas 0..1 validos)
  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  const bool bypass = m[0x26b] != 0;
  if (bypass && inst.fade == 0)
  {
    copy_dry(in, out, n2, 0, nf);
    if (inst.initialized)
    {
      inst.idle_frames += nf;
      if (inst.idle_frames >= kIdleFrames) inst.invalidate();
    }
    return;
  }

  flush_denormals_to_zero();
  read_params(m, inst);
  if (!inst.initialized)
  {
    inst.dsp.init(48000.f);
    inst.initialized = true;
  }
  if (!bypass) inst.idle_frames = 0;
  render(inst, in, out, n2, nf, bypass);

  g_blocks.fetch_add(1, std::memory_order_relaxed);
  if (!timed) return;
  timespec t1{};
  if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) return;
  const int64_t ns = static_cast<int64_t>(t1.tv_sec - t0.tv_sec) * 1000000000 + t1.tv_nsec - t0.tv_nsec;
  record_profile(static_cast<uint32_t>(ns / 1000));
  for (size_t i = 0; i < sizeof kDebugOffsets / sizeof kDebugOffsets[0]; ++i)
  {
    uint32_t bits;
    std::memcpy(&bits, m + kDebugOffsets[i], sizeof bits);
    g_debug_values[i].store(bits, std::memory_order_relaxed);
  }
}

__attribute__((constructor)) void install()
{
  char exe[256];
  const ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (n <= 0) return;
  exe[n] = 0;
  if (std::strcmp(exe, "/usr/Evil/Evil") != 0) return;
  std::error_code ec;
  if (std::filesystem::exists(model_dir() / "nam_sansamp_off.txt", ec))
  {
    nam_a2_log("sansamp: desligado (nam_sansamp_off.txt), fica o Pitch Delay original");
    return;
  }
  uint32_t w[16] = {0};
  const int fd = open("/proc/self/mem", O_RDONLY);
  if (fd < 0) return;
  const ssize_t r = pread(fd, w, sizeof w, static_cast<off_t>(kVtable));
  close(fd);
  if (r != static_cast<ssize_t>(sizeof w) || w[8] != kOrigProcess || w[2] != 0x6e218 || w[13] != 0x44073c)
  {
    nam_a2_log("sansamp: tabela do Pitch Delay diferente do esperado (%x), fica o original", w[8]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0)
  {
    nam_a2_log("sansamp: mprotect falhou, fica o original");
    return;
  }
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  watcher();
  nam_a2_log("sansamp: Starcz BDDI V3C instalado no Pitch Delay");
}
} // namespace sansampz
'''
open(p, 'w', encoding='utf-8').write(s)
print('ok v92_sansamp')
