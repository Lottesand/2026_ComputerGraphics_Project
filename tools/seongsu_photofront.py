"""10번 방 성수동: 사용자가 직접 캡처한 로드뷰 사진(raw/photos/*.png + 같은 이름 .json 카메라 기록)을 연무장길 입면에 투영해 칠한다.

실행: python tools/seongsu_streetfront.py   (손그림 입면 = 사진이 안 닿는 곳의 바탕)
      python tools/seongsu_photofront.py    (사진으로 덮어 같은 이름 png 로 다시 쓴다)
      python tools/bake_level_room.py --room 10
카메라: tools/kakao_shoot.html 이 "다음" 을 누를 때 기록한 위경도·pan(나침반 도)·tilt(음수 = 위를 봄)·zoom·화면 크기.
        카카오 로드뷰는 CSS 3D 큐브라 세로 화각 = 60 - 10 x zoom 도, 초점거리 = 화면 높이/2 / tan(세로 화각/2) (픽셀).
        캡처는 화면 위쪽에 맞춰 잘랐다고 본다 (가로는 거의 전체). 카메라 높이 CAM_H.
입면: seongsu_streetfront.py 와 같은 틀 (x = 방 x, y = 높이, PPM 픽셀/m). 벽 면 = 길 선 (WALL_Z 직선).
      입면 한 점마다 모든 사진에 투영해, 정면에 가깝고 가까운 사진일수록 큰 가중치로 섞는다 (가장자리는 부드럽게)
"""
import glob, json, math, os, sys
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import seongsu_streetfront as SF          # 입면 틀 (X0, X1, H, PPM, CHUNK)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "10", "raw")
PH = os.path.join(RAW, "photos")
LAT0, LON0 = 37.5440233, 127.0524975
ROT, CY = math.radians(20.0), 45.0
CAM_H = 2.5
A, E2 = 6378137.0, 6.69437999014e-3
_s = math.sin(math.radians(LAT0))
RN = A / math.sqrt(1 - E2 * _s * _s)
RM = A * (1 - E2) / (1 - E2 * _s * _s) ** 1.5
# 길을 향한 벽 면 (브이월드 벽 삼각형에서 잰 길 선): z = a + b * x
WALL_Z = {"north": (113.3, 0.017), "south": (124.4, 0.008)}
SKIP = ()          # 일부만 잘라 찍어 화면 위치를 모르는 사진은 쓰지 않는다 (아래에서 크기로 거른다)


def ll_to_room(lat, lon):
    e = math.radians(lon - LON0) * RN * math.cos(math.radians(LAT0))
    n = math.radians(lat - LAT0) * RM
    c, s = math.cos(ROT), math.sin(ROT)
    X, Y = e * c - n * s, e * s + n * c
    return X, CY - Y


def compass_to_room(b):
    b = math.radians(b)
    c, s = math.cos(ROT), math.sin(ROT)
    return np.array([math.sin(b) * c - math.cos(b) * s, 0.0, -(math.sin(b) * s + math.cos(b) * c)])


CAM_DZ = 0.0       # main() 이 정한다: 카카오 파노 위치와 브이월드 길 가운데의 어긋남 (z)


class Cam:
    def __init__(self, meta, img):
        x, z = ll_to_room(meta["lat"], meta["lon"])
        z += CAM_DZ
        self.C = np.array([x, CAM_H, z])
        d = compass_to_room(meta["pan"])
        p = math.radians(-meta["tilt"])                      # 위를 보면 +
        self.F = np.array([d[0] * math.cos(p), math.sin(p), d[2] * math.cos(p)])
        self.R = np.cross(self.F, [0, 1, 0]); self.R /= np.linalg.norm(self.R)
        self.U = np.cross(self.R, self.F)
        vfov = math.radians(60 - 10 * meta["zoom"])
        self.f = meta["view_h"] / 2 / math.tan(vfov / 2)
        self.cx = img.shape[1] / 2 + (img.shape[1] - meta["view_w"]) / 2 * 0     # 가로는 화면 전체
        self.cy = meta["view_h"] / 2                          # 위쪽에 맞춰 캡처
        self.img = img
        self.name = meta["name"]
        # 하늘: 밝고 채도 낮거나 푸른 화소가 위쪽 가장자리부터 이어진 곳 (벽에 하늘이 칠해지지 않게)
        mx, mn = img.max(2), img.min(2)
        skyish = ((mx > 165) & ((mx - mn) < 40)) | ((img[..., 2] > img[..., 0] + 18) & (mx > 140))
        self.sky = np.cumprod(skyish, axis=0).astype(bool)
        # 로드뷰 화면의 흰 이동 화살표(아래쪽 절반의 거의 순백 화소)도 빼고, 둘레 4px 까지 넓힌다
        arrow = (mn > 228) & (np.arange(img.shape[0])[:, None] > img.shape[0] * 0.45)
        for _ in range(4):
            arrow = arrow | np.roll(arrow, 1, 0) | np.roll(arrow, -1, 0) | np.roll(arrow, 1, 1) | np.roll(arrow, -1, 1)
        self.sky = self.sky | arrow

    def sample(self, P):
        """P (n,3) → 색 (n,3), 가중치 (n,)"""
        d = P - self.C
        xc, yc, zc = d @ self.R, d @ self.U, d @ self.F
        ok = zc > 0.5
        zc = np.where(ok, zc, 1.0)
        u = self.cx + self.f * xc / zc
        v = self.cy - self.f * yc / zc
        h, w = self.img.shape[:2]
        m = 30.0
        inside = ok & (u > 1) & (u < w - 2) & (v > 1) & (v < h - 2)
        # 가장자리로 갈수록 0, 화면 가운데·가까울수록 1
        edge = np.clip(np.minimum.reduce([u - 1, w - 2 - u, v - 1, h - 2 - v]) / m, 0, 1)
        ang = np.abs(xc / zc)
        ui, vi = np.clip(u, 0, w - 2), np.clip(v, 0, h - 2)
        u0, v0 = np.floor(ui).astype(int), np.floor(vi).astype(int)
        wgt = inside * edge * (1.0 / (1.0 + ang * ang * 2.5)) / (1.0 + (np.linalg.norm(d, axis=1) / 25.0) ** 2) * (~self.sky[v0, u0])
        fu, fv = (ui - u0)[:, None], (vi - v0)[:, None]
        I = self.img
        col = (I[v0, u0] * (1 - fu) * (1 - fv) + I[v0, u0 + 1] * fu * (1 - fv) + I[v0 + 1, u0] * (1 - fu) * fv + I[v0 + 1, u0 + 1] * fu * fv)
        return col, wgt


def wall_depth():
    """쪽마다 x(1m 칸) → 벽 z. 브이월드 길쪽 벽(아래층)의 가장 앞 면, 칸이 비면 직선"""
    V, F = [], []
    for l in open(os.path.join(RAW, "vworld", "vworld_r.obj")):
        if l.startswith("v "): V.append([float(x) for x in l.split()[1:4]])
        elif l.startswith("f "): F.append([int(t.split("/")[0]) - 1 for t in l.split()[1:4]])
    V, F = np.array(V), np.array(F)
    P = V[F]; nr = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); ln = np.linalg.norm(nr, axis=1)
    nz = nr[:, 2] / np.maximum(ln, 1e-9); c = P.mean(1)
    xs = np.arange(SF.X0, SF.X1 + 1.0, 1.0)
    out = {}
    for side, (sg, za, zb) in SF.SIDES.items():
        a, b = WALL_Z[side]
        sel = (nz * sg > 0.8) & (c[:, 2] > za) & (c[:, 2] < zb) & (P[:, :, 1].min(1) < 8.0) & (ln > 0.02)
        zs = []
        for x in xs:
            m = sel & (P[:, :, 0].min(1) <= x + 0.5) & (P[:, :, 0].max(1) >= x - 0.5)
            if m.any():
                zz = c[m, 2]
                zs.append(zz.max() if sg > 0 else zz.min())
            else:
                zs.append(a + b * x)
        zs = np.array(zs)
        zs = np.array([np.median(zs[max(0, i - 1):i + 2]) for i in range(len(zs))])     # 튀는 칸 줄이기
        out[side] = (xs, zs)
    return out


def main():
    global CAM_DZ
    depth = wall_depth()
    # 카카오 파노 위치(위경도)가 브이월드 길보다 남쪽으로 2m 남짓 어긋나 있다 (차는 길 가운데를 달린다):
    # 파노 z 의 중앙값을 두 벽 사이 가운데에 맞춘다
    zs = [ll_to_room(json.load(open(j))["lat"], json.load(open(j))["lon"])[1] for j in glob.glob(os.path.join(PH, "*.json"))]
    mid = (np.median(depth["north"][1]) + np.median(depth["south"][1])) / 2
    CAM_DZ = float(mid - np.median(zs))
    print("camera z shift %.2f m (street centre %.1f)" % (CAM_DZ, mid))
    cams = {"north": [], "south": []}
    for jf in sorted(glob.glob(os.path.join(PH, "*.json"))):
        meta = json.load(open(jf))
        pf = jf[:-5] + ".png"
        if not os.path.exists(pf):
            continue
        img = np.asarray(Image.open(pf).convert("RGB"), np.float32)
        if img.shape[1] < meta["view_w"] * 0.95:          # 일부만 잘라 찍은 사진: 화면 위치를 몰라 뺀다
            print("skip (cropped)", meta["name"], img.shape[1], "x", img.shape[0])
            continue
        side = "north" if math.cos(math.radians(meta["pan"] - 20.0)) > 0 else "south"     # 실제로 본 방향 (북쪽 벽 = 나침반 20도 쪽)
        cams[side].append(Cam(meta, img))
        print("photo", meta["name"], "->", side)
    W = int((SF.X1 - SF.X0) * SF.PPM); Hp = int(SF.H * SF.PPM)
    for side, cl in cams.items():
        a, b = WALL_Z[side]
        n = int(math.ceil((SF.X1 - SF.X0) / SF.CHUNK))
        for k in range(n):
            xa, xb = SF.X0 + k * SF.CHUNK, min(SF.X1, SF.X0 + (k + 1) * SF.CHUNK)
            path = os.path.join(RAW, "front", "front_%s_%d.png" % (side, k))
            base = np.asarray(Image.open(path).convert("RGB"), np.float32)
            hh, ww = base.shape[:2]
            cols = np.arange(ww); rows = np.arange(hh)
            xs = xa + (cols + 0.5) / SF.PPM * (1 if side == "north" else 1)
            if side == "south":                     # 남쪽 그림은 좌우가 뒤집혀 있다 (u = 1 - ...)
                xs = xb - (cols + 0.5) / SF.PPM
            ys = SF.H - (rows + 0.5) / SF.PPM
            X, Y = np.meshgrid(xs, ys)
            Z = np.interp(X, depth[side][0], depth[side][1])
            P = np.stack([X.ravel(), Y.ravel(), Z.ravel()], 1)
            acc = np.zeros((P.shape[0], 3), np.float32); wsum = np.zeros(P.shape[0], np.float32)
            for cam in cl:
                col, wgt = cam.sample(P)
                acc += col * wgt[:, None]; wsum += wgt
            photo = acc / np.maximum(wsum, 1e-6)[:, None]
            cover = np.clip(wsum / 0.02, 0, 1)[:, None]             # 사진이 충분히 닿는 곳만
            out = base.reshape(-1, 3) * (1 - cover) + photo * cover
            Image.fromarray(np.clip(out.reshape(hh, ww, 3), 0, 255).astype(np.uint8)).save(path)
            Image.fromarray((cover.reshape(hh, ww) * 255).astype(np.uint8)).save(path[:-4] + "_cover.png")
            print(side, k, "covered %.0f%%" % (100 * float((cover > 0.5).mean())))


if __name__ == "__main__":
    main()
