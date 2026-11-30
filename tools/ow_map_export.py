"""Overwatch map (.owmap from DataTool extract-maps) -> OBJ + textures + per-asset props.

python -E tools/ow_map_export.py <path/to/map.owmap> <out_name>
File formats follow overtools/io_scene_owm readers (owmap 2.x, owmdl 2.0, owmat 3.0, owentity 2.x).

Outputs in out/<name>/:
  <name>.obj            static map geometry (placed "objects" + "details")
  <name>_blockers.obj   invisible player blockers (game collision only; not drawn)
  <name>_entities.obj   dynamic entities (doors, payload, destructible / physics props, ...) incl. child parts
  props/<model>.obj     every unique model in its own local space (Y-up metres), for re-use / physics
  placements.json       every instance: model, kind (static|entity), entity GUID, 4x4 world matrix (Y-up, column vectors)
  textures/             albedo (*.png), normal (*_n.png, OpenGL-style RGB), AO (*_ao.png), emission (*_e.png),
                        raw OW "PBR" mask (*_pbr.png; channel meaning not verified)

Transforms are built exactly like the Blender addon (Blender Z-up space), then converted to Y-up:
  record:  T(x,-z,y) * R(w,x,-z,y) * S(sx,sz,sy);   owmdl meshes are already Blender-space (Z-up)
  child entity at hardpoint empty: T(ex,-ez,ey) * Rx(90) * R(q) * Rx(-90)
  Blender -> Y-up:  (x, y, z) -> (x, z, -y)
"""
import os, sys, struct, shutil, argparse, json
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAX_TEX = 1024
# texture usage hashes (io_scene_owm shader_metadata "Mapping")
ALBEDO = [2903569922, 3093211343, 67369114, 1239794147, 1716930793, 3989656707, 2959599704]
NORMAL = [378934698, 562391268, 229655782]
AO = [3335614873]
EMIT = [3166598269, 1493127177]
PBR = [548341454, 2018946191, 763550166, 1239777102]
ALPHA_KEYS = {67369114, 1239794147, 1716930793, 3989656707, 1482859648, 1140682086, 3093211343}
# albedo textures of editor/gameplay helper meshes (invisible in game) and additive glow cards -> skip mesh
SKIP_TEX = {"000000001BA4", "000000001B8D", "000000000011", "000000045D39", "000000009D7C",   # Player Only / blockers / spectate cam
            "00000000000B", "000000000FA1", "0000000011AC",                                    # flat black occluders / dark fog cards
            "00000000118D", "0000000012D9", "00000000101F", "0000000010A1", "0000000010B8"}    # light glow sprites
# 그중 게임에서 플레이어를 막는 보이지 않는 벽 (차단 판·차단 상자): 그림에서는 빼고 <name>_blockers.obj 로 따로 (충돌 전용)
BLOCK_TEX = {"000000001BA4", "000000001B8D", "000000000011", "000000045D39"}
DEFAULT_TEX = {"00000000000E", "00000000000C", "000000000460"}  # 8x8 / 64x64 flat defaults: not worth a map


class B:
    def __init__(self, path):
        self.d = open(path, "rb").read(); self.p = 0; self.dir = os.path.dirname(path)

    def u(self, fmt):
        v = struct.unpack_from(fmt, self.d, self.p); self.p += struct.calcsize(fmt)
        return v if len(v) > 1 else v[0]

    def arr(self, fmt, n):
        dt = np.dtype(fmt); a = np.frombuffer(self.d, dt, n, self.p); self.p += dt.itemsize * n
        return a

    def s(self, path=False):
        l1 = self.d[self.p]; self.p += 1; l2 = 0
        if l1 > 128:
            l2 = self.d[self.p]; self.p += 1
        n = (l1 % 128) + l2 * 128
        v = self.d[self.p:self.p + n].decode("utf8"); self.p += n
        if v == "null" or not v:
            return None
        if path and ("\\" in v or "/" in v):
            return os.path.normpath(os.path.join(self.dir, v))
        return v


# ---------------- math (Blender space) ----------------
def quat_mat(w, x, y, z):
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]], np.float64)


def rx(deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def m4(R=None, t=None):
    M = np.eye(4)
    if R is not None:
        M[:3, :3] = R
    if t is not None:
        M[:3, 3] = t
    return M


def record_matrix(p, sc, q):
    x, y, z, w = q
    return m4(quat_mat(w, x, -z, y) * np.array([sc[0], sc[2], sc[1]])[None, :], (p[0], -p[2], p[1]))


def empty_matrix(pos, q):
    x, y, z, w = q
    return m4(rx(90) @ quat_mat(w, x, y, z) @ rx(-90), (pos[0], -pos[2], pos[1]))


TO_YUP = np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, -1, 0, 0], [0, 0, 0, 1]], np.float64)


# ---------------- readers ----------------
def read_owmap(path):
    r = B(path)
    major, minor = r.u("<HH"); name = r.s(); nobj, ndet, nlight = r.u("<III")
    placed = []                                    # (model, material, pos, scale, quat, is_detail)
    for _ in range(nobj):
        model = r.s(True); nent = r.u("<I")
        for _ in range(nent):
            mat = r.s(True); nrec = r.u("<I")
            for _ in range(nrec):
                p = r.u("<3f"); sc = r.u("<3f"); q = r.u("<4f")
                placed.append((model, mat, p, sc, q))
    for _ in range(ndet):
        model = r.s(True); mat = r.s(True)
        p = r.u("<3f"); sc = r.u("<3f"); q = r.u("<4f")
        placed.append((model, mat, p, sc, q))
    return name, placed


def read_owmdl(path):
    r = B(path)
    major, minor = r.u("<HH"); mat = r.s(True); name = r.s(); guid, nbone, nmesh, nempty = r.u("<IHII")
    for _ in range(nbone):
        r.s(); r.u("<h3f3f3f")
    meshes = []
    for _ in range(nmesh):
        r.s(); key, nuv, nv, ni, nbd = r.u("<QBIIb")
        pos = r.arr("<f4", nv * 3).reshape(nv, 3)
        nrm = r.arr("<f4", nv * 3).reshape(nv, 3)
        r.arr("<f4", nv * 4)                       # tangents
        uvs = [r.arr("<f4", nv * 2).reshape(nv, 2) for _ in range(nuv)]
        if nbd > 0:
            r.arr("<i2", nv * nbd); r.arr("<f4", nv * nbd)
        r.arr("<f4", nv * 4); r.arr("<f4", nv * 4)  # colour sets
        idx = r.arr("<u4", ni * 3).reshape(ni, 3)
        meshes.append((key, pos, nrm, uvs[0] if uvs else np.zeros((nv, 2), np.float32), idx))
    empties = {}
    for _ in range(nempty):
        en = r.s(); r.s(); epos = r.u("<3f"); erot = r.u("<4f")
        empties[en] = empty_matrix(epos, erot)
    return mat, meshes, empties


def read_owentity(path):
    """-> (model path, look path, [(child entity path, attachment empty name)])"""
    r = B(path)
    r.s(); major, minor = r.u("<HH"); r.s(); mguid = r.s(); r.s(); _, _, _, nchild = r.u("<IIIi")
    kids = []
    for _ in range(max(nchild, 0)):
        cf = r.s(); r.u("<QQII"); att = r.s()
        if cf:
            kids.append((cf, att))
    look, rel = (r.s(), r.s()) if (major, minor) >= (2, 1) else (None, None)
    base = os.path.normpath(os.path.join(r.dir, rel or os.path.join("..", "..")))
    model = lookp = None
    if mguid:
        mdir = os.path.join(base, "Models", mguid)
        model = os.path.join(mdir, mguid.replace(".00C", "") + ".owmdl")
        lookp = os.path.join(mdir, "ModelLooks", look.replace(".01A", "") + ".owmat") if look else None
    ent_root = os.path.normpath(os.path.join(r.dir, "..", ".."))
    kids = [(os.path.join(ent_root, "Entities", cf, cf + ".owentity"), att) for cf, att in kids]
    return model, lookp, kids


def read_owmat(path, cache={}):
    """-> {materialKey: material} for a ModelLook, or material = ({kind: png}, alpha)."""
    if path in cache:
        return cache[path]
    res = None
    if path and os.path.exists(path):
        r = B(path)
        major, minor, typ = r.u("<HHI")
        if typ == 1:                                # ModelLook
            res = {}
            for _ in range(r.u("<Q")):
                key = r.u("<Q"); sub = r.s()       # relative to the look *file* path (addon: joinPath(filename, ..))
                res[key] = read_owmat(os.path.normpath(os.path.join(path, sub))) if sub else None
        else:
            ntex, nstat, shader = r.u("<QQI")
            texs = {}
            for _ in range(ntex):
                tp = r.s(True); key = r.u("<I"); texs[key] = tp

            def pick(keys):
                return next((texs[k] for k in keys if k in texs and texs[k] and os.path.exists(texs[k])
                             and stem(texs[k]) not in DEFAULT_TEX), None)
            m = {k: pick(v) for k, v in (("albedo", ALBEDO), ("normal", NORMAL), ("ao", AO), ("emit", EMIT), ("pbr", PBR))}
            res = (m, any(k in texs for k in ALPHA_KEYS))
    cache[path] = res
    return res


def stem(p):
    return os.path.splitext(os.path.basename(p))[0]


# ---------------- export ----------------
class Obj:
    def __init__(self):
        self.v, self.n, self.t, self.f, self.nv, self.tris = [], [], [], {}, 0, 0

    def add(self, M, pos, nrm, uv, idx, mname):
        w = pos.astype(np.float64) @ M[:3, :3].T + M[:3, 3]
        n = nrm.astype(np.float64) @ np.linalg.inv(M[:3, :3])
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        f = idx.astype(np.int64) + self.nv + 1
        if np.linalg.det(M[:3, :3]) < 0:
            f = f[:, [0, 2, 1]]
        self.v.append(w); self.n.append(n); self.t.append(uv); self.f.setdefault(mname, []).append(f)
        self.nv += len(pos); self.tris += len(idx)

    def write(self, path, mtl_name):
        if not self.v:
            return None
        V = np.concatenate(self.v)
        with open(path, "w") as fo:
            fo.write("mtllib %s\no %s\n" % (mtl_name, os.path.splitext(os.path.basename(path))[0]))
            np.savetxt(fo, V, "v %.4f %.4f %.4f")
            np.savetxt(fo, np.concatenate(self.t), "vt %.5f %.5f")
            np.savetxt(fo, np.concatenate(self.n), "vn %.4f %.4f %.4f")
            for mname, fl in self.f.items():
                fo.write("usemtl %s\n" % mname)
                np.savetxt(fo, np.repeat(np.concatenate(fl), 3, axis=1), "f %d/%d/%d %d/%d/%d %d/%d/%d")
        return V.min(0), V.max(0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("owmap"); ap.add_argument("name")
    ap.add_argument("--no-props", action="store_true")
    ap.add_argument("--only-blockers", action="store_true", help="차단 벽(<name>_blockers.obj)만 쓴다 (텍스처·맵 OBJ 는 안 씀)")
    a = ap.parse_args()
    out = os.path.join(ROOT, "out", a.name)
    for d in ("textures", "props"):
        shutil.rmtree(os.path.join(out, d), ignore_errors=True)
        os.makedirs(os.path.join(out, d), exist_ok=True)
    mapname, placed = read_owmap(a.owmap)
    from PIL import Image

    models, ents, texnames, mats, bases = {}, {}, {}, {}, {}
    stat = dict(placed=len(placed), static=0, entity=0, child=0, missing_model=0, no_tex_meshes=0, helper_meshes=0)

    def texfile(png, kind):
        key = (png, kind)
        if key not in texnames:
            base = bases.setdefault(png, "ow_%04d" % len(bases))
            suf = {"albedo": "", "normal": "_n", "ao": "_ao", "emit": "_e", "pbr": "_pbr"}[kind]
            fn = base + suf + ".png"
            img = Image.open(png)
            if max(img.size) > MAX_TEX:
                f = MAX_TEX / max(img.size); img = img.resize((max(1, int(img.width * f)), max(1, int(img.height * f))))
            if kind == "normal":                    # OW stores XY in RG -> rebuild Z for a standard normal map
                c = np.asarray(img.convert("RGB")).astype(np.float32) / 127.5 - 1
                z = np.sqrt(np.clip(1 - c[..., 0] ** 2 - c[..., 1] ** 2, 0, 1))
                c[..., 2] = z
                img = Image.fromarray(((c + 1) * 127.5).clip(0, 255).astype(np.uint8))
            elif kind == "ao":
                img = img.convert("L")
            img.save(os.path.join(out, "textures", fn)); texnames[key] = fn
        return texnames[key]

    def material_name(entry):
        m, alpha = entry
        if not m["albedo"]:
            return None
        if stem(m["albedo"]) in BLOCK_TEX:
            return "__block__"
        if stem(m["albedo"]) in SKIP_TEX or a.only_blockers:
            return False
        albedo = texfile(m["albedo"], "albedo")
        mname = albedo[:-4] + ("_a" if alpha else "")
        if mname not in mats:
            mats[mname] = {k: texfile(v, k) for k, v in m.items() if v}
            mats[mname]["alpha"] = alpha
        return mname

    def model(path):
        if path not in models:
            models[path] = read_owmdl(path) if path and os.path.exists(path) else None
        return models[path]

    def entity(path):
        if path not in ents:
            ents[path] = read_owentity(path) if os.path.exists(path) else (None, None, [])
        return ents[path]

    objs = {"static": Obj(), "entity": Obj(), "blocker": Obj()}
    first_look, placements = {}, []

    def emit(mpath, look_path, M_b, kind, ent_guid):
        mdl = model(mpath)
        if mdl is None:
            stat["missing_model"] += 1; return None
        mdlmat, meshes, empties = mdl
        look = read_owmat(look_path) if look_path and os.path.exists(look_path) else read_owmat(mdlmat)
        first_look.setdefault(mpath, look)
        M = TO_YUP @ M_b
        placements.append({"model": stem(mpath), "kind": kind, "entity": ent_guid,
                           "matrix": [round(x, 5) for x in M.flatten()]})
        stat[kind if kind != "child" else "child"] += 1
        for key, pos, nrm, uv, idx in meshes:
            entry = look.get(key) if isinstance(look, dict) else look
            mname = material_name(entry) if entry else None
            if mname is None:
                stat["no_tex_meshes"] += 1; continue
            if mname == "__block__":
                stat["blocker_meshes"] = stat.get("blocker_meshes", 0) + 1
                objs["blocker"].add(M, pos, nrm, uv, idx, "blocker"); continue
            if mname is False:
                stat["helper_meshes"] += 1; continue
            objs["static" if kind == "static" else "entity"].add(M, pos, nrm, uv, idx, mname)
        return empties

    def emit_entity(epath, look_override, M_b, depth=0):
        mpath, elook, kids = entity(epath)
        empties = {}
        if mpath:
            empties = emit(mpath, look_override or elook, M_b, "entity" if depth == 0 else "child", stem(epath)) or {}
        if depth < 6:
            for kpath, att in kids:
                E = empties.get(att) if att else None
                emit_entity(kpath, None, M_b @ E if E is not None else M_b, depth + 1)

    for mpath, mat, p, sc, q in placed:
        M_b = record_matrix(p, sc, q)
        if mpath and mpath.endswith(".owentity"):
            if os.path.exists(mpath):
                emit_entity(mpath, mat if mat and os.path.exists(mat) else None, M_b)
            else:
                stat["missing_model"] += 1
        else:
            emit(mpath, mat, M_b, "static", None)

    with open(os.path.join(out, a.name + "_blockers.mtl"), "w") as fo:
        fo.write("newmtl blocker\nKd 1 0 1\n")
    objs["blocker"].write(os.path.join(out, a.name + "_blockers.obj"), a.name + "_blockers.mtl")
    if a.only_blockers:
        print("[ow] OK blockers only: meshes=%d tris=%d" % (stat.get("blocker_meshes", 0), objs["blocker"].tris))
        return
    # MTL (shared by all OBJs)
    mtl = os.path.join(out, a.name + ".mtl")
    with open(mtl, "w") as fo:
        for mname, m in mats.items():
            fo.write("newmtl %s\nKd 1 1 1\nKs 0 0 0\nillum 2\nmap_Kd textures/%s\n" % (mname, m["albedo"]))
            if m["alpha"]:
                fo.write("map_d textures/%s\n" % m["albedo"])
            if "normal" in m:
                fo.write("map_Bump -bm 1 textures/%s\nnorm textures/%s\n" % (m["normal"], m["normal"]))
            if "ao" in m:
                fo.write("map_Ka textures/%s\n" % m["ao"])
            if "emit" in m:
                fo.write("Ke 1 1 1\nmap_Ke textures/%s\n" % m["emit"])
            if "pbr" in m:
                fo.write("# ow_pbr textures/%s\n" % m["pbr"])
            fo.write("\n")
    bb = objs["static"].write(os.path.join(out, a.name + ".obj"), a.name + ".mtl")
    objs["entity"].write(os.path.join(out, a.name + "_entities.obj"), a.name + ".mtl")

    # props: every unique model in local space (Y-up), materials from its first placement
    nprops = 0
    if not a.no_props:
        shutil.copy(mtl, os.path.join(out, "props", "props.mtl"))
        with open(os.path.join(out, "props", "props.mtl")) as f:
            txt = f.read().replace("textures/", "../textures/")
        with open(os.path.join(out, "props", "props.mtl"), "w") as f:
            f.write(txt)
        for mpath, look in first_look.items():
            _, meshes, _ = models[mpath]
            o = Obj()
            for key, pos, nrm, uv, idx in meshes:
                entry = look.get(key) if isinstance(look, dict) else look
                mname = material_name(entry) if entry else None
                if mname:
                    o.add(TO_YUP, pos, nrm, uv, idx, mname)
            if o.write(os.path.join(out, "props", stem(mpath) + ".obj"), "props.mtl"):
                nprops += 1
    with open(os.path.join(out, "placements.json"), "w") as f:
        json.dump({"map": mapname, "source": os.path.basename(a.owmap), "up": "Y", "units": "m",
                   "matrix_layout": "row-major 4x4, column vectors (p_world = M * p_local)",
                   "instances": placements}, f)
    with open(os.path.join(out, "textures", "_sources.txt"), "w") as fo:
        fo.writelines("%s %s\n" % (fn, os.path.basename(src)) for (src, _), fn in texnames.items())
    print("[ow] OK map=%s %s tris_static=%d tris_entities=%d materials=%d textures=%d props=%d "
          "bbox=(%.0f %.0f %.0f)-(%.0f %.0f %.0f)" % (mapname, " ".join("%s=%d" % kv for kv in stat.items()),
                                                    objs["static"].tris, objs["entity"].tris, len(mats),
                                                    len(texnames), nprops, *bb[0], *bb[1]))


if __name__ == "__main__":
    main()
