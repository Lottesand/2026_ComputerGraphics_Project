"""능력 11 배틀그라운드 소리: Unity AI(ElevenLabs Sound Effects V3) 로 만든 wav → 엔진용 wav.
원본: Cube/Cube/assets/sounds/pubg/raw/*.wav (커밋 안 함, 프롬프트는 같은 폴더 gen.sh·gen2.sh 와 ABILITIES.md)
결과: Cube/Cube/assets/sounds/pubg/<이름>.wav (shot_1..3 → shot1..3, 엔진이 변형 하나를 고른다)
실행: python -E tools/pubg_sounds.py
"""
import os, sys, wave
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sound_convert import process, write_wav

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Cube", "Cube", "assets", "sounds", "pubg")
# 원본 이름: (엔진 이름, 최대 초)
TABLE = {"shot_1": ("shot1", 1.1), "shot_2": ("shot2", 1.1), "shot_3": ("shot3", 1.1), "bolt": ("bolt", 0.9),
         "reload": ("reload", 1.5), "pin": ("pin", 0.6), "explode": ("explode", 1.5), "heal": ("heal", 1.5), "cloak": ("cloak", 0.9)}

for src, (name, sec) in TABLE.items():
    with wave.open(os.path.join(DIR, "raw", src + ".wav")) as w:
        sr, ch, sw = w.getframerate(), w.getnchannels(), w.getsampwidth()
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2" if sw == 2 else "<i4").astype(np.float32)
    x = x.reshape(-1, ch).mean(axis=1) / (32768.0 if sw == 2 else 2147483648.0)
    y, rate = process(x, sr, {"max": sec, "rate": 44100})
    write_wav(os.path.join(DIR, name + ".wav"), y, rate)
    print(name, sr, ch, "%.2fs" % (len(y) / rate))
