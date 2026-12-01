"""24번 방 한국공학대학교: 학교 VR 투어(krpano) 360° 사진마다 카메라 자리·방향을 푼다.

읽음: raw/research/vr/hotspots.json (장면마다 다른 장면으로 가는 화살표 [이름, ath, atv] 와 건물 이름표 [이름, ath])
      raw/osm.json (건물 윤곽 → 이름표 건물의 가운데)
씀:   raw/research/vr/poses.json  {장면: {"x", "z", "y"(카메라 높이), "yaw"(ath 0 이 보는 나침반 각, 방 북쪽 -z 에서 시계 방향 도)}}
좌표: 방 좌표 (room_24.cpp 와 같은, 굽기 off (14.5, -1.5) 를 더한 것). x 동, z 남, 북 = -z
풀이: 모든 장면을 한꺼번에 최소 제곱 (가우스-뉴턴 + 감쇠, 큰 오차는 soft-L1 로 덜 믿는다)
  - 땅 장면 A 에서 장면 B 화살표 ath → A 에서 B 쪽 방위각 = yaw_A + ath
  - 이름표 건물 → 그 건물 가운데 쪽 방위각 (건물 안 어디를 가리키는지 몰라 오차를 크게 잡는다)
  - 드론 장면(sky_*)의 atv (아래로 숙인 각) → 높이 / 거리. 바로 위에서 본 sky_cent 를 더 믿는다
  - 건물 안 장면(열람실·도서관·체육관·기숙사 방)은 풀지 않는다 (밖 벽에 안 쓴다)
"""
import json, math, os, sys
import numpy as np

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG

OFF = np.array([14.5, -1.5])        # bake_level_room.py 24 의 off (x, z)
VR = os.path.join(CFG.RAW, "research", "vr")
GROUND = ["kpu_fron", "kpu_admi", "kpu_indu", "kpu_e_en", "kpu_eg_e", "kpu_cd_e", "kpu_ab_e", "kpu_kpus", "kpu_rock", "kpu_bask",
          "kpu_west", "kpu_grou", "kpu_dorm"]
SKY = ["sky_main", "sky_cent"]
# 처음 짐작 (방 좌표, 항공사진 research/newbounds.jpg 를 보고)
INIT = {"kpu_fron": (35, 100), "kpu_admi": (50, 62), "kpu_indu": (140, 15), "kpu_e_en": (157, -8), "kpu_eg_e": (110, -42),
        "kpu_cd_e": (77, 10), "kpu_ab_e": (-26, 10), "kpu_kpus": (26, -35), "kpu_rock": (-28, -80), "kpu_bask": (-110, -15),
        "kpu_west": (-222, -35), "kpu_grou": (-185, 40), "kpu_dorm": (-125, -35), "sky_main": (0, 250), "sky_cent": (26, -30)}
# 이름표 → OSM 이름. None = 자리를 모르는 건물(같이 푼다)
LABELS = {"시흥비지니스센터": "시흥비즈니스센터", "산학융합본부": "산학융합본부", "창업보육센터": "창업보육센터", "공학관 P동": "공학관P동",
          "종합교육관": "종합교육관", "행정동": "행정동", "공학관 E동": "공학관E동", "공학관 D동": "공학관D동", "공학관 G동": "공학관G동",
          "공학관 C동": "공학관C동", "공학관 A동": "공학관A동", "공학관 B동": "공학관B동", "기술혁신파크(TIP)": None, "제2기숙사": None}
SIG_LINK, SIG_LABEL, SIG_ATV = 3.0, 8.0, 1.0      # 도 단위 오차 크기


def ll_to_room(lat, lon):
    A_, E2 = 6378137.0, 6.69437999014e-3
    s = math.sin(math.radians(CFG.LAT0))
    RN = A_ / math.sqrt(1 - E2 * s * s); RM = A_ * (1 - E2) / (1 - E2 * s * s) ** 1.5
    e = math.radians(lon - CFG.LON0) * RN * math.cos(math.radians(CFG.LAT0)); n = math.radians(lat - CFG.LAT0) * RM
    c, sn = math.cos(math.radians(CFG.ROT_DEG)), math.sin(math.radians(CFG.ROT_DEG))
    return np.array([e * c - n * sn, CFG.CY - (e * sn + n * c)]) + OFF


def building_centers():
    d = json.load(open(os.path.join(CFG.RAW, "osm.json"), encoding="utf-8"))
    out = {}
    for e in d["elements"]:
        t = e.get("tags", {})
        if "building" in t and t.get("name") and "geometry" in e:
            P = np.array([ll_to_room(p["lat"], p["lon"]) for p in e["geometry"]])
            out[t["name"]] = P.mean(0)
    return out


def wrap(a):
    return (a + 180.0) % 360.0 - 180.0


def bearing(d):
    return math.degrees(math.atan2(d[0], -d[1]))       # 북(-z) 0, 동(+x) 90


def main():
    hs = json.load(open(os.path.join(VR, "hotspots.json"), encoding="utf-8"))
    bc = building_centers()
    scenes = GROUND + SKY
    free_b = [k for k, v in LABELS.items() if v is None]
    # 변수: 장면마다 x, z, yaw (+ 드론은 높이), 자리를 모르는 건물마다 x, z
    idx, x0 = {}, []
    for s in scenes:
        idx[s] = len(x0)
        px, pz = INIT[s]
        x0 += [px, pz, 0.0] + ([120.0] if s in SKY else [])
    for b in free_b:
        idx[b] = len(x0)
        x0 += [-150.0, -60.0]
    x0 = np.array(x0, float)
    # 방향 0 짐작: 이름표/화살표 하나로
    def pos(v, s):
        i = idx[s]
        return v[i:i + 2]

    def lab_pos(v, name):
        o = LABELS[name]
        return pos(v, name) if o is None else bc[o]

    obs = []      # (함수(v) → 잔차)
    for s in scenes:
        key = s
        h = hs[key]
        for tgt, ath, atv in h["hs"]:
            t = tgt.lower()
            if t not in idx or t == s or (s in SKY and t in SKY):     # 드론끼리 표시는 엉뚱한 데 찍혀 있다
                continue
            obs.append(("link", s, t, ath, atv))
        for name, ath in h["t"]:
            obs.append(("label", s, name, ath, None))

    def resid(v):
        r = []
        for kind, s, t, ath, atv in obs:
            i = idx[s]
            p, yaw = v[i:i + 2], v[i + 2]
            q = pos(v, t) if kind == "link" else lab_pos(v, t)
            d = q - p
            r.append(wrap(bearing(d) - (yaw + ath)) / (SIG_LINK if kind == "link" else SIG_LABEL))
            if kind == "link" and s in SKY and t in GROUND and atv > 5.0:      # 드론에서 내려다본 각 (5도 밑은 지붕 위에 찍은 표시라 뺀다)
                hgt = v[i + 3]
                pred = math.degrees(math.atan2(hgt - 1.6, max(np.linalg.norm(d), 1.0)))
                r.append((pred - atv) / (SIG_ATV if s == "sky_cent" else 2.0 * SIG_ATV))   # 거의 바로 위에서 본 sky_cent 를 더 믿는다
        return np.array(r)

    def robust(r):
        return np.sqrt(2.0 * (np.sqrt(1.0 + r * r) - 1.0)) * np.sign(r)     # soft-L1

    # 방향 처음 값: 장면마다 yaw 만 360 개 훑어 가장 잘 맞는 것
    v = x0.copy()
    for s in scenes:
        i = idx[s]
        best = None
        for yaw in range(0, 360, 2):
            v[i + 2] = yaw
            e = float(np.sum(robust(resid(v)) ** 2))
            if best is None or e < best[0]:
                best = (e, yaw)
        v[i + 2] = best[1]
    lam = 1.0
    for it in range(200):
        r = robust(resid(v))
        J = np.zeros((len(r), len(v)))
        for k in range(len(v)):
            dv = np.zeros(len(v)); dv[k] = 1e-3
            J[:, k] = (robust(resid(v + dv)) - r) / 1e-3
        A = J.T @ J; g = J.T @ r
        step = np.linalg.solve(A + lam * np.diag(np.diag(A) + 1e-6), -g)
        nv = v + step
        if np.sum(robust(resid(nv)) ** 2) < np.sum(r ** 2):
            v, lam = nv, lam * 0.5
            if np.abs(step).max() < 1e-4:
                break
        else:
            lam *= 4.0
    r = resid(v)
    print("rms (sigma units) %.2f  max %.2f  obs %d" % (np.sqrt(np.mean(r ** 2)), np.abs(r).max(), len(r)))
    out = {}
    for s in scenes:
        i = idx[s]
        out[s] = {"x": round(float(v[i]), 2), "z": round(float(v[i + 1]), 2), "yaw": round(float(v[i + 2]) % 360, 2),
                  "y": round(float(v[i + 3]), 1) if s in SKY else 1.6}
        rs = [wrap(bearing((pos(v, t) if k == "link" else lab_pos(v, t)) - v[i:i + 2]) - (v[i + 2] + a))
              for k, s2, t, a, _ in obs if s2 == s]
        print("%-9s x %7.1f z %7.1f yaw %6.1f %s  err deg %s" % (s, v[i], v[i + 1], v[i + 2] % 360,
              ("h %.0f" % v[i + 3]) if s in SKY else "     ", " ".join("%.0f" % e for e in rs)))
    for b in free_b:
        print("label", b, np.round(pos(v, b), 1))
        out["label:" + b] = [round(float(c), 1) for c in pos(v, b)]
    json.dump(out, open(os.path.join(VR, "poses.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
