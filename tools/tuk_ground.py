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
    ims = {k: Image.new("L", (shape[1], shape[0]), 0) for k in ("asph", "grass", "pitch")}
    dr = {k: ImageDraw.Draw(v) for k, v in ims.items()}

    def px(p):
        x, z = TPose.ll_to_room(p["lat"], p["lon"])
        return ((x + MX) * GPX, (z + MZ) * GPX)
    for e in d["elements"]:
        t = e.get("tags", {}); g = e.get("geometry")
        if not g:
            continue
        pts = [px(p) for p in g]
        if t.get("highway") in ROAD_W and t.get("area") != "yes":
            dr["asph"].line(pts, fill=255, width=int(ROAD_W[t["highway"]] * GPX), joint="curve")
        elif t.get("amenity") == "parking" and len(pts) > 2:
            dr["asph"].polygon(pts, fill=255)
        elif (t.get("landuse") == "grass" or t.get("leisure") == "park") and len(pts) > 2:
            dr["grass"].polygon(pts, fill=255)
        elif t.get("leisure") in ("pitch", "track", "sports_centre") and len(pts) > 2:
            dr["pitch"].polygon(pts, fill=255)
    return tuple(np.asarray(ims[k]) > 0 for k in ("asph", "grass", "pitch"))


def surface_classes(out, top, bld, tree):
    """땅 종류를 셰이더가 색으로 알아보게 맞춘다 (room_24.frag):
       아스팔트 = 무채색 어두운 회색 (차선 같은 밝은 줄은 흰색으로 남김), 잔디 = 뚜렷한 초록, 운동장 = 사진 그대로,
       나머지 = 밝은 보도블록 회색"""
    asph, grass_o, pitch = osm_masks(out.shape[:2])
    r, g, b = top[..., 0], top[..., 1], top[..., 2]
    lum0 = top @ np.array([0.3, 0.59, 0.11], np.float32)
    rough = np.sqrt(np.maximum(TP.box_mean(lum0 ** 2, 3) - TP.box_mean(lum0, 3) ** 2, 0))
    lawn = (g > r * 1.08) & (g > b * 1.06) & (rough <= 9.0)                       # 매끈한 초록 = 잔디 (나무는 거칠다)
    near_lawn = TP.box_mean((lawn & ~bld).astype(np.float64), int(6 * GPX)) > 0.35
    grass = (lawn | grass_o | (tree & near_lawn)) & ~bld & ~asph & ~pitch
    asph = asph & ~bld & ~pitch
    pave = ~bld & ~grass & ~asph & ~pitch
    lum = out @ np.array([0.3, 0.59, 0.11], np.float32)
    det = np.clip(lum / np.maximum(TP.box_mean(lum, int(2 * GPX)), 1.0), 0.75, 1.25)
    res = out.copy()
    mark = asph & (lum > TP.box_mean(lum, int(2 * GPX)) * 1.45) & (lum > 150)    # 차선·주차선 (뚜렷한 흰 줄만)
    a = 98.0 * det
    res[asph] = np.stack([a, a, a], -1)[asph]
    res[mark] = 225.0
    gcol = np.array([78.0, 110.0, 52.0], np.float32)
    res[grass] = (gcol[None, None, :] * det[..., None])[grass]
    gray = lum[..., None].repeat(3, -1)
    pv = (gray * 0.6 + out * 0.4)
    pv = pv * np.clip(150.0 / np.maximum(TP.box_mean(lum, int(4 * GPX)), 1.0), 1.0, 1.6)[..., None]
    res[pave] = pv[pave]
    print("surface: asphalt %.1f%%  grass %.1f%%  pitch %.1f%%  paver %.1f%%" % tuple(m.mean() * 100 for m in (asph, grass, pitch, pave)))
    return res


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
    out = surface_classes(out, top, bld, tree)
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(os.path.join(RAW, "ortho", "ground_fix.jpg"), quality=92)
    sp = TT.SUNKEN[0]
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
    head = ["mtllib ground_t.mtl"] + ["v %.4f %.4f %.4f" % tuple(p) for p in V] + ["vt %.6f %.6f" % tuple(u) for u in T]
    open(path, "w").write("\n".join(head + body) + "\n")
    m = open(os.path.join(RAW, "ortho", "ground_t.mtl")).read()
    if "newmtl ground_fix" not in m:
        open(os.path.join(RAW, "ortho", "ground_t.mtl"), "a").write("newmtl ground_fix\nmap_Kd ground_fix.jpg\nnewmtl ground_fix_low\nmap_Kd ground_fix_low.jpg\n")
    print("ground cells -> ground_fix", len(repl))


if __name__ == "__main__":
    main()
