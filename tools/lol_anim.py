"""LoL 뼈대(.skl)·스킨 메쉬(.skn)·애니메이션(.anm) 파서와 CPU 포즈 계산 (LeagueToolkit 형식 기준)

  skl  r3d2sklt (새 형식, 0x22FD4FC3): 관절 100 바이트 = flags u16, id i16, parent i16, pad, 이름 해시 u32, radius f32,
       로컬 이동3·크기3·회전4(xyzw), 역바인드 이동3·크기3·회전4, 이름 오프셋 i32
  skn  0x00112233: 하위 메쉬, 인덱스 u16, 정점 52 바이트 (위치3, 뼈 4×u8, 가중치4, 법선3, UV2)
  anm  r3d2canm (압축, v1~3): 키 = (시간 u16, 관절<<0 | 종류<<14 u16, 값 3×u16). 회전 = 48비트 양자화 사원수, 이동·크기 = 최소~최대 보간
       관절은 이름의 ELF 해시(소문자)로 skl 과 맞춘다.
  재생은 키 사이 선형(회전은 slerp) 보간. 원작은 Catmull-Rom 이지만 1인칭 몇 프레임 굳히기에는 차이가 작다.
"""
import struct
import numpy as np


def elf_hash(name):
    h = 0
    for c in name.lower().encode():
        h = ((h << 4) + c) & 0xFFFFFFFF
        g = h & 0xF0000000
        if g: h ^= g >> 24
        h &= ~g & 0xFFFFFFFF
    return h


def quat_mat(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def trs(t, q, s):
    M = np.eye(4); M[:3, :3] = quat_mat(q) * np.asarray(s); M[:3, 3] = t
    return M


class Skeleton:
    def __init__(self, data):
        _, nj, ninf, jo, _, io = struct.unpack_from("<HHIiii", data, 12)
        self.names, self.parent, self.hash, self.local, self.inv_bind = [], [], [], [], []
        for i in range(nj):
            o = jo + i * 100
            _, jid, par, _, nh = struct.unpack_from("<HhhhI", data, o)
            lt, ls, lq = struct.unpack_from("<3f", data, o + 16), struct.unpack_from("<3f", data, o + 28), struct.unpack_from("<4f", data, o + 40)
            it, is_, iq = struct.unpack_from("<3f", data, o + 56), struct.unpack_from("<3f", data, o + 68), struct.unpack_from("<4f", data, o + 80)
            nofs = struct.unpack_from("<i", data, o + 96)[0]
            self.names.append(data[o + 96 + nofs:].split(b"\0")[0].decode())
            self.parent.append(par); self.hash.append(nh)
            self.local.append((np.array(lt), np.array(lq), np.array(ls)))
            self.inv_bind.append(trs(it, iq, is_))
        self.influences = struct.unpack_from("<%dH" % ninf, data, io)
        self.index = {n: i for i, n in enumerate(self.names)}
        self.by_hash = {h: i for i, h in enumerate(self.hash)}

    def globals(self, locals_):
        """관절별 (이동, 회전, 크기) → 월드 행렬 (부모가 앞에 온다고 가정하지 않고 재귀)"""
        G = [None] * len(self.names)
        def g(i):
            if G[i] is None:
                L = trs(*locals_[i])
                G[i] = L if self.parent[i] < 0 else g(self.parent[i]) @ L
            return G[i]
        for i in range(len(G)): g(i)
        return np.array(G)


def read_skn(data):
    """-> 하위 메쉬 [(이름, 시작정점, 정점수, 시작인덱스, 인덱스수)], 인덱스, 위치, 법선, UV, 뼈(n,4), 가중치(n,4)"""
    major = struct.unpack_from("<H", data, 4)[0]
    o, subs = 8, []
    if major > 0:
        n = struct.unpack_from("<I", data, o)[0]; o += 4
        for _ in range(n):
            subs.append((data[o:o + 64].split(b"\0")[0].decode(),) + struct.unpack_from("<4I", data, o + 64)); o += 80
    if major == 4: o += 4
    ni, nv = struct.unpack_from("<II", data, o); o += 8
    vsize, vtype = (struct.unpack_from("<II", data, o) if major == 4 else (52, 0)); o += 48 if major == 4 else 0
    assert vtype == 0 and vsize == 52, (vtype, vsize)
    idx = np.frombuffer(data, np.uint16, ni, o); o += 2 * ni
    rec = np.frombuffer(data, np.dtype([("p", "<3f4"), ("b", "u1", 4), ("w", "<4f4"), ("n", "<3f4"), ("t", "<2f4")]), nv, o)
    return subs, idx, rec["p"].astype(np.float64), rec["n"].astype(np.float64), rec["t"].copy(), rec["b"].copy(), rec["w"].astype(np.float64)


def _quat48(v):
    bits = v[0] | (v[1] << 16) | (v[2] << 32)
    mi = (bits >> 45) & 3
    k = 1.41421356237
    a, b, c = (((bits >> s) & 32767) / 32767.0 * k - 1 / k for s in (30, 15, 0))
    d = np.sqrt(max(0.0, 1 - (a * a + b * b + c * c)))
    q = [(d, a, b, c), (a, d, b, c), (a, b, d, c), (a, b, c, d)][mi]
    return np.array(q)


class Animation:
    """키 목록: tracks[관절 해시] = {0: [(t, 사원수)], 1: [(t, 이동)], 2: [(t, 크기)]}"""
    def __init__(self, data):
        magic = data[:8]
        if magic != b"r3d2canm":
            raise ValueError("압축 anm(r3d2canm) 만 읽는다: %r" % magic)
        (self.version, _, _, _, nj, nf, _, self.duration, self.fps) = struct.unpack_from("<IIIIiiiff", data, 8)
        o = 8 + 4 * 9 + 6 * 4           # 오차 기준 3쌍
        tmin, tmax, smin, smax = (np.array(struct.unpack_from("<3f", data, o + 12 * i)) for i in range(4)); o += 48
        frames_off, _, hashes_off = struct.unpack_from("<iii", data, o)
        hashes = struct.unpack_from("<%dI" % nj, data, hashes_off + 12)
        rec = np.frombuffer(data, np.dtype([("t", "<u2"), ("j", "<u2"), ("v", "<u2", 3)]), nf, frames_off + 12)
        self.tracks = {h: {0: [], 1: [], 2: []} for h in hashes}
        for t, j, v in zip(rec["t"], rec["j"], rec["v"]):
            kind, jid = int(j) >> 14, int(j) & 0x3FFF
            time = t / 65535.0 * self.duration
            v = [int(x) for x in v]
            if kind == 0: val = _quat48(v)
            elif kind == 1: val = tmin + (tmax - tmin) * np.array(v) / 65535.0
            else: val = smin + (smax - smin) * np.array(v) / 65535.0
            self.tracks[hashes[jid]][kind].append((time, val))
        for tr in self.tracks.values():
            for k in tr: tr[k].sort(key=lambda x: x[0])

    @staticmethod
    def _sample(keys, t, rot):
        if not keys: return None
        if t <= keys[0][0]: return keys[0][1]
        if t >= keys[-1][0]: return keys[-1][1]
        lo, hi = 0, len(keys) - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if keys[mid][0] <= t: lo = mid
            else: hi = mid
        (t0, a), (t1, b) = keys[lo], keys[hi]
        u = 0.0 if t1 <= t0 else (t - t0) / (t1 - t0)
        if not rot: return a + (b - a) * u
        if a @ b < 0: b = -b
        q = a + (b - a) * u                   # nlerp (키가 촘촘해서 slerp 와 차이 없음)
        return q / np.linalg.norm(q)

    def pose(self, skel, t):
        """시간 t(초) 의 관절 로컬 (이동, 회전, 크기). 트랙 없는 관절은 바인드 로컬"""
        out = []
        for i, h in enumerate(skel.hash):
            lt, lq, ls = skel.local[i]
            tr = self.tracks.get(h)
            if tr:
                q = self._sample(tr[0], t, True); p = self._sample(tr[1], t, False); s = self._sample(tr[2], t, False)
                lq = lq if q is None else q; lt = lt if p is None else p; ls = ls if s is None else s
            out.append((lt, lq, ls))
        return out
