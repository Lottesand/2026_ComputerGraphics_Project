"""능력 13 손오공: Meshy 로 만든 GLB → 1인칭 게임 파일

  python -E tools/wukong_bake.py     Cube/Cube/assets/characters/wukong/raw/{arm,staff}.glb → Cube/Cube/assets/characters/wukong/

소리: Cube/Cube/assets/sounds/wukong/raw/*.wav (Unity AI 생성) → assets/sounds/wukong/*.wav (모노 44.1kHz, 앞 무음 자르기, 정규화,
      tools/sound_convert.py 와 같은 처리. 1.5초에서 자른다)
raw/ 의 GLB 는 커밋하지 않는다 (ABILITIES.md 능력 13 절에 프롬프트·작업 ID).
  arm            오른팔. 팔꿈치 원점, 주먹 가운데가 (0, 0, -1). 코드는 팔꿈치→주먹 길이로 키우기만 하면 된다.
                 왼팔은 코드에서 X 를 뒤집어 그린다 (텍스처를 두 벌 두지 않으려고)
  staff_cap      여의봉 금테 한쪽: 끝이 z=0, 봉 안쪽으로 +Z, 지름 1
  staff_shaft    붉은 몸통: z 0~1, 지름 1 (길이 방향으로 늘여 쓴다)
  body           분신 전신: 발바닥 y=0, 키(깃털 끝까지) 1, 얼굴이 +Z
마지막 줄에 금테 길이(지름 배수)를 찍는다 → ability_13.cpp 의 CapLength
"""
import json, shutil, struct, subprocess, sys, wave
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube" / "Cube" / "assets" / "characters" / "wukong"
RAW, TMP = OUT / "raw", OUT / "raw" / "_bake"


def bake(glb, tex):
    subprocess.run([sys.executable, "-E", str(ROOT / "tools" / "bake_model.py"), str(RAW / glb), "--out", str(TMP),
                    "--tex", str(tex)], check=True)
    d = (TMP / (Path(glb).stem + ".mesh")).read_bytes()
    nv, ni = struct.unpack("<II", d[4:12])
    v = np.frombuffer(d, "<f4", nv * 8, 12).reshape(nv, 8).astype(np.float64)
    return v, np.frombuffer(d, "<u4", ni, 12 + nv * 32).reshape(-1, 3).astype(np.int64)


def write(name, src, v, t):
    keep = np.unique(t)
    remap = np.full(len(v), -1); remap[keep] = np.arange(len(keep))
    v, t = v[keep], remap[t]
    assert np.isfinite(v).all() and len(t)
    (OUT / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(v), t.size) + v.astype("<f4").tobytes() +
                                       t.astype("<u4").tobytes())
    for suffix in ("_color.jpg", "_orm.jpg"):
        shutil.copy(TMP / f"{src}{suffix}", OUT / f"{name}{suffix}")
    # 노멀 맵은 512 면 충분하다 (1024 PNG 는 1.2 MB)
    Image.open(TMP / f"{src}_normal.png").resize((512, 512), Image.LANCZOS).save(OUT / f"{name}_normal.png", optimize=True)
    print(f"{name}: {len(v)} verts {len(t)} tris, z {v[:, 2].min():.3f}..{v[:, 2].max():.3f}")


def transform(v, M):
    v = v.copy()
    v[:, :3] = v[:, :3] @ M[:3, :3].T + M[:3, 3]
    n = v[:, 3:6] @ np.linalg.inv(M[:3, :3])        # 법선은 역전치
    v[:, 3:6] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return v


def rotation_to(a, b):
    """단위 벡터 a 를 b 로 돌리는 3x3"""
    c, axis = np.dot(a, b), np.cross(a, b)
    s = np.linalg.norm(axis)
    if s < 1e-9:
        return np.eye(3)
    k = axis / s
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + s * K + (1 - c) * K @ K


def arms():
    v, t = bake("arm.glb", 1024)
    p = v[:, :3]
    lo, hi = p[:, 2].min(), p[:, 2].max()
    # Meshy 팔은 +Z 끝이 주먹. 팔꿈치 = -Z 끝 단면 가운데, 주먹 = +Z 끝 13 % 가운데
    elbow = p[p[:, 2] < lo + 0.04 * (hi - lo)].mean(0)
    fist = p[p[:, 2] > hi - 0.13 * (hi - lo)].mean(0)
    length = np.linalg.norm(fist - elbow)
    M = np.eye(4)
    M[:3, :3] = rotation_to((fist - elbow) / length, np.array([0, 0, -1.0])) / length
    M[:3, 3] = -M[:3, :3] @ elbow
    r = transform(v, M)
    write("arm", "arm", r, t)


def staff():
    v, t = bake("staff.glb", 512)
    p = v[:, :3]
    diameter = (np.ptp(p[:, 1]) + np.ptp(p[:, 2])) / 2
    # 봉은 X 축. 지름 1, -X 끝을 z=0 으로, 봉이 +Z 로 가게
    M = np.eye(4)
    M[:3, :3] = np.array([[0, 0, -1.0], [0, 1, 0], [1, 0, 0]]) / diameter   # (x,y,z) → (-z, y, x)
    M[:3, 3] = -M[:3, :3] @ np.array([p[:, 0].min(), (p[:, 1].min() + p[:, 1].max()) / 2, (p[:, 2].min() + p[:, 2].max()) / 2])
    s = transform(v, M)
    z = s[:, 2]
    total = z.max()
    # 금테 경계: 색이 붉은 정점과 금색 정점의 경계 대신 길이 비율 (참조 그림에서 한쪽 금테가 약 21 %)
    cap = 0.215 * total
    cz = z[t].mean(1)
    near, far = cz < cap, cz > total - cap
    write("staff_cap", "staff", s, t[near])
    shaft = s.copy()
    shaft[:, 2] = (shaft[:, 2] - cap) / (total - 2 * cap)
    write("staff_shaft", "staff", shaft, t[~near & ~far])
    print(f"CapLength {cap:.3f}  (봉 전체 {total:.2f} 지름)")


def body():
    v, t = bake("body.glb", 1024)
    p = v[:, :3]
    M = np.eye(4) / np.ptp(p[:, 1]); M[3, 3] = 1
    M[:3, 3] = -M[:3, :3] @ np.array([(p[:, 0].min() + p[:, 0].max()) / 2, p[:, 1].min(), (p[:, 2].min() + p[:, 2].max()) / 2])
    write("body", "body", transform(v, M), t)


def cloud():
    """근두운: 머리(상서구름 소용돌이)가 +Z, 꼬리가 -Z, 길이 1. 원점 = 몸통 한가운데 윗면 (발 딛는 곳)"""
    v, t = bake("cloud.glb", 1024)
    p = v[:, :3]
    R = np.array([[0, 0, 1.0], [0, 1, 0], [-1, 0, 0]]) / np.ptp(p[:, 0])     # Meshy 는 꼬리가 +X → (x,y,z) → (z, y, -x)
    q = p @ R.T
    mid = np.abs(q[:, 2] - np.median(q[:, 2])) < 0.12
    M = np.eye(4)
    M[:3, :3] = R
    M[:3, 3] = -np.array([np.median(q[:, 0]), q[mid, 1].max(), np.median(q[:, 2])])
    write("cloud", "cloud", transform(v, M), t)


# (클립 이름, 파일, glb 안 동작 이름). ability_13.cpp 의 enum CloneClip 순서. 달리기는 리깅 작업에 딸려 오는 기본 동작(body_run.glb)
CLONE_CLIPS = [("Combat_Stance", "body_anim.glb", "Combat_Stance"), ("Attack", "body_anim.glb", "Attack"),
               ("Left_Slash", "body_anim.glb", "Left_Slash"), ("Thrust_Slash", "body_anim.glb", "Thrust_Slash"),
               ("Running", "body_run.glb", None)]
CLONE_FPS = 30.0


def glb_read(path):
    d = path.read_bytes()
    n = struct.unpack_from("<I", d, 12)[0]
    g = json.loads(d[20:20 + n])
    b = d[20 + n + 8:]

    def acc(i):
        ac = g["accessors"][i]
        k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[ac["type"]]
        t = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[ac["componentType"]]
        v = g["bufferViews"][ac["bufferView"]]
        item = np.dtype(t).itemsize * k
        step = v.get("byteStride") or item
        arr = np.frombuffer(b, np.uint8, v["byteLength"], v.get("byteOffset", 0) + ac.get("byteOffset", 0))
        rows = np.lib.stride_tricks.as_strided(arr, (ac["count"], item), (step, 1))
        return np.ascontiguousarray(rows).view(t).reshape(ac["count"], k).astype(np.float64)
    return g, acc


def trs(t, q, s):
    x, y, z, w = q / np.linalg.norm(q)
    M = np.eye(4)
    M[:3, :3] = np.array([[1 - 2*(y*y + z*z), 2*(x*y - z*w), 2*(x*z + y*w)],
                          [2*(x*y + z*w), 1 - 2*(x*x + z*z), 2*(y*z - x*w)],
                          [2*(x*z - y*w), 2*(y*z + x*w), 1 - 2*(x*x + y*y)]]) * s
    M[:3, 3] = t
    return M


def clone():
    """분신 뼈대 애니메이션: Meshy 리깅 + 동작 4개 (body_anim.glb) + 달리기 (body_run.glb) → clone.mesh (바인드 정점·텍스처) + clone_anim.bin
    clone_anim.bin: 'CUBA' 뼈 수, 클립 수, 정점 수 / 정점마다 뼈 4 (u16) / 가중치 4 (u8, 합 255) / 뼈마다 바인드 위치 3 /
                    클립마다 이름 16, fps, 프레임 수, 맞는 시각(오른손이 가장 빠른 순간), 프레임 × 뼈 × 3×4 행렬 (행 우선)
    행렬은 바인드 정점 → 분신 모델 공간 (발바닥 0, 키 1, 얼굴 +Z). 엉덩이의 수평 이동은 지워 제자리에서 움직인다."""
    g, acc = glb_read(RAW / "body_anim.glb")
    nodes = g["nodes"]
    skin = g["skins"][0]
    joints = skin["joints"]
    inv_bind = acc(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    mesh_node = next(n for n in nodes if "mesh" in n)
    prim = g["meshes"][mesh_node["mesh"]]["primitives"][0]
    at = prim["attributes"]
    pos, nor, uv = acc(at["POSITION"]), acc(at["NORMAL"]), acc(at["TEXCOORD_0"])
    jnt, wgt = acc(at["JOINTS_0"]).astype(np.int64), acc(at["WEIGHTS_0"])
    idx = acc(prim["indices"]).astype(np.int64).reshape(-1, 3)
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    rest = {i: (np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float),
                np.array(n.get("scale", [1, 1, 1]), float)) for i, n in enumerate(nodes)}

    def world(local):
        out = {}
        def get(i):
            if i not in out:
                out[i] = (get(parent[i]) if i in parent else np.eye(4)) @ trs(*local[i])
            return out[i]
        return np.array([get(j) for j in joints])

    def palette(local):
        return world(local) @ inv_bind

    def skinned(P):
        m = np.einsum("vk,vkij->vij", wgt, P[jnt])
        return np.einsum("vij,vj->vi", m, np.c_[pos, np.ones(len(pos))])[:, :3]

    p0 = skinned(palette(rest))
    lo, hi = p0.min(0), p0.max(0)
    N = np.eye(4) / (hi[1] - lo[1]); N[3, 3] = 1
    N[:3, 3] = -N[:3, :3] @ np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2])
    head = [nodes[j]["name"] for j in joints]
    hips = joints[head.index("Hips")]
    hand = head.index("RightHand")
    bind_pos = np.linalg.inv(inv_bind)[:, :3, 3]

    clips = []
    by_name = {n.get("name"): i for i, n in enumerate(nodes)}
    for name, file, anim in CLONE_CLIPS:
        ga, aacc = (g, acc) if file == "body_anim.glb" else glb_read(RAW / file)
        a = next(a for a in ga["animations"] if anim is None or a["name"] == anim)
        chans = [(by_name[ga["nodes"][c["target"]["node"]]["name"]], c["target"]["path"], aacc(a["samplers"][c["sampler"]]["input"]).ravel(),
                  aacc(a["samplers"][c["sampler"]]["output"])) for c in a["channels"]]
        length = max(t[-1] for _, _, t, _ in chans)
        frames = int(round(length * CLONE_FPS)) + 1
        mats, hand_at = [], []
        for f in range(frames):
            t = min(f / CLONE_FPS, length)
            local = {i: list(v) for i, v in rest.items()}
            for node, path, times, vals in chans:
                k = int(np.clip(np.searchsorted(times, t) - 1, 0, len(times) - 2)) if len(times) > 1 else 0
                u = np.clip((t - times[k]) / max(times[k + 1] - times[k], 1e-9), 0, 1) if len(times) > 1 else 0
                v0, v1 = vals[k], vals[min(k + 1, len(vals) - 1)]
                if path == "rotation" and np.dot(v0, v1) < 0:
                    v1 = -v1
                v = v0 * (1 - u) + v1 * u
                local[node][{"translation": 0, "rotation": 1, "scale": 2}[path]] = v
            tr = np.array(local[hips][0], float)
            tr[[0, 2]] = rest[hips][0][[0, 2]]     # 엉덩이 수평 이동을 지운다
            local[hips][0] = tr
            P = N @ palette(local)
            mats.append(P[:, :3, :].astype("<f4"))
            hand_at.append(P[hand, :3, :3] @ bind_pos[hand] + P[hand, :3, 3])
        hand_at = np.array(hand_at)
        speed = np.linalg.norm(np.diff(hand_at, axis=0), axis=1)
        hit_t = (int(np.argmax(speed)) + 0.5) / CLONE_FPS if len(speed) else 0.0
        clips.append((name, frames, hit_t, np.array(mats)))
        print(f"clone {name}: {frames} 프레임 {length:.2f}s 맞는 시각 {hit_t:.2f}s")

    # 바인드 정점 (glb 원본 좌표, 행렬이 모델 공간으로 옮긴다) + 텍스처: bake_model 의 텍스처를 그대로 쓴다
    bake("body_anim.glb", 1024)
    v = np.hstack([pos, nor, uv])
    assert len(np.unique(idx)) == len(pos)      # write() 가 정점 순서를 바꾸지 않게
    write("clone", "body_anim", v, idx)
    w8 = np.round(wgt / np.maximum(wgt.sum(1, keepdims=True), 1e-9) * 255).astype(np.int64)
    w8[np.arange(len(w8)), w8.argmax(1)] += 255 - w8.sum(1)
    out = [b"CUBA", struct.pack("<III", len(joints), len(clips), len(pos)), jnt.astype("<u2").tobytes(),
           w8.astype("u1").tobytes(), bind_pos.astype("<f4").tobytes()]
    for name, frames, hit_t, mats in clips:
        out += [name.encode().ljust(16, b"\0")[:16], struct.pack("<fIf", CLONE_FPS, frames, hit_t), mats.tobytes()]
    (OUT / "clone_anim.bin").write_bytes(b"".join(out))
    print(f"clone_anim.bin {sum(len(x) for x in out) / 1e6:.2f} MB, 뼈 {len(joints)}, 오른손 {hand}")


def sounds():
    sys.path.insert(0, str(ROOT / "tools"))
    from sound_convert import process, write_wav
    src = ROOT / "Cube" / "Cube" / "assets" / "sounds" / "wukong"
    for f in sorted((src / "raw").glob("*.wav")):
        if f.stem in ("swing", "hit", "slam", "land"):      # 이 넷은 wukong_sounds.py 가 마블 라이벌즈 소리로 굽는다
            continue
        with wave.open(str(f)) as w:
            ch, sr = w.getnchannels(), w.getframerate()
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float32).reshape(-1, ch).mean(1) / 32768
        x, rate = process(x, sr, {"max": 2.5} if f.stem == "death" else {})     # 사망 소리는 끝 반짝임까지 살린다
        write_wav(str(src / f.name), x, rate)
        print(f"sound {f.stem}: {len(x) / rate:.2f}s")


if __name__ == "__main__":
    TMP.mkdir(parents=True, exist_ok=True)
    arms()
    staff()
    if (RAW / "body.glb").exists():
        body()
    if (RAW / "body_anim.glb").exists():
        clone()
    if (RAW / "cloud.glb").exists():
        cloud()
    sounds()
    total = sum(f.stat().st_size for f in OUT.glob("*.*"))
    print(f"[wukong_bake] OK {total / 1e6:.2f} MB -> {OUT}")
