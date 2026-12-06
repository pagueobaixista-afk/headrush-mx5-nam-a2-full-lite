# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""traduz_evil.py <Evil EN> <traducao.txt> <Evil PT> <Evil v6 original>: mesma traducao da v6.2, aplicada a um Evil ja montado (v9.2).
Tela sem espaco para o texto traduzido fica em ingles (listada no fim)."""

import sys, os, re, json, hashlib, lzma, shutil, struct, zlib

evil_in, txt, evil_out = sys.argv[1:4]

V6_SHA1 = '902af9debe320fb076d258d0ee1d1f0acd73a89c'
OFFICIAL_SHA1 = '82b5639ceaba94d3c07b8880694d5de2e21b9f43'
EVIL_V6_SHA1 = 'a87a5d084fde8dcc3981fb4a5967559b25b59075'
PE = '/usr/Evil/Evil'
results, log = [], []


def test(name, ok, detail=''):
    results.append((name, bool(ok), detail))
    print('[%s] %s %s' % ('OK ' if ok else 'FALHA', name, detail))
    if not ok:
        raise SystemExit('ABORTADO: ' + name)


sha1 = lambda b: hashlib.sha1(b).hexdigest()
rd = lambda p: open(p, 'rb').read()

sha1 = lambda b: hashlib.sha1(b).hexdigest()
evil = open(evil_in, 'rb').read()
B = bytearray(evil)
sem_lugar = []
# ---------------- traducao
parte, telas, fixos = 1, {}, {}
for ln in open(txt, encoding='utf-8-sig'):
    ln = ln.rstrip('\r\n')
    if ln.startswith('# PARTE 2'):
        parte = 2
    if ln.startswith('#') or '=>' not in ln:
        continue
    m = re.fullmatch(r'(?:\[máx\s*(\d+)\]\s*)?"(.*)"\s*=>\s*"(.*)"(\s*!!.*)?', ln)
    if not m:
        continue
    en, pt = m.group(2), m.group(3)
    if en == pt:
        continue
    if parte == 2:   # avisos C++: barra-n no arquivo = quebra de linha de verdade no texto do programa
        en, pt = en.replace(chr(92) + 'n', chr(10)), pt.replace(chr(92) + 'n', chr(10))
    (telas if parte == 1 else fixos)[en] = pt
test('T3 arquivo de traducao lido', len(telas) > 50 and len(fixos) > 20, '%d textos de tela, %d fixos' % (len(telas), len(fixos)))

# ---------------- recursos QML
def find_qml(b):
    found = {}
    for m in re.finditer(rb'import Qt', b):
        for back in range(0, 6000):
            p = m.start() - back - 4
            L = struct.unpack_from('>I', b, p)[0]
            if back < L < 400000 and p + 4 + L <= len(b):
                d = b[p + 4:p + 4 + L]
                if all(32 <= c < 127 or c in (9, 10, 13) for c in d[:back + 20]) and d.count(b'\x00') == 0:
                    found[p] = ('raw', d, L)
                    break
    for m in re.finditer(rb'\x78[\x9c\xda\x01]', b):
        p = m.start() - 8
        if p < 0:
            continue
        L = struct.unpack_from('>I', b, p)[0]; U = struct.unpack_from('>I', b, p + 4)[0]
        if 6 < L < 500000 and 0 < U < 4000000:
            try:
                d = zlib.decompress(bytes(b[p + 8:p + 4 + L]))
            except Exception:
                continue
            if len(d) == U and b'import Qt' in d[:3000]:
                found[p] = ('zlib', d, L)
    return found


sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # v7lib e qrc da montagem da v9.2
import v7lib
res = v7lib.find_qml(bytes(B))
DEBUG_RX = re.compile(r'Prod\. Test|Dump State|TestCase|Hello world|Breakfast|\(WIN\)|RtrThPol|Bias1')
SKIPPROP = set('color border.color source unfocusedColor property area font.family easing.type objectName focusedColor coronaColor textColor txtcol targetProperty properties imagePath fontFamilyButton fontFamily extend button.buttonCol backColor to textSelectedColor textCol textActiveColor styleColor selectedBackgroundColor resultsFileName ranges.assCol pressedColor pathCode path onColour onColor offColor normalColor meterPic inactiveColour inColor inActiveColour fontColorButton flashToColor backPic activeTextColor activeColour activeColor __selectedLabelColor __selectedBackgroundColor family type target from when id import'.split())
STR = re.compile(r'"((?:[^"\n\\]|\\.)*)"')
LONGMSG = 'was not ejected properly'

# textos comparados em algum lugar do codigo QML -> nao traduzir (podem ser usados como chave)
allsrc = '\n'.join(v[1].decode('utf-8', 'replace') for v in res.values())
def comparado(s):
    e = re.escape(s)
    return re.search(r'[=!]==?\s*"' + e + r'"|"' + e + r'"\s*[=!]==?|case\s*"' + e + r'"', allsrc) is not None
bloqueados = sorted(s for s in set(telas) | set(fixos) if comparado(s))
for s in bloqueados:
    telas.pop(s, None); fixos.pop(s, None)
log.append('Nao traduzidos por serem comparados no codigo: %s' % bloqueados)

def strip_tokens(s):
    s = re.sub(r'"(?:[^"\n\\]|\\.)*"', '""', s)
    s = re.sub(r"'(?:[^'\n\\]|\\.)*'", "''", s)
    return re.sub(r'\s+', '', s)

def sem_comentarios(s):
    """tira comentarios // (fora dos literais) e linhas vazias"""
    linhas = []
    for li in s.split('\n'):
        partes, last = [], 0
        for m in re.finditer(r'"(?:[^"\n\\]|\\.)*"|\'(?:[^\'\n\\]|\\.)*\'|//.*$', li):
            partes.append(li[last:m.start()])
            if not m.group().startswith('//'):
                partes.append(m.group())
            last = m.end()
        partes.append(li[last:])
        li = ''.join(partes).rstrip(' \t')
        if li.strip():
            linhas.append(li)
    return '\n'.join(linhas)


def squeeze(nb, comentarios=False):
    """Tira indentacao e junta espacos repetidos FORA dos literais de texto (nao muda o significado).
    comentarios=True: tira tambem os comentarios // e as linhas vazias."""
    s = nb.decode('utf-8')
    if comentarios:
        s0, s = s, sem_comentarios(s)
        assert '/*' not in s0 and strip_tokens(s) == strip_tokens(sem_comentarios(s0))
    linhas = []
    for li in s.split('\n'):
        partes, last = [], 0
        for m in re.finditer(r'"(?:[^"\n\\]|\\.)*"|\'(?:[^\'\n\\]|\\.)*\'|//.*$', li):
            partes.append(re.sub(r'[ \t]+', ' ', li[last:m.start()])); partes.append(m.group()); last = m.end()
        partes.append(re.sub(r'[ \t]+', ' ', li[last:]))
        linhas.append(''.join(partes).strip(' \t'))
    out = '\n'.join(linhas)
    assert strip_tokens(out) == strip_tokens(s)
    return out.encode('utf-8')


# caminho de cada recurso (para nao mexer nas telas internas do proprio Qt)
import qrc
PNGSIG = bytes([0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A])
# mapa caminho <-> recurso tirado do Evil ORIGINAL (v6): os recursos ficam nos mesmos enderecos em todas as versoes
# (tudo e alterado no lugar), mas os ja recomprimidos pelo mod mudam o tamanho do cabecalho e confundem o leitor
_base = open(sys.argv[4], 'rb').read()   # Evil original da v6 (so para o mapa de caminhos)
_rb = v7lib.find_qml(_base)
mapa = qrc.find_all(_base, list(_rb.keys()) + [m.start() - 4 for m in re.finditer(re.escape(PNGSIG), _base)])
inv = {v[0]: k for k, v in mapa.items()}
QT_INTERNO = ('/qt-project.org/', '/QtQuick/')

usados, nres, modificados, ajustados = set(), 0, [], []
# componentes das linhas de configuracao: o titulo encolhe a letra quando nao cabe (v6.2)
FIT_MARK = 'property string headline'
# (testado no aparelho: o numero 1 no lugar de Text.HorizontalFit da erro "unknown enumeration")
FIT = 'fontSizeMode:Text.HorizontalFit;'  # tamanho minimo padrao do Qt: 12 px
FIT_RX = re.compile(r'\b(ElevenText\s*\{)')
FIT_SKIP = set()
sem_espaco = []


def traduz(src):
    """aplica a traducao aos literais; devolve (novo, usados_aqui) sem efeitos colaterais"""
    out, last, us = [], 0, set()
    for m in STR.finditer(src):
        s = m.group(1)
        ls = src.rfind('\n', 0, m.start()) + 1
        before = src[ls:m.start()]
        if '//' in before:
            continue
        new = None
        if LONGMSG in src and ('<br/>' in s or LONGMSG in s or 'To resolve' in s):
            t = s
            for en, pt in telas.items():
                if len(en) > 12 and en in t:
                    t = t.replace(en, pt); us.add(en)
            new = t if t != s else None
        elif s in telas:
            pm = re.search(r'([A-Za-z0-9_.]+)\s*:[^:;{}]*$', before)
            if (pm.group(1) if pm else '') in SKIPPROP:
                continue
            new = telas[s]; us.add(s)
        if new is not None:
            out.append(src[last:m.start(1)]); out.append(new); last = m.end(1)
    out.append(src[last:])
    return ''.join(out), us


def compacta(nb, kind, L):
    """mesma compactacao usada abaixo; None se nao couber"""
    if kind == 'raw':
        for f in (lambda x: x, squeeze, lambda x: squeeze(x, comentarios=True)):
            nb = f(nb)
            if len(nb) <= L:
                return nb
        return None
    for f in (lambda x: x, squeeze, lambda x: squeeze(x, comentarios=True)):
        nb = f(nb)
        if len(zlib.compress(nb, 9)) + 4 <= L:
            return nb
    return None


for p, (kind, d, L) in sorted(res.items()):
    src = d.decode('utf-8')
    if DEBUG_RX.search(src) or inv.get(p, '').startswith(QT_INTERNO):
        continue
    out, last, mudou = [], 0, False
    if FIT_MARK in src and inv.get(p) not in FIT_SKIP:
        n_el = len(FIT_RX.findall(src))
        src2 = FIT_RX.sub(lambda m_: m_.group(1) + ' ' + FIT, src)
        test('F %08x: letra que encolhe em %d textos; resto do codigo igual' % (p, n_el),
             n_el > 0 and 'fontSizeMode' not in src and src2.replace(' ' + FIT, '') == src)
        if compacta(traduz(src2)[0].encode('utf-8'), kind, L) is None:
            sem_espaco.append(inv.get(p, hex(p)))
        else:
            src, mudou = src2, True
            ajustados.append(p)
    for m in STR.finditer(src):
        s = m.group(1)
        ls = src.rfind('\n', 0, m.start()) + 1
        before = src[ls:m.start()]
        if '//' in before:
            continue
        new = None
        if LONGMSG in src and ('<br/>' in s or LONGMSG in s or 'To resolve' in s):
            t = s
            for en, pt in telas.items():
                if len(en) > 12 and en in t:
                    t = t.replace(en, pt); usados.add(en)
            new = t if t != s else None
        elif s in telas:
            pm = re.search(r'([A-Za-z0-9_.]+)\s*:[^:;{}]*$', before)
            prop = pm.group(1) if pm else ''
            if prop in SKIPPROP:
                continue
            new = telas[s]; usados.add(s)
        if new is not None:
            out.append(src[last:m.start(1)]); out.append(new); last = m.end(1); mudou = True
    if not mudou:
        continue
    out.append(src[last:])
    novo = ''.join(out)
    test('Q %08x: so o texto entre aspas mudou' % p, strip_tokens(novo) == strip_tokens(src))
    nb = novo.encode('utf-8')
    if kind == 'raw':
        excesso = len(nb) - L
        if excesso > 0:
            linhas = nb.split(b'\n'); o2 = []
            for li in linhas:
                s2 = li.lstrip(b' \t'); ind = len(li) - len(s2)
                if excesso > 0 and ind > 1:
                    c = min(ind - 1, excesso); li = li[c:]; excesso -= c
                o2.append(li)
            nb = b'\n'.join(o2)
        if len(nb) > L:
            nb = squeeze(nb)
        if len(nb) > L:
            nb = squeeze(nb, comentarios=True)
        if len(nb) > L:
            sem_lugar.append((inv.get(p, hex(p)), len(nb) - L)); continue
        test('Q %08x: texto puro cabe no espaco original' % p, len(nb) <= L, '%d / %d bytes' % (len(nb), L))
        nb = nb + b' ' * (L - len(nb))
        B[p + 4:p + 4 + L] = nb
        test('Q %08x: relido igual' % p, bytes(B[p + 4:p + 4 + L]) == nb and struct.unpack_from('>I', B, p)[0] == L)
    else:
        z = zlib.compress(nb, 9)
        if len(z) + 4 > L:
            nb = squeeze(nb)
            z = zlib.compress(nb, 9)
        if len(z) + 4 > L:
            nb = squeeze(nb, comentarios=True)
            z = zlib.compress(nb, 9)
        if len(z) + 4 > L:
            sem_lugar.append((inv.get(p, hex(p)), len(z) + 4 - L)); continue
        test('Q %08x: comprimido cabe no espaco original' % p, len(z) + 4 <= L, '%d / %d bytes' % (len(z) + 4, L))
        struct.pack_into('>I', B, p, len(z) + 4)
        struct.pack_into('>I', B, p + 4, len(nb))
        B[p + 8:p + 8 + len(z)] = z
        test('Q %08x: descomprime de volta' % p, zlib.decompress(bytes(B[p + 8:p + 4 + len(z) + 4])) == nb)
    nres += 1
    modificados.append(p)
faltam = sorted(set(telas) - usados)
log.append('Textos de tela nao encontrados (ficam em ingles): %s' % faltam)
log.append('Componentes com letra que encolhe (%d): %s' % (len(ajustados), [inv.get(x, hex(x)) for x in ajustados]))
log.append('Componentes sem espaco para a letra que encolhe (ficam como na v6.1): %s' % sem_espaco)
test('T4 recursos QML traduzidos', nres > 10, '%d recursos, %d de %d textos aplicados' % (nres, len(usados), len(telas)))

# ---------------- telas pre-compiladas (qmlcachegen)
# O Evil traz cada tela tambem compilada (unidades "qv4cdata"), achadas por caminho numa tabela
# de QStringLiteral. Para as telas traduzidas, o caminho registrado e trocado de "/..." para "#..."
# (mesmo tamanho): a busca nao encontra e o Qt compila a tela a partir do codigo (traduzido).
test('T4a tabela de recursos lida', sum(1 for p in modificados if p in inv) == len(modificados),
     '%d caminhos; %d de %d telas traduzidas identificadas' % (len(mapa), sum(1 for p in modificados if p in inv), len(modificados)))
regs = {}
for m in re.finditer(rb'\xff\xff\xff\xff(....)(....)\x10\x00\x00\x00[/#]\x00', bytes(evil), re.S):
    n = struct.unpack('<I', m.group(1))[0]
    s_ = bytes(evil)[m.start() + 16:m.start() + 16 + 2 * n].decode('utf-16-le', 'replace')
    if s_.endswith(('.qml', '.js')):
        regs.setdefault(s_, []).append(m.start() + 16)
test('T4b registro das telas pre-compiladas encontrado', len(regs) > 300, '%d caminhos registrados' % len(regs))
desligadas, sem_cache = [], []
for p in modificados:
    caminho = inv[p]
    if caminho not in regs:
        if caminho.replace('/', '#', 1) in regs or ('#' + caminho[1:]) in regs:
            desligadas.append(caminho + ' (ja estava)'); continue
        sem_cache.append(caminho); continue
    test('T4c %s registrado uma vez so' % caminho, len(regs[caminho]) == 1)
    o = regs[caminho][0]
    test('T4c %s comeca com /' % caminho, B[o:o + 2] == b'/\x00')
    B[o:o + 2] = '#'.encode('utf-16-le')
    desligadas.append(caminho)
log.append('Telas que passam a ser lidas do codigo traduzido (%d): %s' % (len(desligadas), desligadas))
log.append('Telas traduzidas sem versao pre-compilada (ja usam o codigo): %s' % sem_cache)

# ---------------- textos C++ (espaco fixo)
e = bytes(evil)
phoff, = struct.unpack_from('<I', e, 28); phentsize, phnum = struct.unpack_from('<HH', e, 42)
loads = [struct.unpack_from('<8I', e, phoff + i * phentsize) for i in range(phnum)]
loads = [ph for ph in loads if ph[0] == 1]
def vaddr(off):
    for ph in loads:
        if ph[1] <= off < ph[1] + ph[4]:
            return off - ph[1] + ph[2]
LO, HI = 0x1540000, 0x1590000
nfix, pulados = 0, []
# O linker NAO juntou textos pelo final (se juntasse, os sufixos nao existiriam separados);
# entao reescrever um texto inteiro nao afeta nenhum outro.
_strs = set(m.group() for m in re.finditer(rb'(?<=\x00)[ -~]{4,200}(?=\x00)', e[LO:HI]))
_dups = sum(1 for s_ in _strs if any(s_[k:] in _strs for k in range(1, len(s_) - 3)))
test('T5a textos C++ nao compartilham final (sem tail merging)', _dups > 1000, '%d sufixos guardados em separado' % _dups)
for en, pt in fixos.items():
    # QString (UTF-16) embutida: [ff ff ff ff][tamanho][0][0x10][texto UTF-16]
    hdr = b'\xff\xff\xff\xff' + struct.pack('<I', len(en)) + b'\x00\x00\x00\x00\x10\x00\x00\x00'
    uo = [m.start() for m in re.finditer(re.escape(hdr + en.encode('utf-16-le') + b'\x00\x00'), e)]
    if len(uo) == 1:
        o = uo[0] + 16
        fim = o + 2 * len(en) + 2
        while fim < len(e) and e[fim] == 0 and (fim - uo[0]) % 8:
            fim += 1
        livre = fim - o
        nb = pt.encode('utf-16-le')
        test('T5c QString "%s" -> "%s" cabe (%d de %d bytes)' % (en, pt, len(nb) + 2, livre), len(nb) + 2 <= livre)
        B[o:o + livre] = nb + b'\x00' * (livre - len(nb))
        struct.pack_into('<I', B, uo[0] + 4, len(pt))
        nfix += 1
        # mesmo texto tambem como char* (ex.: CANCEL): so textos de botao em maiusculas;
        # "Yes"/"No" em char* podem ser valores internos, ficam como estao
        if not (en.isupper() and len(en) > 3 and len(pt.encode('utf-8')) <= len(en)):
            continue
    # o programa mostra no maximo o tamanho do texto original: o PT nunca pode ser maior
    test('T5b "%s" -> "%s" nao e maior que o original' % (en, pt), len(pt.encode('utf-8')) <= len(en.encode('utf-8')))
    pat =b'\x00' + en.encode() + b'\x00'
    occ = [m.start() + 1 for m in re.finditer(re.escape(pat), e[LO:HI])]
    if len(occ) != 1:
        pulados.append((en, 'achado %d vezes' % len(occ))); continue
    off = LO + occ[0]
    j = off + len(en)
    while e[j] == 0:
        j += 1
    slot = j - off - 1
    nb = pt.encode('utf-8')
    if len(nb) > slot:
        pulados.append((en, 'nao cabe (%d > %d)' % (len(nb), slot))); continue
    B[off:off + slot + 1] = nb + b'\x00' * (slot + 1 - len(nb))
    nfix += 1
log.append('Textos fixos pulados: %s' % pulados)
test('T5 textos fixos (C++) traduzidos dentro do espaco', nfix > 20, '%d aplicados, %d pulados' % (nfix, len(pulados)))


newevil = bytes(B)
open(evil_out, 'wb').write(newevil)
print('Telas sem espaco (ficam em ingles):', sem_lugar)
for l in log: print(l[:2000])
print('Evil PT', sha1(newevil))
