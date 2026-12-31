#!/usr/bin/env python3
"""Cold-boot regressions for Primitive Roar, shop visits and crown-arena Kasplats."""
import argparse
import binascii
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'build'))
from campaign_data import area

ISLES, KRUSHA, ROARING = 34, 5, 103
EQUIP_CLIP, ROAR_CLIP = 1697, 682
IDLE = (12, 13)


def field(record, start, width, value=None):
    """Native packed save fields are little-bit-first inside big-endian words."""
    result = 0
    for bit in range(width):
        word, shift = divmod(start + bit, 32)
        pos = word * 4
        raw = int.from_bytes(record[pos:pos + 4], 'big')
        result |= ((raw >> shift) & 1) << bit
        if value is not None:
            raw = (raw & ~(1 << shift)) | (((value >> bit) & 1) << shift)
            record[pos:pos + 4] = raw.to_bytes(4, 'big')
    return result


def normal_fixture(seed, owns_roar, test_crown=False):
    data = bytearray(seed.read_bytes())
    if len(data) != 2048 or data[2032:2038] != b'K14.0\0':
        raise ValueError('Expected a K14.0 native Adventure EEPROM')
    found = False
    for offset in range(0, 4 * 492, 492):
        rec = data[offset:offset + 492]
        if field(rec, 3866, 2) != 0 or not field(rec, 3819, 1):
            continue
        if binascii.crc32(rec[:488]) != int.from_bytes(rec[488:], 'big'):
            raise ValueError('Invalid file 1 EEPROM checksum')
        found = True
        field(rec, 2500 + 496, 11, 0x7ff)  # five keys, five locks, rescued
        field(rec, 2500 + 507, 1, 0)  # bazooka
        field(rec, 2500 + 508, 1, int(owns_roar))
        field(rec, 2500 + 488, 8, 6)  # wallet
        field(rec, 2500 + 433 + 5 * 7, 1, 0)  # unclaimed Isles Klump reward
        # Normal Funky stock requires Japes to have been visited. The map
        # shortcut bypasses the lobby portal which would normally set this flag.
        rec[0x1c5 // 8] |= 1 << (0x1c5 % 8)
        for flag in (0x175, 0x176):
            rec[flag // 8] &= ~(1 << (flag % 8))  # first shop introductions
        if test_crown:
            for flag in (0x1fc, 0x267):  # Chunky's Isles blueprint and Snide's room crown
                rec[flag // 8] &= ~(1 << (flag % 8))
        rec[488:] = binascii.crc32(rec[:488]).to_bytes(4, 'big')
        data[offset:offset + 492] = rec
    if not found:
        raise ValueError('Expected an active Adventure in file 1')
    return data


def until(description, predicate, timeout=60):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        st = d.status()
        if predicate(st):
            return st
        d.cmd(wait=.1)
    raise RuntimeError(f'{description} timed out: {d.status()}')


def ready(st, mid):
    return st['map'] == mid and st['frame'] > 90 and st.get('player', {}).get('state') in IDLE


def tag_and_start():
    menu = menus.root(d)
    menus.select(d, menu, 4, 1)
    d.press('Shift_L', .25, .6)
    menus.ready(d, menu, 9)
    options.set_value(d, menu, 1, 1, symbols, None, lambda page: menus.ready(d, menu, page))
    d.press('Control_L', .25, .6)
    menus.ready(d, menu, 1)
    menus.files(d, menu)
    menus.preview(d, menu, 0)
    d.press('Shift_L', .3, 1)
    until('ordinary Adventure on DK Isles', lambda st: ready(st, ISLES))
    d.press('a', .2, .8)
    d.check('ordinary Tag Anywhere selects rescued Krusha outside Speed Mode',
            d.status()['character'] == KRUSHA and not d.mem(symbols['storyskip'], 'u8'))


def transition(mid):
    if d.status()['map'] != mid:
        d.cmd(fixture_map=mid)
    until(f'map {mid}', lambda st: ready(st, mid))


def input_combo(key):
    d.cmd(down=['z'], wait=0)
    try:
        d.wait_frames(4)
        d.cmd(down=[key], wait=0)
        d.wait_frames(3)
    finally:
        d.cmd(up=[key, 'z'], wait=0)


def visit(shop, outside, inside, expected, forbidden):
    transition(outside)
    d.cmd(position=d.zone_position(outside, inside))
    until(shop + ' entry', lambda st: st['map'] == inside and st['frame'] > 15)
    seen = set()
    exit_pos = d.zone_position(inside)
    deadline = time.monotonic() + 100
    step = 0
    exiting = False
    try:
        while time.monotonic() < deadline:
            st = d.status()
            if st['map'] != inside:
                break
            player = int(st['player_pointer'], 16)
            if player and st.get('player', {}).get('actor') == 7:
                anim = d.mem(player + 4)
                channel = d.mem(anim) if anim else 0
                if channel:
                    seen.add(d.mem(channel + 0x10, 'u16'))
                if forbidden in seen:
                    d.check(f'{shop} used the other shop’s animation', False, sorted(seen))
                if not exiting and expected in seen and st['player']['state'] in IDLE:
                    # The automatic farewell can retire Player between the
                    # status read and positioning at the ordinary exit.
                    try:
                        d.cmd(position=exit_pos)
                    except RuntimeError as err:
                        if str(err) != 'No active player':
                            raise
                    exiting = True
            d.cmd(**({'down': ['Shift_L']} if step % 4 < 2 else {'up': ['Shift_L']}), wait=.08)
            step += 1
        else:
            raise RuntimeError(f'{shop} did not finish, animation clips {sorted(seen)}')
    finally:
        d.cmd(up=['Shift_L'])
    d.check(f'{shop} shows its own first-visit animation',
            expected in seen and forbidden not in seen, sorted(seen))
    until(shop + ' normal exit', lambda st: ready(st, outside))


def shops():
    def inventory():
        return [d.mem(moves + off, fmt) for off, fmt in ((2, 'u8'), (4, 'u8'), (6, 'u16'))]
    gun, roar, coins = inventory()
    d.check('both moves start unowned and affordable', not (gun & 1 or roar & 1) and coins == 6,
            [gun, roar, coins])
    x, y, z = area(ISLES)['pad']
    d.cmd(position=[x, y + 3, z])
    d.wait_frames(25)
    input_combo('i')
    d.check('standing on a pad cannot bypass Candy’s lesson', d.status()['player']['state'] != ROARING)
    d.wait_player_ready(20)
    visit('Funky', 7, 1, EQUIP_CLIP, ROAR_CLIP)
    gun, roar, coins = inventory()
    d.check('Funky sells only the bazooka for three silver coins',
            gun & 1 and not roar & 1 and coins == 3, [gun, roar, coins])
    input_combo('j')
    d.wait_frames(40)
    ammo = d.status()['inventory'][0]
    d.press('Control_L', .15, .4)
    d.check('new bazooka fires one round outside Funky’s', d.status()['inventory'][0] == ammo - 1)
    visit('Candy', 38, 25, ROAR_CLIP, EQUIP_CLIP)
    gun, roar, coins = inventory()
    d.check('Candy teaches the roar for free and preserves the bazooka',
            gun & 1 and roar & 1 and coins == 3, [gun, roar, coins])
    before = d.mem(moves + 8, 'u16')
    input_combo('i')
    d.check('Candy’s lesson grants a usable roar outside', d.status()['player']['state'] == ROARING
            and d.mem(moves + 8, 'u16') == before - 1)
    d.wait_player_ready(45)


def write_fixture(address, value, kind):
    d.cmd(write=[dict(address=address, value=value, type=kind)])


def roar_item():
    # The instrument HUDDisplay stores a pointer to live energy and its own rolling count.
    item = d.mem(symbols['hud']) + 7 * 0x30
    if d.mem(item) != moves + 8:
        raise RuntimeError('Instrument HUD is not tracking Krusha')
    return item


def roar_counts():
    return d.mem(moves + 8, 'u16'), d.mem(roar_item() + 4, 'u16')


def set_roar_energy(value):
    item = roar_item()
    if d.mem(item + 0x20):
        raise RuntimeError('Cannot stage energy while the instrument counter is active')
    d.cmd(write=[dict(address=a, value=value, type='u16') for a in (moves + 8, item + 4)])
    if roar_counts() != (value, value):
        raise RuntimeError('Staged energy and HUD count disagree')


def respawn():
    transition(ISLES)
    x, y, z = area(ISLES)['pad']
    pad = [x, y + 3, z]
    # This spot used to summon Big Klump despite being off the pad.
    trace = symbols['m4encountertrace']
    spawned, queued = trace, trace + 10 * 4
    before_spawn, before_queue = d.mem(spawned), d.mem(queued)
    d.cmd(position=[x + 60, y + 3, z])
    d.wait_frames(25)
    st = d.status()['player']
    d.check('standing on sand inside the former summon radius',
            abs(st['x'] - x - 60) < 1 and abs(st['z'] - z) < 1
            and d.mem(d.mem(symbols['player']) + 0x110, 'u8') == 0, st)
    set_roar_energy(10)
    input_combo('i')
    d.check('off-pad roar spends one charge immediately',
            d.status()['player']['state'] == ROARING and d.mem(moves + 8, 'u16') == 9)
    d.wait_player_ready(45)
    counts = roar_counts()
    d.check('off-pad roar settles at nine charges in inventory and on the HUD',
            counts == (9, 9), counts)
    d.check('paid roar beside the pad neither queues nor spawns Big Klump',
            d.mem(queued) == before_queue and d.mem(spawned) == before_spawn)
    set_roar_energy(0)
    d.wait_frames(25)
    input_combo('i')
    d.check('an empty roar is unavailable just outside the pad',
            d.status()['player']['state'] != ROARING and roar_counts() == (0, 0))
    d.wait_player_ready(20)
    d.cmd(position=pad)
    set_roar_energy(8)
    d.wait_frames(300)  # Make the old map's cooldown deadline exceed the respawn clock.
    initial_frame = d.status()['frame']
    input_combo('i')
    d.check('Isles pad roar preserves all eight charges',
            d.status()['player']['state'] == ROARING and roar_counts() == (8, 8))
    d.wait_player_ready(45)
    d.wait_frames(5)
    d.check('the pad queues and spawns exactly one Big Klump',
            d.mem(queued) == before_queue + 1 and d.mem(spawned) == before_spawn + 1)
    health = symbols['collectablebase'] + 0xb
    write_fixture(health, 1, 'u8')
    saw_zero = False
    saw_klump = False
    hits_address = symbols['m4encounterhurttrace']
    initial_hits = d.mem(hits_address)
    deadline = time.monotonic() + 75
    while time.monotonic() < deadline:
        st = d.status()
        if st['map'] != ISLES or st['character'] != KRUSHA:
            raise RuntimeError(f'Unexpected map or tag during encounter: {st}')
        if st['frame'] < initial_frame:
            break
        saw_zero |= d.mem(health, 'u8') == 0
        if st.get('player', {}).get('state') in IDLE:
            boss = next((a for a in d.scene('klump')['loaded_actors'] if a['type'] == 187), None)
            if boss:
                saw_klump = True
                bx, by, bz = boss['xyz']
                d.cmd(position=[bx, by, bz + 13])
        d.cmd(wait=.12)
    else:
        raise RuntimeError('Krusha did not respawn from the Klump encounter')
    hits = d.mem(hits_address) - initial_hits
    d.check('summoned Klump drains the last health and the Isles map clock restarts',
            saw_klump and hits > 0 and saw_zero,
            dict(klump=saw_klump, klump_hits=hits, zero_health=saw_zero))
    until('Krusha has control after death', lambda st: ready(st, ISLES))
    d.cmd(position=pad)
    d.wait_frames(20)
    before = d.status()
    d.check('respawned Krusha still has eight charges inside the stale-cooldown window',
            before['character'] == KRUSHA and before['frame'] < initial_frame
            and roar_counts() == (8, 8), before['frame'])
    set_roar_energy(0)
    input_combo('i')
    after = d.status()
    charge = d.mem(moves + 8, 'u16')
    d.check('first Z + C-Up after same-map death starts a pad roar at zero energy',
            after['map'] == ISLES and after['character'] == KRUSHA and after['frame'] < initial_frame
            and after['player']['state'] == ROARING and charge == 0,
            dict(state=after['player']['state'], charges=charge, frame=after['frame']))
    d.wait_player_ready(45)
    d.check('Krusha regains control on DK Isles with the counter still at zero',
            ready(d.status(), ISLES) and roar_counts() == (0, 0))


def check_chunky_kasplat(label, map_id, expected_hair, expected_drop):
    deadline = time.monotonic() + 40
    while time.monotonic() < deadline:
        scene = d.scene(label)
        if scene['map'] != map_id:
            raise RuntimeError(f'Left map {map_id} before observing the Kasplat')
        for actor in scene['loaded_actors']:
            if actor['type'] != 245:
                continue
            ptr = int(actor['pointer'], 16)
            if not d.mem(ptr + 0x60) & 0x10:
                continue
            # The bug restores the blueprint on an update after native spawn.
            d.wait_frames(4)
            if not any(a['type'] == 245 and a['pointer'] == actor['pointer']
                       for a in d.scene(label)['loaded_actors']):
                continue
            palette = d.mem(ptr + 0x158)
            actual = [d.mem(palette + 0xC, 'u16'), d.mem(ptr + 0x15F, 'u8')]
            d.check(label, actual == [expected_hair, expected_drop], actual)
            return
        d.cmd(wait=.1)
    raise RuntimeError(f'Kasplat did not spawn in {label}')


def crown():
    # Both enemies belong to Chunky and resolve to DK Isles. Only the lobby
    # Kasplat should advertise and drop the still-uncollected Isles blueprint.
    d.cmd(fixture_map=174)
    until('Galleon lobby underwater entrance',
          lambda s: s['map'] == 174 and s['frame'] > 90 and s.get('player', {}).get('state') in (78, 79))
    d.cmd(position=[760, 125, 882])
    check_chunky_kasplat('Galleon lobby Kasplat has green hair and a blueprint', 174, 1, 1)
    transition(195)
    d.place([366, 8, 253], facing=0, wait=.7)
    d.press('Control_L', .23, 1.4)
    d.check('Krusha lifted the boulder covering the crown pad', d.status()['player']['state'] == 0x48)
    d.cmd(position=[405, 8, 310], facing=1024, wait=.4)
    d.press('Control_L', .25, 1.3)
    d.place([361, 8, 280], wait=1)
    for _ in range(8):
        if d.status()['map'] != 195:
            break
        d.press('z', .23, .65)
    until('native pad enters Bish Bash Brawl', lambda s: s['map'] == 158 and s['frame'] > 35)
    check_chunky_kasplat('Bish Bash Brawl Kasplat has black hair and no blueprint', 158, 5, 0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--case', choices=['all', 'shops', 'respawn', 'crown'], default='all')
    parser.add_argument('--seed', type=Path, help='Use a copy of an existing Isles-ready K14.0 EEPROM for a focused case')
    args = parser.parse_args()
    if args.seed and args.case == 'all':
        parser.error('The full suite starts with an erased EEPROM. Use --seed with a focused case.')
    rom = Path(os.environ.get('DK64_TEST_ROM', ROOT / 'rom/dk64-krusha-dev.z64')).resolve()
    symbols = {row[1]: int(row[0], 16) for line in rom.with_suffix('.sym').read_text().splitlines()
               if len(row := line.split()) >= 2}
    moves = symbols['movesbase'] + KRUSHA * 94
    parent = ROOT / 'runtime/tests'
    parent.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix='gameplay-', dir=parent))
    print('Gameplay regression results:', run, flush=True)
    seed = args.seed.resolve() if args.seed else None
    os.chdir(ROOT)
    os.environ.update(DK64_TEST_ROM=str(rom), DK64_RUNTIME=str(run),
                      DK64_PLAY_LAUNCHER=str(ROOT / 'tools/play.sh'))
    import driver as d
    import menus
    import options
    d.REPORT_NAME = 'gameplay.json'
    (run / 'logs').mkdir()
    d.results.update(complete=False, case=args.case, fixtures='Copied native file 1, scoped preboot save fields, map and position shortcuts, roar energy and HUD staged at ten, zero and eight charges, one health before death.')
    try:
        if seed is None:
            subprocess.run([sys.executable, str(ROOT / 'tests/speed-roar.py')], check=True,
                           env={**os.environ, 'DK64_TEST_OUTPUT_DIR': str(run)})
            seed, = run.glob('speed-roar-*/saves/*.eep')
            speed_report = seed.parents[1] / 'logs/speed-roar.json'
            speed = json.loads(speed_report.read_text())
            d.check('erased-EEPROM Speed Mode regression passed on this ROM',
                    speed['rom_sha256'] == d.DIGEST and bool(speed['checks'])
                    and all(check['passed'] for check in speed['checks']),
                    str(speed_report.relative_to(run)))
        d.results['source_eeprom_sha256'] = hashlib.sha256(seed.read_bytes()).hexdigest()
        image = normal_fixture(seed, owns_roar=args.case == 'respawn', test_crown=args.case in ('all', 'crown'))
        md5 = hashlib.md5(rom.read_bytes()).hexdigest()[:8].upper()
        (run / 'saves' / f'Donkey Kong 64 (local build)-{md5}.eep').write_bytes(image)
        (run / 'config').mkdir()
        config = (ROOT / 'tools/config/mupen64plus.cfg').read_text()
        (run / 'config/mupen64plus.cfg').write_text(config + '\n[Core]\nVersion = 1.010000\nGbCameraVideoCaptureBackend1 = "dummy"\n')
        tag_and_start()
        if args.case in ('all', 'shops'):
            shops()
        if args.case in ('all', 'respawn'):
            respawn()
        if args.case in ('all', 'crown'):
            crown()
        d.results['complete'] = True
    except Exception as exc:
        d.results['error'] = repr(exc)
        raise
    finally:
        try:
            menus.stop(d)
        finally:
            (run / 'logs' / d.REPORT_NAME).write_text(json.dumps(d.results, indent=2) + '\n')
