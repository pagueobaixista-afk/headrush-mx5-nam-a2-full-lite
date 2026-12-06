# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
"""Gera o pacote do instalador da v10 a partir do firmware oficial 2.7 e do Update.img da v10 montado pelo build.

uso: python -I make_payload_v10.py <libdir da Bridge> <Update.img oficial 2.7> <Update.img v10> <saida>

Saida (<saida>/payload):
  manifest.json      o que muda, arquivo por arquivo, com SHA1 de antes e depois
  files/...          arquivos novos do mod (NAM, Bridge, telas, scripts, idiomas)
  evil_v10.bin       so os trechos do /usr/Evil/Evil que o mod muda (codigo, textos, telas e arte Starcz)
  splash_v10.xz      tela de abertura da v10 (arte do autor do mod)
Nenhum arquivo da HeadRush vai inteiro: dos scripts que mudam so as linhas novas, do programa so os trechos novos."""
import sys, os, json, lzma, hashlib, struct, difflib
lib, stock_p, v10_p, out = sys.argv[1:5]
sys.path.insert(0, lib)
import fitpatch, ext4

sha1 = lambda b: hashlib.sha1(b).hexdigest()
MAGIC = b'MX5NAMCORE1\0'


def walk(f):
    res = {}
    def rec(n, path):
        for name, i, ft in f.listdir(n):
            if name in ('.', '..'):
                continue
            p = path + '/' + name
            mode, data = f.read(i)
            ino = f.inode(i)
            if mode & 0xF000 == 0x4000:
                res[p] = (mode, struct.unpack_from('<H', ino, 2)[0], struct.unpack_from('<H', ino, 0x18)[0], b'')
                rec(i, p)
            else:
                res[p] = (mode, struct.unpack_from('<H', ino, 2)[0], struct.unpack_from('<H', ino, 0x18)[0], data)
    rec(f.lookup('/'), '')
    return res


def ranges(a, b):
    assert len(a) == len(b)
    r, i, n, step = [], 0, len(a), 1 << 16
    while i < n:
        if a[i:i + step] == b[i:i + step]:
            i += step
            continue
        end, j = min(n, i + step), i
        while j < end:
            if a[j] != b[j]:
                k = j
                while k < end and a[k] != b[k]:
                    k += 1
                if r and j - r[-1][1] < 16:
                    r[-1][1] = k
                else:
                    r.append([j, k])
                j = k
            else:
                j += 1
        i = end
    return r


stock_raw, v10_raw = open(stock_p, 'rb').read(), open(v10_p, 'rb').read()
stock = walk(ext4.Ext4(lzma.decompress(fitpatch.extract(stock_raw, 'rootfs'))))
v10 = walk(ext4.Ext4(lzma.decompress(fitpatch.extract(v10_raw, 'rootfs'))))
P = os.path.join(out, 'payload')
os.makedirs(os.path.join(P, 'files'), exist_ok=True)
man = {'formato': 2, 'versao': 'v10', 'descricao': 'MX5 VENENO v10 sobre o firmware oficial HeadRush MX5 2.7',
       'firmware_oficial_sha1': sha1(stock_raw), 'v10_update_img_sha1': sha1(v10_raw), 'arquivos': []}
novos = edicoes = 0
for p in sorted(set(stock) | set(v10)):
    a, b = stock.get(p), v10.get(p)
    if a == b:
        continue
    assert b is not None, 'a v10 removeu %s' % p
    mode, uid, gid, data = b
    if mode & 0xF000 == 0x4000:
        assert a is None or a[0] == mode, 'pasta mudou de modo: %s' % p
        if a is None:
            man['arquivos'].append({'caminho': p, 'tipo': 'pasta', 'modo': mode, 'uid': uid, 'gid': gid})
        continue
    assert mode & 0xF000 == 0x8000, p
    e = {'caminho': p, 'modo': mode, 'uid': uid, 'gid': gid, 'sha1': sha1(data)}
    if a is None:
        rel = 'files' + p
        os.makedirs(os.path.dirname(os.path.join(P, rel)), exist_ok=True)
        open(os.path.join(P, rel), 'wb').write(data)
        e.update(tipo='novo', fonte=rel); novos += 1
    elif p == '/usr/Evil/Evil':
        rs = ranges(a[3], data)
        body = b''.join(struct.pack('<II', s, t - s) + data[s:t] for s, t in rs)
        open(os.path.join(P, 'evil_v10.bin'), 'wb').write(MAGIC + bytes.fromhex(sha1(a[3])) + bytes.fromhex(sha1(data)) + struct.pack('<I', len(rs)) + body)
        e.update(tipo='binario', base_sha1=sha1(a[3]), fonte='evil_v10.bin')
        print('Evil: %d trechos, %d bytes' % (len(rs), sum(t - s for s, t in rs)))
    else:
        try:
            a[3].decode('utf-8'); data.decode('utf-8')
        except UnicodeDecodeError:
            raise SystemExit('arquivo binario da HeadRush mudou (nao previsto): %s' % p)
        al, bl = a[3].splitlines(keepends=True), data.splitlines(keepends=True)
        ops = []
        for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, al, bl, autojunk=False).get_opcodes():
            if tag == 'equal':
                ops.append(['=', i2 - i1])
            else:
                if i2 > i1:
                    ops.append(['-', i2 - i1])
                if j2 > j1:
                    ops.append(['+', b''.join(bl[j1:j2]).decode('utf-8')])
        e.update(tipo='edicao', base_sha1=sha1(a[3]), base_modo=a[0], linhas=ops); edicoes += 1
    man['arquivos'].append(e)
for p in stock:
    assert p in v10, 'a v10 removeu %s' % p
open(os.path.join(P, 'splash_v10.xz'), 'wb').write(fitpatch.extract(v10_raw, 'splash'))
json.dump(man, open(os.path.join(P, 'manifest.json'), 'w', encoding='utf-8', newline='\n'), indent=1, ensure_ascii=False)
print('%d no manifesto: %d novos, %d edicoes, pastas novas %d' % (len(man['arquivos']), novos, edicoes, sum(1 for e in man['arquivos'] if e['tipo'] == 'pasta')))
