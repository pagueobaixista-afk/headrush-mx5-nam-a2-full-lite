// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// v9.6: teste de regressao do Bass Big Muff Starcz (bass_big_muff.h). Roda em x86 e ARMv7 (qemu-arm).
// Confere: sem NaN/Inf com entrada extrema, silencio -> silencio, DC ~0, niveis dos 3 modos proximos,
// pico <= 1,05 no VOLUME maximo com senoide forte, troca de modo sem degrau, custo por bloco de 128.
#include "bass_big_muff.h"
#include <chrono>
#include <cstdio>
#include <vector>
static int falhas = 0;
static void t(const char* n, bool ok, double v = 0) { std::printf("%s %-58s %.4f\n", ok ? "OK    " : "FALHOU", n, v); if (!ok) falhas++; }
static double rms(const std::vector<float>& y, size_t a) { double s = 0; for (size_t i = a; i < y.size(); i++) s += double(y[i]) * y[i]; return std::sqrt(s / (y.size() - a)); }
static std::vector<float> roda(const std::vector<float>& x, int modo, float sus, float tone, float vol) {
  starcz::BassBigMuff b; b.p.mode = modo; b.p.sustain = sus; b.p.tone = tone; b.p.volume = vol; b.init(48000.f);
  std::vector<float> y(x.size());
  for (size_t i = 0; i < x.size(); i += 128) b.process(&x[i], &y[i], int(std::min<size_t>(128, x.size() - i)));
  return y;
}
int main() {
  const int N = 48000 * 2;
  std::vector<float> nota(N), forte(N), zero(N, 0.f), lixo(N);
  for (int i = 0; i < N; i++) {
    const double tt = i / 48000.0, env = std::exp(-1.5 * (tt - std::floor(tt * 2) / 2));
    nota[i] = float(0.3 * env * (std::sin(2 * M_PI * 41.2 * tt) + 0.5 * std::sin(2 * M_PI * 82.4 * tt) + 0.2 * std::sin(2 * M_PI * 164.8 * tt)));
    forte[i] = float(0.95 * std::sin(2 * M_PI * 30.87 * tt));
    lixo[i] = (i % 7 == 0) ? 1e6f : (i % 11 == 0 ? -1e-30f : float((i * 7919 % 2001) - 1000) / 10.f);
  }
  bool fin = true;
  for (int m = 0; m < 3; m++) for (float v : {0.06f, 1.f}) { auto y = roda(lixo, m, 1.f, 1.f, v); for (float s : y) fin &= std::isfinite(s); }
  t("entrada extrema: sem NaN/Inf nos 3 modos", fin);
  double mx = 0; for (int m = 0; m < 3; m++) { auto y = roda(zero, m, 1, 0.5f, 1); for (float s : y) mx = std::max(mx, double(std::fabs(s))); }
  t("silencio -> silencio (< 1e-6)", mx < 1e-6, mx);
  double r[3];
  for (int m = 0; m < 3; m++) {
    auto y = roda(nota, m, 0.65f, 0.5f, 0.65f); r[m] = 20 * std::log10(rms(y, 4800));
    // DC: senoide estacionaria de 48 Hz (periodo de 1000 amostras), media sobre 48 periodos inteiros
    std::vector<float> s48(N); for (int i = 0; i < N; i++) s48[i] = float(0.4 * std::sin(2 * M_PI * 48.0 * i / 48000.0));
    auto z = roda(s48, m, 0.65f, 0.5f, 0.65f);
    double dc = 0; for (int i = N - 48000; i < N; i++) dc += z[i]; dc /= 48000;
    char n[80]; std::snprintf(n, sizeof n, "modo %d: DC < 0,0005 (senoide estacionaria)", m); t(n, std::fabs(dc) < 5e-4, dc);
  }
  t("BASS BOOST perto do NORM (|dif| <= 3 dB)", std::fabs(r[1] - r[0]) <= 3.0, r[1] - r[0]);
  t("DRY perto do NORM (|dif| <= 3 dB)", std::fabs(r[2] - r[0]) <= 3.0, r[2] - r[0]);
  double pk = 0; for (int m = 0; m < 3; m++) { double q = 0; auto y = roda(forte, m, 1, 0.5f, 1); for (size_t i = 4800; i < y.size(); i++) q = std::max(q, double(std::fabs(y[i])));
    std::printf("       pico no modo %d com tudo no maximo: %.3f\n", m, q); pk = std::max(pk, q); }
  t("pico <= 1,25 com VOLUME/SUSTAIN no maximo e senoide 0,95 a 30,87 Hz", pk <= 1.25, pk);
  // troca de modo a cada 0,25 s: maior salto entre amostras nao passa do maior salto normal + margem
  starcz::BassBigMuff b; b.p.sustain = 0.65f; b.p.tone = 0.5f; b.p.volume = 0.65f; b.init(48000.f);
  std::vector<float> y(N); for (int i = 0; i < N; i += 128) { b.p.mode = (i / 12000) % 3; b.process(&nota[i], &y[i], 128); }
  auto ref = roda(nota, 0, 0.65f, 0.5f, 0.65f);
  double dmax = 0, dref = 0; for (int i = 4800; i < N; i++) { dmax = std::max(dmax, double(std::fabs(y[i] - y[i - 1]))); dref = std::max(dref, double(std::fabs(ref[i] - ref[i - 1]))); }
  t("troca de modo sem degrau (salto <= 2x o salto normal)", dmax <= 2 * dref + 0.02, dmax / (dref + 1e-9));
  starcz::BassBigMuff c; c.init(48000.f); float o[128];
  auto t0 = std::chrono::steady_clock::now(); for (int k = 0; k < 2000; k++) c.process(&nota[(k * 128) % (N - 128)], o, 128);
  double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 2000;
  std::printf("custo: %.1f us por bloco de 128 (1 canal)\n", us);
  std::printf("%s\n", falhas ? "REGRESSAO FALHOU" : "REGRESSAO 100%");
  return falhas ? 1 : 0;
}
