"""능력 12 동료 하치와레: 같이 쓰는 흰 몸(body)에 원작 머리 무늬를 칠해 body_hachi 로 굽는다

  python -E tools/chiikawa_hachiware.py      Cube/Cube/assets/characters/chiikawa/body.* → body_hachi.*

무늬 (원작 피규어 사진): 파랑은 머리 위 뚜껑만, 이마 가운데가 흰 둥근 혹으로 솟는다. 머리는 크게·몸은 작게 메쉬를 늘인다.
메쉬 좌표 (bake_model 결과): 얼굴 +Z, 키 -0.5..0.5, 눈 높이 y ≈ 0.08.
텍스처의 텍셀마다 그 자리의 3D 위치를 UV 공간 삼각형 래스터로 구해 무늬 함수로 칠한다.
"""
import shutil, struct
from pathlib import Path
import numpy as np
from PIL import Image

D = Path(__file__).resolve().parent.parent / "Cube" / "Cube" / "assets" / "characters" / "chiikawa"
BLUE = np.array([52, 138, 222], float)       # 사진의 진한 하늘색


def blue_at(p):
    """사용자가 준 원작 피규어 사진 기준: 파랑은 머리 위 뚜껑만. 옆 경계는 눈보다 한참 위(y≈0.32)에서 바깥으로 살짝 처지고,
    가운데는 흰 이마가 둥근 혹처럼 위로 솟는다(반폭 0.10, 높이 0.09). 뒤통수도 같은 높이."""
    x, y = p[..., 0], p[..., 1]
    edge = 0.33 - 0.04 * np.clip(np.abs(x) / 0.40, 0, 1) ** 2
    bump = np.sqrt(np.clip(1 - (x / 0.10) ** 2, 0, 1)) * 0.09 * (p[..., 2] > 0)
    return y > edge + bump


def warp(pos):
    """머리는 크게, 몸은 작게 (사진: 머리 폭이 몸의 약 1.6배). y 는 그대로 두고 xz 만 키를 따라 늘이고 줄인다"""
    t = np.clip((pos[:, 1] + 0.18) / 0.20, 0, 1)
    t = t * t * (3 - 2 * t)
    k = 0.70 + (1.24 - 0.70) * t
    out = pos.copy()
    out[:, 0] *= k
    out[:, 2] *= k
    return out


def normals(pos, idx):
    # UV 이음매에서 갈라진 같은 자리 정점끼리 법선을 합쳐야 면이 각져 보이지 않는다
    _, weld = np.unique(np.round(pos, 4), axis=0, return_inverse=True)
    weld = weld.reshape(-1)
    n = np.zeros((weld.max() + 1, 3))
    f = np.cross(pos[idx[:, 1]] - pos[idx[:, 0]], pos[idx[:, 2]] - pos[idx[:, 0]])
    for k in range(3):
        np.add.at(n, weld[idx[:, k]], f)
    n = n[weld]
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def main():
    b = (D / "body.mesh").read_bytes()
    nv, ni = struct.unpack("<II", b[4:12])
    v = np.frombuffer(b[12:12 + nv * 32], "<f4").reshape(-1, 8)
    idx = np.frombuffer(b[12 + nv * 32:], "<u4").reshape(-1, 3)
    img = np.asarray(Image.open(D / "body_color.jpg").convert("RGB"), float)
    h, w = img.shape[:2]
    mask = np.zeros((h, w), bool)
    soft = np.zeros((h, w))
    where = np.full((h, w, 3), np.nan)
    for tri in idx:
        P, T = v[tri, :3], v[tri, 6:8] * [w, h]
        x0, y0 = np.floor(T.min(0) - 1).astype(int)
        x1, y1 = np.ceil(T.max(0) + 1).astype(int)
        xs, ys = np.meshgrid(np.arange(max(x0, 0), min(x1, w - 1) + 1), np.arange(max(y0, 0), min(y1, h - 1) + 1))
        q = np.stack([xs + 0.5, ys + 0.5], -1)
        a, bb, c = T
        den = (bb[1] - c[1]) * (a[0] - c[0]) + (c[0] - bb[0]) * (a[1] - c[1])
        if abs(den) < 1e-9:
            continue
        l0 = ((bb[1] - c[1]) * (q[..., 0] - c[0]) + (c[0] - bb[0]) * (q[..., 1] - c[1])) / den
        l1 = ((c[1] - a[1]) * (q[..., 0] - c[0]) + (a[0] - c[0]) * (q[..., 1] - c[1])) / den
        l2 = 1 - l0 - l1
        inside = (l0 > -0.08) & (l1 > -0.08) & (l2 > -0.08)        # 조금 넘쳐 칠해 UV 이음매가 하얗게 안 남게
        if not inside.any():
            continue
        pos = l0[..., None] * P[0] + l1[..., None] * P[1] + l2[..., None] * P[2]
        hit = inside & blue_at(pos)
        mask[ys[hit], xs[hit]] = True
        soft[ys[inside], xs[inside]] = 1
        where[ys[inside], xs[inside]] = pos[inside]
    # 텍스처 원래 명암(주름·그늘)은 살리고 색만 파랑으로: 밝기 비율을 곱한다
    lum = img.mean(-1, keepdims=True) / 235.0
    out = img.copy()
    out[mask] = np.clip(BLUE * lum[mask], 0, 255)
    # 눈썹 점 둘 (사진: 눈 바로 위 안쪽의 작은 까만 점). 눈 위치는 얼굴 앞쪽의 까만 텍셀로 찾는다
    ok = ~np.isnan(where[..., 0])
    dark = ok & (img.mean(-1) < 70) & (where[..., 2] > 0.12) & (where[..., 1] > 0.0) & (where[..., 1] < 0.2)
    for sgn in (-1, 1):
        eye = where[dark & (np.sign(where[..., 0]) == sgn)]
        if len(eye) < 5:
            print("eye not found", sgn)
            continue
        c = np.median(eye, 0)
        brow = c + [-sgn * 0.012, 0.105, 0]
        d = (where[..., 0] - brow[0]) ** 2 / 0.016 ** 2 + (where[..., 1] - brow[1]) ** 2 / 0.013 ** 2
        out[ok & (d < 1) & (where[..., 2] > 0)] = (38, 36, 40)
        print("eye", sgn, c.round(3))
    Image.fromarray(out.astype(np.uint8)).save(D / "body_hachi_color.jpg", format="JPEG", quality=92)
    vw = v.copy()
    vw[:, :3] = warp(v[:, :3])
    nn = normals(vw[:, :3], idx.astype(np.int64))
    vw[:, 3:6] = np.where((nn * v[:, 3:6]).sum(1, keepdims=True) < 0, -nn, nn)    # 원래 법선 방향(바깥)을 따른다
    (D / "body_hachi.mesh").write_bytes(b[:12] + vw.astype("<f4").tobytes() + idx.astype("<u4").tobytes())
    shutil.copy(D / "body_orm.jpg", D / "body_hachi_orm.jpg")
    shutil.copy(D / "body_normal.png", D / "body_hachi_normal.png")
    print("hachiware texels", int(mask.sum()), "of", int(soft.sum()))


if __name__ == "__main__":
    main()
