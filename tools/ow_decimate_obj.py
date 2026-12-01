"""오버워치 플레이 구역 OBJ(ow_crop_obj.py 결과) → 삼각형을 줄인 OBJ (bake_level_room.py 가 읽는다)

실행: py -3.13 -E tools/ow_decimate_obj.py --room 12       (pymeshlab 은 3.13 용 휠만 있다: py -3.13 -m pip install pymeshlab numpy)
읽음: Cube/Cube/assets/rooms/NN/raw/<맵>/<맵>_play.obj (+ _play.mtl)
씀:   같은 폴더에 <맵>_lod.obj, <맵>_lod.mtl
방법: 무리(static/entity)·재질마다 따로, 같은 위치의 꼭짓점을 한 정점으로 묶고 UV 는 삼각형 모서리마다(wedge) 둔 메쉬를
      텍스처를 지키는 쿼드릭 간선 붕괴(pymeshlab)로 줄인다. 정점은 원래 자리 중에서 고른다(optimalplacement 끔).
      (위치·UV·법선으로 묶으면 각진 면마다 정점이 갈라져 경계가 되고, 경계는 못 줄여서 거의 안 줄어든다)
      법선은 원본에서 옮긴다: 그 정점 자리에 있던 원본 법선 중 면 방향과 가장 가까운 것 (매끈한 곳은 정점을 함께 쓴다)
      남길 비율은 촘촘한 재질일수록 낮다: KEEP = clamp(sqrt(DENSE / 삼각형 밀도(개/m2)), MIN_KEEP, 1)
"""
import argparse, os, shutil
import numpy as np
import pymeshlab

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOMS = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms")
PRESETS = {12: dict(name="ow_kings_row", dense=8.0, min_keep=0.12, max_keep=0.45, tiny=0.25),
           19: dict(name="ow_ilios_well", dense=12.0, min_keep=0.15, max_keep=0.5, tiny=0.25)}
CREASE = np.cos(np.radians(45.0))
MAX_ERR = 0.06     # 줄인 메쉬가 원본에서 벗어나도 되는 최대 거리 (m). 넘으면 덜 줄여 다시
RETRY_GROW = 1.6  # 다시 줄일 때 남길 비율을 이만큼 곱한다
FALLBACK = 1e9     # 이음매를 지켜 줄인 결과가 목표의 이 배를 넘으면 2차 단순화. 꺼 둠: 줄어드는 양(10~20%)보다 UV 가 틀어지는 곳(3~8%)이 더 거슬린다
CARD_KEEP = 0.5    # 알파 카드(잎·풀) 중 남길 비율
SMALL = 60         # 삼각형이 이보다 적은 재질 무리는 그대로


def load(path):
    V, T, N = [], [], []
    groups = {}         # (무리, 재질) → [면 (v, t, n) x 3]
    grp = mat = None
    with open(path, "rb") as f:
        for line in f:
            c = line[:2]
            if c == b"v ":
                V.append(line[2:])
            elif c == b"vt":
                T.append(line[3:])
            elif c == b"vn":
                N.append(line[3:])
            elif c == b"f ":
                groups.setdefault((grp, mat), []).append(line[2:].split())
            elif line.startswith(b"usemtl"):
                mat = line.split()[1].decode()
            elif line.startswith(b"o "):
                grp = line.split()[1].decode()
    V = np.array(b" ".join(V).split(), np.float64).reshape(-1, 3)
    T = np.array(b" ".join(T).split(), np.float64).reshape(-1, 2) if T else np.zeros((1, 2))
    N = np.array(b" ".join(N).split(), np.float64).reshape(-1, 3) if N else np.zeros((1, 3))
    return V, T, N, groups


def corners(toks):
    out = []
    for t in toks:
        p = t.split(b"/")
        out.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else 0, int(p[2]) - 1 if len(p) > 2 and p[2] else 0))
    return out


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
P = PRESETS[a.room]
src = os.path.join(ROOMS, "%02d" % a.room, "raw", P["name"])
V, T, N, groups = load(os.path.join(src, P["name"] + "_play.obj"))
TMP = os.path.join(ROOT, "out", "ow_decimate_tmp")       # out/ 은 git 제외
os.makedirs(TMP, exist_ok=True)
TMP_OBJ = os.path.join(TMP, "tmp.obj")
open(os.path.join(TMP, "tmp.mtl"), "w").write("newmtl m\nmap_Kd tmp.png\n")
from PIL import Image
Image.new("RGB", (4, 4)).save(os.path.join(TMP, "tmp.png"))
outV, outT, outN, outF = [], [], [], []     # outF: (무리, 재질, 삼각형 정점 번호 배열)
before = after = target = dropped = fallback = retried = 0
for (grp, mat), fl in groups.items():
    C = np.array([corners(t)[:3] for t in fl], np.int64)          # [면, 3, (v, t, n)]
    pos, F = np.unique(V[C[:, :, 0]].reshape(-1, 3), axis=0, return_inverse=True)   # 같은 위치 = 한 정점
    F = F.reshape(-1, 3)
    wuv = T[C[:, :, 1]].reshape(-1, 2)          # UV 는 삼각형 모서리마다
    n0 = len(F)
    before += n0
    # 원본 법선 후보: 정점마다 그 자리에 있던 법선들 (각진 모서리면 여러 개). 줄인 뒤에도 정점은 원래 자리라 다시 찾아 쓴다
    pid = {k: i for i, k in enumerate(map(tuple, np.round(pos, 4)))}
    pairs = np.unique(np.c_[F.reshape(-1), np.round(N[C[:, :, 2]].reshape(-1, 3) * 127)], axis=0)
    cnt = np.bincount(pairs[:, 0].astype(np.int64), minlength=len(pos))
    K = int(min(cnt.max(), 8))
    start = np.concatenate(([0], np.cumsum(cnt)[:-1]))
    cand = np.zeros((len(pos), K, 3))
    for k in range(K):
        has = cnt > k
        cand[has, k] = pairs[start[has] + k, 1:] / 127.0
    # 따로 떨어진 작은 조각(못·자갈·부스러기, 지름 TINY 미만)은 뺀다: 조각마다 삼각형 몇 개라 줄일 수도 없고 거의 안 보인다
    lab = np.arange(len(pos))
    while True:
        m3 = lab[F].min(1)
        new = lab.copy()
        for k in range(3):
            np.minimum.at(new, F[:, k], m3)
        new = new[new]
        if np.array_equal(new, lab):
            break
        lab = new
    lo = np.full((len(pos), 3), np.inf); hi = np.full((len(pos), 3), -np.inf)
    np.minimum.at(lo, lab, pos); np.maximum.at(hi, lab, pos)
    fl_ok = np.linalg.norm(hi[lab[F[:, 0]]] - lo[lab[F[:, 0]]], axis=1) >= P["tiny"]
    if mat and mat.endswith("_a"):
        # 알파 잎·풀 카드(삼각형 4개 이하 조각)는 더 줄일 수 없어 CARD_KEEP 만큼만 남긴다 (조각 번호로 정해서 늘 같은 것)
        comp_n = np.bincount(lab[F[:, 0]], minlength=len(pos))
        card = comp_n[lab[F[:, 0]]] <= 4
        pick = (lab[F[:, 0]] * 2654435761 % 1000) < CARD_KEEP * 1000
        fl_ok &= ~card | pick
    dropped += int((~fl_ok).sum())
    F, wuv = F[fl_ok], wuv.reshape(-1, 3, 2)[fl_ok].reshape(-1, 2)
    n0 = len(F)
    if n0 == 0:
        continue
    area = 0.5 * np.linalg.norm(np.cross(pos[F[:, 1]] - pos[F[:, 0]], pos[F[:, 2]] - pos[F[:, 0]]), axis=1).sum()
    keep = min(P["max_keep"], max(P["min_keep"], (P["dense"] / max(n0 / max(area, 1e-6), 1e-6)) ** 0.5))
    target += n0 * keep if n0 > SMALL else n0
    if n0 > SMALL:
        # UV 이음매에서 정점을 가른다 (위치 + UV 가 같은 꼭짓점 = 한 정점). 이음매는 메쉬 경계가 되고 경계를 지키며 줄이므로
        # 이음매를 넘어 합쳐져 텍스처가 늘어나는 삼각형이 생기지 않는다. 살아남은 정점의 UV 는 원본 그대로
        #   (배열로 넘기면 pymeshlab 이 죽거나 모서리 UV 의 텍스처 번호가 비어 거부한다 → 재질 하나짜리 임시 OBJ 로 읽는다)
        uk, sF = np.unique(np.c_[F.reshape(-1), np.round(wuv, 5)], axis=0, return_inverse=True)
        sF = sF.reshape(-1, 3)
        spos, suv = pos[uk[:, 0].astype(np.int64)], uk[:, 1:]
        with open(TMP_OBJ, "w") as f:
            f.write("mtllib tmp.mtl\nusemtl m\n")
            f.write("".join("v %.6f %.6f %.6f\n" % tuple(p) for p in spos))
            f.write("".join("vt %.6f %.6f\n" % tuple(t) for t in suv))
            f.write("".join("f %d/%d %d/%d %d/%d\n" % (q[0] + 1, q[0] + 1, q[1] + 1, q[1] + 1, q[2] + 1, q[2] + 1) for q in sF))
        # 모양 오차 한도: 줄인 메쉬와 원본 사이 거리(양방향 하우스도르프 최대)가 MAX_ERR 를 넘으면 (곡면이 구겨짐)
        # 남길 비율을 RETRY_GROW 배로 늘려 다시 줄인다. 1 에 닿으면 원본 그대로
        ms = pymeshlab.MeshSet()
        ms.load_new_mesh(TMP_OBJ)                 # 0 = 원본
        k = keep
        while True:
            ms.load_new_mesh(TMP_OBJ)
            cur = ms.current_mesh_id()
            ms.meshing_decimation_quadric_edge_collapse_with_texture(targetfacenum=max(4, int(n0 * k)), qualitythr=0.15, extratcoordw=1.0,
                                                                      preserveboundary=True, boundaryweight=2.0, optimalplacement=False,
                                                                      preservenormal=True, planarquadric=True)
            e1 = ms.get_hausdorff_distance(sampledmesh=cur, targetmesh=0, samplevert=True, sampleedge=True, sampleface=True)["max"]
            e2 = ms.get_hausdorff_distance(sampledmesh=0, targetmesh=cur, samplevert=True, sampleedge=False, sampleface=False)["max"]
            if max(e1, e2) <= MAX_ERR or k >= 0.99:
                break
            retried += 1
            k = min(1.0, k * RETRY_GROW)
        ms.set_current_mesh(cur)
        m = ms.current_mesh()
        if k >= 0.99 and max(e1, e2) > MAX_ERR:
            m = ms.mesh(0)                           # 줄이면 늘 어긋나는 것: 원본 그대로
        pos, F, wuv = m.vertex_matrix(), m.face_matrix(), m.wedge_tex_coord_matrix()
        if len(F) > FALLBACK * n0 * keep:
            # 이음매가 너무 많아(작은 UV 조각이 많은 소품) 목표의 FALLBACK 배를 넘으면, 같은 위치를 묶고 이음매도 줄이는 2차 단순화.
            # 이음매를 넘는 삼각형은 UV 가 약간 늘어날 수 있다 (자잘한 소품이라 덜 보인다)
            mp, inv = np.unique(np.round(pos, 6), axis=0, return_inverse=True)
            mF = inv.reshape(-1)[F]
            with open(TMP_OBJ, "w") as f:
                f.write("mtllib tmp.mtl\nusemtl m\n")
                f.write("".join("v %.6f %.6f %.6f\n" % tuple(p) for p in mp))
                f.write("".join("vt %.6f %.6f\n" % tuple(t) for t in wuv))
                f.write("".join("f %d/%d %d/%d %d/%d\n" % (q[0] + 1, 3 * i + 1, q[1] + 1, 3 * i + 2, q[2] + 1, 3 * i + 3) for i, q in enumerate(mF)))
            ms = pymeshlab.MeshSet()
            ms.load_new_mesh(TMP_OBJ)
            ms.meshing_decimation_quadric_edge_collapse_with_texture(targetfacenum=max(4, int(n0 * keep * FALLBACK)), qualitythr=0.15,
                                                                      extratcoordw=4.0, preserveboundary=False, boundaryweight=3.0,
                                                                      optimalplacement=False, preservenormal=True, planarquadric=True)
            m = ms.current_mesh()
            pos, F, wuv = m.vertex_matrix(), m.face_matrix(), m.wedge_tex_coord_matrix()
            fallback += 1
    # 법선: 그 정점의 원본 법선 중 면 방향과 가장 가까운 것 (원본처럼 매끈한 곳은 한 값이라 정점을 함께 쓸 수 있다)
    fn = np.cross(pos[F[:, 1]] - pos[F[:, 0]], pos[F[:, 2]] - pos[F[:, 0]])
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    fw = np.repeat(fn, 3, axis=0)
    ids = np.array([pid.get(k, -1) for k in map(tuple, np.round(pos, 4))])[F.reshape(-1)]
    cw = cand[np.maximum(ids, 0)]                                   # [모서리, K, 3]
    best = np.einsum("wkc,wc->wk", cw, fw).argmax(1)
    wn = cw[np.arange(len(cw)), best]
    bad = (ids < 0) | (np.linalg.norm(wn, axis=1) < 0.5)
    wn[bad] = fw[bad]
    base, wbase = sum(len(x) for x in outV), sum(len(x) for x in outT)
    outV.append(pos); outT.append(wuv); outN.append(wn)
    outF.append((grp, mat, F + base, wbase))
    after += len(F)
V, T, N = np.concatenate(outV), np.concatenate(outT), np.concatenate(outN)
with open(os.path.join(src, P["name"] + "_lod.obj"), "w") as f:
    f.write("mtllib %s_lod.mtl\n" % P["name"])
    f.write("".join("v %.4f %.4f %.4f\n" % tuple(p) for p in V))
    f.write("".join("vt %.5f %.5f\n" % tuple(t) for t in T))
    f.write("".join("vn %.3f %.3f %.3f\n" % tuple(n) for n in N))
    cur = None
    for grp, mat, F, wb in sorted(outF, key=lambda x: (x[0] or "", x[1] or "")):
        if grp != cur:
            f.write("o %s\n" % grp)
            cur = grp
        f.write("usemtl %s\n" % mat)
        f.write("".join("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % (q[0] + 1, w + 1, w + 1, q[1] + 1, w + 2, w + 2, q[2] + 1, w + 3, w + 3)
                        for q, w in zip(F, range(wb, wb + 3 * len(F), 3))))
shutil.copy(os.path.join(src, P["name"] + "_play.mtl"), os.path.join(src, P["name"] + "_lod.mtl"))
print("ow_decimate OK room %d: tris %d -> %d (%.0f%%, target %d, tiny parts dropped %d, fallback %d, shape retries %d), verts %d" % (a.room, before, after, 100.0 * after / before, target, dropped, fallback, retried, len(V)))
