"""SM64 decomp level source + ROM -> OBJ/MTL/PNG exporter (castle grounds / castle inside).

Usage:  python -I tools/sm64_castle_export.py
Reads   ext/sm64 (decomp source, data only — nothing from it is executed) and rom/baserom.*.z64
Writes  out/<level>/<level>.obj, .mtl, textures/*.png
"""
import json, os, re, struct, sys, time
from PIL import Image

# ---------------- config ----------------
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.join(ROOT, "ext", "sm64")
ROM_PATH = os.path.join(ROOT, "rom", "baserom.us.z64")   # actual dump is JP; name is irrelevant
VERSION = "jp"                                          # key into assets.json
DEFINES = {"VERSION_JP": 1}
SCALE = 0.01                                            # SM64 units -> metres (≈100 units / m)
OUT = os.path.join(ROOT, "out")
LEVELS = {
    # level name -> list of (object name, area number)
    "castle_grounds": [("grounds", 1)],
    "castle_inside": [("floor1", 1), ("upper", 2), ("basement", 3)],
}
SHARED_TEX_FILES = ["bin/outside.c", "bin/inside.c", "bin/segment2.c"]
ACTOR_FILES = ["actors/common1.c"]             # door + tree models
ACTOR_GEO_FILES = ["actors/common1_geo.c"]
# placed objects to bake into the OBJ: model-name regex -> category (first match wins)
# animated models posed at one frame: model -> (anim values array, anim index array, frame)
OBJECT_ANIMS = {"MODEL_CASTLE_GROUNDS_FLAG": ("castle_grounds_seg7_animvalue_flags",
                                              "castle_grounds_seg7_animindex_flags", 0)}
OBJECT_CATEGORIES = [(r"FLAG", "flags"), (r"TREE", "trees"), (r"DOOR", "doors"),
                     (r"LEVEL_GEOMETRY", "extra_geo")]
BILLBOARD_BEHAVIORS = {"bhvTree"}              # drawn as camera-facing sprites in game -> crossed quads
WATER_TEXTURE = "texture_waterbox_water"
WATER_ALPHA = 0x96 / 255
WATER_UV_UNITS = 512                           # world units per texture repeat (approximation)
ALPHA_LAYERS = {"LAYER_ALPHA", "LAYER_TRANSPARENT", "LAYER_TRANSPARENT_DECAL",
                "LAYER_TRANSPARENT_INTER"}
# ----------------------------------------


def preprocess(path, defines, seen=None):
    """Tiny C preprocessor: #include "*.c" (follows), #ifdef/#ifndef/#if/#elif/#else/#endif.
    Missing includes (generated texture .inc.c) become __INC__("path") markers."""
    out = []
    full = os.path.join(REPO, path)
    text = open(full, encoding="utf-8", errors="replace").read()
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    stack = []  # (active, taken)

    def active():
        return all(a for a, _ in stack)

    def ev(expr):
        e = re.sub(r"defined\s*\(\s*(\w+)\s*\)", lambda m: str(int(m.group(1) in defines)), expr)
        e = re.sub(r"defined\s+(\w+)", lambda m: str(int(m.group(1) in defines)), e)
        e = e.replace("||", " or ").replace("&&", " and ")
        e = re.sub(r"!(?!=)", " not ", e)
        e = re.sub(r"\b[A-Za-z_]\w*\b", lambda m: m.group(0) if m.group(0) in ("or", "and", "not")
                   else str(defines.get(m.group(0), 0)), e)
        return bool(eval(e, {"__builtins__": {}}))

    for line in text.splitlines():
        line = line.split("//")[0]
        s = line.strip()
        if s.startswith("#"):
            d = s[1:].strip()
            if d.startswith("ifdef"):
                c = d[5:].strip() in defines; stack.append((c, c))
            elif d.startswith("ifndef"):
                c = d[6:].strip() not in defines; stack.append((c, c))
            elif d.startswith("if"):
                c = ev(d[2:]); stack.append((c, c))
            elif d.startswith("elif"):
                _, taken = stack.pop(); c = (not taken) and ev(d[4:]); stack.append((c, taken or c))
            elif d.startswith("else"):
                _, taken = stack.pop(); stack.append((not taken, True))
            elif d.startswith("endif"):
                stack.pop()
            elif d.startswith("include") and active():
                m = re.match(r'include\s+"([^"]+)"', d)
                if not m:
                    continue
                inc = m.group(1)
                cand = [inc, os.path.join(os.path.dirname(path), inc)]
                hit = next((c for c in cand if os.path.isfile(os.path.join(REPO, c))), None)
                if hit and hit.endswith(".c"):
                    out.append(preprocess(hit.replace("\\", "/"), defines))
                elif not hit:
                    out.append('__INC__("%s")' % inc)
            continue
        if active():
            out.append(line)
    return "\n".join(out)


def split_calls(body, pattern=r"gs\w+"):
    """Yield (macro, [args]) for macros matching pattern, with balanced parentheses."""
    i = 0
    rx = re.compile(r"\b(%s)\s*\(" % pattern)
    while True:
        m = rx.search(body, i)
        if not m:
            return
        depth, j, start = 1, m.end(), m.end()
        args, cur = [], start
        while depth:
            ch = body[j]
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
            elif ch == "," and depth == 1:
                args.append(body[cur:j].strip()); cur = j + 1
            j += 1
        last = body[cur:j - 1].strip()
        if last:
            args.append(last)
        yield m.group(1), args
        i = j


def cnum(s):
    s = s.strip()
    return int(s, 16) if s.lower().startswith(("0x", "-0x")) else int(s)


def cexpr(s, env):
    e = re.sub(r"\b[A-Za-z_]\w*\b", lambda m: str(env.get(m.group(0), 0)), s)
    return int(eval(e, {"__builtins__": {}}))


def parse_level_source(text, db):
    for m in re.finditer(r"(\w+)\s*\[\]\s*=\s*\{\s*__INC__\(\"([^\"]+)\"\)", text):
        db["tex"][m.group(1)] = m.group(2)
    num = r"(-?(?:0x[0-9a-fA-F]+|\d+))"
    vre = re.compile(r"\{\{\{\s*%s,\s*%s,\s*%s\},\s*\w+,\s*\{\s*%s,\s*%s\},\s*\{\s*%s,\s*%s,\s*%s,\s*%s\}\}\}"
                     % ((num,) * 9))
    for m in re.finditer(r"Vtx\s+(\w+)\s*\[\]\s*=\s*\{(.*?)\};", text, re.S):
        db["vtx"][m.group(1)] = [tuple(cnum(x) for x in v.groups()) for v in vre.finditer(m.group(2))]
    for m in re.finditer(r"Gfx\s+(\w+)\s*\[\]\s*=\s*\{(.*?)\};", text, re.S):
        db["gfx"][m.group(1)] = list(split_calls(m.group(2)))
    for m in re.finditer(r"[su]16\s+(\w+)\s*\[\]\s*=\s*\{(.*?)\};", text, re.S):
        db.setdefault("arr", {})[m.group(1)] = [cnum(v) for v in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", m.group(2))]


# ---------------- ROM side ----------------
def mio0_decode(rom, off):
    if rom[off:off + 4] != b"MIO0":
        return None
    size, comp_off, raw_off = struct.unpack(">III", rom[off + 4:off + 16])
    out = bytearray()
    bits_p, comp_p, raw_p = off + 16, off + comp_off, off + raw_off
    bit_buf, bit_n = 0, 0
    while len(out) < size:
        if bit_n == 0:
            bit_buf = struct.unpack(">I", rom[bits_p:bits_p + 4])[0]; bits_p += 4; bit_n = 32
        bit = bit_buf & 0x80000000; bit_buf = (bit_buf << 1) & 0xFFFFFFFF; bit_n -= 1
        if bit:
            out.append(rom[raw_p]); raw_p += 1
        else:
            v = struct.unpack(">H", rom[comp_p:comp_p + 2])[0]; comp_p += 2
            length = (v >> 12) + 3; dist = (v & 0xFFF) + 1
            for _ in range(length):
                out.append(out[-dist])
    return bytes(out)


def decode_texture(data, fmt, w, h):
    img = Image.new("RGBA", (w, h))
    px = []
    if fmt == "rgba16":
        for i in range(w * h):
            v = (data[2 * i] << 8) | data[2 * i + 1]
            px.append((((v >> 11) & 31) * 255 // 31, ((v >> 6) & 31) * 255 // 31,
                       ((v >> 1) & 31) * 255 // 31, 255 if v & 1 else 0))
    elif fmt == "rgba32":
        px = [tuple(data[4 * i:4 * i + 4]) for i in range(w * h)]
    elif fmt == "ia16":
        px = [(data[2 * i],) * 3 + (data[2 * i + 1],) for i in range(w * h)]
    elif fmt == "ia8":
        for i in range(w * h):
            b = data[i]; it = (b >> 4) * 17; px.append((it, it, it, (b & 15) * 17))
    elif fmt == "ia4":
        for i in range(w * h):
            n = (data[i // 2] >> (4 if i % 2 == 0 else 0)) & 15
            it = (n >> 1) * 255 // 7; px.append((it, it, it, 255 if n & 1 else 0))
    elif fmt == "i8":
        px = [(data[i],) * 3 + (data[i],) for i in range(w * h)]
    elif fmt == "i4":
        for i in range(w * h):
            n = ((data[i // 2] >> (4 if i % 2 == 0 else 0)) & 15) * 17; px.append((n, n, n, n))
    else:
        raise ValueError(fmt)
    img.putdata(px)
    return img


class TexStore:
    def __init__(self, rom, assets):
        self.rom, self.assets, self.cache, self.mio = rom, assets, {}, {}

    def get(self, inc_path):
        """inc_path like levels/x/0.rgba16.inc.c -> PIL image or None."""
        if inc_path in self.cache:
            return self.cache[inc_path]
        png = inc_path[:-len(".inc.c")] + ".png"
        a = self.assets.get(png)
        img = None
        if a and VERSION in a[3]:
            w, h, size = a[0], a[1], a[2]
            blk, inner = a[3][VERSION]
            if blk not in self.mio:
                self.mio[blk] = mio0_decode(self.rom, blk) or self.rom[blk:]
            data = self.mio[blk][inner:inner + size]
            fmt = png.rsplit(".", 2)[-2]
            img = decode_texture(data, fmt, w, h)
        self.cache[inc_path] = img
        return img




# ---------------- math (row-major 4x4, column vectors) ----------------
import math

IDENT = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]


def mmul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mtrans(x, y, z):
    return [[1, 0, 0, x], [0, 1, 0, y], [0, 0, 1, z], [0, 0, 0, 1]]


def mscale(s):
    return [[s, 0, 0, 0], [0, s, 0, 0], [0, 0, s, 0], [0, 0, 0, 1]]


def mrot(axis, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    if axis == "x":
        return [[1, 0, 0, 0], [0, c, -s, 0], [0, s, c, 0], [0, 0, 0, 1]]
    if axis == "y":
        return [[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]]
    return [[c, -s, 0, 0], [s, c, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]


def mpose(x, y, z, ax, ay, az):
    """SM64 object transform: translate * rotY * rotX * rotZ (mtxf_rotate_zxy_and_translate)."""
    return mmul(mtrans(x, y, z), mmul(mrot("y", ay), mmul(mrot("x", ax), mrot("z", az))))


def xf(m, x, y, z):
    return (m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3],
            m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3],
            m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3])


def num(s):
    s = s.strip()
    return cnum(s) if re.fullmatch(r"-?(0x[0-9a-fA-F]+|\d+)", s) else 0


# ---------------- geo layouts ----------------
def parse_geo(text, db):
    for m in re.finditer(r"GeoLayout\s+(\w+)\s*\[\]\s*=\s*\{(.*?)\};", text, re.S):
        db["geo"][m.group(1)] = list(split_calls(m.group(2), r"GEO_\w+"))


def geo_cmds(db, name, depth=0):
    """Commands of a geo layout with GEO_BRANCH calls inlined."""
    out = []
    for op, a in db["geo"].get(name, []):
        if op == "GEO_BRANCH" and depth < 8:
            out.extend(geo_cmds(db, a[1].strip(), depth + 1))
            if a[0].strip() == "0":          # jump without return
                break
        elif op in ("GEO_RETURN", "GEO_END"):
            break
        else:
            out.append((op, a))
    return out


def geo_tree(cmds):
    """Mirror of SM64 geo_layout.c node-list semantics (tolerates extra CLOSE nodes)."""
    root = {"op": "ROOT", "a": [], "kids": []}
    lst, i = [root, root], 1
    for op, a in cmds:
        if op == "GEO_OPEN_NODE":
            while len(lst) <= i + 1:
                lst.append(None)
            lst[i + 1] = lst[i]
            i += 1
        elif op == "GEO_CLOSE_NODE":
            i = max(1, i - 1)
        else:
            node = {"op": op, "a": a, "kids": []}
            (lst[i - 1] or root)["kids"].append(node)
            while len(lst) <= i:
                lst.append(None)
            lst[i] = node
    return root


def anim_channel(anim, ch):
    vals, idx, frame = anim["vals"], anim["idx"], anim["frame"]
    count, off = idx[2 * ch], idx[2 * ch + 1]
    return vals[off + min(frame, count - 1)]


def geo_eval(node, m, out, all_switch_cases, anim=None):
    op, a = node["op"], [x.strip() for x in node["a"]]
    dl = None
    if op == "GEO_ANIMATED_PART" and anim:
        # SM64 animation: part 0 adds root translation; every part gets an x/y/z rotation
        k = anim["part"]; anim["part"] += 1
        t = [num(a[1]), num(a[2]), num(a[3])]
        if k == 0:
            t = [t[i] + anim_channel(anim, i) for i in range(3)]
        rx, ry, rz = (anim_channel(anim, 3 + 3 * k + i) * 360 / 65536 for i in range(3))
        m = mmul(m, mmul(mtrans(*t), mmul(mrot("z", rz), mmul(mrot("y", ry), mrot("x", rx)))))
        dl = a[4] if len(a) > 4 else None
    elif op in ("GEO_TRANSLATE_NODE", "GEO_TRANSLATE_NODE_WITH_DL", "GEO_TRANSLATE",
                "GEO_TRANSLATE_WITH_DL", "GEO_ANIMATED_PART"):
        m = mmul(m, mtrans(num(a[1]), num(a[2]), num(a[3])))
        dl = a[4] if len(a) > 4 else None
    elif op in ("GEO_ROTATION_NODE", "GEO_ROTATION_NODE_WITH_DL", "GEO_ROTATE", "GEO_ROTATE_WITH_DL"):
        m = mmul(m, mmul(mrot("y", num(a[2])), mmul(mrot("x", num(a[1])), mrot("z", num(a[3])))))
        dl = a[4] if len(a) > 4 else None
    elif op in ("GEO_TRANSLATE_ROTATE", "GEO_TRANSLATE_ROTATE_WITH_DL"):
        m = mmul(m, mpose(num(a[1]), num(a[2]), num(a[3]), num(a[4]), num(a[5]), num(a[6])))
        dl = a[7] if len(a) > 7 else None
    elif op in ("GEO_SCALE", "GEO_SCALE_WITH_DL"):
        m = mmul(m, mscale(num(a[1]) / 65536))
        dl = a[2] if len(a) > 2 else None
    elif op == "GEO_DISPLAY_LIST":
        dl = a[1]
    elif op == "GEO_RENDER_RANGE" and num(a[0]) > 0:
        return                                   # far LOD: keep only the near model
    if dl and dl != "NULL":
        out.append((a[0], dl, m))
    kids = node["kids"]
    if op == "GEO_SWITCH_CASE" and not all_switch_cases:
        kids = kids[:1]
    for k in kids:
        geo_eval(k, m, out, all_switch_cases, anim)


# ---------------- object placement ----------------
def model_ids():
    ids, alias = {}, {}
    for m in re.finditer(r"#define\s+(MODEL_\w+)\s+(0x[0-9A-Fa-f]+|\d+|MODEL_\w+)",
                         open(os.path.join(REPO, "include/model_ids.h")).read()):
        if m.group(2).startswith("MODEL_"):
            alias[m.group(1)] = m.group(2)
        else:
            ids[m.group(1)] = cnum(m.group(2))
    for k, v in alias.items():
        ids[k] = ids.get(v)
    return ids


def script_block(text, name):
    m = re.search(r"\b%s\s*\[\]\s*=\s*\{(.*?)\};" % re.escape(name), text, re.S)
    return m.group(1) if m else ""


def model_geos(level, ids):
    """model id -> geo layout name, as the level script loads them (globals first)."""
    lvl = preprocess("levels/%s/script.c" % level, DEFINES)
    glob = preprocess("levels/scripts.c", DEFINES)
    geos = {}
    for g in re.findall(r"JUMP_LINK\(\s*(script_func_global_\d+)\s*\)", lvl):
        for mdl, geo in re.findall(r"LOAD_MODEL_FROM_GEO\(\s*(\w+)\s*,\s*(\w+)\s*\)", script_block(glob, g)):
            geos[ids.get(mdl)] = geo
    for mdl, geo in re.findall(r"LOAD_MODEL_FROM_GEO\(\s*(\w+)\s*,\s*(\w+)\s*\)", lvl):
        geos[ids.get(mdl)] = geo
    return lvl, geos


def area_geo(lvl_script, area):
    return re.search(r"AREA\(\s*%d\s*,\s*(\w+)\s*\)" % area, lvl_script).group(1)


def placements(level, area, lvl_script):
    """([(model_name, bhv, x, y, z, ax, ay, az)], [water boxes]) for one area."""
    out = []
    for m in re.finditer(r"AREA\(\s*(\d+)\s*,.*?END_AREA\(\)", lvl_script, re.S):
        if int(m.group(1)) != area:
            continue
        body = m.group(0)
        for f in re.findall(r"JUMP_LINK\(\s*(script_func_local_\d+)\s*\)", body):
            body += script_block(lvl_script, f)
        for op, a in split_calls(body, r"OBJECT(?:_WITH_ACTS)?"):
            a = [x.strip() for x in a]
            out.append((a[0], a[8], *[num(v) for v in a[1:7]]))
    presets = {}
    for m in re.finditer(r"\{\s*(special_\w+)\s*,\s*\w+\s*,\s*\w+\s*,\s*(MODEL_\w+)\s*,\s*(\w+)\s*\}",
                         open(os.path.join(REPO, "include/special_presets.inc.c")).read()):
        presets[m.group(1)] = (m.group(2), m.group(3))
    text = preprocess("levels/%s/areas/%d/collision.inc.c" % (level, area), DEFINES)
    for op, a in split_calls(text, r"SPECIAL_OBJECT\w*"):
        a = [x.strip() for x in a]
        if a[0] not in presets:
            continue
        mdl, bhv = presets[a[0]]
        yaw = num(a[4]) * 360 / 256 if len(a) > 4 else 0
        out.append((mdl, bhv, num(a[1]), num(a[2]), num(a[3]), 0, yaw, 0))
    water = [tuple(num(v) for v in a[0:6]) for op, a in split_calls(text, r"COL_WATER_BOX")]
    return out, water


# ---------------- display list walk ----------------
def walk_level(name, parts, db, texstore):
    lvl_out = os.path.join(OUT, name)
    os.makedirs(os.path.join(lvl_out, "textures"), exist_ok=True)
    verts, uvs = [], []
    groups = {}                     # object name -> face lines
    mats = {}                       # matname -> (png or None, alpha, opacity)
    vkey, vtkey, last_mat = {}, {}, {}
    stats = {"tris": 0, "missing_dl": set(), "missing_tex": set(), "missing_geo": set(),
             "objects": {}}
    env = {"G_TEXTURE_IMAGE_FRAC": 2}
    st = {"tex": None, "tw": 32, "th": 32, "texon": True, "light": True, "shade_only": False,
          "buf": [None] * 32, "clamp": False}

    def material(tex_sym, alpha, opacity=1.0, suffix=""):
        base = re.sub(r"\W", "_", tex_sym) if tex_sym else "shade"
        mname = base + ("_a" if alpha else "") + suffix
        if mname not in mats:
            png = None
            if tex_sym:
                inc = db["tex"].get(tex_sym)
                img = texstore.get(inc) if inc else None
                if img is None:
                    stats["missing_tex"].add(tex_sym)
                else:
                    png = "textures/%s.png" % base
                    img.save(os.path.join(lvl_out, png))
            mats[mname] = (png, alpha, opacity)
        return mname

    def use(group, mname):
        if last_mat.get(group) != mname:
            groups.setdefault(group, []).append("usemtl %s" % mname)
            last_mat[group] = mname

    def run(dl, group, m, inst, alpha):
        cmds = db["gfx"].get(dl)
        if cmds is None:
            stats["missing_dl"].add(dl)
            return
        for op, a in cmds:
            if op == "gsDPSetTextureImage":
                st["tex"] = a[3].strip()
            elif op == "gsDPSetTile" and a[4].strip() == "G_TX_RENDERTILE":
                # args: fmt, siz, line, tmem, tile, palette, cmt, maskt, shiftt, cms, masks, shifts
                st["clamp"] = "G_TX_CLAMP" in a[6] and "G_TX_CLAMP" in a[9]
            elif op == "gsDPSetTileSize":
                st["tw"] = (cexpr(a[3], env) >> 2) + 1
                st["th"] = (cexpr(a[4], env) >> 2) + 1
            elif op == "gsSPTexture":
                st["texon"] = a[-1].strip() == "G_ON"
            elif op == "gsDPSetCombineMode":
                st["shade_only"] = a[0].strip() in ("G_CC_SHADE", "G_CC_SHADEFADEA")
            elif op == "gsSPClearGeometryMode" and "G_LIGHTING" in a[0]:
                st["light"] = False
            elif op == "gsSPSetGeometryMode" and "G_LIGHTING" in a[0]:
                st["light"] = True
            elif op in ("gsSPDisplayList", "gsSPBranchList"):
                run(a[0].strip(), group, m, inst, alpha)
                if op == "gsSPBranchList":
                    return
            elif op == "gsSPEndDisplayList":
                return
            elif op == "gsSPVertex":
                arr, _, add = a[0].replace(" ", "").partition("+")
                base = cnum(add) if add else 0
                n, v0 = cexpr(a[1], env), cexpr(a[2], env)
                for k in range(n):
                    st["buf"][v0 + k] = (arr, base + k)
            elif op in ("gsSP1Triangle", "gsSP2Triangles"):
                tris = [a[0:3]] + ([a[4:7]] if op == "gsSP2Triangles" else [])
                textured = st["texon"] and not st["shade_only"] and st["tex"]
                use(group, material(st["tex"] if textured else None, alpha,
                                    suffix="_c" if textured and st["clamp"] else ""))
                for t in tris:
                    idx = []
                    for s in t:
                        arr, i = st["buf"][cexpr(s, env)]
                        x, y, z, tu, tv, r, g, b, al = db["vtx"][arr][i]
                        if st["light"]:
                            r = g = b = 255
                        k = (arr, i, st["light"], inst)
                        if k not in vkey:
                            px, py, pz = xf(m, x, y, z)
                            verts.append("v %.4f %.4f %.4f %.4f %.4f %.4f" % (
                                px * SCALE, py * SCALE, pz * SCALE, r / 255, g / 255, b / 255))
                            vkey[k] = len(verts)
                        tk = (arr, i, st["tw"], st["th"])
                        if tk not in vtkey:
                            uvs.append("vt %.5f %.5f" % (tu / 32 / st["tw"], 1 - tv / 32 / st["th"]))
                            vtkey[tk] = len(uvs)
                        idx.append("%d/%d" % (vkey[k], vtkey[tk]))
                    groups.setdefault(group, []).append("f " + " ".join(idx))
                    stats["tris"] += 1

    def count(key):
        stats["objects"][key] = stats["objects"].get(key, 0) + 1

    ids = model_ids()
    lvl_script, geos = model_geos(name, ids)
    inst = 0
    for objname, area in parts:
        # 1) static level geometry: every room of the area, each DL once
        out = []
        geo_eval(geo_tree(geo_cmds(db, area_geo(lvl_script, area))), IDENT, out, True)
        seen = set()
        for layer, dl, m in out:
            if dl not in seen:
                seen.add(dl)
                run(dl, objname, m, 0, layer in ALPHA_LAYERS)
        # 2) placed objects (flags / trees / doors / extra level geometry)
        objs, water = placements(name, area, lvl_script)
        for mdl, bhv, x, y, z, ax, ay, az in objs:
            cat = next((c for rx, c in OBJECT_CATEGORIES if re.search(rx, mdl)), None)
            if not cat:
                continue
            geo = geos.get(ids.get(mdl))
            if not geo or geo not in db["geo"]:
                stats["missing_geo"].add("%s->%s" % (mdl, geo))
                continue
            out = []
            anim = None
            if mdl in OBJECT_ANIMS:
                vname, iname, frame = OBJECT_ANIMS[mdl]
                anim = {"vals": db["arr"][vname], "idx": db["arr"][iname], "frame": frame, "part": 0}
            geo_eval(geo_tree(geo_cmds(db, geo)), mpose(x, y, z, ax, ay, az), out, False, anim)
            group = "%s_%s" % (objname, cat)
            for extra in ([0, 90] if bhv in BILLBOARD_BEHAVIORS else [0]):
                for layer, dl, m in out:
                    inst += 1
                    run(dl, group, mmul(m, mrot("y", extra)) if extra else m, inst,
                        layer in ALPHA_LAYERS)
            count(group)
        # 3) water boxes (drawn by game code as translucent scrolling quads)
        for wid, x1, z1, x2, z2, wy in water:
            group = "%s_water" % objname
            use(group, material(WATER_TEXTURE, False, WATER_ALPHA, "_water"))
            idx = []
            for cx, cz in [(x1, z1), (x1, z2), (x2, z2), (x2, z1)]:
                verts.append("v %.4f %.4f %.4f 1 1 1" % (cx * SCALE, wy * SCALE, cz * SCALE))
                uvs.append("vt %.5f %.5f" % (cx / WATER_UV_UNITS, cz / WATER_UV_UNITS))
                idx.append("%d/%d" % (len(verts), len(uvs)))
            groups[group].append("f %s %s %s" % (idx[0], idx[1], idx[2]))
            groups[group].append("f %s %s %s" % (idx[0], idx[2], idx[3]))
            stats["tris"] += 2
            count(group)

    with open(os.path.join(lvl_out, name + ".obj"), "w") as f:
        f.write("mtllib %s.mtl\n" % name)
        f.write("\n".join(verts) + "\n" + "\n".join(uvs) + "\n")
        for g, lines in groups.items():
            f.write("o %s\n" % g + "\n".join(lines) + "\n")
    with open(os.path.join(lvl_out, name + ".mtl"), "w") as f:
        for m, (png, alpha, opacity) in mats.items():
            f.write("newmtl %s\nKd 1 1 1\nKa 0 0 0\nKs 0 0 0\nillum 1\nd %.3f\n" % (m, opacity))
            if png:
                # "_c" materials use N64 clamp addressing (GL_CLAMP_TO_EDGE), others repeat
                opt = "-clamp on " if m.endswith("_c") else ""
                f.write("map_Kd %s%s\n" % (opt, png))
                if alpha:
                    f.write("map_d %s%s\n" % (opt, png))
            f.write("\n")
    return {"verts": len(verts), "uvs": len(uvs), "tris": stats["tris"], "mats": len(mats),
            "textures": sum(1 for p, _, _ in mats.values() if p), "objects": stats["objects"],
            "missing_dl": sorted(stats["missing_dl"]), "missing_tex": sorted(stats["missing_tex"]),
            "missing_geo": sorted(stats["missing_geo"])}


def main():
    t0 = time.time()
    rom = open(ROM_PATH, "rb").read()
    assets = json.load(open(os.path.join(REPO, "assets.json")))
    texstore = TexStore(rom, assets)
    ok = True
    for name, parts in LEVELS.items():
        db = {"tex": {}, "vtx": {}, "gfx": {}, "geo": {}, "arr": {}}
        for f in SHARED_TEX_FILES + ACTOR_FILES:
            parse_level_source(preprocess(f, DEFINES), db)
        parse_level_source(preprocess("levels/%s/leveldata.c" % name, DEFINES), db)
        for f in ACTOR_GEO_FILES + ["levels/%s/geo.c" % name]:
            parse_geo(preprocess(f, DEFINES), db)
        r = walk_level(name, parts, db, texstore)
        print("[sm64] %s verts=%d uvs=%d tris=%d mats=%d textures=%d missing_dl=%d missing_tex=%d "
              "missing_geo=%d" % (name, r["verts"], r["uvs"], r["tris"], r["mats"], r["textures"],
                                  len(r["missing_dl"]), len(r["missing_tex"]), len(r["missing_geo"])))
        print("   objects:", ", ".join("%s=%d" % kv for kv in sorted(r["objects"].items())))
        for k in ("missing_dl", "missing_tex", "missing_geo"):
            if r[k]:
                print("   %s:" % k, r[k][:10])
        ok = ok and r["tris"] > 0 and not r["missing_dl"] and not r["missing_geo"]
    print("[sm64] export %s %.1fs" % ("OK" if ok else "FAIL", time.time() - t0))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
