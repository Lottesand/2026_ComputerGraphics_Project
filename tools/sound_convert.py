"""원본 게임 소리 → 엔진용 WAV (모노 PCM 16bit). 결과: Cube/Cube/assets/sounds/<그룹>/<이름>.wav

엔진 쪽: playSound("그룹/이름") (Cube/Cube/audio.cpp, 사용법은 ABILITIES.md "소리" 절).
원본 하나가 여러 파일(무작위 변형)이면 <이름>1.wav, <이름>2.wav ... 로 쓰고, 엔진이 그중 하나를 고른다.

디코더: 저장소 메인 체크아웃의 ext/vgmstream/vgmstream-cli.exe (마인크래프트 .ogg, 오버워치 .ogg, 롤 Wwise .wem 모두).
원본 위치: 메인 체크아웃의 out/ (사용자가 자기 PC 게임에서 뽑아 둔 것, 저장소에 없음).

쓰는 법 (저장소 루트에서):
  python -E tools/sound_convert.py                  표 전체 변환
  python -E tools/sound_convert.py tracer genji     그 그룹만
  python -E tools/sound_convert.py --list           표와 원본 파일 수만 보기 (변환 안 함)
  python -E tools/sound_convert.py --scan out/ow_tracer_raw      폴더별 .ogg/.wem 개수·길이 (이름이 해시인 OW 효과음 고르기)
  python -E tools/sound_convert.py --audition <폴더> <출력폴더>   폴더 안 소리를 전부 WAV 로 (들어 보고 고르기, 저장소 밖에 둘 것)
  python -E tools/sound_convert.py --lol-events out/lol_yasuo/sounds/Yasuo_Base_SFX_events.bnk   롤 이벤트 이름 → .wem 목록

원본 경로 적는 법 (SOUNDS 표의 세 번째 칸):
  "mc_assets/steve/sounds/entity/player/attack/sweep*.ogg"   out/ 기준 glob. 여러 개 맞으면 변형 1..N
  "lol:lol_yasuo/sounds/Yasuo_Base_SFX_events.bnk:Play_sfx_Yasuo_YasuoQW_OnCast"   롤 이벤트 이름 (.wem 은 같은 폴더 sfx/)
  "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoR_cast3D"   tools/lol_sound_map.py 표 (한국어 보이스는 이것으로)
옵션 (네 번째 칸, dict): max = 최대 초 (뒤를 잘라 페이드), n = 변형 최대 개수, rate = 22050/44100, gain = 정규화 뒤 배율, norm = False 면 원래 크기
"""
import glob, json, os, struct, subprocess, sys, tempfile, wave
import numpy as np

# ---- 변환 표 ----------------------------------------------------------------
# (그룹, 이름, 원본, 옵션). 그룹 = 능력 이름 소문자. 이름 = 엔진에서 부르는 이름
VO = dict(rate=22050, max=2.5, n=1)      # 대사: 한 줄, 22kHz
TR = "ow_unlock_ko_tracer/Heroes/트레이서/Skin/오버워치/오버워치/"     # 트레이서 효과음 (한국어판 추출본, 영어판과 같은 파일)
TRG = TR + "Entities/Gameplay3P/Effects/"
TRM = TR + "Models/00000000D868.00C/AnimationEffects/"     # 1인칭 손 모델 클립에 붙은 소리
def tr_files(folder, *ids):
    """폴더 안에서 고른 파일만 (이름 앞 16자리). 한 폴더에 성격이 다른 소리가 섞여 있어 골라 쓴다"""
    return "|".join(f"{folder}/0000002{i}.03F.ogg" for i in ids)
TR_SHOT = TRG + "000000000633.00D/Sounds/000000005D75.02C"   # 사격: 한 발 = 저음 쿵 + 중음 몸통 + 고음 딱 세 겹
TRV = "ow_voice_ko_tracer/HeroVoice/트레이서/"      # 한국어 대사 (파일 이름 = 대사)
# 트레이서 대사: (엔진 이름, 원본 glob, 개수). 이름 끝 숫자가 변형 번호 → playSound("tracer/vo_blink") 가 그중 하나
TRACER_VO = [(f"{k}{i + 1}", f"{d}/*-{line}.ogg", 1) for k, d, lines in [
    ("vo_hello", "HeroSelect", ["안녕, 친구들! 세상을 구할 시간이야!", "안녕, 친구들! 해결사가 왔어!"]),
    ("vo_blink", "Blink", ["워우!", "예이!", "히히히!", "죽이는데!", "눈 깜짝할 새에!", "쌔앵!", "좋았어!"]),
    ("vo_recall", "Recall", ["데자뷔 느껴본 적 있어_", "자, 어디까지 했더라_", "돌아가 볼까_", "다시 해 보자!", "역행 완료!", "다시 시작!", "과거로 돌아왔네!"]),
    ("ult", "Ultimate", ["폭탄 받아!", "기다려 봐!", "시간 다 됐어!", "폭탄 날아갑니다!", "선물 받아!", "잡아보던가!"]),
    ("vo_stuck", "Ultimate", ["딱 붙였어!", "폭탄 고정!", "정확히 명중!", "잡았다!", "딱 붙었네!", "완벽하게 붙였어!"]),
    ("vo_bombkill", "Ultimate", ["쾅!", "콰앙!", "터져버렸네!", "제대로 터졌네!"]),
    ("vo_kill", "Elimination", ["이거나 먹어라!", "하하. 누구보다 빠르게", "이 정도쯤이야", "맛이 어떠냐!", "끝내준다!", "하나 잡았고!", "잘 가!", "쉽다, 쉬워!", "언제나 너보다 앞서 있어!"]),
    ("vo_multi", "Multikill", ["하하하! 예!", "할 일 끝!", "야호, 신난다!"]),
] for i, line in enumerate(lines)] + [("vo_pain", "Pain/*.ogg", 4), ("vo_death", "Death/*.ogg", 3)]
GVO = "ow_voice_ko_genji/HeroVoice/겐지/"
GFX = "ow_unlock_ko_genji/Heroes/겐지/Skin/오버워치/오버워치/Models/00000000DBA6.00C/AnimationEffects/"
GEF = "ow_unlock_ko_genji/Heroes/겐지/Skin/오버워치/오버워치/Effects/"
G3P = "ow_unlock_ko_genji/Heroes/겐지/Skin/오버워치/오버워치/Models/00000000DB92.00C/AnimationEffects/"   # 3인칭 클립에 붙은 소리
SOUNDS = [
    # 능력 2 트레이서 (오버워치). 효과음 고른 근거는 ABILITIES.md "트레이서 소리" 표, 대사는 한국어판 (TRACER_VO 아래)
    ("tracer", "fire",       tr_files(TR_SHOT, "B27D1", "B27E9", "B27ED", "B27F7", "B28AA", "B2891"), dict(n=6, max=0.25)),
    ("tracer", "fire_hi",    tr_files(TR_SHOT, "B27CC", "B27D2", "B27DD", "B27E3"), dict(max=0.2)),
    ("tracer", "fire_lo",    tr_files(TR_SHOT, "B27CD", "B27CE", "B27DB", "B27F6"), dict(max=0.25)),
    ("tracer", "reload_a",   TRM + "000000000065/Sounds/000000000FE7.02C/*.ogg", dict(n=2, max=0.5)),
    ("tracer", "reload_b",   TRM + "000000000065/Sounds/000000000FE8.02C/*.ogg", dict(n=2, max=0.9)),
    ("tracer", "reload_c",   TRM + "000000000065/Sounds/000000000FE9.02C/*.ogg", dict(n=2, max=0.5)),
    # 점멸 세 칸(0088/0089/008A)마다 바로 터지는 쉭 하나씩. 셋이 같이 가진 AA823 은 0.36초 뒤에 부풀어 오르는 소리라 뺀다
    ("tracer", "blink",      tr_files(TRG + "000000000088.00D/Sounds/000000000FE1.02C", "AAD49") + "|" +
                             tr_files(TRG + "000000000089.00D/Sounds/000000000FDF.02C", "AADA2") + "|" +
                             tr_files(TRG + "00000000008A.00D/Sounds/000000000FE0.02C", "AAD41"), dict(n=3, max=0.7)),
    ("tracer", "recall",     TRG + "000000000094.00D/Sounds/000000000FF3.02C/*.ogg", dict(max=1.6)),
    ("tracer", "throw",      TRM + "0000000001BC/Sounds/0000000010A6.02C/*.ogg", dict(n=3, max=0.7)),
    ("tracer", "bomb_fuse",  TR + "Entities/000000000045.003/Effects/00000000016E.00D/Sounds/0000000018AF.02C/*.ogg", dict(n=3, max=1.2)),
    ("tracer", "boom",       TR + "Entities/000000000045.003/Effects/000000006F29.00D/Sounds/00000000DCB4.02C/*.ogg", dict(max=3.0, rate=22050)),
] + [("tracer", name, TRV + pat, dict(VO, n=n)) for name, pat, n in TRACER_VO] + [
    # 능력 3 겐지 (오버워치 한국어판). 대사는 파일 이름이 대사 (HeroVoice/겐지/<상황>), 효과음은 1인칭 클립에 붙은 소리
    ("genji",  "ult",        GVO + "Ultimate/00000001FEDD*.ogg", dict(VO, max=3.0)),        # 龍神の剣をくらえ！(용신의 검을 받아라!)
    ("genji",  "sword",      GVO + "Ultimate/*(칼싸움하는 소리).ogg", dict(VO, max=1.5, n=2)),
    ("genji",  "equip",      GVO + "HeroChange/00000000BB1D*.ogg", VO),                     # 겐지가 함께한다.
    ("genji",  "kill1",      GVO + "Elimination/000000062FCF*.ogg", VO),                    # 나를 얕보면 곤란하다
    ("genji",  "kill2",      GVO + "Elimination/000000062FDC*.ogg", VO),                    # 간단하군. 나의 승리다
    ("genji",  "kill3",      GVO + "Elimination/000000062FF6*.ogg", VO),                    # 바람이 이끄는 대로
    ("genji",  "kill4",      GVO + "Elimination/00000006303A*.ogg", VO),                    # 너는 여기서 끝이다
    ("genji",  "kill5",      GVO + "Elimination/00000000BA02*.ogg", VO),                    # 鎌鼬！(돌풍처럼 벤다!)
    ("genji",  "kill6",      GVO + "Elimination/00000000BA93*.ogg", VO),                    # 風の如く！(바람처럼!)
    ("genji",  "pain",       GVO + "Pain/*.ogg", dict(VO, max=1.2, n=3)),                   # (신음)
    ("genji",  "death",      GVO + "Death/*.ogg", dict(VO, n=2)),                           # (죽어가는 소리)
    # 효과음: 클립에 붙은 소리는 그 클립 (ABILITIES.md 겐지 1인칭 클립 표), 붙은 소리가 없는 순간은 Effects 에서 길이·세기·주파수로 골랐다
    ("genji",  "throw",      GEF + "0000000017E4.00D/Sounds/000000002D8E.02C/*.ogg", dict(max=0.4, n=4, gain=0.7)),   # 짧은 쉭 (0.2~0.4초, 가장 시끄러운 잡음꼴)
    ("genji",  "draw",       GEF + "000000005417.00D/Sounds/000000002D18.02C/*.ogg", dict(max=1.0, n=1)),             # 칼 금속 울림 3.7kHz, 천천히 차오름
    ("genji",  "swing_a",    GFX + "000000001257/Sounds/000000005DA7.02C/*.ogg", dict(max=0.9, n=4)),   # 용검 베기 왼쪽 클립
    ("genji",  "swing_b",    GFX + "00000000125A/Sounds/000000005DA6.02C/*.ogg", dict(max=0.9, n=4)),   # 용검 베기 오른쪽 클립
    ("genji",  "dash",       G3P + "00000000350F/Sounds/000000002D36.02C/0000002AA6D5.03F.ogg", dict(max=0.35)),   # 3인칭 질풍참 클립: 11kHz 칼 울림 "슉", 0.12초 정점 (돌진 0.25초)
    ("genji",  "dash_slash", G3P + "00000000350F/Sounds/000000002D37.02C/0000002AA6D8.03F.ogg", dict(max=0.55)),   # 같은 클립: 베는 소리 0.04초·0.34초 (도착 직후 두 번째 베기)
    ("genji",  "deflect",    G3P + "0000000035CC/Sounds/000000002D98.02C/*.ogg", dict(max=0.8, n=3)),   # 튕겨내기 시작: 와키자시 꺼내는 쇳소리 (3kHz)
    ("genji",  "jump",       GFX + "0000000033F4/Sounds/0000000016D2.02C/*.ogg", dict(max=0.6, n=4, gain=0.8)),   # 2단 점프 클립
    ("genji",  "jump_voice", GVO + "Jumping/*.ogg", dict(VO, n=3)),                                      # (신음)
    ("genji",  "climb",      GFX + "0000000033F1/Sounds/0000000016DC.02C/*.ogg", dict(max=0.4, n=6, gain=0.8)),   # 벽 타기 클립: 손 짚는 소리
    ("genji",  "deflect_hit", GFX + "0000000024A2/Sounds/000000002D10.02C/*.ogg", dict(max=0.7, n=3)),  # 튕겨내기 맞음 클립 (쇳소리 3.5kHz)
    ("genji",  "sheathe",    GFX + "000000003555/Sounds/00000000FF84.02C/*.ogg", dict(max=1.0, n=3)),   # 튕겨내기 끝 클립
    # 능력 4 스티브 (마인크래프트, 이름이 그대로 있음)
    ("steve",  "sweep",      "mc_assets/steve/sounds/entity/player/attack/sweep*.ogg", dict(n=4, max=1.0)),
    ("steve",  "crit",       "mc_assets/steve/sounds/entity/player/attack/crit*.ogg", dict(n=3, max=1.0)),
    ("steve",  "strong",     "mc_assets/steve/sounds/entity/player/attack/strong*.ogg", dict(n=3, max=1.0)),
    ("steve",  "hurt",       "mc_assets/steve/sounds/damage/hit*.ogg", dict(n=3, max=1.0)),
    ("steve",  "explode",    "mc_assets/tnt/sounds/random/explode*.ogg", dict(n=4, max=2.0)),
    ("steve",  "fuse",       "mc_assets/tnt/sounds/random/fuse.ogg", dict(max=2.0)),
    ("steve",  "bow",        "mc_assets/bow/sounds/random/bow.ogg", dict(max=1.0)),
    ("steve",  "bowhit",     "mc_assets/bow/sounds/random/bowhit*.ogg", dict(n=4, max=1.0)),
    ("steve",  "weak",       "mc_assets/diamond_sword/sounds/entity/player/attack/weak*.ogg", dict(n=4, max=1.0)),
    ("steve",  "eat",        "mc_assets/golden_apple/sounds/random/eat*.ogg", dict(n=3, max=1.0)),
    ("steve",  "burp",       "mc_assets/golden_apple/sounds/random/burp.ogg", dict(max=1.5)),
    ("steve",  "place",      "mc_assets/tnt/sounds/dig/grass*.ogg", dict(n=4, max=1.0)),
    ("steve",  "golem_summon", "mc_assets/iron_golem/sounds/mob/irongolem/repair.ogg", dict(max=1.5)),
    ("steve",  "golem_step", "mc_assets/iron_golem/sounds/mob/irongolem/walk*.ogg", dict(n=4, max=1.0)),
    ("steve",  "golem_attack", "mc_assets/iron_golem/sounds/mob/irongolem/throw.ogg", dict(max=1.0)),
    ("steve",  "golem_hurt", "mc_assets/iron_golem/sounds/mob/irongolem/hit*.ogg", dict(n=4, max=1.0)),
    ("steve",  "golem_death", "mc_assets/iron_golem/sounds/mob/irongolem/death.ogg", dict(max=2.0)),
    # 능력 6 야스오: 롤 이벤트 → .wem 은 tools/lol_sound_map.py 가 만든 표 (효과음 sound_map.json, 한국어 보이스 vo_ko_map.json)
    ("yasuo",  "attack",     "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoBasicAttack_OnCast", dict(n=3, max=1.0)),
    ("yasuo",  "attack_hit", "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoBasicAttack_OnHit", dict(n=3, max=1.0)),
    ("yasuo",  "crit",       "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoCritAttack_OnHit", dict(n=2, max=1.2)),
    ("yasuo",  "q",          "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoQW_OnCast", dict(n=3, max=1.2)),
    ("yasuo",  "q_hit",      "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoQ_hit", dict(n=2, max=1.2)),
    ("yasuo",  "q3_ready",   "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoQ3W_OnBuffActivate", dict(n=1, max=2.0)),
    ("yasuo",  "q3_launch",       "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoQ3W_missilelaunch", dict(n=2, max=1.5)),
    ("yasuo",  "q3_hit",     "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoQ3W_hit", dict(n=2, max=1.5)),
    ("yasuo",  "w",          "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoWMovingWall_OnCast", dict(n=1, max=2.0)),
    ("yasuo",  "w_hit",      "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoWMovingWall_hit", dict(n=2, max=1.0)),
    ("yasuo",  "e",          "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoDashWrapper_cast", dict(n=2, max=1.2)),
    ("yasuo",  "e_hit",      "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoDashWrapper_hit", dict(n=2, max=1.0)),
    ("yasuo",  "r",          "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoRDummySpell_OnCast", dict(n=2, max=1.5)),
    ("yasuo",  "r_combo",    "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoRKnockUpCombo_OnBuffActivate", dict(n=2, max=1.5)),
    ("yasuo",  "r_land",     "map:lol_yasuo/sounds/sound_map.json:Play_sfx_Yasuo_YasuoRKnockUpCombo_hit_land", dict(n=2, max=1.5)),
    ("yasuo",  "vo_qa",      "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoQ1_cast3D", dict(VO, n=4)),
    ("yasuo",  "vo_qb",      "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoQ2_cast3D", dict(VO, n=2)),
    ("yasuo",  "vo_q3",      "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoQ3Wrapper_cast3D", dict(VO, n=2)),
    ("yasuo",  "vo_w",       "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoW_cast3D", dict(VO, n=3)),
    ("yasuo",  "vo_e",       "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoEDash_cast3D", dict(VO, n=4)),
    ("yasuo",  "vo_r",       "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoR_cast3D", dict(VO, n=3)),
    ("yasuo",  "vo_attack",  "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_YasuoBasicAttack_cast3D", dict(VO, n=4, max=1.5)),
    ("yasuo",  "vo_kill",    "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_Attack2DGeneral", dict(VO, n=6, max=6.0)),
    # 캡틴 아메리카: 마블 라이벌즈 Wwise 이벤트를 tools/captain_sounds.py 가 겹대로 섞어 둔 wav (대사는 영어, 게임에 한국어 음성 없음)
] + [("captain", n, f"marvel_rivals/wav/{n}[0-9].wav", o) for n, o in [
    ("punch", dict(n=1, max=0.4)), ("punch_b", dict(n=1, max=0.4)), ("punch_hit", dict(n=2, max=0.5)),
    ("guard_up", dict(max=0.6)), ("guard_down", dict(max=0.5)), ("block", dict(n=2, max=0.5)),
    ("throw", dict(n=1, max=0.7)), ("shield_hit", dict(n=2, max=0.5)), ("catch", dict(max=0.5)),
    ("rico", dict(max=1.0)), ("sprint", dict(max=0.6)), ("slide", dict(max=0.7)),
    ("vo_equip", dict(VO, n=2)), ("vo_throw", dict(VO, n=2)), ("vo_rico", dict(VO, n=2)),
    ("vo_kill", dict(VO, n=6)),
    ("hurt", dict(VO, n=3, max=1.2)), ("death", dict(VO, n=2)),
]] + [
    ("yasuo",  "vo_equip",   "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_Move2DStandard", dict(VO, n=6, max=6.0)),
    ("yasuo",  "vo_death",   "map:lol_yasuo/sounds/vo_ko_map.json:Play_vo_Yasuo_Death3D", dict(VO, n=4, max=6.0)),
]
RATE = 44100          # 효과음 기본. 대사는 VO 에서 22050
MAX_SEC = 3.0         # 옵션에 max 가 없을 때
MAX_VARIANTS = 4
PEAK = 0.89           # 정규화 목표 (-1 dBFS)
SILENCE_DB = -50.0    # 앞쪽 무음 자르기 기준
FADE_MS = 30
# -----------------------------------------------------------------------------

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT_DIR = os.path.join(REPO, "Cube", "Cube", "assets", "sounds")


def main_checkout():
    """worktree 에서도 메인 체크아웃(ext/, out/ 이 있는 곳)을 찾는다"""
    try:
        common = subprocess.check_output(["git", "-C", REPO, "rev-parse", "--path-format=absolute", "--git-common-dir"], text=True).strip()
        return os.path.dirname(common)
    except Exception:
        return REPO


MAIN = main_checkout()
SRC = os.path.join(MAIN, "out")
VGM = os.path.join(MAIN, "ext", "vgmstream", "vgmstream-cli.exe")


def fnv1(s):
    h = 2166136261
    for b in s.lower().encode():
        h = (h * 16777619) & 0xFFFFFFFF
        h ^= b
    return h


def bnk_events(path):
    """Wwise 이벤트 bnk → {이벤트 id: [wem id ...]}. 사운드(2)의 부모 랜덤/스위치 컨테이너(5, 6)는 본문 안 id 로 찾는다"""
    d = open(path, "rb").read()
    objs, p = {}, 0
    while p + 8 <= len(d):
        tag, sz = d[p:p + 4], struct.unpack_from("<I", d, p + 4)[0]
        if tag == b"HIRC":
            q = p + 12
            for _ in range(struct.unpack_from("<I", d, p + 8)[0]):
                t, s, oid = d[q], struct.unpack_from("<I", d, q + 1)[0], struct.unpack_from("<I", d, q + 5)[0]
                objs[oid] = (t, d[q + 9:q + 5 + s])
                q += 5 + s
        p += 8 + sz
    children = {}
    for oid, (t, b) in objs.items():
        if t in (2, 5, 6):
            for k in range(len(b) - 3):
                v = struct.unpack_from("<I", b, k)[0]
                if v != oid and v in objs and objs[v][0] in (5, 6):
                    children.setdefault(v, set()).add(oid)

    def wems(oid, depth=0):
        t, b = objs[oid]
        if t == 2:
            return {struct.unpack_from("<I", b, 5)[0]}
        r = set()
        if depth < 6:
            for c in children.get(oid, ()):
                r |= wems(c, depth + 1)
        return r

    ev = {}
    for oid, (t, b) in objs.items():
        if t != 4:
            continue
        w = set()
        for a in struct.unpack_from("<%dI" % b[0], b, 1):
            if a in objs and objs[a][0] == 3:
                at, tgt = struct.unpack_from("<HI", objs[a][1], 0)
                if (at >> 8) == 4 and tgt in objs:       # Play
                    w |= wems(tgt)
        ev[oid] = sorted(w)
    return ev


def sources(spec):
    if spec.startswith("lol:"):
        _, bnk, name = spec.split(":", 2)
        bnk = os.path.join(SRC, bnk)
        ids = bnk_events(bnk).get(fnv1(name), [])
        sfx = os.path.join(os.path.dirname(bnk), "sfx")
        return [os.path.join(sfx, "%d.wem" % i) for i in ids if os.path.exists(os.path.join(sfx, "%d.wem" % i))]
    if spec.startswith("map:"):      # tools/lol_sound_map.py 표: {이벤트 이름: [.wem 경로 (표 폴더 기준)]}
        _, table, name = spec.split(":", 2)
        table = os.path.join(SRC, table)
        if not os.path.exists(table):
            return []
        files = json.load(open(table)).get(name, [])
        return [os.path.join(os.path.dirname(table), f) for f in files if os.path.exists(os.path.join(os.path.dirname(table), f))]
    return [p for g in spec.split("|") for p in sorted(glob.glob(os.path.join(SRC, g)))]     # "a|b" = 여러 glob 차례로


def decode(path):
    """vgmstream → (float32 모노 배열, 샘플레이트)"""
    fd, tmp = tempfile.mkstemp(suffix=".wav")
    os.close(fd)
    try:
        subprocess.run([VGM, "-o", tmp, path], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        with wave.open(tmp) as w:
            ch, sr, sw, n = w.getnchannels(), w.getframerate(), w.getsampwidth(), w.getnframes()
            raw = w.readframes(n)
    finally:
        os.remove(tmp)
    if sw != 2:
        raise RuntimeError("vgmstream 출력이 16bit 가 아님: %s" % path)
    a = np.frombuffer(raw, "<i2").astype(np.float32).reshape(-1, ch) / 32768.0
    return a.mean(axis=1), sr


def resample(x, sr, rate):
    if sr == rate or len(x) == 0:
        return x
    n = int(round(len(x) * rate / sr))
    X = np.fft.rfft(x)
    m = n // 2 + 1
    Y = np.zeros(m, dtype=complex)
    k = min(m, len(X))
    Y[:k] = X[:k]
    return (np.fft.irfft(Y, n) * (n / len(x))).astype(np.float32)


def process(x, sr, opt):
    rate = opt.get("rate", RATE)
    x = resample(x, sr, rate)
    thr = 10 ** (SILENCE_DB / 20)
    nz = np.nonzero(np.abs(x) > thr)[0]
    if len(nz):
        x = x[max(0, nz[0] - int(0.005 * rate)):nz[-1] + 1]
    mx = int(opt.get("max", MAX_SEC) * rate)
    if len(x) > mx:
        x = x[:mx].copy()
        f = min(len(x), int(FADE_MS * rate / 1000))
        x[-f:] *= np.linspace(1, 0, f, dtype=np.float32)
    peak = float(np.max(np.abs(x))) if len(x) else 0.0
    if opt.get("norm", True) and peak > 1e-4:
        x = x * (PEAK / peak)
    x = x * opt.get("gain", 1.0)
    return np.clip(x, -1, 1), rate


def write_wav(path, x, rate):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes((x * 32767).astype("<i2").tobytes())


def clear_old(group, name):
    d = os.path.join(OUT_DIR, group)
    for f in glob.glob(os.path.join(d, name + "*.wav")):
        rest = os.path.basename(f)[len(name):-4]
        if rest == "" or rest.isdigit():
            os.remove(f)


def convert(groups):
    total_files = total_bytes = 0
    for group, name, spec, opt in SOUNDS:
        if groups and group not in groups:
            continue
        src = sources(spec)[: opt.get("n", MAX_VARIANTS)]
        if not src:
            print("[skip] %s/%s: 원본 없음 (%s)" % (group, name, spec))
            continue
        clear_old(group, name)
        for i, s in enumerate(src):
            x, sr = decode(s)
            y, rate = process(x, sr, opt)
            out = os.path.join(OUT_DIR, group, "%s%s.wav" % (name, "" if len(src) == 1 else i + 1))
            write_wav(out, y, rate)
            total_files += 1
            total_bytes += os.path.getsize(out)
        print("[ok] %s/%s  %d개  (%s)" % (group, name, len(src), os.path.basename(src[0])))
    print("[done] %d files, %.1f KB -> %s" % (total_files, total_bytes / 1024, OUT_DIR))


def ogg_wem_dur(p):
    """빠른 길이 (디코딩 없이): ogg 는 마지막 granule, 아니면 vgmstream -m"""
    with open(p, "rb") as f:
        h = f.read(64)
        if h[:4] == b"OggS" and h[29:35] == b"vorbis":
            rate = struct.unpack_from("<I", h, 40)[0]
            f.seek(0, 2)
            n = f.tell()
            f.seek(max(0, n - 65536))
            t = f.read()
            i = t.rfind(b"OggS")
            return struct.unpack_from("<q", t, i + 6)[0] / rate
    o = subprocess.run([VGM, "-m", p], capture_output=True, text=True).stdout
    for line in o.splitlines():
        if line.startswith("play duration"):
            a = line.split("(")[1].split(" ")[0]
            mm, ss = a.split(":")
            return int(mm) * 60 + float(ss)
    return -1.0


def scan(root):
    from collections import defaultdict
    by = defaultdict(list)
    for dp, _, fn in os.walk(root):
        for f in fn:
            if f.lower().endswith((".ogg", ".wem")):
                by[dp].append(ogg_wem_dur(os.path.join(dp, f)))
    for dp, l in sorted(by.items(), key=lambda kv: -len(kv[1])):
        l.sort()
        print("%5d  %5.2f-%5.2fs  med %.2f  %s" % (len(l), l[0], l[-1], l[len(l) // 2], os.path.relpath(dp, root)))


def audition(folder, out):
    os.makedirs(out, exist_ok=True)
    for f in sorted(os.listdir(folder)):
        if f.lower().endswith((".ogg", ".wem")):
            x, sr = decode(os.path.join(folder, f))
            y, rate = process(x, sr, dict(max=8.0, rate=22050))
            write_wav(os.path.join(out, "%05.2fs_%s.wav" % (len(x) / sr, os.path.splitext(f)[0])), y, rate)
    print("[audition] ->", out)


def lol_events(bnk):
    ev = bnk_events(bnk)
    spells = ["BasicAttack", "BasicAttack2", "BasicAttack3", "BasicAttack4", "CritAttack", "Q", "QW", "Q2", "Q2W", "Q3", "Q3W", "W", "WMovingWall",
              "E", "DashWrapper", "R", "RKnockUpComboW", "Passive", "Recall", "Death"]
    champ = os.path.basename(bnk).split("_")[0]
    known = {}
    for sp in spells:
        for su in ["", "_OnCast", "_OnHit", "_cast", "_hit", "_OnBuffActivate", "_OnBuffDeactivate", "_OnMissileLaunch", "_OnMissileHit"]:
            n = "Play_sfx_%s_%s%s%s" % (champ, champ, sp, su)
            known[fnv1(n)] = n
    for e, w in sorted(ev.items(), key=lambda kv: known.get(kv[0], "~%d" % kv[0])):
        print("%-55s %2d wem  %s" % (known.get(e, "? %d" % e), len(w), " ".join(map(str, w[:6]))))


def at_main(p):
    """상대 경로는 지금 폴더에 없으면 메인 체크아웃 기준으로"""
    return p if os.path.isabs(p) or os.path.exists(p) else os.path.join(MAIN, p)


if __name__ == "__main__":
    a = sys.argv[1:]
    if not os.path.exists(VGM):
        sys.exit("vgmstream-cli 없음: %s" % VGM)
    if a[:1] == ["--list"]:
        for g, n, s, o in SOUNDS:
            print("%-7s %-11s %3d  %s" % (g, n, len(sources(s)), s))
    elif a[:1] == ["--scan"]:
        scan(at_main(a[1]))
    elif a[:1] == ["--audition"]:
        audition(at_main(a[1]), a[2])
    elif a[:1] == ["--lol-events"]:
        lol_events(at_main(a[1]))
    else:
        convert(set(a))
