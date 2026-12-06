"""24번 방 한국공학대학교: 소품 자리 (assets/rooms/24/props.txt). 항공사진에서 나무·차·꽃밭을 찾고, OSM 길을 따라 가로등 등을 놓는다.

실행: python tools/tuk_props.py   (→ assets/rooms/24/props.txt, raw/research/props_debug.jpg)
읽음: raw/ortho/near.jpg (방 둘레 항공사진, vworld_ortho.py), raw/vworld/vworld_rv.obj (건물 자리 = 소품 금지), raw/osm_roads.json (없으면 받는다)
줄: 종류 x y z 방향(rad, 모델 긴 축이 향함) 충돌(0/1). 방 좌표 (room_24.cpp 와 같다)
찾기: 위에서 본 그림을 방 좌표로 다시 뽑고(4 px/m)
  나무 = 초록이고 결이 거친(잎) 곳. 6m 칸마다 덮인 비율이 크면 그 칸 무게중심에 한 그루 (북쪽 숲 가장자리는 소나무)
  차 = 아스팔트 위 흰·검은 덩어리 중 차 크기(넓이 5~14m², 길이 3.4~5.6m, 길쭉함 1.6 이상), 방향은 덩어리 주축
  꽃밭 = 빨강·자주 (철쭉)
"""
import json, math, os, random, sys, urllib.parse, urllib.request
import numpy as np
from PIL import Image, ImageDraw

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP

Image.MAX_IMAGE_PIXELS = None
RAW = CFG.RAW
OFF = VP.OFF
HX, HZ = 235.0, 122.0            # room_24.cpp HALF
PX = 4.0                          # 1m 당 픽셀
random.seed(24)
np.random.seed(24)
# 주차장 줄: (차 긴 축 "z"/"x", 줄 자리, 줄을 따라 시작, 끝)
LOTS = [("z", z, 126.0, 173.0) for z in (1.0, 11.0, 19.0, 29.0, 38.0, 48.0, 58.0, 65.0)] +        [("z", z, 42.0, 100.0) for z in (66.0, 75.0, 85.0, 93.0)] + [("x", 187.0, -15.0, 40.0)]


def ortho_top():
    """방 좌표 위에서 본 그림 (H, W, 3), 픽셀 (i, j) = 방 (x = -HX + (j+.5)/PX, z = -HZ + (i+.5)/PX)"""
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vworld_ortho.py"), encoding="utf-8").read().split("def main():")[0]
    G = {"__file__": "vworld_ortho.py"}
    exec(compile(src, "vworld_ortho", "exec"), G)
    R, zoom = CFG.EXT + 68.0, 19
    cs = [G["room_to_ll"](sx * R, sz * R) for sx in (-1, 1) for sz in (-1, 1)]
    px = [G["ll_to_px"](la, lo, zoom) for la, lo in cs]
    x0, x1 = int(min(p[0] for p in px) // 256), int(max(p[0] for p in px) // 256)
    y0, y1 = int(min(p[1] for p in px) // 256), int(max(p[1] for p in px) // 256)
    w0, h0 = (x1 - x0 + 1) * 256, (y1 - y0 + 1) * 256
    sc = max(w0, h0) / 4096 if max(w0, h0) > 4096 else 1.0
    img = np.asarray(Image.open(os.path.join(RAW, "ortho", "near.jpg")).convert("RGB"))
    W, H = int(2 * HX * PX), int(2 * HZ * PX)
    xs = -HX + (np.arange(W) + 0.5) / PX - OFF[0]          # 원본(굽기 전) 좌표
    zs = -HZ + (np.arange(H) + 0.5) / PX - OFF[2]
    gx, gz = np.meshgrid(xs, zs)
    # room_to_ll + ll_to_px 를 배열로
    X, Y = gx, -gz + CFG.CY
    rot = math.radians(CFG.ROT_DEG); c, s = math.cos(rot), math.sin(rot)
    e, n = X * c + Y * s, -X * s + Y * c
    lat = CFG.LAT0 + np.degrees(n / G["RM"]); lon = CFG.LON0 + np.degrees(e / (G["RN"] * math.cos(math.radians(CFG.LAT0))))
    N = 256 * 2 ** zoom
    mx = (lon + 180) / 360 * N
    la = np.radians(lat)
    my = (1 - np.log(np.tan(la) + 1 / np.cos(la)) / math.pi) / 2 * N
    u = ((mx - x0 * 256) / sc).astype(int).clip(0, img.shape[1] - 1)
    v = ((my - y0 * 256) / sc).astype(int).clip(0, img.shape[0] - 1)
    return img[v, u]


def building_mask(shape, margin=2.0):
    """건물(지붕·벽) 자리 True, margin m 둘레 포함"""
    lines, V, T, F = VP.load_obj(os.path.join(RAW, "vworld", "vworld_rv.obj"))
    m = Image.new("L", (shape[1], shape[0]), 0)
    d = ImageDraw.Draw(m)
    for li, mat, tri in F:
        P = V[[k[0] for k in tri]] + OFF
        if P[:, 1].max() < 1.5:
            continue
        d.polygon([((p[0] + HX) * PX, (p[2] + HZ) * PX) for p in P], fill=255)
    a = np.asarray(m) > 0
    k = int(margin * PX)
    out = a.copy()
    for dy in range(-k, k + 1, 2):
        for dx in range(-k, k + 1, 2):
            out |= np.roll(np.roll(a, dy, 0), dx, 1)
    return out


def box_mean(a, r):
    """(2r+1)^2 상자 평균"""
    p = np.pad(a.astype(np.float64), r, mode="edge")
    c = p.cumsum(0).cumsum(1)
    c = np.pad(c, ((1, 0), (1, 0)))
    k = 2 * r + 1
    return (c[k:, k:] - c[:-k, k:] - c[k:, :-k] + c[:-k, :-k]) / (k * k)


def components(mask):
    """4-이웃 덩어리 → [픽셀 (i, j) 배열] (덩어리 픽셀 적을 때 쓸 만큼 빠름)"""
    lab = -np.ones(mask.shape, np.int32)
    out = []
    ys, xs = np.nonzero(mask)
    for y, x in zip(ys, xs):
        if lab[y, x] >= 0:
            continue
        k = len(out); st = [(y, x)]; lab[y, x] = k; pts = []
        while st:
            a, b = st.pop(); pts.append((a, b))
            for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                if 0 <= c < mask.shape[0] and 0 <= d < mask.shape[1] and mask[c, d] and lab[c, d] < 0:
                    lab[c, d] = k; st.append((c, d))
        out.append(np.array(pts))
    return out


# 한 곳에 하나씩 놓는 것: (종류, x, z, 방향 rad (앞 = (sin, -cos)), 충돌). 학교 VR 사진에서 본 자리
FIXED = [
    ("gate_pillar", -4.0, 104.0, 0.0, 1), ("gate_pillar", 23.0, 104.0, 0.0, 1),        # 정문 양쪽 (정문 VR)
    ("monument", -30.0, 28.0, 2.3, 1),                                                    # A-B동 사이 표지석
    ("flagpoles", 72.0, 60.0, 0.0, 1),                                                    # 행정동 앞 (행정동 VR 오른쪽 국기)
    ("busstop", -60.0, 110.0, 0.0, 1), ("busstop", 70.0, 110.0, 0.0, 1),                 # 남쪽 큰길
    ("bus", -95.0, 114.5, math.pi / 2, 1), ("truck", 130.0, 115.0, -math.pi / 2, 1),
    # 농구장은 12/06 부터 tuk_procbld.court() 가 코트·골대를 블록으로 짓는다
    ("futsal_goal", -110.0, -40.0, 0.0, 1),
    ("climbwall", -28.0, -77.0, math.pi / 2, 1), ("bleachers", -20.0, -77.0, -math.pi / 2, 1),   # 체육관 동쪽 암벽장 (암벽장 VR)
    ("barrier", 112.0, 80.0, 0.0, 1), ("barrier", 38.0, 98.0, 0.0, 1),                   # 주차장 입구
    # 12/06: 계단 소품(steps)은 문 없는 벽·평평한 광장 앞에 덩그러니 서 있어 다 뺐다
] + [
    # 공학관 입구 (A-B·C-D 사이 VR: 벽에 붙은 계단 + 유리 지붕 캐노피), 벽에서 2m
    ("canopy", -29.0, 3.0, 0.0, 1), ("canopy", -21.5, 28.0, 0.0, 1),
    ("canopy", 74.5, 10.0, 0.0, 1), ("canopy", 82.0, 25.0, 0.0, 1),
    ("noticeboard", 60.0, 30.0, math.pi / 2, 1), ("noticeboard", -25.0, 45.0, -math.pi / 2, 1),
]
# 중앙광장 (KPUs VR 자리 둘레) 벤치·쓰레기통, 건물 입구 자전거 거치대
PLAZA = (21.5, -14.3)


def street_props(bld):
    out = []
    for k, x, z, yaw, col in FIXED:
        out.append((k, x, 0.0, z, yaw, col))
    for a in range(8):
        t = a * math.pi / 4 + 0.2
        x, z = PLAZA[0] + 13 * math.sin(t), PLAZA[1] - 13 * math.cos(t)
        out.append(("bench", x, 0.0, z, t + math.pi / 2, 1))
        if a % 2 == 0:
            out.append(("bin", x + 1.8 * math.cos(t), 0.0, z + 1.8 * math.sin(t), t, 1))
    for x, z, yaw in ((-26.0, 40.0, 0.0), (77.0, 30.0, 0.0), (-26.0, -40.0, 0.0), (130.0, -12.0, math.pi / 2), (40.0, 30.0, 0.0)):
        out.append(("bikerack", x, 0.0, z, yaw, 1))
    for x in np.arange(-12.0, 32.0, 3.0):                 # 정문 길 볼라드
        out.append(("bollard", float(x), 0.0, 101.0, 0.0, 1))
    # 가로등: 학교 VR 투어 이웃 자리끼리 잇는 길(걸어 다니는 길) 따라 22m 마다, 길 오른쪽·왼쪽 번갈아 3.5m 옆
    poses = json.load(open(os.path.join(RAW, "research", "vr", "poses.json"), encoding="utf-8"))
    hs = json.load(open(os.path.join(RAW, "research", "vr", "hotspots.json"), encoding="utf-8"))
    edges = set()
    for a, h in hs.items():
        for t, ath, atv in h["hs"]:
            b = t.lower()
            if a in poses and b in poses and a.startswith("kpu") and b.startswith("kpu") and a != b:
                edges.add(tuple(sorted((a, b))))
    lamps = []
    for a, b in edges:
        A = np.array([poses[a]["x"], poses[a]["z"]]); B = np.array([poses[b]["x"], poses[b]["z"]])
        d = B - A; L = np.linalg.norm(d)
        if L < 10 or L > 160:
            continue
        u = d / L; nrm = np.array([-u[1], u[0]])
        for k, t in enumerate(np.arange(8.0, L - 4.0, 22.0)):
            p = A + u * t + nrm * (3.5 if k % 2 == 0 else -3.5)
            i, j = int((p[1] + HZ) * PX), int((p[0] + HX) * PX)
            if not (0 <= i < bld.shape[0] and 0 <= j < bld.shape[1]) or bld[i, j]:
                continue
            if any(np.hypot(*(p - q)) < 10 for q in lamps):
                continue
            lamps.append(p)
            out.append(("lamp_campus", float(p[0]), 0.0, float(p[1]), math.atan2(u[0], -u[1]), 1))
    print("lamps", len(lamps), "edges", len(edges))
    return out


def interior_props():
    """실내 가구 (tools/tuk_interiors.py 상자 안, 실내 사진에서 본 배치를 단순하게). 방 가운데 기준 (dx, dz, 방향)"""
    import tuk_interiors as TI
    C = {sp["name"]: sp for sp in TI.INTERIORS}
    out = []

    def put(room, k, dx, dz, yaw, col=1):
        cx, cz = C[room]["c"]
        out.append((k, cx + dx, 0.02, cz + dz, yaw, col))
    # 체육관: 골대는 실내 사진에 이미 있어 3D 골대는 두지 않는다 (겹쳐 둘로 보였다)
    # 도서관 (32 x 14, 긴 축 x): 북쪽 벽 따라 책장, 가운데 6인 책상 두 줄 + 의자, 빨강·초록 소파, 파란 벤치
    for x in np.arange(-13.5, 14.0, 3.4):
        put("libr", "lib_shelf", float(x), -5.6, math.pi / 2)
    for x in np.arange(-11.0, 12.0, 5.0):
        for z in (-1.6, 2.8):
            put("libr", "lib_table", float(x), z, math.pi / 2)          # 모델에 의자가 붙어 있다
            put("libr", "lib_chair", float(x) + 1.6, z, math.pi / 2, 0)
    put("libr", "sofa_red", -14.0, 4.8, 0.0); put("libr", "sofa_green", 13.5, 5.0, 0.0); put("libr", "bench_blue", 0.0, 5.6, math.pi / 2)
    # 열람실 (28 x 14): 칸막이 책상 네 줄 (두 줄씩 마주 봄), 초록 의자
    for z, face in ((-4.6, 0.0), (-3.5, math.pi), (1.2, 0.0), (2.3, math.pi)):
        for x in np.arange(-12.5, 13.0, 1.15):
            put("read", "carrel", float(x), z, face)
            put("read", "chair_green", float(x), z + (0.8 if face == 0.0 else -0.8), face, 0)
    # 기숙사 2인실 (3.2 x 5.5, 북쪽 = 창): 동쪽 벽 침대, 서쪽 창가 책상, 문 옆 옷장
    put("dorm2", "dorm_bed", 1.05, -0.6, 0.0); put("dorm2", "dorm_desk", -1.25, -2.0, math.pi / 2)
    put("dorm2", "desk_chair", -0.6, -1.9, 0.0, 0); put("dorm2", "wardrobe", -1.25, 1.9, math.pi / 2)
    put("dorm2", "dorm_bed", -1.05, 0.6, 0.0)
    # 기숙사 4인실 (4 x 6): 양쪽 벽에 로프트 침대 둘씩 (아래 옷장·책상)
    for dx in (-1.45, 1.45):
        for dz in (-1.6, 0.7):
            put("dorm4", "loft_bed", dx, dz, 0.0)
        put("dorm4", "desk_chair", dx * 0.55, -0.4, 0.0, 0)
    return out


def roof_props():
    """평지붕 (위를 보는 넓은 삼각형, 5m 위) 위에 실외기·환기 상자. 지붕 가장자리 3m 안쪽만. 산학융합본부 지붕엔 태양광"""
    lines, V, T, F = VP.load_obj(os.path.join(RAW, "vworld", "vworld_rv.obj"))
    import tuk_facades as TF, tuk_procbld as PB
    rebuilt = list(PB.load_footprints().values())       # 다시 지은 건물 지붕은 높이가 달라 (브이월드 지붕에 놓으면 뜬다) 건너뛴다. 실외기는 tuk_procbld 가 직접 놓는다
    out = []
    for li, mat, tri in F:
        c0 = V[[k[0] for k in tri]].mean(0)
        if any(TF.inside(c0[0], c0[2], fp, margin=2.5) for fp in rebuilt):
            continue
        P = V[[k[0] for k in tri]] + OFF
        n = np.cross(P[1] - P[0], P[2] - P[0]); A = np.linalg.norm(n) / 2
        if A < 120 or n[1] / (2 * A) < 0.97 or P[:, 1].min() < 5 or np.abs(P[:, [0, 2]]).max(0)[0] > HX or np.abs(P[:, 2]).max() > HZ:
            continue
        cnt = int(min(6, A / 150))
        for _ in range(cnt):
            for _try in range(10):
                w = np.random.dirichlet((1, 1, 1))
                p = w @ P
                # 세 변에서 3m 안쪽
                ok = True
                for e in range(3):
                    a, b = P[e][[0, 2]], P[(e + 1) % 3][[0, 2]]
                    ab = b - a; t = np.clip(((p[[0, 2]] - a) @ ab) / (ab @ ab), 0, 1)
                    if np.linalg.norm(a + ab * t - p[[0, 2]]) < 3.0:
                        ok = False; break
                if ok:
                    break
            if not ok:
                continue
            sanhak = 126 < p[0] < 221 and 31 < p[2] < 103
            k = random.choice(["solar", "solar", "hvac_small"] if sanhak else ["hvac_big", "hvac_small", "hvac_small", "vent"])
            out.append((k, float(p[0]), float(p[1]), float(p[2]), random.choice([0.0, math.pi / 2]), 1))
    print("roof", len(out))
    return out


def to_room(i, j):
    return -HX + (j + 0.5) / PX, -HZ + (i + 0.5) / PX


def deck_props():
    """주차 데크 (tuk_procbld.deck): 옥상 주차 칸과 트인 두 층 칸 안에 세운 차 (칸의 절반쯤)"""
    import tuk_procbld as PB
    B = PB.KD; out = []
    kinds = ["car_sedan", "car_sedan", "car_suv", "car_compact", "car_van"]
    nz = int((B["Z1"] - B["Z0"]) / 2.5)
    for xc in (-90.25, -79.25, -73.75, -60.25):                            # 옥상 주차 칸 줄 가운데 (칸 줄은 x 방향, 차 긴 축도 x)
        for k in range(nz):
            z = B["Z0"] + 1.25 + 2.5 * k
            if random.random() < 0.5 or (-82.0 < xc < -71.0 and 34.0 < z < 52.0):   # 가운데 램프 지붕 자리는 비움
                continue
            out.append((random.choice(kinds), xc, B["H"], z, math.pi / 2 + (math.pi if random.random() < 0.5 else 0.0), 1))
    C = [(B["X0"], B["Z0"]), (B["X1"], B["Z0"]), (B["X1"], B["Z1"]), (B["X0"], B["Z1"])]
    for i in range(4):                                                     # 안쪽 칸: 벽에서 2.7m, 머리를 벽으로
        a, b = np.array(C[i]), np.array(C[(i + 1) % 4]); L = np.linalg.norm(b - a); t = (b - a) / L; n = np.array([t[1], -t[0]])
        for fy in B["FL"]:
            for k in range(int((L - 2 * B["D"]) / 2.5)):
                if random.random() < 0.45:
                    continue
                q = a + t * (B["D"] + 1.25 + 2.5 * k) - n * 2.7
                out.append((random.choice(kinds), float(q[0]), fy + 0.02, float(q[1]), math.atan2(n[0], -n[1]), 1))
    return out


def e_props():
    """공학관 E동 (드론 사진 webphotos/eng_e.jpg): 건물 앞 화단 띠 철쭉 (tuk_ground.ELOT STRIP), 지하 출입구 앞 볼라드, 옥상 태양광 판·실외기"""
    out = []
    for x in np.arange(131.5, 185.0, 2.6):
        out.append(("azalea", float(x), 0.0, -9.6 if int(x) % 2 else -6.4, random.uniform(0, 2 * math.pi), 0))
    for x in np.arange(118.0, 124.6, 1.6):
        out.append(("bollard", float(x), 0.0, 1.8, 0.0, 1))
    roof = 22.27                                                            # E동 지붕 (tuk_procbld footprint H 22.87 - 0.6)
    for x in (169.0, 174.0, 179.0, 184.0):
        for z in (-42.0, -36.0):
            out.append(("solar", x, roof, z, 0.0, 1))
    for x, z in ((131.0, -40.0), (136.0, -40.0)):
        out.append(("solar", x, roof, z, 0.0, 1))
    out += [("hvac_small", 130.0, roof, -24.5, math.pi / 2, 1), ("hvac_small", 134.0, roof, -24.5, math.pi / 2, 1), ("hvac_big", 140.0, roof, -25.0, 0.0, 1)]
    return out


def eg_props():
    """G동 남쪽 관목 정원 (tuk_procbld.eg_garden): 생울타리 앞뒤 관목 밭 (철쭉 2m 격자), 정원 동쪽 길가 벤치 둘"""
    out = []
    for z in (-37.0, -35.0, -33.0, -31.2, -23.3, -21.5, -19.7):
        for x in np.arange(83.0, 104.5, 2.0):
            out.append(("azalea", float(x + random.uniform(-0.3, 0.3)), 0.0, z + random.uniform(-0.2, 0.2), random.uniform(0, 2 * math.pi), 0))
    out += [("bench", 106.6, 0.0, z, math.pi / 2, 1) for z in (-34.0, -24.0)]
    out += [("bench", x, 0.0, z, math.pi / 2, 1) for x, z in ((87.0, -28.9), (93.0, -25.1), (99.0, -28.9))]   # 아치 터널 안 벤치 (VR)
    out += [("tree_zelkova", 113.3, 0.0, z, random.Random(int(-z * 10)).uniform(0, 2 * math.pi), 0, 0.5) for z in (-47.0, -40.5, -34.0, -27.5, -21.0, -14.5)]   # E동 앞 인도 가로수 (VR 정면: 어린 나무라 반 크기, 7번째 칸 = 배율)
    out += [("lamp_campus", 113.3, 0.0, z, math.pi / 2, 1) for z in (-43.75, -24.25)]
    return out


def main():
    top = ortho_top().astype(np.float32)
    H, W = top.shape[:2]
    bld = building_mask((H, W))
    r, g, b = top[..., 0], top[..., 1], top[..., 2]
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    rough = np.sqrt(np.maximum(box_mean(lum ** 2, 3) - box_mean(lum, 3) ** 2, 0))
    sat = top.max(2) - top.min(2)
    green = (g > r * 1.08) & (g > b * 1.06) & (lum < 170)      # 이 항공사진의 아스팔트는 살짝 초록빛(g/r 약 1.05)이라 비율 문턱을 그 위로
    tree = green & (rough > 9.0) & ~bld
    lawn = green & ~tree & ~bld
    props = []
    # 나무: 9m 칸 (실제 가로수 간격. 6m 는 숲처럼 빽빽했다)
    C = int(9 * PX)
    for i0 in range(0, H - C + 1, C):
        for j0 in range(0, W - C + 1, C):
            t = tree[i0:i0 + C, j0:j0 + C]
            if t.mean() < 0.3:
                continue
            ii, jj = np.nonzero(t)
            x, z = to_room(i0 + ii.mean() + random.uniform(-3, 3), j0 + jj.mean() + random.uniform(-3, 3))
            kind = "tree_pine" if z < -108 else ("tree_ginkgo" if random.random() < 0.18 else "tree_zelkova")
            props.append((kind, x, 0.0, z, random.uniform(0, 2 * math.pi), 0))     # 나무는 충돌 없음 (모델 상자 = 잎 전체라 길을 막는다)
    ntree = len(props)
    # 꽃밭: 3m 칸, 빨강·자주
    red = (r > g + 45) & (r > b + 10) & ~bld
    C = int(3 * PX)
    for i0 in range(0, H - C + 1, C):
        for j0 in range(0, W - C + 1, C):
            if red[i0:i0 + C, j0:j0 + C].mean() > 0.3:
                x, z = to_room(i0 + C / 2, j0 + C / 2)
                props.append(("azalea", x, 0.0, z, random.uniform(0, 2 * math.pi), 0))
    nflow = len(props) - ntree
    # 차: 흰 덩어리 / 검은 덩어리
    cand = {"white": (top.min(2) > 170) & (sat < 40), "dark": (top.max(2) < 62)}
    ncar = 0
    used = np.zeros((H, W), bool)
    for colname, m in cand.items():
        m = m & ~bld & ~green
        for pts in components(m):
            area = len(pts) / PX ** 2
            if not 4.0 <= area <= 14.0:
                continue
            c = pts.mean(0); d = pts - c
            w, vec = np.linalg.eigh(np.cov(d.T))
            L = 4 * math.sqrt(max(w[1], 1e-6)) / PX; Wd = 4 * math.sqrt(max(w[0], 1e-6)) / PX
            if not (3.4 <= L <= 5.8 and 1.3 <= Wd <= 2.6 and L / Wd >= 1.6):
                continue
            if used[int(c[0]), int(c[1])]:
                continue
            used[max(0, int(c[0]) - 6):int(c[0]) + 6, max(0, int(c[1]) - 6):int(c[1]) + 6] = True
            x, z = to_room(c[0], c[1])
            ax = vec[:, 1]                                   # (di, dj) = (z, x) 방향
            yaw = math.atan2(ax[1], -ax[0])                  # 방 yaw: 앞 = (sin, -cos)
            kind = ("car_van" if L > 5.0 else random.choice(["car_sedan", "car_sedan", "car_compact"])) if colname == "white" else "car_suv"
            props.append((kind, x, 0.0, z, yaw, 1)); ncar += 1
    # 주차줄 채우기: 찾은 차 옆(차 폭 방향)으로 2.5m 씩, 빈 아스팔트(회색, 건물·나무 아님)면 65% 확률로 한 대 더 (항공사진 찍을 때 빈 칸이 많았다)
    asphalt = (sat < 28) & (lum > 60) & (lum < 160) & ~bld & ~green
    found = [p for p in props if p[0].startswith("car")]
    for k, x, y, z, yaw, col in found:
        side = (math.cos(yaw), math.sin(yaw))                 # 차 앞 (sin, -cos) 에 수직
        for sgn in (-1, 1):
            miss = 0
            for st in range(1, 12):
                px_, pz_ = x + side[0] * 2.5 * st * sgn, z + side[1] * 2.5 * st * sgn
                i, j = int((pz_ + HZ) * PX), int((px_ + HX) * PX)
                if not (0 <= i < H and 0 <= j < W):
                    break
                if asphalt[max(0, i - 4):i + 5, max(0, j - 4):j + 5].mean() < 0.55 or used[i, j]:    # 주차선(흰 줄) 이 섞여도
                    miss += 1
                    if miss >= 2:
                        break
                    continue
                miss = 0
                used[max(0, i - 6):i + 6, max(0, j - 6):j + 6] = True
                if random.random() < 0.65:
                    props.append((random.choice(["car_sedan", "car_sedan", "car_suv", "car_compact", "car_van"]), px_, 0.0, pz_,
                                  yaw + (math.pi if random.random() < 0.5 else 0.0), 1)); ncar += 1
    # 주차장 줄 (항공사진 research/lot_*.jpg 에서 읽음): (축, 고정 값, 시작, 끝). 축 "z" = 차가 남북으로 서고 x 를 따라 2.5m 칸
    trees_xz = np.array([(p[1], p[3]) for p in props if p[0].startswith("tree")])
    for ax, fixed, a0, a1 in LOTS:
        for t in np.arange(a0, a1, 2.5):
            x, z = (t, fixed) if ax == "z" else (fixed, t)
            if random.random() > 0.75 or (len(trees_xz) and np.min(np.hypot(trees_xz[:, 0] - x, trees_xz[:, 1] - z)) < 2.6):
                continue
            i, j = int((z + HZ) * PX), int((x + HX) * PX)
            if used[i, j] or bld[i, j]:
                continue
            used[max(0, i - 6):i + 6, max(0, j - 6):j + 6] = True
            yaw = (0.0 if ax == "z" else math.pi / 2) + (math.pi if random.random() < 0.5 else 0.0)
            props.append((random.choice(["car_sedan", "car_sedan", "car_suv", "car_compact", "car_van"]), x, 0.0, z, yaw, 1)); ncar += 1
    print("trees", ntree, "azalea", nflow, "cars", ncar)
    n0 = len(props)
    props += street_props(bld)
    props += roof_props()
    props += deck_props()
    props += e_props()
    props += eg_props()
    props += interior_props()
    print("street + roof", len(props) - n0)
    # 확인용 그림
    dbg = Image.fromarray(top.astype(np.uint8)).convert("RGB")
    dr = ImageDraw.Draw(dbg)
    for k, x, y, z, yaw, col in props:
        j, i = (x + HX) * PX, (z + HZ) * PX
        colr = (255, 255, 0) if k.startswith("tree") else (255, 0, 255) if k == "azalea" else (0, 255, 255)
        rr = 10 if k.startswith("tree") else 4
        dr.ellipse([j - rr, i - rr, j + rr, i + rr], outline=colr, width=2)
        if k.startswith("car"):
            dr.line([j, i, j + 9 * math.sin(yaw), i - 9 * math.cos(yaw)], fill=(255, 0, 0), width=2)
    dbg.save(os.path.join(RAW, "research", "props_debug.jpg"), quality=85)
    return props


def lot_props():
    """산학 앞 큰 주차장 (tuk_procbld.LOT): 칸 줄마다 70% 차, 화단 섬에 나무 6.25m 간격, 섬 양끝 가로등, 동쪽 길가 칸 줄"""
    import tuk_procbld as PB
    B = PB.LOT; rng = random.Random(24); out = []
    cars = ["car_sedan", "car_sedan", "car_suv", "car_compact", "car_van"]
    for i, (z0, z1) in enumerate(B["ROWS"]):
        for k in range(int((B["SX1"] - B["SX0"]) / 2.5)):
            if rng.random() < 0.7:
                out.append((rng.choice(cars), B["SX0"] + 1.25 + 2.5 * k, 0.04, (z0 + z1) / 2, 0.0 if i % 2 else math.pi, 1))
    for k in range(int((B["EZ"][1] - B["EZ"][0]) / 2.5)):
        if rng.random() < 0.7:
            out.append((rng.choice(cars), sum(B["EX"]) / 2, 0.04, B["EZ"][0] + 1.25 + 2.5 * k, 3 * math.pi / 2, 1))
    for z0, z1 in B["ISLES"]:
        zc = (z0 + z1) / 2
        for x in np.arange(B["SX0"] + 3.0, B["SX1"] - 1.0, 6.25):
            out.append(("tree_ginkgo" if rng.random() < 0.25 else "tree_zelkova", float(x), 0.2, zc, rng.uniform(0, 2 * math.pi), 0))
        for x in (B["SX0"] - 1.2, B["SX1"] + 1.2):
            out.append(("lamp_campus", x, 0.04, zc, 0.0, 1))
    return out


def in_court(x, z):
    return -121 < x < -99 and -32.5 < z < 2.5           # tuk_procbld.court() 자리


if __name__ == "__main__":
    props = main()
    import tuk_procbld as PB              # 12/06: 주차장·농구장 자리는 새 배치로 (항공사진에서 찾은 것은 뺀다)
    props = [p for p in props if not PB.in_lot(p[1], p[3]) and not in_court(p[1], p[3]) and p[0] != "hoop"] + lot_props()
    import tuk_terrain as TT              # 꺼진 중앙광장: 안이면 바닥 높이로, 계단 띠 위면 뺀다
    fixed = []
    for p in props:
        if abs(p[2]) < 0.01:
            h = TT.inside_sunken(p[1], p[3], 0.3)
            if h is None:
                continue
            p = (p[0], p[1], h, p[3], p[4], p[5])
        fixed.append(p)
    props = fixed
    out = os.path.join(os.path.dirname(RAW), "props.txt")
    with open(out, "w") as f:
        f.write("# 종류 x y z 방향(rad, 모델의 긴 축이 향함) 충돌. tools/tuk_props.py 가 만든다\n")
        for p in props:
            f.write("%s %.2f %.2f %.2f %.4f %d" % p[:6] + ("" if len(p) < 7 else " %.2f" % p[6]) + "\n")   # 7번째 = 크기 배율 (있을 때만)
    print("props", len(props), "->", out)
