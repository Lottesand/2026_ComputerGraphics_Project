"""League of Legends .wad.client reader (WAD v3.x, zstd) + xxhash64 path hashing.

python tools/lol_wad.py <file.wad.client> [--stats]
"""
import struct, sys, compression.zstd as zstd

M64 = (1 << 64) - 1
P1, P2, P3, P4, P5 = (0x9E3779B185EBCA87, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9,
                      0x85EBCA77C2B2AE63, 0x27D4EB2F165667C5)


def _rotl(x, r):
    return ((x << r) | (x >> (64 - r))) & M64


def _round(acc, v):
    acc = (acc + v * P2) & M64
    return (_rotl(acc, 31) * P1) & M64


def _merge(acc, v):
    acc ^= _round(0, v)
    return (acc * P1 + P4) & M64


def xxh64(data, seed=0):
    n = len(data); i = 0
    if n >= 32:
        v1 = (seed + P1 + P2) & M64; v2 = (seed + P2) & M64; v3 = seed; v4 = (seed - P1) & M64
        while i + 32 <= n:
            a, b, c, d = struct.unpack_from("<4Q", data, i)
            v1 = _round(v1, a); v2 = _round(v2, b); v3 = _round(v3, c); v4 = _round(v4, d); i += 32
        h = (_rotl(v1, 1) + _rotl(v2, 7) + _rotl(v3, 12) + _rotl(v4, 18)) & M64
        for v in (v1, v2, v3, v4):
            h = _merge(h, v)
    else:
        h = (seed + P5) & M64
    h = (h + n) & M64
    while i + 8 <= n:
        k = _round(0, struct.unpack_from("<Q", data, i)[0])
        h = (_rotl(h ^ k, 27) * P1 + P4) & M64; i += 8
    if i + 4 <= n:
        h = (_rotl(h ^ (struct.unpack_from("<I", data, i)[0] * P1 & M64), 23) * P2 + P3) & M64; i += 4
    while i < n:
        h = (_rotl(h ^ (data[i] * P5 & M64), 11) * P1) & M64; i += 1
    h ^= h >> 33; h = (h * P2) & M64; h ^= h >> 29; h = (h * P3) & M64; h ^= h >> 32
    return h


def path_hash(p):
    return xxh64(p.lower().replace("\\", "/").encode())


class Wad:
    def __init__(self, path):
        self.f = open(path, "rb")
        magic, major, minor = struct.unpack("<2sBB", self.f.read(4))
        assert magic == b"RW" and major == 3, (magic, major, minor)
        self.version = (major, minor)
        self.f.seek(4 + 256 + 8)
        (count,) = struct.unpack("<I", self.f.read(4))
        self.entries = {}
        for _ in range(count):
            h, off, csize, size, typ, dup, sub, cks = struct.unpack("<QIIIBBHQ", self.f.read(32))
            self.entries[h] = (off, csize, size, typ & 0xF)

    def read_hash(self, h):
        off, csize, size, typ = self.entries[h]
        self.f.seek(off); raw = self.f.read(csize)
        if typ == 0:
            return raw
        if typ in (3, 4):
            if typ == 4 and raw[:4] != b"\x28\xb5\x2f\xfd":
                # subchunked: leading raw subchunk(s); find first zstd frame
                j = raw.find(b"\x28\xb5\x2f\xfd")
                return raw[:j] + zstd.decompress(raw[j:]) if j >= 0 else raw
            return zstd.decompress(raw)
        if typ == 1:
            import gzip; return gzip.decompress(raw)
        raise ValueError("unsupported wad entry type %d" % typ)

    def read(self, path):
        return self.read_hash(path_hash(path))

    def has(self, path):
        return path_hash(path) in self.entries


if __name__ == "__main__":
    assert xxh64(b"") == 0xEF46DB3751D8E999, hex(xxh64(b""))
    w = Wad(sys.argv[1])
    types = {}
    for e in w.entries.values():
        types[e[3]] = types.get(e[3], 0) + 1
    print("[wad] version=%d.%d entries=%d types=%s" % (*w.version, len(w.entries), types))
    if "--stats" in sys.argv:
        mags = {}
        for h in w.entries:
            try:
                d = w.read_hash(h)[:4]
            except Exception as ex:
                d = b"ERR!"
            mags[d] = mags.get(d, 0) + 1
        for k, v in sorted(mags.items(), key=lambda kv: -kv[1])[:25]:
            print("  ", k, v)
