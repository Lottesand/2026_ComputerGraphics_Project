"""능력 6 야스오 에셋 굽기: LoL 에서 뽑은 OBJ/PNG → 게임 파일 (Cube/Cube/assets/characters/yasuo/)

원본: out/lol_yasuo/ (tools/lol_champ_export.py, tools/weapon_from_obj.py 결과. git 제외)
실행: python tools/yasuo_bake.py [원본 폴더]       결과 한 줄: [yasuo] OK ...

  yasuo_sword.mesh / _color.jpg / _orm.jpg / _normal.png   손에 든 검 (loadModel 형식, 손잡이 가운데 원점, 날 끝 +Y)
  vfx/<이름>.mesh                                           효과 메쉬 (같은 CUBM 형식, 법선은 0)
  vfx/<이름>.png                                            효과 텍스처 (원본 그대로 복사, 가산 혼합용)

고를 것은 아래 상수 표만 고친다. 메쉬·텍스처가 어느 기술에 쓰이는지는 ABILITIES.md 의 능력 6 절.
"""
import shutil, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"C:\Users\User\source\repos\2026_ComputerGraphics_Project\out\lol_yasuo")
OUT = ROOT / "Cube" / "Cube" / "assets" / "characters" / "yasuo"

SWORD_ROUGHNESS, SWORD_METAL = 0.32, 0.85
VFX_MESHES = [
    "yasuo_w_windwall_mesh",            # 바람 장막 앞면
    "yasuo_w_windwall_behind_mesh",     # 바람 장막 뒷면
    "yasuo_base_e_big_tonado_shape",    # 회오리 고리
    "Yasuo_basic_attack_mesh_01",       # 좌클 베기 호
    "Yasuo_base_R_sword_wind2",         # 공중 연속 베기 검풍
    "yasuo_base_e_dash_afterimage",     # 돌진 잔상
]
VFX_TEXTURES = [
    "Yasuo_Basic_attack_trail",         # 베기 호 (알파만)
    "Yasuo_base_Q_wind_hit_flash",      # 맞은 자리 번쩍
    "Yasuo_Q_sword",                    # 찌르기 검기, 충전된 칼날
    "Yasuo_base_Q_tonado_wind_cas",     # 회오리 바람
    "Yasuo_base_E_tonado",              # 회오리 안쪽 안개
    "Yasuo_Q_tornado_blast",            # 회오리 중심 번쩍
    "Yasuo_W_windwall_main_02",         # 장막 바람결
    "Yasuo_w_wind_wall_mult",           # 장막 겹 무늬
    "Yasuo_base_W_windwall_groud_crack_alpha",   # 장막 바닥 금 (알파만)
    "Yasuo_base_E_dash_afterimage",     # 돌진 잔상
    "Yasuo_base_E_dash_white",          # 돌진 줄기
    "Yasuo_E_dash_flash",               # 돌진 끝 번쩍
    "Yasuo_base_r_wind_blast",          # 공중 베기 검풍
    "Yasuo_Base_R_land_exp_ring",       # 공중 베기 고리
    "Yasuo_base_R_hit_flash_tar_2",     # 공중 베기 타격
]


def read_obj(path):
    P, T, N, faces = [], [], [], []
    for line in path.read_text().splitlines():
        s = line.split()
        if not s: continue
        if s[0] == "v": P.append(list(map(float, s[1:4])))
        elif s[0] == "vt": T.append(list(map(float, s[1:3])))
        elif s[0] == "vn": N.append(list(map(float, s[1:4])))
        elif s[0] == "f":
            c = [tuple(int(x) - 1 if x else -1 for x in (w.split("/") + ["", ""])[:3]) for w in s[1:]]
            faces += [(c[0], c[i], c[i + 1]) for i in range(1, len(c) - 1)]
    return np.array(P, np.float32), np.array(T, np.float32), np.array(N, np.float32), faces


def write_mesh(obj, dst, normals):
    P, T, N, faces = read_obj(obj)
    key, verts, idx = {}, [], []
    for tri in faces:
        for p, t, n in tri:
            k = (p, t, n)
            if k not in key:
                key[k] = len(verts)
                uv = T[t] if t >= 0 else (0.0, 1.0)
                nor = N[n] if (normals and n >= 0) else (0.0, 0.0, 0.0)
                verts.append([*P[p], *nor, uv[0], 1.0 - uv[1]])     # OBJ 의 v 를 되돌린다: 텍스처 첫 줄 = v 0 (model.cpp 와 같음)
            idx.append(key[k])
    v = np.array(verts, np.float32)
    if normals and not len(N):      # 법선이 없으면 면 법선을 모아서
        acc = np.zeros((len(v), 3), np.float32)
        tri = np.array(idx, np.int64).reshape(-1, 3)
        fn = np.cross(v[tri[:, 1], :3] - v[tri[:, 0], :3], v[tri[:, 2], :3] - v[tri[:, 0], :3])
        for c in range(3): np.add.at(acc, tri[:, c], fn)
        v[:, 3:6] = acc / np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-9)
    i = np.array(idx, np.uint32)
    dst.write_bytes(b"CUBM" + struct.pack("<II", len(v), i.size) + v.tobytes() + i.tobytes())
    return len(i) // 3


def main():
    (OUT / "vfx").mkdir(parents=True, exist_ok=True)
    tris = write_mesh(SRC / "weapon" / "yasuo_sword.obj", OUT / "yasuo_sword.mesh", True)
    color = Image.open(SRC / "weapon" / "yasuo_0.png").convert("RGB")
    if max(color.size) > 1024: color.thumbnail((1024, 1024))
    color.save(OUT / "yasuo_sword_color.jpg", quality=90)
    Image.new("RGB", (4, 4), (255, int(255 * SWORD_ROUGHNESS), int(255 * SWORD_METAL))).save(OUT / "yasuo_sword_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "yasuo_sword_normal.png")
    for name in VFX_MESHES:
        tris += write_mesh(SRC / "vfx" / "meshes" / f"{name}.obj", OUT / "vfx" / f"{name}.mesh", False)
    for name in VFX_TEXTURES:
        shutil.copyfile(SRC / "vfx" / "textures" / f"{name}.png", OUT / "vfx" / f"{name}.png")
    size = sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file() and "raw" not in f.parts)
    print(f"[yasuo] OK sword+{len(VFX_MESHES)} meshes {tris} tris, {len(VFX_TEXTURES)} textures, {size / 1024:.0f} KB -> {OUT}")


main()
