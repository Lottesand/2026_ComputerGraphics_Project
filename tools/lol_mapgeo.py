"""League .mapgeo (OEGM v13-18) + .bin (PROP) + .tex readers.

Layout follows LeagueToolkit's EnvironmentAsset reader.
"""
import struct, io

ELEM_SIZE = {0: 4, 1: 8, 2: 12, 3: 16, 4: 4, 5: 4, 6: 4, 7: 4, 8: 8, 9: 8, 10: 2, 11: 3, 12: 4}
E_POS, E_NORMAL, E_COLOR, E_UV0, E_UV1 = 0, 2, 4, 7, 8


class R:
    def __init__(self, data):
        self.d = data; self.p = 0

    def u(self, fmt):
        v = struct.unpack_from("<" + fmt, self.d, self.p); self.p += struct.calcsize("<" + fmt)
        return v if len(v) > 1 else v[0]

    def s(self):
        n = self.u("i"); v = self.d[self.p:self.p + n].decode("utf-8", "replace"); self.p += n
        return v

    def raw(self, n):
        v = self.d[self.p:self.p + n]; self.p += n
        return v


def read_mapgeo(data):
    r = R(data)
    assert r.raw(4) == b"OEGM"
    ver = r.u("i")
    assert ver in (13, 14, 15, 17, 18), ver
    samplers = {}
    if ver >= 17:
        for _ in range(r.u("i")):
            i = r.u("i"); samplers[i] = r.s()
    else:
        samplers[0] = r.s()
        if ver >= 11:
            samplers[1] = r.s()
    decls = []
    for _ in range(r.u("I")):
        usage, n = r.u("II")
        els = [r.u("II") for _ in range(15)][:n]
        decls.append(els)
    vbs = []
    for _ in range(r.u("I")):
        r.u("B"); n = r.u("I"); vbs.append(r.raw(n))
    ibs = []
    for _ in range(r.u("I")):
        r.u("B"); n = r.u("i"); ibs.append(r.raw(n))
    meshes = []
    for mi in range(r.u("I")):
        m = {"index": mi}
        m["vcount"] = r.u("i")
        ndecl = r.u("I"); m["decl"] = r.u("i")
        m["vbs"] = [r.u("i") for _ in range(ndecl)]
        m["icount"] = r.u("I"); m["ib"] = r.u("i")
        m["vis"] = r.u("B")
        if ver >= 18:
            r.u("I")
        if ver >= 15:
            m["vis_ctrl"] = r.u("I")
        subs = []
        for _ in range(r.u("I")):
            h = r.u("I"); name = r.s(); start, cnt, vmin, vmax = r.u("iiii")
            subs.append((name, start, cnt, vmin, vmax))
        m["subs"] = subs
        m["nocull"] = r.u("B")
        m["bbox"] = r.u("6f")
        m["xf"] = r.u("16f")
        m["quality"] = r.u("B")
        if ver >= 14:
            m["layer_tr"] = r.u("B")
            m["rflags"] = r.u("B") if ver < 16 else r.u("H")
        m["baked"] = (r.s(), r.u("2f"), r.u("2f"))
        m["stationary"] = (r.s(), r.u("2f"), r.u("2f"))
        m["tex_over"] = {}
        if ver < 17:
            m["tex_over"][0] = r.s(); r.u("4f")
        else:
            for _ in range(r.u("i")):
                i = r.u("i"); m["tex_over"][i] = r.s()
            m["paint"] = (r.u("2f"), r.u("2f"))
        meshes.append(m)
    return {"version": ver, "samplers": samplers, "decls": decls, "vbs": vbs, "ibs": ibs,
            "meshes": meshes, "end": r.p}


def mesh_arrays(geo, m):
    """Returns dict of element-name -> list of tuples, plus triangle index list (absolute)."""
    out = {}
    for k, vbi in enumerate(m["vbs"]):
        els = geo["decls"][m["decl"] + k]
        stride = sum(ELEM_SIZE[f] for _, f in els)
        buf = geo["vbs"][vbi]
        off = 0
        for name, fmt in els:
            if fmt in (0, 1, 2, 3):
                n = fmt + 1
                out[name] = [struct.unpack_from("<%df" % n, buf, i * stride + off) for i in range(m["vcount"])]
            elif fmt in (4, 5, 6, 12):
                out[name] = [tuple(buf[i * stride + off:i * stride + off + 4]) for i in range(m["vcount"])]
                out[name + 100] = fmt
            off += ELEM_SIZE[fmt]
    ib = geo["ibs"][m["ib"]]
    idx = struct.unpack_from("<%dH" % (len(ib) // 2), ib)
    return out, idx


# ---------- PROP .bin ----------
def fnv1a(s):
    h = 0x811C9DC5
    for c in s.lower().encode():
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


_FIXED = {0: 0, 1: 1, 2: 1, 3: 1, 4: 2, 5: 2, 6: 4, 7: 4, 8: 8, 9: 8, 10: 4, 11: 8, 12: 12, 13: 16,
          14: 64, 15: 4, 17: 4, 18: 8, 0x84: 4, 0x87: 1}


DETAIL = False   # also record field-name hashes and f32 values (debug / skin bins)


def _val(r, t, out):
    if DETAIL and t == 10:
        v = r.u("f"); out.append(("f32", v)); return v
    if t == 18:
        v = r.u("Q"); out.append(("file", v)); return v
    if t == 14:
        v = r.u("16f"); out.append(("mtx", v)); return v
    if t == 12:
        v = r.u("3f"); out.append(("vec3", v)); return v
    if t == 17:
        v = r.u("I"); out.append(("hash", v)); return v
    if t in _FIXED:
        r.p += _FIXED[t]; return None
    if t == 16:
        n = r.u("H"); v = r.raw(n).decode("utf-8", "replace"); out.append(v); return v
    if t in (0x80, 0x81):
        et = r.u("B"); size = r.u("I"); end = r.p + size; cnt = r.u("I")
        for _ in range(cnt):
            _val(r, et, out)
        r.p = end; return None
    if t in (0x82, 0x83):
        cls = r.u("I")
        if cls == 0:
            return None
        size = r.u("I"); end = r.p + size; n = r.u("H")
        for _ in range(n):
            fh = r.u("I"); ft = r.u("B")
            if DETAIL:
                out.append(("field", fh))
            _val(r, ft, out)
        r.p = end; return None
    if t == 0x85:
        et = r.u("B"); c = r.u("B")
        if c:
            _val(r, et, out)
        return None
    if t == 0x86:
        kt, vt = r.u("BB"); size = r.u("I"); end = r.p + size; cnt = r.u("I")
        for _ in range(cnt):
            _val(r, kt, out); _val(r, vt, out)
        r.p = end; return None
    raise ValueError("bin type %#x" % t)


def read_bin_strings(data):
    """Returns {entry_path_hash: [strings in order]}."""
    r = R(data)
    magic = r.raw(4)
    if magic == b"PTCH":
        r.p += 8; magic = r.raw(4)
    assert magic == b"PROP", magic
    ver = r.u("I")
    if ver >= 2:
        for _ in range(r.u("I")):
            r.raw(r.u("H"))
    n = r.u("I"); r.p += 4 * n
    entries = {}
    for _ in range(n):
        size = r.u("I"); end = r.p + size
        h = r.u("I"); nf = r.u("H"); strs = []
        try:
            for _ in range(nf):
                fh = r.u("I"); ft = r.u("B")
                if DETAIL:
                    strs.append(("field", fh))
                _val(r, ft, strs)
        except Exception:
            pass
        entries[h] = strs
        r.p = end
    return entries


# ---------- .tex ----------
def decode_tex(data):
    from PIL import Image
    if data[:4] == b"DDS ":
        return Image.open(io.BytesIO(data)).convert("RGBA")
    assert data[:4] == b"TEX\0"
    w, h, _, fmt, _, flags = struct.unpack_from("<HHBBBB", data, 4)
    body = data[12:]
    if fmt in (10, 12):
        bs = 8 if fmt == 10 else 16
        size = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * bs
        img = Image.frombytes("RGBA", (w, h), body[len(body) - size:], "bcn", 1 if fmt == 10 else 3)
    elif fmt == 20:
        size = w * h * 4
        img = Image.frombytes("RGBA", (w, h), body[len(body) - size:], "raw", "BGRA")
    else:
        raise ValueError("tex format %d" % fmt)
    return img
