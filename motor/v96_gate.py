# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.6: gate do NAM A2 Pro com padrao -60 dB (pedido do usuario 30/11: "em -40 fica mudo, tem que dar muita forca").
O valor guardado de fabrica continua -30 dB (ThresholdExp); o limiar aplicado passa a ficar 30 dB abaixo (antes 10 dB).
Faixa aplicada: -90..-30 dB. Guardado <= -59 dB continua = OFF (o teste gate_on usa o valor guardado, sem mudanca).
A tela (VnNam.qml) mostra v-30. uso (WSL): python3 v96_gate.py <build>/patch/nam_hook.cpp  (depois do v92_nam_garca)"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
a = '    const float thr = thr0 * 0.316228f; // [mx5-v9] 10 dB abaixo do valor guardado (padrao -30 -> -40 dB)'
b = '    const float thr = thr0 * 0.0316228f; // [mx5-v9.6] 30 dB abaixo do valor guardado (padrao -30 -> -60 dB)'
if s.count(a) != 1:
    sys.exit('v96_gate: trecho %d vezes (esperado 1)' % s.count(a))
s = s.replace(a, b)
open(p, 'w', encoding='utf-8').write(s)
print('v96_gate ok (gate 30 dB abaixo do guardado: padrao -60 dB)')
