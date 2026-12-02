"""24번 방 한국공학대학교: 학교 누리집 캠퍼스 안내의 건물 드론 사진(raw/webphotos)을 펴서 건물 벽에 입힌다.

실행: python tools/tuk_facades.py        (vworld_ortho.py --room 24 다음, bake_level_room.py --room 24 전)
읽음: raw/webphotos/*.jpg (https://www.tukorea.ac.kr/tukorea/1085/subview.do 의 건물 사진), raw/vworld/vworld_r.obj, OSM 건물 외곽선(raw/osm.json)
씀:   raw/facade/<이름>.jpg (건물마다 높이에 맞춰 쌓은 앞면), raw/vworld/vworld_rt.obj (+ .mtl)
방법: 사진마다 앞면 네 귀퉁이(사진 % 좌표)로 원근을 펴고(호모그래피), 필요하면 창 가운데가 고르게 되도록 가로를 한 번 더 편다.
      편 그림에서 되풀이되는 칸(창 칸 정수 개 x 층)을 잘라, 건물 높이만큼 위 띠 + 되풀이 띠로 쌓는다.
      OSM 건물 외곽선(이름)으로 브이월드 벽 삼각형이 어느 건물인지 찾고, 벽을 따라간 거리 / 칸 폭 을 u, 높이 / 건물 높이 를 v 로 준다.
"""
import json, math, os, sys, urllib.parse, urllib.request
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG

RAW = CFG.RAW
PH = os.path.join(RAW, "webphotos")
OUT = os.path.join(RAW, "facade")

# 앞면: 사진, 네 귀퉁이(%, 왼위·오른위·오른아래·왼아래), 편 크기, 창 가운데(고르게 펴기, 없으면 생략),
#       잘라 쓸 x 범위, 위 띠 y 범위(없으면 None), 되풀이 띠 y 범위, 1m 당 픽셀
FACES = {
    "brick": dict(photo="eng_a.jpg", quad=(35.7, 38.9, 60, 37.6, 60, 68.9, 35.7, 76.3), size=(1000, 800), even=None,
                  x=(120, 820), top=(20, 245), rep=(245, 640), ppm=62.0),
    "eng_g": dict(photo="eng_g.jpg", quad=(18.0, 44.0, 66.5, 29.8, 66.5, 56.0, 18.0, 72.0), size=(1200, 500), even=(165, 415, 640, 840, 1020),
                  x=(300, 1200), top=None, rep=(75, 345), ppm=75.0),
    "eng_e": dict(photo="eng_e.jpg", quad=(48, 43.0, 88, 30.0, 88, 52.5, 48, 71.0), size=(1400, 600), even=None,
                  x=(30, 1130), top=None, rep=(0, 545), ppm=75.7),
    "eng_p": dict(photo="eng_p.jpg", quad=(21, 34, 64.5, 30.5, 64.5, 62.5, 21, 84.5), size=(900, 1000), even=None,
                  x=(0, 900), top=(0, 145), rep=(145, 415), ppm=79.0),
    "gym": dict(photo="gym.jpg", quad=(35, 50.5, 86, 45.5, 86, 67.0, 35, 79.5), size=(1400, 500), even=None,
                x=(0, 1400), top=None, rep=(0, 500), ppm=55.0),
    "admin": dict(photo="admin.jpg", quad=(6.5, 56.0, 65, 50.5, 65, 64.8, 7.5, 74.0), size=(1400, 400), even=None,
                  x=(0, 1400), top=None, rep=(0, 400), ppm=66.0),
    "biz": dict(photo="biz.jpg", quad=(49.2, 30.5, 68.6, 27.6, 65.5, 86.6, 51.2, 90.0), size=(500, 1500), even=None,
                x=(0, 500), top=None, rep=(0, 1500), ppm=25.0, whole=True),
    "sanhak": dict(photo="sanhak.jpg", quad=(48.2, 35.8, 76.8, 41.5, 76.8, 69.0, 48.2, 52.5), size=(1400, 700), even=None,
                   x=(0, 1400), top=None, rep=(30, 560), ppm=36.8),
    # 종합교육관: 학교 전경사진 "종합교육관"(정면, 1773px) 정문 오른쪽 깨끗한 벽 (좁은 창 다섯 칸). 위 띠 = 지붕 난간 + 맨 위층, 되풀이 = 아래층 한 층
    "jg": dict(photo="../research/board/40532/000.jpg", quad=(55.84, 44.84, 67.12, 44.84, 67.12, 62.61, 55.84, 62.61), size=(600, 630), even=None,
               x=(0, 600), top=(0, 330), rep=(330, 630), ppm=75.0),
    # 공학관 E동: E동 VR(정면에서 찍음, 약 30px/m) 나무 사이 깨끗한 띠 (흰 세로 루버 + 유리 네 칸, 유리층만), 건물 높이에 그대로 맞춤
    "eng_e2": dict(photo="../research/vr/KPU_e_en/f.jpg", quad=(44.30, 15.63, 56.15, 15.63, 56.15, 41.50, 44.30, 41.50), size=(485, 1060),
                   even=None, x=(0, 485), top=None, rep=(0, 1060), ppm=60.0, whole=True),     # 1층 앞 나무·잎 끝이 안 들어가게 유리층만
    # 행정동: 행정동 VR(정면) 현수막 오른쪽 띠 (곡면 유리 위층 + 1층 기둥·벽돌), 건물 높이에 맞춤. 정면(남)은 VR 투영 그대로
    "admin2": dict(photo="../research/vr/KPU_admi/f.jpg", quad=(25.0, 18.12, 42.48, 18.12, 42.48, 54.39, 25.0, 54.39), size=(358, 743),
                   even=None, x=(0, 358), top=None, rep=(0, 743), ppm=45.9, whole=True),
    # 시흥비즈니스센터: 구글 이미지 (학교 운동장에서 본 고층, research/find_biz.json 25번) 오른쪽 면 위쪽 (나무 없는 곳), 파랑·흰 세로 줄무늬를 위로 되풀이
    "biz2": dict(photo="../research/search/img/9c6975dea0cc.jpg", quad=(26.7, 21.5, 39.1, 22.5, 39.1, 43.6, 26.7, 42.8), size=(400, 460), even=None,
                 x=(0, 400), top=None, rep=(0, 460), ppm=20.0),
    # 산학융합본부: 산학융합본부 VR 앞 면 오른쪽 (유리 커튼월 격자, 거의 정면), 나무·간판 없는 위쪽 다섯 층을 되풀이
    "sanhak2": dict(photo="../research/vr/KPU_indu/f.jpg", quad=(80.08, 0.0, 99.6, 0.0, 99.6, 26.37, 80.08, 26.37), size=(400, 540), even=None,
                    x=(0, 400), top=None, rep=(0, 540), ppm=27.5),
    "orange": dict(photo="sanhak.jpg", quad=(16, 33.5, 46.5, 32.0, 46.5, 54.5, 16.5, 63.5), size=(900, 700), even=None,
                   x=(140, 900), top=None, rep=(100, 640), ppm=27.0),
}
# OSM 건물 이름 → 앞면
BUILDINGS = {"공학관A동": "brick2", "공학관B동": "brick2", "공학관C동": "brick2", "공학관D동": "brick2", "종합교육관": "jg", "제1기숙사": "orange",
             "공학관G동": "eng_g", "공학관E동": "eng_e2", "공학관P동": "eng_p", "창업보육센터": "eng_p", "체육관": "gym", "행정동": "admin2",
             "시흥비즈니스센터": "biz2", "산학융합본부": "sanhak2", "제2기숙사 (TIP)": "orange"}


def rectify(f):
    im = Image.open(os.path.join(PH, f["photo"])).convert("RGB"); iw, ih = im.size
    q = f["quad"]; W, H = f["size"]
    src = [(q[i] / 100 * iw, q[i + 1] / 100 * ih) for i in range(0, 8, 2)]
    dst = [(0, 0), (W, 0), (W, H), (0, H)]
    A, B = [], []
    for (x, y), (u, v) in zip(dst, src):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y]); B.append(u)
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y]); B.append(v)
    coef = np.linalg.solve(np.array(A, float), np.array(B, float))
    a = np.asarray(im.transform((W, H), Image.PERSPECTIVE, tuple(coef), Image.BICUBIC), np.float32)
    if f["even"]:
        c = np.array(f["even"], float); k = np.arange(len(c))
        Aa, Bb, Cc = np.linalg.lstsq(np.stack([k, np.ones_like(k), -k * c], 1), c, rcond=None)[0]
        period = 300
        u = np.arange(period * len(c)); kk = u / period - 0.5
        xs = np.clip((Aa * kk + Bb) / (Cc * kk + 1), 0, W - 1.001); x0 = np.floor(xs).astype(int); fr = (xs - x0)[None, :, None]
        a = a[:, x0] * (1 - fr) + a[:, np.minimum(x0 + 1, W - 1)] * fr
    return a


# 공학관 A~D 붉은 벽돌 앞면 (사진 짜깁기 없이 실제 사진 조각만):
#   1층 칸 = C-D 사이 VR 근거리 사진의 넓은 창 하나 (빨간 창틀, 하늘색 창턱, 좌우 벽돌 기둥 1.2m) → 폭 BAY2 x 높이 G_H
#   위층 칸 = 드론 사진(A동)을 편 것에서 표지판 없는 창 둘 (좁은 창 + 아래 흰 실외기 덮개, 창 간격 2.4m) → 폭 BAY2 x 층 높이 FLOOR_H
#   tuk_interiors.py 가 위층 창 아래 흰 덮개를 3D 상자로 덧붙인다 (BRICK2_WIN_U: 벽 u 좌표에서 창 가운데 = 1.516 + 2.4k m)
BAY2, G_H, FLOOR_H, PPM2 = 4.8, 4.4, 3.8, 100.0
BRICK2_WIN_U, BRICK2_WIN_P = 1.516, 2.4


def brick2(h_m):
    a = rectify(FACES["brick"])
    up = Image.fromarray(a[245:640, 520:805].astype(np.uint8)).resize((int(BAY2 * PPM2), int(FLOOR_H * PPM2)), Image.LANCZOS)
    vr = Image.open(os.path.join(RAW, "research", "vr", "KPU_cd_e", "r.jpg")).convert("RGB").crop((0, 560, 420, 1205))
    win = vr.crop((20, 0, 370, 645))                              # 창 (좌우 벽돌 기둥 빼고)
    pier = vr.crop((370, 0, 420, 645))
    k = 350 / 2.4                                                 # 창 폭 2.4m → 이 사진 1m 당 픽셀
    pw = int(1.2 * k)
    g = Image.new("RGB", (pw * 2 + 350, 645))
    for x in range(0, pw, 50):
        g.paste(pier, (x, 0)); g.paste(pier, (pw + 350 + x, 0))
    g.paste(win, (pw, 0))
    g = g.resize((int(BAY2 * PPM2), int(G_H * PPM2)), Image.LANCZOS)
    H = int(max(h_m, G_H) * PPM2)
    img = Image.new("RGB", (g.width, H))
    y = H - g.height
    img.paste(g, (0, y))                                          # 아래가 1층
    while y > 0:
        y -= up.height
        img.paste(up, (0, y))
    return np.asarray(img, np.float32), BAY2


def brick_detail(img, ppm, out_ppm=90.0):
    """흐린 벽돌 사진(25~60 px/m)에 C-D 사이 VR 근거리 사진(약 146 px/m) 벽돌 줄눈 결을 곱한다 (벽돌 색인 곳만, 창은 그대로).
    결 = 그 사진 밝기 / 9px 평균 (밝기 비). 그림을 out_ppm 으로 키운 뒤 곱한다"""
    src = np.asarray(Image.open(os.path.join(RAW, "research", "vr", "KPU_cd_e", "r.jpg")).convert("L").crop((0, 560, 420, 680)), np.float32)
    k = 9
    pad = np.pad(src, k, mode="reflect"); c = pad.cumsum(0).cumsum(1); c = np.pad(c, ((1, 0), (1, 0)))
    w = 2 * k + 1
    blur = (c[w:, w:] - c[:-w, w:] - c[w:, :-w] + c[:-w, :-w]) / (w * w)
    det = np.clip(src / np.maximum(blur[:src.shape[0], :src.shape[1]], 1), 0.7, 1.3)
    s_ = out_ppm / (350 / 2.4)                                    # 그 사진 1m = 350/2.4 px
    det = np.asarray(Image.fromarray(((det - 0.7) / 0.6 * 255).astype(np.uint8)).resize(
        (max(8, int(det.shape[1] * s_)), max(8, int(det.shape[0] * s_))), Image.LANCZOS), np.float32) / 255 * 0.6 + 0.7
    H, W = int(img.shape[0] * out_ppm / ppm), int(img.shape[1] * out_ppm / ppm)
    big = np.asarray(Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), np.float32)
    tile = np.tile(det, (H // det.shape[0] + 1, W // det.shape[1] + 1))[:H, :W]
    r, g, b = big[..., 0], big[..., 1], big[..., 2]
    brick = ((r > g + 25) & (r > b + 25)).astype(np.float32)[..., None]
    return big * (1 + (tile[..., None] - 1) * 0.9 * brick)


def stack(f, a, h_m):
    """건물 높이 h_m 만큼: 위 띠(있으면) + 되풀이 띠를 아래로 쌓는다. 반환 그림, 칸 폭(m)"""
    x0, x1 = f["x"]
    rep = a[f["rep"][0]:f["rep"][1], x0:x1]
    if f.get("whole"):
        return rep, (x1 - x0) / f["ppm"]
    top = a[f["top"][0]:f["top"][1], x0:x1] if f["top"] else rep[:0]
    need = int(max(h_m, 4.0) * f["ppm"])
    rows = [top]
    tot = top.shape[0]
    while tot < need:
        rows.append(rep); tot += rep.shape[0]
    img = np.concatenate(rows, 0)[:need]
    return img, (x1 - x0) / f["ppm"]


KX = None


def ll_to_room(lat, lon):
    A_, E2 = 6378137.0, 6.69437999014e-3
    s = math.sin(math.radians(CFG.LAT0))
    RN = A_ / math.sqrt(1 - E2 * s * s); RM = A_ * (1 - E2) / (1 - E2 * s * s) ** 1.5
    e = math.radians(lon - CFG.LON0) * RN * math.cos(math.radians(CFG.LAT0)); n = math.radians(lat - CFG.LAT0) * RM
    c, sn = math.cos(math.radians(CFG.ROT_DEG)), math.sin(math.radians(CFG.ROT_DEG))
    X, Y = e * c - n * sn, e * sn + n * c
    return X, CFG.CY - Y


def osm_buildings():
    path = os.path.join(RAW, "osm.json")
    if not os.path.exists(path):
        lat, lon = CFG.LAT0, CFG.LON0
        dl, dn = 400 / 110950, 400 / 88400
        bb = f"{lat-dl},{lon-dn},{lat+dl},{lon+dn}"
        q = f'[out:json][timeout:90];(way["building"]({bb}););out geom tags;'
        r = urllib.request.Request("https://overpass-api.de/api/interpreter", urllib.parse.urlencode({"data": q}).encode(), {"User-Agent": "cube-classproject/1.0"})
        open(path, "wb").write(urllib.request.urlopen(r, timeout=120).read())
    d = json.load(open(path, encoding="utf-8"))
    out = []
    for e in d["elements"]:
        n = e.get("tags", {}).get("name")
        if n in BUILDINGS and "geometry" in e:
            out.append((n, np.array([ll_to_room(p["lat"], p["lon"]) for p in e["geometry"]])))
    return out


def poly_dist(px, pz, P):
    """외곽선 안이면 0, 밖이면 가장 가까운 변까지 거리"""
    if inside(px, pz, P, 0.0):
        return 0.0
    best = 1e9
    for i in range(len(P)):
        a, b = P[i - 1], P[i]
        ab = b - a; L2 = ab @ ab or 1
        t = max(0, min(1, ((px - a[0]) * ab[0] + (pz - a[1]) * ab[1]) / L2))
        best = min(best, math.hypot(a[0] + ab[0] * t - px, a[1] + ab[1] * t - pz))
    return best


def inside(px, pz, P, margin=2.5):
    xs, zs = P[:, 0], P[:, 1]
    c = False
    for i in range(len(P)):
        x0, z0, x1, z1 = xs[i], zs[i], xs[i - 1], zs[i - 1]
        if (z0 > pz) != (z1 > pz) and px < x0 + (x1 - x0) * (pz - z0) / (z1 - z0):
            c = not c
    if c:
        return True
    for i in range(len(P)):          # 외곽선에서 margin 안 (브이월드와 지도가 조금 어긋난다)
        a, b = P[i - 1], P[i]
        ab = b - a; L2 = ab @ ab or 1
        t = max(0, min(1, ((px - a[0]) * ab[0] + (pz - a[1]) * ab[1]) / L2))
        if math.hypot(a[0] + ab[0] * t - px, a[1] + ab[1] * t - pz) < margin:
            return True
    return False


def main():
    os.makedirs(OUT, exist_ok=True)
    blds = osm_buildings()
    print("osm buildings", len(blds), sorted({b[0] for b in blds}))
    src = os.path.join(RAW, "vworld", "vworld_r.obj")
    lines = open(src).read().split("\n")
    V = np.array([list(map(float, l.split()[1:4])) for l in lines if l.startswith("v ")])
    faces = [(i, [tuple(int(x) for x in t.split("/")) for t in l.split()[1:]]) for i, l in enumerate(lines) if l.startswith("f ")]
    # 삼각형 → 건물
    owner = {}
    for li, idx in faces:
        p = V[[k[0] - 1 for k in idx]]
        n = np.cross(p[1] - p[0], p[2] - p[0]); ln = np.linalg.norm(n)
        if ln < 1e-9 or abs(n[1] / ln) > 0.35:
            continue
        c = p.mean(0)
        # 안에 들면 그 건물, 아니면 12m 안의 가장 가까운 건물 (브이월드 모델과 지도 외곽선이 몇 m 어긋난 곳이 있다)
        best, bd = None, 12.0
        for name, P in blds:
            d = poly_dist(c[0], c[2], P)
            if d < bd:
                best, bd = name, d
        if best:
            owner[li] = (best, n / ln)
    # 건물 높이
    height = {}
    for li, (name, _) in owner.items():
        p = V[[k[0] - 1 for k in dict(faces)[li]]]
        height[name] = max(height.get(name, 0.0), float(p[:, 1].max()))
    print("walls matched", len(owner), {k: round(v, 1) for k, v in height.items()})
    # 건물마다 그림
    rect = {}
    tile = {}
    for name, h in height.items():
        key = BUILDINGS[name]
        if key == "brick2":
            img, w_m = brick2(h)
        else:
            if key not in rect:
                rect[key] = rectify(FACES[key])
            img, w_m = stack(FACES[key], rect[key], h)
        if key in ("brick2", "jg"):
            img = brick_detail(img, img.shape[1] / w_m)
        fn = "fac_%s_%d.jpg" % (key, int(round(h)))
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(os.path.join(OUT, fn), quality=90)
        tile[name] = (fn[:-4], w_m, h)
    # OBJ 다시 쓰기
    nvt = sum(1 for l in lines if l.startswith("vt "))
    extra, body, grp, cur = [], [], None, None
    fdict = dict(faces)
    for i, l in enumerate(lines):
        if l.startswith("g "):
            grp = l
        if l.startswith("usemtl"):
            cur = l
        if i in owner and owner[i][0] in tile:
            name, n = owner[i]
            mat, w_m, h = tile[name]
            ang = math.atan2(n[2], n[0]); ang = round(ang / math.radians(5)) * math.radians(5)
            t = (-math.sin(ang), math.cos(ang))
            idx = fdict[i]; ts = []
            for k in idx:
                q = V[k[0] - 1]
                extra.append(((q[0] * t[0] + q[2] * t[1]) / w_m, max(0.0, q[1]) / h)); ts.append(nvt + len(extra))
            body += [grp, "usemtl " + mat, "f %d/%d %d/%d %d/%d" % (idx[0][0], ts[0], idx[1][0], ts[1], idx[2][0], ts[2])]
            if cur:
                body.append(cur)
            continue
        if not (l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib")):
            body.append(l)
    head = ["mtllib vworld_rt.mtl"] + [l for l in lines if l.startswith("v ") or l.startswith("vt ")] + ["vt %.6f %.6f" % e for e in extra]
    open(os.path.join(RAW, "vworld", "vworld_rt.obj"), "w").write("\n".join(head + body) + "\n")
    mtl = open(os.path.join(RAW, "vworld", "vworld_r.mtl")).read()
    for name, (mat, _, _) in tile.items():
        if "newmtl " + mat + "\n" not in mtl:
            mtl += "newmtl %s\nmap_Kd ../facade/%s.jpg\n" % (mat, mat)
    open(os.path.join(RAW, "vworld", "vworld_rt.mtl"), "w").write(mtl)
    print("retextured walls", len([i for i in owner if owner[i][0] in tile]), "textures", len(tile))


if __name__ == "__main__":
    main()
