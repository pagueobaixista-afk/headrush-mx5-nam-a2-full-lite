# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""Impressao digital do firmware: /usr/Evil/mx5mod.json dentro do rootfs.

Diz a qualquer editor (MX-Edit Starcz e outros) qual mod esta gravado, a versao, os creditos e
o que cada pedal de fabrica reaproveitado virou (nome e controles, tirados do vnnomes.js, que e a
mesma tabela usada nas telas da MX5). Sem este arquivo = firmware original ou versao anterior a v9.6
(o editor cai na tabela de SHA1 conhecidos).

O arquivo e so leitura para o aparelho: nada no Evil, no motor ou no nam-sync depende dele.
"""
import hashlib, json, re

CAMINHO = '/usr/Evil/mx5mod.json'
FORMATO = 'mx5mod/1'

AUTOR = '@JOHNSTARCZ (Starcz)'
AVISO = {
    'pt': 'Mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Estude, aprenda e se inspire com credito ao autor; '
          'nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo.',
    'en': 'Unofficial community mod by @JOHNSTARCZ (Starcz), 2026. Study and build on the ideas with credit; do not copy '
          'this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.',
}
# mesma lista do README ("Sources and credits")
CREDITOS = [
    {'nome': 'MX5 VENENO / MX5 NAM A2', 'autor': AUTOR, 'papel': 'mod, motor, pedais Starcz, telas e arte'},
    {'nome': 'headrush-nam-mod', 'autor': 'lolgab', 'licenca': 'GPLv3', 'url': 'https://github.com/lolgab/headrush-nam-mod'},
    {'nome': 'tone-3000/embedded 2.0.0 (A2 Lite/Full)', 'autor': 'TONE3000', 'licenca': 'MIT', 'url': 'https://github.com/tone-3000/embedded'},
    {'nome': 'NeuralAmpModelerCore', 'autor': 'Steven Atkinson', 'licenca': 'MIT', 'url': 'https://github.com/sdatkinson/NeuralAmpModelerCore'},
    {'nome': 'FFTConvolver', 'autor': 'HiFi-LoFi', 'licenca': 'MIT', 'url': 'https://github.com/HiFi-LoFi/FFTConvolver'},
    {'nome': 'MX5 Bridge 0.7 e MX-Edit', 'autor': 'TicT4x', 'licenca': 'MIT'},
    {'nome': 'Forge-Patch', 'autor': 'SiulGalvan', 'licenca': 'GPLv3', 'url': 'https://github.com/SiulGalvan/Forge-Patch'},
    {'nome': 'GIGBOARD_NAM_AMP_PNG', 'autor': 'iosumurillo', 'licenca': 'GPLv3', 'url': 'https://github.com/iosumurillo/GIGBOARD_NAM_AMP_PNG'},
    {'nome': 'Eigen, nlohmann/json, toolchains Bootlin', 'papel': 'dependencias do NAM'},
]


def _sha1(b):
    return hashlib.sha1(b).hexdigest()


def tabela_vnnomes(js):
    """M (pedal -> nome do mod) e P (pedal -> {controle -> rotulo}) do vnnomes.js."""
    txt = js.decode('utf-8')
    out = []
    for var in ('M', 'P'):
        m = re.search(r'var %s = (\{.*?\});' % var, txt, re.S)
        if not m:
            raise ValueError('vnnomes.js sem "var %s = {...};"' % var)
        out.append(json.loads(m.group(1)))
    return out


def monta(versao, vnnomes_js, arquivos, idiomas, data):
    """arquivos = {caminho no aparelho: bytes} (conferencia por SHA1); idiomas = {codigo: bytes do Evil traduzido}.
    Devolve os bytes do JSON (UTF-8, LF, termina em LF)."""
    M, P = tabela_vnnomes(vnnomes_js)
    pedais = {}
    for nativo in sorted(set(M) | set(P)):
        d = {'nome': M.get(nativo, nativo)}
        if nativo in P:
            d['controles'] = P[nativo]
        pedais[nativo] = d
    doc = {
        'formato': FORMATO,
        'mod': 'MX5 VENENO',
        'versao': versao,
        'autor': AUTOR,
        'aviso': AVISO,
        'creditos': CREDITOS,
        'aparelho': 'HeadRush MX5',
        'base': {'firmware_oficial': '2.7', 'bridge': 'MX5 Bridge 0.7'},
        'montado_em': data,
        'motor': {
            'arquivo': '/usr/Evil/libnam_hook.so',
            'conferir_carregado': 'libnam_hook em /proc/<pid do Evil>/maps',
            'desligado_pelo_vigia_se': '/media/az01-internal/Evil/mx5bridge/nam-aus com conteudo',
        },
        'pedais': pedais,
        # [v9.6] deslocamento que o motor aplica ao valor guardado do gate do NAM (tela e editor mostram ja descontado)
        'ajustes': {'gate_nam_db': -30},
        'idiomas': ['en'] + sorted(idiomas),
        'sha1': dict(sorted((k, _sha1(v)) for k, v in arquivos.items())),
        'sha1_evil_idioma': {c: _sha1(v) for c, v in sorted(idiomas.items())},
        'observacao': 'sha1 do /usr/Evil/Evil vale para a arte Starcz; com arte de fabrica ou idioma ativo o Evil muda. '
                      'Para identificar o mod use este arquivo e o sha1 do motor.',
    }
    return (json.dumps(doc, indent=1, ensure_ascii=False) + '\n').encode('utf-8')
