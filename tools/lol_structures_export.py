"""Export Howling Abyss structures (turrets, inhibitors, nexus, fountain turrets, health relics) to OBJ.

python -E tools/lol_structures_export.py
Placements come from base.materials.bin (map placeables), meshes are .skn in bind pose,
team textures from each skin's .bin. Same coordinate convention as lol_howling_export.py.
"""
import os, sys, struct
sys.path.insert(0, os.path.dirname(__file__))
import lol_mapgeo as L
from lol_wad import Wad
from lol_howling_export import LOL, MATS, ROOT, OUT, SCALE, MAX_TEX

NAME = "howling_abyss_structures"
WANT = ("Characters/Turret/", "Characters/Inhibitor/", "Characters/Nexus/",
        "Characters/HA_AP_OrderShrineTurret/", "Characters/HA_AP_ChaosTurretShrine/",
        "Characters/HA_AP_HealthRelic/")
PLACEMENT_ENTRY = 0x1A6ACAF2           # map placeables container in base.materials.bin
EMISSIVE_FLOOR = 0.85                  # unlit characters: vertex colour (no lightmap)


def read_skn(d):
    r = L.R(d)
    magic, major, minor = r.u("IHH")
    assert magic == 0x00112233 and major in (0, 1, 2, 4), (hex(magic), major)
    subs = []
    if major > 0:
        for _ in range(r.u("I")):
            name = r.raw(64).split(b"\0")[0].decode()
            subs.append((name,) + r.u("IIII"))   # startVertex, vertexCount, startIndex, indexCount
    if major == 4:
        r.u("I")
    ni, nv = r.u("II")
    vtype = 0
    if major == 4:
        vsize, vtype = r.u("II"); r.u("10f")
    idx = struct.unpack_from("<%dH" % ni, d, r.p); r.p += 2 * ni
    stride = {0: 52, 1: 56, 2: 72}[vtype]
    pos, nrm, uv = [], [], []
    for i in range(nv):
        o = r.p + i * stride
        pos.append(struct.unpack_from("<3f", d, o))
        nrm.append(struct.unpack_from("<3f", d, o + 32))
        uv.append(struct.unpack_from("<2f", d, o + 44))
    if not subs:
        subs = [("Base", 0, nv, 0, ni)]
    return subs, idx, pos, nrm, uv


def skin_info(w, skin):
    """-> (skn path, base texture hash, {submesh: texture hash}, hidden submeshes)."""
    L.DETAIL = True
    try:
        e = L.read_bin_strings(w.read("data/%s.bin" % skin.lower()))
    finally:
        L.DETAIL = False
    F = {n: L.fnv1a(n) for n in ("simpleSkin", "texture", "submesh", "initialSubmeshToHide", "materialOverride",
                                 "skinScale")}
    skn = tex = None; over = {}; hidden = set(); scale = 1.0
    for toks in e.values():
        cur, pending_tex, in_over = None, None, False
        for x in toks:
            if isinstance(x, tuple) and x[0] == "field":
                cur = x[1]
                if cur == F["materialOverride"]:
                    in_over = True
                continue
            if cur == F["simpleSkin"] and isinstance(x, str):
                skn = x
            elif cur == F["texture"] and isinstance(x, tuple) and x[0] == "file":
                if in_over:
                    pending_tex = x[1]
                elif tex is None:
                    tex = x[1]
            elif cur == F["submesh"] and isinstance(x, str) and pending_tex is not None:
                over[x] = pending_tex; pending_tex = None
            elif cur == F["initialSubmeshToHide"] and isinstance(x, str):
                hidden |= {s.strip().lower() for s in x.replace(",", " ").split()}
            elif cur == F["skinScale"] and isinstance(x, tuple) and x[0] == "f32" and x[1] > 0:
                scale = x[1]
    return skn, tex, {k.lower(): v for k, v in over.items()}, hidden, scale


def main():
    w = Wad(LOL)
    e = L.read_bin_strings(w.read(MATS))
    toks = e[PLACEMENT_ENTRY]
    places, mtx, rec = [], None, None
    for x in toks:
        if isinstance(x, tuple) and x[0] == "mtx":
            mtx = x[1]
        elif isinstance(x, str) and "/Skins/" in x:
            if rec and rec.startswith(WANT):
                places.append((rec, x, mtx))
        elif isinstance(x, str):
            rec = x
    os.makedirs(os.path.join(OUT, "textures"), exist_ok=True)
    cache, texnames = {}, {}

    def texfile(h):
        if h not in texnames:
            img = L.decode_tex(w.read_hash(h))
            if max(img.size) > MAX_TEX:
                f = MAX_TEX / max(img.size); img = img.resize((int(img.width * f), int(img.height * f)))
            fn = "struct_%016x.png" % h
            img.save(os.path.join(OUT, "textures", fn)); texnames[h] = fn
        return texnames[h]

    lines = ["mtllib %s.mtl" % NAME]
    vb = 1; tris = 0; counts = {}
    for rec, skin, X in places:
        if skin not in cache:
            skn, tex, over, hidden, sc = skin_info(w, skin)
            cache[skin] = (read_skn(w.read(skn)), tex, over, hidden, sc)
        (subs, idx, pos, nrm, uv), tex, over, hidden, sc = cache[skin]
        pos = [(p[0] * sc, p[1] * sc, p[2] * sc) for p in pos]
        kind = rec.split("/")[1] + "_" + rec.split("/")[-1]
        counts[kind] = counts.get(kind, 0) + 1
        lines.append("o %s_%d" % (kind, counts[kind]))
        for p in pos:
            q = (p[0] * X[0] + p[1] * X[4] + p[2] * X[8] + X[12],
                 p[0] * X[1] + p[1] * X[5] + p[2] * X[9] + X[13],
                 p[0] * X[2] + p[1] * X[6] + p[2] * X[10] + X[14])
            lines.append("v %.4f %.4f %.4f %.2f %.2f %.2f" % (q[0] * SCALE, q[1] * SCALE, -q[2] * SCALE,
                                                             EMISSIVE_FLOOR, EMISSIVE_FLOOR, EMISSIVE_FLOOR))
        for t in uv:
            lines.append("vt %.5f %.5f" % (t[0], 1 - t[1]))
        for n in nrm:
            nx = n[0] * X[0] + n[1] * X[4] + n[2] * X[8]; ny = n[0] * X[1] + n[1] * X[5] + n[2] * X[9]
            nz = n[0] * X[2] + n[1] * X[6] + n[2] * X[10]
            lines.append("vn %.4f %.4f %.4f" % (nx, ny, -nz))
        for name, sv, vc, si, ic in subs:
            if name.lower() in hidden:
                continue
            h = over.get(name.lower(), tex)
            if h is None or h not in w.entries:
                continue
            lines.append("usemtl " + texfile(h)[:-4])
            for k in range(si, si + ic - 2, 3):
                a, b, c = idx[k] + vb, idx[k + 1] + vb, idx[k + 2] + vb
                lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, c, c, c, b, b, b)); tris += 1
        vb += len(pos)
    with open(os.path.join(OUT, NAME + ".obj"), "w") as f:
        f.write("\n".join(lines) + "\n")
    with open(os.path.join(OUT, NAME + ".mtl"), "w") as f:
        for fn in texnames.values():
            f.write("newmtl %s_a\nKd 1 1 1\nKs 0 0 0\nillum 1\nmap_Kd textures/%s\nmap_d textures/%s\n\n"
                    % (fn[:-4], fn, fn))
    # materials carry alpha (cutout parts on turrets) -> name them *_a for the renderer
    txt = open(os.path.join(OUT, NAME + ".obj")).read().replace("usemtl struct_", "usemtl struct_")
    import re
    txt = re.sub(r"usemtl (struct_[0-9a-f]+)\n", r"usemtl \1_a\n", txt)
    open(os.path.join(OUT, NAME + ".obj"), "w").write(txt)
    print("[lolstruct] OK placed=%d kinds=%s tris=%d textures=%d" % (len(places), counts, tris, len(texnames)))


if __name__ == "__main__":
    main()
