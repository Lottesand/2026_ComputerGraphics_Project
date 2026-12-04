"""슈퍼 마리오 갤럭시 배경 음악 시퀀스(JAudio2 BMS) → wav. 원작 악기 뱅크(smr.baa 의 IBNK/WSYS)로 직접 연주한다

실행: python -E tools/smg_music.py export        아래 EXPORT 표 → Cube/Cube/assets/sounds/mario/<이름>.wav
      python -E tools/smg_music.py survey <이름>  트랙별 명령 개수·모르는 명령 (해석 확인용)
읽음: out/smg/disc/files/AudioRes/Seqs/JaiSeq.arc (smg_extract.py disc), out/smg/smr.baa, Waves (smg_audio.py 와 같은 곳)
무적 스타 음악은 스트림(.ast)이 아니라 시퀀스 smg_ev_mutekistar_a_cnv 다 (無敵スター).

명령 (트랙 바이트):
  00~7F nn vv ll    음 켜기: 음, 목소리 1~7, 세기            81~87  그 목소리 끄기
  80 xx / 88 xxxx   기다림 (틱)                              F0 VLQ 기다림 (가변 길이)
  C1 tt aaaaaa      트랙 열기                                C3 aaaaaa 부르기 / C5 돌아가기
  C7 cc aaaaaa      뛰기 (cc 0 = 무조건. 뒤로 뛰면 반복)     FF 끝
  E0 tttt 템포(BPM)  E2 bb 뱅크  E3 pp 악기                  D8 rr vvvv 레지스터 (0x62 = 1박 틱 수)
  94~9F 연주 값 (종류 0 볼륨, 1 음높이, 3 좌우 ...) — 볼륨만 쓴다
악기 소리: 구간(음·세기)으로 파형을 고르고, 파형 반복 구간이 있으면 음이 켜져 있는 동안 돈다. 끄면 짧게 줄어든다(RELEASE).
"""
import os, sys, wave
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import smg_audio as A
import smg_lib as L

ROOT = A.ROOT if hasattr(A, "ROOT") else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEQ_ARC = os.path.join(ROOT, "out", "smg", "disc", "files", "AudioRes", "Seqs", "JaiSeq.arc")
OUT = A.OUT
RATE = 32000
HIGHPASS = 70.0                 # 음악은 베이스·큰북이 있어서 효과음(110)보다 낮게
RELEASE = 0.12                  # 음 끈 뒤 줄어드는 시간 (초)
EXPORT = [("star_bgm", "smg_ev_mutekistar_a_cnv", 12.0)]   # (엔진 이름, 시퀀스, 길이 초)
MUTE_TRACKS = {0}               # 트랙 0 = 화음 정보 트랙 (악기를 0~25 번 차례로 바꿔 가며 같은 음만 낸다. JaiChord .cit 용) → 소리 안 냄

# 명령 길이 (바이트, 명령 포함). 음 켜기·끄기·기다림·F0 은 따로
OPLEN = {0x94: 3, 0x96: 4, 0x97: 5, 0x98: 3, 0x9A: 4, 0x9B: 5, 0x9C: 4, 0x9D: 5, 0x9E: 5, 0x9F: 6,
         0xA0: 3, 0xA1: 3, 0xA2: 3, 0xA3: 3, 0xA4: 3, 0xA5: 3, 0xA6: 4, 0xA7: 4, 0xA9: 5, 0xAA: 5, 0xAC: 4, 0xAD: 4, 0xAE: 1,
         0xB1: 3, 0xB8: 3, 0xB9: 3,
         0xC1: 5, 0xC2: 4, 0xC3: 4, 0xC4: 5, 0xC5: 1, 0xC6: 2, 0xC7: 5, 0xC8: 5, 0xCB: 3, 0xCC: 3,
         0xD0: 3, 0xD1: 3, 0xD2: 3, 0xD5: 3, 0xD6: 2, 0xD8: 4, 0xD9: 4, 0xDA: 5, 0xDB: 2, 0xDD: 4, 0xDF: 5,
         0xE0: 3, 0xE1: 3, 0xE2: 2, 0xE3: 2, 0xE4: 2, 0xE5: 2, 0xE6: 3, 0xE7: 3, 0xEF: 4,
         0xF1: 2, 0xF4: 2, 0xF9: 3, 0xFD: 3, 0xFE: 3, 0xFF: 1}


def load_seq(name):
    d = open(SEQ_ARC, "rb").read()
    if d[:4] == b"Yaz0":
        d = L.yaz0(d)
    b = L.rarc(d)["szs/%s.szs" % name]
    return L.yaz0(b) if b[:4] == b"Yaz0" else b


def u16(b, o): return (b[o] << 8) | b[o + 1]
def a24(b, o): return (b[o] << 16) | (b[o + 1] << 8) | b[o + 2]


def run(b, max_ticks, unknown):
    """시퀀스 → 사건 목록 [(틱, 트랙, 종류, 값...)] 과 템포 변화 [(틱, BPM)], 1박 틱 수.
    트랙마다 따로 걸으며 max_ticks 를 넘으면 멈춘다 (반복 뛰기는 따라간다)"""
    events, tempo, timebase = [], [], [120]
    todo = [(0, 0, -1)]                   # (주소, 시작 틱, 트랙 번호)
    while todo:
        p, t, tr = todo.pop()
        stack, guard = [], 0
        bank = prog = 0
        while t <= max_ticks and guard < 200000 and 0 <= p < len(b):
            guard += 1
            op = b[p]
            seen = unknown.setdefault("ops", {})
            seen[op] = seen.get(op, 0) + 1
            if op < 0x80:
                if 1 <= b[p + 1] <= 7 and b[p + 2]:         # 목소리 1~7 이 아니면 명령 길이를 잘못 센 자리: 소리 내지 않는다
                    events.append((t, tr, "on", b[p + 1], op, b[p + 2], bank, prog))
                p += 3
                continue
            if 0x81 <= op <= 0x87:
                events.append((t, tr, "off", op & 7))
                p += 1
                continue
            if op == 0x80:
                t += b[p + 1]; p += 2; continue
            if op == 0x88:
                t += u16(b, p + 1); p += 3; continue
            if op == 0xF0:
                v, p = 0, p + 1
                while True:
                    c = b[p]; p += 1
                    v = (v << 7) | (c & 0x7F)
                    if c < 0x80:
                        break
                t += v
                continue
            if op == 0xFF:
                break
            if op == 0xC1:
                todo.append((a24(b, p + 2), t, b[p + 1]))
            elif op == 0xC3:
                stack.append(p + 4); p = a24(b, p + 1); continue
            elif op == 0xC5:
                if not stack:
                    break
                p = stack.pop(); continue
            elif op == 0xC7:
                if b[p + 1] == 0:
                    p = a24(b, p + 2); continue
            elif op == 0xE0:
                tempo.append((t, u16(b, p + 1)))
            elif op == 0xE2:
                bank = b[p + 1]
            elif op == 0xE3:
                prog = b[p + 1]
            elif op == 0xE1:
                bank, prog = b[p + 1], b[p + 2]
            elif op == 0xD8 and b[p + 1] == 0x62:
                timebase[0] = u16(b, p + 2)
            elif op in (0x94, 0x98) and b[p + 1] == 0:
                events.append((t, tr, "vol", b[p + 2] / 127.0 if op == 0x94 else max(0, (b[p + 2] ^ 0x80) - 0x80) / 127.0))
            elif op == 0x9C and b[p + 1] == 0:
                v = u16(b, p + 2); v = v - 0x10000 if v >= 0x8000 else v
                events.append((t, tr, "vol", max(0.0, v / 32767.0)))
            if op not in OPLEN:
                unknown[op] = unknown.get(op, 0) + 1
                unknown.setdefault("at", []).append((tr, hex(p), b[p - 6:p + 8].hex(" ")))
                break
            p += OPLEN[op]
    return events, tempo, timebase[0]


def perc_tables(d, ch):
    """IBNK 의 타악기 세트(Perc → 음마다 Pmap) → {뱅크: {악기: {음: (볼륨, 음높이, [(세기까지, wsys, 파형, 볼륨, 음높이)])}}}
    Pmap: 'Pmap', 볼륨 f32, 음높이 f32, 좌우 u8 + 1, 놓기 u16, 0 u32, 세기 구간 수 u32, [세기 u8+3, wsys u16, 파형 u16, 볼륨 f32, 음높이 f32]"""
    out = {}
    for o in ch["bnk"].values():
        bid, end = A.u32(d, o + 8), o + A.u32(d, o + 4)
        p, lst = o + 0x20, None
        while p + 8 <= end:
            if d[p:p + 4] == b"LIST":
                lst = p
            p += 8 + A.u32(d, p + 4); p = (p + 3) & ~3
        if lst is None:
            continue
        for pi in range(A.u32(d, lst + 8)):
            io = A.u32(d, lst + 12 + 4 * pi)
            if not io or d[o + io:o + io + 4] != b"Perc":
                continue
            kit = {}
            for k in range(min(128, A.u32(d, o + io + 4))):
                po = A.u32(d, o + io + 8 + 4 * k)
                if not po or d[o + po:o + po + 4] != b"Pmap":
                    continue
                q = o + po
                nv = A.u32(d, q + 20)
                if nv > 16:
                    continue
                vels = [(d[q + 24 + 16 * i], A.u16(d, q + 28 + 16 * i), A.u16(d, q + 30 + 16 * i), A.f32(d, q + 32 + 16 * i), A.f32(d, q + 36 + 16 * i))
                        for i in range(nv)]
                kit[k] = (A.f32(d, q + 4), A.f32(d, q + 8), vels)
            out.setdefault(bid, {})[pi] = kit
    return out


def tick_to_sec(tempo, timebase):
    tempo = sorted(tempo) or [(0, 120)]
    if tempo[0][0] > 0:
        tempo.insert(0, (0, tempo[0][1]))

    def f(t):
        s = 0.0
        for i, (t0, bpm) in enumerate(tempo):
            t1 = tempo[i + 1][0] if i + 1 < len(tempo) else None
            if t1 is not None and t > t1:
                s += (t1 - t0) * 60.0 / (bpm * timebase)
            else:
                return s + (t - t0) * 60.0 / (bpm * timebase)
        return s
    return f


def render(name, seconds):
    d = open(A.BAA, "rb").read()
    ch = A.baa_chunks(d)
    banks = A.bank_tables(d, ch)
    percs = perc_tables(d, ch)
    wss = {A.u32(d, o + 8): A.wsys(d, o) for o in ch["ws"].values()}
    b = load_seq(name)
    unknown = {}
    events, tempo, tb = run(b, 200000, unknown)
    sec = tick_to_sec(tempo, tb)
    events = sorted(events, key=lambda e: (e[0], e[2] != "off"))
    n = int(RATE * (seconds + 1.0))
    buf = np.zeros(n)
    vol = {}
    held = {}                                   # (트랙, 목소리) → (시작 초, 음, 세기, 뱅크, 악기, 트랙 볼륨)
    notes = []
    for e in events:
        t = sec(e[0])
        if t > seconds:
            break
        if e[2] == "vol":
            vol[e[1]] = e[3]
        elif e[2] == "on":
            _, tr, _, voice, note, vel, bank, prog = e
            if tr in MUTE_TRACKS:
                continue
            if (tr, voice) in held:
                notes.append(held.pop((tr, voice)) + (t,))
            held[(tr, voice)] = (t, note, vel, bank, prog, vol.get(tr, 1.0))
        elif e[2] == "off":
            k = (e[1], e[3])
            if k in held:
                notes.append(held.pop(k) + (t,))
    notes += [h + (seconds,) for h in held.values()]
    cache, missing = {}, set()
    for t0, note, vel, bank, prog, tv, t1 in notes:
        kit = percs.get(bank, {}).get(prog)
        if kit is not None:                         # 타악기: 음마다 다른 파형, 음높이는 바꾸지 않는다
            if note not in kit:
                missing.add(("perc", bank, prog, note)); continue
            pvol, ppitch, vels = kit[note]
            vr = next((v for v in vels if vel <= v[0]), vels[-1])
            _, wsid, wnum, rvol, rp = vr
            rvol *= pvol
            rpitch = ppitch * (rp if rp > 0 else 1.0)
            note_shift = None
        else:
            regions = banks.get(bank, {}).get(prog)
            if not regions:
                missing.add((bank, prog)); continue
            reg = next((r for r in regions if note <= r[0] and r[1]), regions[-1] if regions and regions[-1][1] else None)
            if not reg:
                continue
            vr = next((v for v in reg[1] if vel <= v[0]), reg[1][-1])
            _, wsid, wnum, rvol, rpitch = vr
            note_shift = note
        w = wss.get(wsid, {}).get("waves", {}).get(wnum)
        if not w:
            missing.add(("wave", wsid, wnum)); continue
        key = (w["aw"], w["off"])
        if key not in cache:
            cache[key] = A.decode(w).astype(np.float64) / 32768.0
        src = cache[key]
        ratio = (2.0 ** ((note_shift - w["key"]) / 12.0) if note_shift is not None else 1.0) * (rpitch if rpitch > 0 else 1.0) * w["rate"] / RATE
        dur = (t1 - t0) + RELEASE
        m = int(dur * RATE)
        pos = np.arange(m) * ratio
        if w["loop"] and w["le"] > w["ls"] + 16:
            ls, le = w["ls"], min(w["le"], len(src))
            over = pos >= le
            pos[over] = ls + np.mod(pos[over] - ls, le - ls)
        else:
            pos = pos[pos < len(src) - 1]
        if not len(pos):
            continue
        x = np.interp(pos, np.arange(len(src)), src)
        rel = int(RELEASE * RATE)
        hold = int((t1 - t0) * RATE)
        env = np.ones(len(x))
        if hold < len(x):
            k = min(rel, len(x) - hold)
            env[hold:hold + k] = np.linspace(1, 0, k)
            env[hold + k:] = 0
        g = (vel / 127.0) ** 2 * tv * (rvol if 0 < rvol < 4 else 1.0)
        s = int(t0 * RATE)
        e2 = min(n, s + len(x))
        if s < n:
            buf[s:e2] += (x * env)[:e2 - s] * g
    buf = buf[:int(seconds * RATE)]
    k = np.exp(-2 * np.pi * HIGHPASS / RATE)       # 웅웅거리는 저음만 걷는다 (smg_audio.py 와 같은 1 차 필터 2 번)
    for _ in range(2):
        y = np.empty_like(buf); px = py = 0.0
        for i, v in enumerate(buf):
            py = k * (py + v - px); px = v; y[i] = py
        buf = y
    f = int(RATE * 0.5)
    buf[-f:] *= np.linspace(1, 0, f)
    buf *= 0.5 / max(1e-9, np.abs(buf).max())
    buf = np.tanh(buf * 1.2) / np.tanh(1.2)
    return (buf * 32767).astype("<i2"), dict(notes=len(notes), tracks=len({e[1] for e in events}), tempo=tempo[:3], timebase=tb,
                                             missing=sorted(missing, key=str)[:10], unknown=unknown)


def main():
    if sys.argv[1:2] == ["survey"]:
        b = load_seq(sys.argv[2])
        unknown = {}
        ev, tempo, tb = run(b, 200000, unknown)
        kinds = {}
        for e in ev:
            kinds[(e[1], e[2])] = kinds.get((e[1], e[2]), 0) + 1
        ops = unknown.pop("ops", {}); at = unknown.pop("at", [])
        print("timebase", tb, "tempo", tempo[:5], "unknown", {hex(k): v for k, v in unknown.items()})
        print("ops", {hex(k): v for k, v in sorted(ops.items()) if k >= 0x80})
        for a in at[:12]: print("  stop", a)
        for k in sorted(kinds, key=str):
            print(" ", k, kinds[k])
        print("banks/progs", sorted({(e[6], e[7]) for e in ev if e[2] == "on"}))
        return
    for name, seq, secs in EXPORT:
        pcm, info = render(seq, secs)
        dst = os.path.join(OUT, name + ".wav")
        with wave.open(dst, "wb") as o:
            o.setnchannels(1); o.setsampwidth(2); o.setframerate(RATE); o.writeframes(pcm.tobytes())
        print("  %s.wav %s %.1fs %s" % (name, seq, len(pcm) / RATE, info))
    print("smg_music OK -> " + OUT)


if __name__ == "__main__":
    main()
