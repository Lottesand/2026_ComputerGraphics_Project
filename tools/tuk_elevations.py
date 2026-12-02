"""24번 방 한국공학대학교: 건물 정면 한 장 (입면). 학교 VR 360° 사진을 건물 그 면의 평면 하나에 펴서 입면 그림을 만들고,
그 면을 향한 그 건물 벽 삼각형 전부에 평면으로 (u = 벽 따라, v = 높이) 입힌다.

왜: 브이월드 LoD3 건물은 실제보다 단순해서 (곡면 유리·필로티·들어간 벽이 평평하거나 다른 깊이) 사진을 삼각형마다 투영하면
    깊이가 다른 면에서 같은 창이 두 번 찍히거나 늘어진다. 한 평면에 펴서 같은 그림을 평면으로 입히면 겹치지 않는다
맞추기: 편 그림(research/elev_raw_*.jpg)에서 건물 자리(ELEVS 의 상자)를 잘라 벽 끝·건물 높이에 늘여 맞춘다 (카메라 자리 오차 흡수)

실행: python tools/tuk_facades.py → python tools/tuk_elevations.py → tuk_interiors → tuk_vr_project → bake
읽음/씀: raw/vworld/vworld_rt.obj (+ .mtl) 를 고쳐 쓴다. 그림은 raw/facade/elev_<이름>.jpg
"""
import math, os, sys
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP
import tuk_facades as TF
import json

RAW = CFG.RAW
OFF = VP.OFF
PPM = 80.0          # VR 큐브 면(2048px, 90도)을 10~25m 에서 보면 40~100 px/m: 원래 해상도를 다 살리게
# (이름, OSM 건물, 면 방향(방 좌표 바깥 법선 xz), VR 장면, 건물 자리 (편 그림에서 가로 시작·끝, 지붕·땅 세로 비율; research/elev_raw_*.jpg 를 보고))
ELEVS = [
    ("admin_s", "행정동", (0.0, 1.0), "kpu_admi", (0.212, 0.770, 0.17, 0.97)),
    ("jg_s", "종합교육관", (0.0, 1.0), "kpu_kpus", (0.200, 0.794, 0.255, 0.976)),
    ("eng_e_s", "공학관E동", (0.0, 1.0), "kpu_e_en", (0.198, 0.772, 0.365, 0.93)),
    ("sanhak_w", "산학융합본부", (-1.0, 0.0), "kpu_indu", None),
    ("gym_e", "체육관", (1.0, 0.0), "kpu_rock", None),
    ("dorm2_s", "제2기숙사 (TIP)", (0.0, 1.0), "kpu_dorm", None),
    ("tip_s", "제1기숙사", (0.0, 1.0), "kpu_dorm", (0.22, 1.0, 0.12, 0.97)),
    ("biz_e", "시흥비즈니스센터", (1.0, 0.0), "kpu_fron", None),
    ("eng_g_s", "공학관G동", (0.0, 1.0), "kpu_eg_e", None),
    ("eng_p_s", "공학관P동", (0.0, 1.0), "kpu_e_en", None),
]


def main():
    path = os.path.join(RAW, "vworld", "vworld_rt.obj")
    lines, V, T, F = VP.load_obj(path)
    T = list(map(tuple, T))
    blds = dict(TF.osm_buildings())
    poses = json.load(open(os.path.join(VP.VR, "poses.json"), encoding="utf-8"))
    repl = {}
    mtl_add = []
    for name, bname, nd, scene, box in ELEVS:
        P_osm = blds[bname]
        nd = np.array([nd[0], 0.0, nd[1]])
        mem = []
        for li, mat, tri in F:
            P = V[[k[0] for k in tri]]
            n = np.cross(P[1] - P[0], P[2] - P[0]); ln = np.linalg.norm(n)
            if ln < 1e-9 or abs(n[1] / ln) > 0.35:
                continue
            n = n / ln
            if np.array([n[0], 0, n[2]]) @ nd < math.cos(math.radians(30)):
                continue
            c = P.mean(0)
            if TF.poly_dist(c[0], c[2], P_osm) > 6.0:
                continue
            mem.append((li, tri, P + OFF, np.linalg.norm(np.cross(P[1] - P[0], P[2] - P[0])) / 2))
        if not mem:
            print(name, "no walls"); continue
        t = np.array([nd[2], 0.0, -nd[0]])                      # 밖에서 볼 때 오른쪽
        allp = np.concatenate([m[2] for m in mem])
        us = allp @ t
        u0, u1, top = us.min(), us.max(), allp[:, 1].max()
        d = sum((m[2].mean(0) @ nd) * m[3] for m in mem) / sum(m[3] for m in mem)      # 넓이 가중 평균 면 깊이
        cam = VP.Cam(scene, poses[scene])
        # 벽보다 넓게(좌우 20%, 위 30%) 편 뒤 건물 범위를 찾는다
        mu = (u1 - u0) * 0.2
        W, H = int((u1 - u0 + 2 * mu) * PPM), int(top * 1.3 * PPM)
        uu = u0 - mu + (np.arange(W) + 0.5) / PPM
        yy = top * 1.3 - (np.arange(H) + 0.5) / PPM
        gu, gy = np.meshgrid(uu, yy)
        base = nd * d
        pts = np.stack([base[0] + gu * t[0], gy, base[2] + gu * t[2]], -1).reshape(-1, 3)
        img = cam.sample(pts).reshape(H, W, 3)
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((W // 4, H // 4)).save(os.path.join(RAW, "research", "elev_raw_" + name + ".jpg"))
        if box is None:              # 아직 건물 자리를 안 정한 면: 편 그림만 남긴다
            print(name, "raw only"); continue
        x0, x1, y0, y1 = int(box[0] * W), int(box[1] * W), int(box[2] * H), int(box[3] * H)
        crop = img[y0:y1, x0:x1].copy()
        # 브이월드 벽이 실제 건물보다 넓어 하늘이 들어간 곳: 그 줄의 건물 픽셀 평균색으로 메운다
        r, g, b = crop[..., 0], crop[..., 1], crop[..., 2]
        sky = ((b > r + 15) & (b > 120)) | ((r > 215) & (g > 215) & (b > 215))
        sky = np.cumprod(sky, axis=0).astype(bool)        # 위 끝에서 이어진 하늘만 (파란 유리 창은 그대로)
        for yy_ in range(crop.shape[0]):
            m = sky[yy_]
            if m.any() and (~m).sum() > 10:
                crop[yy_, m] = crop[yy_, ~m].mean(0)
        hh = int(top * PPM); ww = int((u1 - u0) * PPM)
        from PIL import ImageFilter
        out = Image.fromarray(np.clip(crop, 0, 255).astype(np.uint8)).resize((min(ww, 4096), min(hh, 4096)), Image.LANCZOS)
        out = out.filter(ImageFilter.UnsharpMask(radius=2, percent=60, threshold=2))       # 늘인 사진을 살짝 또렷하게
        fn = "elev_" + name
        out.save(os.path.join(RAW, "facade", fn + ".jpg"), quality=92)
        mtl_add.append("newmtl %s\nmap_Kd ../facade/%s.jpg\n" % (fn, fn))
        for li, tri, P, A in mem:
            ids = []
            for (vi, _), p in zip(tri, P):
                T.append(((p @ t - u0) / (u1 - u0), max(0.0, p[1]) / top))
                ids.append("%d/%d" % (vi + 1, len(T)))
            repl[li] = "usemtl %s\nf %s" % (fn, " ".join(ids))
        print("%-8s walls %3d  wall %.0f x %.0f m  photo crop %d-%d x %d-%d" % (name, len(mem), u1 - u0, top, x0, x1, y0, y1))
    body, cur = [], None
    for i, l in enumerate(lines):
        if l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib"):
            continue
        if l.startswith("usemtl"):
            cur = l
        if i in repl:
            body.append(repl[i])
            if cur:
                body.append(cur)
            continue
        body.append(l)
    head = ["mtllib vworld_rt.mtl"] + ["v %.4f %.4f %.4f" % tuple(p) for p in V] + ["vt %.6f %.6f" % tuple(u) for u in T]
    open(path, "w").write("\n".join(head + body) + "\n")
    m = open(os.path.join(RAW, "vworld", "vworld_rt.mtl")).read()
    open(os.path.join(RAW, "vworld", "vworld_rt.mtl"), "w").write(m + "".join(mtl_add))


if __name__ == "__main__":
    main()
