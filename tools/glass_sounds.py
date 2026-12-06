"""적 맞음·죽음 소리(유리 깨짐): ElevenLabs SFX v2 원본 mp3(raw/sounds/glass/glassN.mp3, 커밋 안 함) → assets/sounds/enemy/glassN.wav.
다듬기는 도라에몽 소리와 같다 (앞 무음 자르기 · 80 Hz 고역 통과 · 끝 페이드 · -1 dBFS · 44.1 kHz 모노 16비트). 1.2초 넘으면 자른다.
실행: python -E tools/glass_sounds.py
"""
import sys, wave
from pathlib import Path
import numpy as np
import soundfile as sf

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from doraemon_sounds import process

SRC = ROOT / "raw/sounds/glass"
OUT = ROOT / "Cube/Cube/assets/sounds/enemy"

for p in sorted(SRC.glob("glass*.mp3")):
    x, sr = sf.read(str(p), dtype="float32", always_2d=True)
    y, sr = process(x.mean(1), sr, False)
    n = int(1.2 * sr)
    if len(y) > n:
        y = y[:n]
        f = int(0.15 * sr)
        y[-f:] *= np.linspace(1, 0, f)
    with wave.open(str(OUT / (p.stem + ".wav")), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
        w.writeframes((np.clip(y, -1, 1) * 32767).astype(np.int16).tobytes())
    print(p.stem, f"{len(y) / sr:.2f}s")
