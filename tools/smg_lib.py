"""슈퍼 마리오 갤럭시(Wii) 파일 형식 읽기: Yaz0, RARC, BTI(텍스처), J3D BMD/BDL(모델), BCK(뼈 애니메이션), BRK/BTK 머리, JPA 파티클 텍스처

외부 라이브러리 없이 numpy·PIL 만 쓴다. 쓰는 곳: tools/smg_extract.py, tools/smg_bake.py
형식 근거: 공개된 J3D/JSystem 문서 (Yaz0, RARC, J3D2 bmd3/bdl4 섹션 INF1 VTX1 EVP1 DRW1 JNT1 SHP1 MAT3 TEX1, ANK1)
"""
import math, struct
import numpy as np

be16 = lambda b, o: struct.unpack_from(">H", b, o)[0]
bes16 = lambda b, o: struct.unpack_from(">h", b, o)[0]
be32 = lambda b, o: struct.unpack_from(">I", b, o)[0]
bef = lambda b, o: struct.unpack_from(">f", b, o)[0]


def cstr(b, o):
    e = b.index(b"\0", o)
    return b[o:e].decode("shift_jis", "replace")


# ---------------------------------------------------------------- Yaz0
def yaz0(data):
    if data[:4] != b"Yaz0":
        return data
    size = be32(data, 4)
    out = bytearray(size)
    s, d = 16, 0
    while d < size:
        code = data[s]; s += 1
        for bit in range(8):
            if d >= size:
                break
            if code & (0x80 >> bit):
                out[d] = data[s]; d += 1; s += 1
            else:
                b1, b2 = data[s], data[s + 1]; s += 2
                dist = ((b1 & 0xF) << 8 | b2) + 1
                n = b1 >> 4
                if n == 0:
                    n = data[s] + 0x12; s += 1
                else:
                    n += 2
                src = d - dist
                if dist >= n:
                    out[d:d + n] = out[src:src + n]; d += n
                else:
                    for _ in range(n):
                        out[d] = out[src]; d += 1; src += 1
    return bytes(out)


# ---------------------------------------------------------------- RARC
def rarc(data):
    """RARC → {경로: 바이트}. 안쪽 파일이 Yaz0 이면 푼다"""
    data = yaz0(data)
    assert data[:4] == b"RARC", data[:4]
    data_off = be32(data, 0x0C) + 0x20
    info = 0x20
    n_nodes, node_off = be32(data, info), be32(data, info + 4) + 0x20
    ent_off = be32(data, info + 0x0C) + 0x20
    str_off = be32(data, info + 0x14) + 0x20
    files = {}

    def walk(ni, path):
        o = node_off + ni * 0x10
        cnt, first = be16(data, o + 0x0A), be32(data, o + 0x0C)
        for k in range(cnt):
            e = ent_off + (first + k) * 0x14
            flags = data[e + 4]
            name = cstr(data, str_off + be16(data, e + 6))
            if name in (".", ".."):
                continue
            off, size = be32(data, e + 8), be32(data, e + 12)
            if flags & 0x02:
                walk(off, path + name + "/")
            else:
                files[path + name] = yaz0(data[data_off + off:data_off + off + size])

    root = cstr(data, str_off + be32(data, node_off + 4))
    walk(0, root + "/")
    return files


# ---------------------------------------------------------------- 텍스처 (GX 형식)
def _rgb565(v):
    v = v.astype(np.uint32)
    r = ((v >> 11) & 31) * 255 // 31
    g = ((v >> 5) & 63) * 255 // 63
    b = (v & 31) * 255 // 31
    return np.stack([r, g, b, np.full_like(r, 255)], -1).astype(np.uint8)


def _rgb5a3(v):
    v = v.astype(np.uint32)
    op = (v & 0x8000) != 0
    r = np.where(op, ((v >> 10) & 31) * 255 // 31, ((v >> 8) & 15) * 17)
    g = np.where(op, ((v >> 5) & 31) * 255 // 31, ((v >> 4) & 15) * 17)
    b = np.where(op, (v & 31) * 255 // 31, (v & 15) * 17)
    a = np.where(op, 255, ((v >> 12) & 7) * 255 // 7)
    return np.stack([r, g, b, a], -1).astype(np.uint8)


def _ia8(v):
    v = v.astype(np.uint32)
    i, a = v & 255, v >> 8
    return np.stack([i, i, i, a], -1).astype(np.uint8)


def _palette(fmt, raw):
    v = np.frombuffer(raw, ">u2")
    return [_ia8, _rgb565, _rgb5a3][fmt](v)


BLOCK = {0: (8, 8, 4), 1: (8, 4, 8), 2: (8, 4, 8), 3: (4, 4, 16), 4: (4, 4, 16), 5: (4, 4, 16),
         6: (4, 4, 32), 8: (8, 8, 4), 9: (8, 4, 8), 10: (4, 4, 16), 14: (8, 8, 4)}


def tex_size(fmt, w, h):
    bw, bh, bpp = BLOCK[fmt]
    return ((w + bw - 1) // bw) * ((h + bh - 1) // bh) * bw * bh * bpp // 8


def _unblock(px, w, h, bw, bh):
    """블록 순서 픽셀 (블록수, bh, bw, C) → (H, W, C)"""
    W = (w + bw - 1) // bw * bw
    H = (h + bh - 1) // bh * bh
    px = px.reshape(H // bh, W // bw, bh, bw, -1).transpose(0, 2, 1, 3, 4).reshape(H, W, -1)
    return px[:h, :w]


def decode_tex(fmt, w, h, data, pal_fmt=0, pal=b""):
    """GX 텍스처 → RGBA (h, w, 4) uint8"""
    bw, bh, bpp = BLOCK[fmt]
    n = tex_size(fmt, w, h)
    b = np.frombuffer(data[:n], np.uint8)
    if fmt == 14:   # CMPR: 8x8 = 2x2 DXT1 4x4
        blk = b.reshape(-1, 2, 2, 8)
        c0 = blk[..., 0].astype(np.uint16) << 8 | blk[..., 1]
        c1 = blk[..., 2].astype(np.uint16) << 8 | blk[..., 3]
        p0, p1 = _rgb565(c0).astype(np.int32), _rgb565(c1).astype(np.int32)
        gt = (c0 > c1)[..., None]
        p2 = np.where(gt, (2 * p0 + p1) // 3, (p0 + p1) // 2)
        p3 = np.where(gt, (p0 + 2 * p1) // 3, 0)
        p2[..., 3] = 255
        p3[..., 3] = np.where(gt[..., 0], 255, 0)
        cols = np.stack([p0, p1, p2, p3], -2)                    # (B,2,2,4,4)
        bits = blk[..., 4:8]                                     # 4 줄, 줄마다 바이트 하나 (2비트 x4, 위 비트가 왼쪽)
        idx = np.stack([(bits >> s) & 3 for s in (6, 4, 2, 0)], -1)   # (B,2,2,4row,4col)
        out = np.take_along_axis(cols[..., None, :, :].repeat(4, -3), idx[..., None].astype(np.int64), -2)
        # (B, by, bx, row, col, 4) → (B, 8, 8, 4)
        out = out.transpose(0, 1, 3, 2, 4, 5).reshape(-1, 8, 8, 4).astype(np.uint8)
        return _unblock(out, w, h, 8, 8)
    if fmt in (0, 8):   # I4, C4
        v = np.stack([b >> 4, b & 15], -1).reshape(-1)
    elif fmt in (1, 9, 2):
        v = b
    elif fmt in (3, 4, 5, 10):
        v = np.frombuffer(data[:n], ">u2")
    elif fmt == 6:   # RGBA32: 블록마다 AR 32바이트 + GB 32바이트
        blk = b.reshape(-1, 2, 16, 2)
        a, r = blk[:, 0, :, 0], blk[:, 0, :, 1]
        g, bb = blk[:, 1, :, 0], blk[:, 1, :, 1]
        px = np.stack([r, g, bb, a], -1).reshape(-1, 4, 4, 4)
        return _unblock(px, w, h, 4, 4)
    if fmt == 0:
        i = (v * 17).astype(np.uint8); px = np.stack([i, i, i, i], -1)
    elif fmt == 1:
        px = np.stack([v, v, v, v], -1)
    elif fmt == 2:
        i, a = (v & 15) * 17, (v >> 4) * 17
        px = np.stack([i, i, i, a], -1).astype(np.uint8)
    elif fmt == 3:
        px = _ia8(v)
    elif fmt == 4:
        px = _rgb565(v)
    elif fmt == 5:
        px = _rgb5a3(v)
    else:   # 팔레트
        p = _palette(pal_fmt, pal)
        v = v & 0x3FFF if fmt == 10 else v
        px = p[np.minimum(v.astype(np.int64), len(p) - 1)]
    return _unblock(px.reshape(-1, bh, bw, 4), w, h, bw, bh)


def bti_header(b, o):
    """BTI 헤더 32바이트 → dict (data/palette 오프셋은 헤더 기준)"""
    return dict(fmt=b[o], w=be16(b, o + 2), h=be16(b, o + 4), wrap_s=b[o + 6], wrap_t=b[o + 7],
                pal_fmt=b[o + 9], n_pal=be16(b, o + 0x0A), pal_off=be32(b, o + 0x0C),
                mips=b[o + 0x18], data_off=be32(b, o + 0x1C))


def bti_decode(b, o=0):
    h = bti_header(b, o)
    pal = b[o + h["pal_off"]:o + h["pal_off"] + h["n_pal"] * 2] if h["n_pal"] else b""
    return decode_tex(h["fmt"], h["w"], h["h"], b[o + h["data_off"]:], h["pal_fmt"], pal), h


# ---------------------------------------------------------------- J3D 모델
def rot_matrix(rx, ry, rz):
    """J3D 회전 (라디안): R = Rz * Ry * Rx"""
    cx, sx, cy, sy, cz, sz = math.cos(rx), math.sin(rx), math.cos(ry), math.sin(ry), math.cos(rz), math.sin(rz)
    Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return Rz @ Ry @ Rx


def trs(s, r, t):
    m = np.eye(4)
    m[:3, :3] = rot_matrix(*r) * np.array(s)[None, :]
    m[:3, 3] = t
    return m


class J3D:
    """BMD/BDL 하나. joints(이름, 부모, s r t), shapes(정점 묶음), materials(텍스처 번호), textures"""

    def __init__(self, data):
        self.b = b = data
        assert b[:4] == b"J3D2", b[:8]
        self.kind = b[4:8]
        n = be32(b, 0x0C)
        o = 0x20
        self.sec = {}
        for _ in range(n):
            tag, size = b[o:o + 4].decode(), be32(b, o + 4)
            self.sec[tag] = o
            o += size
        self._jnt1(); self._inf1(); self._vtx1(); self._evp1(); self._drw1(); self._mat3(); self._tex1(); self._shp1()

    # --- 뼈
    def _jnt1(self):
        b, o = self.b, self.sec["JNT1"]
        n = be16(b, o + 8)
        data, remap, names = o + be32(b, o + 0x0C), o + be32(b, o + 0x10), o + be32(b, o + 0x14)
        nm = self._names(names)
        self.joints = []
        for i in range(n):
            e = data + be16(b, remap + 2 * i) * 0x40
            s = struct.unpack_from(">3f", b, e + 4)
            r = [v * math.pi / 32768.0 for v in struct.unpack_from(">3h", b, e + 0x10)]
            t = struct.unpack_from(">3f", b, e + 0x18)
            self.joints.append(dict(name=nm[i], s=s, r=r, t=t, parent=-1))

    def _names(self, o):
        b = self.b
        n = be16(b, o)
        return [cstr(b, o + be16(b, o + 6 + 4 * i)) for i in range(n)]

    def _inf1(self):
        """장면 트리: 1 열기, 2 닫기, 0x10 관절, 0x11 재질, 0x12 도형. 관절 부모·도형 재질을 정한다"""
        b, o = self.b, self.sec["INF1"]
        p = o + be32(b, o + 0x14)
        stack, last = [], None
        self.shape_mat = {}
        near = lambda kind: next((x[1] for x in reversed(stack) if x and x[0] == kind), -1)
        while True:
            typ, idx = be16(b, p), be16(b, p + 2); p += 4
            if typ == 0:
                break
            if typ == 1:
                stack.append(last)
            elif typ == 2:
                last = stack.pop() if stack else None
            elif typ == 0x10:
                self.joints[idx]["parent"] = near("J")
                last = ("J", idx)
            elif typ == 0x11:
                last = ("M", idx)
            elif typ == 0x12:
                self.shape_mat[idx] = near("M") if not (last and last[0] == "M") else last[1]
                last = ("S", idx)

    def joint_world(self, local=None):
        """관절 월드 행렬들. local: 관절마다 4x4 (없으면 바인드 자세)"""
        n = len(self.joints)
        if local is None:
            local = [trs(j["s"], j["r"], j["t"]) for j in self.joints]
        W = [None] * n
        def get(i):
            if W[i] is None:
                p = self.joints[i]["parent"]
                W[i] = local[i] if p < 0 else get(p) @ local[i]
            return W[i]
        return [get(i) for i in range(n)]

    # --- 정점
    def _vtx1(self):
        b, o = self.b, self.sec["VTX1"]
        fmt = o + be32(b, o + 8)
        offs = [be32(b, o + 0x0C + 4 * i) for i in range(13)]
        size = be32(b, o + 4)
        self.arrays = {}
        formats = {}
        p = fmt
        while True:
            attr, comp, typ, frac = be32(b, p), be32(b, p + 4), be32(b, p + 8), b[p + 12]
            p += 16
            if attr == 0xFF:
                break
            formats[attr] = (comp, typ, frac)
        slot = {9: 0, 10: 1, 11: 2, 12: 3, 13: 4, 14: 5, 15: 6, 16: 7, 17: 8, 18: 9, 19: 10, 20: 11}
        for attr, (comp, typ, frac) in formats.items():
            si = slot.get(attr)
            if si is None or not offs[si]:
                continue
            start = o + offs[si]
            nxt = [x for x in offs if x > offs[si]]
            end = o + (min(nxt) if nxt else size)
            if attr == 9:
                nc = 2 if comp == 0 else 3
            elif attr == 10:
                nc = 3
            elif attr in (11, 12):
                nc = 4
                dt = {0: ">u2", 1: "u1", 2: "u1", 3: ">u2", 4: "u1", 5: "u1"}[typ]
                if typ in (0, 3):   # RGB565 / RGBA4
                    raw = np.frombuffer(b[start:end - (end - start) % 2], ">u2")
                    self.arrays[attr] = _rgb565(raw).astype(np.float32) / 255 if typ == 0 else \
                        np.stack([(raw >> s) & 15 for s in (12, 8, 4, 0)], -1).astype(np.float32) / 15
                    continue
                elif typ == 1:
                    raw = np.frombuffer(b[start:end - (end - start) % 3], np.uint8).reshape(-1, 3)
                    self.arrays[attr] = np.hstack([raw / 255.0, np.ones((len(raw), 1))]).astype(np.float32)
                    continue
                else:
                    raw = np.frombuffer(b[start:end - (end - start) % 4], np.uint8).reshape(-1, 4)
                    self.arrays[attr] = (raw / 255.0).astype(np.float32)
                    continue
            else:
                nc = 1 if comp == 0 else 2
            dt, sz = {0: ("u1", 1), 1: ("i1", 1), 2: (">u2", 2), 3: (">i2", 2), 4: (">f4", 4)}[typ]
            cnt = (end - start) // (sz * nc)
            v = np.frombuffer(b[start:start + cnt * sz * nc], dt).reshape(cnt, nc).astype(np.float64)
            if typ != 4:
                v = v / (1 << frac)
            self.arrays[attr] = v

    def _evp1(self):
        b = self.b
        self.envelopes, self.inv_bind = [], []
        if "EVP1" not in self.sec:
            return
        o = self.sec["EVP1"]
        n = be16(b, o + 8)
        cnt_o, idx_o, w_o, mat_o = [o + be32(b, o + 0x0C + 4 * i) for i in range(4)]
        k = 0
        for i in range(n):
            c = b[cnt_o + i]
            ids = [be16(b, idx_o + 2 * (k + j)) for j in range(c)]
            ws = [bef(b, w_o + 4 * (k + j)) for j in range(c)]
            self.envelopes.append(list(zip(ids, ws)))
            k += c
        if mat_o > o:
            nj = len(self.joints)
            for j in range(nj):
                m = np.eye(4)
                m[:3, :] = np.array(struct.unpack_from(">12f", b, mat_o + 48 * j)).reshape(3, 4)
                self.inv_bind.append(m)

    def _drw1(self):
        b, o = self.b, self.sec["DRW1"]
        n = be16(b, o + 8)
        w_o, d_o = o + be32(b, o + 0x0C), o + be32(b, o + 0x10)
        self.drw = [(b[w_o + i] != 0, be16(b, d_o + 2 * i)) for i in range(n)]

    # --- 재질 (텍스처 번호, 재질 색만)
    def _mat3(self):
        b, o = self.b, self.sec["MAT3"]
        n = be16(b, o + 8)
        off = [be32(b, o + 0x0C + 4 * i) for i in range(30)]
        ent, remap = o + off[0], o + off[1]
        names = self._names(o + off[2])
        texno = o + off[15]
        matcol = o + off[5]
        cull = o + off[4]
        blend = o + off[25]
        self.materials = []
        for i in range(n):
            e = ent + be16(b, remap + 2 * i) * 0x14C
            tex = []
            for k in range(8):
                t = be16(b, e + 0x84 + 2 * k)
                tex.append(be16(b, texno + 2 * t) if t != 0xFFFF else -1)
            mc = be16(b, e + 0x08)
            color = tuple(b[matcol + 4 * mc:matcol + 4 * mc + 4]) if mc != 0xFFFF else (255, 255, 255, 255)
            cm = b[e + 1]
            bl = be16(b, e + 0x148)
            bmode = tuple(b[blend + 4 * bl:blend + 4 * bl + 4]) if bl != 0xFFFF else (0, 1, 0, 0)
            self.materials.append(dict(name=names[i], tex=tex, color=color, flag=b[e],
                                       cull=be32(b, cull + 4 * cm) if cm != 0xFF else 2, blend=bmode))

    def _tex1(self):
        b, o = self.b, self.sec["TEX1"]
        n = be16(b, o + 8)
        h_o = o + be32(b, o + 0x0C)
        names = self._names(o + be32(b, o + 0x10))
        self.textures = []
        for i in range(n):
            ho = h_o + 0x20 * i
            self.textures.append(dict(name=names[i], off=ho, **bti_header(b, ho)))

    def texture(self, i):
        """텍스처 i → RGBA 배열"""
        img, _ = bti_decode(self.b, self.textures[i]["off"])
        return img

    # --- 도형
    def _shp1(self):
        b, o = self.b, self.sec["SHP1"]
        n = be16(b, o + 8)
        off = [be32(b, o + 0x0C + 4 * i) for i in range(8)]
        ent, remap = o + off[0], o + off[1]
        attr_o, mtab, prim_o, mdat, ploc = o + off[3], o + off[4], o + off[5], o + off[6], o + off[7]
        self.shapes = []
        for i in range(n):
            e = ent + be16(b, remap + 2 * i) * 0x28
            mtype, npk = b[e], be16(b, e + 2)
            a_off, first_md, first_pk = be16(b, e + 4), be16(b, e + 6), be16(b, e + 8)
            attrs = []
            p = attr_o + a_off
            while True:
                at, ty = be32(b, p), be32(b, p + 4); p += 8
                if at == 0xFF:
                    break
                attrs.append((at, ty))
            verts = []   # (drw 번호, 위치 idx, 법선 idx, 색 idx, uv0 idx)
            tris = []
            cur = [0] * 10
            for k in range(npk):
                pk = ploc + (first_pk + k) * 8
                psize, poff = be32(b, pk), be32(b, pk + 4)
                md = mdat + (first_md + k) * 8
                mcnt, mfirst = be16(b, md + 2), be32(b, md + 4)
                for j in range(mcnt):
                    v = be16(b, mtab + 2 * (mfirst + j))
                    if v != 0xFFFF:
                        cur[j] = v
                q, qend = prim_o + poff, prim_o + poff + psize
                while q < qend:
                    op = b[q]
                    if op == 0:
                        break
                    cnt = be16(b, q + 1); q += 3
                    idx = []
                    for _ in range(cnt):
                        rec = {}
                        for at, ty in attrs:
                            if ty == 1:
                                val = b[q]; q += 1
                            elif ty == 2:
                                val = b[q]; q += 1
                            elif ty == 3:
                                val = be16(b, q); q += 2
                            else:
                                val = 0
                            rec[at] = val
                        mi = rec.get(0, 0) // 3
                        verts.append((cur[mi], rec.get(9, 0), rec.get(10, -1), rec.get(11, -1), rec.get(13, -1)))
                        idx.append(len(verts) - 1)
                    if op == 0x90:
                        tris += [tuple(idx[t:t + 3]) for t in range(0, cnt - 2, 3)]
                    elif op == 0x98:
                        for t in range(cnt - 2):
                            a, c_, d = idx[t], idx[t + 1], idx[t + 2]
                            tris.append((a, c_, d) if t % 2 == 0 else (c_, a, d))
                    elif op == 0xA0:
                        for t in range(1, cnt - 1):
                            tris.append((idx[0], idx[t], idx[t + 1]))
            self.shapes.append(dict(mtype=mtype, verts=verts, tris=tris, attrs=[a for a, _ in attrs]))

    # --- 자세를 굳힌 메쉬
    def posed(self, world=None):
        """도형마다 (위치 N×3, 법선 N×3, uv N×2, 색 N×4, 삼각형 M×3, 주 관절 N). world: joint_world() 결과"""
        if world is None:
            world = self.joint_world()
        bind = self.joint_world()
        # DRW 항목마다 위치 변환 행렬과 주 관절
        drw_m, drw_j = [], []
        for weighted, idx in self.drw:
            if not weighted:
                drw_m.append(world[idx]); drw_j.append(idx)
            else:
                m = np.zeros((4, 4))
                best = max(self.envelopes[idx], key=lambda x: x[1])[0]
                for j, w in self.envelopes[idx]:
                    m += w * (world[j] @ self.inv_bind[j])
                drw_m.append(m); drw_j.append(best)
        P = self.arrays[9]
        Nn = self.arrays.get(10)
        UV = self.arrays.get(13)
        C = self.arrays.get(11)
        out = []
        for s in self.shapes:
            v = s["verts"]
            if not v:
                out.append(None); continue
            d = np.array([x[0] for x in v])
            pi = np.array([x[1] for x in v])
            M = np.stack([drw_m[k] for k in d])
            pos = np.einsum("nij,nj->ni", M[:, :3, :3], P[pi, :3]) + M[:, :3, 3]
            if Nn is not None and v[0][2] >= 0:
                nrm = np.einsum("nij,nj->ni", M[:, :3, :3], Nn[[x[2] for x in v]])
                nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
            else:
                nrm = np.zeros_like(pos); nrm[:, 1] = 1
            uv = UV[[x[4] for x in v]] if UV is not None and v[0][4] >= 0 else np.zeros((len(v), 2))
            col = C[[x[3] for x in v]] if C is not None and v[0][3] >= 0 else np.ones((len(v), 4))
            out.append(dict(pos=pos, nrm=nrm, uv=uv, col=col, tris=np.array(s["tris"], np.int64).reshape(-1, 3),
                            joint=np.array([drw_j[k] for k in d])))
        return out


# ---------------------------------------------------------------- BCK (뼈 애니메이션)
class BCK:
    def __init__(self, data):
        b = data
        assert b[:8] == b"J3D1bck1", b[:8]
        o = 0x20
        assert b[o:o + 4] == b"ANK1"
        self.loop = b[o + 8]
        ang = b[o + 9]
        self.rot_scale = (1 << ang) * math.pi / 32768.0
        self.length = be16(b, o + 0x0A)
        n = be16(b, o + 0x0C)
        ns, nr, nt = be16(b, o + 0x0E), be16(b, o + 0x10), be16(b, o + 0x12)
        jo, so, ro, to = [o + be32(b, o + 0x14 + 4 * i) for i in range(4)]
        self.S = np.frombuffer(b[so:so + 4 * ns], ">f4").astype(np.float64)
        self.R = np.frombuffer(b[ro:ro + 2 * nr], ">i2").astype(np.float64) * self.rot_scale
        self.T = np.frombuffer(b[to:to + 4 * nt], ">f4").astype(np.float64)
        self.tracks = []
        for j in range(n):
            e = jo + j * 54
            comp = [struct.unpack_from(">3H", b, e + 6 * k) for k in range(9)]
            # 축마다 (크기, 회전, 이동)
            self.tracks.append(comp)

    @staticmethod
    def _sample(table, cnt, idx, tan, t):
        if cnt == 1:
            return table[idx]
        stride = 3 if tan == 0 else 4
        keys = [(table[idx + k * stride], table[idx + k * stride + 1], table[idx + k * stride + 2],
                 table[idx + k * stride + (2 if stride == 3 else 3)]) for k in range(cnt)]
        if t <= keys[0][0]:
            return keys[0][1]
        for k in range(cnt - 1):
            t0, v0, _, out0 = keys[k]
            t1, v1, in1, _ = keys[k + 1]
            if t <= t1:
                d = t1 - t0
                u = (t - t0) / d if d > 0 else 0
                u2, u3 = u * u, u * u * u
                return (2 * u3 - 3 * u2 + 1) * v0 + (u3 - 2 * u2 + u) * out0 * d + (-2 * u3 + 3 * u2) * v1 + (u3 - u2) * in1 * d
        return keys[-1][1]

    def local(self, j, t, rest=None):
        """관절 j 의 t 프레임 지역 행렬 (트랙이 없으면 rest)"""
        if j >= len(self.tracks):
            return rest
        c = self.tracks[j]
        s, r, tr = [], [], []
        for ax in range(3):
            sc, rc, tc = c[ax * 3], c[ax * 3 + 1], c[ax * 3 + 2]
            s.append(self._sample(self.S, *sc, t))
            # 회전 탄젠트도 rot_scale 이 이미 곱해진 표에서 읽는다
            r.append(self._sample(self.R, *rc, t))
            tr.append(self._sample(self.T, *tc, t))
        return trs(s, r, tr)


# ---------------------------------------------------------------- JPA 파티클 텍스처 (JPAC2-10)
def jpa_textures(data):
    """Effect.arc 의 .jpc → [(이름, RGBA)]"""
    b = data
    out = []
    if b[:8] != b"JPAC2-10":
        return out
    ntex = be16(b, 0x0A)
    p = be32(b, 0x0C)
    for _ in range(ntex):
        if b[p:p + 4] != b"TEX1":
            break
        size = be32(b, p + 4)
        name = cstr(b, p + 0x0C)
        try:
            img, _ = bti_decode(b, p + 0x20)
            out.append((name, img))
        except Exception as ex:   # 모르는 형식은 건너뛴다
            out.append((name, None))
        p += size
    return out


# ---------------------------------------------------------------- BRK (재질 색 애니메이션), BTK (텍스처 좌표 애니메이션)
def _names_at(b, o):
    n = be16(b, o)
    return [cstr(b, o + be16(b, o + 6 + 4 * i)) for i in range(n)]


class BRK:
    """TRK1: 재질마다 레지스터 색(reg) / 상수 색(konst) RGBA 트랙. sample(재질, t) → {('reg'|'konst', 색 번호): (r,g,b,a)}"""

    def __init__(self, data):
        b = data
        o = 0x20
        assert b[o:o + 4] == b"TRK1", b[o:o + 4]
        self.loop, self.length = b[o + 8], be16(b, o + 0x0A)
        nreg, nk = be16(b, o + 0x0C), be16(b, o + 0x0E)
        cnt = [be16(b, o + 0x10 + 2 * i) for i in range(8)]
        offs = [be32(b, o + 0x20 + 4 * i) for i in range(14)]
        self.tracks = []
        for kind, n, anim, names, tabs in (("reg", nreg, offs[0], offs[4], (6, 7, 8, 9)),
                                           ("konst", nk, offs[1], offs[5], (10, 11, 12, 13))):
            if not n:
                continue
            nm = _names_at(b, o + names)
            tables = [np.frombuffer(b, ">i2", count=cnt[t - 6], offset=o + offs[t]).astype(np.float64) for t in tabs]
            for i in range(n):
                e = o + anim + i * 28
                comps = [struct.unpack_from(">3H", b, e + 6 * k) for k in range(4)]
                self.tracks.append(dict(kind=kind, mat=nm[i], reg=b[e + 24], comps=comps, tables=tables))

    def sample(self, t):
        out = []
        for tr in self.tracks:
            c = [BCK._sample(tr["tables"][k], *tr["comps"][k], t) for k in range(4)]
            out.append((tr["kind"], tr["mat"], tr["reg"], c))
        return out


class BTK:
    """TTK1: 재질의 텍스처 행렬 (u, v 이동·크기·회전). sample(t) → [(재질, 텍스처 행렬 번호, (su,sv), rot, (tu,tv))]"""

    def __init__(self, data):
        b = data
        o = 0x20
        assert b[o:o + 4] == b"TTK1", b[o:o + 4]
        self.loop, ang, self.length = b[o + 8], b[o + 9], be16(b, o + 0x0A)
        n = be16(b, o + 0x0C) // 3
        ns, nr, nt = be16(b, o + 0x0E), be16(b, o + 0x10), be16(b, o + 0x12)
        anim, names, mtx = o + be32(b, o + 0x14), o + be32(b, o + 0x1C), o + be32(b, o + 0x20)
        so, ro, to = o + be32(b, o + 0x28), o + be32(b, o + 0x2C), o + be32(b, o + 0x30)
        self.S = np.frombuffer(b[so:so + 4 * ns], ">f4").astype(np.float64)
        self.R = np.frombuffer(b[ro:ro + 2 * nr], ">i2").astype(np.float64) * ((1 << ang) * math.pi / 32768.0)
        self.T = np.frombuffer(b[to:to + 4 * nt], ">f4").astype(np.float64)
        nm = _names_at(b, names)
        self.tracks = [dict(mat=nm[i], mtx=b[mtx + i], c=[struct.unpack_from(">3H", b, anim + i * 54 + 6 * k) for k in range(9)])
                       for i in range(n)]

    def sample(self, t):
        out = []
        for tr in self.tracks:
            c = tr["c"]
            s = [BCK._sample(self.S, *c[ax * 3], t) for ax in range(2)]
            r = BCK._sample(self.R, *c[2 * 3 + 1], t)
            tt = [BCK._sample(self.T, *c[ax * 3 + 2], t) for ax in range(2)]
            out.append((tr["mat"], tr["mtx"], s, r, tt))
        return out


# ---------------------------------------------------------------- BCSV (JMap 표)
def bcsv(data):
    """BCSV → 줄 목록. 칸 이름이 해시라 칸 번호 순서의 값 목록으로 돌려준다 (문자열은 str, 정수는 int, 실수는 float)"""
    b = data
    n, nf, doff, esize = be32(b, 0), be32(b, 4), be32(b, 8), be32(b, 12)
    fields = [struct.unpack_from(">IIHBB", b, 16 + 12 * i) for i in range(nf)]
    strtab = doff + n * esize
    rows = []
    for r in range(n):
        base = doff + r * esize
        row = []
        for h, mask, off, shift, typ in fields:
            p = base + off
            if typ == 0:
                v = (be32(b, p) & mask) >> shift
            elif typ == 2:
                v = bef(b, p)
            elif typ == 4:
                v = (be16(b, p) & mask) >> shift
            elif typ == 5:
                v = (b[p] & mask) >> shift
            elif typ == 6:
                v = cstr(b, strtab + be32(b, p))
            else:
                v = None
            row.append(v)
        rows.append(row)
    return rows


# ---------------------------------------------------------------- JPA 파티클 리소스 (JPAC2-10, 갤럭시 1)
def _rgba(b, o):
    return tuple(b[o:o + 4])


def jpa_resources(data):
    """particles.jpc → ({리소스 번호: 방출기 dict}, 텍스처 이름 목록). 블록 오프셋은 JPAC2-10 (BEM1 0x7C, ESP1 0x60, FLD1 0x44)"""
    b = data
    assert b[:8] == b"JPAC2-10"
    nres, ntex, toff = be16(b, 8), be16(b, 10), be32(b, 12)
    tex_names, p = [], toff
    for _ in range(ntex):
        tex_names.append(cstr(b, p + 0x0C))
        p += be32(b, p + 4)
    out, p = {}, 0x10
    for _ in range(nres):
        rid, nb = be16(b, p), be16(b, p + 2)
        q = p + 8
        r = dict(id=rid, fld=[], tdb=[])
        for _ in range(nb):
            tag, size = b[q:q + 4].decode("latin1"), be32(b, q + 4)
            if tag == "BEM1":
                f = lambda k: bef(b, q + k)
                flags = be32(b, q + 8)
                r["bem"] = dict(volume=(flags >> 8) & 7, scl=[f(0x10), f(0x14), f(0x18)], trs=[f(0x1C), f(0x20), f(0x24)],
                                dir=[f(0x28), f(0x2C), f(0x30)], vel_omni=f(0x34), vel_axis=f(0x38), vel_rndm=f(0x3C),
                                vel_dir=f(0x40), spread=f(0x44), vel_ratio=f(0x48), rate=f(0x4C), rate_rndm=f(0x50),
                                life_rndm=f(0x54), sweep=f(0x58), min_rad=f(0x5C), air=f(0x60), moment=f(0x64),
                                rot=[bes16(b, q + 0x68 + 2 * i) for i in range(3)], max_frame=bes16(b, q + 0x6E),
                                start_frame=bes16(b, q + 0x70), life=bes16(b, q + 0x72), vol_size=be16(b, q + 0x74),
                                div=be16(b, q + 0x76), rate_step=b[q + 0x78])
            elif tag == "BSP1":
                flags = be32(b, q + 8)
                s = dict(shape=flags & 0xF, dir_type=(flags >> 4) & 7, rot_type=(flags >> 7) & 7,
                         color_in=(flags >> 15) & 7, alpha_in=(flags >> 18) & 1,
                         glbl_color=bool(flags & 0x1000), glbl_tex=bool(flags & 0x4000),
                         size=[bef(b, q + 0x10), bef(b, q + 0x14)], blend=be16(b, q + 0x18),
                         tex_flags=b[q + 0x1E], tex_anim_n=b[q + 0x1F], tex=b[q + 0x20], color_flags=b[q + 0x21],
                         prm_n=b[q + 0x22], env_n=b[q + 0x23], color_max=be16(b, q + 0x24),
                         prm=_rgba(b, q + 0x26), env=_rgba(b, q + 0x2A), anm_rndm=b[q + 0x2E])
                # 플립북 순서는 0x34 (tex_flags bit0), 색 표 위치는 머리의 u16 0x0C(prm)·0x0E(env), 칸마다 (프레임 u16, RGBA)
                s["tex_anim"] = list(b[q + 0x34:q + 0x34 + s["tex_anim_n"]]) if s["tex_flags"] & 0x01 else []
                table = lambda off, n: [(be16(b, q + off + 6 * i), _rgba(b, q + off + 6 * i + 2)) for i in range(n)]
                s["prm_anim"] = table(be16(b, q + 0x0C), s["prm_n"]) if s["color_flags"] & 0x02 else []
                s["env_anim"] = table(be16(b, q + 0x0E), s["env_n"]) if s["color_flags"] & 0x08 else []
                s["tex_random"] = bool(s["tex_flags"] & 0x10)
                r["bsp"] = s
            elif tag == "ESP1":
                flags = be32(b, q + 8)
                f = lambda k: bef(b, q + k)
                r["esp"] = dict(scale=bool(flags & 1), diff_xy=bool(flags & 2), scale_anm_x=(flags >> 8) & 3,
                                scale_anm_y=(flags >> 10) & 3, alpha=bool(flags & 0x10000), sin_wave=bool(flags & 0x20000),
                                rotate=bool(flags & 0x1000000),
                                scale_in_t=f(0x0C), scale_out_t=f(0x10), scale_in_x=f(0x14), scale_out_x=f(0x18),
                                scale_in_y=f(0x1C), scale_out_y=f(0x20), scale_out_rnd=f(0x24),
                                alpha_in_t=f(0x2C), alpha_out_t=f(0x30), alpha_in=f(0x34), alpha_base=f(0x38), alpha_out=f(0x3C),
                                wave_freq=f(0x40), wave_rnd=f(0x44), wave_amp=f(0x48),
                                rot_angle=f(0x4C), rot_angle_rnd=f(0x50), rot_speed=f(0x54), rot_speed_rnd=f(0x58), rot_dir=f(0x5C))
            elif tag == "FLD1":
                flags = be32(b, q + 8)
                f = lambda k: bef(b, q + k)
                r["fld"].append(dict(type=flags & 0xF, pos=[f(0x0C), f(0x10), f(0x14)], dis=[f(0x18), f(0x1C), f(0x20)],
                                     p1=f(0x24), p2=f(0x28), p3=f(0x2C)))
            elif tag == "TDB1":
                n = (size - 8) // 2
                r["tdb"] = [be16(b, q + 8 + 2 * i) for i in range(n)]
            elif tag == "SSP1":
                r["ssp"] = True
            elif tag == "ETX1":
                # 두 번째 텍스처 (flags 0x100): 0x26 = TDB 번호. 색·알파에 곱한다. 간접 텍스처(0x01)는 쓰지 않는다
                flags = be32(b, q + 8)
                r["etx"] = dict(second=b[q + 0x26] if flags & 0x100 else -1, ind=bool(flags & 1))
            q += size
        out[rid] = r
        p = q
    return out, tex_names
