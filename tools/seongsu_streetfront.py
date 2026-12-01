"""10번 방 성수동: 연무장길(디올 골목 입구 앞 약 130m) 길을 향한 건물 벽에 고해상도 앞면을 새로 입힌다.

카카오 로드뷰(2026년 7월)를 눈으로 보고 건물마다 재질·간판·1층 유리·층 구성을 따라 그린 입면(elevation) 그림이다
(사진을 붙인 게 아니라 손으로 그린 그림). 브이월드 건물 모양은 그대로, 길을 향한 벽 삼각형의 재질·UV 만 바꾼다.

실행: python tools/seongsu_streetfront.py      (vworld_ortho.py 다음) → python tools/seongsu_photofront.py (사진 투영)
      → python tools/seongsu_streetfront.py --retex-only (사진이 덮은 삼각형만 바꾼다) → bake_level_room.py --room 10
읽음: raw/vworld/vworld_r.obj (+ .mtl)
씀:   raw/front/<쪽>_<조각>.png (입면, 1m = PPM 픽셀), raw/vworld/vworld_rf.obj (+ .mtl)
좌표: 방 x = 길을 따라 (연무장길이 거의 x 축), 북쪽 벽은 +z 를 보고(z ≈ 113~115), 남쪽 벽은 -z 를 본다(z ≈ 124~125).
      그림 u = (x - 조각 시작) / 조각 폭, v = y / H. 북쪽(+z 를 봄)에서 보면 x 가 왼쪽→오른쪽, 남쪽은 거꾸로라 그림을 좌우로 뒤집어 그린다
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "10", "raw")
OUT = os.path.join(RAW, "front")
PPM = 40                     # 1m 당 픽셀 (2.5cm/px)
X0, X1 = -25.0, 115.0        # 다시 그리는 길 구간 (방 x)
H = 36.0                     # 입면 높이 (m)
CHUNK = 28.0                 # 그림 한 장 폭 (m) → 1120 x 1440
SIDES = {"north": (1, 100.0, 122.0), "south": (-1, 118.0, 142.0)}     # (벽이 보는 z 부호, 벽 가운데 z 범위)

FONT = {
    "sans": r"C:\Windows\Fonts\arialbd.ttf", "serif": r"C:\Windows\Fonts\georgia.ttf", "serifb": r"C:\Windows\Fonts\georgiab.ttf",
    "kr": r"C:\Windows\Fonts\malgunbd.ttf", "thin": r"C:\Windows\Fonts\arial.ttf",
}


def font(k, px):
    try:
        return ImageFont.truetype(FONT[k], int(px))
    except OSError:
        return ImageFont.load_default()


class Elev:
    """한 쪽 길 입면. 좌표는 m (x = 방 x, y = 높이), 그림은 y 위가 0 행"""
    def __init__(self, flip):
        self.w = int((X1 - X0) * PPM)
        self.h = int(H * PPM)
        self.a = np.zeros((self.h, self.w, 3), np.float32) + 120
        self.flip = flip
        self.rs = np.random.RandomState(7 if flip else 3)

    def px(self, x, y):
        X = (x - X0) * PPM
        if self.flip:
            X = self.w - X
        return int(round(X)), int(round(self.h - y * PPM))

    def rect(self, x0, y0, x1, y1):
        """m 사각형 → 픽셀 슬라이스 (행, 열)"""
        ax, ay = self.px(x0, y1); bx, by = self.px(x1, y0)
        if ax > bx:
            ax, bx = bx, ax
        return slice(max(0, ay), min(self.h, by)), slice(max(0, ax), min(self.w, bx))

    def fill(self, x0, y0, x1, y1, col, noise=8.0, scale=6):
        r, c = self.rect(x0, y0, x1, y1)
        hh, ww = r.stop - r.start, c.stop - c.start
        if hh <= 0 or ww <= 0:
            return
        n = self.noise(ww, hh, scale) * noise
        self.a[r, c] = np.array(col, np.float32) + n[..., None]

    def noise(self, w, h, scale):
        small = self.rs.rand(max(2, h // scale), max(2, w // scale))
        return (np.asarray(Image.fromarray((small * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) / 255 - 0.5)

    def brick(self, x0, y0, x1, y1, base, mortar=(150, 140, 128), bw=0.23, bh=0.075, var=0.25):
        r, c = self.rect(x0, y0, x1, y1)
        hh, ww = r.stop - r.start, c.stop - c.start
        if hh <= 0 or ww <= 0:
            return
        yy, xx = np.mgrid[0:hh, 0:ww].astype(np.float32)
        ym = (hh - yy) / PPM
        row = np.floor(ym / bh)
        xm = xx / PPM + (row % 2) * bw * 0.5
        bid = np.floor(xm / bw) + row * 977
        tone = 1.0 + (np.sin(bid * 12.9898) * 43758.5453 % 1.0 - 0.5) * var
        fx, fy = (xm / bw) % 1.0, (ym / bh) % 1.0
        mort = (fx < 0.05) | (fy < 0.12)
        col = np.array(base, np.float32)[None, None] * tone[..., None]
        col = np.where(mort[..., None], np.array(mortar, np.float32), col)
        col += self.noise(ww, hh, 30)[..., None] * 18
        self.a[r, c] = col

    def window(self, x0, y0, x1, y1, frame=(40, 40, 42), glass=(70, 86, 100), fw=0.07, mull=None, lit=False, sill=True, blinds=0.0):
        self.fill(x0, y0, x1, y1, frame, 3)
        gx0, gy0, gx1, gy1 = x0 + fw, y0 + fw, x1 - fw, y1 - fw
        r, c = self.rect(gx0, gy0, gx1, gy1)
        hh, ww = r.stop - r.start, c.stop - c.start
        if hh > 0 and ww > 0:
            g = np.linspace(1.25, 0.7, hh)[:, None, None] * np.array(glass, np.float32)
            g = g + np.linspace(0, 1, ww)[None, :, None] * 25 * ((self.rs.rand() > 0.5) * 2 - 1)
            if lit:
                g = g * 0.5 + np.array([230, 196, 140]) * 0.5
            self.a[r, c] = g
            if blinds > 0:
                yb = int(hh * blinds)
                self.a[r.start:r.start + yb, c] = np.array([214, 210, 200])
                self.a[r.start:r.start + yb:8, c] = np.array([180, 176, 166])
        if mull:
            for k in range(1, mull):
                xm = gx0 + (gx1 - gx0) * k / mull
                self.fill(xm - fw / 2, gy0, xm + fw / 2, gy1, frame, 2)
        if sill:
            self.fill(x0 - 0.08, y0 - 0.12, x1 + 0.08, y0, (176, 172, 164), 4)

    def storefront(self, x0, x1, y0=0.0, y1=4.0, frame=(26, 26, 28), interior=(120, 100, 80), bays=3, warm=True, door=1):
        """통유리 가게: 검은 틀, 칸 나눔, 안쪽 조명·진열, 유리 반사 사선"""
        self.fill(x0, y0, x1, y1, frame, 3)
        bw = (x1 - x0) / bays
        for k in range(bays):
            gx0, gx1 = x0 + k * bw + 0.08, x0 + (k + 1) * bw - 0.08
            r, c = self.rect(gx0, y0 + 0.15, gx1, y1 - 0.12)
            hh, ww = r.stop - r.start, c.stop - c.start
            if hh <= 0 or ww <= 0:
                continue
            g = np.ones((hh, ww, 3), np.float32) * np.array(interior, np.float32)
            g *= np.linspace(0.85, 1.15, hh)[:, None, None]
            for j in range(self.rs.randint(3, 7)):      # 진열·옷걸이·사람 그림자
                px0 = self.rs.randint(0, max(1, ww - 40)); pw = self.rs.randint(20, 70)
                py0 = self.rs.randint(hh // 3, max(hh // 3 + 1, hh - 50)); ph = self.rs.randint(30, hh - py0 if hh - py0 > 31 else 31)
                tint = np.array(interior, np.float32) * self.rs.uniform(0.45, 0.9) + self.rs.randn(3) * 10     # 진열은 가게 톤에 가까운 차분한 색
                g[py0:py0 + ph, px0:px0 + pw] = g[py0:py0 + ph, px0:px0 + pw] * 0.4 + tint * 0.6
            if warm:
                for j in range(2):          # 펜던트 등빛
                    cx = self.rs.randint(10, max(11, ww - 10)); yy, xx = np.mgrid[0:hh, 0:ww]
                    g += np.exp(-((xx - cx) ** 2 + (yy - hh * 0.15) ** 2) / (2 * (ww * 0.18) ** 2))[..., None] * np.array([90, 70, 35])
            refl = np.clip(np.linspace(-1, 1, ww)[None, :] + np.linspace(-0.6, 0.6, hh)[:, None], 0, 1) ** 3
            g = g * (1 - refl[..., None] * 0.45) + refl[..., None] * np.array([205, 215, 226]) * 0.45
            self.a[r, c] = g
            if k == door and bays > 1:
                dx = (gx0 + gx1) / 2
                self.fill(dx - 0.03, y0 + 0.15, dx + 0.03, y1 - 0.12, frame, 2)
                self.fill(dx - 0.25, y0 + 1.0, dx - 0.2, y0 + 1.3, (200, 190, 160), 2)

    def text(self, x, y, s, size_m, col, kind="sans", anchor="mm", bg=None, pad=0.15):
        im = Image.fromarray(np.clip(self.a, 0, 255).astype(np.uint8))
        d = ImageDraw.Draw(im)
        f = font(kind, size_m * PPM)
        X, Y = self.px(x, y)
        if bg is not None:
            bb = d.textbbox((X, Y), s, font=f, anchor=anchor)
            p = pad * PPM
            d.rectangle([bb[0] - p, bb[1] - p, bb[2] + p, bb[3] + p], fill=tuple(bg))
        d.text((X, Y), s, font=f, fill=tuple(col), anchor=anchor)
        self.a = np.asarray(im, np.float32).copy()

    def draw(self, fn):
        im = Image.fromarray(np.clip(self.a, 0, 255).astype(np.uint8))
        fn(ImageDraw.Draw(im), self)
        self.a = np.asarray(im, np.float32).copy()

    def daisy(self, x, y, r):
        def f(d, e):
            X, Y = e.px(x, y); R = r * PPM
            for k in range(12):
                a = k * math.pi / 6
                cx, cy = X + math.cos(a) * R * 0.62, Y + math.sin(a) * R * 0.62
                d.ellipse([cx - R * 0.36, cy - R * 0.36, cx + R * 0.36, cy + R * 0.36], fill=(246, 246, 240))
            d.ellipse([X - R * 0.3, Y - R * 0.3, X + R * 0.3, Y + R * 0.3], fill=(244, 196, 40))
        self.draw(f)

    def floors(self, x0, x1, y0, y1, fh, win_w, n, frame, glass, wy0=0.9, wy1=2.6, lit_p=0.12, blinds_p=0.3):
        """y0~y1 층마다 창 n 개 (가운데 정렬)"""
        y = y0
        while y + fh <= y1 + 0.01:
            span = x1 - x0
            for k in range(n):
                cx = x0 + span * (k + 0.5) / n
                b = self.rs.rand()
                self.window(cx - win_w / 2, y + wy0, cx + win_w / 2, y + wy1, frame, glass, mull=2 if win_w > 1.6 else None,
                            lit=b < lit_p, blinds=self.rs.uniform(0.2, 0.6) if b > 1 - blinds_p else 0.0)
            y += fh


# ---------------- 건물별 앞면 (로드뷰 2026-07 참고) ----------------
def north(e):
    # N1 x -25~2: 높은 벽돌 건물, 1~2층 높이 핑크빛 통유리 매장 (세일 포스터), 위는 콘크리트 발코니 + 벽돌
    e.brick(-25, 0, 2, 36, (122, 58, 44))
    e.fill(-25, 0, 2, 0.3, (150, 150, 146), 4)
    e.storefront(-24, 1.5, 0.3, 8.0, frame=(36, 38, 42), interior=(200, 170, 176), bays=4, warm=True, door=1)
    for k in range(4):
        e.fill(-24 + k * 6.4 + 0.1, 3.9, -24 + k * 6.4 + 0.25, 4.3, (36, 38, 42), 2)
    e.fill(-24, 3.95, 1.5, 4.15, (36, 38, 42), 2)                                          # 1·2층 가로 틀
    e.fill(-12, 0.6, -5, 3.5, (60, 150, 200), 6)                                            # 포스터
    e.text(-8.5, 2.6, "2026 1st Half", 0.45, (250, 250, 250), "sans")
    e.text(-8.5, 1.9, "Best Sellers", 0.45, (250, 250, 250), "sans")
    e.text(-6.5, 1.1, "10%", 0.7, (230, 40, 60), "sans")
    for y in (8.0, 11.3, 14.6, 17.9, 21.2, 24.5, 27.8, 31.1):
        e.fill(-25, y, -14, y + 0.35, (204, 200, 192), 5)                                   # 콘크리트 발코니 띠
        e.window(-24, y + 0.6, -15, y + 2.8, (40, 40, 42), (88, 100, 112), mull=4, sill=False)
        e.window(-12, y + 0.8, -8, y + 2.7, (30, 30, 32), (80, 92, 104))
        e.window(-5, y + 0.8, -1, y + 2.7, (30, 30, 32), (80, 92, 104), blinds=0.4 if y > 20 else 0)
    # N2 x 2~18: MLB 성수 — 검은 벽돌 단층, 검은 천 차양, 지붕 위 큰 흰 광고판
    e.brick(2, 0, 18, 4.8, (52, 46, 44), mortar=(84, 80, 76))
    e.storefront(3.2, 16.8, 0.2, 3.2, frame=(18, 18, 20), interior=(140, 128, 112), bays=3, door=2)
    e.fill(2, 3.3, 18, 4.6, (28, 28, 30), 4)                                                # 차양 앞 드림
    e.text(10, 3.95, "MLB", 0.7, (235, 235, 232), "sans")
    e.fill(2, 4.8, 18, 5.2, (60, 60, 62), 3)
    e.fill(2.4, 5.2, 17.6, 10.0, (238, 238, 236), 4)                                        # 광고판
    e.fill(3.2, 5.2, 9.5, 10.0, (190, 160, 150), 10)                                        # 모델 사진 (흐릿한 덩어리)
    e.fill(4.4, 5.2, 8.3, 8.4, (40, 44, 70), 10)
    e.text(13.5, 8.6, "MLB", 1.4, (20, 20, 22), "sans")
    e.text(13.5, 7.3, "SEONGSU", 0.55, (20, 20, 22), "sans")
    e.fill(13.0, 5.8, 14.0, 6.8, (30, 30, 30), 2)                                           # QR
    # N3 x 18~30: 남색 팝업 (흰 데이지·우주인 그림), 위는 회색 유리 오피스
    e.fill(18, 9, 30, 36, (150, 156, 160), 6)
    e.floors(18, 30, 9, 33, 3.4, 2.4, 4, (60, 64, 70), (96, 116, 132), wy0=0.4, wy1=3.0, lit_p=0.05, blinds_p=0.2)
    e.fill(18, 0, 30, 9, (46, 58, 92), 6)
    e.storefront(19.5, 28.5, 0.2, 3.2, frame=(28, 30, 40), interior=(150, 140, 130), bays=2, door=0)
    for (x, y, r) in ((19.5, 7.5, 0.6), (22.0, 8.2, 0.45), (26.5, 7.2, 0.7), (28.8, 5.2, 0.5), (20.6, 5.0, 0.4)):
        e.daisy(x, y, r)
    e.draw(lambda d, el: (d.ellipse([*el.px(23.4, 6.9), *el.px(25.0, 5.4)], fill=(236, 236, 240)),          # 우주인 그림
                          d.ellipse([*el.px(23.7, 6.6), *el.px(24.7, 5.7)], fill=(60, 80, 120)),
                          d.rectangle([*el.px(23.6, 5.5), *el.px(24.8, 3.6)], fill=(230, 230, 236))))
    # N4 x 30~46: THE FIRST FAN — 남색 박공 집 모양 앞면, 흰 데이지, 주황 캐릭터, 줄 세운 차단봉
    e.fill(30, 12, 46, 20, (58, 62, 70), 6)
    e.fill(30, 0, 46, 12, (40, 46, 70), 6)
    def gable(d, el):
        d.polygon([el.px(31, 9.5), el.px(38, 13.5), el.px(45, 9.5)], fill=(40, 46, 70), outline=(26, 30, 44))
        d.line([el.px(30.6, 9.4), el.px(38, 13.8), el.px(45.4, 9.4)], fill=(22, 24, 32), width=int(0.25 * PPM))
    e.draw(gable)
    for k in range(5):                                                                     # 세로 판자 줄
        e.fill(30.5 + k * 3.2, 3.4, 30.6 + k * 3.2, 9.4, (32, 36, 54), 2)
    e.text(38, 9.0, "THE FIRST FAN", 0.62, (240, 240, 236), "sans")
    e.window(33, 5.0, 35.2, 7.6, (240, 240, 236), (60, 70, 90), mull=2)
    e.window(40.8, 5.0, 43.0, 7.6, (240, 240, 236), (60, 70, 90), mull=2)
    e.draw(lambda d, el: (d.ellipse([*el.px(37.0, 8.2), *el.px(39.4, 6.0)], fill=(232, 120, 40)),
                          d.ellipse([*el.px(36.6, 8.6), *el.px(37.4, 7.6)], fill=(232, 120, 40)),
                          d.ellipse([*el.px(39.0, 8.6), *el.px(39.8, 7.6)], fill=(232, 120, 40)),
                          d.rectangle([*el.px(37.4, 6.2), *el.px(39.0, 4.2)], fill=(232, 120, 40)),
                          d.ellipse([*el.px(37.6, 7.6), *el.px(37.9, 7.3)], fill=(20, 20, 20)),
                          d.ellipse([*el.px(38.5, 7.6), *el.px(38.8, 7.3)], fill=(20, 20, 20))))
    for (x, y, r) in ((31.4, 6.2, 0.45), (34.0, 3.9, 0.4), (36.0, 8.3, 0.3), (42.0, 3.9, 0.45), (44.6, 6.6, 0.5), (40.0, 8.4, 0.3)):
        e.daisy(x, y, r)
    e.storefront(32.5, 43.5, 0.15, 3.0, frame=(20, 22, 30), interior=(120, 112, 104), bays=3, door=1)
    # N5 x 46~58: The Barnnet — 흰 미장 1층, 검은 세리프 글자, 초록 셔터, 붉은 벽돌 위층, 창 화분
    e.brick(46, 4.6, 58, 18, (150, 64, 46))
    e.fill(46, 0, 58, 4.6, (232, 228, 218), 5)
    e.fill(46, 4.4, 58, 4.6, (210, 206, 196), 3)
    e.text(52, 3.6, "The Barnnet", 0.62, (20, 20, 22), "serifb")
    e.fill(48.0, 0.25, 51.6, 2.9, (110, 140, 128), 4)                                       # 초록 셔터
    for k in range(18):
        e.fill(48.0, 0.25 + k * 0.148, 51.6, 0.27 + k * 0.148, (86, 112, 102), 1)
    e.storefront(53.0, 57.0, 0.25, 2.9, frame=(30, 30, 30), interior=(170, 150, 120), bays=2, door=1)
    for y in (5.6, 9.0, 12.4):
        e.window(47.5, y, 50.5, y + 2.3, (240, 240, 236), (78, 92, 104), mull=2)
        e.window(53.0, y, 56.5, y + 2.3, (240, 240, 236), (78, 92, 104), mull=2)
        e.fill(47.3, y - 0.45, 50.7, y - 0.05, (120, 86, 60), 6)                            # 창 화분
        e.fill(47.4, y - 0.05, 50.6, y + 0.25, (70, 120, 50), 18)
    # N6 x 58~66: 디올 골목 입구 (벽 없음)
    # N7 x 66~80: 흰 건물, 빨간 차양 카페, 위층 흰 벽 창
    e.fill(66, 0, 80, 16, (226, 224, 218), 5)
    e.storefront(67, 79, 0.2, 3.3, frame=(36, 36, 38), interior=(190, 150, 110), bays=3, door=0)
    e.draw(lambda d, el: d.polygon([el.px(66.6, 3.9), el.px(79.4, 3.9), el.px(79.4, 3.3), el.px(66.6, 3.3)], fill=(180, 40, 36)))
    for k in range(13):
        if k % 2 == 0:
            e.fill(66.6 + k, 3.3, 66.6 + k + 1, 3.9, (236, 232, 222), 2)
    e.text(73, 4.45, "BAKERY & COFFEE", 0.42, (60, 60, 62), "sans")
    e.floors(66, 80, 5.0, 15.5, 3.4, 2.0, 4, (60, 62, 66), (84, 98, 112))
    # N8 x 80~100: 붉은 벽돌 위층(큰 창) + 노출 콘크리트 틀 1층 통유리 가게 (선반·소품)
    e.brick(80, 4.6, 100, 16, (150, 60, 44))
    e.fill(80, 0, 100, 4.6, (150, 146, 138), 14, 3)
    for k in range(4):
        e.fill(80 + k * 5, 0, 80.6 + k * 5, 4.6, (128, 124, 118), 10, 3)
    e.fill(80, 4.0, 100, 4.6, (128, 124, 118), 10, 3)
    for k in range(4):
        e.storefront(80.6 + k * 5, 85 + k * 5, 0.3, 3.9, frame=(40, 42, 44), interior=(176, 168, 150), bays=1)
    e.text(87.5, 3.4, "KINFOLK SELECT", 0.3, (240, 240, 236), "sans")
    for y in (5.4, 8.8, 12.2):
        e.window(81.5, y, 88.5, y + 2.6, (46, 46, 48), (100, 124, 140), mull=3)
        e.window(91.5, y, 98.5, y + 2.6, (46, 46, 48), (100, 124, 140), mull=3, lit=y > 10)
    # N9 x 100~115: 흰·회색 상가, 빨간 차양
    e.fill(100, 0, 115, 14, (214, 212, 206), 5)
    e.storefront(101, 114, 0.2, 3.3, frame=(40, 40, 42), interior=(170, 140, 120), bays=3, door=1)
    e.fill(100.6, 3.4, 114.4, 3.9, (190, 36, 40), 3)
    e.floors(100, 115, 4.6, 13.5, 3.2, 1.8, 4, (70, 70, 72), (88, 100, 114))


def south(e):
    # S1 x -25~-2: 회색 콘크리트 세로 핀 큰 건물 (1층 어두운 유리)
    e.fill(-25, 0, -2, 12, (128, 128, 126), 8, 4)
    for k in range(12):
        x = -24.5 + k * 1.9
        e.fill(x, 0.0, x + 0.5, 12, (150, 150, 148), 6, 3)
        e.fill(x + 0.5, 0.0, x + 0.62, 12, (96, 96, 96), 3)
    e.storefront(-21, -15, 0.2, 3.4, frame=(30, 30, 32), interior=(80, 80, 84), bays=2, warm=False)
    # S2 x -2~8: 검은 칠 건물, 유리 입구
    e.fill(-2, 0, 8, 11, (38, 38, 40), 5)
    e.storefront(0.5, 5.5, 0.2, 3.4, frame=(20, 20, 22), interior=(150, 140, 126), bays=2, door=1)
    e.floors(-2, 8, 4.4, 10.5, 3.0, 2.2, 2, (24, 24, 26), (64, 74, 84), lit_p=0.0, blinds_p=0.0)
    # S3 x 8~18: 밝은 회색 미장 4층, 가게
    e.fill(8, 0, 18, 14, (198, 196, 190), 5)
    e.storefront(8.6, 17.4, 0.2, 3.3, frame=(44, 44, 46), interior=(180, 160, 130), bays=2)
    e.text(13, 3.75, "빈티지 셀렉트샵", 0.42, (40, 40, 44), "kr")
    e.floors(8, 18, 4.4, 13.5, 3.0, 1.8, 3, (90, 90, 92), (86, 100, 114))
    # S4 x 18~30: 흰 건물, 꼭대기 파란 천막, 1층 가게·입간판
    e.fill(18, 0, 30, 30, (226, 226, 222), 5)
    e.fill(18, 24, 30, 30, (40, 80, 170), 10)
    e.storefront(18.6, 29.4, 0.2, 3.3, frame=(36, 36, 38), interior=(196, 176, 150), bays=3, door=0)
    e.text(24, 3.75, "POP-UP STORE", 0.4, (230, 60, 50), "sans")
    e.floors(18, 30, 4.4, 23.5, 3.2, 1.6, 4, (120, 120, 122), (92, 104, 118))
    # S5 x 30~46: 거친 회색 돌판 (큰 판 이음매) + 신발 가게 통유리 (노란 바닥)
    e.fill(30, 0, 46, 28, (132, 132, 128), 18, 3)
    for k in range(int(28 / 1.6)):
        e.fill(30, k * 1.6, 46, k * 1.6 + 0.06, (98, 98, 96), 3)
    for k in range(int(16 / 3.2)):
        off = (k % 2) * 1.6
        for j in range(int(28 / 1.6)):
            xx = 30 + k * 3.2 + (off if j % 2 else 0)
            e.fill(xx, j * 1.6, xx + 0.06, (j + 1) * 1.6, (98, 98, 96), 3)
    e.storefront(31, 45, 0.3, 4.0, frame=(60, 60, 60), interior=(206, 186, 90), bays=3, door=1)
    e.fill(31, 0.3, 45, 0.9, (236, 200, 40), 8)
    e.floors(30, 46, 5.0, 27.0, 3.3, 2.6, 3, (58, 58, 60), (70, 84, 96), lit_p=0.08)
    # S6 x 46~54: 옆길 (벽 없음)
    # S7 x 54~70: 베이지·회색 상가, 꼭대기 층 초록 안전망 (공사), 1층 옷가게
    e.fill(54, 0, 70, 10.5, (176, 170, 160), 6)
    e.fill(54, 7.2, 70, 10.5, (86, 150, 110), 10)
    for k in range(17):
        e.fill(54 + k, 7.2, 54.06 + k, 10.5, (60, 110, 80), 2)
    e.storefront(55, 69, 0.2, 3.4, frame=(70, 70, 72), interior=(200, 196, 190), bays=4, door=2)
    e.floors(54, 70, 4.2, 6.9, 2.8, 2.2, 5, (90, 88, 84), (88, 98, 108))
    # S8 x 70~80: 옆길
    # S9 x 80~102: 짙은 적갈색 벽돌 4층 모퉁이 건물, 작은 가게 간판, 실외기
    e.brick(80, 0, 102, 13, (104, 46, 40), mortar=(120, 104, 94))
    e.storefront(81, 90, 0.2, 3.0, frame=(30, 30, 30), interior=(170, 140, 110), bays=2)
    e.fill(80.6, 3.1, 90.4, 3.8, (232, 228, 220), 3)
    e.text(85.5, 3.45, "SWEET & DELICIOUS", 0.36, (60, 30, 30), "sans")
    e.storefront(92, 101, 0.2, 3.0, frame=(30, 30, 30), interior=(150, 140, 126), bays=2)
    for y in (4.4, 7.4, 10.4):
        for k in range(5):
            e.window(81.5 + k * 4.2, y, 83.5 + k * 4.2, y + 2.0, (210, 206, 196), (90, 104, 118), mull=2)
        e.fill(98.2, y + 0.1, 99.2, y + 0.8, (220, 216, 206), 4)                            # 실외기
    # S10 x 102~115: 높은 유리·콘크리트 건물
    e.fill(102, 0, 115, 34, (150, 158, 164), 5)
    for k in range(int(34 / 3.4)):
        e.fill(102, k * 3.4 + 3.0, 115, k * 3.4 + 3.4, (190, 192, 190), 3)
        if k > 0:
            e.window(102.3, k * 3.4 + 0.2, 114.7, k * 3.4 + 2.9, (70, 74, 80), (96, 120, 140), mull=8, sill=False, lit=k % 4 == 1)
    e.storefront(102.6, 114.4, 0.2, 3.3, frame=(60, 64, 70), interior=(180, 170, 160), bays=4, door=1)


def main():
    os.makedirs(OUT, exist_ok=True)
    mats = {}
    retex_only = "--retex-only" in sys.argv     # 사진 투영 뒤: 그림은 그대로 두고 OBJ 만 다시
    for side, fn in (("north", north), ("south", south)):
        if retex_only:
            for k in range(int(math.ceil((X1 - X0) / CHUNK))):
                xa, xb = X0 + k * CHUNK, min(X1, X0 + (k + 1) * CHUNK)
                mats["front_%s_%d" % (side, k)] = (side, xa, xb)
            continue
        e = Elev(flip=(side == "south"))
        fn(e)
        img = Image.fromarray(np.clip(e.a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.4))
        n = int(math.ceil((X1 - X0) / CHUNK))
        for k in range(n):
            xa, xb = X0 + k * CHUNK, min(X1, X0 + (k + 1) * CHUNK)
            pa, pb = sorted([e.px(xa, 0)[0], e.px(xb, 0)[0]])
            name = "front_%s_%d" % (side, k)
            img.crop((pa, 0, pb, e.h)).save(os.path.join(OUT, name + ".png"))
            mats[name] = (side, xa, xb)
    # 사진 투영(seongsu_photofront.py)이 남긴 덮임 그림 (있으면)
    covers = {}
    for name in mats:
        cp = os.path.join(OUT, name + "_cover.png")
        if os.path.exists(cp) and "--retex-only" in sys.argv:
            covers[name] = np.asarray(Image.open(cp))
    # OBJ: 길을 향한 벽 삼각형 → 입면 재질·UV
    src = os.path.join(RAW, "vworld", "vworld_r.obj")
    lines = open(src).read().split("\n")
    V = [tuple(map(float, l.split()[1:4])) for l in lines if l.startswith("v ")]
    nvt = sum(1 for l in lines if l.startswith("vt "))
    extra, body, changed = [], [], 0
    grp, cur = None, None
    for l in lines:
        if l.startswith("g "):
            grp = l
        if l.startswith("usemtl"):
            cur = l
        if l.startswith("f "):
            idx = [tuple(int(x) for x in t.split("/")) for t in l.split()[1:]]
            p = [np.array(V[i[0] - 1]) for i in idx]
            nr = np.cross(p[1] - p[0], p[2] - p[0]); ln = np.linalg.norm(nr)
            c = sum(p) / 3
            hit = None
            if ln > 1e-9 and X0 <= c[0] <= X1 and c[1] < H:
                nz = nr[2] / ln
                for side, (sg, za, zb) in SIDES.items():
                    if nz * sg > 0.8 and za <= c[2] <= zb:
                        hit = side
            if hit:
                k = min(int((c[0] - X0) // CHUNK), int(math.ceil((X1 - X0) / CHUNK)) - 1)
                name = "front_%s_%d" % (hit, k)
                _, xa, xb = mats[name]
                cov = covers.get(name)
                if cov is not None:          # 사진이 덮지 않은 삼각형은 브이월드 원래 사진 그대로
                    u_ = (c[0] - xa) / (xb - xa)
                    if hit == "south":
                        u_ = 1.0 - u_
                    px_ = min(cov.shape[1] - 1, max(0, int(u_ * cov.shape[1])))
                    py_ = min(cov.shape[0] - 1, max(0, int((1.0 - c[1] / H) * cov.shape[0])))
                    if cov[py_, px_] < 128:
                        hit = None
            if hit:
                ts = []
                for q in p:
                    u = (q[0] - xa) / (xb - xa)
                    if hit == "south":
                        u = 1.0 - u
                    extra.append((u, q[1] / H)); ts.append(nvt + len(extra))
                body.append(grp); body.append("usemtl " + name)
                body.append("f %d/%d %d/%d %d/%d" % (idx[0][0], ts[0], idx[1][0], ts[1], idx[2][0], ts[2]))
                if cur:
                    body.append(cur)
                changed += 1
                continue
        if not (l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib")):
            body.append(l)
    head = ["mtllib vworld_rf.mtl"] + [l for l in lines if l.startswith("v ") or l.startswith("vt ")] + ["vt %.6f %.6f" % t for t in extra]
    open(os.path.join(RAW, "vworld", "vworld_rf.obj"), "w").write("\n".join(head + body) + "\n")
    mtl = open(os.path.join(RAW, "vworld", "vworld_r.mtl")).read()
    for name in mats:
        mtl += "newmtl %s\nmap_Kd ../front/%s.png\n" % (name, name)
    open(os.path.join(RAW, "vworld", "vworld_rf.mtl"), "w").write(mtl)
    print("street faces retextured", changed, "textures", len(mats))


if __name__ == "__main__":
    main()
