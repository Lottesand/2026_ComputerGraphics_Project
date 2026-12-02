"""24번 방 한국공학대학교: 학교 VR 투어 360° 사진(큐브 6면)을 브이월드 건물 벽에 투영해 새 벽 텍스처를 굽는다.

실행: python tools/tuk_vr_pose.py      (카메라 자리·방향 → raw/research/vr/poses.json)
      python tools/tuk_interiors.py    (실내 + 문 구멍 → vworld_ri.obj)
      python tools/tuk_vr_project.py   (→ raw/vrwall/vr_*.jpg, raw/vworld/vworld_rv.obj + .mtl)
      python tools/bake_level_room.py --room 24
읽음: raw/vworld/vworld_ri.obj (드론 사진을 입힌 벽 tuk_facades.py + 실내 문 구멍 tuk_interiors.py), raw/research/vr/<장면>/{f,r,b,l,u,d}.jpg
방법: 방 안 벽 삼각형을 같은 평면끼리 묶어(벽 한 장) 벽마다 텍스처 (PPM 픽셀/m, 한 변 MAXPX 이하).
      텍셀 = 벽 위 한 점. 카메라마다 그 점이 보이면(벽 앞쪽, 가림 없음, MAX_D 안) 큐브 면에서 색을 읽어
      가중치 (정면일수록·가까울수록 큼) 로 섞는다. 아무 카메라도 못 보면 원래 텍스처(드론 사진·브이월드 사진) 색.
      나무(초록)·벽 위쪽 하늘로 보이는 색은 벽이 아니라서 원래 텍스처로 둔다
가림: 벽 텍셀 한 열(같은 xz)은 카메라에서 같은 선 위 → 그 선이 지나는 다른 벽 (2D 선분, 꼭대기 높이) 마다
      "이 높이보다 위만 보인다" 를 구해 열마다 하나. 나무는 모델이 없어 벽에 찍힌다
좌표: 방 좌표 = 원본 OBJ + OFF (bake_level_room.py 24 의 off 와 같다). 다시 쓴 OBJ 는 원본 좌표 그대로
"""
import json, math, os, sys
import numpy as np
from PIL import Image

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG

Image.MAX_IMAGE_PIXELS = None
RAW = CFG.RAW
VR = os.path.join(RAW, "research", "vr")
OUT = os.path.join(RAW, "vrwall")
OFF = np.array([14.5, 0.0, -1.5])
ROOM = (240.0, 127.0)          # 방 반경 (x, z) + 조금
PPM, MAXPX = 20.0, 2048
MAX_D = 70.0                  # 이보다 먼 카메라는 안 쓴다 (m)
CAM_H = 1.7                    # VR 삼각대 높이
MIN_COVER = 0.25               # 벽 한 장에서 카메라가 덮은 비율이 이보다 작으면 원래 텍스처 그대로
# 큐브 면: 앞(F), 오른쪽(R), 위(U) — 카메라 기준 (x 오른쪽, y 위, z 앞)
FACES = {"f": ((0, 0, 1), (1, 0, 0), (0, 1, 0)), "r": ((1, 0, 0), (0, 0, -1), (0, 1, 0)),
         "b": ((0, 0, -1), (-1, 0, 0), (0, 1, 0)), "l": ((-1, 0, 0), (0, 0, 1), (0, 1, 0)),
         "u": ((0, 1, 0), (1, 0, 0), (0, 0, -1)), "d": ((0, -1, 0), (1, 0, 0), (0, 0, 1))}


def load_obj(path):
    lines = open(path).read().split("\n")
    V, T, F = [], [], []          # F: (줄 번호, 재료, [(v, vt)...])
    mat = None
    for i, l in enumerate(lines):
        if l.startswith("v "):
            V.append(list(map(float, l.split()[1:4])))
        elif l.startswith("vt "):
            T.append(list(map(float, l.split()[1:3])))
        elif l.startswith("usemtl"):
            mat = l.split()[1]
        elif l.startswith("f "):
            F.append((i, mat, [tuple(int(x) - 1 for x in t.split("/")[:2]) for t in l.split()[1:]]))
    return lines, np.array(V), np.array(T), F


def load_mtl(path):
    m, cur = {}, None
    for l in open(path):
        p = l.split()
        if not p:
            continue
        if p[0] == "newmtl":
            cur = p[1]
        elif p[0] == "map_Kd" and cur:
            m[cur] = os.path.normpath(os.path.join(os.path.dirname(path), p[1]))
    return m


_tex = {}


def tex(path):
    if path not in _tex:
        _tex[path] = np.asarray(Image.open(path).convert("RGB"), np.float32) if path and os.path.exists(path) else None
    return _tex[path]


def bilinear(img, u, v):
    """img (h,w,3), u,v 픽셀 좌표 (실수) → 색 (n,3)"""
    h, w = img.shape[:2]
    u = np.clip(u, 0, w - 1.001); v = np.clip(v, 0, h - 1.001)
    x0 = u.astype(int); y0 = v.astype(int); fx = (u - x0)[:, None]; fy = (v - y0)[:, None]
    a, b = img[y0, x0], img[y0, x0 + 1]
    c, d = img[y0 + 1, x0], img[y0 + 1, x0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


class Cam:
    def __init__(self, name, pose):
        self.name = name
        self.C = np.array([pose["x"], CAM_H, pose["z"]])
        yw = math.radians(pose["yaw"])
        self.Fw = np.array([math.sin(yw), 0.0, -math.cos(yw)])      # ath 0 (방 북쪽 -z 에서 시계 방향 yaw)
        self.Rw = np.array([math.cos(yw), 0.0, math.sin(yw)])       # ath 90
        self.img = {k: np.asarray(Image.open(os.path.join(VR, name, k + ".jpg")).convert("RGB"), np.float32) for k in FACES}
        self.N = self.img["f"].shape[0]

    def sample(self, P):
        """방 좌표 점들 (n,3) → 색 (n,3), 그 면 위 1m 당 픽셀 (n,)"""
        d = P - self.C
        L = np.stack([d @ self.Rw, d[:, 1], d @ self.Fw], 1)
        col = np.zeros((len(P), 3), np.float32)
        ax = np.argmax(np.abs(L), 1)
        for k, (F, R, U) in FACES.items():
            F, R, U = map(np.array, (F, R, U))
            lf = L @ F
            sel = (lf > 0) & (np.abs(L) @ np.abs(F) >= np.abs(L).max(1) - 1e-9)
            if not sel.any():
                continue
            Ls = L[sel]
            u = (0.5 + 0.5 * (Ls @ R) / (Ls @ F)) * self.N - 0.5
            v = (0.5 - 0.5 * (Ls @ U) / (Ls @ F)) * self.N - 0.5
            col[sel] = bilinear(self.img[k], u, v)
        return col


def load_trees():
    p = os.path.join(os.path.dirname(RAW), "props.txt")
    out = []
    if os.path.exists(p):
        for l in open(p):
            q = l.split()
            if len(q) >= 6 and q[0].startswith("tree"):
                out.append((float(q[1]), float(q[3])))
    return np.array(out).reshape(-1, 2)


TREES = load_trees()                 # 방 좌표 xz (tools/tuk_props.py 가 항공사진에서 찾은 나무)
TREE_R, TREE_Y0, TREE_Y1 = 3.5, 2.0, 11.0


def junk(col, rel_h):
    """나무(초록이 가장 큼) 또는 벽 위쪽(rel_h > 0.6)의 하늘(밝은 파랑·흰 구름) 색이면 True"""
    r, g, b = col[:, 0], col[:, 1], col[:, 2]
    tree = (g > r * 1.08) & (g > b * 1.02) & (g > 50)
    sky = (rel_h > 0.6) & (((b > r + 30) & (b > 150)) | ((r > 225) & (g > 225) & (b > 225)))
    return tree | sky


def main():
    os.makedirs(OUT, exist_ok=True)
    src = os.path.join(RAW, "vworld", "vworld_ri.obj")
    lines, V0, T, F = load_obj(src)
    mtl = load_mtl(os.path.join(RAW, "vworld", "vworld_ri.mtl"))
    V = V0 + OFF
    P = V[np.array([[k[0] for k in f[2]] for f in F])]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); A = np.linalg.norm(n, axis=1) / 2
    nn = n / np.maximum(2 * A, 1e-12)[:, None]
    c = P.mean(1)
    inroom = (np.abs(c[:, 0]) < ROOM[0]) & (np.abs(c[:, 2]) < ROOM[1])
    wall = inroom & (np.abs(nn[:, 1]) < 0.35) & (A > 0.02)
    # 벽 묶기: 큰 것부터, 방향 4도·평면 0.8m 안·서로 3m 안이면 한 장
    hn = nn[:, [0, 2]] / np.maximum(np.linalg.norm(nn[:, [0, 2]], axis=1), 1e-9)[:, None]
    order = [i for i in np.argsort(-A) if wall[i]]
    cl = -np.ones(len(F), int); clusters = []
    for i in order:
        if cl[i] >= 0:
            continue
        k = len(clusters); cl[i] = k; mem = [i]
        d0 = hn[i] @ c[i, [0, 2]]
        grow = True
        while grow:
            grow = False
            lo = P[mem][:, :, [0, 2]].reshape(-1, 2).min(0) - 3; hi = P[mem][:, :, [0, 2]].reshape(-1, 2).max(0) + 3
            for j in order:
                if cl[j] >= 0 or hn[i] @ hn[j] < math.cos(math.radians(4)):
                    continue
                if abs(hn[i] @ c[j, [0, 2]] - d0) > 0.8:
                    continue
                pj = P[j][:, [0, 2]]
                if (pj.max(0) < lo).any() or (pj.min(0) > hi).any():
                    continue
                cl[j] = k; mem.append(j); grow = True
        clusters.append(mem)
    print("walls", int(wall.sum()), "clusters", len(clusters))
    # 가림용 2D 선분: 벽 삼각형마다 xz 에서 가장 먼 두 점 + 꼭대기 높이
    wi = np.where(wall)[0]
    segA, segB, segH, segC = [], [], [], []
    for i in wi:
        q = P[i][:, [0, 2]]
        t = np.array([-hn[i][1], hn[i][0]])
        s = q @ t
        segA.append(q[np.argmin(s)]); segB.append(q[np.argmax(s)]); segH.append(P[i][:, 1].max()); segC.append(cl[i])
    segA, segB, segH, segC = map(np.array, (segA, segB, segH, segC))
    poses = json.load(open(os.path.join(VR, "poses.json"), encoding="utf-8"))
    cams = [Cam(k, v) for k, v in poses.items() if k.startswith("kpu_")]
    print("cams", [c_.name for c_ in cams])
    # 벽마다 텍셀 틀
    walls = []
    for k, mem in enumerate(clusters):
        h2 = hn[mem[0]]; nrm = np.array([h2[0], 0.0, h2[1]])
        t3 = np.array([nrm[2], 0.0, -nrm[0]])          # 밖에서 볼 때 오른쪽
        pts = P[mem].reshape(-1, 3)
        us = pts @ t3; ys = pts[:, 1]
        u0, u1, y0, y1 = us.min(), us.max(), ys.min(), ys.max()
        ppm = min(PPM, MAXPX / max(u1 - u0, 0.1), MAXPX / max(y1 - y0, 0.1))
        W = max(2, int(math.ceil((u1 - u0) * ppm))); H = max(2, int(math.ceil((y1 - y0) * ppm)))
        d = float(np.mean([nrm @ c[i] for i in mem]))
        walls.append(dict(mem=mem, n=nrm, t=t3, d=d, u0=u0, u1=u1, y0=y0, y1=y1, W=W, H=H, ppm=ppm))
    covered_walls = 0
    newmat = {}
    for k, w in enumerate(walls):
        m0 = F[w["mem"][0]][1] or ""
        front = m0.startswith(("fac_jg", "fac_admin2")) and w["n"][2] > 0.9   # 종합교육관·행정동 정면(남)은 VR 이 가까이서 잘 봐서 투영 그대로
        if m0.startswith(("fac_brick2", "fac_eng_e2", "fac_eng_p", "fac_biz2", "fac_sanhak2", "elev_")) or (m0.startswith(("fac_jg", "fac_admin2")) and not front) or m0 in ("white", "bridge", "pass_brick", "ceil_conc"):
            # 공학관 붉은 벽돌은 깨끗한 사진 칸 (tuk_facades.brick2), 덧붙인 상자(덮개·다리·통로)는 제 재질 그대로: 투영 안 함
            continue
        W, H = w["W"], w["H"]
        uu = w["u0"] + (np.arange(W) + 0.5) / w["ppm"]
        yy = w["y1"] - (np.arange(H) + 0.5) / w["ppm"]
        base = w["n"] * w["d"]
        colxz = base[[0, 2]][None, :] + uu[:, None] * w["t"][[0, 2]][None, :]       # 열마다 xz
        acc = np.zeros((H, W, 3), np.float32); wsum = np.zeros((H, W), np.float32)
        for cam in cams:
            dxz = colxz - cam.C[[0, 2]]
            dist = np.linalg.norm(dxz, axis=1)
            front = (dxz @ w["n"][[0, 2]]) < -0.3          # 카메라가 벽 앞쪽
            ok = front & (dist < MAX_D)
            if not ok.any():
                continue
            # 가림: 카메라→열 선분과 다른 벽 선분이 만나는 곳 (t: 카메라에서 열까지 0~1)
            minv = np.full(W, -1e9)
            cols = np.where(ok)[0]
            S = segB - segA
            for ch in range(0, len(cols), 256):
                cc = cols[ch:ch + 256]
                Dv = dxz[cc]                                   # (m,2)
                # cam + t*D = A + s*S
                den = Dv[:, None, 0] * S[None, :, 1] - Dv[:, None, 1] * S[None, :, 0]
                AC = segA[None, :, :] - cam.C[[0, 2]][None, None, :]
                tt = (AC[..., 0] * S[None, :, 1] - AC[..., 1] * S[None, :, 0]) / np.where(np.abs(den) < 1e-9, 1e-9, den)
                ss = (AC[..., 0] * Dv[:, None, 1] - AC[..., 1] * Dv[:, None, 0]) / np.where(np.abs(den) < 1e-9, 1e-9, den)
                hit = (np.abs(den) > 1e-9) & (tt > 0.02) & (tt < 1.0 - 0.5 / np.maximum(dist[cc][:, None], 1.0)) & (ss >= 0) & (ss <= 1) & (segC[None, :] != k)
                need = np.where(hit, CAM_H + (segH[None, :] - CAM_H) / np.maximum(tt, 1e-3), -1e9)
                minv[cc] = need.max(1)
            vis = ok[None, :] & (yy[:, None] > minv[None, :])
            # 나무 가림: 카메라 → 열 선이 나무(props.txt 의 3D 나무) 잎 둘레 TREE_R 안을 지나면, 그 높이(잎 TREE_Y0~TREE_Y1)로 보이는 줄은 버린다
            #   (사진에 찍힌 나무가 벽에 번지지 않게. 그 나무는 3D 로 서 있다)
            if len(TREES):
                for ch in range(0, len(cols), 512):
                    cc = cols[ch:ch + 512]
                    Dv = dxz[cc]; L2 = np.maximum((Dv ** 2).sum(1), 1e-6)
                    rel = TREES[None, :, :] - cam.C[[0, 2]][None, None, :]
                    tt = (rel * Dv[:, None, :]).sum(2) / L2[:, None]
                    perp = np.linalg.norm(rel - tt[..., None] * Dv[:, None, :], axis=2)
                    hit = (perp < TREE_R) & (tt > 0.03) & (tt < 0.97)
                    for a, b in zip(*np.nonzero(hit)):
                        t = tt[a, b]
                        lo, hi = CAM_H + (TREE_Y0 - CAM_H) / t, CAM_H + (TREE_Y1 - CAM_H) / t
                        vis[(yy > lo) & (yy < hi), cc[a]] = False
            if not vis.any():
                continue
            r, q = np.where(vis)
            pts = np.stack([colxz[q, 0], yy[r], colxz[q, 1]], 1)
            dv = pts - cam.C
            dd = np.linalg.norm(dv, axis=1)
            cosi = np.abs(dv @ w["n"]) / dd
            res = (cam.N / 2) / dd                             # 1m 당 픽셀 (대략)
            wt = (cosi ** 2) * np.minimum(res / w["ppm"], 1.0) ** 2 / (1.0 + (dd / 40.0) ** 2)
            wt = np.where(cosi > 0.55, wt, 0.0) ** 3            # 비스듬히 본 것은 버리고, 가장 좋은 카메라를 크게 믿는다
            colr = cam.sample(pts)
            # 나무·하늘로 보이는 색은 거의 안 믿는다 (다른 카메라가 벽을 봤으면 그쪽, 아무도 못 봤으면 아래에서 원래 텍스처)
            wt = wt * np.where(junk(colr, (pts[:, 1] - w["y0"]) / max(w["y1"] - w["y0"], 0.1)), 0.01, 1.0)
            acc[r, q] += colr * wt[:, None]; wsum[r, q] += wt
        cover = float((wsum > 0).mean())
        if cover < MIN_COVER:
            continue
        covered_walls += 1
        # 못 본 곳: 원래 텍스처를 원래 uv 로
        fallback = np.zeros((H, W, 3), np.float32)
        img = fallback
        hole = wsum <= 0
        if True:
            for i in w["mem"]:
                tri = F[i]
                pv = P[i]; uvs = T[[x[1] for x in tri[2]]]
                tu = pv @ w["t"]; ty = pv[:, 1]
                px = (tu - w["u0"]) * w["ppm"] - 0.5; py = (w["y1"] - ty) * w["ppm"] - 0.5
                x0, x1 = int(max(0, math.floor(px.min()))), int(min(W - 1, math.ceil(px.max())))
                y0, y1 = int(max(0, math.floor(py.min()))), int(min(H - 1, math.ceil(py.max())))
                if x1 < x0 or y1 < y0:
                    continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
                M = np.array([[px[1] - px[0], px[2] - px[0]], [py[1] - py[0], py[2] - py[0]]])
                if abs(np.linalg.det(M)) < 1e-9:
                    continue
                ab = np.linalg.solve(M, np.stack([gx.ravel() - px[0], gy.ravel() - py[0]]))
                b1, b2 = ab; b0 = 1 - b1 - b2
                ins = (b0 > -0.02) & (b1 > -0.02) & (b2 > -0.02)
                gxs, gys = gx.ravel()[ins], gy.ravel()[ins]
                m = np.ones(len(gxs), bool)
                tuv = b0[ins][m, None] * uvs[0] + b1[ins][m, None] * uvs[1] + b2[ins][m, None] * uvs[2]
                im = tex(mtl.get(tri[1]))
                if im is None:
                    img[gys[m], gxs[m]] = 128
                    continue
                th, tw = im.shape[:2]
                img[gys[m], gxs[m]] = bilinear(im, (tuv[:, 0] % 1.0) * tw - 0.5, (1.0 - tuv[:, 1] % 1.0) * th - 0.5)
        img = fallback.copy()
        good = ~hole
        img[good] = acc[good] / wsum[good][:, None]
        # 섞은 색이 그래도 나무·하늘이면 원래 텍스처로 (위에서 hole 만 채웠으니 여기서 한 번 더)
        rel = ((yy - w["y0"]) / max(w["y1"] - w["y0"], 0.1))[:, None].repeat(W, 1)
        bad = good & junk(img.reshape(-1, 3), rel.ravel()).reshape(H, W)
        if bad.any():
            img[bad] = fallback[bad]
        good &= ~bad
        name = "vr_%03d" % k
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(os.path.join(OUT, name + ".jpg"), quality=90)
        newmat[k] = name
        print("wall %3d %5.1f x %4.1f m  %4d x %4d px  cover %.0f%%" % (k, w["u1"] - w["u0"], w["y1"] - w["y0"], W, H, cover * 100), flush=True)
    print("vr walls", covered_walls, "/", len(walls))
    # OBJ 다시 쓰기: 덮인 벽 삼각형은 새 재료 + 새 uv
    nvt = len(T)
    extra = []
    repl = {}
    for k, name in newmat.items():
        w = walls[k]
        for i in w["mem"]:
            li, _, tri = F[i]
            ts = []
            for vi, _ in tri:
                p = V[vi]
                extra.append((((p @ w["t"]) - w["u0"]) / (w["W"] / w["ppm"]), (p[1] - (w["y1"] - w["H"] / w["ppm"])) / (w["H"] / w["ppm"])))
                ts.append(nvt + len(extra))
            repl[li] = "usemtl %s\nf %s" % (name, " ".join("%d/%d" % (vi + 1, t) for (vi, _), t in zip(tri, ts)))
    body, cur = [], None
    for i, l in enumerate(lines):
        if l.startswith("usemtl"):
            cur = l
        if i in repl:
            body.append(repl[i])
            if cur:
                body.append(cur)
            continue
        if not (l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib")):
            body.append(l)
    head = ["mtllib vworld_rv.mtl"] + [l for l in lines if l.startswith("v ") or l.startswith("vt ")] + ["vt %.6f %.6f" % e for e in extra]
    open(os.path.join(RAW, "vworld", "vworld_rv.obj"), "w").write("\n".join(head + body) + "\n")
    m = open(os.path.join(RAW, "vworld", "vworld_ri.mtl")).read()
    for name in newmat.values():
        m += "newmtl %s\nmap_Kd ../vrwall/%s.jpg\n" % (name, name)
    open(os.path.join(RAW, "vworld", "vworld_rv.mtl"), "w").write(m)


if __name__ == "__main__":
    main()
