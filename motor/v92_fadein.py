# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: NAM recem-criado (troca de rig) entra com fade-in em vez de comecar seco (dava picote na troca de rig)."""
import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
a = """      s.ready.store(true, std::memory_order_release);
      ready = true;
      s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
      s.force_recalibrate = false;
    }"""
assert s.count(a) == 1, s.count(a)
s = s.replace(a, """      s.ready.store(true, std::memory_order_release);
      ready = true;
      s.fade_progress = 0; // [mx5-v92] entra com fade-in (troca de rig sem picote)
      s.fade_state.store(s.pending_index < 0 ? 0 : 2, std::memory_order_relaxed);
      s.calibrated_epoch.store(g_topology_epoch.load(std::memory_order_acquire), std::memory_order_release);
      s.force_recalibrate = false;
    }""")
open(p, 'w', encoding='utf-8').write(s); print('v92_fadein ok')
