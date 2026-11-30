"""오버워치 맵 OBJ(수백 MB, 원경 수 km 포함) → 플레이 구역만 남긴 작은 OBJ (bake_level_room.py 가 읽는다)

실행: python -E tools/ow_crop_obj.py --room 12        (또는 19)
읽음: Cube/Cube/assets/rooms/NN/raw/<맵>/<맵>.obj, <맵>_entities.obj, <맵>.mtl  (ow_map_export.py 결과)
씀:   같은 폴더에 <맵>_play.obj (정적 맵 + 엔티티를 합친 것, 무리 이름 static / entity), <맵>_play.mtl (원본 복사)
자르기: 삼각형 무게중심이 CROP (원본 좌표 최소, 최대) 안에 있는 것만. 정점·UV·법선은 쓰는 것만 다시 번호를 매긴다
"""
import argparse, os, shutil

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOMS = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms")
# 원본 좌표. 방 한 변(약 179m) 안에 들어가게 자른다 (더 넓으면 줄이지 않고 방 반경 roomExtent 를 넓힌다)
PRESETS = {
    12: dict(name="ow_kings_row", crop=((-250.0, -80.0, -150.0), (70.0, 110.0, 75.0))),    # 킹스 로우: 먼 배경만 빼고 전부 (출발지 안쪽까지, 원본 크기. 방 반경을 넓힌다)
    19: dict(name="ow_ilios_well", crop=((-303.0, -60.0, -113.0), (-127.0, 95.0, 63.0))),  # 일리오스 우물 가운데 (-215, -25)
}


def crop(path, lo, hi, out, group, base):
    """path 의 면 중 무게중심이 [lo, hi] 안인 것을 out 에 쓴다. base = 지금까지 쓴 (v, vt, vn) 수. 새 base 를 돌려준다"""
    V, T, N = [], [], []
    faces = []      # (mat, [(v, t, n)])
    mat = None
    with open(path, "rb") as f:
        for line in f:
            c = line[:2]
            if c == b"v ":
                V.append(line[2:].split())
            elif c == b"vt":
                T.append(line[3:].split())
            elif c == b"vn":
                N.append(line[3:].split())
            elif c == b"f ":
                faces.append((mat, line[2:].split()))
            elif line.startswith(b"usemtl"):
                mat = line.split()[1].decode()
    used_v, used_t, used_n = {}, {}, {}
    kept = []
    for m, toks in faces:
        idx = [[int(x) if x else 0 for x in t.split(b"/")] for t in toks]
        p = [V[i[0] - 1] for i in idx]
        cx = sum(float(q[0]) for q in p) / len(p)
        cy = sum(float(q[1]) for q in p) / len(p)
        cz = sum(float(q[2]) for q in p) / len(p)
        if not (lo[0] <= cx <= hi[0] and lo[1] <= cy <= hi[1] and lo[2] <= cz <= hi[2]):
            continue
        r = []
        for i in idx:
            a = used_v.setdefault(i[0], len(used_v))
            b = used_t.setdefault(i[1], len(used_t)) if len(i) > 1 and i[1] else -1
            n = used_n.setdefault(i[2], len(used_n)) if len(i) > 2 and i[2] else -1
            r.append((a, b, n))
        kept.append((m, r))
    bv, bt, bn = base
    out.write("o %s\n" % group)
    for i in used_v:
        out.write("v %s\n" % " ".join(x.decode() for x in V[i - 1]))
    for i in used_t:
        out.write("vt %s\n" % " ".join(x.decode() for x in T[i - 1]))
    for i in used_n:
        out.write("vn %s\n" % " ".join(x.decode() for x in N[i - 1]))
    cur = None
    for m, r in kept:
        if m != cur:
            out.write("usemtl %s\n" % m)
            cur = m
        out.write("f " + " ".join("%d/%s/%s" % (a + 1 + bv, "" if b < 0 else b + 1 + bt, "" if n < 0 else n + 1 + bn) for a, b, n in r) + "\n")
    print("  %s: 삼각형 %d / %d 남김, 정점 %d" % (os.path.basename(path), len(kept), len(faces), len(used_v)))
    return bv + len(used_v), bt + len(used_t), bn + len(used_n)


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
P = PRESETS[a.room]
src = os.path.join(ROOMS, "%02d" % a.room, "raw", P["name"])
lo, hi = P["crop"]
with open(os.path.join(src, P["name"] + "_play.obj"), "w") as out:
    out.write("mtllib %s_play.mtl\n" % P["name"])
    base = crop(os.path.join(src, P["name"] + ".obj"), lo, hi, out, "static", (0, 0, 0))
    crop(os.path.join(src, P["name"] + "_entities.obj"), lo, hi, out, "entity", base)
shutil.copy(os.path.join(src, P["name"] + ".mtl"), os.path.join(src, P["name"] + "_play.mtl"))
print("ow_crop OK room %d -> %s_play.obj (%.1f MB)" % (a.room, P["name"], os.path.getsize(os.path.join(src, P["name"] + "_play.obj")) / 1e6))
