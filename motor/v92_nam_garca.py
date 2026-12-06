# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2g (Garca): refinamentos finais do NAM A2 Pro para baixo:
1. Cache binario .namb (CBOR + header com magic/version/src_size/src_mtime/FNV-1a) em NAM/.namb_cache/
   - Acelera boot e recarga em ~5-10x pulando parse JSON ASCII + validacao redundante em arquivos ja validados.
   - Escrita atomica (.tmp + rename); qualquer corrupcao/queda de luz cai silenciosamente no JSON original.
   - Zero impacto no audio cru e invisivel para nam-sync.sh / lista de .nam.
2. Noise Gate para baixo com hold de 40 ms (ciclo completo de Drop F0 = 45.8 ms), envelope 60 ms,
   histerese -6 dB, ataque 0.5 ms (preserva transiente) e release suave (~26 ms). Snap exato 1.0 em bypass.
3. Leitura informativa de metadata.input_level_dbu (TONE3000/NAM padrao) na linha de status /tmp/mx5_nam.txt
   sem alterar o ganho/audio cru.
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_nam_garca: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)


# 1) Include <sys/stat.h> para stat()/mkdir()
troca(
    '#include <sys/resource.h>',
    '#include <sys/resource.h>\n#include <sys/stat.h>',
)

# 2) Campo in_dbu em CachedModel + helpers de cache binario .namb
troca(
    '''struct CachedModel
{
  std::string display_name; // filename only, for sorting
  nlohmann::json config;
  float loud = NAN; // [mx5-v92] metadata.loudness (dB); NAN = o .nam nao traz
};''',
    '''struct CachedModel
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
}''',
)

# 3) Usar cache .namb + ler metadata.input_level_dbu no preload_models_in_background()
#    Escrita dos .namb novos acontece APOS g_models_ready=true para zero atraso no 1o boot!
troca(
    '    std::vector<CachedModel> found;',
    '    std::vector<CachedModel> found;\n    struct PendingCache { std::string cdir, cpath; uint64_t sz; int64_t mt; std::string display_name; };\n    std::vector<PendingCache> pending_cache;\n    const std::string namb_cdir = std::getenv("NAM_MODEL_DIR") ? (std::string(model_dir()) + "/.namb_cache") : std::string("/media/az01-internal/Evil/namb_cache");\n    struct stat namb_dst{};\n    const bool namb_has_dir = (::stat(namb_cdir.c_str(), &namb_dst) == 0);',
)

troca(
    '''      try
      {
        std::ifstream in(entry.path());
        nlohmann::json j;
        in >> j;
        // Fully test-construct the model here, not just parse its JSON --
        // a file can have perfectly valid JSON syntax but a corrupt/
        // malformed weight architecture that only throws once nam::get_dsp
        // actually tries to build the DSP graph from it. Confirmed on real
        // hardware: one such file caused occasional full-device reboots
        // when a switch happened to land on it, even though preload's
        // JSON-parse-only check let it through. Discarded immediately --
        // this is purely a validity check, the real DSP gets built fresh
        // per channel at actual switch time (see switch_model_in_background).
        // A file that fails this never enters g_cached_models at all, so
        // with N *.nam files and one corrupt, the pedal behaves as if there
        // are only N-1 -- exactly like the corrupt file was never there.
        { auto discard = nam::get_dsp(j); }
        float ld = NAN; // [mx5-v92]
        try
        {
          const auto& md = j.at("metadata");
          if (md.is_object() && md.contains("loudness") && md["loudness"].is_number())
            ld = md["loudness"].get<float>();
        }
        catch (...) {}
        found.push_back(CachedModel{filename, std::move(j)});
        found.back().loud = ld;
      }''',
    '''      try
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
      }''',
)

troca(
    '''    g_calibration_cache.assign(found.size(), CalibrationEntry{});
    g_cached_models = std::move(found);
    g_models_ready.store(true, std::memory_order_release);''',
    '''    g_calibration_cache.assign(found.size(), CalibrationEntry{});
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
    }''',
)

# 4) Noise Gate para baixo: adicionar gate_hold em pro::Extra e atualizar logica do GATE
troca(
    '  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual',
    '  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual\n  int gate_hold = 0; // [mx5-v92g] hold 40 ms para subgrave (Drop F0 = 45.8 ms)',
)

troca(
    '''    // GATE (THRESH guarda o limiar linear, -60..0 dB; no minimo = desligado)
    const float thr0 = pro::f(this_, 0x5b0);
    const bool gate_on = thr0 > 0.0011f;
    const float thr = thr0 * 0.316228f; // [mx5-v9] 10 dB abaixo do valor guardado (padrao -30 -> -40 dB)
    for (int32_t i = 0; i < numFrames && i < 512; ++i)
    {
      float a = 0.f;
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        if (input[ch]) a = std::max(a, std::fabs(input[ch][i]));
      px.env = a > px.env ? a : px.env * 0.99958f; // ~50 ms
      const float target = !gate_on ? 1.f : px.env > thr ? 1.f : px.env < thr * 0.5f ? 0.f : px.gg;
      px.gg += (target - px.gg) * (target > px.gg ? 0.02f : 0.0015f);
      for (uint32_t ch = 0; ch < numChannels && ch < 2; ++ch)
        if (input[ch]) px.dry[ch][i] = input[ch][i] * px.gg;
    }''',
    '''    // GATE (THRESH guarda o limiar linear, -60..0 dB; no minimo = desligado)
    // [mx5-v92g] hold 40 ms + envelope 60 ms + histerese -6 dB + ataque 0.5 ms + release ~26 ms
    const float thr0 = pro::f(this_, 0x5b0);
    const bool gate_on = thr0 > 0.0011f;
    const float thr = thr0 * 0.316228f; // [mx5-v9] 10 dB abaixo do valor guardado (padrao -30 -> -40 dB)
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
    }''',
)

# 5) Mostrar 2 linhas de telemetria real (modo, 48k, MONO/2CH, CAB/AMP ONLY, dBu, loudness + nome completo) em /tmp/mx5_nam.txt
troca(
    '      char stbuf[96];',
    '      char stbuf[160];',
)

troca(
    '''        std::string nm_s = g_cached_models[static_cast<size_t>(act)].display_name;
        if (nm_s.size() > 4 && nm_s.substr(nm_s.size() - 4) == ".nam")
          nm_s.resize(nm_s.size() - 4);
        if (nm_s.size() > 26)
          nm_s = nm_s.substr(0, 25) + "~";
        std::snprintf(stbuf, sizeof stbuf, "%s | 48k | %s | %s", mstr, mn ? "MONO" : "2CH", nm_s.c_str());''',
    '''        const auto& cm = g_cached_models[static_cast<size_t>(act)];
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
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | %.0fdBu", cm.in_dbu);
        if (f_ok(cm.loud, -120.f, 40.f) && mp < static_cast<int>(sizeof meta))
          mp += std::snprintf(meta + mp, sizeof meta - static_cast<size_t>(mp), " | %.1fdB", cm.loud);
        std::snprintf(stbuf, sizeof stbuf, "%s\\n%s", meta, nm_s.c_str());''',
)

# 5b) [mx5-v92h] Gravar contagem real de modelos NAM carregados em /tmp/mx5_nam_cnt (para trava adaptativa 0..N-1)
troca(
    '      const bool pr = g_models_ready.load(std::memory_order_acquire);',
    '''      const bool pr = g_models_ready.load(std::memory_order_acquire);
      static int s_last_cnt = -1;
      if (pr)
      {
        const int cur_cnt = static_cast<int>(g_cached_models.size());
        if (cur_cnt != s_last_cnt)
        {
          if (std::FILE* cf = std::fopen("/tmp/mx5_nam_cnt.tmp", "w"))
          {
            std::fprintf(cf, "%d\\n", cur_cnt);
            std::fclose(cf);
            std::rename("/tmp/mx5_nam_cnt.tmp", "/tmp/mx5_nam_cnt");
          }
          s_last_cnt = cur_cnt;
        }
      }''',
)

# 6) [mx5-v92h] EQ PRE / POST usando os modos D(4)=AUTO+PRE, E(5)=FULL+PRE, G(7)=LITE+PRE do 8-Bit Crush
troca(
    '''  if (m[0x5d7] == 3 && m[0x5e0] == 2 && m[0x5e3] == 2 && m[0x5e6] == 2) return 1; // B = FULL
  if (m[0x5dd] == 2 && m[0x5e6] == 2 && m[0x5d7] == 0 && m[0x5e0] == 0 && m[0x5e3] == 0) return 1; // [mx5-v9] A (padrao de fabrica) = FULL
  if (m[0x5d7] == 1 && m[0x5e0] == 3 && m[0x5e3] == 3) return 0; // [mx5-v9] C = LITE
  return 2; // resto (Off) = AUTO
}''',
    '''  if (m[0x5d7] == 3 && m[0x5e0] == 2 && m[0x5e3] == 2 && m[0x5e6] == 2) return 1; // B = FULL (POST)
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
}''',
)

# Atualizar coeficientes do EQ antes do NAM e aplicar PRE quando eq_pre(this_) == true
troca(
    '''    px.sm_in = (std::fabs(in_gain - g_in) < 1e-6f) ? in_gain : g_in;
  }''',
    '''    px.sm_in = (std::fabs(in_gain - g_in) < 1e-6f) ? in_gain : g_in;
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
          output[ch][i] = std::clamp(w + (ew - w) * cur_eq, -1.0f, 1.0f);
        }
      }
      px.sm_eq_wet = cur_eq;
    }
    else
      px.sm_eq_wet = eq_wet_t;
  }''',
)

# No pos-NAM, pular recalculo duplicado e so rodar EQ se !eq_is_pre
troca(
    '''  {
    // [mx5-v92e] Bass EQ (80 Hz / 2.8 kHz + MID parametrico desacoplado) + Crossover LR2 140 Hz no BLEND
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
      px.lo.set(0, 80.f, 0.707f, px.sm_bass);    // Bass shelf 80 Hz (peso firme sem lama)
      px.hi.set(2, 2800.f, 0.707f, px.sm_treb);  // Treble shelf 2.8 kHz (clank/ataque de baixo)
      px.mid.set(1, px.sm_fq, px.sm_q, px.sm_mid);
      px.hp.set(3, 140.f, 0.5f, 0.f);            // LR2 HPF 140 Hz no NAM
      px.lp.set(4, 140.f, 0.5f, 0.f);            // LR2 LPF 140 Hz no limpo (sub-grave solido)
      px.eq_on = std::fabs(bass_t) > 0.05f || std::fabs(treb_t) > 0.05f || std::fabs(mid_t) > 0.05f;
      std::memcpy(px.last, now, sizeof now);
    }
    const float eq_wet_t = px.eq_on ? 1.f : 0.f;
    const bool run_eq = px.eq_on || px.sm_eq_wet > 1e-4f;
    const bool run_blend = mix_t < 0.995f || px.sm_mix < 0.995f;''',
    '''  {
    // [mx5-v92h] Pos-NAM: aplica EQ somente se !eq_is_pre; BLEND com crossover LR2 140 Hz sempre no final
    const float mix_t = pro::blend(this_);
    const float eq_wet_t = px.eq_on ? 1.f : 0.f;
    const bool run_eq = !eq_is_pre && (px.eq_on || px.sm_eq_wet > 1e-4f);
    const bool run_blend = mix_t < 0.995f || px.sm_mix < 0.995f;''',
)
troca(
    '''      px.sm_eq_wet = cur_eq;
      px.sm_mix = cur_mix;
    }
    else
    {
      px.sm_eq_wet = eq_wet_t;
      px.sm_mix = mix_t;''',
    '''      if (!eq_is_pre) px.sm_eq_wet = cur_eq;
      px.sm_mix = cur_mix;
    }
    else
    {
      if (!eq_is_pre) px.sm_eq_wet = eq_wet_t;
      px.sm_mix = mix_t;''',
)

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_nam_garca ok (.namb cache + bass gate 40ms hold + input_level_dbu + EQ PRE/POST)')
