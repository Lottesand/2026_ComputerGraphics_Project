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
VWORLD = True                                # 건물은 브이월드 실제 3D 모델(vworld3d_*.py)로: 여기서는 땅·길·고가·소품·먼 도시 고리만
VWORLD_R = 660.0                             # 브이월드 건물이 덮는 반경 (그 밖에서 코드 도시 고리 시작)
ORTHO = True                                 # 땅은 항공사진(tools/vworld_ortho.py): 여기서 그린 길·공원·보도 판·코드 도시 고리는 빼고 고가·전신주·줄 전구만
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
    # ===== 고퀄 텍스처 (핵심 거리·디올): 1024 =====
    H2 = 1024
    def win_detail(a, cols, frame, glass, seed, lintel=None, wfrac=0.5, top=0.22, bot=0.74):
        """창 하나하나: 위 인방(벽돌 세워 쌓기), 돌 창턱, 창틀, 가운데 창살, 유리 반사, 가끔 블라인드"""
        rs = np.random.RandomState(seed)
        h_, w_ = a.shape[:2]
        cw_ = w_ / cols
        for c in range(cols):
            x0, x1 = int(c * cw_ + cw_ * (1 - wfrac) / 2), int(c * cw_ + cw_ * (1 + wfrac) / 2)
            y0, y1 = int(h_ * top), int(h_ * bot)
            if lintel is not None:
                a[y0 - 26:y0 - 6, x0 - 14:x1 + 14] = lintel + rs.randn(1, 1, 3) * 4
                for xx in range(x0 - 14, x1 + 14, 10):
                    a[y0 - 26:y0 - 6, xx:xx + 2] = (150, 140, 128)
            a[y1 + 2:y1 + 18, x0 - 16:x1 + 16] = (176, 170, 160)          # 창턱
            a[y1 + 16:y1 + 20, x0 - 16:x1 + 16] = (110, 104, 98)
            a[y0 - 6:y1 + 2, x0 - 8:x1 + 8] = frame
            g = np.linspace(1.2, 0.65, y1 - y0)[:, None, None] * np.array(glass, np.float32)
            g = g + np.linspace(0, 30, x1 - x0)[None, :, None] * (rs.rand() > 0.5)
            a[y0:y1, x0:x1] = g
            if rs.rand() < 0.35:       # 블라인드
                yb = y0 + int((y1 - y0) * rs.uniform(0.2, 0.7))
                a[y0:yb, x0:x1] = (200, 196, 186)
                a[y0:yb:8, x0:x1] = (170, 166, 156)
            a[y0:y1, (x0 + x1) // 2 - 4:(x0 + x1) // 2 + 4] = frame
            a[(y0 + y1) // 2 - 3:(y0 + y1) // 2 + 3, x0:x1] = frame
        return a
    for i, base in enumerate([(128, 54, 42), (104, 46, 38), (146, 84, 64)]):
        a = brick_field(H2, H2, 44, 16, base, 300 + i, mortar=(158, 150, 138))
        a += noise_img(H2, H2, 64, 310 + i, 18)[..., None]                      # 얼룩·풍화
        win_detail(a, 2, (36, 38, 40), (64, 82, 96), 320 + i, lintel=np.array(base) * 0.85)
        save(f"hbrick{i}.png", a); T[f"hbrick{i}"] = (f"hbrick{i}.png", 7.0, 3.5)
    for i, (base, fr) in enumerate([((222, 218, 208), (40, 42, 46)), ((54, 56, 60), (150, 150, 150))]):
        a = np.ones((H2, H2, 3), np.float32) * np.array(base) + noise_img(H2, H2, 48, 330 + i, 12)[..., None] + noise_img(H2, H2, 4, 331 + i, 6)[..., None]
        a[H2 - 10:] *= 0.8
        win_detail(a, 3, fr, (66, 84, 100), 332 + i, wfrac=0.56)
        save(f"hpaint{i}.png", a); T[f"hpaint{i}"] = (f"hpaint{i}.png", 9.0, 3.3)
    a = np.ones((H2, H2, 3), np.float32) * np.array([150, 148, 142]) + noise_img(H2, H2, 32, 340, 22)[..., None] + noise_img(H2, H2, 3, 341, 8)[..., None]
    for y in range(0, H2, H2 // 3): a[y:y + 3] *= 0.78
    for x in range(0, H2, H2 // 4): a[:, x:x + 3] *= 0.8
    for yy in range(H2 // 6, H2, H2 // 3):
        for xx in range(H2 // 8, H2, H2 // 4):
            a[yy - 4:yy + 5, xx - 4:xx + 5] *= 0.55
    win_detail(a, 2, (28, 28, 30), (60, 76, 90), 342, wfrac=0.7, top=0.16, bot=0.8)
    save("hconc.png", a); T["hconc"] = ("hconc.png", 8.0, 3.6)
    a = np.ones((256, 256, 3), np.float32) * np.array([170, 166, 158]) + noise_img(256, 256, 8, 343, 14)[..., None]
    save("hcope.png", a); T["hcope"] = ("hcope.png", 2.0, 2.0)
    save("hdark.png", np.ones((64, 64, 3), np.float32) * np.array([34, 34, 36]) + noise_img(64, 64, 4, 344, 6)[..., None]); T["hdark"] = ("hdark.png", 1.0, 1.0)
    # 가게 통유리 (한 장 = 3m x 3.2m): 안쪽 따뜻한 조명·진열대·펜던트 등, 유리 반사, 문틀
    rsh = np.random.RandomState(350)
    for i in range(4):
        a = np.ones((H2, H2, 3), np.float32) * np.array([[96, 82, 70], [70, 74, 80], [110, 96, 84], [84, 78, 90]][i])
        a[int(H2 * 0.55):] *= 0.75                                                # 바닥 쪽 어둡게
        for k in range(5):                                                       # 진열대 / 옷걸이
            y0 = int(H2 * rsh.uniform(0.45, 0.75)); x0 = rsh.randint(0, H2 - 220)
            a[y0:y0 + 14, x0:x0 + 220] = (60, 50, 42)
            for j in range(6):
                c = rsh.rand(3) * 160 + 60
                a[y0 - 60:y0, x0 + j * 36 + 4:x0 + j * 36 + 30] = c
        for k in range(3):                                                       # 펜던트 등
            x = rsh.randint(80, H2 - 80)
            a[0:int(H2 * 0.14), x - 2:x + 2] = (40, 40, 40)
            yy, xx = np.mgrid[0:H2, 0:H2]
            m = ((xx - x) ** 2 + (yy - H2 * 0.16) ** 2) < 26 ** 2
            a[m] = (255, 230, 170)
            glow = np.exp(-(((xx - x) ** 2 + (yy - H2 * 0.2) ** 2) / (2 * 140.0 ** 2)))
            a += glow[..., None] * np.array([90, 70, 35])
        refl = np.clip(np.linspace(-1, 1, H2)[None, :] + np.linspace(-1, 1, H2)[:, None] * 0.6, 0, 1) ** 3
        a = a * (1 - refl[..., None] * 0.5) + refl[..., None] * np.array([200, 214, 226]) * 0.5   # 유리 반사 사선
        a[:, :14] = a[:, -14:] = (28, 28, 30)
        a[:16] = (28, 28, 30)
        if i % 2 == 0:
            a[int(H2 * 0.08):, int(H2 * 0.62):int(H2 * 0.64)] = (28, 28, 30)     # 문틀
            a[int(H2 * 0.5):int(H2 * 0.53), int(H2 * 0.58):int(H2 * 0.6)] = (190, 180, 160)
        a = np.asarray(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8)), np.float32)
        save(f"hshop{i}.png", a); T[f"hshop{i}"] = (f"hshop{i}.png", 3.0, 3.2)
    # 간판 묶음 (8 줄, 줄마다 다른 가게): 바탕색 + 글자
    names = [("SEONGSU ROASTERS", (24, 24, 26), (236, 230, 216)), ("브릭 베이커리", (176, 72, 46), (250, 240, 228)),
             ("POP-UP STORE", (250, 214, 60), (20, 20, 20)), ("빈티지 셀렉트샵", (232, 228, 218), (40, 40, 44)),
             ("LOW KEY COFFEE", (60, 92, 72), (240, 236, 220)), ("성수 수제화", (30, 44, 84), (232, 210, 150)),
             ("GALLERY 연무장", (246, 246, 244), (20, 20, 22)), ("WINE & DELI", (110, 30, 40), (240, 220, 190))]
    im = Image.new("RGB", (H2, H2), (0, 0, 0)); dr = ImageDraw.Draw(im)
    def font(path, sz):
        try:
            return ImageFont.truetype(path, sz)
        except OSError:
            return ImageFont.load_default()
    for k, (txt, bg, fg) in enumerate(names):
        y0 = k * H2 // 8
        dr.rectangle([0, y0, H2, y0 + H2 // 8], fill=bg)
        dr.rectangle([6, y0 + 6, H2 - 6, y0 + H2 // 8 - 6], outline=tuple(int(c * 0.7) for c in fg), width=3)
        f = font(r"C:\Windows\Fonts\malgunbd.ttf", 70)
        dr.text((H2 // 2, y0 + H2 // 16), txt, font=f, fill=fg, anchor="mm")
    im.save(os.path.join(OUT, "hsigns.png")); T["hsigns"] = ("hsigns.png", 1.0, 1.0)
    for k, cols in enumerate([((178, 40, 36), (232, 226, 214)), ((30, 64, 52), (30, 64, 52)), ((38, 40, 44), (232, 226, 214))]):
        a = np.zeros((512, 512, 3), np.float32)
        stripe = ((np.arange(512) // 48) % 2)[None, :, None]
        a[:] = np.where(stripe, cols[0], cols[1])
        a *= np.linspace(1.0, 0.8, 512)[:, None, None]
        a[:120] *= 0.85
        save(f"hawning{k}.png", a); T[f"hawning{k}"] = (f"hawning{k}.png", 1.5, 1.0)
    # 핵심 거리 노면 (u = 폭 0~1, v = 24m): 고운 아스팔트 + 가장자리 초록 보행 띠 + 흰 선 + 맨홀 하나 + 땜질 자국
    a = np.ones((H2 * 2, H2, 3), np.float32) * np.array([56, 56, 58]) + noise_img(H2, H2 * 2, 2, 360, 22)[..., None] + noise_img(H2, H2 * 2, 60, 361, 14)[..., None]
    for k in range(6):
        x0, y0 = rsh.randint(100, H2 - 300), rsh.randint(0, H2 * 2 - 200)
        a[y0:y0 + rsh.randint(60, 200), x0:x0 + rsh.randint(80, 260)] *= 0.86
    gw = int(H2 * 0.14)
    a[:, :gw] = np.array([78, 128, 86]) + noise_img(gw, H2 * 2, 3, 362, 14)[..., None]
    a[:, -gw:] = np.array([78, 128, 86]) + noise_img(gw, H2 * 2, 3, 363, 14)[..., None]
    a[:, gw:gw + 10] = a[:, -gw - 10:-gw] = (214, 214, 208)
    yy, xx = np.mgrid[0:H2 * 2, 0:H2]
    m = ((xx - H2 * 0.62) ** 2 + (yy - H2 * 1.2) ** 2)
    a[m < 70 ** 2] = (70, 68, 64); a[(m < 64 ** 2) & ((xx + yy) % 14 < 4)] = (50, 48, 46)
    save("hroad.png", a); T["hroad"] = ("hroad.png", 1.0, 24.0)
    save("hbulb.png", np.ones((8, 8, 3), np.float32) * np.array([255, 236, 180])); T["hbulb"] = ("hbulb.png", 1.0, 1.0)
    a = np.ones((512, 512, 3), np.float32) * np.array([40, 74, 40]) + noise_img(512, 512, 4, 370, 40)[..., None]
    save("hedge.png", a); T["hedge"] = ("hedge.png", 1.5, 1.5)

    # ===== 디올 성수 (사진: 흰 반투명 판 칸마다 위가 둥근 창이 안에서 밝게, 가는 금빛 틀) =====
    a = np.ones((H2, H2, 3), np.float32) * np.array([226, 222, 214])            # 창 칸 (안쪽 판): 둥근 창 하나
    a *= np.linspace(1.03, 0.92, H2)[:, None, None]
    yy, xx = np.mgrid[0:H2, 0:H2]
    x0, x1, y0, y1 = int(H2 * 0.2), int(H2 * 0.8), int(H2 * 0.1), int(H2 * 0.9)
    rad = (x1 - x0) / 2
    cxw = (x0 + x1) / 2
    arch = ((yy >= y0 + rad) & (yy < y1) & (xx >= x0) & (xx < x1)) | ((((xx - cxw) ** 2 + (yy - (y0 + rad)) ** 2) <= rad ** 2) & (yy < y0 + rad))
    rim = ((yy >= y0 + rad - 16) & (yy < y1 + 16) & (xx >= x0 - 16) & (xx < x1 + 16)) | ((((xx - cxw) ** 2 + (yy - (y0 + rad)) ** 2) <= (rad + 16) ** 2) & (yy < y0 + rad))
    a[rim & ~arch] = (186, 160, 112)                                              # 금빛 테
    glow = np.linspace(1.0, 0.9, H2)[:, None, None] * np.array([255, 244, 222])
    glow = glow + np.exp(-((xx - cxw) ** 2 / (2 * 120.0 ** 2)))[..., None] * np.array([0, -6, -20])
    a[arch] = glow[arch]
    a[arch & (np.abs(xx - cxw) < 5)] = (200, 178, 132)                           # 세로 창살
    for yl in (int(H2 * 0.45), int(H2 * 0.68)):
        a[arch & (np.abs(yy - yl) < 4)] = (200, 178, 132)
    a[(yy > y1 + 20) & (yy < y1 + 34) & (xx > x0 - 30) & (xx < x1 + 30)] = (204, 198, 188)   # 창턱
    save("dior_win.png", a); T["dior_win"] = ("dior_win.png", 1.0, 1.0)
    a = np.ones((512, 512, 3), np.float32) * np.array([238, 236, 230]) + noise_img(512, 512, 64, 380, 6)[..., None]
    a *= np.linspace(1.02, 0.94, 512)[:, None, None]
    save("dior_frame.png", a); T["dior_frame"] = ("dior_frame.png", 1.0, 1.0)
    save("dior_gold.png", np.ones((16, 16, 3), np.float32) * np.array([196, 164, 104])); T["dior_gold"] = ("dior_gold.png", 1.0, 1.0)
    a = np.ones((H2, H2, 3), np.float32) * np.array([170, 156, 136]) + noise_img(H2, H2, 40, 381, 16)[..., None]   # 1층 통유리 (밝은 매장)
    a[int(H2 * 0.25):int(H2 * 0.85)] += 50
    for k in range(4):
        xx0 = rsh.randint(60, H2 - 240); a[int(H2 * 0.55):int(H2 * 0.85), xx0:xx0 + 180] = np.array([236, 226, 206]) * rsh.uniform(0.7, 0.95)   # 흰·베이지 진열
    a[:, :18] = a[:, -18:] = (196, 164, 104)
    refl = np.clip(np.linspace(-1, 1, H2)[None, :] * 0.8 + np.linspace(-1, 1, H2)[:, None] * 0.5, 0, 1) ** 2
    a = a * (1 - refl[..., None] * 0.4) + refl[..., None] * np.array([220, 230, 238]) * 0.4
    save("dior_gf.png", a); T["dior_gf"] = ("dior_gf.png", 1.0, 1.0)
    a = np.ones((H2, H2, 3), np.float32) * np.array([234, 232, 226]) + noise_img(H2, H2, 48, 382, 5)[..., None]   # 지붕 띠: 세로 골
    for x in range(0, H2, H2 // 2):
        a[:, x:x + 10] = (206, 202, 196); a[:, x + 10:x + 13] = (196, 170, 120)
    a *= np.linspace(1.0, 0.9, H2)[:, None, None]
    save("dior_crown.png", a); T["dior_crown"] = ("dior_crown.png", 1.0, 1.0)
    a = np.ones((512, 512, 3), np.float32) * np.array([234, 232, 226])          # 둥근 창 (지붕 띠)
    yy, xx = np.mgrid[0:512, 0:512]
    d2 = (xx - 256) ** 2 + (yy - 270) ** 2
    a[d2 < 190 ** 2] = (190, 164, 112); a[d2 < 165 ** 2] = (252, 240, 214)
    a[(d2 < 165 ** 2) & (np.abs(xx - 256) < 6)] = (190, 164, 112)
    a[(d2 < 165 ** 2) & (np.abs(yy - 270) < 6)] = (190, 164, 112)
    a[(yy > 440) & (np.abs(xx - 256) < 210)] = (214, 210, 204)
    save("dior_oeil.png", a); T["dior_oeil"] = ("dior_oeil.png", 1.0, 1.0)
    a = np.ones((512, 512, 3), np.float32) * np.array([196, 204, 210]) + noise_img(512, 512, 32, 383, 10)[..., None]
    a[::64] = (156, 156, 156); a[:, ::64] = (156, 156, 156)
    save("dior_roof.png", a); T["dior_roof"] = ("dior_roof.png", 8.0, 8.0)
    im = Image.new("RGB", (2048, 512), (236, 233, 227)); dr = ImageDraw.Draw(im)
    f = font(r"C:\Windows\Fonts\georgiab.ttf", 330)
    dr.text((1024, 270), "DIOR", font=f, fill=(170, 138, 82), anchor="mm")
    im.save(os.path.join(OUT, "dior_sign.png")); T["dior_sign"] = ("dior_sign.png", 1.0, 1.0)
    save("dior_star.png", np.ones((16, 16, 3), np.float32) * np.array([232, 236, 244])); T["dior_star"] = ("dior_star.png", 1.0, 1.0)
    a = np.ones((H2, H2, 3), np.float32) * np.array([60, 94, 46]) + noise_img(H2, H2, 4, 384, 30)[..., None] + noise_img(H2, H2, 64, 385, 14)[..., None]
    for k in range(900):
        x, y = rsh.randint(0, H2 - 8), rsh.randint(0, H2 - 8)
        a[y:y + 7, x:x + 7] = [(226, 96, 140), (246, 228, 244), (186, 126, 226), (252, 206, 90), (240, 240, 236)][k % 5]
    save("dior_garden.png", a); T["dior_garden"] = ("dior_garden.png", 6.0, 6.0)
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


# 디올 성수 자리 (방 좌표): 가운데, 긴 변 방향(도), 그 방향 길이 L x 옆 길이 W, 높이 H
DIOR_C, DIOR_ANG, DIOR_L, DIOR_W, DIOR_H = (-11.2, 39.3), 42.0, 34.0, 38.0, 22.0
DIOR_CH = 4.5           # 모서리 깎기


def dior_frame():
    a = math.radians(DIOR_ANG)
    return (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))


def in_dior(x, z, margin):
    u, v = dior_frame()
    dx, dz = x - DIOR_C[0], z - DIOR_C[1]
    return abs(dx * u[0] + dz * u[1]) < DIOR_L / 2 + margin and abs(dx * v[0] + dz * v[1]) < DIOR_W / 2 + margin


def dior_octagon(L, W, c, y):
    """모서리를 c 만큼 깎은 사각형 (방 좌표 점 8개)"""
    u, v = dior_frame()
    hl, hw = L / 2, W / 2
    loc = [(hl - c, -hw), (hl, -hw + c), (hl, hw - c), (hl - c, hw), (-hl + c, hw), (-hl, hw - c), (-hl, -hw + c), (-hl + c, -hw)]
    return [(DIOR_C[0] + p * u[0] + q * v[0], y, DIOR_C[1] + p * u[1] + q * v[1]) for p, q in loc]


def storefront(o, grp, a, b, n, h, wall, s0, T, r):
    """핵심 거리 쪽 벽: 1층은 기둥 사이로 0.5m 들어간 통유리 가게(두 칸 이상이면 가운데 기둥), 그 위 튀어나온 간판 상자,
    절반은 차양, 가끔 돌출 간판. 위층은 고퀄 벽 텍스처"""
    G = grp
    ax, az = a; bx, bz = b
    L = math.hypot(bx - ax, bz - az)
    t = np.array([(bx - ax) / L, 0, (bz - az) / L]); N = np.array(n)
    A0 = np.array([ax, 0, az])
    _, tw, th = T[wall]
    OPEN, SIGN0, SIGN1, DEP, PW = 3.2, 3.25, 4.15, 0.5, 0.45
    P = lambda d, y, k=0.0: tuple(A0 + t * d + N * k + np.array([0, y, 0]))
    # 위층 벽
    o.quad(G, wall, [P(0, SIGN1), P(L, SIGN1), P(L, h), P(0, h)], [(s0 / tw, SIGN1 / th), ((s0 + L) / tw, SIGN1 / th), ((s0 + L) / tw, h / th), (s0 / tw, h / th)], tuple(N))
    # 간판 띠 뒤 벽 (간판이 가리지 않는 양 끝) + 1층 기둥
    nb = 2 if L > 10 else 1
    bays, edges = [], [0.0]
    for k in range(nb):
        b0 = PW + (L - PW * (nb + 1)) * k / nb + PW * k
        b1 = b0 + (L - PW * (nb + 1)) / nb
        bays.append((b0, b1)); edges += [b0, b1]
    edges.append(L)
    pier = "hcope"
    for k in range(0, len(edges), 2):
        d0, d1 = edges[k], edges[k + 1]
        o.quad(G, pier, [P(d0, 0), P(d1, 0), P(d1, SIGN1), P(d0, SIGN1)], [(d0 / 2, 0), (d1 / 2, 0), (d1 / 2, SIGN1 / 2), (d0 / 2, SIGN1 / 2)], tuple(N), [0.75] * 6 + [1.0] * 6)
    shopk = r.randint(0, 3)
    for b0, b1 in bays:
        bw = b1 - b0
        # 들어간 통유리 + 옆·위 안쪽 면
        o.quad(G, f"hshop{shopk}", [P(b0, 0, -DEP), P(b1, 0, -DEP), P(b1, OPEN, -DEP), P(b0, OPEN, -DEP)], [(0, 0), (bw / 3.0, 0), (bw / 3.0, 1), (0, 1)], tuple(N))
        o.quad(G, pier, [P(b0, 0), P(b0, 0, -DEP), P(b0, OPEN, -DEP), P(b0, OPEN)], [(0, 0), (DEP, 0), (DEP, 1), (0, 1)], tuple(t), [0.6] * 12)
        o.quad(G, pier, [P(b1, 0, -DEP), P(b1, 0), P(b1, OPEN), P(b1, OPEN, -DEP)], [(0, 0), (DEP, 0), (DEP, 1), (0, 1)], tuple(-t), [0.6] * 12)
        o.quad(G, pier, [P(b0, OPEN), P(b0, OPEN, -DEP), P(b1, OPEN, -DEP), P(b1, OPEN)], [(0, 0), (DEP, 0), (DEP, bw), (0, bw)], (0, -1, 0), [0.55] * 12)
        o.quad(G, pier, [P(b0, OPEN), P(b1, OPEN), P(b1, SIGN0), P(b0, SIGN0)], [(0, 0), (bw, 0), (bw, 0.1), (0, 0.1)], tuple(N))
    # 간판 상자 (0.25m 튀어나옴, 글자는 간판 묶음 텍스처의 한 줄)
    row = r.randint(0, 7)
    v0, v1 = 1 - (row + 1) / 8, 1 - row / 8
    sx0, sx1 = PW * 0.5, L - PW * 0.5
    o.quad(G, "hsigns", [P(sx0, SIGN0, 0.25), P(sx1, SIGN0, 0.25), P(sx1, SIGN1, 0.25), P(sx0, SIGN1, 0.25)], [(0, v0), (1, v0), (1, v1), (0, v1)], tuple(N))
    o.quad(G, "hdark", [P(sx0, SIGN1), P(sx1, SIGN1), P(sx1, SIGN1, 0.25), P(sx0, SIGN1, 0.25)], [(0, 0), (1, 0), (1, 1), (0, 1)], (0, 1, 0))
    o.quad(G, "hdark", [P(sx0, SIGN0, 0.25), P(sx1, SIGN0, 0.25), P(sx1, SIGN0), P(sx0, SIGN0)], [(0, 0), (1, 0), (1, 1), (0, 1)], (0, -1, 0))
    o.quad(G, "hdark", [P(sx0, SIGN0), P(sx0, SIGN0, 0.25), P(sx0, SIGN1, 0.25), P(sx0, SIGN1)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(-t))
    o.quad(G, "hdark", [P(sx1, SIGN0, 0.25), P(sx1, SIGN0), P(sx1, SIGN1), P(sx1, SIGN1, 0.25)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(t))
    # 차양 (절반): 간판 밑에서 1.4m 비스듬히 + 앞 드림
    if r.random() < 0.5:
        aw = f"hawning{r.randint(0, 2)}"
        y0, y1, out = SIGN0 - 0.05, 2.75, 1.4
        o.quad(G, aw, [P(sx0, y0, 0.05), P(sx1, y0, 0.05), P(sx1, y1, out), P(sx0, y1, out)], [(0, 1), ((sx1 - sx0) / 1.5, 1), ((sx1 - sx0) / 1.5, 0.25), (0, 0.25)], tuple(np.array([0, 0.95, 0]) + N * 0.3))
        o.quad(G, aw, [P(sx0, y1 - 0.3, out), P(sx1, y1 - 0.3, out), P(sx1, y1, out), P(sx0, y1, out)], [(0, 0), ((sx1 - sx0) / 1.5, 0), ((sx1 - sx0) / 1.5, 0.25), (0, 0.25)], tuple(N))
    # 돌출 간판 (2층 높이, 벽에 직각)
    if h > 7.5 and r.random() < 0.45:
        row2 = r.randint(0, 7)
        v0, v1 = 1 - (row2 + 1) / 8, 1 - row2 / 8
        d = PW * 0.5
        for sgn in (1, -1):
            o.quad(G, "hsigns", [P(d - 0.06 * sgn, 4.6, 0.15 if sgn > 0 else 1.05), P(d - 0.06 * sgn, 4.6, 1.05 if sgn > 0 else 0.15),
                                 P(d - 0.06 * sgn, 6.2, 1.05 if sgn > 0 else 0.15), P(d - 0.06 * sgn, 6.2, 0.15 if sgn > 0 else 1.05)],
                   [(0, v0), (0.35, v0), (0.35, v1), (0, v1)], tuple(-t * sgn))


def build_dior(o, C, ang, L, W, H):
    """디올 성수: 모서리를 깎은 사각 몸체. 위 4줄은 칸마다 0.35m 들어간 위가 둥근 창(흰 판 틀 + 금빛 세로줄),
    1층은 금빛 틀 통유리, 위는 바깥으로 부풀었다 안으로 굽는 지붕 띠(둥근 창), 유리 지붕, 별, 정원·생울타리"""
    G = "dior"
    GF, CR = 5.4, 3.4
    top = H - CR
    ROWS, DEP, FWX, FWY = 4, 0.38, 0.2, 0.26
    rh = (top - GF) / ROWS
    cx, cz = C
    ring0 = dior_octagon(L, W, DIOR_CH, 0.0)
    u, v = dior_frame()
    entrance_side = 3          # 바깥 +v 쪽 (연무장길 쪽) 긴 면

    for i in range(8):
        a = np.array(ring0[i]); b = np.array(ring0[(i + 1) % 8])
        Ls = float(np.linalg.norm(b - a)); t = (b - a) / Ls
        N = np.array([t[2], 0, -t[0]])
        if np.dot(N, (a + b) / 2 - np.array([cx, 0, cz])) < 0:
            N = -N
        ncol = max(1, int(round(Ls / 2.3)))
        cw = Ls / ncol
        P = lambda d, y, k=0.0: tuple(a + t * d + N * k + np.array([0, y, 0]))
        for c in range(ncol):
            d0, d1 = c * cw, (c + 1) * cw
            # 1층: 금빛 틀 사이 0.25m 들어간 통유리 (입구 칸은 비워 둔다)
            mid = abs((d0 + d1) / 2 - Ls / 2) < cw * 1.05 and i == entrance_side
            if not mid:
                o.quad(G, "dior_gf", [P(d0, 0, -0.25), P(d1, 0, -0.25), P(d1, GF - 0.5, -0.25), P(d0, GF - 0.5, -0.25)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(N))
            o.quad(G, "dior_frame", [P(d0, GF - 0.5), P(d1, GF - 0.5), P(d1, GF), P(d0, GF)], [(0, 0), (1, 0), (1, 0.2), (0, 0.2)], tuple(N))
            o.quad(G, "dior_frame", [P(d0, GF - 0.5), P(d0, GF - 0.5, -0.25), P(d1, GF - 0.5, -0.25), P(d1, GF - 0.5)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], (0, -1, 0), [0.8] * 12)
            # 위 4줄: 칸 = 흰 판 틀 + 들어간 둥근 창
            for rr_ in range(ROWS):
                y0, y1 = GF + rr_ * rh, GF + (rr_ + 1) * rh
                ix0, ix1, iy0, iy1 = d0 + FWX, d1 - FWX, y0 + FWY, y1 - FWY * 0.6
                fr = "dior_frame"
                o.quad(G, fr, [P(d0, y0), P(ix0, y0), P(ix0, y1), P(d0, y1)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], tuple(N))
                o.quad(G, fr, [P(ix1, y0), P(d1, y0), P(d1, y1), P(ix1, y1)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], tuple(N))
                o.quad(G, fr, [P(ix0, y0), P(ix1, y0), P(ix1, iy0), P(ix0, iy0)], [(0, 0), (1, 0), (1, 0.1), (0, 0.1)], tuple(N))
                o.quad(G, fr, [P(ix0, iy1), P(ix1, iy1), P(ix1, y1), P(ix0, y1)], [(0, 0), (1, 0), (1, 0.1), (0, 0.1)], tuple(N))
                o.quad(G, "dior_win", [P(ix0, iy0, -DEP), P(ix1, iy0, -DEP), P(ix1, iy1, -DEP), P(ix0, iy1, -DEP)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(N))
                sh = [0.78] * 12      # 안쪽 면은 그늘
                o.quad(G, fr, [P(ix0, iy0), P(ix0, iy0, -DEP), P(ix0, iy1, -DEP), P(ix0, iy1)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], tuple(t), sh)
                o.quad(G, fr, [P(ix1, iy0, -DEP), P(ix1, iy0), P(ix1, iy1), P(ix1, iy1, -DEP)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], tuple(-t), sh)
                o.quad(G, fr, [P(ix0, iy1), P(ix0, iy1, -DEP), P(ix1, iy1, -DEP), P(ix1, iy1)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], (0, -1, 0), [0.7] * 12)
                o.quad(G, fr, [P(ix0, iy0, -DEP), P(ix0, iy0), P(ix1, iy0), P(ix1, iy0, -DEP)], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], (0, 1, 0), [0.92] * 12)
            # 금빛 세로줄 (칸 사이, 1층부터 지붕 띠까지)
            o.beam(G, "dior_gold", P(d0, 0.0, 0.03), P(d0, top, 0.03), 0.07)
        for rr_ in range(ROWS + 1):     # 금빛 가로줄
            o.beam(G, "dior_gold", P(0, GF + rr_ * rh, 0.03), P(Ls, GF + rr_ * rh, 0.03), 0.05)
        if i == entrance_side:
            # 입구: 금빛 틀 유리 상자가 2.4m 튀어나오고 위에 얇은 차양 판
            e0, e1 = Ls / 2 - cw * 1.0, Ls / 2 + cw * 1.0
            o.quad(G, "dior_gf", [P(e0, 0, 2.4), P(e1, 0, 2.4), P(e1, GF - 0.6, 2.4), P(e0, GF - 0.6, 2.4)], [(0, 0), (2, 0), (2, 1), (0, 1)], tuple(N))
            for e_, sg in ((e0, -1), (e1, 1)):
                o.quad(G, "dior_gf", [P(e_, 0, 0), P(e_, 0, 2.4), P(e_, GF - 0.6, 2.4), P(e_, GF - 0.6, 0)] if sg > 0 else
                       [P(e_, 0, 2.4), P(e_, 0, 0), P(e_, GF - 0.6, 0), P(e_, GF - 0.6, 2.4)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(t * sg))
            o.box(G, "dior_frame", tuple(np.minimum(P(e0 - 0.3, GF - 0.6, -0.2), P(e1 + 0.3, GF - 0.3, 2.7))),
                  tuple(np.maximum(P(e0 - 0.3, GF - 0.6, -0.2), P(e1 + 0.3, GF - 0.3, 2.7))), 2, 2)
            o.quad(G, "dior_win", [P(e0, 0.0, -0.3), P(e1, 0.0, -0.3), P(e1, GF - 0.6, -0.3), P(e0, GF - 0.6, -0.3)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(N))
    # 지붕 띠: 바깥으로 부풀었다가 안으로 굽는 다섯 단 + 둥근 창
    prof = [(0.0, top), (0.32, top + CR * 0.22), (0.42, top + CR * 0.45), (0.25, top + CR * 0.68), (-0.4, top + CR * 0.88), (-1.5, H)]
    rings = [dior_octagon(L + 2 * d, W + 2 * d, DIOR_CH + d * 0.4, y) for d, y in prof]
    for k in range(len(prof) - 1):
        r0, r1 = rings[k], rings[k + 1]
        for i in range(8):
            a0, b0, a1, b1 = np.array(r0[i]), np.array(r0[(i + 1) % 8]), np.array(r1[i]), np.array(r1[(i + 1) % 8])
            Lr = float(np.linalg.norm(b0 - a0))
            n = np.cross(b0 - a0, a1 - a0); n = n / np.linalg.norm(n)
            if np.dot(n, (a0 + b0) / 2 - np.array([cx, (a0[1] + a1[1]) / 2, cz])) < 0:
                n = -n
            o.quad(G, "dior_crown", [tuple(a0), tuple(b0), tuple(b1), tuple(a1)], [(0, k / 5), (Lr / 2.3, k / 5), (Lr / 2.3, (k + 1) / 5), (0, (k + 1) / 5)], tuple(n))
            if k == 1:     # 둥근 창: 두 칸에 하나, 두 번째·세 번째 단에 걸쳐 바깥에 붙인 판
                m = max(1, int(round(Lr / 4.6)))
                for j in range(m):
                    f = (j + 0.5) / m
                    c0 = a0 + (b0 - a0) * f; c2 = np.array(rings[3][i]) + (np.array(rings[3][(i + 1) % 8]) - np.array(rings[3][i])) * f
                    tt = (b0 - a0) / Lr
                    up = c2 - c0
                    nn = np.cross(tt, up); nn = nn / np.linalg.norm(nn)
                    if np.dot(nn, n) < 0:
                        nn = -nn
                    q0 = c0 + nn * 0.06
                    o.quad(G, "dior_oeil", [tuple(q0 - tt * 0.6), tuple(q0 + tt * 0.6), tuple(q0 + tt * 0.6 + up), tuple(q0 - tt * 0.6 + up)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(nn))
    rt = rings[-1]           # 유리 지붕 + 가운데 낮은 천창
    for i in range(1, 7):
        pts = [rt[0], rt[i], rt[i + 1]]
        o.tri(G, "dior_roof", pts, [(p[0] / 8, p[2] / 8) for p in pts], (0, 1, 0))
    # DIOR 글자판: 긴 두 면의 양 끝, 위에서 두 번째 줄 높이 (사진처럼)
    U = np.array([u[0], 0, u[1]])
    for side in (-1, 1):
        n = np.array([v[0] * side, 0, v[1] * side])
        for along in (-1, 1):
            base = np.array([cx, 0, cz]) + n * (W / 2 + 0.08) + U * along * (L / 2 - DIOR_CH - 3.6)
            tt = U * 3.2 * side
            y0, y1 = GF + rh * 2 + 0.35, GF + rh * 2 + 1.95
            o.quad(G, "dior_sign", [tuple(base - tt + [0, y0, 0]), tuple(base + tt + [0, y0, 0]), tuple(base + tt + [0, y1, 0]), tuple(base - tt + [0, y1, 0])],
                   [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(n))
    # 별: 기둥 + 면을 깎은 입체 다섯 꼭지 별 (가운데가 앞뒤로 0.6m 솟는다)
    o.beam(G, "dior_gold", (cx, H - 0.5, cz), (cx, H + 5.2, cz), 0.28)
    sc = np.array([cx, H + 7.8, cz]); up = np.array([0, 1.0, 0]); nrm = np.array([v[0], 0, v[1]])
    star = [sc + (U * math.sin(k * math.pi / 5) + up * math.cos(k * math.pi / 5)) * (2.8 if k % 2 == 0 else 1.15) for k in range(10)]
    for side in (-1, 1):
        apex = sc + nrm * 0.65 * side
        for k in range(10):
            p0, p1 = star[k] + nrm * 0.12 * side, star[(k + 1) % 10] + nrm * 0.12 * side
            fn = np.cross(p0 - apex, p1 - apex); fn = fn / np.linalg.norm(fn)
            if np.dot(fn, nrm * side) < 0:
                fn = -fn
            o.tri(G, "dior_star", [tuple(apex), tuple(p0), tuple(p1)], [(0.5, 0.5), (0, 0), (1, 0)], tuple(fn))
    for k in range(10):
        a_, b_ = star[k], star[(k + 1) % 10]
        n = np.cross(b_ - a_, nrm); n = n / np.linalg.norm(n)
        if np.dot(n, (a_ + b_) / 2 - sc) < 0:
            n = -n
        o.quad(G, "dior_star", [tuple(a_ - nrm * 0.12), tuple(b_ - nrm * 0.12), tuple(b_ + nrm * 0.12), tuple(a_ + nrm * 0.12)], [(0, 0), (1, 0), (1, 1), (0, 1)], tuple(n))
    # 정원: 잔디·꽃 고리 + 바깥 생울타리 + 입구 길
    outer = dior_octagon(L + 12, W + 12, DIOR_CH + 3.5, 0.05)
    inner = dior_octagon(L, W, DIOR_CH, 0.05)
    for i in range(8):
        a0, b0, a1, b1 = inner[i], inner[(i + 1) % 8], outer[i], outer[(i + 1) % 8]
        o.quad(G, "dior_garden", [a0, b0, b1, a1], [(a0[0] / 6, a0[2] / 6), (b0[0] / 6, b0[2] / 6), (b1[0] / 6, b1[2] / 6), (a1[0] / 6, a1[2] / 6)], (0, 1, 0))
        a_, b_ = np.array(outer[i]) + [0, 0.35, 0], np.array(outer[(i + 1) % 8]) + [0, 0.35, 0]
        if i == entrance_side:      # 입구 앞은 틈
            mid = (a_ + b_) / 2; dd = (b_ - a_) / np.linalg.norm(b_ - a_)
            o.beam(G, "hedge", tuple(a_), tuple(mid - dd * 4), 0.7); o.beam(G, "hedge", tuple(mid + dd * 4), tuple(b_), 0.7)
            e0 = np.array(inner[i]) + (np.array(inner[(i + 1) % 8]) - np.array(inner[i])) / 2
            pn = (mid - e0); pn[1] = 0; Lp = np.linalg.norm(pn); pn /= Lp
            w_ = np.array([pn[2], 0, -pn[0]]) * 3.0
            o.quad(G, "paver", [tuple(e0 - w_ + [0, 0.03, 0]), tuple(e0 + w_ + [0, 0.03, 0]), tuple(e0 + w_ + pn * (Lp + 1) + [0, 0.03, 0]), tuple(e0 - w_ + pn * (Lp + 1) + [0, 0.03, 0])],
                   [(0, 0), (1.5, 0), (1.5, Lp / 4), (0, Lp / 4)], (0, 1, 0))
        else:
            o.beam(G, "hedge", tuple(a_), tuple(b_), 0.7)

PREFAB_TYPES = ["b_brickcafe", "b_brick3", "b_warehouse", "b_white4", "b_grey5", "b_house2"]


def min_rect(P):
    """최소 넓이 감싼 사각형: 가운데, 축 각도, 두 변 길이"""
    best = None
    for i in range(len(P)):
        (x0, z0), (x1, z1) = P[i], P[(i + 1) % len(P)]
        L = math.hypot(x1 - x0, z1 - z0)
        if L < 0.5:
            continue
        ux, uz = (x1 - x0) / L, (z1 - z0) / L
        a = [x * ux + z * uz for x, z in P]
        b = [-x * uz + z * ux for x, z in P]
        area = (max(a) - min(a)) * (max(b) - min(b))
        if best is None or area < best[0]:
            ca, cb = (max(a) + min(a)) / 2, (max(b) + min(b)) / 2
            best = (area, (ca * ux - cb * uz, ca * uz + cb * ux), (ux, uz), max(a) - min(a), max(b) - min(b))
    return best


def prefab_fit(P, A, h, kind, road_dist):
    """네모나고(넓이가 감싼 사각형의 82% 이상) 낮은(21m 이하) 보통 크기 건물이면 프리팹 자리: 가운데, 앞(길 쪽) 방향, 폭·깊이"""
    if h > 21.5 or len(P) < 4:
        return None
    m = min_rect(P)
    if not m:
        return None
    area, c, (ux, uz), la, lb = m
    if A / max(area, 1e-6) < 0.82 or min(la, lb) < 6 or max(la, lb) > 30 or max(la, lb) / min(la, lb) > 2.2:
        return None
    # 네 면 중 가까운 길을 보는 면을 앞으로 (모델 +z)
    cands = [((-uz, ux), la, lb), ((uz, -ux), la, lb), ((ux, uz), lb, la), ((-ux, -uz), lb, la)]
    best = min(cands, key=lambda q: road_dist(c[0] + q[0][0] * (q[2] / 2 + 5), c[1] + q[0][1] * (q[2] / 2 + 5)))
    n, w, d = best
    return {"c": c, "n": n, "phi": math.atan2(n[0], n[1]), "w": w, "d": d}


def pick_prefab(h, area, r):
    if h <= 8.5:
        return "b_warehouse" if area > 260 else "b_house2"
    if h <= 12.5:
        return r.choice(["b_brickcafe", "b_brickcafe", "b_house2"])
    if h <= 16:
        return r.choice(["b_brick3", "b_brick3", "b_white4"])
    return r.choice(["b_white4", "b_grey5"])


def in_poly(x, z, P):
    c = False
    for i in range(len(P)):
        (x0, z0), (x1, z1) = P[i], P[i - 1]
        if (z0 > z) != (z1 > z) and x < x0 + (x1 - x0) * (z - z0) / (z1 - z0):
            c = not c
    return c


def place_props(roads, shopwalls, fronts, prefabs, road_dist, polys, roofs, hero_dist):
    """거리 소품 자리 (방 좌표). 반환: (종류, x, y, z, 방향, 충돌)"""
    out = []
    rr = random.Random(77)
    inside = lambda x, z, m=4: abs(x) < EXT - m and abs(z) < EXT - m
    def free(x, z, r=1.2):
        return all(math.hypot(x - q[1], z - q[3]) > r + 0.8 for q in out) and not in_dior(x, z, 1.0)
    # 1 가게 앞 (지도 건물의 길 쪽 벽 + 프리팹 앞면): 입간판·테이블·파라솔·화분·자전거·킥보드·배달 오토바이
    spots = []
    for (x0, z0), (x1, z1), n in shopwalls:
        L = math.hypot(x1 - x0, z1 - z0)
        for k in range(int(L // 7)):
            t = (k + 0.5) / max(1, int(L // 7))
            spots.append((x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, n, math.atan2(x1 - x0, z1 - z0)))
    for c, n, w, d, ptype in fronts:
        tx, tz = n[1], -n[0]
        for k in (-1, 0, 1):
            spots.append((c[0] + n[0] * d / 2 + tx * k * w / 3, c[1] + n[1] * d / 2 + tz * k * w / 3, n, math.atan2(tx, tz)))
    kinds = ["sign", "sign", "table", "planter", "bike", "scooter", "moto", "umbrella", "bins", "planter"]
    for x, z, n, along in spots:
        hero = hero_dist(x + n[0] * 3, z + n[1] * 3) < 3
        if rr.random() < (0.1 if hero else 0.45):
            continue
        k = rr.choice(kinds + (["popup", "table", "umbrella", "sign", "planter"] if hero else []))
        off = {"table": 1.6, "umbrella": 2.0, "sign": 0.9}.get(k, 1.0)
        px, pz = x + n[0] * off, z + n[1] * off
        if inside(px, pz) and free(px, pz) and road_dist(px, pz) > -2.5:
            out.append((k, px, 0.0, pz, along + rr.uniform(-0.15, 0.15), 1 if k in ("table", "bins", "planter", "umbrella") else 0))
    # 2 길가: 큰길·중간 길엔 가로수 12m·가로등 30m, 골목엔 가끔 주차한 차
    for pts, w, kind in roads:
        acc, nt, nl, nc = 0.0, rr.uniform(2, 12), rr.uniform(5, 30), rr.uniform(10, 40)
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            L = math.hypot(bx - ax, bz - az)
            if L < 0.1:
                continue
            ux, uz = (bx - ax) / L, (bz - az) / L
            ang = math.atan2(ux, uz)
            def at(k, side, off):
                return ax + ux * (k - acc) - uz * side * (w / 2 + off), az + uz * (k - acc) + ux * side * (w / 2 + off)
            if kind in ("secondary", "tertiary", "primary"):
                while nt < acc + L:
                    for side in (-1, 1):
                        px, pz = at(nt, side, 1.2)
                        if inside(px, pz) and free(px, pz, 2.0) and road_dist(px, pz) > -0.5:
                            out.append(("tree", px, 0.0, pz, rr.uniform(0, 6.28), 0))
                    nt += 12.0
                while nl < acc + L:
                    px, pz = at(nl, 1, 0.6)
                    if inside(px, pz) and free(px, pz, 0.6):
                        out.append(("lamp", px, 0.0, pz, ang, 1))
                    nl += 30.0
            else:
                while nc < acc + L:
                    if rr.random() < 0.5:
                        px, pz = at(nc, rr.choice([-1, 1]), -1.1)
                        if inside(px, pz) and free(px, pz, 2.4):
                            out.append(("car", px, 0.0, pz, ang, 1))
                    nc += rr.uniform(18, 40)
            acc += L
    # 3 디올 앞 광장·공원: 팝업 부스, 벤치, 나무
    u, v = dior_frame()
    for k, (a, b) in enumerate([] if VWORLD else [(-0.5, 1.0), (0.5, 1.0), (1.0, -0.2)]):     # 브이월드면 실제 디올 정원이 따로 있다
        px = DIOR_C[0] + u[0] * a * (DIOR_L / 2 + 12) + v[0] * b * (DIOR_W / 2 + 12)
        pz = DIOR_C[1] + u[1] * a * (DIOR_L / 2 + 12) + v[1] * b * (DIOR_W / 2 + 12)
        if free(px, pz, 3) and road_dist(px, pz) > 0:
            out.append(("popup", px, 0.0, pz, math.atan2(u[0], u[1]), 1))
    for a_, b_ in (() if VWORLD else ((-1, -1), (-1, 1), (1, -1), (1, 1), (0, -1.15), (-1.15, 0), (1.15, 0))):     # 디올 정원 나무
        px = DIOR_C[0] + u[0] * a_ * (DIOR_L / 2 + 2.6) + v[0] * b_ * (DIOR_W / 2 + 2.6)
        pz = DIOR_C[1] + u[1] * a_ * (DIOR_L / 2 + 2.6) + v[1] * b_ * (DIOR_W / 2 + 2.6)
        out.append(("tree", px, 0.05, pz, rr.uniform(0, 6.28), 0))
    for _ in range(0 if VWORLD else 40):
        px, pz = rr.uniform(-EXT, EXT), rr.uniform(-EXT, EXT)
        if inside(px, pz, 10) and free(px, pz, 2) and road_dist(px, pz) > 3 and not any(
                in_poly(px, pz, P) for P in polys if abs(P[0][0] - px) < 60 and abs(P[0][1] - pz) < 60):
            out.append((rr.choice(["bench", "tree", "tree"]), px, 0.0, pz, rr.uniform(0, 6.28), 0))
    # 4 지붕 위 실외기 (지도 건물 지붕, 낮은 건물의 40%)
    for (cx, cz), h, bb in roofs:
        if h < 30 and rr.random() < 0.4 and inside(cx, cz):
            for k in range(rr.randint(1, 3)):
                out.append(("acunit", cx + rr.uniform(-2, 2), h, cz + rr.uniform(-2, 2), rr.choice([0, 1.5708]), 0))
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
    roads, main_street = [], []
    for e in d["elements"]:
        t = e.get("tags", {})
        if e["type"] == "way" and t.get("highway") in W and "geometry" in e:
            hero = t.get("name", "") in ("연무장길", "연무장5길")      # 핵심 거리: 연무장길과 디올 골목 (고퀄 가게 앞면·노면·소품)
            roads.append(([to_room(p["lat"], p["lon"]) for p in e["geometry"]], W[t["highway"]], "hero" if hero else t["highway"]))
            if t.get("name") == "연무장길":
                main_street.append(roads[-1][0])

    def near_road(x, z, r):
        for pts, w, _ in roads:
            for (ax, az), (bx, bz) in zip(pts, pts[1:]):
                dx, dz = bx - ax, bz - az
                L2 = dx * dx + dz * dz or 1
                k = max(0, min(1, ((x - ax) * dx + (z - az) * dz) / L2))
                if math.hypot(ax + dx * k - x, az + dz * k - z) < r + w / 2:
                    return True
        return False

    # 디올 성수: 지도에 나란히 붙은 두 건물(디올 성수 + 옆 건물, 둘 다 약 26 x 16m, 방에서 42도 돌아감)을 합친 자리에
    #   실제처럼 모서리를 깎은 큰 흰 건물을 따로 짓는다 (build_dior). 그 자리의 지도 건물은 빼고 둘레는 정원
    if not VWORLD:
        build_dior(o, DIOR_C, DIOR_ANG, DIOR_L, DIOR_W, DIOR_H)

    def road_dist(x, z):
        best = 1e9
        for pts, w, _ in roads:
            for (ax, az), (bx, bz) in zip(pts, pts[1:]):
                dx, dz = bx - ax, bz - az
                L2 = dx * dx + dz * dz or 1
                k = max(0, min(1, ((x - ax) * dx + (z - az) * dz) / L2))
                best = min(best, math.hypot(ax + dx * k - x, az + dz * k - z) - w / 2)
        return best

    def hero_dist(x, z):
        best = 1e9
        for pts, w, kind in roads:
            if kind != "hero":
                continue
            for (ax, az), (bx, bz) in zip(pts, pts[1:]):
                dx, dz = bx - ax, bz - az
                L2 = dx * dx + dz * dz or 1
                k = max(0, min(1, ((x - ax) * dx + (z - az) * dz) / L2))
                best = min(best, math.hypot(ax + dx * k - x, az + dz * k - z) - w / 2)
        return best

    ocol = Obj()             # 프리팹 건물의 충돌 덩어리 (그리지 않는다)
    prefabs, fronts, shopwalls, polys, roofs = [], [], [], [], []

    # 건물
    nb = [0, 0]
    footprints = []          # 배경 고리가 겹치지 않게
    hmax = []
    for e in d["elements"]:
        t = e.get("tags", {})
        if VWORLD or "building" not in t or t.get("building") in ("roof", "construction"):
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
            if in_dior(cx, cz, 4.0):
                continue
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
            roads_near = road_dist
            if main_:
                polys.append(P)
            hero_b = main_ and h <= 30 and any(hero_dist((P[i][0] + P[i - 1][0]) / 2, (P[i][1] + P[i - 1][1]) / 2) < 6 for i in range(len(P)))
            pf = None if hero_b else prefab_fit(P, A, h, kind, roads_near)
            if pf:
                ptype = pick_prefab(h, pf["w"] * pf["d"], r)
                prefabs.append((ptype, pf["c"][0], pf["c"][1], pf["phi"], pf["w"], pf["d"], h, 0 if main_ else 1))
                if main_:
                    fronts.append((pf["c"], pf["n"], pf["w"], pf["d"], ptype))
                    for i in range(len(P)):          # 충돌만 (그리지 않는 pfcol 메쉬): 벽 + 지붕
                        (x0, z0), (x1, z1) = P[i], P[(i + 1) % len(P)]
                        L = math.hypot(x1 - x0, z1 - z0)
                        if L > 0.05:
                            n = (-(z1 - z0) / L, 0.0, (x1 - x0) / L)
                            ocol.quad("pf", "roof", [(x0, 0, z0), (x1, 0, z1), (x1, h, z1), (x0, h, z0)], [(0, 0), (1, 0), (1, 1), (0, 1)], n)
                    for i0, i1, i2 in earclip(Q):
                        pts = [(P[k][0], h, P[k][1]) for k in (i0, i1, i2)]
                        ocol.tri("pf", "roof", pts, [(0, 0), (1, 0), (1, 1)], (0, 1, 0))
                    hmax.append(((cx, cz), h, (min(xs), min(zs), max(xs), max(zs))))
                nb[0 if main_ else 1] += 1
                continue
            # 벽 재질
            if main_:
                roofs.append(((cx, cz), h, None))
            if h > 40:
                wall, shop = r.choice(["glass", "conc1", "paint1", "paint0"]), "shop1"
            elif h > 22:
                wall, shop = r.choice(["conc0", "conc1", "paint0", "paint1", "brick1", "glass"]), "shop1"
            elif kind in ("industrial", "warehouse") and A > 600:
                wall, shop = r.choice(["metal", "brick1", "brick0"]), None
            else:
                wall = r.choice(["brick0", "brick0", "brick1", "brick2", "brick2", "conc0", "conc1", "paint0", "paint1", "paint2"])
                shop = f"shop{r.randint(0, 3)}" if near_road(cx, cz, 6.0) else None
            if shop and main_:
                for i in range(len(P)):
                    (x0, z0), (x1, z1) = P[i], P[(i + 1) % len(P)]
                    L = math.hypot(x1 - x0, z1 - z0)
                    if L > 4:
                        n = ((-(z1 - z0)) / L, (x1 - x0) / L)
                        mx, mz = (x0 + x1) / 2, (z0 + z1) / 2
                        if road_dist(mx + n[0] * 4, mz + n[1] * 4) < 3:
                            shopwalls.append(((x0, z0), (x1, z1), n))
            if hero_b:
                wall = r.choice(["hbrick0", "hbrick0", "hbrick1", "hbrick2", "hbrick2", "hpaint0", "hpaint1", "hconc"])
                shop = None
            _, tw, th = T[wall]
            band = 4.0 if shop and h > 6 else 0.0
            s = 0.0
            for i in range(len(P)):
                if hero_b:
                    (x0, z0), (x1, z1) = P[i], P[(i + 1) % len(P)]
                    L = math.hypot(x1 - x0, z1 - z0)
                    if L < 0.05:
                        continue
                    n = (-(z1 - z0) / L, 0.0, (x1 - x0) / L)
                    mx, mz = (x0 + x1) / 2, (z0 + z1) / 2
                    if L > 3.5 and h > 5.5 and hero_dist(mx + n[0] * 3, mz + n[2] * 3) < 2.5:
                        storefront(o, grp, (x0, z0), (x1, z1), n, h, wall, s, T, r)
                        shopwalls.append(((x0, z0), (x1, z1), (n[0], n[2])))
                    else:
                        o.quad(grp, wall, [(x0, 0, z0), (x1, 0, z1), (x1, h, z1), (x0, h, z0)],
                               [(s / tw, 0), ((s + L) / tw, 0), ((s + L) / tw, h / th), (s / tw, h / th)], n, [0.7] * 6 + [1.0] * 6)
                    # 지붕 난간 (0.9m 벽 + 윗면)
                    o.quad(grp, "hcope", [(x0, h, z0), (x1, h, z1), (x1, h + 0.9, z1), (x0, h + 0.9, z0)], [(0, 0), (L / 2, 0), (L / 2, 0.45), (0, 0.45)], n)
                    o.quad(grp, "hcope", [(x1, h, z1), (x0, h, z0), (x0 - n[0] * 0.25, h + 0.9, z0 - n[2] * 0.25), (x1 - n[0] * 0.25, h + 0.9, z1 - n[2] * 0.25)],
                           [(0, 0), (L / 2, 0), (L / 2, 0.45), (0, 0.45)], (-n[0], 0, -n[2]))
                    o.quad(grp, "hcope", [(x0, h + 0.9, z0), (x1, h + 0.9, z1), (x1 - n[0] * 0.25, h + 0.9, z1 - n[2] * 0.25), (x0 - n[0] * 0.25, h + 0.9, z0 - n[2] * 0.25)],
                           [(0, 0), (L / 2, 0), (L / 2, 0.12), (0, 0.12)], (0, 1, 0))
                    s += L
                    continue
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
                vv = lambda y: y / th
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
    for pts, w, kind in roads:      # 항공사진 땅이어도 방 안 길은 또렷한 아스팔트로 (눈높이에서 항공사진은 흐리다)
        mat = "road" if kind in ("primary", "secondary", "tertiary") else ("hroad" if kind == "hero" else "alley")
        y = lift.get(kind, 0.05) + (0.004 if kind == "hero" else 0.0)
        vl = 24.0 if kind == "hero" else 6.0          # 핵심 거리 노면 한 장 = 24m (맨홀이 가끔)
        v = 0.0
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            if max(abs(ax), abs(az), abs(bx), abs(bz)) > REAL_R + 40:
                continue
            L = math.hypot(bx - ax, bz - az)
            if L < 0.05:
                continue
            nx, nz = -(bz - az) / L * w / 2, (bx - ax) / L * w / 2
            inside = max(abs(ax), abs(az), abs(bx), abs(bz)) < EXT + 30
            if ORTHO and not inside:
                continue
            grp = "road" if inside else "road_bg"
            # 이음매가 벌어지지 않게 양 끝을 반 폭만큼 늘린다
            ex, ez = (bx - ax) / L * w * 0.35, (bz - az) / L * w * 0.35
            P = [(ax + nx - ex, y, az + nz - ez), (ax - nx - ex, y, az - nz - ez), (bx - nx + ex, y, bz - nz + ez), (bx + nx + ex, y, bz + nz + ez)]
            o.quad(grp, mat, P, [(0, v / vl), (1, v / vl), (1, (v + L) / vl), (0, (v + L) / vl)], (0, 1, 0))
            v += L
            y += 0.0005       # 같은 길 이음매끼리도 살짝 어긋나게

    # 공원·잔디
    for e in d["elements"]:
        t = e.get("tags", {})
        if not ORTHO and e["type"] == "way" and "geometry" in e and (t.get("leisure") in ("park", "garden", "playground") or t.get("landuse") in ("grass",)):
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
        if kind not in ("residential", "living_street", "service", "unclassified", "tertiary", "hero"):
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

    # 연무장길 위를 가로지르는 줄 전구 (14m 마다 지그재그, 충돌 없음)
    nl = 0
    for pts in main_street:
        acc, nxt, flip = 0.0, 7.0, 1
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            L = math.hypot(bx - ax, bz - az)
            if L < 0.1:
                continue
            ux, uz = (bx - ax) / L, (bz - az) / L
            while nxt < acc + L:
                k = nxt - acc
                cx_, cz_ = ax + ux * k, az + uz * k
                if abs(cx_) < EXT - 4 and abs(cz_) < EXT - 4:
                    p0 = np.array([cx_ + uz * 4.4 - ux * 3.5 * flip, 6.4, cz_ - ux * 4.4 - uz * 3.5 * flip])
                    p1 = np.array([cx_ - uz * 4.4 + ux * 3.5 * flip, 6.4, cz_ + ux * 4.4 + uz * 3.5 * flip])
                    prev = None
                    for j in range(13):
                        t_ = j / 12
                        q = p0 + (p1 - p0) * t_ - np.array([0, 0.9 * 4 * t_ * (1 - t_), 0])     # 처짐
                        if prev is not None:
                            o.beam("wire_lights", "wire", tuple(prev), tuple(q), 0.03)
                        if 0 < j < 12:
                            o.box("wire_lights", "hbulb", tuple(q - [0.09, 0.28, 0.09]), tuple(q + [0.09, -0.1, 0.09]), 1, 1)
                        prev = q
                    nl += 1
                    flip = -flip
                nxt += 14.0
            acc += L
    print("string lights", nl)

    # 코드로 만든 서울 도시 배경 고리 (지도 밖 ~ FAKE_R): 블록마다 아파트 판상·탑상, 오피스 빌딩
    nf = 0
    step = 60.0
    g = -FAKE_R
    while g < FAKE_R and not ORTHO:
        h_ = -FAKE_R
        while h_ < FAKE_R:
            cx, cz = g + step / 2, h_ + step / 2
            if max(abs(cx), abs(cz)) > (VWORLD_R if VWORLD else REAL_R - 20):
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
    if not ORTHO:
     o.quad("ground", "paver", [(-EXT - 20, 0, -EXT - 20), (EXT + 20, 0, -EXT - 20), (EXT + 20, 0, EXT + 20), (-EXT - 20, 0, EXT + 20)],
           [(0, 0), ((2 * EXT + 40) / 4, 0), ((2 * EXT + 40) / 4, (2 * EXT + 40) / 4), (0, (2 * EXT + 40) / 4)], (0, 1, 0))
    E2 = EXT + 20
    for x0, z0, x1, z1 in (() if ORTHO else ((-R2, -R2, R2, -E2), (-R2, E2, R2, R2), (-R2, -E2, -E2, E2), (E2, -E2, R2, E2))):
        o.quad("ground_bg", "paver", [(x0, -0.01, z0), (x1, -0.01, z0), (x1, -0.01, z1), (x0, -0.01, z1)],
               [(x0 / 4, z0 / 4), (x1 / 4, z0 / 4), (x1 / 4, z1 / 4), (x0 / 4, z1 / 4)], (0, 1, 0))

    o.write(os.path.join(OUT, "seongsu.obj"), T)
    if not ocol.v:
        ocol.quad("pf", "roof", [(0, -5, 0), (1, -5, 0), (1, -5, 1), (0, -5, 1)], [(0, 0), (1, 0), (1, 1), (0, 1)], (0, 1, 0))
    ocol.write(os.path.join(OUT, "pfcol.obj"), {"roof": T["roof"]})
    props = place_props(roads, shopwalls, fronts, prefabs, road_dist, polys, roofs, hero_dist)
    ASSET = os.path.dirname(os.path.dirname(OUT))
    with open(os.path.join(ASSET, "prefabs.txt"), "w", encoding="utf-8") as f:
        f.write("# 종류 x z 앞방향(rad, 모델 +z 가 향함) 폭(모델 x) 깊이(모델 z) 높이 로우폴리(1 = 방 밖 배경)\n")
        for q in prefabs:
            f.write("%s %.2f %.2f %.4f %.2f %.2f %.2f %d\n" % q)
    with open(os.path.join(ASSET, "props.txt"), "w", encoding="utf-8") as f:
        f.write("# 종류 x y z 방향(rad, 모델의 긴 축이 향함) 충돌\n")
        for q in props:
            f.write("%s %.2f %.2f %.2f %.4f %d\n" % q)
    from collections import Counter
    print("prefabs", len(prefabs), Counter(q[0] + ("_lo" if q[7] else "") for q in prefabs))
    print("props", len(props), Counter(q[0] for q in props))
    print("buildings main %d bg %d fake %d  tris %d" % (nb[0], nb[1], nf, sum(len(v) for v in o.f.values())))
    hmax.sort(key=lambda q: -q[1])
    print("tallest in room:", [(round(c[0]), round(c[1]), round(h)) for c, h, _ in hmax[:8]])
    json.dump([[c[0], c[1], h, *bb] for c, h, bb in hmax], open(os.path.join(OUT, "heights.json"), "w"))


if __name__ == "__main__":
    main()
