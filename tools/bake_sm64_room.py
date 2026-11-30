"""SM64 레벨 OBJ (tools/sm64_castle_export.py 결과) → 방 16 이 읽는 파일 (rooms/room_16.cpp)

실행: python tools/bake_sm64_room.py [--map]      (--map: 높이맵을 글자로 찍어 배치 확인)
읽음: Cube/Cube/assets/rooms/16/raw/sm64_castle/castle_grounds/castle_grounds.obj (+ .mtl, textures/)
씀:   Cube/Cube/assets/rooms/16/
  castle.cmesh      'CSM1', 부분 수(u32), 부분마다: 텍스처 번호(i32, -1 = 없음), 플래그(u32: 1 가장자리 고정, 2 알파 잘라냄, 4 물),
                    정점 수(u32), 정점(위치3 법선3 정점색3 UV2, float32)
  castle_tNN.png    텍스처 (RGBA, 원본 크기)
  castle_col.bin    'CCOL', 상자 수(u32), 상자(가운데3 크기3, float32). 지형 높이맵을 같은 높이끼리 합친 충돌 상자
좌표: 원본 그대로(1 = 1m, 0.01 배율로 이미 뽑혀 있음)에 OFFSET 을 더한 방 좌표. 법선은 같은 위치끼리 45도 안쪽만 부드럽게
"""
import argparse, math, os, re, struct, sys
from collections import defaultdict
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "16", "raw", "sm64_castle", "castle_grounds")
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "16")
OFFSET = np.array([0.0, 40.0, -6.0])   # 방 좌표 = 원본 + OFFSET (섬이 방 가운데 위쪽에 뜬다)
CELL = 1.0                              # 충돌 높이맵 칸 (m)
QUANT = 0.5                             # 높이를 이 단위로 맞춰 같은 높이 칸을 합친다 (계단 높이 0.6 보다 작게)
BASE_DEPTH = 6.0                        # 충돌 상자 아래 끝 = 그 칸 윗면 - 이만큼 (섬 두께. 아래는 뾰족 바위가 덮는다)
CREASE = math.cos(math.radians(45))
SKIP_COLLIDE = ("_flags", "_trees", "_doors", "_water")   # 충돌 높이맵에 넣지 않는 무리 (나무는 줄기 상자를 따로)

ap = argparse.ArgumentParser()
ap.add_argument("--map", action="store_true")
a = ap.parse_args()

# ---------------- OBJ / MTL ----------------
V, C, T = [], [], []
faces = []          # (group, material, [(vi, ti)...])
group = mat = None
for line in open(os.path.join(SRC, "castle_grounds.obj")):
    if line.startswith("v "):
        q = line.split()
        V.append([float(x) for x in q[1:4]])
        C.append([float(x) for x in q[4:7]] if len(q) >= 7 else [1.0, 1.0, 1.0])
    elif line.startswith("vt "):
        T.append([float(x) for x in line.split()[1:3]])
    elif line.startswith("o ") or line.startswith("g "):
        group = line.split()[1]
    elif line.startswith("usemtl"):
        mat = line.split()[1]
    elif line.startswith("f "):
        cs = []
        for tok in line.split()[1:]:
            p = tok.split("/")
            cs.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else -1))
        for k in range(1, len(cs) - 1):
            faces.append((group, mat, [cs[0], cs[k], cs[k + 1]]))
V = np.array(V) + OFFSET
C = np.array(C)
T = np.array(T) if T else np.zeros((1, 2))

mtl = {}
cur = None
for line in open(os.path.join(SRC, "castle_grounds.mtl")):
    q = line.split()
    if not q:
        continue
    if q[0] == "newmtl":
        cur = q[1]
        mtl[cur] = {"tex": None, "alpha": False, "d": 1.0}
    elif q[0] == "map_Kd":
        mtl[cur]["tex"] = q[-1]
    elif q[0] == "map_d":
        mtl[cur]["alpha"] = True
    elif q[0] == "d":
        mtl[cur]["d"] = float(q[1])

# ---------------- 법선 (위치가 같은 꼭짓점끼리, 꺾임 45도 안쪽만 평균) ----------------
fn = []
for g, m, cs in faces:
    p = V[[c[0] for c in cs]]
    n = np.cross(p[1] - p[0], p[2] - p[0])
    fn.append(n)
fn = np.array(fn)
area = np.linalg.norm(fn, axis=1)
fnu = fn / np.maximum(area, 1e-12)[:, None]
key = lambda p: tuple(np.round(p, 3))
corners = defaultdict(list)     # 위치 → [(면 번호)]
for fi, (g, m, cs) in enumerate(faces):
    for c in cs:
        corners[key(V[c[0]])].append(fi)

# ---------------- 부분 메쉬 (재질별) ----------------
texfiles, subs = [], defaultdict(list)
for fi, (g, m, cs) in enumerate(faces):
    if area[fi] < 1e-10:
        continue
    info = mtl.get(m, {"tex": None, "alpha": False, "d": 1.0})
    flags = (1 if m.endswith("_c") else 0) | (2 if info["alpha"] else 0) | (4 if g.endswith("_water") else 0)
    ti = -1
    if info["tex"]:
        if info["tex"] not in texfiles:
            texfiles.append(info["tex"])
        ti = texfiles.index(info["tex"])
    for c in cs:
        p = V[c[0]]
        n = np.zeros(3)
        for fj in corners[key(p)]:
            if np.dot(fnu[fj], fnu[fi]) > CREASE:
                n += fn[fj]
        n = n / max(np.linalg.norm(n), 1e-12)
        uv = T[c[1]] if c[1] >= 0 else np.zeros(2)
        subs[(ti, flags)] += [*p, *n, *C[c[0]], uv[0], 1.0 - uv[1]]     # OBJ 는 v 가 아래에서 위 → 이미지 첫 줄이 위인 GL 기준으로 뒤집는다

os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, "castle.cmesh"), "wb") as f:
    f.write(b"CSM1" + struct.pack("<I", len(subs)))
    for (ti, flags), d in sorted(subs.items()):
        f.write(struct.pack("<iII", ti, flags, len(d) // 11) + np.array(d, "<f4").tobytes())
for i, t in enumerate(texfiles):
    Image.open(os.path.join(SRC, t)).convert("RGBA").save(os.path.join(OUT, "castle_t%02d.png" % i), optimize=True)

# ---------------- 충돌: 위에서 내려다본 높이맵 → 같은 높이 사각형으로 합친 상자 ----------------
col_tris = np.array([V[[c[0] for c in cs]] for (g, m, cs) in faces if not g.endswith(SKIP_COLLIDE)])
lo, hi = col_tris.reshape(-1, 3).min(0), col_tris.reshape(-1, 3).max(0)
nx, nz = int(math.ceil((hi[0] - lo[0]) / CELL)), int(math.ceil((hi[2] - lo[2]) / CELL))
H = np.full((nx, nz), -np.inf)
for tri in col_tris:
    a0, b0, c0 = tri
    # 세로에 가까운 면(벽)도 그 칸 위쪽 끝까지 막도록, 면이 덮는 칸마다 칸 가운데에서의 높이 (벽이면 면의 가장 높은 점)
    x0, x1 = int((tri[:, 0].min() - lo[0]) / CELL), int((tri[:, 0].max() - lo[0]) / CELL)
    z0, z1 = int((tri[:, 2].min() - lo[2]) / CELL), int((tri[:, 2].max() - lo[2]) / CELL)
    e1, e2 = b0 - a0, c0 - a0
    den = e1[0] * e2[2] - e2[0] * e1[2]
    for ix in range(x0, min(x1, nx - 1) + 1):
        for iz in range(z0, min(z1, nz - 1) + 1):
            px, pz = lo[0] + (ix + 0.5) * CELL, lo[2] + (iz + 0.5) * CELL
            if abs(den) > 1e-9:
                u = ((px - a0[0]) * e2[2] - e2[0] * (pz - a0[2])) / den
                v = (e1[0] * (pz - a0[2]) - (px - a0[0]) * e1[2]) / den
                if u >= -0.02 and v >= -0.02 and u + v <= 1.04:
                    H[ix, iz] = max(H[ix, iz], a0[1] + u * e1[1] + v * e2[1])
            # 거의 세로인 벽: 칸 가운데가 면 근처(반 칸 안)면 면의 꼭대기 높이
            nrm = np.cross(e1, e2)
            ln = np.linalg.norm(nrm)
            if ln > 1e-9 and abs(nrm[1]) / ln < 0.35:
                q = np.array([px, 0.0, pz])
                n2 = np.array([nrm[0], 0.0, nrm[2]])
                n2 /= max(np.linalg.norm(n2), 1e-9)
                if abs(np.dot(q - np.array([a0[0], 0, a0[2]]), n2)) < CELL * 0.5:
                    # 칸 가운데가 벽 선분의 가로 범위 안인지
                    t = np.array([-n2[2], 0.0, n2[0]])
                    s = [np.dot(np.array([p[0], 0, p[2]]), t) for p in tri]
                    if min(s) - CELL * 0.5 <= np.dot(q, t) <= max(s) + CELL * 0.5:
                        H[ix, iz] = max(H[ix, iz], tri[:, 1].max())
Hq = np.where(np.isfinite(H), np.round(H / QUANT) * QUANT, -np.inf)
used = np.zeros_like(Hq, dtype=bool)
boxes = []
for ix in range(nx):
    for iz in range(nz):
        if used[ix, iz] or not np.isfinite(Hq[ix, iz]):
            continue
        h = Hq[ix, iz]
        w = 1
        while ix + w < nx and not used[ix + w, iz] and Hq[ix + w, iz] == h:
            w += 1
        d = 1
        while iz + d < nz and all(not used[ix + k, iz + d] and Hq[ix + k, iz + d] == h for k in range(w)):
            d += 1
        used[ix:ix + w, iz:iz + d] = True
        x0, z0 = lo[0] + ix * CELL, lo[2] + iz * CELL
        top, bot = h, h - BASE_DEPTH
        boxes.append([x0 + w * CELL / 2, (top + bot) / 2, z0 + d * CELL / 2, w * CELL, top - bot, d * CELL])
# 나무 줄기: 나무 무리의 꼭짓점을 위치별로 묶어 굵기 1m 기둥
trees = np.array([V[c[0]] for (g, m, cs) in faces if g.endswith("_trees") for c in cs])
if len(trees):
    for cx, cz in {(round(p[0], 0), round(p[2], 0)) for p in trees}:
        sel = trees[(np.abs(trees[:, 0] - cx) < 3) & (np.abs(trees[:, 2] - cz) < 3)]
        pass
    # 나무 하나 = 교차한 두 면. 가운데(x, z)가 같은 꼭짓점 무리를 묶는다
    groups = defaultdict(list)
    for p in trees:
        groups[(int(p[0] // 6), int(p[2] // 6))].append(p)
    for pts in groups.values():
        pts = np.array(pts)
        c = pts.mean(0)
        y0, y1 = pts[:, 1].min(), pts[:, 1].max()
        boxes.append([c[0], (y0 + y1) / 2, c[2], 1.0, y1 - y0, 1.0])
with open(os.path.join(OUT, "castle_col.bin"), "wb") as f:
    f.write(b"CCOL" + struct.pack("<I", len(boxes)) + np.array(boxes, "<f4").tobytes())

nverts = sum(len(d) // 11 for d in subs.values())
print("bake_sm64 OK parts %d verts %d tex %d boxes %d bounds %s ~ %s cells %dx%d" %
      (len(subs), nverts, len(texfiles), len(boxes), np.round(V.min(0), 1), np.round(V.max(0), 1), nx, nz))
if a.map:
    # 4m 마다 한 글자: 높이 (방 좌표) 를 0-9 로, 없으면 '.', 방 가운데 '+'
    step = 4
    chars = " .:-=+*#%@"
    for iz in range(0, nz, step):
        row = ""
        for ix in range(0, nx, step):
            hv = Hq[ix:ix + step, iz:iz + step]
            hv = hv[np.isfinite(hv)]
            px, pz = lo[0] + (ix + 2) * CELL, lo[2] + (iz + 2) * CELL
            if abs(px) < 2.5 and abs(pz) < 2.5:
                row += "+"
            elif hv.size == 0:
                row += "."
            else:
                row += str(min(9, max(0, int((hv.max() - 30) / 8))))
        print(row)
    print("digit = (room y - 30) / 8 ; z down = +z")
