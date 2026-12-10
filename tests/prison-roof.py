#!/usr/bin/env python3
"""Check that the two observed jump-through locations have a native landing face."""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'build'))
from barrel_assets import read_file
from recruitment_assets import MODEL_INDEX, MIRROR_INDEX, POSITION, SCALE
from recruitment_placement_audit import faces, height


def check_landings(rom):
    # DK's X/Z on the descent from a Z+A jump off the ring. The second
    # position is on the lower shoulder after letting go of the stick early.
    positions = [(2969.69, 3257.10), (2976.30, 3246.80)]
    for model in (MODEL_INDEX, MIRROR_INDEX):
        mesh = read_file(rom, 27, model)
        visible = [struct.unpack('>9h', b''.join(v[:6] for v in tri)) for tri in faces(mesh)]
        offset, = struct.unpack_from('>I', mesh, 0x50)
        count, = struct.unpack_from('>I', mesh, offset)
        floors = [struct.unpack_from('>9h', mesh, offset + 16 + 24*i) for i in range(count)]
        for x, z in positions:
            lx, lz = (x - POSITION[0]) / SCALE, (z - POSITION[2]) / SCALE
            def top(triangles):
                return max(y for tri in triangles if (y := height(lx, lz, tri)) is not None)
            error = (top(visible) - top(floors)) * SCALE
            if abs(error) > 0.1:
                raise AssertionError(f'Prison model {model}, ({x}, {z}): roof/floor difference {error:.2f}')
    print('Both roof landings match the visible surface in normal and Mirror Mode.')


if __name__ == '__main__':
    rom = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'rom/dk64-krusha-dev.z64'
    check_landings(rom.read_bytes())
