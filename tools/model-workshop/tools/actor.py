"""Decode playable DK64 US actors, display lists and RGBA5551 textures."""
import struct
import zlib

from PIL import Image

TABLE_BASE = 0x101C50


def resource(rom, table, index):
    def u32(pos):
        return struct.unpack_from(">I", rom, pos)[0]

    base = TABLE_BASE + u32(TABLE_BASE + 4 * table)
    count = u32(TABLE_BASE + 4 * (32 + table))
    visited = set()
    while 0 <= index < count and index not in visited:
        visited.add(index)
        start = u32(base + 4 * index)
        if start & 0x80000000:
            index = struct.unpack_from(">H", rom, TABLE_BASE + (start & 0x7fffffff))[0]
            continue
        end = u32(base + 4 * (index + 1)) & 0x7fffffff
        if not 0 <= start < end <= len(rom) - TABLE_BASE:
            raise ValueError(f"Invalid resource range at {table}:{index}.")
        data = rom[TABLE_BASE + start:TABLE_BASE + end]
        return zlib.decompress(data, 47) if data.startswith(b"\x1f\x8b") else data
    raise ValueError(f"Missing or cyclic resource at {table}:{index}.")


def extract_image(rom, index, width, height, preswapped):
    raw = resource(rom, 25, index)
    assert len(raw) >= width * height * 2
    data = bytearray(raw[:width * height * 2])
    if preswapped:
        # A zero-DXT block load already has TMEM's odd-row word swap on disk.
        # For RGBA16 each 64-bit group contains two pairs of pixels.
        stride = width * 2
        assert stride % 8 == 0
        for row in range(1, height, 2):
            for p in range(row * stride, (row + 1) * stride, 8):
                data[p:p+8] = data[p+4:p+8] + data[p:p+4]
    return rgba_image(data, width, height)


def rgba_image(data, width, height):
    image = Image.new("RGBA", (width, height))
    image.putdata([tuple(((v >> s) & 31) * 255 // 31 for s in (11, 6, 1))
                   + (255 * (v & 1),) for v, in struct.iter_unpack(">H", data)])
    return image


def adventure_krusha(rom, donor):
    if len(rom) < TABLE_BASE + 256 or rom[:4] != bytes.fromhex("80371240"):
        raise ValueError("Use a big-endian Krusha Expansion patched ROM (.z64).")
    count, = struct.unpack_from(">I", rom, TABLE_BASE + 4 * (32 + 29))
    if count <= 255:
        raise ValueError("This ROM has no separate Adventure Krusha. Use the base ROM alone for the stock library.")
    actor = resource(rom, 29, 255)
    if actor[32:34] != bytes((23, 1)):
        raise ValueError("Unrecognized Adventure Krusha actor header.")
    if actor[40:44] == b"K40!":
        return Stage40(rom, actor)
    # The rigid model reuses Multiplayer Krusha's entire joint table.
    def joints(data):
        base, _, address = struct.unpack_from(">3I", data)
        start = 40 + address - base
        return data[start:start + 23 * 16]
    if count <= 277 or joints(actor) != joints(donor):
        raise ValueError("Unrecognized Adventure Krusha skeleton or texture bank.")
    return RigidKrusha(rom, actor)


class RigidKrusha:
    """Stock joint palette with private RGBA16 textures in table 29."""
    def __init__(self, rom, actor):
        self.rom = rom
        self.actor = actor

    def image(self, token, ci_width, width, height):
        if ci_width or not 10000 <= token <= 10020 or 10004 <= token <= 10006:
            raise ValueError(f"Unsupported Adventure Krusha texture {token}.")
        pixels = resource(self.rom, 29, 257 + token - 10000)
        if len(pixels) != width * height * 2:
            raise ValueError(f"Texture {token} does not match its {width} by {height} display tile.")
        return rgba_image(pixels, width, height)


class Stage40:
    """The Adventure-only K40! actor, its texture bank, and its blend recipes."""

    def __init__(self, rom, actor):
        self.rom = rom
        self.actor = actor
        count = struct.unpack_from(">I", self.actor, 48)[0]
        start = 56 + 23 * 12
        self.recipes = list(struct.iter_unpack(">4B", self.actor[start:start+4*count]))
        if len(self.recipes) != count or any(a >= 23 or b >= 23 or not 0 < k < 32 for a,b,k,_ in self.recipes):
            raise ValueError("Invalid stage 40 bone blends.")
        self.palette = resource(rom, 29, 276)
        if len(self.palette) != 512:
            raise ValueError("Missing stage 40 skin palette.")

    def image(self, token, ci_width, width, height):
        if not 10000 <= token < 10019:
            raise ValueError(f"Unknown stage 40 texture token {token}.")
        pixels = resource(self.rom, 29, 257 + token - 10000)
        if ci_width:
            width, remainder = ci_width, len(pixels) % ci_width
            if remainder:
                raise ValueError("Invalid indexed atlas dimensions.")
            height = len(pixels) // width
            colors = [self.palette[i:i+2] for i in range(0,512,2)]
            pixels = b"".join(colors[i] for i in pixels)
        if len(pixels) != width*height*2:
            raise ValueError("Invalid stage 40 texture dimensions.")
        return rgba_image(pixels, width, height)


def draw_group(actor, section, material, corners, free_hand_materials, low_chunky):
    if actor == "diddy":
        # Each pistol has its own section. The hands stay on the base mesh.
        return "Equipment" if section in (7, 8) else "Body"
    equipped, free = (7, 8) if actor == "krusha" else (8, 7)
    if section == free:
        return "Right_hand_free"
    if section == equipped:
        # Donkey and Chunky also draw fur on the back of their gripping hands.
        is_hand = material in free_hand_materials or (actor, material) in {
            ("donkey", "tex_0E65"), ("chunky", "tex_0EB4")}
        return "Right_hand_grip" if is_hand else "Equipment"
    # Multiplayer Chunky has the section 7 end marker but no opening branch.
    # The four finger/hand joints uniquely identify his open hand and wrist seam.
    if low_chunky and any(12 <= bone <= 15 for (_, bone), _ in corners):
        return "Right_hand_free"
    return "Body"


def export_actor(path, data, rom, textures, extension=None):
    base = struct.unpack_from(">I", data)[0]

    def offset(pos):
        return struct.unpack_from(">I", data, pos)[0] - base + 40

    end = offset(4)
    start = offset(end)
    centers = {255: (0, 0, 0)}
    bones = []
    for index in range(data[32]):
        parent, local, master, _, *delta = struct.unpack_from(">4B3f", data, offset(8) + 16 * index)
        if local != index:
            raise ValueError("Unsupported bone order")
        bones.append(dict(parent=parent, track=master, offset=delta))
        centers[local] = tuple(a + b for a, b in zip(centers[parent], delta))

    pos = offset(16)
    group_count, = struct.unpack_from(">H", data, pos)
    pos += 2
    dynamic = {}
    for _ in range(group_count):
        frames, segment, layers = struct.unpack_from(">3H", data, pos)
        pos += 6
        dynamic[segment] = struct.unpack_from(f">{frames * layers}H", data, pos)
        pos += 2 * frames * layers
    cache, verts, uvs, faces = {}, set(), {}, []
    bone = geom = tile = texture = 0
    preswapped = False
    combiner = None
    loaded = set()
    lit_slots = {}
    normals = {}
    face_normals = []
    section = ci_width = 0
    for a, b in struct.iter_unpack(">II", data[start:end]):
        op = a >> 24
        if op == 0xDA:
            bone = (b & 0xFFFFFF) // 64
        elif op == 0x01:
            count = (a >> 12) & 255
            first = (a & 255) // 2 - count
            for j in range(count):
                key = ((b & 0xFFFFFF) // 16 + j, bone)
                cache[first + j] = key
                verts.add(key)
                lit_slots[first + j] = isinstance(extension, RigidKrusha) and bool(geom & 0x20000)
        elif a == 0xDE010000:
            section = b >> 24
        elif a == 0:
            section = 0
        elif op == 0xFD:
            texture = b
            ci_width = ((a & 0xFFF) + 1) if a >> 16 == 0xFD48 else 0
        elif op == 0xF3:  # G_LOADBLOCK, low 12 bits are DXT
            preswapped = (b & 0xFFF) == 0
        elif op == 0xF5 and b >> 24 == 0:
            tile = b
        elif op == 0xFC:
            combiner = (a, b)
        elif op == 0xD9:
            geom = (geom & (a & 0xFFFFFF)) | b
        elif op in (5, 6):
            mapped = combiner != (0xFCFFFFFF, 0xFFFE793C)
            material = "shade"
            if mapped:
                indices = dynamic[texture >> 24] if texture >> 24 else (texture,)
                width = 1 << (tile >> 4 & 15)
                height = 1 << (tile >> 14 & 15)
                material = f"tex_{indices[0]:04X}"
                for index in indices:
                    if index not in textures:
                        if extension:
                            textures[index] = extension.image(index, ci_width, width, height)
                        else:
                            textures[index] = extract_image(rom, index, width, height, preswapped)
                    if ci_width:
                        width, height = textures[index].size
                    assert textures[index].size == (width, height)
                loaded.add(indices[0])
            for tri in ([a, b] if op == 6 else [a]):
                corners = []
                normal_ids = []
                for shift in (16, 8, 0):
                    slot = (tri >> shift & 255) // 2
                    key = cache[slot]
                    p = 40 + 16 * key[0]
                    normal = None
                    if lit_slots[slot]:
                        n = struct.unpack_from(">3b", data, p + 12)
                        normal = normals.setdefault(n, len(normals) + 1)
                    normal_ids.append(normal)
                    if not mapped:
                        uv = (0., 0.)
                    elif geom & 0x40000:
                        # The RSP generates these in camera space. Bake a front-view
                        # sphere map for applications which only take fixed OBJ UVs.
                        nx, ny = struct.unpack_from(">bb", data, p + 12)
                        uv = ((max(-127,nx) / 127 + 1) / 2, (max(-127,ny) / 127 + 1) / 2)
                        uv = tuple(max(0.5/n, min(1-0.5/n, v)) for v,n in zip(uv,(width,height)))
                    else:
                        s, t = struct.unpack_from(">hh", data, p + 8)
                        u, v = s / (32 * width), t / (32 * height)
                        if tile >> 8 & 2:
                            u = max(0.5/width, min(1-0.5/width, u))
                        if tile >> 18 & 2:
                            v = max(0.5/height, min(1-0.5/height, v))
                        uv = (u, 1 - v)
                    corners.append((key, uvs.setdefault(uv, len(uvs) + 1)))
                faces.append((section, material, corners))
                face_normals.append(normal_ids)

    order = sorted(verts)
    vert_ids = {k: i for i, k in enumerate(order, 1)}
    lines = ["# DK64 bind pose with all equipment sections. Y up.", f"mtllib {path.stem}.mtl", f"o {path.stem}"]
    binding, blends = [], {}
    for vertex, (index, bone) in enumerate(order):
        xyz = struct.unpack_from(">hhh", data, 40 + 16 * index)
        if bone >= len(bones):
            if not isinstance(extension, Stage40) or bone-len(bones) >= len(extension.recipes):
                raise ValueError(f"Unrecognized animation matrix {bone}.")
            # Virtual matrices operate on vertices already in global bind space.
            primary, secondary, k, _ = extension.recipes[bone-len(bones)]
            binding.append(primary)
            blends[vertex] = [secondary, k/32]
        else:
            binding.append(bone)
            xyz = [a+b for a,b in zip(xyz, centers[bone])]
        lines.append("v " + " ".join(f"{n:.6f}" for n in xyz))
    lines.extend(f"vt {u:.7f} {v:.7f}" for u,v in uvs)
    lines.extend("vn " + " ".join(f"{n / 127:.7f}" for n in values) for values in normals)
    prev = None
    previous_group = None
    actor = path.stem
    free_section = 8 if actor == "krusha" else 7
    hand_materials = {m for section,m,_ in faces if section == free_section}
    low_chunky = actor == "chunky" and path.parent.name == "multiplayer_low_poly"
    if low_chunky:
        hand_materials.add("tex_0E64")
    for (section, material, corners), normal_ids in zip(faces, face_normals):
        group = draw_group(actor, section, material, corners, hand_materials, low_chunky)
        if group != previous_group:
            lines.append("g "+group)
            previous_group = group
        if prev != material:
            lines.append("usemtl " + material)
            prev = material
        fields = [f"{vert_ids[key]}/{uv}" + (f"/{n}" if n else "")
                  for (key, uv), n in zip(corners, normal_ids)]
        lines.append("f " + " ".join(fields))
    path.with_suffix(".obj").write_text("\n".join(lines)+"\n")
    mtl = ["newmtl shade", "Kd 0.9 0.9 0.9", "illum 1"]
    for index in sorted(loaded):
        name = f"tex_{index:04X}"
        mtl.extend(["", "newmtl "+name, "Kd 1 1 1", "illum 1", f"map_Kd ../textures/{name}.png"])
        if textures[index].getchannel("A").getextrema()[0] == 0:
            mtl.append(f"map_d ../textures/{name}_alpha.png")
    path.with_suffix(".mtl").write_text("\n".join(mtl)+"\n")
    return bones, binding, blends, loaded
