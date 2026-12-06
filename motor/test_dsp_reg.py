#!/usr/bin/env python3
"""Suíte automatizada de regressão DSP para libnam_hook.so (MX5 VENENO v9.2+).
Roda no WSL usando ARMv7 toolchain + qemu-arm:
  1) Compila motor/harness_v92.c para ARMv7.
  2) Monta pasta temporária com 110 modelos .nam (para testar idx 0, 1, 2 e 105 > 100!).
  3) Executa suite: 6 canais com ptrs inválidos, offset +3, >100 modelos, mono L!=R, 30 rigs, knobs.
  4) Compara fidelidade NAM A2 Full cru (auto/t3k vs core/NeuralAmpModelerCore) em dB.
"""
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TC_GCC = "/opt/toolchain/bin/arm-buildroot-linux-gnueabihf-gcc"
SYSROOT = "/opt/toolchain/arm-buildroot-linux-gnueabihf/sysroot"
SO_PATH = sys.argv[1] if len(sys.argv) > 1 else "/root/mx5/build92/blobs/libnam_hook.so"

A2_FULL = "/root/mx5/test/m_A2_full/000 - A2.nam"
A2_LITE = "/root/mx5/test/m_A2_lite/000 - A2.nam"


def run_qemu(bin_path, args, env_extra):
    env = os.environ.copy()
    env.update(env_extra)
    cmd = ["qemu-arm", "-L", SYSROOT, bin_path] + args
    p = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=180)
    if p.stdout:
        print(p.stdout, end="")
    if p.stderr:
        print(p.stderr, end="", file=sys.stderr)
    return p.returncode


def read_f32(path):
    raw = open(path, "rb").read()
    n = len(raw) // 4
    return struct.unpack(f"<{n}f", raw)


def main():
    if not os.path.isfile(SO_PATH):
        sys.exit(f"ERRO: {SO_PATH} nao encontrado")
    for req in (A2_FULL, A2_LITE, TC_GCC):
        if not os.path.isfile(req):
            sys.exit(f"ERRO: dependencia ausente: {req}")

    tmp = tempfile.mkdtemp(prefix="mx5_dsp_reg_")
    try:
        hbin = os.path.join(tmp, "harness_v92")
        hsrc = os.path.join(HERE, "harness_v92.c")
        subprocess.check_call([
            TC_GCC, "-O2", "-Wall", "-march=armv7-a", "-mfpu=neon-vfpv4", "-mfloat-abi=hard",
            hsrc, "-ldl", "-lm", "-o", hbin,
        ])

        mdir = os.path.join(tmp, "NAM")
        os.makedirs(mdir)
        # 110 modelos: alterna A2 Full e A2 Lite; garante cobertura de idx=0,1,2 e idx=105 (>100!)
        for i in range(110):
            src = A2_FULL if (i % 2 == 0) else A2_LITE
            os.symlink(src, os.path.join(mdir, f"{i:03d} - Model_{i:03d}.nam"))
        # Desliga reserva de fundo durante o teste unitario para nao disputar CPU no QEMU
        open(os.path.join(mdir, "nam_reserva_off.txt"), "w").close()

        base_env = {
            "NAM_MODEL_DIR": mdir,
            "NAM_A2_REPORT": os.path.join(tmp, "report.txt"),
        }

        print("=== 1) Suite estrutural (6ch, +3, >100 modelos, mono L!=R, 30 rigs, knobs) ===")
        rc = run_qemu(hbin, [SO_PATH, "suite"], base_env)
        if rc != 0:
            sys.exit(f"FALHA na suite estrutural (rc={rc})")

        print("\n=== 2) Fidelidade NAM A2 Full cru: t3k-fma e t3k-mla vs core (NeuralAmpModelerCore) ===")
        out_core = os.path.join(tmp, "out_core.f32")
        if run_qemu(hbin, [SO_PATH, "render", "0", "1", out_core], {**base_env, "NAM_A2_ENGINE": "core"}) != 0:
            sys.exit("FALHA render core")
        yc = read_f32(out_core)[4800:]
        rms_sig = math.sqrt(sum(v * v for v in yc) / len(yc))
        if rms_sig < 1e-4:
            sys.exit("FALHA: saida silenciosa no NAM A2 Full!")

        for eng in ("fma", "mla"):
            out_e = os.path.join(tmp, f"out_{eng}.f32")
            if run_qemu(hbin, [SO_PATH, "render", "0", "1", out_e], {**base_env, "NAM_A2_ENGINE": eng}) != 0:
                sys.exit(f"FALHA render {eng}")
            ya = read_f32(out_e)[4800:]
            assert len(ya) == len(yc)
            rms_err = math.sqrt(sum((a - b) ** 2 for a, b in zip(ya, yc)) / len(yc))
            max_err = max(abs(a - b) for a, b in zip(ya, yc))
            res_db = 20.0 * math.log10(max(rms_err, 1e-12) / max(rms_sig, 1e-12))
            print(f"Fidelidade A2 Full cru ({eng} vs core): rms_sig={rms_sig:.5f} rms_err={rms_err:.2e} max_err={max_err:.2e} residuo={res_db:.1f} dB")
            if res_db > -100.0:
                sys.exit(f"FALHA: residuo {eng} acima de -100 dB ({res_db:.1f} dB)!")
            print(f"OK T-DSP3 ({eng}) fidelidade NAM A2 Full cru (residuo < -100 dB)")
        print("\n=== TODA A REGRESSAO DSP PASSOU 100% ===")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
