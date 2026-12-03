"""18번 방 스타크 타워: OpenStreetMap 맨해튼 미드타운 건물·고가 → assets/rooms/18/city.txt (room_18.cpp 가 읽어 그린다)

실행: python tools/stark_export.py [--fetch]     (--fetch: 지도를 새로 받는다. 없으면 raw/osm.json)
좌표: 1:1. 기준점(그랜드 센트럴 북쪽 끝, 메트라이프 남쪽)에서 맨해튼 격자(애비뉴가 진북에서 시계 방향 약 29도)를 방 축에 맞춰 돌린다.
      방 x = 격자 동쪽(이스트 리버 쪽), 방 z = 격자 남쪽(다운타운 쪽), 땅 y = 0
건물: building:part 가 있으면 부분(층 높이 min_height~height)으로, 없으면 외곽선 하나. 메트라이프는 빼고 방 코드가 스타크 타워를 세운다.
쓰는 형식 (한 줄에 하나):
  B 종류 높이 아래높이 점수 x z x z ...      종류: 0 일반 1 그랜드센트럴 2 크라이슬러 3 유리탑 4 석조
  R 높이 폭 점수 x z x z ...                  고가 도로 (bridge)
"""
import json, math, os, sys, urllib.parse, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSET = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "18")
RAW = os.path.join(ASSET, "raw")
LAT0, LON0 = 40.75260, -73.97680       # 그랜드 센트럴 가운데 북쪽, 파크 애비뉴 위
ROT = math.radians(29.0)               # 맨해튼 격자
R_FETCH = 700.0                        # 받는 반경 (m)
OFF = (25.0, -5.0)                     # 돌린 좌표에서 방 가운데 (메트라이프 북쪽 끝 ~ 퍼싱 스퀘어, 밴더빌트 ~ 크라이슬러 동쪽)
HALF = (178.0, 158.0)                  # 방 반경 x, z (room_18.cpp HALF 와 같게)
KX, KY = 111320 * math.cos(math.radians(LAT0)), 110540


def fetch():
    dl, dn = R_FETCH / KY, R_FETCH / KX
    bbox = "%f,%f,%f,%f" % (LAT0 - dl, LON0 - dn, LAT0 + dl, LON0 + dn)
    q = f"""[out:json][timeout:120];
(way["building"]({bbox}); way["building:part"]({bbox}); relation["building"]({bbox}); relation["building:part"]({bbox});
 way["highway"]({bbox}););
out body; >; out skel qt;"""
    data = urllib.parse.urlencode({"data": q}).encode()
    for host in ["https://overpass-api.de/api/interpreter", "https://overpass.private.coffee/api/interpreter"]:
        try:
            req = urllib.request.Request(host, data=data, headers={"User-Agent": "cube-room-builder"})
            return json.loads(urllib.request.urlopen(req, timeout=180).read())
        except Exception as e:
            print("overpass fail", host, e)
    sys.exit("지도 데이터를 못 받았다")


def to_room(lat, lon):
    e, n = (lon - LON0) * KX, (lat - LAT0) * KY
    # 격자 북쪽(진북에서 시계 29도)이 방 -z, 격자 동쪽이 방 +x
    gx = e * math.cos(ROT) - n * math.sin(ROT)
    gn = e * math.sin(ROT) + n * math.cos(ROT)
    return round(gx - OFF[0], 2), round(-gn - OFF[1], 2)


def num(v):
    if v is None:
        return None
    try:
        return float(str(v).split(";")[0].replace("m", "").replace("'", "").strip())
    except ValueError:
        return None


def heights(t):
    h = num(t.get("height")) or num(t.get("building:height"))
    if h is None and t.get("building:levels"):
        h = (num(t["building:levels"]) or 3) * 3.6 + 1.0
    mh = num(t.get("min_height"))
    if mh is None and t.get("building:min_level"):
        mh = (num(t["building:min_level"]) or 0) * 3.6
    return h, mh or 0.0


def inside(p, poly):
    x, z = p
    c = False
    for i in range(len(poly)):
        x1, z1 = poly[i]
        x2, z2 = poly[i - 1]
        if (z1 > z) != (z2 > z) and x < (x2 - x1) * (z - z1) / (z2 - z1) + x1:
            c = not c
    return c


def seg_dist(q, a, b):
    ax, az = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((q[0] - a[0]) * ax + (q[1] - a[1]) * az) / max(ax * ax + az * az, 1e-9)))
    return math.hypot(q[0] - a[0] - t * ax, q[1] - a[1] - t * az)


def area(p):
    return sum(p[i - 1][0] * p[i][1] - p[i][0] * p[i - 1][1] for i in range(len(p))) * 0.5


def earclip(p):
    """단순 다각형 (반시계) → 삼각형 번호. 실패하면 부채꼴"""
    idx = list(range(len(p)))
    tris = []
    def cross(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    guard = 0
    while len(idx) > 3 and guard < 10000:
        guard += 1
        found = False
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = p[i0], p[i1], p[i2]
            if cross(a, b, c) <= 1e-9:
                continue
            if any(inside(p[j], [a, b, c]) for j in idx if j not in (i0, i1, i2)):
                continue
            tris.append((i0, i1, i2)); idx.pop(k); found = True
            break
        if not found:
            break
    if len(idx) == 3:
        tris.append(tuple(idx))
    elif len(idx) > 3:
        tris += [(idx[0], idx[j], idx[j + 1]) for j in range(1, len(idx) - 1)]
    return tris


def strips(p, step):
    """충돌: z 로 step 마다 띠를 잘라 x 범위 상자, 이웃 띠와 범위가 비슷하면 합친다 → (x0, x1, z0, z1)"""
    zs = [q[1] for q in p]
    z0, z1 = min(zs), max(zs)
    rows = []
    z = z0
    while z < z1 - 0.3:
        zm = min(z + step, z1)
        xs = []
        for zz in (z + 0.05, (z + zm) * 0.5, zm - 0.05):
            for i in range(len(p)):
                (x1, a1), (x2, a2) = p[i - 1], p[i]
                if (a1 > zz) != (a2 > zz):
                    xs.append(x1 + (zz - a1) * (x2 - x1) / (a2 - a1))
        if len(xs) >= 2:
            rows.append([min(xs), max(xs), z, zm])
        z = zm
    out = []
    for r in rows:
        if out and abs(out[-1][0] - r[0]) < 0.8 and abs(out[-1][1] - r[1]) < 0.8 and abs(out[-1][3] - r[2]) < 0.01:
            out[-1][3] = r[3]; out[-1][0] = min(out[-1][0], r[0]); out[-1][1] = max(out[-1][1], r[1])
        else:
            out.append(r)
    return out


def kind_of(t):
    name = (t.get("name") or "").lower()
    if "grand central" in name:
        return 1
    if "chrysler" in name:
        return 2
    mat = (t.get("building:material") or t.get("building:facade:material") or "").lower()
    if "glass" in mat:
        return 3
    if mat in ("stone", "limestone", "brick", "sandstone", "masonry", "granite"):
        return 4
    return 0


DRIVE = ("primary", "secondary", "tertiary", "residential", "unclassified", "primary_link")


def streets(d, nodes, blds):
    """길 표시와 버려진 차:
    L x0 z0 x1 z1 색(0 흰 1 노랑) 점선   차선·중앙선 (교차로 둘레는 비운다)
    Z x z dx dz 폭                         횡단보도 (dx,dz = 길 방향)
    V 종류(0 택시 1 승용차 2 버스) x z 각도  버려진 차 (방 안만)"""
    import random
    rnd = random.Random(18)
    ways = [e for e in d["elements"] if e["type"] == "way" and (e.get("tags") or {}).get("highway") in DRIVE
            and "bridge" not in e["tags"] and "tunnel" not in e["tags"]]
    deg = {}
    for w in ways:
        for n in set(w["nodes"]):
            deg[n] = deg.get(n, 0) + 1
    near = [b for b in blds if b["bb"][2] > -HALF[0] - 20 and b["bb"][0] < HALF[0] + 20 and b["bb"][3] > -HALF[1] - 20 and b["bb"][1] < HALF[1] + 20]

    def in_bld(x, z, m=1.5):
        for b in near:
            if b["mh"] < 1.0 and b["bb"][0] - m < x < b["bb"][2] + m and b["bb"][1] - m < z < b["bb"][3] + m and inside((x, z), b["p"]):
                return True
        return False
    out = []
    R = 300.0
    for w in ways:
        t = w["tags"]
        lanes = max(1, min(int(num(t.get("lanes")) or 2), 6))
        oneway = t.get("oneway") == "yes"
        ids = [n for n in w["nodes"] if n in nodes]
        for i in range(len(ids) - 1):
            a, b = nodes[ids[i]], nodes[ids[i + 1]]
            L = math.hypot(b[0] - a[0], b[1] - a[1])
            if L < 1.0 or min(math.hypot(*a), math.hypot(*b)) > R:
                continue
            dx, dz = (b[0] - a[0]) / L, (b[1] - a[1]) / L
            nx, nz = -dz, dx
            ta = 11.0 if deg.get(ids[i], 0) > 1 else 0.0          # 교차로 둘레 비움
            tb = 11.0 if deg.get(ids[i + 1], 0) > 1 else 0.0
            width = lanes * 3.3 + 4.0
            for end, node, sgn in ((a, ids[i], 1.0), (b, ids[i + 1], -1.0)):
                if deg.get(node, 0) > 1 and L > 16.0:
                    cx, cz = end[0] + dx * 8.0 * sgn, end[1] + dz * 8.0 * sgn
                    if math.hypot(cx, cz) < R:
                        out.append("Z %.2f %.2f %.3f %.3f %.1f" % (cx, cz, dx, dz, width))
            if L - ta - tb < 2.0:
                continue
            s0 = (a[0] + dx * ta, a[1] + dz * ta)
            s1 = (b[0] - dx * tb, b[1] - dz * tb)

            def line(off, col, dash):
                out.append("L %.2f %.2f %.2f %.2f %d %d" % (s0[0] + nx * off, s0[1] + nz * off, s1[0] + nx * off, s1[1] + nz * off, col, dash))
            if oneway:
                for k in range(1, lanes):
                    line((k - lanes / 2.0) * 3.3, 0, 1)
            else:
                line(0.15, 1, 0)
                line(-0.15, 1, 0)
                for k in range(1, max(1, lanes // 2)):
                    line(k * 3.3, 0, 1)
                    line(-k * 3.3, 0, 1)
            # 버려진 차: 방 안 길, 차로마다 띄엄띄엄
            for k in range(lanes):
                off = (k - (lanes - 1) / 2.0) * 3.3
                pos = ta + 4.0 + rnd.uniform(0, 10)
                while pos < L - tb - 4.0:
                    x, z = a[0] + dx * pos + nx * off, a[1] + dz * pos + nz * off
                    if abs(x) < HALF[0] - 6 and abs(z) < HALF[1] - 6 and rnd.random() < 0.45 and not in_bld(x, z):
                        r = rnd.random()
                        kind = 2 if r < 0.06 and L > 40 else (0 if r < 0.55 else 1)
                        yaw = math.atan2(dx, dz) + (math.pi if (not oneway and off < 0) else 0.0) + rnd.uniform(-0.35, 0.35)
                        out.append("V %d %.2f %.2f %.3f" % (kind, x, z, yaw))
                        pos += 14.0 if kind == 2 else 7.0
                    pos += rnd.uniform(5, 16)
    print("marks", sum(l[0] == "L" for l in out), "crosswalks", sum(l[0] == "Z" for l in out), "cars", sum(l[0] == "V" for l in out))
    return out


def main():
    os.makedirs(RAW, exist_ok=True)
    path = os.path.join(RAW, "osm.json")
    if "--fetch" in sys.argv or not os.path.exists(path):
        json.dump(fetch(), open(path, "w"))
    d = json.load(open(path))
    nodes = {e["id"]: to_room(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
    ways = {e["id"]: e for e in d["elements"] if e["type"] == "way"}

    def ring(w):
        pts = [nodes[n] for n in w["nodes"] if n in nodes]
        if len(pts) > 2 and pts[0] == pts[-1]:
            pts = pts[:-1]
        return pts

    shapes = []      # (tags, poly, is_part)
    for e in d["elements"]:
        t = e.get("tags") or {}
        if e["type"] == "way" and ("building" in t or "building:part" in t) and "highway" not in t:
            p = ring(e)
            if len(p) >= 3:
                shapes.append((t, p, t.get("building:part", "no") != "no"))
        elif e["type"] == "relation":
            for m in e.get("members", []):
                if m["type"] == "way" and m.get("role") == "outer" and m["ref"] in ways:
                    p = ring(ways[m["ref"]])
                    if len(p) >= 3:
                        shapes.append((t, p, t.get("building:part", "no") != "no"))
    parts = [s for s in shapes if s[2]]
    chrysler = next((p for t, p, ip in shapes if (t.get("name") or "") == "Chrysler Building"), None)
    metlife = next((p for t, p, ip in shapes if not ip and "metlife" in (t.get("name") or "").lower()), None)
    # 1) 후보: (종류, 높이, 아래높이, 다각형, 씨앗, 부분인지)
    cand = []
    seen = set()
    for i, (t, p, is_part) in enumerate(shapes):
        h, mh = heights(t)
        h = 14.0 if h is None else h
        key = (frozenset((round(q[0]), round(q[1])) for q in p), round(h), round(mh))
        if key in seen:
            continue
        seen.add(key)
        cx = sum(q[0] for q in p) / len(p)
        cz = sum(q[1] for q in p) / len(p)
        if math.hypot(cx, cz) > 460.0 or h <= mh + 0.5:
            continue
        if metlife and inside((cx, cz), metlife):
            continue                      # 메트라이프 자리 = 스타크 타워 (room_18.cpp)
        if not is_part and any(inside((sum(q[0] for q in pp) / len(pp), sum(q[1] for q in pp) / len(pp)), p) for _, pp, _ in parts):
            continue                      # 부분이 있는 건물은 외곽선을 버린다
        if area(p) < 0:
            p = p[::-1]                   # 반시계 (위에서 볼 때 x 오른쪽, z 아래)
        k = 2 if chrysler and inside((cx, cz), chrysler) else kind_of(t)
        xs = [q[0] for q in p]; zs = [q[1] for q in p]
        cand.append(dict(k=k, h=h, mh=mh, p=p, seed=(i * 7919) % 997, part=is_part, c=(cx, cz), a=abs(area(p)),
                         bb=(min(xs), min(zs), max(xs), max(zs)), drop=False))
    # 2) 겹침 정리 (같은 방향 벽이 겹치면 z 싸움으로 지글거린다)
    cand.sort(key=lambda b: -b["a"])
    def bbin(b, a, m=0.5):
        return b["bb"][0] >= a["bb"][0] - m and b["bb"][1] >= a["bb"][1] - m and b["bb"][2] <= a["bb"][2] + m and b["bb"][3] <= a["bb"][3] + m
    def within(b, a):     # b 의 점이 모두 a 안 (또는 a 경계 0.5m 안)
        for q in b["p"]:
            if inside(q, a["p"]):
                continue
            if min(seg_dist(q, a["p"][j - 1], a["p"][j]) for j in range(len(a["p"]))) > 0.5:
                return False
        return True
    #   블록 전체를 감싼 낮은 외곽선 (안에 든 건물이 넓이의 40% 이상) → 버린다
    for a in cand:
        if a["part"]:
            continue
        inner = sum(b["a"] for b in cand if b is not a and b["a"] < a["a"] * 0.95 and bbin(b, a) and inside(b["c"], a["p"]))
        if inner >= 0.4 * a["a"]:
            a["drop"] = True
    #   큰 것 안에 통째로 든 작은 것: 더 낮으면 버리고, 더 높으면 큰 것 지붕부터 시작
    live = [b for b in cand if not b["drop"]]
    for ia, a in enumerate(live):
        if a["drop"]:
            continue
        for b in live[ia + 1:]:
            if b["drop"] or not bbin(b, a) or min(a["h"], b["h"]) <= max(a["mh"], b["mh"]) + 0.5 or not within(b, a):
                continue
            if b["h"] <= a["h"] + 0.5 and b["mh"] >= a["mh"] - 0.5:
                b["drop"] = True
            elif b["h"] > a["h"]:
                b["mh"] = max(b["mh"], a["h"])
    out = []
    for b in cand:
        if b["drop"]:
            continue
        p = b["p"]
        tris = earclip(p)
        x0, z0, x1, z1 = b["bb"]
        inroom = int(x1 > -HALF[0] and x0 < HALF[0] and z1 > -HALF[1] and z0 < HALF[1])
        out.append("B %d %d %.1f %.1f %d %d %s T %s" % (b["k"], inroom, b["h"], b["mh"], b["seed"], len(p), " ".join("%.2f %.2f" % q for q in p),
                                                     " ".join(str(v) for tr in tris for v in tr)))
        if inroom:
            for c in strips(p, 2.0):
                out.append("C %.2f %.1f %.2f %.2f %.1f %.2f" % (c[0], b["mh"], c[2], c[1], b["h"], c[3]))
    print("candidates", len(cand), "dropped", sum(b["drop"] for b in cand))
    roads = 0
    for e in d["elements"]:
        t = e.get("tags") or {}
        if e["type"] == "way" and "highway" in t and t.get("bridge") in ("yes", "viaduct") and t["highway"] not in ("footway", "steps", "path", "cycleway"):
            p = [nodes[n] for n in e["nodes"] if n in nodes]
            lanes = num(t.get("lanes")) or 2
            out.append("R %.2f %.1f %d %s" % (7.0 + roads * 0.03, lanes * 3.4 + 1.5, len(p), " ".join("%.2f %.2f" % q for q in p)))
            roads += 1
    out += streets(d, nodes, [b for b in cand if not b["drop"]])
    open(os.path.join(ASSET, "city.txt"), "w").write("\n".join(out) + "\n")
    print("lines", len(out), "roads", roads, "metlife", "found" if metlife else "MISSING")
    if metlife:
        print("metlife poly", [tuple(round(v) for v in q) for q in metlife])
    for t, p, _ in shapes:
        n = (t.get("name") or "")
        if any(k in n for k in ("Grand Central", "Chrysler", "Hyatt", "Pershing", "Lincoln", "Bowery")):
            cx = sum(q[0] for q in p) / len(p); cz = sum(q[1] for q in p) / len(p)
            print("%-40s %7.1f %7.1f  h=%s" % (n[:40], cx, cz, t.get("height")))


if __name__ == "__main__":
    main()
