# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
"""Grafico do ataque do Drop (v10). Mesmo riff de baixo em -4 semitons (teste_drop/novo/ouvir/riff_1_seco.wav),
medido com lat_ref.py: Drop Tune de fabrica = captura no aparelho (12,0 / 58,1 ms);
Drop Starcz v10 = drop_tune.h da v10 rodado no PC com blocos de 48 amostras (2,9 / 30,0 ms; pior 37,6 ms).
Na v9.1 o mesmo teste da 3,4 / 32,6 ms (o 2,5 ms antigo era da v8.3)."""
import os
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'v10')
SURF, INK, INK2, GRID = '#fcfcfb', '#0b0b0b', '#52514e', '#e4e3df'
BLUE = '#2a78d6'
plt.rcParams.update({'font.family': 'DejaVu Sans', 'font.size': 11, 'text.color': INK, 'axes.labelcolor': INK2,
                     'xtick.color': INK2, 'ytick.color': INK, 'figure.facecolor': SURF, 'axes.facecolor': SURF})
FAB, V10 = (12.0, 58.1), (2.9, 30.0)
T = {
  'pt': dict(t='Drop: quanto a nota demora para sair depois da palhetada', x='atraso do ataque (ms, menor é melhor)',
             g=['metade das notas sai em até', '9 de cada 10 notas saem em até'], s=['Drop Tune de fábrica', 'Drop Starcz (v10)']),
  'en': dict(t='Drop: how long the note takes to come out after you pick', x='attack delay (ms, lower is better)',
             g=['half of the notes come out within', '9 out of 10 notes come out within'], s=['Stock Drop Tune', 'Drop Starcz (v10)']),
  'es': dict(t='Drop: cuánto tarda la nota en salir después de la púa', x='retraso del ataque (ms, menos es mejor)',
             g=['la mitad de las notas sale en', '9 de cada 10 notas salen en'], s=['Drop Tune de fábrica', 'Drop Starcz (v10)']),
}
for L, t in T.items():
    fig, ax = plt.subplots(figsize=(10, 3.4))
    ys = [3.0, 1.0]; h = 0.62
    for k, (y, f, v) in enumerate(zip(ys, FAB, V10)):
        for dy, val, cor, nome in ((h / 2 + 0.03, f, INK2, t['s'][0]), (-h / 2 - 0.03, v, BLUE, t['s'][1])):
            ax.barh(y + dy, val, height=h, color=cor, edgecolor=SURF, linewidth=2, label=nome if k == 0 else None)
            ax.text(val + 0.8, y + dy, ('%.1f ms' % val).replace('.', ',' if L != 'en' else '.'), va='center', fontsize=11, fontweight='bold')
    ax.set_yticks(ys, t['g'], fontsize=11)
    ax.set_xlim(0, 68); ax.set_xlabel(t['x']); ax.xaxis.grid(True, color=GRID); ax.set_axisbelow(True)
    ax.set_title(t['t'], loc='left', fontsize=14, fontweight='bold', pad=12)
    for s in ('top', 'right', 'left'): ax.spines[s].set_visible(False)
    ax.spines['bottom'].set_color(GRID); ax.tick_params(axis='y', length=0)
    ax.legend(loc='lower right', frameon=False, fontsize=10)
    fig.tight_layout(); fig.savefig(os.path.join(OUT, 'drop_%s.png' % L), dpi=130); plt.close(fig)
print('ok')
