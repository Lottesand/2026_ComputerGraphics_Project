"""Blender batch: import exported castle OBJs and render screenshots.

blender -b --factory-startup -P tools/render_shots.py
Writes out/shots/*.png and prints one summary line.
"""
import os, sys, math
import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "out")
SHOTS = os.path.join(OUT, "shots")
RES = (1280, 720)
SKY = (0.35, 0.55, 0.95)
WATER_ALPHA = 0x96 / 255

def sm64(x, y, z):
    """SM64 units (Y-up) -> Blender metres (Z-up) as the OBJ importer maps them."""
    return Vector((x * 0.01, -z * 0.01, y * 0.01))

# name, obj file, camera pos, look-at, lens(mm) or ('ortho', scale, clip_start)
SHOT_LIST = [
    ("grounds_front", "castle_grounds", sm64(-1328, 400, 4664), sm64(0, 1200, -3000), 24),
    ("grounds_aerial", "castle_grounds", sm64(6500, 4500, 6500), sm64(0, 0, -1500), 28),
    ("grounds_side", "castle_grounds", sm64(-6000, 600, -1500), sm64(0, 1000, -4500), 24),
    ("inside_lobby", "castle_inside", sm64(-1024, 350, 900), sm64(-1024, 450, -1500), 16),
]


def fix_materials():
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        nt = mat.node_tree
        bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if bsdf is None:
            continue
        tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE"), None)
        vc = nt.nodes.new("ShaderNodeVertexColor")
        mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"
        mul.inputs["Factor"].default_value = 1.0
        nt.links.new(vc.outputs["Color"], mul.inputs["B"])
        if tex:
            tex.interpolation = "Closest"                       # N64-ish crisp texels
            if mat.name.endswith("_c"):
                tex.extension = "EXTEND"                        # N64 G_TX_CLAMP
            nt.links.new(tex.outputs["Color"], mul.inputs["A"])
            if mat.name.endswith("_a") or mat.name.endswith("_a_c"):
                nt.links.new(tex.outputs["Alpha"], bsdf.inputs["Alpha"])
            else:
                for l in list(bsdf.inputs["Alpha"].links):
                    nt.links.remove(l)
                bsdf.inputs["Alpha"].default_value = WATER_ALPHA if mat.name.endswith("_water") else 1.0
                if mat.name.endswith("_water"):
                    mat.surface_render_method = "BLENDED"
                    tex.interpolation = "Linear"
        else:
            mul.inputs["A"].default_value = (1, 1, 1, 1)
        nt.links.new(mul.outputs["Result"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 1.0
        if "Specular IOR Level" in bsdf.inputs:
            bsdf.inputs["Specular IOR Level"].default_value = 0.0
        # some baked shading lives in vertex colours: add a little emission so unlit areas read
        nt.links.new(mul.outputs["Result"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 0.35


def setup_scene():
    sc = bpy.context.scene
    for eng in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT"):
        try:
            sc.render.engine = eng; break
        except TypeError:
            pass
    sc.render.resolution_x, sc.render.resolution_y = RES
    sc.render.image_settings.file_format = "PNG"
    sc.view_settings.view_transform = "Standard"
    w = bpy.data.worlds.new("sky"); sc.world = w; w.use_nodes = True
    bg = w.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*SKY, 1); bg.inputs["Strength"].default_value = 1.0
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    sc.collection.objects.link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.clip_end = 2000
    sc.collection.objects.link(cam); sc.camera = cam
    return sc, cam


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc, cam = setup_scene()
    os.makedirs(SHOTS, exist_ok=True)
    loaded = {}
    for lvl in ("castle_grounds", "castle_inside"):
        before = set(bpy.data.objects)
        bpy.ops.wm.obj_import(filepath=os.path.join(OUT, lvl, lvl + ".obj"),
                              forward_axis="NEGATIVE_Z", up_axis="Y")
        loaded[lvl] = [o for o in bpy.data.objects if o not in before]
    fix_materials()
    tris = sum(len(p.vertices) - 2 for objs in loaded.values() for o in objs if o.type == "MESH"
               for p in o.data.polygons)
    done = []
    for name, lvl, pos, look, lens in SHOT_LIST:
        for l, objs in loaded.items():
            for o in objs:
                o.hide_render = (l != lvl)
        cam.location = pos
        cam.rotation_euler = (look - pos).to_track_quat("-Z", "Y").to_euler()
        cam.data.type = "PERSP"; cam.data.lens = lens; cam.data.clip_start = 0.05
        sc.render.filepath = os.path.join(SHOTS, name + ".png")
        bpy.ops.render.render(write_still=True)
        done.append(name)
    print("[render] OK engine=%s shots=%d tris=%d" % (sc.render.engine, len(done), tris))


try:
    main()
except Exception as e:
    import traceback; traceback.print_exc()
    print("[render] FAIL", e)
    sys.exit(1)
