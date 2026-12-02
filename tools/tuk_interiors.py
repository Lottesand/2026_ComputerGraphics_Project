"""24번 방 한국공학대학교: 학교 VR 투어의 실내 360° 사진으로 들어갈 수 있는 실내(체육관 등)를 만든다.

실행: python tools/tuk_facades.py → python tools/tuk_interiors.py → python tools/tuk_vr_project.py → python tools/bake_level_room.py --room 24
읽음: raw/vworld/vworld_rt.obj (+ .mtl), raw/research/vr/<장면>/{f,r,b,l,u,d}.jpg
씀:   raw/vworld/vworld_ri.obj (+ .mtl): 없는 건물(MISSING)을 세우고 바깥벽에 문 구멍을 뚫은 건물 (tuk_vr_project.py 가 읽는다)
      raw/interior/interior.obj (+ .mtl, in_*.jpg): 실내 상자 (안쪽을 보는 바닥·벽·천장) + 문틀
방법: 실내는 상자 하나 (사진을 찍은 홀이 거의 상자 모양). 사진 찍은 자리에서 상자 면마다 큐브 사진을 투영해 텍스처를 굽는다
      → 찍은 자리에서 보면 사진 그대로, 다른 데서 보면 상자와 실제 모양 차이만큼 조금 어긋난다.
      상자 크기는 사진에서 잰 바닥 끝(바닥색이 끝나는 곳의 내려다본 각, 카메라 높이 CAM_H)으로 정했다.
      바깥벽: 문 자리 직사각형을 벽 삼각형에서 잘라 낸다 (삼각형을 문 밖 조각들로 다시 자르고 uv 는 그 삼각형 안에서 보간)
좌표: 방 좌표 (원본 OBJ + OFF). 쓰는 OBJ 는 원본 좌표 (굽기가 off 를 더한다)
"""
import math, os, sys
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP

RAW = CFG.RAW
OFF = VP.OFF
OUT = os.path.join(RAW, "interior")
PPM = 48.0          # 실내 텍스처 1m 당 픽셀 (가까이 보니 벽보다 촘촘히)
# 실내: 사진 장면, 상자 가운데(방 좌표 x, z) = 사진 찍은 자리, 반 크기 (가로 x, 세로 z), 천장 높이, 사진 앞(f) 이 보는 방향 yaw,
#       문: 상자의 어느 벽(+z 등) 가운데에서, 폭·높이, 바깥벽까지 (방 좌표 그 벽 평면 값)
INTERIORS = [
    # 체육관: 길쭉한 홀(남북 28m), 앞(f) = 북쪽 무대, 뒤(b, 남쪽) 가운데 문 → 체육관 남쪽 바깥벽 (z -43.3)
    dict(name="gym", pano="KPU_gym", c=(-49.6, -58.0), half=(9.0, 14.0), h=10.5, yaw=0.0,
         door=dict(side="+z", w=4.0, h=3.4, outer=-43.0)),
    # 종합교육관 1층 (앞 광장에서 정면): 서쪽 도서관, 동쪽 열람실. 긴 축 동서, 사진 앞(f) = 동쪽. 앞벽(남쪽, 3도 비스듬)에 문
    dict(name="libr", pano="KPU_libr", c=(7.0, -65.6), half=(13.0, 7.0), h=3.2, yaw=90.0,
         door=dict(side="+z", w=2.4, h=2.6, outer=-57.6)),
    dict(name="read", pano="KPU_read", c=(50.0, -63.4), half=(13.0, 7.0), h=3.0, yaw=90.0,
         door=dict(side="+z", w=2.4, h=2.6, outer=-55.1)),
    # 제2기숙사 1층 남쪽 (브이월드에 없어 MISSING 으로 세운 건물): 2인실 (앞 f = 창, 뒤 b = 문 → 문이 남쪽), 4인실 (앞 f = 문 → yaw 180)
    dict(name="dorm2", pano="KPU_2_Do", c=(-108.0, -49.4), half=(1.6, 2.75), h=2.5, yaw=0.0,
         door=dict(side="+z", w=1.0, h=2.1, outer=-45.95)),
    dict(name="dorm4", pano="KPU_4_Do", c=(-95.0, -48.8), half=(2.0, 3.0), h=2.5, yaw=180.0,
         door=dict(side="+z", w=1.0, h=2.1, outer=-45.2)),
]
CAM_H = 1.6
# 바닥: 사진을 바닥에 투영하면 가구가 바닥에 그림으로 눕는다 → 가구 없는 바닥 결을 카메라 바로 아래(d 면, 1.6m 높이 90도 = 2048px 가 3.2m)
#       에서 잘라 되풀이 (가구는 tools/tuk_props.py 가 3D 로 세운다). 체육관은 빈 코트라 투영 그대로 (선이 맞아야 한다)
FLOOR_TILE = {"libr": ("d", (1180, 1250, 1580, 1650)), "read": ("d", (820, 300, 1220, 700)),
              "dorm2": ("d", (900, 300, 1300, 700)), "dorm4": ("d", (820, 1400, 1220, 1800))}
# 브이월드 3D 건물에 없는 건물 (그 뒤에 지었다): OSM 외곽선을 높이만큼 세운다. 벽 바탕 = 드론 사진 앞면(tuk_facades.FACES), 지붕 = 항공사진
MISSING = [dict(osm="제2기숙사 (TIP)", h=55.0, face="orange")]      # 2017년 준공, 15층 55m (OSM)
# 건물을 꿰뚫는 통로 (브이월드 LoD3 는 막혀 있다): 종합교육관 가운데 2층 높이 정문 (학교 전경사진 "종합교육관", 중앙광장 VR)
#   x 범위, 높이, 앞벽(남, n +z) 평면 z, 뒷벽(북) 평면 z
PASSAGES = [dict(x0=21.0, x1=35.0, h=8.0, front=-56.4, back=-87.0)]
# 덧붙이는 상자 (lo, hi, 재질): 공학관 E동 서쪽 끝 큰 흰 지붕판 + 흰 기둥 (학교 전경사진 "공학관 E동")
EXTRA_BOXES = [((112.0, 23.4, -51.0), (132.0, 24.2, -9.0), "white")] +               [((113.0, 0.0, z - 0.4), (113.8, 23.4, z + 0.4), "white") for z in (-49.0, -37.0, -24.0, -11.0)]
# 공학관 사이 구름다리 (항공사진 research/gap_ab.jpg·gap_cd.jpg 의 밝은 띠, A-B·C-D VR): 짙은 자주 다리판 6~7.2m + 양쪽 흰 난간
BRIDGES = [(-31.5, -19.0, -7.0), (-31.5, -19.0, 16.0), (71.5, 84.5, -5.5)]        # (x 시작, x 끝, z 가운데)
for x0, x1, zc in BRIDGES:
    EXTRA_BOXES += [((x0, 6.0, zc - 1.5), (x1, 7.2, zc + 1.5), "bridge"),
                    ((x0, 7.2, zc - 1.5), (x1, 8.2, zc - 1.4), "white"), ((x0, 7.2, zc + 1.4), (x1, 8.2, zc + 1.5), "white")]


def clip(poly, a, b, c):
    """볼록 다각형(점 목록, 각 점 = (u, y, 원래 3D, uv)) 을 a*u + b*y + c >= 0 쪽만 남긴다"""
    out = []
    n = len(poly)
    for i in range(n):
        P, Q = poly[i], poly[(i + 1) % n]
        fp, fq = a * P[0] + b * P[1] + c, a * Q[0] + b * Q[1] + c
        if fp >= 0:
            out.append(P)
        if (fp >= 0) != (fq >= 0):
            t = fp / (fp - fq)
            out.append(tuple(P[k] + (Q[k] - P[k]) * t for k in range(4)))
    return out


def cut_door(lines, V, T, F, rects):
    """rects: [(법선 n(3), 평면 값 d, 가로축 t(3), u0, u1, y0, y1, 허용 거리)]. 그 평면 위 벽 삼각형에서 문 자리들을 뺀다
    (한 삼각형에 문이 여럿이면 차례로: 조각마다 문 왼쪽·오른쪽·위 볼록 조각으로 나눈다).
    반환: 바꿀 줄 {줄 번호: 새 줄들}, 새 v, 새 vt"""
    repl, newv, newt = {}, [], []
    for li, mat, tri in F:
        P = V[[k[0] for k in tri]] + OFF
        nn = np.cross(P[1] - P[0], P[2] - P[0]); ln = np.linalg.norm(nn)
        if ln < 1e-9:
            continue
        uv = T[[k[1] for k in tri]]
        pieces = [[(P[i], uv[i]) for i in range(3)]]
        hit = False
        for n, d, t, u0, u1, y0, y1, tol in rects:
            if nn @ n / ln < 0.9 or np.abs(P @ n - d).max() > tol:
                continue
            nxt = []
            for pc in pieces:
                poly = [(q[0] @ t, q[0][1], q[0], q[1]) for q in pc]
                us = [p[0] for p in poly]; ys = [p[1] for p in poly]
                if max(us) <= u0 or min(us) >= u1 or min(ys) >= y1:
                    nxt.append(pc); continue
                hit = True
                for cp in (clip(poly, -1, 0, u0),                                    # 문 왼쪽 (u < u0)
                           clip(poly, 1, 0, -u1),                                    # 문 오른쪽 (u > u1)
                           clip(clip(clip(poly, 1, 0, -u0), -1, 0, u1), 0, 1, -y1)):   # 문 위
                    if len(cp) >= 3:
                        nxt.append([(q[2], q[3]) for q in cp])
            pieces = nxt
        if not hit:
            continue
        out = []
        for pc in pieces:
            base = len(V) + len(newv)
            tb = len(T) + len(newt)
            for p3, u in pc:
                newv.append(p3 - OFF); newt.append(u)
            for k in range(1, len(pc) - 1):
                out.append("f %s" % " ".join("%d/%d" % (base + j + 1, tb + j + 1) for j in (0, k, k + 1)))
        repl[li] = out
    return repl, newv, newt


def ear_clip(Q):
    """단순 다각형 (n,2) → 삼각형 번호들 (반시계로 맞춰서)"""
    idx = list(range(len(Q)))
    area = sum(Q[i][0] * Q[(i + 1) % len(Q)][1] - Q[(i + 1) % len(Q)][0] * Q[i][1] for i in idx)
    if area < 0:
        idx.reverse()
    tris = []
    while len(idx) > 3:
        for k in range(len(idx)):
            a, b, c = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            A, B, C = Q[a], Q[b], Q[c]
            if (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]) <= 1e-9:
                continue
            ok = True
            for j in idx:
                if j in (a, b, c):
                    continue
                P = Q[j]
                d1 = (B[0] - A[0]) * (P[1] - A[1]) - (B[1] - A[1]) * (P[0] - A[0])
                d2 = (C[0] - B[0]) * (P[1] - B[1]) - (C[1] - B[1]) * (P[0] - B[0])
                d3 = (A[0] - C[0]) * (P[1] - C[1]) - (A[1] - C[1]) * (P[0] - C[0])
                if d1 >= 0 and d2 >= 0 and d3 >= 0:
                    ok = False; break
            if ok:
                tris.append((a, b, c)); idx.pop(k); break
        else:
            break
    tris.append(tuple(idx))
    return tris


def plain_textures(mtl_extra):
    """통로 벽돌 (학교 전경사진 "중앙광장" 아래쪽 벽돌 담을 되풀이), 흰 칠, 천장"""
    fac = os.path.join(RAW, "facade")
    src = Image.open(os.path.join(RAW, "research", "board", "40529", "000.jpg")).convert("RGB").crop((0, 1086, 585, 1131))
    big = Image.new("RGB", (585, 45 * 12))
    for k in range(12):
        big.paste(src, (0, 45 * k))
    a = np.asarray(big.resize((512, 512), Image.LANCZOS), np.float32)
    # 담 벽돌(주황빛)을 건물 벽돌 색으로: 채널 평균을 공학관 벽돌 드론 사진(tuk_facades 의 brick 앞면) 평균에 맞춘다
    import glob
    ref = sorted(glob.glob(os.path.join(fac, "fac_brick_*.jpg")))
    want = np.asarray(Image.open(ref[0]).convert("RGB"), np.float32).reshape(-1, 3).mean(0) if ref else np.array([130.0, 70.0, 62.0])
    a = a * (want / a.reshape(-1, 3).mean(0))
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(fac, "pass_brick.jpg"), quality=90)
    Image.new("RGB", (16, 16), (238, 238, 234)).save(os.path.join(fac, "white.jpg"))
    Image.new("RGB", (16, 16), (196, 194, 188)).save(os.path.join(fac, "ceil_conc.jpg"))
    # 구름다리 옆면: A-B 사이 VR 사진 위쪽에 가로로 걸린 다리를 잘라 쓴다
    Image.open(os.path.join(RAW, "research", "vr", "KPU_ab_e", "f.jpg")).convert("RGB").crop((300, 250, 1750, 400)).save(
        os.path.join(fac, "bridge.jpg"), quality=90)
    for m in ("pass_brick", "white", "ceil_conc", "bridge"):
        mtl_extra.append("newmtl %s\nmap_Kd ../facade/%s.jpg\n" % (m, m))


def add_quad(lines, V, T, F, pts, mat, scale=3.0):
    """방 좌표 네 점 (반시계 = 앞면) → OBJ 줄 끝에. uv 는 면 위 m / scale"""
    pts = [np.asarray(p, float) for p in pts]
    e1, e2 = pts[1] - pts[0], pts[3] - pts[0]
    u1, u2 = e1 / max(np.linalg.norm(e1), 1e-9), e2 / max(np.linalg.norm(e2), 1e-9)
    vb, tb = len(V), len(T)
    for p in pts:
        V.append(p - OFF); d = p - pts[0]
        T.append((d @ u1 / scale, d @ u2 / scale))
    lines.append("usemtl " + mat)
    for tri in ((0, 1, 2), (0, 2, 3)):
        lines.append("f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in tri))
        F.append((len(lines) - 1, mat, [(vb + j, tb + j) for j in tri]))


def add_box(lines, V, T, F, lo, hi, mat):
    x0, y0, z0 = lo; x1, y1, z1 = hi
    c = [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)]
    for q in ((4, 7, 6, 5), (0, 1, 2, 3), (3, 2, 6, 7), (1, 0, 4, 5), (2, 1, 5, 6), (0, 3, 7, 4)):     # 위 아래 +z -z +x -x (밖을 봄)
        add_quad(lines, V, T, F, [c[i] for i in q], mat)


def add_obox(lines, V, T, F, c, t, n, w, h, d, mat):
    """벽에 붙인 상자: 아래 가운데 c (방 좌표, 벽 면 위), 벽 따라 t 로 폭 w, 위로 h, 벽에서 n 으로 d 튀어나옴"""
    up = np.array([0.0, 1.0, 0.0])
    P = lambda a, b, e: c + t * a + up * b + n * e
    hw = w / 2
    quads = [(P(-hw, 0, d), P(hw, 0, d), P(hw, h, d), P(-hw, h, d)),          # 앞
             (P(-hw, h, 0), P(-hw, h, d), P(hw, h, d), P(hw, h, 0)),          # 위
             (P(-hw, 0, 0), P(hw, 0, 0), P(hw, 0, d), P(-hw, 0, d)),          # 아래
             (P(-hw, 0, 0), P(-hw, 0, d), P(-hw, h, d), P(-hw, h, 0)),        # 옆
             (P(hw, 0, d), P(hw, 0, 0), P(hw, h, 0), P(hw, h, d))]
    ctr = c + up * h / 2 + n * d / 2
    for q in quads:
        q = list(q)
        nn = np.cross(q[1] - q[0], q[3] - q[0])
        if nn @ ((q[0] + q[2]) / 2 - ctr) < 0:
            q = q[::-1]
        add_quad(lines, V, T, F, q, mat)


def add_shapes(lines, V, T, F, mtl_extra, rects):
    """PASSAGES (앞·뒤 벽 구멍 + 통로 옆벽·천장) 와 EXTRA_BOXES 를 붙인다"""
    V, T = list(V), list(T)
    plain_textures(mtl_extra)
    lines.append("g vw")
    for p in PASSAGES:
        x0, x1, h, zf, zb = p["x0"], p["x1"], p["h"], p["front"], p["back"]
        um = (x0 + x1) / 2
        rects.append((np.array([0.0, 0.0, 1.0]), zf, np.array([1.0, 0.0, 0.0]), x0, x1, -1.0, h, 3.5))        # 앞벽 (밖에서 오른쪽 = +x)
        rects.append((np.array([0.0, 0.0, -1.0]), -zb, np.array([-1.0, 0.0, 0.0]), -x1, -x0, -1.0, h, 3.5))    # 뒷벽 (밖에서 오른쪽 = -x)
        zf2, zb2 = zf + 0.6, zb - 0.6
        add_quad(lines, V, T, F, [(x0, 0, zb2), (x0, 0, zf2), (x0, h, zf2), (x0, h, zb2)], "pass_brick")   # 서쪽 옆벽 (안 = +x 를 봄)
        add_quad(lines, V, T, F, [(x1, 0, zf2), (x1, 0, zb2), (x1, h, zb2), (x1, h, zf2)], "pass_brick")   # 동쪽 옆벽
        add_quad(lines, V, T, F, [(x0, h, zf2), (x1, h, zf2), (x1, h, zb2), (x0, h, zb2)], "ceil_conc")    # 천장 (아래를 봄)
    for lo, hi, mat in EXTRA_BOXES:
        add_box(lines, V, T, F, lo, hi, mat)
    # 공학관 벽돌 벽: 위층 창 아래 흰 실외기 덮개 상자 (tuk_facades.brick2 그림의 창 자리와 같은 u)
    import tuk_facades as TF
    seen = set(); nsill = 0
    import tuk_procbld as PB
    rebuilt = [P_ for nm_, P_ in TF.osm_buildings() if nm_ in {b["osm"] for b in PB.BLDS}]     # 다시 지은 건물은 제 덮개가 있다
    for li, mat, tri in list(F):
        if not (mat or "").startswith("fac_brick2"):
            continue
        P = np.array([V[k[0]] for k in tri], float)           # 원본 좌표 (tuk_facades 와 같은 u)
        cc = P.mean(0)
        if any(TF.inside(cc[0], cc[2], P_, margin=2.5) for P_ in rebuilt):
            continue
        n = np.cross(P[1] - P[0], P[2] - P[0]); ln = np.linalg.norm(n)
        if ln < 1e-9 or abs(n[1] / ln) > 0.35:
            continue
        n /= ln
        ang = round(math.atan2(n[2], n[0]) / math.radians(5)) * math.radians(5)
        t = np.array([-math.sin(ang), 0.0, math.cos(ang)])
        nh = np.array([n[0], 0.0, n[2]]); nh /= np.linalg.norm(nh)
        top = P[:, 1].max()
        y0 = TF.G_H
        while y0 + TF.FLOOR_H <= top + 0.5:
            ys = y0 + 0.43 + 0.265
            # 그 높이에서 삼각형을 자른 가로 구간 (벽 위 u)
            us = []
            for a, b in ((0, 1), (1, 2), (2, 0)):
                if (P[a, 1] - ys) * (P[b, 1] - ys) <= 0 and P[a, 1] != P[b, 1]:
                    q = P[a] + (P[b] - P[a]) * (ys - P[a, 1]) / (P[b, 1] - P[a, 1])
                    us.append((q @ t, q))
            if len(us) >= 2:
                (ua, qa), (ub, qb) = min(us, key=lambda z: z[0]), max(us, key=lambda z: z[0])
                kk = math.ceil((ua + 0.6 - TF.BRICK2_WIN_U) / TF.BRICK2_WIN_P)
                while TF.BRICK2_WIN_U + kk * TF.BRICK2_WIN_P <= ub - 0.6:
                    uc = TF.BRICK2_WIN_U + kk * TF.BRICK2_WIN_P
                    c = qa + (qb - qa) * (uc - ua) / max(ub - ua, 1e-6)
                    key = tuple(np.round(c, 1))
                    if key not in seen:
                        seen.add(key); nsill += 1
                        c = c.copy(); c[1] = y0 + 0.43
                        add_obox(lines, V, T, F, c + OFF, t, nh, 0.84, 0.53, 0.3, "white")
                    kk += 1
            y0 += TF.FLOOR_H
    print("brick sills", nsill)
    print("passages", len(PASSAGES), "boxes", len(EXTRA_BOXES))
    return np.array(V), np.array(T)


def add_missing(lines, V, T, F, mtl_extra):
    """MISSING 건물을 OBJ 줄 끝에 붙인다. 반환 새 V, T (F 와 lines 는 그 자리에서 늘린다)"""
    import json
    import tuk_facades as TF
    import tuk_vr_pose as TP
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vworld_ortho.py"), encoding="utf-8").read().split("def main():")[0]
    G = {"__file__": "vworld_ortho.py"}
    exec(compile(src, "vworld_ortho", "exec"), G)            # room_to_ll / ll_to_px / uv_of (항공사진 지붕 uv)
    R, zoom = CFG.EXT + 68.0, 19                              # vworld_ortho.py 의 NEAR_R, NEAR_Z
    cs = [G["room_to_ll"](sx * R, sz * R) for sx in (-1, 1) for sz in (-1, 1)]
    px = [G["ll_to_px"](la, lo, zoom) for la, lo in cs]
    x0, x1 = int(min(p[0] for p in px) // 256), int(max(p[0] for p in px) // 256)
    y0, y1 = int(min(p[1] for p in px) // 256), int(max(p[1] for p in px) // 256)
    w0, h0 = (x1 - x0 + 1) * 256, (y1 - y0 + 1) * 256
    sc = max(w0, h0) / 4096 if max(w0, h0) > 4096 else 1.0
    meta = {"ox": x0 * 256, "oy": y0 * 256, "scale": sc, "w": round(w0 / sc), "h": round(h0 / sc), "zoom": zoom}
    osm = json.load(open(os.path.join(RAW, "osm.json"), encoding="utf-8"))
    V, T = list(V), list(T)
    for spec in MISSING:
        geo = next(e["geometry"] for e in osm["elements"] if e.get("tags", {}).get("name") == spec["osm"] and "geometry" in e)
        Q = [tuple(TP.ll_to_room(p["lat"], p["lon"])) for p in geo]
        if Q[0] == Q[-1]:
            Q = Q[:-1]
        area = sum(Q[i][0] * Q[(i + 1) % len(Q)][1] - Q[(i + 1) % len(Q)][0] * Q[i][1] for i in range(len(Q)))
        if area < 0:          # 법선 (dz, -dx) 가 바깥을 보게 (넓이 부호가 음수가 되는 돌기 방향으로 맞춘다)
            Q = Q[::-1]
        f = TF.FACES[spec["face"]]
        img, w_m = TF.stack(f, TF.rectify(f), spec["h"])
        mat = "fac_%s_%d" % (spec["face"], int(round(spec["h"])))
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(os.path.join(RAW, "facade", mat + ".jpg"), quality=90)
        mtl_extra.append("newmtl %s\nmap_Kd ../facade/%s.jpg\n" % (mat, mat))
        H = spec["h"]
        lines.append("g vw")
        lines.append("usemtl " + mat)
        for i in range(len(Q)):
            a, b = np.array(Q[i]), np.array(Q[(i + 1) % len(Q)])
            e = b - a; L = np.linalg.norm(e)
            if L < 0.05:
                continue
            nrm = np.array([e[1], 0.0, -e[0]]) / L
            t = np.array([nrm[2], 0.0, -nrm[0]])
            pts = [np.array([a[0], 0.0, a[1]]), np.array([b[0], 0.0, b[1]]), np.array([b[0], H, b[1]]), np.array([a[0], H, a[1]])]
            if np.cross(pts[1] - pts[0], pts[3] - pts[0]) @ nrm < 0:
                pts = [pts[1], pts[0], pts[3], pts[2]]
            vb, tb = len(V), len(T)
            for p in pts:
                V.append(p - OFF); T.append(((p @ t) / w_m, p[1] / H))
            for tri in ((0, 1, 2), (0, 2, 3)):
                lines.append("f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in tri))
                F.append((len(lines) - 1, mat, [(vb + j, tb + j) for j in tri]))
        lines.append("usemtl ortho_near")
        Q2 = np.array(Q)
        for tri in ear_clip(Q2):
            vb, tb = len(V), len(T)
            for j in tri:
                p = np.array([Q2[j][0], H, Q2[j][1]])
                V.append(p - OFF)
                T.append(G["uv_of"](meta, p[0] - OFF[0], p[2] - OFF[2]))
            # 위를 보게
            a3, b3, c3 = (np.array(V[vb + k]) for k in range(3))
            order = (0, 1, 2) if np.cross(b3 - a3, c3 - a3)[1] > 0 else (0, 2, 1)
            lines.append("f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in order))
            F.append((len(lines) - 1, "ortho_near", [(vb + j, tb + j) for j in order]))
        print("missing building", spec["osm"], "h", H, "edges", len(Q))
    return np.array(V), np.array(T)


def project_face(cam, origin, ax_u, ax_v, w_m, h_m, name):
    """원점 origin 에서 ax_u 로 w_m, ax_v 로 h_m 인 면을 cam 에서 투영해 그린다 (그림 위 = origin + ax_v*h_m 쪽)"""
    W, H = max(2, int(w_m * PPM)), max(2, int(h_m * PPM))
    if max(W, H) > 2048:
        s = 2048 / max(W, H); W, H = max(2, int(W * s)), max(2, int(H * s))
    uu = (np.arange(W) + 0.5) / W * w_m
    vv = (1.0 - (np.arange(H) + 0.5) / H) * h_m
    gu, gv = np.meshgrid(uu, vv)
    pts = origin[None, :] + gu.reshape(-1, 1) * ax_u[None, :] + gv.reshape(-1, 1) * ax_v[None, :]
    col = cam.sample(pts).reshape(H, W, 3)
    Image.fromarray(np.clip(col, 0, 255).astype(np.uint8)).save(os.path.join(OUT, name + ".jpg"), quality=92)


def main():
    os.makedirs(OUT, exist_ok=True)
    lines, V, T, F = VP.load_obj(os.path.join(RAW, "vworld", "vworld_rt.obj"))
    n_orig = len(lines)                  # 이 뒤에 붙이는 줄(없는 건물·다리·덮개)은 아래 "다시 지은 건물" 지우기에서 뺀다
    mtl_extra = []
    V, T = add_missing(lines, V, T, F, mtl_extra)
    rects = []
    V, T = add_shapes(lines, V, T, F, mtl_extra, rects)
    iv, it, ilines, imtl = [], [], [], []

    def quad(p0, p1, p2, p3, mat, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
        """p0..p3 반시계(안에서 보이는 쪽), 원본 좌표로 저장"""
        b = len(iv)
        for p in (p0, p1, p2, p3):
            iv.append(np.asarray(p) - OFF)
        tb = len(it)
        it.extend(uvs)
        ilines.append("usemtl %s" % mat)
        ilines.append("f %d/%d %d/%d %d/%d" % (b + 1, tb + 1, b + 2, tb + 2, b + 3, tb + 3))
        ilines.append("f %d/%d %d/%d %d/%d" % (b + 1, tb + 1, b + 3, tb + 3, b + 4, tb + 4))

    for spec in INTERIORS:
        cx, cz = spec["c"]; hx, hz = spec["half"]; H = spec["h"]
        cam = VP.Cam(spec["pano"], {"x": cx, "z": cz, "yaw": spec["yaw"]})
        cam.C[1] = CAM_H
        x0, x1, z0, z1 = cx - hx, cx + hx, cz - hz, cz + hz
        nm = spec["name"]
        # 면: (이름, 원점, u 축, v 축, 폭, 높이) — 안에서 볼 때 u 오른쪽, v 위
        E = np.eye(3)
        faces = [("floor", np.array([x0, 0.02, z1]), E[0], -E[2], 2 * hx, 2 * hz),
                 ("ceil", np.array([x0, H, z0]), E[0], E[2], 2 * hx, 2 * hz),
                 ("north", np.array([x0, 0, z0]), E[0], E[1], 2 * hx, H),       # -z 벽 (안에서 북쪽을 볼 때)
                 ("south", np.array([x1, 0, z1]), -E[0], E[1], 2 * hx, H),
                 ("west", np.array([x0, 0, z1]), -E[2], E[1], 2 * hz, H),
                 ("east", np.array([x1, 0, z0]), E[2], E[1], 2 * hz, H)]
        dr = spec["door"]
        for fname, o, au, av, w, h in faces:
            tex = "in_%s_%s" % (nm, fname)
            if fname == "floor" and nm in FLOOR_TILE:
                fc, box = FLOOR_TILE[nm]
                tile = Image.open(os.path.join(VP.VR, spec["pano"], fc + ".jpg")).convert("RGB").crop(box)
                tm = (box[2] - box[0]) / 2048 * 2 * CAM_H                 # 잘라낸 조각의 실제 크기 (m)
                tile = tile.resize((256, 256), Image.LANCZOS)
                nx, ny = max(1, round(w / tm)), max(1, round(h / tm))
                big = Image.new("RGB", (256 * min(nx, 8), 256 * min(ny, 8)))
                for i in range(min(nx, 8)):
                    for j in range(min(ny, 8)):
                        big.paste(tile.transpose(Image.FLIP_LEFT_RIGHT) if (i + j) % 2 else tile, (256 * i, 256 * j))
                big.save(os.path.join(OUT, tex + ".jpg"), quality=92)
                imtl.append("newmtl %s\nmap_Kd %s.jpg\n" % (tex, tex))
                rep = (nx / min(nx, 8), ny / min(ny, 8))
                quad(o, o + au * w, o + au * w + av * h, o + av * h, tex, uvs=((0, 0), (rep[0], 0), (rep[0], rep[1]), (0, rep[1])))
                continue
            project_face(cam, o, au, av, w, h, tex)
            imtl.append("newmtl %s\nmap_Kd %s.jpg\n" % (tex, tex))
            side = {"north": "-z", "south": "+z", "west": "-x", "east": "+x"}.get(fname)
            if side == dr["side"]:
                # 문 구멍: 벽 가운데 폭 w, 높이 h → 왼쪽·오른쪽·위 세 조각
                a, b2 = (w - dr["w"]) / 2, (w + dr["w"]) / 2
                for (s0, s1, t0, t1) in ((0, a, 0, h), (b2, w, 0, h), (a, b2, dr["h"], h)):
                    P = [o + au * s0 + av * t0, o + au * s1 + av * t0, o + au * s1 + av * t1, o + au * s0 + av * t1]
                    quad(*P, tex, uvs=((s0 / w, t0 / h), (s1 / w, t0 / h), (s1 / w, t1 / h), (s0 / w, t1 / h)))
                # 문틀: 실내 벽에서 바깥벽까지 (양옆·위), 바닥은 땅
                nrm = {"+z": E[2], "-z": -E[2], "+x": E[0], "-x": -E[0]}[side]
                wall_d = o @ nrm
                depth = dr["outer"] * (1 if nrm.sum() > 0 else -1) - wall_d + 0.4
                if depth > 0:
                    pa, pb = o + au * a, o + au * b2
                    ext = nrm * depth
                    jt = "in_%s_jamb" % nm
                    quad(pa, pa + ext, pa + ext + av * dr["h"], pa + av * dr["h"], jt)
                    quad(pb + ext, pb, pb + av * dr["h"], pb + ext + av * dr["h"], jt)
                    quad(pa + av * dr["h"], pa + ext + av * dr["h"], pb + ext + av * dr["h"], pb + av * dr["h"], jt)
                    Image.new("RGB", (8, 8), (215, 212, 205)).save(os.path.join(OUT, jt + ".jpg"))
                    imtl.append("newmtl %s\nmap_Kd %s.jpg\n" % (jt, jt))
                # 바깥벽 구멍
                t3 = np.cross(np.array([0.0, 1.0, 0.0]), nrm)          # 밖에서 볼 때 오른쪽
                mid = (pa + pb) / 2
                um = mid @ t3
                rect = (nrm, dr["outer"] * (1 if nrm.sum() > 0 else -1), t3, um - dr["w"] / 2, um + dr["w"] / 2, -1.0, dr["h"], 3.5)
                rects.append(rect)
            else:
                quad(o, o + au * w, o + au * w + av * h, o + av * h, tex)
        print(nm, "interior box", 2 * hx, "x", 2 * hz, "x", H)
    repl_all, addv, addt = cut_door(lines, V, T, F, rects)
    print("doors", len(rects), "wall tris cut", len(repl_all))
    # 실측으로 다시 지은 건물 (tools/tuk_procbld.py BLDS): 그 외곽선 안 브이월드 삼각형을 지운다
    import tuk_facades as TF, tuk_procbld as PB
    polys = dict(TF.osm_buildings())
    gone = 0
    for spec in PB.BLDS:
        P_ = polys.get(spec["osm"])
        if P_ is None:
            continue
        for li, mat, tri in F:
            if li >= n_orig:
                continue
            c = np.mean([V[k[0]] for k in tri], axis=0)
            if TF.inside(c[0], c[2], P_, margin=2.5):
                repl_all[li] = []; gone += 1
    print("replaced buildings", len(PB.BLDS), "vworld tris removed", gone)
    # 실내 OBJ
    with open(os.path.join(OUT, "interior.obj"), "w") as f:
        f.write("mtllib interior.mtl\ng interior\n")
        f.write("".join("v %.4f %.4f %.4f\n" % tuple(p) for p in iv))
        f.write("".join("vt %.5f %.5f\n" % tuple(u) for u in it))
        f.write("\n".join(ilines) + "\n")
    open(os.path.join(OUT, "interior.mtl"), "w").write("".join(imtl))
    # 문 뚫은 건물 OBJ
    body, cur = [], None
    for i, l in enumerate(lines):
        if l.startswith("usemtl"):
            cur = l
        if i in repl_all:
            body += repl_all[i]
            continue
        if not (l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib")):
            body.append(l)
    head = ["mtllib vworld_ri.mtl"] + ["v %.4f %.4f %.4f" % tuple(p) for p in V] + ["v %.4f %.4f %.4f" % tuple(p) for p in addv] \
        + ["vt %.6f %.6f" % tuple(u) for u in T] + ["vt %.6f %.6f" % tuple(u) for u in addt]      # V, T 에 없는 건물 점까지
    open(os.path.join(RAW, "vworld", "vworld_ri.obj"), "w").write("\n".join(head + body) + "\n")
    open(os.path.join(RAW, "vworld", "vworld_ri.mtl"), "w").write(open(os.path.join(RAW, "vworld", "vworld_rt.mtl")).read() + "".join(mtl_extra))


if __name__ == "__main__":
    main()
