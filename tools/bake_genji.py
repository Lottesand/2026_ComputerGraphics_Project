"""능력 3 겐지 에셋 굽기: 사용자가 뽑은 원본(out/ow_genji, git 제외) → Cube/Cube/assets/characters/genji/
  python -E tools/bake_genji.py [원본 폴더]     (기본: <저장소>/out/ow_genji, 없으면 assets/characters/genji/raw/ow_genji)

1인칭 손은 원작 뼈대 그대로 움직인다: 엔진에 스키닝이 없어 ability_3.cpp 가 CPU 에서 정점을 섞는다.
  skin_<부위>.bin, skin_<부위>_glow.bin   'CUBK', 정점 수 u32, 인덱스 수 u32,
                                         정점(바인드 자세 위치3 법선3 UV2 f32), 뼈 번호 4×u16, 가중치 4×u8(/255), 인덱스 u32
  genji_anim.bin                          'CUBA', 뼈 수 u32, 클립 수 u32, 클립마다 [이름 16바이트, fps f32, 프레임 수 u32,
                                         프레임×뼈×(3×4 행 우선 f32)]. 행렬 = 바인드 정점 → 1인칭 카메라 공간(OpenGL, 미터)
  <부위>.mesh + _color.jpg _orm.jpg _normal.png   텍스처 묶음 (메쉬는 삼각형 하나짜리 자리표시. loadModel 용)
  <부위>_glow ...                         _e 발광 마스크가 켜진 삼각형을 떼어 낸 부위의 텍스처 (색 = 마스크, 코드가 초록 발광)
  shot_star.mesh, shot_star_glow.mesh    날아가는 수리검 (원점 중심, 판의 법선 = z = 날아가는 방향, 미터 그대로)
클립 이름은 DataTool 이 준 GUID 라 손목·손가락 궤적과 클립에 붙은 소리로 역할을 골랐다 (CLIPS 표, ow_glb_pose.py 단독 실행).
ORM 은 원본 _pbr 채널 뜻을 확인하지 않아서 쓰지 않고 부위마다 상수 (알베도에 아무것도 곱하지 않는다).
"""
import struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from ow_glb_pose import Glb

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube/Cube/assets/characters/genji"
MAIN = Path("C:/Users/User/source/repos/2026_ComputerGraphics_Project")   # worktree 에는 out/ 이 없다

# 부위: GLB 노드 이름 → 텍스처 (원본 textures/ 의 알베도, +1 = _n 노멀, emit = _e 발광 마스크)
PARTS = {
    "arms":  dict(node="Submesh_1.43CE7807148F51E1", tex="ow_genji_0034", emit="ow_genji_0036_e", rough=0.55, metal=0.35, size=1024),
    "blade": dict(node="Submesh_0.E5E69AE358236C24", tex="ow_genji_0016", emit="ow_genji_0018_e", rough=0.30, metal=0.90, size=1024),
    "trim":  dict(node="Submesh_1.D5B2B8B80024CE2F", tex="ow_genji_0020", emit=None, rough=0.40, metal=0.80, size=256),
    "waki":  dict(node="Submesh_0.367E4027F31CD213", tex="ow_genji_0008", emit="ow_genji_0010_e", rough=0.35, metal=0.80, size=512),
    "star":  dict(node="Submesh_0.07757FE47101EE85", tex="ow_genji_0028", emit="ow_genji_0030_e", rough=0.35, metal=0.85, size=512),
}
GLOW_MIN = 0.25          # 발광 마스크가 이보다 밝은 꼭짓점이 하나라도 있는 삼각형 = 발광 부위
GLOW_TEX = 256
FPS = 30.0

# 역할 → GLB 클립 (genji_1p.glb). 순서 = ability_3.cpp 의 enum Clip
CLIPS = [
    ("idle",        "000000002439"),   # 수리검 대기 (0.5초, 거의 정지, 반복)
    ("throw",       "00000000242E"),   # 좌클 수리검 (손가락 튕김 0.27초)
    ("fan",         "000000003645"),   # 우클 부채꼴 (같은 꼴, 손가락이 두 배 크게)
    ("deflect_in",  "00000000342C"),   # 튕겨내기 시작: 수리검 손 → 와키자시 가로
    ("deflect",     "000000003576"),   # 튕겨내기 유지 (반복)
    ("deflect_out", "000000003555"),   # 튕겨내기 끝 (칼 넣는 소리 2D90 이 붙어 있다)
    ("ult_draw",    "0000000033F1"),   # 용검 뽑기 (외침 16DC + 칼 소리 2D90/2D92)
    ("ult_idle",    "00000000124B"),   # 용검 대기 (반복)
    ("swing_a",     "000000001259"),   # 용검 베기: 왼쪽에서
    ("swing_b",     "00000000125C"),   # 용검 베기: 오른쪽에서 (번갈아)
    ("dash",        "00000000249F"),   # 질풍참: 대기 → 오른쪽으로 베고 → 대기 (소리 2D90/2D92)
]


def write_skin(path, P, N, UV, J, W, idx):
    used = np.unique(idx)
    remap = np.full(len(P), -1, np.int64)
    remap[used] = np.arange(len(used))
    v = np.hstack([P[used], N[used], UV[used]]).astype("<f4")
    w = np.round(W[used] * 255).astype(np.int64)
    w[np.arange(len(w)), w.argmax(1)] += 255 - w.sum(1)       # 합이 정확히 255
    data = (b"CUBK" + struct.pack("<II", len(v), len(idx)) + v.tobytes() + J[used].astype("<u2").tobytes() +
            w.astype("u1").tobytes() + remap[idx].astype("<u4").tobytes())
    path.write_bytes(data)
    return len(data)


def write_mesh(path, P, N, UV, idx):
    used = np.unique(idx)
    remap = np.full(len(P), -1, np.int64)
    remap[used] = np.arange(len(used))
    v = np.hstack([P[used], N[used], UV[used]]).astype("<f4")
    data = b"CUBM" + struct.pack("<II", len(v), len(idx)) + v.tobytes() + remap[idx].astype("<u4").tobytes()
    path.write_bytes(data)
    return len(data)


def placeholder(path):
    P = np.array([[0, 0, 0], [0.001, 0, 0], [0, 0.001, 0]], float)
    return write_mesh(path, P, np.tile([0, 0, 1.0], (3, 1)), np.zeros((3, 2)), np.arange(3))


def save_tex(name, color, normal, rough, metal):
    color.save(OUT / f"{name}_color.jpg", quality=88)
    Image.new("RGB", (4, 4), (255, int(rough * 255), int(metal * 255))).save(OUT / f"{name}_orm.jpg", quality=95)
    normal.save(OUT / f"{name}_normal.png", optimize=True)
    return sum((OUT / f"{name}{s}").stat().st_size for s in ("_color.jpg", "_orm.jpg", "_normal.png")) + placeholder(OUT / f"{name}.mesh")


def glow_split(mask, uv, idx):
    """삼각형마다 꼭짓점 셋 + 무게중심 UV 에서 마스크를 읽어 발광 여부"""
    t = idx.reshape(-1, 3)
    if mask is None:
        return t.ravel(), t[:0].ravel()
    h, w = mask.shape
    lit = np.zeros(len(t), bool)
    for p in [uv[t[:, k]] for k in range(3)] + [uv[t].mean(1)]:
        x = (np.mod(p[:, 0], 1.0) * w).astype(int).clip(0, w - 1)
        y = (np.mod(p[:, 1], 1.0) * h).astype(int).clip(0, h - 1)
        lit |= mask[y, x] > GLOW_MIN
    return t[~lit].ravel(), t[lit].ravel()


def main():
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else next(
        p for p in (ROOT / "out/ow_genji", MAIN / "out/ow_genji", OUT / "raw/ow_genji") if p.exists())
    tex = src / "textures"
    OUT.mkdir(parents=True, exist_ok=True)
    for old in list(OUT.glob("*.mesh")) + list(OUT.glob("*.bin")) + list(OUT.glob("*.jpg")) + list(OUT.glob("*.png")):
        old.unlink()
    glb = Glb(src / "anim/genji_1p.glb")
    g = glb.g
    total = 0

    # 뼈 묶음: 부위가 쓰는 스킨들의 뼈를 한 줄로 (스킨마다 역바인드 행렬이 달라 (스킨, 뼈) 쌍마다 한 칸)
    node_of = {n.get("name"): i for i, n in enumerate(g["nodes"])}
    skins, offset = {}, 0
    for p in PARTS.values():
        s = g["nodes"][node_of[p["node"]]]["skin"]
        if s not in skins:
            skins[s] = offset
            offset += len(g["skins"][s]["joints"])
    palette = []   # (노드, 역바인드)
    for s, off in sorted(skins.items(), key=lambda kv: kv[1]):
        sk = g["skins"][s]
        ibm = glb.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        palette += [(j, ibm[k]) for k, j in enumerate(sk["joints"])]

    # 부위: 텍스처 + 스킨 메쉬
    masks = {}
    for name, p in PARTS.items():
        s = p["size"]
        color = Image.open(tex / f"{p['tex']}.png").convert("RGB").resize((s, s), Image.LANCZOS)
        nidx = int(p["tex"][-4:]) + 1
        normal = Image.open(tex / f"ow_genji_{nidx:04d}_n.png").convert("RGB").resize((s, s), Image.LANCZOS)
        total += save_tex(name, color, normal, p["rough"], p["metal"])
        masks[name] = None
        if p["emit"]:
            e = Image.open(tex / f"{p['emit']}.png").convert("L")
            masks[name] = np.asarray(e, float) / 255.0
            g_im = e.resize((GLOW_TEX, GLOW_TEX), Image.LANCZOS).convert("RGB")
            total += save_tex(name + "_glow", g_im, Image.new("RGB", (4, 4), (128, 128, 255)), 1.0, 0.0)

        nd = g["nodes"][node_of[p["node"]]]
        prim = g["meshes"][nd["mesh"]]["primitives"][0]
        at = prim["attributes"]
        P, N, UV = glb.acc(at["POSITION"]), glb.acc(at["NORMAL"]), glb.acc(at["TEXCOORD_0"])
        J = glb.acc(at["JOINTS_0"]).astype(np.int64) + skins[nd["skin"]]
        W = glb.acc(at["WEIGHTS_0"])
        W = W / np.maximum(W.sum(1, keepdims=True), 1e-9)
        idx = glb.acc(prim["indices"]).ravel().astype(np.int64)
        solid, lit = glow_split(masks[name], UV, idx)
        total += write_skin(OUT / f"skin_{name}.bin", P, N, UV, J, W, solid)
        if len(lit):
            total += write_skin(OUT / f"skin_{name}_glow.bin", P, N, UV, J, W, lit)
        print(f"  {name:6s} verts {len(P)} tris {len(solid) // 3}+{len(lit) // 3}")

    # 클립: 프레임마다 뼈 행렬 = 플립 · 카메라⁻¹ · 뼈 전역 · 역바인드
    flip = np.diag([-1.0, 1.0, -1.0, 1.0])     # OW 카메라 (+z 앞) → OpenGL 시선 (-z 앞), y 축 180°
    cam = node_of["Camera"]
    blob = b"CUBA" + struct.pack("<II", len(palette), len(CLIPS))
    for role, clip in CLIPS:
        a = glb.anims[clip]
        dur = max(float(glb.acc(s["input"]).max()) for s in a["samplers"])
        frames = max(2, int(round(dur * FPS)) + 1)
        mats = []
        for f in range(frames):
            G = glb.globals(clip, min(f / FPS, dur))
            V = flip @ np.linalg.inv(G[cam])
            mats.append(np.stack([(V @ G[j] @ ibm)[:3, :4] for j, ibm in palette]))
        mats = np.asarray(mats, "<f4")
        blob += role.encode().ljust(16, b"\0") + struct.pack("<fI", FPS, frames) + mats.tobytes()
        print(f"  clip {role:11s} {clip} {dur:.2f}s {frames} frames")
    (OUT / "genji_anim.bin").write_bytes(blob)
    total += len(blob)

    # 날아가는 수리검: 손에 든 수리검(대기 자세)을 원점 중심, 가장 얇은 축 = z 로 돌린다
    for name, mat, P, N, uv, idx in glb.posed_meshes(CLIPS[0][1], 0.0):
        if name == PARTS["star"]["node"]:
            c = (P.min(0) + P.max(0)) / 2
            _, _, vt = np.linalg.svd(P - c, full_matrices=False)
            B = np.stack([vt[0], vt[1], np.cross(vt[0], vt[1])])
            Q = (P - c) @ B.T
            Q -= (Q.min(0) + Q.max(0)) / 2
            solid, lit = glow_split(masks["star"], uv, idx)
            total += write_mesh(OUT / "shot_star.mesh", Q, N @ B.T, uv, solid)
            total += write_mesh(OUT / "shot_star_glow.mesh", Q, N @ B.T, uv, lit)
            print(f"  shot   size {np.ptp(Q, 0).round(3)}")

    # 코드의 기준점 확인용: 대기 자세의 손 수리검, 튕겨내기 자세의 와키자시 가운데 (카메라 공간)
    for clip_role, part in (("idle", "star"), ("deflect", "waki")):
        clip = dict(CLIPS)[clip_role]
        G = glb.globals(clip, 0.0)
        V = flip @ np.linalg.inv(G[cam])
        for name, mat, P, N, uv, idx in glb.posed_meshes(clip, 0.0):
            if name == PARTS[part]["node"]:
                Q = P @ V[:3, :3].T + V[:3, 3]
                print(f"  {clip_role} {part} centre {((Q.min(0) + Q.max(0)) / 2).round(3)}")
    print(f"bake_genji OK {total / 1e6:.2f} MB, {len(palette)} bones -> {OUT}")


if __name__ == "__main__":
    main()
