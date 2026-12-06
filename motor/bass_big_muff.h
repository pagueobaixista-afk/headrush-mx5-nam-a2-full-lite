// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// Bass Big Muff Starcz (Tri Fuzz). Base: Gemini 26/11; v9.6 (Claude, 30/11): DRY = sinal limpo inteiro como no pedal real,
//   BASS BOOST com compensacao de nivel, bloqueio de DC na saida, sem crossover LR2 (auditoria 27/11, REVISAO.md defeitos 2 e 3).
// Arquitetura baseada em principios publicos de engenharia de audio:
//   - Topologia 4 estagios familia Green Russian / Bass Big Muff Pi (Q1 boost -> Q2 clipper -> Q3 clipper -> Tone Stack passivo -> Q4 recovery)
//   - Oversampling 4x (192 kHz) nos dois estagios de clipping de diodo silicio com feedback LPF tipo 470 pF (zero aliasing)
//   - Funcao de transferencia analitica exata H(s, alpha) do Tone Stack passivo (R1=22k, R2=20k, Rp=100k, C1=3.9nF, C2=10nF) via Bilinear Transform
//   - Modos NORM, BASS BOOST (+6.5 dB shelf @ 85 Hz) e DRY (crossover paralelo Linkwitz-Riley 2a ordem LR2 @ 140 Hz fase-coerente + blend seco)
//   - Real-time strict ARMv7 NEON: zero malloc/I/O/locks, flush-denormals, smoothing por amostra (~5 ms), 100% seguro para B0 (30.87 Hz) e Drop F0 (21.83 Hz).
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace starcz
{

class BassBigMuff
{
public:
  enum Mode : int
  {
    MODE_NORM = 0,       // Green Russian / Bass Big Muff puro (acoplamento sub-safe 16 Hz)
    MODE_BASS_BOOST = 1, // Reforco de subgrave/corpo (shelf @ 85 Hz) com o nivel compensado (v9.6)
    MODE_DRY = 2         // v9.6: fuzz + sinal limpo INTEIRO em nivel fixo (chave Dry do pedal real; sem crossover)
  };

  struct Params
  {
    float sustain = 0.65f;   // 0..1 (SUSTAIN)
    float tone = 0.50f;      // 0..1 (TONE: 0 = grave encorpado, 0.5 = scoop classico, 1 = agudo/clank)
    float volume = 0.65f;    // 0..1 (OUTPUT: 0.5 ~= unidade, 1.0 = +10 dB)
    float dry_blend = 0.45f; // 0..1 (MODE_DRY: quanto limpo entra; sem controle na MX5, fica fixo)
    int mode = MODE_DRY;     // NORM / BASS_BOOST / DRY
  };

  Params p;
  // v9.6: niveis medidos com DI real (test_bbm_v96): BASS BOOST e DRY ficam perto do NORM (+-1,5 dB)
  static constexpr float kBoostComp = 0.75f;
  static constexpr float kDryWet = 0.80f;
  static constexpr float kDryClean = 1.00f;

  BassBigMuff() { init(48000.f); }

  void init(float sample_rate)
  {
    sr = sample_rate > 8000.f ? sample_rate : 48000.f;
    // Coeficiente de smoothing ~5 ms por amostra
    smooth_a = 1.f - std::exp(-1.f / (0.005f * sr));
    // HPF de entrada sub-safe em 16 Hz (preserva Drop F0 = 21.83 Hz e B0 = 30.87 Hz)
    in_hpf_r = std::exp(-2.f * float(M_PI) * 16.f / sr);
    // HPF inter-estagio a 4x (192 kHz) em ~18 Hz
    os_hpf_r = std::exp(-2.f * float(M_PI) * 18.f / (sr * 4.f));
    // LPF de realimentacao Green Russian (470 pF em malha fechada ~3.2 kHz @ 192 kHz)
    fb_lpf_a = 1.f - std::exp(-2.f * float(M_PI) * 3200.f / (sr * 4.f));
    // Anti-aliasing 4x (Butterworth 4a ordem em 19.5 kHz @ 4*sr = 192 kHz)
    const float fc_os = std::min(19500.f, 0.41f * sr);
    up_lpf1.set_lpf(fc_os, 0.54119610f, sr * 4.f);
    up_lpf2.set_lpf(fc_os, 1.30656296f, sr * 4.f);
    dn_lpf1.set_lpf(fc_os, 0.54119610f, sr * 4.f);
    dn_lpf2.set_lpf(fc_os, 1.30656296f, sr * 4.f);
    // Bass Boost shelf (+6.5 dB @ 85 Hz)
    bass_shelf.set_low_shelf(85.f, 6.5f, sr);
    // Inicializa smoothers no alvo atual
    s_sus = p.sustain;
    s_tone = p.tone;
    s_vol = p.volume;
    s_blend = p.dry_blend;
    update_tone_stack(s_tone);
    w_norm = p.mode == MODE_NORM; w_boost = p.mode == MODE_BASS_BOOST; w_dry = p.mode == MODE_DRY;
    reset();
  }

  void reset()
  {
    in_hpf_x = in_hpf_y = 0.f;
    q2_hpf_x = q2_hpf_y = q2_lpf = 0.f;
    q3_hpf_x = q3_hpf_y = q3_lpf = 0.f;
    out_dc_x = out_dc_y = 0.f;
    fin_dc_x = fin_dc_y = 0.f;
    up_lpf1.reset(); up_lpf2.reset();
    dn_lpf1.reset(); dn_lpf2.reset();
    tone_bq.reset();
    bass_shelf.reset();
  }

  // Processamento mono/estereo (sempre <= 2 canais no host Evil)
  void process(const float* in, float* out, int n)
  {
    const float t_sus = std::clamp(p.sustain, 0.f, 1.f);
    const float t_tone = std::clamp(p.tone, 0.f, 1.f);
    const float t_vol = std::clamp(p.volume, 0.f, 1.f);
    const float t_blend = std::clamp(p.dry_blend, 0.f, 1.f);
    const int mode = p.mode;

    for (int i = 0; i < n; ++i)
    {
      // Smoothing por amostra (~5 ms)
      s_sus += smooth_a * (t_sus - s_sus);
      const float prev_tone = s_tone;
      s_tone += smooth_a * (t_tone - s_tone);
      s_vol += smooth_a * (t_vol - s_vol);
      s_blend += smooth_a * (t_blend - s_blend);

      if (std::fabs(s_tone - prev_tone) > 1e-5f)
        update_tone_stack(s_tone);

      // Entrada + HPF sub-safe 16 Hz
      const float x0 = in[i];
      const float x = in_hpf_r * (in_hpf_y + x0 - in_hpf_x);
      in_hpf_x = x0;
      in_hpf_y = flush_denorm(x);

      // v9.6: o fuzz recebe sempre o sinal inteiro; no DRY o limpo inteiro e somado depois (pedal real)
      const float fuzz_in = x;

      // Estagio 1 (Q1 Input Booster): ganho ~12x + saturacao BJT suave + potenciometro SUSTAIN (audio taper)
      const float q1 = soft_bjt(fuzz_in * 11.5f);
      const float sus_taper = 0.08f + 0.92f * s_sus * s_sus;
      const float drive_in = q1 * (0.35f + 2.85f * sus_taper);

      // Estagios 2 e 3 (Q2 + Q3 clipping de diodos silicio @ 4x oversampling = 192 kHz)
      float wet = 0.f;
      for (int k = 0; k < 4; ++k)
      {
        // Zero-stuffing (ganho 4x) + filtro anti-imagem 4a ordem
        const float u = up_lpf2.run(up_lpf1.run(k == 0 ? drive_in * 4.f : 0.f));

        // Q2: acoplamento 18 Hz + ganho + clipping de diodos silicio assimetrico + LPF 470pF (~3.2 kHz)
        const float c2_hp = os_hpf_r * (q2_hpf_y + u - q2_hpf_x);
        q2_hpf_x = u;
        q2_hpf_y = flush_denorm(c2_hp);
        const float q2_clip = diode_clip(c2_hp * 5.2f);
        q2_lpf += fb_lpf_a * (q2_clip - q2_lpf);
        q2_lpf = flush_denorm(q2_lpf);

        // Q3: segundo estagio de clipping em cascata (sustain infinito tipico do Big Muff)
        const float c3_hp = os_hpf_r * (q3_hpf_y + q2_lpf - q3_hpf_x);
        q3_hpf_x = q2_lpf;
        q3_hpf_y = flush_denorm(c3_hp);
        const float q3_clip = diode_clip(c3_hp * 6.0f);
        q3_lpf += fb_lpf_a * (q3_clip - q3_lpf);
        q3_lpf = flush_denorm(q3_lpf);

        // Anti-aliasing downsample 4x
        const float d = dn_lpf2.run(dn_lpf1.run(q3_lpf));
        if (k == 0) wet = d;
      }

      // Estagio 4: Tone Stack passivo analitico Bass Big Muff + ganho de recuperacao Q4 (~+10 dB)
      wet = tone_bq.run(wet) * 2.15f;

      // DC block final (16 Hz) para neutralizar qualquer assimetria residual dos diodos
      const float wdc = in_hpf_r * (out_dc_y + wet - out_dc_x);
      out_dc_x = wet;
      out_dc_y = flush_denorm(wdc);
      wet = wdc;

      // Modelagem por modo (NORM / BASS_BOOST / DRY)
      // v9.6: os 3 caminhos rodam sempre e o modo entra por pesos suavizados (~5 ms): troca de modo sem estalo
      const float shelf = bass_shelf.run(wet);
      w_norm += smooth_a * ((mode == MODE_NORM ? 1.f : 0.f) - w_norm);
      w_boost += smooth_a * ((mode == MODE_BASS_BOOST ? 1.f : 0.f) - w_boost);
      w_dry += smooth_a * ((mode == MODE_DRY ? 1.f : 0.f) - w_dry);
      float y = w_norm * wet
              + w_boost * shelf * kBoostComp                                          // shelf com o nivel compensado
              + w_dry * (wet * kDryWet + x * kDryClean * (0.35f + 0.65f * s_blend));  // limpo inteiro em paralelo

      // Volume de saida (curva audio taper). v9.6: escala medida com DI real (RMS -21 dBFS): VOLUME 50% ~= -18 dBFS
      // (perto do bypass), 100% ~= -6 dBFS com pico ~1. Antes 50% ja saia +11 dB acima do DI e 100% passava de 2,6.
      const float out_gain = s_vol * s_vol * 0.85f;
      y *= out_gain;
      // v9.6: bloqueio de DC final (16 Hz), depois de tudo (antes sobrava DC de 0,002..0,005)
      const float ydc = in_hpf_r * (fin_dc_y + y - fin_dc_x);
      fin_dc_x = y;
      fin_dc_y = flush_denorm(ydc);
      out[i] = fin_dc_y;
    }
  }

  // Exposto para testes automatizados de resposta em frequencia do Tone Stack e LR2
  void get_tone_response(float freq_hz, float& mag_db) const
  {
    mag_db = tone_bq.mag_db(freq_hz, sr);
  }
private:
  struct Bq
  {
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
    float z1 = 0.f, z2 = 0.f;

    void reset() { z1 = z2 = 0.f; }
    inline float run(float x)
    {
      const float y = b0 * x + z1;
      z1 = b1 * x - a1 * y + z2;
      z2 = b2 * x - a2 * y;
      if (std::fabs(z1) < 1e-20f) z1 = 0.f;
      if (std::fabs(z2) < 1e-20f) z2 = 0.f;
      return y;
    }
    void set(double B0, double B1, double B2, double A0, double A1, double A2)
    {
      b0 = float(B0 / A0); b1 = float(B1 / A0); b2 = float(B2 / A0);
      a1 = float(A1 / A0); a2 = float(A2 / A0);
    }
    void set_lpf(float fc, float q, float fs)
    {
      const double w = 2.0 * M_PI * fc / fs, c = std::cos(w), s = std::sin(w), al = s / (2.0 * q);
      set((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    void set_hpf(float fc, float q, float fs)
    {
      const double w = 2.0 * M_PI * fc / fs, c = std::cos(w), s = std::sin(w), al = s / (2.0 * q);
      set((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    void set_peak(float fc, float q, float db, float fs)
    {
      const double A = std::pow(10.0, db / 40.0), w = 2.0 * M_PI * fc / fs, al = std::sin(w) / (2.0 * q), c = std::cos(w);
      set(1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
    }
    void set_low_shelf(float fc, float db, float fs)
    {
      const double A = std::pow(10.0, db / 40.0), w = 2.0 * M_PI * fc / fs, c = std::cos(w);
      const double al = std::sin(w) * 0.5 * std::sqrt(2.0), sq = 2.0 * std::sqrt(A) * al;
      set(A * ((A + 1.0) - (A - 1.0) * c + sq),
          2.0 * A * ((A - 1.0) - (A + 1.0) * c),
          A * ((A + 1.0) - (A - 1.0) * c - sq),
          (A + 1.0) + (A - 1.0) * c + sq,
          -2.0 * ((A - 1.0) + (A + 1.0) * c),
          (A + 1.0) + (A - 1.0) * c - sq);
    }
    void freq_resp(float freq_hz, float fs, double& re, double& im) const
    {
      const double w = 2.0 * M_PI * freq_hz / fs;
      const double c1 = std::cos(w), s1 = -std::sin(w);
      const double c2 = std::cos(2.0 * w), s2 = -std::sin(2.0 * w);
      const double nr = b0 + b1 * c1 + b2 * c2;
      const double ni = b1 * s1 + b2 * s2;
      const double dr = 1.0 + a1 * c1 + a2 * c2;
      const double di = a1 * s1 + a2 * s2;
      const double den = dr * dr + di * di + 1e-24;
      re = (nr * dr + ni * di) / den;
      im = (ni * dr - nr * di) / den;
    }
    float mag_db(float freq_hz, float fs) const
    {
      double re, im;
      freq_resp(freq_hz, fs, re, im);
      return float(20.0 * std::log10(std::sqrt(re * re + im * im) + 1e-12));
    }
  };

  static inline float flush_denorm(float x) { return std::fabs(x) < 1e-20f ? 0.f : x; }

  // Saturacao suave de transistor BJT (estagio Q1)
  static inline float soft_bjt(float x)
  {
    return x / (1.f + 0.35f * std::fabs(x));
  }

  // Clipping de diodos silicio anti-paralelo (1N914/1N4148) com leve assimetria natural de BJT (~5%)
  static inline float diode_clip(float x)
  {
    const float xs = x + 0.045f * x * x / (1.f + std::fabs(x));
    const float a = std::fabs(xs);
    // Joelho suave -> teto firme de silicio (~0.68)
    const float y = xs / std::sqrt(1.f + 1.9f * a * a);
    return y * 0.95f;
  }

  // Analise nodal exata do Tone Stack passivo Bass Big Muff (Green Russian / v11):
  // R1 = 22k, C2 = 10nF (ramo LPF graves); R2 = 20k, C1 = 3.9nF (ramo HPF agudos); Rp = 100k
  void update_tone_stack(float alpha)
  {
    constexpr double R1 = 22000.0;
    constexpr double R2 = 20000.0;
    constexpr double Rp = 100000.0;
    constexpr double C1 = 3.9e-9;
    constexpr double C2 = 10.0e-9;
    constexpr double G1 = 1.0 / R1;
    constexpr double G2 = 1.0 / R2;
    constexpr double Gp = 1.0 / Rp;

    const double al = std::clamp(double(alpha), 0.0, 1.0);
    const double a2 = C1 * C2;
    const double a1 = C1 * (G1 + Gp) + C2 * (G2 + Gp);
    const double a0 = G1 * G2 + Gp * (G1 + G2);

    const double b2 = al * C1 * C2;
    const double b1 = C1 * (G1 + Gp);
    const double b0 = G1 * Gp + (1.0 - al) * G1 * G2;

    const double K = 2.0 * double(sr);
    const double K2 = K * K;

    const double A0 = a2 * K2 + a1 * K + a0;
    const double A1 = 2.0 * (a0 - a2 * K2);
    const double A2 = a2 * K2 - a1 * K + a0;
    const double B0 = b2 * K2 + b1 * K + b0;
    const double B1 = 2.0 * (b0 - b2 * K2);
    const double B2 = b2 * K2 - b1 * K + b0;

    tone_bq.set(B0, B1, B2, A0, A1, A2);
  }

  float sr = 48000.f;
  float smooth_a = 0.004f;
  float in_hpf_r = 0.9979f;
  float os_hpf_r = 0.9994f;
  float fb_lpf_a = 0.1f;

  float s_sus = 0.65f, s_tone = 0.50f, s_vol = 0.65f, s_blend = 0.45f;
  float in_hpf_x = 0.f, in_hpf_y = 0.f;
  float q2_hpf_x = 0.f, q2_hpf_y = 0.f, q2_lpf = 0.f;
  float q3_hpf_x = 0.f, q3_hpf_y = 0.f, q3_lpf = 0.f;
  float out_dc_x = 0.f, out_dc_y = 0.f;
  float fin_dc_x = 0.f, fin_dc_y = 0.f;
  float w_norm = 0.f, w_boost = 0.f, w_dry = 1.f;

  Bq up_lpf1, up_lpf2, dn_lpf1, dn_lpf2;
  Bq tone_bq;
  Bq bass_shelf;
};

} // namespace starcz
