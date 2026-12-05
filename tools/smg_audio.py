"""슈퍼 마리오 갤럭시 효과음 → WAV (능력 7 마리오). 원본은 읽기만 한다.

  python -E tools/smg_audio.py names [글자]          효과음 이름 목록 (smr.baa 의 bstn, 글자가 들어간 것만)
  python -E tools/smg_audio.py trace <이름>           이름 → 효과음 표 → 시퀀스 → 뱅크·악기·음 → 파형 (어떻게 찾았는지 출력)
  python -E tools/smg_audio.py export                 아래 EXPORT 표의 효과음을 Cube/Cube/assets/sounds/mario/<엔진 이름>.wav 로
  python -E tools/smg_audio.py clean                  (원본 덤프가 없을 때) 이미 구운 mario/*.wav 의 앨리어싱 잡음 띠를 걷는다
  python -E tools/smg_audio.py resampletest           리샘플러 자체 확인 (원본 필요 없음)

읽음: out/smg/smr.baa (tools/smg_extract.py 가 디스크에서 꺼낸 오디오 표), out/smg/disc/files/AudioRes/Waves/*.aw (파형)
형식 (닌텐도 JAudio2, 젤다 황혼·선샤인과 같은 계열):
  BAA   'AA_<' + 덩어리 표: bst(효과음 표) bstn(이름) bsc(효과음 시퀀스) ws(파형 시스템 WSYS) bnk(악기 뱅크 IBNK)
  WSYS  WINF: AW 파일마다 파형 정보(형식, 기준음, 샘플 레이트, AW 안 위치·길이, 반복), WBCT/SCNE/C-DF: 파형 번호 표
  AW    파형 데이터. 형식 0 = ADPCM4 (AFC: 9바이트에 16샘플), 3 = PCM16
"""
import os, struct, sys, wave
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SMG = os.path.join(ROOT, "out", "smg")
BAA = os.path.join(SMG, "smr.baa")
WAVES = [os.path.join(SMG, "disc", "files", "AudioRes", "Waves"),                 # 파형은 두 곳에 나뉘어 있다
         os.path.join(SMG, "disc", "files", "KrKorean", "AudioRes", "Waves")]     # (한국어판 전용 뱅크 64 등)
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "sounds", "mario")

# AFC(ADPCM4) 예측 계수 16쌍
AFC_COEF = [(0, 0), (0x0800, 0), (0, 0x0800), (0x0400, 0x0400), (0x1000, -0x0800), (0x0E00, -0x0600), (0x0C00, -0x0400),
            (0x1200, -0x0A00), (0x1068, -0x08C8), (0x12C0, -0x0B40), (0x1400, -0x0C00), (0x0800, -0x0800),
            (0x0400, -0x0400), (-0x0400, 0x0400), (-0x0400, 0), (-0x0800, 0)]


def u8(d, o): return d[o]
def u16(d, o): return struct.unpack_from(">H", d, o)[0]
def s16(d, o): return struct.unpack_from(">h", d, o)[0]
def u32(d, o): return struct.unpack_from(">I", d, o)[0]
def f32(d, o): return struct.unpack_from(">f", d, o)[0]


def baa_chunks(d):
    """덩어리 표 → {'bst': (시작, 끝), 'bstn': .., 'bsc': .., 'ws': {id: 시작}, 'bnk': {id: 시작}}"""
    out = {"ws": {}, "bnk": {}}
    p = 4
    while p < len(d):
        tag = d[p:p + 4]
        if tag == b">_AA":
            break
        if tag in (b"bst ", b"bstn", b"bsc ", b"bfca"):
            out[tag.decode().strip()] = (u32(d, p + 4), u32(d, p + 8)); p += 12
        elif tag == b"ws  ":
            out["ws"][u32(d, p + 4)] = u32(d, p + 8); p += 16
        elif tag == b"bnk ":
            out["bnk"][u32(d, p + 4)] = u32(d, p + 8); p += 12
        elif tag == b"bms ":
            p += 16
        else:
            raise ValueError("BAA: 모르는 덩어리 %r at %x" % (tag, p))
    return out


def wsys(d, o):
    """WSYS → {'id', 'waves': {파형 번호: dict(aw, fmt, key, rate, off, size, loop, ls, le, n)}}"""
    wid = u32(d, o + 8)
    winf, wbct = o + u32(d, o + 0x10), o + u32(d, o + 0x14)
    groups = []
    for gi in range(u32(d, winf + 4)):
        g = o + u32(d, winf + 8 + gi * 4)
        aw = d[g:g + 0x70].split(b"\0")[0].decode()
        ws = []
        for wi in range(u32(d, g + 0x70)):
            w = o + u32(d, g + 0x74 + wi * 4)
            ws.append(dict(aw=aw, fmt=u8(d, w + 1), key=u8(d, w + 2), rate=f32(d, w + 4), off=u32(d, w + 8), size=u32(d, w + 0xC),
                           loop=u32(d, w + 0x10) == 0xFFFFFFFF, ls=u32(d, w + 0x14), le=u32(d, w + 0x18), n=u32(d, w + 0x1C)))
        groups.append(ws)
    # WBCT → SCNE 마다 C-DF: 그룹 순서대로 (awid u16, 파형 번호 u16)
    waves = {}
    for si in range(u32(d, wbct + 8)):
        sc = o + u32(d, wbct + 0xC + si * 4)
        cdf = o + u32(d, sc + 0xC)
        for wi in range(u32(d, cdf + 4)):
            e = o + u32(d, cdf + 8 + wi * 4)
            num = u16(d, e + 2)
            if si < len(groups) and wi < len(groups[si]):
                waves[num] = groups[si][wi]
    return dict(id=wid, waves=waves, groups=groups)


def decode(w):
    """파형 하나 → int16 배열"""
    path = next((os.path.join(p, w["aw"]) for p in WAVES if os.path.exists(os.path.join(p, w["aw"]))), None)
    if path is None:
        raise FileNotFoundError(w["aw"] + " (python -E tools/smg_extract.py disc 로 AudioRes·KrKorean/AudioRes 를 뽑았는지)")
    raw = open(path, "rb").read()[w["off"]:w["off"] + w["size"]]
    if w["fmt"] == 3:
        return np.frombuffer(raw, ">i2").astype(np.int16)
    if w["fmt"] != 0:
        raise ValueError("형식 %d 은 아직 안 함" % w["fmt"])
    out = np.zeros(len(raw) // 9 * 16, np.int32)
    h1 = h2 = 0
    k = 0
    for f in range(len(raw) // 9):
        b = raw[f * 9:f * 9 + 9]
        scale, (c0, c1) = 1 << (b[0] >> 4), AFC_COEF[b[0] & 0xF]
        for i in range(16):
            n = (b[1 + i // 2] >> (4 if i % 2 == 0 else 0)) & 0xF
            if n >= 8:
                n -= 16
            s = ((n * scale) << 11) + c0 * h1 + c1 * h2
            s = max(-32768, min(32767, s >> 11))
            h2, h1 = h1, s
            out[k] = s
            k += 1
    return out[:w["n"]].astype(np.int16) if w["n"] else out.astype(np.int16)


def se_index(d, ch):
    """이름 → (분류 번호, 분류 안 순번). bstn: 갈래 0 = SE, 갈래 → 분류(이름, 항목 이름들)"""
    sn = ch["bstn"][0]
    cstr = lambda o: d[o:d.index(b"\0", o)].decode("ascii", "replace")
    sec = sn + u32(d, sn + 0x24)
    out = {}
    for gi in range(u32(d, sec)):
        g = sn + u32(d, sec + 8 + gi * 4)
        for k in range(u32(d, g)):
            out[cstr(sn + u32(d, g + 8 + k * 4))] = (gi, k)
    return out


# 효과음 시퀀스(JAudio2 BMS) 명령 길이. 모르는 명령을 만나면 그 트랙 읽기를 멈춘다
OPLEN = {0xC1: 5, 0xC3: 4, 0xC5: 1, 0xC7: 4, 0xE1: 3, 0xDA: 5, 0xD8: 4, 0xD9: 4, 0xD0: 3, 0x93: 2, 0xB3: 4, 0xB8: 3,
         0x80: 2, 0x88: 3, 0xEA: 4, 0xF0: 2, 0xE0: 3, 0xE6: 3, 0xE7: 3, 0xA4: 3, 0xAC: 4, 0xFD: 1, 0xFE: 1}


def se_notes(d, ch, gi, k):
    """효과음 하나 → [(뱅크, 악기, 음들, 세기)] (트랙마다). C1 로 여는 트랙을 따라가고, C3 공통 서브루틴은 건너뛴다.
    E1 bb pp = 뱅크·악기, 0x00~0x7F nn vv ll = 음 켜기, DA 01 = 기준음 · DA 08 = 변형 개수 + B3 = 그중 무작위 음"""
    sc = ch["bsc"][0]
    G = sc + u32(d, sc + 8 + 4 * gi)
    start = sc + u32(d, G + 4 + 4 * k)
    todo, seen, res = [start], set(), []
    while todo:
        p = todo.pop()
        if p in seen:
            continue
        seen.add(p)
        bank = prog = None
        regs = {}
        events = []          # (틱, 음, 세기)
        variants = False     # True: 음들이 동시에 울리는 게 아니라 무작위로 하나 (마리오 목소리 변형 등)
        t = 0
        for _ in range(400):
            op = d[p]
            if op < 0x80:                                   # 음 켜기: 음, 목소리 번호, 세기, 다음 음까지 틱
                if not 1 <= d[p + 2] <= 127:
                    break                                   # 세기가 말이 안 되면 명령 길이를 잘못 센 것: 이 트랙은 여기까지
                events.append((t, op, d[p + 2]))
                t += d[p + 3]
                p += 4
                continue
            if op == 0xFF:
                break
            if op == 0xC1:
                todo.append(sc + (u32(d, p + 1) & 0xFFFFFF))
            elif op == 0xE1:
                bank, prog = d[p + 1], d[p + 2]
            elif op == 0xDA:
                regs[d[p + 1]] = u32(d, p + 1) & 0xFFFFFF
            elif op == 0xF0:                                # 기다림 (틱)
                t += d[p + 1]
            elif op == 0xB3:                                # 레지스터로 고른 음 (기준음 DA 01, 개수 DA 08) = 무작위 변형
                base, cnt = regs.get(1, 60), max(1, regs.get(8, 1))
                events += [(t, base + i, d[p + 3]) for i in range(cnt)]
                variants = True
                break                                       # 무작위 음 다음은 트랙 끝
            if op not in OPLEN:
                break
            p += OPLEN[op]
        if bank is not None and events:
            res.append(dict(bank=bank, prog=prog, events=events, variants=variants,
                            notes=[(n, v) for _, n, v in events]))
    return res


TICK = 60.0 / (120.0 * 48.0)     # 효과음 시퀀스 1틱 (공통 서브루틴의 템포 120, 1박 48틱)
OUT_RATE = 32000
MAX_LEN = 2.5                    # 효과음 하나 최대 길이 (초)
HIGHPASS = 110.0                 # 이 아래 저음은 걷어 낸다 (마리오 목소리 기본음은 200Hz 위)
PEAK = 0.69                      # 내보낼 때 봉우리 크기 (예전 0.55 + tanh 결과와 같은 크기)
CLEAN_CUT = 9000.0               # clean: 이미 구운 파일에서 이 위(앨리어싱 잡음 띠)를 걷는다


def lowpass(x, fc, taps=255):
    """창 씌운 sinc 저역 통과 (위상 0). fc = 샘플당 주기 (0~0.5)"""
    t = np.arange(taps) - taps // 2
    h = 2 * fc * np.sinc(2 * fc * t) * np.blackman(taps)
    return np.convolve(x, h / h.sum(), "same")


def resample(src, ratio, n):
    """src 를 ratio 배 빠르게 읽어 n 샘플. 예전엔 np.interp 만 써서 음을 올릴 때(목소리 뱅크 8배 등) 접힌 앨리어싱이
    '치익' 잡음으로 들렸다 → 올릴 땐 먼저 새 나이퀴스트 아래로 거르고, 내릴 땐 선형 보간이 만든 상(image)을 걸러 낸다"""
    if ratio > 1.0:
        src = lowpass(src, 0.45 / ratio)
    x = np.interp(np.arange(n) * ratio, np.arange(len(src)), src)
    return lowpass(x, 0.45 * ratio) if ratio < 0.95 else x


def clean():
    """원본 덤프 없이 이미 구운 mario/*.wav 의 잡음 띠(CLEAN_CUT 위)를 걷는다. 원본이 있으면 export 가 낫다"""
    for f in sorted(os.listdir(OUT)):
        if not f.endswith(".wav"):
            continue
        p = os.path.join(OUT, f)
        with wave.open(p) as w:
            rate, x = w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float64)
        before = np.abs(x).max()
        y = lowpass(x, CLEAN_CUT / rate)
        y *= before / max(np.abs(y).max(), 1.0)          # 크기는 그대로
        write_wav(p, np.clip(np.round(y), -32768, 32767), rate)
        print("  %-18s %d Hz" % (f, rate))


def render(d, ch, banks, wss, tracks, pick=None, max_len=None, highpass=None):
    """트랙들 → int16 (OUT_RATE). pick: 무작위 변형 트랙에서 고를 음 하나 (None 이면 첫 음). max_len: 이 길이(초)에서 자르고 줄여 끝낸다"""
    buf = np.zeros(int(OUT_RATE * (MAX_LEN + 0.5)), np.float64)
    cache = {}
    for tr in tracks:
        regions = banks.get(tr["bank"], {}).get(tr["prog"]) or []
        evs = tr["events"]
        if tr["variants"]:
            evs = [e for e in evs if e[1] == (pick if pick is not None else evs[0][1])][:1] or evs[:1]
        for tick, note, vel in evs:
            reg = next((r for r in regions if note <= r[0] and r[1]), None)
            if not reg:
                continue
            _, wsid, wnum, rvol, rpitch = reg[1][0]
            w = wss.get(wsid, {}).get("waves", {}).get(wnum)
            if not w:
                continue
            key = (w["aw"], w["off"])
            if key not in cache:
                cache[key] = decode(w).astype(np.float64) / 32768.0
            src = cache[key]
            # 구간 음높이가 옥타브 보정을 한다 (예: 음 96~127 구간 0.0625 = 4옥타브 내림, 목소리 뱅크 음 24 구간 8.0)
            ratio = 2.0 ** ((note - w["key"]) / 12.0) * (rpitch if rpitch > 0 else 1.0) * w["rate"] / OUT_RATE
            n = int(min(len(src) / ratio, OUT_RATE * MAX_LEN))
            if n <= 0:
                continue
            x = resample(src, ratio, n)
            gain = (vel / 127.0) * (rvol if 0 < rvol < 4 else 1.0)
            s = int(tick * TICK * OUT_RATE)
            if s >= len(buf):
                continue
            e = min(len(buf), s + n)
            buf[s:e] += x[:e - s] * gain
    # 원작 파형은 거의 꽉 차게 녹음돼 있고 AFC 특성상 낮은 주파수 쏠림(DC)이 쌓인다. 불 굉음·발 쿵 소리의 웅웅거림도 거슬려서
    # HIGHPASS Hz 아래를 2 번(2차) 걷어 내고,
    # 전에는 모든 소리를 0.98 까지 키워서 깨져 들렸다 → 봉우리를 PEAK 로 맞추고 넘치는 곳만 부드럽게 누른다
    a = np.exp(-2 * np.pi * (highpass or HIGHPASS) / OUT_RATE)
    for _ in range(2):
        y = np.empty_like(buf); px = py = 0.0
        for i, v in enumerate(buf):
            py = a * (py + v - px); px = v; y[i] = py
        buf = y
    nz = np.nonzero(np.abs(buf) > 1e-4)[0]
    buf = buf[:nz[-1] + 1] if len(nz) else buf[:1]
    if max_len and len(buf) > int(OUT_RATE * max_len):
        buf = buf[:int(OUT_RATE * max_len)]
        f = int(OUT_RATE * min(0.08, max_len * 0.3))
        buf[-f:] *= np.linspace(1, 0, f) ** 2
    peak = np.abs(buf).max()
    if peak > 0:
        buf *= PEAK / peak          # (예전 tanh 누르기는 맑은 음에 일그러짐을 더해서 뺐다)
    fade = min(len(buf), int(OUT_RATE * 0.01))
    if fade > 1:
        buf[-fade:] *= np.linspace(1, 0, fade)
    return (buf * 32767).astype(np.int16)


def bank_tables(d, ch):
    """IBNK id → {악기 번호: [(이 음까지, [(세기까지, wsys id, 파형 번호, 볼륨, 음높이)])]}"""
    banks = {}
    for o in ch["bnk"].values():
        bid = u32(d, o + 8)
        end = o + u32(d, o + 4)
        p, lst = o + 0x20, None
        while p + 8 <= end:
            if d[p:p + 4] == b"LIST":
                lst = p
            p += 8 + u32(d, p + 4)
            p = (p + 3) & ~3
        progs = {}
        if lst is not None:
            for pi in range(u32(d, lst + 8)):
                io = u32(d, lst + 12 + 4 * pi)
                if not io or d[o + io:o + io + 4] != b"Inst":
                    continue
                q = o + io + 4
                q += 4 + 4 * u32(d, q)          # 발진기
                q += 4 + 4 * u32(d, q)          # 무작위 (감도 칸은 없다: 바로 구간 수)
                regions = []
                try:
                    nreg = u32(d, q); q += 4
                    if nreg > 128:
                        raise ValueError
                    for _ in range(nreg):           # 구간: 이 음까지(u8+3), 세기 구간 수, [세기(u8+3), wsys u16, 파형 u16, 볼륨 f32, 음높이 f32]
                        key = d[q]; q += 4
                        nvel = u32(d, q); q += 4
                        if nvel > 16:
                            raise ValueError
                        vels = []
                        for _ in range(nvel):
                            vels.append((d[q], u16(d, q + 4), u16(d, q + 6), f32(d, q + 8), f32(d, q + 12)))
                            q += 16
                        regions.append((key, vels))
                except (ValueError, struct.error, IndexError):
                    continue                        # 구조를 모르는 악기는 건너뛴다
                progs[pi] = regions
        banks[bid] = progs
    return banks


# 엔진 이름 (ability_7.cpp 의 playSound("mario/<이름>")) → 갤럭시 효과음 이름 (smr.baa 의 bstn)
EXPORT = [   # (엔진 이름, 갤럭시 이름[, 변형 개수 최대 또는 고를 변형 음 목록, 최대 길이 초, 저음 걷기 Hz])
    ("fire",         "SE_OJ_MARIO_FIRE_BALL_OUT", 4, 0.55),   # 파이어볼 던지기 (뒤 1.2 초 불 굉음은 원작에선 공이 없어지며 끊긴다)
    ("fire_bound",   "SE_OJ_MARIO_FIRE_BALL_BOUND", 4, None, 260.0),   # 파이어볼 튕김 (터질 때도 이걸 작게: BREAK 는 부서지는 잡음이라 뺐다)
    ("hipdrop",      "SE_PM_PRE_HIPDROP"),             # 엉덩이 찍기 공중 돌기
    ("v_hipdrop",    "SE_PV_HIP_DROP"),                # 마리오 목소리
    ("hipdrop_land", "SE_PM_HIPDROP"),                 # 엉덩이 찍기 착지
    ("jump_broad",   "SE_PM_JUMP_LONG"),               # 멀리뛰기
    ("v_jump_broad", "SE_PV_JUMP_LONG"),               # 마리오 목소리
    ("mushroom_get", "SE_SY_SUPER_KINOKO_GET"),        # 버섯 먹기
    ("power_up",     "SE_SY_POWER_UP"),                # 커짐
    ("star_get",     "SE_SY_POWER_UP_2"),              # 스타
    ("v_star",       "SE_PV_POWER_STAR_GET"),          # 마리오 목소리
    ("stomp",        "SE_EM_STOMPED_S"),               # 밟기
    ("jump",         "SE_PM_JUMP_M", 1),               # 보통 점프 몸 소리
    ("v_jump",       "SE_PV_JUMP_S"),                  # 보통 점프 목소리 (짧은 기합 변형)
    ("land",         "SE_PM_LAND", 1, 0.35),           # 착지
    ("step_l",       "SE_PM_FOOTNOTE_L", [27], 0.22),  # 발소리 (변형 = 바닥 재질. 쿵 울리지 않는 단단한 바닥 것)
    ("step_r",       "SE_PM_FOOTNOTE_R", [33], 0.22),
]
MAX_VARIANTS = 4


def export():
    d = open(BAA, "rb").read()
    ch = baa_chunks(d)
    idx, banks = se_index(d, ch), bank_tables(d, ch)
    wss = {u32(d, o + 8): wsys(d, o) for o in ch["ws"].values()}
    os.makedirs(OUT, exist_ok=True)
    mine = {row[0] for row in EXPORT} | {"fire_hit", "v_select"}   # 예전에 내보냈다가 뺀 것도 지운다
    for f in os.listdir(OUT):                       # 예전 결과 (변형 개수가 바뀌었을 수 있음). sm64_voice.py 가 만든 것은 둔다
        if f.endswith(".wav") and f[:-4].rstrip("0123456789") in mine:
            os.remove(os.path.join(OUT, f))
    total = 0
    for row in EXPORT:
        name, se = row[:2]
        nvar = row[2] if len(row) > 2 else MAX_VARIANTS
        mlen = row[3] if len(row) > 3 else None
        hp = row[4] if len(row) > 4 else None
        tracks = se_notes(d, ch, *idx[se])
        var = next((t for t in tracks if t["variants"]), None)
        picks = (nvar if isinstance(nvar, list) else sorted({n for _, n, _ in var["events"]})[:nvar]) if var else [None]
        for i, pk in enumerate(picks):
            pcm = render(d, ch, banks, wss, tracks, pk, mlen, hp)
            fn = os.path.join(OUT, (name + (str(i + 1) if len(picks) > 1 else "")) + ".wav")
            write_wav(fn, pcm, OUT_RATE)
            total += os.path.getsize(fn)
            print("  %-16s %-30s %s %.2fs peak %d" % (os.path.basename(fn), se, "변형 %d" % pk if pk is not None else "", len(pcm) / OUT_RATE,
                                                   int(np.abs(pcm.astype(np.int32)).max())))
    print("smg_audio OK %d 개 %.2f MB -> %s" % (len(os.listdir(OUT)), total / 1e6, OUT))


def write_wav(path, pcm, rate):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(int(round(rate)))
        f.writeframes(pcm.astype("<i2").tobytes())


if __name__ == "__main__":
    if sys.argv[1:2] == ["clean"]:
        clean(); sys.exit()
    if sys.argv[1:2] == ["resampletest"]:      # 12 kHz 사인을 2배 올리면 출력 나이퀴스트(16k) 위라 사라져야 한다 (선형 보간만이면 8k 로 접힌다)
        t = np.arange(64000) / 32000.0
        y = resample(np.sin(2 * np.pi * 12000 * t), 2.0, 30000)[1000:-1000]
        z = resample(np.sin(2 * np.pi * 1000 * t), 2.0, 30000)[1000:-1000]
        assert np.sqrt(np.mean(y ** 2)) < 0.01 and np.sqrt(np.mean(z ** 2)) > 0.6, (np.sqrt(np.mean(y ** 2)), np.sqrt(np.mean(z ** 2)))
        print("resampletest OK"); sys.exit()
    d = open(BAA, "rb").read()
    ch = baa_chunks(d)
    if sys.argv[1:2] == ["export"]:
        export()
    if sys.argv[1:2] == ["names"]:
        for n in sorted(se_index(d, ch)):
            if len(sys.argv) < 3 or sys.argv[2] in n:
                print(n)
    if sys.argv[1:2] == ["trace"]:
        idx = se_index(d, ch)
        banks = bank_tables(d, ch)
        wss = {u32(d, o + 8): wsys(d, o) for o in ch["ws"].values()}
        for name in sys.argv[2:]:
            gi, k = idx[name]
            print("==", name, "분류", gi, "순번", k)
            for tr in se_notes(d, ch, gi, k):
                bank, prog, notes = tr["bank"], tr["prog"], tr["notes"]
                print("  %s 시각(틱) %s" % ("무작위 변형" if tr["variants"] else "차례/동시", [e[0] for e in tr["events"]][:10]))
                regions = banks.get(bank, {}).get(prog)
                print("  뱅크 %d 악기 %d 음 %s" % (bank, prog, notes[:8]), "악기 없음" if regions is None else "구간 %d" % len(regions))
                for note, vel in notes[:6]:
                    reg = next((r for r in (regions or []) if note <= r[0]), None)
                    if not reg or not reg[1]:
                        continue
                    v = reg[1][0]
                    w = wss.get(v[1], {}).get("waves", {}).get(v[2])
                    print("    음 %d → wsys %d 파형 %d %s" % (note, v[1], v[2], w and "%s key %d %.0fHz %.2fs" % (w["aw"], w["key"], w["rate"], w["n"] / w["rate"])))
    if sys.argv[1:2] == ["selftest"]:
        ws0 = wsys(d, ch["ws"][0])
        print("WSYS", ws0["id"], "groups", len(ws0["groups"]), "waves", len(ws0["waves"]))
        for num, w in list(ws0["waves"].items())[:6]:
            pcm = decode(w).astype(np.float64)
            env = [np.sqrt(np.mean(pcm[i:i + 2205] ** 2)) for i in range(0, len(pcm), 2205)]
            zc = np.mean(np.abs(np.diff(np.sign(pcm))) > 0)
            print(num, w["aw"], "fmt", w["fmt"], "key", w["key"], "rate", w["rate"], "samples", len(pcm),
                  "peak %d" % np.abs(pcm).max(), "zero-cross %.3f" % zc, "rms env", [int(x) for x in env[:8]])
