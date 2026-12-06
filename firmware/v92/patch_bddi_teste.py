# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""Cria um delta de interface para o Evil da build SansAmp, destinado ao bind mount."""

import argparse
import hashlib
from pathlib import Path
import re
import struct
import zlib


BASE_SHA1 = "f03a92896609c3627a60a27d1e3edc4d6810c548"
QML_OFFSET = 0x187F4D2
QML_CAPACITY = 4672
ART_OFFSET = 0x1E07E1C
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def check_png(png):
    if not png.startswith(PNG_SIGNATURE):
        raise ValueError("Arte sem assinatura PNG")
    offset = len(PNG_SIGNATURE)
    while offset < len(png):
        size, kind = struct.unpack_from(">I4s", png, offset)
        crc = struct.unpack_from(">I", png, offset + 8 + size)[0]
        if crc != zlib.crc32(png[offset + 4:offset + 8 + size]):
            raise ValueError("CRC incorreto na arte")
        offset += 12 + size
        if kind == b"IEND" and offset == len(png):
            return
    raise ValueError("Arte PNG incompleta")


def make_delta(evil, art, remote_layout):
    if hashlib.sha1(evil).hexdigest() != BASE_SHA1:
        raise ValueError("Evil de origem diferente da build SansAmp testada")
    if not re.fullmatch(r"/media/az01-internal/teste_v92/bddi_[a-z0-9_]+/controls\.qml", remote_layout):
        raise ValueError("Caminho do layout fora do diretorio de teste")

    length = struct.unpack_from(">I", evil, QML_OFFSET)[0]
    qml = zlib.decompress(evil[QML_OFFSET + 8:QML_OFFSET + 4 + length])
    old = b'blckEdt.visible ? curModuleUIFile.translator.string + ".qml" : ""'
    uri = ('"file://' + remote_layout + '"').encode("ascii")
    new = b'blckEdt.visible ? (blckEdt.isSA ? ' + uri + b' : curModuleUIFile.translator.string + ".qml") : ""'
    if qml.count(old) != 1:
        raise ValueError("Loader de BlockDetails diferente do esperado")
    qml = qml.replace(old, new)
    compressed = struct.pack(">I", len(qml)) + zlib.compress(qml, 9)
    if len(compressed) > QML_CAPACITY:
        raise ValueError("BlockDetails ultrapassou o slot QML")
    if zlib.decompress(compressed[4:]) != qml:
        raise ValueError("Falha de releitura de BlockDetails")

    check_png(art)
    art_capacity = struct.unpack_from(">I", evil, ART_OFFSET)[0]
    if len(art) > art_capacity or art[16:24] != evil[ART_OFFSET + 20:ART_OFFSET + 28]:
        raise ValueError("Arte com dimensoes ou tamanho incompativeis com o slot")
    regions = ((QML_OFFSET, QML_CAPACITY, compressed), (ART_OFFSET, art_capacity, art))
    patched = bytearray(evil)
    delta = bytearray()
    for offset, capacity, payload in regions:
        slot = struct.pack(">I", len(payload)) + payload.ljust(capacity, b"\0")
        delta.extend(struct.pack("<II", offset, len(slot)))
        delta.extend(slot)
        patched[offset:offset + len(slot)] = slot
    print(f"BlockDetails {len(compressed)}/{QML_CAPACITY}, arte {len(art)}/{art_capacity}")
    return delta, hashlib.sha1(patched).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evil", type=Path)
    parser.add_argument("art", type=Path)
    parser.add_argument("remote_layout")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    delta, sha1 = make_delta(args.evil.read_bytes(), args.art.read_bytes(), args.remote_layout)
    args.output.write_bytes(delta)
    print(f"Evil de teste SHA1 {sha1}")


if __name__ == "__main__":
    main()
