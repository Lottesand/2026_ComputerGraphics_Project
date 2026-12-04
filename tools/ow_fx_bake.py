"""OW 이펙트(.00D)에 묶인 원작 텍스처·메쉬를 게임용으로 굽는다 (트레이서 펄스 폭탄).

어느 텍스처가 어느 이펙트 것인지는 DataTool 2.25 의 DLL(TankLib)로 .00D 청크를 읽어 확인했다
(입자 ECPR → 메쉬, 셰이더 설정 ECSS → 재질 008 → 재질 데이터 0B3 → 텍스처 004). 근거 표는 ABILITIES.md.
여기서는 그 결과 표(FX)대로 텍스처를 줄이고 플립북을 한 장(아틀라스)으로 모으고, 메쉬를 .mesh 로 바꾼다.

  python -E tools/ow_fx_bake.py [한국어 추출본 Models 폴더] [OBJ 폴더]

원본 텍스처는 RGB 가 모양이고 알파는 늘 1 → 가산 혼합용이라 JPG 로 저장한다.
"""
import glob, os, re, struct, sys
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAIN = os.path.join(ROOT, "..", "..", "..") if ".claude" in ROOT else ROOT       # 워크트리면 메인 체크아웃
SRC_TEX = os.path.join(MAIN, "out/ow_unlock_ko_tracer/Heroes/트레이서/Skin/오버워치/오버워치/Models")
SRC_OBJ = os.path.join(MAIN, "Cube/Cube/assets/characters/tracer/raw/ow_tracer/models")
OUT = os.path.join(ROOT, "Cube/Cube/assets/characters/tracer/fx")
QUALITY = 90

# (게임 이름, 원본 텍스처, 한 칸 크기, 아틀라스 가로 칸 수) — 프레임이 여럿이면 가로 칸 수 × 세로로 모은다
FX = [
    ("glow",   "0000000210FD", 128, 1),   # 0153·016E 공통: 가운데 빛
    ("cone",   "000000020995", 128, 1),   # 0153·016E: 위로 뻗는 빛 기둥 (256x512 → 64x128)
    ("arcs",   "00000001D113", 128, 4),   # 0153: 전기 줄기 8프레임
    ("smoke",  "00000002097D", 64, 8),    # 0153: 연기 32프레임
    ("plasma", "00000002097E", 64, 8),    # 0153: 파란 불꽃 32프레임
    ("band",   "00000000F7D8", 512, 1),   # 0153: 고리 메쉬 D8EE/D8F1 에 감기는 띠 (1024x128 → 512x64)
    ("flare",  "0000000183A7", 128, 1),    # 0153·016E: 길쭉한 섬광
]
# (게임 이름, 원본 OBJ) — 0153 의 고리(충격파)와 구(섬광)
MESHES = [("ring", "00000000D8EE"), ("sphere", "000000000DBF")]


def frames(tex):
    fs = glob.glob(os.path.join(SRC_TEX, "*", "Textures", tex + "*.png"))
    seen = {}
    for f in fs:
        seen.setdefault(os.path.basename(f), f)
    def order(name):
        m = re.search(r"_(\d+)\.png$", name)
        return int(m.group(1)) if m else 0
    return [seen[n] for n in sorted(seen, key=order) if re.fullmatch(tex + r"(_\d+)?\.png", n)]


def bake_tex(name, tex, cell, cols):
    fs = frames(tex)
    if not fs:
        print("[skip]", name, tex, "없음")
        return
    first = Image.open(fs[0])
    w, h = first.size
    cw, ch = (cell, max(1, round(cell * h / w))) if w >= h else (max(1, round(cell * w / h)), cell)
    if len(fs) == 1:
        img = first.convert("RGB").resize((cw, ch), Image.LANCZOS)
    else:
        rows = (len(fs) + cols - 1) // cols
        img = Image.new("RGB", (cw * cols, ch * rows))
        for i, f in enumerate(fs):
            img.paste(Image.open(f).convert("RGB").resize((cw, ch), Image.LANCZOS), ((i % cols) * cw, (i // cols) * ch))
    path = os.path.join(OUT, name + ".jpg")
    img.save(path, quality=QUALITY)
    print("[tex] %-7s %s %d프레임 → %dx%d (%d KB)" % (name, tex, len(fs), img.size[0], img.size[1], os.path.getsize(path) // 1024))


def bake_mesh(name, obj):
    v, vt, vn, verts, idx, seen = [], [], [], [], [], {}
    for line in open(os.path.join(SRC_OBJ, obj + ".obj")):
        p = line.split()
        if not p:
            continue
        if p[0] == "v": v.append([float(x) for x in p[1:4]])
        elif p[0] == "vt": vt.append([float(x) for x in p[1:3]])
        elif p[0] == "vn": vn.append([float(x) for x in p[1:4]])
        elif p[0] == "f":
            corner = []
            for c in p[1:]:
                if c not in seen:
                    a = [int(x) - 1 if x else -1 for x in (c.split("/") + ["", ""])[:3]]
                    uv = vt[a[1]] if a[1] >= 0 else [0, 0]
                    n = vn[a[2]] if a[2] >= 0 else [0, 1, 0]
                    seen[c] = len(verts)
                    verts.append(v[a[0]] + n + [uv[0], 1.0 - uv[1]])      # OBJ v 뒤집기 (model.cpp 기준)
                corner.append(seen[c])
            for i in range(1, len(corner) - 1):
                idx += [corner[0], corner[i], corner[i + 1]]
    path = os.path.join(OUT, name + ".mesh")
    with open(path, "wb") as f:
        f.write(b"CUBM" + struct.pack("<II", len(verts), len(idx)))
        f.write(np.asarray(verts, "<f4").tobytes())
        f.write(np.asarray(idx, "<u4").tobytes())
    print("[mesh] %-6s %s 정점 %d 삼각형 %d (%d KB)" % (name, obj, len(verts), len(idx) // 3, os.path.getsize(path) // 1024))


def main():
    global SRC_TEX, SRC_OBJ
    if len(sys.argv) > 1: SRC_TEX = sys.argv[1]
    if len(sys.argv) > 2: SRC_OBJ = sys.argv[2]
    os.makedirs(OUT, exist_ok=True)
    for f in glob.glob(os.path.join(OUT, "*")):
        os.remove(f)
    for row in FX:
        bake_tex(*row)
    for row in MESHES:
        bake_mesh(*row)
    total = sum(os.path.getsize(f) for f in glob.glob(os.path.join(OUT, "*")))
    print("[done] %.0f KB -> %s" % (total / 1024, OUT))


if __name__ == "__main__":
    main()
