"""Blender batch: render Howling Abyss OBJ screenshots (baked-light look, unlit).

blender -b --factory-startup -P tools/render_lol_shots.py
"""
import os, sys, math
import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = (1280, 720)


def lol(x, y, z):
    """LoL units (X east, Y up, Z north) -> Blender metres after the exporter + OBJ import."""
    return Vector((x * 0.01, z * 0.01, y * 0.01))


def mc(x, y, z):
    """Minecraft area blocks (X east, Y up, Z south, origin = area corner) -> Blender."""
    return Vector((x, -z, y))


def ow(x, y, z):
    """Overwatch raw (Y up, metres) -> Blender after OBJ import."""
    return Vector((x, -z, y))


# config: obj, sky, nearest filtering, backface culling, shots (name, camera, look-at, lens mm)
CONFIGS = {
    "howling_abyss": ("howling_abyss", (0.05, 0.07, 0.12), False, False, [
        ("aerial", lol(-1500, 9000, -1500), lol(6500, 0, 6500), 30),
        ("lane_blue", lol(2600, 900, 1600), lol(6500, 0, 6000), 22),
        ("bridge", lol(5200, 700, 5000), lol(7600, 0, 7800), 22),
        ("top_down", lol(6400, 16000, 6400), lol(6400, 0, 6401), 30),
        ("turret_close", lol(4300, 250, 4250), lol(4943, 250, 4929), 24),
        ("base_order", lol(3900, 1100, 3500), lol(2000, 0, 2000), 24),
        ("base_chaos", lol(8800, 1100, 9200), lol(10700, 0, 10600), 24)]),
    "mc_nether": ("mc_nether", (0.25, 0.05, 0.03), True, True, [
        ("aerial", mc(-60, 260, 320), mc(128, 40, 128), 28),
        ("top_down", mc(128, 420, 128), mc(128, 0, 128.01), 30),
        ("fortress", mc(175, 150, 205), mc(128, 65, 128), 28),
        ("cave", mc(40, 60, 40), mc(128, 40, 128), 18)]),
    "ow_kings_row": ("ow_kings_row", (0.04, 0.05, 0.09), False, False, [
        ("aerial", ow(40, 70, 90), ow(-60, 0, -15), 22),
        ("top_down", ow(-60, 130, -15), ow(-60, 0, -14.99), 14),
        ("street_a", ow(10, 3, 40), ow(-40, 4, 0), 20),
        ("aerial_rev", ow(-180, 70, -110), ow(-60, 0, -15), 22)]),
    "ow_ilios_well": ("ow_ilios_well", (0.55, 0.7, 0.9), False, False, [
        ("aerial", ow(-110, 60, -90), ow(-208, 0, -24), 22),
        ("top_down", ow(-208, 160, -24), ow(-208, 0, -23.99), 14),
        ("aerial_rev", ow(-310, 70, -120), ow(-208, 0, -24), 22)]),
}
# lit configs (no baked light in the export): sun (elevation, azimuth deg, colour, strength), sky colour/strength
LIT = {
    "ow_kings_row": ((28, 215), (1.0, 0.82, 0.62), 3.5, (0.35, 0.45, 0.65), 0.9),
    "ow_ilios_well": ((40, 120), (1.0, 0.9, 0.75), 4.5, (0.55, 0.7, 0.95), 1.0),
}
CFG = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "howling_abyss"
NAME, SKY, NEAREST, BACKCULL, SHOT_LIST = CONFIGS[CFG]


def lit_materials():
    """Keep the OBJ importer's Principled BSDF (albedo, alpha, normal map, emission) and multiply AO (map_Ka)."""
    ao = {}
    mtl = os.path.join(ROOT, "out", NAME, NAME + ".mtl"); cur = None
    for line in open(mtl):
        t = line.split()
        if t and t[0] == "newmtl":
            cur = t[1]
        elif t and t[0] == "map_Ka":
            ao[cur] = os.path.join(ROOT, "out", NAME, t[-1])
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        nt = mat.node_tree
        p = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if p is None:
            continue
        p.inputs["Roughness"].default_value = 0.75
        p.inputs["Metallic"].default_value = 0.0
        if "Specular IOR Level" in p.inputs:
            p.inputs["Specular IOR Level"].default_value = 0.3
        base = p.inputs["Base Color"]
        name = mat.name.split(".")[0]
        if base.is_linked and name in ao and os.path.exists(ao[name]):
            src = base.links[0].from_socket
            img = nt.nodes.new("ShaderNodeTexImage"); img.image = bpy.data.images.load(ao[name], check_existing=True)
            img.image.colorspace_settings.name = "Non-Color"
            mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"
            mul.inputs["Factor"].default_value = 1.0
            nt.links.new(src, mul.inputs["A"]); nt.links.new(img.outputs["Color"], mul.inputs["B"])
            nt.links.new(mul.outputs["Result"], base)
        if name.endswith("_a"):
            mat.surface_render_method = "DITHERED"


def lit_scene(sc):
    (elev, azim), col, strength, sky, sky_s = LIT[CFG]
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = strength; sun.data.color = col; sun.data.angle = math.radians(1.5)
    sun.rotation_euler = (math.radians(90 - elev), 0, math.radians(azim))
    sc.collection.objects.link(sun)
    bg = sc.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*sky, 1); bg.inputs["Strength"].default_value = sky_s
    for attr, val in (("use_gtao", True), ("use_shadows", True), ("use_raytracing", True)):
        if hasattr(sc.eevee, attr):
            setattr(sc.eevee, attr, val)
    try:
        sc.view_settings.view_transform = "AgX"
    except TypeError:
        sc.view_settings.view_transform = "Filmic"
OBJ = os.path.join(ROOT, "out", NAME, NAME + ".obj")
SHOTS = os.path.join(ROOT, "out", NAME, "shots")


def fix_materials():
    has_vc = any(o.type == "MESH" and o.data.color_attributes for o in bpy.data.objects)
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        nt = mat.node_tree
        tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE"), None)
        out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
        vc = nt.nodes.new("ShaderNodeVertexColor")
        mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"
        mul.inputs["Factor"].default_value = 1.0
        if has_vc:                                   # OBJs without vertex colours (Overwatch): texture only
            nt.links.new(vc.outputs["Color"], mul.inputs["B"])
        else:
            mul.inputs["B"].default_value = (1, 1, 1, 1)
        emit = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(mul.outputs["Result"], emit.inputs["Color"])
        shader = emit.outputs["Emission"]
        mat.use_backface_culling = BACKCULL
        if tex:
            tex.interpolation = "Closest" if NEAREST else "Linear"
            nt.links.new(tex.outputs["Color"], mul.inputs["A"])
            if mat.name.endswith("_a"):
                tr = nt.nodes.new("ShaderNodeBsdfTransparent")
                mix = nt.nodes.new("ShaderNodeMixShader")
                nt.links.new(tex.outputs["Alpha"], mix.inputs["Fac"])
                nt.links.new(tr.outputs[0], mix.inputs[1]); nt.links.new(shader, mix.inputs[2])
                shader = mix.outputs[0]
                mat.surface_render_method = "DITHERED"
        else:
            mul.inputs["A"].default_value = (1, 1, 1, 1)
        nt.links.new(shader, out.inputs["Surface"])


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    for eng in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT"):
        try:
            sc.render.engine = eng; break
        except TypeError:
            pass
    sc.render.resolution_x, sc.render.resolution_y = RES
    sc.view_settings.view_transform = "Standard"
    w = bpy.data.worlds.new("sky"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (*SKY, 1)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.clip_end = 5000; cam.data.clip_start = 0.1
    sc.collection.objects.link(cam); sc.camera = cam
    folder = os.path.dirname(OBJ)
    for fn in sorted(os.listdir(folder)):          # main OBJ plus extras (e.g. *_structures.obj)
        if fn.endswith(".obj"):
            bpy.ops.wm.obj_import(filepath=os.path.join(folder, fn), forward_axis="NEGATIVE_Z", up_axis="Y")
    if CFG in LIT:
        lit_materials(); lit_scene(sc)
    else:
        fix_materials()
    os.makedirs(SHOTS, exist_ok=True)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    tris = sum(len(p.vertices) - 2 for o in meshes for p in o.data.polygons)
    has_col = sum(1 for o in meshes if o.data.color_attributes)
    for name, pos, look, lens in SHOT_LIST:
        cam.location = pos
        cam.rotation_euler = (look - pos).to_track_quat("-Z", "Y").to_euler()
        cam.data.lens = lens
        sc.render.filepath = os.path.join(SHOTS, name + ".png")
        bpy.ops.render.render(write_still=True)
    print("[render] OK shots=%d tris=%d meshes=%d with_colors=%d" % (len(SHOT_LIST), tris, len(meshes), has_col))


try:
    main()
except Exception as e:
    import traceback; traceback.print_exc()
    print("[render] FAIL", e); sys.exit(1)
