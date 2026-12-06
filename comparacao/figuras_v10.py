# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
# Figuras do README da v10 (gate do NAM e uso do processador por pedal), a partir das medicoes na MX5
# (laco analogico com Focusrite; dados em B7000v4/lab/resultados/teste_nam_focusrite.json e teste_pedais_05dez.json).
import sys, matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
INK, INK2, GRID, BLUE, ORANGE = '#191919', '#666666', '#e6e6e6', '#257de0', '#f47230'
T = {
 'pt': dict(g_t='Gate do NAM: quanto da nota fica e quanto chiado sobra', g1='Som da nota mantido (%)', g2='Chiado com o baixo parado (barra maior = mais silêncio)',
            off='Desligado', pad='padrão da v10', c_t='Quanto do processador cada pedal usa (tocando)', c_x='% do núcleo onde o pedal roda',
            c_n='Drop Starcz, B Dist 7000 vX, Bass Big Muffin e IR STARCZ usam menos de 3% cada. O NAM tem o núcleo 2 só para ele.', nuc='núcleo'),
 'en': dict(g_t='NAM gate: how much of the note stays and how much hiss is left', g1='Note sustain kept (%)', g2='Hiss with the bass silent (longer bar = quieter)',
            off='Off', pad='v10 default', c_t='How much processor each pedal uses (while playing)', c_x='% of the core the pedal runs on',
            c_n='Drop Starcz, B Dist 7000 vX, Bass Big Muffin and IR STARCZ use less than 3% each. NAM has core 2 all to itself.', nuc='core'),
 'es': dict(g_t='Gate del NAM: cuánto de la nota queda y cuánto ruido sobra', g1='Sustain de la nota (%)', g2='Ruido con el bajo quieto (barra más larga = más silencio)',
            off='Apagado', pad='por defecto v10', c_t='Cuánto procesador usa cada pedal (tocando)', c_x='% del núcleo donde corre el pedal',
            c_n='Drop Starcz, B Dist 7000 vX, Bass Big Muffin e IR STARCZ usan menos del 3% cada uno. El NAM tiene el núcleo 2 solo para él.', nuc='núcleo'),
}
GATE = [('OFF', 100.0, -59.2), ('-70 dB', 96.5, -61.2), ('-60 dB', 95.4, -94.9), ('-40 dB', 73.5, None)]
# so o que o pedal acrescenta ao nucleo (o nucleo 0 ja tem ~6% da tela sem pedal nenhum); os outros ficam abaixo de 3%
CPU = [('NAM A2 PRO', 63.0, 2), ('Synth Starcz', 56.3, 1), ('BD DI V3', 23.0, 0)]
def base(ax):
    for s in ('top', 'right', 'left'): ax.spines[s].set_visible(False)
    ax.spines['bottom'].set_color(GRID); ax.tick_params(colors=INK2, length=0); ax.xaxis.grid(True, color=GRID, lw=0.8); ax.set_axisbelow(True)
for L, t in T.items():
    plt.rcParams.update({'font.family': 'DejaVu Sans', 'font.size': 11})
    # gate: duas medidas de escalas diferentes -> dois paineis
    f, (a1, a2) = plt.subplots(1, 2, figsize=(11, 3.6), dpi=130)
    for ax, i, tit in ((a1, 1, t['g1']), (a2, 2, t['g2'])):
        G = [g for g in GATE if g[i] is not None]   # -40 dB: chiado nao medido
        y = range(len(G))[::-1]
        base(ax); ax.set_yticks(list(y)); ax.set_yticklabels([t['off'] if g[0] == 'OFF' else g[0] for g in G], color=INK); ax.set_title(tit, fontsize=10.5, color=INK, loc='left')
        for yy, g in zip(y, G):
            v = g[i]
            if v is None: ax.text(2, yy, '(não medido)' if L == 'pt' else '(not measured)' if L == 'en' else '(no medido)', va='center', color=INK2, fontsize=9.5); continue
            c = ORANGE if g[0] == '-60 dB' else BLUE
            w = v if i == 1 else -v
            ax.barh(yy, w, height=0.55, color=c)
            ax.text(w + 1.5, yy, ('%.0f%%' % v) if i == 1 else ('%.0f dBFS' % v), va='center', color=INK, fontsize=10)
        if i == 2: ax.set_xlim(0, 125); ax.set_xticks([])
        else: ax.set_xlim(0, 112)
    a1.text(0.0, -0.22, '■ ' + t['pad'] + ': -60 dB', transform=a1.transAxes, ha='left', color=INK, fontsize=10); a1.text(0.0, -0.22, '■', transform=a1.transAxes, ha='left', color=ORANGE, fontsize=10)
    f.suptitle(t['g_t'], x=0.01, ha='left', fontsize=13, color=INK, fontweight='bold'); f.tight_layout(rect=(0, 0.02, 1, 0.93))
    f.savefig('%s/gate_%s.png' % (OUT, L), facecolor='white'); plt.close(f)
    # processador por pedal
    f, ax = plt.subplots(figsize=(9, 2.6), dpi=130); base(ax)
    y = range(len(CPU))[::-1]
    ax.barh(list(y), [c[1] for c in CPU], height=0.6, color=BLUE)
    for yy, (n, v, k) in zip(y, CPU): ax.text(v + 1.2, yy, '%.0f%%  (%s %d)' % (v, t['nuc'], k), va='center', color=INK, fontsize=10)
    ax.set_yticks(list(y)); ax.set_yticklabels([c[0] for c in CPU], color=INK); ax.set_xlim(0, 100); ax.set_xlabel(t['c_x'], color=INK2)
    ax.set_title(t['c_t'], loc='left', fontsize=13, color=INK, fontweight='bold')
    f.text(0.01, 0.01, t['c_n'], color=INK2, fontsize=9.5); f.tight_layout(rect=(0, 0.04, 1, 1))
    f.savefig('%s/cpu_%s.png' % (OUT, L), facecolor='white'); plt.close(f)
print('ok')
