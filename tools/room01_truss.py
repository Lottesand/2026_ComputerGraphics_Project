"""1번 방 격납고 철골: 쌓아 올리는 격자탑 마디 모델을 코드로 만든다 (Meshy 는 가는 격자를 뭉갠다). 크레딧 0.
실행: python tools/room01_truss.py  → Cube/Cube/assets/rooms/01/{truss_gantry,mast}.mesh + _color.jpg _orm.jpg _normal.png
  truss_gantry  12 × 8 × 12 m 마디를 6 개 쌓음 (48m): 모서리 H형강 넷, 면마다 X 가새(ㄱ형강), 아래 가로보(H형강), 연결판 + 볼트
  mast   2.4 × 6 × 2.4 m 마디를 16 개 쌓음 (96m): 모서리 관 넷 + 면마다 지그재그 살 + 마디 띠판 (집게 기둥·갤러리 기둥)
바닥 가운데가 원점, 위로 쌓는다. 텍스처는 세로 띠 아틀라스 (u 0~.62 도장 강철, .62~.8 어두운 강철, .8~1 노랑·검정 경고):
  면마다 u 는 띠 안에서 늘이고 v 는 길이/4m 로 반복 (모델 텍스처는 GL_REPEAT)
"""
import struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

OUT = Path(__file__).resolve().parent.parent / "Cube/Cube/assets/rooms/01"
STRIP = {"paint": (0.02, 0.60), "dark": (0.64, 0.78), "hazard": (0.82, 0.98)}
V_TILE = 4.0


class Mesh:
    def __init__(self, strips=None):
        self.v, self.i = [], []
        self.strips = strips or STRIP

    def quad(self, p, n, u_rng, v0, v1):
        # p: 4 점 (반시계, 바깥에서 볼 때), u 는 띠 안 [a,b], v 는 v0..v1 (m/V_TILE)
        b = len(self.v)
        a, c = u_rng
        for k, (uu, vv) in enumerate(((a, v0), (c, v0), (c, v1), (a, v1))):
            self.v.append([*p[k], *n, uu, vv])
        ccw = np.dot(np.cross(np.subtract(p[1], p[0]), np.subtract(p[2], p[0])), n) >= 0   # 법선 쪽에서 반시계가 되게
        self.i += [b, b + 1, b + 2, b, b + 2, b + 3] if ccw else [b, b + 2, b + 1, b, b + 3, b + 2]

    def beam(self, p0, p1, side, up, w, t, strip="paint"):
        """p0→p1 축, side·up 은 단면 축 (단위). 단면 w(side) × t(up) 상자"""
        p0, p1 = np.array(p0, float), np.array(p1, float)
        ax = p1 - p0
        L = np.linalg.norm(ax)
        d = ax / L
        s = np.array(side, float); s = s - d * s.dot(d); s /= np.linalg.norm(s)
        u = np.cross(d, s)
        if np.dot(u, up) < 0: u = -u
        hs, hu = s * w / 2, u * t / 2
        corners = lambda q: [q - hs - hu, q + hs - hu, q + hs + hu, q - hs + hu]
        A, B = corners(p0), corners(p1)
        v1 = L / V_TILE
        rng = self.strips[strip]
        for k in range(4):                                   # 옆 네 면
            k2 = (k + 1) % 4
            n = (A[k] + A[k2]) / 2 - p0
            n /= np.linalg.norm(n)
            self.quad([A[k], A[k2], B[k2], B[k]], n, rng, 0, v1)
        cap = (rng[0], rng[0] + (rng[1] - rng[0]) * 0.3)
        self.quad([A[0], A[3], A[2], A[1]], -d, cap, 0, t / V_TILE)
        self.quad([B[0], B[1], B[2], B[3]], d, cap, 0, t / V_TILE)

    def hbeam(self, p0, p1, flange_dir, size, strip="paint"):
        """H형강: 플랜지 둘 (flange_dir 쪽으로 벌어짐) + 웨브"""
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = (p1 - p0) / np.linalg.norm(p1 - p0)
        f = np.array(flange_dir, float)
        g = np.cross(d, f)
        tf = size * 0.1
        for sgn in (-1, 1):
            o = f * sgn * (size / 2 - tf / 2)
            self.beam(p0 + o, p1 + o, g, f, size, tf, strip)
        self.beam(p0, p1, f, g, size - 2 * tf, tf * 0.8, strip)

    def angle(self, p0, p1, a, b, size, strip="paint"):
        """ㄱ형강: a·b 방향으로 다리 둘"""
        p0, p1 = np.array(p0, float), np.array(p1, float)
        a, b = np.array(a, float), np.array(b, float)
        t = size * 0.14
        self.beam(p0 + a * size / 2, p1 + a * size / 2, a, b, size, t, strip)
        self.beam(p0 + b * size / 2, p1 + b * size / 2, b, a, size, t, strip)

    def plate(self, c, a, b, wa, wb, t, strip="dark", bolts=0):
        c, a, b = np.array(c, float), np.array(a, float), np.array(b, float)
        n = np.cross(a, b)
        self.beam(c - a * wa / 2, c + a * wa / 2, b, n, wb, t, strip)
        if bolts:
            for x in np.linspace(-wa * 0.35, wa * 0.35, bolts):
                for y in (-wb * 0.3, wb * 0.3):
                    for sg in (1,):                                              # 바깥 면만 (삼각형 아끼기)
                        q = c + a * x + b * y + n * sg * (t / 2 + 0.03)
                        self.beam(q - n * sg * 0.03, q + n * sg * 0.03, a, b, 0.09, 0.09, "paint")

    def write(self, name):
        v = np.array(self.v, "<f4")
        i = np.array(self.i, "<u4")
        assert i.max() < len(v) and np.isfinite(v).all()
        (OUT / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(v), i.size) + v.tobytes() + i.tobytes())
        lo, hi = v[:, :3].min(0), v[:, :3].max(0)
        print(f"{name}: verts {len(v)} tris {i.size // 3} size {hi - lo}")


def truss_seg(m, y0):
    W, Hh = 12.0, 8.0
    o = W / 2 - 0.5
    X, Z, Y = np.array([1, 0, 0.]), np.array([0, 0, 1.]), np.array([0, 1, 0.])
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.hbeam((sx * o, 0, sz * o), (sx * o, Hh, sz * o), X, 1.0)                 # 모서리 기둥
            m.plate((sx * o, 0.15, sz * o), X, Z, 1.6, 1.6, 0.3, "dark")                 # 마디 이음 판
    for face in range(4):
        # 면: 바깥 법선 nrm, 면을 따라가는 축 t
        nrm = [X, -X, Z, -Z][face]
        t = Z if face < 2 else X
        c = nrm * o
        m.hbeam(c - t * o + Y * 0.45, c + t * o + Y * 0.45, Y, 0.9)                     # 아래 가로보
        for sg in (-1, 1):                                                                # X 가새
            a = c - t * o * sg + Y * 0.9
            b = c + t * o * sg + Y * (Hh - 0.1)
            m.angle(a + nrm * 0.25, b + nrm * 0.25, -nrm, Y, 0.45)
        m.plate(c + nrm * 0.35 + Y * (Hh * 0.5 + 0.45), t, Y, 1.3, 1.3, 0.12, "dark", bolts=2)   # 가새 교차 판
        for sg in (-1, 1):
            for yy in (0.9, Hh - 0.4):
                m.plate(c + t * (o - 0.9) * sg + nrm * 0.4 + Y * yy, t, Y, 1.2, 0.9, 0.1, "dark")
    for sg in (-1, 1):                                                                    # 바닥 평면 가새 (위에서 보면 X)
        m.angle((-o, 0.75, -o * sg), (o, 0.75, o * sg), Y, (X - Z * sg) / np.sqrt(2), 0.35)


def mast_seg(m, y0):
    W, Hh = 2.4, 6.0
    o = W / 2 - 0.15
    X, Z, Y = np.array([1, 0, 0.]), np.array([0, 0, 1.]), np.array([0, 1, 0.])
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.beam((sx * o, 0, sz * o), (sx * o, Hh, sz * o), X, Z, 0.3, 0.3)            # 모서리 관
    m.beam((0, 0.15, 0), (0, 0.45, 0), X, Z, W + 0.2, W + 0.2, "hazard")              # 마디 띠판
    for face in range(4):
        nrm = [X, -X, Z, -Z][face]
        t = Z if face < 2 else X
        c = nrm * o
        n = 4
        for k in range(n):                                                                 # 지그재그 살
            y0, y1 = 0.6 + k * (Hh - 0.6) / n, 0.6 + (k + 1) * (Hh - 0.6) / n
            sg = 1 if k % 2 else -1
            m.beam(c - t * o * sg + Y * y0, c + t * o * sg + Y * y1, nrm, t, 0.16, 0.12)


def textures(name, size=256):
    rng = np.random.default_rng(1)
    def noise(sc, ch=1):
        a = rng.random((size // sc + 2, size // sc + 2, ch))
        im = Image.fromarray((a * 255).astype(np.uint8).squeeze()).resize((size, size), Image.BICUBIC)
        return np.asarray(im, float) / 255.0
    u = np.linspace(0, 1, size, endpoint=False)[None, :].repeat(size, 0)
    v = np.linspace(0, 1, size, endpoint=False)[:, None].repeat(size, 1)
    n1, n2, n3 = noise(64), noise(16), noise(4)
    grime = 0.55 * n1 + 0.3 * n2 + 0.15 * n3
    streak = np.asarray(Image.fromarray((rng.random((8, size)) * 255).astype(np.uint8)).resize((size, size), Image.BICUBIC), float) / 255
    col = np.zeros((size, size, 3))
    paint = np.array([0.44, 0.46, 0.50]); dark = np.array([0.16, 0.17, 0.19])
    in_p, in_d, in_h = u < 0.62, (u >= 0.62) & (u < 0.80), u >= 0.80
    col[in_p] = paint
    col[in_d] = dark
    stripe = ((u + v) * 10 % 1.0) < 0.5
    col[in_h & stripe] = [0.86, 0.66, 0.14]
    col[in_h & ~stripe] = [0.08, 0.08, 0.08]
    dirt = (0.75 + 0.35 * grime - 0.25 * np.clip(streak - 0.55, 0, 1) * 2.5)[..., None]
    col *= dirt
    # 칠 벗겨진 곳: 밝은 금속
    chip = (noise(8) * 0.6 + n3 * 0.4) > 0.78
    col[chip] = col[chip] * 0.4 + np.array([0.55, 0.55, 0.57]) * 0.6
    # 리벳 줄·판 이음 (도장 띠 안, v 방향 0.5m 마다)
    hgt = np.zeros((size, size))
    seam = np.abs(((v * V_TILE) % 1.0) - 0.5) > 0.485
    hgt[seam & in_p] = -1.0
    rv = (np.abs(((v * V_TILE * 4) % 1.0) - 0.5) < 0.12) & (np.abs(((u / 0.62) * 3 % 1.0) - 0.5) > 0.40) & in_p
    hgt[rv] = 1.0
    hgt = np.asarray(Image.fromarray(((hgt + 1) * 127).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), float) / 255
    col[seam & in_p] *= 0.6
    gy, gx = np.gradient(hgt * 6.0 + grime * 0.6)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    rough = np.clip(0.45 + 0.4 * grime - 0.2 * chip, 0, 1)
    metal = np.where(chip, 0.95, np.where(in_h, 0.2, 0.55))
    orm = np.stack([np.ones_like(rough), rough, metal], -1)
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(OUT / f"{name}_color.jpg", quality=90)
    Image.fromarray((orm * 255).astype(np.uint8)).save(OUT / f"{name}_orm.jpg", quality=90)
    Image.fromarray(((nm * 0.5 + 0.5) * 255).astype(np.uint8)).save(OUT / f"{name}_normal.png", optimize=True)


def stack(name, seg, hseg, n):
    m = Mesh()
    for k in range(n):
        b = len(m.v)
        seg(m, 0.0)
        for q in m.v[b:]:
            q[1] += k * hseg
    m.write(name)
    textures(name)


if __name__ == "__main__":
    stack("truss_gantry", truss_seg, 8.0, 6)    # 48m 격자탑: N-01 탑 (폭 8 = 2/3 배) 은 하나, 모서리 탑 (179m) 은 넷을 쌓는다
    stack("mast", mast_seg, 6.0, 16)            # 96m 기둥 (갤러리 기둥·집게 기둥, y 배율로 길이 맞춤)
