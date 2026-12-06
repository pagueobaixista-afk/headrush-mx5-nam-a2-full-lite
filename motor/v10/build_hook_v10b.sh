#!/usr/bin/env bash
# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
# Hook v10b = v10 + reserva/bloco atrasado sem estalo (v10b_reserva.py) + rampa de 10 ms ao ligar/desligar (v10b_bypass_fade.py). Hook v10 = c7a02c42 (v9.9 + BDDI V3C + B7000v4) + Drop Starcz corrigido (drop_tune.h) + desligar sem religar (v10_desliga.py).
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
mx5="$here/../.."
base="$mx5/VENENO_UNIFICADO/mx5-nam-a2/motor"
work=$(mktemp -d /tmp/mx5-v10.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
out="$here/../hook"
mkdir -p "$out"
cp -a "$base" "$work/motor"
MX5_BUILD_DIR="$work/base" bash "$work/motor/v92_build.sh" > "$out/v10_base.log" 2>&1
printf '%s  %s\n' 8e94254cd9dd3456a4e9af15f081b53f185c5b1f "$work/base/blobs/libnam_hook.so" | sha1sum --check --strict
cp "$mx5/BDDI_V3C/motor/sansamp_v2.h" "$mx5/BDDI_V3C/motor/v92_sansamp.py" "$work/motor/"
MX5_BUILD_DIR="$work/v3c" bash "$work/motor/v92_build.sh" > "$out/v10_v3c.log" 2>&1
printf '%s  %s\n' bda63fb9757747d100ad011f16a7c5cc0708c8d4 "$work/v3c/blobs/libnam_hook.so" | sha1sum --check --strict
b7="$mx5/B7000v4/motor"
cp "$b7/bdist_b7000_v4.h" "$b7/v95_b7000v4.py" "$work/motor/"
cp "$here/drop_tune.h" "$work/motor/drop_tune.h"
cp "$here/v10_desliga.py" "$here/v10b_bypass_fade.py" "$here/v10b_reserva.py" "$here/v10b_troca.py" "$work/motor/"
sed -i 's#^python3 "\$HERE/v94_b7000v3.py" patch/nam_hook.cpp$#&\ncp "$HERE/bdist_b7000_v4.h" patch/\npython3 "$HERE/v95_b7000v4.py" patch/nam_hook.cpp#' "$work/motor/v92_build.sh"
sed -i 's#^python3 "\$HERE/v96_saida.py" patch/nam_hook.cpp$#&\npython3 "$HERE/v10_desliga.py" patch/nam_hook.cpp#' "$work/motor/v92_build.sh"
sed -i 's#^python3 "\$HERE/v96_bbm.py" patch/nam_hook.cpp$#&\npython3 "$HERE/v10b_bypass_fade.py" patch/nam_hook.cpp\npython3 "$HERE/v10b_reserva.py" patch/nam_hook.cpp\npython3 "$HERE/v10b_troca.py" patch/nam_hook.cpp#' "$work/motor/v92_build.sh"
grep -c -E 'v95_b7000v4|v10_desliga|v10b_bypass|v10b_reserva|v10b_troca' "$work/motor/v92_build.sh"
MX5_BUILD_DIR="$work/v4" bash "$work/motor/v92_build.sh" > "$out/v10b.log" 2>&1
cp "$work/v4/blobs/libnam_hook.so" "$out/libnam_hook_v10b.so"
cp "$work/v4/blobs/libnam_hook.unstripped.so" "$out/libnam_hook_v10b.unstripped.so"
cp "$work/v4/patch/nam_hook.cpp" "$out/nam_hook_v10b.cpp"
diff -q "$work/v4/patch/drop_tune.h" "$here/drop_tune.h"
cd "$out" && sha1sum libnam_hook_v10b*.so | tee SHA1SUMS_v10b.txt
