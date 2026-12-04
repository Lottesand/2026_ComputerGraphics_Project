"""능력 9 포: Meshy 주먹 팔 GLB → assets/characters/po/fist (ABILITIES.md "능력 9 포")

  python -E tools/po_bake.py     raw/meshy/po/model2/model.glb (커밋 안 함) → Cube/Cube/assets/characters/po/fist.*
bake_model.py 로 구운 뒤 색 텍스처만 손본다: Meshy 털 텍스처는 거의 검정에 자글자글한 잡음이라 게임 조명에서
주먹이 검은 덩어리로 뭉개진다. 잡음을 흐리고 어두운 털을 영화 속 포처럼 짙은 회색으로 올려 손가락 굴곡이 보이게 한다.
"""
import os, subprocess, sys
import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT = os.path.join(REPO, "Cube", "Cube", "assets", "characters", "po")
subprocess.run([sys.executable, "-E", os.path.join(HERE, "bake_model.py"), os.path.join(REPO, "raw", "meshy", "po", "model2", "model.glb"),
                "--name", "fist", "--out", OUT, "--tex", "1024"], check=True)
path = os.path.join(OUT, "fist_color.jpg")
img = Image.open(path).convert("RGB")
soft = np.asarray(img.filter(ImageFilter.GaussianBlur(2.5)), np.float32) / 255
orig = np.asarray(img, np.float32) / 255
fur = np.clip(1.0 - orig.max(axis=2, keepdims=True) * 3.0, 0, 1)        # 어두운 털일수록 1 (붕대는 0)
mix = orig * (1 - fur) + soft * fur
lifted = 0.20 + 0.80 * mix ** 0.7                                        # 검정 → 짙은 회색, 밝은 곳은 그대로에 가깝게
out = mix * (1 - fur) + lifted * np.array([1.0, 0.95, 0.9]) * fur          # 방 조명이 푸르러서 털은 살짝 따뜻하게
Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8)).save(path, format="JPEG", quality=92)
print("po_bake OK", path)
