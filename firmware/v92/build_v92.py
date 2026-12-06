"""Monta o firmware MX5 NAM A2 v9.2 = v9.1 + Synth Starcz (synth de baixo no Smart Harm).
(gerado por gen_build_v92.py a partir do build_v91.py, que foi gerado por gen_build_v91.py a partir do build_v8.py)
(gerado por gen_build_v8.py a partir do build_v7.py)

uso: python -I build_v92.py <libdir Bridge> <pasta MX5_NAM_A2_v6> <pasta arte> <splash.xz> <outdir> <libnam_hook.so v9.1> <nam-sync.sh v9.1> [--so-evil]

Mudancas em relacao a v6:
  /usr/Evil/Evil (NO LUGAR, mesmo tamanho, nenhum endereco muda):
    - os 248 PNG de /Pages/ModuleEditors/img trocados pela arte propria (arte_usada); o espaco que sobra
      em cada recurso e zerado (nao sobra nenhum resto da imagem anterior);
    - nome mostrado na tela: "Anxiety OD" -> "NAM A2" (so exibicao: o nome interno, usado por rigs,
      nam-sync e MX-Edit, continua "Anxiety OD"); nome curto C++ "Anxty OD"/"Anx OD 2" -> "NAM A2"/"NAM A2 2";
    - Model Selector: botao "NAM A2" entre Empty Slot e Amp, que abre direto a lista do NAM A2;
    - Global Settings: credito "MX5 NAM A2 v8 - unofficial community mod by Starcz" abaixo do aviso legal
      da inMusic (que continua igual);
    - telas alteradas deixam de usar a versao pre-compilada ("/"->"#" no registro), como na v6.1/v6.2.
  FIT: imagem /images/splash (tela de abertura) trocada; recoverysplash continua a original.
Cada passo e verificado; qualquer falha aborta sem gravar nada."""
import sys, os, re, io, json, hashlib, lzma, shutil, struct, zlib

lib, v6dir, artedir, splash_xz, outdir, hook_so, namsync_sh = sys.argv[1:8]
SO_EVIL = '--so-evil' in sys.argv
sys.path.insert(0, lib)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fitpatch, ext4, xzblocks
import qrc, v7lib
from PIL import Image

VERSAO = 'v10'
CREDITO = 'MX5 VENENO %s — unofficial community mod by @JOHNSTARCZ' % VERSAO
V6_SHA1 = '902af9debe320fb076d258d0ee1d1f0acd73a89c'
OFFICIAL_SHA1 = '82b5639ceaba94d3c07b8880694d5de2e21b9f43'
EVIL_V6_SHA1 = 'a87a5d084fde8dcc3981fb4a5967559b25b59075'
PE = '/usr/Evil/Evil'
IMG = '/Pages/ModuleEditors/img/'
PNGSIG = b'\x89PNG\r\n\x1a\n'
results, log = [], []


def test(name, ok, detail=''):
    results.append((name, bool(ok), detail))
    print('[%s] %s %s' % ('OK ' if ok else 'FALHA', name, detail))
    if not ok:
        raise SystemExit('ABORTADO: ' + name)


sha1 = lambda b: hashlib.sha1(b).hexdigest()
rd = lambda p: open(p, 'rb').read()

# ================= base
raw = rd(os.path.join(v6dir, '1_INSTALAR_NAM_A2_v6', 'Update.img'))
raw_s = rd(os.path.join(v6dir, '2_RESTAURAR_ORIGINAL_2.7', 'Update.img'))
test('T1 base = Update.img da v6; restauracao com SHA1 oficial',
     fitpatch.verify(raw) and sha1(raw) == V6_SHA1 and sha1(raw_s) == OFFICIAL_SHA1, sha1(raw))
rootfs = lzma.decompress(fitpatch.extract(raw, 'rootfs'))
fs0 = ext4.Ext4(rootfs); fs0.check()
evil_mode, evil = fs0.read(fs0.lookup(PE))
test('T2 /usr/Evil/Evil da v6 confere', sha1(evil) == EVIL_V6_SHA1, sha1(evil))
B = bytearray(evil)

# mapa de recursos Qt
res = v7lib.find_qml(evil)
known = list(res.keys()) + [m.start() - 4 for m in re.finditer(re.escape(PNGSIG), evil)]
mapa = qrc.find_all(evil, known)
test('T3 tabela de recursos Qt lida', len(mapa) > 1000, '%d caminhos' % len(mapa))

# ================= A) arte
imgs = sorted(k for k in mapa if k.startswith(IMG) and k.endswith('.png'))
arq = {}
for root, _, fs_ in os.walk(artedir):
    for f in fs_:
        if f.lower().endswith('.png'):
            arq[os.path.relpath(os.path.join(root, f), artedir).replace(os.sep, '/')] = os.path.join(root, f)
test('A1 arte_usada tem exatamente os %d PNG do firmware (nome por nome)' % len(imgs),
     len(imgs) == 248 and set(arq) == {k[len(IMG):] for k in imgs})


def encaixa(png, cap):
    """menor PNG que caiba: original -> sem perda -> paleta 256..64 cores; devolve (bytes, como)"""
    if len(png) <= cap:
        return png, 'original'
    im = Image.open(io.BytesIO(png)).convert('RGBA')
    b = io.BytesIO(); im.save(b, 'PNG', optimize=True)
    if len(b.getvalue()) <= cap:
        return b.getvalue(), 'sem perda'
    for n in (256, 224, 192, 160, 128, 96, 64):
        for dith in (True, False):
            q = im.quantize(colors=n, method=Image.Quantize.FASTOCTREE,
                            dither=Image.Dither.FLOYDSTEINBERG if dith else Image.Dither.NONE)
            b = io.BytesIO(); q.save(b, 'PNG', optimize=True)
            if len(b.getvalue()) <= cap:
                return b.getvalue(), 'paleta %d' % n
    return None, 'nao cabe'


def png_ok(blob):
    q = 8
    while True:
        ln, typ = struct.unpack_from('>I4s', blob, q)
        crc, = struct.unpack_from('>I', blob, q + 8 + ln)
        if zlib.crc32(blob[q + 4:q + 8 + ln]) != crc:
            return False
        q += 12 + ln
        if typ == b'IEND':
            return q == len(blob)


NAO_PEDAL = {'Amp.png', 'Cab.png', 'Mix.png', 'DeviceBack.png', 'Other.png', 'IR.png', 'IR2.png', 'IR (1024).png', 'IR (1024)2.png'}
FIXAS = set()   # so Amp/Cab/Mic (subpastas) ficam com as medidas da v6; o resto a tela ajusta
medidas_novas = []
gravado = {}
como = {}
for k in imgs:
    o = mapa[k][0]
    test('A2 %s: recurso sem compressao' % k, mapa[k][1] & 1 == 0) if False else None
    cap = struct.unpack_from('>I', evil, o)[0]
    velho = Image.open(io.BytesIO(evil[o + 4:o + 4 + cap]))
    novo_src = rd(arq[k[len(IMG):]])
    _nm = k[len(IMG):]
    if '/' not in _nm and _nm not in NAO_PEDAL:
        _im = Image.open(io.BytesIO(novo_src)); _w, _h = _im.size
        if _h > 230 and _w > 180:
            # desenhado em tamanho real pela tela: largura demais invade o pedal vizinho -> reduz proporcional
            _f = 165 / _w; _im = _im.convert('RGBA').resize((165, round(_h * _f)), Image.LANCZOS)
            _b = io.BytesIO(); _im.save(_b, 'PNG', optimize=True); novo_src = _b.getvalue()
            log.append('Pedal reduzido para caber na area: %s %dx%d -> %dx%d' % (_nm, _w, _h, 165, round(_h * _f)))
    novo, c = encaixa(novo_src, cap)
    if novo is None or not png_ok(novo):
        test('A2 %s cabe no espaco original' % k, False, c)
    im_n = Image.open(io.BytesIO(novo)); im_n.load(); gravado[k] = (im_n.size, novo)
    nome_rel = k[len(IMG):]
    if '/' in nome_rel or nome_rel in FIXAS:
        # Amp/Cab/Mic e telas fixas: mesmas medidas da v6
        if im_n.size != velho.size:
            test('A2 %s: mesmas dimensoes da v6' % k, False, '%s x %s' % (im_n.size, velho.size))
    else:
        # pedais: a tela (ActiveStomp.qml da v6) se ajusta ao tamanho: ate 230 px de altura escala para
        # caber em 153x226; acima disso desenha em tamanho real, entao a largura nao pode invadir o vizinho
        w, h = im_n.size
        if nome_rel not in NAO_PEDAL and not (w >= 40 and h >= 40 and (h <= 230 or w <= 180) and h <= 300):
            test('A2 %s: medidas cabem na area do pedal' % k, False, '%s' % (im_n.size,))
        if im_n.size != velho.size:
            medidas_novas.append(nome_rel)
    B[o:o + 4] = struct.pack('>I', len(novo))
    B[o + 4:o + 4 + cap] = novo + b'\x00' * (cap - len(novo))
    como[c.split(' ')[0]] = como.get(c.split(' ')[0], 0) + 1
test('A2 248 imagens gravadas (CRC de todos os blocos PNG ok, sobra zerada)', sum(como.values()) == 248, str(como))
log.append('Pedais com medidas novas (a tela ajusta): %d %s' % (len(medidas_novas), medidas_novas))
# releitura: cada recurso decodifica e e identico ao arquivo encaixado em pixels
erro = 0
for k in imgs:
    o = mapa[k][0]; L = struct.unpack_from('>I', B, o)[0]
    im = Image.open(io.BytesIO(bytes(B[o + 4:o + 4 + L]))); im.load()
    if im.size != gravado[k][0] or bytes(B[o + 4:o + 4 + L]) != gravado[k][1]:
        erro += 1
test('A3 releitura: as 248 imagens decodificam do binario', erro == 0)

# ================= B) nome curto (C++): so exibicao
def troca_cstr(velho, novo):
    e = bytes(evil)
    occ = [m.start() + 1 for m in re.finditer(re.escape(b'\x00' + velho + b'\x00'), e)]
    test('B1 "%s" aparece uma vez so' % velho.decode(), len(occ) == 1, str([hex(x) for x in occ]))
    off = occ[0]; j = off + len(velho)
    while e[j] == 0:
        j += 1
    slot = j - off - 1
    test('B1 "%s" -> "%s" cabe (%d de %d)' % (velho.decode(), novo.decode(), len(novo), slot), len(novo) <= slot)
    # referenciado por um unico ponteiro (tabela de nomes curtos)
    refs = [m.start() for m in re.finditer(re.escape(struct.pack('<I', off + 0x8000)), e)]
    test('B1 "%s" usado por 1 ponteiro (tabela de nomes curtos)' % velho.decode(), len(refs) == 1, str([hex(r) for r in refs]))
    B[off:off + slot + 1] = novo + b'\x00' * (slot + 1 - len(novo))


troca_cstr(b'8-Bit', b'NAM PRO')
troca_cstr(b'8-Bit 2', b'NAMPRO2')
troca_cstr(b'Smt Hrm', b'SYNTH')

# ================= C) telas QML
inv = {v[0]: k for k, v in mapa.items()}
porcaminho = {inv[p]: p for p in res if p in inv}


def src_of(caminho):
    kind, d, L = res[porcaminho[caminho]]
    return d.decode('utf-8').replace('\r\n', '\n'), kind, L


def troca(s, velho, novo, n=1):
    test('C  trecho encontrado %dx: %s' % (n, velho[:60].replace('\n', ' ')), s.count(velho) == n, str(s.count(velho)))
    return s.replace(velho, novo)


telas = {}
# --- Global Settings: credito abaixo do aviso legal
s, kind, L = src_of('/Pages/GlobalSettings.qml')
for a_, b_, n_ in (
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
telas['/Testing/Tester.qml'] = '''// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "../Fonts"
import "../Groups"
Item{id:p4;anchors.fill:parent
property var d:({})
property var ls:-1
property int st:0
property string off:""
function v(k,z){return d[k]!==undefined?d[k]:z}
function gb(m){return m>=1024?(m/1024).toFixed(2)+" GB":Math.round(m)+" MB"}
property string pc:""
property double pt:0
function send(){var n=Date.now();Evil.writeToFile("/tmp/mx5p4_req",n-pt<1500?pt+" "+pc:n+" view")}
function cmd(c){pc=c;pt=Date.now();send()}
Timer{interval:500;repeat:true;running:true;triggeredOnStart:true
onTriggered:{send();var t=Evil.getTextFromFile("/tmp/mx5p4.txt"),o={},l=t?t.split("\\n"):[]
for(var i=0;i<l.length;i++){var j=l[i].indexOf("=");if(j>0)o[l[i].substr(0,j)]=l[i].substr(j+1)}
if(o.seq===p4.ls)p4.st++;else p4.st=0;p4.ls=o.seq;p4.d=p4.st<4?o:{}
var f=Evil.getTextFromFile("/media/az01-internal/Evil/mx5bridge/nam-aus");f=f?f.trim():"";p4.off=f=="auto"||f=="manuell"?f:""}}
Column{x:su.bord;y:12;width:400-1.5*su.bord;spacing:9
SetupTextSeparator{text:"Internal Storage";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property real t:+v("mem_tot",0);property real u:t-v("mem_livre",0)
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:parent.t>0?"Used "+gb(parent.u)+" of "+gb(parent.t):"Reading..."}
ElevenText{x:parent.width-12-width;y:6;font.pixelSize:18;color:"#949495";text:parent.t>0?gb(parent.t-parent.u)+" free":""}
Rectangle{x:12;y:40;width:parent.width-24;height:12;radius:3;color:"#393A38"
Rectangle{height:parent.height;radius:3;width:parent.parent.t>0?parent.width*parent.parent.u/parent.parent.t:0;color:parent.parent.u/parent.parent.t>0.9?"#E04040":"#44F512"}}}
SetupTextSeparator{text:"Trash";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property real mb:+v("lix",0);property bool ok:mb>0&&v("usb","0")=="0"
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:v("lix","")===""?"Reading...":parent.mb>0?parent.mb.toFixed(1)+" MB ("+v("lixn",0)+(+v("lixn",0)==1?" file)":" files)"):"Trash empty"}
ElevenText{x:12;y:36;width:parent.width-170;font.pixelSize:13;color:"#949495";elide:Text.ElideRight
property string m:v("msg","")
text:v("usb","0")=="1"?"USB transfer on: close it to empty":m.indexOf("emptied:")==0?"Trash emptied"+" ("+m.substr(8)+")":""}
Rectangle{x:parent.width-150;y:10;width:140;height:44;radius:4;color:parent.ok?"#44F512":"#393A38"
ElevenText{anchors.centerIn:parent;font.pixelSize:17;color:parent.parent.ok?"black":"#949495";text:"Empty Trash"}
MouseArea{anchors.fill:parent;enabled:parent.parent.ok;onClicked:cmd("trash")}}}
SetupTextSeparator{text:"NAM A2 PRO";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:64;radius:4;color:"#1E1F20"
property bool on:v("loud","0")=="1"
ElevenText{x:12;y:6;font.pixelSize:18;color:"white";text:"Equal Volume"}
ElevenText{x:12;y:36;font.pixelSize:13;color:"#949495";text:"same level between models"}
Repeater{model:["Off","On"]
Rectangle{x:parent.width-150+index*72;y:10;width:68;height:44;radius:4;color:(index==1)==parent.on?"#44F512":"#333333"
ElevenText{anchors.centerIn:parent;font.pixelSize:17;color:(index==1)==parent.parent.on?"black":"white";text:modelData}
MouseArea{anchors.fill:parent;onClicked:cmd(index?"loud1":"loud0")}}}}
Rectangle{width:parent.width;height:40;radius:4;color:p4.off?"#5A1E1E":"#1E1F20"
Rectangle{visible:!!p4.off;x:parent.width-110;y:4;width:104;height:32;radius:4;color:"#44F512"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:"black";text:"Turn on"}
MouseArea{anchors.fill:parent;onClicked:{var n=900000+Date.now()%90000;Evil.writeToFile("/tmp/mx5bridge/a"+n+".sql","nam-on");Evil.writeToFile("/tmp/mx5bridge/a"+n+".go","1")}}}
ElevenText{x:12;width:parent.width-(p4.off?130:24);height:parent.height;verticalAlignment:Text.AlignVCenter;font.pixelSize:16;fontSizeMode:Text.HorizontalFit;minimumPixelSize:10;elide:Text.ElideRight;color:"white"
text:p4.off?(p4.off=="auto"?"NAM engine off (crash guard)":"NAM engine off"):+v("nam",-1)<0?"NAM models: load a NAM block to read":"NAM models "+v("nam",0)+" | ready "+v("res",0)+"/"+v("nam",0)+" | IRs "+v("ir",0)+(+v("irf",0)>0?" ("+v("irf",0)+" missing)":"")}}}
Column{x:400+su.bord/2;y:12;width:400-1.5*su.bord;spacing:9
SetupTextSeparator{text:"Processor";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:54;radius:4;color:"#1E1F20"
property real tc:+v("temp",0)
ElevenText{x:12;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:28;color:"white";text:"CPU "+v("cpu","-")+"%"}
ElevenText{x:parent.width-12-width;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:28
color:parent.tc>=90?"#E04040":parent.tc>=75?"#EAC839":"#44F512";text:parent.tc>0?parent.tc.toFixed(0)+" °C":"- °C"}}
Rectangle{width:parent.width;height:110;radius:4;color:"#1E1F20"
Column{x:12;y:6;spacing:2;width:parent.width-24
Repeater{model:["0 Screen","1 Audio","2 NAM","3 IR/reserve"]
Item{width:parent.width;height:24;property real c:+v("c"+index,0)
ElevenText{width:170;height:24;verticalAlignment:Text.AlignVCenter;font.pixelSize:15;color:"#949495";text:"Core "+modelData}
Rectangle{x:175;y:6;width:parent.width-228;height:12;radius:3;color:"#393A38"
Rectangle{height:parent.height;radius:3;width:parent.width*Math.min(parent.parent.c,100)/100;color:parent.parent.c>85?"#E04040":"#44F512"}}
ElevenText{x:parent.width-48;width:48;height:24;horizontalAlignment:Text.AlignRight;verticalAlignment:Text.AlignVCenter;font.pixelSize:15;color:"white";text:parent.c+"%"}}}}}
SetupTextSeparator{text:"System";width:parent.width;height:su.sepHeight}
Rectangle{width:parent.width;height:68;radius:4;color:"#1E1F20"
property int up:+v("up",0)
ElevenText{x:12;y:6;font.pixelSize:16;color:"white";text:"Uptime "+Math.floor(parent.up/3600)+"h "+Math.floor(parent.up%3600/60)+"m"}
ElevenText{x:parent.width-12-width;y:6;font.pixelSize:16;property real vv:+v("volt",0);color:vv<=0?"#949495":vv<11||vv>13?"#E04040":"#44F512";text:vv>0?"Power in "+vv.toFixed(2)+" V":""}
ElevenText{x:12;y:28;width:parent.width-24;font.pixelSize:13;color:"#949495";wrapMode:Text.WordWrap
text:"Recovery: hold the first two footswitches while powering on to reflash the firmware."}}
Rectangle{width:parent.width;height:40;radius:4;color:"#1E1F20"
property string lc:v("lang","en");property bool pend:v("lang_on","en")!=lc&&v("lang","")!==""
ElevenText{visible:!parent.pend;x:12;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:16;color:"white";text:"Language"}
Rectangle{visible:parent.pend;x:6;y:4;width:parent.width-218;height:32;radius:4;color:"#EAC839"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:"black";text:"Restart"}
MouseArea{anchors.fill:parent;onClicked:Evil.reboot()}}
Repeater{model:["en","pt","es","fr"]
Rectangle{x:parent.width-206+index*51;y:4;width:47;height:32;radius:4;color:modelData==parent.lc?"#44F512":"#333333"
ElevenText{anchors.centerIn:parent;font.pixelSize:15;color:modelData==parent.parent.lc?"black":"white";text:modelData}
MouseArea{anchors.fill:parent;onClicked:cmd("lang_"+modelData)}}}}}
ElevenText{x:14;width:parent.width-28;height:28;anchors.bottom:parent.bottom;anchors.bottomMargin:6;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;font.pixelSize:24;fontSizeMode:Text.HorizontalFit;minimumPixelSize:10;regularNotMedium:true;color:"#7A7A7C";text:"%CREDITO%"}
}
'''.replace('%CREDITO%', CREDITO)

# --- Block Details: nome mostrado
NAM_RX = '.replace(/^8-Bit Crush( 2)?$/, "NAM A2 PRO$1").replace(/^Panner( 2)?$/, "Drop Starcz$1").replace(/^Smart Harm( 2)?$/, "Synth Starcz$1").replace(/^Pitch Delay( 2)?$/, "SansAmp V2$1")'
s, kind, L = src_of('/Pages/BlockDetails.qml')
s = troca(s, '"Mix" : blckEdt.moduleTypeProp.translator.string)',
          '"Mix" : blckEdt.moduleTypeProp.translator.string%s)' % NAM_RX)
s = troca(s, 'function accessAssignPage() { pageCtrl.showPage(PageDefinitions.Page_HWAssignments); }',
          'function accessAssignPage() { pageCtrl.showPage(PageDefinitions.Page_HWAssignments); }\n'
          '\tfunction nv(n,v){var d={DRIVE:[2,-12],"CRUSH GAIN":[1,12],"CRUSH COMP":[.8,12],"BIT POWER":[.24,-12],"RES SMOOTH":[.24,-12]}[n];return d?(d[0]*v+d[1]).toFixed(1):v.toUpperCase()}\n'
          '\tfunction nu(n,u){return n=="BIT POWER"||n=="RES SMOOTH"?"dB":u}\n'
          '\tfunction nl(n,v,u){var k={DRIVE:"INPUT GAIN","CRUSH GAIN":"OUTPUT GAIN",MIX:"BLEND","BIT MODE":"NAM A2","BIT POWER":"BASS",RESAMPLE:"MODEL NAM","RES SMOOTH":"TREBLE",THRESH:"GATE","CRUSH COMP":"MID",FREQ:"MID FREQ",Q:"MID Q"};return(k[n]||n)+": "+(n=="BIT MODE"?("ABE".indexOf(v)>=0?"FULL":"CG".indexOf(v)>=0?"LITE":"AUTO"):n=="RESAMPLE"?Math.round(v*1000)-3:n=="THRESH"?(v<=-59?"OFF":v-30+" "+u):v+" "+u)}\n'
          '\tproperty bool isSA: blckEdt.moduleTypeProp && blckEdt.moduleTypeProp.translator ? blckEdt.moduleTypeProp.translator.string.indexOf("Pitch Delay")==0 : false\n'
          '\tfunction sl(n,v,u,r){var d=(r-.5)*24;if(n=="LEVEL")return"LEVEL: "+(r<=.9091?(r/.9091*24-24):((r-.9091)/.0909*12)).toFixed(1)+" dB";if(n=="MIX")return"BLEND: "+v+" %";if(n=="FEEDBACK"||n=="FDBK")return"DRIVE: "+Math.round(r*100)+" %";if(n=="DETUNE")return"PRESENCE: "+Math.round(r*100)+" %";if(n=="LOW CUT"||n=="LOWCUT")return"BASS: "+((Math.log(1+24*r)/Math.log(25)-.5)*24).toFixed(1)+" dB";if(n=="WIDTH")return"MID: "+d.toFixed(1)+" dB";if(n=="HIGH CUT"||n=="HIGHCUT")return"TREBLE: "+((Math.log(1+39*r)/Math.log(40)-.5)*24).toFixed(1)+" dB";if(n=="MODE"){var i=Evil.getProperty("/Engine/Patch/"+blckEdt.moduleTypeProp.translator.string+"/Mode").translator.index;return"MODE: "+["V2 500Hz","V2 1kHz","V2 500 RAW","V2 1k RAW","V1 LATE","V1 EARLY"][i<=5?i:i==13?0:i%6]}return n+": "+v+" "+u}')
s = troca(s, 'id: loader; x: 0; y: 81; width: 570; height: 281;',
          'id: loader; x: 0; y: 81; width: 570; height: 330;')
s = troca(s, 'text: nameText.replace(" 2", "")', 'text: nameText.replace(" 2", "")%s' % NAM_RX)
s = troca(s, 'ColourPicker { id: colPick; x: 208; y:373; itemWidth: 40; itemHeight: 40\n'
             '\t\t\tprop: Evil.getProperty("/Engine/RedirCtrl/CurrentModuleColour")\n'
             '\t\t\tvisible: currentBlockIndex >= 0 && currentBlockIndex <11',
          'ColourPicker { id: colPick; x: 208; y:373; itemWidth: 40; itemHeight: 40\n'
          '\t\t\tprop: Evil.getProperty("/Engine/RedirCtrl/CurrentModuleColour")\n'
          '\t\t\tvisible: false')
telas['/Pages/BlockDetails.qml'] = s

def enxuga(t):
    """Tira espacos que a linguagem nao precisa (fora de textos entre aspas): as telas tem vaga fixa no binario."""
    BS = chr(92)
    linhas = []
    for ln in t.replace(chr(13), '').split(chr(10)):
        ln = ln.strip()
        if not ln:
            continue
        o = []
        q = ''
        i = 0
        while i < len(ln):
            c = ln[i]
            if q:
                o.append(c)
                if c == BS and i + 1 < len(ln):
                    o.append(ln[i + 1])
                    i += 1
                elif c == q:
                    q = ''
            elif c in '"' + "'":
                q = c
                o.append(c)
            elif c in ' ' + chr(9):
                prev = o[-1] if o else ''
                j = i
                while j < len(ln) and ln[j] in ' ' + chr(9):
                    j += 1
                nxt = ln[j] if j < len(ln) else ''
                if prev and nxt and prev not in '{}();,:=?|&' and nxt not in '{}();,:=?|&':
                    o.append(' ')
                i = j - 1
            else:
                o.append(c)
            i += 1
        linhas.append(''.join(o))
    return chr(10).join(linhas) + chr(10)


# --- Pedal na cadeia (ActiveStomp): nome do Drop Starcz (a arte vem da vaga do Panner)
s, kind, L = src_of('/Groups/SignalChainModuleStomps/ActiveStomp.qml')
s = troca(s, 'text: signalChainModule.moduleName.replace(" 2","\\n2")',
          'text: signalChainModule.moduleName.replace(/^Panner/,"Drop Starcz").replace(/^Smart Harm/,"Synth Starcz").replace(/^Pitch Delay/,"SansAmp V2").replace(" 2","\\n2")')
# [v10b] IR na tela principal: 1 toque liga/desliga (como o botao de pe dos pedais); 2 toques abrem o editor.
# Antes 1 toque so selecionava (o titulo alternava entre o nome do rig e o do IR).
_as = enxuga(s)
_as = troca(_as, 'transform:upperIRScale\n}\nonClicked:{\nif(signalChainModule.isDoubledSelected||(!signalChainModule.selected&&!signalChainModule.isDoubledSelected))\nmakeSureIsSelected();\nelse if(signalChainModule.selected)\nsignalChainModule.unSelectModule();}',
          'transform:upperIRScale\n}\nonClicked:isOnProp.translator.state=!isOnProp.translator.state')
# o 1o toque do toque duplo ja trocou o estado: o toque duplo desfaz a troca e abre o editor (fica como estava)
_as = troca(_as, 'onClicked:isOnProp.translator.state=!isOnProp.translator.state\nonDoubleClick:{\nmakeSureIsSelected();',
          'onClicked:isOnProp.translator.state=!isOnProp.translator.state\nonDoubleClick:{\nisOnProp.translator.state=!isOnProp.translator.state;makeSureIsSelected();')
# bytes para caber: o raio do desfoque das capas de amp e o mesmo nos dois casos
_as = troca(_as, 'radius:signalChainModule.isDoubled?2:2', 'radius:2', 2)
_as = troca(_as, 'samples:radius * 2 + 1', 'samples:radius*2+1', 6)
telas['/Groups/SignalChainModuleStomps/ActiveStomp.qml'] = _as

# --- Botao de pe e Hardware Assign: o nome do Panner aparece como Drop Starcz
DSRX = '.replace(/^Panner/,"Drop Starcz").replace(/^PANNER/,"DROP STARCZ").replace(/^smart harm/i,"Synth Starcz").replace(/^pitch delay/i,"SansAmp V2")'
s, kind, L = src_of('/Groups/FootSwitchInfoField.qml')
s = troca(s, 'text: fld.highText', 'text: fld.highText' + DSRX)
telas['/Groups/FootSwitchInfoField.qml'] = enxuga(s)
ASRX = '.replace(/^8-b.*/i,"NAM A2 PRO").replace(/^pan.*/i,"Drop Starcz").replace(/^sm.*/i,"Synth Starcz").replace(/^pit.*/i,"SansAmp V2")'
for _t in ('/Controls/ListView/FSAssignmentControl.qml', '/Controls/ListView/AssignmentControl.qml'):
    s, kind, L = src_of(_t)
    s = troca(s, 'text: moduleText', 'text: moduleText' + ASRX)
    telas[_t] = enxuga(s)

# --- O Panner e do tipo "pedal de expressao" (contorno e medidas proprios): como Drop Starcz e desenhado como pedal comum
s, kind, L = src_of('/Groups/SignalChainModuleStomps/SignalChainModule.qml')
s = troca(s, 'property int effectType: effectTypeProp && effectTypeProp.translator ? effectTypeProp.translator.index : 0',
          'property int effectType: moduleTypeName.indexOf("Panner") == 0 ? 0 : effectTypeProp && effectTypeProp.translator ? effectTypeProp.translator.index : 0')
telas['/Groups/SignalChainModuleStomps/SignalChainModule.qml'] = enxuga(s)

# --- Chave SYNC do Drop Starcz: escondida (ligada, ela troca o valor do Rate/TIGHT pelo andamento)
# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
# --- ParamOnOff (v9.2): nas telas proprias (namPro) as chaves SYNC e LEARN ficam escondidas.
# Na tela do Synth Starcz (pagina com nm), o lugar da SYNC vira o botao SENS: o toque passa MEDIA -> BAIXA -> MINIMA -> ALTA
# e grava no Key do Smart Harm (o motor le o SENS do Key; o BANCO fica sozinho no Pitch2).
s, kind, L = src_of('/Groups/ParamOnOff.qml')
for _a in ('import QtQuick.Controls 1.2' + chr(10), 'import QtQuick.Layouts 1.1' + chr(10)):
    s = troca(s, _a, '')                                    # nada desses modulos e usado aqui
s = troca(s, 'font.letterSpacing: 1.0; ', '', 3)            # espaco para o botao SENS (diferenca visual minima)
N = chr(10)
s = troca(s, 'signal tapped()',
          'property string u:name.toUpperCase()' + N +
          'property var tr:prop?prop.translator:0' + N +
          'property var sk:{if(u!="SYNC")return null;for(var p=parent;p;p=p.parent)if(p.nm)return Evil.getProperty("/Engine/Patch/Smart Harm/Key").translator;return null}' + N +
          'property bool saT:blckEdt.isSA&&u=="TAILS"' + N +
          'property bool ds:{if(blckEdt.isSA&&u=="SYNC")return 1;if(sk||u!="SYNC"&&u!="LEARN")return 0;for(var p=parent;p;p=p.parent)if(p.namPro)return 1;return 0}' + N +
          'signal tapped()')
s = troca(s, 'property int inBord: 6', 'property int inBord: 6' + N + 'opacity: ds ? 0 : 1' + N + 'enabled: !ds')
s = troca(s, 'text: frame.name', 'text: frame.sk ? "SENS" : frame.saT ? "BASS" : frame.name')
s = troca(s, 'radius: 6', 'radius: 6; visible: !frame.sk', 2)
for _k in ('0', '1'):                                         # nomes das 2 opcoes por uma propriedade so (espaco)
    s = troca(s, 'frame.prop && frame.prop.translator && frame.prop.translator.entries ? frame.prop.translator.entries[%s] : ""' % _k, 'frame.en ? frame.en[%s] : ""' % _k)
s = troca(s, 'signal tapped()', 'property var en:saT?["80Hz","40Hz"]:tr?tr.entries:0' + N + 'signal tapped()')
s = s.replace('prop && prop.translator', 'tr').replace('frame.prop.translator.state', 'tr.state')
s = troca(s, '// value select border',
          'Rectangle { visible: !!frame.sk; x: 129; y: inBord; width: 132; height: frame.height - 2*inBord; color: "#44F512"; radius: 6' + N +
          'ElevenText { anchors.centerIn: parent; font.pixelSize: 17; color: "black"; text: frame.sk ? ["MID","LOW","MIN","HIGH"][Math.min(3, frame.sk.index)] : "" }' + N +
          'MouseArea { anchors.fill: parent; onClicked: frame.sk.index = (Math.min(3, frame.sk.index) + 1) % 4 } }' + N +
          '')
s = N.join(l for l in s.split(N) if not l.strip().startswith('//'))   # comentarios do original (espaco)
telas['/Groups/ParamOnOff.qml'] = enxuga(s)

# --- Tela do Panner = Drop Starcz: os botoes do Panner com rotulos do drop (o motor le os mesmos parametros)
s, kind, L = src_of('/Pages/ModuleEditors/Panner.qml')
telas['/Pages/ModuleEditors/Panner.qml'] = """import QtQuick 2.2
import "../../Groups"
import "../../PageController"
BlockDetailsSubPage{
property bool namPro:true
function lab(n,v,u){var c=n[0],p=" %";return c=="D"?n[2]=="P"?"DROP: DOWN "+(1+Math.round(v*.11)):"LEVEL: "+(v/2500).toFixed(1)+" dB":c=="S"?"TIMBRE: "+v+p:u[0]=="%"?"TCHUG: "+Math.round(v/2+50)+p:"TIGHT: "+(v>0?Math.round(Math.log(v*10)/.047875)+p:"-")}
ParameterEdit{width:570;height:288}}
"""

# --- Tela do Smart Harm = Synth Starcz: rotulos do synth (o motor no hook le os mesmos parametros)
s, kind, L = src_of('/Pages/ModuleEditors/IntelHarmony.qml')
telas['/Pages/ModuleEditors/IntelHarmony.qml'] = """// MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
// Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
// Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
import QtQuick 2.2
import "../../Groups"
import "../../PageController"
BlockDetailsSubPage{
property bool namPro:true
property var nm:[["FUNK MOOG","ARP FUNK","PLUCK POP","LEAD 80S","NEW WAVE","GRAVE GLIDE","SAW SQUELCH","SQUARE+SUB","AUTO FILTRO","PWM","ACID 303","PAD ARCO","SUB GORDO","ONDA ANALOG"],["WOB REESE","WUB FRASE","HARDSTYLE","RAWSTYLE","TALK","YOI","GROWL","NEURO","SCREECH","WOOP","LAZER","SKRILLA","808 DROP","STUTTER"],["WIBBLER","VII WUB","FLANJET","FUTURE","APHEX","JUG","YOY","TEAR GUN","SUSTAIN","YOINK","COLOR YOINK","SQUARE","TEAR GROWL","FLG REESE"]]
function g(k){return Evil.getProperty("/Engine/Patch/Smart Harm/"+k).translator}
function i(k){return g(k).index}
function lab(n,v,u){var b=i("Pitch2"),k=b>2?(g("Pitch2").index=2):b,p=" %",f=parseFloat(v),h=function(s){return n.indexOf(s)>=0},t=h("1")
if(h("HARM"))return t?"MODE: "+nm[k][i("Pitch1")]:"BANK: "+["CLASSIC","DUBSTEP","STARCZ"][k]
if(h("DETUNE"))return(t?"FREQ: ":"RES: ")+v
if(h("DELAY")){if(t)return"DECAY/RATE: "+(v=="0"?"AUTO":v);if(v=="0")return"SUB: OFF";var q=v.replace("T","").split("/"),x=v=="BAR"?1:q[0]/q[1]*(v.indexOf("T")>0?.667:1);return"SUB: "+Math.round(100*Math.log(128*x)/4.852)+p}
if(h("VOL"))return"DIRECT: "+(f<=-59.9?"OFF":v+" dB")
if(h("GLIDE"))return"CTRL: "+Math.round(f/8)+p
if(n=="MIX")return"EFFECT: "+v+p
if(n=="SCALE"){var o=i("Scale");return"OCTAVE: "+(o?Math.round(o/.14)+p:"OFF")}
if(n=="KEY")return"SENS: "+["MID","LOW","MIN","HIGH"][Math.min(3,i("Key"))]
return n+": "+v+" "+u}
ParameterEdit{width:570;height:288}}
"""

# --- Model Selector: guarda o pedido de atalho entre os paineis
s, kind, L = src_of('/Pages/ListSelector.qml')
s = troca(s, 'id: repPanels\n', 'id: repPanels\n\t\tproperty real namJump: 0\n\t\tproperty string namItem: ""\n\t\tproperty var namCats: []\n\t\tproperty var namNext: null\n')
# namJump < 0 = aberto pelo botao NAM A2: o painel de Distortion (nivel 1) fica escondido,
# o Back da lista do NAM A2 volta direto ao menu inicial; qualquer outra escolha no menu inicial desfaz
s = troca(s, 'width: Evil.isHG04() ? repPanels.panelSizesHG4[index] : repPanels.panelSizes[index]',
          'visible: !(repPanels.namJump<0&&index==1)\n\t\t\twidth: repPanels.namJump<0&&index==1 ? 0 : '
          '(Evil.isHG04() ? repPanels.panelSizesHG4[index] : repPanels.panelSizes[index])')
s = troca(s, '\t\t\t\tpageListSelector.cppPage.goBackFrom(index);',
          '\t\t\t\tif (repPanels.namJump<0&&index==2) { repPanels.namJump=0; pageListSelector.cppPage.goBackFrom(2); '
          'pageListSelector.cppPage.goBackFrom(1) }\n\t\t\t\telse pageListSelector.cppPage.goBackFrom(index);')
s = troca(s, '\t\t\t\tpageListSelector.cppPage.itemSelected(index, itemIndex);',
          '\t\t\t\tif (index==0&&repPanels.namJump<0) repPanels.namJump=0;\n'
          '\t\t\t\tpageListSelector.cppPage.itemSelected(index, itemIndex);')
s = troca(s, '\tonVisibleChanged: {\n', '\tonVisibleChanged: {\n\t\trepPanels.namJump = 0;\n')
telas['/Pages/ListSelector.qml'] = s

# --- Model Selector: painel com o botao NAM A2 e o nome NAM A2
s, kind, L = src_of('/Controls/ListView/ListSelectorPanel.qml')
s = re.sub(r'\n\t\t\t// possibly this was for testing.*?\*/\n', '\n', s, flags=re.S)
test('C  bloco comentado de teste removido', '/*Item' not in s and 'possibly this was' not in s)
s = troca(s, '\tproperty ListSelectorPanelModel itemsModel\n', '''\tproperty ListSelectorPanelModel itemsModel
Repeater{id:pr;model:itemsModel;delegate:Item{property string n:model.name}
onCountChanged:nt.restart()}
function ix(s){for(var i=0;i<pr.count;i++)if(pr.itemAt(i)&&pr.itemAt(i).n===s)return i;return -1}
property bool namRoot:pr.count&&ix("Amp")>=0&&ix("Distortion")>=0
property var vw:itemPanel.ListView.view
function nT(){while(vw&&vw.namCats.length){var d=ix(vw.namCats.shift());if(d>=0){vw.namJump=1;itemSelected(d);return}}if(vw)vw.namJump=0}
function namGo(i,c){if(vw){vw.namItem=i;vw.namCats=c;vw.namNext=nT;nT()}}
Timer{id:nt;interval:60;onTriggered:{if(!vw||vw.namJump<=0||namRoot)return;var a=ix(vw.namItem);if(a>=0){vw.namJump=-1;itemSelected(a)}else vw.namNext()}}
Component.onCompleted:nt.restart()
''')
# [v9.4] aba STARCZ (arquivo externo /usr/Evil/Scripts/VnStarcz.qml, sem limite de bytes) no lugar dos 3 atalhos
s = troca(s, '\t\tdelegate: EvilListButton {\n\t\t\tid: btnListItem\n', '''delegate:Item{id:row;width:parent.width;property bool nh:itemPanel.namRoot&&model.name==="Amp";property bool ci:itemPanel.namRoot&&model.name==="Custom IR";visible:!ci;height:nh?ld.height+listSpacing+buttonHeight:ci?0:buttonHeight
Loader{id:ld;width:row.width;height:item?item.height:0;active:row.nh;source:"file:///usr/Evil/Scripts/VnStarcz.qml";onLoaded:{item.p=itemPanel;item.bh=buttonHeight;item.sp=listSpacing}}
EvilListButton{id:btnListItem;y:row.nh?ld.height+listSpacing:0
''')
s = troca(s, '\t\t\ttext: model.name\n', '\t\t\ttext: ({"8-Bit Crush":"NAM A2 PRO",Panner:"Drop Starcz","Smart Harm":"Synth Starcz","Pitch Delay":"SansAmp V2"}[model.name]||model.name)\n')
# fecha o Item novo do delegate: a ultima chave do EvilListButton original e seguida do fim do ListView
fim = re.search(r'\n\t\t\}\n\t\}\n\}\s*$', s)
test('C  fim do delegate/ListView/arquivo encontrado', fim is not None)
s = s[:fim.start()] + '\n\t\t}}\n\t}\n}\n'
s = enxuga(s)
# ainda nao cabe: tira o que nao e usado no MX5 (o MX5 e o aparelho "HG04"; os outros valores sao de modelos maiores)
for a_, b_ in (('import QtQuick.Controls 1.2\n', ''), ('import QtQuick.Layouts 1.1\n', ''),
               ('Evil.isHG04()?54:90', '54'), ('Evil.isHG04()?3:5', '3'),
               ('Evil.isHG04()?457 - buttonHeight - listSpacing:731 - buttonHeight - listSpacing', '457-buttonHeight-listSpacing'),
               ('Evil.isHG04()?15:21', '15'), ('Evil.isHG04()?24:37', '24'), ('Evil.isHG04()?10:16', '10')):
    s = troca(s, a_, b_)
test('C  tela do seletor: sem restos de outros modelos', 'isHG04' not in s)
for a_, b_, n_ in (
        ('vw.namCats=c;', 'vw.namCats=c.slice();', 1),
        ('onClicked:{itemPanel.back();}', 'onClicked:itemPanel.back()', 1),
        ('onClicked:{\nif(model.isEnabled)\nitemPanel.itemSelected(index);\n}', 'onClicked:if(model.isEnabled)itemPanel.itemSelected(index)', 1),
        ('onCurrentIndexChanged:{\nlistItems.positionViewAtIndex(currentIndex,ListView.Contain);\n}', 'onCurrentIndexChanged:listItems.positionViewAtIndex(currentIndex,ListView.Contain)', 1),
        ('highlight:itemPanel.currentIndex===index||btnListItem.pressed', 'highlight:itemPanel.currentIndex===index||pressed', 1),
        ('property string txtColor:btnListItem.highlight&&!btnListItem.stateHighLight\n?"black"\n:(btnListItem.stateHighLight?"#44F511":"white")',
         'property string txtColor:stateHighLight?"#44F511":highlight?"black":"white"', 1)):
    s = troca(s, a_, b_, n_)
telas['/Controls/ListView/ListSelectorPanel.qml'] = s

# --- ParameterEdit: suporta skipIdx (oculta BIT MODE no NAM A2 Pro -> grade 5x2 simetrica de 10 controles, barras 40/44 px)
s, kind, L = src_of('/Groups/ParameterEdit.qml')
s = troca(s, '\tproperty int itemsPerPage: 10\n',
          '\tproperty int itemsPerPage: 10\n\tproperty int skipIdx: -1\n'
          '\tproperty int skipCnt: skipIdx > 0 ? 1 : 0\n'
          '\tfunction ri(k) { var r = k + scrollIndex + 1 - page; return skipIdx > 0 && r >= skipIdx ? r + skipCnt : r; }\n')
s = troca(s, '\tproperty bool hasNextPage: maxItems > itemsPerPage\n',
          '\tproperty bool hasNextPage: (maxItems - skipCnt) > itemsPerPage\n')
s = troca(s, '\t\tvar offset = 1 - page;\n\t\tvar realIndex = index + scrollIndex + offset;\n',
          '\t\tvar realIndex = ri(index);\n', 2)
s = troca(s, '\t\tproperty int h1:  Evil.isHG04() ? 47 : 75; \n'
             '\t\tproperty int h2:  Evil.isHG04() ? 56 : 90; \n'
             '\t\tproperty int y1:  Evil.isHG04() ? 5 : 8; ',
          '\t\tproperty int h1:  Evil.isHG04() ? (editor.skipIdx > 0 ? 40 : 47) : 75; \n'
          '\t\tproperty int h2:  Evil.isHG04() ? (editor.skipIdx > 0 ? 44 : 56) : 90; \n'
          '\t\tproperty int y1:  Evil.isHG04() ? (editor.skipIdx > 0 ? 2 : 5) : 8; ')
s = troca(s, '\t\t\t\t\tproperty int offset: 1 - editor.page// missing one prop due to >> button at the end\n',
          '\t\t\t\t\tproperty int lIdx: editor.ri(2*index)\n'
          '\t\t\t\t\tproperty int rIdx: editor.ri(2*index+1)\n')
s = troca(s, '2*index+scrollIndex+offset+1', 'rIdx', 6)
s = troca(s, '2*index+scrollIndex+offset', 'lIdx', 6)
telas['/Groups/ParameterEdit.qml'] = s

# --- Tela do NAM A2 Pro (BitDist.qml = 8-Bit Crush):
# Topo: visor 570x50 (fonte 16 px); Centro: grade 5x2 simetrica (10 controles, barras 40/44 px, fonte 21 px, sem BIT MODE);
# Rodape (y=280 -> alinhado em y=371, h=50 com DELETE e CANCEL): botoes MODE: FULL/LITE/AUTO e EQ: POST/PRE (199x50 px).
s, kind, L = src_of('/Pages/ModuleEditors/BitDist.qml')
telas['/Pages/ModuleEditors/BitDist.qml'] = """import QtQuick 2.2
import "../../Groups"
import "../../PageController"
BlockDetailsSubPage {
property bool namPro: true
property int cnt: 0
function rd() { st.text = Evil.getTextFromFile("/tmp/mx5_nam.txt") || "NAM"; var c = parseInt(Evil.getTextFromFile("/tmp/mx5_nam_cnt") || "0"); if (c > 0) cnt = c }
Component.onCompleted: rd()
function lab(n, v, u) { return blckEdt.nl(n, v, u) }
property var md: Evil.getProperty("/Engine/Patch/8-Bit Crush/Mode").translator
property int m: md.index
Rectangle { width: 570; height: 50; radius: 4; color: "#222"
Text { id: st; anchors.centerIn: parent; width: 556; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; font.pixelSize: 16; color: "#7f8"
Timer { interval: 700; running: visible; repeat: true; onTriggered: rd() } } }
ParameterEdit { y: 54; width: 570; height: 222; itemsPerPage: 10; skipIdx: 4 }
Row { y: 280; spacing: 8
Rectangle { width: 199; height: 50; radius: 4; color: "#3B3B3D"
Text { anchors.centerIn: parent; text: "MODE: " + (m % 4 == 3 ? "LITE" : m % 4 == 0 ? "AUTO" : "FULL"); font.pixelSize: 21; color: "#fff" }
MouseArea { anchors.fill: parent; onClicked: md.index = (m & 4) | (m % 4 == 3 ? 0 : m % 4 == 0 ? 1 : 3) } }
Rectangle { width: 199; height: 50; radius: 4; property bool on: m > 3; color: on ? "#FCD73F" : "#3B3B3D"
Text { anchors.centerIn: parent; text: parent.on ? "EQ: PRE" : "EQ: POST"; font.pixelSize: 21; color: parent.on ? "#000" : "#fff" }
MouseArea { anchors.fill: parent; onClicked: md.index = (m == 2 ? 1 : m) ^ 4 } }
}
}
"""
telas['/Pages/ModuleEditors/BitDist.qml'] = enxuga(telas['/Pages/ModuleEditors/BitDist.qml'])
# rotulos do NAM A2 Pro: so quando a tela-mae tem namPro (procura subindo pelos pais)
# v9.2h4: MODEL NAM adaptativo (0..N-1 com 1 passo/clique, trava segura ao interagir, barra verde proporcional 0..100%)
s, kind, L = src_of('/Controls/Slider/ParamFader.qml')
T6 = '\t' * 6
s = troca(s, 'import QtQuick.Controls 1.2\n', '')
s = troca(s, 'import QtQuick.Layouts 1.1\n', '')
s = troca(s, '\tproperty int inBord: 6\n', '\tproperty int inBord: height < 44 ? 4 : 6\n')
s = troca(s, 'border.width: 4;', 'border.width: fad.height < 44 ? 3 : 4;')
s = troca(s, 'font.pixelSize: fad.isPageButton ? 38 : (active ? 23 : 18);',
          'font.pixelSize: fad.isPageButton ? 38 : (active ? (fad.height < 44 ? 21 : 23) : 18);')
s = troca(s, '\tproperty bool lastof2pages: false\n',
          '\tproperty bool lastof2pages: false\n\tproperty var pg: { for (var p = parent; p; p = p.parent) if (p.namPro) return p; return null }\n'
          '\tproperty real rv: prop && prop.translator ? prop.translator.value : 0\n'
          '\tonRvChanged: if (pg && pg.cnt > 0 && (selected || valueSelected) && name.toUpperCase() == "RESAMPLE") { var hi = (pg.cnt + 2) / 1000.0; if (rv > hi + 0.0004) prop.translator.value = hi; else if (rv < 0.0026) prop.translator.value = 0.003 }\n')
s = troca(s, '\tproperty real value: isPageButton ? 0.0 : (prop && prop.translator ? prop.translator.value : 0)',
          '\tproperty real value: isPageButton ? 0.0 : pg && pg.cnt > 1 && name.toUpperCase() == "RESAMPLE" ? Math.max(0, Math.min(1, (rv - 0.003) / ((pg.cnt - 1) / 1000.0))) : rv')
s = troca(s, T6 + '  else fad.name.toUpperCase() + ": " + fad.valuestring.toUpperCase() + " " + fad.unitString',
          T6 + '  else if (fad.pg) fad.pg.lab(fad.u, blckEdt.nv(fad.u, fad.valuestring), blckEdt.nu(fad.u, fad.unitString))\n'
          + T6 + '  else if (blckEdt.isSA) blckEdt.sl(fad.u, fad.valuestring, fad.unitString, fad.rv)\n'
          + T6 + '  else fad.u + ": " + fad.valuestring.toUpperCase() + " " + fad.unitString')
s = troca(s, '\tonRvChanged: if (pg && pg.cnt > 0 && (selected || valueSelected) && name.toUpperCase() == "RESAMPLE")',
          '\tonRvChanged: if (pg && pg.cnt > 0 && (selected || valueSelected) && u == "RESAMPLE")') if False else s
s = s.replace('name.toUpperCase() == "RESAMPLE"', 'u == "RESAMPLE"').replace('fad.name.toUpperCase() + ": -EXPR PEDAL-"', 'fad.u + ": -EXPR PEDAL-"')
s = troca(s, 'property string name:', 'property string u:name.toUpperCase()\n\tproperty string name:')
s = '\n'.join(l for l in s.split('\n') if not l.strip().startswith('//'))
telas['/Controls/Slider/ParamFader.qml'] = enxuga(s)

from bddi_ui import apply as apply_bddi_ui
apply_bddi_ui(telas, src_of)
# [v9.5] Hardware Assign com os nomes do mod (tabela externa vnnomes.js)
from nomes_assign_v95 import apply as apply_nomes_assign
apply_nomes_assign(telas, test)

os.makedirs(os.path.join(outdir, "telas"), exist_ok=True)
for caminho, novo in telas.items():
    open(os.path.join(outdir, "telas", caminho.strip("/").replace("/", "__")), "w", encoding="utf-8", newline="").write(novo)
    p = porcaminho[caminho]
    kind, d, L = res[p]
    old = d.decode('utf-8').replace('\r\n', '\n')
    test('C1 %s: chaves balanceadas' % caminho, novo.count('{') - novo.count('}') == old.count('{') - old.count('}'))
    nb = novo.encode('utf-8')
    if kind == 'raw':
        for f in (lambda x: x, v7lib.squeeze, lambda x: v7lib.squeeze(x, comentarios=True)):
            nb = f(nb)
            if len(nb) <= L:
                break
        test('C2 %s (texto puro) cabe' % caminho, len(nb) <= L, '%d / %d bytes' % (len(nb), L))
        B[p + 4:p + 4 + L] = nb + b' ' * (L - len(nb))
        test('C3 %s relido igual' % caminho, bytes(B[p + 4:p + 4 + L]).rstrip(b' ') == nb.rstrip(b' ') and struct.unpack_from('>I', B, p)[0] == L)
    else:
        for f in (lambda x: x, v7lib.squeeze, lambda x: v7lib.squeeze(x, comentarios=True)):
            nb = f(nb); z = zlib.compress(nb, 9)
            if len(z) + 4 <= L:
                break
        test('C2 %s (zlib) cabe' % caminho, len(z) + 4 <= L, '%d / %d bytes' % (len(z) + 4, L))
        struct.pack_into('>I', B, p, len(z) + 4)
        struct.pack_into('>I', B, p + 4, len(nb))
        B[p + 8:p + 8 + len(z)] = z
        B[p + 8 + len(z):p + 4 + L] = b'\x00' * (L - 4 - len(z))
        test('C3 %s descomprime de volta' % caminho, zlib.decompress(bytes(B[p + 8:p + 8 + len(z)])) == nb)

# telas pre-compiladas: desliga as alteradas
regs = {}
for m in re.finditer(rb'\xff\xff\xff\xff(....)(....)\x10\x00\x00\x00/\x00', evil, re.S):
    n = struct.unpack('<I', m.group(1))[0]
    s_ = evil[m.start() + 16:m.start() + 16 + 2 * n].decode('utf-16-le', 'replace')
    if s_.endswith(('.qml', '.js')):
        regs.setdefault(s_, []).append(m.start() + 16)
for caminho in telas:
    if caminho.endswith('/ActiveStomp.qml') and caminho not in regs:
        test('C4 ActiveStomp: pre-compilado ja desligado na base', len(regs.get(caminho.replace('/ActiveStomp', '/XctiveStomp'), [])) == 1)
        continue
    test('C4 %s registrado 1x como pre-compilado' % caminho, len(regs.get(caminho, [])) == 1)
    o = regs[caminho][0]
    test('C4 %s comeca com /' % caminho, B[o:o + 2] == b'/\x00')
    B[o:o + 2] = '#'.encode('utf-16-le')

# NAM A2 Pro: slot 8 (process) da vtable do BitDist -> trampolim; Anxiety OD volta ao original
DESVIO = [(0x17ee460 + 32, 0x3046cf4, 0x302ed0),   # Anxiety OD: process() original de volta
          (0x17ee3e4 + 32, 0x30a010, 0x3046cf4),   # 8-Bit Crush (BitDist): trampolim do NAM
          (0x3046d0c, 0x302ed0, 0x30a010),         # plano B do trampolim: process() original do BitDist
          # [v9.5] ligacao automatica do pedal de expressao: o Panner (tipos 123/124 = Drop Starcz) nao vai mais
          # para o caso "L/R Pan" (bls -> nop) e segue como pedal comum, sem ligacao. Whammy, Wah, Volume e
          # Time Warp continuam como na fabrica. Ligado ao pedal, o TCHUG obedece so ao pedal (toque ignorado).
          (0x3c0c2c, 0x9a0000a5, 0xe1a00000)]
for va, velho, novo in DESVIO:
    o_ = va - 0x8000
    test('E1 palavra em 0x%x era 0x%x' % (va, velho), struct.unpack_from('<I', B, o_)[0] == velho)
    struct.pack_into('<I', B, o_, novo)
DESVIO_OFF = {va - 0x8000 + k for va, _, _ in DESVIO for k in range(4)}
newevil = bytes(B)
e = evil
shoff, = struct.unpack_from('<I', e, 32); shentsize, shnum, shstrndx = struct.unpack_from('<HHH', e, 46)
secs = [struct.unpack_from('<10I', e, shoff + i * shentsize) for i in range(shnum)]
strtab = secs[shstrndx][4]
secname = lambda s: e[strtab + s[0]:e.index(b'\x00', strtab + s[0])].decode()
rod = [s for s in secs if secname(s) == '.rodata'][0]
difs = [i for i in range(0, len(evil)) if newevil[i] != evil[i] and i not in DESVIO_OFF]
test('T4 Evil com o mesmo tamanho; todas as mudancas dentro de .rodata (codigo, NAM e cabecalhos intactos)',
     len(newevil) == len(evil) and rod[4] <= min(difs) and max(difs) < rod[4] + rod[5],
     '%d bytes alterados entre %x e %x' % (len(difs), min(difs), max(difs)))
test('T5 desvio do NAM + ligacao do Panner: so as 4 palavras previstas fora do .rodata', all(newevil[o_:o_ + 4] != evil[o_:o_ + 4] for o_ in {x & ~3 for x in DESVIO_OFF}))

# ================= idiomas PT-BR / ES / FR: Evil traduzido (traducoes_v92.py) como patch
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

BDDI_FILES = {'BddiV2.qml': 'tela_bddi.qml', 'bddi_cores.js': 'bddi_cores.js', 'bddi_presets.sql': 'bddi_presets.sql', 'bddi_v3c_presets.sql': 'bddi_v3c_presets.sql', 'b7000vx_presets.sql': 'b7000vx_presets.sql', 'VnPanel.qml': 'telas_veneno/VnPanel.qml', 'VnNam.qml': 'telas_veneno/VnNam.qml', 'VnDrop.qml': 'telas_veneno/VnDrop.qml', 'VnSynth.qml': 'telas_veneno/VnSynth.qml', 'VnBDist.qml': 'telas_veneno/VnBDist.qml', 'VnStarcz.qml': 'telas_veneno/VnStarcz.qml', 'vnnomes.js': 'telas_veneno/vnnomes.js', 'VnBigMuff.qml': 'telas_veneno/VnBigMuff.qml', 'gate60.sql': 'gate60.sql'}
if SO_EVIL:
    os.makedirs(outdir, exist_ok=True)
    script_dir = os.path.join(outdir, 'usr', 'Evil', 'Scripts')
    os.makedirs(script_dir, exist_ok=True)
    for name, source in BDDI_FILES.items():
        shutil.copyfile(os.path.join(_aq, source), os.path.join(script_dir, name))
    shutil.copyfile(namsync_sh, os.path.join(script_dir, 'nam-sync.sh'))
    for _c in LINGUAS:
        open(os.path.join(outdir, 'Evil_v92_%s' % _c), 'wb').write(lang[_c][0])
    open(os.path.join(outdir, 'Evil_v92'), 'wb').write(newevil)
    print('Evil de teste: %s  sha1 %s' % (os.path.join(outdir, 'Evil_v92'), sha1(newevil)))
    raise SystemExit(0)

# ================= D) rootfs, FIT (rootfs + splash), pacote
def index(img):
    f = ext4.Ext4(img); f.check(); out = {}
    def walk(n, path):
        for name, i, ft in f.listdir(n):
            if name in ('.', '..', 'lost+found'):
                continue
            mode, data = f.read(i)
            if mode & 0xF000 == 0x4000:
                out[path + '/' + name + '/'] = (mode, 0, ''); walk(i, path + '/' + name)
            else:
                out[path + '/' + name] = (mode, len(data), sha1(data))
    walk(2, ''); return out


def grava_no_lugar(fs, path, new):
    ino = fs.inode(fs.lookup(path))
    test('D1 arquivo do mesmo tamanho', fs._size(ino) == len(new))
    runs, _meta = fs._data_runs(ino)
    coberto = bytearray(len(new))
    for lblk, pblk, ln in sorted(runs):
        chunk = new[lblk * fs.bs:(lblk + ln) * fs.bs]
        fs.d[pblk * fs.bs:pblk * fs.bs + len(chunk)] = chunk
        coberto[lblk * fs.bs:lblk * fs.bs + len(chunk)] = b'\x01' * len(chunk)
    test('D1 o arquivo inteiro esta coberto por blocos', coberto.find(0) < 0)


ibase = index(rootfs)
fs = ext4.Ext4(bytearray(rootfs))
grava_no_lugar(fs, PE, newevil)
PH, PN, PU = '/usr/Evil/libnam_hook.so', '/usr/Evil/Scripts/nam-sync.sh', '/usr/Evil/Scripts/usb-otg-audio-start.sh'
hook_new, ns_new = rd(hook_so), rd(namsync_sh)
test('D0 nam-sync.sh com quebras de linha LF (CR quebra o sh do aparelho)', b'\r' not in ns_new)
# v9.2c: remove midi.mx5bridge de dentro do usb-otg-audio-start.sh (evita tempestade de 155k IRQs/s e resets alt=1->0; Bridge volta sozinha ao desligar USB Audio)
usb_md, usb_old = fs.read(fs.lookup(PU))
usb_new = re.sub(rb'[ \t]*### MX5 Bridge:[^\n]*\n(?:[^\n]*\n){1,8}?[ \t]*### Enable the gadget:', b'    ### Enable the gadget:', usb_old)
test('D0b usb-otg-audio-start.sh sem midi.mx5bridge, com uac2_az01 e LF puro',
     usb_new != usb_old and b'midi.mx5bridge' not in usb_new and b'uac2_az01.otg0' in usb_new and b'\r' not in usb_new)
# [v10b] SIM automatico no "O MX5 nao foi desligado direito. Restaurar o ultimo estado?" (timer na Bridge, 60 s)
PB = '/usr/Evil/Assignments/f_midi_Device.qml'
_anc = b'\tComponent.onCompleted: { logStatus(bridgeVersion + " geladen"); }\n'
_bmd, b_old = fs.read(fs.lookup(PB))
_auto = rd(os.path.join(_aq, 'auto_sim.qml.part'))
b_new = b_old.replace(_anc, _auto + b'\n' + _anc)
test('D0c Bridge com SIM automatico (so ASCII: com acento a Bridge nao carrega) e LF puro',
     b_old.count(_anc) == 1 and b'autoSim' not in b_old and b'autoSimTimer' in b_new and max(b_new) < 128 and b'\r' not in b_new)
for pth, dat in ((PH, hook_new), (PN, ns_new), (PU, usb_new), (PB, b_new)):
    md_, _ = fs.read(fs.lookup(pth))
    fs.write_file(pth, dat, md_)
LPA = '/usr/Evil/Scripts/mx5-aplica'
LNOVOS = {LPA: aplica_bin}
for name, source in BDDI_FILES.items():
    LNOVOS['/usr/Evil/Scripts/' + name] = rd(os.path.join(_aq, source))
for _c in LINGUAS:
    LNOVOS['/usr/Evil/Scripts/mx5-lang-%s.patch' % _c] = lang[_c][1]
    LNOVOS['/usr/Evil/Scripts/mx5-lang-%s.sha1' % _c] = sha1(lang[_c][0]).encode()
# [v9.6] manual/FAQ do mod (EN/PT, .txt e .html): vai em /usr/Evil/Scripts e o nam-sync (boot) copia para a raiz do drive
_man = os.path.join(_aq, 'manual')
MANUAIS = sorted(f_ for f_ in os.listdir(_man) if f_.startswith('MX5_VENENO_MANUAL_')) if os.path.isdir(_man) else []
test('M1 manual/FAQ presente em EN e PT, .txt e .html, citando a versao %s' % VERSAO,
     all(any(f_ == 'MX5_VENENO_MANUAL_%s.%s' % (l_, e_) for f_ in MANUAIS) for l_ in ('EN', 'PT') for e_ in ('txt', 'html'))
     and all(VERSAO.encode() in rd(os.path.join(_man, f_)) for f_ in MANUAIS), ', '.join(MANUAIS))
for f_ in MANUAIS:
    LNOVOS['/usr/Evil/Scripts/' + f_] = rd(os.path.join(_man, f_))
# [v9.6] impressao digital com creditos (/usr/Evil/mx5mod.json) para editores reconhecerem o firmware
import datetime, impressao_digital
_conf = {PE: newevil, PH: hook_new, PN: ns_new, PU: usb_new, PB: b_new}
_conf.update(LNOVOS)
mx5mod = impressao_digital.monta(VERSAO, rd(os.path.join(_aq, 'telas_veneno', 'vnnomes.js')), _conf,
                                 {c_: lang[c_][0] for c_ in LINGUAS}, datetime.date.today().isoformat())
_j = json.loads(mx5mod.decode('utf-8'))
test('I1 mx5mod.json: versao, autor, creditos e pedais do mod', _j['versao'] == VERSAO and 'JOHNSTARCZ' in _j['autor']
     and len(_j['creditos']) >= 5 and _j['pedais'].get('Panner', {}).get('nome') == 'Drop Starcz'
     and _j['sha1'][PH] == sha1(hook_new) and b'\r' not in mx5mod, '%d bytes' % len(mx5mod))
LNOVOS[impressao_digital.CAMINHO] = mx5mod
for pth, dat in LNOVOS.items():
    fs.write_file(pth, dat, 0o100755 if pth == LPA else 0o100644)
new_rootfs = fs.finish()
chk = ext4.Ext4(new_rootfs); chk.check()
m1, g1 = chk.read(chk.lookup(PE))
test('D2 Evil relido do sistema de arquivos: conteudo e permissao conferem', g1 == newevil and m1 == evil_mode, oct(m1))
inew = index(new_rootfs)
dd = sorted(k for k in set(inew) | set(ibase) if inew.get(k) != ibase.get(k))
test('D3 entre %d arquivos, so mudaram Evil, libnam_hook.so, nam-sync.sh e usb-otg-audio-start.sh, mais os novos dos idiomas' % len(inew),
     dd == sorted([PE, PH, PN, PU, PB] + list(LNOVOS)) and len(inew) == len(ibase) + len(LNOVOS), str(dd))
test('D3 arquivos dos idiomas relidos iguais', all(chk.cat(k_) == v_ for k_, v_ in LNOVOS.items()))
test('D3 hook, nam-sync, usb-otg-audio-start e Bridge relidos iguais', chk.cat(PH) == hook_new and chk.cat(PN) == ns_new and chk.cat(PU) == usb_new and chk.cat(PB) == b_new)
test('D4 tamanho da particao inalterado', len(new_rootfs) == len(rootfs))
xz = xzblocks.compress(new_rootfs)
test('D5 xz descomprime de volta para o rootfs exato', lzma.decompress(xz) == new_rootfs, '%d bytes' % len(xz))

# abertura
sx = rd(splash_xz)
sraw = lzma.decompress(sx)
old_s = lzma.decompress(fitpatch.extract(raw, 'splash'))
test('D6 abertura nova: mesmo tamanho cru da original (480x800 BGRA), alfa 255',
     len(sraw) == len(old_s) == 480 * 800 * 4 and all(sraw[i] == 255 for i in range(3, len(sraw), 4)))
test('D6 abertura nova: xz com CRC64 e dicionario de 4 MiB (igual a original)',
     sx[:6] == b'\xfd7zXZ\x00' and sx[7] == 4 and lzma.LZMADecompressor(memlimit=8 << 20).decompress(sx) == sraw)
img = fitpatch.replace_image(raw, 'rootfs', xz)
img = fitpatch.replace_image(img, 'splash', sx)
_, props = fitpatch.parse(img)
nodes = sorted({p[0] for p in props if p[0].startswith('/images/') and p[0].count('/') == 2})
test('D7 FIT final valido (hashes); 3 imagens; recoverysplash = original; splash = nova; rootfs = novo',
     fitpatch.verify(img) and nodes == ['/images/recoverysplash', '/images/rootfs', '/images/splash'] and
     fitpatch.extract(img, 'recoverysplash') == fitpatch.extract(raw_s, 'recoverysplash') and
     fitpatch.extract(img, 'splash') == sx and lzma.decompress(fitpatch.extract(img, 'rootfs')) == new_rootfs)
# o Update.img fica menor que o da v6: as sobras das imagens (restos da arte antiga, que nao comprimem)
# agora sao zeros. Mesmo compressor (xzblocks) da v6.1/v6.2, ja gravadas no aparelho.
zeros_arte = sum(struct.unpack_from('>I', evil, mapa[k][0])[0] - struct.unpack_from('>I', newevil, mapa[k][0])[0] for k in imgs)
test('D8 Update.img entre 70%% e 102%% da v6 (sobras de arte zeradas: %.1f MB)' % (zeros_arte / 1e6),
     0.70 * len(raw) < len(img) < 1.02 * len(raw), '%d x %d bytes' % (len(img), len(raw)))

inst = os.path.join(outdir, '1_INSTALAR_MX5_VENENO_' + VERSAO)
rest = os.path.join(outdir, '2_RESTAURAR_ORIGINAL_2.7')
volta = os.path.join(outdir, '3_VOLTAR_v6')
shutil.copytree(os.path.join(v6dir, '2_RESTAURAR_ORIGINAL_2.7'), rest, dirs_exist_ok=True)
shutil.copytree(os.path.join(v6dir, '1_INSTALAR_NAM_A2_v6'), volta, dirs_exist_ok=True)
os.makedirs(inst, exist_ok=True)
for name in ('FirmwareUpdater.exe', 'libusb-1.0.dll', 'Background.png'):
    shutil.copyfile(os.path.join(rest, name), os.path.join(inst, name))
_bgi = os.path.join(os.path.dirname(os.path.abspath(splash_xz)), 'Background_instalador.png')   # ao lado do splash (a pasta de arte so tem os PNG do firmware)
if os.path.exists(_bgi):
    _im = Image.open(_bgi)
    test('F1 arte do instalador 660x475', _im.size == (660, 475), str(_im.size))
    shutil.copyfile(_bgi, os.path.join(inst, 'Background.png'))
cfg = json.loads(open(os.path.join(v6dir, '1_INSTALAR_NAM_A2_v6', 'Config.json'), encoding='utf-8-sig').read())
cfg['config']['appName'] = 'HeadRush MX5 v2.7 + MX5 VENENO ' + VERSAO + ' (especial para baixo: NAM A2 PRO, BD DI V3, B Dist 7000 vX, Bass Big Muffin, Drop Starcz, Synth Starcz, IR STARCZ) by @JOHNSTARCZ + MX5Bridge 0.7 (mod nao oficial)'
cfg['config']['startButtonText'] = 'Instalar MX5 VENENO ' + VERSAO
open(os.path.join(inst, 'Config.json'), 'w', encoding='utf-8', newline='\n').write(json.dumps(cfg, indent=4, ensure_ascii=False) + '\n')
open(os.path.join(inst, 'Update.img'), 'wb').write(img)
back = rd(os.path.join(inst, 'Update.img'))
bfs = ext4.Ext4(lzma.decompress(fitpatch.extract(back, 'rootfs')))
test('D9 Update.img gravado e relido do disco: identico; o Evil dentro dele confere', back == img and bfs.cat(PE) == newevil, sha1(back))
test('D10 pacote de restauracao com o SHA1 oficial; pacote de volta = v6',
     sha1(rd(os.path.join(rest, 'Update.img'))) == OFFICIAL_SHA1 and sha1(rd(os.path.join(volta, 'Update.img'))) == V6_SHA1)
os.makedirs(os.path.join(outdir, 'fontes'), exist_ok=True)
for f in ('build_v92.py', 'gen_build_v92.py', 'tela_synth.qml', 'tela_bddi.qml', 'bddi_cores.js', 'bddi_ui.py', 'nomes_assign_v95.py', 'impressao_digital.py', 'bddi_presets.sql', 'bddi_v3c_presets.sql', 'b7000vx_presets.sql', 'pagina4.qml', 'traduz_evil.py', 'traducoes_v92.py', 'traducao_pt_v92.txt', 'traducao_es_v92.txt', 'traducao_fr_v92.txt', 'AVISO_IA.md', 'paramonoff_v92.py', 'bloco_tela_v8.py', 'nam-sync.sh', 'v7lib.py', 'qrc.py'):
    shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), f), os.path.join(outdir, 'fontes', f))
open(os.path.join(outdir, 'TESTES_FIRMWARE.txt'), 'w', encoding='utf-8').write(
    '\n'.join('[%s] %s %s' % ('OK' if ok else 'FALHA', n, dt) for n, ok, dt in results) +
    '\n\n' + '\n'.join(log) + '\n\nSHA1 Update.img: %s\nSHA1 /usr/Evil/Evil: %s\n' % (sha1(img), sha1(newevil)))
print('\n%d testes OK. SHA1 final: %s  %d bytes' % (len(results), sha1(img), len(img)))
