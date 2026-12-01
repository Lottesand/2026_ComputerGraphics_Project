"""10번 방 성수동: OpenStreetMap 건물·길·고가 선로 → 레벨 OBJ (bake_level_room.py --room 10 이 굽는다)

실행: python tools/seongsu_export.py [--fetch]      (--fetch: 지도 데이터를 새로 받는다. 없으면 받아 둔 osm.json 을 쓴다)
      python tools/bake_level_room.py --room 10
씀:   Cube/Cube/assets/rooms/10/raw/seongsu/seongsu.obj (+ .mtl, 텍스처 png)
좌표: 디올 성수(연무장5길 7) 를 기준으로 지도를 반시계 20도 돌려 연무장길·2호선 고가를 x 축과 나란히,
      방 가운데 = 돌린 좌표 (0, 45m 북쪽). 방 x = 동쪽(돌린), 방 z = 남쪽(돌린), 지면 y = 0. 실제 크기 1:1
층:   방 안(반경 162m)에 걸친 건물은 잘리지 않게 통째로 + 충돌.  그 밖 실제 건물(반경 ~520m) = 배경(_bg, 충돌 없음).
      그 너머 ~1.1km 까지는 지도 대신 코드로 만든 서울 도시 덩어리(아파트·빌딩) 배경 고리
"""
import argparse, json, math, os, random, urllib.parse, urllib.request
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "10", "raw", "seongsu")
LAT0, LON0 = 37.5440233, 127.0524975        # 디올 성수
ROT = math.radians(20.0)
CY = 45.0                                    # 방 가운데 = 디올에서 돌린 북쪽 45m
EXT = 162.0                                  # 방 반경
REAL_R = 520.0                               # 실제 지도 배경 반경 (정사각)
FAKE_R = 1100.0                              # 코드로 만든 도시 배경 반경
KX, KY = 111320 * math.cos(math.radians(LAT0)), 110540


def fetch(path):
    dl, dn = (REAL_R + 120) / KY, (REAL_R + 120) / KX
    bb = f"{LAT0 - dl},{LON0 - dn},{LAT0 + dl},{LON0 + dn}"
    q = (f'[out:json][timeout:120];(way["building"]({bb});relation["building"]({bb});way["highway"]({bb});'
         f'way["railway"]({bb});way["leisure"]({bb});way["landuse"]({bb});node["name"="Dior"]({bb}););out geom tags;')
    import time
    for host in ["https://overpass-api.de/api/interpreter"] * 4 + ["https://overpass.private.coffee/api/interpreter"]:
        try:
            time.sleep(3)
            r = urllib.request.Request(host, urllib.parse.urlencode({"data": q}).encode(), {"User-Agent": "cube-classproject/1.0"})
            d = json.load(urllib.request.urlopen(r, timeout=180))
            json.dump(d, open(path, "w", encoding="utf-8"), ensure_ascii=False)
            print("fetched", host, len(d["elements"]))
            return
        except Exception as e:
            print("fetch fail", host, e)
    raise SystemExit("지도 데이터를 못 받았다")


def to_room(lat, lon):
    x, y = (lon - LON0) * KX, (lat - LAT0) * KY
    c, s = math.cos(ROT), math.sin(ROT)
    X, Y = x * c - y * s, x * s + y * c - CY
    return X, -Y        # 방 x, 방 z (z = 남쪽)


# ---------------- 텍스처 (코드로 그린다) ----------------
def noise_img(w, h, scale, seed, amp):
    rs = np.random.RandomState(seed)
    small = rs.rand(max(2, h // scale), max(2, w // scale))
    im = Image.fromarray((small * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    return (np.asarray(im, np.float32) / 255.0 - 0.5) * amp


def save(name, arr):
    Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).save(os.path.join(OUT, name))


def brick_field(w, h, bw, bh, base, seed, mortar=(150, 140, 128)):
    rs = np.random.RandomState(seed)
    a = np.zeros((h, w, 3), np.float32)
    for row in range(0, h // bh + 1):
        off = (bw // 2) * (row % 2)
        for col in range(-1, w // bw + 2):
            x0, y0 = col * bw + off, row * bh
            k = 0.82 + 0.3 * rs.rand()
            tint = np.array(base) * k + rs.randn(3) * 6
            a[max(0, y0):min(h, y0 + bh), max(0, x0):min(w, x0 + bw)] = tint
            a[max(0, y0):min(h, y0 + 1), max(0, x0):min(w, x0 + bw)] = mortar
            if 0 <= x0 < w:
                a[max(0, y0):min(h, y0 + bh), x0:x0 + 1] = mortar
    a += noise_img(w, h, 8, seed + 1, 30)[..., None]
    return a


def window_grid(a, cols, rows_px, frame=(40, 42, 46), glass=(70, 88, 104), wfrac=0.55, top=0.25, bot=0.78, seed=0, lit=0.0):
    """한 장 = 가로 cols 창, 세로 한 층. 창틀 + 유리(하늘 반사 세로 그라데이션)"""
    h, w = a.shape[:2]
    rs = np.random.RandomState(seed)
    cw = w / cols
    for c in range(cols):
        x0 = int(c * cw + cw * (1 - wfrac) / 2)
        x1 = int(c * cw + cw * (1 + wfrac) / 2)
        y0, y1 = int(h * top), int(h * bot)
        a[y0 - 3:y1 + 3, x0 - 3:x1 + 3] = frame
        g = np.linspace(1.15, 0.7, y1 - y0)[:, None, None] * np.array(glass, np.float32)
        if rs.rand() < lit:
            g = g * 0.4 + np.array([200, 170, 120]) * 0.6
        a[y0:y1, x0:x1] = g
        a[y0:y1, (x0 + x1) // 2 - 1:(x0 + x1) // 2 + 1] = frame     # 가운데 창살
        a[y1 + 3:y1 + 8, x0 - 6:x1 + 6] = np.array(frame) * 1.6       # 창턱
    return a


def make_textures():
    T = {}
    S = 512
    # 1 붉은 벽돌 + 창 (한 장 = 가로 7m, 한 층 3.5m) : 성수동 공장·창고를 고친 건물
    for i, base in enumerate([(128, 54, 42), (104, 46, 38), (140, 80, 62)]):
        a = brick_field(S, S, 22, 8, base, 10 + i)
        window_grid(a, 2, S, seed=20 + i, lit=0.05)
        save(f"brick{i}.png", a); T[f"brick{i}"] = (f"brick{i}.png", 7.0, 3.5)
    # 2 노출 콘크리트 + 큰 창
    for i, base in enumerate([(158, 156, 150), (120, 120, 118)]):
        a = np.ones((S, S, 3), np.float32) * np.array(base) + noise_img(S, S, 16, 30 + i, 26)[..., None] + noise_img(S, S, 3, 40 + i, 10)[..., None]
        for y in range(0, S, S // 3):
            a[y:y + 2] *= 0.8          # 거푸집 이음매
        for x in range(0, S, S // 4):
            a[:, x:x + 2] *= 0.82
        for yy in range(S // 6, S, S // 3):
            for xx in range(S // 8, S, S // 4):
                a[yy - 2:yy + 3, xx - 2:xx + 3] *= 0.6     # 거푸집 구멍
        window_grid(a, 2, S, frame=(30, 30, 32), glass=(60, 76, 90), wfrac=0.7, top=0.18, bot=0.82, seed=50 + i)
        save(f"conc{i}.png", a); T[f"conc{i}"] = (f"conc{i}.png", 8.0, 3.6)
    # 3 칠한 벽 (흰·회·검정 상가 건물)
    for i, base in enumerate([(214, 210, 200), (64, 66, 70), (196, 184, 160)]):
        a = np.ones((S, S, 3), np.float32) * np.array(base) + noise_img(S, S, 24, 60 + i, 14)[..., None]
        a[S - 6:] *= 0.75
        window_grid(a, 3, S, frame=(34, 36, 40) if i != 1 else (150, 150, 150), seed=70 + i, wfrac=0.6)
        save(f"paint{i}.png", a); T[f"paint{i}"] = (f"paint{i}.png", 9.0, 3.3)
    # 4 유리 커튼월 (높은 빌딩)
    a = np.zeros((S, S, 3), np.float32)
    sky = np.linspace(1.0, 0.55, S)[:, None]
    a[:] = (np.array([92, 106, 116]) * sky[..., None]) + noise_img(S, S, 64, 80, 14)[..., None]
    for x in range(0, S, S // 6):
        a[:, x:x + 5] = (52, 58, 64)
    for y in range(0, S, S // 2):
        a[y:y + 8] = (60, 64, 70)
    save("glass.png", a); T["glass"] = ("glass.png", 9.0, 7.6)
    # 5 창고 골함석 (창 없음)
    a = np.ones((S, S, 3), np.float32) * np.array([112, 118, 120])
    ridge = (np.sin(np.arange(S) / S * 2 * math.pi * 24) * 9)[None, :, None]
    a = a + ridge + noise_img(S, S, 20, 90, 12)[..., None]
    a += np.abs(noise_img(S, S, 40, 91, 50))[..., None] * np.array([0.5, 0.2, 0.0]) * (noise_img(S, S, 40, 92, 1) > 0.2)[..., None]   # 녹 얼룩
    save("metal.png", a); T["metal"] = ("metal.png", 6.0, 6.0)
    # 6 1층 가게 (통유리 + 간판 띠 + 차양) : 한 장 = 가로 6m, 높이 4m
    rs = np.random.RandomState(100)
    for i in range(4):
        a = np.ones((S, S, 3), np.float32) * np.array([38, 38, 40])
        sign = np.array([[230, 225, 215], [30, 30, 32], [176, 70, 50], [60, 90, 70]][i], np.float32)
        a[:int(S * 0.2)] = sign + noise_img(S, int(S * 0.2), 16, 110 + i, 10)[..., None][:int(S * 0.2)]
        g = np.linspace(0.9, 1.25, S - int(S * 0.27))[:, None, None] * np.array([92, 100, 104], np.float32)
        a[int(S * 0.27):] = g
        for x in (0, S // 2):          # 문틀
            a[int(S * 0.27):, x:x + 10] = (25, 25, 27)
        a[int(S * 0.27):int(S * 0.29)] = (25, 25, 27)
        inside = rs.rand(8, 3) * 60 + 70      # 가게 안 진열 (어둡고 흐릿한 덩어리)
        for k in range(8):
            x0 = rs.randint(10, S - 60); y0 = rs.randint(int(S * 0.55), S - 40)
            a[y0:y0 + 36, x0:x0 + 50] = a[y0:y0 + 36, x0:x0 + 50] * 0.75 + inside[k] * 0.25
        a = np.asarray(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), np.float32)
        if i % 2 == 0:                  # 차양
            stripe = ((np.arange(S) // 24) % 2)[None, :, None]
            a[int(S * 0.2):int(S * 0.27)] = np.where(stripe, (210, 205, 195), (120, 40, 36))
        save(f"shop{i}.png", a); T[f"shop{i}"] = (f"shop{i}.png", 6.0, 4.0)
    # 7 디올 성수: 연한 회백색 판 + 높은 아치 창 + 가운데 DIOR 글자 띠 (한 장 = 가로 10m, 높이 = 건물 전체 12m)
    a = np.ones((S, S, 3), np.float32) * np.array([226, 222, 214]) + noise_img(S, S, 32, 120, 8)[..., None]
    for x in range(0, S, S // 16):
        a[:, x:x + 2] *= 0.9
    for cx in (S // 4, 3 * S // 4):
        x0, x1, y0, y1 = cx - 46, cx + 46, int(S * 0.38), int(S * 0.97)
        a[y0:y1, x0:x1] = np.linspace(0.75, 0.45, y1 - y0)[:, None, None] * np.array([150, 160, 168])
        yy, xx = np.mgrid[y0 - 46:y0, x0:x1]
        m = ((xx - cx) ** 2 + (yy - y0) ** 2) < 46 ** 2
        sub = a[y0 - 46:y0, x0:x1]; sub[m] = (110, 118, 126)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    try:
        f = ImageFont.truetype(r"C:\Windows\Fonts\georgia.ttf", 64)
    except OSError:
        f = ImageFont.load_default()
    d.text((S // 2, int(S * 0.2)), "DIOR", font=f, fill=(40, 40, 44), anchor="mm")
    im.save(os.path.join(OUT, "dior.png")); T["dior"] = ("dior.png", 10.0, 12.0)
    # 8 지붕 (콘크리트 + 방수 얼룩 + 실외기)
    a = np.ones((S, S, 3), np.float32) * np.array([128, 128, 124]) + noise_img(S, S, 32, 130, 14)[..., None] + noise_img(S, S, 4, 131, 8)[..., None]
    a[:, :, 1] += (noise_img(S, S, 48, 132, 1) > 0.25) * 8       # 초록 방수 페인트 (옅게)
    for k in range(5):
        x0, y0 = rs.randint(0, S - 60), rs.randint(0, S - 60)
        a[y0:y0 + 40, x0:x0 + 56] = (176, 178, 176)
        a[y0 + 8:y0 + 32, x0 + 8:x0 + 32] = (70, 72, 74)
    save("roof.png", a); T["roof"] = ("roof.png", 16.0, 16.0)
    # 9 바닥 보도 블록 (4m)
    a = np.ones((S, S, 3), np.float32) * np.array([132, 126, 120])
    for y in range(0, S, 32):
        for x in range(0, S, 64):
            o = 32 * ((y // 32) % 2)
            a[y:y + 32, (x + o) % S:(x + o) % S + 64] *= 0.9 + 0.2 * rs.rand()
    a[::32] *= 0.6
    for y in range(0, S, 32):
        o = 32 * ((y // 32) % 2)
        a[y:y + 32, o::64] *= 0.6
    a += noise_img(S, S, 16, 140, 16)[..., None]
    save("paver.png", a); T["paver"] = ("paver.png", 4.0, 4.0)
    # 10 아스팔트 (골목: 무늬 없음, 큰길: 노란 가운데 선) : u = 폭 방향 0~1, v = 길이 6m
    for nm, line in (("road", True), ("alley", False)):
        a = np.ones((S, S, 3), np.float32) * np.array([58, 58, 60]) + noise_img(S, S, 4, 150, 18)[..., None] + noise_img(S, S, 40, 151, 16)[..., None]
        if line:
            a[:, S // 2 - 12:S // 2 - 4] = (200, 160, 40); a[:, S // 2 + 4:S // 2 + 12] = (200, 160, 40)
            a[:S // 2, 18:26] = (210, 210, 205); a[:S // 2, S - 26:S - 18] = (210, 210, 205)
        else:
            a[:, :10] *= 1.3; a[:, -10:] *= 1.3     # 가장자리 배수 홈
        save(f"{nm}.png", a); T[nm] = (f"{nm}.png", 1.0, 6.0)
    # 11 공원 잔디, 12 고가 콘크리트, 13 아파트(배경), 14 고가 옆면 (2호선 초록 띠)
    a = np.ones((S, S, 3), np.float32) * np.array([66, 86, 50]) + noise_img(S, S, 8, 160, 20)[..., None] + noise_img(S, S, 64, 161, 16)[..., None]
    save("grass.png", a); T["grass"] = ("grass.png", 8.0, 8.0)
    a = np.ones((S, S, 3), np.float32) * np.array([150, 148, 142]) + noise_img(S, S, 24, 170, 22)[..., None] + noise_img(S, S, 3, 171, 8)[..., None]
    a[np.arange(S) % 128 < 3] *= 0.75
    save("viaduct.png", a); T["viaduct"] = ("viaduct.png", 8.0, 8.0)
    a = np.ones((S, S, 3), np.float32) * np.array([224, 220, 210]) + noise_img(S, S, 30, 180, 10)[..., None]
    window_grid(a, 4, S, frame=(170, 170, 168), glass=(90, 110, 130), wfrac=0.7, top=0.3, bot=0.75, seed=181, lit=0.1)
    a[int(S * 0.8):int(S * 0.86)] = (190, 188, 182)      # 층마다 발코니 띠
    save("apt.png", a); T["apt"] = ("apt.png", 12.0, 2.8)
    a = np.ones((S, S, 3), np.float32) * np.array([156, 154, 148]) + noise_img(S, S, 24, 190, 20)[..., None]
    a[int(S * 0.55):int(S * 0.66)] = (40, 150, 70)
    save("deck_side.png", a); T["deck_side"] = ("deck_side.png", 12.0, 2.4)
    # 15 고가 윗면 선로 (u = 상판 폭 0~1, v = 길이 2.4m): 자갈 + 침목 + 레일 두 줄
    a = np.ones((S, S, 3), np.float32) * np.array([110, 104, 96]) + noise_img(S, S, 3, 200, 40)[..., None]
    a[:, :int(S * 0.12)] = a[:, -int(S * 0.12):] = np.array([150, 148, 142]) + noise_img(int(S * 0.12), S, 8, 201, 12)[..., None]
    for y in range(0, S, S // 4):
        a[y:y + S // 10, int(S * 0.22):int(S * 0.78)] = (92, 88, 84)       # 콘크리트 침목
    for x in (0.36, 0.64):
        a[:, int(S * x) - 6:int(S * x) + 6] = (70, 66, 62); a[:, int(S * x) - 2:int(S * x) + 2] = (190, 192, 196)   # 레일 (윗면 반짝임)
    save("track.png", a); T["track"] = ("track.png", 1.0, 2.4)
    # 16 전신주 (회색 콘크리트), 17 전깃줄 (검정)
    a = np.ones((64, 64, 3), np.float32) * np.array([140, 138, 132]) + noise_img(64, 64, 4, 210, 14)[..., None]
    save("pole.png", a); T["pole"] = ("pole.png", 2.0, 4.0)
    save("wire.png", np.ones((8, 8, 3), np.float32) * 18); T["wire"] = ("wire.png", 1.0, 1.0)
    return T


# ---------------- 메쉬 ----------------
class Obj:
    def __init__(self):
        self.v, self.c, self.t, self.n, self.f = [], [], [], [], {}

    def tri(self, grp, mat, P, UV, Nrm, C=(1, 1, 1, 1, 1, 1, 1, 1, 1)):
        a, b, c = (np.array(p, float) for p in P)
        if np.dot(np.cross(b - a, c - a), Nrm) < 0:      # 바깥을 보게 감기
            P, UV, C = [P[0], P[2], P[1]], [UV[0], UV[2], UV[1]], C[:3] + C[6:9] + C[3:6]
        ids = []
        for k in range(3):
            self.v.append(P[k]); self.c.append(C[k * 3:k * 3 + 3]); self.t.append(UV[k]); self.n.append(Nrm)
            ids.append(len(self.v))
        self.f.setdefault((grp, mat), []).append(ids)

    def quad(self, grp, mat, P, UV, Nrm, C=None):
        C = C or [1.0] * 12
        self.tri(grp, mat, [P[0], P[1], P[2]], [UV[0], UV[1], UV[2]], Nrm, C[0:9])
        self.tri(grp, mat, [P[0], P[2], P[3]], [UV[0], UV[2], UV[3]], Nrm, C[0:3] + C[6:12])

    def beam(self, grp, mat, p0, p1, w):
        """p0 → p1 굵기 w 네모 막대 (옆 네 면만)"""
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = p1 - p0
        L = np.linalg.norm(d)
        if L < 1e-3:
            return
        d /= L
        up = np.array([0, 1.0, 0]) if abs(d[1]) < 0.9 else np.array([1.0, 0, 0])
        a = np.cross(d, up); a /= np.linalg.norm(a)
        b = np.cross(a, d)
        corners = [a * w / 2 + b * w / 2, -a * w / 2 + b * w / 2, -a * w / 2 - b * w / 2, a * w / 2 - b * w / 2]
        for i in range(4):
            c0, c1 = corners[i], corners[(i + 1) % 4]
            n = (c0 + c1); n /= np.linalg.norm(n)
            self.quad(grp, mat, [tuple(p0 + c0), tuple(p0 + c1), tuple(p1 + c1), tuple(p1 + c0)], [(0, 0), (1, 0), (1, L / 4), (0, L / 4)], tuple(n))

    def box(self, grp, mat, lo, hi, tw, th, side_mat=None):
        x0, y0, z0 = lo; x1, y1, z1 = hi
        faces = [((1, 0, 0), [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)], z1 - z0, y1 - y0),
                 ((-1, 0, 0), [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)], z1 - z0, y1 - y0),
                 ((0, 0, 1), [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)], x1 - x0, y1 - y0),
                 ((0, 0, -1), [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], x1 - x0, y1 - y0),
                 ((0, 1, 0), [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], x1 - x0, z1 - z0),
                 ((0, -1, 0), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], x1 - x0, z1 - z0)]
        for n, P, w, h in faces:
            m = side_mat if (side_mat and n[1] == 0) else mat
            self.quad(grp, m, P, [(0, 0), (w / tw, 0), (w / tw, h / th), (0, h / th)], n)

    def write(self, path, T):
        with open(path[:-4] + ".mtl", "w") as f:
            for k, (fn, _, _) in T.items():
                f.write(f"newmtl {k}\nmap_Kd {fn}\n")
        with open(path, "w") as f:
            f.write(f"mtllib {os.path.basename(path)[:-4]}.mtl\n")
            for p, c in zip(self.v, self.c):
                f.write("v %.3f %.3f %.3f %.3f %.3f %.3f\n" % (p[0], p[1], p[2], c[0], c[1], c[2]))
            for t in self.t:
                f.write("vt %.4f %.4f\n" % (t[0], t[1]))
            for n in self.n:
                f.write("vn %.4f %.4f %.4f\n" % tuple(n))
            for (g, m), fs in sorted(self.f.items()):
                f.write(f"g {g}\nusemtl {m}\n")
                for a, b, c in fs:
                    f.write(f"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}\n")


def area2(P):
    return sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P))) / 2


def earclip(P):
    """단순 다각형(반시계) 귀 자르기 → 삼각형 번호"""
    idx = list(range(len(P)))
    out = []
    def inside(p, a, b, c):
        d1 = (p[0] - b[0]) * (a[1] - b[1]) - (a[0] - b[0]) * (p[1] - b[1])
        d2 = (p[0] - c[0]) * (b[1] - c[1]) - (b[0] - c[0]) * (p[1] - c[1])
        d3 = (p[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (p[1] - a[1])
        return not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0))
    guard = 0
    while len(idx) > 3 and guard < 10000:
        guard += 1
        n = len(idx)
        for k in range(n):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % n]
            a, b, c = P[i0], P[i1], P[i2]
            if (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) <= 1e-9:
                continue
            if any(inside(P[j], a, b, c) for j in idx if j not in (i0, i1, i2)):
                continue
            out.append((i0, i1, i2)); idx.pop(k); break
        else:
            break       # 꼬인 다각형: 남은 부분은 부채꼴로
    for k in range(1, len(idx) - 1):
        out.append((idx[0], idx[k], idx[k + 1]))
    return out


def tag_height(t):
    for k in ("height", "building:height"):
        try:
            return float(str(t[k]).replace("m", "").split()[0])
        except (KeyError, ValueError):
            pass
    try:
        return float(t["building:levels"]) * 3.5 + 0.5
    except (KeyError, ValueError):
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fetch", action="store_true")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    src = os.path.join(OUT, "osm.json")
    if a.fetch or not os.path.exists(src):
        fetch(src)
    d = json.load(open(src, encoding="utf-8"))
    T = make_textures()
    o = Obj()
    rnd = random.Random(1010)

    # 길 (폭: 큰길 ~ 골목)
    W = {"primary": 24, "secondary": 20, "tertiary": 14, "residential": 8, "unclassified": 8, "living_street": 7,
         "pedestrian": 7, "service": 5}
    roads = []
    for e in d["elements"]:
        t = e.get("tags", {})
        if e["type"] == "way" and t.get("highway") in W and "geometry" in e:
            roads.append(([to_room(p["lat"], p["lon"]) for p in e["geometry"]], W[t["highway"]], t["highway"]))

    def near_road(x, z, r):
        for pts, w, _ in roads:
            for (ax, az), (bx, bz) in zip(pts, pts[1:]):
                dx, dz = bx - ax, bz - az
                L2 = dx * dx + dz * dz or 1
                k = max(0, min(1, ((x - ax) * dx + (z - az) * dz) / L2))
                if math.hypot(ax + dx * k - x, az + dz * k - z) < r + w / 2:
                    return True
        return False

    # 디올 가게 노드
    dior = None
    for e in d["elements"]:
        if e["type"] == "node" and e.get("tags", {}).get("name") == "Dior":
            dior = to_room(e["lat"], e["lon"])

    # 건물
    nb = [0, 0]
    footprints = []          # 배경 고리가 겹치지 않게
    hmax = []
    for e in d["elements"]:
        t = e.get("tags", {})
        if "building" not in t or t.get("building") in ("roof", "construction"):
            continue
        rings = [e["geometry"]] if "geometry" in e else [m["geometry"] for m in e.get("members", []) if m.get("role") == "outer" and "geometry" in m]
        for g in rings:
            P = [to_room(p["lat"], p["lon"]) for p in g]
            if len(P) > 3 and P[0] == P[-1]:
                P = P[:-1]
            if len(P) < 3:
                continue
            # 지도 좌표(x 동, y 북)로 반시계 맞춤: 방 z = -y 라 (x, -z) 로 넓이를 잰다
            Q = [(x, -z) for x, z in P]
            if area2(Q) < 0:
                P.reverse(); Q.reverse()
            A = area2(Q)
            if A < 6:
                continue
            xs, zs = [p[0] for p in P], [p[1] for p in P]
            if max(map(abs, xs + zs)) > REAL_R:
                continue
            main_ = min(map(abs, xs)) < EXT + 1 and min(map(abs, zs)) < EXT + 1 and any(abs(x) < EXT + 1 and abs(z) < EXT + 1 for x, z in P) or \
                (min(xs) < EXT and max(xs) > -EXT and min(zs) < EXT and max(zs) > -EXT)
            grp = "bld" if main_ else "bld_bg"
            cx, cz = sum(xs) / len(xs), sum(zs) / len(zs)
            h = tag_height(t)
            seed = hash((round(cx, 1), round(cz, 1))) & 0xffff
            r = random.Random(seed)
            kind = t.get("building")
            if h is None:
                if kind in ("industrial", "warehouse"):
                    h = r.choice([7.0, 9.0, 11.0])
                elif A > 1500:
                    h = r.choice([14.0, 18.0, 25.0])
                else:
                    h = 3.5 * r.choice([2, 3, 3, 4, 4, 5]) + 0.5
            h = max(3.5, min(h, 160.0))
            isdior = dior is not None and min(xs) - 3 <= dior[0] <= max(xs) + 3 and min(zs) - 3 <= dior[1] <= max(zs) + 3 and A < 2500
            # 벽 재질
            if isdior:
                wall, shop = "dior", None
            elif h > 40:
                wall, shop = r.choice(["glass", "conc1", "paint1", "paint0"]), "shop1"
            elif h > 22:
                wall, shop = r.choice(["conc0", "conc1", "paint0", "paint1", "brick1", "glass"]), "shop1"
            elif kind in ("industrial", "warehouse") and A > 600:
                wall, shop = r.choice(["metal", "brick1", "brick0"]), None
            else:
                wall = r.choice(["brick0", "brick0", "brick1", "brick2", "brick2", "conc0", "conc1", "paint0", "paint1", "paint2"])
                shop = f"shop{r.randint(0, 3)}" if near_road(cx, cz, 6.0) else None
            _, tw, th = T[wall]
            band = 4.0 if shop and h > 6 else 0.0
            s = 0.0
            for i in range(len(P)):
                (x0, z0), (x1, z1) = P[i], P[(i + 1) % len(P)]
                L = math.hypot(x1 - x0, z1 - z0)
                if L < 0.05:
                    continue
                # 반시계(지도) 다각형의 바깥 법선: 지도 (dy, -dx) → 방 (nx, 0, -ny)
                mx, my = x1 - x0, -(z1 - z0)
                n = (my / L, 0.0, mx / L)
                if band:
                    stw, sth = T[shop][1], T[shop][2]
                    o.quad(grp, shop, [(x0, 0, z0), (x1, 0, z1), (x1, band, z1), (x0, band, z0)],
                           [(s / stw, 0), ((s + L) / stw, 0), ((s + L) / stw, 1), (s / stw, 1)], n,
                           [0.7] * 6 + [1.0] * 6)
                y0 = band
                c0 = 0.7 if not band else 1.0
                vv = (lambda y: y / th) if wall != "dior" else (lambda y: y / h)
                o.quad(grp, wall, [(x0, y0, z0), (x1, y0, z1), (x1, h, z1), (x0, h, z0)],
                       [(s / tw, vv(y0)), ((s + L) / tw, vv(y0)), ((s + L) / tw, vv(h)), (s / tw, vv(h))], n,
                       [c0] * 6 + [1.0] * 6)
                s += L
            for i0, i1, i2 in earclip(Q):
                pts = [(P[k][0], h, P[k][1]) for k in (i0, i1, i2)]
                o.tri(grp, "roof", pts, [(p[0] / 16, p[2] / 16) for p in pts], (0, 1, 0))
            footprints.append((min(xs), min(zs), max(xs), max(zs)))
            nb[0 if main_ else 1] += 1
            if main_:
                hmax.append(((cx, cz), h, (min(xs), min(zs), max(xs), max(zs))))

    # 길: 선분마다 폭 w 판 (u = 폭 방향, v = 길이). 큰길은 조금 높게 (겹치는 곳 깜빡임 줄이기)
    lift = {"primary": 0.07, "secondary": 0.07, "tertiary": 0.06}
    for pts, w, kind in roads:
        mat = "road" if kind in ("primary", "secondary", "tertiary") else "alley"
        y = lift.get(kind, 0.05)
        v = 0.0
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            if max(abs(ax), abs(az), abs(bx), abs(bz)) > REAL_R + 40:
                continue
            L = math.hypot(bx - ax, bz - az)
            if L < 0.05:
                continue
            nx, nz = -(bz - az) / L * w / 2, (bx - ax) / L * w / 2
            inside = max(abs(ax), abs(az), abs(bx), abs(bz)) < EXT + 30
            grp = "road" if inside else "road_bg"
            # 이음매가 벌어지지 않게 양 끝을 반 폭만큼 늘린다
            ex, ez = (bx - ax) / L * w * 0.35, (bz - az) / L * w * 0.35
            P = [(ax + nx - ex, y, az + nz - ez), (ax - nx - ex, y, az - nz - ez), (bx - nx + ex, y, bz - nz + ez), (bx + nx + ex, y, bz + nz + ez)]
            o.quad(grp, mat, P, [(0, v / 6), (1, v / 6), (1, (v + L) / 6), (0, (v + L) / 6)], (0, 1, 0))
            v += L
            y += 0.0005       # 같은 길 이음매끼리도 살짝 어긋나게

    # 공원·잔디
    for e in d["elements"]:
        t = e.get("tags", {})
        if e["type"] == "way" and "geometry" in e and (t.get("leisure") in ("park", "garden", "playground") or t.get("landuse") in ("grass",)):
            P = [to_room(p["lat"], p["lon"]) for p in e["geometry"]][:-1]
            if len(P) < 3 or max(max(abs(x), abs(z)) for x, z in P) > REAL_R:
                continue
            Q = [(x, -z) for x, z in P]
            if area2(Q) < 0:
                P.reverse(); Q.reverse()
            grp = "park" if any(abs(x) < EXT and abs(z) < EXT for x, z in P) else "park_bg"
            for i0, i1, i2 in earclip(Q):
                pts = [(P[k][0], 0.03, P[k][1]) for k in (i0, i1, i2)]
                o.tri(grp, "grass", pts, [(p[0] / 8, p[2] / 8) for p in pts], (0, 1, 0))

    # 2호선 고가: 선로 따라 상판(윗면 12m, 두께 2.2m) + 25m 마다 기둥. 방 밖도 배경으로 이어진다
    DECK, DW, DT = 12.0, 8.0, 2.2       # 선로 하나(OSM 은 상·하행이 따로)마다 폭 8m
    for e in d["elements"]:
        t = e.get("tags", {})
        if e["type"] != "way" or t.get("railway") not in ("subway", "rail", "light_rail") or "geometry" not in e:
            continue
        pts = [to_room(p["lat"], p["lon"]) for p in e["geometry"]]
        if t.get("tunnel") == "yes":
            continue
        acc = 0.0
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            L = math.hypot(bx - ax, bz - az)
            if L < 0.1 or max(abs(ax), abs(az)) > REAL_R:
                continue
            inside = max(abs(ax), abs(az), abs(bx), abs(bz)) < EXT + 40
            grp = "deck" if inside else "deck_bg"
            ux, uz = (bx - ax) / L, (bz - az) / L
            nx, nz = -uz * DW / 2, ux * DW / 2
            ex, ez = ux * 0.6, uz * 0.6
            top = [(ax + nx - ex, DECK, az + nz - ez), (ax - nx - ex, DECK, az - nz - ez), (bx - nx + ex, DECK, bz - nz + ez), (bx + nx + ex, DECK, bz + nz + ez)]
            bot = [(p[0], DECK - DT, p[2]) for p in top]
            o.quad(grp, "track", top, [(0, acc / 2.4), (1, acc / 2.4), (1, (acc + L) / 2.4), (0, (acc + L) / 2.4)], (0, 1, 0))
            o.quad(grp, "viaduct", [bot[1], bot[0], bot[3], bot[2]], [(0, 0), (DW / 8, 0), (DW / 8, L / 8), (0, L / 8)], (0, -1, 0))
            for (p0, p1, b0, b1), sgn in (((top[0], top[3], bot[0], bot[3]), 1), ((top[1], top[2], bot[1], bot[2]), -1)):
                n = (-uz * sgn, 0, ux * sgn)
                o.quad(grp, "deck_side", [b0, b1, (p1[0], DECK + 1.2, p1[2]), (p0[0], DECK + 1.2, p0[2])],
                       [(acc / 12, 0), ((acc + L) / 12, 0), ((acc + L) / 12, (DT + 1.2) / 2.4), (acc / 12, (DT + 1.2) / 2.4)], n)
            # 기둥: 25m 마다 (선로 거리 기준)
            first = math.ceil(acc / 25.0) * 25.0
            q = first
            while q < acc + L:
                px, pz = ax + ux * (q - acc), az + uz * (q - acc)
                o.box(grp, "viaduct", (px - 1.4, 0, pz - 1.4), (px + 1.4, DECK - DT, pz + 1.4), 8, 8)
                q += 25.0
            acc += L

    # 전신주와 전깃줄: 방 안 골목·작은 길 한쪽 가장자리에 28m 마다 (높이 10m, 팔), 이웃 전신주끼리 전깃줄 3가닥 (전깃줄은 충돌 없음)
    npole = 0
    for pts, w, kind in roads:
        if kind not in ("residential", "living_street", "service", "unclassified", "tertiary"):
            continue
        rr = random.Random(int(pts[0][0] * 31 + pts[0][1] * 17))
        side = rr.choice([-1, 1])
        poles = []
        acc, nxt = 0.0, rr.uniform(4, 20)
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            L = math.hypot(bx - ax, bz - az)
            if L < 0.1:
                continue
            ux, uz = (bx - ax) / L, (bz - az) / L
            while nxt < acc + L:
                k = nxt - acc
                px, pz = ax + ux * k - uz * side * (w / 2 + 0.4), az + uz * k + ux * side * (w / 2 + 0.4)
                if abs(px) < EXT - 2 and abs(pz) < EXT - 2:
                    poles.append((px, pz, ux, uz))
                nxt += 28.0
            acc += L
        prev = None
        for px, pz, ux, uz in poles:
            o.box("pole", "pole", (px - 0.2, 0, pz - 0.2), (px + 0.2, 10.5, pz + 0.2), 2, 4)
            o.beam("pole", "pole", (px - uz * 1.2, 9.6, pz + ux * 1.2), (px + uz * 1.2, 9.6, pz - ux * 1.2), 0.16)   # 팔 (길과 직각)
            if prev and math.hypot(px - prev[0], pz - prev[1]) < 40:
                for off, hy in ((-1.0, 9.65), (0.0, 9.75), (1.0, 9.65)):
                    o.beam("wire", "wire", (prev[0] - prev[3] * off, hy, prev[1] + prev[2] * off), (px - uz * off, hy, pz + ux * off), 0.04)
            prev = (px, pz, ux, uz)
            npole += 1
    print("poles", npole)

    # 코드로 만든 서울 도시 배경 고리 (지도 밖 ~ FAKE_R): 블록마다 아파트 판상·탑상, 오피스 빌딩
    nf = 0
    step = 60.0
    g = -FAKE_R
    while g < FAKE_R:
        h_ = -FAKE_R
        while h_ < FAKE_R:
            cx, cz = g + step / 2, h_ + step / 2
            if max(abs(cx), abs(cz)) > REAL_R - 20:
                r = random.Random(int(cx * 7 + cz * 13))
                far = max(abs(cx), abs(cz))
                for _ in range(r.randint(1, 3)):
                    w_, dd = r.uniform(14, 40), r.uniform(12, 22)
                    if r.random() < 0.5:
                        w_, dd = dd, w_
                    x0 = cx + r.uniform(-step / 2 + 4, step / 2 - 4 - w_)
                    z0 = cz + r.uniform(-step / 2 + 4, step / 2 - 4 - dd)
                    hh = r.choice([20, 30, 45, 45, 60, 75, 90]) * (1.0 if far > 700 else 0.7)
                    o.box("city_bg", "roof", (x0, 0, z0), (x0 + w_, hh, z0 + dd), 16, 16,
                          side_mat=r.choice(["apt", "apt", "glass", "conc1", "paint0"]))
                    nf += 1
            h_ += step
        g += step

    # 땅: 방 안(충돌) + 바깥 배경 판
    R2 = FAKE_R + 200
    o.quad("ground", "paver", [(-EXT - 20, 0, -EXT - 20), (EXT + 20, 0, -EXT - 20), (EXT + 20, 0, EXT + 20), (-EXT - 20, 0, EXT + 20)],
           [(0, 0), ((2 * EXT + 40) / 4, 0), ((2 * EXT + 40) / 4, (2 * EXT + 40) / 4), (0, (2 * EXT + 40) / 4)], (0, 1, 0))
    E2 = EXT + 20
    for x0, z0, x1, z1 in ((-R2, -R2, R2, -E2), (-R2, E2, R2, R2), (-R2, -E2, -E2, E2), (E2, -E2, R2, E2)):
        o.quad("ground_bg", "paver", [(x0, -0.01, z0), (x1, -0.01, z0), (x1, -0.01, z1), (x0, -0.01, z1)],
               [(x0 / 4, z0 / 4), (x1 / 4, z0 / 4), (x1 / 4, z1 / 4), (x0 / 4, z1 / 4)], (0, 1, 0))

    o.write(os.path.join(OUT, "seongsu.obj"), T)
    print("buildings main %d bg %d fake %d  tris %d" % (nb[0], nb[1], nf, sum(len(v) for v in o.f.values())))
    hmax.sort(key=lambda q: -q[1])
    print("tallest in room:", [(round(c[0]), round(c[1]), round(h)) for c, h, _ in hmax[:8]])
    json.dump([[c[0], c[1], h, *bb] for c, h, bb in hmax], open(os.path.join(OUT, "heights.json"), "w"))


if __name__ == "__main__":
    main()
