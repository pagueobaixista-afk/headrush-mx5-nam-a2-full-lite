# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: Estabilizador de USB Audio com micro-resampler linear S24_3LE (elimina cortes e picos).
1) Pausa a pre-carga da reserva NAM no Core 3 enquanto USB Audio (uac2_az01.otg0) estiver ativo.
2) Patcha os 5 slots .got.plt do /usr/Evil/Evil para libasound:
   - 0x031926ac: snd_pcm_open
   - 0x03192640: snd_pcm_close
   - 0x031926f4: snd_pcm_sw_params_set_start_threshold
   - 0x03192654: snd_pcm_writei
   - 0x03192674: snd_pcm_forward
   - Eleva start_threshold de 128 -> 384 (centro do buffer de 768 quadros = 5.3 ms de folga abaixo do 640).
   - Em vez de duplicar 1 amostra (degrau) ou deixar bater 640 (corte de 65-112 amostras), faz
     reamostragem linear suave do bloco inteiro (128 -> 129 quando avail > 400, 128 -> 132 quando
     avail > 520, 128 -> 127 quando avail < 220) em S24_3LE 4 canais: zero degrau, zero pico, zero corte!
   - Em snd_pcm_forward (emergencia se o PC travar > 6 ms), faz fade suave ate zero em vez de corte seco.
   - Kill-switch A/B instantaneo: /tmp/usb_fix_off (re-checado em snd_pcm_open).
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()

# 1) Pausar pre-carga pesada da reserva NAM enquanto USB Audio estiver ativo
old_res = '''      if (!g_models_ready.load(std::memory_order_acquire) || want < 0 || want > 2)
      {
        usleep(100000);
        continue;
      }'''
new_res = '''      if (!g_models_ready.load(std::memory_order_acquire) || want < 0 || want > 2 ||
          access("/sys/kernel/config/usb_gadget/g1/functions/uac2_az01.otg0", F_OK) == 0)
      {
        usleep(200000);
        continue;
      }'''
if s.count(old_res) == 1:
    s = s.replace(old_res, new_res)
else:
    print('AVISO v92_usb_fix: trecho de pausa da reserva nao encontrado (%d)' % s.count(old_res))

# 2) GOT.PLT ALSA stabilizer with linear-interpolated S24_3LE micro-resampler (100% RT-safe)
s += r'''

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
'''

open(p, 'w', encoding='utf-8').write(s)
print('v92_usb_fix: OK (GOT.PLT + linear-s24)')
