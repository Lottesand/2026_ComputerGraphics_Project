"""능력 1 캡틴: 마블 라이벌즈 Wwise 이벤트 → 섞은 WAV (out/marvel_rivals/wav/, git 제외). 그다음 sound_convert.py captain 이 게임용으로 다듬는다.
  python -E tools/captain_sounds.py            EVENTS 표대로 뽑기
  python -E tools/captain_sounds.py --list vo  이벤트 이름에 글자가 든 것 (이름, 겹 구조, 길이)

원본: out/marvel_rivals/raw/ 의 bnk (tools/mr_extract raw 로 뽑음). 효과음 .wem 은 bnk 안(DIDX/DATA), 대사 .wem 은 바깥 Media/<앞 두 자리>/<id>.wem
  (없으면 mr_extract raw 로 그 파일만 뽑는다). 한국어 음성은 게임에 없다 (영어·일본어·중국어) → 영어.
Wwise 이벤트 하나는 여러 겹(레이어 컨테이너·Play 여러 개)이 동시에, 랜덤 컨테이너는 그중 하나가 난다.
그래서 변형 k = 겹마다 k 번째 후보를 골라 한데 섞은 것. 이벤트 이름 ↔ id 는 FNV-1 (이름은 WwiseEvents 의 uasset 이름).
"""
import os, struct, subprocess, sys, tempfile, wave
import numpy as np
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import sound_convert as sc

MR = Path(sc.MAIN) / "out/marvel_rivals"
RAW = MR / "raw/Marvel/Content/WwiseAudio"
WAV = MR / "wav"
EXTRACT = Path(__file__).parent / "mr_extract/bin/Release/net10.0/mr_extract.dll"
SFX = "bnk_sfx_1022001.bnk"
VO = "English(US)/bnk_vo_1022001.bnk"
# (출력 이름, bnk, 이벤트 이름 또는 접두사*, 변형 수). 접두사* 면 그 이름으로 시작하는 이벤트마다 하나씩 (대사)
EVENTS = [
    ("punch", SFX, "sfx_1022001_left1_play", 2),          # 좌클 근접 1~4타 휘두르기
    ("punch_b", SFX, "sfx_1022001_left2_play", 2),
    ("punch_hit", SFX, "sfx_1022001_left_impact_play", 3),  # 근접이 맞았을 때
    ("guard_up", SFX, "sfx_1022001_right_start_play", 1),  # 우클 방패 들기
    ("guard_down", SFX, "sfx_1022001_right_end_play", 1),
    ("block", SFX, "sfx_1022001_right_impact_true_play", 3),   # 방패로 막음
    ("throw", SFX, "sfx_1022001_e_release_play", 2),       # E 방패 던지기
    ("shield_hit", SFX, "sfx_1022001_e_impact_play", 3),   # 날아간 방패가 맞힘·튕김
    ("catch", SFX, "sfx_1022001_e_end_play", 1),           # 방패가 손으로 돌아옴
    ("rico", SFX, "sfx_1022001_q_release1_play", 1),       # Q 튕기기 시작
    ("sprint", SFX, "sfx_1022001_shift_start_play", 1),    # Shift 달리기
    ("slide", SFX, "sfx_1022001_shift_land_play", 1),
    ("vo_equip", VO, "vo_1022*_switch_", 3),               # 장착 (영웅 교체 대사)
    ("vo_throw", VO, "vo_1022*_ability_e_", 3),            # E 대사
    ("vo_rico", VO, "vo_1022*_ko_ability_e_", 3),          # Q 대사 (방패로 처치)
    ("vo_kill", VO, "vo_1022*_ko_normal_", 6),             # 일반 처치 대사
    ("hurt", VO, "vo_10220_breath_got_hit_play", 3),       # 맞았을 때 신음
    ("death", VO, "vo_10220_breath_death_play", 2),        # 죽을 때 신음
]


def bnk_tree(path):
    """HIRC 객체 {id: (형, 본문)}, 부모 → 자식 목록, DIDX {wem id: (시작, 길이)}, DATA 시작 위치"""
    d = path.read_bytes()
    objs, didx, data, p = {}, {}, 0, 0
    while p + 8 <= len(d):
        tag, sz = d[p:p + 4], struct.unpack_from("<I", d, p + 4)[0]
        if tag == b"HIRC":
            q = p + 12
            for _ in range(struct.unpack_from("<I", d, p + 8)[0]):
                t, s, oid = d[q], struct.unpack_from("<I", d, q + 1)[0], struct.unpack_from("<I", d, q + 5)[0]
                objs[oid] = (t, d[q + 9:q + 5 + s])
                q += 5 + s
        elif tag == b"DIDX":
            for k in range(sz // 12):
                i, o, n = struct.unpack_from("<III", d, p + 8 + 12 * k)
                didx[i] = (o, n)
        elif tag == b"DATA":
            data = p + 8
        p += 8 + sz
    kids = {}
    for oid, (t, b) in objs.items():
        if t in (2, 5, 6, 9):
            for k in range(len(b) - 3):
                v = struct.unpack_from("<I", b, k)[0]
                if v != oid and v in objs and objs[v][0] in (5, 6, 9):
                    kids.setdefault(v, set()).add(oid)
                    break       # 맨 앞의 부모 id 하나만 (본문 뒤쪽 숫자를 부모로 착각하지 않게)
    return d, objs, kids, didx, data


def node(objs, kids, oid, depth=0):
    """('wem', id) | ('rand', [..]) | ('layer', [..])"""
    t, b = objs[oid]
    if t == 2:
        return ("wem", struct.unpack_from("<I", b, 5)[0])
    ch = [node(objs, kids, c, depth + 1) for c in sorted(kids.get(oid, ()))] if depth < 8 else []
    ch = [c for c in ch if c]
    if not ch:
        return None
    return ("layer" if t == 9 else "rand", ch)


def event_tree(objs, kids, eid):
    t, b = objs[eid]
    plays = []
    for a in struct.unpack_from("<%dI" % b[0], b, 1):
        if a in objs and objs[a][0] == 3:
            at, tgt = struct.unpack_from("<HI", objs[a][1], 0)
            if (at >> 8) == 4 and tgt in objs:
                n = node(objs, kids, tgt)
                if n:
                    plays.append(n)
    return ("layer", plays) if plays else None


def pick(n, k):
    """변형 k 의 wem 목록 (겹은 전부, 랜덤은 k 번째)"""
    if n[0] == "wem":
        return [n[1]]
    if n[0] == "rand":
        return pick(n[1][k % len(n[1])], k // len(n[1]))
    return [w for c in n[1] for w in pick(c, k)]


def count(n):
    if n[0] == "wem":
        return 1
    if n[0] == "rand":
        return sum(count(c) for c in n[1])
    return max(count(c) for c in n[1])


MEDIA = None


def media_path(wid):
    """바깥 Media 에 있는 .wem 의 pak 안 경로 (스트리밍 소리: 뱅크 DIDX 엔 앞부분만 들어 있다)"""
    global MEDIA
    if MEDIA is None:
        MEDIA = {l.rsplit("/", 1)[1][:-4]: l for l in (MR / "all_files.txt").read_text().splitlines() if l.endswith(".wem") and "/WwiseAudio/Media/" in l}
    return MEDIA.get(str(wid))


def wem_file(bnk, d, didx, data, wid):
    ext = media_path(wid)
    if ext:
        f = MR / "raw" / ext
        if not f.exists():
            subprocess.run(["dotnet", str(EXTRACT), "raw", ext, str(MR / "raw")], capture_output=True)
        if f.exists():
            return f
    if wid in didx:
        o, n = didx[wid]
        f = MR / "wem" / f"{wid}.wem"
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(d[data + o:data + o + n])
        return f
    return None


def mix(files):
    tracks = [sc.decode(str(f)) for f in files]
    sr = max(r for _, r in tracks)
    tracks = [sc.resample(x, r, sr) if r != sr else x for x, r in tracks]
    out = np.zeros(max(len(x) for x in tracks), np.float32)
    for x in tracks:
        out[:len(x)] += x
    return out, sr


def save(path, x, sr):
    y = np.clip(x / max(1.0, np.abs(x).max()), -1, 1)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
        w.writeframes((y * 32767).astype("<i2").tobytes())


def names_for(bnk_name):
    allf = (MR / "all_files.txt").read_text().split("\n")
    return [l.rsplit("/", 1)[1][:-7] for l in allf if "/WwiseEvents/" in l and l.endswith(".uasset") and ("1022001" in l or "/vo_1022" in l)]


def main():
    WAV.mkdir(parents=True, exist_ok=True)
    banks = {b: bnk_tree(RAW / b) for b in {e[1] for e in EVENTS}}
    names = names_for(None)
    if "--list" in sys.argv:
        key = sys.argv[sys.argv.index("--list") + 1]
        for b, (d, objs, kids, didx, data) in banks.items():
            for n in sorted(names):
                if key in n and sc.fnv1(n) in objs:
                    t = event_tree(objs, kids, sc.fnv1(n))
                    print(f"{n:55s} {count(t) if t else 0} 변형  {pick(t, 0) if t else ''}")
        return
    for out, b, ev, nvar in EVENTS:
        d, objs, kids, didx, data = banks[b]
        if ev.endswith("_") and "*" in ev:
            pre, suf = ev.split("*")
            cands = sorted(n for n in names if n.startswith(pre) and suf in n and sc.fnv1(n) in objs and not n.split(suf)[0].endswith("_ko"))
            trees = [event_tree(objs, kids, sc.fnv1(n)) for n in cands][:nvar]
            jobs = [(t, 0) for t in trees if t]
        else:
            t = event_tree(objs, kids, sc.fnv1(ev))
            if not t:
                print("없음:", ev)
                continue
            jobs = [(t, k) for k in range(min(nvar, count(t)))]
        for old in WAV.glob(f"{out}[0-9]*.wav"):
            old.unlink()
        for i, (t, k) in enumerate(jobs):
            files = [wem_file(RAW / b, d, didx, data, w) for w in pick(t, k)]
            files = [f for f in files if f]
            if not files:
                continue
            x, sr = mix(files)
            save(WAV / f"{out}{i + 1}.wav", x, sr)
            print(f"{out}{i + 1}: {len(files)} 겹 {len(x) / sr:.2f}s")


if __name__ == "__main__":
    main()
