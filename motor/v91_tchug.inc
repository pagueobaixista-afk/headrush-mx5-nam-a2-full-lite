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
