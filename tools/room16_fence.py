"""방 16 (마리오 64 성) 허공 가장자리 막기: 충돌 상자(<구역>_col.bin)에서 걸어서·뛰어서 닿는 바닥을 찾고,
그 바닥 바로 옆이 허공(아래에 디딜 곳이 전혀 없음)인 칸마다 보이는 벽 상자를 세운다 → <구역>_fence.bin (CCOL 형식 그대로).

실행: python -I tools/room16_fence.py         (Cube/Cube/assets/rooms/16 의 castle, inside 둘 다)
  마당: 둘레 절벽 꼭대기, 호수 모서리 (물 판이 섬 밖까지 뻗고 호수 바닥이 허공에 닿음)
  성 안: 원작 추출에서 벽이 빠진 지하·복도 바닥 가장자리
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
WALL_H = 4.5        # 바닥 위 벽 높이 (점프로 못 넘게)
DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Cube", "Cube", "assets", "rooms", "16")
AREAS = {"castle": (0.0, 48.03, -34.5), "inside": (-13.23, 45.0, 13.0)}    # 정문 안쪽 시작점 (room_16.cpp GROUNDS_DOOR, INSIDE_DOOR)
# 정문 (room_16.cpp): 문턱을 지나면 구역이 바뀌므로 문 앞뒤 칸에는 벽을 세우지 않는다 (x, y, z, 문 폭 절반 + 여유)
DOORS = {"castle": (0.0, 48.03, -37.55), "inside": (-13.23, 45.0, 16.02)}
DOOR_KEEP = (3.0, 3.0, 4.0)     # x, y, z 반폭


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


def find_leaks(cells, start):
    def free(c, y0, y1):
        return all(not (a < y1 and b > y0) for a, b in cells.get(c, ()))

    def floors(c):
        return sorted({round(b, 2) for a, b in cells.get(c, ())})

    si, sj = int((start[0] + R) / S), int((start[2] + R) / S)
    h0 = max(h for h in floors((si, sj)) if h <= start[1] + 1 and free((si, sj), h + 0.05, h + BODY))
    s0 = (si, sj, h0)
    seen, q, leaks = {s0}, deque([s0]), {}
    while q:
        i, j, h = q.popleft()
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            c = (i + di, j + dj)
            cand = [f for f in floors(c) if f <= h + STEP_UP and free(c, f + 0.05, f + BODY) and free(c, max(f, h) + 0.05, max(f, h) + BODY)]
            if cand:
                nd = (c[0], c[1], max(cand))
                if nd not in seen:
                    seen.add(nd)
                    q.append(nd)
            elif (free(c, h + 0.05, h + BODY) or free(c, h + STEP_UP + 0.05, h + STEP_UP + BODY)) and not [f for f in floors(c) if f <= h]:
                leaks[c] = min(leaks.get(c, 1e9), h)      # 허공 칸 → 그 옆 가장 낮은 바닥 높이
    return leaks, len(seen)


def walls_for(cells, leaks):
    out = []
    for (i, j), h in leaks.items():
        top = h + WALL_H
        for a, b in cells.get((i, j), ()):       # 위에 천장(상자 밑면)이 있으면 거기까지
            if a > h + BODY and a < top:
                top = a
        out.append((i, j, h - 1.0, top))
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
        boxes.append((x0 + sx / 2, (y0 + y1) / 2, z0 + sz / 2, sx, y1 - y0, sz))
    return boxes


def main():
    for name, start in AREAS.items():
        B = read_boxes(os.path.join(DIR, name + "_col.bin"))
        fence = []
        for it in range(6):
            allb = np.vstack([B, np.array(fence, np.float32).reshape(-1, 6)]) if fence else B
            cells = raster(allb)
            leaks, reached = find_leaks(cells, start)
            print(f"{name} pass {it}: reached {reached} leak cells {len(leaks)}")
            if not leaks:
                break
            d = DOORS[name]
            leaks = {c: h for c, h in leaks.items()
                     if not (abs(c[0] * S - R + S / 2 - d[0]) < DOOR_KEEP[0] and abs(h - d[1]) < DOOR_KEEP[1] and abs(c[1] * S - R + S / 2 - d[2]) < DOOR_KEEP[2])}
            if not leaks:
                break
            fence += walls_for(cells, leaks)
        with open(os.path.join(DIR, name + "_fence.bin"), "wb") as f:
            f.write(b"CCOL" + struct.pack("<I", len(fence)))
            f.write(np.array(fence, "<f4").tobytes())
        print(f"{name}: {len(fence)} fence boxes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
