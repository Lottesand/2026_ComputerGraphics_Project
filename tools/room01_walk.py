"""1번 방 격납고 발판: 캣워크·계단·나선 발판 모델을 코드로 만든다 (room01_truss.py 와 같은 방식, 크레딧 0).
실행: python tools/room01_walk.py  → Cube/Cube/assets/rooms/01/{catwalk,stair_gal,stair_cmd,spiral}.mesh + 텍스처 셋
방에서는 원래 상자(bo::bridge·bo::stairs·climb)를 보이지 않는 충돌로 남기고 이 모델만 그린다. 그래서 치수는 room_01.cpp 와 맞춘다:
  catwalk    폭 3, 길이 48 (6m 마디 8), 원점 = 발판 윗면 가운데, +z 로 길다. 방에서 폭·길이를 배율로 맞춘다
  stair_gal  갤러리 앞 긴 계단: 92칸, 칸마다 0.5 오르고 0.8 나아감, 폭 3. 원점 = 첫 칸 앞 모서리 가운데 (바닥), +z 로 오른다
             갤러리 층(14·30·46) 높이 근처는 양쪽 난간을 비워 옆걸음 자리를 둔다
  stair_cmd  지휘 갤러리 계단: 48칸, 같은 칸 크기, 폭 4, 난간 양쪽
  spiral     climb(14, 0→60, 16칸/바퀴) 와 같은 자리의 8각 발판 77개 + 탑에서 나온 팔 + 바깥 난간. 원점 = 탑 가운데 바닥.
             60→120 나선도 모양이 같아서 y 60 에 한 번 더 놓는다
텍스처 띠: u 0.02~0.58 격자 발판(그레이팅), 0.62~0.78 도장 강철, 0.82~0.98 노랑·검정 경고
"""
import math
import numpy as np
from PIL import Image, ImageFilter
from room01_truss import Mesh, OUT, V_TILE

WALK = {"grate": (0.02, 0.58), "paint": (0.62, 0.78), "dark": (0.62, 0.78), "hazard": (0.82, 0.98)}
X, Y, Z = np.array([1, 0, 0.]), np.array([0, 1, 0.]), np.array([0, 0, 1.])
RISE, RUN = 0.5, 0.8


def rails(m, p0, p1, side, posts, h=1.1):
    """p0→p1 (발판 윗면 선) 위에 난간: 기둥 posts 개, 손잡이·중간대·발끝막이"""
    p0, p1 = np.array(p0, float), np.array(p1, float)
    d = p1 - p0
    for k in range(posts):
        q = p0 + d * k / max(posts - 1, 1)
        m.beam(q, q + Y * h, X, Z, 0.07, 0.07)
    m.beam(p0 + Y * h, p1 + Y * h, side, Y, 0.08, 0.06)
    m.beam(p0 + Y * h * 0.5, p1 + Y * h * 0.5, side, Y, 0.05, 0.05)
    m.beam(p0 + Y * 0.08, p1 + Y * 0.08, Y, side, 0.16, 0.03, "hazard")


def catwalk():
    m = Mesh(WALK)
    W, SEG, N = 3.0, 6.0, 8
    z0 = -SEG * N / 2
    for k in range(N):
        a, b = z0 + k * SEG, z0 + (k + 1) * SEG
        m.beam((0, -0.04, a + 0.02), (0, -0.04, b - 0.02), X, Y, W - 0.1, 0.08, "grate")      # 발판 (마디 이음에 틈)
        for sx in (-1, 1):
            m.hbeam((sx * W / 2, -0.3, a), (sx * W / 2, -0.3, b), X, 0.45, "paint")            # 옆 보 (H형강, 웨브 세로)
        for t in (0.25, 0.75):
            zz = a + SEG * t
            m.beam((-W / 2, -0.17, zz), (W / 2, -0.17, zz), Z, Y, 0.14, 0.18, "dark")          # 가로 받침
        m.beam((-W / 2, -0.5, a + 0.6), (W / 2, -0.5, b - 0.6), Z, Y, 0.06, 0.06, "dark")     # 아래 X 버팀 (한 줄)
    for sx in (-1, 1):
        rails(m, (sx * (W / 2 - 0.05), 0, z0), (sx * (W / 2 - 0.05), 0, -z0), X, N * 4 + 1)
    m.write("catwalk")
    return "catwalk"


def stair(name, n, W, gaps):
    m = Mesh(WALK)
    for i in range(n):
        top = RISE * (i + 1)
        za, zb = RUN * i, RUN * (i + 1)
        m.beam((0, top - 0.04, za + 0.02), (0, top - 0.04, zb - 0.02), X, Y, W - 0.2, 0.08, "grate")   # 디딤판
        m.beam((0, top - 0.04, zb - 0.06), (0, top - 0.04, zb - 0.01), X, Y, W - 0.2, 0.09, "hazard")  # 앞 끝 띠
        m.beam((0, top - 0.17, zb - 0.05), (0, top - 0.17, zb - 0.04 + 0.01), X, Y, W - 0.2, 0.18, "dark")
    L, Hh = RUN * n, RISE * n
    for sx in (-1, 1):                                                                     # 옆판 (기울어진 C형강)
        x = sx * (W / 2 - 0.06)
        m.beam((x, -0.05, 0), (x, Hh - 0.45, L - 0.2), Y, X, 0.5, 0.12, "paint")
        for i in range(8, n, 12):                                                          # 받침 기둥 (바닥까지)
            z = RUN * (i + 0.5)
            m.beam((x, 0, z), (x, RISE * i - 0.4, z), X, Z, 0.25, 0.25, "paint")
    def gap(i):
        return any(abs(RISE * (i + 1) - g) < 2.6 for g in gaps)
    i = 0
    while i < n:                                                                           # 난간: 틈 사이 구간마다
        if gap(i):
            i += 1
            continue
        j = i
        while j + 1 < n and not gap(j + 1):
            j += 1
        for sx in (-1, 1):
            x = sx * (W / 2 - 0.06)
            rails(m, (x, RISE * (i + 1), RUN * (i + 0.5)), (x, RISE * (j + 1), RUN * (j + 0.5)), X, max(2, (j - i) // 3 + 1))
        i = j + 1
    m.write(name)
    return name


def prism(m, pts, y0, y1, strip, uvr):
    """윗면·아랫면은 점 pts (xz) 다각형 부채꼴, 옆면은 띠"""
    a, b = WALK[strip]
    c = np.mean(pts, 0)
    def uv(p):
        return (a + (b - a) * ((p[0] - c[0]) / uvr * 0.5 + 0.5), (p[1] - c[1]) / V_TILE)
    for yy, n in ((y1, Y), (y0, -Y)):
        for k in range(len(pts)):
            p, q = pts[k], pts[(k + 1) % len(pts)]
            tri = [np.array([c[0], yy, c[1]]), np.array([p[0], yy, p[1]]), np.array([q[0], yy, q[1]])]
            base = len(m.v)
            for t in tri:
                m.v.append([*t, *n, *uv((t[0], t[2]))])
            ccw = np.dot(np.cross(tri[1] - tri[0], tri[2] - tri[0]), n) >= 0
            m.i += [base, base + 1, base + 2] if ccw else [base, base + 2, base + 1]
    for k in range(len(pts)):
        p, q = pts[k], pts[(k + 1) % len(pts)]
        e = np.array([q[0] - p[0], 0, q[1] - p[1]])
        nn = np.cross(e, Y); nn /= np.linalg.norm(nn)
        if np.dot(nn, [p[0] - c[0], 0, p[1] - c[1]]) < 0: nn = -nn
        m.quad([np.array([p[0], y0, p[1]]), np.array([q[0], y0, q[1]]), np.array([q[0], y1, q[1]]), np.array([p[0], y1, p[1]])],
               nn, WALK["hazard"], 0, (y1 - y0) / V_TILE)


def spiral():
    # room_01.cpp climb(x, z, 14, 0, 60, 3.4, …, 16) 과 같은 계산
    r, y0, y1, per = 14.0, 0.0, 60.0, 16
    q = per // 4
    n = math.ceil((y1 - y0) / 0.8)
    n = ((n - 1 + q - 1) // q) * q + 1
    da = 2 * math.pi / per
    m = Mesh(WALK)
    R = 1.8                                                                                # 8각 (변이 축에 나란: 꼭짓점 22.5°) → 1.7 상자 안
    prev = None
    for i in range(n):
        a = i * da
        y = y0 + (y1 - y0) * (i + 1) / n
        cx, cz = math.cos(a) * r, math.sin(a) * r
        pts = [(cx + R * math.cos(math.radians(22.5 + 45 * k)), cz + R * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
        prism(m, pts, y - 0.12, y - 0.02, "grate", R)
        er = np.array([math.cos(a), 0, math.sin(a)])
        et = np.array([-math.sin(a), 0, math.cos(a)])
        m.beam(er * 6.6 + Y * (y - 0.3), er * (r + 1.2) + Y * (y - 0.3), et, Y, 0.22, 0.3, "paint")   # 탑에서 나온 팔
        m.beam(er * 6.6 + Y * (y - 2.4), er * (r - 1.0) + Y * (y - 0.45), et, Y, 0.14, 0.14, "paint")  # 비스듬한 받침
        p = er * (r + 1.55) + Y * y
        m.beam(p, p + Y * 1.1, X, Z, 0.07, 0.07)                                             # 바깥 난간 기둥
        if prev is not None:
            m.beam(prev + Y * 1.1, p + Y * 1.1, et, Y, 0.08, 0.06)
            m.beam(prev + Y * 0.55, p + Y * 0.55, et, Y, 0.05, 0.05)
        prev = p
    m.write("spiral")
    return "spiral"


def textures(name, size=256):
    rng = np.random.default_rng(7)
    def noise(sc):
        a = rng.random((size // sc + 2, size // sc + 2))
        return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).resize((size, size), Image.BICUBIC), float) / 255.0
    u = np.linspace(0, 1, size, endpoint=False)[None, :].repeat(size, 0)
    v = np.linspace(0, 1, size, endpoint=False)[:, None].repeat(size, 1)
    grime = 0.55 * noise(64) + 0.3 * noise(16) + 0.15 * noise(4)
    g0, g1 = WALK["grate"]
    in_g, in_p, in_h = (u >= g0 - 0.02) & (u < 0.60), (u >= 0.60) & (u < 0.80), u >= 0.80
    gu = (u - g0) / (g1 - g0)
    # 그레이팅: 세로 받침살 (폭 방향 24 줄) + 가로 꼰살 (1m 에 5 줄). 틈은 어둡다 (밑이 비친다)
    bear = np.abs((gu * 24) % 1.0 - 0.5) > 0.30
    cross = np.abs((v * V_TILE * 5) % 1.0 - 0.5) > 0.36
    bar = bear | cross
    hgt = np.zeros((size, size))
    hgt[in_g & bar] = 1.0
    col = np.zeros((size, size, 3))
    col[in_g] = [0.05, 0.055, 0.065]
    col[in_g & bar] = [0.36, 0.38, 0.41]
    col[in_p] = [0.44, 0.46, 0.50]
    stripe = ((u + v * 4) * 6 % 1.0) < 0.5
    col[in_h & stripe] = [0.86, 0.66, 0.14]
    col[in_h & ~stripe] = [0.08, 0.08, 0.08]
    col *= (0.72 + 0.4 * grime)[..., None]
    wear = (noise(8) * 0.6 + noise(4) * 0.4) > 0.74                                         # 닳은 곳: 밝은 금속
    col[wear & (bar | ~in_g)] = col[wear & (bar | ~in_g)] * 0.45 + np.array([0.6, 0.6, 0.62]) * 0.55
    hgt = np.asarray(Image.fromarray((hgt * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8)), float) / 255
    gy, gx = np.gradient(hgt * 5.0 + grime * 0.5)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    rough = np.clip(0.4 + 0.45 * grime - 0.25 * wear, 0, 1)
    metal = np.where(wear, 0.95, np.where(in_h, 0.2, 0.6))
    orm = np.stack([np.ones_like(rough), rough, metal], -1)
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(OUT / f"{name}_color.jpg", quality=88)
    Image.fromarray((orm * 255).astype(np.uint8)).save(OUT / f"{name}_orm.jpg", quality=88)
    Image.fromarray(((nm * 0.5 + 0.5) * 255).astype(np.uint8)).save(OUT / f"{name}_normal.png", optimize=True)


if __name__ == "__main__":
    for nm in (catwalk(), stair("stair_gal", 92, 3.0, (14.0, 30.0)), stair("stair_cmd", 48, 4.0, ()), spiral()):
        textures(nm)
