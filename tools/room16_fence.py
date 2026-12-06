"""방 16 (마리오 64 성) 허공 가장자리 막기: 충돌 상자(<구역>_col.bin)에서 걸어서·뛰어서 닿는 바닥을 찾고,
그 바닥 바로 옆이 허공(아래에 디딜 곳이 전혀 없음)인 칸마다 보이는 벽 상자를 세운다 → <구역>_fence.bin (CCOL 형식 그대로).

실행: python -I tools/room16_fence.py         (Cube/Cube/assets/rooms/16 의 castle)
  둘레 절벽 꼭대기, 호수 모서리 (물 판이 섬 밖까지 뻗고 호수 바닥이 허공에 닿음), 성 지붕·탑 가장자리 (웹스윙으로 올라감)
  지붕은 아래가 땅이어도 8m 넘게 떨어지는 가장자리에도 같은 벽
  찾기 시작점: 정문 앞 + 칸마다 맨 위 바닥 (지붕·탑 꼭대기처럼 걸어서는 못 가도 줄로 내려앉는 곳)
벽은 허공 쪽 칸(0.5m)에 바닥 1m 아래부터 바닥 위 WALL_H 까지 (위에 천장이 있으면 천장까지). 같은 줄·같은 높이 칸은 하나로 합친다.
만든 벽까지 넣고 다시 찾아서 새는 곳이 없을 때까지 되풀이한다.
"""
import os, struct, sys
from collections import defaultdict, deque
import numpy as np

S = 0.5             # 칸 (m)
R = 90.0            # 방 반경
STEP_UP = 2.2       # 한 번에 오를 수 있는 높이 (점프 6.5~8.9 m/s, 중력 18 → 1.2~2.2m)
BODY = 1.8          # 몸 높이
WALL_H = 4.5        # 바닥 위 벽 높이 (점프 2.2m + 몸이 넘어서는 계단 높이 STEP_H 0.6m 보다 넉넉히)
DEPTH = 10.0        # 벽 아래 끝: 바닥 이만큼 아래 (벽 바로 옆 좁은 틈으로 떨어지면 벽 밑으로 빠진다. 3m 면 탑 꼭대기에서 빠졌다)
GROW_ROOF = 0.6     # 지붕 난간은 더 두껍게: 여러 층 지붕에서 바닥 끝과 난간 사이 틈(0.5~0.75m)으로 떨어지지 않게
GROW = 0.25         # 벽 상자를 xz 로 이만큼씩 두껍게: 비스듬한 가장자리의 칸이 모서리끼리만 닿으면 그 틈으로 빠진다
# 성 지붕·탑: 이 상자(x, z) 안, 이 높이 위 바닥에서 DROP 보다 깊이 떨어지는 가장자리도 막는다 (아래는 땅이지만 지붕에서 못 떨어지게)
ROOF = ((-50.0, -90.0), (50.0, -25.0), 55.0)
DROP = 8.0
GROUP_DH = 7.0      # 지붕 난간 묶음: 맞닿고 꼭대기 높이 차가 이보다 작으면 같은 높이로
NEAR = 4.0          # 지붕 벽 꼭대기는 이 반경 안 가장 높은 바닥 + WALL_H
NEAR_UP = 12.0      #   단 이 높이 넘게 높은 바닥(옆 탑 벽 꼭대기 등)은 빼고. 경사 지붕은 2m 안에서 7m 넘게 오른다
ROOF_DEPTH = 2.5    # 지붕 난간 아래 끝: 바닥 이만큼 아래 (바닥 끝 틈으로 떨어져 난간 밑으로 빠지지 않게)
ROOF_DOWN = 10.0    #   그 칸 아래 이만큼 안에 낮은 지붕이 있으면 거기까지 내린다 (첨탑 둘레: 아래 지붕에서 난간 밑으로 걸어 나감)
DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Cube", "Cube", "assets", "rooms", "16")
AREAS = {"castle": (0.0, 48.03, -34.5)}     # 정문 앞 시작점
# room_16.cpp DOOR_SHUT: 정문 문틀 구멍을 막는 닫힌 나무 문 (가운데 x y z, 크기). 찾을 때 같이 넣는다
DOOR_SHUT = (0.0, 49.375, -37.5, 3.1, 2.75, 1.0)


def read_boxes(path):
    d = open(path, "rb").read()
    assert d[:4] == b"CCOL"
    n = struct.unpack_from("<I", d, 4)[0]
    return np.frombuffer(d, "<f4", n * 6, 8).reshape(n, 6).copy()


def raster(B):
    cells = defaultdict(list)
    lo, hi = B[:, :3] - B[:, 3:] / 2, B[:, :3] + B[:, 3:] / 2
    for k in range(len(B)):
        for i in range(int(np.floor((lo[k, 0] + R) / S + 0.01)), int(np.ceil((hi[k, 0] + R) / S - 0.01))):
            for j in range(int(np.floor((lo[k, 2] + R) / S + 0.01)), int(np.ceil((hi[k, 2] + R) / S - 0.01))):
                cells[(i, j)].append((float(lo[k, 1]), float(hi[k, 1])))
    return cells


def on_roof(c, h):
    x, z = c[0] * S - R + S / 2, c[1] * S - R + S / 2
    return ROOF[0][0] < x < ROOF[1][0] and ROOF[0][1] < z < ROOF[1][1] and h > ROOF[2]


def find_leaks(cells, start, tops, orig):
    def free(c, y0, y1):
        return all(not (a < y1 and b > y0) for a, b in cells.get(c, ()))

    def floors(c):      # 디딜 곳은 원래 충돌 윗면만 (세운 벽 꼭대기는 줄 걸고 올라서는 곳이라 따지지 않는다: 안 그러면 벽이 밖으로 자란다)
        return sorted({round(b, 2) for a, b in orig.get(c, ())})

    si, sj = int((start[0] + R) / S), int((start[2] + R) / S)
    h0 = max(h for h in floors((si, sj)) if h <= start[1] + 1 and free((si, sj), h + 0.05, h + BODY))
    seeds = {(si, sj, h0)}
    for c, top in tops.items():                 # 칸마다 원래 맨 위 바닥 (새로 세운 벽 꼭대기는 빼서 벽이 밖으로 자라지 않게)
        if free(c, top + 0.05, top + BODY):
            seeds.add((c[0], c[1], top))
    seen, q, leaks = set(seeds), deque(seeds), {}
    while q:
        i, j, h = q.popleft()
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            c = (i + di, j + dj)
            cand = [f for f in floors(c) if f <= h + STEP_UP and free(c, f + 0.05, f + BODY) and free(c, max(f, h) + 0.05, max(f, h) + BODY)]
            if cand and on_roof(c, h) and max(cand) < h - DROP:
                leaks[c] = min(leaks.get(c, 1e9), h)
            elif cand:
                nd = (c[0], c[1], max(cand))
                if nd not in seen:
                    seen.add(nd)
                    q.append(nd)
            elif (free(c, h + 0.05, h + BODY) or free(c, h + STEP_UP + 0.05, h + STEP_UP + BODY)) and not [f for f in floors(c) if f <= h]:
                leaks[c] = min(leaks.get(c, 1e9), h)      # 허공 칸 → 그 옆 가장 낮은 바닥 높이
    return leaks, len(seen)


def walls_for(cells, leaks, tops, orig):
    out = []
    near = int(NEAR / S)
    for (i, j), h in leaks.items():
        top = h + WALL_H
        if on_roof((i, j), h):      # 지붕: 둘레 2m 안 가장 높은 원래 바닥 기준 (높이가 다른 난간끼리 계단이 되어 밟고 넘지 않게)
            top = max([h] + [t for di in range(-near, near + 1) for dj in range(-near, near + 1)
                             if (t := tops.get((i + di, j + dj))) is not None and t < h + NEAR_UP]) + WALL_H
        for a, b in cells.get((i, j), ()):       # 위에 천장(상자 밑면)이 있으면 거기까지
            if a > h + BODY and a < top:
                top = a
        y0 = h - DEPTH
        if on_roof((i, j), h):      # 지붕 난간은 성 벽면을 덮지 않게 얕게, 다만 바로 아래 지붕(ROOF_DOWN 안)까지는 내려 밑으로 걸어 지나가지 않게
            below = [b for a, b in orig.get((i, j), ()) if h - ROOF_DOWN < b < h - 0.5]
            y0 = min(h - ROOF_DEPTH, max(below)) if below else h - ROOF_DEPTH
        out.append((i, j, y0, top))
    # 지붕 난간: 맞닿은(8방향) 난간끼리 높이 차가 GROUP_DH 안이면 한 묶음, 꼭대기를 묶음에서 가장 높은 것에 맞춘다.
    # 높이가 다른 난간 꼭대기가 계단처럼 이어지면 밟고 올라 넘어간다 (벽 꼭대기도 디딜 수 있는 윗면)
    roof = {(w[0], w[1]): k for k, w in enumerate(out) if on_roof((w[0], w[1]), leaks[(w[0], w[1])])}
    parent = {c: c for c in roof}
    def find(c):
        while parent[c] != c:
            parent[c] = parent[parent[c]]
            c = parent[c]
        return c
    for (i, j), k in roof.items():
        for di in (-1, 0, 1):
            for dj in (-1, 0, 1):
                m = roof.get((i + di, j + dj))
                if m is not None and abs(out[m][3] - out[k][3]) < GROUP_DH:
                    parent[find((i, j))] = find((i + di, j + dj))
    gtop = defaultdict(float)
    for c, k in roof.items():
        gtop[find(c)] = max(gtop[find(c)], out[k][3])
    for c, k in roof.items():
        i, j, y0, _ = out[k]
        out[k] = (i, j, y0, gtop[find(c)])
    # 같은 x 줄(또는 z 줄)에서 이웃하고 높이가 같은 칸끼리 합친다
    out.sort(key=lambda w: (round(w[2], 1), round(w[3], 1), w[0], w[1]))
    boxes, used = [], set()
    key = {(w[0], w[1]): w for w in out}
    for w in out:
        if (w[0], w[1]) in used:
            continue
        i, j, y0, y1 = w
        best = None
        for di, dj in ((1, 0), (0, 1)):
            n = 1
            while True:
                v = key.get((i + di * n, j + dj * n))
                if not v or (v[0], v[1]) in used or abs(v[2] - y0) > 0.05 or abs(v[3] - y1) > 0.05:
                    break
                n += 1
            if best is None or n > best[2]:
                best = (di, dj, n)
        di, dj, n = best
        for k in range(n):
            used.add((i + di * k, j + dj * k))
        x0, z0 = i * S - R, j * S - R
        sx, sz = S * (n if di else 1), S * (n if dj else 1)
        g = GROW_ROOF if on_roof((i, j), leaks[(i, j)]) else GROW
        boxes.append((x0 + sx / 2, (y0 + y1) / 2, z0 + sz / 2, sx + 2 * g, y1 - y0, sz + 2 * g))
    return boxes


def main():
    for name, start in AREAS.items():
        B = np.vstack([read_boxes(os.path.join(DIR, name + "_col.bin")), np.array([DOOR_SHUT], np.float32)])
        fence = []
        orig = raster(B)
        tops = {c: round(max(b for a, b in iv), 2) for c, iv in orig.items()}
        for it in range(6):
            allb = np.vstack([B, np.array(fence, np.float32).reshape(-1, 6)]) if fence else B
            cells = raster(allb)
            leaks, reached = find_leaks(cells, start, tops, orig)
            print(f"{name} pass {it}: reached {reached} leak cells {len(leaks)}")
            if not leaks:
                break
            fence += walls_for(cells, leaks, tops, orig)
        with open(os.path.join(DIR, name + "_fence.bin"), "wb") as f:
            f.write(b"CCOL" + struct.pack("<I", len(fence)))
            f.write(np.array(fence, "<f4").tobytes())
        print(f"{name}: {len(fence)} fence boxes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
