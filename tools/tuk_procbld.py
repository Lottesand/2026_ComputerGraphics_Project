"""24번 방 한국공학대학교: 실측으로 건물을 다시 짓는다 (브이월드 상자 대신). 첫 시험: 공학관 A동.

실행: python tools/tuk_procbld.py   (→ raw/procbld/procbld.obj + .mtl + 재질 그림) → tuk_interiors.py (그 건물 브이월드 삼각형을 뺀다) → bake
치수 (사진 실측, tools/tuk_facades.py brick2 와 같다): 1층 4.4m (넓은 창 2.4 x 1.85m, 4.8m 마다), 위층 3.8m (좁은 창 0.85 x 1.9m, 2.4m 마다,
     창 아래 흰 실외기 덮개), 층마다 돌 띠, 지붕 난간. 창은 벽에서 REVEAL 만큼 들어가고 안쪽 면(창틀·유리 사진)이 있다
외곽선·높이: 브이월드 지붕 (꺾인 모양, 옥탑 포함). OSM 은 그 건물 근처를 찾고 축을 잡는 데만
재질 (모두 사진에서 자름): 벽돌 = C-D 사이 VR 근거리 (약 170px/m, 벽 전체에 같은 좌표로 깔아 이음매 없이),
     창 = 같은 사진의 빨간 창틀·청록 커튼 창 (1층은 통째, 위층은 한 칸)
"""
import json, math, os, sys
import numpy as np
from PIL import Image, ImageOps, ImageFilter

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP
import tuk_vr_pose as TP
import tuk_interiors as TI

RAW = CFG.RAW
OUT = os.path.join(RAW, "procbld")
OFF = VP.OFF
BLDS = [dict(osm=n, style="brick") for n in ("공학관A동", "공학관B동", "공학관C동", "공학관D동")] +        [dict(osm="공학관E동", style="curtain", extras="e_west"), dict(osm="행정동", style="admin"), dict(osm="종합교육관", style="jonghap"), dict(osm="공학관G동", style="geng"), dict(osm="체육관", style="gymn"), dict(osm="공학관P동", style="engp"), dict(osm="창업보육센터", style="incub"), dict(osm="산학융합본부", style="sanhak"), dict(osm="시흥비즈니스센터", style="biz"), dict(osm="주차 데크", style="deck"), dict(osm="제1기숙사", style="dorm1"), dict(osm="제2기숙사 (TIP)", style="dorm2")]       # 벽돌 공학관 넷 (tuk_facades brick2) + E동 커튼월 (덧붙임은 함수 이름)
G_H, F_H = 4.4, 3.8
G_P, G_W, G_Y0, G_Y1 = 4.8, 2.4, 1.2, 3.05          # 1층 창: 간격, 폭, 아래·위 높이
U_P, U_W, U_Y0, U_Y1 = 2.4, 0.85, 0.96, 2.86        # 위층 창 (층 바닥 기준)
REVEAL = 0.22
BRICK_U, BRICK_V = 900 / 170.0, 190 / 170.0          # 벽돌 그림 한 장의 실제 크기 (m)


def flatten_grid(img, box, step=8):
    """VR 을 편 입면에서 가로 창살이 휘어 기운다 (오른쪽으로 갈수록 12~20px 내려감, 자리마다 다름).
    왼쪽 끝 띠에서 가로 창살(밝은 줄)을 찾아 오른쪽으로 따라가며 줄마다 높이를 재고, 그 줄들이 왼쪽 높이에 곧게 놓이게 세로로 펴서 자른다"""
    x0, y0, x1, y1 = box
    L = img.mean(2)
    xs = np.arange(x0, x1, step)
    ref = L[y0 - 30:y1 + 30, x0:x0 + 24].mean(1)
    seeds = [y0 - 30 + i for i in range(3, len(ref) - 3) if ref[i] == ref[i - 3:i + 4].max() and ref[i] > ref.mean() + 6]
    lines = []
    for sy in seeds:
        ys, y = [], sy
        for x in xs:
            p = L[y - 5:y + 6, x:x + step].mean(1)
            y = y - 5 + int(np.argmax(p)); ys.append(y)
        ys = np.array(ys, float)
        c = np.polyfit(xs, ys, 2); fit = np.polyval(c, xs)       # 창살은 매끈하게 휜다: 이웃 줄로 튄 자리는 버리고 2차식으로
        if np.abs(ys - fit).mean() < 1.5:
            lines.append(fit)
    lines.sort(key=lambda l: l[0])
    lines = [l for i, l in enumerate(lines) if i == 0 or l[0] - lines[i - 1][0] > 4]     # 같은 줄을 두 번 잡은 것
    out = np.zeros((y1 - y0, x1 - x0, 3), np.float32)
    for j, x in enumerate(range(x0, x1)):
        k = min(j // step, len(xs) - 1)
        src = np.array([l[k] for l in lines]); dst = np.array([l[0] for l in lines])
        yy = np.arange(y0, y1) + np.interp(np.arange(y0, y1), dst, src - dst)    # 곧은 높이 → 사진 높이 (맨 위·아래 줄 밖은 그 줄만큼 밀기)
        i0 = np.clip(np.floor(yy).astype(int), 0, img.shape[0] - 2); f = (yy - i0)[:, None]
        out[:, j] = img[i0, x] * (1 - f) + img[i0 + 1, x] * f
    return out


def box_blur(x, r, k=3):
    """가장자리 늘림 + 누적합 상자 흐림을 k 번 (가우스 비슷, 가로는 이어 붙는 그림이라 돌려 감음)"""
    for _ in range(k):
        for ax in (0, 1):
            p = np.concatenate([np.take(x, [0] * r, ax), x, np.take(x, [-1] * r, ax)], ax) if ax == 0 else np.concatenate([x[:, -r:], x, x[:, :r]], 1)
            c = np.cumsum(p, ax, dtype=np.float64)
            c = np.concatenate([np.zeros_like(np.take(c, [0], ax)), c], ax)
            n = x.shape[ax]
            x = ((np.take(c, range(2 * r + 1, 2 * r + 1 + n), ax) - np.take(c, range(0, n), ax)) / (2 * r + 1)).astype(np.float32)
    return x


def clean_side(a):
    """G동 나무 판 사진의 얼룩(빗물 자국·밝은 반점)을 지운다: 갈색 판만 골라 크게 흐린 밝기로 나눠 고르게, 판 줄무늬는 남긴다 (창·회색 턱은 그대로)"""
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    wood = ((r > g + 18) & (r > b + 30)).astype(np.float32)
    wood = box_blur(wood, 2, 1) > 0.99                                    # 창 가장자리는 빼고
    w = wood.astype(np.float32)[..., None]
    low = box_blur(a * w, 12) / np.maximum(box_blur(w, 12), 1e-3)
    mean = (a * w).reshape(-1, 3).sum(0) / w.sum()
    fl = a * mean / np.maximum(low, 1.0)
    fl = mean + (fl - mean) * 0.8
    return fl * w + a * (1 - w)


GYM = dict(A=38.3, CREST=15.6, R=47.8, FAS=0.9)       # 체육관 폭, 지붕 꼭대기, 지붕 곡선 반지름, 지붕 앞 테두리 두께 (정면 드론 사진을 편 그림에서 잼)


def gym_yr(a):
    """체육관 지붕 겉면 높이 (a = 서쪽 벽에서 동쪽으로 m)"""
    return GYM["CREST"] - GYM["R"] + math.sqrt(max(GYM["R"] ** 2 - (a - GYM["A"] / 2) ** 2, 0.0))


def gym_front():
    """체육관 남쪽 끝벽 그림: 드론 사진 webphotos/gym.jpg 의 정면을 벽 네 귀퉁이(땅 두 점, 지붕 테두리 밑 두 점)로 원근 펴기 (40px/m, 0~16m).
    파란 유리 차양이 벽에 비친 자리(3D 현관이 선다)는 바로 옆 깨끗한 골판 기둥(같은 줄)으로 메우고, 차양에 가린 오른쪽 둘째 창은 맨 오른쪽 창으로 채운다"""
    im = Image.open(os.path.join(RAW, "webphotos", "gym.jpg")).convert("RGB"); s_ = im.size[0] / 2212
    A, hc = GYM["A"], gym_yr(0.0) - GYM["FAS"]
    src = [(0, 0), (A, 0), (A, hc), (0, hc)]
    dst = [(765 * s_, 1300 * s_), (1822 * s_, 1030 * s_), (1958 * s_, 742 * s_), (505 * s_, 1000 * s_)]   # 사진(2212 폭 기준)에서 짚은 벽 귀퉁이
    M = []
    for (x, y), (u, v) in zip(src, dst):
        M += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
    Hm = np.linalg.svd(np.array(M, float))[2][-1].reshape(3, 3)
    PPM, TOP = 40, 16.0
    W, Ht = int(A * PPM), int(TOP * PPM)
    ga, gy = np.meshgrid((np.arange(W) + 0.5) / PPM, TOP - (np.arange(Ht) + 0.5) / PPM)
    q = np.stack([ga, gy, np.ones_like(ga)], -1) @ Hm.T
    ph = np.asarray(im, np.float32)
    u = np.clip(q[..., 0] / q[..., 2], 0, ph.shape[1] - 2); v = np.clip(q[..., 1] / q[..., 2], 0, ph.shape[0] - 2)
    u0, v0 = u.astype(int), v.astype(int); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
    out = (ph[v0, u0] * (1 - fu) + ph[v0, u0 + 1] * fu) * (1 - fv) + (ph[v0 + 1, u0] * (1 - fu) + ph[v0 + 1, u0 + 1] * fu) * fv
    yp = lambda y: int((TOP - y) * PPM)
    r0, r1 = yp(5.5), Ht                                  # 메울 줄: 땅 ~ 5.5m
    srcx = list(range(512, 550)); srcx = srcx + srcx[::-1]   # 문 왼쪽 깨끗한 골판 기둥 (오가며 써서 이음매 없이)
    for i, x in enumerate(range(int(14.05 * PPM), int(30.0 * PPM))):
        out[r0:r1, x] = out[r0:r1, srcx[i % len(srcx)]]
    wr = slice(yp(5.3), yp(1.45))                         # 1층 창 줄 (틀 포함)
    w4 = Image.fromarray(np.clip(out[wr, 1255:1395], 0, 255).astype(np.uint8))      # 맨 오른쪽 창
    out[wr, 1065:1228] = np.asarray(w4.resize((1228 - 1065, w4.size[1]), Image.LANCZOS), np.float32)
    # 사진 아래 왼쪽 나무·오른쪽 끝 생울타리가 벽에 찍혀 있다 → 같은 줄의 깨끗한 골판으로 덮음 (그림 폭 1532 기준 x, 높이 640 기준 y)
    fx = lambda x: int(x / 1532 * W); fy = lambda y: int(y / 640 * Ht)
    for (x0, x1, y0, y1, sx) in ((30, 152, 470, 640, 560), (150, 180, 588, 640, 600), (1480, 1532, 380, 640, 1415)):
        out[fy(y0):fy(y1), fx(x0):fx(x1)] = out[fy(y0):fy(y1), fx(sx):fx(sx) + fx(x1) - fx(x0)]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def textures():
    os.makedirs(OUT, exist_ok=True)
    vr = Image.open(os.path.join(VP.VR, "KPU_cd_e", "r.jpg")).convert("RGB")
    b = vr.crop((560, 40 + 245, 1460, 40 + 435))                       # 발코니 아래 깨끗한 벽돌 (900 x 190)
    tile = Image.new("RGB", (900, 380)); tile.paste(b, (0, 0)); tile.paste(ImageOps.flip(b), (0, 190))   # 위아래 거울로 이음매 없이
    # 색을 공학관 벽돌 드론 사진(tuk_facades brick2) 의 벽돌 평균에 맞춘다 (이 VR 사진은 밝게 찍혀 분홍빛이 돈다)
    import glob
    ref = sorted(glob.glob(os.path.join(RAW, "facade", "fac_brick2_*.jpg")))
    a = np.asarray(tile, np.float32)
    if ref:
        r_ = np.asarray(Image.open(ref[0]).convert("RGB"), np.float32).reshape(-1, 3)
        r_ = r_[(r_[:, 0] > r_[:, 1] + 25) & (r_[:, 0] > r_[:, 2] + 25)]
        a = a * (r_.mean(0) / a.reshape(-1, 3).mean(0))
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pb_brick.jpg"), quality=92)
    w = vr.crop((0, 560, 420, 1205))
    w.crop((20, 175, 370, 445)).save(os.path.join(OUT, "pb_win_g.jpg"), quality=92)       # 1층 넓은 창 (창틀·커튼)
    w.crop((45, 175, 225, 380)).save(os.path.join(OUT, "pb_win_u.jpg"), quality=92)       # 창 한 칸 → 위층 좁은 창
    for n, c in (("pb_white", (236, 236, 232)), ("pb_stone", (196, 188, 176)), ("pb_sill", (150, 205, 222)), ("pb_roof", (150, 150, 146))):
        Image.new("RGB", (8, 8), c).save(os.path.join(OUT, n + ".jpg"))
    # 공학관 E동 (커튼월): 정면 입면(tuk_elevations, 80px/m) 에서. 서쪽 끝 세로 날개 없는 유리 칸 = 유리 그림, 벽돌 색은 그 자리 평균
    el = Image.open(os.path.join(RAW, "facade", "elev_eng_e_s.jpg")).convert("RGB")
    g = flatten_grid(np.asarray(el, np.float32), (596, 268, 1041, 648))   # 한 층 (환기창 줄 하나): 창살 격자, 아래 나무는 빼고. 창살 줄을 곧게
    g = (g * 0.75 + g.mean(2, keepdims=True) * 0.25) * 0.9              # 입면 사진은 늘이며 채도가 올랐다: 정면 VR 처럼 차분하게
    Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pe_glass.jpg"), quality=92)
    eg = Image.open(os.path.join(VP.VR, "KPU_eg_e", "f.jpg")).convert("RGB")
    eg.crop((1433, 436, 1569, 481)).save(os.path.join(OUT, "pe_conc.jpg"), quality=92)       # E동 서쪽 계단 핵 노출 콘크리트 판 (나무 없는 왼쪽 위 판 3 x 1)
    Image.new("RGB", (8, 8), (38, 96, 196)).save(os.path.join(OUT, "pe_blue.jpg"))            # 바깥 계단 파란 난간
    Image.new("RGB", (8, 8), (178, 172, 164)).save(os.path.join(OUT, "pe_step.jpg"))          # 단·계단 화강석
    for n, box in (("pe_base", (2894, 1813, 3180, 2003)), ("pe_par", (1908, 159, 2703, 207))):
        c = np.asarray(el.crop(box), np.float32).reshape(-1, 3).mean(0)
        Image.fromarray(np.clip(a * (c / a.reshape(-1, 3).mean(0)), 0, 255).astype(np.uint8)).save(os.path.join(OUT, n + ".jpg"), quality=92)
    # 행정동: 정면 입면(tuk_elevations admin_s) 오른쪽 굽은 유리띠의 왼쪽 깨끗한 세 칸 (위 짧은 줄, 가운데 긴 줄, 아래 짧은 줄)
    # 굽은 면이라 가로 창살이 오른쪽으로 갈수록 내려간다: 창살 네 줄(위 끝·두 칸막이·아래 끝)을 x 마다 재어 맞춘 2차식으로 수평으로 펴고,
    # 좌우는 세로 창살 한가운데(2301, 3010)에서 잘라 이어 붙여도 창살이 한 줄로 맞게
    el_a = np.asarray(Image.open(os.path.join(RAW, "facade", "elev_admin_s.jpg")).convert("RGB"), np.float32)
    xs_ = np.array([2300, 2450, 2650, 2850, 3050])
    lines_ = [([113, 115, 122, 125, 128], 0), ([213, 215, 221, 229, 241], 100), ([513, 514, 517, 523, 530], 400), ([612, 613, 617, 621, 627], 500)]
    fits = [(np.polyfit(xs_, ys_, 2), ty) for ys_, ty in lines_]
    ag = np.zeros((500, 3010 - 2301, 3), np.float32)
    for i, x in enumerate(range(2301, 3010)):
        src = np.array([np.polyval(f_, x) for f_, _ in fits]); dst = np.array([ty for _, ty in fits], float)
        ys_ = np.interp(np.arange(500), dst, src)
        y0 = np.floor(ys_).astype(int); w_ = (ys_ - y0)[:, None]
        ag[:, i] = el_a[y0, x] * (1 - w_) + el_a[y0 + 1, x] * w_
    assert abs(np.polyval(fits[1][0], 3000) - 237) < 6          # 칸막이 줄이 잰 자리를 지나는지
    # 세 칸을 그대로 되풀이하면 셋째 칸의 국기 반사가 줄지어 보인다: 반사 없는 첫째·둘째 칸(세로 창살 0~228, 228~475)을 평균한 한 칸만 쓴다
    p2 = np.asarray(Image.fromarray(ag[:, 228:475].astype(np.uint8)).resize((228, 500), Image.LANCZOS), np.float32)
    ag = (ag[:, :228] + p2) / 2
    ag = (ag * 0.6 + ag.mean(2, keepdims=True) * 0.4) * 0.82                # 입면 사진은 채도가 높다: 드론 사진처럼 차분한 청록으로
    Image.fromarray(np.clip(ag, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pa_glass.jpg"), quality=92)
    Image.new("RGB", (8, 8), (236, 92, 44)).save(os.path.join(OUT, "pa_rail.jpg"))             # 옥상 주황 난간
    # 종합교육관: 짙은 보랏빛 벽돌 = 입면 정문 오른쪽 기둥의 벽돌 평균으로 물들인 벽돌, 정문 안 어둠, 흰 시계판
    jc = np.asarray(Image.open(os.path.join(RAW, "facade", "elev_jg_s.jpg")).convert("RGB").crop((2826, 1912, 3075, 2327)), np.float32).reshape(-1, 3).mean(0)
    jb = a * (jc / a.reshape(-1, 3).mean(0))
    jb = (jb * 0.75 + jb.mean(2, keepdims=True) * 0.25) * 0.88               # 입면 사진은 채도가 높다: 학교 사진처럼 차분한 고동빛으로
    Image.fromarray(np.clip(jb, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pj_brick.jpg"), quality=92)
    jel = Image.open(os.path.join(RAW, "facade", "elev_jg_s.jpg")).convert("RGB")
    for n, box in (("pj_win_w", (1032, 1677, 1200, 1875)), ("pj_win_s", (2909, 536, 2958, 743))):   # 넓은 창 (위 큰 유리 둘 + 아래 작은 칸 넷), 좁은 창
        w_ = np.asarray(jel.crop(box), np.float32)
        Image.fromarray(np.clip((w_ * 0.75 + w_.mean(2, keepdims=True) * 0.25) * 0.92, 0, 255).astype(np.uint8)).save(os.path.join(OUT, n + ".jpg"), quality=92)
    Image.new("RGB", (8, 8), (34, 36, 40)).save(os.path.join(OUT, "pj_dark.jpg"))
    from PIL import ImageDraw
    ck = Image.new("RGB", (256, 256), (240, 240, 236)); d = ImageDraw.Draw(ck)
    d.ellipse((28, 28, 228, 228), outline=(40, 40, 48), width=5)
    for i in range(12):
        an = math.radians(i * 30)
        d.line((128 + 82 * math.sin(an), 128 - 82 * math.cos(an), 128 + 96 * math.sin(an), 128 - 96 * math.cos(an)), fill=(40, 40, 48), width=6)
    d.line((128, 128, 128 - 50 * math.sin(math.radians(60)), 128 - 50 * math.cos(math.radians(60))), fill=(30, 40, 90), width=8)    # 10시 10분
    d.line((128, 128, 128 + 78 * math.sin(math.radians(60)), 128 - 78 * math.cos(math.radians(60))), fill=(30, 40, 90), width=5)
    ck.save(os.path.join(OUT, "pj_clock.jpg"), quality=92)
    # 공학관 G동: 맨 위층 짙은 갈색 나무 판 + 짝 창 (r_g 드론 사진을 편 fac_eng_g_18 의 한 띠 = 창 세 칸), 벽돌 층 창도 같은 짝 창
    gs = Image.open(os.path.join(RAW, "facade", "fac_eng_g_18.jpg")).convert("RGB")
    # 사진 띠가 기울어 있다 (창 위 끝이 오른쪽으로 갈수록 0.0168 px/px 올라감): 세로로 밀어 수평으로 펴고 자른다
    ga = np.asarray(gs, np.float32)
    ys = np.arange(10, 272)[:, None] - 0.0168 * (np.arange(900)[None, :] - 450)
    y0 = np.floor(ys).astype(int); fw = (ys - y0)[..., None]
    band = ga[y0, np.arange(900)[None, :]] * (1 - fw) + ga[y0 + 1, np.arange(900)[None, :]] * fw
    Image.fromarray(np.clip(clean_side(band), 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pg_side.jpg"), quality=92)
    Image.fromarray(np.clip(band[142:, 40:265], 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pg_win.jpg"), quality=92)     # 벽돌 층 짝 창도 편 띠에서
    # 체육관: 흰 / 짙은 회색 가로 골판 (8px = 0.25m 골), 지붕 파랑·흰 줄 골함석 (세로 470px = 줄 한 쌍 9.4m, 10px 마다 골)
    for n, base, ln in (("py_white", 238, 214), ("py_gray", 96, 76)):
        t_ = np.full((64, 8, 3), base, np.float32); t_[::8] = ln; t_[1::8] = (base + ln) / 2
        Image.fromarray(t_.astype(np.uint8)).save(os.path.join(OUT, n + ".png"))
    gym_front().save(os.path.join(OUT, "py_front.jpg"), quality=92)
    pf = p_front(); pf.save(os.path.join(OUT, "pq_front.jpg"), quality=92)
    pf.crop((420, 0, 780, pf.size[1])).save(os.path.join(OUT, "pq_bay.jpg"), quality=92)    # 창 한 줄 칸 (9m) → 옆·뒤 벽
    cw = c_front(); cw.save(os.path.join(OUT, "pc_west.jpg"), quality=92)
    top = int((PC["TOP"] - PC["H"]) * 30)
    cw.crop((0, top, int(7.2 * 30), cw.size[1])).save(os.path.join(OUT, "pc_bay.jpg"), quality=92)          # 북쪽 회색 칸 (창 하나, 7.2m)
    cw.crop((int(11.6 * 30), top, int(17.4 * 30), cw.size[1])).save(os.path.join(OUT, "pc_beige.jpg"), quality=92)   # 베이지 판 칸 (창 하나, 5.8m)
    for n, im_ in list(s_fronts().items()) + list(z_fronts().items()) + list(k_tex().items()) + list(d_tex().items()) + [("pd_vine", vine_tex())] + list(eg_tex().items()):
        if im_.mode == "RGBA":
            im_.save(os.path.join(OUT, n + ".png"))
        else:
            im_.save(os.path.join(OUT, n + ".jpg"), quality=92)
    cn = np.full((32, 32, 3), (118, 122, 128), np.float32); cn[:, ::16] = (90, 94, 100)          # 산학 캐노피 회색 금속 판 (줄눈)
    Image.fromarray(cn.astype(np.uint8)).save(os.path.join(OUT, "ps_canopy.jpg"), quality=92)
    vt = np.full((32, 64, 3), (206, 206, 200), np.float32); vt[:, ::8] = (168, 170, 166); vt[:3] = (150, 152, 150)   # 환기탑 흰 판 (세로 줄눈, 위 띠)
    Image.fromarray(vt.astype(np.uint8)).save(os.path.join(OUT, "ps_vent.jpg"), quality=92)
    bl = np.full((44, 8, 3), (68, 136, 222), np.float32); bl[:2] = (50, 108, 196)              # 계단 탑 파란 가로 판 (1.1m)
    Image.fromarray(bl.astype(np.uint8)).save(os.path.join(OUT, "pq_blue.png"))
    rf = np.zeros((470, 16, 3), np.float32); rf[:235] = (46, 122, 212); rf[235:] = (232, 234, 236); rf[::10] *= 0.86
    Image.fromarray(rf.astype(np.uint8)).save(os.path.join(OUT, "py_roof.png"))
    Image.new("RGB", (8, 8), (122, 66, 46)).save(os.path.join(OUT, "pg_ledge.jpg"))           # 나무 판 아래 구리빛 턱
    gm = np.full((64, 64, 3), 196, np.float32); gm[:, ::8] = 168; gm[:, 1::8] = 178            # 골함석 지붕 (세로 줄)
    Image.fromarray(gm.astype(np.uint8)).save(os.path.join(OUT, "pg_metal.jpg"), quality=92)
    solid_tex()
    return "".join("newmtl %s\nmap_Kd %s.jpg\n" % (n, n) for n in
                   ("pb_brick", "pb_win_g", "pb_win_u", "pb_white", "pb_stone", "pb_sill", "pb_roof", "pe_glass", "pe_base", "pe_par", "pe_conc", "pe_blue", "pe_step",
                    "pa_glass", "pa_rail", "pj_brick", "pj_dark", "pj_clock", "pj_win_w", "pj_win_s", "pg_side", "pg_win", "pg_ledge", "pg_metal")) + "".join("newmtl %s\nmap_Kd %s.png\n" % (n, n) for n in ("py_white", "py_gray", "py_roof")) + "".join("newmtl %s\nmap_Kd %s.jpg\n" % (n, n) for n in ("py_front", "pq_front", "pq_bay", "pc_west", "pc_bay", "pc_beige", "ps_brick", "ps_fin", "ps_logo", "ps_text", "ps_white", "ps_pbrick", "ps_plaza", "ps_canopy", "ps_vent", "pz_n", "pz_w", "pz_pod", "pz_green", "pz_top", "pk_roof", "pk_ceil", "pk_floor", "pk_back", "pd_win", "pd_glass", "pd_pod", "pd_louv", "pd_board", "pd_ban1", "pd_ban2", "pd_vban", "pd_bump", "pd_steel", "pd_orange", "pd_blue", "pd_wband")) + "newmtl pq_blue\nmap_Kd pq_blue.png\n" + "newmtl pz_sign\nmap_Kd pz_sign.png\nmap_d pz_sign.png\n" + "newmtl pk_side\nmap_Kd pk_side.png\nmap_d pk_side.png\n" + "newmtl pd_vine\nmap_Kd pd_vine.png\nmap_d pd_vine.png\n" + \
        "".join("newmtl %s\nmap_Kd %s.png\n" % (n, n) for n in PN)


class Mesh:
    def __init__(self):
        self.V, self.T, self.lines = [], [], []

    def quad(self, pts, uvs, mat, normal=None):
        """pts 네 점 (방 좌표), uvs 네 개. normal 을 주면 그쪽이 앞면이 되게 순서를 맞춘다"""
        pts = [np.asarray(p, float) for p in pts]
        if normal is not None and np.cross(pts[1] - pts[0], pts[3] - pts[0]) @ normal < 0:
            pts = pts[::-1]; uvs = uvs[::-1]
        vb, tb = len(self.V), len(self.T)
        self.V += [p - OFF for p in pts]; self.T += list(uvs)
        self.lines.append("usemtl " + mat)
        for tri in ((0, 1, 2), (0, 2, 3)):
            self.lines.append("f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in tri))

    def box(self, lo3, t, n, w, h, d, mat):
        """벽 앞 상자: 아래 가운데 lo3, 벽 따라 t 로 폭 w, 위로 h, n 으로 d (단색 재질이라 uv 는 아무렇게)"""
        up = np.array([0.0, 1.0, 0.0]); c = np.asarray(lo3, float)
        P = lambda a, b, e: c + t * a + up * b + n * e
        hw = w / 2
        uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
        for q, nn in (((P(-hw, 0, d), P(hw, 0, d), P(hw, h, d), P(-hw, h, d)), n), ((P(-hw, h, 0), P(hw, h, 0), P(hw, h, d), P(-hw, h, d)), up),
                      ((P(-hw, 0, 0), P(hw, 0, 0), P(hw, 0, d), P(-hw, 0, d)), -up), ((P(-hw, 0, 0), P(-hw, h, 0), P(-hw, h, d), P(-hw, 0, d)), -t),
                      ((P(hw, 0, 0), P(hw, h, 0), P(hw, h, d), P(hw, 0, d)), t)):
            self.quad(q, uv, mat, nn)


GLASS_U, GLASS_FLOOR = 5.6, 3.1    # pe_glass 한 장 폭 (m), 층 높이 (한 층에 한 장)
FIN_P, FIN_W, FIN_D = 1.4, 0.3, 0.55


def wall_curtain(m, a, b, H, fins=True):
    """공학관 E동: 1층 짙은 벽돌 + 들어간 유리 진열창, 위 유리 커튼월 두 덩어리(가운데 흰 판), 1.4m 마다 흰 세로 날개, 벽돌 난간 + 흰 갓돌
    높이 비율은 E동 정면 입면에서 잼 (1층 위 0.19H, 가운데 판 0.59H, 유리 위 0.963H)"""
    a3, b3 = np.array([a[0], 0.0, a[1]]), np.array([b[0], 0.0, b[1]])
    e = b3 - a3; L = np.linalg.norm(e)
    if L < 1.0:
        return
    t = e / L; n = np.array([t[2], 0.0, -t[0]]); up = np.array([0.0, 1.0, 0.0])
    yb, ym, yg = 0.19 * H, 0.59 * H, 0.93 * H        # 유리 위 = 입면에서 벽돌 난간(약 1.1m) + 흰 갓돌(0.5m) 아래
    P = lambda s, y: a3 + t * s + up * y
    br = lambda p, mat, nn=n: m.quad(p, [((q @ t) / BRICK_U, q[1] / BRICK_V) for q in p], mat, nn)
    # 1층: 벽돌 사이 들어간 유리 진열창 (5.6m 마다 3.6m)
    k = int((L - 1.0) // GLASS_U)
    s0 = (L - (k - 1) * GLASS_U) / 2 if k else 0
    wins = [(s0 + i * GLASS_U - 1.8, s0 + i * GLASS_U + 1.8) for i in range(k)]
    cuts = [0.0] + [x for w in wins for x in w] + [L]
    for i in range(len(cuts) - 1):
        s, e_ = cuts[i], cuts[i + 1]
        if i % 2 == 0:
            br([P(s, 0), P(e_, 0), P(e_, yb), P(s, yb)], "pe_base")
            continue
        br([P(s, 3.6), P(e_, 3.6), P(e_, yb), P(s, yb)], "pe_base")
        br([P(s, 0), P(e_, 0), P(e_, 0.3), P(s, 0.3)], "pe_base")
        dn = -n * 0.25
        for q, nn in (((P(s, 0.3), P(s, 0.3) + dn, P(s, 3.6) + dn, P(s, 3.6)), t), ((P(e_, 0.3), P(e_, 0.3) + dn, P(e_, 3.6) + dn, P(e_, 3.6)), -t),
                      ((P(s, 3.6), P(e_, 3.6), P(e_, 3.6) + dn, P(s, 3.6) + dn), -up)):
            br(q, "pe_base", nn)
        g = [P(s, 0.3) + dn, P(e_, 0.3) + dn, P(e_, 3.6) + dn, P(s, 3.6) + dn]
        m.quad(g, [(0, 0.1), (3.6 / GLASS_U, 0.1), (3.6 / GLASS_U, 0.9), (0, 0.9)], "pe_glass", n)
    # 유리 두 덩어리 (u 는 벽 위치 그대로, v 는 층마다 그림 한 장)
    for y0, y1 in ((yb, ym), (ym, yg)):
        u0 = (a3 @ t) / GLASS_U; u1 = u0 + L / GLASS_U; nv = max(1, round((y1 - y0) / GLASS_FLOOR))
        m.quad([P(0, y0), P(L, y0), P(L, y1), P(0, y1)], [(u0, 0), (u1, 0), (u1, nv), (u0, nv)], "pe_glass", n)
    br([P(0, yg), P(L, yg), P(L, H - 0.5), P(0, H - 0.5)], "pe_par")
    # 흰 판: 1층 위, 가운데, 갓돌
    m.box(P(L / 2, yb - 0.2), t, n, L + 0.6, 0.5, 0.65, "pb_white")
    m.box(P(L / 2, ym - 0.2), t, n, L + 0.6, 0.4, 0.65, "pb_white")
    m.box(P(L / 2, yg - 0.1), t, n, L + 0.3, 0.2, 0.3, "pb_white")
    m.box(P(L / 2, H - 0.5), t, n, L + 0.8, 0.55, 0.6, "pb_white")
    # 세로 날개 (유리 덩어리마다, 벽 끝 0.7m 는 비운다). 서쪽 끝(차양 밑 유리 아트리움) 은 날개가 없다 (VR KPU_eg_e)
    kf = int((L - 1.4) // FIN_P) + 1 if fins else 0
    if kf >= 1:
        f0 = (L - (kf - 1) * FIN_P) / 2
        for i in range(kf):
            for y0, y1 in ((yb + 0.3, ym - 0.2), (ym + 0.2, yg)):
                m.box(P(f0 + i * FIN_P, y0), t, n, FIN_W, y1 - y0, FIN_D, "pb_white")


def bar(m, p0, p1, w, mat):
    """두 점을 잇는 네모 막대 (비스듬한 난간)"""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    d = (p1 - p0) / np.linalg.norm(p1 - p0)
    s = np.cross(d, [0.0, 1.0, 0.0] if abs(d[1]) < 0.99 else [1.0, 0.0, 0.0]); s = s / np.linalg.norm(s) * w / 2     # 세운 기둥은 x 축 기준
    u = np.cross(s, d); u = u / np.linalg.norm(u) * w / 2
    for a, b in ((s, u), (u, -s), (-s, -u), (-u, s)):
        m.quad([p0 + a + b, p1 + a + b, p1 + a - b, p0 + a - b], [(0, 0), (1, 0), (1, 1), (0, 1)], mat, a)


def e_entry(m):
    """E동 앞 주차장 서쪽 끝 지하 유리 출입구 (드론 사진 webphotos/eng_e.jpg 왼쪽 아래): 7 x 4m, 높이 2.8m 유리 상자, 흰 지붕판·기둥, 북쪽 반은 흰 판"""
    X, Z, T = np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), lambda x, y, z: np.array([x, y, z])
    x0, x1, z0, z1, h = 117.5, 124.5, -3.0, 1.0, 2.8
    m.box(T((x0 + x1) / 2, 0.0, z0), X, Z, x1 - x0, h, z1 - z0, "pa_glass")
    m.box(T((x0 + x1) / 2, 0.0, z0), X, Z, x1 - x0 + 0.02, h, 1.6, "ps_white")      # 북쪽 (건물 쪽) 흰 판
    m.box(T((x0 + x1) / 2, h, z0 - 0.3), X, Z, x1 - x0 + 0.6, 0.3, z1 - z0 + 0.6, "pb_white")
    for x in (x0, x1):
        for z in (z0, z1):
            m.box(T(x, 0.0, z - 0.08), X, Z, 0.16, h, 0.16, "pb_white")


def ball(m, c, r, mat, k=10):
    """낮은 각 구 (위아래 6 띠 x k 조각)"""
    th = [math.pi * i / 6 for i in range(7)]; ph = [2 * math.pi * j / k for j in range(k + 1)]
    pt = lambda t, p: c + r * np.array([math.sin(t) * math.cos(p), math.cos(t), math.sin(t) * math.sin(p)])
    for t0, t1 in zip(th, th[1:]):
        for p0, p1 in zip(ph, ph[1:]):
            q = [pt(t0, p0), pt(t0, p1), pt(t1, p1), pt(t1, p0)]
            m.quad(q, [(p0, t0), (p1, t0), (p1, t1), (p0, t1)], mat, pt((t0 + t1) / 2, (p0 + p1) / 2) - c)


def eg_garden(m):
    """G동 남쪽 관목 정원 블록 (항공사진, tuk_ground.EGD GARDEN x 81.5~105.5, z -38.5~-18.5): 돌 테두리 (0.3m), 가운데 다듬은 생울타리 (1.1m)"""
    X, Z, T = np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), lambda x, y, z: np.array([x, y, z])
    x0, x1, z0, z1 = 81.5, 105.5, -38.5, -18.5
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    m.box(T(cx, 0.0, z0), X, Z, x1 - x0, 0.3, 0.3, "pe_step")
    m.box(T(cx, 0.0, z1 - 0.3), X, Z, x1 - x0, 0.3, 0.3, "pe_step")
    m.box(T(x0 + 0.3, 0.0, cz), Z, -X, z1 - z0, 0.3, 0.3, "pe_step")
    m.box(T(x1, 0.0, cz), Z, -X, z1 - z0, 0.3, 0.3, "pe_step")
    # 가운데 아치 덩굴 터널 (VR 공학관 E-G동, 항공사진의 밝은 초록 띠 z -30~-24): 동서로 21m, 폭 5m, 1m 기둥 위 반원 (높이 3.5m),
    # 2m 마다 철골 갈비, 길이로 막대 일곱, 위·옆을 덮은 덩굴 (옆은 1.2m 까지 내려옴, 앞뒤 양면)
    za, zb_, R_, P_ = -29.5, -24.5, 2.5, 1.0
    zc = (za + zb_) / 2; xa_, xb_ = x0 + 1.5, x1 - 1.5
    ang = [math.pi * i / 12 for i in range(13)]                            # 0 = 남쪽 기둥 위, pi = 북쪽
    arc = lambda x, t, r=R_: T(x, P_ + r * math.sin(t), zc + r * math.cos(t))
    for x in np.arange(xa_, xb_ + 0.01, 2.1):
        for zz in (za, zb_):
            bar(m, T(x, 0.0, zz), T(x, P_, zz), 0.1, "pd_steel")
        for t0, t1 in zip(ang, ang[1:]):
            bar(m, arc(x, t0), arc(x, t1), 0.08, "pd_steel")
    for t in ang[::2]:
        bar(m, arc(xa_, t), arc(xb_, t), 0.05, "pd_steel")
    L_ = xb_ - xa_; rv = R_ + 0.12
    for t0, t1 in zip(ang, ang[1:]):
        q = [arc(xa_, t0, rv), arc(xb_, t0, rv), arc(xb_, t1, rv), arc(xa_, t1, rv)]
        uv = [(0, t0 * 2), (L_ / 3, t0 * 2), (L_ / 3, t1 * 2), (0, t1 * 2)]
        nn = np.array([0, math.sin((t0 + t1) / 2), math.cos((t0 + t1) / 2)])
        m.quad(q, uv, "pd_vine", nn); m.quad(q, uv, "pd_vine", -nn)
    for zz, s_ in ((za - 0.12, -1), (zb_ + 0.12, 1)):                     # 옆으로 늘어진 덩굴 (1.2m ~ 기둥 위)
        q = [T(xa_, 1.2, zz), T(xb_, 1.2, zz), T(xb_, P_ + 0.02, zz), T(xa_, P_ + 0.02, zz)]
        uv = [(0, 0), (L_ / 3, 0), (L_ / 3, 0.15), (0, 0.15)]
        m.quad(q, uv, "pd_vine", np.array([0, 0, s_])); m.quad(q, uv, "pd_vine", np.array([0, 0, -s_]))
    # 둥글게 다듬은 회양목 (VR: 철쭉 밭 앞 공 모양)
    for (bx, bz, br) in ((83.2, -31.6, 0.8), (88.0, -31.8, 0.7), (96.5, -31.6, 0.8), (101.2, -31.8, 0.7),
                         (83.4, -22.4, 0.7), (91.0, -22.2, 0.8), (99.0, -22.4, 0.7), (104.0, -20.0, 0.8)):
        ball(m, T(bx, br * 0.8, bz), br, "pz_green")
    # 게시판 (VR 서쪽 면, 항공사진 흰 지붕 x 103.5~105, z -35~-31): 동쪽 길을 보는 4.4m 판, 위 파란 지붕 (1.2m 깊이), 북쪽 파란 옆판, 남쪽 주황 기둥
    bx_, bz0, bz1, bw_ = 104.6, -35.2, -30.8, 1.2
    m.box(T(bx_ - bw_, 0.0, (bz0 + bz1) / 2), Z, -X, bz1 - bz0, 2.7, 0.12, "pd_blue")              # 뒤판 (서쪽)
    m.quad([T(bx_ - bw_ + 0.01, 0.75, bz1 - 0.55), T(bx_ - bw_ + 0.01, 0.75, bz0 + 0.1), T(bx_ - bw_ + 0.01, 2.3, bz0 + 0.1), T(bx_ - bw_ + 0.01, 2.3, bz1 - 0.55)],
           [(0, 0), (1, 0), (1, 1), (0, 1)], "pd_board", X)                                       # 게시물 면 (남→북 = 사진 왼→오른)
    m.box(T(bx_ + 0.05, 2.7, (bz0 + bz1) / 2), Z, -X, bz1 - bz0 + 0.1, 0.14, bw_ + 0.15, "pd_blue")   # 지붕
    m.box(T(bx_ - bw_ / 2, 0.0, bz0), X, Z, bw_, 2.7, 0.1, "pd_blue")                               # 북쪽 옆판
    m.box(T(bx_ - bw_ + 0.35, 0.0, bz1 - 0.4), X, Z, 0.5, 2.4, 0.4, "pd_orange")                 # 남쪽 주황 기둥
    # 차선규제봉 (VR 북쪽 면: E동 서쪽 길 가장자리 흰 선 따라 주황 봉, 흰 띠 둘)
    for z in (-28.0, -32.0, -36.0, -40.0):
        cyl(m, (108.7, z), 0.06, 0.0, 0.8, "pd_orange", k=8)
        for y in (0.55, 0.68):
            cyl(m, (108.7, z), 0.065, y, y + 0.07, "pd_wband", k=8)
    # E동 앞 인도 가로수 사이 현수막 (VR 정면): 4.2 x 1.1m, 기둥 둘, 길 (서쪽) 을 본다. 뒷면은 흰 천
    for zc, mat in ((-37.25, "pd_ban2"), (-30.75, "pd_ban1"), (-17.75, "pd_ban1")):
        za_, zb2 = zc + 2.1, zc - 2.1
        for zz in (za_, zb2):
            bar(m, T(113.3, 0.0, zz), T(113.3, 2.1, zz), 0.06, "pd_steel")
        q = [T(113.25, 0.9, za_), T(113.25, 0.9, zb2), T(113.25, 2.0, zb2), T(113.25, 2.0, za_)]
        m.quad(q, [(1, 0), (0, 0), (0, 1), (1, 1)], mat, -X)                    # 길에서 보면 북쪽이 왼쪽
        m.quad([p_ + 0.04 * X for p_ in q], [(0, 0), (1, 0), (1, 1), (0, 1)], "pd_wband", X)   # 뒷면 흰 천: 같은 면이면 앞 그림과 겹쳐 깜박이니 4cm 뒤로
    # 가로등 세로 현수막 (VR 남쪽 면): 기둥 옆 0.6 x 1.8m, 2.2~4.0m, 길 쪽을 본다 (가로등 소품 tuk_props 와 같은 자리)
    for lx, lz in ((113.3, -43.75), (113.3, -24.25), (105.11, -17.36)):
        x_ = lx - 0.12
        q = [T(x_, 2.2, lz + 0.05), T(x_, 2.2, lz - 0.55), T(x_, 4.0, lz - 0.55), T(x_, 4.0, lz + 0.05)]
        m.quad(q, [(0, 0), (1, 0), (1, 1), (0, 1)], "pd_vban", -X)
        m.quad([p_ + 0.03 * X for p_ in q], [(1, 0), (0, 0), (0, 1), (1, 1)], "pd_vban", X)
    # 과속방지턱 (VR 남쪽 면: 횡단보도 바로 남쪽, E동 서쪽 길 가로질러): 노랑·검정, 폭 0.5m, 높이 7cm
    m.box(T(110.0, 0.0, -1.6), X, Z, 4.2, 0.07, 0.5, "pd_bump")


def e_west(m, a, b, H):
    """공학관 E동 서쪽 끝, 큰 흰 차양(tuk_interiors EXTRA_BOXES, x 112~132) 밑 (VR KPU_eg_e 정면, 드론 사진 eng_e.jpg):
    길 쪽 넓은 계단 6단(0.4 x 0.167m) → 단(높이 1m), 북쪽에서 벽을 따라 2층 테라스로 오르는 벽돌 담 계단, 남쪽 노출 콘크리트 계단 핵"""
    zat = lambda z: a[0] + (b[0] - a[0]) * (z - a[1]) / (b[1] - a[1])        # 서쪽 벽의 x (z 에서)
    X, Z, T = np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), lambda x, y, z: np.array([x, y, z])
    z0, z1 = min(a[1], b[1]) - 2.8, max(a[1], b[1]) + 6.7        # 차양 남북 끝 (-51 ~ -9)
    xe = max(a[0], b[0]) + 0.5                                    # 벽 안까지 (안 보인다)
    xs = 117.0                                                   # 단 서쪽 끝. 계단 밑 = 115, 그 앞은 가로수 인도 (tuk_ground EGD ESIDE)
    assert xe > xs + 1.0, xe
    m.box(T(xe, 0, (z0 + z1) / 2), Z, -X, z1 - z0, 1.0, xe - xs, "pe_step")
    for k in range(1, 6):                                        # 아래 단일수록 길 쪽으로
        m.box(T(xs, 0, (z0 + z1) / 2), Z, -X, z1 - z0, k / 6.0, (6 - k) * 0.4, "pe_step")
    yb = 0.19 * H
    # 2층 직행 계단 (드론 사진 webphotos/eng_e.jpg, 사용자 확인): 벽 따라 남쪽으로 곧게 오르고 아래 끝만 살짝 굽는다.
    # 바깥은 난간이 아니라 벽돌 담(파란 갓 난간)으로 막혀 있고, 다 오르면 1층 유리 출입구 상자 지붕이 2층 테라스가 된다
    # 담·테라스 벽돌은 드론 사진에서 E동 1층(짙은 벽돌)보다 밝은 주황 = A~D동 벽돌
    def bbox(x0, x1, y0, y1, z0, z1, mat, top="pe_step"):
        c = [T(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]          # c[i*4 + j*2 + k]
        uvx = lambda q: [((p[2] + p[0]) / BRICK_U, p[1] / BRICK_V) for p in q]
        for q, nn in (((c[0], c[1], c[3], c[2]), -X), ((c[4], c[5], c[7], c[6]), X),
                      ((c[0], c[4], c[6], c[2]), -Z), ((c[1], c[5], c[7], c[3]), Z)):
            m.quad(q, uvx(q), mat, nn)
        q = (c[2], c[6], c[7], c[3]); m.quad(q, [(p[0] / 2, p[2] / 2) for p in q], top, np.array([0, 1.0, 0]))
    def seg_wall(ai, ao, bi, bo, y0, ya1, yb1):
        """벽돌 담 한 토막: 평면 네 점 (a 끝 안·바깥, b 끝 안·바깥, (x, z)), 밑 y0, 윗면은 a 에서 ya1 → b 에서 yb1"""
        P3 = lambda p, y: T(p[0], y, p[1])
        for u, v in ((ai, bi), (ao, bo)):
            d = np.array([v[0] - u[0], v[1] - u[1]]); nn = np.array([-d[1], 0, d[0]])
            q = (P3(u, y0), P3(v, y0), P3(v, yb1), P3(u, ya1))
            m.quad(q, [((p[0] + p[2]) / BRICK_U, p[1] / BRICK_V) for p in q], "pb_brick", nn)
            m.quad(q, [((p[0] + p[2]) / BRICK_U, p[1] / BRICK_V) for p in q], "pb_brick", -nn)
        q = (P3(ai, ya1), P3(ao, ya1), P3(bo, yb1), P3(bi, yb1))
        m.quad(q, [(0, 0), (1, 0), (1, 1), (0, 1)], "pe_step", np.array([0, 1.0, 0]))
        mid = lambda u, v: ((u[0] + v[0]) / 2, (u[1] + v[1]) / 2)
        bar(m, P3(mid(ai, ao), ya1 + 0.04), P3(mid(bi, bo), yb1 + 0.04), 0.14, "pe_blue")
    def prism(pts, y0, y1, mat):
        """평면 네 점 (x, z) 을 y0~y1 로 세운 덩어리 (굽은 계단 한 단)"""
        P3 = lambda p, y: T(p[0], y, p[1])
        cx, cz = np.mean([p[0] for p in pts]), np.mean([p[1] for p in pts])
        for i in range(4):
            u, v = pts[i], pts[(i + 1) % 4]
            nn = np.array([(u[0] + v[0]) / 2 - cx, 0, (u[1] + v[1]) / 2 - cz])
            m.quad((P3(u, y0), P3(v, y0), P3(v, y1), P3(u, y1)), [(0, 0), (1, 0), (1, 1), (0, 1)], mat, nn)
        m.quad([P3(p, y1) for p in pts], [(p[0] / 2, p[1] / 2) for p in pts], mat, np.array([0, 1.0, 0]))
    # 계단: 벽 따라 북쪽에서 남쪽 테라스로 곧게 오르고 (가운데 쉼참), 아래 끝 몇 단만 벽에서 떨어지며 길 쪽(북서)으로 살짝 굽는다
    nst = int(round((yb - 1.0) / 0.1675)); rise = (yb - 1.0) / nst
    NC, PHI, R0 = 5, math.radians(40), 3.0                        # 굽은 단 수, 굽는 각, 굽은 중심에서 계단 바깥(서쪽) 끝까지
    TR, LZ, wst, PT, PH = 0.3, 1.5, 2.2, 0.25, 1.0                # 디딤판, 쉼참 길이, 계단 폭, 담 두께, 담 높이 (디딤판 위)
    n1 = (nst + NC) // 2                                          # 쉼참 앞 단
    zb = -46.0                                                    # 곧은 부분 시작 (북)
    xw = zat(-42.0) - wst; xs = xw - PT
    ytop = lambda k: 1.0 + (k + 1) * rise
    zk = lambda k: zb + (k - NC) * TR + (LZ if k >= n1 else 0.0)
    for k in range(NC, nst):                                      # 곧은 단 (쉼참 앞 단은 쉼참까지 길게)
        z1_ = zk(k) + TR + (LZ if k == n1 - 1 else 0.0)
        m.box(T(xe, 1.0, (zk(k) + z1_) / 2), Z, -X, z1_ - zk(k), ytop(k) - 1.0, xe - xw, "pe_step")
    zt = zk(nst - 1) + TR                                         # 2층 테라스 시작
    C = (xw - R0, zb)                                             # 굽은 중심 (계단 서쪽)
    pol = lambda r, th: (C[0] + r * math.cos(th), C[1] + r * math.sin(th))
    rin, rout = R0 + wst + (xe - zat(-42.0)), R0                  # 동쪽 끝은 벽 안까지
    for k in range(NC):                                           # 굽은 단: 아래(k=0)가 가장 많이 돈다
        ta, tb = -PHI * (NC - k) / NC, -PHI * (NC - k - 1) / NC
        prism([pol(rout, ta), pol(rout, tb), pol(rin, tb), pol(rin, ta)], 1.0, ytop(k), "pe_step")
    ya = lambda k: ytop(k) + PH - 0.5 * rise                      # 담 윗면: 디딤판 가운데 위 PH
    for k in range(NC):                                           # 굽은 바깥 담 (아래 끝은 낮게 시작)
        ta, tb = -PHI * (NC - k) / NC, -PHI * (NC - k - 1) / NC
        seg_wall(pol(rout, ta), pol(rout - PT, ta), pol(rout, tb), pol(rout - PT, tb), 1.0,
                 max(1.0 + 0.6, ya(k) - 0.5 * rise), ya(k) + 0.5 * rise)
    seg_wall((xw, zb), (xs, zb), (xw, zk(n1 - 1) + TR), (xs, zk(n1 - 1) + TR), 1.0, ya(NC) - 0.5 * rise, ya(n1 - 1) + 0.5 * rise)
    seg_wall((xw, zk(n1 - 1) + TR), (xs, zk(n1 - 1) + TR), (xw, zk(n1)), (xs, zk(n1)), 1.0, ya(n1 - 1) + 0.5 * rise, ya(n1 - 1) + 0.5 * rise)
    seg_wall((xw, zk(n1)), (xs, zk(n1)), (xw, zt), (xs, zt), 1.0, ya(n1 - 1) + 0.5 * rise, yb + PH)
    # 2층 테라스: 1층 유리 출입구 상자의 지붕 (계단 끝 ~ 남쪽 콘크리트 핵), 바깥 세 변 벽돌 담
    zc0 = max(a[1], b[1]) - 6.5
    xt = max(113.6, zat((zt + zc0) / 2) - 5.5)
    bbox(xt, xe, 1.0, yb, zt - PT, zc0, "pb_brick")
    ys = yb + PH
    bbox(xt, xs, yb, ys, zt - PT, zt, "pb_brick")                   # 북쪽 (바깥 끝에서 계단 담까지)
    bar(m, T(xt, ys + 0.04, zt - PT / 2), T(xs, ys + 0.04, zt - PT / 2), 0.14, "pe_blue")
    xc = zat(zc0) - 2.0                                           # 콘크리트 핵 바깥 면
    bbox(xt, xt + PT, yb, ys, zt - PT, zc0, "pb_brick")             # 서쪽
    bar(m, T(xt + PT / 2, ys + 0.04, zt - PT), T(xt + PT / 2, ys + 0.04, zc0), 0.14, "pe_blue")
    bbox(xt, xc, yb, ys, zc0 - PT, zc0, "pb_brick")                 # 남쪽 (핵까지)
    bar(m, T(xt, ys + 0.04, zc0 - PT / 2), T(xc, ys + 0.04, zc0 - PT / 2), 0.14, "pe_blue")
    # 테라스 밑 상자 서쪽 면 유리 출입구 (안으로 0.25 들어감, 3.6m 마다)
    xg = xt - 0.01
    for zc in np.arange(zt + 2.5, zc0 - 2.0, 4.6):
        m.quad([T(xg, 1.3, zc - 1.8), T(xg, 1.3, zc + 1.8), T(xg, 3.9, zc + 1.8), T(xg, 3.9, zc - 1.8)],
               [(0, 0.1), (3.6 / GLASS_U, 0.1), (3.6 / GLASS_U, 0.9), (0, 0.9)], "pe_glass", -X)
    # 테라스에서 2층으로 드는 유리문 (아트리움 벽)
    xd = zat(zt + 3.0) - 0.03
    m.quad([T(xd, yb, zt + 1.5), T(xd, yb, zt + 4.5), T(xd, yb + 2.6, zt + 4.5), T(xd, yb + 2.6, zt + 1.5)],
           [(0, 0.1), (3.0 / GLASS_U, 0.1), (3.0 / GLASS_U, 0.9), (0, 0.9)], "pe_glass", -X)
    # 남쪽 계단 핵: 벽 밖 2m, 높이 0.62H, 노출 콘크리트 판 (그림 한 장 = 판 3장 3.6 x 1.2m)
    zc1 = max(a[1], b[1]) - 0.4
    yc = 0.62 * H
    for q, nn in (([T(xc, 1.0, zc0), T(xc, 1.0, zc1), T(xc, yc, zc1), T(xc, yc, zc0)], -X),
                  ([T(xc, 1.0, zc0), T(xe, 1.0, zc0), T(xe, yc, zc0), T(xc, yc, zc0)], -Z),
                  ([T(xc, 1.0, zc1), T(xe, 1.0, zc1), T(xe, yc, zc1), T(xc, yc, zc1)], Z),
                  ([T(xc, yc, zc0), T(xe, yc, zc0), T(xe, yc, zc1), T(xc, yc, zc1)], np.array([0, 1.0, 0]))):
        m.quad(q, [((p[0] + p[2]) / 3.6, p[1] / 1.2) for p in q], "pe_conc", nn)


def wall(m, a, b, H):
    """외곽선 한 변 a→b (방 xz), 바깥 법선 n. 층마다 창 구멍을 낸 벽 + 들어간 창 + 덮개·띠"""
    a3, b3 = np.array([a[0], 0.0, a[1]]), np.array([b[0], 0.0, b[1]])
    e = b3 - a3; L = np.linalg.norm(e)
    if L < 1.0:
        return
    t = e / L
    n = np.array([t[2], 0.0, -t[0]])                         # 시계 방향 외곽선 → 바깥
    up = np.array([0.0, 1.0, 0.0])
    uw = lambda p: ((p @ t) / BRICK_U, p[1] / BRICK_V)       # 벽돌: 벽 위치 그대로 (이웃 칸과 이어진다)
    bands = [(0.0, G_H, G_P, G_W, G_Y0, G_Y1, "pb_win_g")]
    y = G_H
    nf = max(1, round((H - 0.8 - G_H) / F_H)); fh = (H - 0.8 - G_H) / nf     # 위층 수는 실측 층 높이로, 지붕(브이월드)에 딱 맞게 늘인다
    for _ in range(nf):
        bands.append((y, y + fh, U_P, U_W, y + U_Y0, y + U_Y1, "pb_win_u")); y += fh
    bands.append((y, H, None, 0, 0, 0, None))                 # 맨 위 (난간까지 벽만)
    for y0, y1, P_, W_, wy0, wy1, wmat in bands:
        wins = []
        if P_:
            k = int((L - 1.2) // P_)
            if k >= 1:
                s0 = (L - (k - 1) * P_) / 2
                wins = [(s0 + i * P_ - W_ / 2, s0 + i * P_ + W_ / 2) for i in range(k)]
        cuts = [0.0] + [x for w in wins for x in w] + [L]
        for i in range(len(cuts) - 1):
            s, e_ = cuts[i], cuts[i + 1]
            if e_ - s < 1e-4:
                continue
            is_win = (i % 2 == 1)
            spans = [(y0, wy0), (wy1, y1)] if is_win else [(y0, y1)]
            for ya, yb in spans:
                pts = [a3 + t * s + up * ya, a3 + t * e_ + up * ya, a3 + t * e_ + up * yb, a3 + t * s + up * yb]
                m.quad(pts, [uw(p) for p in pts], "pb_brick", n)
            if is_win:
                # 들어간 창: 옆·위·아래 안쪽 면(벽돌) + 안 끝 창 그림
                p00, p10 = a3 + t * s + up * wy0, a3 + t * e_ + up * wy0
                p01, p11 = a3 + t * s + up * wy1, a3 + t * e_ + up * wy1
                dn = -n * REVEAL
                for q, nn in (((p00, p00 + dn, p01 + dn, p01), t), ((p10, p10 + dn, p11 + dn, p11), -t),
                              ((p01, p11, p11 + dn, p01 + dn), -up), ((p00, p10, p10 + dn, p00 + dn), up)):
                    m.quad(q, [uw(p) for p in q], "pb_brick", nn)
                back = [p00 + dn, p10 + dn, p11 + dn, p01 + dn]
                m.quad(back, [(0, 0), (1, 0), (1, 1), (0, 1)], wmat, n)
                cx = a3 + t * (s + e_) / 2
                if wmat == "pb_win_u":       # 위층: 창 아래 흰 실외기 덮개
                    m.box(cx + up * (y0 + 0.43), t, n, 0.84, 0.53, 0.3, "pb_white")
                else:                        # 1층: 하늘색 창턱
                    m.box(cx + up * (wy0 - 0.5), t, n, W_ + 0.1, 0.5, 0.12, "pb_sill")
        if y1 < H:                           # 층 띠
            mid = a3 + t * (L / 2) + up * (y1 - 0.12)
            m.box(mid, t, n, L, 0.24, 0.08, "pb_stone")
    # 지붕 난간 갓돌
    m.box(a3 + t * (L / 2) + up * (H - 0.25), t, n, L + 0.2, 0.25, 0.12, "pb_stone")


P3 = lambda p, y: np.array([p[0], y, p[1]])
U4 = [(0, 0), (1, 0), (1, 1), (0, 1)]
ADM_ROWS = ((1.0, 3.0, 4.8, 1.6, "pb_win_g", 0), (5.0, 7.6, 2.4, 0.7, "pb_win_u", 0), (9.2, 11.8, 2.4, 0.7, "pb_win_u", 0))


def wall_face(m, a, b, y0, y1, mat, uv=None):
    """a→b (방 xz) 를 y0~y1 로 세운 면. 바깥 = 북쪽 변은 서→동, 동쪽 변은 북→남 으로 돌 때 (wall() 과 같은 n = (t.z, -t.x)). uv 없으면 벽돌 크기로"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    t = (b - a) / np.linalg.norm(b - a)
    n = np.array([t[1], 0.0, -t[0]])
    q = [P3(a, y0), P3(b, y0), P3(b, y1), P3(a, y1)]
    if uv is None:
        uv = [((p[0] * t[0] + p[2] * t[1]) / BRICK_U, p[1] / BRICK_V) for p in q]
    m.quad(q, uv, mat, n)


def brick_wall(m, pts, y0, H, rows, brick="pb_brick", cap="pb_white", dots=None):
    """벽돌 벽 (점들을 잇는다). rows: (창 밑, 창 위, 간격, 창 폭, 창 그림, 창 아래 흰 판 높이) 마다 0.2m 들어간 창을 가운데 맞춰 늘어놓는다.
    cap: 위 갓돌 재질 (None 이면 없음). dots: (높이, 간격) 난간 띠의 작은 흰 네모"""
    up = np.array([0.0, 1.0, 0.0])
    for a, b in zip(pts, pts[1:]):
        a, b = np.asarray(a, float), np.asarray(b, float)
        L = np.linalg.norm(b - a)
        if L < 0.05:
            continue
        t = (b - a) / L
        n = np.array([t[1], 0.0, -t[0]]); n2 = n[[0, 2]]; t3 = np.array([t[0], 0, t[1]])
        rs = []
        for wy0, wy1, per, ww, mat, sill in rows:
            k = int((L - 0.6) // per)
            if wy0 < y0 + 0.3 or wy1 > H - 0.3 or k < 1:
                continue
            s0 = (L - (k - 1) * per) / 2
            rs.append((wy0, wy1, [(s0 + i * per - ww / 2, s0 + i * per + ww / 2) for i in range(k)], mat, sill))
        ys = sorted({y0, H} | {v for r_ in rs for v in r_[:2]})
        for ya, yb in zip(ys, ys[1:]):
            row = next((r_ for r_ in rs if r_[0] == ya), None)
            cuts = [0.0] + ([x for w in row[2] for x in w] if row else []) + [L]
            for i in range(0, len(cuts) - 1, 2):
                if cuts[i + 1] - cuts[i] > 1e-4:
                    wall_face(m, a + t * cuts[i], a + t * cuts[i + 1], ya, yb, brick)
            if not row:
                continue
            dn = -n2 * 0.2
            for s_, e_ in row[2]:
                pa, pb_ = a + t * s_, a + t * e_
                m.quad([P3(pa + dn, ya), P3(pb_ + dn, ya), P3(pb_ + dn, yb), P3(pa + dn, yb)], U4, row[3], n)
                m.quad([P3(pa, ya), P3(pa + dn, ya), P3(pa + dn, yb), P3(pa, yb)], U4, brick, t3)
                m.quad([P3(pb_, ya), P3(pb_ + dn, ya), P3(pb_ + dn, yb), P3(pb_, yb)], U4, brick, -t3)
                m.quad([P3(pa, yb), P3(pb_, yb), P3(pb_ + dn, yb), P3(pa + dn, yb)], U4, brick, -up)
                m.quad([P3(pa, ya), P3(pb_, ya), P3(pb_ + dn, ya), P3(pa + dn, ya)], U4, "pb_white", up)
                if row[4]:                                     # 창 아래 흰 판 (벽에서 살짝 나옴)
                    m.box(P3((pa + pb_) / 2, ya - row[4]), t3, n, e_ - s_ + 0.1, row[4], 0.06, "pb_white")
        if dots:
            k = int((L - 0.6) // dots[1])
            for i in range(k):
                s_ = (L - (k - 1) * dots[1]) / 2 + i * dots[1]
                m.box(P3(a + t * s_, dots[0]), t3, n, 0.3, 0.3, 0.04, "pb_white")
        if cap:
            m.box(P3((a + b) / 2, H - 0.3), t3, n, L + 0.15, 0.3, 0.15, cap)


def flat(m, pts, y, mat="pb_roof", down=False, uvf=None):
    """평면 다각형 (지붕, 천장). uvf: 점 → uv (없으면 xz / 4)"""
    Q2 = np.array(pts)
    for tri in TI.ear_clip(Q2):
        q = [P3(Q2[j], y) for j in tri]
        a, b, c = q
        if (np.cross(b - a, c - a)[1] > 0) == down:
            q = q[::-1]
        vb, tb = len(m.V), len(m.T)
        m.V += [p - OFF for p in q]; m.T += [uvf(p) if uvf else (p[0] / 4, p[2] / 4) for p in q]
        m.lines += ["usemtl " + mat, "f %d/%d %d/%d %d/%d" % (vb + 1, tb + 1, vb + 2, tb + 2, vb + 3, tb + 3)]


ADM = dict(H2=9.8, HB=13.3, SOF=3.1, GL0=4.0, GL1=9.4, BAND=3.0, XW=18.5, XJ=40.0, XG=58.0, ZN=34.0, GLU=2.87)     # GLU: 유리 그림 한 장(한 칸) 폭 m


def admin(m):
    """행정동 (평면은 위성 사진 ortho/near.jpg, 높이·모양은 정면 입면 elev_admin_s 와 드론 사진 webphotos/admin.jpg):
    서쪽 유리 날개 (1층은 흰 둥근 기둥이 선 필로티, 2층 유리, 지붕은 주황 난간 옥상), 동쪽 굽은 벽돌 3층 덩어리,
    남쪽 굽은 유리띠 (벽돌 앞 3m 내민 2층), 이음목에 벽돌 원통과 계단 탑, 동남 끝 유리 계단 상자.
    좌표는 방 좌표. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    A = ADM
    up = np.array([0.0, 1.0, 0.0])
    # 남쪽 굽은 면: 위성 사진의 흰 테 세 점을 지나는 원 (중심은 북쪽)
    (x1, z1), (x2, z2), (x3, z3) = (18.0, 49.5), (45.0, 53.8), (74.5, 41.5)
    M_ = np.array([[x2 - x1, z2 - z1], [x3 - x1, z3 - z1]]) * 2
    cx, cz = np.linalg.solve(M_, [x2 ** 2 - x1 ** 2 + z2 ** 2 - z1 ** 2, x3 ** 2 - x1 ** 2 + z3 ** 2 - z1 ** 2])
    R = math.hypot(x1 - cx, z1 - cz)
    th = lambda x: math.asin((x - cx) / R)
    arc = lambda r, xa, xb, n: [(cx + r * math.sin(t), cz + r * math.cos(t)) for t in np.linspace(th(xa), th(xb), n)]
    face = lambda *a_, **k_: wall_face(m, *a_, **k_)
    brick_run = lambda pts, y0, H, wins=True: brick_wall(m, pts, y0, H, ADM_ROWS if wins else ())
    roof = lambda *a_, **k_: flat(m, *a_, **k_)

    def glass_run(pts):
        """2층 유리 (GL0~GL1, 한 장 = 세 칸 GLU m) + 아래 흰 띠 (SOF~GL0) + 위 흰 테 (GL1~H2) + 옥상 주황 난간"""
        u = 0.0
        for a, b in zip(pts, pts[1:]):
            L = math.dist(a, b)
            if L < 0.05:
                continue
            face(a, b, A["GL0"], A["GL1"], "pa_glass", [(u / A["GLU"], 0), ((u + L) / A["GLU"], 0), ((u + L) / A["GLU"], 1), (u / A["GLU"], 1)])
            face(a, b, A["SOF"], A["GL0"], "pb_white", U4)
            face(a, b, A["GL1"], A["H2"], "pb_white", U4)
            ra, rb = P3(a, A["H2"] + 1.0), P3(b, A["H2"] + 1.0)
            bar(m, ra, rb, 0.08, "pa_rail")
            bar(m, ra - up * 0.5, rb - up * 0.5, 0.05, "pa_rail")
            for f in np.arange(0, L, 1.5):
                r = P3(np.asarray(a) + (np.asarray(b) - np.asarray(a)) * f / L, A["H2"])
                bar(m, r, r + up * 1.0, 0.06, "pa_rail")
            u += L

    XW, XJ, XG, ZN, B = A["XW"], A["XJ"], A["XG"], A["ZN"], A["BAND"]
    # 2층 유리 덩어리 (서쪽 날개 + 벽돌 앞 띠): 서쪽 면(남→북) → 북쪽 면(서→동), 띠 동쪽 끝(북→남), 남쪽 굽은 면(동→서)
    outer = arc(R, XG, XW, 14)
    inner = arc(R - B, XJ, XG, 7)
    glass_run([(XW, outer[-1][1]), (XW, ZN), (XJ, ZN)])
    glass_run([inner[-1], outer[0]])
    glass_run(outer)
    ring = [(XW, ZN), (XJ, ZN)] + inner + outer
    roof(ring, A["H2"] - 0.05)                                     # 옥상 바닥
    roof(ring, A["SOF"], "pb_white", down=True)                    # 필로티 천장

    def column(x, z, r=0.4, k=10):
        for i in range(k):
            a0, a1 = 2 * math.pi * i / k, 2 * math.pi * (i + 1) / k
            p0, p1 = (x + r * math.cos(a0), z + r * math.sin(a0)), (x + r * math.cos(a1), z + r * math.sin(a1))
            am = (a0 + a1) / 2
            m.quad([P3(p0, 0), P3(p1, 0), P3(p1, A["SOF"]), P3(p0, A["SOF"])], U4, "pb_white", np.array([math.cos(am), 0, math.sin(am)]))
    # 1층: 날개 밑 흰 둥근 기둥 두 줄 + 이음목 벽돌 출입 상자 (남쪽 유리문)
    for p in arc(R - 1.5, XW + 2.0, XJ - 8.0, 4):
        column(*p)
    for xx in np.linspace(XW + 2.0, XJ - 8.0, 4):
        column(xx, ZN + 4.0)
    zc = cz + (R - 1.5) * math.cos(th(XJ - 3.0))
    brick_run([(XJ - 6.0, zc - 7.0), (XJ - 6.0, zc), (XJ, zc)][::-1], 0.0, A["SOF"], wins=False)
    m.quad([P3((XJ - 4.6, zc + 0.02), 0), P3((XJ - 1.4, zc + 0.02), 0), P3((XJ - 1.4, zc + 0.02), 2.6), P3((XJ - 4.6, zc + 0.02), 2.6)],
           [(0, 0.05), (0.37, 0.05), (0.37, 0.6), (0, 0.6)], "pa_glass", np.array([0, 0, 1.0]))
    # 동쪽 굽은 벽돌 3층: 북(서→동) → 동 → 바깥 굽은 면(동→서) → 띠 끝 꺾임 → 띠 뒤 굽은 면(동→서) → 서쪽 벽(남→북)
    front = arc(R, 74.5, XG, 6)
    back = arc(R - B, XG, XJ, 7)
    brick_run([(XJ, ZN), (71.5, ZN + 0.8), (74.5, 41.5)] + front, 0.0, A["HB"])
    brick_run([front[-1], back[0]], 0.0, A["HB"], wins=False)
    brick_run(back, 0.0, A["HB"])
    brick_run([back[-1], (XJ, ZN)], A["H2"], A["HB"], wins=False)     # 서쪽 벽은 날개 옥상 위만 보인다
    roof([(XJ, ZN), (71.5, ZN + 0.8)] + front + back, A["HB"] - 0.6)
    # 이음목 벽돌 원통 (위성 사진 지름 약 7m) 과 네모 계단 탑
    ccx, ccz, cr, ch = 41.0, 37.5, 3.3, 14.8
    circ = [(ccx + cr * math.cos(t), ccz + cr * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 19)]
    brick_run(circ, A["HB"] - 0.6, ch, wins=False)
    roof(circ[:-1], ch - 0.4)
    tower = [(44.5, 36.0), (49.0, 36.0), (49.0, 42.5), (44.5, 42.5), (44.5, 36.0)]
    brick_run(tower, A["HB"] - 0.6, 16.2, wins=False)
    roof(tower[:-1], 16.2 - 0.3)
    # 동남 끝 유리 상자 (위성 사진 x 66~70, z 47.5~51): 1층은 벽돌, 2·3층이 유리로 벽돌 밖에 걸려 있다 (드론 사진 오른쪽 끝)
    sb = [(66.0, 47.5), (70.0, 47.5), (70.0, 51.0), (66.0, 51.0), (66.0, 47.5)]
    brick_run(sb, 0.0, A["GL0"], wins=False)
    for a, b in zip(sb, sb[1:]):
        L = math.dist(a, b)
        face(a, b, A["GL0"], 11.6, "pa_glass", [(0, 0), (L / A["GLU"], 0), (L / A["GLU"], 1.4), (0, 1.4)])
        face(a, b, 11.6, 12.1, "pb_white", U4)
    roof(sb[:-1], 12.1, "pb_white")
    # 지울 브이월드: 날개 + 벽돌 + 띠 바깥 둘레 (원본 좌표)
    outline = [(XW, ZN - 1.5), (71.5, ZN - 0.7), (74.5, 41.5)] + arc(R, 74.5, XW, 20)     # 북쪽은 브이월드가 1~2m 더 나와 있다
    return [[float(x - OFF[0]), float(z - OFF[2])] for x, z in outline]


def jonghap(m):
    """종합교육관 (평면은 위성 사진, 층·창·정문은 정면 입면 elev_jg_s 와 학교 사진 research/jg_front.jpg, 높이는 브이월드 지붕 20.6m / 시계탑 31m):
    5층 짙은 벽돌 덩어리 (1~4층 넓은 창 + 흰 창턱 판, 5층 좁은 창, 난간 띠 작은 흰 네모), 남쪽 정문 = 2m 내민 벽돌 틀 (2~3층 높이, 큰 구멍 안에 검은 다리와 흰 기둥),
    지붕 남쪽 끝 벽돌 탑 + 흰 시계판 탑, 동쪽 낮은 날개 (가운데 유리 아트리움), 서쪽 작은 별채. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    XA, XB, ZN, ZS, H = -8.0, 52.0, -86.5, -53.2, 20.6
    B = "pj_brick"
    W = lambda y, per=4.0: (y, y + 1.9, per, 2.0, "pj_win_w", 0.45)          # 넓은 창 (흰 창턱 판)
    S = lambda y, per=2.0: (y, y + 2.2, per, 0.5, "pj_win_s", 0.4)           # 좁은 창
    FL = [0.0, 4.4, 8.1, 11.8, 15.5]                                         # 층 바닥
    wide = [W(FL[0] + 1.1), W(FL[1] + 0.8), W(FL[2] + 0.8), W(FL[3] + 0.8), S(FL[4] + 0.5)]
    upper = [S(FL[3] + 0.6), S(FL[4] + 0.5)]
    wall = lambda pts, y0, y1, rows, cap="pb_white", dots=(19.75, 2.0): brick_wall(m, pts, y0, y1, rows, B, cap, dots)
    # 정문 틀 (입면 비율 0.35~0.76), 구멍 (0.395~0.69), 틀 위 = 3층 위
    FX0, FX1, OX0, OX1, FT, OT, FD, RD = 13.0, 37.6, 15.2, 33.0, FL[3], 8.6, 2.0, 4.0
    zf, zb = ZS + FD, ZS - RD
    wall([(XA, ZN), (XB, ZN)], 0.0, H, wide)                                  # 북
    wall([(XB, ZN), (XB, ZS)], 0.0, H, wide)                                  # 동
    wall([(XB, ZS), (FX1, ZS)], 0.0, H, [W(FL[0] + 1.1), W(FL[1] + 0.8), W(FL[2] + 0.8), S(FL[3] + 0.6), S(FL[4] + 0.5)])   # 남 (정문 오른쪽)
    wall([(FX1, ZS), (FX0, ZS)], FT, H, upper)                                # 남 (정문 위)
    wall([(FX0, ZS), (XA, ZS)], 0.0, H, wide)                                 # 남 (정문 왼쪽)
    wall([(XA, ZS), (XA, ZN)], 0.0, H, wide)                                  # 서
    flat(m, [(XA, ZN), (XB, ZN), (XB, ZS), (XA, ZS)], H - 0.6)
    # 정문 틀: 앞면 (기둥 둘 + 위 띠), 옆면, 윗면
    for a, b, y0, y1 in (((FX1, zf), (OX1, zf), 0.0, FT), ((OX0, zf), (FX0, zf), 0.0, FT), ((OX1, zf), (OX0, zf), OT, FT),
                         ((FX0, zf), (FX0, ZS), 0.0, FT), ((FX1, ZS), (FX1, zf), 0.0, FT)):
        wall_face(m, a, b, -0.6 if y0 == 0.0 else y0, y1, B)            # 틀 앞이 광장 북쪽 계단 첫 단(-0.15) 위에 선다
    m.box(P3(((FX0 + FX1) / 2, zf), FT - 0.3), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), FX1 - FX0 + 0.15, 0.3, 0.15, "pb_white")
    flat(m, [(FX0, ZS), (FX1, ZS), (FX1, zf), (FX0, zf)], FT)
    LX = (OX0 + OX1) / 2
    for i in range(int((OX1 - OX0 - 1.0) // 1.6)):                            # 틀 위 띠의 오목한 네모 줄 (가운데 글자 자리는 비움)
        x = OX0 + 1.3 + i * 1.6
        if abs(x - LX) < 4.4:
            continue
        m.box(P3((x, zf), 10.0), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), 0.45, 0.45, 0.03, "pj_dark")
    # 구멍 안: 옆벽, 안 끝 어두운 유리, 천장, 가운데 높이 검은 다리, 흰 기둥
    wall_face(m, (OX0, zb), (OX0, zf), 0.0, OT, B)
    wall_face(m, (OX1, zf), (OX1, zb), 0.0, OT, B)
    # 12/06 사용자 사진 (중앙도서관 정면): 안 끝은 벽돌 벽 + 다리 뒤 2층 유리띠, 1층 오른쪽 유리문·창, 왼쪽 뒤로 뚫린 어두운 통로
    wall_face(m, (OX1, zb), (OX0, zb), 0.0, OT, B)
    gl = lambda x0, x1, y0, y1: wall_face(m, (x1, zb + 0.03), (x0, zb + 0.03), y0, y1, "pe_glass", [(0, 0), ((x1 - x0) / GLASS_U, 0), ((x1 - x0) / GLASS_U, (y1 - y0) / GLASS_FLOOR), (0, (y1 - y0) / GLASS_FLOOR)])
    gl(OX0 + 0.6, OX1 - 0.6, 5.9, 8.2)
    gl(27.0, 29.8, 0.75, 3.5)
    gl(30.3, 32.4, 1.7, 3.3)
    wall_face(m, (23.0, zb + 0.03), (OX0 + 0.8, zb + 0.03), 0.75, 3.9, "pj_dark", U4)
    # 안 넓은 계단 (다섯 단 0.15m, 디딤 0.4m) 과 0.75m 단 위 바닥
    for k in range(5):
        zk0 = zf - k * 0.4; zk1 = zb if k == 4 else zf - (k + 1) * 0.4
        m.box(P3((LX, zk1), -0.6), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), OX1 - OX0, 0.6 + (k + 1) * 0.15, zk0 - zk1, "pb_stone")
    # 다리 앞 LED 현수막 + 위 난간, 아래 흰 띠 세 겹 (뒤로 물러나며)
    wall_face(m, (OX1 - 0.6, ZS + 0.42), (OX0 + 0.6, ZS + 0.42), 4.45, 5.75, "pn_led", [(1, 0), (0, 0), (0, 1), (1, 1)])     # 다리 앞면 = ZS + 0.4
    m.box(P3((LX, ZS + 0.2), 6.55), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), OX1 - OX0 - 1.2, 0.06, 0.06, "pj_dark")
    for i in range(int((OX1 - OX0 - 1.2) // 1.5) + 1):
        m.box(P3((OX0 + 0.6 + i * 1.5, ZS + 0.2), 5.6), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), 0.05, 0.95, 0.05, "pj_dark")
    for i, (y, w) in enumerate(((4.3, 0.8), (4.0, 1.6), (3.72, 2.4))):
        m.box(P3((LX, ZS - 0.7 - i * 0.4), y), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), OX1 - OX0 - w, 0.28, 1.0, "pb_white")
    # "중앙도서관" 흰 글자 (틀 위 띠 가운데)
    letters(m, "중앙도서관", (LX, zf + 0.01), (-1.0, 0.0), (0.0, 1.0), 0.0, 10.95, 1.3, "pb_white", gap=0.25, horiz=True)
    # 앞 화단: 벽돌 낮은 담 위 생울타리 (서쪽은 도서관 문 앞 x 5~9 를 비움)
    for x0, x1 in ((XA + 0.5, 5.0), (9.0, FX0 - 0.6), (FX1 + 0.6, XB - 0.5)):
        hedge_bed(m, x0, x1, ZS + 0.3, ZS + 1.7)
    flat(m, [(OX0, zb), (OX1, zb), (OX1, zf), (OX0, zf)], OT, "pj_dark", down=True)
    m.box(P3(((OX0 + OX1) / 2, ZS - 1.0), 4.6), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), OX1 - OX0, 1.0, 1.4, "pj_dark")
    for i in range(12):
        a0, a1 = 2 * math.pi * i / 12, 2 * math.pi * (i + 1) / 12
        cxz = (31.6, zf - 0.5)
        p0 = (cxz[0] + 0.35 * math.cos(a0), cxz[1] + 0.35 * math.sin(a0)); p1 = (cxz[0] + 0.35 * math.cos(a1), cxz[1] + 0.35 * math.sin(a1))
        m.quad([P3(p0, 0), P3(p1, 0), P3(p1, OT), P3(p0, OT)], U4, "pb_white", np.array([math.cos((a0 + a1) / 2), 0, math.sin((a0 + a1) / 2)]))
    # 지붕 남쪽 끝: 벽돌 탑 (입면 0.29~0.34) + 시계판 탑 (0.35~0.41, 31m) + 뒤 낮은 옥탑
    def block(x0, x1, z0, z1, y0, y1, dots=None):
        wall([(x0, z0), (x1, z0), (x1, z1), (x0, z1), (x0, z0)], y0, y1, (), None, dots)
        flat(m, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], y1)
    block(9.4, 12.2, ZS - 4.0, ZS, H - 0.6, 26.0)
    block(12.8, 16.6, ZS - 4.0, ZS, H - 0.6, 30.9)
    block(3.0, 9.4, ZS - 8.0, ZS - 3.0, H - 0.6, 23.3)
    wall_face(m, (16.6, ZS + 0.02), (12.8, ZS + 0.02), 26.6, 30.4, "pj_clock", [(1, 0), (0, 0), (0, 1), (1, 1)])
    m.box(P3((16.45, ZS), H - 0.6), np.array([0, 0, -1.0]), np.array([1.0, 0, 0]), 0.3, 30.9 - H + 0.6, 0.12, "pb_white")   # 시계탑 동쪽 흰 모서리
    m.box(P3((10.8, ZS), 23.2), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), 1.6, 1.6, 0.05, "pe_blue")                # 학교 상징 (파란 판)
    # 동쪽 낮은 날개 (3층, 가운데 유리 아트리움) 과 서쪽 별채
    EW, ZA0, ZA1 = 11.0, -73.0, -64.0
    wing = [W(1.1, 4.0), W(4.6, 4.0), W(8.1, 4.0)]
    wall([(XB, -84.5), (68.0, -84.5), (68.0, ZA0)], 0.0, EW, wing, dots=None)
    wall_face(m, (68.0, ZA0), (68.0, ZA1), 0.0, EW, "pe_glass", [(0, 0), ((ZA1 - ZA0) / GLASS_U, 0), ((ZA1 - ZA0) / GLASS_U, EW / GLASS_FLOOR), (0, EW / GLASS_FLOOR)])
    wall([(68.0, ZA1), (68.0, -56.0), (XB, -56.0)], 0.0, EW, wing, dots=None)
    flat(m, [(XB, -84.5), (68.0, -84.5), (68.0, -56.0), (XB, -56.0)], EW - 0.6)
    wall([(-13.5, -66.0), (-13.5, -75.0), (XA, -75.0)], 0.0, 7.6, [W(1.1, 3.6), W(4.4, 3.6)], dots=None)
    wall([(XA, -66.0), (-13.5, -66.0)], 0.0, 7.6, [W(1.1, 3.6), W(4.4, 3.6)], dots=None)
    flat(m, [(-13.5, -75.0), (XA, -75.0), (XA, -66.0), (-13.5, -66.0)], 7.0)
    outline = [(XA, ZN - 1.0), (XB, ZN - 1.0), (XB, -85.5), (69.0, -85.5), (69.0, -55.5), (XB, -55.5), (XB, ZS + 1.0), (FX1, ZS + 1.0), (FX1, zf + 0.5),
               (FX0, zf + 0.5), (FX0, ZS + 1.0), (XA, ZS + 1.0), (XA, -66.0), (-14.0, -66.0), (-14.0, -75.0), (XA, -75.0)]
    return [[float(x - OFF[0]), float(z - OFF[2])] for x, z in outline]


def geng(m):
    """공학관 G동 (평면은 위성 사진 / OSM, 벽은 드론 사진 webphotos/eng_g.jpg · r_g 와 VR KPU_eg_e):
    ㄱ자. 서쪽 날개 3층 (1·2층 흰 띠 + 긴 유리띠 + 파란 가로 난간, 3층 짙은 갈색 나무 판), 동쪽 덩어리 4층 (붉은 벽돌 + 짝 창, 4층 나무 판),
    남쪽 이음목에 들어간 현관과 겹친 발코니, 이음목 뒤 둥근 끝 벽돌 탑, 낮은 물매 금속 모임지붕. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    O = np.array([75.4, -55.4]); EX = np.array([40.2, 1.5]) / np.hypot(40.2, 1.5); NZ = np.array([EX[1], -EX[0]])   # 남쪽 변을 따라 a(동), b(북)
    L = lambda a, b: O + a * EX + b * NZ
    E3, S3 = np.array([EX[0], 0, EX[1]]), np.array([-NZ[0], 0, -NZ[1]])
    AW, AJ, AE, BW, BE = 19.0, 25.4, 40.3, 14.1, 41.1          # 서쪽 날개 끝, 동쪽 날개 서쪽 변, 동쪽 끝, 서쪽 날개 깊이, 동쪽 날개 길이
    HW, HE, FL = 12.6, 16.8, 4.2
    SIDE_U = 13.5                                              # 나무 판 그림 한 장 = 창 세 칸 폭 (m)
    WIN = lambda y: (y, y + 1.9, 3.6, 2.4, "pg_win", 0)
    face = lambda a, b, y0, y1, mat, uv=None: wall_face(m, a, b, y0, y1, mat, uv)

    def side(pts, y0, y1):
        """나무 판 층 (창 포함 그림, 길이 따라 이어지게) + 아래 내민 구리빛 턱 + 위 금속 갓"""
        s = 0.0
        for a, b in zip(pts, pts[1:]):
            n_ = np.linalg.norm(b - a)
            face(a, b, y0, y1, "pg_side", [(s / SIDE_U, 0), ((s + n_) / SIDE_U, 0), ((s + n_) / SIDE_U, 1), (s / SIDE_U, 1)])
            t = (b - a) / n_; t3 = np.array([t[0], 0, t[1]]); n3 = np.array([t[1], 0, -t[0]])
            m.box(P3((a + b) / 2, y0 - 0.25), t3, n3, n_ + 0.6, 0.25, 0.3, "pg_ledge")
            m.box(P3((a + b) / 2, y1 - 0.15), t3, n3, n_ + 0.2, 0.15, 0.1, "pg_metal")
            s += n_

    def hip(a0, a1, b0, b1, y, slope=0.27):
        """낮은 물매 모임지붕 (긴 쪽으로 용마루). 골함석 줄은 물 흐르는 쪽으로"""
        h = min(a1 - a0, b1 - b0) / 2; r = y + h * slope
        if a1 - a0 >= b1 - b0:
            R1, R2 = P3(L(a0 + h, (b0 + b1) / 2), r), P3(L(a1 - h, (b0 + b1) / 2), r)
            faces = [((a0, b0), (a1, b0), R2, R1, -NZ), ((a1, b1), (a0, b1), R1, R2, NZ), ((a1, b0), (a1, b1), R2, R2, EX), ((a0, b1), (a0, b0), R1, R1, -EX)]
        else:
            R1, R2 = P3(L((a0 + a1) / 2, b0 + h), r), P3(L((a0 + a1) / 2, b1 - h), r)
            faces = [((a1, b0), (a1, b1), R2, R1, EX), ((a0, b1), (a0, b0), R1, R2, -EX), ((a0, b0), (a1, b0), R1, R1, -NZ), ((a1, b1), (a0, b1), R2, R2, NZ)]
        for p, q, s_, t_, d in faces:
            pts = [P3(L(*p), y), P3(L(*q), y), s_, t_]
            tt = np.array([d[1], -d[0]])
            m.quad(pts, [((x[0] * tt[0] + x[2] * tt[1]) / 2.0, (x[0] * d[0] + x[2] * d[1]) / 2.0) for x in pts], "pg_metal", np.array([d[0], 1.0, d[1]]))

    # 서쪽 날개: 남쪽 = 1·2층 유리띠 + 흰 띠 + 파란 난간 (남서 모서리만 벽돌 기둥), 서·북 = 벽돌, 3층 나무 판
    s0, s1 = L(AW, 0), L(1.2, 0)
    for y0, y1, mat in ((0.0, 0.3, "pb_white"), (0.3, 3.0, "pa_glass"), (3.0, 4.4, "pb_white"), (4.4, 6.6, "pa_glass"), (6.6, FL * 2, "pb_white")):
        n_ = AW - 1.2
        face(s0, s1, y0, y1, mat, None if mat != "pa_glass" else [(0, 0), (n_ / ADM["GLU"], 0), (n_ / ADM["GLU"], 1), (0, 1)])
    for y in (1.1, 2.0, 5.1, 5.9):
        m.box(P3(L((AW + 1.2) / 2, 0), y), -E3, S3, AW - 1.2, 0.09, 0.3, "pe_blue")
    brick_wall(m, [L(1.2, 0), L(0, 0), L(0, BW)], 0.0, FL * 2, (), cap=None)
    brick_wall(m, [L(0, BW), L(AW, BW)], 0.0, FL * 2, (WIN(1.0), WIN(5.2)), cap=None)
    side([L(AW, 0), L(0, 0), L(0, BW), L(AW, BW)], FL * 2, HW)
    hip(0, AW, 0, BW, HW - 0.5)
    # 동쪽 덩어리 (이음목 + 동쪽 날개): 벽돌 1~3층, 4층 나무 판. 남쪽 이음목에 들어간 현관 (a 20.5~25, 깊이 2.5, 높이 11)
    RA0, RA1, RD, RH = 20.5, 25.0, 2.5, 11.0
    rows = (WIN(1.0), WIN(5.2), WIN(9.4))
    brick_wall(m, [L(AE, 0), L(RA1, 0)], 0.0, FL * 3, rows, cap=None)
    brick_wall(m, [L(RA0, 0), L(AW, 0)], 0.0, FL * 3, (), cap=None)
    face(L(RA1, 0), L(RA0, 0), RH, FL * 3, "pb_brick")
    brick_wall(m, [L(AW, BW), L(AJ, BW), L(AJ, BE), L(AE, BE), L(AE, 0)], 0.0, FL * 3, rows, cap=None)
    face(L(AW, 0), L(AW, BW), FL * 2, FL * 3, "pb_brick")                   # 서쪽 날개 지붕 위로 드러난 이음목 서쪽 벽
    side([L(AE, 0), L(AW, 0), L(AW, BW), L(AJ, BW), L(AJ, BE), L(AE, BE), L(AE, 0)], FL * 3, HE)
    hip(AJ, AE, 0, BE, HE - 0.5)
    flat(m, [L(AW, 0), L(AJ, 0), L(AJ, BW), L(AW, BW)], HE - 0.6)
    # 현관 안: 벽돌 안벽, 1층 문, 2·3층 발코니 (바닥 판 + 앞 난간 아래 파랑 / 위 흰색), 천장
    face(L(RA1, RD), L(RA0, RD), 0.0, RH, "pb_brick")
    face(L(RA0, RD), L(RA0, 0), 0.0, RH, "pb_brick")
    face(L(RA1, 0), L(RA1, RD), 0.0, RH, "pb_brick")
    flat(m, [L(RA0, 0), L(RA1, 0), L(RA1, RD), L(RA0, RD)], RH, "pb_brick", down=True)
    rm = L((RA0 + RA1) / 2, RD - 0.02)
    m.quad([P3(rm - EX * 1.3, 0), P3(rm + EX * 1.3, 0), P3(rm + EX * 1.3, 3.0), P3(rm - EX * 1.3, 3.0)], U4, "pj_dark", S3)
    for k, rail in ((1, "pe_blue"), (2, "pb_white")):
        y = FL * k
        m.quad([P3(rm - EX * 1.6, y + 0.3), P3(rm + EX * 1.6, y + 0.3), P3(rm + EX * 1.6, y + 2.9), P3(rm - EX * 1.6, y + 2.9)],
               [(0, 0), (1.15, 0), (1.15, 1), (0, 1)], "pa_glass", S3)
        m.box(P3(L((RA0 + RA1) / 2, RD), y - 0.2), -E3, S3, RA1 - RA0, 0.3, RD, "pb_white")
        for dy in (0.35, 0.7, 1.05):
            m.box(P3(L((RA0 + RA1) / 2, 0.1), y + dy), -E3, S3, RA1 - RA0, 0.07, 0.06, rail)
    # 이음목 뒤 둥근 끝 벽돌 탑 (서쪽 끝 반원, 서쪽 날개 지붕 위로)
    c, r = np.array([15.3, 11.3]), 2.8
    tower = [L(22.0, c[1] - r)] + [L(c[0] + r * math.cos(th), c[1] + r * math.sin(th)) for th in np.radians(np.linspace(-90, -270, 13))] + [L(22.0, c[1] + r)]
    brick_wall(m, tower, HW - 0.6, 15.4, ())
    flat(m, tower, 15.4 - 0.3)
    outline = [L(-1, -1), L(AE + 1, -1), L(AE + 1, BE + 1), L(AJ - 1, BE + 1), L(AJ - 1, BW + 1), L(-1, BW + 1)]
    return [[float(p[0] - OFF[0]), float(p[1] - OFF[2])] for p in outline]


def gymn(m):
    """체육관 (평면은 위성 사진 / OSM, 모양은 드론 사진 webphotos/gym.jpg): 동서로 걸친 둥근 지붕 (파랑·흰 줄 골함석, 위성에서 띠 폭 4.7m),
    남북 끝벽은 지붕 곡선 따라 끝나는 흰 가로 골판 (위쪽은 짙은 회색), 남쪽 끝벽에 굽은 띠 창·가운데 흰 판·유리 현관과 파란 차양,
    긴 옆벽에는 땅에서 처마로 휘어 오르는 파란 갈비 보. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    O = np.array([-70.6, -48.0]); EX = np.array([38.3, 1.5]) / np.hypot(38.3, 1.5); NZ = np.array([EX[1], -EX[0]])   # 남쪽 변을 따라 a(동), b(북)
    A, B = 38.3, 47.3
    L = lambda a, b: O + a * EX + b * NZ
    P = lambda a, b, y: P3(L(a, b), y)
    E3, S3 = np.array([EX[0], 0, EX[1]]), np.array([-NZ[0], 0, -NZ[1]])
    OV, OB, ON = 1.5, 2.5, 2.0                      # 옆 처마 내밈, 남·북 내밈
    yr = gym_yr                                     # 지붕 겉면 (꼭대기 15.6m, 벽 끝 11.6m: 정면 드론 사진을 편 그림에서)
    OS, FAS = yr(-OV), GYM["FAS"]                   # 처마 끝 높이, 지붕 앞 테두리 두께 (벽은 그 밑에서 끝난다)
    N = 24

    def end_wall(b, nrm, feats):
        """끝벽 (지붕 테두리 밑까지). 정면: 드론 사진을 편 그림 py_front 한 장 (0~16m). 뒷면: 흰 골판 + 위 3.5m 짙은 회색, 1층 창.
        hole: 실내(tuk_interiors gym) 로 드는 문 (a0, a1, 높이)"""
        hole = feats.get("hole")
        front = feats.get("front")
        cuts = sorted(set([A * i / N for i in range(N + 1)] + (list(hole[:2]) if hole else [])))
        for a0, a1 in zip(cuts, cuts[1:]):
            t0, t1 = yr(a0) - FAS, yr(a1) - FAS
            g0 = hole[2] if hole and hole[0] <= a0 and a1 <= hole[1] else 0.0
            if front:
                m.quad([P(a0, b, g0), P(a1, b, g0), P(a1, b, t1), P(a0, b, t0)],
                       [(a0 / A, g0 / 16), (a1 / A, g0 / 16), (a1 / A, t1 / 16), (a0 / A, t0 / 16)], "py_front", nrm)
                continue
            w0, w1 = t0 - 3.5, t1 - 3.5
            for ya, yb_, mat in (((g0, g0), (w0, w1), "py_white"), ((w0, w1), (t0, t1), "py_gray")):
                m.quad([P(a0, b, ya[0]), P(a1, b, ya[1]), P(a1, b, yb_[1]), P(a0, b, yb_[0])],
                       [(a0 / 2, ya[0] / 2), (a1 / 2, ya[1] / 2), (a1 / 2, yb_[1] / 2), (a0 / 2, yb_[0] / 2)], mat, nrm)
        d = nrm * 0.05
        def pane(a0, a1, y0, y1, mat="pa_glass", dd=d):
            m.quad([P(a0, b, y0) + dd, P(a1, b, y0) + dd, P(a1, b, y1) + dd, P(a0, b, y1) + dd], U4, mat, nrm)
        for a0 in feats.get("gf", ()):                                     # 1층 네모 창 (흰 틀)
            pane(a0 - 0.15, a0 + 3.65, 1.3, 5.45, "pb_white", d * 0.6)
            pane(a0, a0 + 3.5, 1.45, 5.3)
        if front:
            # 유리 현관 (사진: 폭 10.4m, 3.5m 내밈) + 파란 테 유리 차양 + 디딤 판. 가운데 3.6m 는 실내로 드는 문 (열림)
            a0, a1, dp, hh = 18.8, 29.2, 3.5, 3.4
            h0, h1 = hole[0], hole[1]
            q = lambda a, e, y: P(a, b, y) + nrm * e
            for pts, nn in (((q(a0, dp, 0), q(h0, dp, 0), q(h0, dp, hh), q(a0, dp, hh)), nrm), ((q(h1, dp, 0), q(a1, dp, 0), q(a1, dp, hh), q(h1, dp, hh)), nrm),
                            ((q(h0, dp, hole[2]), q(h1, dp, hole[2]), q(h1, dp, hh), q(h0, dp, hh)), nrm),
                            ((q(a0, 0, 0), q(a0, dp, 0), q(a0, dp, hh), q(a0, 0, hh)), -E3),
                            ((q(a1, dp, 0), q(a1, 0, 0), q(a1, 0, hh), q(a1, dp, hh)), E3)):
                m.quad(list(pts), [(0, 0), (2, 0), (2, 1), (0, 1)], "pa_glass", nn)
            ac = (a0 + a1) / 2
            m.box(P(ac, b, hh), E3, nrm, a1 - a0 + 1.4, 0.15, dp + 1.0, "pa_glass")
            for e0, w_, dd_ in ((dp + 0.8, a1 - a0 + 1.6, 0.2),):
                m.box(P(ac, b, hh - 0.2) + nrm * e0, E3, nrm, w_, 0.55, dd_, "pe_blue")          # 차양 앞 파란 테
            for x_ in (a0 - 0.7, a1 + 0.7):
                m.box(P(x_, b, hh - 0.2), nrm, E3, dp + 1.0, 0.55, 0.2, "pe_blue")                # 차양 옆 파란 테
            m.box(P(ac, b, 0), E3, nrm, a1 - a0 + 4.0, 0.25, dp + 2.5, "pb_stone")
        if feats.get("door"):
            pane(17.5, 20.8, 0.0, 3.0, "pj_dark")

    end_wall(0.0, S3, dict(front=True, hole=(22.2, 25.8, 3.0)))
    end_wall(B, -S3, dict(gf=(4.0, 8.5, 29.5, 34.0), door=True))
    # 긴 옆벽: 처마까지 흰 골판, 1층 창 줄
    y0e = yr(0.0) - FAS
    for a, nrm, sgn in ((0.0, -E3, 1), (A, E3, -1)):
        pts = [P(a, 0, 0), P(a, B, 0), P(a, B, y0e), P(a, 0, y0e)]
        m.quad(pts, [(0, 0), (B / 2, 0), (B / 2, y0e / 2), (0, y0e / 2)], "py_white", nrm)
        for k in range(6):
            bb = 4.0 + k * 7.5
            m.quad([P(a, bb, 0.75) + nrm * 0.03, P(a, bb + 3.3, 0.75) + nrm * 0.03, P(a, bb + 3.3, 3.75) + nrm * 0.03, P(a, bb, 3.75) + nrm * 0.03], U4, "pb_white", nrm)
            m.quad([P(a, bb + 0.15, 0.9) + nrm * 0.05, P(a, bb + 3.15, 0.9) + nrm * 0.05, P(a, bb + 3.15, 3.6) + nrm * 0.05, P(a, bb + 0.15, 3.6) + nrm * 0.05], U4, "pa_glass", nrm)
        # 파란 갈비 보: 땅(벽에서 3.2m) 에서 처마로 휘어 오르는 2차 곡선
        for k in range(8):
            bb = 2.5 + k * (B - 5.0) / 7
            p0, p1, p2 = np.array([-3.2, 0.0]), np.array([-3.0, 7.0]), np.array([0.3 - OV * 0.3, OS + 0.4])
            pts = [(1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t * t * p2 for t in np.linspace(0, 1, 7)]
            pts = [P(a + sgn * p_[0], bb, p_[1]) for p_ in pts]
            for p_, q_ in zip(pts, pts[1:]):
                bar(m, p_, q_, 0.45, "pe_blue")
    # 지붕: 겉 (파랑·흰 줄, 골은 곡선 따라), 안 (회색), 앞뒤·옆 은빛 테두리
    b0, b1 = -OB, B + ON
    arc = [(-OV + (A + 2 * OV) * i / N) for i in range(N + 1)]
    for a0, a1 in zip(arc, arc[1:]):
        y0, y1 = yr(a0), yr(a1)
        pts = [P(a0, b0, y0), P(a1, b0, y1), P(a1, b1, y1), P(a0, b1, y0)]
        nn = np.cross(pts[1] - pts[0], pts[3] - pts[0]); nn = nn if nn[1] > 0 else -nn
        m.quad(pts, [(a0 / 4, b0 / 9.4), (a1 / 4, b0 / 9.4), (a1 / 4, b1 / 9.4), (a0 / 4, b1 / 9.4)], "py_roof", nn)
        m.quad([p - np.array([0, FAS, 0]) for p in pts], [(0, 0), (1, 0), (1, 1), (0, 1)], "pb_roof", -nn)
        for bb, nrm in ((b0, S3), (b1, -S3)):
            m.quad([P(a0, bb, y0 - FAS), P(a1, bb, y1 - FAS), P(a1, bb, y1 + 0.05), P(a0, bb, y0 + 0.05)], U4, "pb_roof", nrm)
    for a, nrm in ((-OV, -E3), (A + OV, E3)):
        m.quad([P(a, b0, OS - FAS), P(a, b1, OS - FAS), P(a, b1, OS + 0.05), P(a, b0, OS + 0.05)], U4, "pb_roof", nrm)
    outline = [L(-4.0, -3.0), L(A + 4.0, -3.0), L(A + 4.0, B + 2.5), L(-4.0, B + 2.5)]
    return [[float(p[0] - OFF[0]), float(p[1] - OFF[2])] for p in outline]


def load_footprints():
    """tuk_procbld 가 쓴 다시 지은 건물 외곽선 (원본 좌표 xz)"""
    p = os.path.join(OUT, "footprints.json")
    return {k: np.array(v) for k, v in json.load(open(p, encoding="utf-8")).items()} if os.path.exists(p) else {}


RES = 0.5          # 외곽선 격자 (m)


def trace(M):
    """격자 마스크 바깥 경계 (픽셀 모서리 꼭짓점, 가장 긴 고리, 한 줄로 이어진 점은 뺀다)"""
    nxt = {}
    H_, W_ = M.shape
    f = lambda i, j: 0 <= i < H_ and 0 <= j < W_ and M[i, j]
    for i, j in zip(*np.nonzero(M)):
        if not f(i - 1, j): nxt[(j, i)] = (j + 1, i)
        if not f(i, j + 1): nxt[(j + 1, i)] = (j + 1, i + 1)
        if not f(i + 1, j): nxt[(j + 1, i + 1)] = (j, i + 1)
        if not f(i, j - 1): nxt[(j, i + 1)] = (j, i)
    loops, left = [], set(nxt)
    while left:
        s = left.pop(); L = [s]; p = nxt[s]
        while p != s:
            L.append(p); left.discard(p); p = nxt[p]
        loops.append(L)
    L = max(loops, key=len)
    return dejog([L[k] for k in range(len(L)) if (L[k - 1][0] == L[k][0]) != (L[k][0] == L[(k + 1) % len(L)][0])])


def dejog(L, short=3):
    """직각 외곽선에서 짧은(short 칸 미만) 어긋남 계단을 편다: 짧은 변 양옆 변이 같은 방향이면 짧은 쪽 이웃을 긴 쪽 줄에 맞춘다"""
    L = [np.array(p, float) for p in L]
    while len(L) > 4:
        n = len(L); done = True
        for k in range(n):
            p0, p1, p2, p3 = L[k - 1], L[k], L[(k + 1) % n], L[(k + 2) % n]
            d0, d1, d2 = p1 - p0, p2 - p1, p3 - p2
            if np.abs(d1).sum() < short and np.dot(d0, d2) > 0:
                if np.abs(d2).sum() < np.abs(d0).sum():
                    L[(k + 1) % n] = p1.copy(); L[(k + 2) % n] = p3 - d1     # 뒤 변을 앞 변 줄로
                else:
                    L[k] = p2.copy(); L[k - 1] = p0 + d1                        # 앞 변을 뒤 변 줄로
                L = [L[i] for i in range(n) if not (np.allclose(L[i], L[i - 1]))]
                n = len(L)
                L = [L[i] for i in range(n) if abs((L[i] - L[i - 1])[0] * (L[(i + 1) % n] - L[i])[1] - (L[i] - L[i - 1])[1] * (L[(i + 1) % n] - L[i])[0]) > 1e-9]
                done = False
                break
        if done:
            break
    return [tuple(p) for p in L]


def footprint(osm_poly):
    """브이월드 지붕을 건물 축에 맞춘 격자에 칠해 꺾인 외곽선을 얻는다 (OSM 은 네모 하나뿐이라).
    돌려줌: 외곽선 (원본 좌표 xz), 본 지붕 높이, 옥탑 상자들 [(네 점, 높이)]"""
    from PIL import ImageDraw, ImageFilter
    import tuk_facades as TF
    _, V, _, F = VP.load_obj(os.path.join(RAW, "vworld", "vworld_rt.obj"))
    P = np.asarray(osm_poly, float)
    e = max((P[(i + 1) % len(P)] - P[i] for i in range(len(P))), key=np.linalg.norm)
    a0 = math.atan2(e[1], e[0])
    c0 = P.mean(0)
    roofs, hs = [], []
    for _, _, tri in F:
        Q = V[[k[0] for k in tri]]
        c = Q.mean(0)
        n = np.cross(Q[1] - Q[0], Q[2] - Q[0]); ln = np.linalg.norm(n)
        if ln < 1e-9 or n[1] / ln < 0.9 or c[1] < 12 or TF.poly_dist(c[0], c[2], P) > 8:
            continue
        roofs.append((Q[:, [0, 2]] - c0, c[1])); hs += [(c[1], ln / 2)]
    hs = np.array(hs)
    body = hs[hs[:, 0] < hs[hs[:, 1].argmax(), 0] + 1.5]                 # 가장 넓은 지붕 높이 언저리 = 본 지붕
    H = float((body[:, 0] * body[:, 1]).sum() / body[:, 1].sum())

    def raster(ang):
        ax = np.array([math.cos(ang), math.sin(ang)]); ay = np.array([-ax[1], ax[0]])     # 건물 긴 축, 짧은 축
        uvs = [(np.stack([Q @ ax, Q @ ay], 1), h) for Q, h in roofs]
        allu = np.concatenate([u for u, _ in uvs])
        lo = allu.min(0) - 3
        W_, H_ = (np.ptp(allu, 0) / RES + 12).astype(int)
        px = lambda p: ((p[0] - lo[0]) / RES, (p[1] - lo[1]) / RES)
        img, top = Image.new("L", (W_, H_)), Image.new("L", (W_, H_))
        for uv, h in sorted(uvs, key=lambda r: r[1]):
            if h <= H + 1.5:
                ImageDraw.Draw(img).polygon([px(p) for p in uv], fill=255)
            else:
                ImageDraw.Draw(top).polygon([px(p) for p in uv], fill=int(min(255, h * 8)))
        # 옥탑 자리는 본 지붕이 그 줄(가로 또는 세로) 양쪽에 있을 때만 건물로 (벽 줄에 걸친 옥탑은 메우고, 벽 밖으로 삐진 혹은 버린다)
        Bm, Pm = np.asarray(img) > 127, np.asarray(top) > 0
        betw = lambda A, k: np.logical_and(np.logical_or.accumulate(A, k), np.flip(np.logical_or.accumulate(np.flip(A, k), k), k))
        img = Image.fromarray(((Bm | (Pm & (betw(Bm, 0) | betw(Bm, 1)))) * 255).astype(np.uint8))
        # 삼각형 틈 메우기(2m 닫기) 뒤 가는 조각 지우기(1.5m 열기)
        img = img.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.MaxFilter(3))
        M = np.asarray(img) > 127
        L = trace(M)
        fit = Image.new("L", img.size); ImageDraw.Draw(fit).polygon([tuple(p) for p in L], fill=255)
        miss = int(((np.asarray(fit) > 127) != M).sum())          # 지붕과 어긋난 칸 수 + 꺾인 점마다 벌점
        return miss + 8 * len(L), L, top, lo, ax, ay

    # 브이월드 지붕은 OSM 과 몇 도 어긋나 있다: 꺾인 점이 가장 적은 축(= 벽이 격자에 딱 맞는 축)을 찾는다
    _, L, top, lo, ax, ay = min((raster(a0 + math.radians(d)) for d in np.arange(-6, 6.01, 0.25)), key=lambda r: r[0])
    back = lambda x, y: c0 + (lo[0] + x * RES) * ax + (lo[1] + y * RES) * ay
    out = [back(x, y) for x, y in L]
    pents = []
    T_ = np.asarray(top.filter(ImageFilter.MinFilter(3)).filter(ImageFilter.MaxFilter(3)), np.uint8)
    seen = np.zeros(T_.shape, bool)
    for i, j in zip(*np.nonzero(T_)):       # 옥탑: 이어진 덩어리마다 축에 맞춘 상자
        if seen[i, j]:
            continue
        st, comp = [(i, j)], []
        seen[i, j] = True
        while st:
            a, b = st.pop(); comp.append((a, b))
            for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                p, q = a + da, b + db
                if 0 <= p < T_.shape[0] and 0 <= q < T_.shape[1] and T_[p, q] and not seen[p, q]:
                    seen[p, q] = True; st.append((p, q))
        if len(comp) * RES * RES < 6:
            continue
        cc = np.array(comp)
        y0, x0 = cc.min(0); y1, x1 = cc.max(0) + 1
        h = float(np.median([T_[a, b] for a, b in comp])) / 8
        pents.append(([back(x0, y0), back(x1, y0), back(x1, y1), back(x0, y1)], h))
    return out, H, pents


def plain_box(m, Q, y0, y1, mat_wall, mat_top):
    """외곽선 Q (방 xz) 를 y0~y1 로 세운 창 없는 덩어리 (옥탑)"""
    up = np.array([0.0, 1.0, 0.0])
    for i in range(len(Q)):
        a, b = np.array([Q[i][0], 0, Q[i][1]]), np.array([Q[(i + 1) % len(Q)][0], 0, Q[(i + 1) % len(Q)][1]])
        t = (b - a) / np.linalg.norm(b - a); n = np.array([t[2], 0.0, -t[0]])
        pts = [a + up * y0, b + up * y0, b + up * y1, a + up * y1]
        m.quad(pts, [((p @ t) / BRICK_U, p[1] / BRICK_V) for p in pts], mat_wall, n)
    pts = [np.array([q[0], y1, q[1]]) for q in Q]
    m.quad(pts, [(p[0] / 4, p[2] / 4) for p in pts], mat_top, up)


def ccw_fix(Q):
    area = sum(Q[i][0] * Q[(i + 1) % len(Q)][1] - Q[(i + 1) % len(Q)][0] * Q[i][1] for i in range(len(Q)))
    return Q[::-1] if area < 0 else Q          # 법선 (t.z, -t.x) 가 바깥을 보게 (이 좌표에서 넓이 부호가 음수인 돌기 방향)



PQ = dict(A=21.3, H=20.0, FLR=174)       # 공학관 P동 남쪽 면 (사진으로 편 폭·높이 m), 층 간격 (편 그림 px)


def p_front():
    """공학관 P동 남쪽 면 그림: 드론 사진 webphotos/eng_p.jpg 를 벽 귀퉁이 넷으로 원근 펴기 (40px/m).
    오른쪽 귀퉁이 아래는 앞 창업보육센터에 가려 사진에 없다: 세로 소실점과 가로 소실점(지붕 테두리 · 창 윗선)으로 구했다.
    가린 자리 (10m 오른쪽, 7.4m 아래) 는 한 층 (174px) 위 줄로 차례로 메운다"""
    im = Image.open(os.path.join(RAW, "webphotos", "eng_p.jpg")).convert("RGB"); s_ = im.size[0] / 2212
    A, H = PQ["A"], PQ["H"]
    src = [(0, 0), (A, 0), (A, H), (0, H)]
    dst = [(535, 1433), (1383.5, 1214.8), (1451, 486), (454, 573)]      # 사진(2212 폭 기준) 귀퉁이: 땅 왼쪽, 땅 오른쪽(계산), 지붕 테두리 오른쪽·왼쪽
    M = []
    for (x, y), (u, v) in zip(src, dst):
        u, v = u * s_, v * s_
        M += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
    Hm = np.linalg.svd(np.array(M, float))[2][-1].reshape(3, 3)
    PPM = 40
    W, Ht = int(A * PPM), int(H * PPM)
    ga, gy = np.meshgrid((np.arange(W) + 0.5) / PPM, H - (np.arange(Ht) + 0.5) / PPM)
    q = np.stack([ga, gy, np.ones_like(ga)], -1) @ Hm.T
    ph = np.asarray(im, np.float32)
    u = np.clip(q[..., 0] / q[..., 2], 0, ph.shape[1] - 2); v = np.clip(q[..., 1] / q[..., 2], 0, ph.shape[0] - 2)
    u0, v0 = u.astype(int), v.astype(int); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
    out = (ph[v0, u0] * (1 - fu) + ph[v0, u0 + 1] * fu) * (1 - fv) + (ph[v0 + 1, u0] * (1 - fu) + ph[v0 + 1, u0 + 1] * fu) * fv
    for r in range(505, Ht):
        out[r, 405:] = out[r - PQ["FLR"], 405:]
    out[:, :15] = out[:, 16:17]                         # 맨 왼쪽 0.4m 는 사진의 건물 옆 바닥·틈: 흰 모서리 틀로
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def engp(m):
    """공학관 P동 (평면은 OSM, 벽은 드론 사진 webphotos/eng_p.jpg): 4층 회색 금속 판 상자 (남서 모서리 초록 유리 띠, 창 두 줄),
    남쪽 면은 사진을 편 그림 한 장, 옆·뒤는 그 그림의 창 한 줄 칸을 이어 붙임. 동쪽 끝에 남쪽으로 3m 내민 파란 계단 탑 (지붕 위로 한 층 더, 꼭대기 안테나),
    지붕에 실외기 다섯. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    O = np.array([197.2, -18.4]); EX = np.array([29.3, 1.1]) / np.hypot(29.3, 1.1); NZ = np.array([EX[1], -EX[0]])   # 남쪽 변을 따라 a(동), b(북)
    L = lambda a, b: O + a * EX + b * NZ
    E3, S3 = np.array([EX[0], 0, EX[1]]), np.array([-NZ[0], 0, -NZ[1]])
    A, B, A1, H = 29.3, 28.4, PQ["A"], PQ["H"]
    TB0, TB1, TH = -3.0, 6.0, 23.6                      # 탑: 남북 (b), 높이
    face = lambda a, b, y0, y1, mat, uv: wall_face(m, a, b, y0, y1, mat, uv)
    bay = lambda a, b, y0=0.0, y1=H: face(a, b, y0, y1, "pq_bay", [(0, y0 / H), (np.linalg.norm(b - a) / 9.0, y0 / H), (np.linalg.norm(b - a) / 9.0, y1 / H), (0, y1 / H)])
    blue = lambda a, b, y0, y1: face(a, b, y0, y1, "pq_blue", [(0, y0 / 1.1), (np.linalg.norm(b - a) / 2, y0 / 1.1), (np.linalg.norm(b - a) / 2, y1 / 1.1), (0, y1 / 1.1)])
    face(L(A1, 0), L(0, 0), 0.0, H, "pq_front", [(1, 0), (0, 0), (0, 1), (1, 1)])
    # 서쪽: 남쪽 끝 4.8m 는 모서리를 감는 유리 띠 (사진 왼쪽 띠), 나머지는 창 칸
    face(L(0, 0), L(0, 4.8), 0.0, H, "pq_front", [(0, 0), (4.8 / A1, 0), (4.8 / A1, 1), (0, 1)])
    bay(L(0, 4.8), L(0, B))
    bay(L(0, B), L(A, B))
    bay(L(A, B), L(A, TB1))
    flat(m, [L(0, 0), L(A1, 0), L(A1, TB1), L(A, TB1), L(A, B), L(0, B)], H - 0.4)
    # 파란 계단 탑
    blue(L(A, TB0), L(A1, TB0), 0.0, TH)
    blue(L(A1, TB0), L(A1, 0), 0.0, TH)
    blue(L(A1, 0), L(A1, TB1), H - 0.4, TH)
    blue(L(A1, TB1), L(A, TB1), H - 0.4, TH)
    blue(L(A, TB1), L(A, TB0), 0.0, TH)
    flat(m, [L(A1, TB0), L(A, TB0), L(A, TB1), L(A1, TB1)], TH)
    for y in (5.0, 9.4, 13.8, 18.2):            # 탑 서쪽 작은 창
        m.box(P3(L(A1, -1.5), y), S3, -E3, 0.7, 0.8, 0.04, "pj_dark")
    for k in range(5):                                          # 안테나 (흰 원통 대신 각기둥)
        m.box(P3(L(A1 + 1.0 + k * 1.6, TB0 + 0.8 + (k % 2) * 0.6), TH), E3, S3, 0.5, 2.6, 0.5, "pb_white")
    for k in range(5):                                          # 지붕 실외기
        m.box(P3(L(7.0 + k * 2.4, 1.6), H - 0.4), E3, S3, 1.0, 1.7, 1.0, "pg_metal")
    outline = [L(-1, -1), L(A1, -1), L(A1, TB0 - 0.5), L(A + 1, TB0 - 0.5), L(A + 1, B + 1), L(-1, B + 1)]
    return [[float(p[0] - OFF[0]), float(p[1] - OFF[2])] for p in outline]



PC = dict(LW=40.2, H=10.0, TOP=12.6, NB=7.2, FLR=3.5, BAY=5.7)     # 창업보육센터 서쪽 면 길이·높이·북쪽 덩어리 끝·층 간격·창 간격 (m)


def c_front():
    """창업보육센터 서쪽 긴 면 그림: 드론 사진 webphotos/incub.jpg (1400 폭 기준) 을 원근 펴기 (30px/m, 0~12.6m).
    귀퉁이: 북쪽 끝 (P동 쪽) 과 남쪽 모서리의 지붕 테두리·땅. 북쪽 땅 점은 가로 소실점(테두리·2층 창 윗선)과 왼쪽 모서리 선으로 구했다.
    앞 나무에 가린 2층 자리는 같은 줄의 창 간격(5.7m) 만큼 옆 칸에서, 1층은 한 층(4.1m) 위 줄에서 가져온다"""
    im = Image.open(os.path.join(RAW, "webphotos", "incub.jpg")).convert("RGB"); s_ = im.size[0] / 1400
    LW, H, TOP, PPM = PC["LW"], PC["H"], PC["TOP"], 30
    src = [(0, 0), (LW, 0), (LW, H), (0, H)]
    dst = [(163.2, 592.6), (1142, 790), (1154, 478), (158, 433.4)]
    M = []
    for (x, y), (u, v) in zip(src, dst):
        u, v = u * s_, v * s_
        M += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
    Hm = np.linalg.svd(np.array(M, float))[2][-1].reshape(3, 3)
    W, Ht = int(LW * PPM), int(TOP * PPM)
    ga, gy = np.meshgrid((np.arange(W) + 0.5) / PPM, TOP - (np.arange(Ht) + 0.5) / PPM)
    q = np.stack([ga, gy, np.ones_like(ga)], -1) @ Hm.T
    ph = np.asarray(im, np.float32)
    u = np.clip(q[..., 0] / q[..., 2], 0, ph.shape[1] - 2); v = np.clip(q[..., 1] / q[..., 2], 0, ph.shape[0] - 2)
    u0, v0 = u.astype(int), v.astype(int); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
    out = (ph[v0, u0] * (1 - fu) + ph[v0, u0 + 1] * fu) * (1 - fv) + (ph[v0 + 1, u0] * (1 - fu) + ph[v0 + 1, u0 + 1] * fu) * fv
    r, g, b = out[..., 0], out[..., 1], out[..., 2]
    tree = ((g > r + 5) & (g > b + 30)) | ((g > b + 60) & (g > r - 15)) | ((r > g + 20) & (r > b + 15) & (r + g + b < 420))   # 잎 (초록·노랑) 과 붉은 잎 나무
    tree = box_blur(tree.astype(np.float32), 3) > 0.05
    y2 = int((TOP - H + 0.9) * PPM); y1 = int((TOP - 5.0) * PPM)                   # 2층 (코핑 아래 ~ 5m), 1층 시작 줄
    P_ = int(PC["BAY"] * PPM)
    xs = np.arange(int(7.0 * PPM), int(30.9 * PPM))                 # 베이지 판 자리: 나무 없는 맨 남쪽 칸 (25~30.7m, 창 25.7m) 을 창 간격대로 되풀이
    yb = int((TOP - 8.7) * PPM)                                     # 코핑 띠 아래부터
    out[yb:y1, xs] = out[yb:y1, ((25.0 + (xs / PPM - 8.0) % PC["BAY"]) * PPM).astype(int)]
    for rr in range(y2, y1):
        bad = np.where(tree[rr])[0]
        bad = bad[(bad < xs[0]) | (bad > xs[-1])]
        for c in bad:
            for k in (1, -1, 2, -2, 3, -3, 4, -4, 5, -5):
                cc = c + k * P_
                if 0 <= cc < W and not tree[rr, cc]:
                    out[rr, c] = out[rr, cc]; break
    g0, g1 = int((TOP - 5.7) * PPM), int((TOP - 4.9) * PPM)   # 북쪽 회색 칸 창 아래 잎 끝 → 위 민 판 (7.6~8.4m)
    out[g0:g1, int(5.5 * PPM):int(7.0 * PPM)] = out[g0 - int(2.7 * PPM):g1 - int(2.7 * PPM), int(5.5 * PPM):int(7.0 * PPM)]
    F = int(PC["FLR"] * PPM)                                  # 1층 = 코핑 아래 2층 벽 (3.5m) 을 되풀이. 글자 자리 (30.9~38.2m) 는 북쪽 회색 칸에서
    sg0, sg1 = int(30.9 * PPM), int(38.2 * PPM)
    for rr in range(y1, Ht):
        sr = rr - F if rr < int((TOP - 1.6) * PPM) else rr - int(3.8 * PPM)     # 1층 창 아래 (1.6m 밑) 는 민 판에서
        out[rr] = out[sr]
        out[rr, sg0:sg1] = out[sr, (np.arange(sg0, sg1) - sg0) % int(6.4 * PPM)]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def incub(m):
    """창업보육센터 (평면은 OSM, 벽은 드론 사진 webphotos/incub.jpg · eng_p.jpg): 2층 금속 판 상자 (서쪽 긴 면 = 사진을 편 그림, 베이지·회색 판과 '창업보육센터' 글자),
    북쪽 끝 (P동 쪽) 7m 는 12.4m 로 높은 덩어리, 나머지 지붕은 골함석. 남·북은 회색 칸, 동쪽은 베이지 칸. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    O = np.array([206.1, -15.1]); EV = np.array([19.4, 0.9]) / np.hypot(19.4, 0.9); SV = np.array([-2.1, 40.1]) / np.hypot(2.1, 40.1)   # 북서 귀퉁이, 동·남
    L = lambda e, sd: O + e * EV + sd * SV
    W, LEN, H, NB, HN, TOP = 19.4, 40.15, PC["H"], PC["NB"], 12.4, PC["TOP"]
    def tile(a, b, y0, y1, mat, U):
        n_ = np.linalg.norm(b - a)
        wall_face(m, a, b, y0, y1, mat, [(0, y0 / H), (n_ / U, y0 / H), (n_ / U, y1 / H), (0, y1 / H)])
    us = lambda sd: sd / PC["LW"]
    # 서쪽: 남→북 으로 돌아야 바깥 (서) 을 본다. 그림 u = 북쪽 끝에서 잰 길이 / 40.2
    wall_face(m, L(0, LEN), L(0, NB), 0.0, H, "pc_west", [(us(LEN), 0), (us(NB), 0), (us(NB), H / TOP), (us(LEN), H / TOP)])
    wall_face(m, L(0, NB), L(0, 0), 0.0, HN, "pc_west", [(us(NB), 0), (0, 0), (0, HN / TOP), (us(NB), HN / TOP)])
    tile(L(W, LEN), L(0, LEN), 0.0, H, "pc_bay", 7.2)            # 남
    tile(L(W, 0), L(W, LEN), 0.0, H, "pc_beige", 5.8)            # 동
    tile(L(0, 0), L(W, 0), 0.0, HN, "pc_bay", 7.2)               # 북 (P동과 3m 틈)
    tile(L(W, NB), L(0, NB), H - 0.4, HN, "pc_bay", 7.2)         # 높은 덩어리 남쪽 (지붕 위)
    wall_face(m, L(W, 0), L(W, NB), H, HN, "pc_bay", [(0, H / H), (NB / 7.2, 1), (NB / 7.2, HN / H), (0, HN / H)])   # 높은 덩어리 동쪽 위
    flat(m, [L(0, NB), L(0, LEN), L(W, LEN), L(W, NB)], H - 0.4, "pg_metal")
    flat(m, [L(0, 0), L(0, NB), L(W, NB), L(W, 0)], HN - 0.3)
    E3, S3 = np.array([EV[0], 0, EV[1]]), np.array([SV[0], 0, SV[1]])
    m.box(P3(L(8.0, 3.5), HN - 0.3), E3, S3, 1.4, 1.3, 1.1, "pb_white")      # 지붕 실외기
    m.box(P3(L(W / 2, LEN - 0.1), H - 0.4), E3, -S3, W, 0.4, 0.3, "pb_white")   # 남쪽 지붕 테두리 흰 갓
    outline = [L(-1, -0.5), L(W + 1, -0.5), L(W + 1, LEN + 1), L(-1, LEN + 1)]
    return [[float(p[0] - OFF[0]), float(p[1] - OFF[2])] for p in outline]



SH = dict(H=34.0, BRICK=45.0, FIN=63.0, LOGO=9.5, TEXT=9.4, PPM=16)   # 산학융합본부: 높이, 사진으로 편 면 길이 (m)


def homog(dst, A, H, s_=1.0):
    """(벽 따라 m, 높이 m, 1) → 사진 화소 원근 변환. dst: 땅 왼쪽, 땅 오른쪽, 위 오른쪽, 위 왼쪽 (기준 폭 좌표, s_ 배)"""
    M = []
    for (x, y), (u, v) in zip([(0, 0), (A, 0), (A, H), (0, H)], dst):
        u, v = u * s_, v * s_
        M += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
    return np.linalg.svd(np.array(M, float))[2][-1].reshape(3, 3)


SQ_FIN = [(653.7, 566), (1065, 749), (1077, 467), (653, 358)]      # 산학 동서 날개 북쪽 면 귀퉁이 (사진 sanhak.jpg, 1400 폭)
SQ_BRICK = [(306, 686), (653.7, 566), (653, 358), (294.5, 409.5)]  # 남북 날개 서쪽 면
SQ_PLAZA = (-2.0, 30.0, -9.0, 24.0, 12)                             # 광장 그림 범위: 서쪽 s, 북쪽 t (안쪽 모서리 기준 m), m 당 화소


def photo_rect(ph, s_, dst, A, H, PPM):
    """사진 ph (float 배열, 사진 좌표 = 기준 폭 좌표 * s_) 의 네 귀퉁이 dst (땅 왼쪽, 땅 오른쪽, 위 오른쪽, 위 왼쪽) 를 A x H m 판으로 원근 펴기"""
    Hm = homog(dst, A, H, s_)
    W, Ht = int(A * PPM), int(H * PPM)
    ga, gy = np.meshgrid((np.arange(W) + 0.5) / PPM, H - (np.arange(Ht) + 0.5) / PPM)
    q = np.stack([ga, gy, np.ones_like(ga)], -1) @ Hm.T
    u = np.clip(q[..., 0] / q[..., 2], 0, ph.shape[1] - 2); v = np.clip(q[..., 1] / q[..., 2], 0, ph.shape[0] - 2)
    u0, v0 = u.astype(int), v.astype(int); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
    return (ph[v0, u0] * (1 - fu) + ph[v0, u0 + 1] * fu) * (1 - fv) + (ph[v0 + 1, u0] * (1 - fu) + ph[v0 + 1, u0 + 1] * fu) * fv


def s_plaza(ph, s_):
    """ㄱ자 안쪽 광장 바닥: 두 벽 그림의 원근 변환이 안쪽 모서리 세로 선을 같이 쓰니, 그 세로 열로 크기를 맞춰 땅 평면 변환을 만든다
    (서쪽 s = 동서 날개 땅 선, 북쪽 t = 남북 날개 땅 선). 건물·캐노피·기둥 그림자에 가린 곳은 줄무늬 (2.08m) 를 위·옆에서 이어 채움"""
    H = SH["H"]
    Hf = homog(SQ_FIN, SH["FIN"], H, s_)
    Hb = homog(SQ_BRICK, SH["BRICK"], H, s_) @ np.array([[1, 0, SH["BRICK"]], [0, 1, 0], [0, 0, 1]])   # 원점 = 안쪽 모서리
    r = np.mean(Hb[:, 2] / Hf[:, 2])
    G = np.stack([Hf[:, 0], -Hb[:, 0] / r, Hf[:, 2]], 1)
    s0, s1, t0, t1, P = SQ_PLAZA
    ss, tt = np.meshgrid(s1 - (np.arange(int((s1 - s0) * P)) + 0.5) / P, t1 - (np.arange(int((t1 - t0) * P)) + 0.5) / P)
    q = np.stack([ss, tt, np.ones_like(ss)], -1) @ G.T
    u = np.clip(q[..., 0] / q[..., 2], 0, ph.shape[1] - 1).astype(int); v = np.clip(q[..., 1] / q[..., 2], 0, ph.shape[0] - 1).astype(int)
    a = ph[v, u].copy()
    col = lambda s: int((s1 - s) * P); row = lambda t: int((t1 - t) * P)
    per, top = 25, row(10.5)                       # t<10.5 (캐노피·기둥 그림자·건물에 가림) ← 깨끗한 줄무늬 한 주기 (t 10.5~12.6, s 7.5~16.5) 를 깔아 채움
    prof = np.median(a[top - per:top, col(16.5):col(7.5)], 1).mean(1)            # 줄마다 가운데 값 → 이음매 없는 가로 줄 (회색)
    prof = prof.mean() + 0.6 * (prof - prof.mean())                             # 밝기 올릴 때 흰·검정으로 튀지 않게
    rng = np.random.default_rng(24)
    for j in range(top, a.shape[0]):
        a[j] = prof[(j - top) % per] + rng.normal(0, 1.5, (a.shape[1], 1))
    a = 0.4 * a + 0.6 * a.mean(2, keepdims=True)                                # 그늘 푸른 기 줄임
    return np.clip(a * (80.0 / np.median(a)), 0, 255)   # 건물 그늘이라 어두움 → 가운데 밝기 80 으로


def s_fronts():
    """산학융합본부 벽 그림: 드론 사진 webphotos/sanhak.jpg (북서 하늘, 1400 폭 기준) 에서 ㄱ자 안쪽 두 면과 서쪽 끝 흰 탑 둘을 편다.
    귀퉁이는 사진에서 짚고, 흰 날개 면 오른쪽 끝 세로 선은 세로 소실점 방향으로 맞췄다 (날개가 곧게 서도록). 흰 탑 아래 나무는 바로 위 판 줄로 덮는다"""
    im = Image.open(os.path.join(RAW, "webphotos", "sanhak.jpg")).convert("RGB"); s_ = im.size[0] / 1400
    ph = np.asarray(im, np.float32); H, P = SH["H"], SH["PPM"]
    out = {"ps_brick": photo_rect(ph, s_, SQ_BRICK, SH["BRICK"], H, P),   # 남북 날개 서쪽 면 (북쪽 흰 탑 ~ 안쪽 모서리)
           "ps_fin": photo_rect(ph, s_, SQ_FIN, SH["FIN"], H, P),        # 동서 날개 북쪽 면 (안쪽 모서리 ~ 서쪽 흰 탑)
           "ps_logo": photo_rect(ph, s_, [(1086, 824), (1167, 811), (1194, 429), (1119, 457)], SH["LOGO"], H, P)}     # 서쪽 끝 북쪽 탑 (경기도 표). 왼쪽 회색 옆면은 뺌
    # 서쪽 끝 남쪽 탑 (세로 글자): 사진에선 표 탑 뒤로 물러나 있어 위 24m 만 보인다 (아래는 나무·그늘). 그 24m 를 패널 줄이 수평이 되게 편다
    # (예전엔 34m 로 늘려 펴서 줄이 비스듬하고 틈·배경이 섞였다)
    tx = photo_rect(ph, s_, [(1175, 690), (1240, 672), (1256, 421), (1200, 431)], 8.3, 24.0, P)[:, :int(7.9 * P)]
    # 사진 면은 탑 사이 틈·그늘·나무가 섞이고 원근이 남아 줄이 비스듬하다 → 면 전체는 사진 색의 깨끗한 흰 패널 (가로 줄눈 1.55m, 세로 1.2m) 로 새로 그리고
    # 표(경기도)·세로 글자 획만 (패널 색과 많이 다른 화소, 흐린 가장자리) 사진에서 얹는다
    lg = out["ps_logo"]
    base = np.median(np.concatenate([lg[int(1 * P):int(9 * P), int(1 * P):int(8 * P)].reshape(-1, 3),
                                     tx[int(2 * P):int(13 * P), int(1 * P):int(7 * P)].reshape(-1, 3)]), 0)
    def panels(wm):
        rng = np.random.default_rng(11)
        a = np.empty((int(H * P), int(wm * P), 3), np.float32); a[:] = base
        a *= 1 + rng.normal(0, 0.012, a.shape[:2])[..., None]
        yy = (np.arange(a.shape[0]) / P) % 1.55; xx = (np.arange(a.shape[1]) / P) % 1.2
        a[yy < 0.07] *= 0.9; a[:, xx < 0.05] *= 0.95
        return a
    def strokes(dst, src, y0, y1, x0, x1):
        r0, r1, c0, c1 = int(y0 * P), int(y1 * P), int(x0 * P), min(int(x1 * P), src.shape[1], dst.shape[1])
        sub = src[r0:r1, c0:c1]
        m = (np.linalg.norm(sub - base, axis=2) > 55).astype(np.float32)
        m = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(1.2)), np.float32)[..., None] / 255
        dst[r0:r1, c0:c1] = dst[r0:r1, c0:c1] * (1 - m) + sub * m
        return dst
    out["ps_logo"] = strokes(panels(SH["LOGO"]), lg, 1.0, 9.0, 0.5, 9.0)      # 표 (위 9m)
    out["ps_text"] = strokes(panels(7.9), tx, 1.6, 13.5, 1.0, 7.9)           # 세로 글자 (위 13.5m, 꼭대기 표지 세모는 뺌)
    out["ps_white"] = out["ps_logo"][int(8 * P):int(28 * P), int(0.4 * P):int(9.0 * P)]   # 표 아래 흰 판 (8.6 x 20m) → 다른 흰 탑 면
    out["ps_pbrick"] = out["ps_fin"][int((H - 5.4) * P):int((H - 4.1) * P), int(2 * P):int(18 * P)]   # 필로티 위 벽돌 띠의 맨 벽돌 줄 (16 x 1.3m, 회색 줄 뺌) → 필로티 벽
    c_ = out["ps_pbrick"].reshape(-1, 3).mean(0) * 1.6                 # 사진 벽돌 띠 평균 색 (그늘이라 밝게). 띠가 비스듬해 그대로 이어 붙이면 사선 무늬 → 색만 씀
    rng_ = np.random.default_rng(7); br = c_ * (1 + rng_.normal(0, 0.06, (21, 64, 1)))
    br[::3] *= 0.8                                                     # 줄눈 (0.19m)
    out["ps_pbrick"] = np.repeat(br, 4, 1)
    out["ps_plaza"] = s_plaza(ph, s_)
    return {k: Image.fromarray(np.clip(v, 0, 255).astype(np.uint8)) for k, v in out.items()}


def cyl(m, c2, r, y0, y1, mat, k=12, top=None):
    """세운 둥근 기둥 (k 각). top 재질을 주면 뚜껑"""
    ang = [2 * math.pi * i / k for i in range(k + 1)]
    for a0, a1 in zip(ang, ang[1:]):
        p0, p1 = c2 + r * np.array([math.cos(a0), math.sin(a0)]), c2 + r * np.array([math.cos(a1), math.sin(a1)])
        am = (a0 + a1) / 2
        m.quad([P3(p0, y0), P3(p1, y0), P3(p1, y1), P3(p0, y1)], [(a0 / math.pi, 0), (a1 / math.pi, 0), (a1 / math.pi, 1), (a0 / math.pi, 1)], mat,
               np.array([math.cos(am), 0, math.sin(am)]))
    if top:
        flat(m, [tuple(c2 + r * np.array([math.cos(a), math.sin(a)])) for a in ang[:-1]], y1, top)


def entrance(m, IC, NW_, WN, H):
    """산학융합본부 ㄱ자 안쪽 입구. 자리·높이는 사진을 땅 평면으로 편 변환 (s_plaza 와 같은 G, 서쪽 s · 북쪽 t, 안쪽 모서리 기준 m) 에서 기둥 밑동·꼭대기로 잼:
    동서 날개 앞 두 층 높이 필로티 (둥근 기둥 둘 (11.6, 4.9)·(18.6, 5.0), 높이 7.8m, 위 벽돌 띠 7.8~10m 가 t 5.6 까지 나옴, s 6.5~25),
    필로티 동쪽 끝 벽돌 덩어리, 남북 날개 서쪽 회색 캐노피 현관 (t 5.6~10.4, 5.8m 내밈), 광장 (0.15m 턱), 둥근 환기탑"""
    u = lambda v: v / np.linalg.norm(v)
    dw, dn = u(WN - IC), u(NW_ - IC)
    ST = lambda s, t: IC + dw * s + dn * t
    W3, N3 = np.array([dw[0], 0, dw[1]]), np.array([dn[0], 0, dn[1]])
    FIN, S0, S1, TP, HC, HT = SH["FIN"], 6.5, 25.0, 5.6, 7.8, 10.25      # 필로티 동·서 끝, 앞 끝 t, 천장, 띠 위
    def seg(sa, sb, y0):                                                  # 블록: 아래 두 층 벽돌 + 창, 위 커튼월 (사진 대신, 12/06)
        a_, b_ = ST(sb, 0), ST(sa, 0)
        if y0 < HT:
            brick_wall(m, [a_, b_], 0.0, HT, [(1.0, 3.3, 3.0, 2.2, "pn_glass", 0), (4.6, 7.0, 3.0, 2.2, "pn_glass", 0)], cap=None)
        fin_wall(m, a_, b_, HT, H, 7)
    seg(S1, FIN, 0.0); seg(0.0, S1, HT)                                   # 필로티·동쪽 덩어리 자리는 띠 위부터
    bb = lambda a, b, y0, y1, L: wall_face(m, a, b, y0, y1, "ps_pbrick", [(0, 0), (L / 16, 0), (L / 16, (y1 - y0) / 1.3), (0, (y1 - y0) / 1.3)])
    # 필로티 안벽 (t=0): 1층 유리 + 짙은 문, 위 벽돌
    L = S1 - S0
    wall_face(m, ST(S1, 0), ST(S0, 0), 0.0, 3.8, "pa_glass", [(0, 0), (L / 3.0, 0), (L / 3.0, 1), (0, 1)])
    bb(ST(S1, 0), ST(S0, 0), 3.8, HC, L)
    sm = (S0 + S1) / 2
    wall_face(m, ST(sm + 1.6, 0.05), ST(sm - 1.6, 0.05), 0.0, 2.7, "pj_dark", U4)
    # 천장·띠: 짙은 밑면, 앞 벽돌 띠 (사진 띠 그림), 위 회색 갓과 윗면
    flat(m, [tuple(ST(S0, 0)), tuple(ST(S1, 0)), tuple(ST(S1, TP)), tuple(ST(S0, TP))], HC, "pj_dark", down=True)
    SE_ = S1 + 1.0                                                          # 서쪽 끝 벽돌 기둥 벽 (s 25~26) 까지 띠가 얹힘
    bb(ST(SE_, TP), ST(S0, TP), HC, HT, SE_ - S0)
    m.box(P3(ST((S0 + SE_) / 2, TP - 0.3), HT - 0.05), W3, N3, SE_ - S0 + 0.3, 0.3, 0.6, "ps_canopy")
    flat(m, [tuple(ST(0, 0)), tuple(ST(SE_, 0)), tuple(ST(SE_, TP)), tuple(ST(0, TP))], HT, "ps_canopy")
    bb(ST(SE_, 0), ST(SE_, TP), 0.0, HT, TP)                               # 서쪽 끝 바깥 (서쪽 향함)
    bb(ST(SE_, TP), ST(S1, TP), 0.0, HC, 1.0); bb(ST(S1, TP), ST(S1, 0), 0.0, HC, TP)   # 기둥 벽 앞·안쪽
    # 동쪽 끝 벽돌 덩어리 (s 0~6.5, t 0~5.6)
    bb(ST(S0, 0), ST(S0, TP), 0.0, HC, TP)                                 # 필로티 쪽 (서쪽 향함)
    bb(ST(S0, TP), ST(0, TP), 0.0, HT, S0)                                 # 북쪽 향함 (캐노피 옆)
    for s_, t_ in ((11.6, 4.9), (18.6, 5.0)):
        cyl(m, ST(s_, t_), 0.45, 0.0, HC, "pj_dark")
    # 캐노피 현관 (남북 날개 서쪽 벽, t 5.6~10.4, 서쪽으로 5.8m): 회색 지붕 판, 앞 두 기둥, 옆 판, 벽에 짙은 문
    c0, c1, CD = TP, 10.4, 5.8
    m.box(P3(ST(0, (c0 + c1) / 2), 3.3), N3, W3, c1 - c0, 0.6, CD, "ps_canopy")
    for t_ in (c0 + 0.2, c1 - 0.2):
        m.box(P3(ST(CD - 0.25, t_), 0.0), N3, W3, 0.3, 3.3, 0.25, "ps_canopy")
    m.box(P3(ST(0, c1 - 0.1), 0.0), N3, W3, 0.15, 3.3, CD - 0.3, "pa_glass")
    wall_face(m, ST(0.05, c0 + 1.0), ST(0.05, c1 - 1.0), 0.0, 2.7, "pj_dark", U4)
    # 줄무늬 광장 (모서리 앞, 필로티·캐노피 바닥까지) 과 둘레 돌 턱. 바닥 그림은 사진을 땅 평면으로 편 것 (s 서, t 북 → uv). 줄무늬 길은 북쪽 주차장까지 (s 7~14.5)
    plaza = [ST(*p) for p in ((0, TP), (S0, TP), (S0, 0), (S1, 0), (S1, 13.5), (14.5, 13.5), (14.5, 24.0), (7.0, 24.0), (7.0, 10.5), (0, 10.5))]   # s<7, t>10.5 는 나무 화단
    Mi = np.linalg.inv(np.stack([dw, dn], 1))
    s0, s1, t0, t1, _ = SQ_PLAZA
    def puv(p):
        s, t = Mi @ (np.array([p[0], p[2]]) - IC)
        return ((s1 - s) / (s1 - s0), (t - t0) / (t1 - t0))
    YP = 0.15
    flat(m, [tuple(p) for p in plaza], YP, "ps_plaza", uvf=puv)
    for a, b in zip(plaza[3:9], plaza[4:10]):
        wall_face(m, a, b, -0.5, YP, "pb_stone")
    # 둥근 환기탑 (흰 몸통 + 회색 뚜껑)
    v = ST(11.0, 26.5)                                  # 사진 땅 평면에서 잰 자리
    cyl(m, v, 1.6, 0.0, 2.2, "ps_vent", 16)
    cyl(m, v, 1.75, 2.2, 2.5, "ps_canopy", 16, top="ps_canopy")


# 시흥비즈니스센터: 드론 사진 webphotos/biz.jpg (북서 하늘) 의 카메라를 탑 꼭대기 세 귀퉁이 + 북서 모서리 밑동 + 세로 소실점으로 맞춤 (귀퉁이 오차 5px 안팎, 1400 폭 기준).
# f, 회전 벡터 (카메라 x 오른쪽 · y 아래 · z 앞), 카메라 자리 (방 좌표). 면 그림은 이 카메라로 면 위 점을 사진에 비춰 뽑는다
ZCAM = (1010.39681, -1.30468, 0.40537, -2.68793, -131.73983, 64.14433, 26.50098)
ZB = dict(X0=-79.6, X1=-45.0, Z0=66.5, Z1=95.0, H=58.0, PX1=-19.6, PZ0=64.5, PZ1=90.0, PH=17.0, PPM=12)   # 탑 (브이월드·위성), 낮은 날개 (OSM 동쪽 끝, 앞면 z·높이는 사진 카메라로 날개 지붕 끝이 동쪽 끝 x -19.6 에 닿게 맞춤)


def cam_rect(ph, s_, o3, t3, A, H, PPM):
    """방 좌표 o3 에서 t3 방향으로 A m, 위로 H m 인 면을 ZCAM 카메라로 사진에서 뽑음 (그림 왼쪽 = o3)"""
    f, rv, C = ZCAM[0], np.array(ZCAM[1:4]), np.array(ZCAM[4:7])
    th = np.linalg.norm(rv); k = rv / th; K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    Rm = np.eye(3) + math.sin(th) * K + (1 - math.cos(th)) * K @ K
    W, Ht = int(A * PPM), int(H * PPM)
    ga, gy = np.meshgrid((np.arange(W) + 0.5) / PPM, H - (np.arange(Ht) + 0.5) / PPM)
    X = np.asarray(o3, float) + ga[..., None] * np.asarray(t3, float) + gy[..., None] * np.array([0, 1.0, 0])
    c = (X - C) @ Rm.T
    w_, h_ = 1400, 1400 * ph.shape[0] / ph.shape[1]
    u = np.clip((w_ / 2 + f * c[..., 0] / c[..., 2]) * s_, 0, ph.shape[1] - 1).astype(int)
    v = np.clip((h_ / 2 + f * c[..., 1] / c[..., 2]) * s_, 0, ph.shape[0] - 1).astype(int)
    return ph[v, u]


def pod_tex(B, P=20):
    """시흥비즈니스센터 낮은 날개 북쪽 앞면 (서쪽 끝 ~ 동쪽 끝, 높이 PH). 사진(biz.jpg) 에선 멀고 어둡게 찍혀 흐려서 그 배치만 따라 그림:
    은빛 금속 판 (1.2m 세로 줄눈, 3m 가로 줄눈), 엇갈린 가로 띠 창, 1층 어두운 유리 띠, 가운데 앞으로 나온 유리 현관 (u 0.40~0.57)"""
    rng = np.random.default_rng(31)
    U, H = B["PX1"] - B["X0"], B["PH"]
    w, h = int(U * P), int(H * P)
    row = lambda y: h - int(y * P)
    a = np.empty((h, w, 3), np.float32); a[:] = (196, 200, 204)
    a += np.linspace(8, -10, h)[:, None, None]                            # 위가 하늘빛을 받아 조금 밝게
    for x in np.arange(0, U, 1.2):
        c = int(x * P); a[:, c:c + 1] -= 22
    for y in np.arange(4.0, H, 3.0):
        a[row(y):row(y) + 1] -= 26
    for y in (6.2, 9.2, 12.2, 14.6):                                       # 가로 띠 창: 3~6m, 엇갈려
        x = rng.uniform(0, 3)
        while x < U:
            L = rng.uniform(3, 6)
            if rng.random() < 0.55 and not (0.36 * U < x + L and x < 0.61 * U):   # 현관 언저리는 비움
                a[row(y + 0.7):row(y), int(x * P):int(min(x + L, U) * P)] = (44, 50, 60)
                a[row(y + 0.7):row(y + 0.6), int(x * P):int(min(x + L, U) * P)] = (120, 130, 142)   # 위 턱 빛
            x += L + rng.uniform(1.5, 4)
    a[row(4.0):row(0.3)] = (52, 62, 72)                                    # 1층 유리 띠 + 1.5m 멀리언
    a[row(4.0):row(0.3)] += np.linspace(30, 0, row(0.3) - row(4.0))[:, None, None]
    for x in np.arange(0, U, 1.5):
        c = int(x * P); a[row(4.0):row(0.3), c:c + 2] = (150, 154, 160)
    a[row(0.3):] = (150, 148, 142)                                         # 바닥 돌 턱
    u0, u1 = int(0.40 * w), int(0.57 * w)                                  # 유리 현관 (4~12m)
    a[row(12.0):row(4.0), u0:u1] = (176, 196, 210)
    a[row(12.0):row(4.0), u0:u1] -= np.linspace(0, 40, row(4.0) - row(12.0))[:, None, None]
    for c in range(u0, u1, int(1.4 * P)):
        a[row(12.0):row(4.0), c:c + 3] = (96, 104, 114)
    a[row(12.6):row(12.0), u0 - 6:u1 + 6] = (92, 98, 108)
    a[row(H):row(H - 0.5)] = (214, 216, 218)                               # 위 갓 띠
    a += rng.normal(0, 3, a.shape[:2])[..., None]
    return a


def z_fronts():
    """시흥비즈니스센터 벽 그림: 탑 북쪽 면 (아래 14m 는 낮은 날개 앞면과 한 면), 탑 서쪽 면, 낮은 날개 북쪽 면 (탑 동쪽), 날개 옥상 풀, 옥탑 흰 판"""
    im = Image.open(os.path.join(RAW, "webphotos", "biz.jpg")).convert("RGB"); s_ = im.size[0] / 1400
    ph = np.asarray(im, np.float32); B = ZB; P = B["PPM"]
    out = {"pz_n": cam_rect(ph, s_, (B["X0"], 0, B["Z0"]), (1, 0, 0), B["X1"] - B["X0"], B["H"], P),
           "pz_w": cam_rect(ph, s_, (B["X0"], 0, B["Z0"]), (0, 0, 1), B["Z1"] - B["Z0"], B["H"], P)}
    out["pz_pod"] = pod_tex(B)
    rng = np.random.default_rng(3)
    out["pz_green"] = np.array((92, 118, 70), np.float32) * (1 + rng.normal(0, 0.12, (64, 64, 1)))
    tp = np.full((64, 64, 3), 226, np.float32); tp[::16] = 196; tp[:, ::16] = 204                      # 옥탑 흰 판 (줄눈)
    out["pz_top"] = tp
    res = {k: Image.fromarray(np.clip(v, 0, 255).astype(np.uint8)) for k, v in out.items()}
    from PIL import ImageDraw, ImageFont                                # 옥상 글자 간판 (흰 채널 글자, 회청 옆면) 은 글꼴로 그려 바탕을 비움
    sg = Image.new("RGBA", (1600, 200), (0, 0, 0, 0)); d = ImageDraw.Draw(sg)
    fnt = ImageFont.truetype(os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts", "malgunbd.ttf"), 170)
    d.text((800, 100), "시흥비즈니스센터", font=fnt, fill=(246, 246, 244, 255), anchor="mm", stroke_width=6, stroke_fill=(104, 116, 138, 255))
    res["pz_sign"] = sg
    return res


def biz(m):
    """시흥비즈니스센터 (평면은 브이월드 탑 + 위성, 날개 동쪽 끝은 OSM; 벽은 드론 사진 webphotos/biz.jpg 를 맞춘 카메라로 뽑음):
    탑 36 x 28.5m 높이 58m (흰·청록·베이지 세로 판, 북쪽 면 가운데 유리 띠, 서쪽 면 아래 접힌 회색 판과 현관),
    탑 동쪽에 붙은 낮은 날개 (높이 14m, 북쪽 면은 탑 북쪽 면과 한 면, 옥상 풀), 탑 옥상 흰 옥탑. 사진에 없는 남·동쪽 면은 북·서쪽 그림을 씀. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    B = ZB
    NW, NE, SE, SW = (np.array(p) for p in ((B["X0"], B["Z0"]), (B["X1"], B["Z0"]), (B["X1"], B["Z1"]), (B["X0"], B["Z1"])))
    H, PH = B["H"], B["PH"]
    full = [(0, 0), (1, 0), (1, 1), (0, 1)]
    PZ0 = B["PZ0"]
    wall_face(m, NW, NE, PH, H, "pz_n", [(0, PH / H), (1, PH / H), (1, 1), (0, 1)])   # 북 (그림 왼쪽 = 서), 아래는 날개
    wall_face(m, SW, NW, 0.0, H, "pz_w", [(1, 0), (0, 0), (0, 1), (1, 1)])   # 서 (그림 왼쪽 = 북)
    wall_face(m, SE, SW, 0.0, H, "pz_n", full)                 # 남 (북 그림)
    wall_face(m, NE, SE, 0.0, H, "pz_w", full)                 # 동 (서 그림)
    flat(m, [tuple(p) for p in (NW, NE, SE, SW)], H - 0.5)
    # 옥탑: 가운데 흰 상자, 둘레 난간 갓
    c = (NW + SE) / 2
    tb = [c + np.array(d) for d in ((-14.0, -9.0), (8.0, -9.0), (8.0, 9.0), (-14.0, 9.0))]
    for a, b in zip(tb, tb[1:] + tb[:1]):
        wall_face(m, a, b, H - 0.5, H + 6.5, "pz_top", [(0, 0), (np.linalg.norm(b - a) / 4, 0), (np.linalg.norm(b - a) / 4, 1.75), (0, 1.75)])
    flat(m, [tuple(p) for p in tb], H + 6.5, "pz_top")
    for a, b in zip([NW, NE, SE, SW], [NE, SE, SW, NW]):       # 난간 갓
        t = (b - a) / np.linalg.norm(b - a)
        m.box(P3((a + b) / 2, H), np.array([t[0], 0, t[1]]), np.array([t[1], 0, -t[0]]), np.linalg.norm(b - a) + 0.3, 0.4, 0.3, "pb_white")
    # 옥상 글자 간판 (서쪽 끝에서 2m 안, 서쪽 향함) 과 받침 보
    gx = B["X0"] + 2.0
    wall_face(m, (gx, 92.2), (gx, 69.5), H + 0.6, H + 3.4, "pz_sign", [(1, 0), (0, 0), (0, 1), (1, 1)])
    for yy in (H + 0.2, H + 1.6):
        m.box(P3((gx + 0.3, 80.85), yy), np.array([0, 0, 1.0]), np.array([1.0, 0, 0]), 22.0, 0.15, 0.15, "pj_dark")
    # 낮은 날개: 탑 북쪽 2m 앞 ~ 동쪽 끝, 높이 17m, 북쪽 면은 사진에서 뽑은 앞면 한 장, 다른 면은 그 그림을 이어 붙임, 옥상 풀
    E0, E1, E2, E3 = np.array([B["X0"], PZ0]), np.array([B["PX1"], PZ0]), np.array([B["PX1"], B["PZ1"]]), np.array([B["X1"], B["PZ1"]])
    U_ = B["PX1"] - B["X0"]
    wall_face(m, E0, E1, 0.0, PH, "pz_pod", full)
    # 유리 현관 상자: 그림의 현관 (u 0.40~0.57, 4~12.6m) 을 3m 앞으로 내민 입체 (옆면은 같은 유리 띠, 위 흰 판, 밑 어두운 천장)
    xa, xb, za, ya, yb = B["X0"] + 0.40 * U_, B["X0"] + 0.57 * U_, PZ0 - 3.0, 4.0, 12.6
    va, vb = ya / PH, yb / PH
    wall_face(m, (xa, za), (xb, za), ya, yb, "pz_pod", [(0.40, va), (0.57, va), (0.57, vb), (0.40, vb)])
    side = [(0.41, va), (0.46, va), (0.46, vb), (0.41, vb)]
    wall_face(m, (xa, PZ0), (xa, za), ya, yb, "pz_pod", side)
    wall_face(m, (xb, za), (xb, PZ0), ya, yb, "pz_pod", side)
    m.quad([P3((xa, za), yb), P3((xb, za), yb), P3((xb, PZ0), yb), P3((xa, PZ0), yb)], U4, "pb_white", np.array([0, 1.0, 0]))
    m.quad([P3((xa, za), ya), P3((xb, za), ya), P3((xb, PZ0), ya), P3((xa, PZ0), ya)], U4, "pj_dark", np.array([0, -1.0, 0]))
    for x in np.linspace(xa + 0.5, xb - 0.5, 3):                         # 상자 앞 받침 둥근 기둥 셋
        cyl(m, (x, za + 0.5), 0.3, 0.0, ya, "pb_white")
    for a, b in ((E1, E2), (E2, E3), (NW, E0)):
        L = np.linalg.norm(b - a)
        wall_face(m, a, b, 0.0, PH, "pz_pod", [(0.6, 0), (0.6 + L / U_, 0), (0.6 + L / U_, 1), (0.6, 1)])   # 현관 (u 0.40~0.57) 은 피해서
    flat(m, [tuple(p) for p in (E0, E1, E2, E3, NE, NW)], PH - 0.4, "pz_green")
    for a, b in ((E0, E1), (E1, E2), (E2, E3)):
        t = (b - a) / np.linalg.norm(b - a)
        m.box(P3((a + b) / 2, PH - 0.4), np.array([t[0], 0, t[1]]), np.array([-t[1], 0, t[0]]), np.linalg.norm(b - a), 1.0, 0.4, "pz_top")
    # 남서 지하 주차장 램프: 탑 남서 모서리를 감는 흰 낮은 담 (위성 사진의 굽은 담, 반지름 9.5m)
    cR = np.array([B["X0"] - 1.5, 88.5]); ang = np.radians(np.linspace(90, 180, 10))
    arc = [cR + 9.5 * np.array([math.cos(a), math.sin(a)]) for a in ang]
    for a, b in zip(arc, arc[1:]):
        t = (b - a) / np.linalg.norm(b - a)
        m.box(P3((a + b) / 2, 0.0), np.array([t[0], 0, t[1]]), np.array([t[1], 0, -t[0]]), np.linalg.norm(b - a) + 0.1, 1.3, 0.3, "pb_white")
    # 서쪽 현관 앞 단 (돌, 0.8m): 사진 서쪽 면 아래 현관 계단 자리
    m.box(P3((B["X0"], 81.0), 0.0), np.array([0, 0, 1.0]), np.array([-1.0, 0, 0]), 9.0, 0.8, 4.0, "pb_stone")
    rm = [(-93.0, 61.0), (-12.0, 61.0), (-12.0, 97.0), (-93.0, 97.0)]   # 브이월드 탑·날개·둘레 덩어리
    return [[float(x - OFF[0]), float(z - OFF[2])] for x, z in rm]


# 12/06: 사진 없이 블록으로 짓는 것 (산학융합본부, 농구장) 의 단색·무늬 그림
PN = ("pn_glass", "pn_blue", "pn_green", "pn_orange", "pn_panel", "pn_steel", "pn_court", "pn_lot", "pn_grass", "pn_bronze", "pn_slate", "pn_led", "pn_hedge", "pn_redpave")


def solid_tex():
    sv = lambda n, a: Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(OUT, n + ".png"))
    g = np.zeros((64, 64, 3), np.float32); g[:] = np.linspace(1.0, 0.7, 64)[:, None, None] * np.array([78, 104, 128])   # 짙은 푸른 유리 (위가 밝게 하늘 비침)
    sv("pn_glass", g)
    for n, c in (("pn_blue", (38, 96, 196)), ("pn_green", (120, 196, 84)), ("pn_orange", (226, 98, 30)), ("pn_steel", (150, 156, 162))):
        sv(n, np.full((8, 8, 3), c, np.float32))
    for n, c in (("pn_bronze", (132, 96, 52)), ("pn_slate", (92, 98, 132))):
        sv(n, np.full((8, 8, 3), c, np.float32))
    gr = np.full((32, 32, 3), (88, 128, 54), np.float32) * (1 + np.random.default_rng(5).normal(0, 0.08, (32, 32)))[..., None]
    sv("pn_grass", gr)
    sv("pn_lot", lot_tex())
    pnl = np.full((62, 48, 3), (236, 234, 226), np.float32); pnl[:2] = (196, 196, 190); pnl[:, :2] = (206, 206, 200)   # 흰 판 1.2 x 1.55m 한 장 (줄눈)
    sv("pn_panel", pnl)
    P = 20; W, Hh = 32 * P, 19 * P                                     # 농구장 32 x 19m (코트 28 x 15 + 둘레 2m): u = x, v = z
    a = np.empty((Hh, W, 3), np.float32); a[:] = (170, 74, 62)       # 둘레 붉은 우레탄
    cx, cz = W / 2, Hh / 2
    yy, xx = np.mgrid[0:Hh, 0:W]
    X, Z = (xx + 0.5) / P - 16, (yy + 0.5) / P - 9.5                 # 가운데 기준 m (x = 코트 긴 축)
    inside = (np.abs(X) < 14) & (np.abs(Z) < 7.5)
    a[inside] = (52, 112, 96)                                          # 초록 코트
    key = (np.abs(X) > 14 - 5.8) & (np.abs(Z) < 2.45) & inside
    a[key] = (42, 86, 150)                                             # 파란 제한 구역
    L = 0.06
    line = (np.abs(np.abs(X) - 14) < L) & (np.abs(Z) < 7.5 + L) | (np.abs(np.abs(Z) - 7.5) < L) & (np.abs(X) < 14 + L)
    line |= (np.abs(X) < L) & (np.abs(Z) < 7.5)
    line |= np.abs(np.hypot(X, Z) - 1.8) < L
    for sx in (-1, 1):
        hx = sx * (14 - 1.575)                                          # 림 가운데
        d = np.hypot(X - hx, Z)
        three = (np.abs(d - 6.75) < L) & (sx * (X - hx) < 0) & (np.abs(Z) < 6.6)
        three |= (np.abs(np.abs(Z) - 6.6) < L) & (sx * X > 14 - 1.575) & (sx * X < 14)
        ft = sx * (14 - 5.8)
        three |= (np.abs(np.abs(Z) - 2.45) < L) & (sx * X > 14 - 5.8) & (sx * X < 14)
        three |= (np.abs(X - ft) < L) & (np.abs(Z) < 2.45)
        three |= (np.abs(np.hypot(X - ft, Z) - 1.8) < L) & (sx * (X - ft) < 0)
        line |= three
    a[line] = (240, 240, 236)
    a *= 1 + np.random.default_rng(3).normal(0, 0.02, a.shape[:2])[..., None]
    sv("pn_court", a)
    # 12/06 중앙도서관 (사용자 사진): 다리 앞 LED 현수막, 앞 화단 생울타리, 광장 가운데 붉은 보도블록
    from PIL import ImageDraw, ImageFont
    W, Hh = 1400, 140
    yy, xx = np.mgrid[0:Hh, 0:W]
    led = np.empty((Hh, W, 3), np.float32); led[:] = (236, 240, 252)
    for x0, sx in ((0, 1), (W, -1)):                                  # 양끝 파란 휘어진 띠 + 주황 줄
        u = sx * (xx - x0)
        band = (u < 170 - yy * 0.6) & (u > 60 - yy * 0.9)
        led[band] = (40, 92, 210)
        led[(np.abs(u - (190 - yy * 0.6)) < 5) & (yy < 70)] = (240, 160, 40)
    im = Image.fromarray(led.astype(np.uint8)); d = ImageDraw.Draw(im)
    fb = lambda k: ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", k)
    d.text((W / 2, 22), "첨단산업특성화대학지원사업", fill=(40, 70, 190), font=fb(22), anchor="mm")
    d.text((W / 2, 72), "반도체 특성화대학 사업선정", fill=(30, 50, 170), font=fb(56), anchor="mm")
    d.text((W / 2, 120), "4년 231.3억원 / 주관대학 한국공학대학교", fill=(40, 60, 120), font=fb(18), anchor="mm")
    im.save(os.path.join(OUT, "pn_led.png"))
    rng = np.random.default_rng(7)
    h = box_blur(rng.random((64, 64)).astype(np.float32), 1, 1)
    h = (h - h.min()) / (h.max() - h.min())
    sv("pn_hedge", np.stack([60 + 50 * h, 72 + 52 * h, 30 + 22 * h], -1) * (0.8 + 0.4 * rng.random((64, 64, 1))))
    rp = np.empty((48, 48, 3), np.float32)                             # 0.3 x 0.15m 엇갈린 붉은 벽돌 보도 (1.2m 한 장)
    ry, rx = np.mgrid[0:48, 0:48]
    q = (rx + (ry // 6 % 2) * 6) // 12 + (ry // 6) * 7
    rp[:] = np.array([168, 82, 62]) * (0.88 + 0.2 * (q * 0.6180339 % 1))[..., None]
    rp[(ry % 6 == 0) | ((rx + (ry // 6 % 2) * 6) % 12 == 0)] = (120, 100, 92)
    sv("pn_redpave", rp)


def panel_face(m, a, b, y0, y1):
    """흰 판 벽 (1.2 x 1.55m 줄눈 무늬)"""
    L = np.linalg.norm(np.asarray(b) - np.asarray(a))
    wall_face(m, a, b, y0, y1, "pn_panel", [(0, y0 / 1.55), (L / 1.2, y0 / 1.55), (L / 1.2, y1 / 1.55), (0, y1 / 1.55)])


def fin_wall(m, a, b, y0, y1, seed):
    """산학 커튼월: 짙은 유리 + 층마다 흰 띠 + 1.4m 마다 흰·파랑 세로 날개 (층 줄에서 색이 바뀌어 사진처럼 들쭉날쭉)"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    L = np.linalg.norm(b - a); t = (b - a) / L; n = np.array([t[1], -t[0]])
    t3, n3 = np.array([t[0], 0, t[1]]), np.array([n[0], 0, n[1]])
    wall_face(m, a, b, y0, y1, "pn_glass", [(0, 0), (L / 1.4, 0), (L / 1.4, (y1 - y0) / 3.25), (0, (y1 - y0) / 3.25)])
    rng = np.random.default_rng(seed)
    fl = list(np.arange(y0, y1 - 0.5, 3.25)) + [y1]
    for y in fl[:-1]:
        m.box(P3(a + t * L / 2, y), t3, n3, L, 0.3, 0.25, "pb_white")
    for s_ in np.arange(0.7, L - 0.3, 1.4):
        k = 0
        while k < len(fl) - 1:
            r = int(rng.integers(1, 4)); e = min(k + r, len(fl) - 1)
            m.box(P3(a + t * s_, fl[k]), t3, n3, 0.32, fl[e] - fl[k], 0.7, "pn_blue" if rng.random() < 0.42 else "pb_white")
            k = e
    m.box(P3(a + t * L / 2, y1 - 0.4), t3, n3, L + 0.2, 0.6, 0.8, "pb_white")      # 위 갓 띠


SANHAK_ROWS = [(f * 4.2 + 1.0, f * 4.2 + 3.3, 3.0, 1.8, "pn_glass", 0) for f in range(8)]    # 벽돌 날개 창 (층 4.2m)


def court(m):
    """농구장 (체육관 남쪽 잔디밭, 항공사진 코트 선 자리): 32 x 19m 우레탄 판 + 선, 양끝 골대 (기둥·팔·백보드·림·그물) 블록으로"""
    C, HL, HW = np.array([-110.0, -15.0]), 9.5, 16.0     # 가운데, 반 폭 x (코트 짧은 축 = x), 반 길이 z
    x0, x1, z0, z1 = C[0] - HL, C[0] + HL, C[1] - HW, C[1] + HW
    flat(m, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], 0.05, "pn_court", uvf=lambda p: ((p[2] - z0) / (z1 - z0), (p[0] - x0) / (x1 - x0)))
    for a_, b_ in (((x0, z0), (x1, z0)), ((x1, z0), (x1, z1)), ((x1, z1), (x0, z1)), ((x0, z1), (x0, z0))):
        wall_face(m, a_, b_, -0.3, 0.05, "pn_steel")
    X3, up = np.array([1.0, 0, 0]), np.array([0, 1.0, 0])
    for dz in (1, -1):                                     # 남쪽 끝(z 작은 쪽)은 안쪽 +z
        zb = C[1] - dz * 14.0                              # 끝선
        zbd = zb + dz * 1.2                                # 백보드 면
        zp = zb - dz * 1.0                                 # 기둥
        x = C[0]
        bar(m, (x, 0, zp), (x, 3.55, zp), 0.24, "pn_steel")
        bar(m, (x, 3.45, zp), (x, 3.45, zbd - dz * 0.06), 0.16, "pn_steel")
        bar(m, (x, 2.5, zp), (x, 3.45, zp + dz * 1.0), 0.1, "pn_steel")
        Z3 = np.array([0, 0, dz])
        m.box((x, 2.9, zbd - dz * 0.06), X3, Z3, 1.8, 1.05, 0.06, "pb_white")                          # 백보드
        for (w, h, y, ox) in ((1.8, 0.05, 2.9, 0), (1.8, 0.05, 3.9, 0), (0.05, 1.05, 2.9, -0.875), (0.05, 1.05, 2.9, 0.875),   # 테두리
                              (0.59, 0.05, 3.0, 0), (0.59, 0.05, 3.4, 0), (0.05, 0.45, 3.0, -0.27), (0.05, 0.45, 3.0, 0.27)):  # 안 네모
            m.box((x + ox, y, zbd - dz * 0.06), X3, Z3, w, h, 0.075, "pj_dark")
        rc = np.array([x, 3.05, zbd + dz * 0.38]); r = 0.23
        ang = np.linspace(0, 2 * np.pi, 13)
        ring = [rc + np.array([np.cos(q) * r, 0, np.sin(q) * r]) for q in ang]
        for p0, p1 in zip(ring, ring[1:]):
            bar(m, p0, p1, 0.035, "pn_orange")
        bar(m, (x, 3.05, zbd), rc - np.array([0, 0, dz * r]), 0.05, "pn_orange")
        lo = [rc + np.array([np.cos(q) * 0.14, -0.42, np.sin(q) * 0.14]) for q in ang]
        for p0, p1 in zip(ring[:-1:2], lo[:-1:2]):
            bar(m, p0, p1, 0.02, "pb_white")
        for p0, p1 in zip(lo, lo[1:]):
            bar(m, p0, p1, 0.02, "pb_white")


# 산학융합본부 앞 큰 주차장 (12/06 다듬기): 항공사진 땅 위에 깨끗한 아스팔트 + 칸 줄, 줄 사이 화단 섬. 방 좌표, 차 긴 축 = z, 칸 2.5m 가 x 를 따라
LOT = dict(X0=118.0, X1=199.0, Z0=-4.0, Z1=76.0, SX0=124.0, SX1=174.0, PPM=10,
           ROWS=((-2, 3), (5, 10), (16, 21), (23, 28), (34, 39), (41, 46), (52, 57), (59, 64)),     # 칸 줄 (z 시작, 끝)
           ISLES=((3, 5), (21, 23), (39, 41), (57, 59)),                                         # 화단 섬 (z)
           EX=(184.5, 189.5), EZ=(0.0, 37.5),                                                    # 동쪽 길가 칸 줄 (차 긴 축 = x)
           CUT=(177.0, 58.0))                                                                     # 이 x 보다 동쪽은 z 이 값까지만 (산학 앞 광장)
LOT_POLY = [(LOT["X0"], LOT["Z0"]), (LOT["X1"], LOT["Z0"]), (LOT["X1"], LOT["CUT"][1]), (LOT["CUT"][0], LOT["CUT"][1]), (LOT["CUT"][0], LOT["Z1"]), (LOT["X0"], LOT["Z1"])]


def in_lot(x, z, m=0.0):
    if not (LOT["X0"] - m < x < LOT["X1"] + m and LOT["Z0"] - m < z < LOT["Z1"] + m):
        return False
    return not (x > LOT["CUT"][0] - m and z > LOT["CUT"][1] + m)


def lot_tex():
    B = LOT; P = B["PPM"]
    W, Hh = int((B["X1"] - B["X0"]) * P), int((B["Z1"] - B["Z0"]) * P)
    rng = np.random.default_rng(9)
    a = np.empty((Hh, W, 3), np.float32); a[:] = (74, 76, 80)
    a *= (1 + rng.normal(0, 0.05, (Hh, W)))[..., None]
    cx = lambda x: int((x - B["X0"]) * P); rz = lambda z: int((z - B["Z0"]) * P)
    WL = (236, 236, 230)
    for z0, z1 in B["ROWS"]:
        for k in range(int((B["SX1"] - B["SX0"]) / 2.5) + 1):
            c = cx(B["SX0"] + 2.5 * k); a[rz(z0):rz(z1), c:c + 1] = WL
    for x0, x1 in (B["EX"],):
        for k in range(int((B["EZ"][1] - B["EZ"][0]) / 2.5) + 1):
            r = rz(B["EZ"][0] + 2.5 * k); a[r:r + 1, cx(x0):cx(x1)] = WL
    for z in np.arange(B["Z0"] + 1, B["Z1"], 3.0):                          # 동쪽 찻길 가운데 노란 점선
        a[rz(z):rz(z + 1.5), cx(181.2):cx(181.4)] = (214, 178, 52)
    return a


def lot(m):
    """주차장 바닥 (아스팔트·칸 줄 그림) 과 화단 섬 (돌 턱 + 잔디)"""
    B = LOT
    uvf = lambda p: ((p[0] - B["X0"]) / (B["X1"] - B["X0"]), 1.0 - (p[2] - B["Z0"]) / (B["Z1"] - B["Z0"]))
    flat(m, LOT_POLY, 0.04, "pn_lot", uvf=uvf)
    X3, Z3 = np.array([1.0, 0, 0]), np.array([0, 0, 1.0])
    for z0, z1 in B["ISLES"]:
        xc = (B["SX0"] + B["SX1"]) / 2
        m.box((xc, 0.0, z0), X3, Z3, B["SX1"] - B["SX0"], 0.2, z1 - z0, "pb_stone")
        flat(m, [(B["SX0"] + 0.15, z0 + 0.15), (B["SX1"] - 0.15, z0 + 0.15), (B["SX1"] - 0.15, z1 - 0.15), (B["SX0"] + 0.15, z1 - 0.15)], 0.205, "pn_grass")


def hedge_bed(m, x0, x1, z0, z1, hb=0.75, hh=0.8):
    """벽돌 화단 (x0..x1, z0..z1, 높이 hb) 위 생울타리 (hh). uv 는 m 단위라 길어도 늘어나지 않는다"""
    def abox(lo, hi, mat, u):
        (a, b_, c), (d, e, f) = lo, hi
        P = lambda x, y, z: np.array([x, y, z], float)
        for q, n in (([P(a, b_, f), P(d, b_, f), P(d, e, f), P(a, e, f)], (0, 0, 1)), ([P(d, b_, c), P(a, b_, c), P(a, e, c), P(d, e, c)], (0, 0, -1)),
                     ([P(a, b_, c), P(a, b_, f), P(a, e, f), P(a, e, c)], (-1, 0, 0)), ([P(d, b_, f), P(d, b_, c), P(d, e, c), P(d, e, f)], (1, 0, 0)),
                     ([P(a, e, f), P(d, e, f), P(d, e, c), P(a, e, c)], (0, 1, 0))):
            ax = 2 if abs(n[0]) else 0
            uv = [(p[ax] / u[0], p[1] / u[1]) if n[1] == 0 else (p[0] / u[0], p[2] / u[0]) for p in q]
            m.quad(q, uv, mat, np.array(n, float))
    abox((x0, -0.6, z0), (x1, hb, z1), "pj_brick", (BRICK_U, BRICK_V))      # 종합교육관과 같은 벽돌
    abox((x0 + 0.08, hb, z0 + 0.08), (x1 - 0.08, hb + hh, z1 - 0.08), "pn_hedge", (1.5, 1.5))


def plaza_inlay(m):
    """중앙광장 가운데 붉은 벽돌 무늬 (사용자 사진): 네모 띠 + 가운데 작은 네모, 광장 바닥(-0.6) 바로 위"""
    cx, cz, y = 24.5, -30.5, -0.585
    uvf = lambda p: (p[0] / 1.2, p[2] / 1.2)
    for a0, a1, b0, b1 in ((-9, 9, -9, -7.5), (-9, 9, 7.5, 9), (-9, -7.5, -7.5, 7.5), (7.5, 9, -7.5, 7.5), (-1.5, 1.5, -1.5, 1.5)):
        flat(m, [(cx + a0, cz + b0), (cx + a1, cz + b0), (cx + a1, cz + b1), (cx + a0, cz + b1)], y, "pn_redpave", uvf=uvf)


def letters(m, text, a2, t2, n2, s_c, top, ch, mat, gap=0.0, horiz=False):
    """세로 글자 블록: 글자마다 PIL 로 24 칸 격자에 그려 줄마다 이어진 칸을 상자 하나로. a2 + t2*s 가 벽 위 자리 (그림 오른쪽 = -t2), 벽에서 n2 로 0.12m"""
    from PIL import ImageDraw, ImageFont
    G = 24; px = ch / G
    font = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", G)
    T3, N3 = np.array([t2[0], 0, t2[1]]), np.array([n2[0], 0, n2[1]])
    y = top
    for i, c in enumerate(text):
        if horiz:                                                     # 가로 글자: 글자마다 오른쪽(-t2) 으로, 윗줄은 top 그대로
            s_c0, s_c = s_c, s_c - (i - (len(text) - 1) / 2) * (ch + gap)
        im = Image.new("L", (G, G + 8), 0); ImageDraw.Draw(im).text((G / 2, (G + 8) / 2), c, fill=255, font=font, anchor="mm")
        g = np.asarray(im)[4:4 + G] > 110
        for r in range(G):
            j = 0
            while j < G:
                if not g[r, j]:
                    j += 1; continue
                k = j
                while k < G and g[r, k]:
                    k += 1
                sc = s_c - ((j + k) / 2 - G / 2) * px
                m.box(P3(np.asarray(a2) + np.asarray(t2) * sc, y - (r + 1) * px), T3, N3, (k - j) * px, px, 0.12, mat)
                j = k
        if horiz:
            s_c = s_c0
        else:
            y -= ch + gap


def sanhak(m):
    """산학융합본부 (평면은 OSM, 벽은 드론 사진 webphotos/sanhak.jpg · VR KPU_indu): ㄱ자 8층 (34m).
    남북 날개 서쪽 = 붉은 벽돌 + 흰 창틀 (북쪽 끝 흰 탑), 동서 날개 북쪽 = 흰·파랑 세로 날개 커튼월 (아래 두 층 벽돌), 서쪽 끝 = 흰 탑 둘 (경기도 표, 세로 글자).
    사진에 없는 바깥 면은 같은 날개 그림을 이어 붙임 (동 = 벽돌, 남 = 흰 날개, 북 끝 = 흰 판). 지붕 둘레 흰 보 틀, 태양광 판, 옥탑. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    H = SH["H"]
    IC, NW_, NE_, E1, SE, SW, WN = (np.array(p) for p in ((200.9, 84.5), (204.7, 32.4), (222.4, 33.6), (219.0, 80.5), (217.2, 104.5), (126.6, 98.3), (128.0, 79.5)))
    along = lambda a, b, d: a + (b - a) / np.linalg.norm(b - a) * d
    white = lambda a, b: panel_face(m, a, b, 0.0, H)
    brick = lambda a, b: brick_wall(m, [a, b], 0.0, H, SANHAK_ROWS)
    # 남북 날개 서쪽 (안쪽): 안쪽 모서리에서 북으로 45m 붉은 벽돌 + 창, 나머지 북쪽 끝 흰 탑
    pb = along(IC, NW_, SH["BRICK"])
    brick(IC, pb); white(pb, NW_)
    # 동서 날개 북쪽 (안쪽): 서쪽 끝 10m 흰 탑, 그 동쪽 63m 커튼월 (entrance)
    pf = along(IC, WN, SH["FIN"])
    white(WN, pf)
    entrance(m, IC, NW_, WN, H)
    # 서쪽 끝: 흰 탑 둘 (남 = 세로 글자 탑, 북 = 흰 판 탑). 두 탑 사이 짙은 세로 틈
    pm = along(SW, WN, SH["TEXT"])
    white(SW, pm); white(pm, WN)
    t_ = (WN - SW) / np.linalg.norm(WN - SW); n_ = np.array([t_[1], -t_[0]])
    T3, N3 = np.array([t_[0], 0, t_[1]]), np.array([n_[0], 0, n_[1]])
    m.box(P3(pm, 0.0), T3, N3, 0.5, H, 0.06, "pj_dark")
    # 남쪽 탑 글자 (세로): 오른쪽(남) 큰 "경기산학융합원" 청동색, 왼쪽 "산학융합관" 짙은 남색 (사진 자리). 북쪽 탑은 흰 판만
    letters(m, "경기산학융합원", SW + n_ * 0.02, t_, n_, 1.7, H - 1.6, 1.55, "pn_bronze")
    letters(m, "산학융합관", SW + n_ * 0.02, t_, n_, 5.4, H - 2.6, 1.15, "pn_slate", gap=1.0)
    # 바깥 면: 북 끝 흰 판, 동 벽돌, 남 아래 두 층 벽돌 + 위 커튼월
    white(NW_, NE_)
    for a, b in ((NE_, E1), (E1, SE)):
        brick(a, b)
    brick_wall(m, [SE, SW], 0.0, 7.8, [(1.0, 3.3, 3.0, 2.2, "pn_glass", 0), (4.6, 7.0, 3.0, 2.2, "pn_glass", 0)], cap=None)
    fin_wall(m, SE, SW, 7.8, H, 5)
    outline = [IC, NW_, NE_, E1, SE, SW, WN]
    flat(m, [tuple(p) for p in outline], H - 0.6)
    # 지붕: 둘레 1.2m 안쪽 흰 보 틀 (높이 3.4m, 8m 마다 기둥), 동서 날개 태양광 판 줄, 옥탑
    ring = []
    for i in range(len(outline)):
        a, b, c = outline[i - 1], outline[i], outline[(i + 1) % len(outline)]
        t1 = (b - a) / np.linalg.norm(b - a); t2 = (c - b) / np.linalg.norm(c - b)
        n1, n2 = np.array([-t1[1], t1[0]]), np.array([-t2[1], t2[0]])        # 왼쪽 = 안 (이 점 순서는 바깥이 오른쪽)
        k = (n1 + n2) / np.linalg.norm(n1 + n2)
        ring.append(b + k * 1.2 / max(0.3, k @ n1))
    TOPY = H - 0.6 + 3.4
    for a, b in zip(ring, ring[1:] + ring[:1]):
        bar(m, P3(a, TOPY), P3(b, TOPY), 0.5, "pb_white")
        n_ = int(np.linalg.norm(b - a) // 8.0)
        for k in range(n_ + 1):
            q = a + (b - a) * k / max(n_, 1)
            bar(m, P3(q, H - 0.6), P3(q, TOPY - 0.25), 0.4, "pb_white")
    EXs = (SE - SW) / np.linalg.norm(SE - SW); NZs = np.array([EXs[1], -EXs[0]])
    E3, S3 = np.array([EXs[0], 0, EXs[1]]), np.array([-NZs[0], 0, -NZs[1]])
    for x0, x1 in ((14.0, 34.0), (52.0, 72.0)):
        for k in range(4):
            m.box(P3(SW + EXs * (x0 + x1) / 2 + NZs * (5.0 + k * 2.6), H - 0.6), E3, S3, x1 - x0, 0.9, 1.6, "pj_dark")
    m.box(P3(SW + EXs * 43.0 + NZs * 12.0, H - 0.6), E3, S3, 14.0, 3.2, 7.0, "pb_white")
    rm = [(196.0, 86.0), (198.5, 30.5), (226.5, 32.0), (223.5, 80.5), (222.5, 110.5), (119.5, 103.5), (121.0, 77.5)]   # 브이월드 벽이 OSM 보다 3~5m 서·남쪽에 있어 그것까지
    return [[float(x - OFF[0]), float(z - OFF[2])] for x, z in rm]


KD = dict(X0=-93.5, X1=-57.5, Z0=-22.0, Z1=55.5, H=7.6, PAR=1.0, TILE=7.5, PPM=10, D=7.0, OPEN=((0.9, 3.1), (4.4, 6.6)), FL=(0.0, 3.6))   # D: 트인 칸 안 깊이, OPEN: 트인 칸 높이, FL: 층 바닥   # 주차 데크 (위성 ortho 의 초록 옥상 주차장 네모, 높이 브이월드 ~8m)


def k_tex():
    """주차 데크 그림: 옥상 (초록 바닥, 흰 주차 칸 줄, 가운데 진한 찻길: 위성 배치) 과 옆면 한 칸 (기둥 7.5m, 두 층 트인 칸)"""
    B = KD; P = B["PPM"]; rng = np.random.default_rng(7)
    W, Hh = int((B["X1"] - B["X0"]) * P), int((B["Z1"] - B["Z0"]) * P)
    a = np.empty((Hh, W, 3), np.float32); a[:] = (92, 142, 118)
    col = lambda x: int((x - B["X0"]) * P)
    for x0, x1 in ((-87.0, -82.0), (-71.0, -63.0)):                   # 찻길 (진한 초록)
        a[:, col(x0):col(x1)] = (48, 112, 92)
    for x0, x1 in ((-93.5, -87.0), (-82.0, -71.0), (-63.0, -57.5)):    # 주차 칸 줄: 2.5m 마다 흰 줄, 찻길 쪽 끝 줄
        for k in range(int(Hh / (2.5 * P)) + 1):
            r = int(k * 2.5 * P); a[r:r + 2, col(x0):col(x1)] = (226, 230, 224)
        for x in (x0, x1):
            c_ = min(col(x), W - 2); a[:, c_:c_ + 2] = (226, 230, 224)
    a += rng.normal(0, 6, a.shape[:2])[..., None]
    t = B["TILE"]; P2 = 20; H2 = B["H"] + B["PAR"]
    w2, h2 = int(t * P2), int(H2 * P2)
    sd = np.empty((h2, w2, 4), np.float32); sd[:] = (172, 170, 162, 255)
    row = lambda y: h2 - int(y * P2)                                    # 그림 위 = 높은 곳
    sd[row(H2):row(H2 - 0.12), :, :3] = (196, 194, 186)                 # 갓돌
    sd[..., :3] += rng.normal(0, 5, sd.shape[:2])[..., None] + np.linspace(-10, 6, h2)[:, None, None]   # 아래로 갈수록 때
    for y0, y1 in B["OPEN"]:                                            # 트인 칸 = 구멍 (map_d), 기둥 0.6m 만 남김
        sd[row(y1):row(y0), int(0.6 * P2):, 3] = 0
    cl = lambda v: Image.fromarray(np.clip(v, 0, 255).astype(np.uint8))
    D = B["D"]; w3, h3 = int(t * P2), int(D * P2)                       # 안쪽 한 칸 (벽 따라 7.5m, 안으로 D): u = 벽 따라, v = 안으로
    ce = np.empty((h3, w3, 3), np.float32); ce[:] = (118, 118, 114)
    for v in (0.3, 0.7):                                                # 천장 형광등 두 줄 (벽 따라)
        r = int(v * h3); ce[r:r + 4, int(0.1 * w3):int(0.9 * w3)] = (255, 252, 236)
    ce += rng.normal(0, 4, ce.shape[:2])[..., None]
    fl = np.empty((h3, w3, 3), np.float32); fl[:] = (74, 76, 78)
    for k in range(3):                                                  # 주차 칸 줄 (2.5m, 벽에서 5.2m 까지)
        c_ = int(k * 2.5 * P2); fl[int(0.4 * P2):int(5.2 * P2), c_:c_ + 3] = (222, 224, 220)
    fl[int(5.6 * P2):int(5.75 * P2)] = (214, 178, 52)                   # 찻길 가 노란 줄
    fl += rng.normal(0, 7, fl.shape[:2])[..., None]
    bk = np.empty((h2, w2, 3), np.float32); bk[:] = (138, 136, 130)     # 안쪽 벽 (아래 노랑·검정 띠)
    bk[row(0.6):row(0.0)] = (40, 40, 40)
    for c_ in range(0, w2, 20):
        bk[row(0.6):row(0.0), c_:c_ + 10] = (220, 182, 40)
    bk += rng.normal(0, 5, bk.shape[:2])[..., None]
    return {"pk_roof": cl(a), "pk_side": cl(sd), "pk_ceil": cl(ce), "pk_floor": cl(fl[::-1]), "pk_back": cl(bk)}


def deck(m):
    """주차 데크 (위성 사진: 초록 옥상에 흰 주차 칸, 가운데 램프 지붕; 브이월드는 흐린 덩어리만 있어 다시 지음):
    옆면 = 기둥 7.5m 칸의 두 층 트인 주차장, 옥상 = 주차 칸 그림 + 콘크리트 난간 + 흰 철 난간, 가운데 램프 지붕 상자. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    B = KD; H, H2 = B["H"], B["H"] + B["PAR"]
    C = [np.array(q) for q in ((B["X0"], B["Z0"]), (B["X1"], B["Z0"]), (B["X1"], B["Z1"]), (B["X0"], B["Z1"]))]   # 북 서→동, 동 북→남, ... (바깥 오른쪽)
    for a, b in zip(C, C[1:] + C[:1]):
        L = np.linalg.norm(b - a); t = (b - a) / L; n = np.array([t[1], -t[0]]); u = L / B["TILE"]
        wall_face(m, a, b, 0.0, H2, "pk_side", [(0, 0), (u, 0), (u, 1), (0, 1)])
        ai, bi = a - n * 0.3 + t * 0.3, b - n * 0.3 - t * 0.3                  # 난간 안쪽 면 (옥상에서 보임) 과 윗면
        wall_face(m, bi, ai, H, H2, "pe_conc", [(0, 0), (L / 3, 0), (L / 3, 0.33), (0, 0.33)])
        m.quad([P3(a, H2), P3(b, H2), P3(bi, H2), P3(ai, H2)], U4, "pe_conc", np.array([0, 1.0, 0]))
        k = int(L // 3.0)                                                   # 흰 철 난간: 3m 마다 기둥, 위 띠
        for i in range(k + 1):
            q = ai + (bi - ai) * i / k + n * 0.15
            bar(m, P3(q, H2), P3(q, H2 + 1.0), 0.06, "pb_white")
        bar(m, P3(ai + n * 0.15, H2 + 1.0), P3(bi + n * 0.15, H2 + 1.0), 0.07, "pb_white")
        # 트인 칸 안: D 안쪽 벽, 층마다 바닥 (주차 칸) 과 천장 (형광등)
        D = B["D"]; aD, bD = a - n * D + t * D, b - n * D - t * D
        wall_face(m, aD, bD, 0.0, H2, "pk_back", [(0, 0), (u, 0), (u, 1), (0, 1)])
        uv = [(0, 0), (u, 0), (u - D / B["TILE"], 1), (D / B["TILE"], 1)]
        for (y0, y1), fy in zip(B["OPEN"], B["FL"]):
            m.quad([P3(a, fy + 0.02), P3(b, fy + 0.02), P3(bD, fy + 0.02), P3(aD, fy + 0.02)], uv, "pk_floor", np.array([0, 1.0, 0]))
            m.quad([P3(a, y1), P3(b, y1), P3(bD, y1), P3(aD, y1)], uv, "pk_ceil", np.array([0, -1.0, 0]))
    U, V_ = B["X1"] - B["X0"], B["Z1"] - B["Z0"]
    flat(m, [tuple(q) for q in C], H, "pk_roof", uvf=lambda p: ((p[0] - B["X0"]) / U, 1 - (p[2] - B["Z0"]) / V_))
    m.box(P3((-76.4, 35.0), H), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), 10.0, 1.6, 16.0, "pe_step")   # 가운데 램프 지붕 (위성 황토색 네모)
    rm = [(-95.0, -23.5), (-56.8, -23.5), (-56.8, 57.0), (-95.0, 57.0)]
    return [[float(x - OFF[0]), float(z - OFF[2])] for x, z in rm]


DM = dict(ANG=3.0, U0=-197.2, U1=-136.8, V0=-100.0, V1=-48.4, H=68.5, PAR=1.5, NU=-165.6, NV0=-81.0, NV1=-66.8, NH=31.5,
          MU=3.2, MV=3.1, PPM=16, VOID=(-161.0, -154.0, 49.0, 57.0, 3.0), PU0=-222.3, PU1=-183.3, PV0=-99.5, PV1=-37.0, PH=12.5)
# PU*, PV*, PH: 탑 서쪽·남쪽을 ㄱ자로 감싸는 낮은 앞 건물 (위성: 금속 차양 테두리, 옥상 정원; 사진: 주황 틀 유리 벽, 3층)
# 제1기숙사 (브이월드 지붕 높이 지도에서 잰 3도 돈 네모: 국소 좌표 u = 동, v = 남, 높이 69.6m, 동쪽 가운데 31.5m 로 낮은 홈)
# MU, MV: 창 한 칸 폭 · 층 높이 (사진 tip.jpg 남쪽 면 6칸 x 6층을 편 그림 한 장)


def d_tex():
    """제1기숙사 그림: 남쪽 면 창 6칸 x 6층 (사진 tip.jpg, 창 왼쪽 위 귀퉁이 넷), 귀퉁이 유리 칸 (청록 유리, 흰 틀)"""
    B = DM; rng = np.random.default_rng(13)
    # 창 칸 6 x 6 (한 칸 MU x MV, 64px): 사진 tip.jpg 남쪽 면에서 잰 비율·색 (주황 판, 흰 틀 청록 창 칸 폭 0.70 · 높이 0.63, 옆 갈색 판 0.24)
    # 사진을 바로 펴서 쓰면 칸마다 원근이 어긋나고 커튼·방 안이 얼룩져, 색과 비율만 따서 그린다. 칸마다 유리 빛·커튼을 조금씩 다르게
    C = 64; win = np.empty((6 * C, 6 * C, 3), np.float32)
    OR, GL_, BR, WH = np.array((227, 134, 78.)), np.array((120, 182, 162.)), np.array((59, 46, 36.)), np.array((246, 249, 243.))
    yy, xx = np.mgrid[:C, :C] / C
    for i in range(6):
        for j in range(6):
            c = np.empty((C, C, 3), np.float32); c[:] = OR
            c[(np.abs(yy - 0.5) < 0.006) | (xx < 0.012)] = OR * 0.9                     # 판 줄눈
            wy0, wy1, wx0, wx1 = 0.06, 0.69, 0.03, 0.73
            inw = (yy > wy0) & (yy < wy1) & (xx > wx0) & (xx < wx1)
            c[(yy > wy0) & (yy < wy1) & (xx >= wx1) & (xx < 0.97)] = BR                   # 옆 갈색 판
            c[inw] = WH
            gl = (yy > wy0 + 0.04) & (yy < wy1 - 0.04) & (xx > wx0 + 0.03) & (xx < wx1 - 0.03) & (np.abs(xx - (wx0 + 0.17)) > 0.012)
            tint = GL_ * rng.uniform(0.85, 1.1) + (yy[..., None] - wy0) * -30
            cur = rng.random()
            if cur < 0.35:                                                            # 커튼 (밝은 천) 반쯤
                tint = np.where((xx[..., None] > wx0 + 0.17 + rng.uniform(0.1, 0.4)), np.array((214, 222, 206.)), tint)
            elif cur < 0.5:                                                           # 어두운 방
                tint = tint * 0.55
            c[gl] = tint[gl] if tint.ndim == 3 else tint
            c[(yy > wy1 - 0.035) & (yy < wy1) & (xx > wx0) & (xx < wx1)] = WH * 0.92      # 창턱
            win[i * C:(i + 1) * C, j * C:(j + 1) * C] = c
    win += rng.normal(0, 3, win.shape[:2])[..., None]
    P = 20; gw, gh = int(6 * P), int(3.1 * P)                               # 유리 칸 한 층 (6m x 3.1m)
    g = np.empty((gh, gw, 3), np.float32); g[:] = (78, 150, 146)
    g += np.linspace(40, -10, gh)[:, None, None] + rng.normal(0, 6, (gh, gw))[..., None]
    for c in range(0, gw, int(1.0 * P)):
        g[:, c:c + 3] = (236, 238, 236)
    g[:4] = (236, 238, 236); g[int(0.9 * P):int(0.9 * P) + 3] = (236, 238, 236)
    # 앞 건물 벽 6m 한 칸 (사진 tip.jpg 앞 건물 확대): 어두운 초록 유리 판 (판마다 밝기 다름), 주황 틀 = 3m 마다 굵은 세로, 1m 마다 가는 세로,
    # 층 (4.1m) 마다 굵은 가로 + 층 위 1m 난간 줄 + 2.8m 가로대. 위 흰 금속 띠, 아래 돌 턱
    pw, phh = int(6 * P), int(B["PH"] * P)
    row = lambda y: phh - int(y * P)
    OR2 = np.array((206, 122, 50.))
    pd = np.empty((phh, pw, 3), np.float32); pd[:] = (48, 80, 68)
    for y0 in np.arange(0, B["PH"], 1.0):                                  # 유리 판마다 밝기 (하늘 비침)
        for x0 in np.arange(0, 6, 1.0):
            pd[row(min(y0 + 1, B["PH"])):row(y0), int(x0 * P):int((x0 + 1) * P)] *= rng.choice([0.85, 1.0, 1.0, 1.12, 1.3])
    pd += np.linspace(18, -6, phh)[:, None, None] + rng.normal(0, 3, (phh, pw))[..., None]
    for x in np.arange(0, 6, 1.0):                                         # 세로 틀
        w_ = 0.2 if x % 3 == 0 else 0.07
        pd[:, int(x * P):int(x * P) + max(2, int(w_ * P))] = OR2
    for y in (0.0, 4.1, 8.2):                                              # 가로 틀
        for dy, w_ in ((0.0, 0.22), (1.0, 0.07), (2.8, 0.07)):
            r = row(y + dy); pd[max(r - max(2, int(w_ * P)), 0):r] = OR2
    pd[:int(0.9 * P)] = (206, 208, 210)                                    # 위 금속 띠
    pd[phh - int(0.4 * P):] = (150, 148, 142)
    lv = np.empty((120, 120, 3), np.float32); lv[:] = (226, 214, 180)     # 흰 틀 상자의 베이지 세로 살 (사진 남쪽 면)
    for c in range(0, 120, 15):
        lv[:, c:c + 4] = (150, 140, 116)
    lv += rng.normal(0, 3, (120, 120))[..., None]
    return {k: Image.fromarray(np.clip(v, 0, 255).astype(np.uint8)) for k, v in (("pd_win", win), ("pd_glass", g), ("pd_pod", pd), ("pd_louv", lv))}


def vine_tex():
    """아치 덩굴 터널을 덮은 잎 (VR 공학관 E-G동: 연두·초록 잎 덩어리, 사이사이 빈틈): 256 x 256 RGBA, 잎 원 1800 개"""
    from PIL import ImageDraw
    rng = np.random.default_rng(77)
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    for _ in range(1800):
        x, y, r = rng.uniform(0, 256), rng.uniform(0, 256), rng.uniform(3, 9)
        g = rng.uniform(0.6, 1.15)
        c = tuple(int(min(255, v * g)) for v in ((112, 168, 52) if rng.random() < 0.6 else (70, 120, 40)))
        for ox in (-256, 0, 256):                                         # 이어 붙여도 이음매가 안 보이게 가장자리 넘김
            for oy in (-256, 0, 256):
                d.ellipse((x + ox - r, y + oy - r * 0.7, x + ox + r, y + oy + r * 0.7), fill=c + (255,))
    return im


def eg_tex():
    """E·G동 거리 (VR KPU_eg_e 서쪽 면): 게시판 게시물 면 (사진 그대로), 짙은 철골, 게시판 주황 기둥·파란 테두리, 차선규제봉 주황"""
    b = Image.open(os.path.join(VP.VR, "KPU_eg_e", "b.jpg")).convert("RGB")
    out = {"pd_board": b.crop((356, 736, 1564, 1280)).resize((512, 230))}
    f = Image.open(os.path.join(VP.VR, "KPU_eg_e", "f.jpg")).convert("RGB")      # E동 앞 가로수 사이 현수막 둘
    out["pd_ban1"] = f.crop((586, 1014, 1172, 1124)).resize((512, 96))
    out["pd_ban2"] = f.crop((0, 880, 530, 994)).resize((512, 110))
    r = Image.open(os.path.join(VP.VR, "KPU_eg_e", "r.jpg")).convert("RGB")      # 남쪽 면 가로등에 매단 세로 현수막
    out["pd_vban"] = r.crop((1272, 790, 1344, 1010)).resize((64, 196))
    bump = np.zeros((16, 64, 3), np.uint8); bump[:] = (232, 186, 30)            # 과속방지턱: 노랑·검정 칸 (VR 남쪽 면)
    for c in range(0, 64, 16):
        bump[:, c:c + 8] = (34, 34, 34)
    out["pd_bump"] = Image.fromarray(bump)
    for n, c in (("pd_steel", (62, 72, 66)), ("pd_orange", (240, 112, 24)), ("pd_blue", (52, 150, 222)), ("pd_wband", (236, 236, 232))):
        out[n] = Image.new("RGB", (8, 8), c)
    return out


def dorm1(m):
    """제1기숙사 (높이·평면은 브이월드 지붕 높이 지도, 벽은 드론 사진 webphotos/tip.jpg 의 남쪽 면 창 칸): 69.6m 네모 탑, 동쪽 가운데 31.5m 홈.
    네 면 = 사진 창 칸 그림 (주황 판, 청록 창, 갈색 판), 남·북 면 끝 앞으로 나온 유리 칸, 1층 유리 띠, 갓 띠·흰 난간, 옥상 기계 상자.
    남쪽 낮은 앞 건물 (브이월드) 은 그대로 둔다. 돌려줌: 지울 브이월드 외곽선 (원본 좌표)"""
    B = DM; a_ = math.radians(B["ANG"])
    eu, ev = np.array([math.cos(a_), math.sin(a_)]), np.array([-math.sin(a_), math.cos(a_)])
    L = lambda u, v: u * eu + v * ev                                       # 국소 (u 동, v 남) → 방 xz
    H, H2 = B["H"], B["H"] + B["PAR"]
    U0, U1, V0, V1 = B["U0"], B["U1"], B["V0"], B["V1"]

    def wall(pts, y0, y1, mat="pd_win", uo=0.0):
        """점들을 바깥이 오른쪽이 되게 이어 세운 벽 (창 칸 그림을 칸 크기대로 이어 붙임)"""
        for a, b in zip(pts, pts[1:]):
            Ln = np.linalg.norm(b - a); holes = []
            vu0, vu1, h0, h1, dep = B["VOID"]
            if np.allclose(a, L(U1, V1)) and np.allclose(b, L(U0, V1)) and y0 <= h0 and y1 >= h1:     # 남쪽 면 (동→서) 흰 틀 빈 칸 (사진 tip.jpg 왼쪽 건물 위층)
                holes = [(U1 - vu1, U1 - vu0, h0, h1)]
                t = (b - a) / Ln
                sky_void(m, a, t, np.array([t[1], -t[0]]), U1 - vu1, U1 - vu0, h0, h1, dep)
            holed(m, a, b, y0, y1, holes, mat, lambda s_, y, o=uo: ((o + s_) / (6 * B["MU"]), y / (6 * B["MV"])))
            uo += Ln
    lower = [L(U0, V0), L(U1, V0), L(U1, V1), L(U0, V1)]                   # 북 서→동, 동 북→남, 남 동→서, 서 남→북
    upper = [L(U0, V0), L(U1, V0), L(U1, B["NV0"]), L(B["NU"], B["NV0"]), L(B["NU"], B["NV1"]), L(U1, B["NV1"]), L(U1, V1), L(U0, V1)]
    GL = 4.6                                                               # 1층 유리 띠 높이
    for pts, y0, y1 in ((lower, GL, B["NH"]), (upper, B["NH"], H2)):
        wall(pts + pts[:1], y0, y1)
    for a, b in zip(lower, lower[1:] + lower[:1]):                         # 1층 유리 띠 (어두운 유리)
        wall_face(m, a, b, 0.0, GL, "pa_glass", [(0, 0), (np.linalg.norm(b - a) / 3, 0), (np.linalg.norm(b - a) / 3, 1), (0, 1)])
    # 홈 바닥 (31.5m) 지붕과 둘레 난간, 본 지붕
    flat(m, [tuple(L(u, v)) for u, v in ((B["NU"], B["NV0"]), (U1, B["NV0"]), (U1, B["NV1"]), (B["NU"], B["NV1"]))], B["NH"], "pb_roof")
    flat(m, [tuple(q) for q in upper], H, "pb_roof")
    ring = upper + upper[:1]
    for a, b in zip(ring, ring[1:]):                                       # 갓 (흰 띠) 과 안쪽 면
        t = (b - a) / np.linalg.norm(b - a); n = np.array([t[1], -t[0]])
        m.box(P3((a + b) / 2, H2 - 0.4), np.array([t[0], 0, t[1]]), np.array([n[0], 0, n[1]]), np.linalg.norm(b - a) + 0.3, 0.45, 0.2, "pb_white")
        wall_face(m, b - n * 0.3, a - n * 0.3, H, H2, "pe_conc", [(0, 0), (1, 0), (1, 0.3), (0, 0.3)])
        bar(m, P3(a - n * 0.3, H2 + 1.1), P3(b - n * 0.3, H2 + 1.1), 0.06, "pb_white")
    # 남·북 면 끝 유리 칸 (6m 폭, 1.2m 앞으로, 2층 ~ 꼭대기 아래 한 층)
    for u, v, side in ((U0 + 4.0, V1, 1), (U1 - 10.0, V1, 1), (U0 + 4.0, V0, -1), (U1 - 10.0, V0, -1)):
        c = L(u + 3.0, v); nn = ev * side
        m.box(P3(c, GL + 1.0), np.array([eu[0], 0, eu[1]]), np.array([nn[0], 0, nn[1]]), 6.0, H - 3.0 - GL - 1.0, 1.2, "pb_white")
        wall_face(m, c + eu * 3.0 * side + nn * 1.21, c - eu * 3.0 * side + nn * 1.21, GL + 1.1, H - 3.1, "pd_glass",
                  [(0, 0), (1, 0), (1, (H - 4.2 - GL) / 3.1), (0, (H - 4.2 - GL) / 3.1)])
    # 옥상: 기계 상자 셋, 계단실 (위성의 헬기장 표는 뺌), 남쪽 가운데 흰 퍼골라와 흰 굴뚝 (사진 tip.jpg 왼쪽 건물 꼭대기)
    pergola(m, L(-182.0, V1 - 2.0), eu, -ev, 24.0, 7.0, H)
    cyl(m, L(-155.0, V1 - 4.0), 0.7, H, H + 6.0, "pb_white", top="pj_dark")
    E3, S3 = np.array([eu[0], 0, eu[1]]), np.array([ev[0], 0, ev[1]])
    for u, v, w, h, d in ((-180.0, -97.0, 14.0, 3.5, 6.0), (-150.0, -95.0, 12.0, 4.0, 9.0), (-150.0, -62.0, 12.0, 3.0, 6.0), (-168.0, -96.0, 7.0, 5.5, 7.0)):
        m.box(P3(L(u, v), H), E3, S3, w, h, d, "pb_white" if h < 5 else "pe_conc")
    # 서·동 면 세로 유리 줄 둘 (사진 서쪽 면의 청록 세로 띠)
    for (a, b) in ((L(U0, V1), L(U0, V0)), (L(U1, V0), L(U1, B["NV0"]))):
        t = (b - a) / np.linalg.norm(b - a); n = np.array([t[1], -t[0]]); Ln = np.linalg.norm(b - a)
        for f in (0.3, 0.7):
            c = a + t * Ln * f + n * 0.06
            wall_face(m, c - t * 0.9, c + t * 0.9, GL, H - 1.0, "pd_glass", [(0, 0), (0.3, 0), (0.3, (H - 1 - GL) / 3.1), (0, (H - 1 - GL) / 3.1)])
    # 앞 건물 (ㄱ자, 탑 서쪽 면과 남쪽 면에 붙음): 북 A→B, (탑 벽), 동 끝 D→E, 남 E→F, 서 F→A
    PH = B["PH"]
    A_, B_, C_, D_, E_, F_ = (L(*q) for q in ((B["PU0"], B["PV0"]), (U0, B["PV0"]), (U0, V1), (B["PU1"], V1), (B["PU1"], B["PV1"]), (B["PU0"], B["PV1"])))
    for a, b in ((A_, B_), (D_, E_), (E_, F_), (F_, A_)):
        Ln = np.linalg.norm(b - a)
        wall_face(m, a, b, 0.0, PH, "pd_pod", [(0, 0), (Ln / 6, 0), (Ln / 6, 1), (0, 1)])
    # 남쪽 면 흰 틀 상자 (6m x 6.5m, 0.9m 내밀고 안은 베이지 세로 살): 사진 앞 건물 남쪽 면
    lc = L(-203.0, B["PV1"]); sv = ev
    m.box(P3(lc, 4.5), E3, np.array([sv[0], 0, sv[1]]), 6.4, 6.9, 0.9, "pb_white")
    wall_face(m, lc + eu * 2.9 + sv * 0.91, lc - eu * 2.9 + sv * 0.91, 4.7, 11.2, "pd_louv", [(0, 0), (3, 0), (3, 3), (0, 3)])
    flat(m, [tuple(q) for q in (A_, B_, C_, D_, E_, F_)], PH, "pe_step")
    for (u0, u1, v0, v1) in ((-218.0, -205.0, -46.0, -40.0), (-191.0, -186.0, -46.0, -40.0), (-216.0, -208.0, -90.0, -70.0)):   # 옥상 잔디
        flat(m, [tuple(L(u, v)) for u, v in ((u0, v0), (u1, v0), (u1, v1), (u0, v1))], PH + 0.12, "pz_green")
    m.box(P3(L(-203.0, -58.0), PH), E3, S3, 7.0, 2.6, 4.0, "pa_glass")      # 옥상 유리 채광 상자 (사진, 탑 쪽)
    # 금속 차양 테두리: 바깥 1m 내민 끝 (PH-0.6) 에서 안으로 4.5m (PH+1.3) 까지 기운 판, 끝 띠, 안쪽 난간
    for a, b in ((A_, B_), (E_, F_), (F_, A_)):
        t = (b - a) / np.linalg.norm(b - a); n = np.array([t[1], -t[0]])
        o0, o1, i0, i1 = a + n * 1.0, b + n * 1.0, a - n * 4.5, b - n * 4.5
        m.quad([P3(o0, PH - 0.6), P3(o1, PH - 0.6), P3(i1, PH + 1.3), P3(i0, PH + 1.3)], [(0, 0), (np.linalg.norm(b - a) / 4, 0), (np.linalg.norm(b - a) / 4, 1.4), (0, 1.4)], "ps_canopy", np.array([n[0], 1.0, n[1]]))
        m.quad([P3(o0, PH - 0.7), P3(o1, PH - 0.7), P3(i1, PH + 1.2), P3(i0, PH + 1.2)], U4, "pj_dark", np.array([-n[0], -1.0, -n[1]]))
        wall_face(m, o0, o1, PH - 1.3, PH - 0.6, "pb_white", [(0, 0), (1, 0), (1, 1), (0, 1)])
        bar(m, P3(i0, PH + 2.3), P3(i1, PH + 2.3), 0.05, "pb_white")
        for k in range(int(np.linalg.norm(b - a) // 2.5) + 1):
            q = i0 + (i1 - i0) * k / max(1, int(np.linalg.norm(b - a) // 2.5))
            bar(m, P3(q, PH + 1.3), P3(q, PH + 2.3), 0.04, "pb_white")
    rm = [L(U0 - 1.5, V0 - 1.5), L(U1 + 1.5, V0 - 1.5), L(U1 + 1.5, V1 + 0.8), L(U0 - 1.5, V1 + 0.8)]
    return [[float(q[0] - OFF[0]), float(q[1] - OFF[2])] for q in rm]


D2 = dict(H=55.0, PAR=1.2, GL=4.2, SW=(-117.4, -46.5), SE=(-81.5, -44.4), VOID=(0.55, 0.70, 33.0, 45.5, 3.0), DOORS=(-108.0, -95.0))
# 제2기숙사 (TIP): OSM ㄷ자 (서쪽이 트인 안마당), 15층 55m. 남쪽 면 (SW→SE) 에 흰 틀 빈 칸 (사진: 위층 가운데 동쪽, 3m 깊이),
# 1층 실내 방 둘 (tuk_interiors dorm2·dorm4) 의 문 자리 x


def pergola(m, p0, t, d, L, D, y):
    """옥상 흰 퍼골라: p0 에서 t 쪽 L m, d 쪽 D m, 바닥 y, 3.2m 위 들보 (2m 간격 가로대, 5m 간격 기둥)"""
    top = y + 3.2
    for k in range(int(L // 2) + 1):
        q = p0 + t * k * 2.0
        bar(m, P3(q, top), P3(q + d * D, top), 0.18, "pb_white")
    for q in (p0, p0 + d * D):
        bar(m, P3(q, top), P3(q + t * L, top), 0.3, "pb_white")
        for k in range(0, int(L) + 1, 5):
            bar(m, P3(q + t * k, y), P3(q + t * k, top), 0.3, "pb_white")


def sky_void(m, a, t, n, sa, sb, h0, h1, dep):
    """벽 a + t*s (바깥 n) 의 s sa~sb, 높이 h0~h1 구멍 안 빈 칸 (dep 깊이): 흰 판 뒤·옆 벽, 천장, 돌 바닥, 앞 흰 틀, 유리 난간 (기숙사 두 동 남쪽 면, 사진)"""
    pa, pb = a + t * sa, a + t * sb
    dn = -n * dep
    up = np.array([0, 1.0, 0]); t3 = np.array([t[0], 0, t[1]]); n3 = np.array([n[0], 0, n[1]])
    m.quad([P3(pa + dn, h0), P3(pb + dn, h0), P3(pb + dn, h1), P3(pa + dn, h1)], [(0, 0), (1, 0), (1, 1), (0, 1)], "ps_white", n3)
    m.quad([P3(pa, h0), P3(pa + dn, h0), P3(pa + dn, h1), P3(pa, h1)], U4, "ps_white", t3)
    m.quad([P3(pb, h0), P3(pb + dn, h0), P3(pb + dn, h1), P3(pb, h1)], U4, "ps_white", -t3)
    m.quad([P3(pa, h1), P3(pb, h1), P3(pb + dn, h1), P3(pa + dn, h1)], U4, "pb_white", -up)
    m.quad([P3(pa, h0), P3(pb, h0), P3(pb + dn, h0), P3(pa + dn, h0)], U4, "pe_step", up)
    for lo, w_, hh in ((((pa + pb) / 2), sb - sa + 1.0, 0.5),):
        m.box(P3(lo, h1), t3, n3, w_, hh, 0.2, "pb_white"); m.box(P3(lo, h0 - 0.5), t3, n3, w_, hh, 0.2, "pb_white")
    for q in (pa - t * 0.25, pb + t * 0.25):
        m.box(P3(q, h0 - 0.5), t3, n3, 0.5, h1 - h0 + 1.0, 0.2, "pb_white")
    m.box(P3((pa + pb) / 2 + dn * 0.6, h0), t3, -n3, sb - sa, 1.1, 0.05, "pa_glass")   # 빈 칸 난간 유리


def holed(m, a, b, y0, y1, holes, mat, uvf):
    """a→b 벽 (바깥 = 오른쪽 규칙은 wall_face 와 같음) 을 구멍 [(s0, s1, h0, h1)] 만 빼고 세운다. uvf(s, y) → uv"""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); t = (b - a) / L
    cuts = sorted({0.0, L} | {min(max(v, 0.0), L) for h in holes for v in h[:2]})
    for c0, c1 in zip(cuts, cuts[1:]):
        if c1 - c0 < 1e-4:
            continue
        hs = [h for h in holes if h[0] <= c0 + 1e-6 and h[1] >= c1 - 1e-6]
        ys = sorted({y0, y1} | {min(max(v, y0), y1) for h in hs for v in h[2:]})
        for ya, yb in zip(ys, ys[1:]):
            if yb - ya < 1e-4 or any(h[2] <= ya + 1e-6 and h[3] >= yb - 1e-6 for h in hs):
                continue
            wall_face(m, a + t * c0, a + t * c1, ya, yb, mat, [uvf(c0, ya), uvf(c1, ya), uvf(c1, yb), uvf(c0, yb)])


def dorm2(m):
    """제2기숙사 (TIP): 평면 OSM (ㄷ자), 높이 55m (15층), 벽은 제1기숙사와 같은 창 칸 그림 (드론 사진 tip.jpg 의 오른쪽 건물도 같은 주황 판·창).
    사진에서 보이는 남쪽 면: 위층 흰 틀 빈 칸 (3m 깊이), 동쪽 끝 유리 칸 (꼭대기 흰 세로 날개 셋), 1층 흰 판 띠 (실내 방 문 둘), 옥상 흰 퍼골라.
    돌려줌: OSM 외곽선 (원본 좌표, 바깥 기둥 건물이 따로 없어 그대로)"""
    import tuk_facades as TF
    B, DM_ = D2, DM
    H, H2, GL = B["H"], B["H"] + B["PAR"], B["GL"]
    Q = [(q[0] + OFF[0], q[1] + OFF[2]) for q in dict(TF.osm_buildings())["제2기숙사 (TIP)"]]
    Q = ccw_fix(Q[:-1] if np.allclose(Q[0], Q[-1]) else Q)
    Q = [np.array(q) for q in Q]
    SW, SE = np.array(B["SW"]), np.array(B["SE"])
    win = lambda s, y: (s / (6 * DM_["MU"]), y / (6 * DM_["MV"]))
    white = lambda s, y: (s / 8.6, y / 20.0)
    for a, b in zip(Q, Q[1:] + Q[:1]):
        south = {tuple(np.round(a, 1)), tuple(np.round(b, 1))} == {tuple(SW), tuple(SE)}
        L = np.linalg.norm(b - a); t = (b - a) / L; n = np.array([t[1], -t[0]])
        holes, gh = [], []
        if south:
            v0, v1, h0, h1, dep = B["VOID"]
            sa, sb = sorted((v0 * L if np.allclose(a, SW, atol=0.2) else (1 - v1) * L, v1 * L if np.allclose(a, SW, atol=0.2) else (1 - v0) * L))
            holes = [(sa, sb, h0, h1)]
            for x in B["DOORS"]:                                             # 문 자리 (s = 벽 따라)
                sd = (x - a[0]) / t[0]
                gh.append((sd - 0.55, sd + 0.55, 0.0, 2.15))
            sky_void(m, a, t, n, sa, sb, h0, h1, dep)
            t3, n3 = np.array([t[0], 0, t[1]]), np.array([n[0], 0, n[1]])
            # 동쪽 끝 유리 칸 (6m, 1m 내밂) 과 꼭대기 흰 날개 셋
            se_end = L if np.allclose(b, SE, atol=0.2) else 0.0
            sgn = -1 if se_end else 1
            c = a + t * (se_end + sgn * 4.0)
            m.box(P3(c, GL + 0.5), t3, n3, 6.0, H - 2.0 - GL - 0.5, 1.0, "pb_white")
            wall_face(m, c - t * 2.9 + n * 1.01, c + t * 2.9 + n * 1.01, GL + 0.6, H - 2.1, "pd_glass", [(0, 0), (1, 0), (1, (H - 2.7 - GL) / 3.1), (0, (H - 2.7 - GL) / 3.1)])
            for k in (-2.0, 0.0, 2.0):
                m.box(P3(c + t * k, H2), n3, t3, 1.6, 3.5, 0.3, "pb_white")
            # 옥상 흰 퍼골라 (남쪽 날개, 동쪽 끝 10m 에서 서쪽으로 20m, 들보 2m 간격)
            pergola(m, a + t * (se_end + sgn * 10.0) - n * 2.0, t * sgn, -n, 20.0, 7.0, H)
        holed(m, a, b, GL, H2, holes, "pd_win", win)
        holed(m, a, b, 0.0, GL, gh, "ps_white", white)
        m.box(P3((a + b) / 2, H2 - 0.4), np.array([t[0], 0, t[1]]), np.array([n[0], 0, n[1]]), L + 0.3, 0.45, 0.2, "pb_white")   # 갓 띠
        wall_face(m, b - n * 0.3, a - n * 0.3, H, H2, "pe_conc", [(0, 0), (1, 0), (1, 0.3), (0, 0.3)])                          # 난간 안쪽
    flat(m, [tuple(q) for q in Q], H, "pb_roof")
    for (x, z, w, h, d) in ((-98.0, -92.0, 10.0, 3.5, 5.0), (-84.0, -70.0, 5.0, 4.5, 8.0), (-110.0, -95.0, 6.0, 3.0, 4.0)):   # 옥상 기계 상자·계단실
        m.box(P3((x, z), H), np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), w, h, d, "pb_white" if h < 4 else "pe_conc")
    return [[float(q[0] - OFF[0]), float(q[1] - OFF[2])] for q in Q]


def main():
    mtl = textures()
    import tuk_facades as TF
    polys = dict(TF.osm_buildings())
    m = Mesh()
    fps = {}
    for spec in BLDS:
        if spec["style"] in ("admin", "jonghap", "geng", "gymn", "engp", "incub", "sanhak", "biz", "deck", "dorm1", "dorm2"):
            fps[spec["osm"]] = globals()[spec["style"]](m)
            print(spec["osm"], "admin")
            continue
        Qo, H, pents = footprint(polys[spec["osm"]])
        fps[spec["osm"]] = [list(map(float, q)) for q in Qo]             # 원본 좌표: tuk_interiors 가 이 안 브이월드를 지운다
        Q = ccw_fix([(q[0] + OFF[0], q[1] + OFF[2]) for q in Qo])        # 방 좌표
        wf, pm = (wall_curtain, "pe_par") if spec["style"] == "curtain" else (wall, "pb_brick")
        west = min(range(len(Q)), key=lambda i: (Q[(i + 1) % len(Q)][1] - Q[i][1]) / max(1e-6, math.dist(Q[i], Q[(i + 1) % len(Q)])))   # 바깥 법선 x 가 가장 작은 변
        for i in range(len(Q)):
            kw = dict(fins=False) if spec["style"] == "curtain" and spec.get("extras") and i == west else {}
            wf(m, Q[i], Q[(i + 1) % len(Q)], H, **kw)
        if spec.get("extras"):
            globals()[spec["extras"]](m, Q[west], Q[(west + 1) % len(Q)], H)
            if spec["extras"] == "e_west":
                e_entry(m)
                eg_garden(m)
        for B, h in pents:
            plain_box(m, ccw_fix([(q[0] + OFF[0], q[1] + OFF[2]) for q in B]), H - 0.6, h, pm, "pb_roof")
        # 지붕 (난간 안쪽 조금 아래)
        Q2 = np.array(Q)
        for tri in TI.ear_clip(Q2):
            pts = [np.array([Q2[j][0], H - 0.6, Q2[j][1]]) for j in tri]
            vb, tb = len(m.V), len(m.T)
            m.V += [p - OFF for p in pts]; m.T += [(p[0] / 4, p[2] / 4) for p in pts]
            a, b, c = pts
            order = (0, 1, 2) if np.cross(b - a, c - a)[1] > 0 else (0, 2, 1)
            m.lines += ["usemtl pb_roof", "f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in order)]
        print(spec["osm"], "edges", len(Q), "h %.1f" % H, "rooftop boxes", [round(h, 1) for _, h in pents])
    court(m)
    lot(m)
    plaza_inlay(m)
    json.dump(fps, open(os.path.join(OUT, "footprints.json"), "w", encoding="utf-8"), ensure_ascii=False)
    # 굽기는 조각 좌표를 메쉬 최저점에서 잰다: 셰이더의 "땅(조각 y < 1.6) 보도블록" 이 1층 창턱 윗면에 칠해지지 않게
    # 땅 아래 10m 에 아주 작은 삼각형을 하나 둔다 (화면에 안 보인다)
    vb, tb = len(m.V), len(m.T)
    base = np.array([Q[0][0], -10.0, Q[0][1]])
    m.V += [base - OFF, base + np.array([0.01, 0, 0]) - OFF, base + np.array([0, 0, 0.01]) - OFF]; m.T += [(0, 0)] * 3
    m.lines += ["usemtl pb_stone", "f %d/%d %d/%d %d/%d" % (vb + 1, tb + 1, vb + 2, tb + 2, vb + 3, tb + 3)]
    with open(os.path.join(OUT, "procbld.obj"), "w") as f:
        f.write("mtllib procbld.mtl\ng procbld\n")
        f.write("".join("v %.4f %.4f %.4f\n" % tuple(p) for p in m.V))
        f.write("".join("vt %.5f %.5f\n" % tuple(u) for u in m.T))
        f.write("\n".join(m.lines) + "\n")
    open(os.path.join(OUT, "procbld.mtl"), "w").write(mtl)
    print("tris", sum(1 for l in m.lines if l.startswith("f ")))


if __name__ == "__main__":
    main()
