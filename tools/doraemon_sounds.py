"""능력 5 도라에몽 소리: Unity AI(ElevenLabs SFX V3) 원본 wav → assets/sounds/doraemon/*.wav (치이카와와 같은 다듬기).
앞 무음 자르기 · 80 Hz 아래 걷기 · 끝 60 ms 페이드(반복 소리는 빼고) · 봉우리 -1 dBFS · 44.1 kHz 모노 16비트.
실행: python -E tools/doraemon_sounds.py
"""
import wave
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "Cube/Cube/assets/characters/doraemon/raw/snd"
OUT = ROOT / "Cube/Cube/assets/sounds/doraemon"
LOOPS = {"copter"}


def read(p):
    with wave.open(str(p)) as w:
        sr, ch, n = w.getframerate(), w.getnchannels(), w.getnframes()
        x = np.frombuffer(w.readframes(n), np.int16).astype(np.float32) / 32768
    return x.reshape(-1, ch).mean(1), sr


def process(x, sr, loop):
    if sr != 44100:
        x = np.interp(np.arange(0, len(x), sr / 44100), np.arange(len(x)), x)
        sr = 44100
    if not loop:
        on = np.nonzero(np.abs(x) > 0.02 * np.abs(x).max())[0]
        x = x[max(0, on[0] - int(0.005 * sr)):]
    a = 1 / (1 + 2 * np.pi * 80 / sr)   # 1차 고역 통과
    y = np.empty_like(x)
    prev_x = prev_y = 0.0
    for i, v in enumerate(x):
        prev_y = a * (prev_y + v - prev_x)
        prev_x = v
        y[i] = prev_y
    if not loop:
        f = int(0.06 * sr)
        y[-f:] *= np.linspace(1, 0, f)
    return y * (10 ** (-1 / 20) / np.abs(y).max()), sr


OUT.mkdir(parents=True, exist_ok=True)
for p in sorted(SRC.glob("*.wav")):
    y, sr = process(*read(p), p.stem in LOOPS)
    with wave.open(str(OUT / p.name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes((y * 32767).astype(np.int16).tobytes())
    print(p.stem, "%.2f s" % (len(y) / sr))
