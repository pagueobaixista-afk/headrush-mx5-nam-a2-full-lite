# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""brq.py <scratchpad> <comando> [args] -- consultas a Bridge do MX5.
  get <path>...            le propriedades
  set <path> <campo> <valor>
  entries <path>
  sh <arquivo.sh>          roda script no aparelho"""
import sys, time, json
sp = sys.argv[1]
sys.path.insert(0, sp + r"\pylib"); sys.path.insert(0, sp + r"\mx\MX-Edit-0.9.5\editor")
from bridge import Bridge
br = Bridge.auto()
for _ in range(5):
    try:
        br.ping(); break
    except Exception:
        time.sleep(0.5)
cmd = sys.argv[2]
if cmd == "get":
    for p in sys.argv[3:]:
        try:
            print(p, "=>", json.dumps(br.get(p), ensure_ascii=False)[:400])
        except Exception as e:
            print(p, "ERRO", e)
elif cmd == "set":
    v = sys.argv[5]
    try:
        v = float(v) if "." in v else int(v)
    except ValueError:
        pass
    print(json.dumps(br.set(sys.argv[3], sys.argv[4], v), ensure_ascii=False)[:400])
elif cmd == "entries":
    print(br.entries(sys.argv[3]))
elif cmd == "sh":
    rc, out = br.shell(open(sys.argv[3], encoding="utf-8").read().replace("\r", ""))
    print("rc=%s" % rc); print(out)
