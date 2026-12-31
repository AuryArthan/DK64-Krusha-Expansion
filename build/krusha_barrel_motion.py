"""Build two barrel-only animation scripts from the player's DK64 US ROM."""
import struct


def barrel_scripts(bank):
    def script(index):
        first, end = struct.unpack_from('>II', bank, 4 * index)
        return bank[first:end]

    # The five barrel characters blend for nine frames (15), then set normal
    # playback speed (24). Krusha's stock waiting script has the same prelude.
    waiting = script(0x1DC)
    assert waiting[:16] == bytes.fromhex('15069141100000243f80000000000000')
    victory, defeat = script(0x43A), script(0x434)
    assert victory[:3] == bytes.fromhex('140693') and victory[-3:] == bytes.fromhex('2f0003')
    assert defeat[:3] == bytes.fromhex('140692') and defeat[-4:] == bytes.fromhex('2f000300')

    def blend(clip):
        return waiting[:1] + clip[1:3] + waiting[3:16]

    # Keep the clips and timed sound commands. Loop victory after the new
    # prelude. Like DK's 071, finish defeat once (04), then start idle (25).
    selected = blend(victory) + victory[3:-3] + bytes.fromhex('2f0010')
    leaving = blend(defeat) + defeat[3:-4] + bytes.fromhex('042501dc27')
    return selected, leaving


def header(bank):
    selected, leaving = barrel_scripts(bank)
    def array(name, script):
        data = ', '.join(f'0x{x:02X}' for x in script)
        return f'static const unsigned char {name}[] = {{{data}}};\n'
    return array('krushaBarrelSelect', selected) + array('krushaBarrelLeave', leaving)
