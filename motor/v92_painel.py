# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: volume igual entre modelos NAM + servico da pagina 4 do Global Settings. Aplica depois de v92_fadein.py.
Ideia do volume vista no lolgab/mods-for-legacy-headrush (GPL): codigo proprio, so a ideia.

1. Volume igual: na pre-carga le metadata.loudness de cada .nam. Ligado, a saida do NAM A2 Pro ganha
   (-18 dB - loudness), limitado a +-24 dB; modelo sem o dado fica como esta. Liga/desliga pela pagina 4
   (arquivo /media/az01-internal/Evil/mx5mod_loud existe = ligado; fica guardado entre reinicios).
2. Pagina 4: a tela grava "/tmp/mx5p4_req" (Date.now() + comando) a cada 1 s enquanto aberta. Uma thread
   de prioridade minima no nucleo 3 responde em /tmp/mx5p4.txt (chave=valor) so enquanto houver pedidos.
   Comandos: view, trash (esvazia a lixeira do pen drive), loud0, loud1.
uso: python3 v92_painel.py <build>/patch/nam_hook.cpp"""
import sys
p = sys.argv[1]
s = open(p).read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_painel: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)


# --- 1. volume igual entre modelos
troca('''struct CachedModel
{
  std::string display_name; // filename only, for sorting
  nlohmann::json config;
};''', '''struct CachedModel
{
  std::string display_name; // filename only, for sorting
  nlohmann::json config;
  float loud = NAN; // [mx5-v92] metadata.loudness (dB); NAN = o .nam nao traz
};
std::atomic<bool> g_loud_on{false}; // [mx5-v92] volume igual entre modelos (pagina 4)''')
troca('        found.push_back(CachedModel{filename, std::move(j)});',
      '''        float ld = NAN; // [mx5-v92]
        try
        {
          const auto& md = j.at("metadata");
          if (md.is_object() && md.contains("loudness") && md["loudness"].is_number())
            ld = md["loudness"].get<float>();
        }
        catch (...) {}
        found.push_back(CachedModel{filename, std::move(j)});
        found.back().loud = ld;''')
troca('  float env = 0.f, gg = 1.f;', '  float env = 0.f, gg = 1.f, lg = 1.f; // lg: [mx5-v92] ganho do volume igual')
troca('''        output[ch][i] = std::clamp(output[ch][i] * out_gain, -1.0f, 1.0f);
}''', '''        output[ch][i] = std::clamp(output[ch][i] * out_gain * px.lg, -1.0f, 1.0f);
}''')
troca('''  for (uint32_t ch = 0; ch < numChannels; ++ch)
    if (input[ch] && output[ch])
      for (int32_t i = 0; i < numFrames; ++i)
        output[ch][i] = std::clamp(output[ch][i] * out_gain * px.lg, -1.0f, 1.0f);''',
      '''  {
    // [mx5-v92] volume igual: a troca de modelo acontece no silencio do fade; o ganho anda bloco a bloco
    float lt = 1.f;
    const int ai = s.active_index.load(std::memory_order_relaxed);
    if (g_loud_on.load(std::memory_order_relaxed) && g_models_ready.load(std::memory_order_acquire) && ai >= 0
        && ai < static_cast<int>(g_cached_models.size()))
    {
      const float ld = g_cached_models[static_cast<size_t>(ai)].loud;
      if (std::isfinite(ld))
        lt = std::pow(10.f, std::clamp(-18.f - ld, -24.f, 24.f) / 20.f);
    }
    px.lg += (lt - px.lg) * 0.25f;
  }
  for (uint32_t ch = 0; ch < numChannels; ++ch)
    if (input[ch] && output[ch])
      for (int32_t i = 0; i < numFrames; ++i)
        output[ch][i] = std::clamp(output[ch][i] * out_gain * px.lg, -1.0f, 1.0f);''')

# --- 2. servico da pagina 4 (no fim do arquivo)
s += r'''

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
'''
open(p, 'w').write(s)
print('ok v92_painel')
