#!/usr/bin/env python3
"""Create a local recipe, removing every generated game asset and native routine from the template."""
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib
import zipfile

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'installer'))
from assemble import digest

build=root/'build/prototype'
clean=(root/'build/inputs/baserom.us.z64').read_bytes()
expanded=(root/'build/inputs/expanded.z64').read_bytes()
clean_patch=root/'build/inputs/source.bps'
symbols={}
for line in subprocess.check_output(['readelf','-sW',build/'mod.elf'],text=True).splitlines():
    fields=line.split()
    if len(fields)==8 and fields[0].removesuffix(':').isdigit() and fields[6]!='UND':
        symbols[fields[7]]=(int(fields[1],16)-0x81000000,int(fields[2]))
with zipfile.ZipFile(build/'krusha-expansion.nrm') as archive:
    members={n:archive.read(n) for n in archive.namelist()}
template=bytearray(members['mod_binary.bin'])
parts=[]
occupied=set()
def region(name,data,source,**extra):
    if not data:return
    offset,_=symbols[name]
    if template[offset:offset+len(data)]!=data:raise ValueError(name)
    span=range(offset,offset+len(data))
    if occupied.intersection(span):raise ValueError(f'Overlap at {name}')
    occupied.update(span)
    template[offset:offset+len(data)]=bytes(len(data))
    parts.append(dict(name=name,offset=offset,size=len(data),sha256=digest(data),source=source,**extra))
def asset(name):
    if name in mirror_specs:return mirror_specs[name]
    if name=='title':return ['expanded',14,44]
    if name=='arthan_credits':return ['expanded',14,176]
    if name=='snide_board':return ['expanded',27,34]
    if name=='prison_tap':return ['expanded-bytes',0x2118000,2160]
    if name=='prison_cage':return ['expanded',27,222]
    if name.startswith('prisonlock'):return ['expanded',27,192+2*int(name[10:])]
    if name.startswith('locktex'):return ['expanded',27,202+int(name[7:])]
    lobby={'lobby_setup':189,'lobby_script':190,'lobby_pad':191,'lobby_locked':193,'lobby_left':196,'lobby_right':197}
    if name in lobby:return ['expanded',29,lobby[name]]
    if name=='isles_postgame':return ['world-setup',34,'cage','pad','crates']
    if name=='isles_campaign':return ['world-setup',34,'cage','pad']
    if name=='mushroom_full':return ['world-setup',64,'silver']
    if name in ('isles_spawners','lobby_spawners'):return ['encounter-spawners',34 if name=='isles_spawners' else 178]
    if name=='isles_keys':return ['isles-prison-and-keys']
    if name.startswith('prisontex'):return ['expanded',27,149+int(name[9:])]
    if name.startswith('roomtex'):return ['expanded',27,(158,159,160,165,166,167,168,169)[int(name[7:])]]
    if name in ('room_walls','room_floors'):return ['packed-stock',2 if name=='room_walls' else 3,97]
    prison={'prison_shell':(27,147),'room_geo':(27,161),'room_door':(27,163),'room_exits':(23,216),'isles_exits':(23,34)}
    if name in prison:return ['expanded',*prison[name]]
    if name=='key_sound':return ['expanded',27,229]
    for prefix,table,start,stride in [('turnkey',27,212,2),('hintkey',29,278,1),('iconturn',29,0,1),('iconfront',27,224,1),('keymodel',27,177,2),('keypalette',27,187,1),('keyflash',29,200,1)]:
        if name.startswith(prefix):return ['expanded',table,start+stride*int(name[len(prefix):])]
    if name.startswith('skin'):return ['expanded',29,257+int(name[4:])]
    if name.startswith('ledger_bp'):return ['expanded',27,26+int(name[9:])]
    if name.startswith('banana'):return ['expanded',27,10+int(name[6:])]
    if re.fullmatch(r'coin\d+',name):return ['expanded',27,18+int(name[4:])]
    for prefix,mid in [('aztec',38),('factory',26),('galleon',30),('forest',48),('caves',72),('castle',87)]:
        if name==prefix+'_full':return ['world-setup',mid,'cage','pad','silver']
        if name==prefix+'_locked':return ['world-setup',mid,'cage','pad']
        if name==prefix+'_spawners':return ['encounter-spawners',mid]
        if name==prefix+'_paths':return ['expanded',15,mid]
    if name=='japes_paths':return ['expanded',15,7]
    if name=='bunch_model':return ['expanded',27,36]
    if name.startswith('bunch'):return ['expanded',27,38+int(name[5:])]
    if name.startswith('balloon'):return ['expanded',27,50+int(name[7:])]
    if re.fullmatch(r'blueprint\d+',name):return ['expanded',27,26+int(name[9:])]
    if name in ('kasplat','spent_hair','silver_hair','blueprint_model'):
        return ['expanded',27,dict(kasplat=58,spent_hair=59,silver_hair=60,blueprint_model=62)[name]]
    if name.startswith('armor'):return ['expanded',27,71+int(name[5:])]
    if name.startswith('grenade'):return ['expanded',27,131+int(name[7:])]
    if name=='lime_drop':return ['expanded',27,105]
    if name=='homing_drop':return ['expanded',27,122]
    if name.startswith('homing'):return ['expanded',27,106+int(name[6:])]
    if name.startswith('round'):return ['expanded',27,89+int(name[5:])]
    source={'locked_display':(27,170),'locked_silver':(27,171),'locked_exterior':(27,173),'rare_klump':(27,69),'shout_pad':(27,70),'shout0':(27,63),'shout1':(27,64),'candy_text':(12,9),'krusha':(29,255),'silver':(27,35),'coin_model':(27,37),'barrel':(27,0),'face0':(27,1),'face1':(27,2),'cage':(27,88),'demo':(13,0)}
    if name in source:return ['expanded',*source[name]]
    if name=='cranky_text':return ['cranky-text']
    if name=='ring_model':return ['expanded',27,3]
    if name.startswith('ring_tex'):return ['expanded',27,4+int(name[8:])]
    if name=='gold':return ['stock',4,0x74]
    if name=='sale_camera':return ['camera']
    if name=='japes_locked_setup':return ['setup','cage','pad']
    if name=='japes_setup':return ['setup','cage','pad','silver']
    if name=='japes_pad_setup':return ['setup','pad','silver']
    if name=='japes_cage_setup':return ['setup','cage','silver']
    if name=='japes_silver_setup':return ['setup','silver']
    if name=='japes_spawners':return ['encounter-spawners']
    if name in ('victory','voice_left','voice_right'):
        data=(build/(name+'.bin')).read_bytes()
        offset=expanded.index(data)
        return ['expanded-bytes',offset,len(data)]
    raise ValueError(f'Unregistered asset {name}')
mirror_specs=json.loads((build/'mirror-inputs.json').read_text())
for s in sorted(symbols,key=lambda s:s.startswith('asset_mirror_')):
    if s.startswith('asset_'):
        name=s[6:];region(s,(build/(name+'.bin')).read_bytes(),asset(name))
for name in ('krusha_mesh_points','krusha_mesh_groups','scream_left_book','scream_right_book'):
    offset,length=symbols[name]
    data=bytes(template[offset:offset+length])
    region(name,data,['expanded-bytes',expanded.index(data),length])
code_manifest=json.loads((build/'native-inputs.json').read_text())
for name,address in code_manifest:
    offset,length=symbols[name]
    dst=template[offset:offset+length]
    bank,start,end,base=('menu',0xcbe70,0xd4554,0x80024000) if address<0x80500000 else ('global',0x113f0,0xc29d4,0x805fb300)
    local=address-base
    stock=zlib.decompress(clean[start:end],47)[local:local+length]
    fixups=[]
    for i in range(0,length,4):
        old=struct.unpack_from('>I',stock,i)[0]
        new=struct.unpack_from('>I',dst,i)[0]
        if old!=new:
            fixups.append((i,old^new))
    region(name,dst,['native',bank,local,length],relocations=fixups)
dest=root/'build/local-kit';dest.mkdir(parents=True,exist_ok=True)
recipe=dict(clean_sha256=digest(clean),expanded_sha256=digest(expanded),patch_sha256=digest(clean_patch.read_bytes()),members={n:digest(b) for n,b in members.items()},parts=parts)
def write_archive(path, entries):
    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, payload in entries:
            archive.writestr(zipfile.ZipInfo(name), payload,
                             compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)

recipe_file=dest/'krusha.recipe'
write_archive(recipe_file, [
    ('mod-template', template),
    *((name,members[name]) for name in ('mod_syms.bin','mod.json','thumb.png')),
    ('recipe.json', json.dumps(recipe,separators=(',',':'))),
])

version=json.loads(members['mod.json'])['version']
portable=dest/f'krusha-expansion-rekongpiled-v{version}.zip'
write_archive(portable, [
    ('assemble.py', (root/'installer/assemble.py').read_bytes()),
    ('README.md', (root/'installer/README.md').read_bytes()),
    ('krusha.recipe', recipe_file.read_bytes()),
])
print(f'{len(parts)} input regions sourced locally ({len(occupied):,} of {len(template):,} bytes).')
print(portable)
