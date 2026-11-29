"""Private Troff 'n' Scoff pad and Mirror Mode display resources."""
import math
import struct

from mirror_assets import flip
from mirror_world_prints import reflect_rgba

FIRST = 187
PAD_ID = 22
PAD_TYPE = 0xAD  # Unused in the boss lobby. Only aliased on that map.
LOCK_TOKEN = 8200


def setup_records(data):
    n, = struct.unpack_from('>I', data)
    return {struct.unpack_from('>H', data, p+42)[0]: p for p in range(4, 4+48*n, 48)}


def six_pad_setup(data):
    out = bytearray(data)
    records = setup_records(data)
    assert PAD_ID not in records
    n, = struct.unpack_from('>I', data)
    assert len(records) == n
    cx, _, cz = struct.unpack_from('>3f', data, records[8])
    new = bytearray(data[records[9]:records[9]+48])
    struct.pack_into('>HH', new, 40, PAD_TYPE, PAD_ID)
    out[4+48*n:4+48*n] = new
    records[PAD_ID] = 4+48*n
    struct.pack_into('>I', out, 0, n+1)
    for i, ident in enumerate((9, 10, 11, 13, 12, PAD_ID)):
        angle = math.radians(i*60)
        # Tiny's new spot straddles the first ramp. The highest corner of its
        # 32-unit footprint is at Y12.72, above the flat floor at the other five.
        height = 13 if ident == 13 else 11
        struct.pack_into('>3f', out, records[ident], cx+91*math.sin(angle), height, cz+91*math.cos(angle))
    return bytes(out)


def sixth_script(data):
    n, = struct.unpack_from('>H', data)
    pos = 2
    added = None
    for _ in range(n):
        start = pos
        ident, blocks, _ = struct.unpack_from('>3H', data, pos)
        assert ident != PAD_ID
        pos += 6
        for _ in range(2*blocks):
            count, = struct.unpack_from('>H', data, pos)
            pos += 2 + 8*count
        if ident == 9:
            added = bytearray(data[start:pos])
            struct.pack_into('>H', added, 0, PAD_ID)
            for hide in (0, 1):
                native = struct.pack('>4H', 7, 46, 0, hide)
                assert added.count(native) == 1
                added = added.replace(native, struct.pack('>4H', 7, 46, 5, hide))
    assert added and not any(data[pos:])
    return struct.pack('>H', n+1) + data[2:pos] + added + data[pos:]


def face_model(native, left, right):
    out = bytearray(native)
    for offset, old, new in ((0x348, 0x27B, right), (0x3A8, 0x27C, left)):
        assert out[offset] == 0xFD and struct.unpack_from('>I', out, offset+4)[0] == old
        struct.pack_into('>I', out, offset+4, new)
    return bytes(out)


def silver(tile):
    out = bytearray()
    for (v,) in struct.iter_unpack('>H', tile):
        shade = min(31,round(.25*(v>>11) + .75*(v>>6 & 31)))
        out += struct.pack('>H', shade*0x842 + (v&1))
    return bytes(out)


def payloads(rom, read):
    question = [read(rom, 7, index) for index in (0x247, 0x24E)]
    assert all(len(t) == 4096 for t in question)
    mirrored = [reflect_rgba(t, 32) for t in reversed(question)]
    pad = read(rom, 4, 0x137)
    free = face_model(pad, 7001, 7002)
    locked = face_model(pad, LOCK_TOKEN, LOCK_TOKEN+1)
    locked_mirror = face_model(pad, LOCK_TOKEN+2, LOCK_TOKEN+3)
    temple = bytearray(read(rom, 9, 16))
    indices = setup_records(temple)
    for left, right in ((25,22), (24,23)):
        p, q = indices[left], indices[right]
        temple[p:p+12], temple[q:q+12] = temple[q:q+12], temple[p:p+12]
    return mirrored + [six_pad_setup(read(rom,9,42)), sixth_script(read(rom,10,42)),
                       free, flip(free,4)[0], locked, flip(locked_mirror,4)[0], bytes(temple)] + [
                           silver(t) for t in question+mirrored]
