// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
// BDDI V3C - calibracao dos voicings V2 com simulacao de caixa, usando os DIs do projeto.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace sansamp {

static constexpr float kPi = 3.14159265358979323846f;

enum Voicing : uint8_t {
  kV2_500 = 0,     // BDDI V2, Mid Shift 500 Hz, Analog Cab Sim ON
  kV2_1000 = 1,    // BDDI V2, Mid Shift 1000 Hz, Analog Cab Sim ON
  kV2_500_Raw = 2, // BDDI V2, Mid Shift 500 Hz, Cab Sim OFF (p/ usar antes de NAM/IR)
  kV2_1000_Raw = 3,// BDDI V2, Mid Shift 1000 Hz, Cab Sim OFF
  kV1_Late = 4,    // BDDI V1 Late (mid-scoop classico + brilho moderno)
  kV1_Early = 5    // BDDI V1 Early (1994, mais quente e organico)
};

struct Controls {
  float level = 0.5f;      // 0..1 -> -24..+18 dB (0.5 = 0 dB)
  float blend = 0.75f;     // 0..1 -> 0..100% wet (SansAmp) vs dry
  float drive = 0.45f;     // 0..1 -> 0..100% tube emulation drive
  float presence = 0.5f;   // 0..1 -> 0..100% enfase de ataque antes da saturacao
  float bass = 0.5f;       // 0..1 -> -12..+12 dB (0.5 = 0 dB)
  float mid = 0.5f;        // 0..1 -> -12..+12 dB (0.5 = 0 dB)
  float treble = 0.5f;     // 0..1 -> -12..+12 dB (0.5 = 0 dB)
  bool bass_40hz = false;  // false = 80 Hz (4-string), true = 40 Hz (5/6-string / Drop F)
  uint8_t voicing = kV2_500;
};

// Biquad Direct Form I: o historico continua valido quando os coeficientes mudam.
struct Biquad {
  float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
  float x1 = 0.f, x2 = 0.f, y1 = 0.f, y2 = 0.f;
  bool wire = true;

  void set_coefficients(const Biquad& target, float mix = 1.f) {
    if (mix == 1.f) {
      b0 = target.b0; b1 = target.b1; b2 = target.b2;
      a1 = target.a1; a2 = target.a2;
      wire = target.wire;
      return;
    }
    b0 += mix * (target.b0 - b0); b1 += mix * (target.b1 - b1);
    b2 += mix * (target.b2 - b2);
    a1 += mix * (target.a1 - a1); a2 += mix * (target.a2 - a2);
    wire = wire && target.wire;
  }

  void set_identity() {
    b0 = 1.f; b1 = b2 = a1 = a2 = 0.f;
    wire = true;
  }

  inline float tick(float x) {
    const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x;
    y2 = y1; y1 = y;
    return y;
  }

  inline float tick_eq(float x) {
    if (!wire) return tick(x);
    x2 = x1; x1 = x;
    y2 = y1; y1 = x;
    return x;
  }

  void set_lowpass(float fs, float fc, float q) {
    wire = false;
    const double w0 = 2.0 * kPi * std::clamp(fc, 15.f, fs * 0.45f) / fs;
    const double c = std::cos(w0), s = std::sin(w0);
    const double alpha = s / (2.0 * q);
    const double a0_inv = 1.0 / (1.0 + alpha);
    const double half_sine = std::sin(w0 * 0.5);
    b0 = static_cast<float>(half_sine * half_sine * a0_inv);
    b1 = 2.f * b0;
    b2 = b0;
    a1 = (-2.f * c) * a0_inv;
    a2 = (1.f - alpha) * a0_inv;
  }

  void set_peaking(float fs, float fc, float q, float db) {
    if (std::fabs(db) < 0.04f) { set_identity(); return; }
    wire = false;
    const double A = std::exp2(db * 0.08304820237218406);
    const double w0 = 2.0 * kPi * std::clamp(fc, 15.f, fs * 0.45f) / fs;
    const double c = std::cos(w0), s = std::sin(w0);
    const double alpha = s / (2.0 * q);
    const double a0_inv = 1.0 / (1.0 + alpha / A);
    b0 = (1.f + alpha * A) * a0_inv;
    b1 = (-2.f * c) * a0_inv;
    b2 = (1.f - alpha * A) * a0_inv;
    a1 = b1;
    a2 = (1.f - alpha / A) * a0_inv;
  }

  void set_lowshelf(float fs, float fc, float slope, float db) {
    if (std::fabs(db) < 0.04f) { set_identity(); return; }
    wire = false;
    const float A = std::pow(10.f, db * 0.025f);
    const float w0 = 2.f * kPi * std::clamp(fc, 15.f, fs * 0.45f) / fs;
    const float c = std::cos(w0), s = std::sin(w0);
    const float beta = std::sqrt(A) * s * std::sqrt((A + 1.f / A) * (1.f / slope - 1.f) + 2.f);
    const float a0_inv = 1.f / ((A + 1.f) + (A - 1.f) * c + beta);
    b0 = (A * ((A + 1.f) - (A - 1.f) * c + beta)) * a0_inv;
    b1 = (2.f * A * ((A - 1.f) - (A + 1.f) * c)) * a0_inv;
    b2 = (A * ((A + 1.f) - (A - 1.f) * c - beta)) * a0_inv;
    a1 = (-2.f * ((A - 1.f) + (A + 1.f) * c)) * a0_inv;
    a2 = ((A + 1.f) + (A - 1.f) * c - beta) * a0_inv;
  }

  void set_highshelf(float fs, float fc, float slope, float db) {
    if (std::fabs(db) < 0.04f) { set_identity(); return; }
    wire = false;
    const float A = std::pow(10.f, db * 0.025f);
    const float w0 = 2.f * kPi * std::clamp(fc, 15.f, fs * 0.45f) / fs;
    const float c = std::cos(w0), s = std::sin(w0);
    const float beta = std::sqrt(A) * s * std::sqrt((A + 1.f / A) * (1.f / slope - 1.f) + 2.f);
    const float a0_inv = 1.f / ((A + 1.f) - (A - 1.f) * c + beta);
    b0 = (A * ((A + 1.f) + (A - 1.f) * c + beta)) * a0_inv;
    b1 = (-2.f * A * ((A - 1.f) + (A + 1.f) * c)) * a0_inv;
    b2 = (A * ((A + 1.f) + (A - 1.f) * c - beta)) * a0_inv;
    a1 = (2.f * ((A - 1.f) - (A + 1.f) * c)) * a0_inv;
    a2 = ((A + 1.f) - (A - 1.f) * c - beta) * a0_inv;
  }
};

// Filtro de 1a ordem leve (HPF / LPF)
struct OnePole {
  float b = 1.f, z = 0.f;
  void set_lpf(float fs, float fc) {
    b = -std::expm1(-2.f * kPi * std::clamp(fc, 5.f, fs * 0.45f) / fs);
  }
  inline float lpf(float in) {
    z += b * (in - z);
    return z;
  }
  inline float hpf(float in) {
    return in - lpf(in);
  }
};

struct Allpass {
  float memory = 0.f;
  inline float tick(float in, float coefficient) {
    const float out = coefficient * in + memory;
    memory = in - coefficient * out;
    return out;
  }
};

// H(z) = (A(z^2) + z^-1 B(z^2))/2. O ajuste minimiza o quadrado do erro
// de fase A/B em relacao a meio sample ate 19 kHz, usando polos reais.
struct HalfBand {
  Allpass ap[2][2];
  inline float even(float x) { return ap[0][1].tick(ap[0][0].tick(x, 0.07267668f), 0.52287645f); }
  inline float odd(float x)  { return ap[1][1].tick(ap[1][0].tick(x, 0.26435966f), 0.82313866f); }
  inline float decimate(float even_sample, float odd_sample) {
    return 0.5f * (even(odd_sample) + odd(even_sample));
  }
};

struct DryDelay {
  static constexpr uint32_t kMask = 7u;
  float samples[kMask + 1]{};
  uint32_t position = 0;

  inline float tick(float input, uint32_t lag, float fraction) {
    samples[position] = input;
    const uint32_t read = (position - lag) & kMask;
    position = (position + 1) & kMask;
    const float first = samples[read];
    return first + fraction * (samples[(read - 1) & kMask] - first);
  }
};

// ADAA de primeira ordem. As diferencas divididas por trecho evitam
// cancelamento aritmetico tanto dentro do joelho quanto em suas bordas.
struct SoftClip {
  float previous = 0.f;

  static constexpr float kRail = 2.f / 3.f;

  static float shape(float x, float p) {
    if (std::max(std::fabs(x), std::fabs(p)) <= 1.f)
      return (x + p) * (0.5f - (x * x + p * p) / 12.f);
    if (x >= 1.f && p >= 1.f) return kRail;
    if (x <= -1.f && p <= -1.f) return -kRail;
    const float low = std::min(x, p), high = std::max(x, p);
    const float scale = (1.f / 12.f) / (high - low);
    if (low <= -1.f && high >= 1.f) return (x + p) * (8.f * scale);
    if (high >= 1.f) {
      const float d = 1.f - low;
      return kRail - ((d * d) * d) * (4.f - d) * scale;
    }
    const float d = high + 1.f;
    return -kRail + ((d * d) * d) * (4.f - d) * scale;
  }

  float tick(float input, float bias = 0.f, float offset = 0.f) {
    const float p = previous;
    previous = input;
    // Mantem o mesmo bias nas duas amostras da diferenca dividida.
    return shape(input + bias, p + bias) - offset;
  }
};

inline bool finite(float value) {
  // O hook inteiro e compilado com -ffast-math, que pode elidir isfinite().
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof bits);
  return (bits & 0x7f800000u) != 0x7f800000u;
}

inline float normalized(float value, float fallback) {
  return finite(value) ? std::clamp(value, 0.f, 1.f) : fallback;
}

struct Channel {
  OnePole input_coupling;
  Biquad character;
  Biquad presence;
  HalfBand interpolate;
  HalfBand decimate;
  OnePole drive_weight;
  OnePole interstage;
  OnePole output_coupling;
  Biquad post_character;
  Biquad cabinet;
  Biquad cabinet_top;
  Biquad recovery;
  Biquad bass;
  Biquad mid;
  Biquad treble;
  SoftClip drive_clip;
  SoftClip rail_clip;
  DryDelay dry_delay;

  void configure(float fs) {
    input_coupling.set_lpf(fs, 14.f);
    drive_weight.set_lpf(2.f * fs, 245.f);
    interstage.set_lpf(2.f * fs, 5400.f);
    output_coupling.set_lpf(fs, 8.f);
    recovery.set_lowshelf(fs, 150.f, 0.78f, 7.f);
  }

  inline float saturate(float x, float gain, float bias, float offset, float rail_mix) {
    const float u = gain * (x - 0.65f * drive_weight.lpf(x));
    const float clipped = drive_clip.tick(u, bias, offset);
    const float filtered = interstage.lpf(clipped);
    const float saturated = rail_clip.tick(1.4f * filtered);
    return filtered + rail_mix * (saturated - filtered);
  }

  float wet(float input, float gain, float bias, float offset, float rail_mix,
            float makeup, float cab_amount) {
    const float voiced = presence.tick_eq(character.tick(input_coupling.hpf(input)));
    const float even = saturate(interpolate.even(voiced), gain, bias, offset, rail_mix);
    const float odd = saturate(interpolate.odd(voiced), gain, bias, offset, rail_mix);
    const float down = output_coupling.hpf(decimate.decimate(even, odd));
    const float voiced_output = post_character.tick(down);
    const float with_cab = cabinet_top.tick(cabinet.tick(voiced_output));
    return recovery.tick(voiced_output + cab_amount * (with_cab - voiced_output)) * makeup;
  }

};

class SansAmpV2 {
public:
  Controls c;

  void init(float sample_rate = 48000.f) {
    fs_ = finite(sample_rate) && sample_rate >= 16000.f && sample_rate <= 384000.f
        ? sample_rate : 48000.f;
    sample_smoothing_ = 1.f - std::exp(-1.f / (0.005f * fs_));
    filter_smoothing_ = 1.f - std::exp(-kControlPeriod / (0.015f * fs_));
    until_update_ = 0;
    active_ = target_controls();
    gain_ = drive_gain(active_.drive);
    level_ = output_gain(active_.level);
    blend_ = active_.blend;
    target_drive_ = active_.drive;
    target_level_position_ = active_.level;
    target_gain_ = gain_;
    target_level_ = level_;
    bass_center_ = active_.bass_40hz ? 40.f : 80.f;
    mid_center_ = mid_center(active_.voicing);
    cab_amount_ = cab_amount(active_.voicing);
    early_ = active_.voicing == kV1_Early ? 1.f : 0.f;
    late_ = active_.voicing == kV1_Late ? 1.f : 0.f;
    makeup_ = drive_makeup(active_.drive);
    bias_ = drive_bias(active_.drive);
    offset_ = bias_ * (1.f - bias_ * bias_ / 3.f);
    rail_mix_ = drive_rail_mix(active_.drive);
    phase_engage_ = -1.f;
    update_dry_target();
    dry_lag_samples_ = dry_target_;
    set_dry_lag(dry_target_);
    right_stale_ = false;
    stereo_equal_ = true;
    for (Channel& channel : channels_) {
      channel = {};
      channel.configure(fs_);
    }
    update_filters(true, true, true, true, true);
  }

  void process(float* const* in, float* const* out, uint32_t nch, int32_t nf) {
    if (!in || !out || nch == 0 || nf <= 0) return;
    const uint32_t nc = std::min<uint32_t>(nch, 2u);
    const float* left = out[0] ? in[0] : nullptr;
    const float* right = nc > 1 && out[1] ? in[1] : nullptr;
    const Controls target = target_controls();
    if (target.drive != target_drive_) {
      target_drive_ = target.drive;
      target_gain_ = drive_gain(target.drive);
    }
    if (target.level != target_level_position_) {
      target_level_position_ = target.level;
      target_level_ = output_gain(target.level);
    }
    const bool can_share = nc == 2 && left && left == right && stereo_equal_;
    const bool mono_continuation = stereo_equal_ && left && !right;
    if (!can_share && !mono_continuation && right_stale_) {
      channels_[1] = channels_[0];
      right_stale_ = false;
    }
    if (!mono_continuation && left != right) stereo_equal_ = false;
    for (int32_t i = 0; i < nf; ++i) {
      if (until_update_ == 0) {
        advance_filters(target);
        update_dry_target();
        until_update_ = kControlPeriod;
      }
      --until_update_;
      approach(gain_, target_gain_, sample_smoothing_);
      approach(level_, target_level_, sample_smoothing_);
      if (approach(blend_, target.blend, sample_smoothing_)) update_dry_target();
      if (dry_target_ != dry_lag_samples_) {
        const float delta = dry_target_ - dry_lag_samples_;
        constexpr float rate_limit = 0.0625f;
        dry_lag_samples_ = std::fabs(delta) <= rate_limit ? dry_target_
            : dry_lag_samples_ + std::copysign(rate_limit, delta);
        set_dry_lag(dry_lag_samples_);
      }
      if (approach(active_.drive, target.drive, sample_smoothing_)) {
        makeup_ = drive_makeup(active_.drive);
        bias_ = drive_bias(active_.drive);
        offset_ = bias_ * (1.f - bias_ * bias_ / 3.f);
        rail_mix_ = drive_rail_mix(active_.drive);
      }
      // O Evil pode entregar a mesma entrada mono para os dois canais,
      // inclusive com a primeira saida compartilhando esse buffer.
      const float input[2] = {left ? left[i] : 0.f, right ? right[i] : 0.f};
      for (uint32_t ch = 0; ch < (can_share ? 1u : nc); ++ch) {
        if (!in[ch] || !out[ch]) continue;
        Channel& channel = channels_[ch];
        const float sample = input[ch];
        const float dry = finite(sample) ? std::clamp(sample, -16.f, 16.f) : 0.f;
        const float wet = channel.wet(dry, gain_, bias_, offset_, rail_mix_, makeup_, cab_amount_);
        const float aligned = channel.dry_delay.tick(dry, dry_lag_, dry_fraction_);
        const float dry_path = blend_ > 0.f ? aligned : dry;
        const float mixed = dry_path + blend_ * (wet - dry_path);
        const float y = channel.treble.tick_eq(channel.mid.tick_eq(channel.bass.tick_eq(mixed))) * level_;
        out[ch][i] = finite(y) ? y : 0.f;
      }
      if (can_share) out[1][i] = out[0][i];
    }
    if (can_share || mono_continuation) right_stale_ = true;
  }

private:
  // Tempo do controle em amostras, independente de como o host agrupa frames.
  static constexpr int kControlPeriod = 48;

  static bool approach(float& value, float target, float rate, float epsilon = 0.00001f) {
    if (value == target) return false;
    const float delta = target - value;
    const float next = value + rate * delta;
    value = std::fabs(delta) <= epsilon || next == value ? target : next;
    return true;
  }

  static float drive_gain(float position) {
    return 0.9f * std::exp2(5.7f * position);
  }

  static float calibrated_drive(float position, uint8_t mode) {
    if (mode > kV2_1000 || position <= 0.75f) return position;
    // Mantem a inclinacao ao entrar no ultimo quarto e encosta em 0,85 no maximo.
    const float excess = position - 0.75f;
    return 0.75f + excess / (1.f + 6.f * excess);
  }

  static float drive_makeup(float drive) { return 0.88f / (1.f + 2.80f * drive); }
  static float drive_bias(float drive) { return 0.03f + 0.11f * drive; }
  static float drive_rail_mix(float drive) { return 0.18f + 0.25f * drive; }

  void update_dry_target() {
    const float engage = std::min(1.f, 40.f * blend_);
    if (engage == phase_engage_ && cab_amount_ == phase_cab_ && early_ + late_ == phase_v1_) return;
    phase_engage_ = engage;
    phase_cab_ = cab_amount_;
    phase_v1_ = early_ + late_;
    // Ajustado em 48 kHz pelo erro complexo do blend. A ponta dry
    // segue direta; a interpolacao so entra durante mudancas de controle.
    dry_target_ = engage * (2.f + cab_amount_ * (5.f - 2.f * phase_v1_));
  }

  void set_dry_lag(float lag) {
    dry_lag_ = static_cast<uint32_t>(lag);
    dry_fraction_ = lag - static_cast<float>(dry_lag_);
  }

  static float output_gain(float position) {
    const float db_per_unit = position < 0.5f ? 48.f : 36.f;
    return std::pow(10.f, (position - 0.5f) * db_per_unit * 0.05f);
  }

  Controls target_controls() const {
    const uint8_t mode = c.voicing <= kV1_Early ? c.voicing : static_cast<uint8_t>(kV2_500);
    return {
      normalized(c.level, 0.5f), normalized(c.blend, 0.75f),
      calibrated_drive(normalized(c.drive, 0.45f), mode), normalized(c.presence, 0.5f),
      normalized(c.bass, 0.5f), normalized(c.mid, 0.5f),
      normalized(c.treble, 0.5f), c.bass_40hz, mode
    };
  }

  void advance_filters(const Controls& target) {
    const bool pres = approach(active_.presence, target.presence, filter_smoothing_, 0.0005f);
    const bool bass = approach(active_.bass, target.bass, filter_smoothing_, 0.0005f);
    const bool mid = approach(active_.mid, target.mid, filter_smoothing_, 0.0005f);
    const bool treble = approach(active_.treble, target.treble, filter_smoothing_, 0.0005f);
    const bool shifted_bass = approach(bass_center_, target.bass_40hz ? 40.f : 80.f, filter_smoothing_, 0.01f);
    const bool shifted_mid = approach(mid_center_, mid_center(target.voicing), filter_smoothing_, 0.05f);
    const bool cab_changed = approach(cab_amount_, cab_amount(target.voicing), filter_smoothing_, 0.0005f);
    const bool early = approach(early_, target.voicing == kV1_Early ? 1.f : 0.f, filter_smoothing_, 0.0005f);
    const bool late = approach(late_, target.voicing == kV1_Late ? 1.f : 0.f, filter_smoothing_, 0.0005f);
    const bool voice_changed = cab_changed || early || late;
    if (pres || bass || mid || treble || shifted_bass || shifted_mid || voice_changed)
      update_filters(pres, bass || shifted_bass || early, mid || shifted_mid, treble || early, voice_changed);
  }

  static float mid_center(uint8_t mode) {
    return mode == kV2_1000 || mode == kV2_1000_Raw ? 1000.f : 500.f;
  }

  static float cab_amount(uint8_t mode) {
    return mode == kV2_500_Raw || mode == kV2_1000_Raw ? 0.f : 1.f;
  }

  void update_filters(bool pres_changed, bool bass_changed, bool mid_changed,
                      bool treble_changed, bool voice_changed) {
    if (voice_changed) {
      Biquad character, post, cab, cab_top;
      const float v2 = std::max(0.f, 1.f - early_ - late_);
      const float center = 785.f - 50.f * late_;
      const float q = 0.64f + 0.54f * v2;
      const float v2_cab = v2 * cab_amount_;
      character.set_peaking(fs_, center, q, -12.f + 3.f * (early_ + late_));
      post.set_peaking(fs_, center, q + 0.32f * v2_cab,
                       -24.f + 14.f * early_ + 10.f * late_ + 4.5f * v2_cab);
      cab.set_lowpass(fs_, 3900.f + 500.f * early_, 0.68f);
      cab_top.set_lowpass(fs_, fs_ * 0.45f + v2 * (3300.f - fs_ * 0.45f), 0.707f);
      for (Channel& channel : channels_) {
        channel.character.set_coefficients(character);
        channel.post_character.set_coefficients(post);
        channel.cabinet.set_coefficients(cab);
        channel.cabinet_top.set_coefficients(cab_top);
      }
    }
    if (pres_changed) {
      Biquad pres;
      const float p = active_.presence;
      pres.set_peaking(fs_, 1450.f + 4000.f * p, 0.6f, 20.f * p * (0.55f + 0.45f * p));
      for (Channel& channel : channels_) channel.presence.set_coefficients(pres);
    }
    if (bass_changed) {
      Biquad bass;
      const float db = (active_.bass - 0.5f) * 24.f;
      bass.set_peaking(fs_, bass_center_, 0.55f, db);
      if (early_ > 0.f) {
        Biquad shelf;
        shelf.set_lowshelf(fs_, bass_center_, 0.75f, db);
        bass.set_coefficients(shelf, early_);
      }
      for (Channel& channel : channels_) channel.bass.set_coefficients(bass);
    }
    if (mid_changed) {
      Biquad mid;
      mid.set_peaking(fs_, mid_center_, 0.85f, (active_.mid - 0.5f) * 24.f);
      for (Channel& channel : channels_) channel.mid.set_coefficients(mid);
    }
    if (treble_changed) {
      Biquad treble;
      const float db = (active_.treble - 0.5f) * 24.f;
      treble.set_peaking(fs_, 3300.f, 0.55f, db);
      if (early_ > 0.f) {
        Biquad shelf;
        shelf.set_highshelf(fs_, 3000.f, 0.75f, db);
        treble.set_coefficients(shelf, early_);
      }
      for (Channel& channel : channels_) channel.treble.set_coefficients(treble);
    }
  }

  float fs_ = 48000.f;
  float sample_smoothing_ = 0.f, filter_smoothing_ = 0.f;
  float gain_ = 1.f, level_ = 1.f, blend_ = 0.f;
  float makeup_ = 1.f, bias_ = 0.f, offset_ = 0.f, rail_mix_ = 0.f;
  float phase_engage_ = -1.f, phase_cab_ = -1.f, phase_v1_ = -1.f;
  float dry_target_ = 0.f, dry_lag_samples_ = 0.f;
  float dry_fraction_ = 0.f;
  uint32_t dry_lag_ = 0;
  float target_gain_ = 1.f, target_level_ = 1.f;
  float target_drive_ = -1.f, target_level_position_ = -1.f;
  float bass_center_ = 80.f, mid_center_ = 500.f, cab_amount_ = 1.f;
  float early_ = 0.f, late_ = 0.f;
  int until_update_ = 0;
  bool right_stale_ = false, stereo_equal_ = true;
  Controls active_;
  Channel channels_[2];
};

} // namespace sansamp
