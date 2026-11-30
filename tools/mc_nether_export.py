"""Mesh the generated Nether area (out/mc_server) to OBJ using the client jar's block models.

python -E tools/mc_nether_export.py [--crop CX CZ HALF] [--cap] [--out DIR]
  --crop: 영역 안 좌표 (CX, CZ) 를 가운데로 한 변 2*HALF 블록만 내보낸다 (원점 = 잘라낸 모서리)
  --cap : 경계에 닿은 빈 칸(공기·용암)마다 바깥에 가상의 네더랙(위·아래는 기반암) 블록 면을 안쪽으로 세운다
          → 잘린 단면을 지나던 동굴 통로·천장 틈이 바위벽으로 막힌다 (바깥 껍질은 안 만든다, 안에서 안 보이므로)
1 block = 1 m, Y-up, right-handed (MC native: X east, Z south). Origin = area min corner.
Per-face shade (MC directional) and block light are baked into OBJ vertex colours.
Faces on the area boundary are not emitted (outside treated as solid) -> cutaway view.
"""
import os, sys, io, json, math, struct, zlib, zipfile, collections
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRV = os.path.join(ROOT, "out", "mc_server")
JAR = os.path.join(os.environ["USERPROFILE"], "curseforge", "minecraft", "Install", "versions", "1.21.1", "1.21.1.jar")
OUT = os.path.join(ROOT, "out", "mc_nether")
NAME = "mc_nether"
HEIGHT = 128
SHADE = {"up": 1.0, "down": 0.5, "north": 0.8, "south": 0.8, "west": 0.6, "east": 0.6}
LIGHT_MIN = 0.65                  # brightness at block light 0 (nether ambient + default gamma)
EMISSIVE = {"lava", "glowstone", "shroomlight", "magma_block", "fire", "soul_fire", "lantern",
            "soul_lantern", "jack_o_lantern", "crying_obsidian", "nether_portal", "ochre_froglight"}
NOT_OCCLUDING = {"glass", "ice", "nether_portal", "spawner"}
DIRS = {"down": (0, -1, 0), "up": (0, 1, 0), "north": (0, 0, -1), "south": (0, 0, 1),
        "west": (-1, 0, 0), "east": (1, 0, 0)}


# ---------------- NBT / region ----------------
def nbt(buf):
    p = [0]

    def rd(fmt):
        v = struct.unpack_from(">" + fmt, buf, p[0]); p[0] += struct.calcsize(">" + fmt)
        return v[0]

    def string():
        n = rd("H"); s = buf[p[0]:p[0] + n].decode("utf-8", "replace"); p[0] += n
        return s

    def payload(t):
        if t == 1: return rd("b")
        if t == 2: return rd("h")
        if t == 3: return rd("i")
        if t == 4: return rd("q")
        if t == 5: return rd("f")
        if t == 6: return rd("d")
        if t == 7:
            n = rd("i"); v = buf[p[0]:p[0] + n]; p[0] += n; return v
        if t == 8: return string()
        if t == 9:
            et = rd("b"); n = rd("i"); return [payload(et) for _ in range(n)]
        if t == 10:
            d = {}
            while True:
                tt = rd("b")
                if tt == 0: return d
                k = string(); d[k] = payload(tt)
        if t == 11:
            n = rd("i"); v = np.frombuffer(buf, ">i4", n, p[0]); p[0] += 4 * n; return v
        if t == 12:
            n = rd("i"); v = np.frombuffer(buf, ">i8", n, p[0]); p[0] += 8 * n; return v
        raise ValueError(t)
    t = rd("b"); string()
    return payload(t)


def read_chunk(region_dir, cx, cz):
    fn = os.path.join(region_dir, "r.%d.%d.mca" % (cx >> 5, cz >> 5))
    if not os.path.exists(fn):
        return None
    with open(fn, "rb") as f:
        f.seek(4 * ((cx & 31) + (cz & 31) * 32))
        loc = struct.unpack(">I", f.read(4))[0]
        if loc == 0:
            return None
        f.seek((loc >> 8) * 4096)
        n, comp = struct.unpack(">IB", f.read(5))
        data = f.read(n - 1)
    return nbt(zlib.decompress(data))


# ---------------- block models from the jar ----------------
class Models:
    def __init__(self, jar):
        self.z = zipfile.ZipFile(jar)
        self.cache_bs, self.cache_m, self.tex = {}, {}, {}

    def js(self, path):
        return json.loads(self.z.read(path))

    def blockstate(self, name):
        if name not in self.cache_bs:
            try:
                self.cache_bs[name] = self.js("assets/minecraft/blockstates/%s.json" % name)
            except KeyError:
                self.cache_bs[name] = None
        return self.cache_bs[name]

    def model(self, ref):
        ref = ref.replace("minecraft:", "")
        if ref in self.cache_m:
            return self.cache_m[ref]
        try:
            m = self.js("assets/minecraft/models/%s.json" % ref)
        except KeyError:
            self.cache_m[ref] = ({}, []); return self.cache_m[ref]
        textures, elements = {}, None
        if "parent" in m:
            pt, pe = self.model(m["parent"])
            textures.update(pt); elements = pe
        textures.update(m.get("textures", {}))
        if "elements" in m:
            elements = m["elements"]
        self.cache_m[ref] = (textures, elements or [])
        return self.cache_m[ref]

    @staticmethod
    def resolve_tex(textures, t):
        for _ in range(10):
            if t is None or not t.startswith("#"):
                return t
            t = textures.get(t[1:])
        return None

    def state_models(self, name, props, pos_hash=0):
        """-> list of (model_ref, xrot, yrot)."""
        bs = self.blockstate(name)
        if bs is None:
            return []

        def pick(v):
            if isinstance(v, list):
                v = v[pos_hash % len(v)]
            return (v["model"], v.get("x", 0), v.get("y", 0))

        def match(cond):
            if "OR" in cond:
                return any(match(c) for c in cond["OR"])
            if "AND" in cond:
                return all(match(c) for c in cond["AND"])
            return all(str(props.get(k, "")) in str(v).split("|") for k, v in cond.items())

        if "variants" in bs:
            for key, v in bs["variants"].items():
                if key == "" or all(props.get(kv.split("=")[0]) == kv.split("=")[1] for kv in key.split(",")):
                    return [pick(v)]
            return [pick(next(iter(bs["variants"].values())))]
        out = []
        for part in bs.get("multipart", []):
            if "when" not in part or match(part["when"]):
                out.append(pick(part["apply"]))
        return out

    def texture(self, ref):
        """-> (png file name, has_alpha) ; crops animated strips to the first frame."""
        ref = ref.replace("minecraft:", "")
        if ref not in self.tex:
            try:
                img = Image.open(io.BytesIO(self.z.read("assets/minecraft/textures/%s.png" % ref))).convert("RGBA")
            except KeyError:
                self.tex[ref] = None; return None
            if img.height > img.width:
                img = img.crop((0, 0, img.width, img.width))
            a = np.asarray(img)[:, :, 3]
            fn = ref.replace("/", "_") + ".png"
            img.save(os.path.join(OUT, "textures", fn))
            self.tex[ref] = (fn, bool((a < 250).any()))
        return self.tex[ref]


# ---------------- geometry helpers ----------------
def face_corners(f, t, d):
    x0, y0, z0 = f; x1, y1, z1 = t
    return {
        "up":    [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)],
        "down":  [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)],
        "north": [(x1, y1, z0), (x0, y1, z0), (x0, y0, z0), (x1, y0, z0)],
        "south": [(x0, y1, z1), (x1, y1, z1), (x1, y0, z1), (x0, y0, z1)],
        "west":  [(x0, y1, z0), (x0, y1, z1), (x0, y0, z1), (x0, y0, z0)],
        "east":  [(x1, y1, z1), (x1, y1, z0), (x1, y0, z0), (x1, y0, z1)],
    }[d]


def default_uv(f, t, d):
    x0, y0, z0 = f; x1, y1, z1 = t
    return {"up": [x0, z0, x1, z1], "down": [x0, 16 - z1, x1, 16 - z0],
            "north": [16 - x1, 16 - y1, 16 - x0, 16 - y0], "south": [x0, 16 - y1, x1, 16 - y0],
            "west": [z0, 16 - y1, z1, 16 - y0], "east": [16 - z1, 16 - y1, 16 - z0, 16 - y0]}[d]


def rot_elem(p, rot):
    if not rot or not rot.get("angle"):
        return p
    o = rot.get("origin", [8, 8, 8]); a = math.radians(rot["angle"]); ax = rot["axis"]
    c, s = math.cos(a), math.sin(a)
    x, y, z = p[0] - o[0], p[1] - o[1], p[2] - o[2]
    sc = 1 / math.cos(a) if rot.get("rescale") else 1.0
    if ax == "y":
        x, z = x * c + z * s, -x * s + z * c; x *= sc; z *= sc
    elif ax == "x":
        y, z = y * c - z * s, y * s + z * c; y *= sc; z *= sc
    else:
        x, y = x * c - y * s, x * s + y * c; x *= sc; y *= sc
    return (x + o[0], y + o[1], z + o[2])


def rot_block(p, xr, yr):
    x, y, z = p
    for _ in range((xr // 90) % 4):
        y, z = 16 - z, y
    for _ in range((yr // 90) % 4):
        x, z = 16 - z, x
    return (x, y, z)


def rot_dir(d, xr, yr):
    v = DIRS[d]
    p = rot_block((8 + v[0], 8 + v[1], 8 + v[2]), xr, yr)
    v = (round(p[0] - 8), round(p[1] - 8), round(p[2] - 8))
    return next(k for k, dv in DIRS.items() if dv == v)


def bake_state(models, name, props, pos_hash=0):
    """-> list of quads: (corners[4] in block 0..1, uvs[4], texref, normal, cullface or None)."""
    quads = []
    for mref, xr, yr in models.state_models(name, props, pos_hash):
        textures, elements = models.model(mref)
        for el in elements:
            f, t = el["from"], el["to"]
            for d, face in el.get("faces", {}).items():
                tex = Models.resolve_tex(textures, face.get("texture"))
                if not tex:
                    continue
                cs = [rot_block(rot_elem(c, el.get("rotation")), xr, yr) for c in face_corners(f, t, d)]
                uv = face.get("uv") or default_uv(f, t, d)
                u0, v0, u1, v1 = uv
                uvc = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
                r = (face.get("rotation", 0) // 90) % 4
                uvc = uvc[r:] + uvc[:r]
                e1 = np.subtract(cs[1], cs[0]); e2 = np.subtract(cs[3], cs[0])
                n = np.cross(e2, e1); ln = np.linalg.norm(n)
                n = tuple(n / ln) if ln > 1e-9 else (0, 1, 0)
                cull = rot_dir(face["cullface"], xr, yr) if "cullface" in face else None
                shade = el.get("shade", True)
                quads.append(([tuple(c_ / 16 for c_ in c) for c in cs], [(a / 16, 1 - b / 16) for a, b in uvc],
                              tex, n, cull, shade))
    return quads


def is_full_cube(quads, name):
    if name in NOT_OCCLUDING or not quads:
        return False
    culls = {q[4] for q in quads}
    if culls != set(DIRS) or any(q[4] is None for q in quads):
        return False
    lo = np.min([c for q in quads for c in q[0]], axis=0); hi = np.max([c for q in quads for c in q[0]], axis=0)
    return bool(np.allclose(lo, 0) and np.allclose(hi, 1))


def shade_of(n):
    ax = int(np.argmax(np.abs(n)))
    if ax == 1:
        return 1.0 if n[1] > 0 else 0.5
    return 0.6 if ax == 0 else 0.8


# ---------------- main ----------------
def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--crop", type=int, nargs=3)
    ap.add_argument("--cap", action="store_true")
    ap.add_argument("--out")
    args = ap.parse_args()
    global OUT
    if args.out:
        OUT = args.out
    area = json.load(open(os.path.join(SRV, "nether_area.json")))
    x0, z0, x1, z1 = area["box"]
    W, D = x1 - x0 + 1, z1 - z0 + 1
    os.makedirs(os.path.join(OUT, "textures"), exist_ok=True)
    region = os.path.join(SRV, "world", "DIM-1", "region")
    states = {("minecraft:air", ()): 0}
    state_list = [("air", {})]
    ids = np.zeros((HEIGHT, D, W), np.uint16)
    light = np.zeros((HEIGHT, D, W), np.uint8)
    for cz in range(z0 >> 4, (z1 >> 4) + 1):
        for cx in range(x0 >> 4, (x1 >> 4) + 1):
            ch = read_chunk(region, cx, cz)
            assert ch is not None and ch.get("Status", "").endswith("full"), (cx, cz, ch and ch.get("Status"))
            for sec in ch.get("sections", []):
                sy = sec["Y"]
                if sy < 0 or sy * 16 >= HEIGHT:
                    continue
                bs = sec.get("block_states")
                if not bs:
                    continue
                pal = []
                for e in bs["palette"]:
                    key = (e["Name"], tuple(sorted(e.get("Properties", {}).items())))
                    if key not in states:
                        states[key] = len(state_list)
                        state_list.append((e["Name"].replace("minecraft:", ""), dict(key[1])))
                    pal.append(states[key])
                pal = np.array(pal, np.uint16)
                if len(pal) == 1:
                    arr = np.full(4096, pal[0], np.uint16)
                else:
                    bits = max(4, (len(pal) - 1).bit_length()); per = 64 // bits
                    longs = bs["data"].astype(np.uint64)
                    shifts = (np.arange(per, dtype=np.uint64) * np.uint64(bits))
                    vals = (longs[:, None] >> shifts[None, :]) & np.uint64((1 << bits) - 1)
                    arr = pal[vals.reshape(-1)[:4096].astype(np.int64)]
                arr = arr.reshape(16, 16, 16)
                bl = sec.get("BlockLight")
                if bl is not None:
                    b = np.frombuffer(bytes(bl), np.uint8)
                    lv = np.empty(4096, np.uint8); lv[0::2] = b & 15; lv[1::2] = b >> 4
                    lv = lv.reshape(16, 16, 16)
                else:
                    lv = np.zeros((16, 16, 16), np.uint8)
                gx, gz = cx * 16 - x0, cz * 16 - z0
                ax0, ax1 = max(0, -gx), min(16, W - gx); az0, az1 = max(0, -gz), min(16, D - gz)
                if ax0 >= ax1 or az0 >= az1:
                    continue
                ids[sy * 16:sy * 16 + 16, gz + az0:gz + az1, gx + ax0:gx + ax1] = arr[:, az0:az1, ax0:ax1]
                light[sy * 16:sy * 16 + 16, gz + az0:gz + az1, gx + ax0:gx + ax1] = lv[:, az0:az1, ax0:ax1]

    if args.crop:
        cx_, cz_, hf = args.crop
        ids = ids[:, cz_ - hf:cz_ + hf, cx_ - hf:cx_ + hf].copy()
        light = light[:, cz_ - hf:cz_ + hf, cx_ - hf:cx_ + hf].copy()
        D, W = ids.shape[1], ids.shape[2]
    outside_solid = True

    models = Models(JAR)
    baked, full, lava = [], np.zeros(len(state_list), bool), np.zeros(len(state_list), bool)
    for i, (name, props) in enumerate(state_list):
        q = bake_state(models, name, props) if name not in ("air", "cave_air", "void_air", "lava", "water") else []
        baked.append(q); full[i] = is_full_cube(q, name); lava[i] = name == "lava"
    solid = full[ids]
    lavam = lava[ids]

    verts, vidx, uvs, uidx = [], {}, [], {}
    faces = collections.defaultdict(list)    # material -> list of (vi, ti) quads
    used_tex = {}

    def vert(p, c):
        k = (round(p[0], 4), round(p[1], 4), round(p[2], 4), round(c, 2))
        if k not in vidx:
            vidx[k] = len(verts) + 1; verts.append(k)
        return vidx[k]

    def uv(t):
        k = (round(t[0], 4), round(t[1], 4))
        if k not in uidx:
            uidx[k] = len(uvs) + 1; uvs.append(k)
        return uidx[k]

    def lightval(y, z, x, name):
        if name in EMISSIVE:
            return 1.0
        if 0 <= y < HEIGHT and 0 <= z < D and 0 <= x < W:
            L = light[y, z, x]
        else:
            L = 0
        return LIGHT_MIN + (1 - LIGHT_MIN) * (L / 15.0)

    def mat_for(tex):
        t = models.texture(tex)
        if t is None:
            return None
        used_tex[t[0]] = t[1]
        return t[0][:-4] + ("_a" if t[1] else "")

    def emit(quad, bx, by, bz, name, lx, ly, lz):
        cs, uvq, tex, n, cull, shade = quad
        m = mat_for(tex)
        if m is None:
            return
        c = (shade_of(n) if shade else 1.0) * lightval(ly, lz, lx, name)
        c = min(c, 1.0)
        vs = [vert((bx + p[0], by + p[1], bz + p[2]), c) for p in cs]
        ts = [uv(t) for t in uvq]
        faces[m].append((vs, ts))

    def neighbor_solid(y, z, x):
        if not (0 <= y < HEIGHT and 0 <= z < D and 0 <= x < W):
            return outside_solid
        return solid[y, z, x]

    # 1) full cubes, vectorised exposure test
    pad = np.pad(solid, 1, constant_values=outside_solid)
    full_faces = 0
    for d, (dx, dy, dz) in DIRS.items():
        nb = pad[1 + dy:1 + dy + HEIGHT, 1 + dz:1 + dz + D, 1 + dx:1 + dx + W]
        ys, zs, xs = np.nonzero(solid & ~nb)
        for y, z, x in zip(ys.tolist(), zs.tolist(), xs.tolist()):
            sid = ids[y, z, x]; name = state_list[sid][0]
            for q in baked[sid]:
                if q[4] == d:
                    emit(q, x, y, z, name, x + dx, y + dy, z + dz); full_faces += 1

    np.save(os.path.join(OUT, "occupancy.npy"), (solid | lavam).astype(np.uint8))   # [y, z, x] 1 = 바위·용암 (포털 자리 찾기용)
    # 1b) --cap: 경계 밖 가상 블록의 안쪽 면 (빈 칸 쪽으로)
    capped = 0
    if args.cap:
        def state_of(name):
            for i, (n_, pr) in enumerate(state_list):
                if n_ == name:
                    return i
            state_list.append((name, {}))
            q = bake_state(models, name, {})
            baked.append(q)
            return len(state_list) - 1
        wall_sid, roof_sid = state_of("netherrack"), state_of("bedrock")
        opp = {"up": "down", "down": "up", "north": "south", "south": "north", "west": "east", "east": "west"}
        for d, (dx, dy, dz) in DIRS.items():
            sid = roof_sid if dy != 0 else wall_sid
            quads = [q for q in baked[sid] if q[4] == opp[d]]
            # d 방향 이웃이 영역 밖인 빈 칸
            if dx:
                xs_ = [0] if dx < 0 else [W - 1]
                cells = [(y, z, x) for x in xs_ for y in range(HEIGHT) for z in range(D)]
            elif dz:
                zs_ = [0] if dz < 0 else [D - 1]
                cells = [(y, z, x) for z in zs_ for y in range(HEIGHT) for x in range(W)]
            else:
                ys_ = [0] if dy < 0 else [HEIGHT - 1]
                cells = [(y, z, x) for y in ys_ for z in range(D) for x in range(W)]
            for y, z, x in cells:
                if solid[y, z, x]:
                    continue
                for q in quads:
                    emit(q, x + dx, y + dy, z + dz, state_list[sid][0], x, y, z)
                    capped += 1
    print("[mcnether] cap faces", capped)

    # 2) non-full blocks
    other = 0
    ys, zs, xs = np.nonzero(~solid & (ids != 0) & ~lavam)
    for y, z, x in zip(ys.tolist(), zs.tolist(), xs.tolist()):
        sid = ids[y, z, x]; name = state_list[sid][0]
        if not baked[sid]:
            continue
        other += 1
        for q in baked[sid]:
            if q[4]:
                dx, dy, dz = DIRS[q[4]]
                if neighbor_solid(y + dy, z + dz, x + dx):
                    continue
            emit(q, x, y, z, name, x, y, z)

    # 3) lava: top surfaces + exposed sides
    lava_faces = 0
    ys, zs, xs = np.nonzero(lavam)
    for y, z, x in zip(ys.tolist(), zs.tolist(), xs.tolist()):
        props = state_list[ids[y, z, x]][1]
        lvl = int(props.get("level", "0"))
        above_lava = y + 1 < HEIGHT and lavam[y + 1, z, x]
        h = 1.0 if (above_lava or lvl >= 8) else (14 / 16 if lvl == 0 else max(2, 14 - 2 * lvl) / 16)
        for d, (dx, dy, dz) in DIRS.items():
            ny, nz, nx = y + dy, z + dz, x + dx
            if neighbor_solid(ny, nz, nx):
                continue
            if 0 <= ny < HEIGHT and 0 <= nz < D and 0 <= nx < W and lavam[ny, nz, nx]:
                continue
            cs = face_corners((0, 0, 0), (16, h * 16, 16), d)
            tex = "block/lava_still" if d in ("up", "down") else "block/lava_flow"
            quad = ([tuple(c_ / 16 for c_ in c) for c in cs], [(0, 1), (1, 1), (1, 0), (0, 0)], tex,
                    DIRS[d], None, True)
            emit(quad, x, y, z, "lava", x, y, z); lava_faces += 1

    # write OBJ (corners TL,TR,BR,BL -> CCW from outside = TL,BL,BR,TR)
    with open(os.path.join(OUT, NAME + ".obj"), "w") as f:
        f.write("mtllib %s.mtl\no nether\n" % NAME)
        f.writelines("v %g %g %g %.2f %.2f %.2f\n" % (v[0], v[1], v[2], v[3], v[3], v[3]) for v in verts)
        f.writelines("vt %g %g\n" % t for t in uvs)
        ntri = 0
        for m, qs in faces.items():
            f.write("usemtl %s\n" % m)
            for vs, ts in qs:
                o = (0, 3, 2, 1)
                f.write("f " + " ".join("%d/%d" % (vs[i], ts[i]) for i in o) + "\n"); ntri += 2
    with open(os.path.join(OUT, NAME + ".mtl"), "w") as f:
        for fn, alpha in used_tex.items():
            m = fn[:-4] + ("_a" if alpha else "")
            f.write("newmtl %s\nKd 1 1 1\nKs 0 0 0\nillum 1\nmap_Kd textures/%s\n" % (m, fn))
            if alpha:
                f.write("map_d textures/%s\n" % fn)
            f.write("\n")
    # drop textures that were cached but never used
    for fn in os.listdir(os.path.join(OUT, "textures")):
        if fn not in used_tex:
            os.remove(os.path.join(OUT, "textures", fn))
    unknown = sorted({state_list[i][0] for i in range(len(state_list))
                      if not baked[i] and state_list[i][0] not in ("air", "cave_air", "void_air", "lava")})
    print("[mcnether] OK size=%dx%dx%d states=%d full_faces=%d other_blocks=%d lava_faces=%d verts=%d tris=%d "
          "materials=%d light_max=%d unmodeled=%s"
          % (W, HEIGHT, D, len(state_list), full_faces, other, lava_faces, len(verts), ntri, len(faces),
             int(light.max()), unknown))


if __name__ == "__main__":
    main()
