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
# 포 한국어 더빙 대사: 유튜브 클립 오디오(yt-dlp, raw/sounds/po/dub/<id>.wav, 커밋 안 함)에서 초 단위로 자른다.
# L7yYGbRjsHI = 쿵푸팬더1 포 vs 타이렁, 8CWdgXNLPtI = 쿵푸팬더2 포 vs 셴. 위치는 faster-whisper 자막으로 찾음
DUB = {"v_dragon": ("L7yYGbRjsHI", 14.6, 17.3),    # "내가 용의 전사다"
       "v_fat":    ("L7yYGbRjsHI", 331.65, 334.3),  # "근데, 난 짱 뚱보 팬더야!"
       "v_peace":  ("8CWdgXNLPtI", 54.05, 57.2),    # "평정심... 평정심..."
       "hurt":     ("L7yYGbRjsHI", 121.0, 121.7),  # "아이징!"
       "hurt2":    ("8CWdgXNLPtI", 253.95, 254.9),  # "아우!"
       "death":    ("L7yYGbRjsHI", 57.95, 59.85),   # "으아아아악!"
       # 처치 대사: 타이렁을 끝내는 장면 (원작 "Oh, you know this hold?" / "I figured it out." / "Skadoosh!")
       "v_kill1":  ("L7yYGbRjsHI", 338.0, 339.4),   # "너 뭐 좀 아는구나"
       "v_kill2":  ("L7yYGbRjsHI", 343.0, 345.8),   # "배우긴? 혼자 독학했어?"
       "v_kill3":  ("L7yYGbRjsHI", 345.8, 347.3)}   # "뿅!" (스카두쉬)
SOUNDS = {"swing": 0.5, "hit": 0.5, "bump": 0.8, "gong": 1.5, "finger": 0.6, "roll": 1.0,
          "roar": 1.5, "swirl": 1.2, "boom": 1.2,
          "q_impact": 2.0, "q_coil": 1.6, "q_finale": 1.6, "whoosh": 0.35, "smack": 0.5, "bounce": 0.8, "tumble": 0.9}   # 이름: 최대 초


def decode(path, rate=44100):
    raw = subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", path, "-ac", "1", "-ar", str(rate),
                          "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, "<i2").astype(np.float32) / 32768.0, rate


def speech_onset(x, sr):
    """목소리 대역(250~3500 Hz) 세기가 최대의 35% 를 처음 넘는 곳 40 ms 앞. 배경음 위에서 대사가 늦게 시작하는 싱크 어긋남을 없앤다"""
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / sr)
    X[(f < 250) | (f > 3500)] = 0
    v = np.fft.irfft(X, len(x))
    hop = int(0.02 * sr)
    e = np.array([np.sqrt((v[i:i + hop] ** 2).mean()) for i in range(0, len(v) - hop, hop)])
    i = int(np.argmax(e > 0.35 * e.max()))
    return max(0, i * hop - int(0.04 * sr))


if __name__ == "__main__":
    for name, mx in SOUNDS.items():
        if not os.path.exists(os.path.join(SRC, name + ".mp3")):
            print(name, "원본 없음, 건너뜀")
            continue
        x, sr = decode(os.path.join(SRC, name + ".mp3"))
        x, rate = process(x, sr, dict(max=mx))
        assert len(x) > rate * 0.05, name
        write_wav(os.path.join(OUT_DIR, "po", name + ".wav"), x, rate)
        print(name, round(len(x) / rate, 2), "s")
    for name, (clip, t0, t1) in DUB.items():
        if not os.path.exists(os.path.join(SRC, "dub", clip + ".wav")):
            print(name, "원본 없음, 건너뜀")
            continue
        x, sr = decode(os.path.join(SRC, "dub", clip + ".wav"))
        x = x[int(t0 * sr):int(t1 * sr)].copy()
        x = x[speech_onset(x, sr):]
        f = int(0.02 * sr)
        x[:f] *= np.linspace(0, 1, f, dtype=np.float32)
        x[-f:] *= np.linspace(1, 0, f, dtype=np.float32)
        x, rate = process(x, sr, dict(max=t1 - t0))
        write_wav(os.path.join(OUT_DIR, "po", name + ".wav"), x, rate)
        print(name, round(len(x) / rate, 2), "s (dub)")
