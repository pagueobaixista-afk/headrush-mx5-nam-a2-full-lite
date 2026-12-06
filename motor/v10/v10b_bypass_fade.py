# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
"""[mx5-v10b] Rampa de 10 ms ao ligar/desligar os pedais do mod (sem estalo).
Medido em 06/12 (Focusrite, baixo tocando): NAM, Drop Starcz, Synth Starcz, B Dist 7000 vX e Bass Big Muffin trocavam
seco entre o som limpo e o efeito (estalo ~108 ms depois do comando); so o BD DI V3 (render com fade de 3 ms) era suave.
Cada process() vira process_core(); o novo process() passa por bypfade::run, que durante a transicao roda o pedal
mesmo com o byte de bypass (+0x26b) ligado e mistura limpo -> efeito com curva suave.
No NAM a rampa fica dentro do nam_process_gonk_impl (mesmo bloco de entrada, tambem no nucleo proprio).
uso: python3 v10b_bypass_fade.py <build>/patch/nam_hook.cpp   (depois do v10_desliga)"""
import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
def troca(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)

BYP = r'''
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
'''
troca('#include "NAM/slimmable.h"\n', '#include "NAM/slimmable.h"\n' + BYP)

# NAM: rampa dentro do impl
troca('const uint8_t bypass_byte = *(reinterpret_cast<uint8_t*>(this_) + 0x26b);', 'const uint8_t bypass_byte = bypfade::byp(this_) ? 1 : 0; // [mx5-v10b]')
H = 'static void nam_process_gonk_impl(void* this_, uint32_t /*param2*/, float** input, uint32_t numChannels,\n                                  float** output, int32_t numFrames, uint32_t* /*flags*/, void* /*ctx*/)\n{'
troca(H, '''static void nam_process_gonk_core(void* this_, uint32_t, float**, uint32_t, float**, int32_t, uint32_t*, void*);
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
{''')

# Drop, Synth, B Dist, Big Muff: process -> process_core + process com rampa
HP = 'void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)\n{'
WR = ('void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);\n'
      'void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)\n'
      '{ // [mx5-v10b] rampa ao ligar/desligar\n'
      '  bypfade::run(this_, in, nch, out, nf, [&] { process_core(this_, p2, in, nch, out, nf, flags, ctx); });\n}\n'
      'void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)\n{')
CONDS = [('if (!I || I->kind != 1 || m[0x26b] != 0 ||', 'if (!I || I->kind != 1 || bypfade::byp(this_) ||', 1),
         ('if (!I || m[0x26b] != 0 || g_use_orig.load(std::memory_order_relaxed))', 'if (!I || bypfade::byp(this_) || g_use_orig.load(std::memory_order_relaxed))', 3)]
feitos = 0
for a, b, n in CONDS:
    assert s.count(a) == n, (a, s.count(a))
    while a in s:
        i = s.index(a); h = s.rindex(HP, 0, i)
        assert i - h < 2500, (a, i - h)
        s = s[:h] + WR + s[h + len(HP):i] + b + s[i + len(a):]
        feitos += 1
assert feitos == 4
# IR: process -> process_core + declick pelo byte de desligado do IR (+0x2b5, o mesmo que o core usa)
IRH = HP + '\n  bool known = false;'
assert s.count(IRH) == 1
s = s.replace(IRH, ('void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx);\n'
    'void process(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)\n'
    '{ // [mx5-v10b] sem degrau ao ligar/desligar o IR\n'
    '  process_core(this_, p2, in, nch, out, nf, flags, ctx);\n'
    '  if (this_) bypfade::declick(this_, reinterpret_cast<const uint8_t*>(this_)[0x2b5] != 0, out, nch, nf);\n}\n'
    'void process_core(void* this_, uint32_t p2, float** in, uint32_t nch, float** out, int32_t nf, uint32_t* flags, void* ctx)\n{'
    '\n  bool known = false;'))
assert s.count('bypfade::run(') == 5  # NAM + 4 pedais
assert s.count('flush_off(') == 2 and s.count('bypfade::declick(') == 1
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v10b_bypass_fade: rampa de 10 ms em NAM, Drop, Synth, B Dist e Big Muff; IR sem degrau')
