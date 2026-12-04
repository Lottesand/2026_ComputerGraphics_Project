"""능력 9 포: Unity AI(ElevenLabs SFX v3)로 만든 mp3 → assets/sounds/po/*.wav

  python -E tools/po_sounds.py        raw/sounds/po/<이름>.mp3 (커밋 안 함) → Cube/Cube/assets/sounds/po/<이름>.wav
프롬프트와 출처는 ABILITIES.md "능력 9 포" 절. 디코딩은 imageio_ffmpeg 의 ffmpeg (이 PC 엔 vgmstream 이 없다).
자르기·정규화는 tools/sound_convert.py 의 process 그대로.
"""
import os, subprocess, sys
import numpy as np
import imageio_ffmpeg

sys.path.insert(0, os.path.dirname(__file__))
from sound_convert import process, write_wav, OUT_DIR, REPO

SRC = os.path.join(REPO, "raw", "sounds", "po")
SOUNDS = {"swing": 0.5, "hit": 0.5, "bump": 0.8, "gong": 1.5, "finger": 0.6, "roll": 1.0,
          "roar": 1.5, "swirl": 1.2, "boom": 1.2, "hurt": 0.7, "death": 2.2}   # 이름: 최대 초


def decode(path, rate=44100):
    raw = subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", path, "-ac", "1", "-ar", str(rate),
                          "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, "<i2").astype(np.float32) / 32768.0, rate


if __name__ == "__main__":
    for name, mx in SOUNDS.items():
        x, sr = decode(os.path.join(SRC, name + ".mp3"))
        x, rate = process(x, sr, dict(max=mx))
        assert len(x) > rate * 0.05, name
        write_wav(os.path.join(OUT_DIR, "po", name + ".wav"), x, rate)
        print(name, round(len(x) / rate, 2), "s")
