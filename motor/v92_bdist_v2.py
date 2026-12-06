# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""[mx5-v93] B Dist 7000: motor B7000v2 (bdist_b7000_v2.h) como padrao, com a Rev 4.1 ainda dentro do hook.
- Chave ao vivo /tmp/bdist_r41 (ou NAM/nam_bdist_r41.txt na partida): volta para a Rev 4.1 sem reiniciar.
- /tmp/bdist_original continua voltando ao B Dist 7000 de fabrica.
- Mono quando L == R (a MX5 manda o mesmo sinal nos dois canais): processa 1 canal e copia (metade da CPU;
  o B7000v2 com oversampling 4x em double custa ~5x a Rev 4.1 no ARMv7). Ao voltar para estereo o estado do
  canal 0 e copiado para o 1 (sem clique).
uso (WSL): python3 v92_bdist_v2.py <build>/patch/nam_hook.cpp  (depois do v92_bdist.py; precisa de bdist_b7000_v2.h)
"""
import sys
p = sys.argv[1]
full = open(p, encoding='utf-8').read()
k = full.find('namespace bdistx\n{')
if k < 0 or full.count('namespace bdistx\n{') != 1 or 'b7000v2::' in full:
    sys.exit('v92_bdist_v2: precisa do v92_bdist.py aplicado uma vez (e ainda sem o v2)')
k = full.rfind('#include "bdist_b7k.h"', 0, k)
head, s = full[:k], full[k:]   # so mexe no trecho do B Dist


def troca(velho, novo):
    global s
    if s.count(velho) != 1:
        sys.exit('v92_bdist_v2: trecho %dx: %r' % (s.count(velho), velho[:80]))
    s = s.replace(velho, novo)


troca('#include "bdist_b7k.h"\n', '#include "bdist_b7k.h"\n#include "bdist_b7000_v2.h"\n')
troca('std::atomic<bool> g_use_orig{false};\n', 'std::atomic<bool> g_use_orig{false};\nstd::atomic<bool> g_use_r41{false};\nbool g_r41_boot = false;\n')
troca('  bdist_b7k::Channel ch[2];\n  bool was_off = true;\n',
      '  bdist_b7k::Channel ch[2];\n  b7000v2::Channel v2[2];\n  bool v2_mono = true;\n  bool was_off = true;\n')
troca('      g_use_orig.store(access("/tmp/bdist_original", F_OK) == 0, std::memory_order_relaxed);\n',
      '      g_use_orig.store(access("/tmp/bdist_original", F_OK) == 0, std::memory_order_relaxed);\n'
      '      g_use_r41.store(g_r41_boot || access("/tmp/bdist_r41", F_OK) == 0, std::memory_order_relaxed);\n')
troca('''  if (I->was_off || I->ch[0].fs != fs)
  {
    I->ch[0].reset(fs);
    I->ch[1].reset(fs);
    I->was_off = false;
  }
''', '''  if (I->was_off || I->ch[0].fs != fs)
  {
    I->ch[0].reset(fs);
    I->ch[1].reset(fs);
    I->v2[0].reset(fs);
    I->v2[1].reset(fs);
    I->v2_mono = true;
    I->was_off = false;
  }
''')
troca('''  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  for (uint32_t c = 0; c < n2; ++c)
  {
    if (!in[c] || !out[c])
      continue;
    I->ch[c].process_block(in[c], out[c], nf, p);
  }
''', '''  const uint32_t n2 = std::min<uint32_t>(nch, 2u);
  if (g_use_r41.load(std::memory_order_relaxed))
  {
    for (uint32_t c = 0; c < n2; ++c)
    {
      if (!in[c] || !out[c])
        continue;
      I->ch[c].process_block(in[c], out[c], nf, p);
    }
  }
  else
  {
    // [mx5-v93] B7000v2: mesmos parametros da Rev 4.1
    b7000v2::Params q;
    q.dist_lev = p.dist_lev; q.drive = p.drive; q.blend = p.blend; q.master = p.master;
    q.bass_db = p.bass_db; q.lomid_db = p.lomid_db; q.himid_db = p.himid_db; q.treb_db = p.treb_db;
    q.lomid_hz = p.lomid_hz; q.himid_hz = p.himid_hz; q.bite = p.bite; q.growl = p.growl;
    const bool two = n2 == 2 && in[1] && out[1];
    const bool mono = !two || std::memcmp(in[0], in[1], static_cast<size_t>(nf) * sizeof(float)) == 0;
    if (mono)
    {
      I->v2[0].process_block(in[0], out[0], nf, q);
      if (two && out[1] != out[0])
        std::memcpy(out[1], out[0], static_cast<size_t>(nf) * sizeof(float));
      I->v2_mono = true;
    }
    else
    {
      if (I->v2_mono)
        I->v2[1] = I->v2[0]; // continua do mesmo estado: sem clique ao abrir o estereo
      I->v2[0].process_block(in[0], out[0], nf, q);
      I->v2[1].process_block(in[1], out[1], nf, q);
      I->v2_mono = false;
    }
  }
''')
troca('''  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));''', '''  g_r41_boot = std::filesystem::exists(model_dir() / "nam_bdist_r41.txt", ec);
  g_orig = reinterpret_cast<Fn>(static_cast<uintptr_t>(w[8]));''')
troca('  nam_a2_log("bdist: B7K Ultra Edition instalado no B Dist 7000");',
      '  nam_a2_log("bdist: B7000v2 instalado no B Dist 7000 (Rev 4.1 por /tmp/bdist_r41%s)", g_r41_boot ? ", ATIVA por nam_bdist_r41.txt" : "");')
open(p, 'w', encoding='utf-8', newline='\n').write(head + s)
print('ok v92_bdist_v2 (B7000v2 padrao, Rev 4.1 por chave, mono L==R)')
