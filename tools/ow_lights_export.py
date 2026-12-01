"""오버워치 맵(.owmap)의 조명 → 방이 읽는 점광원 목록 (levelmesh.cpp addLevelLights)

실행: python -E tools/ow_lights_export.py --room 12        (또는 19)
읽음: out/ow_raw/Maps/<맵>/<..>/<모드>.owmap   (DataTool extract-maps 결과. ow_map_export.py 가 메쉬를 뽑은 것과 같은 파일)
씀:   Cube/Cube/assets/rooms/NN/<구역>_lights.bin   'CLIT', 수(u32), 조명마다 위치 f32x3(방 좌표), 색 f32x3(선형, 세기 곱함), 거리 f32
owmap 2.x 조명 기록(68바이트): 위치 f32x3, 회전 f32x4, 종류 u32, 원뿔 각도 f32(-1 = 점광원), 색 f32x3, 세기 f32, 투영 텍스처 u64 x2.
  좌표는 맵 메쉬(OBJ)와 같다 (Y 위쪽, 미터). 스포트라이트도 우리 엔진에선 점광원으로 쓴다 (거리를 짧게)
조명 기록 뒤에 다른 자료(소리·효과)가 더 있어서, 기록마다 값이 말이 되는지(회전이 단위 사원수, 색·세기 범위) 확인하며 읽는다
"""
import argparse, os, struct
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRESETS = {  # owmap, 구역 이름, 자를 범위(원본), 방 좌표 = 원본 + off  (ow_crop_obj.py, bake_level_room.py 와 같은 값)
    12: dict(owmap="out/ow_raw/Maps/King's Row/D4/Night - Hybrid.owmap", name="kingsrow",
             crop=((-250.0, -80.0, -150.0), (70.0, 110.0, 75.0)), off=(90.0, 70.0, 37.5)),
    19: dict(owmap="out/ow_raw/Maps/Ilios Well/73A/Evening - Elimination.owmap", name="ilios",
             crop=((-303.0, -60.0, -113.0), (-127.0, 95.0, 63.0)), off=(215.0, 60.0, 25.0)),
}
LIGHT_GAIN = 0.3                                    # 원작 세기 그대로면 주황으로 하얗게 날아간다 (원작은 구운 빛 위에 얹는 값)
RANGE_K, RANGE_MIN, RANGE_MAX = 3.0, 3.0, 14.0     # 거리 = clamp(K * sqrt(밝기), MIN, MAX). 원작 기록엔 거리가 없다
SPOT_RANGE = 0.6                                    # 스포트라이트는 점광원으로 쓰니 거리를 줄인다


def read_lights(path):
    d = open(path, "rb").read()
    p = 0

    def u(fmt):
        nonlocal p
        v = struct.unpack_from(fmt, d, p)
        p += struct.calcsize(fmt)
        return v if len(v) > 1 else v[0]

    def s():
        nonlocal p
        l1 = d[p]; p += 1; l2 = 0
        if l1 > 128:
            l2 = d[p]; p += 1
        p += (l1 % 128) + l2 * 128
    u("<HH"); s()
    nobj, ndet, nlight = u("<III")
    for _ in range(nobj):
        s(); nent = u("<I")
        for _ in range(nent):
            s(); nrec = u("<I"); p += nrec * 40
    for _ in range(ndet):
        s(); s(); p += 40
    out = []
    for i in range(nlight):
        f = struct.unpack_from("<17f", d, p + i * 68)
        q = np.array(f[3:7])
        if abs(np.linalg.norm(q) - 1.0) > 0.02 or not (0.0 <= min(f[9:12]) and max(f[9:12]) < 100 and 0.0 <= f[12] < 1000):
            print("  기록 %d 에서 멈춤 (값이 이상함)" % i)
            break
        out.append((np.array(f[0:3]), f[8], np.array(f[9:12]), f[12]))
    return nlight, out


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
P = PRESETS[a.room]
n, lights = read_lights(os.path.join(ROOT, P["owmap"]))
lo, hi, off = np.array(P["crop"][0]), np.array(P["crop"][1]), np.array(P["off"])
rows = []
for pos, fov, col, inten in lights:
    if not (np.all(pos >= lo) and np.all(pos <= hi)):
        continue
    c = col * inten * LIGHT_GAIN
    lum = float(c @ np.array([0.2126, 0.7152, 0.0722]))
    if lum < 0.03:
        continue
    rng = float(np.clip(RANGE_K * np.sqrt(lum), RANGE_MIN, RANGE_MAX)) * (SPOT_RANGE if fov > 0 else 1.0)
    rows.append([*(pos + off), *c, rng])
out = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "%02d" % a.room, P["name"] + "_lights.bin")
with open(out, "wb") as f:
    f.write(b"CLIT" + struct.pack("<I", len(rows)) + np.array(rows, "<f4").tobytes())
print("ow_lights OK room %d: 기록 %d, 읽음 %d, 방 안 %d -> %s" % (a.room, n, len(lights), len(rows), os.path.basename(out)))
