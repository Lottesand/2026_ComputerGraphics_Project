"""블록 맵 방의 포털 자리 찾기: 6방향마다 벽에서 떨어진 빈 공중 (반지름 R 블록 안이 다 공기, 큰 동굴과 이어진 곳)

실행: python tools/find_portal_spots.py --room 0
읽음: assets/rooms/NN/raw/.../occupancy.npy ([y, z, x], 1 = 바위·용암. mc_nether_export.py 가 만든다)
출력: 방 코드에 붙여 넣을 방 좌표 6개 (FACE_DIRS 순서 +x -x +y -y +z -z) 와 벽까지 거리
"""
import argparse, os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRESETS = {  # occupancy 경로, 방 좌표 = 블록 + off (블록 가운데는 +0.5), 벽에서 최소 거리, 공기 반지름
    0: dict(occ="Cube/Cube/assets/rooms/00/raw/mc_nether/occupancy.npy", off=(-88.0, 25.0, -88.0), gap=12, R=4),
}
ROOM_HALF = 89.7

ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
P = PRESETS[a.room]
occ = np.load(os.path.join(ROOT, P["occ"])).astype(bool)      # [y, z, x]
H, D, W = occ.shape
off = np.array(P["off"])
air = ~occ

# 반지름 R 정육면체 안이 다 공기인 칸 (누적합으로 빠르게)
R = P["R"]
s = np.zeros((H + 1, D + 1, W + 1), np.int32)
s[1:, 1:, 1:] = occ.cumsum(0).cumsum(1).cumsum(2)
def box_sum(y0, y1, z0, z1, x0, x1):
    return (s[y1, z1, x1] - s[y0, z1, x1] - s[y1, z0, x1] - s[y1, z1, x0] + s[y0, z0, x1] + s[y0, z1, x0] + s[y1, z0, x0] - s[y0, z0, x0])
ys, zs, xs = np.meshgrid(np.arange(R, H - R), np.arange(R, D - R), np.arange(R, W - R), indexing="ij")
free = box_sum(ys - R, ys + R + 1, zs - R, zs + R + 1, xs - R, xs + R + 1) == 0
# 가장 큰 동굴: 방 가운데 근처 공기 칸에서 6방향 채우기 (numpy 팽창 반복)
c = np.array([H // 2, D // 2, W // 2])
seeds = np.argwhere(free) + R                   # 반지름 R 이 다 빈 칸 중 방 가운데에서 가장 가까운 곳 (작은 틈이 아닌 큰 동굴)
seed = seeds[np.argmin(np.abs(seeds - c).sum(1))]
reach = np.zeros_like(air)
reach[tuple(seed)] = True
while True:
    g = reach.copy()
    g[1:] |= reach[:-1]; g[:-1] |= reach[1:]
    g[:, 1:] |= reach[:, :-1]; g[:, :-1] |= reach[:, 1:]
    g[:, :, 1:] |= reach[:, :, :-1]; g[:, :, :-1] |= reach[:, :, 1:]
    g &= air
    if g.sum() == reach.sum():
        break
    reach = g
print("동굴 공기 칸 %d / 전체 공기 %d" % (reach.sum(), air.sum()))

free &= reach[R:H - R, R:D - R, R:W - R]
cand = np.argwhere(free) + R                     # [y, z, x]
roomp = cand[:, [2, 0, 1]] + 0.5 + off            # 방 좌표 (x, y, z)
roomc = np.array([0.0, ROOM_HALF, 0.0])
gap = P["gap"]
lo, hi = np.array([off[0], off[1], off[2]]), np.array([off[0] + W, off[1] + H, off[2] + D])
dirs = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]
out = []
for d in dirs:
    d = np.array(d, float)
    k = int(np.argmax(np.abs(d)))
    wall = hi[k] if d[k] > 0 else lo[k]
    dist_wall = np.abs(wall - roomp[:, k])
    ok = dist_wall >= gap
    rel = roomp - roomc
    along = rel @ d
    lat = np.linalg.norm(rel - np.outer(along, d), axis=1)
    # 그 방향으로 멀리(벽 쪽) 갈수록, 축에서 가까울수록 좋다
    score = np.where(ok, along - 1.5 * lat, -1e9)
    i = int(np.argmax(score))
    out.append(roomp[i])
    print("방향 %s: 방 좌표 (%.1f, %.1f, %.1f)  벽까지 %.1f  축에서 %.1f" % (tuple(d.astype(int)), *roomp[i], dist_wall[i], lat[i]))
print("C++: const glm::vec3 PORTALS[6] = { " + ", ".join("{ %.1ff, %.1ff, %.1ff }" % tuple(p) for p in out) + " };")
