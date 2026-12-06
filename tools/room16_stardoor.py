"""방 16 정문을 막는 별 문 모델: 원작 성 안 텍스처의 나무 문짝 + 별 문 별을 합쳐 쌍문 한 장으로, 2 x 2 x 1m 상자에 입힌다.
  → Cube/Cube/assets/rooms/16/stardoor.mesh, _color.jpg, _orm.jpg, _normal.png (model.cpp 형식, tools/bake_model.py 와 같음)
실행: python -I tools/room16_stardoor.py <문짝 png> <별 png>
  원작 텍스처는 예전 성 안 에셋에 있다: git show c636e2d~1:Cube/Cube/assets/rooms/16/inside_t25.png (문짝 32x64),
                                         git show c636e2d~1:Cube/Cube/assets/rooms/16/inside_t29.png (별 32x32)
"""
import struct, sys
from pathlib import Path
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "Cube" / "Cube" / "assets" / "rooms" / "16"
panel = Image.open(sys.argv[1]).convert("RGB")      # 문짝 한 쪽
star = Image.open(sys.argv[2]).convert("RGBA")      # 갈색 바탕의 노란 별

# 쌍문: 왼쪽 문짝 + 좌우 뒤집은 오른쪽 문짝 (64x64), 가운데에 별을 두 문에 걸쳐 크게
w, h = panel.size
door = Image.new("RGB", (w * 2, h))
door.paste(panel, (0, 0))
door.paste(panel.transpose(Image.FLIP_LEFT_RIGHT), (w, 0))
s = int(h * 0.62)
st = star.resize((s, s), Image.NEAREST)
door.paste(st, ((w * 2 - s) // 2, (h - s) // 2 - h // 16))
door = door.resize((512, 512), Image.NEAREST)      # 원작처럼 픽셀 그대로 크게
door.save(OUT / "stardoor_color.jpg", quality=95)
Image.new("RGB", (4, 4), (255, 230, 0)).save(OUT / "stardoor_orm.jpg")      # G 거칠기 높게, 금속 0
Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "stardoor_normal.png")

# 상자 2 x 2 x 1 (가운데 원점). 면마다 UV 0~1 (앞 +z 가 마당 쪽). 정점: 위치3 법선3 UV2
V, I = [], []
X, Y, Z = 1.0, 1.0, 0.5
faces = [((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (-1, 0, 0), (0, 1, 0)),
         ((1, 0, 0), (0, 0, -1), (0, 1, 0)), ((-1, 0, 0), (0, 0, 1), (0, 1, 0)),
         ((0, 1, 0), (1, 0, 0), (0, 0, -1)), ((0, -1, 0), (1, 0, 0), (0, 0, 1))]
for n, u, v in faces:
    base = len(V)
    for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        p = [n[k] * (X, Y, Z)[k] + a * u[k] * (X, Y, Z)[k] + b * v[k] * (X, Y, Z)[k] for k in range(3)]
        V.append(p + list(n) + [(a + 1) / 2, 1 - (b + 1) / 2])
    I += [base, base + 1, base + 2, base, base + 2, base + 3]
with open(OUT / "stardoor.mesh", "wb") as f:
    f.write(b"CUBM" + struct.pack("<II", len(V), len(I)))
    for v in V:
        f.write(struct.pack("<8f", *v))
    f.write(struct.pack("<%dI" % len(I), *I))
print("stardoor:", len(V), "verts")
