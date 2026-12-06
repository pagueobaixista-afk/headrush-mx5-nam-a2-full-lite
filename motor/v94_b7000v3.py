# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.4: B Dist 7000 passa a usar o B7000v3 (Gemini, B7000v3/bdist_b7000_v3.h).
Mesma troca do B7000v3/build_hook_v3.sh: mantem /tmp/bdist_r41, /tmp/bdist_original e o mono L==R."""
import sys

p = sys.argv[1]
s = open(p, encoding="utf-8").read()
if s.count('#include "bdist_b7000_v2.h"') != 1:
    sys.exit("v94_b7000v3: include do B7000v2 nao encontrado")
s = s.replace('#include "bdist_b7000_v2.h"', '#include "bdist_b7000_v3.h"')
s = s.replace("b7000v2::", "b7000v3::")
s = s.replace("bdist: B7000v2 instalado", "bdist: B7000v3 instalado")
open(p, "w", encoding="utf-8", newline="\n").write(s)
print("v94_b7000v3 ok (B7000v3 padrao)")
