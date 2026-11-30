"""Export LoL Howling Abyss (Map12 base) to OBJ + PNG textures.

python -E tools/lol_howling_export.py
Baked lightmaps are sampled per vertex into OBJ vertex colours (v x y z r g b).
LoL is left-handed (X east, Y up, Z north); output is right-handed Y-up metres: (x, y, -z) * SCALE.
"""
import os, sys, struct, collections
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from lol_wad import Wad
from lol_mapgeo import read_mapgeo, mesh_arrays, read_bin_strings, fnv1a, decode_tex, E_POS, E_NORMAL, E_UV0

LOL = r"C:\Riot Games\League of Legends\Game\DATA\FINAL\Maps\Shipping\Map12.wad.client"
GEO = "data/maps/mapgeometry/map12/base.mapgeo"
MATS = "data/maps/mapgeometry/map12/base.materials.bin"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "out", "howling_abyss")
NAME = "howling_abyss"
SCALE = 0.01          # LoL units -> metres
E_LMUV = 14           # Texcoord7 = baked-light UV
LM_GAIN = 2.0         # lightmaps are stored at half intensity (x2 in shader)
MAX_TEX = 1024        # downscale larger textures


def safe(name):
    return name.split("/")[-1].replace(" ", "_")


def main():
    w = Wad(LOL)
    geo = read_mapgeo(w.read(GEO))
    mats = read_bin_strings(w.read(MATS))
    os.makedirs(os.path.join(OUT, "textures"), exist_ok=True)

    # material -> (diffuse file hash, alpha?, unlit?)
    matinfo = {}
    for m in geo["meshes"]:
        for name, *_ in m["subs"]:
            if name in matinfo:
                continue
            s = mats.get(fnv1a(name), [])
            tex = None
            for i, x in enumerate(s):
                if x == "DiffuseTexture" and i + 1 < len(s) and isinstance(s[i + 1], tuple) and s[i + 1][0] == "file":
                    tex = s[i + 1][1]
            if tex is None:
                tex = next((x[1] for x in s if isinstance(x, tuple) and x[0] == "file"), None)
            strs = [x for x in s if isinstance(x, str)]
            alpha = "AlphaTestValue" in strs or "alpha" in name.lower() or "Grass" in name
            unlit = "NO_BAKED_LIGHTING" in strs
            matinfo[name] = (tex, alpha, unlit)

    # textures
    texfile, missing = {}, []
    for name, (h, alpha, _) in matinfo.items():
        if h is None or h not in w.entries:
            missing.append(name); continue
        img = decode_tex(w.read_hash(h))
        if max(img.size) > MAX_TEX:
            f = MAX_TEX / max(img.size); img = img.resize((max(1, int(img.width * f)), max(1, int(img.height * f))))
        fn = safe(name) + ".png"
        img.save(os.path.join(OUT, "textures", fn)); texfile[name] = fn

    lmcache = {}

    def lightmap(path):
        if path not in lmcache:
            lmcache[path] = (np.asarray(decode_tex(w.read(path)).convert("RGB"), dtype=np.float32) / 255
                             if path and w.has(path) else None)
        return lmcache[path]

    def sample(img, u, v):
        hgt, wid = img.shape[:2]
        x = min(max(u * wid - 0.5, 0), wid - 1.001); y = min(max(v * hgt - 0.5, 0), hgt - 1.001)
        x0, y0 = int(x), int(y); fx, fy = x - x0, y - y0
        c = (img[y0, x0] * (1 - fx) * (1 - fy) + img[y0, x0 + 1] * fx * (1 - fy) +
             img[y0 + 1, x0] * (1 - fx) * fy + img[y0 + 1, x0 + 1] * fx * fy)
        return np.minimum(c * LM_GAIN, 1.0)

    lines = ["mtllib %s.mtl" % NAME]
    vbase = 1; tbase = 1; nbase = 1; tris = 0; skipped = 0
    for m in geo["meshes"]:
        a, idx = mesh_arrays(geo, m)
        if E_POS not in a:
            skipped += 1; continue
        X = m["xf"]
        pos = [(p[0] * X[0] + p[1] * X[4] + p[2] * X[8] + X[12],
                p[0] * X[1] + p[1] * X[5] + p[2] * X[9] + X[13],
                p[0] * X[2] + p[1] * X[6] + p[2] * X[10] + X[14]) for p in a[E_POS]]
        uv = a.get(E_UV0, [(0, 0)] * len(pos))
        nrm = a.get(E_NORMAL)
        lmp, lms, lmb = m["baked"]
        lm = lightmap(lmp)
        lmuv = a.get(E_LMUV)
        lines.append("o mesh_%03d" % m["index"])
        for i, p in enumerate(pos):
            if lm is not None and lmuv is not None:
                c = sample(lm, lmuv[i][0] * lms[0] + lmb[0], lmuv[i][1] * lms[1] + lmb[1])
            else:
                c = (1.0, 1.0, 1.0)
            lines.append("v %.4f %.4f %.4f %.3f %.3f %.3f" % (p[0] * SCALE, p[1] * SCALE, -p[2] * SCALE, *c))
        for t in uv:
            lines.append("vt %.5f %.5f" % (t[0], 1 - t[1]))
        if nrm:
            for n in nrm:
                lines.append("vn %.4f %.4f %.4f" % (n[0], n[1], -n[2]))
        for name, start, cnt, vmin, vmax in m["subs"]:
            mname = safe(name) + ("_a" if matinfo[name][1] else "")
            lines.append("usemtl %s" % mname)
            for k in range(start, start + cnt - 2, 3):
                i0, i1, i2 = idx[k], idx[k + 1], idx[k + 2]
                if i0 == i1 or i1 == i2 or i0 == i2:
                    continue
                # mirrored Z -> reverse winding
                f = [(i0, vbase + i0, tbase + i0, nbase + i0), (i2, 0, 0, 0), (i1, 0, 0, 0)]
                if nrm:
                    lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (vbase + i0, tbase + i0, nbase + i0,
                                 vbase + i2, tbase + i2, nbase + i2, vbase + i1, tbase + i1, nbase + i1))
                else:
                    lines.append("f %d/%d %d/%d %d/%d" % (vbase + i0, tbase + i0, vbase + i2, tbase + i2,
                                 vbase + i1, tbase + i1))
                tris += 1
        vbase += len(pos); tbase += len(uv); nbase += len(nrm) if nrm else 0

    with open(os.path.join(OUT, NAME + ".obj"), "w") as f:
        f.write("\n".join(lines) + "\n")
    mtl = []
    for name, (h, alpha, unlit) in matinfo.items():
        mname = safe(name) + ("_a" if alpha else "")
        mtl += ["newmtl " + mname, "Kd 1 1 1", "Ka 0 0 0", "Ks 0 0 0", "illum 1"]
        if name in texfile:
            mtl.append("map_Kd textures/" + texfile[name])
            if alpha:
                mtl.append("map_d textures/" + texfile[name])
        mtl.append("")
    with open(os.path.join(OUT, NAME + ".mtl"), "w") as f:
        f.write("\n".join(mtl))
    print("[lol] OK meshes=%d skipped=%d tris=%d materials=%d textures=%d lightmaps=%d missing=%s"
          % (len(geo["meshes"]), skipped, tris, len(matinfo), len(texfile),
             sum(1 for v in lmcache.values() if v is not None), missing))


if __name__ == "__main__":
    main()
