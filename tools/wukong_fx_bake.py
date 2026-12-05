"""능력 13 손오공 이펙트 텍스처 굽기: 마블 라이벌즈 VFX 텍스처(out/marvel_rivals/wukong_fx, git 제외) → assets/characters/wukong/fx_atlas.png
  python -I tools/wukong_fx_bake.py

원본 뽑기 (tools/mr_extract, 키·매핑은 ABILITIES.md "1 캡틴" 절):
  dotnet mr_extract.dll tex Marvel/Content/Marvel/VFX/Textures/Common/<아래 경로> out/marvel_rivals/wukong_fx[/tr]

한 장 2048×2048 RGBA 아틀라스. RGB = 색(가면 텍스처는 흰색), A = 모양. ability_13.cpp 의 FX_FS 가 아래 자리를 그대로 쓴다:
  (0,0)-(1024,1024)       puff   Smoke/T_Blast_4_001_FP_M        4×4 만화 구름 터짐 (연기·흙먼지·근두운 뭉게)
  (1024,0)-(2048,512)     flash  Flash/T_Flash_13_301_FP_M       4×2 뾰족 섬광 (맞힘)
  (1024,512)-(1536,1024)  ring   Rings/T_Ring_13_310_M           가시 돋친 충격 고리
  (1536,512)-(2048,640)   streak Trails/T_Trail_13_301_M         혜성 줄 (불똥·빛기둥·찌르기, 머리가 왼쪽)
  (0,1024)-(1024,1280)    slash  Trails/T_Trail_13_311_M         물결 기운 띠 (봉 잔상)
  (0,1280)-(1024,1536)    cloud  Chinoiserie/T_Cloud_13_003_D    상서구름 (근두운 몸통, 색 그대로)
"""
import subprocess
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube/Cube/assets/characters/wukong/fx_atlas.png"


def main_checkout():
    common = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"], text=True).strip()
    return Path(common).parent


SRC = main_checkout() / "out/marvel_rivals/wukong_fx"


def mask(name, size, box=None, shade=False):
    """가면 텍스처: 원본 R(=밝기)과 A 를 곱해 모양으로, 색은 흰색 (shade 면 RGB 에 R 음영을 남기고 A 만 모양)"""
    im = Image.open(SRC / name).convert("RGBA")
    if box: im = im.crop(box)
    a = np.asarray(im.resize(size, Image.LANCZOS)).astype(np.float32) / 255
    out = np.ones(a.shape, np.float32)
    if shade:
        out[..., :3] = a[..., :1]
        out[..., 3] = a[..., 3]
    else:
        out[..., 3] = a[..., 0] * a[..., 3]
    return out


def color(name, size, box=None):
    im = Image.open(SRC / name).convert("RGBA")
    if box: im = im.crop(box)
    return np.asarray(im.resize(size, Image.LANCZOS)).astype(np.float32) / 255


def main():
    atlas = np.zeros((2048, 2048, 4), np.float32)

    def put(x, y, img):
        atlas[y:y + img.shape[0], x:x + img.shape[1]] = img

    put(0, 0, mask("T_Blast_4_001_FP_M.png", (1024, 1024), shade=True))
    put(1024, 0, mask("T_Flash_13_301_FP_M.png", (1024, 512)))
    put(1024, 512, mask("T_Ring_13_310_M.png", (512, 512)))
    put(1536, 512, mask("tr/T_Trail_13_301_M.png", (512, 128)))
    put(0, 1024, mask("tr/T_Trail_13_311_M.png", (1024, 256)))
    cloud = color("T_Cloud_13_003_D.png", (1024, 256), (270, 60, 1780, 450))     # 구름만 잘라 4:1 로
    cloud[..., 3] = np.clip(cloud[..., 3] / 0.8, 0, 1)                           # 원본 알파 최대 0.8 → 1
    put(0, 1280, cloud)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(atlas, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(OUT, optimize=True)
    print("wrote", OUT, OUT.stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
