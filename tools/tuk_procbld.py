"""24번 방 한국공학대학교: 실측으로 건물을 다시 짓는다 (브이월드 상자 대신). 첫 시험: 공학관 A동.

실행: python tools/tuk_procbld.py   (→ raw/procbld/procbld.obj + .mtl + 재질 그림) → tuk_interiors.py (그 건물 브이월드 삼각형을 뺀다) → bake
치수 (사진 실측, tools/tuk_facades.py brick2 와 같다): 1층 4.4m (넓은 창 2.4 x 1.85m, 4.8m 마다), 위층 3.8m (좁은 창 0.85 x 1.9m, 2.4m 마다,
     창 아래 흰 실외기 덮개), 층마다 돌 띠, 지붕 난간. 창은 벽에서 REVEAL 만큼 들어가고 안쪽 면(창틀·유리 사진)이 있다
외곽선: OSM, 높이: 브이월드 (BLDS)
재질 (모두 사진에서 자름): 벽돌 = C-D 사이 VR 근거리 (약 170px/m, 벽 전체에 같은 좌표로 깔아 이음매 없이),
     창 = 같은 사진의 빨간 창틀·청록 커튼 창 (1층은 통째, 위층은 한 칸)
"""
import json, math, os, sys
import numpy as np
from PIL import Image, ImageOps

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP
import tuk_vr_pose as TP
import tuk_interiors as TI

RAW = CFG.RAW
OUT = os.path.join(RAW, "procbld")
OFF = VP.OFF
BLDS = [dict(osm="공학관A동", h=23.4)]
G_H, F_H = 4.4, 3.8
G_P, G_W, G_Y0, G_Y1 = 4.8, 2.4, 1.2, 3.05          # 1층 창: 간격, 폭, 아래·위 높이
U_P, U_W, U_Y0, U_Y1 = 2.4, 0.85, 0.96, 2.86        # 위층 창 (층 바닥 기준)
REVEAL = 0.22
BRICK_U, BRICK_V = 900 / 170.0, 190 / 170.0          # 벽돌 그림 한 장의 실제 크기 (m)


def textures():
    os.makedirs(OUT, exist_ok=True)
    vr = Image.open(os.path.join(VP.VR, "KPU_cd_e", "r.jpg")).convert("RGB")
    b = vr.crop((560, 40 + 245, 1460, 40 + 435))                       # 발코니 아래 깨끗한 벽돌 (900 x 190)
    tile = Image.new("RGB", (900, 380)); tile.paste(b, (0, 0)); tile.paste(ImageOps.flip(b), (0, 190))   # 위아래 거울로 이음매 없이
    # 색을 공학관 벽돌 드론 사진(tuk_facades brick2) 의 벽돌 평균에 맞춘다 (이 VR 사진은 밝게 찍혀 분홍빛이 돈다)
    import glob
    ref = sorted(glob.glob(os.path.join(RAW, "facade", "fac_brick2_*.jpg")))
    a = np.asarray(tile, np.float32)
    if ref:
        r_ = np.asarray(Image.open(ref[0]).convert("RGB"), np.float32).reshape(-1, 3)
        r_ = r_[(r_[:, 0] > r_[:, 1] + 25) & (r_[:, 0] > r_[:, 2] + 25)]
        a = a * (r_.mean(0) / a.reshape(-1, 3).mean(0))
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "pb_brick.jpg"), quality=92)
    w = vr.crop((0, 560, 420, 1205))
    w.crop((20, 175, 370, 445)).save(os.path.join(OUT, "pb_win_g.jpg"), quality=92)       # 1층 넓은 창 (창틀·커튼)
    w.crop((45, 175, 225, 380)).save(os.path.join(OUT, "pb_win_u.jpg"), quality=92)       # 창 한 칸 → 위층 좁은 창
    for n, c in (("pb_white", (236, 236, 232)), ("pb_stone", (196, 188, 176)), ("pb_sill", (150, 205, 222)), ("pb_roof", (150, 150, 146))):
        Image.new("RGB", (8, 8), c).save(os.path.join(OUT, n + ".jpg"))
    return "".join("newmtl %s\nmap_Kd %s.jpg\n" % (n, n) for n in
                   ("pb_brick", "pb_win_g", "pb_win_u", "pb_white", "pb_stone", "pb_sill", "pb_roof"))


class Mesh:
    def __init__(self):
        self.V, self.T, self.lines = [], [], []

    def quad(self, pts, uvs, mat, normal=None):
        """pts 네 점 (방 좌표), uvs 네 개. normal 을 주면 그쪽이 앞면이 되게 순서를 맞춘다"""
        pts = [np.asarray(p, float) for p in pts]
        if normal is not None and np.cross(pts[1] - pts[0], pts[3] - pts[0]) @ normal < 0:
            pts = pts[::-1]; uvs = uvs[::-1]
        vb, tb = len(self.V), len(self.T)
        self.V += [p - OFF for p in pts]; self.T += list(uvs)
        self.lines.append("usemtl " + mat)
        for tri in ((0, 1, 2), (0, 2, 3)):
            self.lines.append("f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in tri))

    def box(self, lo3, t, n, w, h, d, mat):
        """벽 앞 상자: 아래 가운데 lo3, 벽 따라 t 로 폭 w, 위로 h, n 으로 d (단색 재질이라 uv 는 아무렇게)"""
        up = np.array([0.0, 1.0, 0.0]); c = np.asarray(lo3, float)
        P = lambda a, b, e: c + t * a + up * b + n * e
        hw = w / 2
        uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
        for q, nn in (((P(-hw, 0, d), P(hw, 0, d), P(hw, h, d), P(-hw, h, d)), n), ((P(-hw, h, 0), P(hw, h, 0), P(hw, h, d), P(-hw, h, d)), up),
                      ((P(-hw, 0, 0), P(hw, 0, 0), P(hw, 0, d), P(-hw, 0, d)), -up), ((P(-hw, 0, 0), P(-hw, h, 0), P(-hw, h, d), P(-hw, 0, d)), -t),
                      ((P(hw, 0, 0), P(hw, h, 0), P(hw, h, d), P(hw, 0, d)), t)):
            self.quad(q, uv, mat, nn)


def wall(m, a, b, H):
    """외곽선 한 변 a→b (방 xz), 바깥 법선 n. 층마다 창 구멍을 낸 벽 + 들어간 창 + 덮개·띠"""
    a3, b3 = np.array([a[0], 0.0, a[1]]), np.array([b[0], 0.0, b[1]])
    e = b3 - a3; L = np.linalg.norm(e)
    if L < 1.0:
        return
    t = e / L
    n = np.array([t[2], 0.0, -t[0]])                         # 시계 방향 외곽선 → 바깥
    up = np.array([0.0, 1.0, 0.0])
    uw = lambda p: ((p @ t) / BRICK_U, p[1] / BRICK_V)       # 벽돌: 벽 위치 그대로 (이웃 칸과 이어진다)
    bands = [(0.0, G_H, G_P, G_W, G_Y0, G_Y1, "pb_win_g")]
    y = G_H
    while y + F_H <= H - 0.8:
        bands.append((y, y + F_H, U_P, U_W, y + U_Y0, y + U_Y1, "pb_win_u")); y += F_H
    bands.append((y, H, None, 0, 0, 0, None))                 # 맨 위 (난간까지 벽만)
    for y0, y1, P_, W_, wy0, wy1, wmat in bands:
        wins = []
        if P_:
            k = int((L - 1.2) // P_)
            if k >= 1:
                s0 = (L - (k - 1) * P_) / 2
                wins = [(s0 + i * P_ - W_ / 2, s0 + i * P_ + W_ / 2) for i in range(k)]
        cuts = [0.0] + [x for w in wins for x in w] + [L]
        for i in range(len(cuts) - 1):
            s, e_ = cuts[i], cuts[i + 1]
            if e_ - s < 1e-4:
                continue
            is_win = (i % 2 == 1)
            spans = [(y0, wy0), (wy1, y1)] if is_win else [(y0, y1)]
            for ya, yb in spans:
                pts = [a3 + t * s + up * ya, a3 + t * e_ + up * ya, a3 + t * e_ + up * yb, a3 + t * s + up * yb]
                m.quad(pts, [uw(p) for p in pts], "pb_brick", n)
            if is_win:
                # 들어간 창: 옆·위·아래 안쪽 면(벽돌) + 안 끝 창 그림
                p00, p10 = a3 + t * s + up * wy0, a3 + t * e_ + up * wy0
                p01, p11 = a3 + t * s + up * wy1, a3 + t * e_ + up * wy1
                dn = -n * REVEAL
                for q, nn in (((p00, p00 + dn, p01 + dn, p01), t), ((p10, p10 + dn, p11 + dn, p11), -t),
                              ((p01, p11, p11 + dn, p01 + dn), -up), ((p00, p10, p10 + dn, p00 + dn), up)):
                    m.quad(q, [uw(p) for p in q], "pb_brick", nn)
                back = [p00 + dn, p10 + dn, p11 + dn, p01 + dn]
                m.quad(back, [(0, 0), (1, 0), (1, 1), (0, 1)], wmat, n)
                cx = a3 + t * (s + e_) / 2
                if wmat == "pb_win_u":       # 위층: 창 아래 흰 실외기 덮개
                    m.box(cx + up * (y0 + 0.43), t, n, 0.84, 0.53, 0.3, "pb_white")
                else:                        # 1층: 하늘색 창턱
                    m.box(cx + up * (wy0 - 0.5), t, n, W_ + 0.1, 0.5, 0.12, "pb_sill")
        if y1 < H:                           # 층 띠
            mid = a3 + t * (L / 2) + up * (y1 - 0.12)
            m.box(mid, t, n, L, 0.24, 0.08, "pb_stone")
    # 지붕 난간 갓돌
    m.box(a3 + t * (L / 2) + up * (H - 0.25), t, n, L + 0.2, 0.25, 0.12, "pb_stone")


def main():
    mtl = textures()
    osm = json.load(open(os.path.join(RAW, "osm.json"), encoding="utf-8"))
    m = Mesh()
    for spec in BLDS:
        geo = next(e["geometry"] for e in osm["elements"] if e.get("tags", {}).get("name") == spec["osm"] and "geometry" in e)
        Q = [tuple(TP.ll_to_room(p["lat"], p["lon"])) for p in geo]
        if Q[0] == Q[-1]:
            Q = Q[:-1]
        area = sum(Q[i][0] * Q[(i + 1) % len(Q)][1] - Q[(i + 1) % len(Q)][0] * Q[i][1] for i in range(len(Q)))
        if area < 0:
            Q = Q[::-1]                      # 법선 (t.z, -t.x) 가 바깥을 보게 (이 좌표에서 넓이 부호가 음수인 돌기 방향)
        H = spec["h"]
        for i in range(len(Q)):
            wall(m, Q[i], Q[(i + 1) % len(Q)], H)
        # 지붕 (난간 안쪽 조금 아래)
        Q2 = np.array(Q)
        for tri in TI.ear_clip(Q2):
            pts = [np.array([Q2[j][0], H - 0.6, Q2[j][1]]) for j in tri]
            vb, tb = len(m.V), len(m.T)
            m.V += [p - OFF for p in pts]; m.T += [(p[0] / 4, p[2] / 4) for p in pts]
            a, b, c = pts
            order = (0, 1, 2) if np.cross(b - a, c - a)[1] > 0 else (0, 2, 1)
            m.lines += ["usemtl pb_roof", "f " + " ".join("%d/%d" % (vb + j + 1, tb + j + 1) for j in order)]
        print(spec["osm"], "edges", len(Q), "h", H)
    # 굽기는 조각 좌표를 메쉬 최저점에서 잰다: 셰이더의 "땅(조각 y < 1.6) 보도블록" 이 1층 창턱 윗면에 칠해지지 않게
    # 땅 아래 10m 에 아주 작은 삼각형을 하나 둔다 (화면에 안 보인다)
    vb, tb = len(m.V), len(m.T)
    base = np.array([Q[0][0], -10.0, Q[0][1]])
    m.V += [base - OFF, base + np.array([0.01, 0, 0]) - OFF, base + np.array([0, 0, 0.01]) - OFF]; m.T += [(0, 0)] * 3
    m.lines += ["usemtl pb_stone", "f %d/%d %d/%d %d/%d" % (vb + 1, tb + 1, vb + 2, tb + 2, vb + 3, tb + 3)]
    with open(os.path.join(OUT, "procbld.obj"), "w") as f:
        f.write("mtllib procbld.mtl\ng procbld\n")
        f.write("".join("v %.4f %.4f %.4f\n" % tuple(p) for p in m.V))
        f.write("".join("vt %.5f %.5f\n" % tuple(u) for u in m.T))
        f.write("\n".join(m.lines) + "\n")
    open(os.path.join(OUT, "procbld.mtl"), "w").write(mtl)
    print("tris", sum(1 for l in m.lines if l.startswith("f ")))


if __name__ == "__main__":
    main()
