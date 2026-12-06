#!/bin/bash
# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
# v9.1: v9 + Drop Starcz no pedal Panner (o Drop Tune volta a ser o original).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export PATH="$PATH:/opt/toolchain/bin"
TC=arm-buildroot-linux-gnueabihf
B=/root/mx5/build91; rm -rf $B; cp -r /root/mx5/build8 $B; cd $B
rm -f blobs/libnam_hook.so blobs/libnam_hook.unstripped.so
python3 "$HERE/v81_troca.py" patch/nam_hook.cpp
python3 "$HERE/v82_reserva.py" patch/nam_hook.cpp
cp "$HERE/drop_tune.h" patch/
python3 "$HERE/v83_drop.py" patch/nam_hook.cpp
rm -rf patch/fftconvolver; cp -r "$HERE/fftconvolver" patch/
python3 "$HERE/v84_ir.py" patch/nam_hook.cpp
python3 "$HERE/v9_ajustes.py" patch/nam_hook.cpp
python3 "$HERE/v91_panner.py" patch/nam_hook.cpp
ARCH="-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard"
$TC-g++ -std=c++2a -O3 -ffast-math -fPIC -shared $ARCH \
    -DNAM_ENABLE_A2_FAST -DNAM_SAMPLE_FLOAT -DNAM_T3K_A2 \
    -static-libstdc++ -static-libgcc \
    -Inam_core -Inam_core/NAM -Inam_core/Dependencies/eigen -Inam_core/Dependencies/nlohmann -It3k \
    patch/nam_hook.cpp patch/fftconvolver/*.cpp patch/t3k_a2.cpp nam_core/NAM/*.cpp nam_core/NAM/wavenet/*.cpp t3k/*.o \
    -lpthread -o blobs/libnam_hook.unstripped.so > build.log 2>&1 || { grep -E 'error' -A3 build.log | head -40; exit 1; }
$TC-strip --strip-unneeded -o blobs/libnam_hook.so blobs/libnam_hook.unstripped.so
$TC-nm -C blobs/libnam_hook.unstripped.so | grep -E 'g_dbg_act|dropt::g_blocks'
ls -la blobs/libnam_hook.so; sha1sum blobs/libnam_hook.so
