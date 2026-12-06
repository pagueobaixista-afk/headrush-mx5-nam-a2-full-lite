#include <semaphore.h>
#include <sched.h>
#include <unistd.h>
#include <cmath>
// libnam_hook.so -- Neural Amp Modeler (NAM, MIT-licensed,
// https://github.com/sdatkinson/NeuralAmpModelerCore) inference, injected into
// HeadRush Evil.
//
// Three hook entry points, for three different designs (oldest to current):
//
//   nam_process(this)  -- SUPERSEDED reference implementation. Replaces
//     IRLoaderProcessThread::process() (vtable slot 3). Rejected as the
//     shipped design because IRLoaderProcessThread's vtable is shared by
//     every IR Loader slot -- patching it kills real .wav IR loading
//     everywhere, not just in one pedal. Kept only as a proven-working
//     reference/fallback. ABI: this+0x68=float* input, this+0x6c=float*
//     output, this+0x70=int32_t num_samples (mono, this-only, no extra args).
//
//   nam_process_gonk(...) -- CURRENT hijack design, name kept from its
//     original (superseded) Gonkulator target for minimal churn. Replaces a
//     REAL engine object's process() vtable slot in place, on the shared
//     class -- so every instance of that pedal type loses its real function
//     board-wide. Tried against Gonkulator (dead code, no UI page --
//     nam_process_gonk was simply never invoked), then Volume (works
//     mechanically, but rejected: user needs Volume's real function, tied
//     to the expression pedal). Now targets ANXIETY OD (v1) -- see
//     patch_gonkulator.py for the full derivation -- the user's own choice
//     of a pedal they're fine sacrificing board-wide. In the optional
//     "up to 4 instances" build, the SAME hook function is also wired to
//     Anxiety OD V2's separate engine vtable (own hijack, own hook_slot,
//     own env var -- see nam_preload.cpp) -- it dispatches per-instance by
//     engine-object pointer (state_for()) regardless of which pedal class
//     called in, so no V2-specific code exists here at all. ABI:
//       void process(EngineObj* this, uint32_t param2, float** input,
//                     uint32_t numChannels, float** output, int32_t numFrames,
//                     uint32_t* flags, void* ctx)
//     input/output are arrays of per-channel float* (numChannels is 1 or 2).
//
//   nam_process_naml(...) -- additive design, currently UNREACHABLE (no UI
//     path constructs its new pedal type/menu entry -- see README.md).
//     Same 8-arg ABI as nam_process_gonk (the new engine object is a
//     byte-for-byte clone of Gonkulator's own layout, see BREAKTHROUGH
//     #6/patch_namloader.py), but this is a genuinely NEW, independent
//     object graph -- whatever real class it's cloned from is never written
//     to. Also handles Input/Output trim (see nam_set_input_trim/
//     nam_set_output_trim below), which nam_process_gonk's hijack design
//     can't offer (no spare vtable slots on an existing, shared class).
//
// All three are loaded via dlopen() by nam_preload.cpp's constructor, which
// writes the corresponding function pointer into each trampoline's hook_slot
// (see trampoline.S/trampoline_gonk.S/trampoline_naml.S/trampoline_trim.S).
//
// Model loading happens once, off the audio thread, on first process() call.
// Until it completes, audio passes through dry (never silence, never garbage).

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <sched.h>
#include <string>
#include <sys/resource.h>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>
#include <vector>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

// [mx5-v10b] rampa de bypass comum aos pedais do mod
namespace bypfade
{
constexpr int kLen = 480; // 10 ms a 48 kHz
thread_local bool g_force_on = false;
struct Slot { std::atomic<void*> key{nullptr}; int fade = -1; int64_t last_ms = 0; int flush = 0; };
constexpr int kFlush = 12000; // 250 ms de silencio pelo NAM depois de desligar (limpa a memoria do modelo)
Slot g_slots[48];
inline int64_t agora_ms()
{
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline Slot* slot_for(void* k)
{
  for (auto& s : g_slots)
    if (s.key.load(std::memory_order_relaxed) == k) return &s;
  for (auto& s : g_slots)
  {
    void* e = nullptr;
    if (s.key.compare_exchange_strong(e, k)) { s.fade = -1; return &s; }
  }
  return nullptr; // cheio: sem rampa (comportamento antigo)
}
// bypass visto pelo pedal: durante a rampa o pedal roda mesmo desligado
inline bool byp(const void* t) { return reinterpret_cast<const uint8_t*>(t)[0x26b] != 0 && !g_force_on; }
template <typename F>
inline void run(void* t, float** in, uint32_t nch, float** out, int32_t nf, F&& inner)
{
  if (!t || !in || !out || nch == 0 || nf <= 0 || nf > 1024 || !in[0] || !out[0]) { inner(); return; }
  Slot* s = slot_for(t);
  if (!s) { inner(); return; }
  const bool off = reinterpret_cast<const uint8_t*>(t)[0x26b] != 0;
  const int target = off ? 0 : kLen;
  const int64_t now = agora_ms();
  if (s->fade < 0 || now - s->last_ms > 100) { s->fade = target; s->flush = 0; } // pedal novo, rig trocado ou parado: sem rampa
  s->last_ms = now;
  if (s->fade == target) { inner(); return; }
  const uint32_t n2 = nch < 2u ? nch : 2u;
  const bool r = n2 > 1 && in[1] && out[1];
  float dry[2][1024];
  std::memcpy(dry[0], in[0], sizeof(float) * nf);
  if (r) std::memcpy(dry[1], in[1], sizeof(float) * nf);
  g_force_on = true;
  inner();
  g_force_on = false;
  const int dir = off ? -1 : 1;
  const bool dois = r && out[1] != out[0];
  int f = s->fade;
  for (int32_t i = 0; i < nf; ++i)
  {
    if (f != target) f += dir;
    const float x = static_cast<float>(f) / kLen, g = x * x * (3.f - 2.f * x);
    out[0][i] = dry[0][i] + g * (out[0][i] - dry[0][i]);
    if (dois) out[1][i] = dry[1][i] + g * (out[1][i] - dry[1][i]);
  }
  s->fade = f;
  if (off && f == 0) s->flush = kFlush; // terminou de desligar: limpar a memoria (so quem chama flush_off usa)
  if (!off) s->flush = 0;
}
// [NAM] depois de desligar, passa silencio pelo modelo (saida descartada): ao religar nao sai o resto da ultima nota
template <typename G>
inline void flush_off(void* t, uint32_t nch, int32_t nf, G&& inner_io)
{
  if (!t || nch == 0 || nf <= 0 || nf > 1024) return;
  Slot* s = nullptr;
  for (auto& x : g_slots)
    if (x.key.load(std::memory_order_relaxed) == t) { s = &x; break; }
  if (!s || s->flush <= 0 || s->fade != 0 || reinterpret_cast<const uint8_t*>(t)[0x26b] == 0) return;
  static thread_local float z[2][1024], o[2][1024];
  std::memset(z[0], 0, sizeof(float) * nf);
  std::memset(z[1], 0, sizeof(float) * nf);
  float* zi[2] = {z[0], z[1]};
  float* zo[2] = {o[0], o[1]};
  g_force_on = true;
  inner_io(zi, zo, nch < 2u ? nch : 2u);
  g_force_on = false;
  s->flush -= nf;
}
// IR (bloco de fabrica + cauda): nao da para rodar o IR desligado; no instante da troca a saida nova
// comeca colada na ultima amostra da anterior e a diferenca some em ~4 ms (tira o degrau = estalo).
struct DSlot { std::atomic<void*> key{nullptr}; int st = -1; float last[2] = {0.f, 0.f}; float off[2] = {0.f, 0.f}; int64_t last_ms = 0; };
DSlot g_dslots[16];
inline void declick(void* t, bool off, float** out, uint32_t nch, int32_t nf)
{
  if (!t || !out || nch == 0 || nf <= 0 || nf > 1024 || !out[0]) return;
  DSlot* d = nullptr;
  for (auto& s : g_dslots)
    if (s.key.load(std::memory_order_relaxed) == t) { d = &s; break; }
  if (!d)
    for (auto& s : g_dslots)
    {
      void* e = nullptr;
      if (s.key.compare_exchange_strong(e, t)) { d = &s; d->st = -1; break; }
    }
  if (!d) return;
  const int64_t now = agora_ms();
  if (now - d->last_ms > 100) { d->st = -1; d->off[0] = d->off[1] = 0.f; }
  d->last_ms = now;
  const int st = off ? 1 : 0;
  const uint32_t n = (nch > 1 && out[1] && out[1] != out[0]) ? 2u : 1u;
  if (d->st >= 0 && st != d->st)
    for (uint32_t c = 0; c < n; ++c) d->off[c] += d->last[c] - out[c][0];
  d->st = st;
  for (uint32_t c = 0; c < n; ++c)
  {
    float o = d->off[c];
    if (o != 0.f)
    {
      for (int32_t i = 0; i < nf; ++i) { out[c][i] += o; o *= 0.995f; }
      if (std::fabs(o) < 1e-6f) o = 0.f;
      d->off[c] = o;
    }
    d->last[c] = out[c][nf - 1];
  }
}
} // namespace bypfade

namespace
{

// Raw pthread_create/pthread_detach instead of std::thread everywhere in
// this file. This library is compiled with -static-libstdc++/-static-libgcc
// (needed: the real device's libstdc++.so.6 is a GCC ~10 build, GLIBCXX
// 3.4.28 max, too old for symbols this cross-toolchain's libstdc++
// generates -- confirmed, dynamic linking fails outright with "GLIBCXX_
// 3.4.32 not found"), but Evil itself and libnam_preload.so both use the
// SYSTEM libstdc++.so.6 dynamically. That split -- one self-contained
// static copy of libstdc++ internals in this .so, a separate dynamic copy
// shared by the rest of the process -- segfaults (confirmed via a minimal
// QEMU reproduction) the moment std::thread's constructor runs from inside
// this library: its internal thread bookkeeping isn't the same instance the
// rest of the process's pthread/exception machinery expects. Plain
// pthread_create is a C API with no such internal C++ static state to
// duplicate, so it sidesteps the conflict entirely.
template <typename F>
void spawn_detached(F&& fn)
{
  auto* ctx = new std::decay_t<F>(std::forward<F>(fn));
  auto* trampoline = +[](void* arg) -> void* {
    auto* f = static_cast<std::decay_t<F>*>(arg);
    (*f)();
    delete f;
    return nullptr;
  };
  pthread_t tid;
  pthread_attr_t attr;
  pthread_attr_init(&attr);
  // [mx5-v8] a MX5 tem 4 nucleos: o audio do Evil fica no 1; o trabalho pesado de fundo vai para 0/2/3
  if (sysconf(_SC_NPROCESSORS_ONLN) >= 4)
  {
    cpu_set_t cs;
    CPU_ZERO(&cs);
    CPU_SET(0, &cs); // qualquer nucleo menos o 1 (audio do Evil)
    CPU_SET(2, &cs);
    CPU_SET(3, &cs);
    pthread_attr_setaffinity_np(&attr, sizeof(cs), &cs);
  }
  const int rc = pthread_create(&tid, &attr, trampoline, ctx);
  pthread_attr_destroy(&attr);
  if (rc != 0)
  {
    delete ctx;
    return;
  }
  pthread_detach(tid);
}

// TODO: confirm Evil's actual engine sample rate (48000 assumed; check
// /Engine/... property tree or IRLoaderController's Reset() call site).
constexpr double kSampleRate = 48000.0;

// -ffast-math's crtfastmath.o sets the VFP/NEON flush-to-zero bit, but only
// on whichever thread happens to run this .so's static initializers --
// typically whatever thread calls dlopen() on us, NOT Evil's own
// already-running real-time audio thread, and NOT any thread this library
// spawns itself via pthread_create (FPSCR/FPCR is per-thread state, never
// inherited -- confirmed as the exact mechanism behind
// https://github.com/mixxxdj/mixxx/issues/16126, an almost identical
// real-hardware symptom: "full-volume digital noise" once a missing FZ bit
// let a denormal stall a real-time audio callback past its deadline).
// Without this, a WaveNet's internal hidden state naturally decays toward
// (but never quite reaches) zero during the ~100ms duck-and-switch
// fade-to-silence and during the silent prewarm blocks below -- exactly
// where denormals are most likely -- and denormal float arithmetic on ARM
// takes a slow microcoded path, a real source of the residual switch-time
// noise this is meant to close (on top of the fade/prewarm already in
// place). Cheap enough (a couple of instructions) to just call
// unconditionally at the top of every function that runs DSP::process(),
// on every thread that might do so -- there's no "set once, applies
// everywhere" version of this bit.
inline void flush_denormals_to_zero()
{
#if defined(__arm__)
  uint32_t fpscr;
  asm volatile("vmrs %0, fpscr" : "=r"(fpscr));
  fpscr |= (1u << 24); // FZ
  asm volatile("vmsr fpscr, %0" : : "r"(fpscr));
#elif defined(__aarch64__)
  uint64_t fpcr;
  asm volatile("mrs %0, fpcr" : "=r"(fpcr));
  fpcr |= (1ull << 24); // FZ
  asm volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
  // Host/x86 test builds: deliberately a no-op -- SSE's own FTZ/DAZ
  // (MXCSR) is a different register this isn't attempting to manage, and
  // denormal stalls there don't reproduce the real-hardware symptom this
  // exists for.
}

// Every *.nam model this library ever constructs/prewarms/benchmarks
// (preload_models_in_background's validity check, and
// switch_model_in_background's full construct-calibrate-prewarm) happens on
// a thread WE spawned, competing for the same single ARM core as Evil's own
// real-time audio thread -- this device has no SMP to keep them apart.
// Reported on real hardware as several distinct glitches landing right at
// model construction time, both on the very first Anxiety OD engage (the
// first-ever model load) and on every later switch (which redoes this same
// construct-prewarm work for whichever model is newly selected, cache or no
// cache -- see g_calibration_cache's own comment on what IS cached).
// Lowering this thread's niceness costs nothing (this work is not latency-
// sensitive -- nothing is listening for its result except the fade logic,
// which is happy to wait) and gives the kernel's scheduler every reason to
// always favor Evil's audio thread under contention, on Linux this is
// per-thread state (setpriority(PRIO_PROCESS, 0, ...) with who=0 resolves to
// the CALLING thread's own kernel task, not the whole process -- unlike
// POSIX's nominal process-wide semantics), so this can never lower priority
// for Evil's own threads, only threads this library spawns itself.
inline void lower_background_thread_priority()
{
  // [mx5-a2] Medido no MX5 real: a thread de audio do Evil e SCHED_RR (prio 49) e presa a UM
  // nucleo (o aparelho tem 4). Threads criadas a partir dela herdam a politica de tempo real E
  // a afinidade -- ou seja, disputavam o mesmo nucleo, na mesma prioridade, com o audio (o
  // niceness abaixo nao tem efeito em SCHED_RR). Volta para a politica normal e sai do nucleo
  // do audio; so mexe na afinidade se a herdada for de um unico nucleo.
  sched_param sp{};
  sp.sched_priority = 0;
  sched_setscheduler(0, SCHED_OTHER, &sp);
  cpu_set_t cur, others;
  CPU_ZERO(&cur);
  CPU_ZERO(&others);
  if (sched_getaffinity(0, sizeof(cur), &cur) == 0 && CPU_COUNT(&cur) == 1)
  {
    const long n = sysconf(_SC_NPROCESSORS_ONLN);
    int cnt = 0;
    for (long c = 0; c < n && c < CPU_SETSIZE; ++c)
      if (!CPU_ISSET(c, &cur))
      {
        CPU_SET(c, &others);
        ++cnt;
      }
    if (cnt > 0)
      sched_setaffinity(0, sizeof(others), &others);
  }
  setpriority(PRIO_PROCESS, 0, 19); // 19 = lowest (nicest) niceness
}

// Folder scanned for *.nam files. Originally piggybacked "Impulse
// Responses" (matching how real IRs work), but Evil's own IR-folder sync
// logic purges anything it doesn't recognize as a real IR (i.e. non-.wav)
// whenever the USB drive gets reconnected -- confirmed on real hardware,
// .nam files placed there vanish the next time the USB transfer view
// reopens. Own dedicated sibling folder instead, untouched by that sync.
// Overridable via NAM_MODEL_DIR for host-side / emulated testing only.
std::filesystem::path model_dir()
{
  if (const char* env = std::getenv("NAM_MODEL_DIR"))
    return std::filesystem::path(env);
  return "/media/az01-internal/Evil/usb_mnt/NAM";
}

// ---------------------------------------------------------------------------
// [mx5-a2] Ajustes do usuario: <pasta NAM>/nam_config.txt, lido UMA vez junto
// com a varredura dos .nam (mesmo momento, mesma thread -- nenhum acesso a
// disco novo depois disso). Linhas "chave=valor", '#' comenta.
//   quality=switch|auto|full|lite
//       switch (padrao): a chave Hi-Lo do pedal decide -- Low = A2 Lite, High = A2 Full
//       auto: maior nivel que cabe no tempo real (ignora a chave)
//       full / lite: fixo (ignora a chave)
//   margin=0.50              fracao do orcamento aceita no modo auto (0.30-0.95)
// ---------------------------------------------------------------------------
extern "C" void nam_a2_log(const char* fmt, ...);
std::atomic<int> g_cfg_quality{0}; // 0 switch (chave Hi-Lo), 1 full, 2 lite, 3 auto
std::atomic<double> g_cfg_margin{-1.0}; // <0: usa kCalibrationSafetyMargin

void load_user_config()
{
  std::ifstream in(model_dir() / "nam_config.txt");
  if (!in)
    return;
  std::string line;
  while (std::getline(in, line))
  {
    std::string t;
    for (char c : line)
    {
      if (c == '#')
        break;
      if (!std::isspace(static_cast<unsigned char>(c)))
        t.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    const auto eq = t.find('=');
    if (eq == std::string::npos)
      continue;
    const std::string key = t.substr(0, eq), val = t.substr(eq + 1);
    if (key == "quality")
      g_cfg_quality.store(val == "full" ? 1 : val == "lite" ? 2 : val == "auto" ? 3 : 0);
    else if (key == "margin")
    {
      const double m = std::strtod(val.c_str(), nullptr);
      if (m >= 0.30 && m <= 0.95)
        g_cfg_margin.store(m);
    }
  }
  nam_a2_log("config: quality=%d (0 chave Hi-Lo,1 full,2 lite,3 auto) margin=%.2f", g_cfg_quality.load(),
             g_cfg_margin.load());
}

// [mx5-a2] Estatisticas do custo real por bloco, medidas na thread de audio (so atomicos la) e
// gravadas a cada 2 s por uma thread propria em /tmp/nam_a2_stats.txt (tmpfs).
std::atomic<uint32_t> g_st_blocks{0}, g_st_sum_us{0}, g_st_max_us{0}, g_st_over{0};
std::atomic<uint32_t> g_st_mono{0}, g_st_stereo{0}, g_st_ch1{0};
std::atomic<uint32_t> g_in_peak_bits{0}, g_st_late{0}; // [mx5-v8]
std::atomic<int> g_off_active{0}, g_off_why{0};
std::atomic<int> g_pool_ready_count{0}; // [mx5-v82]
std::atomic<int> g_dbg_act{-9}, g_dbg_fade{-9}, g_dbg_idx{-9}, g_dbg_nm{-9}, g_dbg_rd{-9}, g_dbg_mode{1}, g_dbg_mono{1};
std::atomic<bool> g_a2b_on{true};
std::atomic<bool> g_cal_dbu_en{false};
std::atomic<float> g_cal_dbu_ref{12.0f};
std::atomic<bool> g_dc_on{false};
int count_claimed_instances();

void start_stats_writer()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    const char* env = std::getenv("NAM_A2_STATS");
    const std::string path = env ? env : "/tmp/nam_a2_stats.txt";
    uint32_t total_over = 0;
    for (;;)
    {
      sleep(2);
      const uint32_t blocks = g_st_blocks.exchange(0), sum = g_st_sum_us.exchange(0), mx = g_st_max_us.exchange(0);
      const uint32_t over = g_st_over.exchange(0), mono = g_st_mono.exchange(0), st = g_st_stereo.exchange(0);
      const uint32_t ch1 = g_st_ch1.exchange(0);
      const uint32_t pkb = g_in_peak_bits.exchange(0), late = g_st_late.exchange(0);
      float pk;
      std::memcpy(&pk, &pkb, 4);
      total_over += over;
      if (FILE* f = fopen(path.c_str(), "w"))
      {
        fprintf(f,
                "blocos_2s=%u media_us=%u max_us=%u acima_do_bloco_2s=%u acima_do_bloco_total=%u carga=%d "
                "mono_colapsado=%u estereo=%u um_canal=%u entrada_pico_dbfs=%.1f atrasados_2s=%u nucleo_proprio=%d motivo=%d ativo=%d fade=%d alvo=%d modelos=%d prontos=%d reserva=%d\n",
                blocks, blocks ? sum / blocks : 0, mx, over, total_over, count_claimed_instances(), mono, st, ch1,
                pk > 0.f ? 20.f * std::log10(pk) : -200.f, late, g_off_active.load(), g_off_why.load(), g_dbg_act.load(), g_dbg_fade.load(), g_dbg_idx.load(), g_dbg_nm.load(), g_dbg_rd.load(), g_pool_ready_count.load());
        fclose(f);
      }
    }
  });
}

// Legacy single-fixed-file path, used only by the superseded nam_process()
// (IRLoader reference hook). Overridable via NAM_MODEL_PATH.
const char* model_path()
{
  if (const char* env = std::getenv("NAM_MODEL_PATH"))
    return env;
  return "/media/az01-internal/Evil/usb_mnt/NAM/model.nam";
}

// Knob raw-value range assumed for normalizing into a model index. Current
// hijack target is AnxietyOD -- Drive/Tone/Level are all plain 0-100%
// knobs (unlike Gonkulator's hijacked "Rate" knob, which was 200-2000 Hz as
// a ring-mod carrier frequency -- kept as a cautionary note: getting this
// range wrong silently clamps every real knob position to the same index,
// via std::clamp(t, 0.0f, 1.0f) in knob_value_to_index()). Override via
// NAM_KNOB_MIN/NAM_KNOB_MAX if this still isn't exactly right.
//
// CONFIRMED via live-hardware wide-memory diffing: the real range is
// [0.0, 1.0] (normalized), not [0, 100] -- an earlier assumption made when
// the (wrong) +0x2ac offset was still believed to be the model-select
// field. All three real knobs default to 0.5 and were observed ranging
// 0.0-1.0 when swept to their extremes.
float knob_min()
{
  if (const char* env = std::getenv("NAM_KNOB_MIN"))
    return std::strtof(env, nullptr);
  return 0.0f;
}

float knob_max()
{
  if (const char* env = std::getenv("NAM_KNOB_MAX"))
    return std::strtof(env, nullptr);
  return 1.0f;
}

// Moved here (from the Input/Output trim section further down) so
// nam_process_gonk can use these directly -- see its own comment on why
// Tone/Level are now read straight from the engine object instead of via a
// separate injected setter.
float trim_max_db()
{
  if (const char* env = std::getenv("NAM_TRIM_MAX_DB"))
    return std::strtof(env, nullptr);
  return 12.0f;
}

// raw01 is the knob's own [0,1] range directly (NOT pre-converted to
// bipolar) -- 0.0=true silence, 0.5=unity/0dB, 1.0=+trim_max_db() boost.
// Originally symmetric bipolar [-1,+1] mapped 0% to -trim_max_db() (still
// clearly audible, e.g. -12dB), not silence -- confirmed on real hardware
// this doesn't match the expected "0% = mute" behavior of a trim/volume
// control. Below center is a plain linear amplitude fade to true zero
// (matches how a physical volume knob feels down near its minimum); at or
// above center it's the original dB-boost curve.
float trim_gain(float raw01)
{
  if (raw01 <= 0.0f)
    return 0.0f;
  if (raw01 < 0.5f)
    return raw01 / 0.5f;
  const float bipolar_above_center = (raw01 - 0.5f) * 2.0f; // 0..1
  const float db = bipolar_above_center * trim_max_db();
  return std::pow(10.0f, db / 20.0f);
}

// Every *.nam file under model_dir() is read and JSON-parsed exactly ONCE,
// the first time Anxiety OD is actually engaged, and kept in memory for the
// rest of the boot -- model switching after that never touches the
// filesystem at all, it just re-constructs a nam::DSP from the already-
// in-memory JSON.
//
// Deliberately triggered LAZILY, not eagerly at Evil startup. Tried eager
// TWICE now, both reverted on real hardware -- see nam_preload.cpp's own
// comment (right where the eager call would go) for both failure modes:
// an unconditional-every-boot filesystem scan made the USB-transfer view
// hang worse, and separately, just spawning this thread that early (from
// the LD_PRELOAD constructor, before Evil's own main() runs) broke boot
// entirely. Keeping this conditional on real pedal use (as it always was
// pre-both-attempts) avoids both failure modes -- the "never re-scan on
// every switch" benefit (see g_preload_started below) doesn't need eager
// triggering to work, only lazy-but-cached.
struct CachedModel
{
  std::string display_name; // filename only, for sorting
  nlohmann::json config;
  float loud = NAN;   // [mx5-v92] metadata.loudness (dB); NAN = o .nam nao traz
  float in_dbu = NAN; // [mx5-v92g] metadata.input_level_dbu (informativo, nao altera audio cru)
  int8_t cab_tag = 0; // [mx5-v92h] 0=desconhecido, 1=AMP ONLY (sem cab), 2=CAB (cab embutido no .nam)
};

// [mx5-v92g] Cache binario .namb (CBOR + verificacao de tamanho/mtime/FNV-1a)
struct NambHeader
{
  uint32_t magic;
  uint32_t version;
  uint64_t src_size;
  int64_t src_mtime;
  uint32_t cbor_size;
  uint32_t fnv1a;
};
constexpr uint32_t kNambMagic = 0x424D414Eu; // "NAMB"
constexpr uint32_t kNambVersion = 1u;
constexpr uint32_t kNambMaxBytes = 16u * 1024u * 1024u;

inline uint32_t namb_fnv1a(const uint8_t* d, size_t n)
{
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i)
  {
    h ^= d[i];
    h *= 16777619u;
  }
  return h;
}

inline bool namb_try_read(const std::string& cache_path, uint64_t src_size, int64_t src_mtime, nlohmann::json& out_j)
{
  FILE* f = std::fopen(cache_path.c_str(), "rb");
  if (!f)
    return false;
  NambHeader hdr{};
  if (std::fread(&hdr, sizeof(hdr), 1, f) != 1
      || hdr.magic != kNambMagic || hdr.version != kNambVersion
      || hdr.src_size != src_size || hdr.src_mtime != src_mtime
      || hdr.cbor_size == 0u || hdr.cbor_size > kNambMaxBytes)
  {
    std::fclose(f);
    return false;
  }
  std::vector<uint8_t> buf(hdr.cbor_size);
  const bool ok_rd = std::fread(buf.data(), 1, hdr.cbor_size, f) == hdr.cbor_size;
  std::fclose(f);
  if (!ok_rd || namb_fnv1a(buf.data(), buf.size()) != hdr.fnv1a)
    return false;
  try
  {
    out_j = nlohmann::json::from_cbor(buf);
    return out_j.is_object();
  }
  catch (...)
  {
    return false;
  }
}

inline void namb_try_write(const std::string& cache_dir, const std::string& cache_path,
                           uint64_t src_size, int64_t src_mtime, const nlohmann::json& j)
{
  try
  {
    ::mkdir(cache_dir.c_str(), 0755);
    std::vector<uint8_t> buf = nlohmann::json::to_cbor(j);
    if (buf.empty() || buf.size() > kNambMaxBytes)
      return;
    NambHeader hdr{};
    hdr.magic = kNambMagic;
    hdr.version = kNambVersion;
    hdr.src_size = src_size;
    hdr.src_mtime = src_mtime;
    hdr.cbor_size = static_cast<uint32_t>(buf.size());
    hdr.fnv1a = namb_fnv1a(buf.data(), buf.size());
    const std::string tmp_path = cache_path + ".tmp";
    FILE* f = std::fopen(tmp_path.c_str(), "wb");
    if (!f)
      return;
    const bool ok = (std::fwrite(&hdr, sizeof(hdr), 1, f) == 1)
                    && (std::fwrite(buf.data(), 1, buf.size(), f) == buf.size());
    std::fclose(f);
    if (ok)
      std::rename(tmp_path.c_str(), cache_path.c_str());
    else
      std::remove(tmp_path.c_str());
  }
  catch (...)
  {
    // Disco somente leitura ou cheio: ignora silenciosamente
  }
}
std::atomic<bool> g_loud_on{false}; // [mx5-v92] volume igual entre modelos (pagina 4)

// Calibration result cache, indexed the same way as g_cached_models (one
// entry per cached model, sized once preload finishes). Kept separate from
// CachedModel itself since std::atomic isn't movable and g_cached_models is
// move-assigned as a whole when preload finishes. ratio<0.0 = "not yet
// calibrated for this model". Real hardware showed glitches/occasional
// full-device reboots when repeatedly switching models -- every switch was
// redoing the full quality-tier benchmark from scratch (which itself
// reconstructs the internal WaveNet sub-model 2x per channel, once per tier
// tested), real, avoidable CPU/memory churn on every single switch. Caching
// per-model means only the FIRST time a given model is selected pays that
// cost; switching back to an already-seen model is instant. A plain mutex
// is fine here (calibration is rare -- once per distinct model ever
// selected -- never on the real-time audio path).
//
// `epoch` records which g_topology_epoch generation a cached ratio was
// computed against. A ratio computed when only 2 instances shared the
// board's CPU budget is too generous once a 3rd/4th instance joins and the
// per-instance share shrinks -- see g_topology_epoch's own comment. Tagging
// each cache entry with the epoch it was computed under (instead of
// clearing the whole cache on every topology change, which would need a
// mutex lock from the audio thread) means the existing cache-miss path
// below transparently recomputes the FIRST time -- for any reason, a live
// switch or a topology-triggered forced reload -- any model is touched
// after the epoch it was cached under goes stale.
struct CalibrationEntry
{
  double ratio = -1.0;
  int epoch = -1;
  int load = -1; // [mx5-a2] carga para a qual este nivel foi calculado
  int mode = -1; // [mx5-a2] modo (auto/full/lite) para o qual foi calculado
};
std::vector<CalibrationEntry> g_calibration_cache;
std::mutex g_calibration_cache_mutex;

// Bumped every time state_for() claims a brand-new instance slot (i.e. a
// pedal instance calls in for the very first time this boot) -- see
// count_claimed_instances()/calibrate_slimmable_quality() for why the
// shared per-block CPU budget shrinks every time another instance joins.
// Lock-free (plain atomic increment, no mutex) so bumping it from the audio
// thread (state_for() runs there) never risks blocking on a background
// thread holding g_calibration_cache_mutex.
std::atomic<int> g_topology_epoch{0};

std::vector<CachedModel> g_cached_models;
std::atomic<bool> g_models_ready{false};
std::atomic<bool> g_preload_started{false};

void preload_models_in_background()
{
  bool expected = false;
  if (!g_preload_started.compare_exchange_strong(expected, true))
    return; // already started (or done) -- only ever run once per boot

  spawn_detached([]() {
    flush_denormals_to_zero(); // brand-new thread -- see its own comment
    lower_background_thread_priority(); // ditto -- see its own comment
    std::vector<CachedModel> found;
    struct PendingCache { std::string cdir, cpath; uint64_t sz; int64_t mt; std::string display_name; };
    std::vector<PendingCache> pending_cache;
    const std::string namb_cdir = std::getenv("NAM_MODEL_DIR") ? (std::string(model_dir()) + "/.namb_cache") : std::string("/media/az01-internal/Evil/namb_cache");
    struct stat namb_dst{};
    const bool namb_has_dir = (::stat(namb_cdir.c_str(), &namb_dst) == 0);
    std::error_code ec;
    try
    {
      load_user_config(); // [mx5-a2]
    }
    catch (...)
    {
    }
    start_stats_writer(); // [mx5-a2]
    for (const auto& entry : std::filesystem::directory_iterator(model_dir(), ec))
    {
      if (ec)
        break;
      if (!entry.is_regular_file(ec))
        continue;
      // Skip macOS AppleDouble sidecar files ("._realname.nam") -- Finder
      // creates these alongside real files when copying to a FAT/exFAT USB
      // drive (metadata/resource fork it can't store natively). They carry
      // the same .nam extension but binary, non-JSON content that throws
      // when parsed. They also sort first alphabetically ('.' < any
      // letter), so left unfiltered one would silently become index 0.
      const std::string filename = entry.path().filename().string();
      if (filename.rfind("._", 0) == 0)
        continue;
      auto ext = entry.path().extension().string();
      std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
      if (ext != ".nam")
        continue;
      try
      {
        nlohmann::json j;
        struct stat st{};
        const std::string fpath = entry.path().string();
        const bool have_st = (::stat(fpath.c_str(), &st) == 0);
        const std::string cpath = namb_cdir + "/" + filename + ".namb";
        bool from_cache = false;
        if (have_st && namb_has_dir)
          from_cache = namb_try_read(cpath, static_cast<uint64_t>(st.st_size), static_cast<int64_t>(st.st_mtime), j);
        if (!from_cache)
        {
          std::ifstream in(entry.path());
          in >> j;
          // Validacao completa no primeiro carregamento antes de agendar o cache .namb
          { auto discard = nam::get_dsp(j); }
          if (have_st)
            pending_cache.push_back(PendingCache{namb_cdir, cpath, static_cast<uint64_t>(st.st_size), static_cast<int64_t>(st.st_mtime), filename});
        }
        float ld = NAN;   // [mx5-v92]
        float dbu = NAN;  // [mx5-v92g]
        int8_t cab = 0;   // [mx5-v92h] 0=?, 1=AMP ONLY, 2=CAB
        try
        {
          const auto& md = j.at("metadata");
          if (md.is_object())
          {
            if (md.contains("loudness") && md["loudness"].is_number())
              ld = md["loudness"].get<float>();
            if (md.contains("input_level_dbu") && md["input_level_dbu"].is_number())
              dbu = md["input_level_dbu"].get<float>();
            if (md.contains("gear_type") && md["gear_type"].is_string())
            {
              std::string gt = md["gear_type"].get<std::string>();
              std::transform(gt.begin(), gt.end(), gt.begin(), [](unsigned char c) { return std::tolower(c); });
              if (gt.find("cab") != std::string::npos || gt.find("ir") != std::string::npos || gt.find("full") != std::string::npos)
                cab = 2;
              else if (gt == "amp" || gt == "pedal" || gt == "amp_pedal" || gt == "drive" || gt == "distortion")
                cab = 1;
            }
          }
        }
        catch (...) {}
        found.push_back(CachedModel{filename, std::move(j)});
        found.back().loud = ld;
        found.back().in_dbu = dbu;
        found.back().cab_tag = cab;
      }
      catch (...)
      {
        // Bad/corrupt file -- skip it, don't let one bad file block every
        // other model from loading.
      }
    }

    std::sort(found.begin(), found.end(),
              [](const CachedModel& a, const CachedModel& b) { return a.display_name < b.display_name; });

    g_calibration_cache.assign(found.size(), CalibrationEntry{});
    g_cached_models = std::move(found);
    g_models_ready.store(true, std::memory_order_release);
    // [mx5-v92g] grava .namb em segundo plano apos g_models_ready=true (zero competicao com o 1o modelo/calib)
    if (!pending_cache.empty())
    {
      usleep(3000000); // cede 3 s para o 1o modelo do rig carregar e calibrar com 100% da CPU
      for (const auto& pc : pending_cache)
      {
        for (const auto& cm : g_cached_models)
        {
          if (cm.display_name == pc.display_name)
          {
            namb_try_write(pc.cdir, pc.cpath, pc.sz, pc.mt, cm.config);
            usleep(10000);
            break;
          }
        }
      }
    }
  });
}

// Fixed 101-position knob (0%..100%, one .nam file per whole percent) instead
// of the old scheme of dividing the sweep into N equal zones sized to however
// many files were found. With N files present, only steps 0..N-1 (the first
// N% of the sweep) select a file; steps N..100 are deliberately unmapped and
// must render as silence (see nam_process_gonk's fade_state==0 branch and its
// fade-to-silence swap) rather than falling back to the previous/nearest
// file -- that would silently hide the fact that no file is assigned there.
constexpr int kKnobSteps = 256; // [mx5-v92] 0..255 no Resampling

// Returns:
//   >= 0  -- file index to load (equal to the step number itself: step N
//            plays g_cached_models[N]).
//   -1    -- valid, resolved position, but this step has no file assigned
//            (step number >= file_count) -- caller must produce silence.
//   -2    -- no *.nam files available at all -- caller should stay in the
//            pre-ready dry-passthrough state, same as before this scheme.
int knob_value_to_index(float raw, int file_count)
{
  if (file_count <= 0)
    return -2;
  const float lo = knob_min();
  const float hi = knob_max();
  float t = (hi > lo) ? (raw - lo) / (hi - lo) : 0.0f;
  t = std::clamp(t, 0.0f, 1.0f);
  int step = static_cast<int>(t * static_cast<float>(kKnobSteps - 1) + 0.5f);
  step = std::clamp(step, 0, kKnobSteps - 1);
  return (step < file_count) ? step : -1;
}

// Max channels we ever need to handle (Gonkulator ABI reports 1 or 2).
constexpr int kMaxChannels = 2;

struct ModelState
{
  // One independent nam::DSP instance per channel -- NAM models carry
  // internal state (WaveNet hidden state, history ring buffers), so feeding
  // L then R through a single shared instance would corrupt both channels'
  // continuity. Dual-mono: same model config, independent per-channel state.
  std::unique_ptr<nam::DSP> dsp[kMaxChannels];
  std::atomic<bool> loading{false};
  std::atomic<bool> ready{false};

  std::atomic<bool> switching{false};
  std::atomic<int> active_index{-1};
  // NaN sentinel guarantees the very first process() call always triggers an
  // initial load attempt, regardless of whatever raw value the knob starts
  // at.
  std::atomic<float> last_seen_knob_raw{std::numeric_limits<float>::quiet_NaN()};
  // Debounce for switch_model_in_background -- see its own comment.
  std::atomic<int64_t> last_switch_attempt_ms{0};
  // Knob-settle tracking (see nam_process_gonk's own comment on the
  // "3 buzzes in a row" cascade this fixes) -- audio-thread-only, no atomic
  // needed beyond what's already required for cross-thread visibility of
  // active_index/pending_index elsewhere.
  int candidate_index = -1;
  int64_t candidate_since_ms = 0;

  // Duck-and-switch model transition (see nam_process_gonk's own comment).
  // The background load thread builds the new model into pending_dsp/
  // pending_index and only sets pending_ready -- it never touches dsp[]
  // directly. Only the AUDIO THREAD ever writes dsp[]/active_index/
  // fade_progress, which also fixes a latent thread-safety bug: previously
  // the background thread swapped s.dsp[ch] directly while the audio thread
  // could be mid-call on the very same object.
  std::unique_ptr<nam::DSP> pending_dsp[kMaxChannels];
  int pending_index = -1; // set before pending_ready; read only after
  std::atomic<bool> pending_ready{false};
  // 0=steady, 1=fading out the old model, 2=fading in the new one. Atomic
  // because switch_model_in_background (background thread) reads it to
  // avoid starting a new switch while a transition is still in flight;
  // fade_progress itself is audio-thread-only, no atomic needed.
  std::atomic<int> fade_state{0};
  // [mx5-v82] so a thread de audio: o modelo em pending_dsp veio da reserva?
  bool pend_pool = false, pend_slim = false, act_pool = false;
  int pend_load = 0, pend_mode = -1;
  int v82_cand = -3, v82_cand_mode = -1;
  // carregamento antigo (thread de fundo) entrega aqui; a thread de audio decide se usa
  std::unique_ptr<nam::DSP> bg_dsp[kMaxChannels];
  int bg_index = -1;
  std::atomic<bool> bg_ready{false};
  int64_t v82_since = 0, v82_first_ms = 0;
  std::atomic<bool> saw_stereo{false}; // [mx5-v81] so aquece o canal 2 se ja houve estereo
  int32_t fade_progress = 0;

  // Topology epoch (see g_topology_epoch) this instance last completed a
  // load/reload under. Compared against the live g_topology_epoch in
  // nam_process_gonk's steady-state path; a mismatch means another
  // instance has joined the board since, shrinking everyone's shared
  // per-block budget, so this instance is forced through the same duck-
  // and-reload cycle a knob-driven switch uses to recalibrate its quality
  // tier. Only ever written by the audio thread (at install time), so
  // relaxed load/store would suffice, but kept acquire/release to match
  // the rest of this struct's cross-thread-visible fields.
  std::atomic<int> calibrated_epoch{-1};
  // Set (audio-thread-only, no atomic needed -- same thread that reads it)
  // when the CURRENT fade-out/reload cycle was armed by a topology-epoch
  // staleness check rather than a genuine knob-driven model change. Bypasses
  // the "knob settled back on the same model, no background work needed"
  // shortcut so the cycle actually reaches switch_model_in_background and
  // recalculates the quality tier. Cleared only once the reload is actually
  // installed (not merely attempted), so the existing fade_state==3 retry
  // safety-net still re-requests a forced reload if the first attempt was
  // lost (debounced / lost the `switching` CAS).
  bool force_recalibrate = false;

  // Which engine object (this_) this slot belongs to -- see state_for().
  std::atomic<void*> owner_this{nullptr};

  // [mx5-a2] carga real desta instancia
  std::atomic<int64_t> last_active_ms{0}; // ultima chamada NAO em bypass
  std::atomic<int> eff_channels{1};       // canais realmente processados (1 se L == R)
  std::atomic<int> calib_load{0};         // carga total usada na ultima calibracao
  std::atomic<bool> slimmable_active{false};
  int load_check_countdown = 0; // so a thread de audio
  int overload_hits = 0;        // so a thread de audio

  // [mx5-a2] chave Hi-Lo do Anxiety OD: byte em this_+0x554 (0 = Low, 1 = High), achado por
  // comparacao de memoria no MX5 real (unico byte que muda ao alternar a chave).
  std::atomic<int> hilo{0};
  std::atomic<int> calib_mode{-1}; // modo usado na ultima calibracao (-1 = nenhuma)
  int mode_mismatch_blocks = 0;    // so a thread de audio
};

// Nivel desejado para esta instancia: 0 = automatico, 1 = Full, 2 = Lite.
inline int desired_mode(const ModelState& s)
{
  const int cfg = g_cfg_quality.load(std::memory_order_relaxed);
  if (cfg == 0)
  {
    const int h = s.hilo.load(std::memory_order_relaxed);
    return h == 2 ? 0 : h ? 1 : 2; // [mx5-v8] AUTO / FULL / LITE
  }
  return cfg == 3 ? 0 : cfg;
}

// Anxiety OD's process() is hijacked on the SHARED CLASS VTABLE -- every
// instance of the pedal anywhere on the board calls into the same
// nam_process_gonk. A single global ModelState (the original design, when
// only one instance was ever tested) meant a second Anxiety OD instance
// would share the SAME loaded nam::DSP objects -- feeding two logically
// independent audio streams into one WaveNet's internal hidden state/history
// buffers as if they were one continuous stream. Confirmed on real hardware:
// adding a second instance produced "crazy noise", exactly the symptom of
// corrupted streaming-model state. Fixed by keying state per engine-object
// pointer instead of a single singleton.
//
// Lock-free fixed-size table (not a mutex-protected map): claimed by the
// first process() call from a never-before-seen this_, kept PERMANENTLY for
// the rest of the boot -- slots are never released, even after the owning
// pedal is deleted. This means the real consumption isn't "how many Anxiety
// OD instances exist at once" but "how many DISTINCT instances have EVER
// existed this boot", which climbs every time a pedal is added+deleted+
// re-added (e.g. during exploratory testing/undo-redo), not just from
// genuinely concurrent instances. Confirmed on real hardware: a single test
// session produced 11 distinct this_ pointers -- kMaxInstances=4 (sized for
// "a few pedals on a board at once") silently collapsed instances 5+ onto
// one shared fallback slot, reintroducing the exact cross-instance audio
// corruption the per-instance design was built to prevent. Sized generously
// now for a long exploratory session, not just a static board -- each
// unclaimed slot costs a few bytes of atomics, negligible.
constexpr int kMaxInstances = 64;
ModelState g_instances[kMaxInstances];

ModelState& state_for(void* this_)
{
  for (auto& inst : g_instances)
  {
    if (inst.owner_this.load(std::memory_order_acquire) == this_)
      return inst;
  }
  for (auto& inst : g_instances)
  {
    void* expected = nullptr;
    if (inst.owner_this.compare_exchange_strong(expected, this_, std::memory_order_acq_rel))
    {
      // A brand-new instance just joined the shared per-block CPU budget --
      // see g_topology_epoch's own comment. Lock-free increment only; the
      // per-model cache itself is left alone here (no mutex from the audio
      // thread) and instead goes stale lazily, tagged by epoch.
      g_topology_epoch.fetch_add(1, std::memory_order_release);
      return inst;
    }
  }
  return g_instances[kMaxInstances - 1]; // all slots claimed -- degrade, don't crash
}

// Superseded nam_process()/nam_process_gonk() hooks' state.
ModelState& state()
{
  static ModelState s;
  return s;
}

// Current, additive nam_process_naml() hook's state -- deliberately a
// SEPARATE instance from state() above. The additive engine object and a
// hijacked Gonkulator instance are independent objects (possibly both
// present at once during the transition off the hijack design), so they must
// never share a "currently loaded model"/"currently switching" state.
ModelState& state_naml()
{
  static ModelState s;
  return s;
}

void load_fixed_path_in_background()
{
  auto& s = state();
  bool expected = false;
  if (!s.loading.compare_exchange_strong(expected, true))
    return; // already loading (or loaded) -- don't spawn twice

  spawn_detached([&s]() {
    try
    {
      const auto path = std::filesystem::path(model_path());
      std::unique_ptr<nam::DSP> loaded[kMaxChannels];
      for (auto& d : loaded)
      {
        d = nam::get_dsp(path);
        // buffer size here is advisory (prewarm sizing); real calls pass the
        // actual per-block num_samples to process() regardless.
        d->Reset(kSampleRate, 128);
      }
      for (int i = 0; i < kMaxChannels; ++i)
        s.dsp[i] = std::move(loaded[i]);
      s.ready.store(true, std::memory_order_release);
    }
    catch (...)
    {
      // Leave ready=false: process() keeps passing audio through dry.
      // (No model file yet, bad JSON, unsupported architecture, etc.)
    }
  });
}

// Minimum time between switch attempts, regardless of how often process()
// sees a changed raw value. Defensive: if a knob-value field ever turns out
// to be some other, continuously-changing internal parameter (not a stable
// UI knob), every process() call would otherwise see raw != prev and fire a
// fresh switch attempt on every single audio block. A human turning a
// physical knob does not need more than a few switch attempts per second;
// anything faster than this is either noise or a wrong-offset assumption,
// not real input.
constexpr int64_t kMinSwitchIntervalMs = 250;

// How long the knob must stay resolved to the SAME zone before a switch is
// even attempted for it -- see nam_process_gonk's own comment on the
// "several buzzes in a row on one knob turn" cascade this fixes. A real
// turning gesture sweeps through every zone between start and end; without
// this, each zone briefly passed through could start (and sometimes finish
// and get installed, each with its own full duck-and-switch fade) before the
// knob moved on. 150ms is comfortably longer than the brief hand-deceleration
// pauses within a single continuous turn, but short enough not to feel
// laggy once the knob actually stops.
constexpr int64_t kKnobSettleMs = 150;

int64_t now_ms()
{
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// A2 models expose a discrete set of quality tiers (SlimmableModel::
// SetSlimmableSize, 0.0=minimum/"Lite" .. 1.0=maximum/"Full" -- see
// https://www.tone3000.com/guides/nam-a2-the-complete-guide). Forcing 0.0
// always (the first working fix for the real-hardware glitching) is
// needlessly conservative for models with headroom to spare. This benchmarks
// every tier this specific model actually offers (GetSlimmableSizeBreakpoints
// tells us how many exist -- not all models have the same count) by running
// real inference on silent synthetic blocks at the real hardware's observed
// block size, from highest quality down, and keeps the highest tier whose
// measured time stays safely under the real-time budget. Runs entirely on
// the background load thread (SetSlimmableSize is documented "thread-safe,
// not real-time-safe"), never the audio thread, so this adds zero real-time
// risk -- worst case it takes a bit longer to finish loading.
constexpr int kCalibrationBlockSize = 48; // matches observed real hardware numFrames
constexpr int kCalibrationIters = 8;
// Require measured time under 50% of budget, not 100% (originally 70%,
// tightened after real-hardware testing -- see below). Real playing
// conditions have more jitter/contention than a clean synthetic benchmark,
// and the whole point of this feature is avoiding glitches, not chasing the
// exact edge of what's possible.
constexpr double kCalibrationSafetyMargin = 0.5;

// Every Anxiety OD instance anywhere on the board shares the SAME per-block
// real-time deadline (they're all processed within the same audio callback)
// -- but each instance's calibration used to assume it was the ONLY user of
// that budget. Confirmed on real hardware: instance A calibrated fine alone
// (691us against a 1000us budget, passed its own 70%-margin check), but once
// instance B was also active, A's real measured cost was 1503us -- both
// instances' individually-"safe" costs simply added up past the shared
// deadline. Dividing the budget by how many instances are currently claimed
// (see state_for()) doesn't retroactively fix an already-loaded instance's
// choice, but ensures every NEW calibration accounts for the others that
// already exist.
// [mx5-a2] Antes: contava toda instancia que JA EXISTIU neste boot (cada troca de rig somava
// uma), e o orcamento encolhia ate tudo cair para o Lite -- medido no MX5 real ("3 inst." com
// no maximo 2 pedais). Agora: soma os canais processados pelas instancias que rodaram fora de
// bypass nos ultimos kInstanceActiveWindowMs.
constexpr int64_t kInstanceActiveWindowMs = 40;
int count_claimed_instances()
{
  const int64_t now = now_ms();
  int n = 0;
  for (auto& inst : g_instances)
    if (inst.owner_this.load(std::memory_order_acquire) != nullptr
        && now - inst.last_active_ms.load(std::memory_order_relaxed) < kInstanceActiveWindowMs)
      n += std::max(1, inst.eff_channels.load(std::memory_order_relaxed));
  return n;
}

double calibrate_slimmable_quality(nam::DSP& dsp, nam::SlimmableModel& slimmable, int want)
{
  const int concurrent_instances = std::max(1, count_claimed_instances());
  const double budget_us = static_cast<double>(kCalibrationBlockSize) / kSampleRate * 1e6 / concurrent_instances;
  const auto breakpoints = slimmable.GetSlimmableSizeBreakpoints();
  const size_t num_tiers = breakpoints.size() + 1;

  // [mx5-a2] margem e nivel forcado vindos de nam_config.txt
  const double cfg_margin = g_cfg_margin.load();
  const double margin = cfg_margin > 0.0 ? cfg_margin : kCalibrationSafetyMargin;
  const int forced = want; // 1 full, 2 lite (chave Hi-Lo ou nam_config.txt); 0 = automatico
  if (forced == 1 || forced == 2)
  {
    const size_t tier = forced == 1 ? num_tiers - 1 : 0;
    const double ratio = (static_cast<double>(tier) + 0.5) / static_cast<double>(num_tiers);
    slimmable.SetSlimmableSize(ratio);
    dsp.Reset(kSampleRate, kCalibrationBlockSize);
    nam_a2_log("calib: nivel %zu/%zu escolhido (%s; quality=%d)", tier + 1, num_tiers,
               forced == 1 ? "FULL" : "LITE", g_cfg_quality.load());
    return ratio;
  }

  // A silent buffer risks underestimating real cost if the model (or Eigen's
  // own codepaths) has any signal-dependent fast path for near-zero input --
  // a low-amplitude sine is closer to a real, continuously-varying guitar
  // signal and won't trigger such a shortcut.
  std::vector<float> test_signal(static_cast<size_t>(kCalibrationBlockSize));
  for (int i = 0; i < kCalibrationBlockSize; ++i)
    test_signal[static_cast<size_t>(i)] =
      0.3f * static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * 220.0 * i / kSampleRate));
  std::vector<float> scratch(static_cast<size_t>(kCalibrationBlockSize), 0.0f);
  float* in_arr[1] = {test_signal.data()};
  float* out_arr[1] = {scratch.data()};

  for (size_t tier = num_tiers; tier-- > 0;) // highest quality first
  {
    const double ratio = (static_cast<double>(tier) + 0.5) / static_cast<double>(num_tiers);
    slimmable.SetSlimmableSize(ratio);
    dsp.Reset(kSampleRate, kCalibrationBlockSize); // re-warm at this tier before timing

    double it_us[kCalibrationIters];
    for (int iter = 0; iter < kCalibrationIters; ++iter)
    {
      const auto t0 = std::chrono::steady_clock::now();
      dsp.process(in_arr, out_arr, kCalibrationBlockSize);
      it_us[iter] = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    }
    std::sort(it_us, it_us + kCalibrationIters); // [mx5-v81] mediana
    const double avg_us = 0.5 * (it_us[kCalibrationIters / 2 - 1] + it_us[kCalibrationIters / 2]);

    const bool fits = avg_us < budget_us * margin;
    nam_a2_log("calib: nivel %zu/%zu = %.0f us/bloco; limite %.0f us (orcamento %.0f us, %d inst., margem %.2f) -> %s",
               tier + 1, num_tiers, avg_us, budget_us * margin, budget_us, concurrent_instances, margin,
               fits ? "USADO" : "nao cabe");
    if (fits)
      return ratio;
  }
  return 0.0; // nothing fit safely -- fall back to minimum/Lite
}

// Kicks off (at most one concurrent, rate-limited) background switch:
// re-constructs a nam::DSP from the already-in-memory cached JSON (see
// g_cached_models) and atomically swaps it in. Touches no filesystem at
// all -- only runs on a detached worker thread regardless.
//
// `force_reload_same_model`: bypasses the "knob landed back on the model
// already active -- nothing to do" early-return below, for a topology-
// triggered retroactive recalibration (see ModelState::force_recalibrate)
// that deliberately wants to reconstruct the SAME model, so its quality
// tier gets recomputed against the (now smaller) per-instance budget --
// see calibrate_slimmable_quality/g_topology_epoch.
// ---------------------------------------------------------------------------------------
// [mx5-v82] Reserva de modelos prontos. Um slot por arquivo; estados: 0 vazio, 1 pronto,
// 2 ocupado (quem fez o CAS para 2 e o dono ate gravar outro estado), 4 usado (so precisa
// reaquecer com silencio, bem mais rapido que montar de novo), 5 falhou (nao tenta mais).
struct PoolSlot
{
  std::atomic<int> st{0};
  nam::DSP* d = nullptr;
  int load = 0, mode = -1;
  bool slim = false;
};
constexpr int kPoolMax = 256;
constexpr int64_t kPoolSettleMs = 8;
PoolSlot g_pool[3][kPoolMax]; // uma reserva por nivel: 0 AUTO, 1 FULL, 2 LITE
std::atomic<int> g_pool_want_mode{-1};
std::atomic<int> g_pool_focus{0};
std::atomic<bool> g_pool_started{false};
std::atomic<bool> g_pool_off{false};
std::atomic<nam::DSP*> g_trash[32];

// a thread de audio nunca libera memoria: entrega para a thread de fundo
inline void pool_trash(nam::DSP* d)
{
  if (!d)
    return;
  for (auto& t : g_trash)
  {
    nam::DSP* e = nullptr;
    if (t.compare_exchange_strong(e, d))
      return;
  }
  delete d;
}

inline bool pool_tag_ok(const PoolSlot& p, int mode, int load)
{
  return p.mode == mode && (mode != 0 || !p.slim || p.load == load);
}

inline nam::DSP* pool_take(int idx, int mode, int load, bool* slim, int* eload)
{
  if (idx < 0 || idx >= kPoolMax || mode < 0 || mode > 2)
    return nullptr;
  auto& p = g_pool[mode][idx];
  int e = 1;
  if (!p.st.compare_exchange_strong(e, 2))
    return nullptr;
  if (!pool_tag_ok(p, mode, load))
  {
    p.st.store(1);
    return nullptr;
  }
  nam::DSP* d = p.d;
  p.d = nullptr;
  *slim = p.slim;
  *eload = p.load;
  p.st.store(0);
  return d;
}

// devolve um modelo que saiu da reserva e nunca tocou
inline void pool_give(int idx, nam::DSP* d, int mode, int load, bool slim, int st_final = 1)
{
  if (!d)
    return;
  int e = 0;
  if (idx < 0 || idx >= kPoolMax || mode < 0 || mode > 2 || !g_pool[mode][idx].st.compare_exchange_strong(e, 2))
  {
    pool_trash(d);
    return;
  }
  auto& p = g_pool[mode][idx];
  p.d = d;
  p.mode = mode;
  p.load = load;
  p.slim = slim;
  p.st.store(st_final);
}

inline void v82_drop(ModelState& s)
{
  nam::DSP* d0 = s.pending_dsp[0].release();
  if (s.pend_pool)
    pool_give(s.pending_index, d0, s.pend_mode, s.pend_load, s.pend_slim);
  else
    pool_trash(d0);
  pool_trash(s.pending_dsp[1].release());
  s.pend_pool = false;
  s.pending_ready.store(false, std::memory_order_release);
}

inline bool v82_stage(ModelState& s, int idx, int want)
{
  bool slim = false;
  int el = 0;
  nam::DSP* d = pool_take(idx, want, std::max(1, count_claimed_instances()), &slim, &el);
  if (!d)
    return false;
  v82_drop(s);
  s.pending_dsp[0].reset(d);
  s.pending_index = idx;
  s.pend_pool = true;
  s.pend_slim = slim;
  s.pend_load = el;
  s.pend_mode = want;
  s.pending_ready.store(true, std::memory_order_release);
  return true;
}

inline void v82_install(ModelState& s)
{
  for (int i = 0; i < kMaxChannels; ++i)
  {
    nam::DSP* old = s.dsp[i].release();
    if (i == 0 && s.act_pool) // veio da reserva: volta como "usado" e so e reaquecido
      pool_give(s.active_index.load(std::memory_order_relaxed), old, s.calib_mode.load(std::memory_order_relaxed),
                s.calib_load.load(std::memory_order_relaxed), s.slimmable_active.load(std::memory_order_relaxed), 4);
    else
      pool_trash(old);
    s.dsp[i] = std::move(s.pending_dsp[i]);
  }
  s.act_pool = s.pend_pool;
  if (s.pend_pool)
  {
    s.slimmable_active.store(s.pend_slim, std::memory_order_relaxed);
    s.calib_load.store(s.pend_load, std::memory_order_relaxed);
    s.calib_mode.store(s.pend_mode, std::memory_order_relaxed);
    s.pend_pool = false;
  }
}

nam::DSP* pool_build(int idx, int want, int load, bool* slim)
{
  std::unique_ptr<nam::DSP> d = nam::get_dsp(g_cached_models[static_cast<size_t>(idx)].config);
  d->Reset(kSampleRate, 128);
  *slim = false;
  if (auto* sl = dynamic_cast<nam::SlimmableModel*>(d.get()))
  {
    *slim = true;
    std::lock_guard<std::mutex> lock(g_calibration_cache_mutex);
    auto& entry = g_calibration_cache[static_cast<size_t>(idx)];
    const int live_epoch = g_topology_epoch.load(std::memory_order_acquire);
    if (entry.ratio < 0.0 || entry.epoch != live_epoch || entry.load != load || entry.mode != want)
    {
      entry.ratio = calibrate_slimmable_quality(*d, *sl, want);
      entry.epoch = live_epoch;
      entry.load = load;
      entry.mode = want;
    }
    else
      sl->SetSlimmableSize(entry.ratio);
  }
  d->Reset(kSampleRate, 128);
  std::vector<float> silence(128, 0.0f), scratch(128, 0.0f);
  float* in_arr[1] = {silence.data()};
  float* out_arr[1] = {scratch.data()};
  for (int32_t done = 0; done < 16384; done += 128)
  {
    d->process(in_arr, out_arr, 128);
    usleep(250); // sem pressa: deixa o barramento de memoria para o audio
  }
  return d.release();
}

long pool_mem_available_mb()
{
  long kb = -1;
  if (FILE* f = std::fopen("/proc/meminfo", "r"))
  {
    char line[128];
    while (std::fgets(line, sizeof line, f))
      if (std::sscanf(line, "MemAvailable: %ld kB", &kb) == 1)
        break;
    std::fclose(f);
  }
  return kb < 0 ? 100000 : kb / 1024;
}

void pool_start()
{
  bool e = false;
  if (!g_pool_started.compare_exchange_strong(e, true))
    return;
  spawn_detached([]() {
    flush_denormals_to_zero();
    lower_background_thread_priority();
    { cpu_set_t c3; CPU_ZERO(&c3); CPU_SET(3, &c3); sched_setaffinity(0, sizeof(c3), &c3); }
    std::error_code ec;
    if (std::filesystem::exists(model_dir() / "nam_reserva_off.txt", ec))
    {
      g_pool_off.store(true);
      nam_a2_log("reserva: desligada (nam_reserva_off.txt)");
      for (;;)
      {
        for (auto& t : g_trash)
          delete t.exchange(nullptr);
        usleep(50000);
      }
    }
    int cand_load = 0, stable_load = 1, last_full = -1;
    int64_t cand_since = 0;
    bool low_mem_logged = false;
    for (;;)
    {
      for (auto& t : g_trash)
        delete t.exchange(nullptr);
      const int want = g_pool_want_mode.load(std::memory_order_relaxed);
      if (!g_models_ready.load(std::memory_order_acquire) || want < 0 || want > 2 ||
          access("/sys/kernel/config/usb_gadget/g1/functions/uac2_az01.otg0", F_OK) == 0)
      {
        usleep(200000);
        continue;
      }
      const int n = std::min(static_cast<int>(g_cached_models.size()), kPoolMax);
      const int claimed = count_claimed_instances();
      const int load_now = claimed > 0 ? claimed : stable_load;
      if (load_now != cand_load)
      {
        cand_load = load_now;
        cand_since = now_ms();
      }
      if (now_ms() - cand_since >= 3000) // a carga so vale depois de estavel (troca de rig)
        stable_load = cand_load;
      const int load = stable_load;
      const int focus = std::clamp(g_pool_focus.load(std::memory_order_relaxed), 0, std::max(0, n - 1));
      int ready_n = 0;
      for (int i = 0; i < n; ++i)
        if (g_pool[want][i].st.load() == 1 && pool_tag_ok(g_pool[want][i], want, load))
          ++ready_n;
      g_pool_ready_count.store(ready_n, std::memory_order_relaxed);
      // primeiro o nivel em uso, do modelo mais perto do knob para fora; depois os outros niveis
      int pick = -1, mode = want;
      for (int k = 0; k < 3 && pick < 0; ++k)
      {
        mode = (want + k) % 3;
        for (int dist = 0; dist < n && pick < 0; ++dist)
          for (int sgn = 0; sgn < 2 && pick < 0; ++sgn)
          {
            const int i = sgn ? focus + dist : focus - dist;
            if (i < 0 || i >= n)
              continue;
            const int st = g_pool[mode][i].st.load();
            if (st == 0 || st == 4 || (st == 1 && !pool_tag_ok(g_pool[mode][i], mode, load)))
              pick = i;
          }
      }
      if (pick < 0)
      {
        if (last_full != ready_n)
          nam_a2_log("reserva: completa, %d modelos x 3 niveis (carga %d, livre %ld MB)", n, load,
                     pool_mem_available_mb());
        last_full = ready_n;
        usleep(20000);
        continue;
      }
      last_full = -1;
      if (pool_mem_available_mb() < 150)
      {
        if (!low_mem_logged)
          nam_a2_log("reserva: memoria baixa, parou (nivel em uso com %d modelos)", ready_n);
        low_mem_logged = true;
        usleep(500000);
        continue;
      }
      auto& p = g_pool[mode][pick];
      int st = p.st.load();
      if ((st != 0 && st != 1 && st != 4) || !p.st.compare_exchange_strong(st, 2))
        continue;
      if (st == 4 && p.d && pool_tag_ok(p, mode, load))
      {
        // usado: silencio por mais que o campo receptivo zera o estado, igual a um modelo novo
        std::vector<float> silence(128, 0.0f), scratch(128, 0.0f);
        float* in_arr[1] = {silence.data()};
        float* out_arr[1] = {scratch.data()};
        for (int32_t done = 0; done < 24064; done += 128)
          p.d->process(in_arr, out_arr, 128);
        p.st.store(1);
        continue;
      }
      delete p.d; // pronto mas no nivel antigo
      p.d = nullptr;
      try
      {
        bool slim = false;
        p.d = pool_build(pick, mode, load, &slim);
        p.mode = mode;
        p.load = load;
        p.slim = slim;
        p.st.store(1);
      }
      catch (...)
      {
        p.d = nullptr;
        p.st.store(5);
      }
    }
  });
}
// ---------------------------------------------------------------------------------------

void switch_model_in_background(ModelState& s, float raw, bool force_reload_same_model = false)
{
  const int64_t now = now_ms();
  const int64_t last = s.last_switch_attempt_ms.load(std::memory_order_relaxed);
  if (now - last < kMinSwitchIntervalMs)
    return; // debounced -- too soon since the last attempt
  s.last_switch_attempt_ms.store(now, std::memory_order_relaxed);

  if (!g_models_ready.load(std::memory_order_acquire))
  {
    preload_models_in_background(); // no-op if already started -- see its own comment
    return; // not finished yet -- next raw-change (or retry, see
            // nam_process_gonk) will try again
  }

  // Don't start a new background load while a previous one's result is
  // still being duck-and-switched in by the audio thread, or is sitting
  // unpicked-up in the pending slot -- see ModelState's own comment on why
  // dsp[]/pending_dsp[] are each owned by exactly one thread. fade_state==3
  // (already muted, waiting on an earlier request) is allowed through: the
  // pickup block's stale-pending-drop path calls back in here to replace a
  // load the knob has already moved past, while staying muted throughout.
  const int fade_state_now = s.fade_state.load(std::memory_order_relaxed);
  if ((fade_state_now != 0 && fade_state_now != 3) || s.pending_ready.load(std::memory_order_acquire)
      || s.bg_ready.load(std::memory_order_acquire))
    return;

  bool expected = false;
  if (!s.switching.compare_exchange_strong(expected, true))
    return; // a switch is already in flight; the next process() call that
            // still sees a changed value will retry once this one finishes

  spawn_detached([&s, raw, force_reload_same_model]() {
    // Everything in this thread body runs inside this try/catch, on purpose:
    // an exception escaping a detached thread's entry function calls
    // std::terminate() *without* unwinding (the Reset guard below would never
    // run), which not only kills the whole process but was observed to hang
    // rather than cleanly abort under QEMU-user ARM emulation.
    flush_denormals_to_zero(); // brand-new thread -- see its own comment
    lower_background_thread_priority(); // ditto -- see its own comment
    { cpu_set_t c3; CPU_ZERO(&c3); CPU_SET(3, &c3); sched_setaffinity(0, sizeof(c3), &c3); } // [mx5-v81]
    try
    {
      struct Reset
      {
        std::atomic<bool>& flag;
        ~Reset() { flag.store(false, std::memory_order_release); }
      } reset{s.switching};

      const int idx = knob_value_to_index(raw, static_cast<int>(g_cached_models.size()));
      if (idx == -2 || (idx == s.active_index.load(std::memory_order_acquire) && !force_reload_same_model))
        return; // no files found at all, or knob moved but landed back on the same state
                // (unless a forced recalibration deliberately wants this same model rebuilt)

      if (idx == -1)
      {
        // This step has no file assigned -- target is silence. Nothing to
        // build/prewarm/calibrate; just stage the silent target so the audio
        // thread ducks out the current model and swaps to nothing (see
        // nam_process_gonk's fade-complete swap and fade_state==0 branch).
        for (int i = 0; i < kMaxChannels; ++i)
          s.bg_dsp[i].reset();
        s.bg_index = idx;
        s.bg_ready.store(true, std::memory_order_release); // [mx5-v82]
        return;
      }
      const nlohmann::json& config = g_cached_models[static_cast<size_t>(idx)].config;

      std::unique_ptr<nam::DSP> loaded[kMaxChannels];
      double chosen_ratio = 1.0;
      constexpr int32_t kPrewarmSamples = 16384;
      constexpr int32_t kPrewarmBlockSize = 128;
      for (int i = 0; i < kMaxChannels; ++i)
      {
        auto& d = loaded[i];
        d = nam::get_dsp(config);
        if (i == 0) // [mx5-a2]
          s.slimmable_active.store(dynamic_cast<nam::SlimmableModel*>(d.get()) != nullptr,
                                   std::memory_order_relaxed);
        d->Reset(kSampleRate, 128); // establish sample rate/buffer size FIRST --
                                     // see the explicit manual prewarm below for
                                     // why this must happen before, not after,
                                     // any calibration/warm-up processing.
        // A2 models can run "Full" (desktop CPU) or "Lite" (pedalboard-class
        // hardware) at a large cost difference for the same capture -- see
        // https://www.tone3000.com/guides/nam-a2-the-complete-guide -- via
        // this runtime SlimmableModel interface (0.0=minimum/Lite,
        // 1.0=maximum/Full, and SlimmableWavenet defaults to 1.0/Full unless
        // told otherwise). Real-hardware profiling confirmed Full mode
        // running ~50% over this device's real-time per-block budget even
        // with -O3/-ffast-math -- a genuine compute ceiling this device's
        // ARM core can't close, not a bug. Non-slimmable models (plain
        // WaveNet/LSTM/etc, dynamic_cast fails) are unaffected -- this is a
        // no-op for them.
        if (auto* slimmable = dynamic_cast<nam::SlimmableModel*>(d.get()))
        {
          // Calibrate once (channel 0's instance -- same model/config, so
          // the same tier is safe for every channel) instead of forcing the
          // lowest tier always; apply the result to every channel afterward.
          // Cached per-model (see g_calibration_cache's own comment) --
          // real hardware showed glitches/occasional full-device reboots
          // when repeatedly switching, and redoing this full benchmark (2x
          // internal sub-model reconstruction per tier tested) on every
          // single switch was pure avoidable churn once a model has already
          // been calibrated once.
          if (i == 0)
          {
            std::lock_guard<std::mutex> lock(g_calibration_cache_mutex);
            auto& entry = g_calibration_cache[static_cast<size_t>(idx)];
            const int live_epoch = g_topology_epoch.load(std::memory_order_acquire);
            // Stale-by-epoch counts as a miss too, not just never-calibrated
            // -- see CalibrationEntry's own comment.
            // [mx5-a2] espera instancias de um rig anterior sairem da janela de atividade
            usleep(static_cast<useconds_t>((kInstanceActiveWindowMs + 20) * 1000));
            const int cur_load = std::max(1, count_claimed_instances());
            const int want = desired_mode(s);
            if (entry.ratio < 0.0 || entry.epoch != live_epoch || entry.load != cur_load || entry.mode != want)
            {
              entry.ratio = calibrate_slimmable_quality(*d, *slimmable, want);
              entry.epoch = live_epoch;
              entry.load = cur_load;
              entry.mode = want;
            }
            else
              slimmable->SetSlimmableSize(entry.ratio);
            chosen_ratio = entry.ratio;
            s.calib_load.store(cur_load, std::memory_order_relaxed);
            s.calib_mode.store(want, std::memory_order_relaxed);
          }
          else
            slimmable->SetSlimmableSize(chosen_ratio);
        }

        // calibrate_slimmable_quality (above, channel-0/cache-miss path only)
        // calls dsp.Reset(kSampleRate, kCalibrationBlockSize) once per tier
        // while benchmarking, which -- same as any Reset() call -- resizes
        // mMaxBufferSize to that tier's benchmark block size (48), not back to
        // the 128 set at the top of this loop. Confirmed via host-side wav
        // testing (no device/emulation needed to hit this): the very first
        // time ANY SlimmableModel-architecture .nam file is ever selected
        // (first cache miss), the manual prewarm loop right below then calls
        // process() with kPrewarmBlockSize=128 against a model whose
        // mMaxBufferSize is still 48 from calibration's last Reset --
        // `assert(num_frames <= mMaxBufferSize)` in wavenet/model.cpp fires
        // immediately. Worse than a normal crash: this runs on a
        // pthread_create'd thread (see spawn_detached's own comment), so
        // assert()'s abort() is NOT a catchable C++ exception -- the
        // surrounding try/catch never sees it, and abort() takes down the
        // WHOLE PROCESS, not just this thread. Almost certainly a real
        // contributor to the "occasional full-device reboots when repeatedly
        // switching models" noted above (that comment blamed only CPU/timing
        // churn) -- and matches the "occasional" pattern exactly, since only
        // a first-time (cache-miss) selection of a given slimmable model hits
        // it; switching back to an already-calibrated one does not re-Reset
        // and never shrinks the buffer. Unconditional and harmless for
        // non-slimmable models too (mMaxBufferSize is already 128 for them;
        // this is a no-op resize to the same value).
        d->Reset(kSampleRate, kPrewarmBlockSize);

        // Explicit manual prewarm: process silence through the model to let
        // its internal WaveNet history/hidden state settle BEFORE any real
        // (or duck-and-switch fade-in) audio ever reaches it. DSP::Reset()
        // normally does this automatically via prewarm(), but
        // SlimmableWavenet explicitly overrides GetPrewarmSamples() to
        // return 0 (no automatic prewarm at all) -- confirmed in
        // NAM/wavenet/slimmable.h. Without this, the model's FIRST real
        // samples (right at the start of the fade-in) come from a "cold"
        // model with empty history, audible as a click/glitch on real
        // hardware. ~340ms of silence at 48kHz is comfortably more than any
        // realistic guitar-amp WaveNet's receptive field.
        {
          std::vector<float> silence(kPrewarmBlockSize, 0.0f);
          std::vector<float> scratch(kPrewarmBlockSize, 0.0f);
          float* in_arr[1] = {silence.data()};
          float* out_arr[1] = {scratch.data()};
          // Real-hardware symptom: audible cracks/artifacts during this
          // window even though nam_process_gonk now mutes the audio thread
          // (fade_state==3, plain silence, no dsp->process() calls at all)
          // for the ENTIRE duration of this loop -- so the audio thread
          // itself has nothing expensive to do, yet still isn't getting
          // scheduled reliably. On a single ARM core, a tight, syscall-free
          // loop only actually gets preempted at a scheduler tick boundary
          // (can be several ms on an embedded kernel's HZ), regardless of
          // this thread's niceness -- niceness affects how MUCH CPU share a
          // thread gets over time, not how promptly it yields the CPU
          // mid-burst. Real hardware's own audio callback period is ~1ms
          // (kCalibrationBlockSize=48 "matches observed real hardware
          // numFrames"), so any uninterrupted burst much longer than that
          // risks missing its wakeup -- an underrun/dropout, heard as a
          // crack. Yielding every 8 blocks (~21ms bursts) was too coarse;
          // yield after EVERY block instead (~2.7ms bursts, close to the
          // real audio period) so the gap between forced yields is never
          // much bigger than one real audio callback's worth of work.
          // [mx5-v81] sem usleep: o carregamento roda fora do nucleo do audio; canal 2 so com estereo
          const int32_t warm = (i == 0 || s.saw_stereo.load(std::memory_order_relaxed)) ? kPrewarmSamples : 0;
          for (int32_t done = 0; done < warm; done += kPrewarmBlockSize)
            d->process(in_arr, out_arr, kPrewarmBlockSize);
        }
      }
      // Stage into pending_dsp, NOT dsp[] directly -- the audio thread
      // (nam_process_gonk) is the only thing that ever installs into dsp[],
      // once it's ready to duck-and-switch. See ModelState's own comment.
      for (int i = 0; i < kMaxChannels; ++i)
        s.bg_dsp[i] = std::move(loaded[i]);
      s.bg_index = idx;
      s.bg_ready.store(true, std::memory_order_release); // [mx5-v82]
    }
    catch (...)
    {
      // Bad/corrupt cached config, unsupported architecture, etc. -- keep
      // whatever model was previously active (or stay in passthrough if
      // none has loaded yet). s.switching is still reset by the Reset guard
      // during this catch's unwind.
    }
  });
}

} // namespace

// SUPERSEDED reference implementation -- see file header. Not used by the
// shipped design, kept for the proven IRLoader-hook fallback path.
extern "C" void nam_process(void* this_)
{
  flush_denormals_to_zero(); // see its own comment -- Evil's real-time audio
                              // thread, not one we spawned ourselves
  auto* self = reinterpret_cast<uint8_t*>(this_);
  float* input = *reinterpret_cast<float**>(self + 0x68);
  float* output = *reinterpret_cast<float**>(self + 0x6c);
  const int32_t n = *reinterpret_cast<int32_t*>(self + 0x70);

  if (n <= 0 || !input || !output)
    return;

  auto& s = state();
  if (!s.ready.load(std::memory_order_acquire))
  {
    load_fixed_path_in_background();
    std::memcpy(output, input, static_cast<size_t>(n) * sizeof(float));
    return;
  }

  float* in_arr[1] = {input};
  float* out_arr[1] = {output};
  s.dsp[0]->process(in_arr, out_arr, n);
}

// Current design: replaces AnxietyOD engine's process(). See file header for
// the confirmed ABI. flags/ctx are intentionally left untouched -- the
// original's tail-flush/latency bookkeeping on *flags is not replicated in
// this v1 (an overdrive is not a reverb/delay with a real tail, so this is
// expected to be a safe simplification, but is an explicit known
// limitation, not a verified-safe one).
//
// Model selection: Drive's raw float value (this_+0x534) is read directly
// off the engine object -- confirmed via live-hardware wide-memory diffing
// (see patch_gonkulator.py's docstring and git history for the full
// derivation). No second trampoline/vtable-patch is needed just for knob
// tracking. Tone (0x548) and Level (0x520) feed input/output trim; bypass
// is this_+0x26b. See nam_process_gonk below for how each is used.

// Model-switch transition used to use one LINEAR ramp length for both
// halves (fade-out and fade-in). A linear ramp's gain is flat (slope 0)
// right up until the fade starts, then jumps to a constant nonzero slope --
// a discontinuity in the slope itself, which is an impulsive, broadband
// ("click"/"zz") artifact independent of whatever the model is doing.
// Shortening that old single length 4800->128 samples (~2.7ms) was flashed
// to real hardware and made the click WORSE, not better -- consistent with
// this theory (steeper ramp = bigger slope jump = louder click), not with
// "fade wasn't short enough yet". Do not reintroduce a single-length linear
// ramp; see raised_cosine_ramp() below, which has zero slope at both
// endpoints and removes the discontinuity regardless of length.
//
// Fade-out and fade-in are independently sized, both 100ms:
// - Fade-out: tried short (~5ms) once the ramp-shape fix above stopped it
//   clicking on its own, but real hardware still showed artifacts -- see
//   nam_process_gonk's own comment: the background load/calibrate/prewarm is
//   now deliberately NOT started until fade-out has fully finished (rather
//   than concurrently with it), so a slower, unhurried 100ms duck costs
//   nothing extra in when the new model becomes available, and avoids
//   whatever a too-fast duck of a still-live model was doing on its own.
// - Fade-in (100ms): the new model was
//   prewarmed on SILENCE (see switch_model_in_background's manual prewarm
//   block) before this fade-in ever starts, so it's not truly "cold" --
//   still, ramping the model's INPUT, not just its output (see the
//   fade_state==2 branch below), avoids handing it an instant full-amplitude
//   step, which is a plausible source of a small transient/overshoot even
//   from a silence-settled state. 100ms is a starting guess, not yet
//   hardware-confirmed at this specific value -- shorten via
//   NAM_FADE_IN_LEN_SAMPLES for host-side comparison, but only trust a real
//   flash+listen test before shipping a change here.
//
// Both overridable via NAM_FADE_OUT_LEN_SAMPLES / NAM_FADE_IN_LEN_SAMPLES --
// host-side wav testing only, to sweep these without a hardware/QEMU round
// trip each time. Do not lower the shipped defaults without re-confirming on
// real hardware, not just host wav sweeps -- see the linear-ramp history
// above for why host-side sweeps alone were previously misleading.
int32_t fade_out_len_samples()
{
  if (const char* env = std::getenv("NAM_FADE_OUT_LEN_SAMPLES"))
    return std::max(1, std::atoi(env));
  return 480; // [mx5-v82] 10 ms
}

int32_t fade_in_len_samples()
{
  if (const char* env = std::getenv("NAM_FADE_IN_LEN_SAMPLES"))
    return std::max(1, std::atoi(env));
  return 720; // [mx5-v82] 15 ms
}

// Equal-power-ish raised-cosine ramp: 0 at progress<=0, 1 at progress>=len,
// smooth (zero slope) at both ends. Used for both fade-out (as 1-this) and
// fade-in so neither transition has the linear ramp's slope discontinuity.
float raised_cosine_ramp(int32_t progress, int32_t len)
{
  const float x = std::clamp(static_cast<float>(progress) / static_cast<float>(len), 0.0f, 1.0f);
  return 0.5f * (1.0f - std::cos(static_cast<float>(M_PI) * x));
}

static void nam_process_gonk_impl(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);


// ---- [mx5-v8] NAM A2 Pro: botoes do 8-Bit Crush (objeto BitDist) ----
namespace pro
{
inline float f(void* o, int off) { return *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(o) + off); }
// Resample guarda Hz (292..20000, nao linear); a tabela converte de volta para a posicao 0..1 do botao
const float kResTab[101] = {292.531f, 295.495f, 298.521f, 301.609f, 304.762f, 307.981f, 311.269f, 314.628f, 318.061f, 321.569f, 325.155f, 328.822f, 332.573f, 336.410f, 340.337f, 344.357f, 348.473f, 352.688f, 357.007f, 361.432f, 365.969f, 370.621f, 375.393f, 380.290f, 385.316f, 390.476f, 395.777f, 401.223f, 406.822f, 412.579f, 418.501f, 424.595f, 430.870f, 437.333f, 443.993f, 450.859f, 457.941f, 465.248f, 472.793f, 480.586f, 488.641f, 496.970f, 505.588f, 514.510f, 523.753f, 533.333f, 543.271f, 553.586f, 564.301f, 575.439f, 587.025f, 599.087f, 611.655f, 624.762f, 638.443f, 652.736f, 667.684f, 683.333f, 699.733f, 716.940f, 735.014f, 754.023f, 774.041f, 795.152f, 817.445f, 841.026f, 866.007f, 892.517f, 920.702f, 950.725f, 982.772f, 1017.054f, 1053.815f, 1093.333f, 1135.931f, 1181.982f, 1231.925f, 1286.274f, 1345.641f, 1410.753f, 1482.486f, 1561.905f, 1650.315f, 1749.333f, 1860.993f, 1987.879f, 2133.333f, 2301.754f, 2499.048f, 2733.333f, 3016.092f, 3364.103f, 3802.899f, 4373.333f, 5145.098f, 6247.619f, 7951.515f, 10933.333f, 17493.334f, 20000.000f, 20000.000f};
inline float resample_norm(void* o)
{
  // [mx5-v8] 1 clique do botao = 0,001 = 1 modelo; acima do ultimo modelo fica no ultimo
  const int n = std::min(static_cast<int>(g_cached_models.size()), 256);
  const int idx = std::clamp(static_cast<int>(std::lround(f(o, 0x588) * 1000.f)) - 3, 0, /* [mx5-v92] minimo do Evil = 0,003 */ std::max(n - 1, 0));
  return idx / 255.f; // [mx5-v92] knob_value_to_index usa 256 passos: idx/255 -> idx
  const float hz = f(o, 0x39c);
  if (hz <= kResTab[0]) return 0.f;
  for (int k = 1; k < 101; ++k)
    if (hz <= kResTab[k])
      return (k - 1 + (hz - kResTab[k - 1]) / std::max(kResTab[k] - kResTab[k - 1], 1e-3f)) / 100.f;
  return 1.f;
}
// INPUT (Drive guarda ganho linear 0..+12 dB): 50% = 0 dB, faixa -12..+12 dB  ->  g^2 * 10^(-12/20)
inline float in_gain(void* o) { const float g = f(o, 0x524); return g * g * 0.25118864f; }
// OUTPUT (FX Out guarda ganho linear -24..0 dB): 50% = 0 dB, faixa -12..+12 dB  ->  g * 10^(12/20)
inline float out_gain(void* o) { return f(o, 0x538) * 3.9810717f; }
inline float blend(void* o) { return std::clamp(f(o, 0x54c), 0.f, 1.f); }
inline bool f32_finite(float x)
{
  uint32_t u = 0;
  std::memcpy(&u, &x, sizeof u);
  return (u & 0x7f800000u) != 0x7f800000u;
}
inline float a2b_limit(float x, bool a2b_on)
{
  if (!f32_finite(x)) return 0.f;
  const float lim = a2b_on ? 16.0f : 1.0f;
  return x > lim ? lim : (x < -lim ? -lim : x);
}
// LITE / FULL / AUTO no Bit Mode: o MX5 guarda o padrao de bits do modo (+0x5d8, 24 bytes), nao o indice
inline int mode(void* o)
{
  // bytes do padrao do Bit Mode que o setter escreve (medidos com o desvio ativo):
  // A: +0x5dd=2 +0x5e6=2 | B: +0x5d7=3 +0x5e0=2 +0x5e3=2 +0x5e6=2 | Off/Cust: zeros
  const uint8_t* m = reinterpret_cast<uint8_t*>(o);
  if (m[0x5d7] == 3 && m[0x5e0] == 2 && m[0x5e3] == 2 && m[0x5e6] == 2) return 1; // B = FULL (POST)
  if (m[0x5dd] == 2 && m[0x5e6] == 2 && m[0x5d7] == 0 && m[0x5e0] == 0 && m[0x5e3] == 0) return 1; // A = FULL (POST)
  if (m[0x5dd] == 0 && m[0x5e6] == 2 && m[0x5d7] == 0 && m[0x5e0] == 0 && m[0x5e3] == 0 && m[0x5e9] == 0) return 1; // E = FULL (PRE)
  if (m[0x5d7] == 1 && m[0x5e0] == 3 && m[0x5e3] == 3 && m[0x5da] == 0) return 0; // C = LITE (POST)
  if (m[0x5d7] == 1 && m[0x5da] == 3 && m[0x5e0] == 3 && m[0x5e3] == 3 && m[0x5e9] == 3) return 0; // G = LITE (PRE)
  return 2; // Off (POST) / D (PRE) = AUTO
}
inline bool eq_pre(const void* t)
{
  const auto* m = reinterpret_cast<const uint8_t*>(t);
  if (m[0x5d7] == 0 && m[0x5e0] == 3 && m[0x5e3] == 0 && m[0x5e6] == 0) return true; // D = AUTO + PRE
  if (m[0x5dd] == 0 && m[0x5e6] == 2 && m[0x5d7] == 0 && m[0x5e0] == 0 && m[0x5e3] == 0 && m[0x5e9] == 0) return true; // E = FULL + PRE
  if (m[0x5d7] == 1 && m[0x5da] == 3 && m[0x5e0] == 3 && m[0x5e3] == 3 && m[0x5e9] == 3) return true; // G = LITE + PRE
  return false;
}
struct Biquad
{
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = {0, 0}, z2[2] = {0, 0};
  inline float run(int ch, float x)
  {
    const float y = b0 * x + z1[ch];
    z1[ch] = b1 * x - a1 * y + z2[ch];
    z2[ch] = b2 * x - a2 * y;
    return y;
  }
  void set(int type, float fc, float q, float db) // 0 low shelf, 1 peak, 2 high shelf, 3 high-pass
  {
    const float fs = 48000.f, A = std::pow(10.f, db / 40.f), w = 2.f * 3.14159265f * std::clamp(fc, 10.f, 20000.f) / fs;
    const float cw = std::cos(w), sw = std::sin(w), al = sw / (2.f * std::max(q, 0.1f));
    float B0, B1, B2, A0, A1, A2;
    if (type == 1) { B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; }
    else if (type == 3) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }
    else if (type == 4) { B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }
    else
    {
      const float sa = 2 * std::sqrt(A) * al, sg = type == 0 ? 1.f : -1.f;
      B0 = A * ((A + 1) - sg * (A - 1) * cw + sa); B1 = sg * 2 * A * ((A - 1) - sg * (A + 1) * cw);
      B2 = A * ((A + 1) - sg * (A - 1) * cw - sa); A0 = (A + 1) + sg * (A - 1) * cw + sa;
      A1 = -sg * 2 * ((A - 1) + sg * (A + 1) * cw); A2 = (A + 1) + sg * (A - 1) * cw - sa;
    }
    b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
  }
};
struct Extra
{
  void* key = nullptr;
  float last[6] = {-1, -1, -1, -1, -1, -1};
  bool eq_on = false;
  Biquad lo, mid, hi, hp, lp; // [mx5-v92e] hp+lp = crossover Linkwitz-Riley 140 Hz para baixo
  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual
  int gate_hold = 0; // [mx5-v92g] hold 40 ms para subgrave (Drop F0 = 45.8 ms)
  double dc_x1[2] = {0.0, 0.0}, dc_y1[2] = {0.0, 0.0}; // [mx5-v92i] DC blocker ~5 Hz em double (zero drift em float32)
  float dry[2][512];
  // [mx5-v92e] estados suavizados por amostra/bloco (evita zipper noise em knobs e expressao)
  bool sm_init = false;
  float sm_in = 1.f, sm_out = 1.f, sm_mix = 1.f, sm_eq_wet = 0.f;
  float sm_bass = 0.f, sm_treb = 0.f, sm_mid = 0.f, sm_fq = 500.f, sm_q = 0.7f;
};
Extra g_extra[64]; // [mx5-v92e] alinhado a kMaxInstances=64 (evita colisao apos 16 trocas de rig)
Extra& extra_for(void* key)
{
  for (auto& e : g_extra) if (e.key == key) return e;
  for (auto& e : g_extra) if (!e.key) { e.key = key; return e; }
  static int rr = 0;
  auto& e = g_extra[rr++ & 63];
  e = Extra{};
  e.key = key;
  return e;
}
} // namespace pro

// [mx5-a2] Entrada real chamada pelo trampolim. Envolve a implementacao original para:
//  1. processar UMA vez quando os dois canais trazem o mesmo sinal (guitarra mono antes de
//     qualquer efeito estereo) e copiar o resultado -- metade do custo, mesmo som;
//  2. registrar a carga real (instancia ativa, canais processados) para a calibracao;
//  3. se a carga passar do que foi calibrado, recalibrar (mesmo mecanismo de fade do original);
//  4. medir o tempo gasto por bloco (estatisticas em /tmp/nam_a2_stats.txt).
static void nam_process_gonk_sync(void* this_, uint32_t param2, float** input, uint32_t numChannels, float** output,
                                 int32_t numFrames, uint32_t* flags, void* ctx)
{
  if (numFrames <= 0 || !input || !output || numChannels == 0 || !this_)
  {
    nam_process_gonk_impl(this_, param2, input, numChannels, output, numFrames, flags, ctx);
    return;
  }
  const auto t0 = std::chrono::steady_clock::now();
  const size_t bytes = static_cast<size_t>(numFrames) * sizeof(float);
  static const bool g_allow_stereo = []() {
    std::error_code ec;
    return std::filesystem::exists(model_dir() / "nam_estereo_on.txt", ec);
  }();
  const bool exact_same = numChannels >= 2 && input[0] && input[1] && output[0] && output[1] && input[0] != input[1]
                          && output[0] != output[1] && std::memcmp(input[0], input[1], bytes) == 0;
  const bool force_mono = !g_allow_stereo && numChannels >= 2 && input[0] && input[1] && output[0] && output[1]
                          && input[0] != input[1] && output[0] != output[1] && numFrames <= 512;
  const bool collapsed = exact_same || force_mono;
  float mono_buf[512];
  float* mono_in[2] = {mono_buf, mono_buf};
  float** proc_in = input;
  if (force_mono && !exact_same)
  {
    for (int32_t i = 0; i < numFrames; ++i)
      mono_buf[i] = 0.5f * (input[0][i] + input[1][i]);
    proc_in = mono_in;
  }
  auto& s = state_for(this_);
  const int eff = collapsed ? 1 : static_cast<int>(std::min<uint32_t>(numChannels, kMaxChannels));
  if (s.eff_channels.load(std::memory_order_relaxed) != eff)
    s.eff_channels.store(eff, std::memory_order_relaxed);
  const bool bypassed = *(reinterpret_cast<uint8_t*>(this_) + 0x26b) != 0;
  if (!bypassed)
    s.last_active_ms.store(now_ms(), std::memory_order_relaxed);

  // Chave Hi-Lo: se o nivel pedido deixou de ser o calibrado (e ficou assim por ~150 ms),
  // recarrega o mesmo modelo no nivel novo, com o fade normal de troca.
  const int hl = pro::mode(this_); // [mx5-v8] 0 LITE, 1 FULL, 2 AUTO (Bit Mode)
  g_dbg_mode.store(hl, std::memory_order_relaxed);
  g_dbg_mono.store(numChannels <= 1u ? 1 : 0, std::memory_order_relaxed);
  if (s.hilo.load(std::memory_order_relaxed) != hl)
    s.hilo.store(hl, std::memory_order_relaxed);
  const int cm = s.calib_mode.load(std::memory_order_relaxed);
  if (cm >= 0 && s.slimmable_active.load(std::memory_order_relaxed) && desired_mode(s) != cm)
  {
    if (++s.mode_mismatch_blocks >= 150 && s.fade_state.load(std::memory_order_relaxed) == 0
        && s.active_index.load(std::memory_order_acquire) >= 0)
    {
      s.mode_mismatch_blocks = 0;
      s.force_recalibrate = true; // [mx5-v81] refeito em segundo plano, com o modelo atual tocando
    }
  }
  else
    s.mode_mismatch_blocks = 0;

  nam_process_gonk_impl(this_, param2, proc_in, collapsed ? 1u : numChannels, output, numFrames, flags, ctx);
  if (collapsed)
    std::memcpy(output[1], output[0], bytes);

  if (!bypassed)
  {
    if (++s.load_check_countdown >= 256)
    {
      s.load_check_countdown = 0;
      const int cal = s.calib_load.load(std::memory_order_relaxed);
      // so no modo automatico: com nivel fixo (chave Hi-Lo ou nam_config) nao ha o que recalcular
      if (cal > 0 && desired_mode(s) == 0 && s.slimmable_active.load(std::memory_order_relaxed)
          && count_claimed_instances() > cal)
      {
        // duas verificacoes seguidas (~0,5 s) antes de agir: ignora sobreposicoes de troca de rig
        if (++s.overload_hits >= 2 && s.fade_state.load(std::memory_order_relaxed) == 0
            && s.active_index.load(std::memory_order_acquire) >= 0)
        {
          s.overload_hits = 0;
          s.force_recalibrate = true; // [mx5-v81] refeito em segundo plano, com o modelo atual tocando
        }
      }
      else
        s.overload_hits = 0;
    }
    const uint32_t us = static_cast<uint32_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
    g_st_blocks.fetch_add(1, std::memory_order_relaxed);
    g_st_sum_us.fetch_add(us, std::memory_order_relaxed);
    uint32_t mx = g_st_max_us.load(std::memory_order_relaxed);
    while (us > mx && !g_st_max_us.compare_exchange_weak(mx, us, std::memory_order_relaxed))
    {
    }
    if (us > 1000u * static_cast<uint32_t>(numFrames) / 48u)
      g_st_over.fetch_add(1, std::memory_order_relaxed);
    (collapsed ? g_st_mono : numChannels >= 2 ? g_st_stereo : g_st_ch1).fetch_add(1, std::memory_order_relaxed);
  }
}

// [mx5-v8] NAM num nucleo proprio (2 ou 3). A thread de audio do Evil (nucleo 1) entrega o bloco n e
// devolve o resultado do bloco n-1: +1 bloco de atraso, e o nucleo 1 fica livre para os outros efeitos.
// Desliga com o arquivo nam_nucleos_off.txt na pasta NAM (volta ao processamento no proprio nucleo 1).
namespace
{
constexpr int kOffMaxF = 512;
struct Offload
{
  void* key = nullptr;
  bool ok = false;
  uint32_t nch = 0;
  int32_t nf = 0;
  uint64_t last_ms = 0;
  float in[2][kOffMaxF];
  float out[2][kOffMaxF];
  float tail[2] = {0.f, 0.f}; // [mx5-v10b] ultima amostra entregue
  bool fadein = false;        // [mx5-v10b] o bloco anterior foi encoberto
  sem_t go;
  std::atomic<uint32_t> req{0}, done{0};
};
Offload g_off[kMaxInstances];
std::atomic<int> g_off_next{0};

int offload_enabled()
{
  static const int v = []() {
    if (const char* e = std::getenv("NAM_OFFLOAD"))
      return std::atoi(e);
    if (sysconf(_SC_NPROCESSORS_ONLN) < 4)
      return 0;
    std::error_code ec;
    return std::filesystem::exists(model_dir() / "nam_nucleos_off.txt", ec) ? 0 : 1;
  }();
  return v;
}

void* off_worker(void* arg)
{
  auto* o = static_cast<Offload*>(arg);
  flush_denormals_to_zero();
  for (;;)
  {
    while (sem_wait(&o->go) != 0)
    {
    }
    float* ip[2] = {o->in[0], o->in[1]};
    float* op[2] = {o->out[0], o->out[1]};
    nam_process_gonk_sync(o->key, 0, ip, o->nch, op, o->nf, nullptr, nullptr);
    o->done.store(o->req.load(std::memory_order_acquire), std::memory_order_release);
  }
  return nullptr;
}

Offload* off_for(void* key)
{
  for (auto& o : g_off)
    if (o.key == key)
      return o.ok ? &o : nullptr;
  // troca de rig cria instancia nova: reaproveita a thread de uma instancia parada ha mais de 1 s
  const uint64_t now = now_ms();
  for (auto& o : g_off)
    if (o.ok && o.key && o.last_ms && now - o.last_ms > 1000
        && o.req.load(std::memory_order_relaxed) == o.done.load(std::memory_order_acquire))
    {
      o.key = key;
      o.last_ms = 0;
      return &o;
    }
  for (auto& o : g_off)
  {
    if (o.key)
      continue;
    o.key = key;
    sem_init(&o.go, 0, 0);
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&a, SCHED_FIFO);
    sched_param sp{};
    sp.sched_priority = 45; // acima dos ajudantes do Evil (40), abaixo do audio (49)
    pthread_attr_setschedparam(&a, &sp);
    cpu_set_t cs;
    CPU_ZERO(&cs);
    CPU_SET(2 + (g_off_next.fetch_add(1) % 2), &cs);
    pthread_attr_setaffinity_np(&a, sizeof(cs), &cs);
    pthread_t t;
    o.ok = pthread_create(&t, &a, off_worker, &o) == 0;
    pthread_attr_destroy(&a);
    if (o.ok)
    {
      pthread_detach(t);
      g_off_active.fetch_add(1);
    }
    else
      o.key = reinterpret_cast<void*>(1); // slot inutilizavel, nao tenta de novo
    nam_a2_log("nucleo proprio: instancia %p %s", key, o.ok ? "ok" : "FALHOU (fica no nucleo do audio)");
    return o.ok ? &o : nullptr;
  }
  return nullptr;
}
} // namespace

extern "C" void nam_process_gonk(void* this_, uint32_t param2, float** input, uint32_t numChannels, float** output,
                                 int32_t numFrames, uint32_t* flags, void* ctx)
{
  numChannels = numChannels > 2u ? 2u : numChannels; // [mx5-v92] so os canais 0 e 1 tem ponteiro garantido
  if (numFrames > 0 && input && input[0])
  {
    float pk = 0.f;
    for (int32_t i = 0; i < numFrames; ++i)
      pk = std::max(pk, std::fabs(input[0][i]));
    uint32_t b;
    std::memcpy(&b, &pk, 4);
    uint32_t cur = g_in_peak_bits.load(std::memory_order_relaxed);
    while (b > cur && !g_in_peak_bits.compare_exchange_weak(cur, b, std::memory_order_relaxed))
    {
    }
  }
  // o Evil chama com ate 6 canais; como na versao sincrona (kMaxChannels), so os 2 primeiros sao processados
  numChannels = std::min<uint32_t>(numChannels, 2u);
  bool can = offload_enabled() && this_ && input && output && numChannels >= 1 && numFrames > 0
             && numFrames <= kOffMaxF;
  for (uint32_t ch = 0; can && ch < numChannels; ++ch)
    can = input[ch] && output[ch];
  g_off_why.store(!offload_enabled() ? 1 : !can ? 10 + static_cast<int>(numChannels) * 1000 + (numFrames > kOffMaxF ? 100 : 0) : 0,
                  std::memory_order_relaxed);
  Offload* o = can ? off_for(this_) : nullptr;
  if (can && !o)
    g_off_why.store(2, std::memory_order_relaxed);
  if (!o)
  {
    nam_process_gonk_sync(this_, param2, input, numChannels, output, numFrames, flags, ctx);
    return;
  }
  // espera o nucleo proprio terminar o bloco anterior (normalmente ja terminou)
  if (o->req.load(std::memory_order_relaxed) != o->done.load(std::memory_order_acquire))
  {
    const auto t0 = std::chrono::steady_clock::now();
    while (o->req.load(std::memory_order_relaxed) != o->done.load(std::memory_order_acquire)
           && std::chrono::steady_clock::now() - t0 < std::chrono::microseconds(600))
    {
    }
    if (o->req.load(std::memory_order_relaxed) != o->done.load(std::memory_order_acquire))
    {
      g_st_late.fetch_add(1, std::memory_order_relaxed);
      for (uint32_t ch = 0; ch < numChannels; ++ch) // [mx5-v10b] desce suave em vez de cortar seco
      {
        const float t0 = ch < 2 ? o->tail[ch] : 0.f;
        for (int32_t i = 0; i < numFrames; ++i)
          output[ch][i] = t0 * 0.5f * (1.f + std::cos(3.14159265f * static_cast<float>(i + 1) / static_cast<float>(numFrames)));
      }
      o->tail[0] = o->tail[1] = 0.f;
      o->fadein = true;
      return;
    }
  }
  const uint64_t now = now_ms();
  const bool fresh = o->last_ms == 0 || now - o->last_ms > 50 || o->nch != numChannels || o->nf != numFrames;
  o->last_ms = now;
  const size_t bytes = static_cast<size_t>(numFrames) * sizeof(float);
  float res[2][kOffMaxF];
  for (uint32_t ch = 0; ch < numChannels; ++ch)
  {
    if (fresh)
      std::memset(res[ch], 0, bytes);
    else
      std::memcpy(res[ch], o->out[ch], bytes);
    std::memcpy(o->in[ch], input[ch], bytes);
  }
  o->nch = numChannels;
  o->nf = numFrames;
  o->req.fetch_add(1, std::memory_order_release);
  sem_post(&o->go);
  for (uint32_t ch = 0; ch < numChannels; ++ch)
  {
    if (o->fadein) // [mx5-v10b] volta suave depois de um bloco encoberto
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const float x = static_cast<float>(i + 1) / static_cast<float>(numFrames);
        res[ch][i] *= x * x * (3.f - 2.f * x);
      }
    std::memcpy(output[ch], res[ch], bytes);
    o->tail[ch] = res[ch][numFrames - 1];
  }
  o->fadein = false;
}

static void nam_process_gonk_core(void* this_, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
static void nam_process_gonk_impl(void* this_, uint32_t p2, float** input, uint32_t numChannels,
                                  float** output, int32_t numFrames, uint32_t* flags, void* ctx)
{ // [mx5-v10b] rampa ao ligar/desligar
  bypfade::run(this_, input, numChannels, output, numFrames,
               [&] { nam_process_gonk_core(this_, p2, input, numChannels, output, numFrames, flags, ctx); });
  bypfade::flush_off(this_, numChannels, numFrames,
                     [&](float** zi, float** zo, uint32_t n) { nam_process_gonk_core(this_, p2, zi, n, zo, numFrames, flags, ctx); });
}
static void nam_process_gonk_core(void* this_, uint32_t /*param2*/, float** input, uint32_t numChannels,
                                  float** output, int32_t numFrames, uint32_t* /*flags*/, void* /*ctx*/)
{
  flush_denormals_to_zero(); // see its own comment -- Evil's real-time audio
                              // thread, not one we spawned ourselves
  if (numFrames <= 0 || !input || !output || numChannels == 0)
    return;
  if (numChannels > kMaxChannels)
    numChannels = kMaxChannels;

  auto& s = state_for(this_); // per-engine-instance state -- see its own comment
  const int32_t kFadeOutLenSamples = fade_out_len_samples();
  const int32_t kFadeInLenSamples = fade_in_len_samples();

  const float drive_raw = pro::resample_norm(this_); // [mx5-v8] RESAMPLE = MODEL NAM
  const float tone_raw = 0.5f; // [mx5-v8] entrada vem do Drive (pro::in_gain)
  const float level_raw = 0.5f; // [mx5-v8] saida vem do FX Out (pro::out_gain)
  const uint8_t bypass_byte = bypfade::byp(this_) ? 1 : 0; // [mx5-v10b]

  // Bypass is checked further down now, right before the first place it
  // actually needs to change behavior (the produced audio) -- NOT here.
  // Checking it here and returning early used to mean the knob-change
  // detection/switch-trigger/pending-pickup block below never ran at all
  // while the pedal sat bypassed, so a model never even started loading
  // until the user's first non-bypass engage -- the exact moment most
  // likely to be heard, since real audio is already flowing by then. Anxiety
  // OD commonly sits bypassed on a board from power-on until footswitched,
  // so this was effectively still a lazy-at-first-use load in disguise, not
  // eager-at-boot. Running this block regardless of bypass costs nothing
  // (no audio is produced from it either way) and means the load/duck-and-
  // switch/prewarm all happen in the background WHILE bypassed, finishing
  // (or getting much closer to finished) before the user ever un-bypasses.
  s.last_seen_knob_raw.store(drive_raw, std::memory_order_release);
  { // [mx5-v82] modelo pronto na reserva: troca sem esperar carregamento
    const int t82 = knob_value_to_index(drive_raw, static_cast<int>(g_cached_models.size()));
    const int want82 = desired_mode(s);
    const int64_t now82 = now_ms();
    g_pool_want_mode.store(want82, std::memory_order_relaxed);
    if (t82 >= 0)
      g_pool_focus.store(t82, std::memory_order_relaxed);
    pool_start();
    if (s.v82_first_ms == 0)
      s.v82_first_ms = now82;
    if (t82 != s.v82_cand || want82 != s.v82_cand_mode)
    {
      s.v82_cand = t82;
      s.v82_cand_mode = want82;
      s.v82_since = now82;
    }
    const int cm82 = s.calib_mode.load(std::memory_order_relaxed);
    if (s.bg_ready.load(std::memory_order_acquire))
    { // resultado do carregamento antigo: so serve se ainda for o alvo e nada estiver preparado
      if (!s.pending_ready.load(std::memory_order_acquire) && (s.bg_index == t82 || t82 == -2))
      {
        v82_drop(s);
        for (int i = 0; i < kMaxChannels; ++i)
          s.pending_dsp[i] = std::move(s.bg_dsp[i]);
        s.pending_index = s.bg_index;
        s.pending_ready.store(true, std::memory_order_release);
      }
      else
        for (int i = 0; i < kMaxChannels; ++i)
          pool_trash(s.bg_dsp[i].release());
      s.bg_ready.store(false, std::memory_order_release);
    }
    const bool rdy82 = s.ready.load(std::memory_order_acquire);
    if (t82 >= 0 && g_models_ready.load(std::memory_order_acquire)
        && !s.pending_ready.load(std::memory_order_acquire) && !s.saw_stereo.load(std::memory_order_relaxed)
        && (!rdy82
            || ((t82 != s.active_index.load(std::memory_order_acquire)
                 || (cm82 >= 0 && cm82 != want82 && s.slimmable_active.load(std::memory_order_relaxed)))
                && s.fade_state.load(std::memory_order_relaxed) == 0 && !s.force_recalibrate
                && now82 - s.v82_since >= kPoolSettleMs)))
      v82_stage(s, t82, want82);
  }
  bool ready = s.ready.load(std::memory_order_acquire);
  if (!ready)
  {
    // Unconditional retry every call while not yet ready -- no settle
    // delay needed here, nothing is playing yet to protect from a
    // premature switch, so get the first model in as fast as possible.
    // switch_model_in_background's own kMinSwitchIntervalMs debounce (and
    // its `switching` in-flight guard) already makes calling this on
    // every block cheap and safe.
    //
    // Deliberately NOT gated on drive_raw having changed since the last
    // call (an earlier version was, "if changed-or-first-ever-call") --
    // confirmed on real hardware as a real "model never loads" bug: if
    // the knob sits perfectly still from power-on (the common case -- no
    // footswitch engaged yet, nobody touching Drive), the very first
    // process() call kicks off preload_models_in_background() and
    // returns (see switch_model_in_background's own !g_models_ready
    // branch) without yet having a model to install. With the old
    // change-gated retry, no later call would ever try again, since
    // drive_raw never differs from the value already stored as `prev` --
    // permanently stuck dry-passthrough. Retrying unconditionally instead
    // means the very next call after preload finishes picks it up.
    if (!s.pending_ready.load(std::memory_order_acquire) && now_ms() - s.v82_first_ms >= 60) // [mx5-v82]
      switch_model_in_background(s, drive_raw, s.force_recalibrate);
  }
  else
  {
    // Only start a background load once the knob has RESOLVED TO, AND
    // STAYED ON, the same zone for kKnobSettleMs -- see that constant's own
    // comment. Without this, a real turning gesture sweeping from one zone
    // to a distant one passes through every zone in between, and each one
    // it merely passed through could still start its own load; if that load
    // happened to finish before the knob moved on again, the drop-if-stale
    // check below has nothing to catch (the knob briefly WAS at that zone
    // when it was picked up) and it gets installed with a full audible
    // duck-and-switch fade -- heard on real hardware as several distinct
    // "buzz" transitions in a row from one single knob turn.
    const int target_idx = knob_value_to_index(drive_raw, static_cast<int>(g_cached_models.size()));
    if (target_idx != s.candidate_index)
    {
      s.candidate_index = target_idx;
      s.candidate_since_ms = now_ms();
    }
    else if (target_idx != -2 && target_idx != s.active_index.load(std::memory_order_acquire)
             && now_ms() - s.candidate_since_ms
                  >= ((s.saw_stereo.load(std::memory_order_relaxed) || g_pool_off.load(std::memory_order_relaxed))
                        ? kKnobSettleMs : 700)) // [mx5-v82]
    {
      // Start ducking the about-to-be-replaced model out RIGHT NOW --
      // deliberately NOT calling switch_model_in_background here yet. That
      // background construct/calibrate/prewarm work (still real, audible
      // artifacts even at a fast duck when it overlapped a still-live old
      // model, per real-hardware testing) is now only kicked off once this
      // fade-out has fully completed and the old model is truly silent --
      // see the fade_state==1 completion block below, which calls
      // switch_model_in_background itself once fade_progress reaches
      // kFadeOutLenSamples.
      // [mx5-v81] prepara em segundo plano; o fade-out so comeca quando o modelo novo estiver pronto
      if (s.fade_state.load(std::memory_order_relaxed) == 0 && !s.pending_ready.load(std::memory_order_acquire))
        switch_model_in_background(s, drive_raw, false);
    }

    // Retroactive quality recalibration: the shared per-instance CPU budget
    // only shrinks when a NEW instance joins the board (see
    // g_topology_epoch) -- nothing above notices that an already-playing,
    // already-steady instance's quality tier was chosen for a larger, now
    // stale budget. If this instance is steady (fade_state==0, nothing
    // already in flight -- including whatever the knob-settle check above
    // may have just armed this same call) and has a real model loaded,
    // force it through the exact same duck-out/reload/duck-in cycle a
    // knob-driven switch uses, just re-targeting its OWN current model --
    // switch_model_in_background's epoch-tagged cache check (see
    // CalibrationEntry) then recalculates its tier against the new,
    // smaller budget instead of reusing the stale cached one.
    if (s.fade_state.load(std::memory_order_relaxed) == 0 && s.active_index.load(std::memory_order_acquire) >= 0
        && s.calibrated_epoch.load(std::memory_order_acquire) != g_topology_epoch.load(std::memory_order_acquire))
    {
      s.force_recalibrate = true; // [mx5-v81] refeito em segundo plano, com o modelo atual tocando
    }
    if (s.force_recalibrate && s.fade_state.load(std::memory_order_relaxed) == 0
        && !s.pending_ready.load(std::memory_order_acquire) && s.active_index.load(std::memory_order_acquire) >= 0)
      switch_model_in_background(s, drive_raw, true); // [mx5-v81]
  }

  // Safety net against a permanent-mute trap: fade_state==3 is only ever
  // entered alongside a single one-shot switch_model_in_background call (see
  // the fade_state==1 completion block below). If that ONE call fails to
  // ever deliver a result -- debounced by kMinSwitchIntervalMs, lost a CAS
  // race on `switching` to an unrelated overlapping attempt, or the
  // background thread's try/catch swallowed a load exception (corrupt
  // config, bad_alloc, unsupported architecture) -- nothing else in this
  // function ever retries it: the pickup block below only acts once
  // pending_ready is already true, and the knob-settle branch above only
  // arms a new transition from fade_state==0, not 3. Without this, the
  // instance stays muted forever, matching the real-world report of an
  // instance going silent and never recovering even across NAM-file changes
  // or new rigs. Mirrors the unconditional per-call retry already used for
  // the !ready bootstrap case above; switch_model_in_background's own
  // debounce/CAS guards make calling it every block here cheap and safe.
  if (s.fade_state.load(std::memory_order_relaxed) == 3 && !s.pending_ready.load(std::memory_order_acquire))
    switch_model_in_background(s, drive_raw, s.force_recalibrate);

  // Pick up a finished background load, if any. Only the audio thread ever
  // installs into dsp[] -- see ModelState's own comment. fade_state==3 means
  // the old model already faded all the way out and the background thread
  // was kicked off only then (see fade_state==1's completion above);
  // fade_state==0 covers only the first-ever load (nothing was playing to
  // duck, so no fade-out/mute step exists for it).
  const int fs_for_pickup = s.fade_state.load(std::memory_order_relaxed);
  if ((fs_for_pickup == 0 || fs_for_pickup == 3) && s.pending_ready.load(std::memory_order_acquire))
  {
    // The knob can move on while a load (esp. a first-time-this-boot
    // calibration, which is much slower than a cached one) is still in
    // flight -- discovered on real hardware as a fast knob sweep producing
    // several audible duck-and-switch cycles in a row, each landing on a
    // model the knob had already moved past by the time it was ready. Only
    // ever install the load that still matches where the knob actually is
    // right now; a stale one is silently dropped (no fade played for it)
    // and immediately replaced by a fresh request for the current target.
    const int current_idx = knob_value_to_index(drive_raw, static_cast<int>(g_cached_models.size()));
    if (ready && current_idx != -2 && current_idx != s.pending_index)
    {
      v82_drop(s); // [mx5-v82]
      s.pending_ready.store(false, std::memory_order_release);
      switch_model_in_background(s, drive_raw, s.force_recalibrate);
      // If fs_for_pickup==3 we're already muted -- stay that way until the
      // fresh request above lands here again. If fs_for_pickup==0, nothing
      // audible is playing here either way (see comment above), so no fade
      // is needed just for dropping the stale load.
    }
    else if (ready && fs_for_pickup == 0)
    {
      // [mx5-v92e] crossfade real (15 ms, sem mergulho de silencio) quando mono e ambos os modelos validos
      const bool can_xfade = false /* [mx5-v10b] sem rajada na troca */ && (numChannels == 1u) && (s.active_index.load(std::memory_order_relaxed) >= 0)
                             && (s.pending_index >= 0) && (s.dsp[0] != nullptr) && (s.pending_dsp[0] != nullptr);
      s.fade_state.store(can_xfade ? 4 : 1, std::memory_order_relaxed);
      s.fade_progress = 0;
    }
    else if (!ready)
    {
      // First-ever load for this instance -- nothing currently playing to
      // duck, so install directly and skip the fade entirely.
      v82_install(s); // [mx5-v82]
      s.active_index.store(s.pending_index, std::memory_order_release);
      s.pending_ready.store(false, std::memory_order_release);
      s.ready.store(true, std::memory_order_release);
      ready = true;
      s.fade_progress = 0; // [mx5-v92] entra com fade-in (troca de rig sem picote)
      s.fade_state.store(s.pending_index < 0 ? 0 : 2, std::memory_order_relaxed);
      s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
      s.force_recalibrate = false;
    }
    else // fs_for_pickup == 3, ready == true, not stale -- the only remaining case
    {
      // Old model already faded all the way out before this load was even
      // requested (see fade_state==1's completion above) -- swap in the new
      // model and fade it straight IN. No fade-OUT needed here.
      v82_install(s); // [mx5-v82]
      s.active_index.store(s.pending_index, std::memory_order_release);
      s.pending_ready.store(false, std::memory_order_release);
      s.fade_progress = 0;
      s.fade_state.store(s.pending_index < 0 ? 0 : 2, std::memory_order_relaxed);
      s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
      s.force_recalibrate = false;
    }
  }

  // Bypass takes precedence over everything from here on, including
  // "not ready yet" -- dry passthrough unconditionally. Deliberately checked
  // here, AFTER the load/switch/pending-pickup block above, not before it --
  // see that block's own comment.
  if (bypass_byte != 0 || !ready)
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
      if (input[ch] && output[ch])
        std::memcpy(output[ch], input[ch], static_cast<size_t>(numFrames) * sizeof(float));
    return;
  }

  // Tone/Level are [0,1] with 0.5=center/unity, 0.0=silence -- trim_gain()
  // takes that range directly.
  (void)tone_raw; (void)level_raw;
  const float in_gain = pro::in_gain(this_);
  const float out_gain = pro::out_gain(this_);

  // Clamp the model's input feed to [-1,1] -- trim_gain() can boost input up
  // to +trim_max_db() (~4x at full boost), and a NAM model fed signal well
  // outside the level range it was captured/trained at responds with harsh,
  // sustained-sounding artifacts of its own (not a graceful overdrive), not
  // just a scaled-up version of its normal output. Different models have
  // different natural input sensitivity, so a boost that was fine for the
  // previous model can push a newly-switched-to model out of its trained
  // range -- reported on real hardware as distortion that persists after a
  // model switch, not just a transient at the switch itself.
  auto& px = pro::extra_for(this_);
  g_dbg_act.store(s.active_index.load(std::memory_order_relaxed), std::memory_order_relaxed);
  g_dbg_fade.store(s.fade_state.load(std::memory_order_relaxed), std::memory_order_relaxed);
  g_dbg_idx.store(knob_value_to_index(drive_raw, static_cast<int>(g_cached_models.size())), std::memory_order_relaxed);
  g_dbg_nm.store(static_cast<int>(g_cached_models.size()), std::memory_order_relaxed);
  g_dbg_rd.store(g_models_ready.load() ? 1 : 0, std::memory_order_relaxed);
  {
    // GATE (THRESH guarda o limiar linear, -60..0 dB; no minimo = desligado)
    // [mx5-v92g] hold 40 ms + envelope 60 ms + histerese -6 dB + ataque 0.5 ms + release ~26 ms
    const float thr0 = pro::f(this_, 0x5b0);
    const bool gate_on = thr0 > 0.0011f;
    const float thr = thr0 * 0.0316228f; // [mx5-v9.6] 30 dB abaixo do valor guardado (padrao -30 -> -60 dB)
    for (int32_t i = 0; i < numFrames && i < 512; ++i)
    {
      if (!gate_on)
      {
        px.gate_hold = 0;
        if (px.gg < 0.9999f) px.gg += (1.f - px.gg) * 0.04f;
        else px.gg = 1.f;
      }
      else
      {
        float a = 0.f;
        for (uint32_t ch = 0; ch < numChannels; ++ch)
          if (input[ch]) a = std::max(a, std::fabs(input[ch][i]));
        px.env = a > px.env ? a : px.env * 0.99965f; // ~60 ms estavel para subgrave
        float target;
        if (px.env > thr) { px.gate_hold = 1920; target = 1.f; } // 40 ms hold a 48 kHz
        else if (px.gate_hold > 0) { --px.gate_hold; target = 1.f; }
        else target = px.env < thr * 0.5f ? 0.f : px.gg;
        px.gg += (target - px.gg) * (target > px.gg ? 0.04f : 0.0008f);
        if (px.gg > 0.9999f && target == 1.f) px.gg = 1.f;
      }
      for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
        if (input[ch]) px.dry[ch][i] = input[ch][i] * px.gg;
    }
  }
  // [mx5-v92i] NAM A2b: headroom flutuante (+-16.0f) + calibracao opt-in de input_level_dbu
  const bool a2b_on = g_a2b_on.load(std::memory_order_relaxed);
  float cal_gain = 1.f;
  if (a2b_on && g_cal_dbu_en.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire))
  {
    const int ai_cal = s.active_index.load(std::memory_order_relaxed);
    if (ai_cal >= 0 && ai_cal < static_cast<int>(g_cached_models.size()))
    {
      const float md_dbu = g_cached_models[static_cast<size_t>(ai_cal)].in_dbu;
      if (pro::f32_finite(md_dbu) && md_dbu >= -60.f && md_dbu <= 60.f)
      {
        const float ref_dbu = g_cal_dbu_ref.load(std::memory_order_relaxed);
        cal_gain = std::pow(10.f, std::clamp(ref_dbu - md_dbu, -24.f, 24.f) / 20.f);
      }
    }
  }
  const float in_target = in_gain * cal_gain;
  // [mx5-v92e] smoothing por amostra no INPUT (snap exato em repouso para manter NAM cru)
  if (!px.sm_init)
  {
    px.sm_in = in_target;
    px.sm_out = out_gain * px.lg;
    px.sm_mix = pro::blend(this_);
    px.sm_bass = (pro::f(this_, 0x5c8) - 0.5f) * 24.f;
    px.sm_treb = (pro::f(this_, 0x59c) - 0.5f) * 24.f;
    const float mg0 = pro::f(this_, 0x5bc);
    px.sm_mid = mg0 > 0.f ? ((20.f * std::log10(mg0) + 30.f) / 30.f - 0.5f) * 24.f : 0.f;
    px.sm_fq = pro::f(this_, 0x560);
    px.sm_q = std::max(pro::f(this_, 0x574), 0.7f);
    px.sm_eq_wet = (std::fabs(px.sm_bass) > 0.05f || std::fabs(px.sm_treb) > 0.05f || std::fabs(px.sm_mid) > 0.05f) ? 1.f : 0.f;
    px.sm_init = true;
  }
  {
    constexpr float kSmCoef = 0.005f; // ~4.2 ms a 48 kHz
    float g_in = px.sm_in;
    const bool in_moving = std::fabs(in_target - g_in) > 1e-6f;
    for (int32_t i = 0; i < numFrames; ++i)
    {
      if (in_moving)
        g_in += (in_target - g_in) * kSmCoef;
      else
        g_in = in_target;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch] && output[ch])
          output[ch][i] = pro::a2b_limit((ch < 2 && i < 512 ? px.dry[ch][i] : input[ch][i]) * g_in, a2b_on);
    }
    px.sm_in = (std::fabs(in_target - g_in) < 1e-6f) ? in_target : g_in;
  }
  const bool eq_is_pre = pro::eq_pre(this_);
  {
    // [mx5-v92h] Calcula coeficientes do Bass EQ antes do NAM para suportar EQ PRE e EQ POST
    const float bass_t = (pro::f(this_, 0x5c8) - 0.5f) * 24.f, treb_t = (pro::f(this_, 0x59c) - 0.5f) * 24.f;
    const float midg = pro::f(this_, 0x5bc);
    const float mid_t = midg > 0.f ? ((20.f * std::log10(midg) + 30.f) / 30.f - 0.5f) * 24.f : 0.f;
    const float fq_t = pro::f(this_, 0x560), q_t = std::max(pro::f(this_, 0x574), 0.7f), mix_t = pro::blend(this_);
    auto step_blk = [](float& cur, float tgt) {
      if (std::fabs(tgt - cur) < 1e-4f) cur = tgt;
      else cur += (tgt - cur) * 0.18f;
    };
    step_blk(px.sm_bass, bass_t);
    step_blk(px.sm_treb, treb_t);
    step_blk(px.sm_mid, mid_t);
    step_blk(px.sm_fq, fq_t);
    step_blk(px.sm_q, q_t);
    const float now[6] = {px.sm_bass, px.sm_treb, px.sm_mid, px.sm_fq, px.sm_q, mix_t};
    if (std::memcmp(now, px.last, sizeof now))
    {
      px.lo.set(0, 80.f, 0.707f, px.sm_bass);
      px.hi.set(2, 2800.f, 0.707f, px.sm_treb);
      px.mid.set(1, px.sm_fq, px.sm_q, px.sm_mid);
      px.hp.set(3, 140.f, 0.5f, 0.f);
      px.lp.set(4, 140.f, 0.5f, 0.f);
      px.eq_on = std::fabs(bass_t) > 0.05f || std::fabs(treb_t) > 0.05f || std::fabs(mid_t) > 0.05f;
      std::memcpy(px.last, now, sizeof now);
    }
  }
  if (eq_is_pre)
  {
    const float eq_wet_t = px.eq_on ? 1.f : 0.f;
    const bool run_eq = px.eq_on || px.sm_eq_wet > 1e-4f;
    if (run_eq)
    {
      constexpr float kSmCoef = 0.005f;
      float cur_eq = px.sm_eq_wet;
      for (int32_t i = 0; i < numFrames && i < 512; ++i)
      {
        cur_eq = (std::fabs(eq_wet_t - cur_eq) < 1e-5f) ? eq_wet_t : (cur_eq + (eq_wet_t - cur_eq) * kSmCoef);
        for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
        {
          if (!input[ch] || !output[ch]) continue;
          const float w = output[ch][i];
          const float ew = px.hi.run(ch, px.mid.run(ch, px.lo.run(ch, w)));
          output[ch][i] = pro::a2b_limit(w + (ew - w) * cur_eq, a2b_on);
        }
      }
      px.sm_eq_wet = cur_eq;
    }
    else
      px.sm_eq_wet = eq_wet_t;
  }

  if (numChannels >= 2 && input[1] && output[1] && !s.saw_stereo.load(std::memory_order_relaxed))
  {
    s.saw_stereo.store(true, std::memory_order_relaxed); // [mx5-v81]
    if (!s.dsp[1] && s.active_index.load(std::memory_order_relaxed) >= 0)
      s.force_recalibrate = true; // [mx5-v82]
  }
  const int fade_state = s.fade_state.load(std::memory_order_relaxed);
  const bool silent_active = s.active_index.load(std::memory_order_relaxed) < 0;
  if (fade_state == 0)
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
    {
      if (!input[ch] || !output[ch])
        continue;
      if (silent_active)
      {
        // This knob step has no file assigned -- render silence, not the dry
        // signal the input-clamp loop above just wrote into output[ch].
        std::fill(output[ch], output[ch] + numFrames, 0.0f);
        continue;
      }
      float* in_arr[1] = {output[ch]};
      float* out_arr[1] = {output[ch]};
      if (s.dsp[ch]) s.dsp[ch]->process(in_arr, out_arr, numFrames); else std::fill(output[ch], output[ch] + numFrames, 0.0f); // [mx5-v82]
    }
  }
  else if (fade_state == 1) // fading OUT the current (about-to-be-replaced) model
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
    {
      if (!input[ch] || !output[ch])
        continue;
      if (silent_active)
      {
        // Already silent (this step had no file assigned) -- nothing to duck
        // out of, and s.dsp[ch] is null. Just hold silence through the fade
        // window so the swap below fires on schedule.
        std::fill(output[ch], output[ch] + numFrames, 0.0f);
        continue;
      }
      float* in_arr[1] = {output[ch]};
      float* out_arr[1] = {output[ch]};
      if (s.dsp[ch]) s.dsp[ch]->process(in_arr, out_arr, numFrames); else std::fill(output[ch], output[ch] + numFrames, 0.0f); // [mx5-v82]
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const float g = 1.0f - raised_cosine_ramp(s.fade_progress + i, kFadeOutLenSamples);
        output[ch][i] *= g;
      }
    }
    s.fade_progress += numFrames;
    if (s.fade_progress >= kFadeOutLenSamples)
    {
      s.fade_progress = 0;
      // Old model is now fully silent -- re-check the knob's CURRENT
      // position (it can wander during the 100ms duck) before doing
      // anything else.
      const int current_idx = knob_value_to_index(drive_raw, static_cast<int>(g_cached_models.size()));
      if (current_idx >= 0
          && (current_idx != s.active_index.load(std::memory_order_acquire)
              || (s.pend_pool && s.pend_mode != desired_mode(s)))
          && !(s.pending_ready.load(std::memory_order_acquire) && current_idx == s.pending_index)
          && !s.saw_stereo.load(std::memory_order_relaxed) && !s.force_recalibrate)
        v82_stage(s, current_idx, desired_mode(s)); // [mx5-v82]
      if (s.pending_ready.load(std::memory_order_acquire) && current_idx == s.pending_index)
      {
        // [mx5-v81] troca direta: o modelo novo foi montado e aquecido enquanto o antigo tocava
        v82_install(s); // [mx5-v82]
        s.active_index.store(s.pending_index, std::memory_order_release);
        s.pending_ready.store(false, std::memory_order_release);
        s.fade_state.store(s.pending_index < 0 ? 0 : 2, std::memory_order_relaxed);
        s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
        s.force_recalibrate = false;
      }
      else if (current_idx == s.active_index.load(std::memory_order_acquire) && !s.force_recalibrate)
      {
        v82_drop(s); // [mx5-v82]
        s.pending_ready.store(false, std::memory_order_release);
        // Knob settled back on the model we just faded out -- it's still
        // loaded in dsp[] (never touched during the duck), so just fade it
        // back IN directly. No background work needed at all. (Skipped when
        // force_recalibrate is set -- a topology-triggered recalibration
        // deliberately wants this same model rebuilt at a recalculated
        // quality tier, not just faded back in unchanged.)
        s.fade_state.store(s.active_index.load(std::memory_order_relaxed) < 0 ? 0 : 2,
                            std::memory_order_relaxed);
      }
      else
      {
        // Only NOW -- with the old model fully silent, guaranteed no
        // overlap with anything the audio thread is doing -- kick off the
        // new model's construct/calibrate/prewarm. See fade_state==3 below
        // for the muted wait, and switch_model_in_background's own guard,
        // which allows starting from fade_state==3.
        // [mx5-v81] o knob saiu do modelo preparado durante o fade: descarta e devolve o antigo;
        // o pedido do alvo novo sai sozinho quando o knob parar
        v82_drop(s); // [mx5-v82]
        s.pending_ready.store(false, std::memory_order_release);
        s.fade_state.store(s.active_index.load(std::memory_order_relaxed) < 0 ? 0 : 2, std::memory_order_relaxed);
      }
    }
  }
  else if (fade_state == 4) // [mx5-v92e] crossfade real: antigo saindo + novo entrando (15 ms)
  {
    constexpr int32_t kPreRollSamples = 192;   // [mx5-v94] 4 ms: modelo novo aquece com o sinal real
    constexpr int32_t kInRampSamples = 192;    // [mx5-v94] entrada do modelo novo sobe em 4 ms
    constexpr int32_t kXfadeLenSamples = 720;  // [mx5-v94] crossfade de 15 ms (igual a v9.2e)
    if (numChannels == 1u && input[0] && output[0] && numFrames <= 512 && s.dsp[0] && s.pending_dsp[0])
    {
      float xfade_in[512], xfade_new[512];
      std::memcpy(xfade_in, output[0], static_cast<size_t>(numFrames) * sizeof(float));
      for (int32_t i = 0; i < numFrames; ++i)
        xfade_in[i] *= raised_cosine_ramp(s.fade_progress + i, kInRampSamples);
      float* old_in[1] = {output[0]};
      float* old_out[1] = {output[0]};
      s.dsp[0]->process(old_in, old_out, numFrames);
      float* new_in[1] = {xfade_in};
      float* new_out[1] = {xfade_new};
      s.pending_dsp[0]->process(new_in, new_out, numFrames);
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const int32_t xp = s.fade_progress + i - kPreRollSamples;
        const float g = xp <= 0 ? 0.0f : raised_cosine_ramp(xp, kXfadeLenSamples);
        output[0][i] = output[0][i] * (1.0f - g) + xfade_new[i] * g;
      }
      s.fade_progress += numFrames;
      if (s.fade_progress >= kPreRollSamples + kXfadeLenSamples)
      {
        s.fade_progress = 0;
        v82_install(s);
        s.active_index.store(s.pending_index, std::memory_order_release);
        s.pending_ready.store(false, std::memory_order_release);
        s.fade_state.store(0, std::memory_order_relaxed);
        s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
        s.force_recalibrate = false;
      }
    }
    else
    {
      // Fallback seguro caso o estado mude no meio do caminho
      s.fade_progress = 0;
      s.fade_state.store(1, std::memory_order_relaxed);
    }
  }
  else if (fade_state == 3) // muted: old model already ducked out, new one still loading
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
      if (input[ch] && output[ch])
        std::fill(output[ch], output[ch] + numFrames, 0.0f);
  }
  else // fade_state == 2: fading IN the newly-installed model
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
    {
      if (!input[ch] || !output[ch])
        continue;
      // Fade the model's INPUT in too, not just its output: the new model
      // was just prewarmed on silence (see switch_model_in_background), so
      // its internal state is cold. Feeding it a smooth ramp-up instead of
      // an instant full-amplitude step avoids shocking a nonlinear model
      // (WaveNet/LSTM) with a discontinuous input it never saw in training.
      // The output ramp is kept too (belt-and-suspenders against any
      // residual near-zero-input bias/noise floor in the model itself).
      for (int32_t i = 0; i < numFrames; ++i)
        output[ch][i] *= raised_cosine_ramp(s.fade_progress + i, kFadeInLenSamples);
      float* in_arr[1] = {output[ch]};
      float* out_arr[1] = {output[ch]};
      if (s.dsp[ch]) s.dsp[ch]->process(in_arr, out_arr, numFrames); else std::fill(output[ch], output[ch] + numFrames, 0.0f); // [mx5-v82]
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const float g = raised_cosine_ramp(s.fade_progress + i, kFadeInLenSamples);
        output[ch][i] *= g;
      }
    }
    s.fade_progress += numFrames;
    if (s.fade_progress >= kFadeInLenSamples)
    {
      s.fade_progress = 0;
      s.fade_state.store(0, std::memory_order_relaxed); // transition complete
    }
  }

  // Same reasoning as the input clamp above: different .nam models have
  // different inherent output loudness, so an out_gain boost that didn't
  // clip the previous model can push a louder new model's output well past
  // +-1.0 -- with nothing downstream to catch it, that's raw float overflow
  // reaching the audio hardware, heard as sustained distortion for as long
  // as that model + trim setting are active, not just a switch-moment glitch.
  {
    // [mx5-v92i] DC Blocker ~5 Hz pos-NAM em double (opt-in via /tmp/nam_dc_on; OFF no NAM cru para fidelidade -131 dB)
    if (a2b_on && g_dc_on.load(std::memory_order_relaxed))
    {
      constexpr double kDcR = 0.99935; // fc ~ 5.0 Hz a 48 kHz
      for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
      {
        if (!input[ch] || !output[ch]) continue;
        float* o = output[ch];
        double x1 = px.dc_x1[ch], y1 = px.dc_y1[ch];
        for (int32_t i = 0; i < numFrames; ++i)
        {
          const double x = static_cast<double>(pro::a2b_limit(o[i], true));
          const double y = x - x1 + kDcR * y1;
          x1 = x;
          y1 = y;
          o[i] = static_cast<float>(y);
        }
        px.dc_x1[ch] = pro::f32_finite(static_cast<float>(x1)) ? x1 : 0.0;
        px.dc_y1[ch] = pro::f32_finite(static_cast<float>(y1)) ? y1 : 0.0;
      }
    }
    // [mx5-v92h] Pos-NAM: aplica EQ somente se !eq_is_pre; BLEND com crossover LR2 140 Hz sempre no final
    const float mix_t = pro::blend(this_);
    const float eq_wet_t = px.eq_on ? 1.f : 0.f;
    const bool run_eq = !eq_is_pre && (px.eq_on || px.sm_eq_wet > 1e-4f);
    const bool run_blend = mix_t < 0.995f || px.sm_mix < 0.995f;
    if (run_eq || run_blend)
    {
      constexpr float kSmCoef = 0.005f;
      float cur_eq = px.sm_eq_wet, cur_mix = px.sm_mix;
      for (int32_t i = 0; i < numFrames && i < 512; ++i)
      {
        cur_eq = (std::fabs(eq_wet_t - cur_eq) < 1e-5f) ? eq_wet_t : (cur_eq + (eq_wet_t - cur_eq) * kSmCoef);
        cur_mix = (std::fabs(mix_t - cur_mix) < 1e-5f) ? mix_t : (cur_mix + (mix_t - cur_mix) * kSmCoef);
        const float xover_amt = 1.f - std::fabs(2.f * cur_mix - 1.f); // pico 1.0 em BLEND 50%, 0.0 em 0% e 100%
        for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
        {
          if (!input[ch] || !output[ch]) continue;
          float w = output[ch][i];
          if (run_eq)
          {
            const float ew = px.hi.run(ch, px.mid.run(ch, px.lo.run(ch, w)));
            w = w + (ew - w) * cur_eq;
          }
          if (run_blend)
          {
            const float d = px.dry[ch][i];
            const float xover = px.hp.run(ch, w) - px.lp.run(ch, d); // LR2 complementar (soma plana em fase)
            const float raw_mix = w * cur_mix + d * (1.f - cur_mix);
            w = raw_mix; (void)xover; (void)xover_amt; // [mx5-v92u] mistura linear (o crossover cancelava o grave)
          }
          output[ch][i] = w;
        }
      }
      if (!eq_is_pre) px.sm_eq_wet = cur_eq;
      px.sm_mix = cur_mix;
    }
    else
    {
      if (!eq_is_pre) px.sm_eq_wet = eq_wet_t;
      px.sm_mix = mix_t;
    }
  }
  {
    // [mx5-v92e] OUTPUT * Volume Igual suavizados por amostra (snap exato em repouso)
    float lt = 1.f;
    const int ai = s.active_index.load(std::memory_order_relaxed);
    if (g_loud_on.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire) && ai >= 0
        && ai < static_cast<int>(g_cached_models.size()))
    {
      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (pro::f32_finite(ld) && ld >= -100.f && ld <= 0.f)
      {
        const float llim = a2b_on ? 12.f : 24.f;
        lt = std::pow(10.f, std::clamp(-18.f - ld, -llim, llim) / 20.f);
      }
    }
    px.lg += (lt - px.lg) * 0.25f;
    if (std::fabs(lt - px.lg) < 1e-6f) px.lg = lt;
    const float out_t = out_gain * px.lg;
    constexpr float kSmCoef = 0.005f;
    float g_out = px.sm_out;
    const bool out_moving = std::fabs(out_t - g_out) > 1e-6f;
    for (int32_t i = 0; i < numFrames; ++i)
    {
      if (out_moving)
        g_out += (out_t - g_out) * kSmCoef;
      else
        g_out = out_t;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch] && output[ch])
          output[ch][i] = pro::a2b_limit(output[ch][i] * g_out, a2b_on);
    }
    px.sm_out = (std::fabs(out_t - g_out) < 1e-6f) ? out_t : g_out;
  }
}

// ---- Input/Output trim (current, additive design only) ----
//
// Two NEW custom parameter setters, engine vtable slots 14/16 (see
// patch_namloader.py) -- deliberately NOT the shared generic float setter
// (slot 15/0x1a3d04, which stays the model-select knob). Same confirmed
// setter ABI (this=engine object in r0, value in VFP s0), but these don't
// write into the engine object's own memory at all: its internal layout
// beyond the known +0x2ac model-select field isn't fully mapped, so writing
// anywhere else risks colliding with real internal state. Storing here
// instead is exactly as safe as the process() hook's own hook_slot
// indirection and needs no assumptions about engine object internals.
//
// Value convention: NOT yet confirmed against a real knob (no UI wiring
// exists yet -- see SESSION_NOTES.md Phase 3 status). Assumed bipolar,
// roughly [-1, +1], 0 = unity/center, matching the shared setter's own
// bipolar branch-on-sign shape (BREAKTHROUGH #4). Revisit once a real
// control is actually wired to these slots.
struct TrimState
{
  std::atomic<float> input_raw{0.0f};
  std::atomic<float> output_raw{0.0f};
};

TrimState& trim_state()
{
  static TrimState t;
  return t;
}

extern "C" void nam_set_input_trim(void* /*this_*/, float value)
{
  trim_state().input_raw.store(value, std::memory_order_release);
}

extern "C" void nam_set_output_trim(void* /*this_*/, float value)
{
  trim_state().output_raw.store(value, std::memory_order_release);
}

// Current, additive design: replaces OUR OWN new engine object's process().
// Same 8-arg ABI as nam_process_gonk (byte-for-byte cloned engine layout, see
// patch_namloader.py's BREAKTHROUGH #6 header) but a genuinely separate
// object -- Gonkulator's real class/vtable is never written to. flags/ctx
// left untouched, same known limitation as nam_process_gonk (see its own
// comment above; carries over unchanged since this is the same engine
// shape).
//
// Model selection: identical mechanism to nam_process_gonk (this_+0x2ac,
// engine vtable slot 15's shared setter, unchanged in our cloned vtable) --
// this is the shipped file-picker per the user's decision, not a stopgap.
extern "C" void nam_process_naml(void* this_, uint32_t /*param2*/, float** input,
                                  uint32_t numChannels, float** output, int32_t numFrames,
                                  uint32_t* /*flags*/, void* /*ctx*/)
{
  flush_denormals_to_zero(); // see its own comment -- Evil's real-time audio
                              // thread, not one we spawned ourselves
  if (numFrames <= 0 || !input || !output || numChannels == 0)
    return;
  if (numChannels > kMaxChannels)
    numChannels = kMaxChannels;

  auto& s = state_naml();

  if (this_)
  {
    const float raw = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(this_) + 0x2ac);
    const float prev = s.last_seen_knob_raw.exchange(raw, std::memory_order_acq_rel);
    if (raw != prev || prev != prev)
      switch_model_in_background(s, raw);
  }

  auto& t = trim_state();
  const float in_gain = trim_gain(t.input_raw.load(std::memory_order_acquire));
  const float out_gain = trim_gain(t.output_raw.load(std::memory_order_acquire));

  if (!s.ready.load(std::memory_order_acquire))
  {
    for (uint32_t ch = 0; ch < numChannels; ++ch)
      if (input[ch] && output[ch])
        std::memcpy(output[ch], input[ch], static_cast<size_t>(numFrames) * sizeof(float));
    return;
  }

  for (uint32_t ch = 0; ch < numChannels; ++ch)
  {
    if (!input[ch] || !output[ch])
      continue;
    // Apply input trim before NAM, output trim after -- our own design
    // choice (no further RE needed, per the approved plan).
    for (int32_t i = 0; i < numFrames; ++i)
      output[ch][i] = input[ch][i] * in_gain;
    float* in_arr[1] = {output[ch]};
    float* out_arr[1] = {output[ch]};
    if (s.dsp[ch]) s.dsp[ch]->process(in_arr, out_arr, numFrames); else std::fill(output[ch], output[ch] + numFrames, 0.0f); // [mx5-v82]
    for (int32_t i = 0; i < numFrames; ++i)
      output[ch][i] *= out_gain;
  }
}

// Test/debug-only introspection, not used by the real trampoline hook path.
// Lets test harnesses synchronize on "the background switch has actually
// finished" instead of inferring it indirectly from output no longer being
// dry passthrough, which races with a switch still in flight (observed to
// cause a used-after-teardown crash in a test that exited main() while a
// switch thread was still running -- see SESSION_NOTES.md).
extern "C" int nam_debug_is_switching(void)
{
  return state().switching.load(std::memory_order_acquire) ? 1 : 0;
}

extern "C" int nam_debug_active_index(void)
{
  return state().active_index.load(std::memory_order_acquire);
}

extern "C" int nam_debug_is_switching_naml(void)
{
  return state_naml().switching.load(std::memory_order_acquire) ? 1 : 0;
}

extern "C" int nam_debug_active_index_naml(void)
{
  return state_naml().active_index.load(std::memory_order_acquire);
}

// Per-instance variants of the above, for nam_process_gonk's hijack path,
// which is keyed by engine-object pointer (state_for()), not the single
// state()/state_naml() singletons the four functions above read. Test/debug
// only, same as the rest of this section.
extern "C" int nam_debug_is_switching_for(void* this_)
{
  return state_for(this_).switching.load(std::memory_order_acquire) ? 1 : 0;
}

extern "C" int nam_debug_active_index_for(void* this_)
{
  return state_for(this_).active_index.load(std::memory_order_acquire);
}

extern "C" int nam_debug_fade_state_for(void* this_)
{
  return state_for(this_).fade_state.load(std::memory_order_acquire);
}

extern "C" int nam_debug_pending_ready_for(void* this_)
{
  return state_for(this_).pending_ready.load(std::memory_order_acquire) ? 1 : 0;
}


// ---------------------------------------------------------------------------------------
// [mx5-v83] Drop Tune proprio (ver drop_tune.h)
#include <sys/mman.h>
#include <fcntl.h>
#include "drop_tune.h"
namespace dropt
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17e07f4;   // [mx5-v91] EvilDSPs::Panner
constexpr uint32_t kOrigProcess = 0x2c2c28;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};

// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// [mx5-v91 / v92 Falcao] TCHUG: realce da palhetada abafada (djent 34" -> Drop F). 0 = nada (som identico ao drop puro).
// 1) ataque: envelope rapido contra lento -> ate +9 dB nos primeiros ms da nota;
// 2) aperto: quando a nota esta caindo, puxa o volume para baixo (ate -6 dB) -> palm mute mais seco;
// 3) estalo: pico em 2 kHz (ate +3 dB) + corte de lama em 220 Hz (ate -3,5 dB, Q 1,2) -> tira o "borrachudo" do pitch-shifter.
// hard (chave MODE em TCHUG): ataque ate +12 dB e aperto ate -12 dB.
struct Tchug
{
  float ef = 0.f, es = 0.f, g = 1.f, amt = 0.f, amt_t = 0.f;
  bool hard = false, eq_on = false;
  float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1 = 0.f, z2 = 0.f;
  float mb0 = 1.f, mb1 = 0.f, mb2 = 0.f, ma1 = 0.f, ma2 = 0.f, mz1 = 0.f, mz2 = 0.f; // corte 220 Hz
  void reset() { ef = es = z1 = z2 = mz1 = mz2 = 0.f; g = 1.f; amt = 0.f; amt_t = 0.f; eq_on = false; }
  void set(float t) { amt_t = std::clamp(t, 0.f, 1.f); }
  void step_coef()
  {
    if (amt_t == amt) return;
    const float d = amt_t - amt;
    amt = std::fabs(d) <= 0.05f ? amt_t : amt + (d > 0.f ? 0.05f : -0.05f);
    const float t = amt;
    {
      const float A = std::pow(10.f, 3.f * t / 40.f), w = 2.f * 3.14159265f * 2000.f / 48000.f;
      const float al = std::sin(w) / (2.f * 0.9f), c = std::cos(w), a0 = 1.f + al / A;
      b0 = (1.f + al * A) / a0; b1 = -2.f * c / a0; b2 = (1.f - al * A) / a0; a1 = -2.f * c / a0; a2 = (1.f - al / A) / a0;
    }
    {
      const float A = std::pow(10.f, -3.5f * t / 40.f), w = 2.f * 3.14159265f * 220.f / 48000.f;
      const float al = std::sin(w) / (2.f * 1.2f), c = std::cos(w), a0 = 1.f + al / A;
      mb0 = (1.f + al * A) / a0; mb1 = -2.f * c / a0; mb2 = (1.f - al * A) / a0; ma1 = -2.f * c / a0; ma2 = (1.f - al / A) / a0;
    }
  }
  void run(float* x, int n)
  {
    step_coef();
    if (amt > 0.001f) eq_on = true;
    else if (eq_on)
    {
      const float m = std::max(std::max(std::fabs(z1), std::fabs(z2)), std::max(std::fabs(mz1), std::fabs(mz2)));
      if (m < 1e-6f && std::fabs(g - 1.f) < 1e-4f) { eq_on = false; ef = es = z1 = z2 = mz1 = mz2 = 0.f; g = 1.f; return; }
    }
    else { ef = es = 0.f; g = 1.f; return; }
    const float fa = 0.0408f, fr = 0.00104f, sa = 0.00139f, sr = 0.000139f; // 0,5 / 20 ms e 15 / 150 ms
    for (int i = 0; i < n; ++i)
    {
      const float a = std::fabs(x[i]);
      ef += (a - ef) * (a > ef ? fa : fr);
      es += (a - es) * (a > es ? sa : sr);
      float r = (ef + 1e-5f) / (es + 1e-5f); // > 1 no ataque, < 1 na queda
      r = std::clamp(r, 0.25f, 4.f);
      const float db = (r >= 1.f ? (hard ? 1.f : 0.75f) : (hard ? 1.f : 0.5f)) * amt * 20.f * std::log10(r);
      const float gt = amt <= 0.001f ? 1.f : std::pow(10.f, std::clamp(db, hard ? -12.f : -6.f, hard ? 12.f : 9.f) / 20.f);
      g += (gt - g) * 0.02f;
      const float v = x[i] * g;
      const float y1 = b0 * v + z1;
      z1 = b1 * v - a1 * y1 + z2;
      z2 = b2 * v - a2 * y1;
      const float y2 = mb0 * y1 + mz1;
      mz1 = mb1 * y1 - ma1 * y2 + mz2;
      mz2 = mb2 * y1 - ma2 * y2;
      x[i] = y2;
    }
  }
};

// [mx5-v91 / v92 Falcao] TIGHT: passa-altas ressonante suave (30 -> 100 Hz, Q 0,7 -> 1,4): tira o grave solto e marca o "tchug". 0 = desligado.
struct Tight
{
  float amt = 0.f, amt_t = 0.f, b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1 = 0.f, z2 = 0.f;
  bool on = false;
  void reset() { z1 = z2 = 0.f; amt = amt_t = 0.f; on = false; }
  void set(float t) { amt_t = std::clamp(t, 0.f, 1.f); }
  void step_coef()
  {
    if (std::fabs(amt_t - amt) < 0.001f) return;
    const float d = amt_t - amt;
    amt = std::fabs(d) <= 0.05f ? amt_t : amt + (d > 0.f ? 0.05f : -0.05f);
    const float w = 2.f * 3.14159265f * (30.f + 70.f * amt) / 48000.f, q = 0.7f + 0.7f * amt;
    const float al = std::sin(w) / (2.f * q), c = std::cos(w), a0 = 1.f + al;
    b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
  }
  void run(float* x, int n)
  {
    step_coef();
    if (amt > 0.01f) on = true;
    else if (on)
    {
      if (std::max(std::fabs(z1), std::fabs(z2)) < 1e-6f) { on = false; z1 = z2 = 0.f; return; }
    }
    else return;
    const float wet = std::clamp(amt * 10.f, 0.f, 1.f); // crossfade suave 0..0.1 para ligar/desligar sem estalo
    for (int i = 0; i < n; ++i)
    {
      const float v = x[i], y = b0 * v + z1;
      z1 = b1 * v - a1 * y + z2;
      z2 = b2 * v - a2 * y;
      x[i] = v + wet * (y - v);
    }
  }
};

struct Inst
{
  Tchug fx[2];
  Tight tg[2];
  std::atomic<void*> key{nullptr};
  uint64_t last_use = 0;
  DropTune ch[2];
  bool was_off = true;
  float gain = 1.f, mix = 1.f;
  int kind = -1; // 1 = "Drop Tune" (Drop Starcz, algoritmo novo); 0 = "Drop Tune 2" (original)
};

// O involucro do pedal fica logo antes do motor, na mesma alocacao, e aponta para ele em +0x270.
int kind_of(void* this_)
{
  const uint32_t self = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(this_));
  const uint32_t* p = reinterpret_cast<const uint32_t*>(this_);
  for (int k = 1; k <= 0x100; ++k)
  {
    if (p[-k] != self)
      continue;
    const uint32_t* wr = reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(p - k) - 0x270);
    if (reinterpret_cast<const uint32_t*>(this_) - wr > 0x140 || wr[0] != 0x17da344)
      continue;
    const uint32_t q = wr[0x27c / 4]; // objeto do nome: vtable 0x17e0164, std::string em +0x14 (ponteiro) e +0x18 (tamanho)
    if (q < 0x2000000 || (q & 3))
      return 0;
    const uint32_t* qd = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(q));
    if (qd[0] != 0x17e0164)
      return 0;
    const uint32_t ptr = qd[5], size = qd[6];
    if (size < 9 || size > 40 || ptr < 0x2000000)
      return 0;
    const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(ptr));
    return name[size - 1] == '2' ? 0 : 1; // "Drop Tune" = Drop Starcz; "Drop Tune 2" = original
  }
  return 0;
}
Inst g_inst[6]; // [mx5-v92 Falcao] 6 slots + reciclagem LRU (sem aumentar BSS; trocas infinitas de rig)
uint64_t g_use_seq = 0;

// Autoteste (diagnostico): com o arquivo /tmp/drop_test_in.f32 (float32 mono 48 kHz) presente, o pedal
// processa esse sinal no lugar da entrada, grava o resultado em /tmp/drop_test_out.f32 e deixa a
// saida muda enquanto isso. Serve para conferir o pedal no aparelho sem cabo de reamp.
std::atomic<int> g_test{0}; // 0 parado, 1 carregado, 2 rodando, 3 terminou
std::atomic<bool> g_use_orig{false}; // /tmp/drop_original existe: toca o Drop Tune original (comparacao A/B)
std::vector<float> g_tin, g_tout, g_tnat; // entrada, saida do novo, saida do original
size_t g_tpos = 0;
void test_watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      sleep(1);
      g_use_orig.store(access("/tmp/drop_original", F_OK) == 0, std::memory_order_relaxed);
      if (g_test.load() == 0 && access("/tmp/drop_test_in.f32", R_OK) == 0)
      {
        if (FILE* f = std::fopen("/tmp/drop_test_in.f32", "rb"))
        {
          std::fseek(f, 0, SEEK_END);
          const long n = std::ftell(f) / 4;
          std::fseek(f, 0, SEEK_SET);
          if (n > 0 && n < 48000 * 120)
          {
            g_tin.assign(static_cast<size_t>(n), 0.f);
            g_tout.assign(static_cast<size_t>(n), 0.f);
            g_tnat.assign(static_cast<size_t>(n), 0.f);
            if (std::fread(g_tin.data(), 4, static_cast<size_t>(n), f) == static_cast<size_t>(n))
            {
              g_tpos = 0;
              g_test.store(1);
            }
          }
          std::fclose(f);
        }
        std::remove("/tmp/drop_test_in.f32");
      }
      else if (g_test.load() == 0 && access("/tmp/drop_tap", F_OK) == 0)
      { // escuta: grava 20 s da entrada real do pedal (em drop_test_nat.f32) e da saida (drop_test_out.f32)
        std::remove("/tmp/drop_tap");
        const size_t n = 48000 * 20;
        g_tin.assign(n, 0.f);
        g_tout.assign(n, 0.f);
        g_tnat.assign(n, 0.f);
        g_tpos = 0;
        g_test.store(4);
      }
      else if (g_test.load() == 0 && access("/tmp/drop_inject.f32", R_OK) == 0)
      { // gerador: o Drop Starcz toca este arquivo como se fosse a saida dele (sinal de teste para o resto da cadeia)
        if (FILE* f = std::fopen("/tmp/drop_inject.f32", "rb"))
        {
          std::fseek(f, 0, SEEK_END);
          const long n = std::ftell(f) / 4;
          std::fseek(f, 0, SEEK_SET);
          if (n > 0 && n < 48000 * 120)
          {
            g_tin.assign(static_cast<size_t>(n), 0.f);
            if (std::fread(g_tin.data(), 4, static_cast<size_t>(n), f) == static_cast<size_t>(n))
            {
              g_tpos = 0;
              g_test.store(6);
            }
          }
          std::fclose(f);
        }
        std::remove("/tmp/drop_inject.f32");
      }
      else if (g_test.load() == 3)
      {
        if (FILE* f = std::fopen("/tmp/drop_test_out.tmp", "wb"))
        {
          std::fwrite(g_tout.data(), 4, g_tout.size(), f);
          std::fclose(f);
          if (FILE* f2 = std::fopen("/tmp/drop_test_nat.f32", "wb"))
          {
            std::fwrite(g_tnat.data(), 4, g_tnat.size(), f2);
            std::fclose(f2);
          }
          std::rename("/tmp/drop_test_out.tmp", "/tmp/drop_test_out.f32");
        }
        g_test.store(0);
      }
    }
  });
}

// TIMBRE: 0% = drop cru, 50% = corpo do som seco (neutro), 100% = +6 dB de medios (os presets de fabrica do pedal vem em 100%)
inline float tone_of(float mix) { return mix * 2.f; }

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
      i.last_use = now;
      i.was_off = true;
      i.kind = -1;
      return &i;
    }
  }
  // Pool cheio: recicla o slot menos usado recentemente (LRU, mesmo fio de audio)
  Inst* victim = &g_inst[0];
  for (auto& i : g_inst)
    if (i.last_use < victim->last_use)
      victim = &i;
  victim->key.store(key, std::memory_order_relaxed);
  victim->last_use = now;
  victim->was_off = true;
  victim->kind = -1;
  return victim;
}

void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);
void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{ // [mx5-v10b] rampa ao ligar/desligar
  bypfade::run(this_, in, nch, out, nf, [&] { process_core(this_, p2, in, nch, out, nf, flags, ctx); });
}
void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (I && I->kind < 0)
  {
    I->kind = 1; // [mx5-v91] todo Panner e Drop Starcz
    nam_a2_log("drop: instancia %p = %s", this_, "Drop Starcz (Panner)");
  }
  if (!I || I->kind != 1 || bypfade::byp(this_) || (g_use_orig.load(std::memory_order_relaxed) && g_test.load(std::memory_order_relaxed) == 0))
  { // desligado ou caso inesperado: comportamento original
    if (I)
      I->was_off = true;
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }
  flush_denormals_to_zero();
  // [mx5-v91] parametros do Panner: Depth -> intervalo, Shape -> TIMBRE, Delay -> LEVEL
  float depth, shape, pan;
  std::memcpy(&depth, m + 0x370, 4);
  std::memcpy(&shape, m + 0x384, 4);
  std::memcpy(&pan, m + 0x358, 4);
  const float semis = -static_cast<float>(1 + static_cast<int>(std::clamp(depth, 0.f, 1.f) * 11.f + 0.5f)); // 0..100% = Down 1..12
  float mix_t = std::clamp(shape, 0.f, 1.f);
  float panv;
  std::memcpy(&panv, m + 0x344, 4);
  const float tchug = std::clamp((panv + 1.f) * 0.5f, 0.f, 1.f); // PAN: -100..100 = TCHUG 0..100 %
  float ratev;
  std::memcpy(&ratev, m + 0x364, 4);
  const bool mode_tchug = m[0x618] != 0; // chave SYNC (escondida na tela): ligada, o Rate vira andamento -> TIGHT desligado
  const float tight = mode_tchug ? 0.f : std::clamp(std::log(std::max(ratev, 0.1f) * 10.f) / 4.7875f, 0.f, 1.f); // RATE 0,1..12 Hz (log) = TIGHT 0..100 %
  const float gain_t = std::pow(10.f, std::clamp(pan / 0.03f, -1.f, 1.f) * 12.f / 20.f); // -12 .. +12 dB
  if (I->was_off)
  {
    I->ch[0].reset();
    I->ch[1].reset();
    I->fx[0].reset();
    I->fx[1].reset();
    I->tg[0].reset();
    I->tg[1].reset();
    I->gain = gain_t;
    I->mix = mix_t;
    I->was_off = false;
  }
  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  const size_t bytes = static_cast<size_t>(nf) * sizeof(float);
  const bool same = n2 == 2 && in[1] && out[1] && (in[0] == in[1] || std::memcmp(in[0], in[1], bytes) == 0);
  float wet[1024];
  int tst = g_test.load(std::memory_order_relaxed);
  if (tst == 1)
  {
    I->ch[0].reset();
    g_test.store(2);
    tst = 2;
  }
  if (tst == 6)
  {
    if (g_tpos + static_cast<size_t>(nf) > g_tin.size())
      g_test.store(0);
    else
    {
      for (uint32_t c = 0; c < n2; ++c)
        if (out[c])
        {
          if (c < 2) std::memcpy(out[c], &g_tin[g_tpos], bytes);
          else std::memset(out[c], 0, bytes);
        }
      g_tpos += static_cast<size_t>(nf);
      return;
    }
  }
  if (tst == 2)
  {
    if (g_tpos + static_cast<size_t>(nf) > g_tin.size())
      g_test.store(3);
    else
    {
      I->ch[0].set_semitones(semis);
      I->ch[0].punch = 1.f;
      I->ch[0].set_tone(tone_of(mix_t));
      I->ch[0].process(&g_tin[g_tpos], wet, nf);
      I->fx[0].hard = false;
      I->fx[0].set(tchug);
      I->fx[0].run(wet, nf);
      I->tg[0].set(tight);
      I->tg[0].run(wet, nf);
      for (int32_t i = 0; i < nf; ++i)
        g_tout[g_tpos + i] = wet[i] * gain_t;
      { // o original com o mesmo sinal, em buffers proprios
        static float tb_in[6][1024], tb_out[6][1024];
        float* ip[6];
        float* op[6];
        const uint32_t nn = n2;
        for (uint32_t c = 0; c < nn; ++c)
        {
          std::memcpy(tb_in[c], &g_tin[g_tpos], bytes);
          std::memset(tb_out[c], 0, bytes);
          ip[c] = tb_in[c];
          op[c] = tb_out[c];
        }
        g_orig(this_, p2, ip, nn, op, nf, flags, ctx);
        std::memcpy(&g_tnat[g_tpos], tb_out[0], bytes);
      }
      g_tpos += static_cast<size_t>(nf);
      for (uint32_t c = 0; c < n2; ++c)
        if (out[c])
          std::memset(out[c], 0, bytes);
      return;
    }
  }
  const float g0 = I->gain, dg = (gain_t - g0) / nf;
  for (uint32_t c = 0; c < n2; ++c)
  {
    if (!in[c] || !out[c])
      continue;
    if (c == 1 && same)
    {
      if (out[1] != out[0])
        std::memcpy(out[1], out[0], bytes);
      continue;
    }
    I->ch[c].set_semitones(semis);
    I->ch[c].punch = 1.f + 0.35f * tchug; // [mx5-v92 Falcao] estalo seco > 1,5 kHz pre-drop reforcado com TCHUG
    I->ch[c].set_tone(tone_of(mix_t)); // o botao MIX vira TIMBRE
    const bool tap = c == 0 && tst == 4 && g_tpos + static_cast<size_t>(nf) <= g_tnat.size();
    if (tap)
      std::memcpy(&g_tnat[g_tpos], in[0], bytes);
    I->ch[c].process(in[c], wet, nf);
    I->fx[c].hard = false;
    I->fx[c].set(tchug);
    I->fx[c].run(wet, nf);
    I->tg[c].set(tight);
    I->tg[c].run(wet, nf);
    float g = g0;
    for (int32_t i = 0; i < nf; ++i)
    {
      out[c][i] = wet[i] * g;
      g += dg;
    }
    if (tap)
    {
      std::memcpy(&g_tout[g_tpos], out[0], bytes);
      g_tpos += static_cast<size_t>(nf);
      if (g_tpos + 1024 > g_tnat.size())
        g_test.store(3);
    }
  }
  I->gain = gain_t;
  I->mix = mix_t;
  // [mx5-v92] canais acima do 2 NAO sao tocados: o Evil pode informar nch = 6 com so 2 ponteiros validos
  // (travava o app ao trocar de rig: memcpy com ponteiro lixo, achado pelo registrador de travamento em 22/11)
  g_blocks.fetch_add(1, std::memory_order_relaxed);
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
  if (std::filesystem::exists(model_dir() / "nam_drop_off.txt", ec))
  {
    nam_a2_log("drop: desligado (nam_drop_off.txt), fica o original");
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
    nam_a2_log("drop: tabela do Panner diferente do esperado (%x), fica o original", w[8]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0)
  {
    nam_a2_log("drop: mprotect falhou, fica o original");
    return;
  }
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC); // a pagina fica no segmento r-x do Evil
  test_watcher();
  nam_a2_log("drop: Drop Starcz instalado no Panner");
}
} // namespace dropt


// ---------------------------------------------------------------------------------------
// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// [mx5-v84] IR longo
#include <semaphore.h>
#include "fftconvolver/FFTConvolver.h"
#include "fftconvolver/TwoStageFFTConvolver.h"
namespace irl
{
constexpr int kR = 16384, kM = kR - 1;
constexpr const char* kIrDir = "/media/az01-internal/Evil/usb_mnt/Impulse Responses";
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
extern Fn g_orig;

struct Conv
{ // cauda curta: particao uniforme; cauda longa: dois estagios
  fftconvolver::FFTConvolver u;
  fftconvolver::TwoStageFFTConvolver t2;
  bool two = false;
  bool init(int B, const float* h, size_t n)
  {
    two = n > 16384;
    return two ? t2.init(static_cast<size_t>(B), 4096, h, n) : u.init(static_cast<size_t>(B), h, n);
  }
  void run(const float* in, float* out, int n)
  {
    if (two)
      t2.process(in, out, static_cast<size_t>(n));
    else
      u.process(in, out, static_cast<size_t>(n));
  }
};

struct Tail
{
  std::atomic<void*> key{nullptr};
  std::atomic<uint64_t> last_use{0};
  float in[2][kR], out[2][kR];
  std::atomic<uint64_t> wpos{0}, done{0}, start{0};
  std::atomic<bool> ready{false};
  std::atomic<int> nch{1};
  std::mutex mx; // thread da cauda x thread que carrega
  std::unique_ptr<Conv> cv[2];
  int B = 512, N = 2048;
  uint32_t sig = 0;
  size_t tail_len = 0;
  float zl[2][4] = {{0}}, zh[2][4] = {{0}}; // estados dos filtros (so a thread de audio)
  std::atomic<uint32_t> under{0};
  // nivel automatico: 1/raiz(energia do arquivo). Com Gain em 0 dB o bloco fica com o mesmo volume medio do som sem IR.
  std::atomic<float> norm{1.f};
  float norm_cur = 1.f; // [mx5-v92 Falcao] rampa suave de ~5 ms para nao estalar ao carregar IR
};
Tail g_tail[8]; // [mx5-v92 Falcao] 8 slots + reciclagem LRU segura com try_lock (sem aumentar BSS; trocas infinitas de rig)
uint64_t g_tail_seq = 0;
sem_t g_sem;
std::atomic<bool> g_worker_on{false};

Tail* tail_for(void* key)
{
  const uint64_t now = ++g_tail_seq;
  for (auto& t : g_tail)
    if (t.key.load(std::memory_order_relaxed) == key)
    {
      t.last_use.store(now, std::memory_order_relaxed);
      return &t;
    }
  for (auto& t : g_tail)
  {
    void* e = nullptr;
    if (t.key.compare_exchange_strong(e, key))
    {
      t.last_use.store(now, std::memory_order_relaxed);
      t.norm_cur = 1.f;
      return &t;
    }
  }
  // Pool cheio: recicla o slot menos usado cujo mutex esteja livre (nunca bloqueia a thread de audio)
  Tail* victim = nullptr;
  uint64_t best = UINT64_MAX;
  for (auto& t : g_tail)
  {
    const uint64_t u = t.last_use.load(std::memory_order_relaxed);
    if (u < best)
    {
      if (t.mx.try_lock())
      {
        if (victim) victim->mx.unlock();
        victim = &t;
        best = u;
      }
    }
  }
  if (!victim)
    return nullptr;
  victim->ready.store(false, std::memory_order_release);
  victim->sig = 0;
  victim->norm.store(1.f, std::memory_order_relaxed);
  victim->norm_cur = 1.f;
  victim->wpos.store(0, std::memory_order_relaxed);
  victim->done.store(0, std::memory_order_relaxed);
  victim->start.store(0, std::memory_order_relaxed);
  std::memset(victim->zl, 0, sizeof(victim->zl));
  std::memset(victim->zh, 0, sizeof(victim->zh));
  victim->key.store(key, std::memory_order_release);
  victim->last_use.store(now, std::memory_order_relaxed);
  victim->mx.unlock();
  return victim;
}

struct IrFile
{
  std::string path;
  int rate = 0, ch = 0, bits = 0, fmt = 0;
  long data_off = 0, frames = 0;
  long frames48 = 0; // tamanho depois de convertido para 48 kHz
  float head[128];
};
std::vector<IrFile> g_files;

bool wav_open(const std::string& path, IrFile& f, FILE*& fp)
{
  fp = std::fopen(path.c_str(), "rb");
  if (!fp)
    return false;
  uint8_t hd[12];
  if (std::fread(hd, 1, 12, fp) != 12 || std::memcmp(hd, "RIFF", 4) || std::memcmp(hd + 8, "WAVE", 4))
    return false;
  bool have_fmt = false;
  for (;;)
  {
    uint8_t ck[8];
    if (std::fread(ck, 1, 8, fp) != 8)
      return false;
    const uint32_t len = ck[4] | (ck[5] << 8) | (ck[6] << 16) | (static_cast<uint32_t>(ck[7]) << 24);
    if (!std::memcmp(ck, "fmt ", 4))
    {
      uint8_t b[40] = {0};
      const size_t want = std::min<size_t>(len, sizeof b);
      if (std::fread(b, 1, want, fp) != want)
        return false;
      f.fmt = b[0] | (b[1] << 8);
      f.ch = b[2] | (b[3] << 8);
      f.rate = b[4] | (b[5] << 8) | (b[6] << 16) | (b[7] << 24);
      f.bits = b[14] | (b[15] << 8);
      if (f.fmt == 0xfffe && want >= 26)
        f.fmt = b[24] | (b[25] << 8);
      if (len > want)
        std::fseek(fp, static_cast<long>(len - want), SEEK_CUR);
      have_fmt = true;
    }
    else if (!std::memcmp(ck, "data", 4))
    {
      if (!have_fmt || f.ch < 1 || f.ch > 8)
        return false;
      f.data_off = std::ftell(fp);
      f.frames = static_cast<long>(len / static_cast<uint32_t>(f.ch * (f.bits / 8)));
      return (f.fmt == 1 && (f.bits == 16 || f.bits == 24 || f.bits == 32)) || (f.fmt == 3 && f.bits == 32);
    }
    else
      std::fseek(fp, static_cast<long>(len + (len & 1)), SEEK_CUR);
  }
}

// le n quadros (canal 0) a partir do quadro `from`
size_t wav_read(FILE* fp, const IrFile& f, long from, float* dst, size_t n)
{
  const int bps = f.bits / 8, fr = bps * f.ch;
  std::fseek(fp, f.data_off + from * fr, SEEK_SET);
  std::vector<uint8_t> raw(static_cast<size_t>(fr) * 4096);
  size_t got = 0;
  while (got < n)
  {
    const size_t want = std::min<size_t>(4096, n - got);
    const size_t r = std::fread(raw.data(), static_cast<size_t>(fr), want, fp);
    for (size_t i = 0; i < r; ++i)
    {
      const uint8_t* q = raw.data() + i * fr;
      float v;
      if (f.fmt == 3)
        std::memcpy(&v, q, 4);
      else if (bps == 2)
        v = static_cast<int16_t>(q[0] | (q[1] << 8)) / 32768.f;
      else if (bps == 3)
        v = static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(q[0]) << 8) | (static_cast<uint32_t>(q[1]) << 16)
                                                    | (static_cast<uint32_t>(q[2]) << 24)) >> 8) / 8388608.f;
      else
        v = static_cast<float>(static_cast<int32_t>(q[0] | (q[1] << 8) | (q[2] << 16) | (static_cast<uint32_t>(q[3]) << 24))) / 2147483648.f;
      dst[got + i] = v;
    }
    got += r;
    if (r < want)
      break;
  }
  return got;
}

// le n amostras JA EM 48 kHz a partir da posicao `from` (em 48 kHz). Arquivo em outra taxa: interpolacao linear,
// exatamente como o Evil faz ao carregar (medido: amostra i = arquivo na posicao i*taxa/48000).
size_t wav_read48(FILE* fp, const IrFile& f, long from, float* dst, size_t n)
{
  if (f.rate == 48000)
    return wav_read(fp, f, from, dst, n);
  const double ratio = static_cast<double>(f.rate) / 48000.0;
  const long s0 = static_cast<long>(std::floor(from * ratio));
  const long s1 = static_cast<long>(std::floor((from + static_cast<long>(n)) * ratio)) + 2;
  std::vector<float> src(static_cast<size_t>(s1 - s0), 0.f);
  const size_t got = wav_read(fp, f, s0, src.data(), src.size());
  size_t out = 0;
  for (; out < n; ++out)
  {
    const double pos = (from + static_cast<long>(out)) * ratio - static_cast<double>(s0);
    const size_t i0 = static_cast<size_t>(pos);
    if (i0 + 1 >= got)
    {
      if (i0 < got) { dst[out] = src[i0]; ++out; }
      break;
    }
    const float fr = static_cast<float>(pos - static_cast<double>(i0));
    dst[out] = src[i0] + (src[i0 + 1] - src[i0]) * fr;
  }
  return out;
}

void index_files()
{
  g_files.clear();
  std::error_code ec;
  for (auto it = std::filesystem::recursive_directory_iterator(kIrDir, ec);
       !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
  {
    if (it.depth() > 2 || !it->is_regular_file(ec))
      continue;
    std::string ext = it->path().extension().string();
    for (auto& c : ext)
      c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext != ".wav")
      continue;
    IrFile f;
    f.path = it->path().string();
    FILE* fp = nullptr;
    if (wav_open(f.path, f, fp) && f.rate >= 8000 && f.rate <= 192000 && f.frames > 1)
    {
      f.frames48 = static_cast<long>((static_cast<double>(f.frames) - 1.0) * 48000.0 / f.rate) + 1;
      std::memset(f.head, 0, sizeof f.head);
      wav_read48(fp, f, 0, f.head, static_cast<size_t>(std::min<long>(128, f.frames48)));
      g_files.push_back(f);
    }
    if (fp)
      std::fclose(fp);
  }
  nam_a2_log("ir: %zu arquivos .wav na pasta de IRs", g_files.size());
}

bool mem_read(uintptr_t addr, void* dst, size_t n)
{ // leitura segura (o Evil pode trocar o vetor enquanto olhamos)
  static const int fd = open("/proc/self/mem", O_RDONLY);
  return fd >= 0 && pread(fd, dst, n, static_cast<off_t>(addr)) == static_cast<ssize_t>(n);
}

// confere um IRLoader: se as amostras em uso mudaram, acha o arquivo e monta a cauda
void refresh(Tail& T)
{
  void* key = T.key.load();
  if (!key)
    return;
  uint32_t vec[2];
  if (!mem_read(reinterpret_cast<uintptr_t>(key) + 0x2d8, vec, 8) || vec[1] <= vec[0])
    return;
  const int N = static_cast<int>((vec[1] - vec[0]) / 4);
  if (N != 1024 && N != 2048)
    return;
  float taps[128];
  if (!mem_read(vec[0], taps, sizeof taps))
    return;
  uint32_t sig = 2166136261u ^ static_cast<uint32_t>(N);
  for (float v : taps)
  {
    uint32_t b;
    std::memcpy(&b, &v, 4);
    sig = (sig ^ b) * 16777619u;
  }
  if (sig == T.sig)
    return;
  T.ready.store(false, std::memory_order_release);
  T.sig = sig;
  if (g_files.empty())
    index_files();
  const IrFile* hit = nullptr;
  for (int pass = 0; pass < 2 && !hit; ++pass)
  {
    for (const auto& f : g_files)
    {
      float worst = 0;
      const int cmp = static_cast<int>(std::min<long>(128, f.frames48));
      for (int k = 1; k < cmp; ++k)
        worst = std::max(worst, std::fabs(f.head[k] - taps[k]));
      if (cmp >= 16 && worst < 2e-4f)
      {
        hit = &f;
        break;
      }
    }
    if (!hit && pass == 0)
      index_files(); // a pasta pode ter mudado
  }
  if (!hit)
  {
    nam_a2_log("ir: %p usa %d amostras de um arquivo que nao achei; fica so o original", key, N);
    return;
  }
  const long total = std::min<long>(hit->frames48, 48000L * 12);
  std::vector<float> all(static_cast<size_t>(total), 0.f);
  IrFile f = *hit;
  FILE* fp = nullptr;
  size_t got_all = 0;
  if (wav_open(f.path, f, fp))
    got_all = wav_read48(fp, f, 0, all.data(), all.size());
  if (fp)
    std::fclose(fp);
  double en = 0;
  for (size_t i = 0; i < got_all; ++i)
    en += static_cast<double>(all[i]) * all[i];
  const float norm = en > 1e-12 ? std::clamp(static_cast<float>(1.0 / std::sqrt(en)), 0.02f, 8.f) : 1.f;
  T.norm.store(norm, std::memory_order_relaxed);
  if (total <= N + 32 || got_all <= static_cast<size_t>(N) + 32)
  {
    nam_a2_log("ir: %p %s cabe inteiro no original (%ld amostras); nivel automatico %+.1f dB", key, hit->path.c_str(),
               hit->frames48, 20.0 * std::log10(norm));
    return;
  }
  std::vector<float> h(all.begin() + N, all.begin() + static_cast<long>(got_all));
  const size_t got = h.size();
  // corta o silencio do fim (abaixo de -100 dB do maior valor da cauda)
  float pk = 0;
  for (size_t i = 0; i < got; ++i)
    pk = std::max(pk, std::fabs(h[i]));
  size_t len = got;
  while (len > 0 && std::fabs(h[len - 1]) < pk * 1e-5f)
    --len;
  if (len < 16 || pk <= 0)
    return;
  const int B = N == 2048 ? 512 : 256;
  std::unique_ptr<Conv> c0(new Conv), c1(new Conv);
  if (!c0->init(B, h.data(), len) || !c1->init(B, h.data(), len))
  {
    nam_a2_log("ir: falha ao montar a cauda de %s", f.path.c_str());
    return;
  }
  {
    std::lock_guard<std::mutex> lk(T.mx);
    T.cv[0] = std::move(c0);
    T.cv[1] = std::move(c1);
    T.B = B;
    T.N = N;
    T.tail_len = len;
    const uint64_t w = T.wpos.load(std::memory_order_acquire);
    const uint64_t al = (w / static_cast<uint64_t>(B)) * static_cast<uint64_t>(B);
    T.done.store(al, std::memory_order_release);
    T.start.store(al, std::memory_order_release);
  }
  T.ready.store(true, std::memory_order_release);
  nam_a2_log("ir: %p cauda longa ligada: %s (%ld amostras em 48 kHz, arquivo de %d Hz; original usa %d; cauda %zu = %.2f s; bloco %d; nivel automatico %+.1f dB)", key,
             f.path.c_str(), hit->frames48, f.rate, N, len, len / 48000.0, B, 20.0 * std::log10(norm));
}

void* worker(void*)
{
  flush_denormals_to_zero();
  static float ib[1024], ob[1024];
  for (;;)
  {
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 50000000;
    if (ts.tv_nsec >= 1000000000)
    {
      ts.tv_nsec -= 1000000000;
      ++ts.tv_sec;
    }
    sem_timedwait(&g_sem, &ts);
    for (auto& T : g_tail)
    {
      if (!T.ready.load(std::memory_order_acquire) || !T.mx.try_lock())
        continue;
      const int B = T.B, nc = T.nch.load(std::memory_order_relaxed);
      uint64_t d = T.done.load(std::memory_order_relaxed);
      while (T.wpos.load(std::memory_order_acquire) - d >= static_cast<uint64_t>(B))
      {
        for (int c = 0; c < nc && c < 2; ++c)
        {
          for (int i = 0; i < B; ++i)
            ib[i] = T.in[c][(d + static_cast<uint64_t>(i)) & kM];
          T.cv[c]->run(ib, ob, B);
          for (int i = 0; i < B; ++i)
            T.out[c][(d + static_cast<uint64_t>(i)) & kM] = ob[i];
        }
        d += static_cast<uint64_t>(B);
        T.done.store(d, std::memory_order_release);
      }
      T.mx.unlock();
    }
  }
  return nullptr;
}

void start_worker()
{
  sem_init(&g_sem, 0, 0);
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED);
  pthread_attr_setschedpolicy(&a, SCHED_FIFO);
  sched_param sp{};
  sp.sched_priority = 44; // abaixo do NAM (45) e do audio (49)
  pthread_attr_setschedparam(&a, &sp);
  cpu_set_t cs;
  CPU_ZERO(&cs);
  CPU_SET(3, &cs);
  pthread_attr_setaffinity_np(&a, sizeof(cs), &cs);
  pthread_t th;
  const bool ok = pthread_create(&th, &a, worker, nullptr) == 0;
  pthread_attr_destroy(&a);
  if (ok)
    pthread_detach(th);
  g_worker_on.store(ok);
  nam_a2_log("ir: thread da cauda %s", ok ? "ok (nucleo 3)" : "FALHOU");
}

inline float bq(const float* c, float* z, float x)
{ // c = a1, a2, b0, b1, b2 (como o Evil guarda); z = x1, x2, y1, y2
  const float y = c[2] * x + c[3] * z[0] + c[4] * z[1] - c[0] * z[2] - c[1] * z[3];
  z[1] = z[0];
  z[0] = x;
  z[3] = z[2];
  z[2] = y;
  return y;
}

// original + cauda + nivel automatico, nos buffers dados
void core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  Tail* T = (g_worker_on.load(std::memory_order_relaxed) && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0])
              ? tail_for(this_) : nullptr;
  const bool tail = T && T->ready.load(std::memory_order_acquire);
  const float norm = T ? T->norm.load(std::memory_order_relaxed) : 1.f;
  if (!T || (!tail && norm == 1.f && std::fabs(T->norm_cur - 1.f) < 1e-4f))
  {
    if (T) T->norm_cur = 1.f;
    g_orig(this_, p2, in, nch, out, nf, flags, ctx);
    return;
  }
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  const size_t bytes = static_cast<size_t>(nf) * sizeof(float);
  const bool two = nch >= 2 && in[1] && out[1] && in[1] != in[0];
  const bool st = two && std::memcmp(in[0], in[1], bytes) != 0;
  const int nc = st ? 2 : 1;
  float dryin[2][1024]; // a entrada pode ser o mesmo buffer da saida
  std::memcpy(dryin[0], in[0], bytes);
  if (st)
    std::memcpy(dryin[1], in[1], bytes);
  const uint64_t w0 = T->wpos.load(std::memory_order_relaxed);
  if (tail)
  {
    for (int c = 0; c < nc; ++c)
      for (int32_t i = 0; i < nf; ++i)
        T->in[c][(w0 + static_cast<uint64_t>(i)) & kM] = dryin[c][i];
    T->nch.store(nc, std::memory_order_relaxed);
    T->wpos.store(w0 + static_cast<uint64_t>(nf), std::memory_order_release);
    if ((w0 / static_cast<uint64_t>(T->B)) != ((w0 + static_cast<uint64_t>(nf)) / static_cast<uint64_t>(T->B)))
      sem_post(&g_sem);
  }
  g_orig(this_, p2, in, nch, out, nf, flags, ctx);
  if (m[0x2b5] != 0)
    return; // bloco desligado
  float coef[10];
  std::memcpy(coef, m + 0x304, 5 * 4);     // LoCut
  std::memcpy(coef + 5, m + 0x320, 5 * 4); // HiCut
  float g, dry, wet;
  std::memcpy(&g, m + 0x334, 4);
  std::memcpy(&dry, m + 0x338, 4);
  std::memcpy(&wet, m + 0x33c, 4);
  const float k = g * wet;
  const uint64_t done = T->done.load(std::memory_order_acquire), start = T->start.load(std::memory_order_acquire);
  const uint64_t lag = static_cast<uint64_t>(T->N) + 1; // o original atrasa 1 amostra
  bool miss = false;
  float add[1024];
  const int outs = two ? 2 : 1;
  const float norm0 = T->norm_cur;
  float norm_end = norm0;
  for (int c = 0; c < outs; ++c)
  {
    const int sc = st ? c : 0; // mono: a mesma cauda nos dois canais
    if (c == 0 || st)
      for (int32_t i = 0; i < nf; ++i)
      {
        float t = 0.f;
        if (tail)
        {
          const uint64_t n = w0 + static_cast<uint64_t>(i);
          if (n >= lag + start)
          {
            const uint64_t idx = n - lag;
            if (idx < done)
              t = T->out[sc][idx & kM];
            else
              miss = true;
          }
          t = bq(coef + 5, T->zh[sc], bq(coef, T->zl[sc], t)) * k;
        }
        add[i] = t;
      }
    float* o = out[c];
    const float* d = dryin[sc];
    float nc_s = norm0;
    if (norm == 1.f && std::fabs(norm0 - 1.f) < 1e-4f)
    {
      for (int32_t i = 0; i < nf; ++i)
        o[i] += add[i];
      nc_s = 1.f;
    }
    else
      for (int32_t i = 0; i < nf; ++i)
      { // separa o som seco (mix) do som com IR e ajusta so o som com IR com rampa suave (~5 ms)
        nc_s += 0.004f * (norm - nc_s);
        const float dp = d[i] * dry * g;
        o[i] = dp + (o[i] + add[i] - dp) * nc_s;
      }
    norm_end = nc_s;
  }
  T->norm_cur = norm_end;
  if (miss)
    T->under.fetch_add(1, std::memory_order_relaxed);
}
} // namespace irl

namespace irl
{
constexpr uintptr_t kVtable = 0x15e852c;
constexpr int kSlot = 7;
constexpr uint32_t kOrigProcess = 0x16d440;
Fn g_orig = nullptr;
std::atomic<void*> g_seen[8];
std::atomic<int> g_test{0}; // 0 parado, 1 carregado, 2 rodando, 3 terminou
std::vector<float> g_tin, g_tnat;
uint32_t g_tsel = 0; // canal gravado no autoteste (arquivo /tmp/ir_test_ch com o numero)
size_t g_tpos = 0;
std::atomic<void*> g_test_obj{nullptr};
double g_te[6] = {0, 0, 0, 0, 0, 0};
uint32_t g_tflags = 0, g_tnch = 0;

void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);
void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{ // [mx5-v10b] sem degrau ao ligar/desligar o IR
  process_core(this_, p2, in, nch, out, nf, flags, ctx);
  if (this_) bypfade::declick(this_, reinterpret_cast<const uint8_t*>(this_)[0x2b5] != 0, out, nch, nf);
}
void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  bool known = false;
  for (auto& k : g_seen)
    if (k.load(std::memory_order_relaxed) == this_) { known = true; break; }
  if (!known)
    for (auto& k : g_seen)
    {
      void* e = nullptr;
      if (k.compare_exchange_strong(e, this_)) { nam_a2_log("ir: instancia %p (canais %u, quadros %d)", this_, nch, nf); break; }
    }
  int tst = g_test.load(std::memory_order_relaxed);
  if (tst == 1 && in && out && nch >= 1 && nf > 0 && nf <= 1024)
  {
    void* e = nullptr;
    if (g_test_obj.compare_exchange_strong(e, this_)) { g_test.store(2); tst = 2; }
  }
  if (tst == 2 && g_test_obj.load() == this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024)
  {
    const size_t bytes = static_cast<size_t>(nf) * sizeof(float);
    if (g_tpos + static_cast<size_t>(nf) > g_tin.size())
    {
      nam_a2_log("ir: teste fim; canais %u, flags %x, energia por canal %.3g %.3g %.3g %.3g %.3g %.3g", g_tnch, g_tflags,
                 g_te[0], g_te[1], g_te[2], g_te[3], g_te[4], g_te[5]);
      for (auto& v : g_te) v = 0;
      g_test.store(3);
      g_test_obj.store(nullptr);
    }
    else
    {
      static float tb_in[6][1024], tb_out[6][1024];
      float* ip[6];
      float* op[6];
      const uint32_t nn = std::min<uint32_t>(nch, 6u);
      for (uint32_t c = 0; c < nn; ++c)
      {
        std::memcpy(tb_in[c], &g_tin[g_tpos], bytes);
        std::memset(tb_out[c], 0, bytes);
        ip[c] = tb_in[c];
        op[c] = tb_out[c];
      }
      core(this_, p2, ip, nn, op, nf, flags, ctx);
      g_tnch = nch; g_tflags = flags ? *flags : 0xffffffffu;
      for (uint32_t c = 0; c < nn; ++c)
        for (int32_t i = 0; i < nf; ++i)
          g_te[c] += static_cast<double>(tb_out[c][i]) * tb_out[c][i];
      // grava o canal com mais energia fora do instante do impulso (a convolucao), senao o canal 0
      std::memcpy(&g_tnat[g_tpos], tb_out[g_tsel < nn ? g_tsel : 0], bytes);
      g_tpos += static_cast<size_t>(nf);
      const uint32_t n2 = std::min<uint32_t>(nch, 2u);
      for (uint32_t c = 0; c < n2; ++c)
        if (out[c])
          std::memset(out[c], 0, bytes);
      return;
    }
  }
  if (tst == 4 && in && out && in[0] && out[0] && nf > 0 && nf <= 1024 && g_tpos + static_cast<size_t>(nf) <= g_tin.size())
  { // escuta: entrada e saida reais do bloco
    void* e = nullptr;
    g_test_obj.compare_exchange_strong(e, this_);
    if (g_test_obj.load() == this_)
    {
      const size_t bytes = static_cast<size_t>(nf) * sizeof(float);
      std::memcpy(&g_tin[g_tpos], in[0], bytes);
      core(this_, p2, in, nch, out, nf, flags, ctx);
      std::memcpy(&g_tnat[g_tpos], out[0], bytes);
      g_tpos += static_cast<size_t>(nf);
      if (g_tpos + 1024 > g_tin.size())
      {
        g_test.store(5);
        g_test_obj.store(nullptr);
      }
      return;
    }
  }
  core(this_, p2, in, nch, out, nf, flags, ctx);
}

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      sleep(1);
      if (access("/tmp/ir_original", F_OK) == 0)
      { // comparacao A/B: desliga a cauda sem reiniciar
        for (auto& T : g_tail)
        {
          T.ready.store(false);
          T.norm.store(1.f);
          T.sig = 0;
        }
      }
      else
        for (auto& T : g_tail)
          refresh(T);
      static uint32_t last_under = 0;
      uint32_t u = 0;
      for (auto& T : g_tail)
        u += T.under.load();
      if (u != last_under)
      {
        nam_a2_log("ir: cauda atrasada em %u blocos (total)", u);
        last_under = u;
      }
      if (g_test.load() == 0 && access("/tmp/ir_test_in.f32", R_OK) == 0)
      {
        if (FILE* f = std::fopen("/tmp/ir_test_in.f32", "rb"))
        {
          std::fseek(f, 0, SEEK_END);
          const long n = std::ftell(f) / 4;
          std::fseek(f, 0, SEEK_SET);
          if (n > 0 && n < 48000 * 60)
          {
            g_tin.assign(static_cast<size_t>(n), 0.f);
            g_tnat.assign(static_cast<size_t>(n), 0.f);
            if (std::fread(g_tin.data(), 4, static_cast<size_t>(n), f) == static_cast<size_t>(n))
            {
              g_tpos = 0;
              g_test.store(1);
            }
          }
          std::fclose(f);
        }
        g_tsel = 0;
        if (FILE* fc = std::fopen("/tmp/ir_test_ch", "r"))
        {
          unsigned v = 0;
          if (std::fscanf(fc, "%u", &v) == 1 && v < 6) g_tsel = v;
          std::fclose(fc);
        }
        std::remove("/tmp/ir_test_in.f32");
      }
      else if (g_test.load() == 0 && access("/tmp/ir_tap", F_OK) == 0)
      {
        std::remove("/tmp/ir_tap");
        g_tin.assign(48000 * 6, 0.f);
        g_tnat.assign(48000 * 6, 0.f);
        g_tpos = 0;
        g_test.store(4);
      }
      else if (g_test.load() == 5)
      {
        if (FILE* f = std::fopen("/tmp/ir_tap_in.f32", "wb")) { std::fwrite(g_tin.data(), 4, g_tin.size(), f); std::fclose(f); }
        if (FILE* f = std::fopen("/tmp/ir_tap_out.tmp", "wb")) { std::fwrite(g_tnat.data(), 4, g_tnat.size(), f); std::fclose(f); std::rename("/tmp/ir_tap_out.tmp", "/tmp/ir_tap_out.f32"); }
        g_test.store(0);
      }
      else if (g_test.load() == 3)
      {
        if (FILE* f = std::fopen("/tmp/ir_test_nat.tmp", "wb"))
        {
          std::fwrite(g_tnat.data(), 4, g_tnat.size(), f);
          std::fclose(f);
          std::rename("/tmp/ir_test_nat.tmp", "/tmp/ir_test_nat.f32");
        }
        g_test.store(0);
      }
    }
  });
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
  if (std::filesystem::exists(model_dir() / "nam_ir_off.txt", ec))
  {
    nam_a2_log("ir: desligado (nam_ir_off.txt), fica o original");
    return;
  }
  uint32_t w[16] = {0};
  const int fd = open("/proc/self/mem", O_RDONLY);
  if (fd < 0)
    return;
  const ssize_t r = pread(fd, w, sizeof w, static_cast<off_t>(kVtable));
  close(fd);
  if (r != static_cast<ssize_t>(sizeof w) || w[kSlot] != kOrigProcess || w[2] != 0x6e218 || w[13] != 0x44073c)
  {
    nam_a2_log("ir: tabela do IRLoader diferente do esperado (%x), fica o original", w[kSlot]);
    return;
  }
  const long pg = sysconf(_SC_PAGESIZE);
  void* page = reinterpret_cast<void*>(kVtable & ~static_cast<uintptr_t>(pg - 1));
  if (mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_WRITE) != 0)
  {
    nam_a2_log("ir: mprotect falhou, fica o original");
    return;
  }
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[kSlot]));
  reinterpret_cast<uint32_t*>(kVtable)[kSlot] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  start_worker();
  watcher();
  nam_a2_log("ir: desvio do IRLoader instalado");
}
} // namespace irl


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

void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);
void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{ // [mx5-v10b] rampa ao ligar/desligar
  bypfade::run(this_, in, nch, out, nf, [&] { process_core(this_, p2, in, nch, out, nf, flags, ctx); });
}
void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (!I || bypfade::byp(this_) || g_use_orig.load(std::memory_order_relaxed))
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


// ---------------------------------------------------------------------------------------
// [mx5-v92] Pagina 4 do Global Settings: memoria, lixeira, CPU, temperatura, NAM, IR, volume igual
#include <sys/statvfs.h>
#include <dirent.h>
#include <map>
#include <set>
#include <vector>
namespace painel
{
constexpr const char* kUsb = "/media/az01-internal/Evil/usb_mnt";
constexpr const char* kLoudCfg = "/media/az01-internal/Evil/mx5mod_loud";
constexpr const char* kReq = "/tmp/mx5p4_req";
constexpr const char* kOut = "/tmp/mx5p4.txt";
constexpr const char* kLang = "/media/az01-internal/Evil/mx5mod_lang";          // idioma escolhido (vale na proxima partida)
constexpr const char* kLangOn = "/tmp/mx5_lang_ativo";                          // idioma montado pelo nam-sync nesta partida
constexpr const char* kLangTry = "/media/az01-internal/Evil/lang/tentativas";   // partidas sem confirmar (nam-sync)
const char* const kTrash[] = {"$RECYCLE.BIN", ".Trashes", ".Trash-1000", ".Trash-0"};

std::string ler(const char* p, size_t mx = 4096)
{
  std::string r;
  if (FILE* f = std::fopen(p, "r"))
  {
    r.resize(mx);
    r.resize(std::fread(&r[0], 1, mx, f));
    std::fclose(f);
  }
  return r;
}

uint64_t soma(const std::filesystem::path& d, int& nf, const char* ext = nullptr)
{
  uint64_t t = 0;
  std::error_code ec;
  if (!std::filesystem::exists(d, ec))
    return 0;
  for (auto it = std::filesystem::recursive_directory_iterator(d, std::filesystem::directory_options::skip_permission_denied, ec);
       !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
  {
    if (!it->is_regular_file(ec) || it->path().filename() == "desktop.ini")
      continue;
    if (ext)
    {
      std::string e = it->path().extension().string();
      std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return std::tolower(c); });
      if (e != ext)
        continue;
    }
    ++nf;
    t += it->file_size(ec);
  }
  return t;
}

// pen drive aberto no PC (ou desmontado): nao mexer nos arquivos
bool exportado()
{
  std::ifstream m("/proc/mounts");
  std::string l;
  bool montado = false;
  while (std::getline(m, l))
    if (l.find(std::string(" ") + kUsb + " ") != std::string::npos)
      montado = true;
  if (!montado)
    return true;
  std::error_code ec;
  for (auto& g : std::filesystem::directory_iterator("/sys/kernel/config/usb_gadget", ec))
  {
    std::error_code e2;
    for (auto& fn : std::filesystem::directory_iterator(g.path() / "functions", e2))
      if (fn.path().filename().string().rfind("mass_storage", 0) == 0)
        return true;
  }
  return false;
}

std::string zona_cpu()
{
  for (int z = 0; z < 6; ++z)
  {
    char p[96];
    std::snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/type", z);
    if (ler(p).rfind("cpu-thermal", 0) == 0)
    {
      std::snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/temp", z);
      return p;
    }
  }
  return "/sys/class/thermal/thermal_zone1/temp";
}

void* laco(void*)
{
  setpriority(PRIO_PROCESS, 0, 19);
  cpu_set_t cs;
  CPU_ZERO(&cs);
  CPU_SET(3, &cs);
  sched_setaffinity(0, sizeof cs, &cs);
  std::error_code ec;
  g_loud_on.store(std::filesystem::exists(kLoudCfg, ec));
  const std::string tz = zona_cpu();
  std::string ult;
  timespec t0{};
  clock_gettime(CLOCK_MONOTONIC, &t0);
  double visto = -100, ultimo_dado = -100, ultima_conta = -100;
  bool ultimo_expo = false, lang_ok = false;
  unsigned long long pa[5][2] = {};
  float suave[5] = {0, 0, 0, 0, 0}; // CPU por nucleo suavizada (~1 s)
  // os nucleos do audio ficam isolados (sem tick): o /proc/stat nao conta o tempo deles. Conta tambem pelas
  // threads do proprio Evil (tempo de cada uma no nucleo em que esta) e usa o maior dos dois.
  std::map<long, unsigned long long> th_prev;
  double t_prev = -1;
  unsigned seq = 0;
  std::string msg = "";
  uint64_t lix = 0, irb = 0;
  int lixn = 0, irn = 0, irf = 0;
  for (;;)
  {
    usleep(250000);
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    const double agora = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) * 1e-9;
    const std::string rq = ler(kReq, 64);
    bool forcar = false;
    if (!rq.empty() && rq != ult)
    {
      ult = rq;
      if (agora - visto > 3.0) // pagina acabou de abrir: conta lixeira e IRs uma vez
        forcar = true;
      visto = agora;
      const size_t sp = rq.find(' ');
      std::string cmd = sp == std::string::npos ? "" : rq.substr(sp + 1);
      while (!cmd.empty() && (cmd.back() == '\n' || cmd.back() == ' '))
        cmd.pop_back();
      if (cmd == "trash")
      {
        if (exportado())
          msg = "usb";
        else
        {
          int n = 0;
          for (const char* d : kTrash)
          {
            const auto dir = std::filesystem::path(kUsb) / d;
            if (!std::filesystem::exists(dir, ec))
              continue;
            for (auto& e : std::filesystem::directory_iterator(dir, ec))
            {
              const std::string nm = e.path().filename().string();
              if (nm == "desktop.ini") // a pasta da lixeira do Windows continua existindo
                continue;
              std::error_code e2;
              n += static_cast<int>(std::filesystem::remove_all(e.path(), e2));
            }
          }
          sync();
          msg = "emptied:" + std::to_string(n); // a tela monta o texto (traduzivel)
          nam_a2_log("painel: lixeira esvaziada, %d itens", n);
        }
        forcar = true;
      }
      else if (cmd == "lang_pt" || cmd == "lang_en" || cmd == "lang_es" || cmd == "lang_fr")
      {
        if (FILE* f = std::fopen(kLang, "w"))
        {
          std::fputs(cmd.c_str() + 5, f);
          std::fclose(f);
        }
        sync();
        forcar = true;
      }
      else if (cmd == "loud1" || cmd == "loud0")
      {
        const bool on = cmd == "loud1";
        if (on)
        {
          if (FILE* f = std::fopen(kLoudCfg, "w"))
            std::fclose(f);
        }
        else
          std::filesystem::remove(kLoudCfg, ec);
        sync();
        g_loud_on.store(on);
        forcar = true;
      }
    }
    {
      // [mx5-v92e] linha curta de status real do NAM A2 Pro (gravada so quando muda)
      static std::string ult_nam_st;
      char stbuf[160];
      const bool pr = g_models_ready.load(std::memory_order_acquire);
      static int s_last_cnt = -1;
      if (pr)
      {
        const int cur_cnt = static_cast<int>(g_cached_models.size());
        if (cur_cnt != s_last_cnt)
        {
          if (std::FILE* cf = std::fopen("/tmp/mx5_nam_cnt.tmp", "w"))
          {
            std::fprintf(cf, "%d\n", cur_cnt);
            std::fclose(cf);
            std::rename("/tmp/mx5_nam_cnt.tmp", "/tmp/mx5_nam_cnt");
          }
          s_last_cnt = cur_cnt;
        }
      }
      const int act = g_dbg_act.load(std::memory_order_relaxed);
      const int md = g_dbg_mode.load(std::memory_order_relaxed);
      const bool mn = g_dbg_mono.load(std::memory_order_relaxed) != 0;
      static bool s_a2b_logged = false;
      const bool a2b_en = (::access("/tmp/nam_a2b_off", F_OK) != 0);
      g_a2b_on.store(a2b_en, std::memory_order_relaxed);
      const bool dc_en = (::access("/tmp/nam_dc_on", F_OK) == 0);
      g_dc_on.store(dc_en, std::memory_order_relaxed);
      if (!s_a2b_logged)
      {
        s_a2b_logged = true;
        std::fprintf(stderr, "[nam_a2b] NAM A2b pronto (headroom +-16.0, loud +-12dB, cal=/tmp/nam_cal_dbu, dc5Hz=/tmp/nam_dc_on, A/B=/tmp/nam_a2b_off)\n");
      }
      bool cal_en = false;
      if (std::FILE* cf = std::fopen("/tmp/nam_cal_dbu", "r"))
      {
        float v = 12.0f;
        if (std::fscanf(cf, "%f", &v) == 1 && pro::f32_finite(v) && v >= -30.f && v <= 30.f)
        {
          g_cal_dbu_ref.store(v, std::memory_order_relaxed);
          cal_en = true;
        }
        std::fclose(cf);
      }
      g_cal_dbu_en.store(cal_en, std::memory_order_relaxed);
      const char* mstr = a2b_en
          ? (md == 0 ? "A2b LITE" : md == 1 ? "A2b FULL" : "A2b AUTO")
          : (md == 0 ? "A2 LITE" : md == 1 ? "A2 FULL" : "A2 AUTO");
      if (!pr)
        std::snprintf(stbuf, sizeof stbuf, "NAM LOADING...");
      else if (act < 0 || act >= static_cast<int>(g_cached_models.size()))
        std::snprintf(stbuf, sizeof stbuf, "%s | 48k | EMPTY SLOT", mstr);
      else
      {
        const auto& cm = g_cached_models[static_cast<size_t>(act)];
        std::string nm_s = cm.display_name;
        if (nm_s.size() > 4 && nm_s.substr(nm_s.size() - 4) == ".nam")
          nm_s.resize(nm_s.size() - 4);
        if (nm_s.size() > 44)
          nm_s = nm_s.substr(0, 43) + "~";
        char meta[80];
        int mp = std::snprintf(meta, sizeof meta, "%s | 48k | %s", mstr, mn ? "MONO" : "2CH");
        if (cm.cab_tag == 2 && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | CAB");
        else if (cm.cab_tag == 1 && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | AMP ONLY");
        auto f_ok = [](float x, float lo, float hi) -> bool {
          uint32_t u = 0;
          std::memcpy(&u, &x, sizeof u);
          return ((u & 0x7f800000u) != 0x7f800000u) && (x >= lo) && (x <= hi);
        };
        if (f_ok(cm.in_dbu, -60.f, 60.f) && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), cal_en ? " | CAL %.0fdBu" : " | %.0fdBu", cm.in_dbu);
        if (f_ok(cm.loud, -120.f, 40.f) && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | %.1fdB", cm.loud);
        std::snprintf(stbuf, sizeof stbuf, "%s\n%s", meta, nm_s.c_str());
      }
      std::string cur_st(stbuf);
      if (cur_st != ult_nam_st)
      {
        if (FILE* sf = std::fopen("/tmp/mx5_nam.tmp", "w"))
        {
          std::fputs(cur_st.c_str(), sf);
          std::fclose(sf);
          std::rename("/tmp/mx5_nam.tmp", "/tmp/mx5_nam.txt");
          ult_nam_st = std::move(cur_st);
        }
      }
    }
    if (!lang_ok && agora > 60.0) // Evil rodando ha 1 min: o idioma montado nesta partida esta confirmado
    {
      lang_ok = true;
      std::filesystem::remove(kLangTry, ec);
    }
    if (agora - visto > 3.0 || (!forcar && agora - ultimo_dado < 0.45)) // pagina aberta: 2 leituras por segundo
      continue;
    ultimo_dado = agora;
    // CPU por nucleo (desde a ultima leitura)
    int pc[5] = {0, 0, 0, 0, 0};
    {
      std::ifstream st("/proc/stat");
      std::string l;
      while (std::getline(st, l) && l.rfind("cpu", 0) == 0)
      {
        int k = 0;
        if (l[3] == ' ')
          k = 4;
        else
          k = l[3] - '0';
        if (k < 0 || k > 4)
          continue;
        unsigned long long v[8] = {};
        std::sscanf(l.c_str() + 4, "%llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
        unsigned long long tot = 0;
        for (auto x : v)
          tot += x;
        const unsigned long long ociosa = v[3] + v[4];
        const unsigned long long dt = tot - pa[k][0], di = ociosa - pa[k][1];
        const float nv = pa[k][0] && dt ? static_cast<float>(100.0 * (dt - di) / dt) : 0.f;
        suave[k] += (nv - suave[k]) * 0.4f;
        pc[k] = static_cast<int>(suave[k] + 0.5f);
        pa[k][0] = tot;
        pa[k][1] = ociosa;
      }
    }
    {
      unsigned long long por_nucleo[4] = {0, 0, 0, 0};
      std::map<long, unsigned long long> th_now;
      std::error_code e3;
      for (auto& t : std::filesystem::directory_iterator("/proc/self/task", e3))
      {
        const std::string st = ler((t.path() / "stat").c_str(), 512);
        const size_t q = st.rfind(')');
        if (q == std::string::npos)
          continue;
        // campos depois do ")": 3 estado ... 14 utime 15 stime ... 39 processador
        std::vector<std::string> f;
        size_t a = q + 2;
        while (a < st.size())
        {
          size_t b = st.find(' ', a);
          if (b == std::string::npos) b = st.size();
          f.push_back(st.substr(a, b - a));
          a = b + 1;
        }
        if (f.size() < 37)
          continue;
        const unsigned long long tt = std::strtoull(f[11].c_str(), nullptr, 10) + std::strtoull(f[12].c_str(), nullptr, 10);
        const int cpu = std::atoi(f[36].c_str());
        const long tid = std::atol(t.path().filename().c_str());
        th_now[tid] = tt;
        auto it = th_prev.find(tid);
        if (it != th_prev.end() && cpu >= 0 && cpu < 4 && tt >= it->second)
          por_nucleo[cpu] += tt - it->second;
      }
      const double dts = t_prev < 0 ? 0 : agora - t_prev;
      t_prev = agora;
      th_prev.swap(th_now);
      const double hz = static_cast<double>(sysconf(_SC_CLK_TCK));
      int soma = 0;
      for (int k = 0; k < 4; ++k)
      {
        if (dts > 0.1)
        {
          const float ev = static_cast<float>(std::min(100.0, 100.0 * por_nucleo[k] / hz / dts));
          if (ev > static_cast<float>(pc[k])) // o maior dos dois (o /proc/stat conta tambem os outros processos)
          {
            suave[k] += (ev - suave[k]) * 0.4f;
            pc[k] = static_cast<int>(suave[k] + 0.5f);
          }
        }
        soma += pc[k];
      }
      pc[4] = (soma + 2) / 4;
    }
    const int temp = std::atoi(ler(tz.c_str(), 32).c_str());
    const int mv = std::atoi(ler("/sys/class/power_supply/az01-ac-power/voltage_now", 32).c_str()) / 1000; // fonte de entrada (uV -> mV)
    struct statvfs sv{};
    const bool usb_ok = statvfs(kUsb, &sv) == 0;
    const double tot_mb = usb_ok ? double(sv.f_blocks) * sv.f_frsize / 1048576.0 : 0;
    const double livre_mb = usb_ok ? double(sv.f_bavail) * sv.f_frsize / 1048576.0 : 0;
    const bool expo = exportado();
    const bool expo_antes = ultimo_expo;
    ultimo_expo = expo;
    if (!expo && (forcar || expo_antes || agora - ultima_conta > 5.0)) // contagens: ao abrir, apos comando, ao fechar o pen drive e a cada 5 s com a pagina aberta
    {
      ultima_conta = agora;
      lix = 0;
      lixn = 0;
      for (const char* d : kTrash)
        lix += soma(std::filesystem::path(kUsb) / d, lixn);
      irn = 0;
      irb = soma(std::filesystem::path(kUsb) / "Impulse Responses", irn, ".wav");
      { // IRs usados em rigs salvos e que nao existem mais (lista feita pelo nam-sync)
        std::ifstream f("/tmp/mx5_ir_faltando");
        std::set<std::string> u;
        std::string l;
        while (std::getline(f, l))
          if (!l.empty()) u.insert(l.substr(0, l.find('	')));
        irf = static_cast<int>(u.size());
      }
    }
    (void)irb;
    double up = 0;
    std::sscanf(ler("/proc/uptime", 64).c_str(), "%lf", &up);
    const bool prontos = g_models_ready.load(std::memory_order_acquire);
    const int nm = prontos ? static_cast<int>(g_cached_models.size()) : -1;
    int nl = 0;
    if (prontos)
      for (const auto& c : g_cached_models)
        nl += std::isfinite(c.loud) ? 1 : 0;
    std::string lg = ler(kLang, 8), lgon = ler(kLangOn, 8);
    while (!lg.empty() && std::isspace(static_cast<unsigned char>(lg.back()))) lg.pop_back();
    while (!lgon.empty() && std::isspace(static_cast<unsigned char>(lgon.back()))) lgon.pop_back();
    auto valida = [](std::string& x) { if (x != "pt" && x != "es" && x != "fr") x = "en"; };
    valida(lg);
    valida(lgon);
    char o[1280];
    std::snprintf(o, sizeof o,
                  "seq=%u\ncpu=%d\nc0=%d\nc1=%d\nc2=%d\nc3=%d\ntemp=%.1f\nmem_tot=%.0f\nmem_livre=%.0f\nlix=%.1f\nlixn=%d\nusb=%d\n"
                  "nam=%d\nres=%d\nnam_loud=%d\nir=%d\nirf=%d\nup=%.0f\nloud=%d\nvolt=%.2f\nlang=%s\nlang_on=%s\nver=MX5 VENENO v9.2\nmsg=%s\n",
                  ++seq, pc[4], pc[0], pc[1], pc[2], pc[3], temp / 1000.0, tot_mb, livre_mb, lix / 1048576.0, lixn, expo ? 1 : 0,
                  nm, g_pool_ready_count.load(std::memory_order_relaxed), nl, irn, irf, up, g_loud_on.load() ? 1 : 0, mv / 1000.0, lg.c_str(), lgon.c_str(), msg.c_str());
    if (FILE* f = std::fopen("/tmp/mx5p4.tmp", "w"))
    {
      std::fputs(o, f);
      std::fclose(f);
      std::rename("/tmp/mx5p4.tmp", kOut);
    }
  }
  return nullptr;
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
  g_loud_on.store(std::filesystem::exists(kLoudCfg, ec));
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setstacksize(&a, 256 * 1024);
  pthread_t th;
  const bool ok = pthread_create(&th, &a, laco, nullptr) == 0;
  pthread_attr_destroy(&a);
  if (ok)
    pthread_detach(th);
  nam_a2_log("painel: thread da pagina 4 %s", ok ? "ok" : "FALHOU");
}
} // namespace painel


// ---------------------------------------------------------------------------------------
// [mx5-v92] Estabilizador de USB Audio (GOT.PLT hook + micro-resampler linear S24_3LE)
#include <dlfcn.h>
#include <sys/mman.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <unistd.h>

namespace usbfix
{
using pcm_t = void*;
using sw_params_t = void*;
using sframes_t = long;
using uframes_t = unsigned long;

using fn_open_t = int (*)(pcm_t*, const char*, int, int);
using fn_close_t = int (*)(pcm_t);
using fn_start_th_t = int (*)(pcm_t, sw_params_t, uframes_t);
using fn_writei_t = sframes_t (*)(pcm_t, const void*, uframes_t);
using fn_forward_t = sframes_t (*)(pcm_t, uframes_t);
using fn_avail_t = sframes_t (*)(pcm_t);
using fn_f2b_t = long (*)(pcm_t, sframes_t);

static fn_open_t real_open = nullptr;
static fn_close_t real_close = nullptr;
static fn_start_th_t real_start_th = nullptr;
static fn_writei_t real_writei = nullptr;
static fn_forward_t real_forward = nullptr;
static fn_avail_t real_avail = nullptr;
static fn_f2b_t real_f2b = nullptr;

static std::atomic<pcm_t> g_usb_play{nullptr};
static std::atomic<int> g_bpf{0};
static std::atomic<bool> g_off{false};
static std::atomic<uint32_t> g_add{0}, g_drop{0}, g_fwd{0}, g_calls{0};
static std::atomic<long> g_last_avail{0};
static int32_t g_last_s24[4] = {0, 0, 0, 0};

static inline int32_t read_s24(const uint8_t* p)
{
  int32_t v = static_cast<int32_t>(p[0]) |
              (static_cast<int32_t>(p[1]) << 8) |
              (static_cast<int32_t>(p[2]) << 16);
  if (v & 0x800000) v |= static_cast<int32_t>(0xFF000000);
  return v;
}

static inline void write_s24(uint8_t* p, int32_t v)
{
  if (v > 8388607) v = 8388607;
  else if (v < -8388608) v = -8388608;
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
}

// Reamostragem linear suave de in_n -> out_n quadros em S24_3LE 4 canais (12 B/quadro).
// Usa g_last_s24[] como amostra anterior (indice -1) para continuidade perfeita entre blocos!
static void resample_s24_4ch(const uint8_t* in, uframes_t in_n, uint8_t* out, uframes_t out_n)
{
  // Mapeia k = 0..out_n-1 -> pos = (k + 1) * in_n / out_n - 1  em [-1 .. in_n-1]
  // Assim o ultimo quadro out[out_n-1] coincide exatamente com in[in_n-1]!
  const double step = static_cast<double>(in_n) / static_cast<double>(out_n);
  for (uframes_t k = 0; k < out_n; ++k)
  {
    const double pos = (static_cast<double>(k) + 1.0) * step - 1.0;
    const int i0 = (pos < 0.0) ? -1 : static_cast<int>(pos);
    const int i1 = (i0 + 1 < static_cast<int>(in_n)) ? (i0 + 1) : static_cast<int>(in_n) - 1;
    const double frac = pos - static_cast<double>(i0);
    const int32_t f16 = static_cast<int32_t>(frac * 65536.0);
    uint8_t* dst = out + k * 12;
    for (int ch = 0; ch < 4; ++ch)
    {
      const int32_t s0 = (i0 < 0) ? g_last_s24[ch] : read_s24(in + i0 * 12 + ch * 3);
      const int32_t s1 = read_s24(in + i1 * 12 + ch * 3);
      const int64_t diff = static_cast<int64_t>(s1) - static_cast<int64_t>(s0);
      const int32_t val = s0 + static_cast<int32_t>((diff * f16) >> 16);
      write_s24(dst + ch * 3, val);
    }
  }
  const uint8_t* last = in + (in_n - 1) * 12;
  for (int ch = 0; ch < 4; ++ch)
    g_last_s24[ch] = read_s24(last + ch * 3);
}

static bool is_uac2_name(const char* name)
{
  if (!name) return false;
  return std::strstr(name, "UAC2") != nullptr ||
         std::strstr(name, "uac2") != nullptr ||
         std::strstr(name, "hw:2") != nullptr ||
         std::strstr(name, ":2,") != nullptr;
}

static void log_line(const char* msg)
{
  FILE* f = std::fopen("/tmp/usbfix.log", "a");
  if (f) { std::fputs(msg, f); std::fclose(f); }
}

static int hook_open(pcm_t* pcmp, const char* name, int stream, int mode)
{
  const int rc = real_open(pcmp, name, stream, mode);
  if (rc == 0 && pcmp && *pcmp && stream == 0 && is_uac2_name(name))
  {
    const bool off = (access("/tmp/usb_fix_off", F_OK) == 0);
    g_off.store(off, std::memory_order_relaxed);
    g_bpf.store(0, std::memory_order_relaxed);
    g_add.store(0, std::memory_order_relaxed);
    g_drop.store(0, std::memory_order_relaxed);
    g_fwd.store(0, std::memory_order_relaxed);
    g_calls.store(0, std::memory_order_relaxed);
    for (int ch = 0; ch < 4; ++ch) g_last_s24[ch] = 0;
    g_usb_play.store(*pcmp, std::memory_order_release);
    char b[160];
    std::snprintf(b, sizeof b, "open name=%s stream=%d pcm=%p off=%d (linear-s24)\n", name ? name : "?", stream, *pcmp, off ? 1 : 0);
    log_line(b);
  }
  return rc;
}

static int hook_close(pcm_t pcm)
{
  if (pcm && pcm == g_usb_play.load(std::memory_order_acquire))
  {
    char b[160];
    std::snprintf(b, sizeof b, "close pcm=%p calls=%u add=%u drop=%u fwd=%u last_avail=%ld\n",
                  pcm, g_calls.load(), g_add.load(), g_drop.load(), g_fwd.load(), g_last_avail.load());
    log_line(b);
    g_usb_play.store(nullptr, std::memory_order_release);
    g_bpf.store(0, std::memory_order_relaxed);
  }
  return real_close(pcm);
}

static int hook_start_th(pcm_t pcm, sw_params_t params, uframes_t val)
{
  if (pcm && pcm == g_usb_play.load(std::memory_order_acquire) &&
      !g_off.load(std::memory_order_relaxed) && val > 0 && val < 384)
  {
    val = 384; // 3 periodos = 384 quadros (centro do buffer de 768)
  }
  return real_start_th(pcm, params, val);
}

static sframes_t hook_writei(pcm_t pcm, const void* buffer, uframes_t size)
{
  if (!pcm || pcm != g_usb_play.load(std::memory_order_acquire) ||
      g_off.load(std::memory_order_relaxed) || !buffer || size < 16 || size > 256)
  {
    return real_writei(pcm, buffer, size);
  }

  int bpf = g_bpf.load(std::memory_order_relaxed);
  if (bpf <= 0 && real_f2b)
  {
    const long b = real_f2b(pcm, 1);
    if (b >= 4 && b <= 32)
    {
      bpf = static_cast<int>(b);
      g_bpf.store(bpf, std::memory_order_relaxed);
    }
  }
  if (bpf <= 0 || !real_avail)
    return real_writei(pcm, buffer, size);

  const long avail = real_avail(pcm);
  g_last_avail.store(avail, std::memory_order_relaxed);
  g_calls.fetch_add(1, std::memory_order_relaxed);

  const uint8_t* in = static_cast<const uint8_t*>(buffer);

  // Mantem avail centralizado (~384 antes do writei -> 256..384 preenchidos),
  // garantindo 240+ quadros (5 ms) de folga abaixo do gatilho 640 do Evil!
  uframes_t out_n = size;
  if (avail > 520 && avail < 700)
    out_n = size + 4;      // recuperacao rapida suave de stall do Windows (4x mais rapido)
  else if (avail > 420 && avail < 700)
    out_n = size + 1;      // absorve drift continuo (-48 frames/s do WDM/WaveLink) sem degrau
  else if (avail >= 0 && avail < 220)
    out_n = size - 1;      // evita encher demais se PC consumir mais devagar

  if (out_n != size && bpf == 12)
  {
    uint8_t tmp[(256 + 8) * 12];
    resample_s24_4ch(in, size, tmp, out_n);
    const long r = real_writei(pcm, tmp, out_n);
    if (r == static_cast<long>(out_n))
    {
      if (out_n > size) g_add.fetch_add(static_cast<uint32_t>(out_n - size), std::memory_order_relaxed);
      else g_drop.fetch_add(static_cast<uint32_t>(size - out_n), std::memory_order_relaxed);
      return static_cast<long>(size);
    }
    return r;
  }

  // Sem reamostragem: apenas atualiza g_last_s24 para continuidade do proximo bloco
  if (bpf == 12)
  {
    const uint8_t* last = in + (size - 1) * 12;
    for (int ch = 0; ch < 4; ++ch)
      g_last_s24[ch] = read_s24(last + ch * 3);
  }
  return real_writei(pcm, buffer, size);
}

static sframes_t hook_forward(pcm_t pcm, uframes_t frames)
{
  if (!pcm || pcm != g_usb_play.load(std::memory_order_acquire) ||
      g_off.load(std::memory_order_relaxed))
  {
    return real_forward(pcm, frames);
  }
  // Emergencia (stall extremo > 6 ms no PC): fade suave do ultimo valor ate zero (sem pico!)
  uint8_t buf[256 * 12];
  const int bpf = g_bpf.load(std::memory_order_relaxed);
  uframes_t left = frames;
  uframes_t done = 0;
  bool first = true;
  while (left > 0)
  {
    const uframes_t chunk = left > 256 ? 256 : left;
    std::memset(buf, 0, chunk * (bpf == 12 ? 12u : 12u));
    if (first && bpf == 12)
    {
      const uframes_t fn = chunk < 16 ? chunk : 16;
      for (uframes_t k = 0; k < fn; ++k)
      {
        const int32_t w = static_cast<int32_t>(fn - 1 - k);
        for (int ch = 0; ch < 4; ++ch)
          write_s24(buf + k * 12 + ch * 3, static_cast<int32_t>((static_cast<int64_t>(g_last_s24[ch]) * w) / static_cast<int32_t>(fn)));
      }
      for (int ch = 0; ch < 4; ++ch) g_last_s24[ch] = 0;
      first = false;
    }
    const long r = real_writei(pcm, buf, chunk);
    if (r <= 0) break;
    done += static_cast<uframes_t>(r);
    left -= static_cast<uframes_t>(r);
  }
  g_fwd.fetch_add(1, std::memory_order_relaxed);
  return static_cast<long>(done > 0 ? done : frames);
}

static bool patch_got(uintptr_t addr, void* fn)
{
  const uintptr_t pg = addr & ~uintptr_t(4095);
  mprotect(reinterpret_cast<void*>(pg), 4096, PROT_READ | PROT_WRITE);
  *reinterpret_cast<void**>(addr) = fn;
  return true;
}

__attribute__((constructor))
static void init_usbfix_got()
{
  if (!std::getenv("NAM_HOOK_SLOT_GONK_ADDR"))
    return;
  void* lib = dlopen("libasound.so.2", RTLD_LAZY | RTLD_NOLOAD);
  if (!lib) lib = RTLD_DEFAULT;
  real_open = reinterpret_cast<fn_open_t>(dlsym(lib, "snd_pcm_open"));
  real_close = reinterpret_cast<fn_close_t>(dlsym(lib, "snd_pcm_close"));
  real_start_th = reinterpret_cast<fn_start_th_t>(dlsym(lib, "snd_pcm_sw_params_set_start_threshold"));
  real_writei = reinterpret_cast<fn_writei_t>(dlsym(lib, "snd_pcm_writei"));
  real_forward = reinterpret_cast<fn_forward_t>(dlsym(lib, "snd_pcm_forward"));
  real_avail = reinterpret_cast<fn_avail_t>(dlsym(lib, "snd_pcm_avail"));
  real_f2b = reinterpret_cast<fn_f2b_t>(dlsym(lib, "snd_pcm_frames_to_bytes"));
  if (!real_open || !real_close || !real_start_th || !real_writei || !real_forward)
  {
    log_line("init_usbfix_got: missing libasound syms\n");
    return;
  }
  patch_got(0x031926ac, reinterpret_cast<void*>(&hook_open));
  patch_got(0x03192640, reinterpret_cast<void*>(&hook_close));
  patch_got(0x031926f4, reinterpret_cast<void*>(&hook_start_th));
  patch_got(0x03192654, reinterpret_cast<void*>(&hook_writei));
  patch_got(0x03192674, reinterpret_cast<void*>(&hook_forward));
  log_line("init_usbfix_got: GOT.PLT patched OK (linear-s24)\n");
}
} // namespace usbfix


// ---------------------------------------------------------------------------------------
// [mx5-v92] Registrador de travamento (diagnostico)
#include <signal.h>
#include <ucontext.h>
#include <sys/prctl.h>
#include <dlfcn.h>
// assinatura gravada no binario (visivel com "strings libnam_hook.so")
extern "C" __attribute__((used, visibility("default"))) const char mx5_veneno_assinatura[] =
    "MX5 VENENO (MX5 NAM A2) - unofficial community mod by @JOHNSTARCZ (Starcz), 2026. "
    "Many days of work, real-hardware testing and significant AI cost. "
    "Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively "
    "(wholesale, uncredited or resold). Third-party licenses still apply (GPL-derived parts remain GPL).";
// [mx5-v10] desligar sem religar: ver v10_desliga.py
#include <linux/input.h>
#include <poll.h>
#include <dirent.h>
#include <time.h>
#include <sys/ioctl.h>
namespace desliga10
{
volatile uint32_t g_botao_s = 0; // CLOCK_MONOTONIC (s, sempre impar = nunca 0) do ultimo aperto do botao liga/desliga
inline uint32_t agora_s()
{
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t);
  return static_cast<uint32_t>(t.tv_sec) | 1u;
}
inline bool pediu_desligar()
{
  const uint32_t b = g_botao_s;
  return b != 0 && agora_s() - b < 300u;
}
inline bool pedido_app()
{
  static const char* const q[] = {"/tmp/evil-reboot-loader", "/tmp/evil-reboot", "/tmp/evil-restart",
                                  "/tmp/evil-factory-reset", "/tmp/evil-start-production-test"};
  for (const char* x : q)
    if (access(x, F_OK) == 0)
      return true;
  return false;
}
bool tem_tela()
{
  DIR* d = opendir("/proc/self/task");
  if (!d)
    return true;
  bool achou = false;
  char p[64], c[32];
  while (dirent* e = readdir(d))
  {
    if (e->d_name[0] == '.')
      continue;
    std::snprintf(p, sizeof p, "/proc/self/task/%s/comm", e->d_name);
    const int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0)
      continue;
    const ssize_t n = read(f, c, sizeof c - 1);
    close(f);
    if (n > 0 && std::strncmp(c, "QSGRenderThread", 15) == 0)
    {
      achou = true;
      break;
    }
  }
  closedir(d);
  return achou;
}
void anota(const char* t)
{
  const int f = open("/media/az01-internal/Evil/mx5crash.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (f >= 0)
  {
    if (write(f, t, std::strlen(t)) < 0) {}
    close(f);
  }
}
void* vigia(void*)
{
  prctl(PR_SET_NAME, "mx5desliga", 0, 0, 0);
  int fd = -1;
  for (int i = 0; i < 12 && fd < 0; ++i)
  {
    char p[32];
    std::snprintf(p, sizeof p, "/dev/input/event%d", i);
    const int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (f < 0)
      continue;
    constexpr int L = 8 * sizeof(unsigned long);
    unsigned long bits[KEY_MAX / L + 1] = {0};
    if (ioctl(f, EVIOCGBIT(EV_KEY, sizeof bits), bits) >= 0 && ((bits[KEY_POWER / L] >> (KEY_POWER % L)) & 1ul))
      fd = f;
    else
      close(f);
  }
  nam_a2_log(fd >= 0 ? "desliga: botao liga/desliga vigiado" : "desliga: botao nao achado (vale so o pedido do app)");
  uint32_t sem_tela_desde = 0;
  for (;;)
  {
    if (fd >= 0)
    {
      pollfd pf{fd, POLLIN, 0};
      if (poll(&pf, 1, 1000) > 0)
      {
        input_event ev[16];
        const ssize_t n = read(fd, ev, sizeof ev);
        for (ssize_t k = 0; n > 0 && k < n / static_cast<ssize_t>(sizeof(input_event)); ++k)
          if (ev[k].type == EV_KEY && ev[k].code == KEY_POWER && ev[k].value == 1)
          {
            g_botao_s = agora_s();
            nam_a2_log("desliga: botao apertado");
          }
      }
    }
    else
      sleep(1);
    if ((pediu_desligar() || pedido_app()) && !tem_tela())
    {
      const uint32_t t = agora_s();
      if (!sem_tela_desde)
        sem_tela_desde = t;
      else if (t - sem_tela_desde >= 15u)
      {
        anota("\n=== fechamento preso ha 15 s sem tela depois do pedido de desligar: saida 0 (v10)\n");
        _exit(0);
      }
    }
    else
      sem_tela_desde = 0;
  }
  return nullptr;
}
void inicia()
{
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  pthread_attr_setstacksize(&a, 65536);
  pthread_t th;
  if (pthread_create(&th, &a, vigia, nullptr) != 0)
    nam_a2_log("desliga: thread nao criada");
  pthread_attr_destroy(&a);
}
} // namespace desliga10

namespace crashlog
{
constexpr const char* kLog = "/media/az01-internal/Evil/mx5crash.log";
void escreve(int fd, const char* t) { if (write(fd, t, std::strlen(t)) < 0) {} }
void handler(int sig, siginfo_t* si, void* uc_)
{
  const int fd = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (fd >= 0)
  {
    char b[512];
    char nome[20] = {0};
    prctl(PR_GET_NAME, nome, 0, 0, 0);
    const ucontext_t* uc = static_cast<const ucontext_t*>(uc_);
    Dl_info di{};
    const void* pc = reinterpret_cast<void*>(uc->uc_mcontext.arm_pc);
    const void* lr = reinterpret_cast<void*>(uc->uc_mcontext.arm_lr);
    dladdr(pc, &di);
    std::snprintf(b, sizeof b, "\n=== sinal %d codigo %d endereco %p thread '%s' tid %ld\npc %p lr %p sp %p\npc em %s (base %p) simbolo %s\n",
                  sig, si ? si->si_code : 0, si ? si->si_addr : nullptr, nome, static_cast<long>(gettid()), pc, lr,
                  reinterpret_cast<void*>(uc->uc_mcontext.arm_sp), di.dli_fname ? di.dli_fname : "?", di.dli_fbase,
                  di.dli_sname ? di.dli_sname : "?");
    escreve(fd, b);
    Dl_info dl{};
    if (dladdr(lr, &dl))
    {
      std::snprintf(b, sizeof b, "lr em %s (base %p) simbolo %s\n", dl.dli_fname ? dl.dli_fname : "?", dl.dli_fbase, dl.dli_sname ? dl.dli_sname : "?");
      escreve(fd, b);
    }
    // pilha crua (64 palavras) para achar enderecos de retorno
    const uint32_t* sp = reinterpret_cast<const uint32_t*>(uc->uc_mcontext.arm_sp);
    for (int i = 0; i < 64; i += 8)
    {
      std::snprintf(b, sizeof b, "sp+%03x: %08x %08x %08x %08x %08x %08x %08x %08x\n", i * 4, sp[i], sp[i + 1], sp[i + 2], sp[i + 3],
                    sp[i + 4], sp[i + 5], sp[i + 6], sp[i + 7]);
      escreve(fd, b);
    }
    close(fd);
  }
  // [mx5-v9.6] o app ja tinha pedido para fechar (Firmware Update, reiniciar, reset...): sair com 0, como o script espera
  static const char* const pedidos[] = {"/tmp/evil-reboot-loader", "/tmp/evil-reboot", "/tmp/evil-restart",
                                        "/tmp/evil-factory-reset", "/tmp/evil-start-production-test"};
  for (const char* q : pedidos)
    if (access(q, F_OK) == 0)
    {
      const int f2 = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
      if (f2 >= 0) { escreve(f2, "travou ao fechar com pedido "); escreve(f2, q); escreve(f2, ": saida 0 (v9.6)\n"); close(f2); }
      _exit(0);
    }
  // [mx5-v10] travou depois do botao liga/desliga (ha < 300 s): o usuario pediu para desligar -> saida 0 = desligar
  if (desliga10::pediu_desligar())
  {
    const int f3 = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f3 >= 0) { escreve(f3, "travou depois do botao de desligar: saida 0 (v10)\n"); close(f3); }
    _exit(0);
  }
  signal(sig, SIG_DFL);
  raise(sig);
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
  {
    const int f = open(kLog, O_RDONLY);
    if (f >= 0)
    {
      const off_t sz = lseek(f, 0, SEEK_END);
      close(f);
      if (sz > 65536)
        unlink(kLog);
    }
  }
  static char pilha[32768];
  stack_t ss{};
  ss.ss_sp = pilha;
  ss.ss_size = sizeof pilha;
  sigaltstack(&ss, nullptr);
  struct sigaction sa{};
  sa.sa_sigaction = handler;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
  sigemptyset(&sa.sa_mask);
  for (int sg : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
    sigaction(sg, &sa, nullptr);
  desliga10::inicia(); // [mx5-v10]
}
} // namespace crashlog


// ---------------------------------------------------------------------------------------
// [mx5-v92] B Dist 7000 -> B7K Ultra Edition (bdist_b7k.h)
#include "bdist_b7k.h"
#include "bdist_b7000_v4.h"
namespace bdistx
{
using Fn = void (*)(void*, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
constexpr uintptr_t kVtable = 0x17edcd8;
constexpr uint32_t kOrigProcess = 0x303fe8;
Fn g_orig = nullptr;
std::atomic<uint32_t> g_blocks{0};
std::atomic<uint32_t> g_us_sum{0}, g_us_n{0}, g_us_max{0};
std::atomic<bool> g_use_orig{false};
std::atomic<bool> g_use_r41{false};
bool g_r41_boot = false;

struct Inst
{
  std::atomic<void*> key{nullptr};
  uint64_t last_use = 0;
  bdist_b7k::Channel ch[2];
  b7000v4::Channel v2[2];
  bool v2_mono = true;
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

// [mx5-v95] autoteste do B Dist sem cabo de reamp (fabrica x Rev 4.1 x V4 com a mesma DI e os mesmos knobs)
std::atomic<int> g_btest{0}; // 0 parado, 2 rodando, 3 terminou (falta gravar)
std::vector<float> g_bt_in, g_bt_nat, g_bt_r41, g_bt_v4;
size_t g_bt_pos = 0;
bdist_b7k::Channel g_bt_c41;
b7000v4::Channel g_bt_cv4;
float g_bt_tin[1024], g_bt_n0[1024], g_bt_n1[1024], g_bt_o41[1024], g_bt_ov4[1024];

void watcher()
{
  spawn_detached([]() {
    lower_background_thread_priority();
    for (;;)
    {
      sleep(1);
      g_use_orig.store(access("/tmp/bdist_original", F_OK) == 0, std::memory_order_relaxed);
      g_use_r41.store(g_r41_boot || access("/tmp/bdist_r41", F_OK) == 0, std::memory_order_relaxed);
      if (g_btest.load() == 0 && access("/tmp/bdist_test_in.f32", R_OK) == 0)
      {
        if (FILE* f = std::fopen("/tmp/bdist_test_in.f32", "rb"))
        {
          std::fseek(f, 0, SEEK_END);
          const long n = std::ftell(f) / 4;
          std::fseek(f, 0, SEEK_SET);
          if (n > 0 && n < 48000 * 60)
          {
            g_bt_in.assign(static_cast<size_t>(n), 0.f);
            g_bt_nat.assign(static_cast<size_t>(n), 0.f);
            g_bt_r41.assign(static_cast<size_t>(n), 0.f);
            g_bt_v4.assign(static_cast<size_t>(n), 0.f);
            if (std::fread(g_bt_in.data(), 4, static_cast<size_t>(n), f) == static_cast<size_t>(n))
            {
              g_bt_pos = 0;
              g_bt_c41.reset(48000.f);
              g_bt_cv4.reset(48000.f);
              g_btest.store(2);
            }
          }
          std::fclose(f);
        }
        std::remove("/tmp/bdist_test_in.f32");
      }
      else if (g_btest.load() == 3)
      {
        auto grava = [](const char* nome, const std::vector<float>& v) {
          if (FILE* o = std::fopen(nome, "wb")) { std::fwrite(v.data(), 4, v.size(), o); std::fclose(o); }
        };
        grava("/tmp/bdist_test_nat.f32", g_bt_nat);
        grava("/tmp/bdist_test_r41.f32", g_bt_r41);
        grava("/tmp/bdist_test_v4.f32", g_bt_v4);
        if (FILE* o = std::fopen("/tmp/bdist_test_ok", "w")) std::fclose(o);
        g_btest.store(0);
      }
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

void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);
void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{ // [mx5-v10b] rampa ao ligar/desligar
  bypfade::run(this_, in, nch, out, nf, [&] { process_core(this_, p2, in, nch, out, nf, flags, ctx); });
}
void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (I && m[0x26b] == 0 && nch <= 8 && g_btest.load() == 2)
  { // [mx5-v95] autoteste: fabrica, Rev 4.1 e V4 recebem o mesmo bloco do arquivo; a saida fica muda
    flush_denormals_to_zero();
    bdist_b7k::Params p;
    float fs = 48000.f;
    read_params(m, p, fs);
    b7000v4::Params q;
    q.dist_lev = p.dist_lev; q.drive = p.drive; q.blend = p.blend; q.master = p.master;
    q.bass_db = p.bass_db; q.lomid_db = p.lomid_db; q.himid_db = p.himid_db; q.treb_db = p.treb_db;
    q.lomid_hz = p.lomid_hz; q.himid_hz = p.himid_hz; q.bite = p.bite; q.growl = p.growl;
    const size_t tot = g_bt_in.size();
    const int k = static_cast<int>(std::min<size_t>(static_cast<size_t>(nf), tot - g_bt_pos));
    for (int i = 0; i < nf; ++i)
      g_bt_tin[i] = i < k ? g_bt_in[g_bt_pos + i] : 0.f;
    float* pin[8];
    float* pout[8];
    for (uint32_t c = 0; c < nch; ++c)
    {
      pin[c] = (c < 2) ? g_bt_tin : in[c];
      pout[c] = (c == 0) ? g_bt_n0 : ((c == 1) ? g_bt_n1 : out[c]);
    }
    g_orig(this_, p2, pin, nch, pout, nf, flags, ctx);
    g_bt_c41.process_block(g_bt_tin, g_bt_o41, nf, p);
    g_bt_cv4.process_block(g_bt_tin, g_bt_ov4, nf, q);
    for (int i = 0; i < k; ++i)
    {
      g_bt_nat[g_bt_pos + i] = g_bt_n0[i];
      g_bt_r41[g_bt_pos + i] = g_bt_o41[i];
      g_bt_v4[g_bt_pos + i] = g_bt_ov4[i];
    }
    g_bt_pos += static_cast<size_t>(k);
    const uint32_t n2 = std::min<uint32_t>(nch, 2u);
    for (uint32_t c = 0; c < n2; ++c)
      if (out[c])
        std::memset(out[c], 0, static_cast<size_t>(nf) * sizeof(float));
    I->was_off = true;
    if (g_bt_pos >= tot)
      g_btest.store(3);
    return;
  }
  if (!I || bypfade::byp(this_) || g_use_orig.load(std::memory_order_relaxed))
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
    I->v2[0].reset(fs);
    I->v2[1].reset(fs);
    I->v2_mono = true;
    I->was_off = false;
  }

  // Regra critica MX5: canais <= 2 SEMPRE (Evil pode passar nch=6 com ponteiros invalidos em 2..5)
  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  if (g_use_r41.load(std::memory_order_relaxed))
  {
    for (uint32_t c = 0; c < n2; ++c)
    {
      if (!in[c] || !out[c])
        continue;
      I->ch[c].process_block(in[c], out[c], nf, p);
    }
  }
  else
  {
    // [mx5-v93] B7000v2: mesmos parametros da Rev 4.1
    b7000v4::Params q;
    q.dist_lev = p.dist_lev; q.drive = p.drive; q.blend = p.blend; q.master = p.master;
    q.bass_db = p.bass_db; q.lomid_db = p.lomid_db; q.himid_db = p.himid_db; q.treb_db = p.treb_db;
    q.lomid_hz = p.lomid_hz; q.himid_hz = p.himid_hz; q.bite = p.bite; q.growl = p.growl;
    const bool two = n2 == 2 && in[1] && out[1];
    const bool mono = !two || std::memcmp(in[0], in[1], static_cast<size_t>(nf) * sizeof(float)) == 0;
    if (mono)
    {
      I->v2[0].process_block(in[0], out[0], nf, q);
      if (two && out[1] != out[0])
        std::memcpy(out[1], out[0], static_cast<size_t>(nf) * sizeof(float));
      I->v2_mono = true;
    }
    else
    {
      if (I->v2_mono)
        I->v2[1] = I->v2[0]; // continua do mesmo estado: sem clique ao abrir o estereo
      I->v2[0].process_block(in[0], out[0], nf, q);
      I->v2[1].process_block(in[1], out[1], nf, q);
      I->v2_mono = false;
    }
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
  g_r41_boot = std::filesystem::exists(model_dir() / "nam_bdist_r41.txt", ec);
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));
  reinterpret_cast<uint32_t*>(kVtable)[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&process));
  mprotect(page, static_cast<size_t>(pg), PROT_READ | PROT_EXEC);
  watcher();
  nam_a2_log("bdist: B7000v4 instalado (autoteste /tmp/bdist_test_in.f32) no B Dist 7000 (Rev 4.1 por /tmp/bdist_r41%s)", g_r41_boot ? ", ATIVA por nam_bdist_r41.txt" : "");
}
} // namespace bdistx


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

void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);
void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{ // [mx5-v10b] rampa ao ligar/desligar
  bypfade::run(this_, in, nch, out, nf, [&] { process_core(this_, p2, in, nch, out, nf, flags, ctx); });
}
void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)
{
  const uint8_t* m = reinterpret_cast<const uint8_t*>(this_);
  Inst* I = (this_ && in && out && nch >= 1 && nf > 0 && nf <= 1024 && in[0] && out[0]) ? inst_for(this_) : nullptr;
  if (!I || bypfade::byp(this_) || g_use_orig.load(std::memory_order_relaxed))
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
