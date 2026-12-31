"""M2 native pickup pilot. Private types never alter native save-bit counts."""
from pathlib import Path
import json, struct, zlib
from barrel_assets import read_file
ROOT=Path(__file__).resolve().parent.parent
PLAN=ROOT/'data/placements/japes-base.json'
POLISH=ROOT/'data/placements/japes-overrides.json'
# Japes pilot registry; the three-object contact proof is preserved under runtime/.
GROUND_SLOTS=tuple(range(10))+tuple(range(13,33))+tuple(range(231,241))
BALLOON_SLOTS=(10,11)
KINDS={'single':(2,13,7100,8),'bunch':(4,43,7201,12),'coin':(6,29,7108,8)}

def plan_pins():
    pins={p['pickup_slot']:p for p in json.loads(PLAN.read_text())['pins'] if 'pickup_slot' in p}
    for slot,change in json.loads(POLISH.read_text())['overrides'].items():
        pins[int(slot)]=dict(pins[int(slot)],xyz=change['xyz'],notes=change['note'])
    return pins

def registry_rows(mid=7):
    if mid is None:
        from campaign_data import ground
        return registry_rows(7)+ground_non_japes()
    if mid!=7:
        from campaign_data import ground
        return ground(mid)
    pins=plan_pins()
    rom=(ROOT/'rom/dk64.z64').read_bytes();setup=read_file(rom,9,7);n=struct.unpack_from('>I',setup)[0]
    used={struct.unpack_from('>H',setup,4+i*48+42)[0] for i in range(n)}
    script=read_file(rom,10,7);refs=set(struct.unpack('>%dH'%(len(script)//2),script[:len(script)//2*2]))
    free=[i for i in range(505,530) if i not in used and i not in refs]+[i for i in range(505) if i not in used and i not in refs]
    assert len(free)>=len(GROUND_SLOTS)
    return [dict(pins[slot],world=0,object_id=free[i],type=KINDS[pins[slot]['kind']][0]) for i,slot in enumerate(GROUND_SLOTS)]

def ground_non_japes():
    from campaign_data import ground
    return [p for p in ground() if p['map']!=7]

def rows(mid=7):
    retired=json.loads(POLISH.read_text())['retired_slots']
    result=[p for p in registry_rows(mid) if p['pickup_slot'] not in retired]
    if mid==7 or mid is None:
        from campaign_data import ground
        current={p['pickup_slot']:p for p in ground(7)}
        for p in result:
            if p['map']!=7:continue
            reviewed=current[p['pickup_slot']]
            assert all(p[k]==reviewed[k] for k in ('object_id','type','kind'))
            p.update(xyz=reviewed['xyz'],notes=reviewed['notes'])
    return result

def balloons(mid=7):
    if mid!=7:
        from campaign_data import balloons as campaign_balloons
        return campaign_balloons(mid)
    from campaign_data import balloons as campaign_balloons
    pins={p['pickup_slot']:p for p in campaign_balloons(7)}
    # Japes has paths0..21. Native path lookup has only26 entries.
    return [dict(pins[slot],world=0,spawner_id=600+i,path_id=22+i) for i,slot in enumerate(BALLOON_SLOTS)]

def prepare(rom_path):
    rom=Path(rom_path).read_bytes();setup=read_file(rom,9,7)
    n=struct.unpack_from('>I',setup)[0]
    ids={struct.unpack_from('>H',setup,4+i*48+42)[0] for i in range(n)}
    for p in rows():assert 0<=p['object_id']<530 and p['object_id'] not in ids
    for kind,(typ,source,first,count) in KINDS.items():
        assert read_file(rom,4,typ)==b''
        for m in range(216):
            data=read_file(rom,9,m)
            if not data:continue
            num=struct.unpack_from('>I',data)[0]
            assert all(struct.unpack_from('>H',data,4+i*48+40)[0]!=typ for i in range(num))
    data=zlib.decompress(rom[0xC29D4:],47)
    # Suction also consults native per-object flag/owner metadata. A free setup
    # ID must not accidentally reuse one of those hardcoded Japes identities.
    special={struct.unpack_from('>H',data,0x80755A20-0x80744460+i*8+2)[0]
             for i in range(113) if data[0x80755A20-0x80744460+i*8]==7}
    special|={struct.unpack_from('>H',data,0x80747D50-0x80744460+i*4+2)[0]
              for i in range(8) if struct.unpack_from('>H',data,0x80747D50-0x80744460+i*4)[0]==7}
    assert not special & {p['object_id'] for p in rows()}
    native=data[0x80753EF0-0x80744460:0x80753EF0-0x80744460+42*20]
    defs=bytearray(native)
    # Only Chunky's green bunch can materialize from the boulder drop (actor 110).
    # The other four Model2 bunches keep their usual owners and pickup behavior.
    for row in range(10, 15):
        owner, actor = struct.unpack_from('>HH', native, row*20+12)
        assert actor == 110 and owner in range(2, 7)
        if owner != 6:
            struct.pack_into('>H', defs, row*20+14, 0)
    for kind,row in [('single',0),('bunch',10),('coin',9)]:
        value=bytearray(native[row*20:(row+1)*20]);struct.pack_into('>H',value,0,KINDS[kind][0]);struct.pack_into('>hh',value,12,7,0);defs+=value
    # M3's dynamic private blueprint; native actor scanning still stops at42.
    blueprint=bytearray(native[26*20:27*20])
    struct.pack_into('>H',blueprint,0,7);struct.pack_into('>hh',blueprint,12,7,0);defs+=blueprint
    gold=bytearray(native[15*20:16*20])
    struct.pack_into('>H',gold,0,9);struct.pack_into('>hh',gold,12,7,0);defs+=gold
    # Private rescue key: native collision/suction metadata, no owner/inventory
    # changes or boss actor conversion. Native actor loop still stops at42.
    from recruitment_keys import MODEL_TYPES
    for typ in MODEL_TYPES:
        key=bytearray(native[25*20:26*20]);struct.pack_into('>H',key,0,typ)
        struct.pack_into('>H',key,14,0) # no native boss actor alias
        defs+=key
    words=struct.unpack('>%dI'%(len(defs)//4),defs)
    header='/* Generated from verified original USA data by build/m2_pickups.py. */\n'
    header+='const u32 m2CollectDefs[%d] = {\n'%len(words)+''.join('0x%08X,%s'%(w,'\n' if i%5==4 else ' ') for i,w in enumerate(words))+'};\n'
    # Six bytes per entry leave boot DMA space for the recruitment QA driver.
    # Both four-bit fields are private C data, never serialized into a save.
    header+='static const struct { u16 slot, object_id; u8 map, type:4, world:4; } m2Pickups[] = {\n'
    for p in registry_rows(None):
        assert 0<=p['map']<256 and p['type'] in (2,4,6) and 0<=p['world']<8
        header+='    {%d,%d,%d,%d,%d},\n'%(p['pickup_slot'],p['object_id'],p['map'],p['type'],p['world'])
    header+='};\n'
    header+='static const struct { u16 slot, spawner_id, map; u8 world; } m2Balloons[] = {\n'+''.join('    {%d,%d,%d,%d},\n'%(p['pickup_slot'],p['spawner_id'],p['map'],p['world']) for p in balloons(None))+'};\n'
    (ROOT/'include/m2_pickups.generated.h').write_text(header)

def patch_setup(filename,mid=7):
    path=Path(filename);data=path.read_bytes();n=struct.unpack_from('>I',data)[0];original=data[4:4+n*48];extra=bytearray()
    for p in rows(mid):
        kind=p['kind'];source=KINDS[kind][1]
        native=read_file((ROOT/'rom/dk64.z64').read_bytes(),9,7)
        template=next(native[4+i*48:4+(i+1)*48] for i in range(struct.unpack_from('>I',native)[0]) if struct.unpack_from('>H',native,4+i*48+40)[0]==source)
        rec=bytearray(template);struct.pack_into('>3f',rec,0,*p['xyz']);struct.pack_into('>HH',rec,40,p['type'],p['object_id']);extra+=rec
    tail=data[4+n*48:];conveyors=struct.unpack_from('>I',tail)[0];offset=4+conveyors*36
    actors=struct.unpack_from('>I',tail,offset)[0];actor_data=tail[offset+4:offset+4+actors*56]
    actor_ids={struct.unpack_from('>H',actor_data,i*56+52)[0] for i in range(actors)}
    native=read_file((ROOT/'rom/dk64.z64').read_bytes(),9,7)
    off=4+struct.unpack_from('>I',native)[0]*48;off+=4+struct.unpack_from('>I',native,off)[0]*36
    template=next(native[off+4+i*56:off+4+(i+1)*56] for i in range(struct.unpack_from('>I',native,off)[0]) if struct.unpack_from('>H',native,off+4+i*56+50)[0]+16==91)
    additions=bytearray()
    for p in balloons(mid):
        assert p['spawner_id'] not in actor_ids
        rec=bytearray(template);struct.pack_into('>3f',rec,0,*p['xyz']);struct.pack_into('>II',rec,16,p['path_id'],6)
        # K.Rool balloon147 is excluded from native permanent-flag allocation.
        # Only the explicitly identified Japes instances use the private handler.
        struct.pack_into('>HH',rec,50,147-16,p['spawner_id']);additions+=rec
    path.write_bytes(struct.pack('>I',n+len(rows(mid)))+original+extra+tail[:offset]+struct.pack('>I',actors+len(balloons(mid)))+actor_data+additions+tail[offset+4+actors*56:])

# Half-axes of the four-point native spline, in world units. The corners
# stay symmetric about the approved spawn. Turn the narrower routes along
# their walls; the first Factory balloon banks between the floor and girders.
BALLOON_AXES = {
    'FA-A01': ((-46, 35, 39), (-50, -16, -46)),
    'FA-A02': ((78, 0, -45), (25, 0, 43)),
    'GA-A01': ((-53, 0, 113), (-14, 0, -6)),
    'GA-A02': ((-52, 0, 74), (-41, 0, -29)),
    'CV-A01': ((0, 0, 125), (-15, 0, 0)),
    'CV-A02': ((100, 0, 9), (-3, 0, 40)),
    'CC-A02': ((10, 0, 110), (-30, 0, 3)),
}

def patch_paths(filename,mid=7):
    path=Path(filename);data=path.read_bytes();count=struct.unpack_from('>H',data)[0]
    if mid==7:assert count==22
    offset=2;ids=set()
    for i in range(count):
        ident,num,_=struct.unpack_from('>3H',data,offset);ids.add(ident);offset+=6+num*10
    assert offset==len(data)
    extra=bytearray()
    for p in balloons(mid):
        assert p['path_id']<26 and p['path_id'] not in ids
        extra+=struct.pack('>3H',p['path_id'],4,0)
        u, v = BALLOON_AXES.get(p['label'], ((90, 0, 0), (0, 0, 50)))
        for a,b in ((-1,-1),(1,-1),(1,1),(-1,1)):
            xyz = [round(center + a*du + b*dv) for center,du,dv in zip(p['xyz'],u,v)]
            extra += struct.pack('>4hBB',0,*xyz,1,0)
    path.write_bytes(struct.pack('>H',count+len(balloons(mid)))+data[2:]+extra)

def payloads(rom):
    result=[]
    for typ,source,first,count in KINDS.values():
        model=bytearray(read_file(rom,4,source));assert len(model)==340
        old=struct.unpack_from('>I',model,0x9C)[0]
        assert struct.unpack_from('>I',model,0xA8)[0]==count
        struct.pack_into('>I',model,0x9C,first);struct.pack_into('>H',model,0x124,first)
        if struct.unpack_from('>H',model,0x2A)[0]==old:struct.pack_into('>H',model,0x2A,first)
        for i in range(count-1):struct.pack_into('>I',model,0xAC+i*4,first+1+i)
        result.append(bytes(model))
    from character_colors import identity_color
    gray=identity_color()[0]
    for index in range(0x112,0x11E):
        native=read_file(rom,7,index);out=bytearray()
        for (value,) in struct.iter_unpack('>H',native):
            r,g,b=(value>>11)&31,(value>>6)&31,(value>>1)&31
            light=min(31,round((.2126*r+.7152*g+.0722*b)*gray/(255*.9278)))
            out+=struct.pack('>H',light<<11|light<<6|light<<1|value&1)
        result.append(bytes(out))
    for index in range(0x16BB,0x16C3):
        native=read_file(rom,25,index);out=bytearray()
        for (value,) in struct.iter_unpack('>H',native):
            r,g,b=(value>>11)&31,(value>>6)&31,(value>>1)&31
            # Native Chunky balloon: green body and gold banana emblem.
            # Keep its yellow/orange texels verbatim; silver only the body.
            if r >= g and g > b:
                out+=struct.pack('>H',value)
                continue
            light=min(31,round((.2126*r+.7152*g+.0722*b)*gray/(255*.9278)))
            out+=struct.pack('>H',light<<11|light<<6|light<<1|value&1)
        result.append(bytes(out))
    assert len(result)==23
    return result

def patch_code(fh,symbols):
    base=0x805FB300
    def word(a):fh.seek(a-base);return int.from_bytes(fh.read(4),'big')
    def patch(a,expected,new):
        assert word(a)==expected,hex(a)
        fh.seek(a-base);fh.write(new.to_bytes(4,'big'))
    # Actor 110 uses the native owner-tinted bouncing drop routine. Its physics
    # and sprite scale match the original; Krusha and other nonowners see it
    # ghosted even before the settled drop becomes a regular green bunch.
    patch(0x806A6574,0x3C0E8080,0x3C048072)  # lui a0, 0x8072
    patch(0x806A6578,0x8DCEBB40,0x24840EBC)  # addiu a0, a0, green bunch sprite
    patch(0x806A657C,0x27BDFFE0,0x08000000 | (0x806A6004 & 0x0FFFFFFF) >> 2)
    patch(0x806A6580,0xAFBF0014,0x24050006)  # delay: a1 = Chunky actor
    # Only the setup constructor's existing ownership classifier call. Native
    #3D rendering and suction use its original per-prop ownership flags.
    patch(0x806322BC,0x0C18CB9D,0x0C000000|(int(symbols['krusharecruitmentkeyowner'],16)&0xFFFFFFF)>>2)
    patch(0x80637AC0,0x0C197402,0x0C000000|(int(symbols['krusharecruitmentkeyalphacall'],16)&0xFFFFFFF)>>2)
    assert word(0x80637AC4)==0x00003025 # preserve native a2=0 delay slot
    # Native2D model2 ownership-opacity call; original routine remains callable.
    patch(0x806380B0,0x0C18E4AF,0x0C000000|(int(symbols['m2pickupopacity'],16)&0xFFFFFFF)>>2)
    # HUD item 12 reads the current world's blueprint twice, for ownership
    # and opacity. Slot 5 in a five-Kong flag range would read the next
    # world's DK flag. Use the same sixth slot as the pause screen and Snide.
    for site in (0x806F8B88, 0x806F8E2C):
        patch(site, 0x0C1CC681, 0x0C000000 | ((int(symbols['krushapauseflagrange'],16) & 0xFFFFFFF) >> 2))
    # Flight allocation, the shared HUD target, and three native release sites.
    for site,original,name in [(0x806F63D8,0x0C1BD4FB,'m2makeflight'),
                               (0x806F6CC8,0x0C1BE05C,'mirrorpickupdestination'),
                               (0x806F5340,0x0C1844C3,'m2freeflight'),
                               (0x806F53C0,0x0C1844C3,'m2freeflight'),
                               (0x806F6DC8,0x0C1844C3,'m2freeflight')]:
        patch(site,original,0x0C000000|(int(symbols[name],16)&0x0FFFFFFF)>>2)
    target=int(symbols['m2collectdefs'],16)
    for h,l,offset in [(0x806F48D0,0x806F48D4,0),(0x806F4E7C,0x806F4E8C,0),(0x806F51C0,0x806F51CC,12),(0x806F5554,0x806F5560,2),(0x806F626C,0x806F6278,0),(0x806F6AC4,0x806F6ACC,0),(0x806F7428,0x806F7448,0),(0x806F7994,0x806F7998,42*20)]:
        hi,lo=word(h),word(l);signed=(lo&65535)-(65536 if lo&32768 else 0)
        assert hi>>26==15 and ((hi&65535)<<16)+signed==0x80753EF0+offset,(hex(h),hex(lo))
        # The actor loop retains its native 42-row bound via its relocated end.
        ptr=target+offset;patch(h,hi,hi&0xFFFF0000|((ptr+32768)>>16&65535));patch(l,lo,lo&0xFFFF0000|ptr&65535)
    patch(0x806F4A8C,0x2401002A,0x24010034)
    # The existing tag-anywhere build already allocates530 model2 slots/map.
    patch(0x80632188,0x0C1CC575,0x0C000000|(int(symbols['m2setuphidden'],16)&0xFFFFFFF)>>2)

    fh.seek(0x806FACE8-base)
    assert fh.read(8)==bytes.fromhex('27bdffe0afbf0014')
    fh.seek(0x806FACE8-base)
    fh.write((0x08000000|(int(symbols['m2hudsprite'],16)&0xFFFFFFF)>>2).to_bytes(4,'big')+bytes(4))

    fh.seek(0x80675810-base)
    assert fh.read(8)==bytes.fromhex('27bdffd0afbf002c')
    fh.seek(0x80675810-base)
    fh.write((0x08000000|(int(symbols['m2actorcollision'],16)&0xFFFFFFF)>>2).to_bytes(4,'big')+bytes(4))
