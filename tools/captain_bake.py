"""능력 1 캡틴 아메리카 에셋 굽기: 마블 라이벌즈에서 뽑은 원본(out/marvel_rivals, git 제외) → Cube/Cube/assets/characters/captain/
  python -E tools/captain_bake.py            굽기
  python -E tools/captain_bake.py --preview  굽고 나서 팔·방패를 그린 확인 그림 (out/marvel_rivals/preview_*.png)

원본 뽑기 (tools/mr_extract, CUE4Parse. 키·매핑은 ABILITIES.md "1 캡틴" 절):
  dotnet tools/mr_extract/bin/Release/net10.0/mr_extract.dll mesh <SK_1022_1022001.uasset> out/marvel_rivals/model  (방패 WP_1022001_Shield 도)

마블 라이벌즈는 3인칭이라 1인칭 팔이 없다. 기본 스킨 몸(SK_1022_1022001)에서 아래팔·장갑 손만 떼어 낸다:
  - 원본 뼈대로 손가락을 굽혀(직접 회전, 선형 블렌드 스키닝) 주먹 / 방패 손잡이 쥔 손 두 자세를 만든다.
  - 팔 공간 = 팔꿈치 원점, 팔이 -Z(화면 안), 손바닥 아래(-Y), 미터 (마리오 smg_bake.py 와 같다).
  - 수트(Body)·장갑(Equip_02) 두 재질에서 팔이 쓰는 UV 영역만 잘라 한 장(arm_tex)으로 붙인다.
결과:
  arm_r_fist, arm_r_grip, arm_l_fist .mesh (+4px 자리표시 텍스처)   팔 메쉬. 텍스처는 arm_tex 것을 코드가 빌려 쓴다
  arm_tex .mesh(자리표시 삼각형) _color.jpg _orm.jpg _normal.png    팔 텍스처 묶음
  shield .mesh + 텍스처                                              방패: 원점 중심, 앞면 +Z, 반지름 1 (shield.cpp 와 같은 꼴)
  rig.txt                                                            wrist_r/l = 팔 공간 손목 위치
  fx_trail.png, fx_hit.png                                           이펙트 텍스처 (방패 던지기 NS_102261 이 쓰는 것. 코드가 띠·섬광으로 다시 짠다)
    원본: mr_extract tex Marvel/Content/Marvel/VFX/Textures/{Characters/1022/T_Trail_6_616_M, Common/Flash/T_Flash_17_202_FP_D}.uasset out/marvel_rivals/fx
노멀은 언리얼(DirectX) → OpenGL 로 G 를 뒤집는다. ORM 은 원작 그대로 (R AO, G 거칠기, B 금속).
"""
import struct, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).parent))
from ow_glb_pose import Glb

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube/Cube/assets/characters/captain"


def main_checkout():
    """worktree 에서도 out/ 이 있는 메인 체크아웃"""
    common = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"], text=True).strip()
    return Path(common).parent


SRC = main_checkout() / "out/marvel_rivals/model/Marvel/Content/Marvel/Characters/1022/1022001"
BODY = SRC / "Meshes/SK_1022_1022001.glb"
SHIELD = SRC / "Weapons/Shield/Meshes/WP_1022001_Shield.glb"
TEX = SRC / "Texture"
ARM_MATS = {"MI_1022001_Body": "T_1022001_Body", "MI_1022001_Equip_02": "T_1022001_Equip_02"}
FINGERS = ("index", "middle", "ring", "pinky")
# 자세: 손가락 마디(01, 02, 03)를 손바닥 쪽으로 굽히는 각도(도). 엄지는 굽힌 검지(thumb_to)·중지 둘째 마디 쪽으로 돌린 뒤 02·03 을 더 굽힌다
POSES = {
    "fist": dict(f=(85, 100, 75), thumb=(0, 15, 20), thumb_to=0.7),
    "grip": dict(f=(75, 95, 65), thumb=(0, 15, 20), thumb_to=0.7),
}
BAKE = [("r", "fist"), ("r", "grip"), ("l", "fist")]
KEEP_BEHIND = 0.3       # 팔꿈치 뒤로 위팔까지 (A 자세라 팔이 곧다 → 주먹을 정면으로 뻗어도 위팔이 화면 아래 밖으로 이어진다)
ATLAS_MAX = 1024


def rot(axis, ang):
    axis = axis / np.linalg.norm(axis)
    x, y, z = axis
    c, s = np.cos(ang), np.sin(ang)
    C = 1 - c
    R = np.eye(4)
    R[:3, :3] = [[c + x*x*C, x*y*C - z*s, x*z*C + y*s], [y*x*C + z*s, c + y*y*C, y*z*C - x*s], [z*x*C - y*s, z*y*C + x*s, c + z*z*C]]
    return R


class Rig:
    def __init__(self, glb):
        self.glb = glb
        self.names = [n.get("name") for n in glb.g["nodes"]]
        self.kids = {}
        for c, p in glb.parent.items():
            self.kids.setdefault(p, []).append(c)
        self.G = glb.globals()

    def idx(self, n):
        return self.glb.byname[n]

    def p(self, G, n):
        return G[self.idx(n)][:3, 3]

    def subtree(self, i):
        out = [i]
        for c in self.kids.get(i, []):
            out += self.subtree(c)
        return out

    def palm_normal(self, G, s):
        """손바닥이 향하는 쪽 (바인드 자세 손 평면의 법선, 엄지가 있는 쪽)"""
        h = self.p(G, f"hand_{s}")
        n = np.cross(self.p(G, f"index_01_{s}") - h, self.p(G, f"pinky_01_{s}") - h)
        n /= np.linalg.norm(n)
        # 굽힌 손가락이 손바닥 쪽으로 가야 하니 손가락 끝이 이미 살짝 굽은 쪽 = 손바닥 쪽
        tip = self.p(G, f"middle_03_{s}") - self.p(G, f"middle_01_{s}")
        knuckle = self.p(G, f"middle_01_{s}") - h
        bend = tip - knuckle / np.linalg.norm(knuckle) * np.dot(tip, knuckle / np.linalg.norm(knuckle))
        return n if np.dot(n, bend) >= 0 else -n

    def pose(self, s, pose):
        G = [g.copy() for g in self.G]
        n = self.palm_normal(G, s)
        chains = [[f"{f}_0{k}_{s}" for k in (1, 2, 3)] for f in FINGERS]
        for ch in chains:
            angs = pose["f"]
            # 굽히는 축은 손가락마다 하나 (첫 마디 방향 × 손바닥 법선). 마디마다 다시 구하면 앞 마디가 굽은 뒤 축이 틀어진다
            ax = np.cross(G[self.idx(ch[1])][:3, 3] - G[self.idx(ch[0])][:3, 3], n)
            for k, j in enumerate(ch):
                i = self.idx(j)
                piv = G[i][:3, 3]
                T = np.eye(4); T[:3, 3] = piv
                Ti = np.eye(4); Ti[:3, 3] = -piv
                M = T @ rot(ax, np.radians(angs[k])) @ Ti
                for t in self.subtree(i):
                    G[t] = M @ G[t]
        # 엄지: 굽힌 검지·중지 둘째 마디 쪽으로 통째로 돌려 덮고(주먹), 끝 두 마디는 조금 더 굽힌다
        th = [self.idx(f"thumb_0{k}_{s}") for k in (1, 2, 3)]
        a = G[th[0]][:3, 3]
        tip = G[th[2]][:3, 3] * 2 - G[th[1]][:3, 3]
        tgt = (self.p(G, f"index_02_{s}") * pose["thumb_to"] + self.p(G, f"middle_02_{s}") * (1 - pose["thumb_to"]))
        cur, want = tip - a, tgt - a
        ax = np.cross(cur, want)
        ang = np.arccos(np.clip(np.dot(cur, want) / np.linalg.norm(cur) / np.linalg.norm(want), -1, 1))
        T = np.eye(4); T[:3, 3] = a
        Ti = np.eye(4); Ti[:3, 3] = -a
        M = T @ rot(ax, ang) @ Ti
        for t in self.subtree(th[0]):
            G[t] = M @ G[t]
        ax = np.cross(G[th[1]][:3, 3] - G[th[0]][:3, 3], n)
        for k in (1, 2):
            piv = G[th[k]][:3, 3]
            T = np.eye(4); T[:3, 3] = piv
            Ti = np.eye(4); Ti[:3, 3] = -piv
            M = T @ rot(ax, np.radians(pose["thumb"][k])) @ Ti
            for t in self.subtree(th[k]):
                G[t] = M @ G[t]
        return G

    def frame(self, G, s):
        """모델 공간 → 팔 공간 (팔꿈치 원점, 팔 -Z, 손바닥 -Y)"""
        e, h = self.p(G, f"lowerarm_{s}"), self.p(G, f"hand_{s}")
        z = -(h - e) / np.linalg.norm(h - e)
        n = self.palm_normal(self.G, s)
        y = -(n - z * np.dot(n, z)); y /= np.linalg.norm(y)
        x = np.cross(y, z)
        F = np.eye(4)
        F[:3, :3] = np.stack([x, y, z])
        F[:3, 3] = -F[:3, :3] @ e
        return F


def keep_bone(name, s):
    S = s.upper()
    if name is None:
        return False
    if name.endswith(f"_{s}") and (name.startswith(("lowerarm", "hand_", "upperarm")) or name.split("_")[0] in FINGERS + ("thumb",)):
        return True
    return name.startswith((f"{S}_Wrist", f"{S}_Elbow"))


def skinned(glb, G, mat_names):
    """재질 이름 → (위치, 법선, UV, 인덱스, 정점별 팔 뼈 가중치 합 계산용 (관절, 가중치))"""
    out = {}
    for ni, nd in enumerate(glb.g["nodes"]):
        if "mesh" not in nd:
            continue
        sk = glb.g["skins"][nd["skin"]]
        ibm = glb.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        J = np.stack([G[j] @ ibm[k] for k, j in enumerate(sk["joints"])])
        for p in glb.g["meshes"][nd["mesh"]]["primitives"]:
            mn = glb.g["materials"][p["material"]]["name"]
            if mn not in mat_names:
                continue
            at = p["attributes"]
            pos, nor, uv = glb.acc(at["POSITION"]), glb.acc(at["NORMAL"]), glb.acc(at["TEXCOORD_0"])
            idx = glb.acc(p["indices"]).ravel().astype(np.int64)
            jt = glb.acc(at["JOINTS_0"]).astype(np.int64)
            wt = glb.acc(at["WEIGHTS_0"])
            wt = wt / np.maximum(wt.sum(1, keepdims=True), 1e-9)
            M = np.einsum("vk,vkij->vij", wt, J[jt])
            P = np.einsum("vij,vj->vi", M[:, :3, :3], pos) + M[:, :3, 3]
            Nn = np.einsum("vij,vj->vi", np.linalg.inv(M[:, :3, :3]).transpose(0, 2, 1), nor)
            Nn /= np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)
            joints = [glb.g["nodes"][sk["joints"][k]].get("name") for k in range(len(sk["joints"]))]
            out[mn] = (P, Nn, uv, idx.reshape(-1, 3), jt, wt, joints)
    return out


def write_mesh(path, P, N, UV, tris):
    used = np.unique(tris)
    remap = np.full(len(P), -1, np.int64)
    remap[used] = np.arange(len(used))
    v = np.hstack([P[used], N[used], UV[used]]).astype("<f4")
    idx = remap[tris].ravel().astype("<u4")
    assert np.isfinite(v).all() and idx.max() < len(v)
    path.write_bytes(b"CUBM" + struct.pack("<II", len(v), len(idx)) + v.tobytes() + idx.tobytes())
    return P[used]


def dummy_tex(name):
    for suf, c in (("_color.jpg", (255, 255, 255)), ("_orm.jpg", (255, 128, 0)), ("_normal.png", (128, 128, 255))):
        Image.new("RGB", (4, 4), c).save(OUT / f"{name}{suf}")


def placeholder(name):
    write_mesh(OUT / f"{name}.mesh", np.array([[0, 0, 0], [1e-3, 0, 0], [0, 1e-3, 0]], float), np.tile([0, 0, 1.0], (3, 1)), np.zeros((3, 2)), np.array([[0, 1, 2]]))


def load_maps(stem, d="_D"):
    col = Image.open(TEX / f"{stem}{d}.png").convert("RGB")
    orm = Image.open(TEX / f"{stem}_ORM.png").convert("RGB")
    nrm = Image.open(TEX / f"{stem}_N.png").convert("RGB")
    r, g, b = nrm.split()
    nrm = Image.merge("RGB", (r, g.point(lambda v: 255 - v), b))     # DirectX → OpenGL
    size = col.size
    return [m.resize(size, Image.LANCZOS) if m.size != size else m for m in (col, orm, nrm)]


def save_maps(name, maps, size=None):
    col, orm, nrm = maps
    if size:
        col, orm, nrm = (m.resize(size, Image.LANCZOS) for m in maps)
    col.save(OUT / f"{name}_color.jpg", quality=88)
    orm.save(OUT / f"{name}_orm.jpg", quality=88)
    nrm.resize((nrm.size[0] // 2, nrm.size[1] // 2), Image.LANCZOS).save(OUT / f"{name}_normal.png", optimize=True)   # 노멀은 반 크기 (용량)


def bake_arms(preview):
    glb = Glb(BODY)
    rig = Rig(glb)
    parts = {}      # (side, pose) → {재질: (P, N, UV, tris)}
    used_uv = {m: [] for m in ARM_MATS}
    rigtxt = []
    for s, pname in BAKE:
        G = rig.pose(s, POSES[pname])
        F = rig.frame(G, s)
        sk = skinned(glb, G, ARM_MATS)
        parts[(s, pname)] = {}
        for mn, (P, N, UV, tris, jt, wt, joints) in sk.items():
            armw = (wt * np.array([keep_bone(joints[j], s) for j in range(len(joints))])[jt]).sum(1)
            Pa = P @ F[:3, :3].T + F[:3, 3]
            ok = (armw > 0.25) & (Pa[:, 2] < KEEP_BEHIND)
            t = tris[ok[tris].all(1)]
            Na = N @ F[:3, :3].T
            if s == "l":
                pass
            parts[(s, pname)][mn] = (Pa, Na, UV, t)
            used_uv[mn].append(UV[np.unique(t)])
        if pname == "fist":
            w = F @ G[rig.idx(f"hand_{s}")]
            rigtxt.append(f"wrist_{s} " + " ".join(f"{v:.5f}" for v in w[:3, 3]))
    # UV 영역만 잘라 붙이기 (가로로 이어 붙인다)
    crops, x = {}, 0
    maps = {mn: load_maps(st) for mn, st in ARM_MATS.items()}
    for mn in ARM_MATS:
        uv = np.vstack(used_uv[mn])
        W, H = maps[mn][0].size
        u0, v0 = np.floor(uv.min(0) * [W, H]).astype(int) - 8
        u1, v1 = np.ceil(uv.max(0) * [W, H]).astype(int) + 8
        u0, v0, u1, v1 = max(u0, 0), max(v0, 0), min(u1, W), min(v1, H)
        crops[mn] = (u0, v0, u1, v1, x, W, H)
        x += u1 - u0
    AW, AH = x, max(c[3] - c[1] for c in crops.values())
    atlas = [Image.new("RGB", (AW, AH), c) for c in ((128, 128, 128), (255, 200, 0), (128, 128, 255))]
    for mn, (u0, v0, u1, v1, ax, W, H) in crops.items():
        for k in range(3):
            atlas[k].paste(maps[mn][k].crop((u0, v0, u1, v1)), (ax, 0))
    k = min(1.0, ATLAS_MAX / max(AW, AH))
    size = (int(AW * k) // 4 * 4, int(AH * k) // 4 * 4)
    save_maps("arm_tex", atlas, size)
    placeholder("arm_tex")
    shots = []
    for (s, pname), mats in parts.items():
        P, N, UV, T, off = [], [], [], [], 0
        for mn, (Pa, Na, uv, t) in mats.items():
            u0, v0, u1, v1, ax, W, H = crops[mn]
            nu = np.c_[(uv[:, 0] * W - u0 + ax) / AW, (uv[:, 1] * H - v0) / AH]
            P.append(Pa); N.append(Na); UV.append(nu); T.append(t + off); off += len(Pa)
        P, N, UV, T = np.vstack(P), np.vstack(N), np.vstack(UV), np.vstack(T)
        name = f"arm_{s}_{pname}"
        kept = write_mesh(OUT / f"{name}.mesh", P, N, UV, T)
        dummy_tex(name)
        print(f"{name}: {len(T)} tris, z {kept[:, 2].min():.3f} .. {kept[:, 2].max():.3f}, x {kept[:, 0].min():.3f} .. {kept[:, 0].max():.3f}")
        shots.append((name, P, N, UV, T))
    (OUT / "rig.txt").write_text("\n".join(rigtxt) + "\n")
    print("atlas", size, "rig", rigtxt)
    return shots, atlas


def bake_shield():
    glb = Glb(SHIELD)
    G = glb.globals()
    sk = skinned(glb, G, {"MI_1022001_VibraniumShield_Weapon"})
    P, N, UV, T = sk["MI_1022001_VibraniumShield_Weapon"][:4]
    P = P[np.unique(T)] if False else P
    c = (P[np.unique(T)].min(0) + P[np.unique(T)].max(0)) / 2
    P = P - c
    # 판의 법선 = 가장 얇은 축 (PCA 마지막). 앞면(볼록한 쪽) = 가운데가 튀어나온 쪽
    _, _, Vt = np.linalg.svd(P[np.unique(T)], full_matrices=False)
    z = Vt[2]
    rim = np.linalg.norm(P - np.outer(P @ z, z), axis=1)
    centre = P[rim < rim.max() * 0.15] @ z
    if centre.mean() < (P[rim > rim.max() * 0.8] @ z).mean():
        z = -z
    x = Vt[0] - z * np.dot(Vt[0], z); x /= np.linalg.norm(x)
    y = np.cross(z, x)
    R = np.stack([x, y, z])
    P = P @ R.T
    N = N @ R.T
    P /= np.linalg.norm(P[:, :2], axis=1).max()     # 반지름 1
    kept = write_mesh(OUT / "shield.mesh", P, N, UV, T)
    save_maps("shield", load_maps("T_1022001_VibraniumShield_Weapon", "_01_D"), (1024, 1024))
    print(f"shield: {len(T)} tris, z {kept[:, 2].min():.3f} .. {kept[:, 2].max():.3f}")
    return ("shield", P, N, UV, T)


def bake_fx():
    fx = main_checkout() / "out/marvel_rivals/fx"
    Image.open(fx / "T_Trail_6_616_M.png").convert("RGB").resize((128, 128), Image.LANCZOS).save(OUT / "fx_trail.png", optimize=True)
    Image.open(fx / "T_Flash_17_202_FP_D.png").convert("RGBA").resize((256, 256), Image.LANCZOS).save(OUT / "fx_hit.png", optimize=True)


def render(path, P, N, UV, T, tex, view):
    """확인용: 정사영 + 깊이 정렬 다각형 + 텍스처 색 × 램버트"""
    W = 512
    P = P.copy()
    P[np.setdiff1d(np.arange(len(P)), np.unique(T))] = P[T[0, 0]]     # 안 쓰는 정점은 범위에서 뺀다
    V = P @ view[:3, :3].T
    lo, hi = V[:, :2].min(0), V[:, :2].max(0)
    k = (W - 20) / max(hi - lo)
    xy = (V[:, :2] - lo) * k + 10
    xy[:, 1] = W - xy[:, 1]
    tx = np.asarray(tex.convert("RGB"), float)
    th, tw = tx.shape[:2]
    im = Image.new("RGB", (W, W), (40, 44, 52))
    d = ImageDraw.Draw(im)
    Nv = N @ view[:3, :3].T
    order = np.argsort(V[T].mean(1)[:, 2])
    L = np.array([0.3, 0.5, 0.8]); L /= np.linalg.norm(L)
    for t in T[order]:
        uv = UV[t].mean(0)
        col = tx[int(np.clip(uv[1], 0, 1) * (th - 1)), int(np.clip(uv[0], 0, 1) * (tw - 1))]
        lam = 0.35 + 0.65 * max(0.0, float(Nv[t].mean(0) @ L))
        d.polygon([tuple(xy[i]) for i in t], fill=tuple(int(c * lam) for c in col))
    im.save(path)


def main():
    if not BODY.exists():
        sys.exit(f"원본 없음: {BODY}")
    OUT.mkdir(parents=True, exist_ok=True)
    shots, atlas = bake_arms("--preview" in sys.argv)
    sh = bake_shield()
    bake_fx()
    if "--preview" in sys.argv:
        pv = main_checkout() / "out/marvel_rivals"
        side = np.array([[0, 0, 1, 0], [0, 1, 0, 0], [-1, 0, 0, 0], [0, 0, 0, 1]], float)   # 옆에서 (팔 -Z 가 화면 왼쪽)
        top = np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0], [0, 0, 0, 1]], float)    # 위에서
        for name, P, N, UV, T in shots:
            render(pv / f"preview_{name}_side.png", P, N, UV, T, atlas[0], side)
            render(pv / f"preview_{name}_top.png", P, N, UV, T, atlas[0], top)
        render(pv / "preview_shield.png", *sh[1:], Image.open(OUT / "shield_color.jpg"), np.eye(4))
    total = sum(f.stat().st_size for f in OUT.iterdir())
    print(f"captain assets {total / 1024:.0f} KB -> {OUT}")


if __name__ == "__main__":
    main()
