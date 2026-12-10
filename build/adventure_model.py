"""Reconstruct the normal and mirrored Adventure actor and its table 29 textures."""
from pathlib import Path
import struct
import subprocess
import tempfile

FIRST = 255
COUNT = 23
STOCK_TEXTURES = (0x0130, 0x0E64, 0x0E83, 0x0E8E, 0x0E91,
                  0x0EB8, 0x1367, 0x1368, 0x1369, 0x136A)
DELTA = Path(__file__).resolve().parents[1] / 'assets/krusha/adventure-model.vcdiff'


def payloads(rom, read_file):
    with tempfile.TemporaryDirectory() as temp:
        base = Path(temp) / 'stock'
        with base.open('wb') as stream:
            stream.write(read_file(rom, 5, 0xDA))
            for token in STOCK_TEXTURES:
                stream.write(read_file(rom, 25, token))
        bank = subprocess.check_output(['xdelta3', '-d', '-c', '-s', base, DELTA])
    offset = 4 * COUNT
    sizes = struct.unpack_from(f'>{COUNT}I', bank)
    if offset + sum(sizes) != len(bank):
        raise ValueError('Adventure Krusha bank length does not match its entry sizes')
    entries = []
    for size in sizes:
        entries.append(bank[offset:offset + size])
        offset += size
    return entries
