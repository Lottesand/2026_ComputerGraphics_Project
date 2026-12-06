"""구운 모델(.mesh)을 높이(y)로 여러 토막으로 자른다. 삼각형은 무게중심 y 로 토막을 정한다.
좌표는 그대로 둬서 같은 행렬로 그리면 원래 모양으로 맞물린다. 텍스처는 토막 이름으로 복사한다 (git 은 같은 내용을 한 번만 저장).
예: python tools/split_mesh_y.py Cube/Cube/assets/boss pillar --cuts -0.15 0.2 --names pillar_bot pillar_mid pillar_top
"""
import argparse, shutil, struct
from pathlib import Path
import numpy as np

ap = argparse.ArgumentParser()
ap.add_argument("dir")
ap.add_argument("name")
ap.add_argument("--cuts", type=float, nargs="+", required=True)
ap.add_argument("--names", nargs="+", required=True)
a = ap.parse_args()
assert len(a.names) == len(a.cuts) + 1, "토막 이름 수 = 자르는 높이 수 + 1"
d = Path(a.dir)
f = (d / (a.name + ".mesh")).read_bytes()
assert f[:4] == b"CUBM"
nv, ni = struct.unpack("<II", f[4:12])
v = np.frombuffer(f, np.float32, nv * 8, 12).reshape(nv, 8)
idx = np.frombuffer(f, np.uint32, ni, 12 + nv * 32).reshape(-1, 3)
cy = v[idx, 1].mean(axis=1)
band = np.searchsorted(np.array(sorted(a.cuts)), cy)
for k, nm in enumerate(a.names):
    tri = idx[band == k]
    used = np.unique(tri)
    remap = np.zeros(nv, np.uint32)
    remap[used] = np.arange(len(used), dtype=np.uint32)
    vs, ts = v[used], remap[tri].ravel()
    (d / (nm + ".mesh")).write_bytes(b"CUBM" + struct.pack("<II", len(vs), len(ts)) + vs.tobytes() + ts.tobytes())
    for suf in ("_color.jpg", "_orm.jpg", "_normal.png"):
        shutil.copyfile(d / (a.name + suf), d / (nm + suf))
    print(f"{nm}: tris {len(tri)} y {vs[:,1].min():.2f}..{vs[:,1].max():.2f}")
