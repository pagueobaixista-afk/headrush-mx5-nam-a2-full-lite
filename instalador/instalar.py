# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
"""MX5 VENENO v11 - instalador.

Monta, no seu computador, o firmware MX5 VENENO v11 a partir do atualizador OFICIAL da HeadRush MX5 2.7
(baixado do site da inMusic na hora). Nenhum arquivo da HeadRush vem neste pacote.
Uso: de dois cliques no instalador ou arraste o atualizador oficial (.exe/.zip) que voce ja tem para cima dele.
Saida: 1_INSTALAR_MX5_VENENO_v11 (pronto para gravar), 2_RESTAURAR_ORIGINAL_2.7 (o oficial, sem mudanca)
e a arte do MX-Edit. Opcoes de linha de comando: --pt / --en / --es (idioma).
(O instalador da v9.1, com a escolha de arte, ficou em instalar_v91.py.)"""
import hashlib, json, lzma, os, shutil, struct, sys, tempfile

FROZEN = getattr(sys, 'frozen', False)
HERE = getattr(sys, '_MEIPASS', os.path.dirname(os.path.abspath(__file__)))
BASE = os.path.dirname(os.path.abspath(sys.executable)) if FROZEN else os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'bridge'))
import patcher, ext4, fitpatch, xzblocks, bridgepatch   # do MX5 Bridge 0.7 (TicT4x, licenca MIT)

VERSAO = 'v11'
PAYLOAD = os.path.join(HERE, 'payload')
SAIDA, SAIDA_ORIG = '1_INSTALAR_MX5_VENENO_%s', '2_RESTAURAR_ORIGINAL_2.7'
MAGIC_CORE = b'MX5NAMCORE1\0'
sha1 = lambda b: hashlib.sha1(b).hexdigest()


class Falha(Exception):
    pass


# --- idiomas: o texto e escrito em portugues e traduzido aqui (trechos fixos -> en / es)
LANG = 'pt'
FRASES = [
    ('instalador (nao oficial; use por sua conta e risco)', 'installer (unofficial; use at your own risk)', 'instalador (no oficial; uselo bajo su propio riesgo)'),
    ('serve para baixo e guitarra', 'works for bass and guitar', 'sirve para bajo y guitarra'),
    ('Pasta para voltar ao original:', 'Folder to go back to stock:', 'Carpeta para volver al original:'),
    ('Para voltar ao original: grave FirmwareUpdater.exe da pasta', 'To go back to stock: flash FirmwareUpdater.exe from the folder', 'Para volver al original: grabe FirmwareUpdater.exe de la carpeta'),
    ('Antes, feche Wave Link, DAW, MX-Edit e outros programas de audio.', 'First close Wave Link, DAWs, MX-Edit and other audio programs.', 'Antes, cierre Wave Link, DAW, MX-Edit y otros programas de audio.'),
    ('Espere a tela de atualizacao da MX5 aparecer inteira antes de abrir o FirmwareUpdater.exe.', 'Wait until the MX5 update screen is fully shown before opening FirmwareUpdater.exe.', 'Espere a que la pantalla de actualizacion de la MX5 aparezca entera antes de abrir FirmwareUpdater.exe.'),
    ('Usando o atualizador oficial ja baixado:', 'Using the official updater already downloaded:', 'Usando el actualizador oficial ya descargado:'),
    ('Abrindo o atualizador oficial', 'Opening the official updater', 'Abriendo el actualizador oficial'),
    ('Abrindo o sistema de arquivos do firmware oficial', 'Opening the official firmware file system', 'Abriendo el sistema de archivos del firmware oficial'),
    ('Gravando ', 'Writing ', 'Escribiendo '),
    (' arquivos ...', ' files ...', ' archivos ...'),
    ('Tudo conferido. Comprimindo (leva um ou dois minutos)', 'All verified. Compressing (takes a minute or two)', 'Todo verificado. Comprimiendo (tarda uno o dos minutos)'),
    ('Arte do editor:', 'Editor art:', 'Arte del editor:'),
    (' imagens em ', ' images in ', ' imagenes en '),
    ('ERRO:', 'ERROR:', 'ERROR:'),
    ('PRONTO:', 'DONE:', 'LISTO:'),
    ('Para gravar:', 'To flash it:', 'Para grabarlo:'),
    ('Ligue o MX5 na tomada e no computador pelo USB.', 'Plug the MX5 into power and into the computer over USB.', 'Conecte el MX5 a la corriente y al ordenador por USB.'),
    ('No MX5:', 'On the MX5:', 'En el MX5:'),
    ('Abra FirmwareUpdater.exe nessa pasta e clique em', 'Open FirmwareUpdater.exe in that folder and click', 'Abra FirmwareUpdater.exe en esa carpeta y haga clic en'),
    ('Nao desconecte ate terminar.', 'Do not disconnect until it finishes.', 'No desconecte hasta que termine.'),
    ('Para voltar ao original: grave o atualizador oficial da HeadRush 2.7.', 'To go back to stock: flash the official HeadRush 2.7 updater.', 'Para volver al original: grabe el actualizador oficial de HeadRush 2.7.'),
    ('Se o MX5 nao ligar: segure os footswitches 1 e 2 ao ligar e grave o atualizador oficial.', 'If the MX5 does not boot: hold footswitches 1 and 2 while powering on and flash the official updater.', 'Si el MX5 no arranca: mantenga los footswitches 1 y 2 al encenderlo y grabe el actualizador oficial.'),
    ('Aperte Enter para fechar.', 'Press Enter to close.', 'Pulse Enter para cerrar.'),
    ('arquivo nao encontrado:', 'file not found:', 'archivo no encontrado:'),
    ('este nao e o firmware oficial HeadRush MX5 2.7 (use o atualizador baixado do site da HeadRush)', 'this is not the official HeadRush MX5 2.7 firmware (use the updater downloaded from the HeadRush website)', 'este no es el firmware oficial HeadRush MX5 2.7 (use el actualizador descargado del sitio de HeadRush)'),
    ('o Update.img oficial esta danificado', 'the official Update.img is damaged', 'el Update.img oficial esta danado'),
    ('nao e o do firmware oficial 2.7', 'is not the one from the official 2.7 firmware', 'no es el del firmware oficial 2.7'),
    ('conferencia', 'check', 'verificacion'),
    ('falhou', 'failed', 'fallo'),
]


def tr(t):
    if LANG == 'pt':
        return t
    k = 1 if LANG == 'en' else 2
    for f in FRASES:
        t = t.replace(f[0], f[k])
    return t


def escolhe_idioma():
    global LANG
    for a, l in (('--pt', 'pt'), ('--en', 'en'), ('--es', 'es')):
        if a in sys.argv:
            LANG = l
            return
    auto = 'en'
    try:
        import ctypes
        pri = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF
        auto = {0x16: 'pt', 0x0A: 'es'}.get(pri, 'en')
    except Exception:
        pass
    padrao = {'pt': '1', 'en': '2', 'es': '3'}[auto]
    print('Idioma / Language / Idioma:  1 = Portugues   2 = English   3 = Espanol', flush=True)
    try:
        r = input('[%s]: ' % padrao).strip() or padrao
    except EOFError:
        r = padrao
    LANG = {'1': 'pt', '2': 'en', '3': 'es'}.get(r, auto)


def diga(*a):
    print(tr(' '.join(str(x) for x in a)), flush=True)


def aplica_trechos(dados, blob, magic):
    if blob[:12] != magic:
        raise Falha('arquivo de trechos invalido')
    base, res, n = blob[12:32].hex(), blob[32:52].hex(), struct.unpack_from('<I', blob, 52)[0]
    if sha1(dados) != base:
        raise Falha('o programa do MX5 nao e o esperado para este pacote')
    out, i = bytearray(dados), 56
    for _ in range(n):
        off, ln = struct.unpack_from('<II', blob, i)
        out[off:off + ln] = blob[i + 8:i + 8 + ln]
        i += 8 + ln
    out = bytes(out)
    if sha1(out) != res:
        raise Falha('conferencia do programa do MX5 falhou')
    return out


def aplica_edicao(texto, linhas):
    src, out, i = texto.splitlines(keepends=True), [], 0
    for op in linhas:
        if op[0] == '=':
            out += src[i:i + op[1]]
            i += op[1]
        elif op[0] == '-':
            i += op[1]
        else:
            out.append(op[1].encode('utf-8'))
    if i != len(src):
        raise Falha('edicao nao bate com o script original')
    return b''.join(out)


def grava_no_lugar(fs, path, new):
    """arquivo do mesmo tamanho: sobrescreve os blocos que ele ja ocupa (o /usr/Evil/Evil e grande
    demais para o write_file da Bridge)"""
    ino = fs.inode(fs.lookup(path))
    if fs._size(ino) != len(new):
        raise Falha('tamanho inesperado de %s' % path)
    if not struct.unpack_from('<I', ino, 0x20)[0] & 0x80000:   # EXTENTS_FL
        raise Falha('formato inesperado de %s' % path)
    runs = fs._extents(ino[0x28:0x28 + 60])   # le arvores de qualquer profundidade (so leitura)
    coberto = bytearray(len(new))
    for lblk, pblk, ln in sorted(runs):
        chunk = new[lblk * fs.bs:(lblk + ln) * fs.bs]
        fs.d[pblk * fs.bs:pblk * fs.bs + len(chunk)] = chunk
        coberto[lblk * fs.bs:lblk * fs.bs + len(chunk)] = b'\1' * len(chunk)
    # trechos sem bloco (arquivo esparso) leem como zeros: o conteudo novo tambem tem de ser zero ali
    i = coberto.find(0)
    while i >= 0:
        j = coberto.find(1, i)
        j = len(new) if j < 0 else j
        if new[i:j].strip(b'\0'):
            raise Falha('mudanca em trecho esparso de %s' % path)
        i = coberto.find(0, j)


def plano(fs):
    man = json.load(open(os.path.join(PAYLOAD, 'manifest.json'), encoding='utf-8'))
    files = {}
    for e in man['arquivos']:
        p = e['caminho']
        if e['tipo'] == 'pasta':
            continue
        if e['tipo'] == 'novo':
            data = open(os.path.join(PAYLOAD, e['fonte']), 'rb').read()
        else:
            atual = fs.cat(p)
            if sha1(atual) != e['base_sha1']:
                raise Falha('%s nao e o do firmware oficial 2.7' % p)
            if e['tipo'] == 'edicao':
                data = aplica_edicao(atual, e['linhas'])
            else:
                data = aplica_trechos(atual, open(os.path.join(PAYLOAD, e['fonte']), 'rb').read(), MAGIC_CORE)
        if sha1(data) != e['sha1']:
            raise Falha('conferencia de %s falhou' % p)
        files[p] = (data, e['modo'], e['uid'], e['gid'])
    return man, files


# Recursos Qt do /usr/Evil/Evil (mesmo lugar no oficial, v6 e v7) (SHA1 conferido antes): (tabela de nomes, arvore, dados)
_RCC = ((44006720, 44035336, 25610928), (44021288, 44044000, 30005624), (44024240, 44046096, 36734176))


def exporta_arte_editor(evil, pasta):
    """Copia as imagens 'Pages/ModuleEditors/img/*.png' (pedais, Amp/, Cab/) do programa do MX5
    para a pasta de arte do MX-Edit, com o nome do bloco/modelo."""
    import zlib
    n = 0
    for ns, tree, data in _RCC:
        rec = lambda i: evil[tree + 22 * i:tree + 22 * i + 22]
        def nome(i):
            off = ns + struct.unpack_from('>I', rec(i), 0)[0]
            ln = struct.unpack_from('>H', evil, off)[0]
            return evil[off + 6:off + 6 + 2 * ln].decode('utf-16-be')
        def anda(i, caminho):
            nonlocal n
            fl = struct.unpack_from('>H', rec(i), 4)[0]
            nm = nome(i) if i else ''
            p = caminho + '/' + nm if i else ''
            if fl & 2:
                c, f = struct.unpack_from('>II', rec(i), 6)
                for k in range(c):
                    anda(f + k, p)
            elif '/ModuleEditors/img/' in p and p.endswith('.png'):
                off = data + struct.unpack_from('>I', rec(i), 10)[0]
                d = evil[off + 4:off + 4 + struct.unpack_from('>I', evil, off)[0]]
                if fl & 1:
                    d = zlib.decompress(d[4:])
                if d[:8] != b'\x89PNG\r\n\x1a\n':
                    raise Falha('imagem invalida: %s' % p)
                rel = p.split('/ModuleEditors/img/')[1]
                dest = os.path.join(pasta, *rel.split('/'))
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                open(dest, 'wb').write(d)
                n += 1
        anda(0, '')
    return n


def monta(raw):
    if not fitpatch.verify(raw):
        raise Falha('o Update.img oficial esta danificado')
    diga('Abrindo o sistema de arquivos do firmware oficial ...')
    fs = ext4.Ext4(lzma.decompress(fitpatch.extract(raw, 'rootfs')))
    fs.check()
    man, files = plano(fs)
    if sha1(raw) != man['firmware_oficial_sha1']:
        raise Falha('este nao e o firmware oficial HeadRush MX5 2.7 (use o atualizador baixado do site da HeadRush)')
    diga('Gravando %d arquivos ...' % len(files))
    for p, (data, mode, uid, gid) in files.items():
        if p == '/usr/Evil/Evil':
            grava_no_lugar(fs, p, data)
        else:
            fs.write_file(p, data, mode, uid, gid)
    img = fs.finish()
    chk = ext4.Ext4(img)
    chk.check()
    for p, (data, mode, uid, gid) in files.items():
        m, got = chk.read(chk.lookup(p))
        if got != data or m != mode:
            raise Falha('conferencia final de %s falhou' % p)
    diga('Tudo conferido. Comprimindo (leva um ou dois minutos) ...')
    xz = xzblocks.compress(img)
    if lzma.decompress(xz) != img:
        raise Falha('conferencia da compressao falhou')
    new = fitpatch.replace_image(raw, 'rootfs', xz)
    new = fitpatch.replace_image(new, 'splash', open(os.path.join(PAYLOAD, 'splash_v11.xz'), 'rb').read())
    new = fitpatch.replace_image(new, 'recoverysplash', open(os.path.join(PAYLOAD, 'recoverysplash_v11.xz'), 'rb').read())
    if not fitpatch.verify(new):
        raise Falha('conferencia da imagem final falhou')
    return new, files


def main():
    escolhe_idioma()
    diga('MX5 VENENO %s - instalador (nao oficial; use por sua conta e risco) - serve para baixo e guitarra\n' % VERSAO)
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    src = args[0] if args else None
    work = tempfile.mkdtemp(prefix='mx5veneno_')
    try:
        if not src:
            m = bridgepatch.model('mx5')
            src = os.path.join(BASE, patcher.updater_name(m))
            if os.path.exists(src):
                diga('Usando o atualizador oficial ja baixado: %s' % os.path.basename(src))
            else:
                patcher.say = diga
                patcher.download(src, m)
        if not os.path.exists(src):
            raise Falha('arquivo nao encontrado: %s' % src)
        diga('Abrindo o atualizador oficial ...')
        folder = patcher.unpack(os.path.abspath(src), work)
        new, files = monta(open(os.path.join(folder, 'Update.img'), 'rb').read())
        pasta_arte = os.path.join(BASE, 'MX-Edit', 'arte')
        n = exporta_arte_editor(files['/usr/Evil/Evil'][0], pasta_arte)
        diga('Arte do editor: %d imagens em %s' % (n, pasta_arte))
        out = os.path.join(BASE, SAIDA % VERSAO)
        os.makedirs(out, exist_ok=True)
        open(os.path.join(out, 'Update.img'), 'wb').write(new)
        cfg_p = os.path.join(folder, 'Config.json')
        cfg = json.loads(open(cfg_p, encoding='utf-8-sig').read())
        cfg['config']['appName'] = 'HeadRush MX5 v2.7 + MX5 VENENO %s by @JOHNSTARCZ (mod nao oficial)' % VERSAO
        cfg['config']['startButtonText'] = 'Instalar MX5 VENENO %s' % VERSAO
        open(os.path.join(out, 'Config.json'), 'w', encoding='utf-8', newline='\n').write(
            json.dumps(cfg, indent=4, ensure_ascii=False) + '\n')
        for name in patcher.UPDATER_FILES:
            if name != 'Config.json':
                shutil.copy(os.path.join(folder, name), os.path.join(out, name))
        shutil.copy(os.path.join(PAYLOAD, 'background_v11.png'), os.path.join(out, 'Background.png'))
        orig = os.path.join(BASE, SAIDA_ORIG)
        shutil.rmtree(orig, ignore_errors=True)
        shutil.copytree(folder, orig)
        diga('Pasta para voltar ao original: %s' % orig)
    except (Falha, patcher.Fail, ext4.Ext4Error, OSError) as e:
        diga('\nERRO: %s' % e)
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)
    diga('\nPRONTO: %s\n' % out)
    diga('Para gravar:\n'
         '  1. Ligue o MX5 na tomada e no computador pelo USB.\n'
         '     Antes, feche Wave Link, DAW, MX-Edit e outros programas de audio.\n'
         '  2. No MX5: Global Settings > ... > Firmware Update.\n'
         '     Espere a tela de atualizacao da MX5 aparecer inteira antes de abrir o FirmwareUpdater.exe.\n'
         '  3. Abra FirmwareUpdater.exe nessa pasta e clique em "Instalar MX5 VENENO %s".\n'
         '     Nao desconecte ate terminar.\n'
         'Para voltar ao original: grave FirmwareUpdater.exe da pasta %s.\n'
         'Se o MX5 nao ligar: segure os footswitches 1 e 2 ao ligar e grave o atualizador oficial.' % (VERSAO, SAIDA_ORIG))
    return 0


if __name__ == '__main__':
    rc = main()
    if FROZEN:
        try:
            input(tr('\nAperte Enter para fechar.'))
        except EOFError:
            pass
    sys.exit(rc)
