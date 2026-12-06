// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Synth Starcz — synth de baixo monofônico com rastreio de nota (para o hook do MX5).
// Código próprio. Sem alocação no process(); tudo float; feito para 48 kHz e blocos pequenos.
//
// Caminho do sinal:
//   entrada ─┬───────────────────────────────────────────────────────── DRY ──┐
//            ├─ passa-baixa → comparador (onda quadrada instantânea) ─┐       │
//            │                                                       ├─ mistura ─ filtro ladder ─ VCA ─ SYNTH
//            └─ decimação 6 kHz → YIN deslizante → nota → osciladores ┘   (env, follower ou LFO)
//
// O comparador dá a altura certa já no 1º ciclo da corda (ataque sem atraso). Quando o YIN
// confirma a nota, o oscilador entra em fase com a corda e assume no lugar do comparador.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#ifdef STARCZ_DEBUG
#include <cstdio>
#endif

namespace starcz {

static constexpr float PI_F = 3.14159265358979f;

static inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static inline int clampi(int x, int a, int b) { return x < a ? a : (x > b ? b : x); }
static inline float soft_tanh(float x)
{
  if (x > 3.f) return 1.f;
  if (x < -3.f) return -1.f;
  const float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}
static inline float semis(float a, float b) { return 12.f * std::log2(a / b); }
static inline float blep(float t, float dt)
{
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
static inline float wrap1(float p) { return p - std::floor(p); }

struct Biquad
{
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  void lowpass(float fc, float fs, float q)
  {
    const float w = 2.f * PI_F * fc / fs, c = std::cos(w), al = std::sin(w) / (2.f * q), a0 = 1.f + al;
    b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
  }
  void highpass(float fc, float fs, float q)
  {
    const float w = 2.f * PI_F * fc / fs, c = std::cos(w), al = std::sin(w) / (2.f * q), a0 = 1.f + al;
    b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
  }
  inline float run(float x)
  {
    const float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
  void clear() { z1 = z2 = 0; }
};

// Seguidor de envelope de pico (ataque/soltura em ms)
struct Follower
{
  float a = 0, r = 0, v = 0;
  void set(float att_ms, float rel_ms, float fs)
  {
    a = 1.f - std::exp(-1.f / (att_ms * 0.001f * fs));
    r = 1.f - std::exp(-1.f / (rel_ms * 0.001f * fs));
  }
  inline float run(float x)
  {
    x = std::fabs(x);
    v += (x > v ? a : r) * (x - v);
    return v;
  }
};

// ───────────────────────── Rastreador de nota (YIN deslizante a 6 kHz) ─────────────────────────
struct Tracker
{
  static constexpr int DEC = 8;          // 48 kHz → 6 kHz
  static constexpr float FSD = 6000.f;
  static constexpr int TMIN = 6;         // 1000 Hz
  static constexpr int TMAX = 288;       // [mx5-v92 Falcao] 20,8 Hz (cobre Drop F0 = 21,8 Hz e Drop G0)
  static constexpr int N = 512, M = N - 1;

  float buf[N];
  float d[TMAX + 4];
  float lagbuf[TMAX + 4];   // x[t-k], copiado para vetorizar (NEON)
  float oldbuf[TMAX + 4];   // x[t-W-k] - termo que sai da janela
  int W[TMAX + 1];
  float cm[TMAX + 2];
  float dn[TMAX + 2];
  int64_t t = 0;
  int64_t onset_t = -1000000;
  int tmax_eff = TMAX;
  int dec_phase = 0;
  int recompute = 1;
  Biquad aa1, aa2;
  double pow_acc = 0;   // energia da janela curta (para rejeitar silêncio)

  void init(float fs)
  {
    std::memset(buf, 0, sizeof(buf));
    std::memset(d, 0, sizeof(d));
    for (int k = 0; k <= TMAX; ++k)
    {
      int w = (int)std::lround(0.6 * k);
      W[k] = w < 32 ? 32 : (w > 120 ? 120 : w);
    }
    aa1.lowpass(1000.f, fs, 0.5412f);
    aa2.lowpass(1000.f, fs, 1.3066f);
    t = 0; dec_phase = 0; pow_acc = 0;
  }

  // Empurra uma amostra de 48 kHz; devolve true quando entrou uma amostra decimada.
  inline bool push(float x)
  {
    const float y = aa2.run(aa1.run(x));
    if (++dec_phase < DEC) return false;
    dec_phase = 0;
    ++t;
    buf[t & M] = y;
    for (int k = 1; k <= TMAX; ++k)
    {
      const int w = W[k];
      lagbuf[k] = y - buf[(t - k) & M];
      oldbuf[k] = buf[(t - w) & M] - buf[(t - w - k) & M];
    }
    for (int k = 1; k <= TMAX; ++k) d[k] += lagbuf[k] * lagbuf[k] - oldbuf[k] * oldbuf[k];
    // recalcula uma defasagem por amostra para não acumular erro de arredondamento
    {
      const int k = recompute, w = W[k];
      double s = 0;
      for (int j = 0; j < w; ++j)
      {
        const float a = buf[(t - j) & M] - buf[(t - j - k) & M];
        s += (double)a * a;
      }
      d[k] = (float)s;
      if (++recompute > TMAX) recompute = 1;
    }
    {
      const float o = buf[(t - 64) & M];
      pow_acc += (double)y * y - (double)o * o;
      if (pow_acc < 0) pow_acc = 0;
    }
    return true;
  }

  // valor mínimo de dn perto de k, por parábola (o período quase nunca cai num número inteiro)
  inline float dmin(int k, int maxv) const
  {
    if (k <= 1 || k >= maxv) return dn[k];
    const float a = dn[k - 1], b = dn[k], c = dn[k + 1], den = a - 2.f * b + c;
    if (den <= 1e-20f) return b;
    const float m = b - (a - c) * (a - c) / (8.f * den);
    return m > 0.f ? m : 0.f;
  }

  // Leitura: 0 = nada, 1 = nota válida, 2 = aguardando (precisa de mais tempo para checar a oitava)
  int read(float& freq, float& conf, bool strict_octave, float hint_hz = 0.f)
  {
    const int64_t age = t - onset_t;
    int maxv = 0;
    for (int k = tmax_eff; k >= 1; --k)
      if (k + W[k] <= age) { maxv = k; break; }
    if (maxv < TMIN + 2) return 2;
    if (pow_acc / 64.0 < 1e-9) return 0;

    double run = 0;
    cm[0] = 1.f;
    for (int k = 1; k <= maxv; ++k)
    {
      const double v = d[k] / W[k];
      dn[k] = (float)v;
      run += v;
      cm[k] = run > 1e-20 ? (float)(v * k / run) : 1.f;
    }
    const float P2 = (float)(2.0 * pow_acc / 64.0); // diferença média de dois trechos sem relação
    const float THR = 0.14f;
    int tau = -1;
    // nota já travada: procura primeiro perto da nota atual (±0,8 semitom)
    if (hint_hz > 0.f)
    {
      const int lo = (int)(FSD / (hint_hz * 1.047f)), hi = (int)(FSD / (hint_hz / 1.047f)) + 1;
      if (lo >= TMIN && hi <= maxv)
      {
        int b = lo;
        for (int k = lo; k <= hi; ++k) if (cm[k] < cm[b]) b = k;
        if (cm[b] < 1.6f * THR && b > lo && b < hi) { tau = b; goto refine; }
      }
    }
    for (int k = TMIN; k <= maxv; ++k)
      if (cm[k] < THR)
      {
        while (k + 1 <= maxv && cm[k + 1] < cm[k]) ++k;
        // [v7] vale ainda descendo no limite do que ja da para medir (logo apos o ataque so periodos curtos cabem
        // na janela): nao e o periodo, e o teto. Antes isto virava ~376 Hz por 30-100 ms em qualquer nota.
        if (k == maxv && maxv < tmax_eff) return 2;
        tau = k;
        break;
      }
    if (tau < 0)
    {
      if (strict_octave) return 0;   // aquisição: só leitura limpa
      float best = 1e9f;
      for (int k = TMIN; k <= maxv; ++k)
        if (cm[k] < best) { best = cm[k]; tau = k; }
      if (best > 0.35f) return 0;
      if (tau == maxv && maxv < tmax_eff) return 2; // o mínimo pode continuar descendo
    }
    // Checagem de oitava abaixo (fundamental fraca: o 1º vale cai em T/2)
    for (int it = 0; it < 2; ++it)
    {
      const int t2 = tau * 2;
      if (t2 + 2 > tmax_eff) break;
      if (t2 + 2 > maxv)
      {
        if (strict_octave) return 2;
        break;
      }
      int b2 = t2;
      for (int k = t2 - 2; k <= t2 + 2; ++k)
        if (dn[k] < dn[b2]) b2 = k;
      // fundamental fraca: o trecho deslocado de T/2 ainda difere bastante, e o de T quase nada
#ifdef STARCZ_DEBUG
      fprintf(stderr, "oct t=%lld age=%lld tau=%d b2=%d dn=%.3g dn2=%.3g P2=%.3g cm=%.3f cm2=%.3f\n", (long long)t, (long long)age, tau, b2, dmin(tau, maxv), dmin(b2, maxv), P2, cm[tau], cm[b2]);
#endif
      const float m1 = dmin(tau, maxv), m2 = dmin(b2, maxv);
      if (m1 > 0.03f * P2 && m2 < 0.45f * m1 && cm[b2] < 2.f * THR) tau = b2;
      else break;
    }
  refine:
    // interpolação parabólica
    float tf = (float)tau;
    if (tau > 1 && tau < maxv)
    {
      const float a = cm[tau - 1], b = cm[tau], c = cm[tau + 1];
      const float den = a - 2.f * b + c;
      if (den > 1e-12f) tf += 0.5f * (a - c) / den;
    }
    freq = FSD / tf;
    conf = cm[tau];
    return 1;
  }
};

// ───────────────────────── Filtro ladder 4 polos (TPT, realimentação saturada) ─────────────────────────
struct Ladder
{
  float s1 = 0, s2 = 0, s3 = 0, s4 = 0, G = 0.1f, k = 0;
  void set(float fc, float fs, float reso)
  {
    fc = clampf(fc, 20.f, 0.45f * fs);
    const float g = std::tan(PI_F * fc / fs);
    G = g / (1.f + g);
    k = 3.9f * clampf(reso, 0.f, 1.f);
  }
  // mode: 0 LP24, 1 LP12, 2 BP12, 3 BP24, 4 HP12
  inline float run(float x, int mode)
  {
    const float b = 1.f - G;
    const float S = G * G * G * b * s1 + G * G * b * s2 + G * b * s3 + b * s4;
    const float G4 = G * G * G * G;
    float y4 = (G4 * x + S) / (1.f + k * G4);
    float u = soft_tanh(x - k * y4);
    // estágios
    float v = (u - s1) * G; const float y1 = v + s1; s1 = y1 + v;
    v = (y1 - s2) * G; const float y2 = v + s2; s2 = y2 + v;
    v = (y2 - s3) * G; const float y3 = v + s3; s3 = y3 + v;
    v = (y3 - s4) * G; y4 = v + s4; s4 = y4 + v;
    const float comp = 1.f + 0.45f * k; // repõe o grave que a ressonância tira
    switch (mode)
    {
      case 1: return y2 * comp;
      case 2: return 2.f * (y1 - y2) * comp;
      case 3: return 4.f * (y2 - 2.f * y3 + y4) * comp;
      case 4: return (u - 2.f * y1 + y2);
      default: return y4 * comp;
    }
  }
  void clear() { s1 = s2 = s3 = s4 = 0; }
};

// ───────────────────────── O synth ─────────────────────────
// ───────────────────────── Filtro de estado variável (formantes) ─────────────────────────
struct Svf
{
  float g = 0.1f, k = 1.f, ic1 = 0, ic2 = 0;
  void set(float fc, float fs, float q)
  {
    g = std::tan(PI_F * clampf(fc, 30.f, 0.45f * fs) / fs);
    k = 1.f / q;
  }
  inline float bp(float x)
  {
    const float a1 = 1.f / (1.f + g * (g + k)), v3 = x - ic2;
    const float v1 = a1 * ic1 + g * a1 * v3, v2 = ic2 + g * v1;
    ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
    return v1;
  }
};

// ───────────────────────── Wavetables próprias (geradas por síntese aditiva, sem aliasing) ─────────────────────────
// Quadros: 0 seno, 1 triângulo, 2 dente de serra, 3 quadrada, 4 pulso 20%, 5 vogal "ó", 6 vogal "i",
//          7 metálico (espectro de sync), 8 growl (serra com dentes no espectro). Morph contínuo entre quadros vizinhos.
struct Wavetables
{
  static constexpr int N = 2048, FRAMES = 9, LEVELS = 10;   // nível k: fundamental até 20·2^k Hz sem passar de 20 kHz
  float t[FRAMES][LEVELS][N + 1];
  bool ready = false;

  static float amp(int frame, int h)
  {
    const float x = (float)h;
    switch (frame)
    {
      case 0: return h == 1 ? 1.f : 0.f;
      case 1: return (h & 1) ? ((((h - 1) / 2) & 1) ? -1.f : 1.f) / (x * x) : 0.f;
      case 2: return 1.f / x;
      case 3: return (h & 1) ? 1.f / x : 0.f;
      case 4: return std::sin(PI_F * x * 0.2f) / x;
      case 5: { const float f = 55.f * x; return (1.f / x) * (1.f + 6.f * std::exp(-std::pow((f - 450.f) / 160.f, 2.f)) + 3.f * std::exp(-std::pow((f - 800.f) / 220.f, 2.f))); }
      case 6: { const float f = 55.f * x; return (1.f / x) * (1.f + 5.f * std::exp(-std::pow((f - 300.f) / 120.f, 2.f)) + 4.f * std::exp(-std::pow((f - 2200.f) / 500.f, 2.f))); }
      case 7: { const float r = 3.47f; const float d = x - r * std::round(x / r); return (1.f / x) * (1.f + 3.f / (1.f + 4.f * d * d)); }
      case 8: return (1.f / x) * (0.35f + 0.65f * std::fabs(std::cos(PI_F * x / 6.f)));
    }
    return 0.f;
  }

  void build()
  {
    if (ready) return;
    static float re[N], im[N];
    for (int fr = 0; fr < FRAMES; ++fr)
      for (int lv = 0; lv < LEVELS; ++lv)
      {
        const float f0 = 20.f * std::pow(2.f, (float)lv);
        const int H = std::min(N / 2 - 1, std::max(1, (int)(20000.f / f0)));
        for (int i = 0; i < N; ++i) re[i] = im[i] = 0.f;
        for (int h = 1; h <= H; ++h)
        {
          // seno puro com fase −90° (soma de senos): coeficiente imaginário
          const float a = amp(fr, h);
          im[h] = -0.5f * a;
          im[N - h] = 0.5f * a;
        }
        ifft(re, im);
        float pk = 1e-9f;
        for (int i = 0; i < N; ++i) pk = std::max(pk, std::fabs(re[i]));
        for (int i = 0; i < N; ++i) t[fr][lv][i] = re[i] / pk;
        t[fr][lv][N] = t[fr][lv][0];
      }
    ready = true;
  }

  static void ifft(float* re, float* im)
  {
    for (int i = 1, j = 0; i < N; ++i)
    {
      int bit = N >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (int len = 2; len <= N; len <<= 1)
    {
      const float ang = 2.f * PI_F / len;
      for (int i = 0; i < N; i += len)
        for (int k = 0; k < len / 2; ++k)
        {
          const float c = std::cos(ang * k), s = std::sin(ang * k);
          const float ur = re[i + k], ui = im[i + k];
          const float vr = re[i + k + len / 2] * c - im[i + k + len / 2] * s;
          const float vi = re[i + k + len / 2] * s + im[i + k + len / 2] * c;
          re[i + k] = ur + vr; im[i + k] = ui + vi;
          re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
        }
    }
  }

  // fase 0..1, morph 0..FRAMES-1, frequência em Hz
  inline float read(float ph, float morph, float f) const
  {
    int lv = (int)std::ceil(std::log2(std::max(f, 20.f) / 20.f));
    lv = lv < 0 ? 0 : (lv >= LEVELS ? LEVELS - 1 : lv);
    morph = clampf(morph, 0.f, (float)(FRAMES - 1));
    const int a = std::min((int)morph, FRAMES - 2);
    const float m = morph - a;
    const float x = ph * N;
    const int i = (int)x;
    const float fr = x - i;
    const float* A = t[a][lv];
    const float* B = t[a + 1][lv];
    const float va = A[i] + fr * (A[i + 1] - A[i]);
    const float vb = B[i] + fr * (B[i + 1] - B[i]);
    return va + m * (vb - va);
  }
};
inline Wavetables& wavetables()
{
  static Wavetables W;
  return W;
}

// ───────────────────────── LFO com formatos e padrões rítmicos (no tempo) ─────────────────────────
enum LfoShape { L_SINE = 0, L_TRI, L_SAW_DOWN, L_SAW_UP, L_SQUARE, L_SH, L_WUB };
struct Seg { float units, cycles; };
struct Pattern { int n; Seg s[8]; };
// unidade = RATE (padrão 1/8). Ciclos por trecho criam o "fraseado" do wub.
static const Pattern PATTERNS[] = {
  {1, {{1.f, 1.f}}},                                                        // 0 constante
  {5, {{2.f, 1.f}, {2.f, 1.f}, {1.f, 1.f}, {1.f, 1.f}, {2.f, 4.f}}},           // 1 wub  wub  wubwub  wrrrr
  {4, {{2.f, 1.f}, {2.f, 2.f}, {2.f, 1.f}, {2.f, 1.f}}},                       // 2 1-2-1-1
  {1, {{8.f, 12.f}}},                                                       // 3 tercina
  {3, {{2.f, 4.f}, {2.f, 2.f}, {4.f, 1.f}}},                                 // 4 wobdown (desacelera)
  {3, {{4.f, 1.f}, {2.f, 2.f}, {2.f, 4.f}}},                                 // 5 acelera
  {6, {{1.f, 1.f}, {1.f, 1.f}, {2.f, 1.f}, {1.f, 2.f}, {1.f, 2.f}, {2.f, 6.f}}}, // 6 dub step quebrado
};
struct Lfo
{
  float u = 0.f;       // posição em unidades dentro do padrão
  float last_c = -1.f, sh = 0.5f;
  uint32_t rng = 0xBEEFu;
  void reset() { u = 0.f; last_c = -1.f; }
  float tick(float du, int pat, int shape)
  {
    const Pattern& P = PATTERNS[pat];
    float total = 0.f;
    for (int i = 0; i < P.n; ++i) total += P.s[i].units;
    u += du;
    while (u >= total) u -= total;
    float acc = 0.f;
    int k = 0;
    for (; k < P.n - 1 && u >= acc + P.s[k].units; ++k) acc += P.s[k].units;
    const float c = (u - acc) / P.s[k].units * P.s[k].cycles + (float)k * 100.f;
    const float ph = c - std::floor(c);
    if (std::floor(c) != last_c) { last_c = std::floor(c); rng = rng * 1664525u + 1013904223u; sh = (rng >> 8) * (1.f / 16777216.f); }
    switch (shape)
    {
      case L_TRI: return ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph;
      case L_SAW_DOWN: return 1.f - ph;
      case L_SAW_UP: return ph;
      case L_SQUARE: return ph < 0.5f ? 1.f : 0.f;
      case L_SH: return sh;
      case L_WUB: { const float a = ph < 0.12f ? ph / 0.12f : 1.f - (ph - 0.12f) / 0.88f; return a * a * (3.f - 2.f * a); }
      default: return 0.5f - 0.5f * std::cos(2.f * PI_F * ph);
    }
  }
};

// ───────────────────────── Patches ─────────────────────────
enum OscType { OS_WT = 0, OS_REESE, OS_SUPER, OS_FM, OS_SYNC, OS_PWM, OS_WINDOW, OS_808, OS_FUZZ, OS_NEURO, OS_SPEECH, OS_KICK };
enum FiltType { FT_LP24 = 0, FT_LP12, FT_BP12, FT_BP24, FT_HP12, FT_FORMANT, FT_NONE };
// O que o botão CTRL faz em cada modo (como o CTRL do EHX Bass Mono Synth). Meio do curso = como o patch foi feito.
enum CtrlType
{
  CT_ENV = 0,   // envelope do filtro: meio = do patch, direita = mais, esquerda = zero e depois fecha (ducking)
  CT_SUB,       // volume da sub-oitava
  CT_PW,        // largura do pulso
  CT_DETUNE,    // desafinação entre osciladores
  CT_OCTUP,     // camada uma oitava acima
  CT_SLIDE,     // tempo do slide (só nas notas ligadas)
  CT_LFO,       // profundidade do LFO / PWM
  CT_ACCENT,    // accent (palhetada forte abre mais)
  CT_ATTACK,    // tempo de entrada da nota (swell)
  CT_WIDTH,     // largura do pulso do sub por janela
  CT_PATTERN,   // padrão rítmico do wub (7)
  CT_MORPH,     // forma de onda (wavetable)
  CT_SHAPE,     // formato do LFO
  CT_VOWEL,     // vogal (U O A E I)
  CT_VSPAN,     // quanto a vogal anda
  CT_FM,        // quantidade de FM
  CT_COMB,      // ressonância metálica do Neuro
  CT_SYNC,      // razão do sync (grito)
  CT_PITCH,     // tamanho da subida/queda de afinação
  CT_SIREN,     // profundidade da sirene / riser
  CT_CHOP,      // velocidade do corte (stutter)
  CT_SPEED,     // velocidade da fala
  CT_PUNCH,     // kick: tamanho da queda de afinação e do clique
  CT_FLANGE,    // quantidade do flanger (jato)
  CT_STAB,      // tamanho do stab
  CT_CRUSH,     // quantidade do bitcrusher
};

struct Patch
{
  const char* name;
  int osc;            // OscType
  float wt;           // quadro base da wavetable (0..8); no PWM: largura base
  float wt_env, wt_lfo; // quanto o envelope / LFO andam na wavetable; no PWM: wt_lfo = profundidade do PWM
  float sub;          // sub-oitava dentro do oscilador (0..1)
  float detune;       // desafinação (reese/supersaw) em fração (0,006 = 10 cents)
  int filt;           // FiltType
  float cutoff, reso; // Hz base, 0..1
  float cut_env, cut_lfo, cut_wah; // oitavas
  float decay_ms;     // envelope do filtro / vogal / FM
  float vowel, vowel_env, vowel_lfo, vowel_wah; // formantes (0 U … 4 I)
  float pe_semis, pe_ms; // afinação: semitons no ataque e tempo (tempo 0 = transposição fixa)
  float pitch_lfo;    // semitons de LFO na afinação (sirene)
  float riser;        // semitons por segundo enquanto a nota soa
  int lfo_shape, pattern;
  float lfo_mult;     // ciclos por unidade de RATE (padrão constante)
  float amp_lfo;      // corte de volume pelo LFO (stutter), 0..1
  float attack_ms;
  float sustain;      // 0 = volume segue a palhetada; 1 = sustenta como synth
  float drive;        // 0..1
  int drive_type;     // 0 tanh, 1 dobra de onda, 2 assimétrico
  float comp;         // compressor final 0..1
  float sublayer;     // sub limpo por baixo (0..1)
  float fm_index, fm_env;
  float accent;       // 303
  float slide_ms;     // glide só nas notas ligadas
  float gain;
  float octup;        // camada uma oitava acima (0..1)
  int ctrl;           // CtrlType do botão CTRL
  const char* ctrl_name;
  float flange = 0.f;        // flanger tipo jato (0..1)
  float flange_mult = 0.25f; // ciclos do flanger por unidade de RATE
  float stab_ms = 0.f;       // >0: som curto (stab) que corta depois desse tempo
  float crush = 0.f;         // bitcrusher digital (0..1): menos amostras e menos bits
};

// CLASSIC: os synths de baixo de pedal (SYB-5, MXR, EHX) e os sons de época (funk, synthpop, anos 80)
static const Patch CLASSIC[14] = {
  //name             osc        wt  wtE wtL  sub  det     filt     cut  reso  cE    cL  cW    dec  vow vE vL vW  peS  peMs pL ris lfoS   pat lm     aL att  sus  drv  dt comp subL fmI fmE acc  sld  gain   oct  ctrl        nome do CTRL
  {"Funk Moog",       OS_WT,    2.3f, 0, 0,  0.35f, 0.f,  FT_LP24, 170, 0.6f, 4.0f, 0, 0,    220, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.15f, 0, 0.15f, 0.f, 0, 0, 0.5f, 60, 1.399f, 0.f, CT_ENV,     "ENVELOPE"},
  {"ARP Funk",        OS_PWM,   0.3f, 0, 0,  0.f,  0.f,   FT_LP12, 260, 0.72f, 3.6f, 0, 0,   150, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.15f, 0, 0.1f, 0.f, 0, 0, 0.3f, 0, 1.136f, 0.f, CT_PW,      "PULSO"},
  {"Pluck Synthpop",  OS_WT,    2.f, 0, 0,   0.f,  0.f,   FT_LP24, 300, 0.35f, 4.2f, 0, 0,   120, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.10f, 0, 0.2f, 0.f, 0, 0, 0.f, 0, 1.501f, 0.3f, CT_ENV,     "ENVELOPE"},
  {"Lead 80s",        OS_REESE, 2.5f, 0, 0,  0.f,  0.005f,FT_LP24, 1500, 0.25f, 1.2f, 0, 0,  350, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 4,   0.3f, 0.10f, 0, 0.25f, 0.f, 0, 0, 0.f, 0, 1.354f, 0.f, CT_DETUNE,  "DETUNE"},
  {"New Wave Oitavas",OS_WT,    3.f, 0, 0,   0.f,  0.f,   FT_LP24, 700, 0.3f, 1.5f, 0, 0,    250, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.15f, 0, 0.2f, 0.f, 0, 0, 0.f, 0, 1.077f, 0.5f, CT_OCTUP,   "OITAVA +1"},
  {"Grave com Glide", OS_WT,    2.f, 0, 0,   0.5f, 0.f,   FT_LP24, 350, 0.45f, 2.0f, 0, 0,   300, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.2f, 0.10f, 0, 0.15f, 0.f, 0, 0, 0.f, 90, 1.674f, 0.f, CT_SLIDE,   "SLIDE"},
  {"Saw Squelch",     OS_WT,    2.f, 0, 0,   0.f,  0.f,   FT_LP24, 160, 0.68f, 4.2f, 0, 0,   260, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.10f, 0, 0.15f, 0.f, 0, 0, 0.f, 0, 1.580f, 0.f, CT_ENV,     "ENVELOPE"},
  {"Square + Sub",    OS_WT,    3.f, 0, 0,   0.6f, 0.f,   FT_LP24, 200, 0.55f, 3.4f, 0, 0,   280, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.10f, 0, 0.1f, 0.f, 0, 0, 0.f, 0, 1.562f, 0.f, CT_SUB,     "SUB"},
  {"Auto Filtro",     OS_WT,    2.f, 0, 0,   0.3f, 0.f,   FT_LP24, 140, 0.65f, 0.f, 4.0f, 0, 300, 0, 0, 0, 0,  0, 0,    0, 0, L_TRI,  0, 0.5f,  0, 2,   0.6f, 0.10f, 0, 0.2f, 0.f, 0, 0, 0.f, 0, 1.383f, 0.f, CT_LFO,     "PROFUND."},
  {"PWM",             OS_PWM,   0.5f, 0, 1.f, 0.f,  0.f,   FT_LP24, 600, 0.25f, 1.5f, 0, 0,   400, 0, 0, 0, 0,  0, 0,    0, 0, L_TRI,  0, 0.25f, 0, 5,   0.f, 0.05f, 0, 0.1f, 0.f, 0, 0, 0.f, 0, 1.429f, 0.f, CT_LFO,     "PWM"},
  {"Acid 303",        OS_WT,    2.4f, 0, 0,  0.f,  0.f,   FT_LP24, 140, 0.8f, 4.5f, 0, 0,    180, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.35f, 2, 0.1f, 0.f, 0, 0, 1.f, 70, 0.820f, 0.f, CT_ACCENT,  "ACCENT"},
  {"Pad Arco",        OS_SUPER, 2.f, 0, 0,   0.f,  0.006f,FT_LP24, 900, 0.2f, 0.f, 0.6f, 0,  600, 0, 0, 0, 0,  0, 0,    0, 0, L_TRI,  0, 0.125f,0, 380, 0.6f, 0.f, 0, 0.2f, 0.f, 0, 0, 0.f, 0, 2.173f, 0.f, CT_ATTACK,  "ENTRADA"},
  {"Sub Gordo",       OS_WINDOW,0.f, 0, 0,   0.f,  0.f,   FT_LP24, 900, 0.f, 0.f, 0, 0,      300, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 2,   0.f, 0.25f, 0, 0.f, 0.f, 0, 0, 0.f, 0, 0.885f, 0.f, CT_WIDTH,   "GORDURA"},
  {"Onda Analogica",  OS_FUZZ,  0.f, 0, 0,   0.6f, 0.f,   FT_LP24, 600, 0.3f, 2.0f, 0, 0,    250, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE, 0, 1.f,   0, 1,   0.f, 0.30f, 0, 0.1f, 0.f, 0, 0, 0.f, 0, 0.901f, 0.f, CT_ENV,     "SOBE/DESCE"},
};

// DUBSTEP: wobbles com fraseado, vozes, quedas e subidas de afinação
static const Patch DUBSTEP[14] = {
  //name             osc        wt  wtE wtL   sub  det    filt        cut  reso  cE  cL   cW  dec  vow vE  vL   vW  peS  peMs pL ris lfoS        pat lm   aL   att sus  drv  dt comp subL fmI fmE acc sld gain   oct  ctrl        nome do CTRL
  {"Wobble Reese",    OS_REESE, 2.f, 0, 1.5f, 0.f, 0.007f,FT_LP24,   110, 0.55f, 0, 5.0f, 0, 300, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.55f, 0, 0.6f, 0.55f, 0, 0, 0.f, 0, 0.733f, 0.f, CT_DETUNE,  "DETUNE"},
  {"Wub Fraseado",    OS_SUPER, 2.f, 0, 2.f,  0.f, 0.009f,FT_LP24,   120, 0.5f, 0, 5.2f, 0,  300, 0, 0, 0, 0,  0, 0,    0, 0, L_WUB,      1, 1.f, 0, 2,   1.f, 0.5f, 0, 0.6f, 0.5f, 0, 0, 0.f, 0, 0.772f, 0.f, CT_PATTERN, "PADRAO"},
  {"Hardstyle Kick",  OS_KICK,  0.f, 0, 0,    0.f, 0.f,   FT_LP24,  3200, 0.25f, 0.6f, 0, 0, 420, 0, 0, 0, 0,  0, 0,    0, 0, L_SINE,     0, 1.f, 0, 1,   1.f, 0.82f, 2, 0.7f, 0.f, 0, 0, 0.f, 0, 0.900f, 0.f, CT_PUNCH,   "PUNCH"},
  {"Rawstyle Kick",   OS_KICK,  0.f, 0, 0,    0.f, 0.f,   FT_LP24,   900, 0.78f, 2.6f, 0, 0, 380, 0, 0, 0, 0,  0, 0,    0, -9.f, L_SINE,  0, 1.f, 0, 1,   1.f, 0.95f, 1, 0.8f, 0.f, 0, 0, 0.f, 0, 1.000f, 0.f, CT_PUNCH,   "PUNCH"},
  {"Talk",            OS_WT,    2.5f,0, 1.5f, 0.f, 0.f,   FT_FORMANT,400, 0.55f, 0, 0, 0,    300, 1, 0, 2.6f, 0, 0, 0,   0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.6f, 0, 0.5f, 0.5f, 0, 0, 0.f, 0, 0.702f, 0.f, CT_VOWEL,   "VOGAL"},
  {"Yoi",             OS_SYNC,  2.f, 0, 0,    0.f, 0.f,   FT_FORMANT,400, 0.6f, 0, 0, 0,     220, 0, 4.f, 0, 0, 0, 0,    0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.7f, 1, 0.6f, 0.5f, 0, 0, 0.f, 0, 1.067f, 0.f, CT_VSPAN,   "TAMANHO"},
  {"Growl",           OS_FM,    2.f, 0, 0,    0.f, 0.f,   FT_FORMANT,400, 0.5f, 0, 0, 0,     300, 0.6f, 0, 0.5f, 2.2f, 0, 0, 0, 0, L_SINE, 6, 4.f, 0, 2,   1.f, 0.65f, 1, 0.6f, 0.5f, 2.5f, 1.5f, 0.f, 0, 1.041f, 0.f, CT_FM, "FM"},
  {"Neuro",           OS_NEURO, 7.f, 1.f, 0.f,0.f, 0.f,   FT_LP24,  1400, 0.35f, 1.5f, 1.5f, 0, 260, 0, 0, 0, 0, 0, 0,  0, 0, L_SH,       0, 2.f, 0, 2,   1.f, 0.75f, 1, 0.7f, 0.55f, 2.2f, 2.5f, 0.f, 0, 1.070f, 0.f, CT_COMB, "METAL"},
  {"Screech",         OS_SYNC,  2.f, 0, 0,    0.f, 0.f,   FT_BP12,  1200, 0.7f, 1.2f, 0, 0,  350, 0, 0, 0, 0, 12, 0,    0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.8f, 0, 0.6f, 0.45f, 0, 0, 0.f, 0, 0.748f, 0.f, CT_SYNC,    "GRITO"},
  {"Woop",            OS_WT,    2.5f,0, 0,    0.f, 0.f,   FT_LP24,   250, 0.5f, 2.f, 0, 0,   250, 0, 0, 0, 0,-12, 110,  0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.5f, 0, 0.5f, 0.55f, 0, 0, 0.f, 0, 0.529f, 0.f, CT_PITCH,   "SUBIDA"},
  {"Lazer",           OS_WT,    3.f, 0, 0,    0.f, 0.f,   FT_LP24,   900, 0.5f, 2.f, 0, 0,   120, 0, 0, 0, 0, 30, 70,   0, 0, L_SINE,     0, 1.f, 0, 2,   1.f, 0.55f, 1, 0.5f, 0.5f, 0, 0, 0.f, 0, 1.027f, 0.f, CT_PITCH,   "QUEDA"},
  {"Skrilla",        OS_FM,    2.f, 0, 0,    0.f, 0.f,    FT_FORMANT,400, 0.6f, 0, 0, 0,    160, 0.5f, 3.f,  1.2f, 0,   0, 0,    0,     0, L_SINE,     6, 2.f,   0,   2, 1.f, 0.85f, 1, 0.7f, 0.5f, 3.0f, 2.5f, 0.f, 0, 1.133f, 0.f, CT_FM,      "RASGO",  0.f, 0.25f, 0.f},
  {"808 Drop",        OS_808,   0.f, 0, 0,    0.f, 0.f,   FT_LP24,  3000, 0.f, 0, 0, 0,      300, 0, 0, 0, 0, 18, 45,   0, 0, L_SINE,     0, 1.f, 0, 2,   0.f, 0.3f, 0, 0.3f, 0.f, 0, 0, 0.f, 0, 0.842f, 0.f, CT_PITCH,   "QUEDA"},
  {"Stutter",         OS_REESE, 2.f, 0, 1.f,  0.f, 0.007f,FT_LP24,   400, 0.45f, 0, 2.5f, 0, 300, 0, 0, 0, 0, 0, 0,     0, 0, L_SQUARE,   0, 2.f, 1.f, 2, 1.f, 0.6f, 0, 0.5f, 0.55f, 0, 0, 0.f, 0, 0.996f, 0.f, CT_CHOP,   "CORTE"},
};

// RIDDIM / TEAROUT: wubs modernos, tiros, yoinks e flangers (pedidos do usuário e o vídeo "10 Dubstep Basses")
static const Patch RIDDIM[14] = {
  //name            osc        wt  wtE wtL   sub  det     filt        cut  reso  cE   cL   cW  dec  vow  vE    vL    vW  peS  peMs  pL     ris lfoS        pat lm     aL   att sus  drv  dt comp subL  fmI  fmE  acc sld  gain  oct  ctrl        nome      flange fmul stab
  {"Wibbler Wub",    OS_FM,    2.f, 0, 0,    0.f, 0.f,    FT_FORMANT,400, 0.55f, 0, 0, 0,   300, 1.5f, 0,   2.0f, 0,   0, 0,    0.25f, 0, L_TRI,      0, 3.f,   0,   2, 1.f, 0.7f,  1, 0.6f, 0.5f, 2.0f, 1.0f, 0.f, 0, 1.061f, 0.f, CT_LFO,     "WIBBLE", 0.f, 0.25f, 0.f},
  {"Vii Wub",        OS_SUPER, 2.5f,0, 0,    0.f, 0.006f, FT_FORMANT,400, 0.55f, 0, 0, 0,   300, 4.f,  0,  -3.5f, 0,   0, 0,    0,     0, L_SINE,     0, 1.f,   0,   2, 1.f, 0.6f,  0, 0.6f, 0.5f, 0,    0,    0.f, 0, 0.694f, 0.f, CT_VSPAN,   "VOGAL",  0.f, 0.25f, 0.f},
  {"Flanjet",        OS_REESE, 2.5f,0, 0,    0.f, 0.004f, FT_LP24,   800, 0.4f, 0, 1.5f, 0, 300, 0,    0,   0,    0,   0, 0,    0,     0, L_SINE,     0, 0.5f,  0,   2, 1.f, 0.6f,  0, 0.6f, 0.5f, 0,    0,    0.f, 0, 0.804f, 0.f, CT_FLANGE,  "JATO",   0.85f,0.25f, 0.f},
  {"Future Riddim",  OS_WT,    3.f, 0, 0,    0.f, 0.f,    FT_LP24,   300, 0.55f, 0, 3.5f, 0, 300, 0,    0,   0,    0,   0, 0,    0,     0, L_WUB,      0, 1.f,   0.3f,2, 1.f, 0.4f,  0, 0.6f, 0.5f, 0,    0,    0.f, 120,0.707f, 0.35f, CT_SLIDE, "SLIDE",  0.f, 0.25f, 0.f},
  {"Aphex",          OS_SYNC,  2.f, 0, 0,    0.f, 0.f,    FT_LP24,   180, 0.86f, 4.2f, 2.2f, 0, 120, 0, 0, 0, 0,  0, 0, 0.35f, 0, L_SH, 0, 2.f, 0, 1, 1.f, 1.0f, 1, 0.75f, 0.45f, 0, 0, 1.f, 30, 0.80f, 0.f, CT_CRUSH, "CRUSH", 0.f, 0.25f, 0.f, 0.55f},
  {"Jug",            OS_SYNC,  2.f, 0, 0,    0.f, 0.f,    FT_FORMANT,400, 0.55f, 0, 0, 0,   120, 0,    2.f,  0,    0,   0, 0,    0,     0, L_SINE,     0, 1.f,   0,   2, 1.f, 0.8f,  2, 0.7f, 0.5f, 0,    0,    0.f, 0, 0.753f, 0.f, CT_VOWEL,   "VOGAL",  0.f, 0.25f, 0.f},
  {"Yoy",            OS_WT,    7.f, 0, 1.f,  0.f, 0.f,    FT_FORMANT,400, 0.6f, 0, 0, 0,    200, 1.f,  3.f,  0.8f, 0,   0, 0,    0,     0, L_SINE,     0, 1.f,   0,   2, 1.f, 0.7f,  1, 0.6f, 0.5f, 0,    0,    0.f, 0, 1.061f, 0.f, CT_VSPAN,   "TAMANHO",0.f, 0.25f, 0.f},
  {"Tearout Gun",    OS_SYNC,  2.f, 0, 0,    0.f, 0.f,    FT_LP24,  2000, 0.5f, 2.f, 0, 0,   90, 0,    0,   0,    0,   7, 25,   0,     0, L_SINE,     0, 1.f,   0,   1, 1.f, 0.9f,  1, 0.8f, 0.5f, 0,    0,    0.f, 0, 1.305f, 0.f, CT_STAB,    "TIRO",   0.f, 0.25f, 110.f},
  {"Sustain Vibrato",OS_REESE, 2.f, 0, 0,    0.f, 0.006f, FT_LP24,   500, 0.35f, 0, 0, 0,   300, 0,    0,   0,    0,   0, 0,    0.35f, 0, L_SINE,     0, 1.25f, 0,   2, 1.f, 0.55f, 0, 0.6f, 0.5f, 0,    0,    0.f, 0, 0.773f, 0.f, CT_SIREN,   "VIBRATO",0.f, 0.25f, 0.f},
  {"Yoink",          OS_WT,    3.f, 0, 0,    0.4f,0.f,    FT_LP24,   250, 0.6f, 3.5f, 0, 0, 160, 0,    0,   0,    0,  -7, 45,   0,     0, L_SINE,     0, 1.f,   0,   2, 1.f, 0.75f, 2, 0.7f, 0.5f, 0,    0,    0.f, 0, 0.607f, 0.f, CT_PITCH,   "YOINK",  0.f, 0.25f, 0.f},
  {"Color Yoink",    OS_SUPER, 2.f, 0, 0,    0.f, 0.008f, FT_LP24,   700, 0.3f, 2.f, 0, 0,  220, 0,    0,   0,    0,  -5, 50,   0,     0, L_SINE,     0, 1.f,   0,   2, 1.f, 0.35f, 0, 0.5f, 0.4f, 0,    0,    0.f, 0, 0.854f, 0.5f, CT_DETUNE,  "COR",    0.f, 0.25f, 0.f},
  {"Riddim Square",  OS_WT,    3.f, 0, 0,    0.f, 0.f,    FT_LP24,   180, 0.6f, 0, 4.5f, 0, 300, 0,    0,   0,    0,   0, 0,    0,     0, L_WUB,      3, 1.f,   0,   2, 1.f, 0.7f,  2, 0.7f, 0.5f, 0,    0,    0.f, 0, 0.700f, 0.f, CT_PATTERN, "PADRAO", 0.f, 0.25f, 0.f},
  {"Tearout Growl",  OS_NEURO, 8.f, 0, 0,    0.f, 0.f,    FT_FORMANT,400, 0.55f, 0, 0, 0,   260, 1.f,  0,   2.f,  0,   0, 0,    0,     0, L_SQUARE,   6, 2.f,   0,   2, 1.f, 0.9f,  1, 0.7f, 0.5f, 2.5f, 2.0f, 0.f, 0, 1.102f, 0.f, CT_FM,      "FM",     0.f, 0.25f, 0.f},
  {"Flange Reese",   OS_REESE, 2.f, 0, 0,    0.f, 0.009f, FT_LP24,   600, 0.3f, 0, 0.8f, 0, 300, 0,    0,   0,    0,   0, 0,    0,     0, L_SINE,     0, 0.5f,  0,   2, 1.f, 0.7f,  0, 0.6f, 0.5f, 0,    0,    0.f, 0, 0.808f, 0.f, CT_FLANGE,  "JATO",   0.7f, 0.125f,0.f},
};

// Controles do pedal (como os do SYB-5 / Bass Mono Synth)
struct Controls
{
  int patch = 0;           // MODO 0..13
  int bank = 0;            // BANCO: 0 CLASSIC, 1 DUBSTEP, 2 RIDDIM
  float freq = 0.5f;       // FREQ 0..1 (0,5 = do patch; ±3 oitavas; nos modos de vogal desloca a vogal)
  float res = 0.5f;        // RES 0..1 (0,5 = do patch)
  float rate_ms = 0.f;     // DECAY/RATE: 0 = do patch; nos modos com LFO = duração da unidade (sincronizada);
                           //             nos modos com envelope = tempo da queda; >= 1700 ms (Bar) = filtro parado
  float ctrl = 0.5f;       // CTRL 0..1 (o parâmetro especial de cada modo; 0,5 = do patch)
  float attack_ms = 0.f;   // avançado: 0 = do patch
  float glide_ms = 0.f;    // avançado: 0 = do patch (o glide do patch só vale nas notas ligadas)
  float drive = 0.f;       // avançado: 0..1 somado ao do patch
  float sub = 0.f;         // SUB: seno pesado por baixo (0..1), sempre entre 30 e 80 Hz
  float octave = 0.f;      // OITAVA: camada uma oitava abaixo, passa pelo filtro e pela distorção (0..1)
  int sens = 0;            // SENS do ataque: 0 MÉDIA (padrão), 1 BAIXA, 2 MÍNIMA (só palhetada clara), 3 ALTA (pega nota leve)
  float bpm = 120.f;       // só quando rate_ms = 0
  bool gate_auto = true;   // gate aprende o nível médio da palhetada
  float gate_db = -55.f;   // usado quando gate_auto = false
  bool instant = true;
  float lowest_hz = 22.f;
};

struct Stats
{
  uint32_t onsets = 0, locks = 0, damps = 0, jumps = 0, readings = 0;
  uint32_t on_rise = 0, on_dip = 0, on_hf = 0;   // motivo de cada ataque (diagnóstico)
  float last_reading = 0, last_conf = 0;
};

class SynthStarcz
{
public:
  Controls c;
  Stats st;

  void init(float fs_)
  {
    fs = fs_;
    wavetables().build();
    trk.init(fs);
    hp_in.highpass(21.f, fs, 0.7071f);
    f_fast.set(0.5f, 8.f, fs);
    f_on.set(0.5f, 40.f, fs);
    f_slow.set(25.f, 120.f, fs);
    f_amp.set(2.f, 70.f, fs);
    f_inst.set(0.5f, 30.f, fs);
    f_comp.set(1.f, 80.f, fs);
    li1.lowpass(150.f, fs, 0.5412f);
    li2.lowpass(150.f, fs, 1.3066f);
    cmp_fc = 150.f;
    dc_out.highpass(18.f, fs, 0.7071f);
    sub_lp.lowpass(120.f, fs, 0.7071f);
    post_lp.lowpass(9000.f, fs, 0.7071f);
    click_hp.highpass(2500.f, fs, 0.7071f);
    oct_lp1.lowpass(250.f, fs, 0.5412f); oct_lp2.lowpass(250.f, fs, 1.3066f);
    hf1.highpass(1500.f, fs, 0.7071f); hf2.highpass(1500.f, fs, 0.7071f);
    f_hf.set(0.3f, 12.f, fs); f_hfs.set(30.f, 200.f, fs);
    std::memset(comb, 0, sizeof(comb));
    std::memset(fl_buf, 0, sizeof(fl_buf));
    lad.clear();
    lad.set(200.f, fs, 0.f);
    stt = IDLE; gate = note_on = was_locked = false; xf = xf_target = 1.f; rel = rel_target = 0.f;
    swell = 1.f; fenv = 0.f; voice_gate = 0.f;
    E = patch();
  }

  void process(const float* in, float* out, int n)
  {
    for (int i = 0; i < n; ++i) out[i] = tick(in[i]);
  }

  const Patch& patch() const { return (c.bank == 2 ? RIDDIM : (c.bank ? DUBSTEP : CLASSIC))[c.patch < 0 ? 0 : (c.patch > 13 ? 13 : c.patch)]; }
  float sounding_freq() const { return note_on ? fcur : 0.f; }
  float synth_gain() const { return amp_dbg; }
  int state() const { return stt; }
  float crossfade() const { return xf; }
  float gate_level_db() const { return 20.f * std::log10(std::fmax(gthr, 1e-6f)); }
  float instant_gain() const { return inst_g; }

private:
  enum { IDLE = 0, ACQ = 1, LOCK = 2 };
  float fs = 48000.f;
  Tracker trk;
  Biquad hp_in, li1, li2, dc_out, sub_lp, post_lp, hf1, hf2;
  Follower f_hf, f_hfs;   // transiente da palhetada (agudos do ataque)
  Follower f_fast, f_slow, f_amp, f_inst, f_on, f_comp;
  Ladder lad;
  Svf fm1, fm2, fm3;
  Lfo lfo;
  Patch E;             // patch efetivo (patch + botões), recalculado a cada 8 amostras

  int stt = IDLE;
  bool gate = false, note_on = false, was_locked = false, legato = false, sliding = false;
  float eo_peak = 0.f, eo_min = 1.f;   // queda-e-subida do nível (re-palhetada depois de abafar ou de staccato)
  int64_t n48 = 0, last_onset = -100000, gate_low_since = 0, damp_at = -1;
  float ftarget = 110.f, fcur = 110.f, flast_note = 0.f;
  float acq_prev = 0.f; int acq_agree = 0;
  float med[3] = {0, 0, 0}; int med_i = 0;
  float conf_avg = 0.05f;
  float jump_f = 0.f; int jump_n = 0; int64_t jump_t0 = 0;
  float xf = 1.f, xf_target = 1.f, xf_rate = 0.f;
  float swell = 1.f, rel = 0.f, rel_target = 0.f, voice_gate = 0.f;
  float fenv = 0.f, fenv_att = 1.f, note_peak = 1e-4f, peak_avg = 0.05f, accent = 0.f;
  float penv = 0.f, rise = 0.f;
  float lfo_v = 0.f, cut_s = 200.f, vowel = 2.f, morph = 2.f, fmidx = 1.f, pmul = 1.f;
  float sx = 0.5f, sx_s = 0.5f, reso_s = 0.3f, drv_s = 0.f, gain_s = 1.f; // [mx5-v92 Falcao] suavizacao de controles
  int last_bank = -1, last_patch = -1;
  bool snap_808 = false;
  float ph = 0.f, phs[6] = {0.11f, 0.37f, 0.53f, 0.71f, 0.89f, 0.23f}; int subf = 0;
  float comb[2048]; int comb_i = 0;
  int cmp_s = -1, isub = 1; float last_y = 0.f, cmp_fc = 0.f;
  double last_edge = -1.0, edge_int = 0.0;
  int inst_edges = 0; bool inst_ok = false; float inst_g = 0.f;
  int ctl = 0, ftype = 0;
  bool formant = false; float vg1 = 1.f, vg2 = 0.5f, vg3 = 0.25f;
  float gthr = 0.002f, amp_dbg = 0.f, drive_eff = 0.f, cgain = 1.f;
  float ef_hist[128] = {0}; int efh_i = 0;
  uint32_t rng = 0x1234567u; float drift = 0.f;
  // fala "STARCZ": linha do tempo de fonemas a cada palhetada
  float sp_ms = 1e9f, sp_speed = 1.f, sp_v = 0.f, sp_n = 0.f, sp_vt = 0.f, sp_nt = 0.f;
  float sp_f[3] = {300.f, 2250.f, 3000.f}, sp_g[3] = {0.7f, 1.f, 0.6f};
  Svf nb;
  // kick (hardstyle/rawstyle)
  float kick_t = 1e9f, kph = 0.f, kick_semis = 36.f, kick_click = 1.f;
  Biquad click_hp;
  float sub_ph = 0.f;   // fase do SUB global
  int cr_n = 0; float cr_y = 0.f;   // bitcrusher
  Biquad oct_lp1, oct_lp2;   // OITAVA depois do filtro (fundo garantido)
  float fl_buf[1024]; int fl_i = 0; float fl_ph = 0.f, fl_du = 0.f;   // flanger (jato)

  inline float noise()
  {
    rng = rng * 1664525u + 1013904223u;
    return ((rng >> 9) * (1.f / 4194304.f)) - 1.f;
  }
  inline float saw(float t, float dt) { return 2.f * t - 1.f - blep(t, dt); }
  inline float sq(float t, float dt) { return (t < 0.5f ? 1.f : -1.f) + blep(t, dt) - blep(wrap1(t + 0.5f), dt); }
  inline float pulse(float t, float dt, float w) { return (t < w ? 1.f : -1.f) + blep(t, dt) - blep(wrap1(t + 1.f - w), dt) + (2.f * w - 1.f); }
  bool uses_instant() const { return (c.instant && E.osc != OS_808 && E.osc != OS_KICK && !(E.pe_semis != 0.f)) || E.osc == OS_FUZZ; }

  void onset()
  {
    ++st.onsets;
    legato = note_on && rel > 0.5f && stt == LOCK;
    sliding = false;
    eo_peak = 0.f; eo_min = 1.f;
    last_onset = n48;
    trk.onset_t = trk.t + 12;
    if (stt == LOCK) flast_note = fcur;
    stt = ACQ; acq_agree = 0; jump_n = 0;
    fenv_att = 0.f;
    if (note_peak > 1e-3f) peak_avg += 0.3f * (note_peak - peak_avg);
    note_peak = 1e-4f;
    if (E.attack_ms > 4.f || !note_on) swell = 0.f;
    rel_target = 1.f; damp_at = -1;
    lfo.reset();
    sp_ms = 0.f;
    kick_t = 0.f; kph = 0.f;
    rise = 0.f;
    penv = 1.f;
    inst_edges = 0; inst_ok = false;   // nota morta: o ataque instantâneo só soa com altura de verdade
    if (uses_instant())
    {
      xf_target = 0.f; xf_rate = 1.f / (0.002f * fs);
      note_on = true;
    }
    else if (E.osc == OS_KICK)
    { // o kick bate na palhetada; a cauda se afina quando a nota trava
      xf = xf_target = 1.f;
      note_on = true; voice_gate = 1.f;
    }
    else if (E.osc == OS_808 && fcur > 0.f)
    { // 808: bate na palhetada com a nota anterior (a queda de afinação disfarça); quando trava, só corrige a altura
      xf = xf_target = 1.f;
      note_on = true; voice_gate = 1.f;
    }
  }

  void lock(float f)
  {
    ++st.locks;
    stt = LOCK;
    ftarget = f;
    const float gl = c.glide_ms > 0.5f ? c.glide_ms : 0.f;   // na palhetada nova só o GLIDE avançado desliza
    snap_808 = (E.osc == OS_808 && was_locked && n48 - last_onset < (int64_t)(0.1f * fs));
    if (!was_locked || (gl < 1.f && !snap_808) || flast_note <= 0.f) fcur = f;
    else if (!snap_808) fcur = flast_note;
    was_locked = true;
    med[0] = med[1] = med[2] = f; med_i = 0;
    if (last_edge > 0)
    {
      const double since = (double)n48 - last_edge;
      ph = wrap1((float)(since * f / fs));
    }
    accent = clampf((note_peak / std::fmax(peak_avg, 1e-4f) - 1.f) * 1.5f, 0.f, 1.f) * E.accent;
    if (!(E.osc == OS_808 && n48 - last_onset < (int64_t)(0.1f * fs))) penv = 1.f;   // 808 já bateu na palhetada
    if (uses_instant() && E.osc != OS_FUZZ) { xf_target = 1.f; xf_rate = 1.f / (0.015f * fs); }
    else { xf = xf_target = 1.f; }
    note_on = true;
  }

  void handle_reading(float f, float cf)
  {
    ++st.readings; st.last_reading = f; st.last_conf = cf;
    if (stt == ACQ)
    {
      if (acq_agree > 0 && std::fabs(semis(f, acq_prev)) < 0.35f) ++acq_agree;
      else acq_agree = 1;
      acq_prev = f;
      // nota aguda logo na palhetada costuma ser harmonico do ataque (no grave soava como 2a batida): pede mais leituras
      // leitura aguda com o grave (abaixo de 150 Hz) ainda forte: é harmônico do ataque de nota grave; espera o período certo
      if (f > 200.f && f_inst.v > 0.5f * f_amp.v && n48 - last_onset < (int64_t)(0.06f * fs)) return;
      if (acq_agree >= 2) lock(f);
      return;
    }
    if (stt != LOCK || damp_at >= 0) return;
    if (cf > std::fmax(0.2f, 3.f * conf_avg)) return;
    conf_avg += 0.1f * (cf - conf_avg);
    const float dj = semis(f, ftarget);
    if (std::fabs(dj) < 0.75f)
    {
      med[med_i] = f; med_i = (med_i + 1) % 3;
      const float a = med[0], b = med[1], m = med[2];
      ftarget = a > b ? (b > m ? b : (a > m ? m : a)) : (a > m ? a : (b > m ? m : b));
      jump_n = 0;
    }
    else
    {
      if (f_amp.v < 0.3f * note_peak || cf > 0.1f) { jump_n = 0; return; }
      if (jump_n > 0 && std::fabs(semis(f, jump_f)) < 0.35f) ++jump_n;
      else { jump_f = f; jump_n = 1; jump_t0 = n48; }
      const bool octave = std::fabs(std::fabs(dj) - 12.f) < 0.5f;
      const int need = cf < 0.05f ? (octave ? 6 : 3) : (octave ? 10 : 5);
      // salto para um harmônico exato da nota (x2..x8) costuma ser o ataque da corda, não nota nova: precisa durar mais
      const float r = f / ftarget, rk = std::round(r);
      const bool harm = rk >= 2.f && rk <= 8.f && std::fabs(12.f * std::log2(r / rk)) < 0.5f;
      const int64_t dur = (int64_t)((harm ? 0.035f : 0.006f) * fs);
      if (jump_n >= need && n48 - jump_t0 >= dur)
      {
        ++st.jumps;
        flast_note = fcur; ftarget = f; jump_n = 0; sliding = true;
        med[0] = med[1] = med[2] = f;
      }
    }
  }

  // Fonemas de "STARCZ" falado "is-TAR-quis": duração (ms), vozeado, ruído, faixa do ruído (Hz), formantes F1 F2 F3 e pesos
  void speech_control(float blk)
  {
    struct Ph { float ms, v, n, lo, hi, f1, f2, f3, g1, g2, g3; };
    static const Ph W0[] = {
      {55, 0.8f, 0.0f, 1000, 3000, 300, 2250, 3000, 0.7f, 1.0f, 0.6f},   // I (curto)
      {85, 0.f, 1.0f, 4500, 9500, 300, 2250, 3000, 1.f, 1.f, 1.f},       // S
      {26, 0.f, 0.0f, 3000, 6000, 400, 1700, 2600, 1.f, 1.f, 1.f},       // T (fecha)
      {12, 0.f, 0.9f, 3000, 7000, 600, 1700, 2600, 1.f, 1.f, 1.f},       // T (estalo)
      {190, 1.f, 0.0f, 1000, 3000, 850, 1300, 2700, 1.0f, 0.75f, 0.3f},  // A (aberto)
      {30, 0.55f, 0.0f, 1000, 3000, 420, 1500, 2500, 0.8f, 0.6f, 0.3f},  // R (toque)
      {34, 0.f, 0.0f, 1500, 4000, 350, 2000, 2700, 1.f, 1.f, 1.f},       // K (fecha)
      {22, 0.f, 0.9f, 1300, 3800, 350, 2000, 2700, 1.f, 1.f, 1.f},       // K (estalo)
      {95, 0.9f, 0.0f, 1000, 3000, 300, 2250, 3000, 0.7f, 1.0f, 0.6f},   // I
      {120, 0.f, 0.9f, 4500, 9500, 300, 2250, 3000, 1.f, 1.f, 1.f},      // S (final)
    };
    // "JOHN" falado "djón"
    static const Ph W1[] = {
      {30, 0.f, 0.0f, 2000, 5000, 300, 1900, 2600, 1.f, 1.f, 1.f},       // DJ (fecha)
      {18, 0.f, 0.9f, 2000, 5000, 300, 1900, 2600, 1.f, 1.f, 1.f},       // DJ (estalo)
      {60, 0.45f, 0.6f, 1800, 4500, 300, 1900, 2600, 0.8f, 1.0f, 0.6f},  // J (zumbido com voz)
      {230, 1.f, 0.0f, 1000, 3000, 600, 900, 2500, 1.0f, 0.7f, 0.25f},   // O (aberto, "ó")
      {170, 0.65f, 0.0f, 1000, 3000, 280, 1300, 2500, 1.0f, 0.2f, 0.12f},// N (nasal)
    };
    const bool john = E.pattern == 1;
    const Ph* W = john ? W1 : W0;
    const int N = john ? (int)(sizeof(W1) / sizeof(W1[0])) : (int)(sizeof(W0) / sizeof(W0[0]));
    sp_ms += blk * 1000.f * sp_speed;
    float acc = 0.f; int k = 0;
    for (; k < N && sp_ms >= acc + W[k].ms; ++k) acc += W[k].ms;
    if (k >= N) { sp_vt = 0.f; sp_nt = 0.f; }
    else
    {
      const Ph& a = W[k];
      sp_vt = a.v; sp_nt = a.n;
      const float tf = 1.f - std::exp(-blk / 0.010f);   // coarticulação ~10 ms
      sp_f[0] += tf * (a.f1 - sp_f[0]); sp_f[1] += tf * (a.f2 - sp_f[1]); sp_f[2] += tf * (a.f3 - sp_f[2]);
      sp_g[0] += tf * (a.g1 - sp_g[0]); sp_g[1] += tf * (a.g2 - sp_g[1]); sp_g[2] += tf * (a.g3 - sp_g[2]);
      const float cn = std::sqrt(a.lo * a.hi) * std::exp2((c.freq - 0.5f) * 1.5f);
      nb.set(cn, fs, cn / (a.hi - a.lo) + 0.5f);
    }
    const float sh = std::exp2((c.freq - 0.5f) * 1.2f);   // FREQ: voz mais grave/aguda
    const float q = 6.f + 10.f * clampf(E.reso + (c.res - 0.5f) * 0.9f, 0.f, 1.f);
    fm1.set(sp_f[0] * sh, fs, q); fm2.set(sp_f[1] * sh, fs, q * 1.2f); fm3.set(sp_f[2] * sh, fs, q * 1.4f);
  }

  void set_vowel(float v, float q)
  {
    static const float F[5][3] = {{325, 700, 2530}, {450, 800, 2830}, {800, 1150, 2900}, {400, 1700, 2700}, {300, 2200, 3000}};
    static const float A[5][3] = {{1.f, 0.5f, 0.2f}, {1.f, 0.6f, 0.25f}, {1.f, 0.7f, 0.3f}, {1.f, 0.45f, 0.35f}, {1.f, 0.4f, 0.35f}};
    const int i = clampi((int)v, 0, 3); const float t = clampf(v - i, 0.f, 1.f);
    float f[3];
    for (int k = 0; k < 3; ++k) f[k] = F[i][k] * std::pow(F[i + 1][k] / F[i][k], t);
    vg1 = A[i][0] + t * (A[i + 1][0] - A[i][0]);
    vg2 = A[i][1] + t * (A[i + 1][1] - A[i][1]);
    vg3 = A[i][2] + t * (A[i + 1][2] - A[i][2]);
    fm1.set(f[0], fs, q); fm2.set(f[1], fs, q * 1.2f); fm3.set(f[2], fs, q * 1.4f);
  }

  // patch efetivo = patch + CTRL + DECAY/RATE + avançados
  void apply_controls()
  {
    const Patch& B = patch();
    E = B;
    const float x = clampf(c.ctrl, 0.f, 1.f), x2 = 2.f * x;
    sx = 0.5f;
    switch (B.ctrl)
    {
      case CT_ENV: E.cut_env = B.cut_env * (4.f * x - 1.f); E.wt_env = B.wt_env * x2; break;
      case CT_SUB: E.sub = clampf(x2 * (B.sub > 0.f ? B.sub : 0.5f), 0.f, 1.f); break;
      case CT_PW: E.wt = 0.5f - 0.45f * x; break;
      case CT_DETUNE: E.detune = B.detune * x2 * x2 * 0.5f + 0.0005f; break;
      case CT_OCTUP: E.octup = x; break;
      case CT_SLIDE: E.slide_ms = (B.slide_ms > 0.f ? B.slide_ms : 150.f) * x2 * x2 * 0.5f; break;
      case CT_LFO: E.cut_lfo = B.cut_lfo * x2; E.wt_lfo = B.wt_lfo * x2; E.vowel_lfo = B.vowel_lfo * x2; E.pitch_lfo = B.pitch_lfo * x2; break;
      case CT_FLANGE: E.flange = clampf(B.flange * x2, 0.f, 1.f); break;
      case CT_CRUSH: E.crush = clampf(B.crush * x2, 0.f, 1.f); break;
      case CT_STAB: E.stab_ms = B.stab_ms * std::pow(4.f, x2 - 1.f); break;
      case CT_ACCENT: E.accent = B.accent * x2; break;
      case CT_ATTACK: E.attack_ms = std::fmax(2.f, B.attack_ms * std::pow(5.f, x2 - 1.f)); break;
      case CT_WIDTH: case CT_COMB: case CT_SYNC: sx = x; break;
      case CT_PATTERN: E.pattern = clampi((int)std::lround(x * 6.f), 0, 6); break;
      case CT_MORPH: E.wt = clampf(B.wt + (x - 0.5f) * 7.f, 0.f, 8.f); break;
      case CT_SHAPE: { static const int sh[7] = {L_SINE, L_TRI, L_SAW_DOWN, L_SAW_UP, L_SQUARE, L_WUB, L_SH}; E.lfo_shape = sh[clampi((int)std::lround(x * 6.f), 0, 6)]; break; }
      case CT_VOWEL: E.vowel = clampf(B.vowel + (x - 0.5f) * 4.f, 0.f, 4.f); break;
      case CT_VSPAN: E.vowel_env = B.vowel_env * x2; E.vowel_lfo = B.vowel_lfo * x2; E.vowel_wah = B.vowel_wah * x2; break;
      case CT_FM: E.fm_index = B.fm_index * x2; E.fm_env = B.fm_env * x2; break;
      case CT_PITCH: E.pe_semis = B.pe_semis * x2; break;
      case CT_SIREN: E.pitch_lfo = B.pitch_lfo * x2; E.riser = B.riser * x2; break;
      case CT_PUNCH: kick_semis = 36.f * x2; kick_click = x2; break;
      case CT_SPEED: sp_speed = std::exp2((x - 0.5f) * 2.f); break;
      case CT_CHOP: E.lfo_mult = B.lfo_mult * std::exp2((float)(clampi((int)std::lround(x * 3.f), 0, 3) - 1)); break;
    }
    // DECAY/RATE: nos modos com LFO vira velocidade; nos outros, tempo da queda (no máximo: filtro parado)
    if (c.rate_ms > 1.f && !uses_lfo())
    {
      if (c.rate_ms >= 1700.f) { E.cut_env = 0.f; E.wt_env = 0.f; E.vowel_env = 0.f; E.fm_env = 0.f; }
      else E.decay_ms = c.rate_ms;
    }
    if (c.attack_ms > 0.5f) E.attack_ms = c.attack_ms;
    drive_eff = clampf(E.drive + c.drive * (1.f - E.drive), 0.f, 1.f);
  }
  bool uses_lfo() const { return E.cut_lfo != 0.f || E.vowel_lfo != 0.f || E.amp_lfo > 0.f || E.pitch_lfo != 0.f || E.wt_lfo != 0.f; }

  // ── a cada 8 amostras ──
  void control()
  {
    if (c.bank != last_bank || c.patch != last_patch)
    {
      last_bank = c.bank; last_patch = c.patch;
      std::memset(comb, 0, sizeof(comb));
      std::memset(fl_buf, 0, sizeof(fl_buf));
    }
    apply_controls();
    const float blk = 8.f / fs;
    // [mx5-v92 Falcao] suavizacao de botoes e ganho do patch (zero zipper / clique ao girar knobs ou trocar patch)
    sx_s += 0.15f * (sx - sx_s);
    drv_s += 0.15f * (drive_eff - drv_s);
    gain_s += 0.15f * (E.gain - gain_s);
    // glide (e correcao suave de 6 ms no 808 para nao estalar na trava da nota)
    const float gl = c.glide_ms > 0.5f ? c.glide_ms : (sliding ? E.slide_ms : (snap_808 ? 18.f : 0.f));
    if (damp_at < 0)
    {
      if (gl > 1.f)
      {
        const float k = 1.f - std::exp(-blk / (gl * 0.00033f));
        fcur = std::exp(std::log(fcur) + k * (std::log(ftarget) - std::log(fcur)));
        if (snap_808 && std::fabs(fcur - ftarget) < 0.005f * ftarget) { fcur = ftarget; snap_808 = false; }
      }
      else fcur = ftarget;
    }
    drift += 0.002f * (0.0009f * noise() - drift);
    // gate: automático (30 dB abaixo do nível médio das notas, entre −72 e −40 dB) ou fixo
    gthr = c.gate_auto ? clampf(peak_avg * 0.0316f, 0.00025f, 0.01f) : std::pow(10.f, c.gate_db / 20.f);
    trk.tmax_eff = clampi((int)std::ceil(Tracker::FSD / (std::fmax(c.lowest_hz, 20.f) * 0.97f)), 40, Tracker::TMAX);

    // envelopes
    if (fenv_att < 1.f) { fenv_att = std::fmin(1.f, fenv_att + blk / 0.0015f); fenv = std::fmax(fenv, fenv_att); }
    else fenv *= std::exp(-blk / (0.35f * E.decay_ms * 0.001f));
    if (E.pe_ms > 0.f) penv *= std::exp(-blk / (E.pe_ms * 0.001f)); else penv = 1.f;   // tempo 0 = transposição fixa
    if (note_on && damp_at < 0 && (E.osc != OS_KICK || kick_t > 60.f)) rise = clampf(rise + E.riser * blk, -12.f, 12.f);

    // LFO no tempo (unidade = DECAY/RATE, sincronizado pelo MX5; sem ele, 1/8 do bpm)
    const float unit_ms = (c.rate_ms > 1.f && uses_lfo()) ? c.rate_ms : 60000.f / std::fmax(c.bpm, 40.f) * 0.5f;
    const float du = blk * 1000.f / unit_ms * (E.pattern == 0 ? E.lfo_mult : 1.f);
    lfo_v = lfo.tick(du, E.pattern, E.lfo_shape);
    fl_du = blk * 1000.f / unit_ms * E.flange_mult / 8.f;   // por amostra
    const float wah = clampf(f_amp.v / std::fmax(note_peak, 1e-5f), 0.f, 1.f);

    const float semis_mod = E.pe_semis * penv + E.pitch_lfo * (lfo_v - 0.5f) * 2.f + rise;
    pmul = std::exp2(semis_mod / 12.f);

    morph = E.wt + E.wt_env * fenv + (E.osc == OS_PWM ? 0.f : E.wt_lfo * lfo_v);
    const float fmidx_t = E.fm_index + E.fm_env * fenv;
    fmidx += 0.25f * (fmidx_t - fmidx);

    if (E.osc == OS_SPEECH) speech_control(blk);

    // filtro
    const float key = std::pow(clampf(fcur, 25.f, 800.f) / 55.f, 0.3f);
    const float freq_oct = (c.freq - 0.5f) * 6.f;
    float m = E.cut_env * fenv * (1.f + accent) + E.cut_lfo * lfo_v + E.cut_wah * wah;
    if (E.cut_env < 0.f) m = -E.cut_env * (1.f - fenv) * (1.f + accent) + E.cut_lfo * lfo_v + E.cut_wah * wah;   // fecha e volta (ducking)
    formant = E.filt == FT_FORMANT;
    switch (E.filt)
    {
      case FT_LP12: ftype = 1; break;
      case FT_BP12: ftype = 2; break;
      case FT_BP24: ftype = 3; break;
      case FT_HP12: ftype = 4; break;
      default: ftype = 0; break;
    }
    const float reso_t = clampf(E.reso + (c.res - 0.5f) * 0.9f + 0.25f * accent, 0.f, 0.97f);
    reso_s += 0.2f * (reso_t - reso_s);
    const float reso = reso_s;
    if (formant)
    {
      const float v = clampf(E.vowel + (c.freq - 0.5f) * 3.f + E.vowel_env * (1.f - fenv) + E.vowel_lfo * lfo_v + E.vowel_wah * wah, 0.f, 4.f);
      vowel += 0.35f * (v - vowel);
      set_vowel(vowel, 5.f + 16.f * reso);
      lad.set(clampf(6000.f * std::exp2(freq_oct * 0.5f), 800.f, 16000.f), fs, 0.f);
    }
    else
    {
      const float cc = clampf(E.cutoff * key * std::exp2(freq_oct + m), 25.f, 16000.f);
      cut_s += 0.5f * (cc - cut_s);
      lad.set(E.filt == FT_NONE ? 16000.f : cut_s, fs, reso);
    }
  }

  inline float tick(float x)
  {
    ++n48;
    kick_t += 1000.f / fs;   // tempo desde a palhetada (kick, stab)
    const Patch& P = E;
    const float xin = hp_in.run(x);

    // ── envelopes, gate, ataques e abafamento ──
    const float ef = f_fast.run(xin), es = f_slow.run(xin), eo = f_on.run(xin);
    const float ea = f_amp.run(xin);
    const float hx = hf2.run(hf1.run(xin));
    const float hf = f_hf.run(hx), hfs = f_hfs.run(hx);
    if (!gate)
    {
      if (es > gthr) { gate = true; onset(); }
    }
    else
    {
      if (es < 0.5f * gthr)
      {
        if (gate_low_since == 0) gate_low_since = n48;
        if (n48 - gate_low_since > (int64_t)(0.02f * fs)) { gate = false; rel_target = 0.f; stt = IDLE; }
      }
      else gate_low_since = 0;
      if (eo >= eo_peak) { eo_peak = eo; eo_min = eo; }   // o mínimo só conta depois do pico
      else if (eo < eo_min) eo_min = eo;
      // SENS: limiares de cada nível (MÉDIA, BAIXA, MÍNIMA, ALTA)
      struct Sens { float refr_ms, rise, dip_min, dip_up, dip_lvl, hf_ratio, hf_lvl; };
      static const Sens SN[4] = {
        {60.f, 1.8f, 0.50f, 1.7f, 0.55f, 6.f, 0.05f},    // MÉDIA (padrão)
        {90.f, 2.2f, 0.40f, 2.0f, 0.60f, 10.f, 0.09f},   // BAIXA
        {130.f, 2.8f, 0.f, 99.f, 9.f, 999.f, 9.f},       // MÍNIMA: só subida forte de volume
        {40.f, 1.6f, 0.60f, 1.5f, 0.50f, 4.f, 0.03f},    // ALTA (o comportamento antigo)
      };
      const Sens& K = SN[c.sens < 0 ? 0 : (c.sens > 3 ? 3 : c.sens)];
      const bool refr = n48 - last_onset > (int64_t)(K.refr_ms * 0.001f * fs);
      if (gate && refr && eo > 2.f * gthr)
      {
        if (eo > 1.25f * es && eo > K.rise * ef_hist[(efh_i + 9) & 127]) { ++st.on_rise; onset(); }                  // subida brusca
        else if (eo_min < K.dip_min * eo_peak && eo > K.dip_up * eo_min && eo > K.dip_lvl * eo_peak) { ++st.on_dip; onset(); }  // caiu e voltou
        else if (hf > K.hf_ratio * hfs && hf > K.hf_lvl * eo) { ++st.on_hf; onset(); }                              // clique agudo
      }
      if (gate && stt == LOCK && damp_at < 0 && ef < 0.28f * es && n48 - last_onset > (int64_t)(0.06f * fs)) { damp_at = n48; ++st.damps; }
      if (damp_at >= 0 && n48 - damp_at > (int64_t)(0.022f * fs)) rel_target = 0.f;   // abafou: corta (margem curta para re-palhetada)
    }
    note_peak = std::fmax(note_peak, ea);

    // ── rastreio ──
    if (trk.push(xin))
      if ((trk.t & 3) == 0 && gate && stt != IDLE)
      {
        float f, cf;
        if (trk.read(f, cf, stt == ACQ, stt == LOCK ? ftarget : 0.f) == 1) handle_reading(f, cf);
      }

    // ── comparador (onda instantânea) ──
    {
      if (stt == LOCK)
      {
        const float fc = clampf(1.7f * ftarget, 70.f, 900.f);
        if (std::fabs(fc - cmp_fc) > 0.03f * cmp_fc) { li1.lowpass(fc, fs, 0.5412f); li2.lowpass(fc, fs, 1.3066f); cmp_fc = fc; }
      }
      else if (cmp_fc != 150.f) { li1.lowpass(150.f, fs, 0.5412f); li2.lowpass(150.f, fs, 1.3066f); cmp_fc = 150.f; }
      const float y = li2.run(li1.run(xin));
      const float ei = f_inst.run(y);
      const float h = 0.18f * ei;
      if (cmp_s < 0 && y > h)
      {
        cmp_s = 1;
        const float fr = (y - last_y) != 0.f ? (y - h) / (y - last_y) : 0.f;
        const double te = (double)n48 - clampf(fr, 0.f, 1.f);
        if (last_edge > 0) edge_int = te - last_edge;
        last_edge = te;
        isub = -isub;
        // nota morta: só libera o ataque instantâneo depois de um ciclo com período plausível (24–600 Hz)
        if (te > (double)last_onset)
        {
          ++inst_edges;
          if (inst_edges >= 2 && edge_int > fs / 600.f && edge_int < fs / 24.f) inst_ok = true;
        }
        if (stt == LOCK && edge_int > 0 && pmul > 0.999f && pmul < 1.001f)
        {
          const float per = fs / fcur;
          if (std::fabs((float)edge_int / per - 1.f) < 0.05f)
          {
            float e = ph; if (e > 0.5f) e -= 1.f;
            ph = wrap1(ph - 0.12f * e);
          }
        }
      }
      else if (cmp_s > 0 && y < -h) cmp_s = -1;
      last_y = y;
    }
    inst_g += ((inst_ok || stt == LOCK) ? 0.01f : 0.05f) * ((inst_ok || stt == LOCK ? 1.f : 0.f) - inst_g);

    if ((ctl++ & 7) == 0) { control(); efh_i = (efh_i + 1) & 127; ef_hist[efh_i] = eo; }
    if (xf < xf_target) xf = std::fmin(xf_target, xf + xf_rate);
    else if (xf > xf_target) xf = std::fmax(xf_target, xf - xf_rate);

    // ── osciladores ──
    const float f = fcur * (1.f + drift) * pmul;
    const float dt = clampf(f / fs, 1e-6f, 0.45f);
    ph += dt;
    if (ph >= 1.f) { ph -= 1.f; subf ^= 1; }
    const float psub = (ph + subf) * 0.5f, dts = dt * 0.5f;
    const Wavetables& W = wavetables();
    float osc = 0.f, inst = (float)cmp_s;
    switch (P.osc)
    {
      case OS_WT: case OS_SPEECH:
        osc = W.read(ph, morph, f);
        break;
      case OS_REESE:
      {
        const float d = P.detune;
        phs[0] = wrap1(phs[0] + dt * (1.f + d));
        phs[1] = wrap1(phs[1] + dt * (1.f - d));
        osc = 0.45f * W.read(ph, morph, f) + 0.4f * W.read(phs[0], morph, f) + 0.4f * W.read(phs[1], morph, f);
        break;
      }
      case OS_SUPER:
      {
        const float d = P.detune;
        static const float k[5] = {1.f, -1.f, 0.45f, -0.45f, 0.2f};
        float a = 0.32f * W.read(ph, morph, f);
        for (int j = 0; j < 5; ++j) { phs[j] = wrap1(phs[j] + dt * (1.f + d * k[j] * 1.6f)); a += 0.27f * W.read(phs[j], morph, f); }
        phs[5] = wrap1(phs[5] + dt * 2.0015f); a += 0.12f * W.read(phs[5], morph, 2.f * f);
        osc = a;
        break;
      }
      case OS_FM:
        osc = std::sin(2.f * PI_F * ph + fmidx * std::sin(4.f * PI_F * ph));
        inst = cmp_s * 0.8f;
        break;
      case OS_SYNC:
      {
        const float r = 1.5f + (2.f + 4.f * sx_s) * (0.3f + 0.7f * fenv);
        const float sp = wrap1(ph * r);
        osc = 0.65f * (2.f * sp - 1.f) + 0.35f * saw(ph, dt);
        inst = cmp_s * 0.7f;
        break;
      }
      case OS_PWM:
        osc = 0.8f * pulse(ph, dt, clampf(P.wt + 0.4f * P.wt_lfo * (lfo_v - 0.5f), 0.05f, 0.95f));
        break;
      case OS_WINDOW:
      {
        // um pulso suave (janela) por ciclo e silêncio no resto: sub gordo e limpo
        const float w = clampf(0.15f + 0.85f * (1.f - sx_s), 0.15f, 1.f);
        osc = (((ph < w) ? 1.f - std::cos(2.f * PI_F * ph / w) : 0.f) - w) * 0.8f;
        inst = 0.9f * isub;
        break;
      }
      case OS_KICK:
      {
        // punch: a afinação despenca de várias oitavas até a nota em ~10 ms; clique de ataque; cauda afinada
        const float pk = std::exp(-kick_t / 9.f);
        const float fk = clampf(f * std::exp2(kick_semis * pk / 12.f), 20.f, 8000.f);
        kph = wrap1(kph + fk / fs);
        float k = std::sin(2.f * PI_F * kph);
        const float tail = kick_t < 25.f ? 1.f : std::exp(-(kick_t - 25.f) / (0.45f * std::fmax(E.decay_ms, 40.f)));
        k *= 0.15f + 0.85f * tail;
        const float ck = kick_t < 5.f ? click_hp.run(noise()) * (1.f - kick_t / 5.f) * 0.95f * kick_click : 0.f;
        osc = k * (kick_t < 1500.f ? 1.f : 0.f) + ck;
        inst = 0.f;
        break;
      }
      case OS_808:
      {
        // [mx5-v92 Falcao] 808 Phonk/Dubstep: saturacao assimetrica (2o+3o harmonico) + soco de ataque 3,5 ms
        const float s8 = std::sin(2.f * PI_F * ph);
        const float thump = kick_t < 15.f ? 0.22f * std::exp(-kick_t / 3.5f) * s8 : 0.f;
        osc = (soft_tanh(2.15f * s8 + 0.22f * s8 * s8) - 0.11f + thump) * 0.92f;
        inst = 0.f;
        break;
      }
      case OS_NEURO:
      {
        const float fmv = std::sin(2.f * PI_F * ph + fmidx * std::sin(2.f * PI_F * wrap1(3.f * ph))) * 0.6f + 0.5f * W.read(ph, morph, f);
        const float per = clampf(fs / (f * (2.f + 1.5f * fenv + 2.f * (sx_s - 0.5f))), 4.f, 2000.f);
        float rp = (float)comb_i - per; if (rp < 0) rp += 2048.f;
        const int i0 = (int)rp; const float fr = rp - i0;
        const float dl = comb[i0 & 2047] * (1.f - fr) + comb[(i0 + 1) & 2047] * fr;
        const float cv = fmv + (0.5f + 0.45f * sx_s) * dl;
        comb[comb_i] = soft_tanh(cv); comb_i = (comb_i + 1) & 2047;
        osc = 0.5f * cv; inst = cmp_s * 0.7f;
        break;
      }
      case OS_FUZZ: default:
        osc = 0.75f * cmp_s + 0.45f * isub; inst = osc;
        break;
    }
    if (P.octup > 0.f && P.osc != OS_FUZZ)
      osc = osc * (1.f - 0.35f * P.octup) + 0.65f * P.octup * W.read(wrap1(2.f * ph), morph, 2.f * f);
    if (P.sub > 0.f && P.osc != OS_FUZZ)
    {
      osc = osc * (1.f - 0.4f * P.sub) + 0.62f * P.sub * sq(psub, dts);
      inst = inst * (1.f - 0.4f * P.sub) + 0.6f * P.sub * isub;
    }
    if (c.octave > 0.f && P.osc != OS_FUZZ)
    { // −1 oitava (se cair abaixo de 25 Hz, fica na mesma oitava)
      const float o = f * 0.5f >= 25.f ? sq(psub, dts) : sq(ph, dt);
      osc = osc * (1.f - 0.3f * c.octave) + 0.85f * c.octave * o;
      inst = inst * (1.f - 0.3f * c.octave) + 0.8f * c.octave * isub;
    }
    inst *= inst_g;
    float w = P.osc == OS_FUZZ ? inst : (xf * osc + (1.f - xf) * inst);

    // ── filtro ──
    float y;
    if (P.osc == OS_SPEECH)
    {
      sp_v += 0.004f * (sp_vt - sp_v); sp_n += 0.004f * (sp_nt - sp_n);
      const float vz = soft_tanh(1.4f * w);
      const float voiced = 2.2f * (sp_g[0] * fm1.bp(vz) + 0.6f * sp_g[1] * fm2.bp(vz) + 0.35f * sp_g[2] * fm3.bp(vz));
      y = voiced * sp_v + 1.6f * nb.bp(noise()) * sp_n;
      formant = false;
    }
    else y = lad.run(w * 0.7f, ftype);
    if (formant)
    {
      const float s2 = soft_tanh(1.6f * y);
      y = 1.9f * (fm1.bp(s2) * vg1 + fm2.bp(s2) * vg2 + fm3.bp(s2) * vg3);
    }
    // ── distorção ──
    if (drv_s > 0.01f)
    {
      const float g = 1.f + 28.f * drv_s * drv_s;
      float t;
      if (P.drive_type == 1) { const float a = 0.35f + 0.65f * drv_s; t = (1.f - a) * soft_tanh(g * y) + a * std::sin(0.9f * g * y); }
      else if (P.drive_type == 2) { const float v = g * y + 0.3f * drv_s; t = soft_tanh(v) - soft_tanh(0.3f * drv_s); }
      else t = soft_tanh(g * y);
      y = post_lp.run(t) * (0.85f - 0.25f * drv_s);
    }

    // ── bitcrusher (segura a amostra por N passos e reduz os bits) ──
    if (P.crush > 0.f)
    {
      const int hold = 1 + (int)(P.crush * 11.f);
      if (++cr_n >= hold) { cr_n = 0; const float lv = std::exp2(9.f - 6.5f * P.crush); cr_y = std::round(y * lv) / lv; }
      y = cr_y;
    }
    // ── flanger tipo jato (atraso de 0,3 a 7 ms varrendo no tempo, com realimentação) ──
    if (P.flange > 0.f)
    {
      fl_ph = wrap1(fl_ph + fl_du);
      const float dms = 0.3f + 6.7f * (0.5f - 0.5f * std::cos(2.f * PI_F * fl_ph));
      float rp = (float)fl_i - dms * fs * 0.001f; if (rp < 0) rp += 1024.f;
      const int i0 = (int)rp; const float fr = rp - i0;
      const float dl = fl_buf[i0 & 1023] * (1.f - fr) + fl_buf[(i0 + 1) & 1023] * fr;
      fl_buf[fl_i] = soft_tanh(y + 0.82f * P.flange * dl); fl_i = (fl_i + 1) & 1023;
      y = y * (1.f - 0.35f * P.flange) + 0.75f * P.flange * dl;
    }

    // ── VCA ──
    if (swell < 1.f) swell = std::fmin(1.f, swell + 1.f / (std::fmax(P.attack_ms, 1.f) * 0.001f * fs));
    rel += (rel_target > rel ? 0.02f : (damp_at >= 0 ? 0.004f : 0.0009f)) * (rel_target - rel);
    voice_gate += 0.01f * ((note_on ? 1.f : 0.f) - voice_gate);
    const float follow = clampf(ea * 1.25f, 0.f, 1.f), held = clampf(note_peak * 1.1f, 0.f, 1.f);
    float amp = (follow + P.sustain * (held - follow)) * swell * rel * voice_gate;
    if (P.amp_lfo > 0.f) amp *= 1.f - P.amp_lfo * (1.f - lfo_v);
    if (P.stab_ms > 0.f) amp *= kick_t < P.stab_ms ? 1.f : std::exp(-(kick_t - P.stab_ms) / 20.f);   // stab: corta seco
    if (P.osc == OS_KICK)   // cauda cortada seca no fim do DECAY (som de kick moderno)
    {
      const float dk = std::fmax(E.decay_ms, 40.f);
      amp *= kick_t < dk ? 1.f : std::exp(-(kick_t - dk) / 35.f);
    }
    amp_dbg = amp;
    y *= amp;
    if (P.sublayer > 0.f) y += P.sublayer * xf * amp * sub_lp.run(std::sin(2.f * PI_F * ph));
    if (c.octave > 0.f && P.osc != OS_FUZZ)
    { // OITAVA também depois do filtro: −1 oitava filtrada em 250 Hz, saturada de leve
      const float o = f * 0.5f >= 25.f ? sq(psub, dts) : sq(ph, dt);
      y += c.octave * 0.55f * xf * amp * soft_tanh(1.5f * oct_lp2.run(oct_lp1.run(o)));
    }
    if (c.sub > 0.f)
    { // subgrave pesado: seno na nota, descendo oitavas até ficar entre 30 e 80 Hz
      float fsb = fcur * pmul;
      while (fsb > 80.f) fsb *= 0.5f;
      sub_ph = wrap1(sub_ph + fsb / fs);
      y += c.sub * 1.1f * xf * amp * soft_tanh(1.6f * std::sin(2.f * PI_F * sub_ph)) * (P.osc == OS_KICK ? (kick_t < std::fmax(E.decay_ms, 40.f) ? 1.f : std::exp(-(kick_t - std::fmax(E.decay_ms, 40.f)) / 35.f)) : 1.f);
    }
    // ── compressor final "OTT leve" ──
    if (P.comp > 0.f)
    {
      const float e = f_comp.run(y);
      const float tg = clampf(std::pow(0.25f / std::fmax(e, 1e-3f), 0.55f * P.comp), 0.5f, 1.f + 5.f * P.comp);
      const float rr = clampf(rel * 1.2f, 0.f, 1.f);
      cgain += 0.01f * (tg * rr + (1.f - rr) - cgain);
      y *= cgain;
    }
    if (rel < 1e-4f && rel_target == 0.f) note_on = false;
    return soft_tanh(dc_out.run(y * gain_s));   // limitador por último: nunca passa de 0 dBFS
  }
};

} // namespace starcz
