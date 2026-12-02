"""10번 방 성수동: 브이월드 항공사진(위성 WMTS) 을 땅과 건물 지붕에 입힌다 (구글 지도처럼 위에서 본 실제 사진).

실행: python tools/vworld_ortho.py          (vworld3d_to_obj.py 다음, bake_level_room.py --room 10 전)
키:   사용자 홈의 .vworld_key
읽음: raw/vworld/vworld.obj, vworld_bg.obj (Blender 가 쓴 건물)
씀:   raw/ortho/near.jpg (방 둘레 ±NEAR_R, 줌 19 ≈ 0.24m/px), far.jpg (±FAR_R, 줌 17 을 2048 로)
      raw/ortho/ground.obj   땅 (가까운 판 = 충돌, 먼 고리 = ground_bg)
      raw/vworld/vworld_r.obj, vworld_bg_r.obj   위를 보는 지붕 면만 항공사진 재질·UV 로 바꾼 건물 (벽은 원래 사진 그대로)
좌표: 방 (x, z) → 돌린 동·북 → ENU → 경위도(WGS84 곡률 반지름) → 웹 메르카토르 픽셀 → 모자이크 UV
"""
import io, math, os, re, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG       # 방마다 설정 (--room N)
RAW = CFG.RAW
OUT = os.path.join(RAW, "ortho")
LAT0, LON0 = CFG.LAT0, CFG.LON0
ROT, CY = math.radians(CFG.ROT_DEG), CFG.CY
NEAR_R, NEAR_Z = CFG.EXT + 68.0, 19
FAR_R, FAR_Z = 1300.0, 17
KEY = open(os.path.expanduser("~/.vworld_key")).read().strip()

A, E2 = 6378137.0, 6.69437999014e-3
_s = math.sin(math.radians(LAT0))
RN = A / math.sqrt(1 - E2 * _s * _s)                      # 동서 곡률 반지름
RM = A * (1 - E2) / (1 - E2 * _s * _s) ** 1.5             # 남북 곡률 반지름


def room_to_ll(x, z):
    X, Y = x, -z + CY                                      # 돌린 동, 돌린 북
    c, s = math.cos(ROT), math.sin(ROT)
    e, n = X * c + Y * s, -X * s + Y * c
    return LAT0 + math.degrees(n / RM), LON0 + math.degrees(e / (RN * math.cos(math.radians(LAT0))))


def ll_to_px(lat, lon, zoom):
    n = 256 * 2 ** zoom
    x = (lon + 180) / 360 * n
    la = math.radians(lat)
    y = (1 - math.log(math.tan(la) + 1 / math.cos(la)) / math.pi) / 2 * n
    return x, y


def fetch_tile(z, x, y):
    u = "https://api.vworld.kr/req/wmts/1.0.0/%s/Satellite/%d/%d/%d.jpeg" % (KEY, z, y, x)
    for attempt in range(4):
        try:
            return Image.open(io.BytesIO(urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "cube-classproject/1.0"}), timeout=60).read())).convert("RGB")
        except Exception:
            if attempt == 3:
                return Image.new("RGB", (256, 256), (90, 90, 90))


def mosaic(R, zoom, name, maxsize):
    """방 가운데 ±R 를 덮는 타일 모자이크. 반환: 그림 왼쪽 위 메르카토르 픽셀, 그림 한 픽셀 = 메르카토르 몇 픽셀"""
    corners = [room_to_ll(sx * R, sz * R) for sx in (-1, 1) for sz in (-1, 1)]
    px = [ll_to_px(la, lo, zoom) for la, lo in corners]
    x0, x1 = int(min(p[0] for p in px) // 256), int(max(p[0] for p in px) // 256)
    y0, y1 = int(min(p[1] for p in px) // 256), int(max(p[1] for p in px) // 256)
    img = Image.new("RGB", ((x1 - x0 + 1) * 256, (y1 - y0 + 1) * 256))
    jobs = [(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)]
    with ThreadPoolExecutor(12) as ex:
        for (x, y), t in zip(jobs, ex.map(lambda q: fetch_tile(zoom, q[0], q[1]), jobs)):
            img.paste(t, ((x - x0) * 256, (y - y0) * 256))
    scale = 1.0
    if max(img.size) > maxsize:
        scale = max(img.size) / maxsize
        img = img.resize((round(img.size[0] / scale), round(img.size[1] / scale)), Image.LANCZOS)
    img.save(os.path.join(OUT, name + ".jpg"), quality=92)
    print(name, "tiles", len(jobs), "image", img.size)
    return {"ox": x0 * 256, "oy": y0 * 256, "scale": scale, "w": img.size[0], "h": img.size[1], "zoom": zoom}


def uv_of(m, x, z):
    lat, lon = room_to_ll(x, z)
    px, py = ll_to_px(lat, lon, m["zoom"])
    return (px - m["ox"]) / m["scale"] / m["w"], 1.0 - (py - m["oy"]) / m["scale"] / m["h"]


def main():
    os.makedirs(OUT, exist_ok=True)
    near = mosaic(NEAR_R, NEAR_Z, "near", 4096)
    far = mosaic(FAR_R, FAR_Z, "far", 4096)
    print("roof mapping only inside", NEAR_R - 5)
    with open(os.path.join(OUT, "ground.mtl"), "w") as f:
        f.write("newmtl ortho_near\nmap_Kd near.jpg\nnewmtl ortho_far\nmap_Kd far.jpg\n")
    # 땅: 가까운 판(±NEAR_R, 10m 칸) + 먼 고리(40m 칸, 가까운 판 자리는 비움, 살짝 아래)
    vs, vts, fs = [], [], []
    def grid(R, step, m, mat, grp, y, hole=0.0):
        n = int(round(2 * R / step))
        for i in range(n):
            for j in range(n):
                xa, za = -R + i * step, -R + j * step
                xb, zb = xa + step, za + step
                if hole and max(abs(xa + step / 2), abs(za + step / 2)) < hole:
                    continue
                base = len(vs) + 1
                for (x, z) in ((xa, za), (xa, zb), (xb, zb), (xb, za)):
                    vs.append((x, y, z)); vts.append(uv_of(m, x, z))
                fs.append((grp, mat, (base, base + 1, base + 2, base + 3)))
    grid(NEAR_R, 10.0, near, "ortho_near", "ground", 0.0)
    grid(FAR_R, 40.0, far, "ortho_far", "ground_bg", -0.05, hole=NEAR_R - 20.0)
    with open(os.path.join(OUT, "ground.obj"), "w") as f:
        f.write("mtllib ground.mtl\n")
        f.write("".join("v %.3f %.3f %.3f\n" % v for v in vs))
        f.write("".join("vt %.6f %.6f\n" % t for t in vts))
        f.write("vn 0 1 0\n")
        cur = None
        for g, mat, (a, b, c, d) in fs:
            if (g, mat) != cur:
                f.write("g %s\nusemtl %s\n" % (g, mat)); cur = (g, mat)
            f.write("f %d/%d/1 %d/%d/1 %d/%d/1 %d/%d/1\n" % (a, a, b, b, c, c, d, d))
    print("ground quads", len(fs))
    # 건물 지붕: 위를 보는 삼각형(법선 y > 0.7)을 항공사진으로
    for src, dst in (("vworld.obj", "vworld_r.obj"), ("vworld_bg.obj", "vworld_bg_r.obj")):
        lines = open(os.path.join(RAW, "vworld", src)).read().split("\n")
        V = [tuple(map(float, l.split()[1:4])) for l in lines if l.startswith("v ")]
        out, extra_vt, grp, nvt = [], [], None, sum(1 for l in lines if l.startswith("vt "))
        roof_faces = 0
        body = []
        for l in lines:
            if l.startswith("mtllib"):
                out.append(l); out.append("mtllib ../ortho/ground.mtl")
                continue
            if l.startswith("g "):
                grp = l
            if l.startswith("f "):
                idx = [tuple(int(x) for x in t.split("/")) for t in l.split()[1:]]
                p = [np.array(V[i[0] - 1]) for i in idx]
                nrm = np.cross(p[1] - p[0], p[2] - p[0])
                ln = np.linalg.norm(nrm)
                inner = all(max(abs(q[0]), abs(q[2])) < NEAR_R - 5 for q in p)
                if ln > 1e-9 and nrm[1] / ln > 0.7 and inner:      # 방 둘레 지붕만 (배경 건물은 텍스처를 512 로 줄여 굽는다)
                    m, mat = near, "ortho_near"
                    ts = []
                    for q in p:
                        extra_vt.append(uv_of(m, q[0], q[2])); ts.append(nvt + len(extra_vt))
                    body.append(("roof", mat, "f %d/%d %d/%d %d/%d" % (idx[0][0], ts[0], idx[1][0], ts[1], idx[2][0], ts[2]), grp))
                    roof_faces += 1
                    continue
            body.append(("keep", None, l, grp))
        # 지붕 면은 원래 무리(g) 안에서 재질만 바꿔 다시 쓴다
        res = list(out) + [l for l in lines if l.startswith("v ") or l.startswith("vt ")]
        res += ["vt %.6f %.6f" % t for t in extra_vt]
        cur_mtl = None
        for kind, mat, l, g in body:
            if kind == "keep":
                if l.startswith("v ") or l.startswith("vt ") or l.startswith("mtllib"):
                    continue
                if l.startswith("usemtl"):
                    cur_mtl = l
                res.append(l)
            else:
                res.append(g); res.append("usemtl " + mat); res.append(l)
                if cur_mtl:
                    res.append(g); res.append(cur_mtl)
        open(os.path.join(RAW, "vworld", dst), "w").write("\n".join(res) + "\n")
        # 굽는 쪽은 OBJ 와 같은 이름의 .mtl 을 읽는다: 원래 재질 + 항공사진 재질
        mtl = open(os.path.join(RAW, "vworld", src[:-4] + ".mtl")).read()
        mtl += "newmtl ortho_near\nmap_Kd ../ortho/near.jpg\nnewmtl ortho_far\nmap_Kd ../ortho/far.jpg\n"
        open(os.path.join(RAW, "vworld", dst[:-4] + ".mtl"), "w").write(mtl)
        print(dst, "roof faces", roof_faces)


if __name__ == "__main__":
    main()
