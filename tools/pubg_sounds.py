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

for src, (name, sec) in list(TABLE.items()):
    if os.path.exists(os.path.join(DIR, "raw", "web", "Regular_Kar_Shot.ogg")) and name in ("shot1", "shot2", "shot3", "bolt", "reload"):
        del TABLE[src]   # 아래에서 배그 원본 소리로 만든다
for src, (name, sec) in TABLE.items():
    with wave.open(os.path.join(DIR, "raw", src + ".wav")) as w:
        sr, ch, sw = w.getframerate(), w.getnchannels(), w.getsampwidth()
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2" if sw == 2 else "<i4").astype(np.float32)
    x = x.reshape(-1, ch).mean(axis=1) / (32768.0 if sw == 2 else 2147483648.0)
    y, rate = process(x, sr, {"max": sec, "rate": 44100})
    write_wav(os.path.join(DIR, name + ".wav"), y, rate)
    print(name, sr, ch, "%.2fs" % (len(y) / rate))

# 배그 원본 소리 (pubg.wiki.gg 의 게임 추출 ogg, raw/web/ 에 손으로 받아 둠, 커밋 안 함)
# shot = Regular_Kar_Shot 0.72s~, bolt·reload = M24-reload 의 노리쇠 열기·탄 넣기·닫기 구간을 이어 붙임 (원본 6.4s 는 우리 재장전 1.75s 보다 길다)
WEB = os.path.join(DIR, "raw", "web")
if os.path.exists(os.path.join(WEB, "Regular_Kar_Shot.ogg")):
    import soundfile as sf
    def cut(f, parts, gap=0.04):
        x, sr = sf.read(os.path.join(WEB, f), dtype="float32")
        x = x.mean(axis=1) if x.ndim > 1 else x
        g = np.zeros(int(gap * sr), np.float32)
        out = []
        for a, b in parts:
            seg = x[int(a * sr):int(b * sr)].copy()
            f_ = int(0.01 * sr); seg[:f_] *= np.linspace(0, 1, f_); seg[-f_:] *= np.linspace(1, 0, f_)
            out += [seg, g]
        return np.concatenate(out[:-1]), sr
    for name, (f, parts, sec, gain) in {
        "shot": ("Regular_Kar_Shot.ogg", [(0.72, 2.85)], 1.6, 1.0),
        "bolt": ("M24-reload.ogg", [(1.25, 1.75), (4.35, 4.78)], 1.0, 0.75),
        "reload": ("M24-reload.ogg", [(1.25, 1.75), (2.13, 2.30), (2.82, 2.95), (3.47, 3.60), (4.35, 4.78)], 1.8, 0.75),
    }.items():
        y, rate = process(*cut(f, parts), {"max": sec, "rate": 44100, "gain": gain})
        for old in ("shot1", "shot2", "shot3"):
            p = os.path.join(DIR, old + ".wav")
            if name == "shot" and os.path.exists(p): os.remove(p)
        write_wav(os.path.join(DIR, name + ".wav"), y, rate)
        print(name, "pubg.wiki.gg", "%.2fs" % (len(y) / rate))
