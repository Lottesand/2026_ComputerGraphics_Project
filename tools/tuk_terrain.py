"""24번 방 한국공학대학교: 땅 높낮이. 중앙광장(종합교육관 앞)은 둘레보다 1.5m 꺼진 광장이다 (중앙광장 VR: 사방이 계단, 학교 전경사진 "중앙광장").

실행: python tools/vworld_ortho.py --room 24 → python tools/tuk_terrain.py → python tools/bake_level_room.py --room 24
읽음: raw/ortho/ground.obj (+ .mtl)      씀: raw/ortho/ground_t.obj (+ .mtl), raw/ortho/steps_stone.jpg
방법: 광장 사각형(땅 격자 10m 선에 맞춤) 안의 땅 삼각형을 DEPTH 만큼 내리고(항공사진 uv 그대로),
      가장자리 안쪽에 계단(단 높이 DEPTH/STEPS, 너비 TREAD) 띠를 상자로 쌓고, 가장자리 바로 위에 벽돌 낮은 담(가운데 40% 는 터서 드나듦)
좌표: 방 좌표 (원본 OBJ + OFF). OBJ 는 원본 좌표
"""
import os, sys
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP
import tuk_interiors as TI

RAW = CFG.RAW
OFF = VP.OFF
# 꺼진 광장: 방 좌표 사각형 (원본 좌표로 10m 격자 선 위: x -10..30, z -50..-10), 깊이, 단 수, 단 너비
# 12/06: 꺼진 광장·돌 계단 단·벽돌 담이 참호(벙커)처럼 보여 없앰 → 광장은 둘레와 같은 높이. 되살리려면 아래 줄을 다시 넣는다
#   dict(x0=4.5, x1=44.5, z0=-51.5, z1=-11.5, depth=1.5, steps=5, tread=0.45)
SUNKEN = []
PARAPET_H, PARAPET_T = 0.55, 0.35


def main():
    src = os.path.join(RAW, "ortho", "ground.obj")
    lines, V, T, F = VP.load_obj(src)
    V, T = list(V), list(T)
    # 계단 돌 텍스처: 중앙광장 VR 바로 아래(d 면) 바닥을 회색으로
    d = Image.open(os.path.join(RAW, "research", "vr", "KPU_KPUs", "d.jpg")).convert("L").crop((300, 300, 812, 812))
    d.convert("RGB").point(lambda v: int(v * 0.9 + 12)).save(os.path.join(RAW, "ortho", "steps_stone.jpg"), quality=90)
    moved = set()
    for sp in SUNKEN:
        x0, x1, z0, z1, D = sp["x0"], sp["x1"], sp["z0"], sp["z1"], sp["depth"]
        for li, mat, tri in F:
            P = np.array([V[k[0]] for k in tri]) + OFF
            if P[:, 1].max() > 0.5:
                continue
            c = P.mean(0)
            if x0 < c[0] < x1 and z0 < c[2] < z1 and (P[:, 0] >= x0 - 0.01).all() and (P[:, 0] <= x1 + 0.01).all() \
                    and (P[:, 2] >= z0 - 0.01).all() and (P[:, 2] <= z1 + 0.01).all():
                moved.add(li)
        # 내린 땅: 그 삼각형의 점을 새로 만들어 D 아래로 (가장자리 점은 밖 땅과 같이 쓰므로 복사)
        remap = {}
        newf = {}
        for li, mat, tri in F:
            if li not in moved:
                continue
            ids = []
            for vi, ti in tri:
                if vi not in remap:
                    p = np.array(V[vi]); p[1] -= D
                    V.append(p); remap[vi] = len(V) - 1
                ids.append((remap[vi], ti))
            newf[li] = "f " + " ".join("%d/%d" % (a + 1, b + 1) for a, b in ids)
        for li, l in newf.items():
            lines[li] = l
        n, tr = sp["steps"], sp["tread"]
        lines.append("g ground")
        # 가장자리 안쪽 벽 (땅 0 → 첫 단 위)
        rise = D / n
        TI.add_quad(lines, V, T, F, [(x0, -rise, z0), (x1, -rise, z0), (x1, 0, z0), (x0, 0, z0)], "steps_stone", 1.0)
        TI.add_quad(lines, V, T, F, [(x1, -rise, z1), (x0, -rise, z1), (x0, 0, z1), (x1, 0, z1)], "steps_stone", 1.0)
        TI.add_quad(lines, V, T, F, [(x0, -rise, z1), (x0, -rise, z0), (x0, 0, z0), (x0, 0, z1)], "steps_stone", 1.0)
        TI.add_quad(lines, V, T, F, [(x1, -rise, z0), (x1, -rise, z1), (x1, 0, z1), (x1, 0, z0)], "steps_stone", 1.0)
        # 단: k 번째 띠 (바깥에서 k*tr ~ (k+1)*tr 안쪽), 윗면 -(k+1)*rise, 바닥 -D
        for k in range(n - 1):
            a, b = k * tr, (k + 1) * tr
            top = -(k + 1) * rise
            for lo, hi in (((x0 + a, -D, z0 + a), (x1 - a, top, z0 + b)), ((x0 + a, -D, z1 - b), (x1 - a, top, z1 - a)),
                           ((x0 + a, -D, z0 + b), (x0 + b, top, z1 - b)), ((x1 - b, -D, z0 + b), (x1 - a, top, z1 - b))):
                TI.add_box(lines, V, T, F, lo, hi, "steps_stone")
        # 벽돌 낮은 담: 가장자리 바로 바깥, 각 변 양쪽 30% 씩 (가운데는 계단으로 드나듦)
        for (ax, fixed, a0, a1, side) in (("x", z0, x0, x1, -1), ("x", z1, x0, x1, 1), ("z", x0, z0, z1, -1), ("z", x1, z0, z1, 1)):
            L = a1 - a0
            for s0, s1 in ((a0, a0 + 0.3 * L), (a1 - 0.3 * L, a1)):
                if ax == "x":
                    lo = (s0, 0.0, fixed + (0 if side > 0 else -PARAPET_T)); hi = (s1, PARAPET_H, fixed + (PARAPET_T if side > 0 else 0))
                else:
                    lo = (fixed + (0 if side > 0 else -PARAPET_T), 0.0, s0); hi = (fixed + (PARAPET_T if side > 0 else 0), PARAPET_H, s1)
                TI.add_box(lines, V, T, F, lo, hi, "pass_brick")
        print("sunken plaza", (x0, x1, z0, z1), "ground tris lowered", len(newf))
    # 덧붙인 점·uv 는 원본 좌표로 (add_quad 는 OFF 를 뺀다. 내린 땅 점은 이미 원본 좌표)
    body = [l for l in lines if not (l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib"))]
    head = ["mtllib ground_t.mtl"] + ["v %.4f %.4f %.4f" % tuple(p) for p in V] + ["vt %.6f %.6f" % tuple(u) for u in T]
    open(os.path.join(RAW, "ortho", "ground_t.obj"), "w").write("\n".join(head + body) + "\n")
    m = open(os.path.join(RAW, "ortho", "ground.mtl")).read()
    m += "newmtl steps_stone\nmap_Kd steps_stone.jpg\nnewmtl pass_brick\nmap_Kd ../facade/pass_brick.jpg\n"
    open(os.path.join(RAW, "ortho", "ground_t.mtl"), "w").write(m)


def inside_sunken(x, z, margin=0.0):
    """소품용: 꺼진 광장 안이면 그 바닥 높이 (계단 띠 + margin 안이면 None = 놓지 말 것), 밖이면 0"""
    for sp in SUNKEN:
        if sp["x0"] - margin < x < sp["x1"] + margin and sp["z0"] - margin < z < sp["z1"] + margin:
            ring = sp["steps"] * sp["tread"] + margin
            if sp["x0"] + ring < x < sp["x1"] - ring and sp["z0"] + ring < z < sp["z1"] - ring:
                return -sp["depth"]
            return None
    return 0.0


if __name__ == "__main__":
    main()
