"""Scoped M3 native shop adapters; retain five-character stock tables."""
import struct
from pathlib import Path


SHOP_WEAPON_ROLE = 141  # Immediately after the 141 native seven-actor rows.


def patch_weapon_demo(filename):
    """Give the sixth column of the native gun demonstration its own clip."""
    path = Path(filename)
    bank = path.read_bytes()
    pointer_bytes, = struct.unpack_from('>I', bank)
    offsets = struct.unpack_from(f'>{pointer_bytes // 4}I', bank)
    assert offsets[-1] == len(bank) and offsets == tuple(sorted(offsets))

    # The native script draws and holsters each Kong's own weapon. In between
    # it asks for animation row 0x5A, which gives Krusha Diddy's skeleton.
    # Clone that single script. Its timing, sound commands and calls survive.
    demo = bytearray(bank[offsets[132]:offsets[133]])
    stock = bytes.fromhex('19 00 5A 40 C0 00 00')
    assert demo.count(stock) == 1
    # Native raw-clip opcode 0x15, Krusha's 60-frame bazooka clip, and the
    # original interpolation. Both raw and character-relative opcodes yield
    # to the same animation-end command that follows them.
    # Clip 1697 advances twice as fast as 241. Match the native display
    # duration and restore the original rate for the holster subroutine.
    rate = bytes.fromhex('24 3F E6 66 66 00 00 00 00')
    wait_and_holster = bytes.fromhex('04 58 00 4E')
    assert demo.count(rate + stock + wait_and_holster) == 1
    half_rate = bytes.fromhex('24 3F 66 66 66 00 00 00 00')
    demo = demo.replace(rate + stock + wait_and_holster,
                        half_rate + bytes.fromhex('15 06 A1 40 C0 00 00 04') +
                        rate + bytes.fromhex('58 00 4E'))
    native = struct.unpack_from('>7H', bank, offsets[3] + 14 * 0x85)
    assert native == (132,) * 6 + (0,)
    assert offsets[4] - offsets[3] == SHOP_WEAPON_ROLE * 14
    # Append a shop-only role at the end of the seven-actor role table.
    # Preserve word alignment and every existing script ID, role and byte.
    new_id = len(offsets) - 1
    row = struct.pack('>7H2x', *native[:5], new_id, native[6])
    shifted = [offset + 4 + (len(row) if i >= 4 else 0)
               for i, offset in enumerate(offsets)]
    shifted.append(shifted[-1] + len(demo))
    result = struct.pack(f'>{len(shifted)}I', *shifted)
    result += bank[pointer_bytes:offsets[4]] + row + bank[offsets[4]:] + demo
    path.write_bytes(result)


def patch_weapon_camera(filename):
    """An alternate copy of camera rail 10, selected only by Krusha's sale."""
    path = Path(filename)
    room = bytearray(path.read_bytes())
    assert len(room) == 0x36C and struct.unpack_from('>H', room, 0x124)[0] == 17
    assert struct.unpack_from('>3H', room, 0x90) == (7, 10, 100)
    rail = room[0x24A:0x286]
    assert struct.unpack_from('>3H', rail) == (4, 0xE16, 2)
    for offset, expected in ((0x20, (175, 24, 185)), (0x2E, (170, 24, 130))):
        assert struct.unpack_from('>3h', rail, offset) == expected
        # Translate both ends of each eye/look-at vector. The native pan,
        # field of view, interpolation and 100-frame track stay intact.
        for point in (offset, offset + 6):
            x, y = struct.unpack_from('>2h', rail, point)
            struct.pack_into('>2h', rail, point, x - 18, y + 9)
    struct.pack_into('>H', room, 0x124, 18)
    path.write_bytes(room + rail)


def patch_shop(fh,symbols):
    def patch(a,expected,words):
        fh.seek(a-0x80024000)
        expected=bytes.fromhex(expected)
        assert fh.read(len(expected))==expected, f'M3 shop differs at {a:X}'
        fh.seek(a-0x80024000)
        for word in words:fh.write(word.to_bytes(4,'big'))
    def target(name,op):return op | ((int(symbols[name],16)&0xFFFFFFF)>>2)
    for a,name,expected in [(0x80025E04,'m3shoppurchase','27bdffe0afa40020'),
                            (0x80027028,'m3shopcontrol','27bdffe000803825')]:
        patch(a,expected,[target(name,0x08000000),0])
    # Keep Funky's original playAnimation call. Only this call requests the
    # extra role, so non-shop users of 0x85 retain their exact native lookup.
    patch(0x800269CC, '24050085', [0x24050000 | SHOP_WEAPON_ROLE])
    patch(0x80027C78,'0c1c39d4',[target('m3purchasetext',0x0C000000)])
    # Shop-only greeting, offer and post-purchase tutorial queues.
    for address in (0x800265F0, 0x8002661C, 0x80026D04, 0x80026D20):
        patch(address, '0c1c3630', [target('m3queueshopdialogue', 0x0C000000)])

def patch_pickups(fh,symbols):
    base=0x805FB300
    fh.seek(0x806F7498-base)
    assert fh.read(8)==bytes.fromhex('8662000c50400005'), 'Blueprint actor owner differs'
    fh.seek(0x806F7498-base)
    fh.write((0x08000000|((int(symbols['m3blueprintowner'],16)&0xFFFFFFF)>>2)).to_bytes(4,'big')+bytes(4))
    # Actor drops become model2 items in a later global collection pass, not
    # inside the actor's own bounce/draw callback. Scope both conversion calls
    # to the private actor selected by the owner bridge. All originals retain
    # their native types/flags and the original42-row actor scan.
    for native,name in [(0x80632630,'m3spawnphysical'),(0x806F50C8,'m3registerphysical')]:
        call=0x0C000000|((native&0xFFFFFFF)>>2)
        hits=[]
        for address in range(0x806F73A0,0x806F79A8,4):
            fh.seek(address-base)
            if int.from_bytes(fh.read(4),'big')==call:hits.append(address)
        assert len(hits)==1,(name,hits)
        fh.seek(hits[0]-base)
        fh.write((0x0C000000|((int(symbols[name],16)&0xFFFFFFF)>>2)).to_bytes(4,'big'))
