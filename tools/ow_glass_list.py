"""오버워치 맵에서 유리 재질(셰이더 38) 의 알베도 텍스처 목록 → bake_level_room.py 가 그 재질을 반투명 유리로 굽는다

실행: python -E tools/ow_glass_list.py --room 12        (또는 19)
읽음: out/ow_raw/Maps/<맵>/**/*.owmat   (DataTool extract-maps 결과)
씀:   Cube/Cube/assets/rooms/NN/raw/<맵>/glass.txt   한 줄에 원본 텍스처 이름 하나 (textures/_sources.txt 의 오른쪽 열과 같은 형식)
유리 재질은 알베도 칸에 흰 자리채움(00000000000A 등)만 있어서, 그대로 그리면 불투명한 흰 판이 된다
"""
import argparse, glob, os, struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRESETS = {12: ("King's Row", "ow_kings_row"), 19: ("Ilios Well", "ow_ilios_well")}
GLASS_SHADERS = {38}
ALBEDO = [2903569922, 3093211343, 67369114, 1239794147, 1716930793, 3989656707, 2959599704]   # ow_map_export.py 와 같은 순서


def s(d, o):
    l1 = d[o]; o += 1; l2 = 0
    if l1 > 128:
        l2 = d[o]; o += 1
    n = (l1 % 128) + l2 * 128
    return d[o:o + n].decode("utf8", "replace"), o + n


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
mapdir, name = PRESETS[a.room]
found = set()
for p in glob.glob(os.path.join(ROOT, "out", "ow_raw", "Maps", mapdir, "**", "*.owmat"), recursive=True):
    d = open(p, "rb").read()
    major, minor, typ = struct.unpack_from("<HHI", d, 0)
    if typ == 1:
        continue
    ntex, nstat, shader = struct.unpack_from("<QQI", d, 8)
    if shader not in GLASS_SHADERS:
        continue
    o = 28
    texs = {}
    for _ in range(ntex):
        tp, o = s(d, o)
        key = struct.unpack_from("<I", d, o)[0]; o += 4
        texs[key] = os.path.basename(tp)
    alb = next((texs[k] for k in ALBEDO if k in texs), None)
    if alb:
        found.add(alb)
out = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "%02d" % a.room, "raw", name, "glass.txt")
open(out, "w").write("".join(x + "\n" for x in sorted(found)))
print("ow_glass OK room %d: glass albedo %d -> %s" % (a.room, len(found), out))
