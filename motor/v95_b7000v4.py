# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.5 (teste): B Dist 7000 passa do B7000v3 para o B7000v4 (B7000v4/motor/bdist_b7000_v4.h).
Mantem /tmp/bdist_r41, /tmp/bdist_original e o mono L==R. Acrescenta o autoteste sem cabo:
/tmp/bdist_test_in.f32 (float32 mono 48 kHz, ate 60 s) -> o bloco ligado processa o arquivo no motor de
fabrica, na Rev 4.1 e no V4 com os mesmos knobs, fica mudo durante o teste e grava
/tmp/bdist_test_nat.f32, /tmp/bdist_test_r41.f32, /tmp/bdist_test_v4.f32 e /tmp/bdist_test_ok.
uso (WSL): python3 v95_b7000v4.py <build>/patch/nam_hook.cpp  (depois do v94_b7000v3.py)"""
import sys
p = sys.argv[1]
full = open(p, encoding='utf-8').read()
k = full.find('namespace bdistx\n{')
if k < 0 or full.count('namespace bdistx\n{') != 1 or 'b7000v3::' not in full or 'b7000v4::' in full:
    sys.exit('v95_b7000v4: precisa do v94_b7000v3.py aplicado uma vez (e ainda sem o v4)')
k = full.rfind('#include "bdist_b7k.h"', 0, k)
head, s = full[:k], full[k:]

def troca(velho, novo):
    global s
    if s.count(velho) != 1:
        sys.exit('v95_b7000v4: trecho %dx: %r' % (s.count(velho), velho[:80]))
    s = s.replace(velho, novo)

troca('#include "bdist_b7000_v3.h"', '#include "bdist_b7000_v4.h"')
s = s.replace('b7000v3::', 'b7000v4::')
troca('bdist: B7000v3 instalado', 'bdist: B7000v4 instalado (autoteste /tmp/bdist_test_in.f32)')
troca('void watcher()\n', '''// [mx5-v95] autoteste do B Dist sem cabo de reamp (fabrica x Rev 4.1 x V4 com a mesma DI e os mesmos knobs)
std::atomic<int> g_btest{0}; // 0 parado, 2 rodando, 3 terminou (falta gravar)
std::vector<float> g_bt_in, g_bt_nat, g_bt_r41, g_bt_v4;
size_t g_bt_pos = 0;
bdist_b7k::Channel g_bt_c41;
b7000v4::Channel g_bt_cv4;
float g_bt_tin[1024], g_bt_n0[1024], g_bt_n1[1024], g_bt_o41[1024], g_bt_ov4[1024];

void watcher()
''')
troca('      g_use_r41.store(g_r41_boot || access("/tmp/bdist_r41", F_OK) == 0, std::memory_order_relaxed);\n',
      '''      g_use_r41.store(g_r41_boot || access("/tmp/bdist_r41", F_OK) == 0, std::memory_order_relaxed);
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
''')
troca('''  if (!I || m[0x26b] != 0 || g_use_orig.load(std::memory_order_relaxed))
''', '''  if (I && m[0x26b] == 0 && nch <= 8 && g_btest.load() == 2)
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
  if (!I || m[0x26b] != 0 || g_use_orig.load(std::memory_order_relaxed))
''')
open(p, 'w', encoding='utf-8', newline='\n').write(head + s)
print('v95_b7000v4 ok (B7000v4 padrao + autoteste)')
