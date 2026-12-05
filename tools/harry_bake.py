"""능력 10 해리 포터: Meshy GLB(tools/harry_meshy_gen.py) → 1인칭에서 쓰기 좋은 자세로 구운 .mesh (ability_10.cpp 가 읽는다).

실행: python tools/harry_bake.py      결과 Cube/Cube/assets/characters/harry/
  wand.mesh   손잡이 끝이 원점, 끝이 -Z, 길이 1 (색은 코드 재질)
  arm_r.mesh  지팡이 쥔 주먹 자리가 원점, 지팡이 축 -Z, 팔꿈치 쪽 +Z (주먹 위로 나온 지팡이 토막은 잘라 냄). 1 = 원본 높이
  (왼손은 코드에서 arm_r 을 X 로 뒤집어 그린다)
  broom.mesh  자루 앞 끝이 원점, 자루가 +Z 로 뻗고 솔이 +Z 끝, 길이 1
  stag.mesh   발 바닥 y=0, 머리 +Z, 길이 1 (색은 코드 셰이더)
"""
import struct, subprocess, sys
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube" / "Cube" / "assets" / "characters" / "harry"
RAW = OUT / "raw"


def bake(name, tex):
    subprocess.run([sys.executable, str(ROOT / "tools" / "bake_model.py"), str(RAW / f"{name}.glb"), "--out", str(OUT), "--tex", str(tex)], check=True)


def load(name):
    b = (OUT / f"{name}.mesh").read_bytes()
    nv, ni = struct.unpack("<II", b[4:12])
    v = np.frombuffer(b[12:12 + nv * 32], "<f4").reshape(nv, 8).astype(np.float64)
    i = np.frombuffer(b[12 + nv * 32:], "<u4").reshape(-1, 3).copy()
    return v, i


def save(name, v, i):
    used = np.unique(i)                       # 잘라 낸 뒤 안 쓰는 정점은 버린다
    remap = np.full(len(v), -1, np.int64); remap[used] = np.arange(len(used))
    v, i = v[used], remap[i]
    (OUT / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(v), i.size) + v.astype("<f4").tobytes() + i.astype("<u4").tobytes())
    print(f"{name}: verts {len(v)} tris {len(i)} min {v[:, :3].min(0).round(3)} max {v[:, :3].max(0).round(3)}")


def frame(v, origin, R, scale=1.0):
    """원점으로 옮기고 R(행 = 새 x,y,z 축) 로 돌린다. 법선은 돌리기만."""
    v[:, :3] = (v[:, :3] - origin) @ R.T * scale
    v[:, 3:6] = v[:, 3:6] @ R.T


def basis(forward, up_hint):
    """forward 를 -Z 로 보내는 회전 (행 = 새 x, y, z)."""
    z = -forward / np.linalg.norm(forward)
    x = np.cross(up_hint, z); x /= np.linalg.norm(x)
    return np.array([x, np.cross(z, x), z])


for n, t in (("arm", 512), ("broom", 512), ("wand", 4), ("stag", 4)):
    bake(n, t)

# 지팡이: 주성분 축, 굵은 쪽이 손잡이
v, i = load("wand")
p = v[:, :3]; c = p.mean(0)
ax = np.linalg.svd(p - c)[2][0]; t = (p - c) @ ax
radius = lambda m: np.linalg.norm((p[m] - c) - np.outer(t[m], ax), axis=1).max()
if radius(t < t.min() + 0.2) < radius(t > t.max() - 0.2):   # 손잡이(굵은 쪽)를 t 작은 쪽으로
    ax, t = -ax, -t
butt = c + ax * t.min()
frame(v, butt, basis(ax, np.array([0.0, 0.0, 1.0])), 1.0 / (t.max() - t.min()))
save("wand", v, i)

# 팔: Y 위로 주먹, 위로 지팡이 토막(y > 0.37), 아래로 소매. 토막 축 (x -0.045, z -0.025)
v, i = load("arm")
i = i[(v[i, 1] < 0.37).all(1)]
grip = np.array([-0.062, 0.27, 0.035])     # 토막 축(z -0.027)은 주먹 가장자리라 지팡이가 손등 위로 샌다: 주먹 안쪽으로
frame(v, grip, np.array([[1.0, 0, 0], [0, 0, 1.0], [0, -1.0, 0]]))   # +Y → -Z, -Y(소매) → +Z
save("arm_r", v, i)
for s in ("_color.jpg", "_orm.jpg", "_normal.png"):
    (OUT / f"arm{s}").replace(OUT / f"arm_r{s}")
(OUT / "arm.mesh").unlink()

# 빗자루: 긴 축 X, 솔(굵은 쪽)을 +Z 로
v, i = load("broom")
p = v[:, :3]
thick = lambda m: np.ptp(p[m][:, 1]) + np.ptp(p[m][:, 2])
bristle_neg = thick(p[:, 0] < p[:, 0].min() + 0.15) > thick(p[:, 0] > p[:, 0].max() - 0.15)
tip_x = p[:, 0].max() if bristle_neg else p[:, 0].min()
shaft = np.abs(p[:, 0] - tip_x) < 0.2
front = np.array([tip_x, np.median(p[shaft, 1]), np.median(p[shaft, 2])])
fwd = np.array([1.0 if bristle_neg else -1.0, 0, 0])               # 솔 반대쪽 = 앞
frame(v, front, basis(fwd, np.array([0.0, 1.0, 0.0])), 1.0 / np.ptp(p[:, 0]))   # 앞이 -Z, 솔이 +Z
save("broom", v, i)

# 수사슴: 이미 머리 +Z, 위 +Y. 바닥 y=0, 길이 1
v, i = load("stag")
p = v[:, :3]
frame(v, np.array([0.0, p[:, 1].min(), 0.0]), np.eye(3), 1.0 / np.ptp(p[:, 2]))
save("stag", v, i)
