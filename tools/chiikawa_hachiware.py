"""능력 12 동료 하치와레: 같이 쓰는 흰 몸(body)에 원작 머리 무늬를 칠해 body_hachi 로 굽는다

  python -E tools/chiikawa_hachiware.py      Cube/Cube/assets/characters/chiikawa/body.* → body_hachi.*

무늬 (원작): 머리 위와 옆은 파랑, 이마 가운데로 흰 ㅅ 자 갈래가 올라가 정수리에서 닫힌다. 눈·볼이 있는 얼굴과 몸은 흰색.
메쉬 좌표 (bake_model 결과): 얼굴 +Z, 키 -0.5..0.5, 눈 높이 y ≈ 0.08.
텍스처의 텍셀마다 그 자리의 3D 위치를 UV 공간 삼각형 래스터로 구해 무늬 함수로 칠한다.
"""
import shutil, struct
from pathlib import Path
import numpy as np
from PIL import Image

D = Path(__file__).resolve().parent.parent / "Cube" / "Cube" / "assets" / "characters" / "chiikawa"
BLUE = np.array([96, 150, 214], float)


def blue_at(p):
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    front = np.clip((z + 0.05) / 0.25, 0, 1)                    # 0 뒤 → 1 앞
    lower = (1 - front) * 0.0 + front * (0.17 - 0.13 * np.clip(np.abs(x) / 0.38, 0, 1) ** 2)
    wedge = (z > 0.0) & (np.abs(x) < 0.15 * np.clip((0.47 - y) / 0.30, 0, 1))   # 흰 ㅅ 자 갈래, 위로 갈수록 좁다
    return (y > lower) & ~wedge


def main():
    b = (D / "body.mesh").read_bytes()
    nv, ni = struct.unpack("<II", b[4:12])
    v = np.frombuffer(b[12:12 + nv * 32], "<f4").reshape(-1, 8)
    idx = np.frombuffer(b[12 + nv * 32:], "<u4").reshape(-1, 3)
    img = np.asarray(Image.open(D / "body_color.jpg").convert("RGB"), float)
    h, w = img.shape[:2]
    mask = np.zeros((h, w), bool)
    soft = np.zeros((h, w))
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
    # 텍스처 원래 명암(주름·그늘)은 살리고 색만 파랑으로: 밝기 비율을 곱한다
    lum = img.mean(-1, keepdims=True) / 235.0
    out = img.copy()
    out[mask] = np.clip(BLUE * lum[mask], 0, 255)
    Image.fromarray(out.astype(np.uint8)).save(D / "body_hachi_color.jpg", format="JPEG", quality=92)
    shutil.copy(D / "body.mesh", D / "body_hachi.mesh")
    shutil.copy(D / "body_orm.jpg", D / "body_hachi_orm.jpg")
    shutil.copy(D / "body_normal.png", D / "body_hachi_normal.png")
    print("hachiware texels", int(mask.sum()), "of", int(soft.sum()))


if __name__ == "__main__":
    main()
