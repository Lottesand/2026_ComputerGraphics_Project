"""마인크래프트 OBJ(아이템 스프라이트·박스 UV 몸) → 게임용 모델 파일 (model.cpp 가 읽는 형식, bake_model.py 와 같다)
  <이름>.mesh        'CUBM', 정점 수, 인덱스 수, 정점(위치3 법선3 UV2, float32), 인덱스(u32)
  <이름>_color.jpg   색 텍스처. 확장자만 jpg 이고 속은 PNG (WIC 가 내용으로 형식을 고른다) → 16px 픽셀이 손실 없이 남는다
  <이름>_orm.jpg     거칠게, 금속 아님        <이름>_normal.png  평평
면을 텍셀 한 칸 = 사각형 하나로 자른다. 투명 텍셀(알파 < 128)은 버리고 UV 는 텍셀 가운데. 그래서
  - 셰이더에 알파 버림이 없어도 아이템 스프라이트·겉옷 층의 빈 칸이 뚫린다
  - GL_NEAREST 로 봐도 텍셀 경계에서 이웃 색이 번지지 않는다
UV 폭이 0 인 면(스프라이트 옆면, 이미 텍셀 가운데 UV)은 그대로 둔다.
몸은 뼈 그룹(OBJ 의 g)마다 따로 굽고 원점을 그 뼈의 피벗(<모델>_bones.json)에 둔다. 코드가 피벗에서 돌린다.

python tools/bake_mc_obj.py --src <out/mc_assets 폴더>      맨 아래 JOBS 표를 모두 굽는다 (능력 4 스티브)
"""
import argparse, io, json, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube/Cube/assets/characters/steve"
ALPHA_CUT = 128

# (게임 이름, 원본 OBJ, 그룹들 또는 None(전부), 원점: "center" 상자 가운데 / "sprite" 아이템 16px 정사각형 가운데
#  (활 당김 단계를 바꿔도 제자리) / "pivot" 첫 그룹의 뼈 피벗)
JOBS = [
    ("diamond_sword", "diamond_sword/models/diamond_sword.obj", None, "sprite"),
    ("bow", "bow/models/bow.obj", None, "sprite"),
    ("bow_pulling_0", "bow/models/bow_pulling_0.obj", None, "sprite"),
    ("bow_pulling_1", "bow/models/bow_pulling_1.obj", None, "sprite"),
    ("bow_pulling_2", "bow/models/bow_pulling_2.obj", None, "sprite"),
    ("arrow", "bow/models/arrow.obj", None, "sprite"),
    ("golden_apple", "golden_apple/models/golden_apple.obj", None, "sprite"),
    ("tnt", "tnt/models/tnt.obj", None, "center"),
    ("steve_arm", "steve/models/steve.obj", ["rightArm", "rightSleeve"], "pivot"),
    ("golem_body", "iron_golem/models/iron_golem.obj", ["body"], "pivot"),
    ("golem_head", "iron_golem/models/iron_golem.obj", ["head"], "pivot"),
    ("golem_arm0", "iron_golem/models/iron_golem.obj", ["arm0"], "pivot"),
    ("golem_arm1", "iron_golem/models/iron_golem.obj", ["arm1"], "pivot"),
    ("golem_leg0", "iron_golem/models/iron_golem.obj", ["leg0"], "pivot"),
    ("golem_leg1", "iron_golem/models/iron_golem.obj", ["leg1"], "pivot"),
] + [  # TNT 폭발 파티클 (원작 explosion 스프라이트 16장). PNG 를 주면 앞면 한 장짜리 평면 (두께 없음, 빌보드용)
    (f"explosion_{i}", f"tnt/textures/particle/explosion_{i}.png", None, "sprite") for i in range(16)
]


def read_mtl(path):
    mats, cur = {}, None
    for line in path.read_text().splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "newmtl":
            cur = p[1]
        elif p[0] == "map_Kd" and cur:
            mats[cur] = (path.parent / p[1]).resolve()
    return mats


def read_obj(path):
    V, VT, faces, mats = [], [], [], {}
    group, mtl = "", ""
    for line in path.read_text().splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "v":
            V.append([float(x) for x in p[1:4]])
        elif p[0] == "vt":
            VT.append([float(x) for x in p[1:3]])
        elif p[0] == "g":
            group = p[1] if len(p) > 1 else ""
        elif p[0] == "usemtl":
            mtl = p[1]
        elif p[0] == "mtllib":
            mats.update(read_mtl(path.parent / p[1]))
        elif p[0] == "f":
            idx = [(int(t.split("/")[0]) - 1, int(t.split("/")[1]) - 1) for t in p[1:]]
            prev = faces[-1] if faces else None
            # 사각형을 (a b c)(a c d) 삼각형 둘로 쪼갠 내보내기(아이템 OBJ)는 다시 사각형으로 붙인다
            if (prev and len(idx) == 3 and len(prev[2]) == 3 and prev[:2] == (group, mtl) and
                    idx[0] == prev[2][0] and idx[1] == prev[2][2]):
                faces[-1] = (group, mtl, prev[2] + [idx[2]])
            else:
                faces.append((group, mtl, idx))
    return np.array(V), np.array(VT), faces, mats


def bleed(im):
    """투명 텍셀의 RGB 를 이웃 불투명 색으로 채운다 (밉맵이 검게 물들지 않게)"""
    a = np.asarray(im).astype(np.float64)
    rgb, known = a[..., :3].copy(), a[..., 3] >= ALPHA_CUT
    for _ in range(4):
        if known.all():
            break
        acc, cnt = np.zeros_like(rgb), np.zeros(known.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            k = np.roll(known, (dy, dx), (0, 1))
            acc += np.roll(rgb, (dy, dx), (0, 1)) * k[..., None]
            cnt += k
        new = ~known & (cnt > 0)
        rgb[new] = acc[new] / cnt[new, None]
        known = known | new
    return Image.fromarray(rgb.astype(np.uint8), "RGB")


def flat_sprite(png):
    """PNG 한 장 → XY 평면 0..1 사각형 하나 (앞 = +Z)"""
    V = np.array([[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0]], float)
    VT = np.array([[0, 0], [1, 0], [1, 1], [0, 1]], float)
    return V, VT, [("", "img", [(k, k) for k in range(4)])], {"img": png}


def bake(name, obj, groups, origin, out):
    V, VT, faces, mats = flat_sprite(obj) if obj.suffix == ".png" else read_obj(obj)
    faces = [f for f in faces if groups is None or f[0] in groups]
    if not faces:
        sys.exit(f"{name}: 면 없음 ({groups})")
    # 재질 텍스처를 가로로 이어 한 장으로 (TNT 위·아래·옆)
    used = list(dict.fromkeys(f[1] for f in faces))
    imgs = [Image.open(mats[m]).convert("RGBA") for m in used]
    W, H = sum(i.width for i in imgs), max(i.height for i in imgs)
    atlas = Image.new("RGBA", (W, H))
    xoff = {}
    x = 0
    for m, im in zip(used, imgs):
        atlas.paste(im, (x, 0))
        xoff[m] = (x, im.width, im.height)
        x += im.width
    alpha = np.asarray(atlas)[..., 3]

    def texel(m, uv):     # OBJ UV(v 위로) → 아틀라스 픽셀 좌표 (x 오른쪽, y 아래)
        ox, w, h = xoff[m]
        return np.array([ox + uv[0] * w, (1.0 - uv[1]) * h])

    P, N, U, I = [], [], [], []

    def emit(pts, uvs, n):
        base = len(P)
        P.extend(pts); N.extend([n] * len(pts)); U.extend(uvs)
        for k in range(1, len(pts) - 1):
            I.extend([base, base + k, base + k + 1])

    cut = kept = 0
    for g, m, idx in faces:
        pos = V[[i for i, _ in idx]]
        tx = np.array([texel(m, VT[t]) for _, t in idx])
        n = np.zeros(3)     # Newell 법선 (면 감기 방향 그대로)
        for k in range(len(pos)):
            a, b = pos[k], pos[(k + 1) % len(pos)]
            n += [(a[1] - b[1]) * (a[2] + b[2]), (a[2] - b[2]) * (a[0] + b[0]), (a[0] - b[0]) * (a[1] + b[1])]
        n /= max(np.linalg.norm(n), 1e-12)
        lo, hi = tx.min(0), tx.max(0)
        Td = np.array([tx[1] - tx[0], tx[2] - tx[0]]).T
        if len(idx) == 4 and (hi - lo).min() > 0.999 and abs(np.linalg.det(Td)) > 1e-9:
            A = np.array([pos[1] - pos[0], pos[2] - pos[0]]).T @ np.linalg.inv(Td)   # 텍셀 좌표 → 위치 (아핀)
            area = sum(tx[k][0] * tx[(k + 1) % 4][1] - tx[(k + 1) % 4][0] * tx[k][1] for k in range(4))
            for iy in range(int(np.floor(lo[1] + 1e-6)), int(np.ceil(hi[1] - 1e-6))):
                for ix in range(int(np.floor(lo[0] + 1e-6)), int(np.ceil(hi[0] - 1e-6))):
                    if alpha[iy % H, ix % W] < ALPHA_CUT:
                        cut += 1
                        continue
                    c = [(ix, iy), (ix + 1, iy), (ix + 1, iy + 1), (ix, iy + 1)]
                    if area < 0:
                        c = c[::-1]
                    pts = [pos[0] + A @ (np.array(q, float) - tx[0]) for q in c]
                    uv = [((ix + 0.5) / W, (iy + 0.5) / H)] * 4
                    emit(pts, uv, n)
                    kept += 1
        else:
            cx, cy = np.clip(tx.mean(0).astype(int), 0, [W - 1, H - 1])
            if alpha[cy, cx] < ALPHA_CUT:
                cut += 1
                continue
            emit(list(pos), [(t[0] / W, t[1] / H) for t in tx], n)
            kept += 1

    pos, nor, uv = np.array(P), np.array(N), np.array(U)
    if origin == "pivot":
        bones = json.loads(obj.with_name(obj.stem + "_bones.json").read_text())["bone_pivots"]
        pos -= np.array(bones[groups[0]])
    elif origin == "sprite":
        pos -= np.array([0.5, 0.5, 0.0])
    else:
        pos -= (pos.min(0) + pos.max(0)) / 2
    verts = np.hstack([pos, nor, uv]).astype("<f4")
    idx = np.array(I, "<u4")
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(verts), idx.size) + verts.tobytes() + idx.tobytes())
    buf = io.BytesIO()
    bleed(atlas).save(buf, "PNG", optimize=True)
    (out / f"{name}_color.jpg").write_bytes(buf.getvalue())
    Image.new("RGB", (4, 4), (255, 235, 0)).save(out / f"{name}_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(out / f"{name}_normal.png")
    size = pos.max(0) - pos.min(0)
    print(f"  {name:14s} quads {kept:5d} (cut {cut:4d}) tex {W}x{H} size {size[0]:.3f} x {size[1]:.3f} x {size[2]:.3f}")
    return len(verts)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", default=str(ROOT / "out/mc_assets"), help="mc_assets_collect.py 결과 폴더")
    ap.add_argument("--out", default=str(OUT))
    a = ap.parse_args()
    src, out = Path(a.src), Path(a.out)
    if not src.is_dir():
        sys.exit(f"원본 폴더 없음: {src}")
    total = sum(bake(n, src / o, g, org, out) for n, o, g, org in JOBS)
    kb = sum(f.stat().st_size for f in out.iterdir()) / 1024
    print(f"bake_mc_obj OK {len(JOBS)} models verts {total} files {kb:.0f} KB -> {out}")


if __name__ == "__main__":
    main()
