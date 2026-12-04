"""포털 막 썸네일 만들기.

Cube/Cube 에서:  ..\\x64\\Release\\Cube.exe --thumbs      (방 27칸 × 시점 5개 thumb_NN_k.ppm, HUD·손·포털 없음)
그다음:           python ..\\..\\tools\\portal_thumbs.py   (칸마다 고른 시점 → 가운데 정사각형 256px → assets/portal_thumbs/NN.jpg, ppm 은 지운다)
칸 몇 개만 다시 찍으려면 --thumbs 5 12 처럼 칸 번호를 준다.

시점 (tests.cpp tourStep): 0 바닥 가운데 앞, 1 바닥 구석, 2 중간 높이 구석, 3 천장 근처, 4 -x 포털로 들어와 선 자리.
기본은 4 (넘어가면 처음 보이는 장면). 4 가 어둡거나 비어 보이는 칸만 아래 표로 바꾼다.
"""
import glob
import os
import re

from PIL import Image

SIZE = 256
PICK = {0: 0, 2: 0, 7: 0, 12: 1, 17: 0, 19: 2, 24: 1}

os.makedirs('assets/portal_thumbs', exist_ok=True)
cells = sorted({int(re.search(r'thumb_(\d+)_\d\.ppm', p).group(1)) for p in glob.glob('thumb_*_*.ppm')})
for cell in cells:
    src = f'thumb_{cell:02d}_{PICK.get(cell, 4)}.ppm'
    im = Image.open(src).convert('RGB')
    w, h = im.size
    s = min(w, h)
    im = im.crop(((w - s) // 2, (h - s) // 2, (w + s) // 2, (h + s) // 2)).resize((SIZE, SIZE), Image.LANCZOS)
    out = f'assets/portal_thumbs/{cell:02d}.jpg'
    im.save(out, quality=85)
    print(out, '<-', src)
for p in glob.glob('thumb_*_*.ppm'):
    os.remove(p)
