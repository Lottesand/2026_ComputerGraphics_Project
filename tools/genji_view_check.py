"""겐지 1인칭 팔의 잘린 끝이 화면에 보이는지 숫자로 확인한다 (게임과 같은 스키닝·투영).

  python -E tools/genji_view_check.py [scale_x scale_y off_x off_y off_z] [fov]

구운 결과(assets/characters/genji/skin_arms.bin, genji_anim.bin)를 읽어, 팔 메쉬의 열린 테두리(한 삼각형에만 쓰인 변)를
모든 클립의 모든 프레임에서 카메라 공간으로 옮긴 뒤 ability_3.cpp 의 손 변환(VIEW_SCALE, VIEW_OFFSET)과
투영(세로 fov, 16:9)으로 화면에 찍는다. 클립마다 화면 안에 들어온 테두리 정점 수를 찍고, 하나도 없으면 PASS.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

DIR = Path(__file__).resolve().parent.parent / "Cube/Cube/assets/characters/genji"
NEAR = 0.03
ASPECT = 16 / 9


def read_skin(path):
    d = path.read_bytes()
    nv, ni = struct.unpack("<II", d[4:12])
    at = 12
    v = np.frombuffer(d, "<f4", nv * 8, at).reshape(nv, 8); at += nv * 32
    j = np.frombuffer(d, "<u2", nv * 4, at).reshape(nv, 4).astype(int); at += nv * 8
    w = np.frombuffer(d, "u1", nv * 4, at).reshape(nv, 4) / 255.0; at += nv * 4
    idx = np.frombuffer(d, "<u4", ni, at).reshape(-1, 3).astype(int)
    return v[:, :3], j, w, idx


def read_clips(path):
    d = path.read_bytes()
    bones, clips = struct.unpack("<II", d[4:12])
    at, out = 12, []
    for _ in range(clips):
        name = d[at:at + 16].split(b"\0")[0].decode(); at += 16
        fps, frames = struct.unpack("<fI", d[at:at + 8]); at += 8
        m = np.frombuffer(d, "<f4", frames * bones * 12, at).reshape(frames, bones, 3, 4); at += frames * bones * 48
        out.append((name, m))
    return out


def boundary(P, idx):
    """열린 테두리 정점 (UV 이음매로 갈라진 정점은 위치로 합친 뒤): 고리별로 [원래 정점 번호 배열]"""
    key = np.round(P / 1e-4).astype(np.int64)
    _, weld = np.unique(key, axis=0, return_inverse=True)
    weld = weld.ravel()
    T = weld[idx]
    e = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), axis=1)
    e = e[e[:, 0] != e[:, 1]]
    u, c = np.unique(e, axis=0, return_counts=True)
    open_e = u[c == 1]
    parent = {}
    def find(a):
        while parent.setdefault(a, a) != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for a, b in open_e:
        parent[find(a)] = find(b)
    loops = {}
    for v in np.unique(open_e):
        loops.setdefault(find(v), []).append(v)
    first = {}
    for i, w in enumerate(weld):
        first.setdefault(w, i)
    return [np.array([first[w] for w in l]) for l in loops.values() if len(l) >= 8]


def bone_names():
    """skin_*.bin 의 뼈 번호 → 이름 (bake_genji.py 와 같은 순서)"""
    import bake_genji as b
    from ow_glb_pose import Glb
    src = next(p for p in (b.ROOT / "out/ow_genji", b.MAIN / "out/ow_genji") if p.exists())
    g = Glb(src / "anim/genji_1p.glb").g
    node_of = {n.get("name"): i for i, n in enumerate(g["nodes"])}
    skins, off = {}, 0
    for p in b.PARTS.values():
        s = g["nodes"][node_of[p["node"]]]["skin"]
        if s not in skins:
            skins[s] = off
            off += len(g["skins"][s]["joints"])
    names = []
    for s, _ in sorted(skins.items(), key=lambda kv: kv[1]):
        names += [g["nodes"][j].get("name", "") for j in g["skins"][s]["joints"]]
    return names


def main():
    a = [float(x) for x in sys.argv[1:]]
    sx, sy, ox, oy, oz = a[:5] if len(a) >= 5 else (1.15, 1.15, 0.0, 0.02, 0.0)
    fov = a[5] if len(a) >= 6 else 75.0
    P, J, W, idx = read_skin(DIR / "skin_arms.bin")
    if (DIR / "skin_arms_glow.bin").exists():         # 발광 부위는 따로 구워져 있다: 합쳐야 그 이음매가 구멍으로 안 잡힌다
        P2, J2, W2, i2 = read_skin(DIR / "skin_arms_glow.bin")
        idx = np.concatenate([idx, i2 + len(P)])
        P, J, W = np.concatenate([P, P2]), np.concatenate([J, J2]), np.concatenate([W, W2])
    names = bone_names()
    _, weld = np.unique(np.round(P / 1e-4).astype(np.int64), axis=0, return_inverse=True)
    weld = weld.ravel()
    cut = []
    for l in boundary(P, idx):                     # 위팔(ArmTwist_1·Clavicle) 고리 = 팔이 잘린 끝
        acc = {}
        for v in l:
            for k in range(4):
                acc[names[J[v, k]]] = acc.get(names[J[v, k]], 0) + W[v, k]
        if max(acc, key=acc.get).startswith(("ArmTwist_1_", "Clavicle_")):
            ws = set(weld[l])
            near = np.unique(idx[np.isin(weld[idx], list(ws)).any(1)].ravel())
            cut.append((l, near[~np.isin(weld[near], list(ws))]))
    t = np.tan(np.radians(fov) / 2)
    S, O = np.array([sx, sy, 1.0]), np.array([ox, oy, oz])
    def skin(m, vs):
        M = np.einsum("vk,vkrc->vrc", W[vs], m[J[vs]])
        return np.einsum("vrc,vc->vr", M, np.c_[P[vs], np.ones(len(vs))]) * S + O
    bad = []
    for name, m in read_clips(DIR / "genji_anim.bin"):
        seen = 0
        for f in range(len(m)):
            for l, near in cut:
                q = skin(m[f], l)
                c = q.mean(0)
                o = c - skin(m[f], near).mean(0)
                if np.dot(o, -c) <= 0:             # 단면이 카메라 반대쪽을 본다: 구멍으로 안 보임
                    continue
                z = -q[:, 2]
                ok = z > NEAR
                x = q[ok, 0] / z[ok] / (t * ASPECT)
                y = q[ok, 1] / z[ok] / t
                seen = max(seen, int(((np.abs(x) < 1) & (np.abs(y) < 1)).sum()))
        print(f"  {name:12s} 화면에 보이는 잘린 끝 정점 {seen}")
        if seen:
            bad.append(name)
    print(("PASS" if not bad else "FAIL " + " ".join(bad)) + f" cut_loops={len(cut)} fov={fov:g} view=({sx},{sy}) off=({ox},{oy},{oz})")


if __name__ == "__main__":
    main()
