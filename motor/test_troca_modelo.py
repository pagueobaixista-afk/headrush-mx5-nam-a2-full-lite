#!/usr/bin/env python3
# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.4: mede o estalo na troca de MODEL entre dois modelos A2 DIFERENTES (no WSL, qemu-arm).
Uso: python3 test_troca_modelo.py <hook.so> [<hook.so> ...]
Metrica: pico da 2a diferenca (energia acima de ~5 kHz, onde o baixo sintetico quase nao tem nada)
nos 300 ms depois da troca, em dB relativo ao pico da mesma metrica antes da troca."""
import math, os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TC = "/opt/toolchain/bin/arm-buildroot-linux-gnueabihf-gcc"
SYSROOT = "/opt/toolchain/arm-buildroot-linux-gnueabihf/sysroot"
EX = "/root/mx5/build83/nam_core/example_models"
M0, M1 = os.path.join(EX, "A2.nam"), "/root/mx5/test/m_lstm/000 - lstm.nam"

tmp = tempfile.mkdtemp(prefix="mx5_troca_")
hb = os.path.join(tmp, "h")
subprocess.check_call([TC, "-O2", "-march=armv7-a", "-mfpu=neon-vfpv4", "-mfloat-abi=hard",
                       os.path.join(HERE, "harness_troca.c"), "-ldl", "-lm", "-o", hb])
md = os.path.join(tmp, "NAM"); os.makedirs(md)
os.symlink(M0, os.path.join(md, "000 - A.nam")); os.symlink(M1, os.path.join(md, "001 - B.nam"))
open(os.path.join(md, "nam_reserva_off.txt"), "w").close(); open(os.path.join(md, "nam_nucleos_off.txt"), "w").close()
for so in sys.argv[1:]:
    out = os.path.join(tmp, "o.f32")
    env = dict(os.environ, NAM_MODEL_DIR=md, NAM_A2_REPORT=os.path.join(tmp, "r.txt"))
    p = subprocess.run(["qemu-arm", "-L", SYSROOT, hb, so, out], env=env, capture_output=True, text=True, timeout=600)
    if p.returncode:
        print(so, "FALHOU", p.stderr[-400:]); continue
    print(p.stderr[-1500:]); print(open(os.path.join(tmp, "r.txt")).read()[-1500:] if os.path.exists(os.path.join(tmp, "r.txt")) else "sem report")
    raw = open(out, "rb").read(); x = struct.unpack("<%df" % (len(raw) // 4), raw)
    sw = 500 * 48
    d2 = [abs(x[i] - 2 * x[i - 1] + x[i - 2]) for i in range(2, len(x))]
    antes = max(d2[sw - 24000 + 2400: sw - 2]) if sw > 26400 else max(d2[:sw - 2])
    depois = max(d2[sw - 2:])
    ia = max(range(sw - 2, len(d2)), key=lambda i: d2[i])
    def rms(a): return math.sqrt(sum(v * v for v in a) / len(a))
    r0, r1 = rms(x[sw - 9600: sw]), rms(x[-9600:])
    print("%s  estalo=%+.1f dB (pico em +%.1f ms)  nivel A=%.1f dB B=%.1f dB"
          % (os.path.basename(so), 20 * math.log10(depois / antes), (ia - sw + 2) / 48.0,
             20 * math.log10(r0), 20 * math.log10(r1)))
