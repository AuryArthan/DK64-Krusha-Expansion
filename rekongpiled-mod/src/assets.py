"""Generate private mod inputs from the two locally verified ROMs."""
from pathlib import Path
import hashlib, json, os, struct, sys, tomllib, zlib
root = Path(__file__).resolve().parents[1]
out = root/'build/prototype'
stock = (root/'build/inputs/baserom.us.z64').read_bytes()
rom = (root/'build/inputs/expanded.z64').read_bytes()
assert hashlib.sha1(stock).hexdigest() == 'cf806ff2603640a748fca5026ded28802f1f4a50'
assert hashlib.sha256(rom).hexdigest() == '7bdff379b297b5f94dc06ddf187dcb9f9c6bab9b7f05b06000c5abccc9777f9f'
def file(data, tab, index):
    base = 0x101c50
    table = base + struct.unpack_from('>I',data,base+4*tab)[0]
    start, end = struct.unpack_from('>II',data,table+4*index)
    if start >> 31:
        return file(data,tab,struct.unpack_from('>H',data,base+(start & 0x7fffffff))[0])
    payload = data[base+start:base+(end & 0x7fffffff)]
    return zlib.decompress(payload,47) if payload.startswith(b'\x1f\x8b') else payload
# Rebuild from the player's stock ROM and the shared v1.2.0 sources.
# Check the generated resources against the ROM reconstructed from the BPS.
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(os.environ['KRUSHA_ROM_SOURCE'])/'build'))
from adventure_model import payloads as model_payloads
from m2_pickups import payloads as pickup_payloads
from progress_icons import owned_icon_payloads
from barrel_assets import encode_face, make_model, ASSETS
from PIL import Image
bank=model_payloads(stock,file)
assert bank == [file(rom,29,255+i) for i in range(23)]
assets={'krusha':bank[0], 'silver':pickup_payloads(stock)[0]}
assets['title']=file(rom,14,44)
assert len(assets['title']) == 224 * 144 * 2
assets['arthan_credits']=file(rom,14,176)
assert len(assets['arthan_credits']) == 100 * 80 * 2
assets['snide_board']=file(rom,27,34)
assert len(assets['snide_board']) == 240 * 182 // 2
for i in range(21): assets[f'skin{i}']=bank[i+2]
for i,blob in enumerate(owned_icon_payloads(stock,file)[:8]): assets[f'banana{i}']=blob
from m3_progress import patch_weapon_demo, patch_weapon_camera
from krusha_ammo import payloads as ammo_payloads
from m2_pickups import ROOT as expansion
assets['coin_model']=pickup_payloads(stock)[2]
for i,blob in enumerate(owned_icon_payloads(stock,file)[8:16]): assets[f'coin{i}']=blob
for i in range(8): assets[f'ledger_bp{i}'] = file(rom,27,26+i)
ammo=ammo_payloads(stock)
for i in range(16):
    assets[f'round{i}']=ammo[i]
    assets[f'homing{i}']=ammo[17+i]
assets['lime_drop'],assets['homing_drop']=ammo[16],ammo[33]
for name,table,index,patch in [('demo',13,0,patch_weapon_demo),('sale_camera',8,1,patch_weapon_camera)]:
    path=out/(name+'.stock')
    path.write_bytes(file(stock,table,index))
    patch(path)
    assets[name]=path.read_bytes()
    assert assets[name]==file(rom,table,index)
# For Krusha's first weapon demonstration select the appended rail. This room
# copy is requested only when he enters Funky's, and ends with the map load.
camera=bytearray(assets['sale_camera'])
assert struct.unpack_from('>H',camera,0x92)[0]==10
struct.pack_into('>H',camera,0x92,17)
assets['sale_camera']=bytes(camera)
campaign=json.loads((expansion/'data/placements/campaign.json').read_text())
def coins(obj):
    if isinstance(obj,dict):
        if obj.get('map')==7 and obj.get('kind')=='coin': yield obj
        else:
            for v in obj.values(): yield from coins(v)
    elif isinstance(obj,list):
        for v in obj: yield from coins(v)
pins=sorted((p for p in coins(campaign) if 231<=p['pickup_slot']<=233),key=lambda p:p['pickup_slot'])
assert len(pins)==3
(out/'coins.h').write_text('static const float coin_points[3][3]={'+','.join('{'+','.join(map(str,p['xyz']))+'}' for p in pins)+'};\n')
assert assets['coin_model']==file(rom,27,37)
assert all(assets[f'coin{i}']==file(rom,27,18+i) for i in range(8))
assets['barrel']=make_model(file(stock,5,0xc0))[0]
for name, index in [('locked_display',170), ('locked_silver',171), ('locked_exterior',173)]:
    assets[name]=file(rom,27,index)
with Image.open(ASSETS/'krusha-face-64.png') as im:
    assets['face0'],assets['face1']=encode_face(im)
assert assets['silver']==file(rom,27,35)
assert all(assets[f'banana{i}']==file(rom,27,10+i) for i in range(8))
assert [assets[k] for k in ('barrel','face0','face1')] == [file(rom,27,i) for i in range(3)]
assert {k for k,v in assets.items() if not v} == {'skin4','skin5','skin6'}
from krusha_victory import make_script
from recruitment_scene import CAGE_MODEL_TOKEN, KEY_MODEL_TOKEN, MODEL_TOKEN

scene_tokens = {
    'RECRUITMENT_CAGE_MODEL_TOKEN': CAGE_MODEL_TOKEN,
    'RECRUITMENT_TURN_KEY_MODEL_TOKEN': KEY_MODEL_TOKEN,
    'RECRUITMENT_LOCK_MODEL_TOKEN': MODEL_TOKEN,
}
(out/'recruitment_scene.generated.h').write_text(
    ''.join(f'#define {name} {token}\n' for name,token in scene_tokens.items()))
assets['cage']=file(rom,27,88)
assets['gold']=file(stock,4,0x74)
assets['ring_model']=file(rom,27,3)
for i in range(6):assets[f'ring_tex{i}']=file(rom,27,4+i)
assert struct.unpack_from('>6H',assets['ring_model'],0x2fc)==tuple(range(7003,7009))
assets['candy_text']=file(rom,12,9)
assert assets['candy_text'][0]==24
for i in range(2):assets[f'shout{i}']=file(rom,27,63+i)
record=json.loads((expansion/'assets/krusha/scream.json').read_text())
for channel in record['encoded_channels']:
    start=int(channel['rom_address'],16)
    sample=rom[start:start+channel['adpcm_bytes']]
    assert __import__('hashlib').sha256(sample).hexdigest()==channel['adpcm_sha256']
    assets['voice_'+channel['name']]=sample

assets['victory']=make_script(stock)
# Share the barrel scripts with the current ROM checkout. Keep the pinned
# v1.2.0 imports above for assets reconstructed from the published patch.
sys.path.append(str(root.parent/'build'))
from krusha_barrel_motion import header as barrel_motion_header
from fairy_stars import STAR_EDITS, star_word
(out/'barrel-motion.h').write_text(barrel_motion_header(file(stock,13,0)))
world=campaign['worlds'][0]
assert (world['map'],world['gate_id'],world['reward_id'])==(7,498,503)
def records(data):
    return [data[4+i*48:4+(i+1)*48] for i in range(struct.unpack_from('>I',data)[0])]
def object_key(row):
    return struct.unpack_from('>HH',row,40)
setup=file(stock,9,7)
stock_props=records(setup)
assert all(object_key(row)[0] not in (2,6,9,46) and object_key(row)[1] not in (498,503) for row in stock_props)
# Rebuild only these two Japes records from stock templates; verify against the released map.
gate=bytearray(next(row for row in records(file(stock,9,26)) if object_key(row)==(0xd3,33)))
gb=bytearray(next(row for row in stock_props if object_key(row)[0]==0x74))
cx,cy,cz=world['cage']
struct.pack_into('>4f',gate,0,cx,cy,cz,.33)
struct.pack_into('>3f',gate,24,0,0,0)
struct.pack_into('>HH',gate,40,46,498)
struct.pack_into('>4f',gb,0,cx,round(cy-2.27,3),cz,.25)
struct.pack_into('>HH',gb,40,9,503)
released=records(file(rom,9,7))
assert gate in released and gb in released
end=4+48*len(stock_props)
assets['japes_cage_setup']=struct.pack('>I',len(stock_props)+2)+setup[4:end]+gb+gate+setup[end:]
sys.path.insert(0,str(root/'installer'))
from assemble import setup as encounter_setup, japes_spawners, isles_key_setup, resource, cranky_text
assets["cranky_text"]=cranky_text(stock,rom)
assets['isles_keys']=isles_key_setup(stock,rom,True)
assets['prison_tap']=rom[0x2118000:0x2118000+2160]
for group,table,start,count,stride in [('turnkey',27,212,5,2),('hintkey',29,278,80,1),('iconturn',29,0,75,1),('iconfront',27,224,5,1)]:
    for i in range(count):assets[f'{group}{i}']=file(rom,table,start+i*stride)
assets['prison_cage']=file(rom,27,222)
for i in range(5):assets[f'prisonlock{i}']=file(rom,27,192+2*i)
for i in range(10):assets[f'locktex{i}']=file(rom,27,202+i)
assets['prison_shell']=file(rom,27,147)
for i in range(9):assets[f'prisontex{i}']=file(rom,27,149+i)
for i,n in enumerate((158,159,160,165,166,167,168,169)):assets[f'roomtex{i}']=file(rom,27,n)
assets['room_geo']=file(rom,27,161)
assets['room_walls']=resource(stock,2,97,packed=True)
assets['room_floors']=resource(stock,3,97,packed=True)
assets['room_door']=file(rom,27,163)
assets['room_exits']=file(rom,23,216)
assets['isles_exits']=file(rom,23,34)
assert len(assets['room_exits'])==10 and len(assets['isles_exits'])==140
assert assets['isles_exits'][:-10]==file(stock,23,34)
# The official player places its fixed 1,000-entry prop array in host-patch
# RAM. The release's 8 MiB validity test still applies to all actor, wall
# cache and camera allocations. Adapt only the test on the prop array.
shell_source=(expansion/'src/krusha_prison.c').read_text()
stock_check='!valid(objects,count*sizeof(ModelTwoData))'
assert shell_source.count(stock_check)==1
(out/'krusha_prison.c').write_text(shell_source.replace(stock_check,
    '((u32)objects<0x80000000u || (u32)objects>0x81000000u-count*sizeof(ModelTwoData))'))
key_rows=records(assets['isles_keys'])[-5:]
key_header='typedef struct {short type,id;float x,y,z;} IslesKey;\nstatic const IslesKey keys[5]={\n'
for i,row in enumerate(key_rows):
    xyz=struct.unpack_from('>3f',row)
    typ,ident=object_key(row)
    key_header+='    {%d,%d,%.8ff,%.8ff,%.8ff},\n'%(typ,ident,*xyz)
    assets[f'keymodel{i}']=file(rom,27,177+2*i)
    assets[f'keypalette{i}']=file(rom,27,187+i)
for i in range(36):
    pose=file(rom,29,200+i)
    commands,vertices=struct.unpack_from('>2I',pose)
    assert len(pose)==8+commands*8+vertices*16
    display=list(struct.iter_unpack('>2I',pose[8:8+commands*8]))
    assert display[-1]==(0xdf000000,0)
    for op,offset in display:
        if op>>24==1:
            assert offset%16==0 and offset//16+((op>>12)&255)<=vertices
    assets[f'keyflash{i}']=pose
assets['key_sound']=file(rom,27,229)
(out/'isles-keys.h').write_text(key_header+'};\n')
assert encounter_setup(stock,rom)==assets['japes_cage_setup']
# Each reward combination includes the same released pickups and balloon actors.
assets['japes_cage_setup']=encounter_setup(stock,rom,('cage','silver'))
assets['japes_locked_setup']=encounter_setup(stock,rom,('cage','pad'))
assets['japes_silver_setup']=encounter_setup(stock,rom,('silver',))
assets['japes_setup']=encounter_setup(stock,rom,('cage','pad','silver'))
for name,index in {'lobby_setup':189,'lobby_script':190,'lobby_pad':191,'lobby_locked':193,'lobby_left':196,'lobby_right':197}.items():
    assets[name]=file(rom,29,index)
assets['japes_paths']=file(rom,15,7)
assert assets['japes_paths'][2:len(file(stock,15,7))]==file(stock,15,7)[2:]
assets['bunch_model']=file(rom,27,36)
for i in range(12):assets[f'bunch{i}']=file(rom,27,38+i)
for i in range(8):assets[f'balloon{i}']=file(rom,27,50+i)
# Generate the shared world registry from the reviewed v1.2.0 placements.
names=['japes','aztec','factory','galleon','forest','caves','castle','isles']
header='typedef struct {short id,slot,type;float x,y,z;short map;} SilverSpot;\n'
world_header='#ifndef CAMPAIGN_WORLDS_H\n#define CAMPAIGN_WORLDS_H\n'
world_header+='typedef struct {short map,pad_id,gate_id,reward_id,kasplat_id; short bunch,balloon,single,coin; float pad[3],boss[3],cage[3],kasplat[3],balloons[2][3];} CampaignWorld;\n'
world_header+='static const CampaignWorld campaign_worlds[]={\n'
def vector(xyz):return '{'+','.join(str(v) for v in xyz)+'}'
for w,name in zip(campaign['worlds'],names):
    area,mid=w['world'],w['map']
    pins=[p for p in campaign['pins'] if p['world']==area and 'pickup_slot' in p]
    assert len(pins)==(29 if area<7 else 0)
    rows={object_key(row):row for row in records(file(rom,9,mid))}
    clean_rows=[object_key(row) for row in records(file(stock,9,mid))]
    assert not any(t in (2,4,6,7,9,42,46) or ident in (w['pad_id'],w['gate_id'],w['reward_id']) for t,ident in clean_rows)
    if area:
        if mid==34:
            assets['isles_campaign']=encounter_setup(stock,rom,('cage','pad'),34)
            assets['isles_postgame']=encounter_setup(stock,rom,('cage','pad','crates'),34)
            assets['isles_spawners']=japes_spawners(stock,rom,34)
            assets['lobby_spawners']=japes_spawners(stock,rom,178)
            world_header+='    {'+','.join(map(str,[mid,w['pad_id'],w['gate_id'],w['reward_id'],w['kasplat_id'],0,0,0,0]))+','+','.join(vector(w[key]) for key in ('pad','boss','cage','kasplat'))+',{{0},{0}}},\n'
            continue
        if mid==48:assets['mushroom_full']=encounter_setup(stock,rom,('silver',),64)
        for suffix,kinds in [('full',('cage','pad','silver')),('locked',('cage','pad'))]:
            assembled=assets[f'{name}_{suffix}']=encounter_setup(stock,rom,kinds,mid)
            # Every surviving vanilla Model Two record matches the release byte for byte.
            kept=[r for r in records(file(stock,9,mid)) if object_key(r) in rows]
            assert len(kept)==len(clean_rows)-(3 if mid==30 else 0)
            if mid==87:kept=[r for r in kept if object_key(r)!=(497,86)]
            assert records(assembled)[:len(kept)]==kept and all(rows[object_key(r)]==r for r in kept)
        assets[name+'_spawners']=japes_spawners(stock,rom,mid)
        paths=assets[name+'_paths']=file(rom,15,mid)
        old=file(stock,15,mid)
        assert paths[2:len(old)]==old[2:] and int.from_bytes(paths[:2],'big')==int.from_bytes(old[:2],'big')+2
    balloons=[p for p in pins if p['kind']=='balloon']
    raw=file(rom,9,mid);tail=raw[4+48*len(records(raw)):]
    start=4+36*struct.unpack_from('>I',tail)[0]
    actors=[tail[start+4+k*56:start+60+k*56] for k in range(struct.unpack_from('>I',tail,start)[0])]
    for k,p in enumerate(balloons):
        row,=[r for r in actors if struct.unpack_from('>HH',r,50)==(131,600+k)]
        assert row[:12]==struct.pack('>3f',*p['xyz']) and struct.unpack_from('>I',row,16)==(p['path_id'],)
    bases=[]
    for kind,count in [('bunch',3),('balloon',2),('single',15),('coin',9)]:
        slots=sorted(p['pickup_slot'] for p in pins if p['kind']==kind)
        assert slots==(list(range(226,231))+list(range(330,340)) if area==6 and kind=="single" else list(range(slots[0],slots[0]+count)))
        bases.append(slots[0])
    world_header+='    {'+','.join(map(str,[mid,w['pad_id'],w['gate_id'],w['reward_id'],w['kasplat_id'],*bases]))+','+','.join(vector(w[key]) for key in ('pad','boss','cage','kasplat'))+',{'+','.join(vector(p['xyz']) for p in balloons)+'}},\n'
    symbol=name+'_spots' if area else 'spots'
    header+=f'static const SilverSpot {symbol}[]={{\n'
    for p in pins:
        if 'object_id' not in p:continue
        pinrows=rows if p['map']==mid else {object_key(r):r for r in records(file(rom,9,p['map']))}
        assert pinrows[p['type'],p['object_id']][:12]==struct.pack('>3f',*p['xyz'])
        header+='    {%s},\n'%(','.join(map(str,[p['object_id'],p['pickup_slot'],p['type'],*p['xyz'],p['map']])))
    header+='};\n'
header+='static const SilverSpot *const campaign_spots[]={spots,aztec_spots,factory_spots,galleon_spots,forest_spots,caves_spots,castle_spots,0};\n'
(out/'japes-pickups.h').write_text(header)
world_header+='};\n#define CAMPAIGN_COUNT 8\nint campaign_area(int map);\nstatic inline int silver_area(int map){return map==64?4:campaign_area(map); }\nstatic inline int kasplat_area(int map){return map==178?7:map==34?-1:campaign_area(map); }\n'
world_header+='static inline int boss_bit(int w){return 433+w*5;}\nstatic inline int cage_bit(int w){return 434+w*5;}\nstatic inline int snide_bit(int w){return 437+w*5;}\nstatic inline int blueprint_bit(int w){return 473+w;}\n#endif\n'
(out/'campaign-worlds.h').write_text(world_header)
assets['japes_pad_setup']=encounter_setup(stock,rom,('pad','silver'))
assets['japes_spawners']=japes_spawners(stock,rom)
assets['kasplat']=file(rom,27,58)
assets['spent_hair']=file(rom,27,59)
assets['silver_hair']=file(rom,27,60)
assets['blueprint_model']=file(rom,27,62)
for i in range(8):assets[f'blueprint{i}']=file(rom,27,26+i)
(out/'kasplat.h').write_text('#define KASPLAT_X %.4ff\n#define KASPLAT_Y %.4ff\n#define KASPLAT_Z %.4ff\n'%tuple(world['kasplat']))

assets['rare_klump']=file(rom,27,69)
assets['shout_pad']=file(rom,27,70)
for i in range(16):
    assets[f'armor{i}']=file(rom,27,71+i)
    assets[f'grenade{i}']=file(rom,27,131+i)
(out/'encounter.h').write_text(''.join(f'#define {kind}_{axis} {float(v):.5f}f\n' for kind in ('PAD','BOSS') for axis,v in zip('XYZ',world[kind.lower()])))
(out/'cage.h').write_text('#define CAGE_X %.6ff\n#define CAGE_Y %.6ff\n#define CAGE_Z %.6ff\n'%(cx,cy,cz))
n=struct.unpack_from('>I',setup)[0]
assert all(struct.unpack_from('>H', setup, 4+48*i+0x28)[0] not in (2,4,6,7) for i in range(n)), 'Private pickup type overlaps a Japes setup object'
o=4+48*n
o+=4+36*struct.unpack_from('>I',setup,o)[0]
bars=[]
for i in range(struct.unpack_from('>I',setup,o)[0]):
    rec=setup[o+4+56*i:o+4+56*(i+1)]
    if struct.unpack_from('>H',rec,50)[0]+16 in (98,136,137): bars.append(struct.unpack_from('>fff',rec))
print('Japes barrels',bars)
# Place the prototype collectible by the first barrel in the entrance passage.
barrel=min(bars,key=lambda p:p[0])
print('Using',barrel)
(out/'spot.h').write_text('#define BARREL_X %ff\n#define BARREL_Y %ff\n#define BARREL_Z %ff\n'%barrel)
# The diagnostic fixture compares the actual loaded Battle asset against the USA ROM.
stock_actor=file(stock,5,0xda)
digest=2166136261
for value in stock_actor: digest=((digest^value)*16777619)&0xffffffff
(out/'stock-model.h').write_text(f'#define STOCK_MODEL_BYTES {len(stock_actor)}\n#define STOCK_MODEL_FNV 0x{digest:08x}u\n')

# Mirror the geometry the mod supplies itself. Use the released variants where
# the expansion already adapted a monogram, a question mark or the prison.
sys.path.insert(0,str(root/'installer'))
from assemble import mirror_label_data, reverse_geometry
from mirror_labels import correct_labels
from mirror_prints import mark_geometry
mirror_specs={}
def mirror_asset(name, table, released=None):
    source=['mirror-copy','asset_'+name,table] if released is None else ['expanded',*released]
    assets['mirror_'+name]=reverse_geometry(assets[name],table) if released is None else file(rom,*released)
    assert len(assets['mirror_'+name])==len(assets[name])
    mirror_specs['mirror_'+name]=source
for name in ('silver','bunch_model','coin_model','blueprint_model','shout_pad','cage','lime_drop','homing_drop'):
    mirror_asset(name,4)
for name in ('kasplat','rare_klump','locked_display','ring_model'):
    mirror_asset(name,5)
for name,kind,bank,id in [('gold',4,28,221+0x74),('room_geo',1,27,162),
                         ('prison_shell',4,27,148),('prison_cage',5,27,223),
                         ('krusha',5,29,256),('barrel',5,28,1152),
                         ('locked_exterior',5,27,174),
                         ('lobby_pad',4,29,192),('lobby_locked',4,29,194)]:
    mirror_asset(name,kind,(bank,id))
for i in range(5):
    for prefix,kind,start in [('keymodel',4,178),('prisonlock',5,193),('turnkey',5,213)]:
        mirror_asset(f'{prefix}{i}',kind,(27,start+2*i))
mirror_variants=list(mirror_specs)
(out/'mirror-variants.h').write_text('static const struct {u8 *normal, *reflected;} mirror_variants[]={\n'+
    ''.join(f'    {{asset_{key[7:]},asset_{key}}},\n' for key in mirror_variants)+'};\n')

label_files=[]
replacement_labels=[]
for table, count, bank in [(1,221,0),(4,695,221),(5,236,916)]:
    for id in range(count):
        flipped=reverse_geometry(file(stock,table,id),table)
        if not flipped:continue
        labeled=mark_geometry(correct_labels(flipped,table,id),table,id)
        if labeled!=flipped:
            assert labeled==file(rom,28,bank+id),(table,id)
            if len(labeled)==len(flipped):
                label_files.append((table,id))
            else:
                name=f'mirror_replacement_{table}_{id}'
                assets[name]=labeled
                mirror_specs[name]=['expanded',28,bank+id]
                replacement_labels.append((table,id,name))
(out/'mirror-replacements.h').write_text('static const struct {int table,id; struct blob asset;} mirror_replacements[]={\n'+
    ''.join(f'    {{{table},{id},{{asset_{name},sizeof(asset_{name})}}}},\n' for table,id,name in replacement_labels)+'};\n')
assets['mirror_labels']=mirror_label_data(stock,rom,label_files)
mirror_specs['mirror_labels']=['mirror-labels',*label_files]

def mirror_resource(name, bank, id):
    assets[name]=file(rom,bank,id)
    assert assets[name],name
    mirror_specs[name]=['expanded',bank,id]
for prefix, offset, count in [('mirror_print',75,14),('mirror_world',97,57),('mirror_race',154,4),
                              ('mirror_extra',158,29),('mirror_book',245,10),('mirror_door',89,8),
                              ('mirror_lobby_question',187,2),('mirror_lobby_face',198,2),
                              ('mirror_mine',236,6),('mirror_shed',242,3)]:
    for i in range(count):mirror_resource(f'{prefix}{i}',29,offset+i)
mirror_resource('mirror_tiny_cage_setup',29,195)
(out/'mirror-inputs.json').write_text(json.dumps(mirror_specs))

with (out/'assets.S').open('w') as f, (out/'assets.h').open('w') as h:
    f.write('.section .rodata\n')
    for key, blob in assets.items():
        name=out/(key+'.bin'); name.write_bytes(blob)
        f.write(f'.balign 16\n.global asset_{key}\nasset_{key}:\n.incbin "{name}"\n')
        h.write(f'extern unsigned char asset_{key}[{len(blob)}];\n')
    for group,count in [('ring_tex',6),('turnkey',5),('hintkey',80),('iconturn',75),('iconfront',5),('prisonlock',5),('locktex',10),('prisontex',9),('roomtex',8),('skin',21),('banana',8),('coin',8),('ledger_bp',8),('rounds',16),('homing',16),('armor',16),('grenade',16),('bunch',12),('balloon',8),('blueprint',8),('keymodel',5),('keypalette',5),('keyflash',36)]:
        h.write('static const struct blob '+group+'[] = {\n')
        for i in range(count):
            key=('round' if group=='rounds' else group)+str(i)
            h.write(f'{{asset_{key},sizeof(asset_{key})}},\n')
        h.write('};\n')
    for group,count in [('mirror_print',14),('mirror_world',57),('mirror_race',4),('mirror_extra',29),
                        ('mirror_book',10),('mirror_door',8),('mirror_lobby_question',2),
                        ('mirror_lobby_face',2),('mirror_mine',6),('mirror_shed',3)]:
        h.write('static const struct blob '+group+'[] = {\n')
        for i in range(count):
            h.write(f'{{asset_{group}{i},sizeof(asset_{group}{i})}},\n')
        h.write('};\n')
# Generate two original control routines locally, preserving branch offsets and delay
# slots. Only direct game calls and the ROM's existing six-slot adaptations change.
syms=tomllib.loads((root/'upstream/rekongpiled/DK64Syms/dump.toml').read_text())
s=next(s for s in syms['section'] if s['name']=='.global_asm')
functions={v['vram']:v for v in s['functions']}
data=(root/'build/inputs/baserom.us.decompressed.z64').read_bytes()
edits={
0x8063e260:'jal adventure_pad_condition',
0x80684744:'jal spawn_owner_ring',
0x806f69ec:'jal convert_adventure_drops',
0x806f6cc8:'jal mirror_pickup_destination',
0x806f7498:'jal boulder_bunch_owner',0x806f749c:'lh $2,12($19)',
0x806f74a0:'.word 0x10400003',  # An owner of zero goes directly to the shared conversion.

0x806c95fc:'jal prison_exit_bytes',
0x806cb89c:'jal krushaPrisonCrystalDrain',
0x80630d0c:'jal key_draw_model',
0x806f6d94:'jal silver_flight_arrival',0x806f53ac:'jal silver_flight_arrival',
0x80636fa4:"jal streamed_model_texture",
0x806758a4:"jal klump_contact_lookup",
0x806796b0:"jal krusha_actor_contact",
0x806134dc:"jal krusha_load_actor_model",
0x80694014:"jal klump_grenade_color",0x8069403c:"jal klump_grenade_sprite",
0x806193ec:"jal klump_grenade_color",0x806194b8:"jal klump_grenade_sprite",
0x80027c78:'jal shop_title',0x80694a7c:'jal round_sprite',0x80694ba8:'jal round_trail',
0x80683584:'lui $3,%hi(roster)',0x8068358c:'addiu $3,$3,%lo(roster)',
0x806835ec:'lui $15,%hi(stems)',0x806835fc:'lw $15,%lo(stems)($15)',
0x80683620:'jal entry_flag',0x806837d4:'addiu $12,$0,5',0x806837ec:'slti $1,$2,6',
0x806838a8:'jal selection_busy',
0x80683844:'lui $16,%hi(stems)',0x80683848:'addiu $16,$16,%lo(stems)',
0x806839c4:'lui $16,%hi(roster+2)',0x806839e4:'lh $16,%lo(roster+2)($16)'}
# The pause controller's map classifier jumps into its own code. Its 50 table
# entries have just two destinations. Preserve the test with a local branch
# so the relocated controller never jumps back into the original function.
classifier=struct.unpack_from('>50I',data,s['rom']+0x8075ab24-s['vram'])
assert set(classifier)=={0x806a81e0,0x806a81f0}
pause_classify={0x806a81d8:'andi $14,$14,16',0x806a81dc:'.word 0x15c00004'}
# The Adventure copy checks whether any collectible opens the details pages.
# Leave the original Golden Banana total available to its display and callers.
assert struct.unpack_from('>2I',data,s['rom']+0x806a8618-s['vram'])==(0x3c0c8080,0x858cc828)
edits.update({
    0x806f5b80:'jal ammo_drop_model',
    0x806e98a0:'slti $1,$25,6',
    0x8067ed28:'jal crate_owner',0x8067ed30:'nop',
    0x806edd0c:'jal crate_tutorial',
    0x806cb580:'jal animal_zone',0x806cb584:'andi $25,$24,0x800',0x806cb588:'.word 0x13200008',
    0x806d85b0:'jal animal_depth',0x806d85b4:'lwc1 $f12,44($sp)',
    0x806be498:'jal tns_sixth_quota',0x806be49c:'addu $3,$3,$25',
    0x806a842c:'lui $15,%hi(pause_angles)',0x806a8448:'lh $15,%lo(pause_angles)($15)',
    0x806a8a4c:'lui $25,%hi(pause_angles)',0x806a8a58:'lh $25,%lo(pause_angles)($25)',
    0x806a8ab8:'lui $3,%hi(pause_unlocked)',0x806a8abc:'addiu $3,$3,%lo(pause_unlocked)',
    0x806a8b28:'lui $3,%hi(pause_unlocked)',0x806a8b2c:'addiu $3,$3,%lo(pause_unlocked)',
    0x806a8aec:'addiu $12,$25,-682',0x806a8af0:'slti $1,$2,6',
    0x806a8b24:'addiu $4,$0,5',0x806a8b44:'addiu $24,$15,682',
    0x806a8cc8:'jal pause_world_input',0x806a8cf8:'jal pause_world_input',
    0x806a84c8:'jal pause_totals',0x806a84d4:'jal pause_build',0x806a8c74:'jal pause_build',
    0x806a8618:'lui $12,%hi(pause_has_details)',0x806a861c:'lbu $12,%lo(pause_has_details)($12)',
    0x806a8f7c:'jal pause_build',0x806abd58:'jal pause_build',
    0x806abb48:'jal pause_name',
})
# Snide's native renderer draws eight tiles per row. Use the same dimensions,
# board texture and sixth row as the ROM expansion.
snide_board_edits={
    0x80024f8c:(0x24041400,'addiu $4,$0,0x1800'),
    0x80024fa4:(0x0c1cc6aa,'jal snide_board_complete'),
    0x8002525c:(0x3c048002,'lui $4,%hi(snide_board_draw)'),
    0x80025260:(0x248452ac,'addiu $4,$4,%lo(snide_board_draw)'),
    0x80025430:(0x240400a3,'addiu $4,$0,7200'),
    0x80025494:(0x0c1cc676,'jal snide_board_tile'),
    0x800254a8:(0x0c1cc443,'nop'),
    0x800256a0:(0x28610096,'slti $1,$3,180'),
    0x800259e8:(0x24041400,'addiu $4,$0,0x1800'),
}
# Redirect only the primary model request. The game passes variant zero.
assert struct.unpack_from('>2I',data,s['rom']+0x806134dc-s['vram'])==(0x0c184ba4,0x00003025)
# Preserve the collision scan, including both switches. Only the call to
# the common actor handler changes. Verify the call and its delay slot.
assert struct.unpack_from('>2I',data,s['rom']+0x806796b0-s['vram'])==(0x0c19d604,0x02402825)

# Some native functions dispatch through tables of absolute ROM
# addresses. Relocate the tables together with their bodies so the live
# recompiler can resolve every case inside the mod's code section.
relocated_tables=[]
for jump,table,count,reg,entry,label in (
    (0x806796a8,0x807592a4,32,25,0x806794ec,'native_contact_scan'),
    (0x8067971c,0x80759324,7,11,0x806794ec,'native_contact_scan'),
    (0x806f7700,0x8075d958,5,14,0x806f73a0,'adventure_drop_scan'),
    (0x806f5b14,0x8075d938,6,13,0x806f5a48,'native_ammo_crate'),
    (0x8067ee00,0x80759568,22,24,0x8067e784,'native_contact_animals'),
    (0x8067f29c,0x80759620,40,24,0x8067e784,'native_contact_animals'),
    (0x8067f638,0x807596c0,40,14,0x8067e784,'native_contact_animals'),
    (0x8067f77c,0x80759760,40,14,0x8067e784,'native_contact_animals'),
    (0x806ed804,0x8075d410,42,24,0x806ed6b0,'native_enter_animal'),
    (0x806ed824,0x8075d4b8,41,25,0x806ed6b0,'native_enter_animal'),
):
    name=f'native_dispatch_{jump:x}'
    targets=struct.unpack_from(f'>{count}I',data,s['rom']+table-s['vram'])
    assert all(entry<=t<entry+functions[entry]['size'] for t in targets)
    edits[jump-12]=f'lui $1,%hi({name})'
    edits[jump-4]=f'lw ${reg},%lo({name})($1)'
    relocated_tables.append((name,label,entry,targets))

# Redirect the existing overlay callback only in Adventure. The UI provided
# by the host still draws all other pages and the shared carousel background.
edits[0x806a90f8]='lui $4,%hi(pause_draw_categories)'
edits[0x806a9104]='addiu $4,$4,%lo(pause_draw_categories)'

# Speed Mode keeps the pickup jingle and shared native cleanup. Suppress
# only the animation, movement state and cutscene instructions, as in the
# released patch. These edits are applied only to the separate fast routine.
gb_speed_edits={
    0x806efb88: 0x0c18539e,
    0x806efb9c: 0xa1ee0154,
    0x806efba8: 0xa3000155,
    0x806efc0c: 0xa58200e6,
    0x806efc1c: 0x0c189e52,
}
decal_mirror_edits={
    0x8065dfbc:(0x35ce0602,0x35ce0206),
    0x8065dfc4:(0x240f0406,0x240f0604),
}
native_inputs=[]
clone_tables=[]
cloned_dispatch={
    0x8068bbf8:(0x8068bf60,0x80759ee8,14,15),
    0x806bd7b0:(0x806bd7e0,0x8075bbc0,6,14),
}
with (out/'native.S').open('w') as f:
    f.write('.text\n.set noreorder\n.set noat\n')
    for addr,name,extended in [(0x806f73a0,'adventure_drop_scan',True),(0x8063e0d4,'native_prop_script',True),(0x806f544c,'native_ammo_count',False),(0x806f5498,'native_rainbow_ftt',False),(0x806f6e58,'native_crystal_move',False),(0x806f5a48,'native_ammo_crate',True),(0x8067e784,'native_contact_animals',True),(0x806ed6b0,'native_enter_animal',True),(0x806d850c,'native_animal_swim',True),(0x8060dc3c,'native_load_slot',False),(0x8060dec8,'native_save_slot',False),(0x806abe3c,'native_team_totals',False),(0x806be09c,'native_feed',True),(0x80032304,'native_percentage',False),(0x800291cc,'stock_file_card_draw',False),(0x806cb53c,'prison_update_form',True),(0x8066b020,'stock_collision_address',False),(0x806c95d0,'prison_load_exits',True),(0x8060ab48,'stock_copy_pad',False),(0x80630b70,'stock_draw_props',True),(0x806a8158,'pause_control',True),(0x806a8158,'pause_stock_control',False),
                               (0x806abc94,'pause_start_scroll',True),(0x806aba6c,'pause_heading',True),
                               (0x806aa09c,'pause_fraction',False),(0x806ab808,'pause_label',False),
                               (0x806833dc,'entry_six',True),(0x806836d0,'control_six',True),
                               (0x806833dc,'entry_five',False),(0x806836d0,'control_five',False),
                               (0x80682ab4,'layout_five',False),(0x80682e38,'spawn_five',False),(0x80680774,'native_eligible',False),(0x8060b7f0,'native_size',False),(0x806134b4,'native_actor_setup',True),
                               (0x80614a64,'stock_bones',False),(0x806f8278,'stock_gb_count',False),(0x806fa1a4,'stock_gb_group',False),(0x806fb418,'native_gate_total',False),(0x806e9874,'native_camera_six',True),(0x80614ebc,'stock_animation',False),(0x8060d7a8,'stock_refill',False),(0x8066aee4,'stock_inflate_asset',False),(0x805ff4d8,'stock_first_map',False),(0x806efb4c,'stock_gb_victory',False),(0x806efb4c,'fast_gb_victory',False),(0x80025fb4,'stock_offer',False),(0x80025e04,'stock_purchase',False),
                               (0x806f69a8,'stock_flight_update',True),(0x806f5378,'stock_flush_flights',True),(0x80636efc,'stock_model_textures',True),(0x8069084c,'stock_throw',False),(0x80675810,'stock_collide',True),
                               (0x806794ec,'native_contact_scan',True),(0x806f6644,'stock_prop_allowed',False),(0x806f70a8,'stock_pickup_event',False),(0x806b1dd4,'stock_kasplat',False),(0x80731a04,'stock_blueprint_range',False),(0x80731aa8,'stock_flag_count',False),
                               (0x80675dd0,'stock_damage',False),(0x806a5c60,'stock_drop',False),
                               (0x80693ec0,'stock_grenade',True),(0x806192a4,'stock_snack',True),
                               (0x806c9830,'stock_damage_amount',False),(0x806651fc,'stock_walk',False),
                               (0x80740100,'native_pull',False),(0x80602144,'native_private_dma',True),
                               (0x806874ec,'native_fairy_stars',False),
                               (0x806e52d0,'stock_instrument_input',False),(0x806d9940,'stock_instrument_control',False),
                               (0x806f9848,'stock_shop_hud',False),
                               (0x8068bbf8,'stock_sky_yaw',False),(0x8068bbf8,'mirrored_sky_yaw',False),
                               (0x806be09c,'fast_feed',True),
                               (0x806bd7b0,'stock_lumsy_key',False),(0x806bd7b0,'fast_lumsy_key',False),
                               (0x80024000,'stock_snide_sequence',False),
                               (0x80024ef0,'stock_snide_board',False),(0x80024ef0,'six_row_snide_board',False),
                               (0x800252ac,'snide_board_draw',False),
                               (0x805fca94,'stock_camera_matrices',False),(0x8065d994,'stock_decals',False),
                               (0x8065d994,'mirrored_decals',False),(0x806eb0c0,'stock_action',False),
                               (0x8070d8c0,'stock_load_text',False),(0x80027028,'stock_shop_control',False),
                               (0x80027988,'purchase_title',True),(0x80694948,'projectile_behavior',True),(0x806846b4,'native_shockwave',True)]:
        native_inputs.append((name,addr))
        s=next(section for section in syms['section'] if section['name']==('.menu' if addr<0x80500000 else '.global_asm'))
        functions={v['vram']:v for v in s['functions']}
        for other in syms['section']:
            if other['name'] in ('.global_asm','.dk64_boot'):
                for v in other['functions']:functions.setdefault(v['vram'],v)
        f.write(f'.balign 4\n.global {name}\n.type {name},@function\n{name}:\n')
        dispatch=cloned_dispatch.get(addr)
        if dispatch:
            jump,table,count,reg=dispatch
            targets=struct.unpack_from(f'>{count}I',data,s['rom']+table-s['vram'])
            assert all(addr<=target<addr+functions[addr]['size'] for target in targets)
            clone_tables.append((f'{name}_dispatch',name,addr,targets))
        for pc in range(addr,addr+functions[addr]['size'],4):
            w=struct.unpack_from('>I',data,s['rom']+pc-s['vram'])[0]
            if name=='native_fairy_stars' and pc in STAR_EDITS:
                w=star_word(pc,w)
            if name=='native_camera_six' and pc==0x806e98a0:assert w==0x2b210005
            asm=f'.word 0x{w:08x}'
            if w>>26 in (2,3):
                dest=(pc&0xf0000000)|((w&0x3ffffff)<<2)
                if addr<=dest<addr+functions[addr]['size']:
                    sym=f'{name}+{dest-addr}'
                elif dest==0x800268c0: sym='func_multiplayer_800268C0'
                else: sym=functions[dest]['name']
                asm=('jal ' if w>>26==3 else 'j ')+sym
            if name=='fast_gb_victory' and pc in gb_speed_edits:
                assert w==gb_speed_edits[pc],hex(pc)
                asm='nop'
            if name=='mirrored_decals' and pc in decal_mirror_edits:
                before, after=decal_mirror_edits[pc]
                assert w==before,hex(pc)
                asm=f'.word 0x{after:08x}'
            if name=='fast_feed' and pc==0x806be3e0:
                assert w==0x15600099
                asm='nop'
            if dispatch and pc==jump-12:
                asm=f'lui $1,%hi({name}_dispatch)'
            if dispatch and pc==jump-4:
                asm=f'lw ${reg},%lo({name}_dispatch)($1)'
            if name=='fast_lumsy_key' and pc==0x806bdc98:
                assert w==0x14610012
                asm='nop'
            if name=='stock_snide_sequence' and pc==0x80024018:
                assert asm=='jal getLevelIndex'
                asm='jal snide_sequence_world'
            if name in ('six_row_snide_board','snide_board_draw') and pc in snide_board_edits:
                before,asm=snide_board_edits[pc]
                assert w==before,hex(pc)
            if name=='mirrored_sky_yaw' and pc==0x8068bd0c:
                assert w==0x46068201
                asm='.word 0x46103201'
            if name in ('pause_control','pause_stock_control'): asm=pause_classify.get(pc,asm)
            if name=='native_private_dma' and asm=='jal osPiStartDma':
                asm='jal supply_private_page'
            f.write((edits.get(pc,asm) if extended else asm)+'\n')
        f.write(f'.size {name},.-{name}\n')
    f.write('.section .rodata,"a",@progbits\n.balign 4\n')
    for name,label,entry,targets in relocated_tables+clone_tables:
        f.write(f'{name}:\n')
        for target in targets:f.write(f'.word {label}+{target-entry}\n')
(out/'native-inputs.json').write_text(json.dumps(native_inputs))
