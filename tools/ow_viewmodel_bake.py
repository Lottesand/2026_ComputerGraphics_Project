"""오버워치 1인칭 GLB (tools/ow_anim_to_glb.py 결과) → 한 자세로 굳힌 1인칭 손·무기 모델 (model.cpp 가 읽는 .mesh + 텍스처 3장).
엔진에 뼈대 애니메이션이 없어서, 클립 하나의 한 순간으로 뼈를 세우고 정점을 스키닝해 굳힌다. 흔들림·반동·재장전은 코드가 붙인다.

python -E tools/ow_viewmodel_bake.py <1p.glb> --list
    클립마다 길이, 카메라 기준 양손 총구 위치(시작), 움직인 거리를 출력 (이름이 GUID 라 대기 자세 고르기용)
python -E tools/ow_viewmodel_bake.py - --model <소품.obj> --out <폴더> --name <접두어>
    자세 없는 OBJ (ow_hero_export 의 models/<GUID>.obj, 예: 펄스 폭탄) → <name>_body (+ _body_glow)
python -E tools/ow_viewmodel_bake.py <1p.glb> --clip <GUID> --time <초> --obj <원본 1인칭 .obj> --out <폴더> --name <접두어>

좌표: 애니메이션의 Camera 뼈 기준 (게임 1인칭과 같이 -Z 앞, +Y 위, +X 오른쪽, 미터). drawHand 의 invView 에 바로 곱한다.
나누기: 화면 왼쪽(x<0) l / 오른쪽 r, 재질마다 따로 → <name>_<l|r>_<부위>. 부위 이름은 MATS 로 정한다.
발광: 원본 _e 텍스처가 밝은 삼각형은 같은 재질의 <부위>_glow 로 떼어 낸다 (코드가 발광 재질로 그린다. 셰이더에 발광 텍스처 칸이 없어서).
텍스처: GLB 에 든 색 그림과 가장 닮은 원본 재질(--obj 가 쓰는 .mtl 재질 중)을 찾아 그 알베도·_n 노멀(OpenGL)·_e 발광을 쓴다. 원본 _pbr 은 채널 뜻을 몰라 쓰지 않고
       ORM 은 상수(거칠기 ROUGH, 금속 METAL). 알베도 알파도 버린다 (불투명). 쓰는 UV 범위만 잘라 TEX 크기로 줄인다.
"""
import argparse, io, json, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

# GLB 재질 → 부위 이름 (--list 가 GLB 재질 이름을 보여 준다. 원본 재질 짝은 굽기 출력에)
MATS = {"000000007E12": "arm", "000000007FEA": "gun", "000000007FED": "lens", "000000007FEB": "trim"}
TEX = 1024          # 텍스처 한 변 최대 (잘라 낸 크기가 더 작으면 그 크기)
NORMAL_TEX = 512    # 노멀은 PNG 라 무겁다
ROUGH, METAL = 0.55, 0.0
GLOW_MIN = 0.35     # _e 밝기(0~1)가 이보다 큰 삼각형 = 발광
# 발광을 떼어 낼 부위. 팔(몸통과 같은 아틀라스)의 _e 는 알베도가 갈색인 곳(옷감)을 덮어 실제 불빛이 아니라서 뺀다.
# 총의 _e 아래 알베도는 청록 (불빛 띠)
GLOW_PARTS = {"gun", "trim", "body"}     # body = --model 로 굽는 소품 (폭탄)


def load_glb(path):
    f = Path(path).read_bytes()
    jl = struct.unpack("<I", f[12:16])[0]
    g = json.loads(f[20:20 + jl])
    return g, f[20 + jl + 8:]


class Glb:
    def __init__(self, path):
        self.g, self.b = load_glb(path)
        self.parent = {}
        for i, n in enumerate(self.g["nodes"]):
            for c in n.get("children", []):
                self.parent[c] = i
        self.names = {n.get("name"): i for i, n in enumerate(self.g["nodes"])}

    def view(self, i):
        v = self.g["bufferViews"][i]
        o = v.get("byteOffset", 0)
        return self.b[o:o + v["byteLength"]], v.get("byteStride")

    def acc(self, i):
        ac = self.g["accessors"][i]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[ac["type"]]
        t = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[ac["componentType"]]
        data, stride = self.view(ac["bufferView"])
        item = np.dtype(t).itemsize * n
        arr = np.frombuffer(data, np.uint8, offset=ac.get("byteOffset", 0))
        rows = np.lib.stride_tricks.as_strided(arr, (ac["count"], item), (stride or item, 1))
        out = np.ascontiguousarray(rows).view(t).reshape(ac["count"], n)
        if ac.get("normalized") and t != "<f4":
            out = out / float(np.iinfo(np.dtype(t)).max)
        return out.astype(np.float64)

    def image(self, tex_index):
        src = self.g["textures"][tex_index]["source"]
        data, _ = self.view(self.g["images"][src]["bufferView"])
        return Image.open(io.BytesIO(data))

    def pose(self, anim=None, t=0.0):
        """노드마다 로컬 TRS (애니메이션 적용) → 월드 행렬"""
        trs = {i: [np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float),
                   np.array(n.get("scale", [1, 1, 1]), float)] for i, n in enumerate(self.g["nodes"])}
        if anim is not None:
            for ch in anim["channels"]:
                s = anim["samplers"][ch["sampler"]]
                key = self.acc(s["input"]).ravel(); val = self.acc(s["output"])
                k = int(np.clip(np.searchsorted(key, t, side="right") - 1, 0, len(key) - 1))
                if s.get("interpolation") == "LINEAR" and k + 1 < len(key) and key[k + 1] > key[k]:
                    u = np.clip((t - key[k]) / (key[k + 1] - key[k]), 0, 1)
                    a, b = val[k], val[k + 1]
                    if ch["target"]["path"] == "rotation":
                        if a @ b < 0: b = -b
                        v = a * (1 - u) + b * u; v /= np.linalg.norm(v)
                    else:
                        v = a * (1 - u) + b * u
                else:
                    v = val[k]
                trs[ch["target"]["node"]][{"translation": 0, "rotation": 1, "scale": 2}[ch["target"]["path"]]] = v
        world = {}

        def W(i):
            if i in world: return world[i]
            T, q, S = trs[i]
            x, y, z, w = q
            M = np.eye(4)
            M[:3, :3] = np.array([[1 - 2*(y*y + z*z), 2*(x*y - z*w), 2*(x*z + y*w)],
                                  [2*(x*y + z*w), 1 - 2*(x*x + z*z), 2*(y*z - x*w)],
                                  [2*(x*z - y*w), 2*(y*z + x*w), 1 - 2*(x*x + y*y)]]) * S
            M[:3, 3] = T
            world[i] = W(self.parent[i]) @ M if i in self.parent else M
            return world[i]
        for i in range(len(self.g["nodes"])):
            W(i)
        return world

    def camera(self, world):
        """Camera 뼈 → 게임 시점 (앞 -Z). 원본 카메라는 +Z 를 본다 (자식 bone_007E 가 +Z 0.4)"""
        flip = np.diag([-1.0, 1.0, -1.0, 1.0])
        return flip @ np.linalg.inv(world[self.names["Camera"]])


def clip_list(G):
    hp = [i for i, n in enumerate(G.g["nodes"]) if n.get("name", "").startswith("hardpoint_0006")]   # 총구 끝
    for a in G.g["animations"]:
        dur = max(G.g["accessors"][s["input"]]["max"][0] for s in a["samplers"])
        pts = []
        for t in np.linspace(0, dur, 9):
            w = G.pose(a, t); C = G.camera(w)
            pts.append([(C @ w[h])[:3, 3] for h in hp])
        pts = np.array(pts)            # 시간, 총, xyz
        move = np.linalg.norm(np.diff(pts, axis=0), axis=2).sum(0)
        print("%s dur %.3f  guns@0 %s  moved %s" % (a["name"], dur, " ".join("(%.2f %.2f %.2f)" % tuple(p) for p in pts[0]),
                                                      " ".join("%.2f" % m for m in move)))
    print("materials:")
    for m in G.g["materials"]:
        print("  ", m["name"], "->", MATS.get(m["name"], "?"))


def skin_meshes(G, world):
    out = []      # (재질 이름, 위치, 법선, uv, 인덱스)
    for ni, n in enumerate(G.g["nodes"]):
        if "mesh" not in n:
            continue
        sk = G.g["skins"][n["skin"]] if "skin" in n else None
        for p in G.g["meshes"][n["mesh"]]["primitives"]:
            at = p["attributes"]
            pos = G.acc(at["POSITION"]); nor = G.acc(at["NORMAL"]); uv = G.acc(at["TEXCOORD_0"])
            idx = G.acc(p["indices"]).astype(np.int64).reshape(-1, 3)
            if sk:
                ibm = G.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
                J = np.array([world[j] @ ibm[k] for k, j in enumerate(sk["joints"])])
                jw = G.acc(at["JOINTS_0"]).astype(int); ww = G.acc(at["WEIGHTS_0"])
                ww /= np.maximum(ww.sum(1, keepdims=True), 1e-9)
                M = np.einsum("vk,vkij->vij", ww, J[jw])
            else:
                M = np.repeat(world[ni][None], len(pos), 0)
            P = np.einsum("vij,vj->vi", M[:, :3, :3], pos) + M[:, :3, 3]
            Nn = np.einsum("vij,vj->vi", np.linalg.inv(M[:, :3, :3]).transpose(0, 2, 1), nor)
            Nn /= np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)
            out.append((G.g["materials"][p["material"]]["name"], P, Nn, uv, idx))
    return out


def read_mtl(obj):
    """OBJ 가 쓰는 재질만 → {재질: {Kd, norm, Ke}} (ow_hero_export 의 .mtl, 텍스처 경로는 .mtl 폴더 기준)"""
    obj = Path(obj)
    used = {l.split()[1] for l in obj.read_text().splitlines() if l.startswith("usemtl ")}
    lib = next(l.split()[1] for l in obj.read_text().splitlines() if l.startswith("mtllib "))
    mats, cur = {}, None
    mtl = (obj.parent / lib).resolve()
    for l in mtl.read_text().splitlines():
        k = l.split()
        if not k:
            continue
        if k[0] == "newmtl":
            cur = mats.setdefault(k[1], {})
        elif k[0] in ("map_Kd", "norm", "map_Ke"):
            cur[k[0]] = mtl.parent / k[-1]
    return {n: m for n, m in mats.items() if n in used and "map_Kd" in m}


def find_source(G, mname, mats):
    """GLB 재질의 색 그림과 가장 닮은 원본 재질 → (알베도, 노멀, 발광) 경로"""
    m = next(x for x in G.g["materials"] if x["name"] == mname)
    ref = np.asarray(G.image(m["pbrMetallicRoughness"]["baseColorTexture"]["index"]).convert("RGB").resize((32, 32)), float)
    best = None
    for n, t in sorted(mats.items()):
        d = np.abs(np.asarray(Image.open(t["map_Kd"]).convert("RGB").resize((32, 32)), float) - ref).mean()
        if best is None or d < best[0]:
            best = (d, n)
    d, n = best
    t = mats[n]
    nrm, emit = t.get("norm"), t.get("map_Ke")
    print("  %s -> %s %s (차이 %.1f) 노멀 %s 발광 %s" % (mname, n, t["map_Kd"].name, d, nrm and nrm.name, emit and emit.name))
    return t["map_Kd"], nrm, emit


def write_part(out, name, P, N, UV, I, albedo, normal):
    # 쓰는 UV 범위만 잘라 낸다 (반복 UV 면 0~1 전체)
    lo, hi = UV[I.ravel()].min(0), UV[I.ravel()].max(0)
    if lo.min() < -0.001 or hi.max() > 1.001:
        lo, hi = np.zeros(2), np.ones(2)
    W, H = albedo.size
    x0, y0 = int(np.floor(lo[0] * W)) - 4, int(np.floor(lo[1] * H)) - 4
    x1, y1 = int(np.ceil(hi[0] * W)) + 4, int(np.ceil(hi[1] * H)) + 4
    x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, W), min(y1, H)
    box = (x0, y0, x1, y1)
    uv = (UV - [x0 / W, y0 / H]) / [(x1 - x0) / W, (y1 - y0) / H]
    used = np.unique(I.ravel()); remap = np.full(len(P), -1); remap[used] = np.arange(len(used))
    verts = np.hstack([P[used], N[used], uv[used]]).astype("<f4")
    idx = remap[I].astype("<u4").ravel()
    (out / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(verts), idx.size) + verts.tobytes() + idx.tobytes())

    def fit(im, cap):
        im = im.crop(box)
        k = min(1.0, cap / max(im.size))
        return im.resize((max(4, round(im.width * k)), max(4, round(im.height * k))), Image.LANCZOS)
    fit(albedo.convert("RGB"), TEX).save(out / f"{name}_color.jpg", quality=88)
    Image.new("RGB", (4, 4), (255, int(255 * ROUGH), int(255 * METAL))).save(out / f"{name}_orm.jpg", quality=95)
    (fit(normal.convert("RGB"), NORMAL_TEX) if normal else Image.new("RGB", (4, 4), (128, 128, 255))).save(out / f"{name}_normal.png", optimize=True)
    lo3, hi3 = P[used].min(0), P[used].max(0)
    print("  %-22s verts %5d tris %5d  box (%.3f %.3f %.3f)-(%.3f %.3f %.3f)  tex %dx%d" %
          (name, len(verts), idx.size // 3, *lo3, *hi3, x1 - x0, y1 - y0))


def split_parts(out, prefix, part, P, N, UV, I, alb, nrm, emit, sides):
    """한 재질을 (좌/우) x (보통/발광) 으로 나눠 굽는다 → <prefix>[l_|r_]<part>[_glow]"""
    albedo = Image.open(alb); normal = Image.open(nrm) if nrm else None
    glow = np.zeros(len(I), bool)
    if emit and part in GLOW_PARTS:
        e = np.asarray(Image.open(emit).convert("L"), float) / 255.0
        h, w = e.shape
        # 삼각형 꼭짓점 셋과 가운데에서 발광 밝기 (가장 밝은 값)
        samples = [UV[I[:, k]] for k in range(3)] + [UV[I].mean(1)]
        val = np.max([e[np.clip((s[:, 1] % 1.0) * h, 0, h - 1).astype(int), np.clip((s[:, 0] % 1.0) * w, 0, w - 1).astype(int)]
                      for s in samples], axis=0)
        glow = val > GLOW_MIN
    side = np.where(P[I].mean(1)[:, 0] < 0, "l_", "r_") if sides else np.full(len(I), "")
    for sd in (("l_", "r_") if sides else ("",)):
        for gl in (False, True):
            sel = (side == sd) & (glow == gl)
            if sel.any():
                write_part(out, f"{prefix}{sd}{part}{'_glow' if gl else ''}", P, N, UV, I[sel], albedo, normal)
    if glow.any():
        A = np.asarray(albedo.convert("RGB").resize((256, 256)), float)
        c = UV[I[glow]].mean(1)
        col = A[np.clip((c[:, 1] % 1) * 256, 0, 255).astype(int), np.clip((c[:, 0] % 1) * 256, 0, 255).astype(int)].mean(0)
        print("  %s 발광 삼각형 %d / %d, 그 자리 알베도 평균 RGB (%d %d %d), 발광 쪽 법선 평균 %s" %
              (part, glow.sum(), len(glow), *col, np.round(N[I[glow]].mean((0, 1)), 2)))


def read_obj(path):
    """OBJ → 재질마다 (위치, 법선, uv, 인덱스). OBJ v 는 아래→위라 glTF 방향(1-v)으로 뒤집는다 (model.cpp)"""
    V, T, Nn, F, cur = [], [], [], {}, None
    for l in Path(path).read_text().splitlines():
        if l.startswith("v "): V.append([float(x) for x in l.split()[1:4]])
        elif l.startswith("vt "): T.append([float(x) for x in l.split()[1:3]])
        elif l.startswith("vn "): Nn.append([float(x) for x in l.split()[1:4]])
        elif l.startswith("usemtl "): cur = F.setdefault(l.split()[1], [])
        elif l.startswith("f "): cur.append([[int(i) - 1 for i in c.split("/")] for c in l.split()[1:4]])
    V, T, Nn = np.array(V), np.array(T), np.array(Nn)
    T[:, 1] = 1.0 - T[:, 1]
    out = {}
    for m, f in F.items():
        f = np.array(f).reshape(-1, 3)          # 꼭짓점마다 (v, vt, vn): 풀어서 담는다
        out[m] = (V[f[:, 0]], Nn[f[:, 2]], T[f[:, 1]], np.arange(len(f)).reshape(-1, 3))
    return out


def bake_obj(a):
    """자세가 없는 OBJ (펄스 폭탄 같은 소품) → 재질마다 <name>_<부위> (+ _glow). 상자 가운데가 원점"""
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    for f in out.glob(a.name + "_*"):
        f.unlink()
    mats = read_mtl(a.model)
    parts = read_obj(a.model)
    allP = np.vstack([p[0] for p in parts.values()])
    c = (allP.min(0) + allP.max(0)) / 2
    for i, (m, (P, N, UV, I)) in enumerate(parts.items()):
        t = mats[m]
        part = "body" if i == 0 else "body%d" % i
        print("  %s -> %s 노멀 %s 발광 %s" % (m, t["map_Kd"].name, t.get("norm") and t["norm"].name, t.get("map_Ke") and t["map_Ke"].name))
        split_parts(out, f"{a.name}_", part, P - c, N, UV, I, t["map_Kd"], t.get("norm"), t.get("map_Ke"), sides=False)
    total = sum(f.stat().st_size for f in out.glob(a.name + "_*"))
    print("ow_viewmodel_bake OK %s model %s -> %s (%.2f MB)" % (a.name, Path(a.model).name, out, total / 1e6))


def bake(G, a):
    anim = next((x for x in G.g["animations"] if x["name"] == a.clip), None)
    if anim is None:
        sys.exit("클립 없음: " + a.clip)
    world = G.pose(anim, a.time)
    C = G.camera(world)
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    mats = read_mtl(a.obj)
    for f in list(out.glob(a.name + "_l_*")) + list(out.glob(a.name + "_r_*")):
        f.unlink()
    groups = {}
    for mname, P, N, UV, I in skin_meshes(G, world):
        P = P @ C[:3, :3].T + C[:3, 3]; N = N @ C[:3, :3].T
        g = groups.setdefault(mname, [[], [], [], [], 0])
        g[0].append(P); g[1].append(N); g[2].append(UV); g[3].append(I + g[4]); g[4] += len(P)
    for mname, (Ps, Ns, Us, Is, _) in groups.items():
        part = MATS.get(mname)
        if part is None:
            print("  재질 %s 는 MATS 에 없어 건너뜀" % mname); continue
        P, N, UV, I = np.vstack(Ps), np.vstack(Ns), np.vstack(Us), np.vstack(Is)
        alb, nrm, emit = find_source(G, mname, mats)
        split_parts(out, f"{a.name}_", part, P, N, UV, I, alb, nrm, emit, sides=True)
    # 코드에 넣을 기준점 (카메라 기준, 게임 좌표): 총구 끝(hardpoint_0006), 손목, 무기 뿌리
    for label, prefix in (("muzzle", "hardpoint_0006"), ("wrist", "Wrist_"), ("weapon", "Weapon_")):
        for i, n in enumerate(G.g["nodes"]):
            if n.get("name", "").startswith(prefix):
                p = (C @ world[i])[:3, 3]
                print("  pivot %-6s %s (%.4f, %.4f, %.4f)" % (label, "l" if p[0] < 0 else "r", *p))
    total = sum(f.stat().st_size for f in out.glob(a.name + "_*"))
    print("ow_viewmodel_bake OK %s clip %s t %.3f -> %s (%.2f MB)" % (a.name, a.clip, a.time, out, total / 1e6))


ap = argparse.ArgumentParser()
ap.add_argument("glb")
ap.add_argument("--list", action="store_true")
ap.add_argument("--clip"); ap.add_argument("--time", type=float, default=0.0)
ap.add_argument("--obj"); ap.add_argument("--out"); ap.add_argument("--name", default="vm")
ap.add_argument("--model", help="GLB 대신 자세 없는 OBJ 하나를 굽는다 (glb 자리에는 - )")
a = ap.parse_args()
if a.model:
    bake_obj(a); sys.exit(0)
G = Glb(a.glb)
if a.list:
    clip_list(G)
else:
    if not (a.clip and a.obj and a.out):
        sys.exit("--clip --obj --out 가 필요")
    bake(G, a)
