# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2e (Esmeralda): linha curta de status real do NAM A2 Pro em /tmp/mx5_nam.txt.
- Thread RT de audio faz apenas 2 stores atomicos relaxed (custo zero).
- Thread painel::laco (Core 3, baixa prioridade) formata e grava /tmp/mx5_nam.txt via rename atomico
  somente quando o texto muda (zero I/O repetido).
- Nunca inventa '% de capacidade'; reporta apenas fatos reais: modo (FULL/LITE/AUTO), 48k, MONO/STEREO e nome do modelo.
"""
import sys

p = sys.argv[1]
s = open(p, encoding='utf-8').read()


def troca(velho, novo, n=1):
    global s
    c = s.count(velho)
    if c != n:
        sys.exit('v92_status_line: trecho %dx (esperado %d): %r' % (c, n, velho[:90]))
    s = s.replace(velho, novo)


# 1) Atomicos leves para modo (0=LITE, 1=FULL, 2=AUTO) e mono (1=mono, 0=stereo)
troca(
    'std::atomic<int> g_dbg_act{-9}, g_dbg_fade{-9}, g_dbg_idx{-9}, g_dbg_nm{-9}, g_dbg_rd{-9};',
    'std::atomic<int> g_dbg_act{-9}, g_dbg_fade{-9}, g_dbg_idx{-9}, g_dbg_nm{-9}, g_dbg_rd{-9}, g_dbg_mode{1}, g_dbg_mono{1};',
)

# 2) Store relaxed na entrada de nam_process_gonk_impl (logo apos ler hl)
troca(
    'const int hl = pro::mode(this_); // [mx5-v8] 0 LITE, 1 FULL, 2 AUTO (Bit Mode)',
    'const int hl = pro::mode(this_); // [mx5-v8] 0 LITE, 1 FULL, 2 AUTO (Bit Mode)\n  g_dbg_mode.store(hl, std::memory_order_relaxed);\n  g_dbg_mono.store(numChannels <= 1u ? 1 : 0, std::memory_order_relaxed);',
)

# 3) Atualizar /tmp/mx5_nam.txt na thread de fundo painel::laco (somente quando mudar)
troca(
    '    if (!lang_ok && agora > 60.0) // Evil rodando ha 1 min: o idioma montado nesta partida esta confirmado',
    '''    {
      // [mx5-v92e] linha curta de status real do NAM A2 Pro (gravada so quando muda)
      static std::string ult_nam_st;
      char stbuf[96];
      const bool pr = g_models_ready.load(std::memory_order_acquire);
      const int act = g_dbg_act.load(std::memory_order_relaxed);
      const int md = g_dbg_mode.load(std::memory_order_relaxed);
      const bool mn = g_dbg_mono.load(std::memory_order_relaxed) != 0;
      const char* mstr = md == 0 ? "A2 LITE" : md == 1 ? "A2 FULL" : "A2 AUTO";
      if (!pr)
        std::snprintf(stbuf, sizeof stbuf, "NAM LOADING...");
      else if (act < 0 || act >= static_cast<int>(g_cached_models.size()))
        std::snprintf(stbuf, sizeof stbuf, "%s | 48k | EMPTY SLOT", mstr);
      else
      {
        std::string nm_s = g_cached_models[static_cast<size_t>(act)].display_name;
        if (nm_s.size() > 4 && nm_s.substr(nm_s.size() - 4) == ".nam")
          nm_s.resize(nm_s.size() - 4);
        if (nm_s.size() > 26)
          nm_s = nm_s.substr(0, 25) + "~";
        std::snprintf(stbuf, sizeof stbuf, "%s | 48k | %s | %s", mstr, mn ? "MONO" : "2CH", nm_s.c_str());
      }
      std::string cur_st(stbuf);
      if (cur_st != ult_nam_st)
      {
        if (FILE* sf = std::fopen("/tmp/mx5_nam.tmp", "w"))
        {
          std::fputs(cur_st.c_str(), sf);
          std::fclose(sf);
          std::rename("/tmp/mx5_nam.tmp", "/tmp/mx5_nam.txt");
          ult_nam_st = std::move(cur_st);
        }
      }
    }
    if (!lang_ok && agora > 60.0) // Evil rodando ha 1 min: o idioma montado nesta partida esta confirmado''',
)

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v92_status_line ok (/tmp/mx5_nam.txt)')
