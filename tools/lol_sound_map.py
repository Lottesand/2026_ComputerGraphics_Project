"""원작 LoL 효과음 이벤트 → .wem 파일 표 (소리를 넣지는 않는다, 표만 만든다)

  python tools/lol_sound_map.py Yasuo
  → out/lol_yasuo/sounds/sound_map.json 과 화면에 기술별 마크다운 표

- 이벤트 이름: 챔피언 WAD 의 bin 들 안의 "Play_sfx_<챔피언>_..." 문자열 (스킬·평타 정의가 부른다)
- 이벤트 ID: Wwise FNV-1 32 비트 (소문자 이름)
- 은행: out/lol_<champ>/sounds/<Champ>_Base_SFX_events.bnk 의 HIRC
  이벤트(4) → 동작(3, 대상 ID) → 랜덤·스위치 컨테이너(5, 6) → 소리(2, 원본 .wem ID)
  컨테이너의 자식은 자식 쪽 DirectParentID 로 찾는다 (아래로만 내려간다)
"""
import json, os, re, struct, sys

sys.path.insert(0, os.path.dirname(__file__))
from lol_wad import Wad
from lol_vfx_dump import CH, MAIN_ROOT


def fnv1(name):
    h = 2166136261
    for b in name.lower().encode():
        h = (h * 16777619) & 0xFFFFFFFF
        h ^= b
    return h


def read_hirc(path):
    d = open(path, "rb").read()
    objs, version, p = {}, 0, 0
    while p + 8 <= len(d):
        tag, size = d[p:p + 4], struct.unpack_from("<I", d, p + 4)[0]
        body = d[p + 8:p + 8 + size]
        if tag == b"BKHD": version = struct.unpack_from("<I", body, 0)[0]
        if tag == b"HIRC":
            n, q = struct.unpack_from("<I", body, 0)[0], 4
            for _ in range(n):
                t, sz, oid = struct.unpack_from("<BII", body, q)
                objs[oid] = (t, body[q + 9:q + 5 + sz])
                q += 5 + sz
        p += 8 + size
    return objs, version


def parent_of(oid, objs):
    """NodeBaseParams 의 DirectParentID: 노드 앞쪽에서 처음 나오는, 이 은행의 컨테이너·액터믹서 ID"""
    t, data = objs[oid]
    start = 14 if t == 2 else 0      # 소리는 AkBankSourceData(14 바이트) 뒤에 NodeBaseParams
    for i in range(start, min(len(data) - 3, start + 64)):
        v = struct.unpack_from("<I", data, i)[0]
        if v != oid and v in objs and objs[v][0] in (5, 6, 7): return v
    return None


def resolve(objs, version):
    children = {}
    for oid, (t, _) in objs.items():
        if t in (2, 5, 6):
            p = parent_of(oid, objs)
            if p is not None: children.setdefault(p, []).append(oid)

    def event_actions(data):
        if version >= 125:      # 개수가 가변 길이 (128 미만이면 1 바이트)
            n, q = data[0], 1
        else:
            n, q = struct.unpack_from("<I", data, 0)[0], 4
        return [struct.unpack_from("<I", data, q + 4 * i)[0] for i in range(n)]

    def wems(oid, seen):
        if oid in seen or oid not in objs: return []
        seen.add(oid)
        t, data = objs[oid]
        if t == 2: return [struct.unpack_from("<I", data, 5)[0]]       # AkBankSourceData: plugin u32, stream u8, sourceID u32
        if t == 3: return wems(struct.unpack_from("<I", data, 2)[0], seen)   # 동작: 종류 u16, 대상 u32
        out = []
        for c in children.get(oid, []): out += wems(c, seen)
        return out

    events = {oid: event_actions(data) for oid, (t, data) in objs.items() if t == 4}
    return {eid: sorted(set(w for a in acts for w in wems(a, set()))) for eid, acts in events.items()}


def main():
    champ = sys.argv[1] if len(sys.argv) > 1 else "Yasuo"
    out = os.path.join(os.environ.get("LOL_OUT", os.path.join(MAIN_ROOT, "out")), "lol_" + champ.lower(), "sounds")
    w = Wad(os.path.join(CH, champ + ".wad.client"))
    names = set()
    pat = re.compile(rb"Play_sfx_" + champ.encode() + rb"_\w+", re.I)
    for h in list(w.entries):
        try: data = w.read_hash(h)
        except Exception: continue
        names |= {m.decode() for m in pat.findall(data)}
    objs, version = read_hirc(os.path.join(out, "%s_Base_SFX_events.bnk" % champ))
    table = resolve(objs, version)
    have = {os.path.splitext(f)[0] for f in os.listdir(os.path.join(out, "sfx"))}
    result = {}
    for name in sorted(names):
        ids = table.get(fnv1(name))
        if ids is None: continue
        result[name] = ["sfx/%d.wem" % i for i in ids if str(i) in have]
    json.dump(result, open(os.path.join(out, "sound_map.json"), "w"), indent=1)
    print("[sound] bank v%d, %d objects, %d events in bins, %d matched -> %s" % (
        version, len(objs), len(names), len(result), os.path.join(out, "sound_map.json")))
    for name, files in result.items():
        print("| `%s` | %s |" % (name, ", ".join("`%s`" % f for f in files) or "(소리 없음)"))


if __name__ == "__main__":
    main()
