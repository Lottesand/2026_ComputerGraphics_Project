"""24번 방 한국공학대학교: 눈높이 땅 사진 고치기. 항공사진은 해가 낮을 때 찍혀 건물 사이 땅이 그늘로 새까맣고, 나무 잎이 땅에 찍혀 있다
(나무는 3D 로 서 있고 그림자도 진다). 방 좌표로 다시 뽑은 땅 그림(GPX px/m)에서

  그늘: 건물 아닌 땅 중 둘레(WIN m) 밝은 땅 평균의 0.6 배보다 어두운 곳 → 둘레 밝은 땅 평균색 / 둘레 그늘 평균색 만큼 (채널마다) 밝힌다
  나무: 초록·거친 곳(tuk_props 와 같은 기준) → 둘레 나무 아닌 땅 평균색으로 메운다

실행: python tools/tuk_terrain.py → python tools/tuk_ground.py → python tools/bake_level_room.py --room 24
읽음: raw/ortho/ground_t.obj (+ .mtl)      씀: raw/ortho/ground_fix.jpg, raw/ortho/ground_t.obj 를 고쳐 씀 (방 안 땅 칸 = ground_fix 재질 + 방 좌표 uv)
"""
import os, sys
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP
import tuk_props as TP
import tuk_terrain as TT
import tuk_interiors as TI

RAW = CFG.RAW
OFF = VP.OFF
GPX = 6.0                          # 1m 당 픽셀
MX, MZ = TP.HX + 20.0, TP.HZ + 20.0     # 그림이 덮는 방 좌표 반경 (방 + 20m: 경계에 걸친 땅 칸까지)
WIN = 15                           # 그늘 밝히기 창 반경 (m)


def box_mean_masked(a, m, r):
    """m 인 픽셀만으로 (2r+1)^2 상자 평균 (채널마다). 비면 0"""
    s = TP.box_mean(a * m, r)
    c = TP.box_mean(m.astype(np.float64), r)
    return s / np.maximum(c, 1e-6), c


# OSM 길 폭 (m): 이 길들은 아스팔트. footway·pedestrian·steps 는 보도블록 그대로
ROAD_W = {"primary": 14, "secondary": 12, "tertiary": 10, "residential": 7, "unclassified": 6, "service": 5}


def osm_masks(shape):
    """(아스팔트, 잔디, 운동장) 마스크. raw/osm_roads.json (Overpass: highway·amenity=parking·landuse·leisure)"""
    import json
    from PIL import ImageDraw
    import tuk_vr_pose as TPose
    d = json.load(open(os.path.join(RAW, "osm_roads.json"), encoding="utf-8"))
    ims = {k: Image.new("L", (shape[1], shape[0]), 0) for k in ("asph", "grass", "pitch", "park", "track")}
    dr = {k: ImageDraw.Draw(v) for k, v in ims.items()}

    def px(p, fit=False):
        x, z = TPose.ll_to_room(p["lat"], p["lon"])
        if fit:    # shortcut: 트랙 네모만 항공사진 빨간 줄에 맞춘 남북 맞춤 (OSM z 11~91 → 사진 7.3~85.3), 다른 트랙이 생기면 따로 잴 것
            z = 7.3 + (z - 11.0) * (85.3 - 7.3) / 80.0
        return ((x + MX) * GPX, (z + MZ) * GPX)
    for e in d["elements"]:
        t = e.get("tags", {}); g = e.get("geometry")
        if not g:
            continue
        pts = [px(p) for p in g]
        if t.get("highway") in ROAD_W and t.get("area") != "yes":
            dr["asph"].line(pts, fill=255, width=int(ROAD_W[t["highway"]] * GPX), joint="curve")
        elif t.get("amenity") == "parking" and len(pts) > 2:
            dr["asph"].polygon(pts, fill=255); dr["park"].polygon(pts, fill=255)
        elif (t.get("landuse") == "grass" or t.get("leisure") == "park") and len(pts) > 2:
            dr["grass"].polygon(pts, fill=255)
        elif t.get("leisure") in ("pitch", "track", "sports_centre") and len(pts) > 2:
            dr["pitch"].polygon(pts, fill=255)
            if t.get("leisure") == "track":
                dr["track"].polygon([px(p, True) for p in g], fill=255)
    return tuple(np.asarray(ims[k]) > 0 for k in ("asph", "grass", "pitch", "park", "track"))


LINE_W = 0.25                      # 노면 표시 줄 폭 (m): 실제 15cm 는 땅 그림 6px/m 에서 1px 도 안 돼 조금 굵게
DASH = (3.0, 5.0)                  # 흰 점선 (칠, 빈칸) m


def road_marks(shape):
    """OSM 길에서 노면 표시 (흰, 노랑) 마스크. 한국 도로 방식:
       양방향 (tertiary·residential·unclassified) = 가운데 노란 겹선, 차로가 넷 이상이면 방향마다 흰 점선 차로 경계,
       일방 (중앙분리대로 나뉜 tertiary) = 왼쪽 (분리대 쪽) 노란 실선, 오른쪽 흰 실선, 사이 흰 점선 차로 경계,
       횡단보도 (footway=crossing) = 길 방향으로 4m 긴 흰 막대를 건너는 쪽으로 0.5m 칠·0.5m 빈칸.  service (캠퍼스 안 길·주차 통로) 는 표시 없음"""
    import json
    from PIL import ImageDraw
    import tuk_vr_pose as TPose
    d = json.load(open(os.path.join(RAW, "osm_roads.json"), encoding="utf-8"))
    ims = {k: Image.new("L", (shape[1], shape[0]), 0) for k in ("white", "yellow")}
    dr = {k: ImageDraw.Draw(v) for k, v in ims.items()}

    def P(x, z):
        return ((x + MX) * GPX, (z + MZ) * GPX)

    def rect(k, a, t, n, l0, l1, w0, w1):
        """a + t*l + n*w (l0~l1, w0~w1) 네모를 칠함"""
        dr[k].polygon([P(*(a + t * l + n * w)) for l, w in ((l0, w0), (l1, w0), (l1, w1), (l0, w1))], fill=255)

    def line(k, pts, off, dash=None):
        """중심선 pts 에서 왼쪽으로 off m 떨어진 줄 (dash 면 점선, 위상은 마디를 넘어 이어짐)"""
        ph = 0.0
        for a, b in zip(pts, pts[1:]):
            L = np.linalg.norm(b - a)
            if L < 1e-3:
                continue
            t = (b - a) / L; n = np.array([-t[1], t[0]])
            if dash is None:
                rect(k, a, t, n, -LINE_W / 2, L + LINE_W / 2, off - LINE_W / 2, off + LINE_W / 2)
                continue
            l = -ph
            while l < L:
                l0, l1 = max(l, 0.0), min(l + dash[0], L)
                if l1 > l0:
                    rect(k, a, t, n, l0, l1, off - LINE_W / 2, off + LINE_W / 2)
                l += dash[0] + dash[1]
            ph = (L + ph) % (dash[0] + dash[1])
    n_ = {"two": 0, "one": 0, "cross": 0}
    for e in d["elements"]:
        t = e.get("tags", {}); g = e.get("geometry")
        hw = t.get("highway")
        if not g or len(g) < 2:
            continue
        pts = [np.array(TPose.ll_to_room(p["lat"], p["lon"])) for p in g]
        if hw == "footway" and t.get("footway") == "crossing":
            n_["cross"] += 1
            for a, b in zip(pts, pts[1:]):
                L = np.linalg.norm(b - a)
                if L < 1e-3:
                    continue
                tt = (b - a) / L; nn = np.array([-tt[1], tt[0]])
                for l in np.arange(0.25, L, 1.0):
                    rect("white", a, tt, nn, l, min(l + 0.5, L), -2.0, 2.0)
            continue
        if hw not in ("primary", "secondary", "tertiary", "residential", "unclassified"):
            continue
        W = ROAD_W[hw]; lanes = int(t.get("lanes", "2").split(";")[0] or 2)
        if t.get("oneway") == "yes":
            n_["one"] += 1
            line("yellow", pts, -(W / 2 - 0.5))                          # n 은 진행 방향 오른쪽 (방 좌표 z = 남): 왼쪽 = 분리대
            line("white", pts, W / 2 - 0.5)
            lw = (W - 1.0) / max(lanes, 1)
            for k in range(1, lanes):
                line("white", pts, -(W / 2 - 0.5) + k * lw, DASH)
        else:
            n_["two"] += 1
            for o in (-0.2, 0.2):
                line("yellow", pts, o)
            per = max(lanes // 2, 1)
            if per > 1:
                lw = (W / 2 - 0.5) / per
                for k in range(1, per):
                    for sg in (-1, 1):
                        line("white", pts, sg * (0.2 + k * lw), DASH)
    # 교차로 횡단보도: 길 둘 이상이 만나는 마디에서, 차선 있는 길 팔마다 (그리고 차선 있는 길로 드는 service 팔) 교차로 끝에서 2m 떨어져
    # 3m 길이 흰 막대를 길 폭을 가로질러 0.5m 칠·0.5m 빈칸 (OSM 횡단보도는 방 안에 하나도 없음)
    MAIN = ("primary", "secondary", "tertiary", "residential", "unclassified")
    ways, at = [], {}
    for e in d["elements"]:
        t = e.get("tags", {}); g = e.get("geometry")
        if g and len(g) > 1 and t.get("highway") in ROAD_W and t.get("area") != "yes":
            k = len(ways); ways.append((t["highway"], [np.array(TPose.ll_to_room(p["lat"], p["lon"])) for p in g]))
            for i, p in enumerate(g):
                at.setdefault((p["lat"], p["lon"]), []).append((k, i))
    for key, hits in at.items():
        if len({k for k, _ in hits}) < 2 or not any(ways[k][0] in MAIN for k, _ in hits):
            continue
        for k, i in hits:
            hw, pts = ways[k]
            others = max(ROAD_W[ways[k2][0]] for k2, _ in hits if k2 != k)
            for j in (i - 1, i + 1):
                if not 0 <= j < len(pts):
                    continue
                L = np.linalg.norm(pts[j] - pts[i])
                d0 = others / 2 + 2.0
                if L < d0 + 6.0:
                    continue
                tt = (pts[j] - pts[i]) / L; nn = np.array([-tt[1], tt[0]]); W = ROAD_W[hw]
                for w in np.arange(-W / 2 + 0.5, W / 2 - 0.4, 1.0):
                    rect("white", pts[i], tt, nn, d0, d0 + 3.0, w, w + 0.5)
                n_["cross"] += 1
    print("road marks: two-way %(two)d  one-way %(one)d  crossings %(cross)d" % n_)
    return tuple(np.asarray(ims[k]) > 0 for k in ("white", "yellow"))


# 공학관 E동 앞 주차장 (OSM 주차장 x 116~200, z -16~80; 드론 사진 webphotos/eng_e.jpg): 차 소품 줄 (tuk_props 항공사진 차) 에 맞춘 칸
ELOT = dict(BOX=(116.0, 200.0, -16.0, 80.0), ROWS=(1.0, 11.0, 19.0, 29.0, 38.0, 48.0), X0=124.75, X1=172.25,
            COL=187.0, CZ0=-11.25, CZ1=36.25, STRIP=(130.0, 186.0, -11.0, -5.0), WALK=(124.0, 191.0, -19.5, -11.0))


# G동·D동·E동 사이 거리 (항공사진): G동 남쪽 길 옆 수직 주차 한 줄, 그 남쪽 관목 정원 블록 (가운데 다듬은 생울타리, tuk_procbld.eg_garden),
# E동 서쪽 남북 길을 건너는 횡단보도
EGD = dict(STALL=(82.0, 106.0, -44.5, -39.2), GARDEN=(81.5, 105.5, -38.5, -18.5), CROSS=(108.0, 117.0, -6.5, -2.5),
           ESIDE=(112.0, 114.6, -51.0, -9.0))   # E동 서쪽 계단 앞 빨간 보도블록 인도 (VR KPU_eg_e 정면: 가로수·현수막 줄)


def egd_masks(shape):
    """(주차 칸 아스팔트, 흰 줄 (칸 경계·횡단보도), 정원 잔디, E동 앞 빨간 인도) 마스크"""
    from PIL import ImageDraw
    P = lambda x, z: ((x + MX) * GPX, (z + MZ) * GPX)
    ims = [Image.new("L", (shape[1], shape[0]), 0) for _ in range(4)]
    dr = [ImageDraw.Draw(i) for i in ims]
    R = lambda d, x0, x1, z0, z1: d.polygon([P(x0, z0), P(x1, z0), P(x1, z1), P(x0, z1)], fill=255)
    x0, x1, z0, z1 = EGD["STALL"]
    R(dr[0], x0, x1, z0, z1)
    w = LINE_W / 2
    for x in np.arange(x0, x1 + 0.01, 2.5):
        R(dr[1], x - w, x + w, z0, z1)
    R(dr[1], x0, x1, z1 - LINE_W, z1)                                     # 칸 뒤 줄 (정원 쪽)
    cx0, cx1, cz0, cz1 = EGD["CROSS"]
    for x in np.arange(cx0 + 0.25, cx1 - 0.4, 1.0):
        R(dr[1], x, x + 0.5, cz0, cz1)
    R(dr[2], *EGD["GARDEN"])
    R(dr[3], *EGD["ESIDE"])
    dr[2].polygon([P(EGD["GARDEN"][0] + 1.4, -29.7), P(EGD["GARDEN"][1] + 0.3, -29.7), P(EGD["GARDEN"][1] + 0.3, -24.3), P(EGD["GARDEN"][0] + 1.4, -24.3)], fill=0)   # 아치 터널 밑 길 (보도, 동쪽 길로 이어짐)
    return tuple(np.asarray(i) > 0 for i in ims)


def e_lot(shape):
    """E동 앞 주차장: (흰 칸 줄, 건물 앞 화단 띠, 건물 앞 보도, 나무 둘레 화단 원, 주차장 상자) 마스크.
    칸 = 2.5m 폭 x 5m, 줄 가운데 z = ROWS (차 소품 z), 칸 경계 x = X0 + 2.5k (차 소품 x 126 + 2.5k 사이), 동쪽 끝 세로 한 줄 (x COL, 차 긴 축 x)"""
    from PIL import ImageDraw
    im = Image.new("L", (shape[1], shape[0]), 0); dr = ImageDraw.Draw(im)
    P = lambda x, z: ((x + MX) * GPX, (z + MZ) * GPX)
    R = lambda d, x0, x1, z0, z1: d.polygon([P(x0, z0), P(x1, z0), P(x1, z1), P(x0, z1)], fill=255)
    w = LINE_W / 2
    for zc in ELOT["ROWS"]:
        for x in np.arange(ELOT["X0"], ELOT["X1"] + 0.01, 2.5):
            R(dr, x - w, x + w, zc - 2.5, zc + 2.5)
    for z in np.arange(ELOT["CZ0"], ELOT["CZ1"] + 0.01, 2.5):
        R(dr, ELOT["COL"] - 2.5, ELOT["COL"] + 2.5, z - w, z + w)
    lines = np.asarray(im) > 0
    masks = []
    for key in ("STRIP", "WALK"):
        m = Image.new("L", (shape[1], shape[0]), 0); R(ImageDraw.Draw(m), *ELOT[key]); masks.append(np.asarray(m) > 0)
    isl = Image.new("L", (shape[1], shape[0]), 0); di = ImageDraw.Draw(isl)
    x0, x1, z0, z1 = ELOT["BOX"]
    for l in open(os.path.join(os.path.dirname(RAW), "props.txt"), encoding="utf-8"):
        f = l.split()
        if len(f) > 4 and f[0].startswith("tree") and x0 < float(f[1]) < x1 and z0 < float(f[3]) < z1:
            cx, cz = P(float(f[1]), float(f[3])); r = 1.4 * GPX
            di.ellipse((cx - r, cz - r, cx + r, cz + r), fill=255)            # 주차장 나무 밑 화단 원 (나무가 아스팔트에 박혀 보이지 않게)
    box = Image.new("L", (shape[1], shape[0]), 0); R(ImageDraw.Draw(box), *ELOT["BOX"])
    return lines, masks[0], masks[1], np.asarray(isl) > 0, np.asarray(box) > 0


def grow(m, r):
    """r m 만큼 넓힘 (상자)"""
    return TP.box_mean(m.astype(np.float32), max(1, int(r * GPX))) > 0.02


def shrink(m, r):
    """r m 만큼 줄임 (상자)"""
    return TP.box_mean(m.astype(np.float32), max(1, int(r * GPX))) > 0.98


def surface_classes(out, top, bld, tree):
    """땅 종류를 셰이더가 색으로 알아보게 맞춘다 (room_24.frag):
       아스팔트 = 무채색 어두운 회색 (차선 같은 밝은 줄은 흰색으로 남김), 잔디 = 뚜렷한 초록, 운동장 = 사진 그대로,
       나머지 = 밝은 보도블록 회색"""
    asph, grass_o, pitch, park, track = osm_masks(out.shape[:2])
    r, g, b = top[..., 0], top[..., 1], top[..., 2]
    lum0 = top @ np.array([0.3, 0.59, 0.11], np.float32)
    rough = np.sqrt(np.maximum(TP.box_mean(lum0 ** 2, 3) - TP.box_mean(lum0, 3) ** 2, 0))
    lawn = (g > r * 1.08) & (g > b * 1.06) & (rough <= 9.0)                       # 매끈한 초록 = 잔디 (나무는 거칠다)
    near_lawn = TP.box_mean((lawn & ~bld).astype(np.float64), int(6 * GPX)) > 0.35
    grass = (lawn | (tree & near_lawn)) & ~bld
    # 항공사진 잔디는 나무 그늘·메운 자리로 구멍 나고 자잘한 조각이 흩어진다 → 1m 닫기 (구멍 메움) 뒤 2.5m 열기 (5m 보다 작은 조각 버림)
    grass = shrink(grow(grass, 1.0), 1.0)
    grass = grow(shrink(grass, 2.5), 2.5) & grass
    grass = (grass | grass_o) & ~bld & ~asph & ~pitch
    asph = asph & ~bld & ~pitch
    stalls, strip, walk, isl, ebox = e_lot(out.shape[:2])
    grass = (grass & ~(ebox & asph)) | ((strip | isl) & ~bld)                     # E동 앞: 화단 띠·나무 화단만 잔디, 주차장 안 사진 잔디 조각은 아스팔트로
    asph = asph & ~strip & ~isl & ~walk
    g_st, g_line, g_gar, g_red = egd_masks(out.shape[:2])
    grass = ((grass & ~g_st) | (g_gar & ~bld)) & ~g_red
    asph = (asph | (g_st & ~bld)) & ~g_gar & ~g_red
    pave = ~bld & ~grass & ~asph & ~pitch
    lum = out @ np.array([0.3, 0.59, 0.11], np.float32)
    det = np.clip(lum / np.maximum(TP.box_mean(lum, int(2 * GPX)), 1.0), 0.75, 1.25)
    res = out.copy()
    white, yellow = road_marks(out.shape[:2])                                       # 차선·횡단보도는 OSM 길에서 그린다 (사진 흰 줄은 흐리고 차 지붕과 섞여 안 씀)
    # 아스팔트: 사진 얼룩(나무 메운 자리·그늘 고친 자리)을 버리고 고른 회색에 넓은 (10m) 밝기 차만 조금 (0.95~1.05)
    wide = TP.box_mean(lum, int(10 * GPX)) / max(float(np.median(lum[asph])), 1.0)
    a = 96.0 * np.clip(wide, 0.95, 1.05) * np.clip(det, 0.96, 1.04)
    a = np.where(park & ~ebox, 96.0 * np.clip(det, 0.88, 1.12), a)              # 주차장은 칸 무늬가 흐리게 남게 (흰 차 지붕이 점으로 박히지 않게 줄로 뽑진 않음)
    res[asph] = np.stack([a, a, a], -1)[asph]
    white = white | stalls | g_line                                                # E동 앞·G동 남쪽 주차 칸 줄, E동 서쪽 횡단보도
    res[white & asph] = 228.0
    res[yellow & asph & ~white] = np.array([224.0, 178.0, 40.0], np.float32)
    gcol = np.array([78.0, 110.0, 52.0], np.float32)
    res[grass] = (gcol[None, None, :] * det[..., None])[grass]
    gray = lum[..., None].repeat(3, -1)
    # 보도: 사진 색은 버리고 고른 밝은 회색 (보도블록 결은 셰이더가 그림) 에 고운 밝기 차만 (0.94~1.06): 나무 메운 자리·그늘 얼룩이 안 남게
    pv = np.array([162.0, 160.0, 155.0], np.float32)[None, None, :] * np.clip(det, 0.97, 1.03)[..., None]
    res[pave] = pv[pave]
    rv = np.array([160.0, 118.0, 104.0], np.float32)[None, None, :] * np.clip(det, 0.95, 1.05)[..., None]
    res[g_red] = rv[g_red]                                           # E동 앞 빨간 보도블록 (채도가 높아 셰이더가 사진 색 그대로 둔다)
    # 육상 트랙 (OSM leisure=track 네모): 가장자리에서 안으로 7.3m 빨간 우레탄 띠, 1.22m 마다 흰 레인 줄 (드론 사진 tip.jpg 오른쪽 아래)
    rim = pitch & ~track & grow(track, 12.0)                                      # 트랙 바깥 ~ 축구장 OSM 경계 사이 얼룩진 사진 땅은 보도로
    res[rim] = pv[rim]; pave = pave | rim
    tm = TP.box_mean(track.astype(np.float32), int(7.3 * GPX)) > 0.999
    band = track & ~tm
    res[band] = np.array([168.0, 82.0, 62.0], np.float32) * np.clip(det, 0.95, 1.05)[band][:, None]
    for k in range(7):
        r = int((0.1 + k * 1.22) * GPX)
        ring = (TP.box_mean(track.astype(np.float32), r) > 0.999) & ~(TP.box_mean(track.astype(np.float32), r + 1) > 0.999)
        res[ring & band] = 232.0
    print("surface: asphalt %.1f%%  grass %.1f%%  pitch %.1f%%  paver %.1f%%" % tuple(m.mean() * 100 for m in (asph, grass, pitch, pave)))
    return res, asph, pave | grass


CURB_W, CURB_H = 0.2, 0.15


def curb_segments(asph, side):
    """1m 격자로 줄인 아스팔트 마스크의 경계를 마칭 스퀘어로 → [(점 a, 점 b, 보도 쪽 단위 법선)] (방 좌표 xz).
    한쪽이 보도·잔디일 때만 (건물·운동장 경계는 뺀다)"""
    k = int(GPX)
    H, W = asph.shape[0] // k, asph.shape[1] // k
    Fv = TP.box_mean(asph[:H * k, :W * k].reshape(H, k, W, k).mean((1, 3)), 1)     # 3m 로 흐린 아스팔트 비율: 선이 계단지지 않게
    A = Fv > 0.5
    S = side[:H * k, :W * k].reshape(H, k, W, k).mean((1, 3)) > 0.3
    out = []

    def room(i, j):          # 격자 점 (i 줄, j 칸) → 방 좌표 (칸 가운데가 격자 점)
        return (j + 0.5) - MX, (i + 0.5) - MZ
    for i in range(H - 1):
        for j in range(W - 1):
            c = (A[i, j], A[i, j + 1], A[i + 1, j + 1], A[i + 1, j])
            n = sum(c)
            if n in (0, 4):
                continue
            if not (S[i:i + 2, j:j + 2] & ~A[i:i + 2, j:j + 2]).any():
                continue
            # 모서리 위 0.5 등치점 (선형 보간): 위(i, j~j+1), 오른쪽, 아래, 왼쪽
            v = (Fv[i, j], Fv[i, j + 1], Fv[i + 1, j + 1], Fv[i + 1, j])

            def t(p, q):
                return float(np.clip((0.5 - v[p]) / (v[q] - v[p]) if v[q] != v[p] else 0.5, 0.0, 1.0))
            mids = {0: (i, j + t(0, 1)), 1: (i + t(1, 2), j + 1), 2: (i + 1, j + 1 - t(2, 3)), 3: (i + 1 - t(3, 0), j)}
            ed = [e for e, (p, q) in enumerate(((0, 1), (1, 2), (2, 3), (3, 0))) if c[p] != c[q]]
            pairs = [(ed[0], ed[1])] if len(ed) == 2 else [(ed[0], ed[1]), (ed[2], ed[3])]
            for e1, e2 in pairs:
                a = room(*mids[e1]); b = room(*mids[e2])
                d = np.array([b[0] - a[0], b[1] - a[1]]); L = np.linalg.norm(d)
                if L < 1e-6:
                    continue
                nrm = np.array([-d[1], d[0]]) / L
                mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
                ti, tj = int(round(mid[1] + nrm[1] * 0.7 + MZ - 0.5)), int(round(mid[0] + nrm[0] * 0.7 + MX - 0.5))
                if 0 <= ti < H and 0 <= tj < W and A[ti, tj]:
                    nrm = -nrm               # 법선이 아스팔트 쪽이면 뒤집어 보도 쪽으로
                out.append((a, b, tuple(nrm)))
    return out


def main():
    # 방 좌표 위에서 본 그림 (tuk_props 의 ortho_top 을 범위만 넓혀서)
    TP.HX, TP.HZ, TP.PX = MX, MZ, GPX
    top = TP.ortho_top().astype(np.float32)
    bld = TP.building_mask(top.shape[:2], 0.3)       # 벽에 바로 붙은 그늘까지 고치게 둘레는 조금만
    H, W = top.shape[:2]
    r, g, b = top[..., 0], top[..., 1], top[..., 2]
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    rough = np.sqrt(np.maximum(TP.box_mean(lum ** 2, 3) - TP.box_mean(lum, 3) ** 2, 0))
    tree = (g > r * 1.08) & (g > b * 1.06) & (lum < 170) & (rough > 9.0) & ~bld
    # 1) 나무 메우기: 나무 아닌 땅 평균색 (5m)
    ground = ~bld & ~tree
    fill = np.stack([box_mean_masked(top[..., c], ground, int(5 * GPX))[0] for c in range(3)], -1)
    out = top.copy()
    out[tree] = fill[tree]
    # 2) 그늘: 사진 색은 그대로 두고 밝기만 둘레 해 드는 땅 밝기까지 올린다 (밝히기만, 1~3.5 배). 큰 창으로 잰 "해 드는 땅 밝기" 는
    #    25m (모자라면 60m, 그래도 없으면 전체) 해 든 픽셀 평균을 8m 로 흐린 것, 지금 밝기는 1.5m 평균 (차선·줄눈은 남는다)
    lum = out @ np.array([0.3, 0.59, 0.11], np.float32)
    ref = np.percentile(lum[ground], 60)
    lit = ground & (lum > 0.7 * ref)
    # 둘레 해 든 땅 색 (채널마다, 25m → 60m → 전체, 8m 로 흐림)
    litc = np.empty_like(out); litc[:] = out[lit].mean(0)
    have = np.zeros(lum.shape, bool)
    for rad in (25, 60):
        vs = [box_mean_masked(out[..., c], lit, int(rad * GPX)) for c in range(3)]
        use = ~have & (vs[0][1] > 0.02)
        for c in range(3):
            litc[..., c][use] = vs[c][0][use]
        have |= use
    for c in range(3):
        litc[..., c] = TP.box_mean(litc[..., c], int(8 * GPX))
    target = litc @ np.array([0.3, 0.59, 0.11], np.float32)
    now = TP.box_mean(lum, int(1.5 * GPX))
    fac = np.clip(target / np.maximum(now, 15.0), 1.0, 3.5)
    fac[bld] = 1.0
    # 그늘은 색을 둘레 해 든 땅 색으로, 결(1.5m 평균에 대한 밝기 비)만 사진에서. 그늘 세기로 섞어 가장자리를 부드럽게
    w = np.clip((fac - 1.0) / 0.5, 0.0, 1.0)[..., None]
    detail = np.clip(lum / np.maximum(now, 1.0), 0.6, 1.4)[..., None]
    out = out * (1 - w) + litc * detail * w
    shadow = fac > 1.3
    print("tree px %.1f%%  shadow px %.1f%%" % (tree.mean() * 100, shadow.mean() * 100))
    out, ASPH, SIDE = surface_classes(out, top, bld, tree)
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(os.path.join(RAW, "ortho", "ground_fix.jpg"), quality=92)
    sp = TT.SUNKEN[0] if TT.SUNKEN else dict(x0=0.0, x1=1.0, z0=0.0, z1=1.0)    # 꺼진 광장이 없으면 low 그림은 안 쓰인다
    LOW = (sp["x0"], sp["x1"], sp["z0"], sp["z1"])
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).crop((int((LOW[0] + MX) * GPX), int((LOW[2] + MZ) * GPX),
                                                                   int((LOW[1] + MX) * GPX), int((LOW[3] + MZ) * GPX))).save(
        os.path.join(RAW, "ortho", "ground_fix_low.jpg"), quality=92)
    # 3) 땅 OBJ: 방 그림 안에 다 드는 땅 칸(위를 보는 0 높이 근처 삼각형)은 ground_fix 재질 + 방 좌표 uv
    path = os.path.join(RAW, "ortho", "ground_t.obj")
    lines, V, T, F = VP.load_obj(path)
    T = list(map(tuple, T))
    repl = {}
    for li, mat, tri in F:
        if mat != "ortho_near":
            continue
        P = V[[k_[0] for k_ in tri]] + OFF
        if (np.abs(P[:, 0]) > MX).any() or (np.abs(P[:, 2]) > MZ).any():
            continue
        # 꺼진 광장 바닥은 따로 (광장만 잘라 낸 그림 ground_fix_low): 굽기가 그림마다 조각을 나누고 조각 원점 높이가 그 조각 최저점이라,
        # 한 조각에 섞이면 0 높이 땅이 조각 좌표로 +1.5 가 되어 셰이더의 "땅(조각 y < 0.3)" 보도블록이 안 칠해진다
        low = P[:, 1].max() < -0.5
        mname = "ground_fix_low" if low else "ground_fix"
        ids = []
        for (vi, _), p in zip(tri, P):
            if low:
                T.append(((p[0] - LOW[0]) / (LOW[1] - LOW[0]), 1.0 - (p[2] - LOW[2]) / (LOW[3] - LOW[2])))
            else:
                T.append(((p[0] + MX) / (2 * MX), 1.0 - (p[2] + MZ) / (2 * MZ)))
            ids.append("%d/%d" % (vi + 1, len(T)))
        repl[li] = "usemtl %s\nf " % mname + " ".join(ids) + "\nusemtl ortho_near"
    body = []
    for i, l in enumerate(lines):
        if l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib"):
            continue
        body.append(repl.get(i, l))
    # 4) 경계석: 아스팔트와 보도·잔디가 맞닿는 선 (1m 격자 마칭 스퀘어) 을 따라 보도 쪽에 폭 CURB_W, 높이 CURB_H 돌 띠
    V = [tuple(p) for p in V]
    curb = []
    for (ax, az), (bx, bz), (nx, nz) in curb_segments(ASPH, SIDE):
        a0 = np.array([ax, 0.0, az]); b0 = np.array([bx, 0.0, bz]); nv = np.array([nx, 0.0, nz]) * CURB_W
        up = np.array([0.0, CURB_H, 0.0])
        # 윗면 (위를 봄), 아스팔트 쪽 옆면, 보도 쪽 옆면 (점 순서는 add_quad 의 앞면 = 반시계)
        top_q = [a0 + up, b0 + up, b0 + nv + up, a0 + nv + up]
        if np.cross(top_q[1] - top_q[0], top_q[3] - top_q[0])[1] < 0:
            top_q = top_q[::-1]
        TI.add_quad(curb, V, T, [], top_q, "steps_stone", 1.0)
        for p, q, out_n in ((a0, b0, -nv), (a0 + nv, b0 + nv, nv)):
            sq = [p, q, q + up, p + up]
            if np.cross(sq[1] - sq[0], sq[3] - sq[0]) @ out_n < 0:
                sq = [q, p, p + up, q + up]
            TI.add_quad(curb, V, T, [], sq, "steps_stone", 1.0)
    body += ["g ground"] + curb
    print("curb segments", len(curb) // 9)
    head = ["mtllib ground_t.mtl"] + ["v %.4f %.4f %.4f" % tuple(p) for p in V] + ["vt %.6f %.6f" % tuple(u) for u in T]
    open(path, "w").write("\n".join(head + body) + "\n")
    m = open(os.path.join(RAW, "ortho", "ground_t.mtl")).read()
    if "newmtl ground_fix" not in m:
        open(os.path.join(RAW, "ortho", "ground_t.mtl"), "a").write("newmtl ground_fix\nmap_Kd ground_fix.jpg\nnewmtl ground_fix_low\nmap_Kd ground_fix_low.jpg\n")
    print("ground cells -> ground_fix", len(repl))


if __name__ == "__main__":
    main()
