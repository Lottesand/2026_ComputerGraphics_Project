"""배포용 zip: Cube.exe + glew32.dll + 커밋된 셰이더·에셋. 소리는 zip 안에서만 IMA ADPCM 모노(4:1)로 바꾸고 (audio.cpp 가 읽을 때 푼다), 노멀맵은 절반 해상도로. 원본 에셋은 그대로 둔다.

python tools/pack_release.py <빌드 폴더(Cube.exe 있는 곳)> <출력.zip>
"""
import os, sys, io, wave, zipfile, subprocess, warnings
warnings.filterwarnings("ignore", category=DeprecationWarning)
import audioop
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP = {".cpp", ".h", ".vcxproj", ".filters", ".user", ".slnx", ".md", ".py", ".ppm", ".txt"}
STORED = {".jpg", ".png", ".cmesh", ".glb"}     # 이미 압축된 형식


def ima_wav(path):
    with wave.open(path) as w:
        ch, sw, sr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if sw != 2: return None
    a = np.frombuffer(raw, np.int16)
    if ch == 2: a = a.reshape(-1, 2).astype(np.int32).mean(1).astype(np.int16)
    enc, _ = audioop.lin2adpcm(a.tobytes(), 2, None)
    fmt = (0x11).to_bytes(2, "little") + (1).to_bytes(2, "little") + sr.to_bytes(4, "little") + (sr // 2).to_bytes(4, "little") \
        + (1).to_bytes(2, "little") + (4).to_bytes(2, "little")
    body = b"WAVE" + b"fmt " + len(fmt).to_bytes(4, "little") + fmt + b"data" + len(enc).to_bytes(4, "little") + enc + (b"\0" if len(enc) & 1 else b"")
    return b"RIFF" + len(body).to_bytes(4, "little") + body


def half_normal(path):
    # 노멀맵은 zip 안에서만 절반 해상도 (300MB 제한). 512 이하는 그대로
    from PIL import Image
    im = Image.open(path)
    if max(im.size) <= 512: return None
    b = io.BytesIO()
    im.resize((im.width // 2, im.height // 2), Image.LANCZOS).save(b, "PNG", optimize=True)
    return b.getvalue()


def main(bin_dir, out):
    files = subprocess.run(["git", "ls-files", "Cube/Cube"], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split("\n")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in ("Cube.exe", "glew32.dll"):
            z.write(os.path.join(bin_dir, name), "Cube/" + name)
        for f in files:
            p = os.path.join(ROOT, f)
            ext = os.path.splitext(f)[1].lower()
            # assets/ 의 .txt 는 게임이 읽는 데이터 (마리오·야스오 효과, 방 18 건물 배치, 방 24 소품, 캡틴 리그)
            if not f or not os.path.isfile(p) or (ext in SKIP and not (ext == ".txt" and "/assets/" in f)): continue
            rel = f[len("Cube/Cube/"):]
            if rel.startswith(("abilities/", "Cube/")) and ext not in (".glsl", ".frag", ".vert"): continue
            data = ima_wav(p) if ext == ".wav" else half_normal(p) if ext == ".png" and "normal" in f else None
            if data: z.writestr("Cube/" + rel, data)
            else: z.write(p, "Cube/" + rel, compress_type=zipfile.ZIP_STORED if ext in STORED else zipfile.ZIP_DEFLATED)
    print(out, round(os.path.getsize(out) / 1e6, 1), "MB")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
