"""기본 총소리·웹스윙 소리: Unity AI(ElevenLabs SFX v3) 원본 mp3(raw/sounds/base/*.mp3, 커밋 안 함) → assets/sounds/base/*.wav.
다듬기는 유리 소리와 같다 (doraemon_sounds.process). 0.8초 넘으면 자른다.
실행: python -E tools/base_sounds.py
"""
import sys, wave
from pathlib import Path
import numpy as np
import soundfile as sf

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from doraemon_sounds import process

SRC = ROOT / "raw/sounds/base"
OUT = ROOT / "Cube/Cube/assets/sounds/base"

for p in sorted(SRC.glob("*.mp3")):
    x, sr = sf.read(str(p), dtype="float32", always_2d=True)
    y, sr = process(x.mean(1), sr, False)
    n = int(0.8 * sr)
    if len(y) > n:
        y = y[:n]
        f = int(0.12 * sr)
        y[-f:] *= np.linspace(1, 0, f)
    with wave.open(str(OUT / (p.stem + ".wav")), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
        w.writeframes((np.clip(y, -1, 1) * 32767).astype(np.int16).tobytes())
    print(p.stem, f"{len(y) / sr:.2f}s")
