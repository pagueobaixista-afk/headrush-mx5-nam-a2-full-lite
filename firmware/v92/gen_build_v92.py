# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""Gera build_v92.py a partir do build_v91.py (mesmo pipeline testado; so muda o que e da v9.2).
uso: python gen_build_v92.py <build_v91.py> <saida build_v92.py>

v9.2 = v9.1 + Synth Starcz no pedal "Smart Harm" (EvilDSPs::IntelHarmony; o motor esta no hook):
  - nome "Synth Starcz" (tela do pedal, cadeia, botao de pe, Hardware Assign, lista do seletor);
  - arte propria no lugar da arte do Smart Harm (vem da pasta de arte);
  - tela do pedal (IntelHarmony.qml) com os rotulos do synth: MODO (nome do som), BANCO (CLASSIC/DUBSTEP/RIDDIM),
    FREQ, RES, DECAY/RATE, CTRL, EFFECT, DIRECT, SUB, OITAVA, DRIVE; chaves SYNC e LEARN escondidas."""
import os, sys
AQ = os.path.dirname(os.path.abspath(__file__))
s = open(sys.argv[1], encoding='utf-8').read()


def tr(a, b, n=1):
    global s
    if s.count(a) != n:
        sys.exit('trecho %dx (esperado %d): %r' % (s.count(a), n, a[:80]))
    s = s.replace(a, b)


tr('"""Monta o firmware MX5 NAM A2 v9.1 = v8 + troca de NAM imediata + Drop Starcz (no Panner) + IR longo + FULL/gate por padrao.\n(gerado por gen_build_v91.py a partir do build_v8.py)',
   '"""Monta o firmware MX5 NAM A2 v9.2 = v9.1 + Synth Starcz (synth de baixo no Smart Harm).\n'
   '(gerado por gen_build_v92.py a partir do build_v91.py, que foi gerado por gen_build_v91.py a partir do build_v8.py)')
tr('uso: python -I build_v91.py', 'uso: python -I build_v92.py')
tr("VERSAO = 'v9.1'", "VERSAO = 'v9.4'")
tr("'Evil_v91'", "'Evil_v92'", 2)

# nome curto (C++) do botao de pe: "Smt Hrm" -> "SYNTH"
tr("troca_cstr(b'8-Bit 2', b'NAMPRO2')", "troca_cstr(b'8-Bit 2', b'NAMPRO2')" + chr(10) + "troca_cstr(b'Smt Hrm', b'SYNTH')")

# nome mostrado na tela do pedal
tr('''.replace(/^Panner( 2)?$/, "Drop Starcz$1")\'''', '''.replace(/^Panner( 2)?$/, "Drop Starcz$1").replace(/^Smart Harm( 2)?$/, "Synth Starcz$1")\'''')
# pedal na cadeia
tr('''.replace(/^Panner/,"Drop Starcz").replace(" 2","\\\\n2")''', '''.replace(/^Panner/,"Drop Starcz").replace(/^Smart Harm/,"Synth Starcz").replace(" 2","\\\\n2")''')
# botao de pe e Hardware Assign
tr('''DSRX = '.replace(/^Panner/,"Drop Starcz").replace(/^PANNER/,"DROP STARCZ")\'''',
   '''DSRX = '.replace(/^Panner/,"Drop Starcz").replace(/^PANNER/,"DROP STARCZ").replace(/^smart harm/i,"Synth Starcz")\'''')
# Hardware Assign: o NAM aparecia como "8-Bit Crush" (mesmo tamanho de antes: so cabe com /i e nomes mistos)
tr("""for _t in ('/Controls/ListView/FSAssignmentControl.qml', '/Controls/ListView/AssignmentControl.qml'):
    s, kind, L = src_of(_t)
    s = troca(s, 'text: moduleText', 'text: moduleText' + DSRX)""",
   """ASRX = '.replace(/^8-bit crush/i,"NAM A2 Pro").replace(/^panner/i,"Drop Starcz").replace(/^smart harm/i,"Synth Starcz")'
for _t in ('/Controls/ListView/FSAssignmentControl.qml', '/Controls/ListView/AssignmentControl.qml'):
    s, kind, L = src_of(_t)
    s = troca(s, 'text: moduleText', 'text: moduleText' + ASRX)""")

# Tela do NAM A2 Pro: INPUT, OUTPUT e MID mostram o valor real (o botao guarda outra escala: 6 / -12 / -15 dB = 0 dB real)
_A = r"""return p; return null }\n')"""
tr(_A, _A[:-1] + r"""
          '\tfunction nv() { var d = {DRIVE:[2,-12],"CRUSH GAIN":[1,12],"CRUSH COMP":[.8,12]}[name.toUpperCase()]; return d ? (d[0] * valuestring + d[1]).toFixed(1) : valuestring.toUpperCase() }\n')""")
tr("fad.pg.lab(fad.name.toUpperCase(), fad.valuestring.toUpperCase(), fad.unitString)", "fad.pg.lab(fad.name.toUpperCase(), fad.nv(), fad.unitString)")

# ParamOnOff da v9.2 (SYNC/LEARN escondidas; SENS no lugar da SYNC na tela do Synth Starcz): bloco inteiro em paramonoff_v92.py
_v91_bloco = """s, kind, L = src_of('/Groups/ParamOnOff.qml')
s = troca(s, 'signal tapped()', 'property bool ds: { if (name.toUpperCase() != "SYNC") return false; for (var p = parent; p; p = p.parent) if (p.namPro) return true; return false }@signal tapped()'.replace('@', chr(10)))
s = troca(s, 'property int inBord: 6', 'property int inBord: 6@opacity: ds ? 0 : 1@enabled: !ds'.replace('@', chr(10)))
telas['/Groups/ParamOnOff.qml'] = enxuga(s)
"""
tr(_v91_bloco, open(os.path.join(AQ, 'paramonoff_v92.py'), encoding='utf-8').read())

# tela do Smart Harm = Synth Starcz
TELA = open(os.path.join(AQ, 'tela_synth.qml'), encoding='utf-8').read()
tr('''# --- Model Selector: guarda o pedido de atalho entre os paineis''',
   '''# --- Tela do Smart Harm = Synth Starcz: rotulos do synth (o motor no hook le os mesmos parametros)
s, kind, L = src_of('/Pages/ModuleEditors/IntelHarmony.qml')
telas['/Pages/ModuleEditors/IntelHarmony.qml'] = """%s"""

# --- Model Selector: guarda o pedido de atalho entre os paineis''' % TELA.replace('\\', '\\\\'))

# lista do seletor de pedais: tabela de nomes (cabe na sobra de 25 bytes do ListSelectorPanel)
tr(r"""'\t\t\ttext: model.name === "8-Bit Crush" ? "NAM A2 Pro" : model.name === "Panner" ? "Drop Starcz" : model.name\n'""",
   r"""'\t\t\ttext: ({"8-Bit Crush":"NAM A2 Pro",Panner:"Drop Starcz","Smart Harm":"Synth Starcz"}[model.name]||model.name)\n'""")

# menu inicial do seletor: terceiro atalho SYNTH STARCZ (Smart Harm) abaixo do DROP STARCZ. Para caber no slot (texto puro),
# as categorias de busca viram uma lista so (q), o caminho da seta vira propriedade (cr) e 3 expressoes ficam mais curtas.
tr("telas['/Controls/ListView/ListSelectorPanel.qml'] = s", r"""for a_, b_, n_ in (
        ('["DROP STARCZ","Panner",["Modulation","Expression","Dynamics/EQ"]]]', '["DROP STARCZ","Panner",q],["SYNTH STARCZ","Smart Harm",["Modulation"]]]', 1),
        ('property ListSelectorPanelModel itemsModel\n', 'property ListSelectorPanelModel itemsModel\nproperty var q:["Expression","Modulation","Dynamics/EQ","Reverb/Delay"]\nproperty string cr:"../../img/ElevenUI_RightCaret_Light.png"\n', 1),
        ('vw.namCats=c;', 'vw.namCats=c.slice();', 1),
        ('height:nh?3*buttonHeight+2*listSpacing', 'height:nh?4*buttonHeight+3*listSpacing', 1),
        ('y:row.nh?2*(buttonHeight', 'y:row.nh?3*(buttonHeight', 1),
        ('source:"../../img/ElevenUI_RightCaret_Light.png"', 'source:cr', 2),
        ('y:(parent.height-24)/2', 'y:15', 1),
        ('onClicked:{itemPanel.back();}', 'onClicked:itemPanel.back()', 1),
        ('onClicked:{\nif(model.isEnabled)\nitemPanel.itemSelected(index);\n}', 'onClicked:if(model.isEnabled)itemPanel.itemSelected(index)', 1),
        ('onCurrentIndexChanged:{\nlistItems.positionViewAtIndex(currentIndex,ListView.Contain);\n}', 'onCurrentIndexChanged:listItems.positionViewAtIndex(currentIndex,ListView.Contain)', 1),
        ('highlight:itemPanel.currentIndex===index||btnListItem.pressed', 'highlight:itemPanel.currentIndex===index||pressed', 1),
        ('property string txtColor:btnListItem.highlight&&!btnListItem.stateHighLight\n?"black"\n:(btnListItem.stateHighLight?"#44F511":"white")',
         'property string txtColor:stateHighLight?"#44F511":highlight?"black":"white"', 1)):
    s = troca(s, a_, b_, n_)
telas['/Controls/ListView/ListSelectorPanel.qml'] = s""")

# Global Settings: pagina 4 (memoria, lixeira, CPU, temperatura, NAM, volume igual). O C++ conhece so 3 paginas:
# o botao "4" liga p4 e um Loader abre a pagina, que mora no lugar da tela de teste de fabrica /Testing/Tester.qml
# (nao usada pelo aparelho). Os dados vem do hook (/tmp/mx5p4.txt).
P4 = open(os.path.join(AQ, 'pagina4.qml'), encoding='utf-8').read()
tr("telas['/Pages/GlobalSettings.qml'] = s", r"""for a_, b_, n_ in (
        ('\tproperty int currentPage: cppPage.currentPage\n', '\tproperty int currentPage: cppPage.currentPage\n\tproperty bool p4: false\n', 1),
        ('\tonCurrentPageChanged: {\n', '\tonCurrentPageChanged: {\n\t\tp4 = false\n', 1),
        ('Item { id: pages; visible: !su.showDev; anchors.fill: parent', 'Item { id: pages; visible: !su.showDev && !setupPage.p4; anchors.fill: parent', 1),
        ('\t\tItem { id:pageList; x: 555; y: -55; width: 150;', '\t\tLoader { anchors.fill: parent; active: setupPage.p4 && !su.showDev; visible: active; source: "../Testing/Tester.qml" }\n\t\tItem { id:pageList; x: 530; y: -55; width: 200;', 1),
        ('Repeater { model: setupPage.numPages', 'Repeater { model: 4', 1),
        ('page2.showLicense = false; if (index !== setupPage.currentPage) setupPage.cppPage.showPage(index) }',
         'page2.showLicense = false; setupPage.p4 = index == 3; if (index < 3 && index !== setupPage.currentPage) setupPage.cppPage.showPage(index) }', 1),
        ('(index == setupPage.currentPage && !page2.showLicense)', '(index == (setupPage.p4 ? 3 : setupPage.currentPage) && !page2.showLicense)', 3),
        ('ElevenText { opacity: 0.65; visible: setupPage.currentPage == 2', 'ElevenText { opacity: 0.65; visible: setupPage.currentPage == 2 && !setupPage.p4', 1)):
    s = troca(s, a_, b_, n_)
telas['/Pages/GlobalSettings.qml'] = s
s, kind, L = src_of('/Testing/Tester.qml')
telas['/Testing/Tester.qml'] = '''""" + P4.replace('\\', '\\\\') + r"""'''.replace('%CREDITO%', CREDITO)""")

# credito: sai da pagina 3 (abaixo do aviso da inMusic) e vai para o rodape da pagina 4, com o @ do autor
tr("CREDITO = 'MX5 NAM A2 %s — unofficial community mod by Starcz' % VERSAO",
   "CREDITO = 'MX5 VENENO %s — unofficial community mod by @JOHNSTARCZ' % VERSAO")   # v9.x = MX5 VENENO (pedido 22/11; a v10 tera nome novo)
_ini = s.index("s = troca(s, 'ElevenText { width: 340; height: 50; y: 288; x: 433',")
_fim = s.index("for a_, b_, n_ in (", _ini)   # inicio das mudancas da pagina 4 na mesma tela
assert s[_ini:_fim].count('troca(') == 2 and 'CREDITO' in s[_ini:_fim]
s = s[:_ini] + s[_fim:]

# instalador com arte propria (feita da abertura da pedaleira), no lugar da arte da Eleven; so na pasta de instalar
tr("""for name in ('FirmwareUpdater.exe', 'libusb-1.0.dll', 'Background.png'):
    shutil.copyfile(os.path.join(rest, name), os.path.join(inst, name))
""", """for name in ('FirmwareUpdater.exe', 'libusb-1.0.dll', 'Background.png'):
    shutil.copyfile(os.path.join(rest, name), os.path.join(inst, name))
_bgi = os.path.join(os.path.dirname(os.path.abspath(splash_xz)), 'Background_instalador.png')   # ao lado do splash (a pasta de arte so tem os PNG do firmware)
if os.path.exists(_bgi):
    _im = Image.open(_bgi)
    test('F1 arte do instalador 660x475', _im.size == (660, 475), str(_im.size))
    shutil.copyfile(_bgi, os.path.join(inst, 'Background.png'))
""")

# idiomas (pagina 4): cada Evil traduzido (PT, ES, FR) vira um patch pequeno no rootfs; o nam-sync monta a copia na partida
tr("""if SO_EVIL:
    os.makedirs(outdir, exist_ok=True)
    open(os.path.join(outdir, 'Evil_v92'), 'wb').write(newevil)""", """# ================= idiomas PT-BR / ES / FR: Evil traduzido (traducoes_v92.py) como patch
import subprocess, tempfile
import numpy as np
_aq = os.path.dirname(os.path.abspath(__file__))
_td = tempfile.mkdtemp()
for _n, _d in (('en', newevil), ('v6', evil)):
    open(os.path.join(_td, _n), 'wb').write(_d)
_g = subprocess.run([sys.executable, '-I', os.path.join(_aq, 'traducoes_v92.py')], capture_output=True, text=True, encoding='utf-8', errors='replace')
test('L0 arquivos de traducao gerados (pt, es, fr)', _g.returncode == 0, _g.stdout[-300:] + _g.stderr[-300:])
LINGUAS = ('pt', 'es', 'fr')
lang = {}
for _c in LINGUAS:
    _r = subprocess.run([sys.executable, '-I', os.path.join(_aq, 'traduz_evil.py'), os.path.join(_td, 'en'),
                         os.path.join(_aq, 'traducao_%s_v92.txt' % _c), os.path.join(_td, _c), os.path.join(_td, 'v6')],
                        capture_output=True, text=True, encoding='utf-8', errors='replace')
    test('L1 traducao %s aplicada' % _c, _r.returncode == 0 and os.path.exists(os.path.join(_td, _c)), (_r.stdout + _r.stderr)[-400:])
    ev_ = rd(os.path.join(_td, _c))
    log.append('Traducao %s: ' % _c + ' | '.join(l for l in _r.stdout.splitlines() if not l.startswith('[OK'))[:3000])
    test('L2 Evil %s do mesmo tamanho' % _c, len(ev_) == len(newevil))
    _dif = np.nonzero(np.frombuffer(newevil, 'u1') != np.frombuffer(ev_, 'u1'))[0]
    _runs = []
    for _i in _dif.tolist():
        if _runs and _i - _runs[-1][1] <= 64: _runs[-1][1] = _i
        else: _runs.append([_i, _i])
    _p = b''.join(struct.pack('<II', a_, b_ - a_ + 1) + ev_[a_:b_ + 1] for a_, b_ in _runs)
    _chk = bytearray(newevil); _k = 0
    while _k < len(_p):
        _o, _l = struct.unpack_from('<II', _p, _k); _chk[_o:_o + _l] = _p[_k + 8:_k + 8 + _l]; _k += 8 + _l
    test('L3 patch %s reproduz o Evil traduzido' % _c, bytes(_chk) == ev_, '%d bytes, %d trechos, Evil %s %s' % (len(_p), len(_runs), _c, sha1(ev_)))
    lang[_c] = (ev_, _p)
aplica_bin = rd(os.path.join(_aq, 'mx5-aplica'))

if SO_EVIL:
    os.makedirs(outdir, exist_ok=True)
    for _c in LINGUAS:
        open(os.path.join(outdir, 'Evil_v92_%s' % _c), 'wb').write(lang[_c][0])
    open(os.path.join(outdir, 'Evil_v92'), 'wb').write(newevil)""")
tr("hook_new, ns_new = rd(hook_so), rd(namsync_sh)", "hook_new, ns_new = rd(hook_so), rd(namsync_sh)\ntest('D0 nam-sync.sh com quebras de linha LF (CR quebra o sh do aparelho)', b'\\r' not in ns_new)")
tr("""for pth, dat in ((PH, hook_new), (PN, ns_new)):
    md_, _ = fs.read(fs.lookup(pth))
    fs.write_file(pth, dat, md_)""", """for pth, dat in ((PH, hook_new), (PN, ns_new)):
    md_, _ = fs.read(fs.lookup(pth))
    fs.write_file(pth, dat, md_)
LPA = '/usr/Evil/Scripts/mx5-aplica'
LNOVOS = {LPA: aplica_bin}
for _c in LINGUAS:
    LNOVOS['/usr/Evil/Scripts/mx5-lang-%s.patch' % _c] = lang[_c][1]
    LNOVOS['/usr/Evil/Scripts/mx5-lang-%s.sha1' % _c] = sha1(lang[_c][0]).encode()
for pth, dat in LNOVOS.items():
    fs.write_file(pth, dat, 0o100755 if pth == LPA else 0o100644)""")
tr("""test('D3 entre %d arquivos, so mudaram Evil, libnam_hook.so e nam-sync.sh' % len(inew), dd == sorted([PE, PH, PN]) and len(inew) == len(ibase), str(dd))""",
   """test('D3 entre %d arquivos, so mudaram Evil, libnam_hook.so e nam-sync.sh, mais os novos dos idiomas' % len(inew),
     dd == sorted([PE, PH, PN] + list(LNOVOS)) and len(inew) == len(ibase) + len(LNOVOS), str(dd))
test('D3 arquivos dos idiomas relidos iguais', all(chk.cat(k_) == v_ for k_, v_ in LNOVOS.items()))""")

# pacote: nomes e fontes da v9.2
tr("inst = os.path.join(outdir, '1_INSTALAR_NAM_A2_v9.1')", "inst = os.path.join(outdir, '1_INSTALAR_MX5_VENENO_v9.4')")
tr("'HeadRush MX5 v2.7 + NAM A2 v9.1 (NAM Pro, Drop Starcz, IR longo) + MX5Bridge 0.7 (mod nao oficial)'",
   "'HeadRush MX5 v2.7 + MX5 VENENO v9.4 (NAM A2b, BDDI V3, B7000v3, Drop, Synth, IR longo) by @JOHNSTARCZ + MX5Bridge 0.7 (mod nao oficial)'")
tr("cfg['config']['startButtonText'] = 'Instalar NAM A2 v9.1'", "cfg['config']['startButtonText'] = 'Instalar MX5 VENENO v9.4'")
tr("for f in ('build_v91.py', 'gen_build_v91.py', 'bloco_tela_v8.py', 'nam-sync.sh', 'v7lib.py', 'qrc.py'):",
   "for f in ('build_v92.py', 'gen_build_v92.py', 'tela_synth.qml', 'pagina4.qml', 'traduz_evil.py', 'traducoes_v92.py', 'traducao_pt_v92.txt', 'traducao_es_v92.txt', 'traducao_fr_v92.txt', 'AVISO_IA.md', 'paramonoff_v92.py', 'bloco_tela_v8.py', 'nam-sync.sh', 'v7lib.py', 'qrc.py'):")
# [mx5-v92] o Evil trava o Resample em >= 0,003: modelo N = (N+3)/1000, a tela mostra o numero real
tr('"" + Math.round(v * 1000)', '"" + (Math.round(v * 1000) - 3)')
tr('os.makedirs(os.path.join(outdir, "telas"), exist_ok=True)', 'from bddi_ui import apply as apply_bddi_ui\napply_bddi_ui(telas, src_of)\n\nos.makedirs(os.path.join(outdir, "telas"), exist_ok=True)')
tr('if SO_EVIL:\n    os.makedirs(outdir, exist_ok=True)', "BDDI_FILES = {'BddiV2.qml': 'tela_bddi.qml', 'bddi_cores.js': 'bddi_cores.js', 'bddi_presets.sql': 'bddi_presets.sql', 'VnPanel.qml': 'telas_veneno/VnPanel.qml', 'VnNam.qml': 'telas_veneno/VnNam.qml', 'VnDrop.qml': 'telas_veneno/VnDrop.qml', 'VnSynth.qml': 'telas_veneno/VnSynth.qml', 'VnBDist.qml': 'telas_veneno/VnBDist.qml'}\nif SO_EVIL:\n    os.makedirs(outdir, exist_ok=True)\n    script_dir = os.path.join(outdir, 'usr', 'Evil', 'Scripts')\n    os.makedirs(script_dir, exist_ok=True)\n    for name, source in BDDI_FILES.items():\n        shutil.copyfile(os.path.join(_aq, source), os.path.join(script_dir, name))\n    shutil.copyfile(namsync_sh, os.path.join(script_dir, 'nam-sync.sh'))")
tr('LNOVOS = {LPA: aplica_bin}', "LNOVOS = {LPA: aplica_bin}\nfor name, source in BDDI_FILES.items():\n    LNOVOS['/usr/Evil/Scripts/' + name] = rd(os.path.join(_aq, source))")
tr("'tela_synth.qml', 'pagina4.qml', 'traduz_evil.py'", "'tela_synth.qml', 'tela_bddi.qml', 'bddi_cores.js', 'bddi_ui.py', 'bddi_presets.sql', 'pagina4.qml', 'traduz_evil.py'")
open(sys.argv[2], 'w', encoding='utf-8').write(s)
print('ok build_v92', len(s))
