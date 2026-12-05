"""GLB → 게임용 모델 파일 (model.cpp 가 읽는다). GLB 와 같은 폴더에 만든다.
  <이름>.mesh        'CUBM', 정점 수(u32), 인덱스 수(u32), 정점(위치3 법선3 UV2, float32), 인덱스(u32)
  <이름>_color.jpg   색        <이름>_orm.jpg  G 거칠기, B 금속        <이름>_normal.png  노멀(OpenGL 방식)
옵션:
  --name 이름        기본은 GLB 파일 이름
  --tex 크기         텍스처 한 변 (기본 1024)
  --size X Y Z       모델을 이 크기 상자에 맞춰 늘이고 줄인다 (가장 긴 축 기준, 비율 유지). 생략하면 그대로
  --ground           바닥(최소 y)을 0 에 맞춘다. 생략하면 중심을 원점에
예: python tools/bake_model.py Cube/Cube/assets/rooms/07/raw/pillar.glb --name pillar --size 2 6 2 --ground
    (결과를 raw 가 아닌 상위 폴더에 두려면 --out 폴더)
노드 변환(이동·회전·크기)과 여러 메쉬·프리미티브를 하나로 합친다. 텍스처는 첫 재질 것을 쓴다.
"""
import argparse, io, json, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("glb")
ap.add_argument("--name")
ap.add_argument("--out")
ap.add_argument("--tex", type=int, default=1024)
ap.add_argument("--size", type=float, nargs=3)
ap.add_argument("--ground", action="store_true")
ap.add_argument("--pad", type=int, default=0, help="UV 조각 밖 빈 칸을 조각 가장자리 색으로 N 픽셀 채움 (밉맵 이음매 줄 방지)")
a = ap.parse_args()
src = Path(a.glb)
name = a.name or src.stem
out = Path(a.out) if a.out else src.parent
if not name.isascii() or not str(out.resolve()).isascii():
    sys.exit("이름과 경로는 영문/숫자만 (게임의 이미지 로더가 ASCII 경로만 받는다)")
out.mkdir(parents=True, exist_ok=True)

f = src.read_bytes()
if f[:4] != b"glTF":
    sys.exit("GLB 가 아님")
jl = struct.unpack("<I", f[12:16])[0]
g = json.loads(f[20:20 + jl])
b = f[20 + jl + 8:]

def view(i):
    v = g["bufferViews"][i]
    o = v.get("byteOffset", 0)
    return b[o:o + v["byteLength"]], v.get("byteStride")

def acc(i):
    ac = g["accessors"][i]
    n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[ac["type"]]
    t = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[ac["componentType"]]
    data, stride = view(ac["bufferView"])
    item = np.dtype(t).itemsize * n
    arr = np.frombuffer(data, np.uint8, offset=ac.get("byteOffset", 0))
    step = stride or item
    rows = np.lib.stride_tricks.as_strided(arr, (ac["count"], item), (step, 1))
    return np.ascontiguousarray(rows).view(t).reshape(ac["count"], n).astype(np.float64 if t == "<f4" else np.int64)

def node_matrix(nd):
    if "matrix" in nd:
        return np.array(nd["matrix"], float).reshape(4, 4).T
    T = np.eye(4); T[:3, 3] = nd.get("translation", [0, 0, 0])
    x, y, z, w = nd.get("rotation", [0, 0, 0, 1])
    R = np.eye(4); R[:3, :3] = [[1 - 2*(y*y + z*z), 2*(x*y - z*w), 2*(x*z + y*w)],
                                [2*(x*y + z*w), 1 - 2*(x*x + z*z), 2*(y*z - x*w)],
                                [2*(x*z - y*w), 2*(y*z + x*w), 1 - 2*(x*x + y*y)]]
    S = np.diag(list(nd.get("scale", [1, 1, 1])) + [1])
    return T @ R @ S

P, N, U, I, mat = [], [], [], [], None
def walk(ni, M):
    global mat
    nd = g["nodes"][ni]
    M = M @ node_matrix(nd)
    if "mesh" in nd:
        for p in g["meshes"][nd["mesh"]]["primitives"]:
            if p.get("mode", 4) != 4:
                continue
            at = p["attributes"]
            pos = acc(at["POSITION"])
            nor = acc(at["NORMAL"]) if "NORMAL" in at else np.zeros_like(pos)
            uv = acc(at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((len(pos), 2))
            idx = acc(p["indices"]).ravel() if "indices" in p else np.arange(len(pos))
            pos = (np.c_[pos, np.ones(len(pos))] @ M.T)[:, :3]
            nm = np.linalg.inv(M[:3, :3]).T
            nor = nor @ nm.T
            nor /= np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-9)
            I.append(idx + sum(len(q) for q in P)); P.append(pos); N.append(nor); U.append(uv)
            if mat is None and "material" in p:
                mat = g["materials"][p["material"]]
    for c in nd.get("children", []):
        walk(c, M)

for r in g["scenes"][g.get("scene", 0)]["nodes"]:
    walk(r, np.eye(4))
if not P:
    sys.exit("삼각형 메쉬 없음")
pos, nor, uv, idx = np.vstack(P), np.vstack(N), np.vstack(U), np.concatenate(I)
# 길이 0 인 법선(일부 AI 모델)은 셰이더에서 NaN → 검은 사각형. 둘레 삼각형 면 법선의 합으로 채운다
bad = np.linalg.norm(nor, axis=1) < 1e-6
if bad.any():
    t = idx.reshape(-1, 3)
    fn = np.cross(pos[t[:, 1]] - pos[t[:, 0]], pos[t[:, 2]] - pos[t[:, 0]])
    acc_n = np.zeros_like(pos)
    for k in range(3):
        np.add.at(acc_n, t[:, k], fn)
    L = np.linalg.norm(acc_n, axis=1, keepdims=True)
    fix = np.where(L > 1e-12, acc_n / np.maximum(L, 1e-12), [0.0, 1.0, 0.0])
    nor[bad] = fix[bad]
    print(f"bake_model: 법선 {bad.sum()}개 다시 계산")

lo, hi = pos.min(0), pos.max(0)
center = (lo + hi) / 2
if a.ground:
    center[1] = lo[1]
pos = pos - center
if a.size:
    k = min(np.array(a.size) / np.maximum(hi - lo, 1e-9))
    pos *= k
verts = np.hstack([pos, nor, uv]).astype("<f4")
idx = idx.astype("<u4")
assert idx.max() < len(verts) and np.isfinite(verts).all()
(out / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(verts), idx.size) + verts.tobytes() + idx.tobytes())

def image(texinfo, default):
    if texinfo is None:
        return Image.new("RGB", (4, 4), default)
    data, _ = view(g["images"][g["textures"][texinfo["index"]]["source"]]["bufferView"])
    return Image.open(io.BytesIO(data)).convert("RGB")
pbr = (mat or {}).get("pbrMetallicRoughness", {})
base = image(pbr.get("baseColorTexture"), tuple(int(c * 255) for c in pbr.get("baseColorFactor", [1, 1, 1])[:3]))
orm = image(pbr.get("metallicRoughnessTexture"), (255, int(255 * pbr.get("roughnessFactor", 1.0)), int(255 * pbr.get("metallicFactor", 0.0))))
nrm = image((mat or {}).get("normalTexture"), (128, 128, 255))
def pad(im):
    # UV 삼각형이 덮는 곳만 남기고(가장자리 1px 깎음), 바깥 빈 칸을 이웃 평균으로 번갈아 채운다
    from PIL import ImageDraw, ImageFilter
    mask = Image.new("L", im.size, 0)
    d = ImageDraw.Draw(mask)
    w, h = im.size
    for tri in idx.reshape(-1, 3):
        d.polygon([(uv[k, 0] * w, uv[k, 1] * h) for k in tri], fill=255)
    m = np.asarray(mask.filter(ImageFilter.MinFilter(3))) > 0
    c = np.asarray(im).astype(np.float32) * m[..., None]
    for _ in range(a.pad):
        sh = [(np.roll(c, s, ax), np.roll(m, s, ax)) for s in (1, -1) for ax in (0, 1)]
        cnt = sum(mm for _, mm in sh).astype(np.float32)
        acc = sum(cc * mm[..., None] for cc, mm in sh)
        grow = ~m & (cnt > 0)
        c[grow] = acc[grow] / cnt[grow][:, None]
        m = m | grow
    return Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))
for suffix, im in (("_color.jpg", base), ("_orm.jpg", orm), ("_normal.png", nrm)):
    im = im.resize((a.tex, a.tex), Image.LANCZOS) if im.size[0] > 8 else im.resize((4, 4))
    if a.pad and im.size[0] > 8:
        im = pad(im)
    im.save(out / f"{name}{suffix}", **({"quality": 90} if suffix.endswith("jpg") else {"optimize": True}))
size = pos.max(0) - pos.min(0)
print(f"bake_model OK {name} verts {len(verts)} tris {idx.size // 3} size {size[0]:.2f} x {size[1]:.2f} x {size[2]:.2f} tex {a.tex} -> {out}")
