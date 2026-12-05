"""능력 13 손오공 타격음: 마블 라이벌즈 근접 영웅 효과음을 겹쳐 assets/sounds/wukong/ 에 굽는다.
  python -I tools/wukong_sounds.py

원본 뱅크 (out/marvel_rivals/raw, git 제외. 없으면 tools/mr_extract raw 로 뽑는다):
  dotnet mr_extract.dll raw Marvel/Content/WwiseAudio/bnk_sfx_<id>.bnk out/marvel_rivals/raw
  1039001 토르 (망치 휘두르기·맞힘), 1011001 헐크 (몬스터 헐크 주먹·착지), 1052001 아이언 피스트 (주먹 맞힘)
이벤트 → wem 고르기·섞기는 captain_sounds.py 를 그대로 쓴다. 겹 = (뱅크, 이벤트, 변형 k, 크기, 시작 초).
여기 이름은 wukong_bake.py 가 Unity AI 원본으로 덮어쓰지 않는다 (MR_NAMES).
"""
import sys
import numpy as np
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import captain_sounds as cs
import sound_convert as sc

OUT = Path(__file__).resolve().parent.parent / "Cube/Cube/assets/sounds/wukong"
THOR, HULK, FIST = "bnk_sfx_1039001.bnk", "bnk_sfx_1011001.bnk", "bnk_sfx_1052001.bnk"
THUMP = "thump"     # 합성 저음 쿵 (게임 스피커에서 묵직함)

# (이름, [변형마다 겹 목록], 최대 초). 변형이 둘 이상이면 이름1, 이름2 ... 로 써서 audio.cpp 가 무작위로 고른다
SOUNDS = [
    ("swing", [[(THOR, "sfx_1039001_left_release1_play", 0, 1.0, 0), (FIST, "sfx_1052001_whoosh_punch_mid_play", k, 0.6, 0)] for k in range(3)], 0.9),
    ("swing_heavy", [[(THOR, "sfx_1039001_left_release4_play", 0, 1.0, 0), (FIST, "sfx_1052001_whoosh_kick_heavy_play", 0, 0.6, 0)]], 1.2),
    ("hit", [[(THOR, "sfx_1039001_left_impact_play", k, 1.0, 0), (FIST, "sfx_1052001_impact_punch_mid_play", k, 0.8, 0), (THUMP, 70, 0, 0.9, 0)] for k in range(4)], 0.8),
    ("hit_heavy", [[(HULK, "sfx_1011001_trans2_left_impact_play", k, 1.0, 0), (THOR, "sfx_1039001_f_impact1_play", k, 0.8, 0),
                    (FIST, "sfx_1052001_impact_hyper2_play", k, 0.6, 0), (THUMP, 50, 0, 1.0, 0)] for k in range(3)], 1.2),
    ("slam", [[(HULK, "sfx_1011001_trans2_space_land_play", 0, 1.0, 0), (THOR, "sfx_1039001_shift_impact_play", 0, 0.9, 0),
               (THOR, "sfx_1039001_f_impact2_play", 0, 0.7, 0), (THUMP, 38, 0, 1.0, 0)]], 2.6),
    ("land", [[(THOR, "sfx_1039001_ftp_fly_land_play", 0, 1.0, 0)]], 1.5),
]
MR_NAMES = {n for n, _, _ in SOUNDS}
RATE = 44100


def thump(freq):
    """음높이가 freq*2 → freq 로 떨어지는 사인 쿵, 0.25초"""
    t = np.arange(int(0.25 * RATE)) / RATE
    f = freq * (1 + np.exp(-t / 0.03))
    return (np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t / 0.07)).astype(np.float32)


def layer(banks, spec):
    bnk, ev, k, gain, at = spec
    if bnk == THUMP:
        return thump(ev) * gain, at
    d, objs, kids, didx, data = banks[bnk]
    t = cs.event_tree(objs, kids, sc.fnv1(ev))
    if not t:
        raise SystemExit(f"이벤트 없음: {ev}")
    files = [f for f in (cs.wem_file(cs.RAW / bnk, d, didx, data, w) for w in cs.pick(t, k % cs.count(t))) if f]
    x, sr = cs.mix(files)
    x = sc.resample(x, sr, RATE)
    return x / max(1e-4, np.abs(x).max()) * gain, at


def main():
    banks = {b: cs.bnk_tree(cs.RAW / b) for b in (THOR, HULK, FIST)}
    for name, variants, max_sec in SOUNDS:
        sc.clear_old("wukong", name)
        for i, specs in enumerate(variants):
            parts = [layer(banks, s) for s in specs]
            out = np.zeros(max(int(at * RATE) + len(x) for x, at in parts), np.float32)
            for x, at in parts:
                out[int(at * RATE):int(at * RATE) + len(x)] += x
            x, rate = sc.process(out, RATE, {"max": max_sec})
            fname = f"{name}{i + 1}.wav" if len(variants) > 1 else f"{name}.wav"
            sc.write_wav(str(OUT / fname), x, rate)
            print(f"{fname}: {len(specs)} 겹 {len(x) / rate:.2f}s")


if __name__ == "__main__":
    main()
