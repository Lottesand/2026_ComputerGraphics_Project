"""능력 3 겐지 에셋 굽기: 사용자가 뽑은 원본(out/ow_genji, git 제외) → Cube/Cube/assets/characters/genji/
  python -E tools/bake_genji.py [원본 폴더]     (기본: <저장소>/out/ow_genji, 없으면 assets/characters/genji/raw/ow_genji)

엔진에 뼈대 애니메이션이 없어서, anim/genji_1p.glb 의 클립 몇 개를 한 순간 자세로 굳혀 1인칭 손 메쉬로 쓴다
(tools/ow_glb_pose.py). 휘두르기·던지기 움직임은 ability_3.cpp 가 이 자세들 위에 변환으로 붙인다.

부위(GLB 재질) 하나 = 텍스처 한 벌. 자세마다 메쉬만 따로 둔다:
  <부위>.mesh + _color.jpg + _orm.jpg + _normal.png   텍스처 묶음 (메쉬는 삼각형 하나짜리 자리표시. loadModel 용)
  <자세>_<부위>.mesh                                  그 자세의 메쉬 (ability_3.cpp 가 읽고 위 텍스처를 빌린다)
  <부위>_glow ...                                     _e 발광 마스크가 켜진 삼각형만 떼어 낸 부위 (색 = 마스크, 코드에서 초록 발광 재질)
  shot.mesh + 텍스처                                  날아가는 수리검 (원점 중심, 얇은 축 = y, 미터 그대로)
자세 메쉬 좌표 = 1인칭 카메라 공간 (OpenGL 시선 -z, 오른쪽 +x, 위 +y, 미터). OW 카메라(+z 앞)를 y 축으로 180° 돌린 것.
ORM 은 원본 _pbr 채널 뜻을 확인하지 않아서 쓰지 않고 부위마다 상수 (알베도에 아무것도 곱하지 않는다).
"""
import io, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from ow_glb_pose import Glb

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube/Cube/assets/characters/genji"
MAIN = Path("C:/Users/User/source/repos/2026_ComputerGraphics_Project")   # worktree 에는 out/ 이 없다

# GLB 재질 번호 → 부위. tex = 원본 textures/ 의 알베도 이름 (GLB 에 든 것과 같은 그림, _n 노멀과 _e 발광이 짝)
PARTS = {
    4: dict(name="arms", tex="ow_genji_0034", emit="ow_genji_0036_e", rough=0.55, metal=0.35, size=1024),
    1: dict(name="blade", tex="ow_genji_0016", emit="ow_genji_0018_e", rough=0.30, metal=0.90, size=1024),
    3: dict(name="star", tex="ow_genji_0028", emit="ow_genji_0030_e", rough=0.35, metal=0.85, size=512),
}
GLOW_MIN = 0.25          # 발광 마스크가 이보다 밝은 꼭짓점이 하나라도 있는 삼각형 = 발광 부위
GLOW_TEX = 256           # 발광 부위 색 텍스처 (마스크) 한 변

# 자세: (클립 GUID, 시각 초, 부위). 클립 이름은 DataTool 이 준 GUID 라 손목 위치를 찍어서 골랐다 (ow_glb_pose.py 단독 실행)
POSES = {
    "idle":    ("00000000240E", 0.0, ["arms", "star"]),     # 수리검 대기: 오른손에 수리검
    "deflect": ("00000000342B", 0.0, ["arms", "blade"]),    # 튕겨내기: 칼을 가로로
    "ult":     ("00000000124B", 0.0, ["arms", "blade"]),    # 용검 대기: 두 손으로 앞을 겨눔
    "swing_a": ("000000001259", 0.0, ["arms", "blade"]),    # 용검 베기 시작 (화면 왼쪽 위)
    "swing_b": ("000000001259", 0.17, ["arms", "blade"]),   # 용검 베기 가운데
}
SHOT_MESH = "Submesh_0.07757FE47101EE85"   # 손에 든 수리검 메쉬 (재질 3). 날아가는 수리검도 이것


def write_mesh(path, P, N, UV, idx):
    if len(idx) == 0:
        return 0
    used = np.unique(idx)
    remap = np.full(len(P), -1, np.int64)
    remap[used] = np.arange(len(used))
    v = np.hstack([P[used], N[used], UV[used]]).astype("<f4")
    i = remap[idx].astype("<u4")
    assert np.isfinite(v).all()
    data = b"CUBM" + struct.pack("<II", len(v), i.size) + v.tobytes() + i.tobytes()
    path.write_bytes(data)
    return len(data)


def placeholder(path):
    P = np.array([[0, 0, 0], [0.001, 0, 0], [0, 0.001, 0]], float)
    return write_mesh(path, P, np.tile([0, 0, 1.0], (3, 1)), np.zeros((3, 2)), np.arange(3))


def save_tex(name, color, normal, rough, metal):
    sizes = 0
    color.save(OUT / f"{name}_color.jpg", quality=88)
    Image.new("RGB", (4, 4), (255, int(rough * 255), int(metal * 255))).save(OUT / f"{name}_orm.jpg", quality=95)
    normal.save(OUT / f"{name}_normal.png", optimize=True)
    for s in ("_color.jpg", "_orm.jpg", "_normal.png"):
        sizes += (OUT / f"{name}{s}").stat().st_size
    return sizes


def glow_split(mask, uv, idx):
    """삼각형마다 꼭짓점 셋 + 무게중심 UV 에서 마스크를 읽어 발광 여부"""
    h, w = mask.shape
    t = idx.reshape(-1, 3)
    pts = [uv[t[:, k]] for k in range(3)] + [uv[t].mean(1)]
    lit = np.zeros(len(t), bool)
    for p in pts:
        x = (np.mod(p[:, 0], 1.0) * w).astype(int).clip(0, w - 1)
        y = (np.mod(p[:, 1], 1.0) * h).astype(int).clip(0, h - 1)
        lit |= mask[y, x] > GLOW_MIN
    return t[~lit].ravel(), t[lit].ravel()


def main():
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else next(
        p for p in (ROOT / "out/ow_genji", MAIN / "out/ow_genji", OUT / "raw/ow_genji") if p.exists())
    tex = src / "textures"
    OUT.mkdir(parents=True, exist_ok=True)
    glb = Glb(src / "anim/genji_1p.glb")
    total = 0

    # 부위 텍스처
    masks = {}
    for m, p in PARTS.items():
        s = p["size"]
        color = Image.open(tex / f"{p['tex']}.png").convert("RGB").resize((s, s), Image.LANCZOS)
        nidx = int(p["tex"][-4:]) + 1
        normal = Image.open(tex / f"ow_genji_{nidx:04d}_n.png").convert("RGB").resize((s, s), Image.LANCZOS)
        total += save_tex(p["name"], color, normal, p["rough"], p["metal"]) + placeholder(OUT / f"{p['name']}.mesh")
        e = Image.open(tex / f"{p['emit']}.png").convert("L")
        masks[m] = np.asarray(e, float) / 255.0
        g = e.resize((GLOW_TEX, GLOW_TEX), Image.LANCZOS).convert("RGB")
        total += save_tex(p["name"] + "_glow", g, Image.new("RGB", (4, 4), (128, 128, 255)), 1.0, 0.0)
        total += placeholder(OUT / f"{p['name']}_glow.mesh")

    flip = np.diag([-1.0, 1.0, -1.0])     # OW 카메라 (+z 앞) → OpenGL 시선 (-z 앞)
    cam = glb.byname["Camera"]
    for pose, (clip, t, parts) in POSES.items():
        C = np.linalg.inv(glb.globals(clip, t)[cam])
        R = flip @ C[:3, :3]
        T = flip @ C[:3, 3]
        acc = {}
        for name, mat, P, N, uv, idx in glb.posed_meshes(clip, t):
            if name.endswith(".001") or mat not in PARTS or PARTS[mat]["name"] not in parts:
                continue     # .001 = 등에 멘 칼 같은 3인칭용 사본
            acc.setdefault(mat, []).append((P @ R.T + T, N @ R.T, uv, idx))
        line = []
        for mat, items in acc.items():
            off = np.cumsum([0] + [len(i[0]) for i in items])[:-1]
            P = np.vstack([i[0] for i in items]); N = np.vstack([i[1] for i in items])
            UV = np.vstack([i[2] for i in items]); idx = np.concatenate([i[3] + o for i, o in zip(items, off)])
            solid, lit = glow_split(masks[mat], UV, idx)
            nm = PARTS[mat]["name"]
            total += write_mesh(OUT / f"{pose}_{nm}.mesh", P, N, UV, solid)
            total += write_mesh(OUT / f"{pose}_{nm}_glow.mesh", P, N, UV, lit)
            line.append(f"{nm} {len(solid) // 3}+{len(lit) // 3} {P[idx].min(0).round(2)}..{P[idx].max(0).round(2)}")
        print(f"  {pose:8s} {clip}@{t:.2f}: " + ", ".join(line))

    # 날아가는 수리검: 손에 든 수리검을 원점 중심, 가장 얇은 축 = y 로 돌린다
    for name, mat, P, N, uv, idx in glb.posed_meshes("00000000240E", 0.0):
        if name == SHOT_MESH:
            c = (P.min(0) + P.max(0)) / 2
            _, _, vt = np.linalg.svd(P - c, full_matrices=False)
            B = np.stack([vt[0], vt[2], np.cross(vt[0], vt[2])])   # 가장 넓은 축 x, 가장 얇은 축 y
            Q = (P - c) @ B.T
            Q -= (Q.min(0) + Q.max(0)) / 2
            NN = N @ B.T
            solid, lit = glow_split(masks[3], uv, idx)
            total += write_mesh(OUT / "shot_star.mesh", Q, NN, uv, solid)
            total += write_mesh(OUT / "shot_star_glow.mesh", Q, NN, uv, lit)
            print(f"  shot     size {np.ptp(Q, 0).round(3)} tris {len(solid) // 3}+{len(lit) // 3}")
    print(f"bake_genji OK {total / 1e6:.2f} MB -> {OUT}")


if __name__ == "__main__":
    main()
