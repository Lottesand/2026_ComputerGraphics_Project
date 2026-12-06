"""능력 대사(한국어) → Cube/Cube/assets/sounds/<능력>/vo_*.wav (모노 16bit, 22 kHz)

  python -E tools/voice_lines.py

프로존·오공: Unity AI ElevenLabs v4 음성(raw/sounds/voice/<능력>/<이름>.wav, 대사는 raw/sounds/voice/lines.tsv, 커밋 안 함).
도라에몽: 한국어 더빙 유튜브 클립(yt-dlp, raw/sounds/voice/doraemon/<id>.wav, 커밋 안 함)을 DUB 표의 초 단위로 자른다.
  위치는 faster-whisper small 자막(단어 시각)으로 찾았다. 웃음은 자막에 안 잡혀 스펙트로그램으로 골랐다 (귀로 확인 안 함).
출처·쓰는 곳은 ABILITIES.md 각 능력의 소리 절.
"""
import glob, os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from sound_convert import process, write_wav, OUT_DIR, REPO
from po_sounds import decode, speech_onset

SRC = os.path.join(REPO, "raw", "sounds", "voice")
VO = dict(rate=22050, max=3.2)
# 도라에몽 더빙: 이름 → (클립, 시작, 끝). 클립 = 유튜브 id
#   MKQNBV3vvS4 "[음성 클립] 심형탁과 전화한 도라에몽 (CV. 채민지)", xkN5lm53RD8 "도라에몽(2대) 성우 샘플 (CV. 문남숙)",
#   xYInrq9BM6I "도라에몽(4대) 성우 샘플 (CV. 윤아영)", wnRLvCUv8JY "도라에몽(3대) 성우 샘플 (CV. 채민지)", ENI70IphXC8 에몽클립 "무려 3단이 된 공기포"
DUB = {"vo_equip1": ("MKQNBV3vvS4", 7.10, 9.35),    # "맞아! 나 도라에몽이야!"
       "vo_equip2": ("xkN5lm53RD8", 10.30, 11.60),  # "안녕하세요!"
       "vo_equip3": ("xYInrq9BM6I", 8.70, 9.75),    # "나왔어!"
       "vo_shout1": ("wnRLvCUv8JY", 26.55, 27.00),  # "에이!"
       "vo_shout2": ("ENI70IphXC8", 36.60, 37.65),  # "맞춰봐라!" (공기포 장면, 귀로 확인 안 함)
       "vo_shout3": ("xkN5lm53RD8", 45.25, 45.72),  # "좋아!"
       "vo_stop":   ("wnRLvCUv8JY", 29.10, 29.65),  # "그만!" (타임보자기)
       "vo_laugh1": ("wnRLvCUv8JY", 8.45, 9.55),    # "우후후" (웃음, 스펙트로그램으로 고름)
       "vo_laugh2": ("xYInrq9BM6I", 23.70, 24.55),  # "됐어!"
       "vo_hurt":   ("wnRLvCUv8JY", 24.40, 25.45),  # "응?"
       "vo_death":  ("xYInrq9BM6I", 11.85, 12.45)}  # "엄마!"


def fade(x, sr):
    f = min(len(x) // 4, int(0.015 * sr))
    x[:f] *= np.linspace(0, 1, f, dtype=np.float32)
    x[-f:] *= np.linspace(1, 0, f, dtype=np.float32)
    return x


if __name__ == "__main__":
    for group in ("frozone", "wukong"):
        for path in sorted(glob.glob(os.path.join(SRC, group, "vo_*.wav"))):
            x, sr = decode(path)
            x, rate = process(fade(x, sr), sr, VO)
            name = os.path.basename(path)
            write_wav(os.path.join(OUT_DIR, group, name), x, rate)
            print(group, name, round(len(x) / rate, 2), "s")
    for name, (clip, t0, t1) in DUB.items():
        x, sr = decode(os.path.join(SRC, "doraemon", clip + ".wav"))
        x = x[int(t0 * sr):int(t1 * sr)].copy()
        x = fade(x[speech_onset(x, sr) if name != "vo_equip2" else 0:], sr)   # "안녕" 앞이 약해 잘려서 그대로
        x, rate = process(x, sr, VO)
        assert len(x) > rate * 0.1, name
        write_wav(os.path.join(OUT_DIR, "doraemon", name + ".wav"), x, rate)
        print("doraemon", name, round(len(x) / rate, 2), "s (dub)")
