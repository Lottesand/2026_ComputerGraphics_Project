"""통째로 가져온 레벨 OBJ → 방이 읽는 파일 (Cube/Cube/levelmesh.cpp 가 읽는다)

실행: python tools/bake_level_room.py --room 16        (방 번호. PRESETS 에 있는 방)
읽음: Cube/Cube/assets/rooms/NN/raw/.../<레벨>.obj (+ .mtl, textures/). 정점 색(v x y z r g b)은 원작 음영으로 곱한다
씀:   Cube/Cube/assets/rooms/NN/ 에 구역마다
  <구역>.cmesh     'CSM3', 텍스처 수(u32), 텍스처마다: 방식(u32: 1 가장자리 고정, 2 픽셀 그대로(nearest)), 파일 이름 길이(u32) + 이름,
                   부분 수(u32), 부분마다: 텍스처 번호(i32, -1 = 없음),
                   플래그(u32: 2 알파 잘라냄, 4 물, 8 반투명 섞기, 16 데칼(같은 면 위에 겹친 무늬), 32 그림자 판),
                   정점 수(u32), 인덱스 수(u32), 정점 28바이트(위치 f32x3, 법선 i8x4, 정점색 u8x4, UV f32x2), 인덱스(u32)
  <구역>_tNN.jpg/png   텍스처 (알파가 있으면 png). 한 변이 TEX_MAX 보다 크면 줄인다
  <구역>_tNN_n.jpg, _tNN_e.jpg   그 텍스처의 노멀(OpenGL RGB)·발광 (재질에 있을 때만, 오버워치). 가림(AO)은 알베도에 곱한다
  (작은 형식 'CSM5' (방 compact=True): 텍스처 표 다음에 위치 원점 f32x3 + 칸 f32, 부분마다 머리 뒤에 UV 최소 f32x2·크기 f32x2,
   정점을 종류별로 모아 위치 u16x4 전부 → 법선 i8x4 전부 → UV u16x2 전부, 인덱스 u16(정점 65535 이하)/u32.
   파일은 4MB 조각으로 나눠 LZMS 압축해 'CSMY' 로 감싼다 (pack_chunks). 아래는 예전 'CSM4' 설명, 방 compact=True: 텍스처 표 다음에 위치 원점 f32x3 + 칸 f32, 정점 20바이트(위치 u16x4 격자 정수, 법선 i8x4, UV f32x2),
   정점 65535 개 이하인 부분은 인덱스 u16)
  <구역>_col.bin   'CCOL', 상자 수(u32), 상자(가운데3 크기3, float32). 보이지 않는 충돌 상자
좌표: 원본에 구역의 OFFSET 을 더한 방 좌표 (방 바닥 y = 0, 가운데 x = z = 0). 방 코드의 문·자리 상수와 맞춘다.

충돌 (여러 층이 겹쳐도 되게):
  바닥 = 위를 향한 면(법선 y > 0.5)을 칸에 찍어, 칸마다 그 높이를 윗면으로 하는 두께 FLOOR_T 판. 같은 높이끼리 합친다
  벽   = 가파른 면을 정육면체 칸으로 찍고 세로 → 가로로 합친다
  천장 = 아래를 향한 면 위로 두께 CEIL_T 판 (머리가 닿으면 아래로 밀린다. game.cpp collidePlayer)
블록 맵(voxel, 마크): 같은 블록·같은 밝기로 맞닿은 1m 면을 큰 사각형 하나로 합치고(텍스처 반복), 충돌도 그 사각형에서
  바로 만든다 (윗면 = 두께 1m 바닥, 옆면 = 속으로 0.5m 벽). 법선은 면 그대로, 텍스처는 픽셀 그대로
배경(invert_crop): crop 밖으로 잘라낸 것만 모은다. skip: 이름(무리)에 이 글자가 들어간 면은 버린다
문 열기(SM64): 문짝마다 경첩(폭 방향 한쪽 끝)을 축으로 90도 돌리고, 충돌에서 뺀다. 쌍문은 양쪽으로 연다
"""
import argparse, ctypes, hashlib, io, math, os, re, struct
from collections import defaultdict
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOMS = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms")

# 방마다 구역 목록. obj: raw 아래 경로, off: 더할 값, cell/hq: 충돌 칸·바닥 높이 단위,
# crop: 원본 좌표 (최소, 최대) 밖에 중심이 있는 삼각형은 버린다, no_collide: 이 이름(무리/재질)이 들어간 면은 충돌에서 뺀다
CHUNK = 40.0        # 큰 가져온 맵(오버워치)을 이 크기(m) xz 칸으로 나눠 부분을 만든다 (화면 밖 칸 건너뛰기)
PRESETS = {
    16: [  # 마리오 64 성 (sm64_castle_export.py 결과)
        dict(name="castle", obj="sm64_castle/castle_grounds/castle_grounds.obj", off=(0.0, 40.0, -6.0), cell=1.0, hq=0.25,
             doors=True, no_collide=("_flags", "_trees", "_doors", "_water"), trees="_trees", tex_max=1024),
        dict(name="inside", obj="sm64_castle/castle_inside/castle_inside.obj", off=(-3.0, 45.0, -6.0), cell=0.5, hq=0.1,
             doors=True, no_collide=("_flags", "_trees", "_doors", "_water"), trees=None, tex_max=1024),
    ],
    15: [  # 칼바람 나락: 두 기지를 잇는 대각선 다리. 아래 절벽·바깥 배경·하늘 상자는 잘라낸다
        dict(name="abyss", obj="howling_abyss/howling_abyss.obj", off=(-66.5, 60.0, 63.0), cell=1.0, hq=0.25,
             crop=((-24.0, -44.0, -152.0), (156.0, 40.0, 26.0)), doors=False,
             no_collide=("_a", "ICICLE", "periph", "Skybox", "cliffer", "healthpack"), trees=None, tex_max=512),
        # 포탑 8·억제기 2·넥서스 2·우물 포탑 2 (lol_structures_export.py 결과, 맵과 같은 좌표).
        # 체력 구슬은 원작에서 파티클이라 메쉬가 접힌 막대뿐 → 빼고 방 코드가 구슬을 만든다
        dict(name="structures", obj="howling_abyss/howling_abyss_structures.obj", off=(-66.5, 60.0, 63.0), cell=0.5, hq=0.1,
             crop=((-24.0, -44.0, -152.0), (156.0, 40.0, 26.0)), skip=("HealthRelic",), doors=False, no_collide=(), trees=None, tex_max=512),
    ],
    0: [  # 마크 지옥: python tools/mc_nether_export.py --crop 128 128 88 --cap --out Cube/Cube/assets/rooms/00/raw/mc_nether
          #   (1 블록 = 1m, 요새 가운데 176 x 128 x 176 블록, 단면·천장·바닥까지 블록으로 막힌 상자) → 방 가운데, 바닥 y 25
        dict(name="nether", obj="mc_nether/mc_nether.obj", off=(-88.0, 25.0, -88.0), cell=1.0, hq=0.25,
             crop=((-1.0, -1.0, -1.0), (177.0, 129.0, 177.0)), voxel=True, nearest=True, decals=False,
             doors=False, no_collide=("_a",), trees=None, tex_max=64),
    ],
    # 오버워치: ow_map_export.py → ow_crop_obj.py(플레이 구역 176m 만) → ow_decimate_obj.py(삼각형 줄이기) 결과 _lod.obj.
    #   정적 맵 + 엔티티(문·화물·소품)를 합친 것. 구운 조명이 없어 노멀·발광 텍스처를 같이 굽고 가림(AO)은 알베도에 곱한다
    12: [  # 킹스 로우 (밤): 먼 배경만 빼고 맵 전체를 원본 크기 그대로 (x 320m, z 225m → 방 반경을 넓힌다, room_12.cpp). 원본 가운데 (-90, -37.5) → 방 가운데
        dict(name="kingsrow", compact=True, chunk=CHUNK, obj="ow_kings_row/ow_kings_row_lod.obj", off=(90.0, 70.0, 37.5), cell=0.5, hq=0.1,
             blockers="ow_kings_row/ow_kings_row_blockers.obj",
             doors=False, no_collide=("_a",), trees=None, tex_max=512),
    ],
    10: [  # 성수동 (tools/seongsu_export.py 가 OpenStreetMap 으로 만든 OBJ): 지면 y 0, 방 반경 162m. _bg = 방 밖 배경 (충돌 없음). 삼각형이 4만 개뿐이라 칸으로 안 나눈다 (나누면 부분이 수천 개). 정점 음영(조명 방식 0)을 쓰므로 작은 형식(정점색 없음)은 쓰지 않는다
        dict(name="seongsu", compact=False, chunk=0.0, obj="seongsu/seongsu.obj", off=(0.0, 0.0, 0.0), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=("_bg", "wire"), trees=None, tex_max=2048),
        # 땅: 브이월드 항공사진 (tools/vworld_ortho.py). 방 둘레 줌 19, 먼 고리 줌 17. ground_bg 는 충돌 없음
        dict(name="ortho", compact=True, chunk=0.0, obj="ortho/ground.obj", off=(0.0, 0.0, 0.0), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=("_bg",), trees=None, tex_max=4096),
        # 브이월드 실제 3D 건물 (지붕은 vworld_ortho.py 가 항공사진으로 바꾼 *_r.obj) (tools/vworld3d_fetch.py → Blender 배경 vworld3d_to_obj.py). 조각마다 사진 텍스처 한 장. vw_bg = 방 밖 (충돌 없음)
        dict(name="vworld", compact=True, chunk=0.0, obj="vworld/vworld_rf.obj", off=(0.0, 0.0, 0.0), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=("_bg",), trees=None, tex_max=4096),
        dict(name="vworld_bg", compact=True, chunk=0.0, obj="vworld/vworld_bg_r.obj", off=(0.0, 0.0, 0.0), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=(), trees=None, tex_max=512, collide=False),
    ],
    24: [  # 한국공학대학교 (tools/realmap_cfg.py 24): 브이월드 LoD3 건물 + 항공사진 땅·지붕. 조각마다 사진 텍스처, _bg = 방 밖 (충돌 없음).
        #     off: 방 가운데를 캠퍼스 땅 가운데로 (realmap_cfg 원점에서 x -14.5, z +1.5. 방은 470 x 244m, room_24.cpp)
        dict(name="ortho", compact=True, chunk=0.0, obj="ortho/ground_t.obj", off=(14.5, 0.0, -1.5), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=("_bg",), trees=None, tex_max=4096),
        dict(name="vworld", compact=True, chunk=0.0, obj="vworld/vworld_rv.obj", off=(14.5, 0.0, -1.5), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=("_bg",), trees=None, tex_max=4096),   # 벽은 학교 VR 360° 사진 투영 (tools/tuk_vr_project.py), 못 본 벽은 드론 사진 (tools/tuk_facades.py)
        dict(name="vworld_bg", compact=True, chunk=0.0, obj="vworld/vworld_bg_r.obj", off=(14.5, 0.0, -1.5), cell=1.0, hq=0.1,
             doors=False, decals=False, no_collide=(), trees=None, tex_max=512, collide=False),
        dict(name="procbld", compact=True, chunk=0.0, obj="procbld/procbld.obj", off=(14.5, 0.0, -1.5), cell=0.5, hq=0.1,
             doors=False, decals=False, no_collide=(), trees=None, tex_max=2048),   # 실측으로 다시 지은 건물 (tools/tuk_procbld.py)
        dict(name="interior", compact=True, chunk=0.0, obj="interior/interior.obj", off=(14.5, 0.0, -1.5), cell=0.5, hq=0.1,
             doors=False, decals=False, no_collide=(), trees=None, tex_max=2048),   # 실내 (tools/tuk_interiors.py): 실내 360° 사진을 상자에 투영
    ],
    19: [  # 일리오스 우물 (저녁): 원본 가운데 (-215, -25) → 방 가운데, 바닥 높이 약 y 60. 가운데 우물은 바닥 없는 구덩이
        dict(name="ilios", compact=True, chunk=CHUNK, obj="ow_ilios_well/ow_ilios_well_lod.obj", off=(215.0, 60.0, 25.0), cell=0.5, hq=0.1,
             doors=False, no_collide=("_a",), trees=None, tex_max=512),
    ],
}
FLOOR_T = 1.5       # 바닥 판 두께 (빨리 떨어져도 뚫지 않게)
CEIL_T = 0.6        # 천장 판 두께
WALKABLE = 0.5      # 이보다 법선 y 가 크면 바닥
CREASE = math.cos(math.radians(45))
CELL, HQ = 0.5, 0.1     # 구역마다 바꾼다
BIG_AREA = 300.0    # 이보다 넓게(m2) 깔리는 텍스처(바닥·큰 벽)는 tex_max 의 두 배 해상도 (작은 형식 방만)
FLAT_STD = 10.0     # 알베도 밝기 표준편차가 이보다 작으면(거의 단색) PBR 무늬를 곱한다
PBR_MIX = 0.0       # 오버워치 PBR 텍스처 G 채널을 알베도에 곱하는 세기. 꺼 둠: G 는 무늬가 아니라 때·거칠기 마스크라 흰 벽에 검은 얼룩이 생겼다
AO_MIX = 0.0        # 가림(AO) 텍스처를 알베도에 곱하는 세기. 오버워치 AO 는 두 번째 UV(OBJ 에 없음) 용이라 첫 UV 로 곱하면 얼룩이 된다 → 0
SMALL_PIECE, MID_PIECE = 1.5, 6.0   # 덩어리 지름 등급 (m). 게임은 작은 것을 SMALL_FAR, 중간을 MID_FAR 밖에서 안 그린다 (levelmesh.cpp)
CHUNK_BYTES = 4 << 20   # 조각 압축 크기 (원래 크기 기준)
QSTEP = 0.004       # 작은 형식(compact)의 위치 격자 (m)
EXTRA_MAX = 256     # 노멀·발광 텍스처 한 변 최대


def load_obj_mtl(path):
    """재질 → 텍스처. tex 알베도, alpha 알파 있음, norm 노멀(OpenGL RGB), ao 가림(map_Ka), emit 발광(map_Ke). 오버워치만 뒤 셋이 있다"""
    mtl, cur = {}, None
    for line in open(path[:-4] + ".mtl"):
        q = line.split()
        if not q:
            continue
        if q[0] == "newmtl":
            cur = q[1]
            mtl[cur] = {"tex": None, "alpha": False, "norm": None, "ao": None, "emit": None, "pbr": None}
        elif q[0] == "map_Kd":
            mtl[cur]["tex"] = q[-1]
        elif q[0] == "map_d":
            mtl[cur]["alpha"] = True
        elif q[0] == "norm":
            mtl[cur]["norm"] = q[-1]
        elif q[0] == "map_Ka" and not mtl[cur]["ao"]:
            mtl[cur]["ao"] = q[-1]
        elif q[0] == "map_Ke":
            mtl[cur]["emit"] = q[-1]
        elif q[0] == "#" and len(q) >= 3 and q[1] == "ow_pbr" and cur:
            mtl[cur]["pbr"] = q[-1]
    return mtl


def load_obj(path):
    V, C, T, N, faces = [], [], [], [], []
    group = mat = None
    for line in open(path):
        if line.startswith("v "):
            q = line.split()
            V.append([float(x) for x in q[1:4]])
            C.append([float(x) for x in q[4:7]] if len(q) >= 7 else [1.0, 1.0, 1.0])
        elif line.startswith("vt "):
            T.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("vn "):
            N.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("o ") or line.startswith("g "):
            group = line.split()[1]
        elif line.startswith("usemtl"):
            mat = line.split()[1]
        elif line.startswith("f "):
            cs = []
            for tok in line.split()[1:]:
                p = tok.split("/")
                cs.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else -1, int(p[2]) - 1 if len(p) > 2 and p[2] else -1))
            for k in range(1, len(cs) - 1):
                faces.append((group, mat, [cs[0], cs[k], cs[k + 1]]))
    mtl = load_obj_mtl(path)
    return (np.array(V), np.array(C), (np.array(T) if T else np.zeros((1, 2))), (np.array(N) if N else None), faces, mtl)


def open_doors(V, faces):
    """문짝(몸통 + 손잡이·장식)을 경첩 축으로 90도 돌린다. V 를 바꾼다"""
    door_faces = [cs for g, m, cs in faces if g.endswith("_doors")]
    parent = {}

    def find(x):
        while parent.setdefault(x, x) != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    key = lambda i: tuple(np.round(V[i], 3))
    for cs in door_faces:
        ks = [key(c[0]) for c in cs]
        for k in ks[1:]:
            parent[find(ks[0])] = find(k)
    comps = defaultdict(set)
    for cs in door_faces:
        comps[find(key(cs[0][0]))].update(c[0] for c in cs)
    comps = [np.array(sorted(v)) for v in comps.values()]
    bodies, smalls = [], []
    for vi in comps:
        P = V[vi]
        (bodies if (P.max(0) - P.min(0))[1] > 2.0 else smalls).append(vi)
    info = []
    for vi in bodies:
        P = V[vi]
        c = (P.min(0) + P.max(0)) / 2
        xz = P[:, [0, 2]] - c[[0, 2]]
        w, vecs = np.linalg.eigh(xz.T @ xz)
        info.append({"vi": vi, "c": c, "wd": np.array([vecs[0, 1], 0.0, vecs[1, 1]]), "half": np.abs(xz @ vecs[:, 1]).max(), "extra": []})
    for i, a in enumerate(info):      # 같은 자리 두 장 = 쌍문: 한 장은 반대쪽 경첩
        a["side"] = 1.0
        for b in info[:i]:
            if np.linalg.norm(a["c"] - b["c"]) < 0.1 and b["side"] > 0:
                a["side"] = -1.0
    for vi in smalls:
        P = V[vi]
        c = (P.min(0) + P.max(0)) / 2
        best, bd = None, 1.3
        for d in info:
            dist = np.linalg.norm(c - d["c"])
            if dist > 1.3:
                continue
            s = np.dot(c - d["c"], d["wd"])
            if any(np.linalg.norm(d["c"] - o["c"]) < 0.1 and o is not d for o in info) and (s > 0) != (d["side"] > 0):
                continue
            if dist < bd:
                best, bd = d, dist
        if best is not None:
            best["extra"].append(vi)
    for d in info:
        hinge = d["c"] - d["wd"] * d["half"] * d["side"]
        ang = math.radians(90.0) * d["side"]
        ca, sa = math.cos(ang), math.sin(ang)
        for vi in [d["vi"]] + d["extra"]:
            p = V[vi] - hinge
            V[vi, 0], V[vi, 2] = p[:, 0] * ca + p[:, 2] * sa + hinge[0], -p[:, 0] * sa + p[:, 2] * ca + hinge[2]
    return len(info)


def blended_texture(path):
    """알파가 중간값(반투명)인 픽셀이 10% 넘으면 섞어 그릴 텍스처 (창 빛줄기 등). 0/1 뿐이면 잘라냄"""
    a = np.asarray(Image.open(path).convert("RGBA"))[:, :, 3]
    return ((a > 25) & (a < 230)).mean() > 0.1


def find_decals(V, faces, fnu, area):
    """같은 평면 위에서 다른 재질의 더 큰 면 안에 놓인 면 = 데칼 (원작은 데칼 층으로 겹쳐 그린다. 그냥 그리면 깊이가 같아 깜빡인다)"""
    planes = defaultdict(list)
    for fi, (g, m, cs) in enumerate(faces):
        if area[fi] < 1e-10:
            continue
        n = fnu[fi]
        if n[np.argmax(np.abs(n))] < 0:
            n = -n
        planes[(tuple(np.round(n, 2)), round(float(np.dot(n, V[cs[0][0]])) / 0.05))].append(fi)
    cr = lambda u, v: u[0] * v[1] - u[1] * v[0]
    decal = set()
    for fis in planes.values():
        if len(fis) > 400 or len({faces[f][1] for f in fis}) < 2:     # 아주 큰 평면 무리(넓은 바닥)는 건너뛴다 (시간)
            continue
        for a in fis:
            ca = V[[c[0] for c in faces[a][2]]].mean(0)
            for b in fis:
                if b == a or faces[b][1] == faces[a][1] or area[b] < area[a] or (area[b] == area[a] and b > a):
                    continue
                P = V[[c[0] for c in faces[b][2]]]
                k = [i for i in range(3) if i != np.argmax(np.abs(fnu[b]))]
                p2, t2 = ca[k], P[:, k]
                s1, s2, s3 = cr(t2[1] - t2[0], p2 - t2[0]), cr(t2[2] - t2[1], p2 - t2[1]), cr(t2[0] - t2[2], p2 - t2[2])
                if (s1 >= -1e-6 and s2 >= -1e-6 and s3 >= -1e-6) or (s1 <= 1e-6 and s2 <= 1e-6 and s3 <= 1e-6):
                    decal.add(a)
                    break
    return decal


def bake_mesh(out, name, src, V, C, T, N, faces, mtl, tex_max, flat=False, decal=True, nearest=False, compact=False, chunk=0.0, glass=()):
    P0 = np.array([V[cs[0][0]] for g, m, cs in faces])
    fn = np.cross(np.array([V[cs[1][0]] for g, m, cs in faces]) - P0, np.array([V[cs[2][0]] for g, m, cs in faces]) - P0)
    area = np.linalg.norm(fn, axis=1)
    fnu = fn / np.maximum(area, 1e-12)[:, None]
    decals = find_decals(V, faces, fnu, area) if decal else set()
    corners = None
    if N is None and not flat:       # 법선이 없으면 같은 위치끼리 꺾임 45도 안쪽만 평균
        corners = defaultdict(list)
        for fi, (g, m, cs) in enumerate(faces):
            for c in cs:
                corners[tuple(np.round(V[c[0]], 3))].append(fi)
    sclass = piece_size_class(V, faces) if chunk > 0 else None
    texfiles, tex_index, subs, blend_cache = [], {}, defaultdict(list), {}
    tex_area = defaultdict(float)       # 텍스처마다 덮는 넓이 (m2). 넓은 바닥·벽은 해상도를 올린다
    for fi, (g, m, cs) in enumerate(faces):
        if area[fi] < 1e-10:
            continue
        info = mtl.get(m, {"tex": None, "alpha": False, "norm": None, "ao": None, "emit": None, "pbr": None})
        clamp = m.endswith("_c")
        flags = (4 if g.endswith("_water") else 0) | (16 if fi in decals else 0)
        is_glass = bool(info["tex"]) and os.path.basename(info["tex"]) in glass
        if is_glass:
            flags |= 256                        # 유리 (오버워치 셰이더 38): 반투명 + 하늘 비침
        elif info["alpha"]:
            if not info["tex"]:
                flags |= 32                     # 텍스처 없는 반투명 = 물체 밑 그림자 판
            else:
                if info["tex"] not in blend_cache:
                    blend_cache[info["tex"]] = blended_texture(os.path.join(src, info["tex"]))
                flags |= 8 if blend_cache[info["tex"]] else 2
        ti = -1
        if info["tex"] and os.path.exists(os.path.join(src, info["tex"])):
            # 같은 그림도 반복/고정, 노멀·가림·발광이 다르면 다른 텍스처
            tk = (info["tex"], clamp, info.get("norm"), info.get("ao"), info.get("emit"), info["alpha"], info.get("pbr"))
            if tk not in tex_index:
                tex_index[tk] = len(texfiles)
                texfiles.append(tk)
            ti = tex_index[tk]
            tex_area[ti] += area[fi] * 0.5
        # 칸 나누기(chunk): 같은 재질도 삼각형 무게중심의 xz 칸마다 다른 부분 → 게임이 화면 밖 칸을 건너뛴다
        ck = (int(math.floor(V[cs[0][0]][0] / chunk)), int(math.floor(V[cs[0][0]][2] / chunk))) if chunk > 0 else ()
        if sclass is not None:      # 크기 등급: 작은 조각 64, 중간 128 (게임이 멀리서 안 그린다)
            flags |= (0, 128, 64)[sclass[fi]]
        for c in cs:
            if N is not None and c[2] >= 0:
                n = N[c[2]]
            elif corners is not None:
                n = np.zeros(3)
                for fj in corners[tuple(np.round(V[c[0]], 3))]:
                    if np.dot(fnu[fj], fnu[fi]) > CREASE:
                        n += fn[fj]
                n = n / max(np.linalg.norm(n), 1e-12)
            else:
                n = fnu[fi]
            uv = T[c[1]] if c[1] >= 0 else np.zeros(2)
            subs[(ti, flags) + ck].append((*V[c[0]], *n, *C[c[0]], uv[0], 1.0 - uv[1]))   # OBJ v 는 아래→위, GL 이미지는 첫 줄이 위
    names = []
    seen_tex = {}

    def shrink(im, size):
        if max(im.size) > size:
            k = size / max(im.size)
            im = im.resize((max(1, int(im.size[0] * k)), max(1, int(im.size[1] * k))), Image.LANCZOS)
        return im
    for i, (t, clamp, tn, tao, te, alpha_mat, tp) in enumerate(texfiles):
        big = compact and tex_area[i] >= BIG_AREA
        im = shrink(Image.open(os.path.join(src, t)).convert("RGBA"), tex_max * 2 if big else tex_max)
        flat_albedo = float(np.asarray(im.convert("L").resize((64, 64)), np.float32).std()) < FLAT_STD
        if tp and PBR_MIX > 0 and flat_albedo and os.path.exists(os.path.join(src, tp)):     # 무늬가 이미 있는 알베도(벽돌 등)엔 곱하지 않는다
            # 오버워치 "PBR" 텍스처의 G 채널 = 표면 무늬(돌 이음매·타일 줄눈·얼룩). 바탕색이 거의 단색인 재질은 이게 실제 무늬라
            # 평균으로 나눈 값을 알베도에 곱한다 (PBR_MIX 세기, 0.35~1.6 로 자름)
            g = np.asarray(Image.open(os.path.join(src, tp)).convert("RGB").resize(im.size, Image.BILINEAR), np.float32)[:, :, 1]
            mul = np.clip(g / max(float(g.mean()), 1.0), 0.35, 1.6)
            px = np.asarray(im, np.float32)
            px[:, :, :3] *= (1.0 - PBR_MIX + PBR_MIX * mul)[:, :, None]
            im = Image.fromarray(np.clip(px + 0.5, 0, 255).astype(np.uint8), "RGBA")
        if tao and os.path.exists(os.path.join(src, tao)):
            # 가림(AO)은 알베도에 곱해 둔다 (원작 셰이더처럼 그늘진 틈만 어둡게: 절반 세기)
            ao = np.asarray(Image.open(os.path.join(src, tao)).convert("L").resize(im.size, Image.BILINEAR), np.float32) / 255.0
            px = np.asarray(im, np.float32)
            px[:, :, :3] *= (1.0 - AO_MIX + AO_MIX * ao)[:, :, None]
            im = Image.fromarray(np.clip(px + 0.5, 0, 255).astype(np.uint8), "RGBA")
        # 알파가 있거나 작은 픽셀 그림(N64)은 png, 큰 사진 텍스처만 jpg. 노멀·가림이 있는 재질(오버워치)은 알파 재질일 때만 알파를 본다
        has_alpha = np.asarray(im)[:, :, 3].min() < 250 and (alpha_mat or not (tn or tao))
        lossless = has_alpha or max(im.size) <= 256 and not (tn or tao)
        fname = "%s_t%02d.%s" % (name, i, "png" if lossless else "jpg")
        if lossless:
            im.save(os.path.join(out, fname), optimize=True)
        else:
            im.convert("RGB").save(os.path.join(out, fname), quality=88)
        # 노멀·발광: 알베도 이름 뒤에 _n / _e (levelmesh.cpp 가 있으면 읽는다)
        for extra, suf in ((tn, "_n"), (te, "_e")):
            if extra and os.path.exists(os.path.join(src, extra)):
                ex = shrink(Image.open(os.path.join(src, extra)).convert("RGB"), min(tex_max, EXTRA_MAX * (2 if big else 1)))
                if suf == "_e" and np.asarray(ex).max() < 8:
                    continue        # 빛나는 곳이 없는 발광 텍스처
                ex.save(os.path.join(out, "%s_t%02d%s.jpg" % (name, i, suf)), quality=88)
        # 같은 그림 묶음(알베도·노멀·발광 내용과 가장자리 방식이 같음)은 앞 파일 이름을 같이 쓴다 (게임이 한 번만 올린다)
        stem0 = fname.rsplit(".", 1)[0]
        sig = (clamp,) + tuple(hashlib.md5(open(os.path.join(out, x), "rb").read()).hexdigest() if os.path.exists(os.path.join(out, x)) else None
                               for x in (fname, stem0 + "_n.jpg", stem0 + "_e.jpg"))
        if sig in seen_tex:
            for x in (fname, stem0 + "_n.jpg", stem0 + "_e.jpg"):
                if os.path.exists(os.path.join(out, x)):
                    os.remove(os.path.join(out, x))
            fname = seen_tex[sig]
        else:
            seen_tex[sig] = fname
        names.append((fname, clamp))
    f = io.BytesIO()
    if True:
        f.write((b"CSM5" if compact else b"CSM3") + struct.pack("<I", len(names)))
        for fname, clamp in names:
            b = fname.encode("ascii")
            f.write(struct.pack("<II", int(clamp) | (2 if nearest else 0), len(b)) + b)
        if compact:
            # 작게: 위치 = 레벨 전체 격자(원점 + 칸 QSTEP)의 u16 정수 (부분끼리 같은 점은 같은 값이라 틈이 안 생긴다), 정점색 없음
            allp = np.array([v[:3] for d in subs.values() for v in d])
            org = allp.min(0) - 0.01
            step = max(QSTEP, float((allp.max(0) - org).max()) / 65000.0)
            f.write(struct.pack("<4f", *org, step))
        f.write(struct.pack("<I", len(subs)))
        if compact:
            vt = np.dtype([("p", "<u2", 4), ("n", "i1", 4), ("uv", "<u2", 2)])
        else:
            vt = np.dtype([("p", "<f4", 3), ("n", "i1", 4), ("c", "u1", 4), ("uv", "<f4", 2)])
        nv_total = 0
        for (ti, flags, *_), d in sorted(subs.items()):
            a = np.array(d, dtype=np.float64)
            q = np.zeros(len(a), vt)
            if compact:
                q["p"][:, :3] = np.clip(np.round((a[:, 0:3] - org) / step), 0, 65535)
            else:
                q["p"] = a[:, 0:3]
                q["c"][:, :3] = np.clip(np.round(a[:, 6:9] * 255), 0, 255)
                q["c"][:, 3] = 255
            q["n"][:, :3] = np.clip(np.round(a[:, 3:6] * 127), -127, 127)
            if compact:
                # UV: 부분마다 범위(최소, 크기)를 두고 u16 (uv = 최소 + 크기 * q / 65535, 게임은 scene_vertex.glsl 의 uvXform)
                uv = a[:, 9:11]
                uo = np.floor(uv.min(0))
                us = np.maximum(np.ceil(uv.max(0)) - uo, 1.0)
                q["uv"] = np.clip(np.round((uv - uo) / us * 65535), 0, 65535)
            else:
                q["uv"] = a[:, 9:11]
            uniq, idx = np.unique(q, return_inverse=True)          # 같은 정점은 한 번만 (인덱스로)
            nv_total += len(uniq)
            if compact:
                # CSM5: 정점을 종류별로 모아 (위치 u16x4 전부, 법선 i8x4 전부, UV u16x2 전부) → 압축이 잘 된다. 인덱스는 정점 65535 개 이하면 u16
                it = "<u2" if len(uniq) <= 65535 else "<u4"
                f.write(struct.pack("<iIII4f", ti, flags, len(uniq), len(idx), uo[0], uo[1], us[0], us[1]))
                f.write(np.ascontiguousarray(uniq["p"]).tobytes() + np.ascontiguousarray(uniq["n"]).tobytes() +
                        np.ascontiguousarray(uniq["uv"]).tobytes() + idx.astype(it).tobytes())
            else:
                f.write(struct.pack("<iIII", ti, flags, len(uniq), len(idx)) + uniq.tobytes() + idx.astype("<u4").tobytes())
    data = f.getvalue()
    if compact:
        data = pack_chunks(data)
    open(os.path.join(out, name + ".cmesh"), "wb").write(data)
    return len(subs), nv_total, len(names), len(decals)


def glass_names(src):
    """raw/<맵>/glass.txt (ow_glass_list.py: 유리 재질의 원본 알베도) → 내보낸 텍스처 파일 이름들 (textures/_sources.txt 로 바꿈)"""
    gp, sp = os.path.join(src, "glass.txt"), os.path.join(src, "textures", "_sources.txt")
    if not (os.path.exists(gp) and os.path.exists(sp)):
        return set()
    want = {l.strip() for l in open(gp) if l.strip()}
    return {q[0] for q in (l.split() for l in open(sp)) if len(q) == 2 and q[1] in want}


def pack_chunks(data, chunk=CHUNK_BYTES):
    """조각마다 따로 LZMS 압축 → 게임이 여러 스레드로 동시에 푼다 (통째로 풀면 킹스 로우 1.2 초).
    'CSMY', 원래 크기(u64), 조각 수(u32), 조각마다 (원래 크기 u32, 압축 크기 u32), 압축된 조각들"""
    parts = [data[i:i + chunk] for i in range(0, len(data), chunk)]
    comp = [lzms(p) for p in parts]
    head = b"CSMY" + struct.pack("<QI", len(data), len(parts)) + b"".join(struct.pack("<II", len(p), len(c)) for p, c in zip(parts, comp))
    return head + b"".join(comp)


def lzms(data):
    """Windows 압축 API (cabinet.dll, COMPRESS_ALGORITHM_LZMS = 5) 버퍼 모드"""
    cab = ctypes.WinDLL("cabinet.dll")
    h = ctypes.c_void_p()
    assert cab.CreateCompressor(5, None, ctypes.byref(h))
    n = ctypes.c_size_t()
    buf = ctypes.create_string_buffer(len(data) + 65536)
    ok = cab.Compress(h, data, ctypes.c_size_t(len(data)), buf, ctypes.c_size_t(len(buf)), ctypes.byref(n))
    cab.CloseCompressor(h)
    assert ok, "LZMS 압축 실패"
    return buf.raw[:n.value]


def piece_size_class(V, faces):
    """면마다 그 면이 속한 덩어리(위치를 함께 쓰는 면끼리 이은 것)의 크기 등급: 0 큼, 1 중간(지름 < MID_PIECE), 2 작음(< SMALL_PIECE)"""
    P = np.array([[c[0] for c in cs] for g, m, cs in faces])
    _, vid = np.unique(np.round(V, 3), axis=0, return_inverse=True)
    F = vid.reshape(-1)[P]
    lab = np.arange(vid.max() + 1)
    while True:
        m3 = lab[F].min(1)
        new = lab.copy()
        for k in range(3):
            np.minimum.at(new, F[:, k], m3)
        new = new[new]
        if np.array_equal(new, lab):
            break
        lab = new
    pos = np.zeros((len(lab), 3))
    pos[vid.reshape(-1)] = V
    lo = np.full((len(lab), 3), np.inf); hi = np.full((len(lab), 3), -np.inf)
    np.minimum.at(lo, lab, pos); np.maximum.at(hi, lab, pos)
    comp = lab[F[:, 0]]
    diag = np.linalg.norm(hi[comp] - lo[comp], axis=1)
    return np.where(diag < SMALL_PIECE, 2, np.where(diag < MID_PIECE, 1, 0))


def tri_cells_xz(a, b, c):
    """삼각형이 덮는 xz 칸 가운데와 그 점의 높이"""
    lo, hi = np.minimum(np.minimum(a, b), c), np.maximum(np.maximum(a, b), c)
    e1, e2 = b - a, c - a
    den = e1[0] * e2[2] - e2[0] * e1[2]
    if abs(den) < 1e-12:
        return
    for ix in range(int(math.floor(lo[0] / CELL)), int(math.floor(hi[0] / CELL)) + 1):
        px = (ix + 0.5) * CELL
        for iz in range(int(math.floor(lo[2] / CELL)), int(math.floor(hi[2] / CELL)) + 1):
            pz = (iz + 0.5) * CELL
            u = ((px - a[0]) * e2[2] - e2[0] * (pz - a[2])) / den
            v = (e1[0] * (pz - a[2]) - (px - a[0]) * e1[2]) / den
            if u >= -0.03 and v >= -0.03 and u + v <= 1.06:
                yield ix, iz, a[1] + u * e1[1] + v * e2[1]


def merge2d(cells):
    """{(ix, iz)} → 직사각형 [(ix, iz, w, d)]"""
    left = set(cells)
    out = []
    for (ix, iz) in sorted(cells):
        if (ix, iz) not in left:
            continue
        w = 1
        while (ix + w, iz) in left:
            w += 1
        d = 1
        while all((ix + k, iz + d) in left for k in range(w)):
            d += 1
        for a in range(w):
            for b in range(d):
                left.discard((ix + a, iz + b))
        out.append((ix, iz, w, d))
    return out


def bake_collision(out, name, V, faces, no_collide, trees, extra=(), compact=False):
    floors = defaultdict(set)      # 높이 칸 → {(ix, iz)}
    ceils = defaultdict(set)       # 천장(아래를 향한 면) 높이 칸 → {(ix, iz)}
    walls = {}                     # (ix, iy, iz) → [실제 최저 y, 최고 y] (벽 상자 위아래를 칸 격자가 아니라 실제 면 높이에 맞춘다)
    tree_pts = []
    for g, m, cs in faces:
        if trees and g.endswith(trees):
            tree_pts += [V[c[0]] for c in cs]
        if any(t in g or t in (m or "") for t in no_collide):
            continue
        a, b, c = (V[k[0]] for k in cs)
        n = np.cross(b - a, c - a)
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        ny = n[1] / ln
        if ny > WALKABLE:
            for ix, iz, h in tri_cells_xz(a, b, c):
                floors[int(round(h / HQ))].add((ix, iz))
        elif ny < -WALKABLE:
            for ix, iz, h in tri_cells_xz(a, b, c):
                ceils[int(round(h / HQ))].add((ix, iz))
        else:
            # 가파른 면: 칸 크기의 절반 간격으로 점을 찍어 정육면체 칸 표시
            la, lb = np.linalg.norm(b - a), np.linalg.norm(c - a)
            na, nb = max(1, int(la / (CELL * 0.5)) + 1), max(1, int(lb / (CELL * 0.5)) + 1)
            for i in range(na + 1):
                for j in range(nb + 1):
                    u, v = i / na, j / nb
                    if u + v > 1.0001:
                        break
                    p = a + (b - a) * u + (c - a) * v
                    k = (int(math.floor(p[0] / CELL)), int(math.floor(p[1] / CELL)), int(math.floor(p[2] / CELL)))
                    r = walls.get(k)
                    if r is None:
                        walls[k] = [p[1], p[1]]
                    else:
                        r[0] = min(r[0], p[1]); r[1] = max(r[1], p[1])
    boxes = list(extra)
    for hq, cells in floors.items():
        top = hq * HQ
        for ix, iz, w, d in merge2d(cells):
            boxes.append([(ix + w / 2) * CELL, top - FLOOR_T / 2, (iz + d / 2) * CELL, w * CELL, FLOOR_T, d * CELL])
    # 천장 판: 면 위로 CEIL_T 두께 (스윙으로 치고 올라가면 머리가 닿아 아래로 밀린다).
    # 얇은 판(다리·발판)처럼 바로 위가 바닥인 칸은 뺀다 (천장 판 윗면이 바닥보다 솟아 발이 뜨지 않게)
    floor_at = defaultdict(list)
    for hq, cells in floors.items():
        for cell in cells:
            floor_at[cell].append(hq * HQ)
    for hq, cells in ceils.items():
        bot = hq * HQ
        cells = {cl for cl in cells if not any(bot - 0.05 <= h <= bot + CEIL_T + 0.6 for h in floor_at.get(cl, ()))}
        for ix, iz, w, d in merge2d(cells):
            boxes.append([(ix + w / 2) * CELL, bot + CEIL_T / 2, (iz + d / 2) * CELL, w * CELL, CEIL_T, d * CELL])
    cols = defaultdict(list)
    for ix, iy, iz in walls:
        cols[(ix, iz)].append(iy)
    # 세로로 이은 칸 줄의 위아래는 실제 면 높이 (HQ 단위). 격자 칸 그대로면 낮은 챌판·문턱 위로 최대 한 칸 솟아
    # 오를 수 있는 높이(STEP_H)를 넘겨 계단·문턱을 못 올라간다
    spans = defaultdict(set)
    for (ix, iz), ys in cols.items():
        ys.sort()
        s = ys[0]
        for k in range(1, len(ys) + 1):
            if k == len(ys) or ys[k] != ys[k - 1] + 1:
                bot = walls[(ix, s, iz)][0]
                top = walls[(ix, ys[k - 1], iz)][1]
                spans[(int(math.floor(bot / HQ)), int(math.ceil(top / HQ)))].add((ix, iz))
                if k < len(ys):
                    s = ys[k]
    for (q0, q1), cells in spans.items():
        y0, y1 = q0 * HQ, max(q1 * HQ, q0 * HQ + 0.05)
        for ix, iz, w, d in merge2d(cells):
            boxes.append([(ix + w / 2) * CELL, (y0 + y1) / 2, (iz + d / 2) * CELL, w * CELL, y1 - y0, d * CELL])
    groups = defaultdict(list)     # 나무 줄기: 6m 칸으로 묶은 꼭짓점 무리마다 굵기 1m 기둥
    for p in tree_pts:
        groups[(int(p[0] // 6), int(p[2] // 6))].append(p)
    for pts in groups.values():
        pts = np.array(pts)
        c = pts.mean(0)
        y0, y1 = pts[:, 1].min(), pts[:, 1].max()
        boxes.append([c[0], (y0 + y1) / 2, c[2], 1.0, y1 - y0, 1.0])
    data = b"CCOL" + struct.pack("<I", len(boxes)) + np.array(boxes, "<f4").tobytes()
    if compact:     # 작은 형식 방은 충돌 상자도 조각 압축 ('CSMY')
        data = pack_chunks(data)
    open(os.path.join(out, name + "_col.bin"), "wb").write(data)
    return len(boxes)


def load_voxel(path, crop):
    """블록 맵 OBJ (면마다 4각형) → 합친 사각형 면 + 그대로 둘 면. 같은 블록·같은 밝기·같은 방향으로 맞닿은 1m 면을 합친다"""
    V, C, T, quads = [], [], [], []
    mat = None
    for line in open(path):
        c0 = line[0]
        if c0 == "v":
            if line[1] == " ":
                q = line.split()
                V.append((float(q[1]), float(q[2]), float(q[3])))
                C.append((float(q[4]), float(q[5]), float(q[6])) if len(q) >= 7 else (1.0, 1.0, 1.0))
            elif line[1] == "t":
                q = line.split()
                T.append((float(q[1]), float(q[2])))
        elif c0 == "u" and line.startswith("usemtl"):
            mat = line.split()[1]
        elif c0 == "f":
            toks = line.split()[1:]
            quads.append((mat, [int(t.split("/")[0]) - 1 for t in toks], [int(t.split("/")[1]) - 1 if "/" in t else -1 for t in toks]))
    V, C, T = np.array(V), np.array(C), np.array(T)
    lo, hi = np.array(crop[0]), np.array(crop[1])
    groups = defaultdict(set)       # (축, 방향, 평면, 재질, 밝기) → {(u, v)}
    raw = []
    for m, vi, ti in quads:
        P = V[vi]
        cen = P.mean(0)
        if not (np.all(cen >= lo) and np.all(cen <= hi)):
            continue
        ext = P.max(0) - P.min(0)
        a = int(np.argmin(ext))
        col = C[vi]
        unit = (len(vi) == 4 and ext[a] < 1e-6 and abs(ext[(a + 1) % 3] - 1) < 1e-6 and abs(ext[(a + 2) % 3] - 1) < 1e-6
                and np.all(np.abs(P[:, [(a + 1) % 3, (a + 2) % 3]] - np.round(P[:, [(a + 1) % 3, (a + 2) % 3]])) < 1e-6)
                and np.all(col == col[0]) and not m.endswith("_a"))     # 평면 높이는 소수여도 된다 (용암 면 14/16 등)
        if unit:
            n = np.cross(P[1] - P[0], P[2] - P[0])
            b, c = (a + 1) % 3, (a + 2) % 3
            groups[(a, 1 if n[a] > 0 else -1, round(float(P[0][a]) * 16) / 16, m, tuple(np.round(col[0], 3)))].add((int(round(P[:, b].min())), int(round(P[:, c].min()))))
        else:
            raw.append((m, vi, ti))
    return V, C, T, groups, raw


def voxel_faces(V, C, T, groups, raw):
    """합친 사각형과 그대로 둘 면을 bake_mesh 가 받는 삼각형 목록으로 (정점·UV 를 덧붙인다). 충돌 상자도 같이"""
    Vn, Cn, Tn = list(map(tuple, V)), list(map(tuple, C)), list(map(tuple, T))
    faces, boxes = [], []
    for (a, sg, plane, m, col), cells in groups.items():
        b, c = (a + 1) % 3, (a + 2) % 3
        for u0, v0, w, h in merge2d(cells):
            corners = []
            for du, dv in ((0, 0), (w, 0), (w, h), (0, h)):
                p = [0.0, 0.0, 0.0]
                p[a], p[b], p[c] = plane, u0 + du, v0 + dv
                corners.append(p)
            base, tbase = len(Vn), len(Tn)
            for p in corners:
                Vn.append(tuple(p))
                Cn.append(col)
                # 텍스처 좌표 = 월드 좌표 (1m 마다 한 장, 반복). 옆면은 위쪽이 그림 위쪽 (bake_mesh 가 v 를 1 - v 로 뒤집는다)
                if a == 1:
                    Tn.append((p[0], p[2]))
                elif a == 0:
                    Tn.append((p[2], p[1]))
                else:
                    Tn.append((p[0], p[1]))
            # 감기 방향: (b, c) 순서로 돈 사각형의 법선은 +a. 반대 방향 면이면 뒤집는다
            order = [0, 1, 2, 3] if sg > 0 else [0, 3, 2, 1]
            q = [(base + k, tbase + k, -1) for k in order]
            faces.append(("voxel", m, [q[0], q[1], q[2]]))
            faces.append(("voxel", m, [q[0], q[2], q[3]]))
            # 충돌: 윗면 = 두께 1m 바닥, 옆면 = 속(법선 반대쪽)으로 0.5m 벽. 아랫면(천장)은 없음
            lo = [0.0, 0.0, 0.0]
            hi = [0.0, 0.0, 0.0]
            lo[b], hi[b], lo[c], hi[c] = u0, u0 + w, v0, v0 + h
            if a == 1 and sg > 0:
                lo[a], hi[a] = plane - 1.0, plane
            elif a != 1:
                lo[a], hi[a] = (plane - 0.5, plane) if sg > 0 else (plane, plane + 0.5)
            else:
                continue
            boxes.append([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]])
    for m, vi, ti in raw:
        for k in range(1, len(vi) - 1):
            faces.append(("raw", m, [(vi[0], ti[0], -1), (vi[k], ti[k], -1), (vi[k + 1], ti[k + 1], -1)]))
    return np.array(Vn), np.array(Cn), np.array(Tn), faces, boxes


def voxel_solid_boxes(occ, shell=3.0):
    """블록 점유([y, z, x], 1 = 바위·용암)를 꽉 찬 충돌 상자로: 세로로 이은 기둥을 같은 (아래, 위) 끼리 가로로 합친다.
    겉면만 막으면 천장·돌출부 아래로 치고 올라가 바위 속으로 들어가므로, 속까지 채운다. 바깥은 두께 shell 의 벽으로 두른다"""
    H, D, W = occ.shape
    spans = defaultdict(set)
    for z in range(D):
        for x in range(W):
            col = occ[:, z, x]
            if not col.any():
                continue
            ys = np.flatnonzero(np.diff(np.concatenate(([0], col.astype(np.int8), [0]))))
            for y0, y1 in zip(ys[0::2], ys[1::2]):
                spans[(int(y0), int(y1))].add((x, z))
    boxes = []
    for (y0, y1), cells in spans.items():
        for ix, iz, w, d in merge2d(cells):
            boxes.append([ix + w / 2, (y0 + y1) / 2, iz + d / 2, w, y1 - y0, d])
    t = shell     # 영역 바깥 여섯 면
    boxes += [[-t / 2, H / 2, D / 2, t, H + 2 * t, D + 2 * t], [W + t / 2, H / 2, D / 2, t, H + 2 * t, D + 2 * t],
              [W / 2, H / 2, -t / 2, W, H + 2 * t, t], [W / 2, H / 2, D + t / 2, W, H + 2 * t, t],
              [W / 2, -t / 2, D / 2, W, t, D], [W / 2, H + t / 2, D / 2, W, t, D]]
    return boxes


ap = argparse.ArgumentParser()
ap.add_argument("--room", type=int, required=True, choices=sorted(PRESETS))
a = ap.parse_args()
out = os.path.join(ROOMS, "%02d" % a.room)
os.makedirs(out, exist_ok=True)
for old in os.listdir(out):     # 예전 결과 (텍스처 수가 바뀌었을 수 있음)
    # 굽기 텍스처는 <이름>_tNN.jpg|png 뿐 ("_t" 만 보면 lib_table_color.jpg 같은 모델 그림까지 지운다)
    if old.endswith((".cmesh", "_col.bin")) or re.search(r"_t\d+\.(png|jpg)$", old):
        os.remove(os.path.join(out, old))
for A in PRESETS[a.room]:
    CELL, HQ = A["cell"], A["hq"]
    path = os.path.join(out, "raw", A["obj"])
    extra = []
    if A.get("voxel"):
        V, C, T, groups, raw = load_voxel(path, A["crop"])
        V, C, T, faces, extra = voxel_faces(V, C, T, groups, raw)
        N = None
        mtl = load_obj_mtl(path)
        col_faces = [f for f in faces if f[0] == "raw"]     # 합친 면은 이미 상자로, 나머지(울타리·계단 등)만 칸으로
        occ_path = os.path.join(os.path.dirname(path), "occupancy.npy")
        if os.path.exists(occ_path):     # 블록 점유가 있으면 겉면 상자 대신 꽉 찬 상자 (mc_nether_export.py 가 만든다)
            extra = voxel_solid_boxes(np.load(occ_path).astype(bool))
    else:
        V, C, T, N, faces, mtl = load_obj(path)
        if "crop" in A:
            lo, hi = np.array(A["crop"][0]), np.array(A["crop"][1])
            cen = np.array([V[[c[0] for c in cs]].mean(0) for g, m, cs in faces])
            keep = np.all((cen >= lo) & (cen <= hi), axis=1)
            if A.get("invert_crop"):
                keep = ~keep
            faces = [f for f, k in zip(faces, keep) if k]
        if A.get("skip"):
            faces = [f for f in faces if not any(t in (f[0] or "") for t in A["skip"])]
        col_faces = faces
        if A.get("blockers"):
            # 원작의 보이지 않는 차단 벽 (ow_map_export.py --only-blockers): 그리지 않고 충돌에만 더한다 (안이 빈 건물·출발지 차단)
            Vb, _, _, _, fb, _ = load_obj(os.path.join(out, "raw", A["blockers"]))
            nb0 = len(V)
            V = np.vstack([V, Vb])
            C = np.vstack([C, np.ones((len(Vb), 3))])
            # 세로 면만: 원작 차단 벽에는 맵 위를 덮는 가로판(높이 제한)도 있는데, 그걸 넣으면 보이지 않는 지붕·바닥이 생긴다
            def steep(cs):
                n = np.cross(Vb[cs[1][0]] - Vb[cs[0][0]], Vb[cs[2][0]] - Vb[cs[0][0]])
                return abs(n[1]) <= WALKABLE * max(np.linalg.norm(n), 1e-12)
            col_faces = col_faces + [(g, m, [(c[0] + nb0, -1, -1) for c in cs]) for g, m, cs in fb if steep(cs)]
    doors = open_doors(V, faces) if A["doors"] else 0
    off = np.array(A["off"])
    V = V + off
    extra = [[b[0] + off[0], b[1] + off[1], b[2] + off[2], b[3], b[4], b[5]] for b in extra]
    parts, nv, nt, nd = bake_mesh(out, A["name"], os.path.dirname(path), V, C, T, N, faces, mtl, A["tex_max"],
                                  flat=A.get("voxel", False), decal=A.get("decals", True), nearest=A.get("nearest", False),
                                  compact=A.get("compact", False), chunk=A.get("chunk", 0.0), glass=glass_names(os.path.dirname(path)))
    if A.get("collide", True):
        nb = bake_collision(out, A["name"], V, col_faces, A["no_collide"], A["trees"], extra, compact=A.get("compact", False))
    else:
        nb = bake_collision(out, A["name"], V, [], (), None)
    used = np.array(sorted({c[0] for g, m, cs in faces for c in cs}))
    print("bake_level room %d %s: tris %d parts %d verts %d tex %d decals %d doors %d boxes %d bounds %s ~ %s" %
          (a.room, A["name"], len(faces), parts, nv, nt, nd, doors, nb, np.round(V[used].min(0), 1), np.round(V[used].max(0), 1)))
total = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out) if os.path.isfile(os.path.join(out, f)))
print("bake_level OK %.1f MB" % (total / 1e6))
