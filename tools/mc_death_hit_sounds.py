"""적 7종 맞음·죽음 소리 + 스티브 죽음 소리를 이 PC 의 마인크래프트 설치본에서 뽑는다.

읽음: %APPDATA%/.minecraft/assets (indexes/26.json 의 이름 → objects/<해시 앞 2>/<해시>, 원본 .ogg)
씀:   Cube/Cube/assets/sounds/enemy/<종류>_hit*.wav, <종류>_death*.wav, steve/death.wav (모노 16bit)
디코드·다듬기는 tools/sound_convert.py 것을 그대로 쓴다 (vgmstream, 앞 무음 자르기, -1 dBFS 정규화).

웹 클립 (사용자 허락 받고 myinstants.com/media/sounds/ 에서 받아 raw/death_src/ 에 둔 것, 커밋 안 함):
  sm64-1996-mamma-mia.mp3 → mario/v_death ("Mamma mia!"), momonga-crying.mp3 → chiikawa/death (모몽가 울음)
Unity AI 생성 (ElevenLabs Sound Effects V3, 사용자 동의, 1.6초 wav_mono, 원본·프롬프트 sidecar 는 raw/death_src/ai/):
  harry_death1~2 → harry/death1~2 (영국 10대 소년 비명·신음), pubg_death1~2 → pubg/death1~2 (군인 신음 + 장비 찬 몸 쓰러짐)
ElevenLabs 음성 (eleven_v4, 사용자 동의, raw/death_src/ai_voice/): 해리 = Duke (기존 주문 목소리), 배그 = Jae-won (한국어)
  해리 vo_equip "I solemnly swear that I am up to no good." / vo_kill "Got you!" "Brilliant!" / vo_hurt "Argh!" "Ugh!"
  배그 vo_equip "낙하 준비 완료, 가자!" / vo_kill "한 명 잡았다!" "적 처치!" / vo_hurt "윽!" "크윽, 맞았다!"
  야스오 vo_pain "크윽!" "윽!" (Lee Sin 무사 목소리, 한국어)
마리오 웹 클립 (myinstants, raw/death_src/mario/): sm64-mario-pain, sm64_mario_hurt, sm64_mario_oof → mario/v_hurt1~3,
  sm64_mario_yahoo-online-audio-converter, super-mario-64-yahoo-sound, mario-wahoooooo, here-we-go_1 → mario/v_kill1~4
치이카와 웹 클립 (myinstants, raw/death_src/chiikawa/): nani-nani → vo_equip, zen-zen-waganai → vo_kill, haaaa_lIY9Bpp → vo_hurt

쓰는 법 (저장소 루트에서): python -E tools/mc_death_hit_sounds.py
"""
import fnmatch, json, os, sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sound_convert import OUT_DIR, clear_old, decode, process, write_wav

MC = os.path.join(os.environ["APPDATA"], ".minecraft", "assets")
INDEX = "26.json"
S = "minecraft/sounds/"

# (그룹, 이름, 원본 glob, 옵션). 적 이름은 game.cpp enemySoundName 의 종류 이름과 같다
HIT = dict(rate=22050, max=0.45, gain=0.8)
DIE = dict(rate=22050, max=1.4)
TABLE = [
    ("enemy", "rusher_hit",   S + "mob/vindication_illager/hurt*.ogg", HIT),    # 1 돌격병: 변명자
    ("enemy", "rusher_death", S + "mob/vindication_illager/death*.ogg", DIE),
    ("enemy", "gunner_hit",   S + "mob/pillager/hurt*.ogg", HIT),               # 2 사수: 약탈자 (쇠뇌)
    ("enemy", "gunner_death", S + "mob/pillager/death*.ogg", DIE),
    ("enemy", "thrower_hit",  S + "entity/witch/hurt*.ogg", HIT),               # 3 투척병: 마녀 (물약 던짐)
    ("enemy", "thrower_death", S + "entity/witch/death*.ogg", DIE),
    ("enemy", "sniper_hit",   S + "mob/skeleton/hurt*.ogg", HIT),               # 4 저격수: 스켈레톤 (활)
    ("enemy", "sniper_death", S + "mob/skeleton/death.ogg", DIE),
    ("enemy", "shield_hit",   S + "mob/piglin_brute/hurt*.ogg", HIT),           # 5 방패병: 피글린 야수
    ("enemy", "shield_death", S + "mob/piglin_brute/death*.ogg", DIE),
    ("enemy", "shield_block", S + "item/shield/block*.ogg", dict(HIT, gain=0.7)),   # 방패 정면에 막힘
    ("enemy", "drone_hit",    S + "mob/blaze/hit*.ogg", HIT),                   # 6 드론: 블레이즈 (떠서 쏨)
    ("enemy", "drone_death",  S + "mob/blaze/death.ogg", DIE),
    ("enemy", "bomber_hit",   S + "mob/creeper/say*.ogg", HIT),                 # 7 자폭병: 크리퍼
    ("enemy", "bomber_death", S + "mob/creeper/death.ogg", DIE),
    ("enemy", "bomber_boom",  S + "random/explode*.ogg", dict(rate=22050, max=1.6)),  # 붙어서 터질 때
    ("enemy", "kamikaze_hit", S + "mob/vex/hurt*.ogg", HIT),                    # 8 파랑 자폭 드론: 벡스 (날아와 돌진)
    ("enemy", "kamikaze_death", S + "mob/vex/death*.ogg", DIE),
    ("steve", "death",        S + "random/classic_hurt.ogg", dict(max=1.0)),    # 능력 4: 예전 "오우" 피격음
]

WEB = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "raw", "death_src")
WEB_TABLE = [
    ("mario", "v_death", "sm64-1996-mamma-mia.mp3", dict(rate=22050, max=2.0)),
    ("chiikawa", "death", "momonga-crying.mp3", dict(rate=22050, max=2.2)),
    ("harry", "death1", "ai/harry_death1.wav", dict(rate=22050, max=1.6, hp=80)),
    ("harry", "death2", "ai/harry_death2.wav", dict(rate=22050, max=1.6, hp=80)),
    ("pubg", "death1", "ai/pubg_death1.wav", dict(rate=22050, max=1.6)),
    ("pubg", "death2", "ai/pubg_death2.wav", dict(rate=22050, max=1.6)),
] + [(who, "%s%d" % (kind, i), "ai_voice/%s_%s%d.mp3" % (who, kind, i), dict(rate=22050, max=3.5, hp=70))
     for who in ("harry", "pubg") for kind, n in (("vo_equip", 2), ("vo_kill", 4), ("vo_hurt", 4)) for i in range(1, n + 1)] + [
    ("chiikawa", "vo_equip", "chiikawa/nani-nani.mp3", dict(rate=22050, max=1.2)),        # 「なになに?」
    ("chiikawa", "vo_kill", "chiikawa/zen-zen-waganai.mp3", dict(rate=22050, max=2.2)),   # 「へへ、全然わかんない」
    ("chiikawa", "vo_hurt", "chiikawa/haaaa_lIY9Bpp.mp3", dict(rate=22050, max=1.2)),     # 「はぁー」
    ("mario", "v_hurt1", "mario/sm64-mario-pain.mp3", dict(rate=22050, max=1.0)),         # 마리오 64 피격 신음
    ("mario", "v_hurt2", "mario/sm64_mario_hurt.mp3", dict(rate=22050, max=1.0)),
    ("mario", "v_hurt3", "mario/sm64_mario_oof.mp3", dict(rate=22050, max=1.0)),
    ("mario", "v_kill1", "mario/sm64_mario_yahoo-online-audio-converter.mp3", dict(rate=22050, max=1.2)),   # 처치 "Yahoo!"
    ("mario", "v_kill2", "mario/super-mario-64-yahoo-sound.mp3", dict(rate=22050, max=1.2)),
    ("mario", "v_kill3", "mario/mario-wahoooooo.mp3", dict(rate=22050, max=1.4)),                         # "Wahoo!"
    ("mario", "v_kill4", "mario/here-we-go_1.mp3", dict(rate=22050, max=1.5)),                            # "Here we go!"
] + [("yasuo", "vo_pain%d" % i, "ai_voice/yasuo_vo_pain%d.mp3" % i, dict(rate=22050, max=2.0, hp=70)) for i in range(1, 5)]


def highpass(x, sr, hz):
    """hz 아래를 걷어 낸다 (생성 목소리 밑에 깔린 저음 웅웅거림)"""
    X = np.fft.rfft(x)
    X[: int(hz * len(x) / sr)] = 0
    return np.fft.irfft(X, len(x)).astype(np.float32)


def main():
    objs = json.load(open(os.path.join(MC, "indexes", INDEX)))["objects"]
    for group, name, pat, opt in TABLE:
        src = sorted(k for k in objs if fnmatch.fnmatch(k, pat))[:4]
        if not src:
            sys.exit("원본 없음: " + pat)
        clear_old(group, name)
        for i, k in enumerate(src):
            h = objs[k]["hash"]
            y, rate = process(*decode(os.path.join(MC, "objects", h[:2], h)), opt)
            write_wav(os.path.join(OUT_DIR, group, "%s%s.wav" % (name, "" if len(src) == 1 else i + 1)), y, rate)
        print("[ok] %s/%s  %d개" % (group, name, len(src)))
    for group, name, f, opt in WEB_TABLE:
        if not os.path.exists(os.path.join(WEB, f)):
            print("[skip] %s/%s: raw/death_src/%s 없음" % (group, name, f))
            continue
        x, sr = decode(os.path.join(WEB, f))
        if "hp" in opt:
            x = highpass(x, sr, opt["hp"])
        y, rate = process(x, sr, opt)
        write_wav(os.path.join(OUT_DIR, group, name + ".wav"), y, rate)
        print("[ok] %s/%s  (%.2f초)" % (group, name, len(y) / rate))


if __name__ == "__main__":
    main()
