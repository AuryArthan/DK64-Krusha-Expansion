#!/usr/bin/env python3
"""Construct a DK64 recomp mod locally from the pinned player-owned inputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile
import zipfile
import zlib

def digest(data):
    return hashlib.sha256(data).hexdigest()

def verified(data, expected, label):
    if digest(data) != expected:
        raise ValueError(f'{label} differs from the version used for this kit')
    return data

def apply_bps(source, patch):
    if patch[:4] != b'BPS1' or zlib.crc32(patch[:-4]) != int.from_bytes(patch[-4:], 'little'):
        raise ValueError('Invalid BPS patch or checksum')
    pos = 4
    def number():
        nonlocal pos
        value, shift = 0, 1
        while pos < len(patch) - 12:
            byte = patch[pos]
            pos += 1
            value += (byte & 127) * shift
            if byte & 128:
                return value
            shift <<= 7
            value += shift
        raise ValueError('Truncated BPS integer')
    if number() != len(source):
        raise ValueError('Wrong source size')
    total = number()
    metadata = number()
    pos += metadata
    result = bytearray()
    src_cursor = dst_cursor = 0
    while len(result) < total:
        opcode = number()
        kind, count = opcode & 3, (opcode >> 2) + 1
        if kind == 0:
            result.extend(source[len(result):len(result)+count])
        elif kind == 1:
            result.extend(patch[pos:pos+count])
            pos += count
        else:
            offset = number()
            delta = -(offset >> 1) if offset & 1 else offset >> 1
            if kind == 2:
                src_cursor += delta
                if not 0 <= src_cursor <= len(source)-count:
                    raise ValueError('Invalid source copy')
                result.extend(source[src_cursor:src_cursor+count])
                src_cursor += count
            else:
                dst_cursor += delta
                if not 0 <= dst_cursor < len(result):
                    raise ValueError('Invalid target copy')
                while count:
                    piece = min(count, len(result)-dst_cursor)
                    result.extend(result[dst_cursor:dst_cursor+piece])
                    dst_cursor += piece
                    count -= piece
    if len(result) != total or pos != len(patch)-12 or (zlib.crc32(source),zlib.crc32(result)) != struct.unpack_from('<II',patch,pos):
        raise ValueError('BPS output checksum mismatch')
    return result

def resource(rom, table, index, packed=False):
    base = 0x101c50
    start_table = base + struct.unpack_from('>I',rom,base+4*table)[0]
    start, end = struct.unpack_from('>II',rom,start_table+4*index)
    if start >> 31:
        return resource(rom,table,struct.unpack_from('>H',rom,base+(start & 0x7fffffff))[0],packed)
    payload = rom[base+start:base+(end & 0x7fffffff)]
    return zlib.decompress(payload,47) if not packed and payload.startswith(b'\x1f\x8b') else payload

def reverse_geometry(data, table):
    """Reverse F3DEX2 triangles in an unrelocated DK64 geometry file."""
    data = bytearray(data)
    if not data:
        return data
    def word(offset):
        return struct.unpack_from('>I', data, offset)[0]
    if table == 1:
        start, end = word(0x34), word(0x38)
    elif table == 4:
        start, end = word(0x40), word(0x48)
    elif table == 5:
        base = word(0)
        end = 0x28 + word(4) - base
        start = 0x28 + word(end) - base
    else:
        raise ValueError(f'Invalid geometry table {table}')
    if not 0 <= start <= end <= len(data) or (end-start) % 8:
        raise ValueError('Invalid geometry display list')
    for pos in range(start, end, 8):
        if data[pos] in (5, 6, 7):
            data[pos+2], data[pos+3] = data[pos+3], data[pos+2]
            data[pos+6], data[pos+7] = data[pos+7], data[pos+6]
    return data

def mirror_label_data(clean, expanded, files):
    """Apply the original ROM's readable surface changes to owned stock assets."""
    entries, edits = bytearray(), bytearray()
    for table, index in files:
        bank = {1:0, 4:221, 5:916}[table]
        before = reverse_geometry(resource(clean, table, index), table)
        after = resource(expanded, 28, bank+index)
        if len(before) != len(after):
            raise ValueError(f'Mirror label changes geometry size for {table}:{index}')
        start = len(edits)
        for offset, (old, new) in enumerate(zip(before, after)):
            if old != new:
                edits += struct.pack('>III', offset, old, new)
        entries += struct.pack('>IIII', table << 16 | index, len(before), start//4, (len(edits)-start)//12)
    return struct.pack('>I', len(files)) + entries + edits

def cranky_text(clean, expanded):
    """Reuse the released refusal for exactly the three native no-potion pages."""
    data = bytearray(resource(clean, 12, 8))
    # The released ROM stores this line in its executable data.
    start = expanded.index(b'MY POTIONS ARE FOR KONGS,')
    line = expanded[start:expanded.index(b'\0', start)]
    if not line.endswith(b'MY COMPUTER GAME.') or len(line) > 160:
        raise ValueError('Unrecognized Cranky dialogue in the expansion')
    old = {0: b'BAH! COME ON, ', 3: b"I CAN'T BE BOTHERED", 7: b"THAT'S ALL THE POTIONS"}
    fields = {}
    pos = 1
    for box in range(data[0]):
        blocks = data[pos]
        pos += 1
        for block in range(blocks):
            kind, count = data[pos:pos+2]
            if kind not in (1, 2):
                raise ValueError('Unexpected Cranky text block')
            pos += 2
            if box in old and block == 0 and kind == 1 and count:
                fields[box] = pos
            pos += count * (8 if kind == 1 else 4) + 4
    size, = struct.unpack_from('>H', data, pos)
    base = pos + 2
    if base+size != len(data) or fields.keys() != old.keys():
        raise ValueError('Unexpected Cranky text table')
    for box, field in fields.items():
        offset, length = struct.unpack_from('>IH', data, field)
        if not data[base+offset:base+offset+length].startswith(old[box]):
            raise ValueError(f'Unexpected Cranky text in box {box}')
        struct.pack_into('>IH', data, field, size, len(line))
    struct.pack_into('>H', data, pos, size + len(line))
    return bytes(data) + line

def setup(stock, expanded, kinds=("cage",), map_id=7):
    clean, new = resource(stock,9,map_id), resource(expanded,9,map_id)
    count, = struct.unpack_from('>I',clean)
    new_count, = struct.unpack_from('>I',new)
    wanted = {}
    pad, gate, reward = {7:(495,498,503),38:(528,529,527),26:(528,529,527),30:(526,527,525)}.get(map_id,(528,529,527))
    if "cage" in kinds: wanted.update({(9,reward):None,(46,gate):None})
    if "pad" in kinds: wanted[(42,pad)] = None
    if "silver" in kinds:
        for i in range(new_count):
            key = struct.unpack_from('>HH', new, 4+48*i+40)
            if key[0] in (2,4,6): wanted[key] = None
        originals=[struct.unpack_from('>HH',clean,4+48*i+40) for i in range(count)]
        if any(kind in (2,4,6) or any(ident==k[1] for k in wanted) for kind,ident in originals):
            raise ValueError(f'Native setup collides with silver pickups on map {map_id}')
        if sum(key[0] in (2,4,6) for key in wanted) != {48:19,64:8}.get(map_id,27):
            raise ValueError(f'Unexpected number of silver ground pickups on map {map_id}')
    for i in range(new_count):
        row = new[4+48*i:4+48*(i+1)]
        key = struct.unpack_from('>HH',row,40)
        if key in wanted:
            wanted[key] = row
    if None in wanted.values():
        raise ValueError(f'Missing reward records on map {map_id}')
    end = 4 + 48*count
    originals = [clean[pos:pos+48] for pos in range(4,end,48)]
    if map_id == 30:
        # The released Galleon trail replaces the three orange refills in the ship tunnel.
        tunnel = {(0x56,0x110), (0x56,0x111), (0x56,0x112)}
        released_keys = {struct.unpack_from('>HH',new,4+i*48+40) for i in range(new_count)}
        kept = [row for row in originals if struct.unpack_from('>HH',row,40) not in tunnel]
        if len(kept) != count-3 or released_keys & tunnel:
            raise ValueError('Unexpected Galleon tunnel layout')
        originals = kept
    tail = clean[end:]
    if "silver" in kinds and map_id!=64:
        def actors(tail):
            start = 4+36*struct.unpack_from('>I',tail)[0]
            count = struct.unpack_from('>I',tail,start)[0]
            return start,count,[tail[start+4+56*i:start+60+56*i] for i in range(count)]
        start,stock_count,original = actors(tail)
        _,_,expanded_rows = actors(new[4+48*new_count:])
        extra = [row for row in expanded_rows if struct.unpack_from('>HH',row,50) in ((131,600),(131,601))]
        if len(extra)!=2 or any(struct.unpack_from('>H',r,52)[0] in (600,601) for r in original):
            raise ValueError(f'Unexpected balloon spawners on map {map_id}')
        tail = tail[:start]+struct.pack('>I',stock_count+2)+b''.join(original+extra)+tail[start+4+stock_count*56:]
    if "crates" in kinds:
        if map_id!=34:raise ValueError("Completion crates belong on DK Isles")
        def crate_table(data):
            offset=4+36*struct.unpack_from('>I',data)[0]
            count=struct.unpack_from('>I',data,offset)[0]
            return offset,count,[data[pos:pos+56] for pos in range(offset+4,offset+4+56*count,56)]
        offset,native_count,native_rows=crate_table(tail)
        _,_,released=crate_table(new[4+48*new_count:])
        pairs=((2,620),(113,621))
        new_rows=[next(row for row in released if struct.unpack_from('>HH',row,50)==pair) for pair in pairs]
        if any(struct.unpack_from('>H',row,52)[0] in (620,621) for row in native_rows):
            raise ValueError("Completion crate ID already exists")
        tail=tail[:offset]+struct.pack('>I',native_count+2)+b''.join(native_rows+new_rows)+tail[offset+4+56*native_count:]
    if map_id==87:
        # The ROM hides this tree at runtime. Remove only the reviewed Castle trunk.
        tree,=[r for r in originals if struct.unpack_from('>HH',r,40)==(497,86)]
        originals.remove(tree)
    if map_id==34:
        keyed=isles_key_setup(stock,expanded,True)
        originals.extend(keyed[4+48*i:52+48*i] for i in range(count,count+6))
    return struct.pack('>I',len(originals)+len(wanted)) + b''.join(originals) + b''.join(wanted.values()) + tail

def isles_key_setup(clean, expanded, prison=False):
    """Append the five rescue keys and, in newer kits, the small prison."""
    stock, released = resource(clean,9,34), resource(expanded,9,34)
    def props(data):
        count, = struct.unpack_from('>I',data)
        return [data[4+i*48:4+(i+1)*48] for i in range(count)]
    original=props(stock)
    wanted=list(zip((60,62,63,64,65),range(401,406)))
    if prison: wanted.insert(0,(59,400))
    by_id={struct.unpack_from('>HH',row,40):row for row in props(released)}
    for row in original:
        kind, ident = struct.unpack_from('>HH',row,40)
        if any(kind==t or ident==i for t,i in wanted):
            raise ValueError('Recruitment object type or ID already in stock Isles')
    return (struct.pack('>I',len(original)+len(wanted))+b''.join(original)+
            b''.join(by_id[key] for key in wanted)+stock[4+48*len(original):])

def japes_spawners(stock, expanded, map_id=7):
    """Add the two world encounter spawners with their released fences."""
    def split(data):
        count=struct.unpack_from('>H',data)[0]
        fences={}
        pos=2
        for _ in range(count):
            start=pos
            pos+=2+6*struct.unpack_from('>H',data,pos)[0]
            pos+=2+10*struct.unpack_from('>H',data,pos)[0]
            ident=struct.unpack_from('>H',data,pos)[0]
            pos+=4
            fences[ident]=data[start:pos]
        count=struct.unpack_from('>H',data,pos)[0]
        pos+=2
        actors=[]
        for _ in range(count):
            length=22+2*data[pos+17]
            actors.append(data[pos:pos+length]);pos+=length
        if pos!=len(data):raise ValueError('Invalid spawner table')
        return fences,actors
    fences,actors=split(resource(stock,16,map_id))
    added,expanded_actors=split(resource(expanded,27,{7:87,26:123,30:124,34:125,38:126,48:127,72:128,87:129,178:130}[map_id]))
    encounters=[]
    if map_id!=178:encounters.append((9,250))
    if map_id!=34:encounters.append((61,{72:11,87:17}.get(map_id,3)))
    for species,ident in encounters:
        extra,=[row for row in expanded_actors if row[0]==species and row[19]==ident]
        if extra[14] in fences or any(row[19]==ident for row in actors):
            raise ValueError(f'Duplicate Japes enemy or fence for {ident}')
        fences[extra[14]]=added[extra[14]]
        actors.append(extra)
    return struct.pack('>H',len(fences))+b''.join(fences.values())+struct.pack('>H',len(actors))+b''.join(actors)

def materialize(recipe, kit, clean, expanded):
    compiled = bytearray(kit.read('mod-template'))
    overlays = {}
    resolved = {}
    for part in recipe['parts']:
        mode, *args = part['source']
        if mode in ('stock','expanded','packed-stock'):
            payload = resource(expanded if mode=='expanded' else clean,*args,packed=mode=='packed-stock')
        elif mode in ('victory','expanded-bytes'):
            offset, length = args
            payload = expanded[offset:offset+length]
        elif mode in ('isles-keys','isles-prison-and-keys'):
            payload=isles_key_setup(clean,expanded,mode=='isles-prison-and-keys')
        elif mode == 'world-setup':
            payload = setup(clean,expanded,args[1:],args[0])
        elif mode == 'silver-world':
            payload = setup(clean,expanded,('silver',),args[0])
        elif mode == 'setup':
            payload = setup(clean,expanded,args or ("cage",))
        elif mode == "encounter-spawners":
            payload = japes_spawners(clean,expanded,*args)
        elif mode == 'cranky-text':
            payload = cranky_text(clean,expanded)
        elif mode == 'camera':
            payload = bytearray(resource(expanded,8,1))
            struct.pack_into('>H',payload,0x92,17)
        elif mode == 'mirror-copy':
            name, table = args
            payload = reverse_geometry(resolved[name], table)
        elif mode == 'mirror-labels':
            payload = mirror_label_data(clean, expanded, args)
        elif mode == 'native':
            overlay, offset, length = args
            if overlay not in overlays:
                start,end = {'global':(0x113f0,0xc29d4),'menu':(0xcbe70,0xd4554)}[overlay]
                overlays[overlay] = zlib.decompress(clean[start:end],47)
            payload = bytearray(overlays[overlay][offset:offset+length])
            for i, mask in part['relocations']:
                struct.pack_into('>I',payload,i,struct.unpack_from('>I',payload,i)[0]^mask)
        else:
            raise ValueError(f'Unknown source {mode}')
        verified(payload,part['sha256'],part['name'])
        start = part['offset']
        if len(payload)!=part['size'] or any(compiled[start:start+len(payload)]):
            raise ValueError(f"Bad template region {part['name']}")
        compiled[start:start+len(payload)] = payload
        resolved[part['name']] = payload
    members = {'mod_binary.bin':compiled,'mod_syms.bin':kit.read('mod_syms.bin'),'mod.json':kit.read('mod.json')}
    for thumbnail in ('thumb.dds', 'thumb.png'):
        if thumbnail in recipe['members']:
            members[thumbnail] = kit.read(thumbnail)
    for name,payload in members.items():
        verified(payload,recipe['members'][name],name)
    return members

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kit',type=Path,required=True)
    parser.add_argument('--rom',type=Path,required=True)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--patch',type=Path,help='Published Krusha Expansion v1.2.1 BPS')
    source.add_argument('--expanded-rom',type=Path,help='Already patched v1.2.1 ROM')
    parser.add_argument('--output',type=Path,required=True)
    args = parser.parse_args()
    if args.output.exists():
        parser.exit(2,'Choose a new output file. The destination already exists.\n')
    with zipfile.ZipFile(args.kit) as kit:
        recipe = json.loads(kit.read('recipe.json'))
        clean = verified(args.rom.read_bytes(),recipe['clean_sha256'],'Clean USA ROM')
        if args.patch:
            patch = verified(args.patch.read_bytes(),recipe['patch_sha256'],'v1.2.1 patch')
            expanded = apply_bps(clean,patch)
        else:
            expanded = args.expanded_rom.read_bytes()
        verified(expanded,recipe['expanded_sha256'],'Expanded ROM')
        members = materialize(recipe,kit,clean,expanded)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    # Write a complete archive before exposing the new path, and never replace a player's file.
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        staged=Path(temp)/'assembled.nrm'
        with zipfile.ZipFile(staged,'w') as archive:
            for name,data in members.items():
                entry=zipfile.ZipInfo(name,(1980,1,1,0,0,0))
                archive.writestr(entry,data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
        os.link(staged,args.output)
    print(f'Created {args.output} ({len(members)} verified members).')

if __name__=='__main__':
    main()
