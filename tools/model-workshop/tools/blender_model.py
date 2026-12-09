"""Create an editable native actor, or export a local edit for the offline viewer."""
import argparse
import base64
import json
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector

DRAW_GROUPS = ("Body", "Equipment", "Right_hand_grip", "Right_hand_free")


def to_blender(p):
    x, y, z = p
    return Vector((x, -z, y))


def import_model(source, output):
    rig_info = json.loads(source.with_suffix(".rig.json").read_text())
    vertices, uv, normals, faces = [], [], [], []
    material, group = None, "Body"
    for line in source.read_text().splitlines():
        t = line.split()
        if not t:
            continue
        if t[0] == "v":
            vertices.append(to_blender(map(float, t[1:])))
        elif t[0] == "vt":
            uv.append(tuple(map(float, t[1:])))
        elif t[0] == "vn":
            normals.append(to_blender(map(float, t[1:])).normalized())
        elif t[0] == "usemtl":
            material = t[1]
        elif t[0] == "g":
            group = t[1]
        elif t[0] == "f":
            pairs = [tuple(int(n)-1 for n in corner.split("/")) for corner in t[1:]]
            faces.append((pairs,material,group))
    if len(vertices) != len(rig_info["binding"]):
        raise ValueError("OBJ and rig sidecar have different vertex counts.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    armature = bpy.data.armatures.new(rig_info["title"])
    rig = bpy.data.objects.new("Player rig", armature)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    names = [f"joint_{i:02d}" for i in range(len(rig_info["bones"]))]
    if rig_info["actor"] in ("adventure/krusha", "shared/krusha"):
        names = ["Pelvis", "Torso", "Head", "Jaw", "UpperArm.L", "Forearm.L",
                 "Hand.L", "Fingers.L", "Fingertips.L", "Thumb.L", "UpperArm.R",
                 "Forearm.R", "Equipment.R", "Hand.R", "Fingers.R", "Fingertips.R",
                 "Thumb.R", "Thigh.L", "Shin.L", "Foot.L", "Thigh.R", "Shin.R", "Foot.R"]
    for i, spec in enumerate(rig_info["bones"]):
        bone = armature.edit_bones.new(names[i])
        offset = to_blender(spec["offset"])
        if spec["parent"] != 255:
            bone.parent = armature.edit_bones[names[spec["parent"]]]
            offset += bone.parent.head
        bone.head = offset
        bone.tail = offset + Vector((0, 0, 5))
        bone["native_bone_id"] = i
        bone["motion_track"] = spec["track"]
    bpy.ops.object.mode_set(mode="OBJECT")
    rig["dk64_actor"] = rig_info["actor"]
    rig["original_bone_count"] = len(names)
    # Preserve the native rest pose for validating edited exports.
    for bone in armature.bones:
        bone["original_rest"] = [x for row in bone.matrix_local for x in row]
        bone["original_parent"] = bone.parent["native_bone_id"] if bone.parent else 255
    mesh = bpy.data.meshes.new(source.stem)
    mesh.from_pydata(vertices, [], [[corner[0] for corner in pairs] for pairs,_,_ in faces])
    mesh.update()
    obj = bpy.data.objects.new(rig_info["title"], mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent = rig
    mod = obj.modifiers.new("Native skeleton","ARMATURE")
    mod.object = rig
    vgroups = [obj.vertex_groups.new(name=name) for name in names]
    for i, bone in enumerate(rig_info["binding"]):
        secondary = rig_info.get("blends", {}).get(str(i))
        if secondary:
            other, weight = secondary
            vgroups[other].add([i], weight, "REPLACE")
            vgroups[bone].add([i], 1-weight, "REPLACE")
        else:
            vgroups[bone].add([i], 1.0, "REPLACE")
    layer = mesh.uv_layers.new(name="DK64 UV")
    state = mesh.attributes.new("dk64_draw_state","INT","FACE")
    for name in sorted({mat for _,mat,_ in faces}):
        mat = bpy.data.materials.new(name)
        mesh.materials.append(mat)
        image_path = source.parent.parent/"textures"/(name+".png")
        if name == "shade":
            continue
        mat.use_nodes = True
        tree = mat.node_tree
        image = tree.nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load(str(image_path)); image.image.pack()
        image.interpolation = "Closest"
        shader = tree.nodes.get("Principled BSDF")
        tree.links.new(image.outputs["Color"],shader.inputs["Base Color"])
        tree.links.new(image.outputs["Alpha"],shader.inputs["Alpha"])
    corner_normals = [(0, 0, 0)] * len(mesh.loops)
    for poly, (pairs,mat,group) in zip(mesh.polygons,faces,strict=True):
        poly.material_index = mesh.materials.find(mat)
        state.data[poly.index].value = DRAW_GROUPS.index(group)
        for loop, corner in zip(poly.loop_indices, pairs, strict=True):
            layer.data[loop].uv = uv[corner[1]]
            if len(corner) == 3:
                poly.use_smooth = True
                corner_normals[loop] = normals[corner[2]]
    if normals:
        if hasattr(mesh, "use_auto_smooth"):
            mesh.use_auto_smooth = True
        mesh.normals_split_custom_set(corner_normals)
    rig.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    for area in bpy.context.screen.areas:
        if area.type == "VIEW_3D":
            view = area.spaces.active
            view.overlay.show_overlays = False
            view.shading.color_type = "TEXTURE"
            view.region_3d.view_distance = 410
            view.region_3d.view_location = (0,0,(min(p.z for p in vertices)+max(p.z for p in vertices))/2)
    bpy.ops.wm.save_as_mainfile(filepath=str(output))


def preview_texture(mat):
    if not mat.use_nodes and mat.name == "shade":
        return None
    nodes = [n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image] if mat.use_nodes else []
    if len(nodes) != 1:
        raise ValueError(f"{mat.name} needs one diffuse image for the viewer.")
    image = nodes[0].image
    width,height = image.size
    if not width or not height:
        raise ValueError(f"Missing image for {mat.name}.")
    # Byte images expose stored channel values. Convert linear float paint
    # buffers to display RGB, and flip Blender's bottom-left image origin.
    from array import array
    pixels = array('f',[0])*(width*height*4)
    image.pixels.foreach_get(pixels)
    rgba = bytearray(len(pixels))
    def channel(x):
        x = max(0,min(1,x))
        return 12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055
    for y in range(height):
        for x in range(width):
            p = 4*(y*width+x)
            out = 4*((height-1-y)*width+x)
            for c in range(3):
                value = channel(pixels[p+c]) if image.is_float else pixels[p+c]
                rgba[out+c] = round(255*min(1,max(0,value)))
            rgba[out+3] = round(255*min(1,max(0,pixels[p+3])))
    return [width,height,base64.b64encode(rgba).decode("ascii")]


def export_model(source, output):
    bpy.ops.wm.open_mainfile(filepath=str(source))
    obj, = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    rig = obj.parent
    if not rig or rig.type != "ARMATURE" or not rig.get("dk64_actor"):
        raise ValueError("Open an editable scene created by the workshop.")
    if any(o.matrix_world != Matrix.Identity(4) for o in (obj,rig)):
        raise ValueError("The mesh and rig must be in their original object space. Edit vertices in Edit Mode.")
    indices = {}
    for bone in rig.data.bones:
        parent = bone.parent["native_bone_id"] if bone.parent else 255
        if parent != bone["original_parent"] or max(abs(a-b) for a,b in zip(
            (v for row in bone.matrix_local for v in row),bone["original_rest"]))>1e-5:
            raise ValueError(f"The native rest skeleton changed at {bone.name}.")
        indices[bone.name] = bone["native_bone_id"]
    if sorted(indices.values()) != list(range(rig["original_bone_count"])):
        raise ValueError("A native bone ID is duplicated or missing.")
    mesh = obj.data
    if not mesh.uv_layers.active:
        raise ValueError("The mesh needs an active UV map.")
    # Blender 4.0 fills the split-normal cache on demand; 4.1+ computes it automatically.
    if mesh.has_custom_normals and hasattr(mesh, "calc_normals_split"):
        mesh.calc_normals_split()
    uv = mesh.uv_layers.active.data
    state = mesh.attributes.get("dk64_draw_state")
    mesh.calc_loop_triangles()
    geom,coords,faces,binding,blends,textures = [],{},[],[],[],{}
    for v in mesh.vertices:
        x,z,y = v.co
        geom.append(f"v {x:.8g} {y:.8g} {-z:.8g}")
        weights = sorted(((g.weight,indices[obj.vertex_groups[g.group].name]) for g in v.groups
                          if g.weight>0 and obj.vertex_groups[g.group].name in indices), reverse=True)
        if not 1<=len(weights)<=2:
            raise ValueError(f"Vertex {v.index} has {len(weights)} bone influences. The viewer supports one or two.")
        binding.append(weights[0][1])
        if len(weights)==2:
            blends.append([v.index,weights[1][1],weights[1][0]/sum(w for w,_ in weights)])
    normal_ids = {}
    last_state=last_mat=None
    for tri in mesh.loop_triangles:
        mat = mesh.materials[tri.material_index]
        if mat.name != last_mat:
            if mat.name not in textures:
                preview = preview_texture(mat)
                if preview:
                    textures[mat.name] = preview
            faces.append("usemtl "+mat.name)
            last_mat = mat.name
        draw_state = state.data[tri.polygon_index].value if state else 0
        if draw_state not in range(len(DRAW_GROUPS)):
            raise ValueError("Invalid dk64_draw_state on a face.")
        if draw_state != last_state:
            faces.append("g "+DRAW_GROUPS[draw_state])
            last_state = draw_state
        corners = []
        for v,loop in zip(tri.vertices,tri.loops):
            st = tuple(uv[loop].uv)
            coords.setdefault(st,len(coords)+1)
            corner = f"{v+1}/{coords[st]}"
            if mesh.has_custom_normals and mesh.polygons[tri.polygon_index].use_smooth:
                x, y, z = mesh.corner_normals[loop].vector
                normal = (x, z, -y)
                corner += f"/{normal_ids.setdefault(normal, len(normal_ids) + 1)}"
            corners.append(corner)
        faces.append("f "+" ".join(corners))
    normals = [f"vn {x:.8g} {y:.8g} {z:.8g}" for x,y,z in normal_ids]
    text = "\n".join(geom+[f"vt {u:.8g} {v:.8g}" for u,v in coords]+normals+faces)
    package = dict(format="dk64-model-v1",actor=rig["dk64_actor"],obj=text,binding=binding,blends=blends,textures=textures)
    encoded = json.dumps(package, separators=(",", ":"), allow_nan=False)
    with output.open("x", encoding="utf-8") as file:
        file.write(encoded)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["import","export"])
    parser.add_argument("input",type=Path)
    parser.add_argument("output",type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    dest = args.output.resolve()
    if dest.exists():
        parser.exit(1,f"Output exists: {dest}. Choose another name.\n")
    dest.parent.mkdir(parents=True,exist_ok=True)
    (import_model if args.mode=="import" else export_model)(args.input.resolve(),dest)
