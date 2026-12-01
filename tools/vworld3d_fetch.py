"""10번 방 성수동: 브이월드 3D 건물(LoD4, 3D Tiles b3dm) 을 방 둘레만 받아 둔다.

실행: python tools/vworld3d_fetch.py
씀:   Cube/Cube/assets/rooms/10/raw/vtiles/vNNNN.glb (b3dm 머리를 벗긴 glTF: Draco 압축 + PNG/KTX2 텍스처)
      + tiles.json (조각마다 파일 이름, RTC 가운데(지구 중심 좌표), 조각 변환 행렬, geometricError)
다음: Blender 배경 실행 tools/vworld3d_to_obj.py (Draco 풀기 + 방 좌표 OBJ)
고르기: 조각 영역(경위도 사각형)이 방 가운데에서 NEAR_R 안에 걸치면 가장 자세한 잎(geometricError 0)까지,
        FAR_R 안이면 geometricError 가 FAR_GE 이하인 첫 단계에서 멈춘다 (먼 배경은 거친 모델)
자료: https://cdn.vworld.kr/TDServer/services/map4/TG9ENA.json (브이월드 웹 3D 지도 vworld.json 의 '3차원 건물 객체(LoD4)' 층)
"""
import json, math, os, struct, urllib.parse, urllib.request
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "10", "raw", "vtiles")
TILESET = "https://cdn.vworld.kr/TDServer/services/map4/TG9ENA.json"
LAT0, LON0 = 37.5440233, 127.0524975
ROT = math.radians(20.0)
NEAR_R, FAR_R, FAR_GE = 260.0, 650.0, 10.0
UA = {"User-Agent": "cube-classproject/1.0"}

# 방 가운데 (돌린 좌표 (0, 45m 북)) 의 위경도
KX, KY = 111320 * math.cos(math.radians(LAT0)), 110540
CLAT = LAT0 + 45.0 * math.cos(ROT) / KY
CLON = LON0 + 45.0 * math.sin(ROT) / KX


def get(u):
    for attempt in range(4):
        try:
            return urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=90).read()
        except Exception:
            if attempt == 3:
                raise


def region_dist(r):
    """경위도 사각형(라디안) 과 방 가운데 사이 거리 (m)"""
    lon, lat = math.radians(CLON), math.radians(CLAT)
    dx = max(r[0] - lon, 0.0, lon - r[2]) * 6378137 * math.cos(lat)
    dy = max(r[1] - lat, 0.0, lat - r[3]) * 6378137
    return math.hypot(dx, dy)


def main():
    os.makedirs(OUT, exist_ok=True)
    picks = []      # (url, ge, dist, transform)

    def walk(t, base, M):
        r = (t.get("boundingVolume") or {}).get("region")
        d = region_dist(r) if r else 0.0
        if d > FAR_R:
            return
        if "transform" in t:
            M = t["transform"]          # (이 자료에는 없지만 있으면 기록)
        c = t.get("content") or {}
        u = c.get("uri") or c.get("url")
        if u and u.split("?")[0].endswith(".json"):
            sub = json.loads(get(urllib.parse.urljoin(base, u)))
            walk(sub["root"], urllib.parse.urljoin(base, u), M)
            return
        kids = t.get("children") or []
        ge = t.get("geometricError", 0.0)
        if u and (not kids or (d > NEAR_R and ge <= FAR_GE)):
            picks.append((urllib.parse.urljoin(base, u), ge, round(d, 1), M))
            return
        for k in kids:
            walk(k, base, M)

    walk(json.loads(get(TILESET))["root"], TILESET, None)
    print("tiles", len(picks), "near", sum(1 for p in picks if p[2] <= NEAR_R))

    def dl(i_p):
        i, (u, ge, d, M) = i_p
        name = "v%04d.glb" % i
        b = get(u)
        magic, ver, blen, ftj, ftb, btj, btb = struct.unpack("<4sIIIIII", b[:28])
        assert magic == b"b3dm", u
        ft = json.loads(b[28:28 + ftj]) if ftj else {}
        open(os.path.join(OUT, name), "wb").write(b[28 + ftj + ftb + btj + btb:])
        return {"file": name, "src": u.rsplit("/", 2)[-2] + "/" + u.rsplit("/", 1)[-1], "ge": ge, "dist": d,
                "rtc": ft.get("RTC_CENTER", [0, 0, 0]), "transform": M}

    with ThreadPoolExecutor(8) as ex:
        man = list(ex.map(dl, enumerate(picks)))
    json.dump(man, open(os.path.join(OUT, "tiles.json"), "w"), indent=0)
    total = sum(os.path.getsize(os.path.join(OUT, m["file"])) for m in man)
    print("downloaded %d glb, %.1f MB" % (len(man), total / 1e6))


if __name__ == "__main__":
    main()
