"""능력 8 프로존 소리: Unity AI 로 만든 wav → 엔진용 wav.
원본: Cube/Cube/assets/sounds/frozone/raw/*.wav (커밋 안 함, 프롬프트는 ABILITIES.md "프로존 소리")
결과: Cube/Cube/assets/sounds/frozone/<이름>.wav (vo_q1, vo_q2 → playSound("frozone/vo_q") 가 하나를 고른다)
실행: python -E tools/frozone_sounds.py
"""
import os, sys, wave
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sound_convert import process, write_wav, resample

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Cube", "Cube", "assets", "sounds", "frozone")
SFX = dict(rate=32000)      # 효과음: 32 kHz (능력 하나 1 MB 예산)
VO = dict(rate=22050)       # 대사·신음: 22 kHz
# 원본 이름: (옵션, 반복 소리면 (쓸 구간 시작 초, 이음매 겹침 초))
TABLE = {
    "spray": (SFX, (1.5, 0.25)),      # 앞 1.5초는 약하게 줄었다 커지는 꼴이라 뒤 반만 쓴다
    "skate": (SFX, (0.0, 0.3)),
    "form": ({**SFX, "max": 0.7}, None), "wall": ({**SFX, "max": 0.9}, None), "shard": ({**SFX, "max": 0.5}, None),
    "shatter": ({**SFX, "max": 0.8}, None), "freeze": ({**SFX, "max": 0.8}, None), "wave": ({**SFX, "max": 2.0}, None),
    "empty": ({**SFX, "max": 0.7}, None), "drink": ({**SFX, "max": 1.4}, None),
    "hurt1": ({**VO, "max": 0.6}, None), "hurt2": ({**VO, "max": 0.6}, None), "death": ({**VO, "max": 1.6}, None),
    "vo_q1": ({**VO, "max": 1.5}, None), "vo_q2": ({**VO, "max": 2.0}, None),
    "vo_freeze": ({**VO, "max": 1.6}, None), "vo_drink": ({**VO, "max": 2.7}, None),
}


def read(path):
    with wave.open(path) as w:
        sr, ch, sw = w.getframerate(), w.getnchannels(), w.getsampwidth()
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float32) / 32768.0
    return x.reshape(-1, ch).mean(axis=1), sr


def loop(x, sr, start, overlap):
    """끝 overlap 초를 처음에 겹쳐 섞어서, 끝에서 처음으로 돌아갈 때 이음매가 안 들리게"""
    x = x[int(start * sr):]
    n = int(overlap * sr)
    fade = np.linspace(0, 1, n, dtype=np.float32)
    head = x[:n] * fade + x[-n:] * (1 - fade)
    return np.concatenate([head, x[n:-n]])


total = 0
for src, (opt, lp) in TABLE.items():
    path = os.path.join(DIR, "raw", src + ".wav")
    if not os.path.exists(path):
        print("없음", src); continue
    x, sr = read(path)
    if lp:
        # 반복 소리는 process 의 앞뒤 무음 자르기를 거치면 이음매가 어긋나서 바꾸기·크기만 맞춘다
        rate = opt["rate"]
        y = resample(loop(x, sr, *lp), sr, rate)
        y = y * (0.89 / max(1e-4, float(np.max(np.abs(y)))))
    else:
        y, rate = process(x, sr, opt)
    out = os.path.join(DIR, src + ".wav")
    write_wav(out, y, rate)
    total += os.path.getsize(out)
    print(src, "%.2fs" % (len(y) / rate), rate)
print("합계 %.0f KB" % (total / 1024))
