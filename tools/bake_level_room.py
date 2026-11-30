"""통째로 가져온 레벨 OBJ → 방이 읽는 파일 (Cube/Cube/levelmesh.cpp 가 읽는다)

실행: python tools/bake_level_room.py --room 16        (방 번호. PRESETS 에 있는 방)
읽음: Cube/Cube/assets/rooms/NN/raw/.../<레벨>.obj (+ .mtl, textures/). 정점 색(v x y z r g b)은 원작 음영으로 곱한다
씀:   Cube/Cube/assets/rooms/NN/ 에 구역마다
  <구역>.cmesh     'CSM3', 텍스처 수(u32), 텍스처마다: 가장자리 고정(u32), 파일 이름 길이(u32) + 이름,
                   부분 수(u32), 부분마다: 텍스처 번호(i32, -1 = 없음),
                   플래그(u32: 2 알파 잘라냄, 4 물, 8 반투명 섞기, 16 데칼(같은 면 위에 겹친 무늬), 32 그림자 판),
                   정점 수(u32), 인덱스 수(u32), 정점 28바이트(위치 f32x3, 법선 i8x4, 정점색 u8x4, UV f32x2), 인덱스(u32)
  <구역>_tNN.jpg/png   텍스처 (알파가 있으면 png). 한 변이 TEX_MAX 보다 크면 줄인다
  <구역>_col.bin   'CCOL', 상자 수(u32), 상자(가운데3 크기3, float32). 보이지 않는 충돌 상자
좌표: 원본에 구역의 OFFSET 을 더한 방 좌표 (방 바닥 y = 0, 가운데 x = z = 0). 방 코드의 문·자리 상수와 맞춘다.

충돌 (여러 층이 겹쳐도 되게):
  바닥 = 위를 향한 면(법선 y > 0.5)을 칸에 찍어, 칸마다 그 높이를 윗면으로 하는 두께 FLOOR_T 판. 같은 높이끼리 합친다
  벽   = 가파른 면을 정육면체 칸으로 찍고 세로 → 가로로 합친다. 천장(아래를 향한 면)은 넣지 않는다 (머리 충돌이 없는 엔진)
문 열기(SM64): 문짝마다 경첩(폭 방향 한쪽 끝)을 축으로 90도 돌리고, 충돌에서 뺀다. 쌍문은 양쪽으로 연다
"""
import argparse, math, os, struct
from collections import defaultdict
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOMS = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms")

# 방마다 구역 목록. obj: raw 아래 경로, off: 더할 값, cell/hq: 충돌 칸·바닥 높이 단위,
# crop: 원본 좌표 (최소, 최대) 밖에 중심이 있는 삼각형은 버린다, no_collide: 이 이름(무리/재질)이 들어간 면은 충돌에서 뺀다
PRESETS = {
    16: [  # 마리오 64 성 (sm64_castle_export.py 결과)
        dict(name="castle", obj="sm64_castle/castle_grounds/castle_grounds.obj", off=(0.0, 40.0, -6.0), cell=1.0, hq=0.25,
             doors=True, no_collide=("_flags", "_trees", "_doors", "_water"), trees="_trees", tex_max=1024),
        dict(name="inside", obj="sm64_castle/castle_inside/castle_inside.obj", off=(-3.0, 45.0, -6.0), cell=0.5, hq=0.1,
             doors=True, no_collide=("_flags", "_trees", "_doors", "_water"), trees=None, tex_max=1024),
    ],
    15: [  # 칼바람 나락: 두 기지를 잇는 대각선 다리. 아래 절벽·바깥 배경·하늘 상자는 잘라낸다
        dict(name="abyss", obj="howling_abyss/howling_abyss.obj", off=(-66.5, 60.0, 63.0), cell=1.0, hq=0.25,
             crop=((-24.0, -44.0, -152.0), (156.0, 40.0, 26.0)), doors=False,
             no_collide=("_a", "ICICLE", "periph", "Skybox", "cliffer", "healthpack"), trees=None, tex_max=512),
        # 포탑 8·억제기 2·넥서스 2·우물 포탑 2·체력 구슬 4 (lol_structures_export.py 결과, 맵과 같은 좌표). 구슬은 충돌 없음
        dict(name="structures", obj="howling_abyss/howling_abyss_structures.obj", off=(-66.5, 60.0, 63.0), cell=0.5, hq=0.1,
             crop=((-24.0, -44.0, -152.0), (156.0, 40.0, 26.0)), doors=False, no_collide=("HealthRelic",), trees=None, tex_max=512),
    ],
}
FLOOR_T = 1.5       # 바닥 판 두께 (빨리 떨어져도 뚫지 않게)
WALKABLE = 0.5      # 이보다 법선 y 가 크면 바닥
CREASE = math.cos(math.radians(45))
CELL, HQ = 0.5, 0.1     # 구역마다 바꾼다


def load_obj(path):
    V, C, T, N, faces = [], [], [], [], []
    group = mat = None
    for line in open(path):
        if line.startswith("v "):
            q = line.split()
            V.append([float(x) for x in q[1:4]])
            C.append([float(x) for x in q[4:7]] if len(q) >= 7 else [1.0, 1.0, 1.0])
        elif line.startswith("vt "):
            T.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("vn "):
            N.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("o ") or line.startswith("g "):
            group = line.split()[1]
        elif line.startswith("usemtl"):
            mat = line.split()[1]
        elif line.startswith("f "):
            cs = []
            for tok in line.split()[1:]:
                p = tok.split("/")
                cs.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else -1, int(p[2]) - 1 if len(p) > 2 and p[2] else -1))
            for k in range(1, len(cs) - 1):
                faces.append((group, mat, [cs[0], cs[k], cs[k + 1]]))
    mtl, cur = {}, None
    for line in open(path[:-4] + ".mtl"):
        q = line.split()
        if not q:
            continue
        if q[0] == "newmtl":
            cur = q[1]
            mtl[cur] = {"tex": None, "alpha": False}
        elif q[0] == "map_Kd":
            mtl[cur]["tex"] = q[-1]
        elif q[0] == "map_d":
            mtl[cur]["alpha"] = True
    return (np.array(V), np.array(C), (np.array(T) if T else np.zeros((1, 2))), (np.array(N) if N else None), faces, mtl)


def open_doors(V, faces):
    """문짝(몸통 + 손잡이·장식)을 경첩 축으로 90도 돌린다. V 를 바꾼다"""
    door_faces = [cs for g, m, cs in faces if g.endswith("_doors")]
    parent = {}

    def find(x):
        while parent.setdefault(x, x) != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    key = lambda i: tuple(np.round(V[i], 3))
    for cs in door_faces:
        ks = [key(c[0]) for c in cs]
        for k in ks[1:]:
            parent[find(ks[0])] = find(k)
    comps = defaultdict(set)
    for cs in door_faces:
        comps[find(key(cs[0][0]))].update(c[0] for c in cs)
    comps = [np.array(sorted(v)) for v in comps.values()]
    bodies, smalls = [], []
    for vi in comps:
        P = V[vi]
        (bodies if (P.max(0) - P.min(0))[1] > 2.0 else smalls).append(vi)
    info = []
    for vi in bodies:
        P = V[vi]
        c = (P.min(0) + P.max(0)) / 2
        xz = P[:, [0, 2]] - c[[0, 2]]
        w, vecs = np.linalg.eigh(xz.T @ xz)
        info.append({"vi": vi, "c": c, "wd": np.array([vecs[0, 1], 0.0, vecs[1, 1]]), "half": np.abs(xz @ vecs[:, 1]).max(), "extra": []})
    for i, a in enumerate(info):      # 같은 자리 두 장 = 쌍문: 한 장은 반대쪽 경첩
        a["side"] = 1.0
        for b in info[:i]:
            if np.linalg.norm(a["c"] - b["c"]) < 0.1 and b["side"] > 0:
                a["side"] = -1.0
    for vi in smalls:
        P = V[vi]
        c = (P.min(0) + P.max(0)) / 2
        best, bd = None, 1.3
        for d in info:
            dist = np.linalg.norm(c - d["c"])
            if dist > 1.3:
                continue
            s = np.dot(c - d["c"], d["wd"])
            if any(np.linalg.norm(d["c"] - o["c"]) < 0.1 and o is not d for o in info) and (s > 0) != (d["side"] > 0):
                continue
            if dist < bd:
                best, bd = d, dist
        if best is not None:
            best["extra"].append(vi)
    for d in info:
        hinge = d["c"] - d["wd"] * d["half"] * d["side"]
        ang = math.radians(90.0) * d["side"]
        ca, sa = math.cos(ang), math.sin(ang)
        for vi in [d["vi"]] + d["extra"]:
            p = V[vi] - hinge
            V[vi, 0], V[vi, 2] = p[:, 0] * ca + p[:, 2] * sa + hinge[0], -p[:, 0] * sa + p[:, 2] * ca + hinge[2]
    return len(info)


def blended_texture(path):
    """알파가 중간값(반투명)인 픽셀이 10% 넘으면 섞어 그릴 텍스처 (창 빛줄기 등). 0/1 뿐이면 잘라냄"""
    a = np.asarray(Image.open(path).convert("RGBA"))[:, :, 3]
    return ((a > 25) & (a < 230)).mean() > 0.1


def find_decals(V, faces, fnu, area):
    """같은 평면 위에서 다른 재질의 더 큰 면 안에 놓인 면 = 데칼 (원작은 데칼 층으로 겹쳐 그린다. 그냥 그리면 깊이가 같아 깜빡인다)"""
    planes = defaultdict(list)
    for fi, (g, m, cs) in enumerate(faces):
        if area[fi] < 1e-10:
            continue
        n = fnu[fi]
        if n[np.argmax(np.abs(n))] < 0:
            n = -n
        planes[(tuple(np.round(n, 2)), round(float(np.dot(n, V[cs[0][0]])) / 0.05))].append(fi)
    cr = lambda u, v: u[0] * v[1] - u[1] * v[0]
    decal = set()
    for fis in planes.values():
        if len(fis) > 400 or len({faces[f][1] for f in fis}) < 2:     # 아주 큰 평면 무리(넓은 바닥)는 건너뛴다 (시간)
            continue
        for a in fis:
            ca = V[[c[0] for c in faces[a][2]]].mean(0)
            for b in fis:
                if b == a or faces[b][1] == faces[a][1] or area[b] < area[a] or (area[b] == area[a] and b > a):
                    continue
                P = V[[c[0] for c in faces[b][2]]]
                k = [i for i in range(3) if i != np.argmax(np.abs(fnu[b]))]
                p2, t2 = ca[k], P[:, k]
                s1, s2, s3 = cr(t2[1] - t2[0], p2 - t2[0]), cr(t2[2] - t2[1], p2 - t2[1]), cr(t2[0] - t2[2], p2 - t2[2])
                if (s1 >= -1e-6 and s2 >= -1e-6 and s3 >= -1e-6) or (s1 <= 1e-6 and s2 <= 1e-6 and s3 <= 1e-6):
                    decal.add(a)
                    break
    return decal


def bake_mesh(out, name, src, V, C, T, N, faces, mtl, tex_max):
    P0 = np.array([V[cs[0][0]] for g, m, cs in faces])
    fn = np.cross(np.array([V[cs[1][0]] for g, m, cs in faces]) - P0, np.array([V[cs[2][0]] for g, m, cs in faces]) - P0)
    area = np.linalg.norm(fn, axis=1)
    fnu = fn / np.maximum(area, 1e-12)[:, None]
    decals = find_decals(V, faces, fnu, area)
    corners = None
    if N is None:       # 법선이 없으면 같은 위치끼리 꺾임 45도 안쪽만 평균
        corners = defaultdict(list)
        for fi, (g, m, cs) in enumerate(faces):
            for c in cs:
                corners[tuple(np.round(V[c[0]], 3))].append(fi)
    texfiles, subs, blend_cache = [], defaultdict(list), {}
    for fi, (g, m, cs) in enumerate(faces):
        if area[fi] < 1e-10:
            continue
        info = mtl.get(m, {"tex": None, "alpha": False})
        clamp = m.endswith("_c")
        flags = (4 if g.endswith("_water") else 0) | (16 if fi in decals else 0)
        if info["alpha"]:
            if not info["tex"]:
                flags |= 32                     # 텍스처 없는 반투명 = 물체 밑 그림자 판
            else:
                if info["tex"] not in blend_cache:
                    blend_cache[info["tex"]] = blended_texture(os.path.join(src, info["tex"]))
                flags |= 8 if blend_cache[info["tex"]] else 2
        ti = -1
        if info["tex"] and os.path.exists(os.path.join(src, info["tex"])):
            tk = (info["tex"], clamp)           # 같은 그림도 반복/고정이 다르면 다른 텍스처
            if tk not in texfiles:
                texfiles.append(tk)
            ti = texfiles.index(tk)
        for c in cs:
            if N is not None and c[2] >= 0:
                n = N[c[2]]
            elif corners is not None:
                n = np.zeros(3)
                for fj in corners[tuple(np.round(V[c[0]], 3))]:
                    if np.dot(fnu[fj], fnu[fi]) > CREASE:
                        n += fn[fj]
                n = n / max(np.linalg.norm(n), 1e-12)
            else:
                n = fnu[fi]
            uv = T[c[1]] if c[1] >= 0 else np.zeros(2)
            subs[(ti, flags)].append((*V[c[0]], *n, *C[c[0]], uv[0], 1.0 - uv[1]))   # OBJ v 는 아래→위, GL 이미지는 첫 줄이 위
    names = []
    for i, (t, clamp) in enumerate(texfiles):
        im = Image.open(os.path.join(src, t)).convert("RGBA")
        if max(im.size) > tex_max:
            k = tex_max / max(im.size)
            im = im.resize((max(1, int(im.size[0] * k)), max(1, int(im.size[1] * k))), Image.LANCZOS)
        has_alpha = np.asarray(im)[:, :, 3].min() < 250
        lossless = has_alpha or max(im.size) <= 256      # 알파가 있거나 작은 픽셀 그림(N64)은 png, 큰 사진 텍스처만 jpg
        fname = "%s_t%02d.%s" % (name, i, "png" if lossless else "jpg")
        if lossless:
            im.save(os.path.join(out, fname), optimize=True)
        else:
            im.convert("RGB").save(os.path.join(out, fname), quality=90)
        names.append((fname, clamp))
    with open(os.path.join(out, name + ".cmesh"), "wb") as f:
        f.write(b"CSM3" + struct.pack("<I", len(names)))
        for fname, clamp in names:
            b = fname.encode("ascii")
            f.write(struct.pack("<II", int(clamp), len(b)) + b)
        f.write(struct.pack("<I", len(subs)))
        vt = np.dtype([("p", "<f4", 3), ("n", "i1", 4), ("c", "u1", 4), ("uv", "<f4", 2)])
        nv_total = 0
        for (ti, flags), d in sorted(subs.items()):
            a = np.array(d, dtype=np.float64)
            q = np.zeros(len(a), vt)
            q["p"] = a[:, 0:3]
            q["n"][:, :3] = np.clip(np.round(a[:, 3:6] * 127), -127, 127)
            q["c"][:, :3] = np.clip(np.round(a[:, 6:9] * 255), 0, 255)
            q["c"][:, 3] = 255
            q["uv"] = a[:, 9:11]
            uniq, idx = np.unique(q, return_inverse=True)          # 같은 정점은 한 번만 (인덱스로)
            nv_total += len(uniq)
            f.write(struct.pack("<iIII", ti, flags, len(uniq), len(idx)) + uniq.tobytes() + idx.astype("<u4").tobytes())
    return len(subs), nv_total, len(names), len(decals)


def tri_cells_xz(a, b, c):
    """삼각형이 덮는 xz 칸 가운데와 그 점의 높이"""
    lo, hi = np.minimum(np.minimum(a, b), c), np.maximum(np.maximum(a, b), c)
    e1, e2 = b - a, c - a
    den = e1[0] * e2[2] - e2[0] * e1[2]
    if abs(den) < 1e-12:
        return
    for ix in range(int(math.floor(lo[0] / CELL)), int(math.floor(hi[0] / CELL)) + 1):
        px = (ix + 0.5) * CELL
        for iz in range(int(math.floor(lo[2] / CELL)), int(math.floor(hi[2] / CELL)) + 1):
            pz = (iz + 0.5) * CELL
            u = ((px - a[0]) * e2[2] - e2[0] * (pz - a[2])) / den
            v = (e1[0] * (pz - a[2]) - (px - a[0]) * e1[2]) / den
            if u >= -0.03 and v >= -0.03 and u + v <= 1.06:
                yield ix, iz, a[1] + u * e1[1] + v * e2[1]


def merge2d(cells):
    """{(ix, iz)} → 직사각형 [(ix, iz, w, d)]"""
    left = set(cells)
    out = []
    for (ix, iz) in sorted(cells):
        if (ix, iz) not in left:
            continue
        w = 1
        while (ix + w, iz) in left:
            w += 1
        d = 1
        while all((ix + k, iz + d) in left for k in range(w)):
            d += 1
        for a in range(w):
            for b in range(d):
                left.discard((ix + a, iz + b))
        out.append((ix, iz, w, d))
    return out


def bake_collision(out, name, V, faces, no_collide, trees):
    floors = defaultdict(set)      # 높이 칸 → {(ix, iz)}
    walls = set()                  # (ix, iy, iz)
    tree_pts = []
    for g, m, cs in faces:
        if trees and g.endswith(trees):
            tree_pts += [V[c[0]] for c in cs]
        if any(t in g or t in (m or "") for t in no_collide):
            continue
        a, b, c = (V[k[0]] for k in cs)
        n = np.cross(b - a, c - a)
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        ny = n[1] / ln
        if ny > WALKABLE:
            for ix, iz, h in tri_cells_xz(a, b, c):
                floors[int(round(h / HQ))].add((ix, iz))
        elif ny > -WALKABLE:
            # 가파른 면: 칸 크기의 절반 간격으로 점을 찍어 정육면체 칸 표시
            la, lb = np.linalg.norm(b - a), np.linalg.norm(c - a)
            na, nb = max(1, int(la / (CELL * 0.5)) + 1), max(1, int(lb / (CELL * 0.5)) + 1)
            for i in range(na + 1):
                for j in range(nb + 1):
                    u, v = i / na, j / nb
                    if u + v > 1.0001:
                        break
                    p = a + (b - a) * u + (c - a) * v
                    walls.add((int(math.floor(p[0] / CELL)), int(math.floor(p[1] / CELL)), int(math.floor(p[2] / CELL))))
    boxes = []
    for hq, cells in floors.items():
        top = hq * HQ
        for ix, iz, w, d in merge2d(cells):
            boxes.append([(ix + w / 2) * CELL, top - FLOOR_T / 2, (iz + d / 2) * CELL, w * CELL, FLOOR_T, d * CELL])
    cols = defaultdict(list)
    for ix, iy, iz in walls:
        cols[(ix, iz)].append(iy)
    spans = defaultdict(set)
    for (ix, iz), ys in cols.items():
        ys.sort()
        s = ys[0]
        for k in range(1, len(ys) + 1):
            if k == len(ys) or ys[k] != ys[k - 1] + 1:
                spans[(s, ys[k - 1])].add((ix, iz))
                if k < len(ys):
                    s = ys[k]
    for (y0, y1), cells in spans.items():
        for ix, iz, w, d in merge2d(cells):
            boxes.append([(ix + w / 2) * CELL, (y0 + y1 + 1) / 2 * CELL, (iz + d / 2) * CELL, w * CELL, (y1 - y0 + 1) * CELL, d * CELL])
    groups = defaultdict(list)     # 나무 줄기: 6m 칸으로 묶은 꼭짓점 무리마다 굵기 1m 기둥
    for p in tree_pts:
        groups[(int(p[0] // 6), int(p[2] // 6))].append(p)
    for pts in groups.values():
        pts = np.array(pts)
        c = pts.mean(0)
        y0, y1 = pts[:, 1].min(), pts[:, 1].max()
        boxes.append([c[0], (y0 + y1) / 2, c[2], 1.0, y1 - y0, 1.0])
    with open(os.path.join(out, name + "_col.bin"), "wb") as f:
        f.write(b"CCOL" + struct.pack("<I", len(boxes)) + np.array(boxes, "<f4").tobytes())
    return len(boxes)


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
out = os.path.join(ROOMS, "%02d" % a.room)
os.makedirs(out, exist_ok=True)
for old in os.listdir(out):     # 예전 결과 (텍스처 수가 바뀌었을 수 있음)
    if old.endswith((".cmesh", "_col.bin")) or (old.endswith((".png", ".jpg")) and "_t" in old):
        os.remove(os.path.join(out, old))
for A in PRESETS[a.room]:
    CELL, HQ = A["cell"], A["hq"]
    path = os.path.join(out, "raw", A["obj"])
    V, C, T, N, faces, mtl = load_obj(path)
    if "crop" in A:
        lo, hi = np.array(A["crop"][0]), np.array(A["crop"][1])
        cen = np.array([V[[c[0] for c in cs]].mean(0) for g, m, cs in faces])
        keep = np.all((cen >= lo) & (cen <= hi), axis=1)
        faces = [f for f, k in zip(faces, keep) if k]
    doors = open_doors(V, faces) if A["doors"] else 0
    V = V + np.array(A["off"])
    parts, nv, nt, nd = bake_mesh(out, A["name"], os.path.dirname(path), V, C, T, N, faces, mtl, A["tex_max"])
    nb = bake_collision(out, A["name"], V, faces, A["no_collide"], A["trees"])
    used = np.array(sorted({c[0] for g, m, cs in faces for c in cs}))
    print("bake_level room %d %s: tris %d parts %d verts %d tex %d decals %d doors %d boxes %d bounds %s ~ %s" %
          (a.room, A["name"], len(faces), parts, nv, nt, nd, doors, nb, np.round(V[used].min(0), 1), np.round(V[used].max(0), 1)))
total = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out) if os.path.isfile(os.path.join(out, f)))
print("bake_level OK %.1f MB" % (total / 1e6))
