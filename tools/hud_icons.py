# Unity AI 로 뽑은 스킬 아이콘(Cube/Cube/assets/hud/icons/raw/*.png, 1024 투명 배경)을
# HUD 아틀라스용 128x128 흰색 + 알파로 줄인다. 내용 둘레를 잘라 정사각형 가운데에 맞춘다
import sys, glob, os
from PIL import Image

src = sys.argv[1] if len(sys.argv) > 1 else "Cube/Cube/assets/hud/icons/raw"
dst = os.path.dirname(src.rstrip("/\\"))
for path in sorted(glob.glob(os.path.join(src, "*.png"))):
    im = Image.open(path).convert("RGBA")
    r, g, b, a = im.split()
    lum = Image.merge("RGB", (r, g, b)).convert("L")
    # 흰 선만 남긴다 (어두운 그림자·테두리가 섞여 나와도 지워진다)
    alpha = Image.eval(Image.composite(lum, Image.new("L", im.size, 0), a), lambda v: v)
    alpha = Image.fromarray(__import__("numpy").minimum(__import__("numpy").array(a), __import__("numpy").array(lum)))
    box = alpha.point(lambda v: 255 if v > 24 else 0).getbbox()
    if not box:
        print("empty", path); continue
    cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
    side = max(box[2] - box[0], box[3] - box[1]) * 1.12
    crop = alpha.crop((int(cx - side / 2), int(cy - side / 2), int(cx + side / 2), int(cy + side / 2)))
    out = Image.merge("RGBA", (Image.new("L", crop.size, 255),) * 3 + (crop,)).resize((128, 128), Image.LANCZOS)
    out.save(os.path.join(dst, os.path.basename(path)))
print("ok")
