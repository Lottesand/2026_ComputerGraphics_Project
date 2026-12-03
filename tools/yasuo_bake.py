"""능력 6 야스오 에셋 굽기: LoL 에서 뽑은 OBJ/PNG → 게임 파일 (Cube/Cube/assets/characters/yasuo/)

원본: out/lol_yasuo/ (tools/lol_champ_export.py, tools/weapon_from_obj.py, tools/lol_vfx_dump.py 결과. git 제외)
실행: python tools/lol_vfx_dump.py Yasuo      (원작 파티클 정의 → out/lol_yasuo/vfx/vfx_defs.json, 빠진 텍스처·메쉬도 뽑음)
      python tools/yasuo_bake.py [원본 폴더]  결과 한 줄: [yasuo] OK ...

  yasuo_sword.mesh / _color.jpg / _orm.jpg / _normal.png   손에 든 검 (loadModel 형식, 손잡이 가운데 원점, 날 끝 +Y)
  yasuo_hand.mesh / ...                                     원작 몸에서 자른 오른손·아래팔·위팔 (검과 같은 공간, 손가락을 손잡이에 감고 팔꿈치를 거의 편다)
  vfx/yasuo_fx.txt                                          아래 SYSTEMS 의 원작 방출기 값 (ability_6.cpp 가 읽어 파티클로 돌린다)
  vfx/<이름>.mesh, vfx/<이름>.png                           그 방출기들이 쓰는 메쉬(CUBM)·텍스처 (원본 그대로)

고를 것은 SYSTEMS 표만 고친다 (게임 이름 → 원작 파티클 시스템). 표는 ABILITIES.md 능력 6 절에도 있다.
"""
import json, shutil, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"C:\Users\User\source\repos\2026_ComputerGraphics_Project\out\lol_yasuo")
OUT = ROOT / "Cube" / "Cube" / "assets" / "characters" / "yasuo"

SWORD_ROUGHNESS, SWORD_METAL = 0.32, 0.85
SYSTEMS = {     # 게임 안 이름: 원작 시스템 (out/lol_yasuo/vfx/vfx_defs.json 의 particleName)
    "slash1": "Yasuo_base_BA_trail_1", "slash2": "Yasuo_base_BA_trail_2",
    "slash3": "Yasuo_base_BA_trail_3", "slash4": "Yasuo_base_BA_trail_4",
    "slash_hit1": "Yasuo_base_BA_hit_tar_01", "slash_hit2": "Yasuo_base_BA_hit_tar_02",
    "slash_hit3": "Yasuo_base_BA_hit_tar_03", "slash_hit4": "Yasuo_base_BA_hit_tar_04",
    "thrust1": "Yasuo_Base_Q_WindStrike", "thrust2": "Yasuo_Base_Q_windstrike_02",
    "thrust_hit": "Yasuo_Base_Q_hit_tar", "q_ready": "Yasuo_Base_Q_wind_ready_buff",
    "tornado": "Yasuo_Base_Q_wind_mis", "tornado_hit": "Yasuo_Base_Q_wind_hit_tar",
    "wall": "Yasuo_Base_W_windwall5", "wall_cast": "Yasuo_Base_W_windwall_activate",
    "wall_block": "Yasuo_Base_W_windwall_big_impact",
    "dash": "Yasuo_Base_E_Dash", "dash_hit": "Yasuo_Base_E_dash_hit",
    "r_glow": "Yasuo_Base_R_SwordGlow", "r_dash": "Yasuo_Base_R_dash", "r_cast": "Yasuo_base_R_slash_cas",
    "r_hit": "Yasuo_Base_R_impact_tar", "r_tar": "Yasuo_Base_R_tar_imp_01", "r_land": "Yasuo_Base_R_land_tar",
}
FLOAT_PROPS = {"rate": 1, "particleLifetime": 1, "bindWeight": 1}
VEC_PROPS = {"birthScale0": 3, "scale0": 3, "birthRotation0": 3, "birthRotationalVelocity0": 3, "birthVelocity": 3,
             "birthDrag": 3, "worldAcceleration": 3, "color": 4, "birthColor": 4, "emitterPosition": 3,
             "birthUVScrollRate": 2, "birthUVOffset": 2}


def read_obj(path):
    P, T, N, faces = [], [], [], []
    for line in path.read_text().splitlines():
        s = line.split()
        if not s: continue
        if s[0] == "v": P.append(list(map(float, s[1:4])))
        elif s[0] == "vt": T.append(list(map(float, s[1:3])))
        elif s[0] == "vn": N.append(list(map(float, s[1:4])))
        elif s[0] == "f":
            c = [tuple(int(x) - 1 if x else -1 for x in (w.split("/") + ["", ""])[:3]) for w in s[1:]]
            faces += [(c[0], c[i], c[i + 1]) for i in range(1, len(c) - 1)]
    return np.array(P, np.float32), np.array(T, np.float32), np.array(N, np.float32), faces


def write_mesh(obj, dst, normals):
    P, T, N, faces = read_obj(obj)
    key, verts, idx = {}, [], []
    for tri in faces:
        for p, t, n in tri:
            k = (p, t, n)
            if k not in key:
                key[k] = len(verts)
                uv = T[t] if t >= 0 else (0.0, 1.0)
                nor = N[n] if (normals and n >= 0) else (0.0, 0.0, 0.0)
                verts.append([*P[p], *nor, uv[0], 1.0 - uv[1]])     # OBJ 의 v 를 되돌린다: 텍스처 첫 줄 = v 0 (model.cpp 와 같음)
            idx.append(key[k])
    v = np.array(verts, np.float32)
    if normals and not len(N):      # 법선이 없으면 면 법선을 모아서
        acc = np.zeros((len(v), 3), np.float32)
        tri = np.array(idx, np.int64).reshape(-1, 3)
        fn = np.cross(v[tri[:, 1], :3] - v[tri[:, 0], :3], v[tri[:, 2], :3] - v[tri[:, 0], :3])
        for c in range(3): np.add.at(acc, tri[:, c], fn)
        v[:, 3:6] = acc / np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-9)
    i = np.array(idx, np.uint32)
    dst.write_bytes(b"CUBM" + struct.pack("<II", len(v), i.size) + v.tobytes() + i.tobytes())
    return len(i) // 3


HAND_JOINTS = ("R_Shoulder", "R_Elbow", "R_Hand", "R_Buffbone_Glb_Hand_Loc", "R_Thumb1", "R_Thumb2", "R_Index1", "R_Index2",
               "R_Middle1", "R_Middle2", "R_Ring1", "R_Ring2", "R_Pinky1", "R_Pinky2")
FINGERS = ("Index", "Middle", "Ring", "Pinky")
CURL = (55.0, 60.0)          # 손가락 첫·둘째 마디를 손잡이에 감는 각도 (도)
THUMB_CURL = 25.0
WRIST_BEND = 35.0            # 아래팔을 손잡이 끝(폼멜) 쪽으로 꺾는 각도 (도). 1인칭에서 팔이 화면 아래로 빠지게
ELBOW_BEND = 15.0            # 위팔을 아래팔 연장선에서 이만큼만 꺾는다 (도). 팔 끝이 화면 밖 멀리 나가게
GRIP_IN, GRIP_DOWN = 3.0, 1.5   # 손잡이 중심: 손가락 뿌리에서 손바닥 쪽·손끝 쪽으로 (LoL 단위)


def read_skl(data):
    """-> 이름 목록, 바인드 자세 관절 위치 (LoL 공간), skn 뼈 번호 → 관절 번호"""
    _, nj, ninf, jo, _, io = struct.unpack_from("<HHIiii", data, 12)
    names, pos = [], []
    for i in range(nj):
        o = jo + i * 100
        nofs = struct.unpack_from("<i", data, o + 96)[0]
        names.append(data[o + 96 + nofs:].split(b"\0")[0].decode())
        t = np.array(struct.unpack_from("<3f", data, o + 56)); s = np.array(struct.unpack_from("<3f", data, o + 68))
        x, y, z, w = struct.unpack_from("<4f", data, o + 80)
        R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                      [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                      [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        M = np.eye(4); M[:3, :3] = R * s; M[:3, 3] = t     # 역 바인드
        pos.append(np.linalg.inv(M)[:3, 3])
    return names, np.array(pos), struct.unpack_from("<%dH" % ninf, data, io)


def read_skn_skin(data):
    """-> 하위 메쉬, 인덱스, 위치, 법선, UV, 뼈 번호(n,4), 가중치(n,4) (LoL 공간)"""
    major = struct.unpack_from("<H", data, 4)[0]
    o, subs = 8, []
    if major > 0:
        n = struct.unpack_from("<I", data, o)[0]; o += 4
        for _ in range(n):
            subs.append((data[o:o + 64].split(b"\0")[0].decode(),) + struct.unpack_from("<4I", data, o + 64)); o += 80
    if major == 4: o += 4
    ni, nv = struct.unpack_from("<II", data, o); o += 8
    vsize, vtype = (struct.unpack_from("<II", data, o) if major == 4 else (52, 0)); o += 48 if major == 4 else 0
    assert vtype == 0 and vsize == 52, (vtype, vsize)
    idx = np.frombuffer(data, np.uint16, ni, o); o += 2 * ni
    rec = np.frombuffer(data, np.dtype([("p", "<3f4"), ("b", "u1", 4), ("w", "<4f4"), ("n", "<3f4"), ("t", "<2f4")]), nv, o)
    return subs, idx, rec["p"].astype(np.float64), rec["n"].astype(np.float64), rec["t"], rec["b"], rec["w"]


def rotate_about(p, origin, axis, deg):
    a = np.radians(deg); k = axis / np.linalg.norm(axis); v = p - origin
    return origin + v * np.cos(a) + np.cross(k, v) * np.sin(a) + np.outer(v @ k, k) * (1 - np.cos(a))


def bake_hand():
    """원작 몸에서 오른손·아래팔을 잘라 손가락을 손잡이에 감고, 검과 같은 공간(손잡이 가운데 원점, 날 +Y)으로 놓는다"""
    names, J, inf = read_skl((SRC / "rig" / "yasuo.skl").read_bytes())
    subs, idx, P, N, T, B, W = read_skn_skin((SRC / "rig" / "yasuo.skn").read_bytes())
    sc = json.loads((SRC / "summary.json").read_text())["model"]["skin_scale"]
    flip = np.array([1.0, 1.0, -1.0])                # LoL → OBJ 축 (x, y, -z): 검 OBJ 와 같은 오른손 좌표에서 계산한다
    J, P, N = J * flip, P * flip, N * flip
    joint = np.array(inf)[B]                        # 정점마다 관절 번호 4개
    jn = {n: names.index(n) for n in HAND_JOINTS}
    keep = np.isin(joint, list(jn.values()))
    sel = (W * keep).sum(1) >= 0.5
    g = lambda n: J[jn[n]]
    grip_axis = g("R_Index1") - g("R_Pinky1"); grip_axis /= np.linalg.norm(grip_axis)   # 날이 검지 쪽으로 나간다
    finger = g("R_Middle1") - g("R_Hand"); finger -= grip_axis * (finger @ grip_axis); finger /= np.linalg.norm(finger)
    palm = np.cross(grip_axis, finger)
    if palm @ (g("R_Thumb2") - g("R_Hand")) < 0: palm = -palm       # 엄지가 있는 쪽이 손바닥
    knuckles = np.mean([g("R_%s1" % f) for f in FINGERS], 0)
    center = knuckles + palm * GRIP_IN + finger * GRIP_DOWN
    sign = 1.0 if np.cross(grip_axis, finger) @ palm > 0 else -1.0
    # 관절마다 강체 변환(점 → 점 함수)을 만들고 가중치로 섞는다 (선형 블렌드 스키닝)
    moves = {}
    for f in FINGERS:
        j1, j2 = g("R_%s1" % f), g("R_%s2" % f)
        r1 = lambda p, j1=j1: rotate_about(p, j1, grip_axis, sign * CURL[0])
        j2r = r1(j2[None])[0]
        moves[jn["R_%s1" % f]] = r1
        moves[jn["R_%s2" % f]] = lambda p, r1=r1, j2r=j2r: rotate_about(r1(p), j2r, grip_axis, sign * (CURL[0] + CURL[1]) - sign * CURL[0])
    moves[jn["R_Thumb1"]] = lambda p: rotate_about(p, g("R_Thumb1"), finger, -sign * THUMB_CURL)
    moves[jn["R_Thumb2"]] = moves[jn["R_Thumb1"]]
    wrist_axis = palm          # 손잡이 축과 아래팔 둘 다에 수직
    bend = lambda p: rotate_about(p, g("R_Hand"), wrist_axis, WRIST_BEND)
    elbow_dir = g("R_Elbow") - g("R_Hand")
    if (bend(g("R_Elbow")[None])[0] - g("R_Hand")) @ grip_axis > elbow_dir @ grip_axis:
        bend = lambda p: rotate_about(p, g("R_Hand"), wrist_axis, -WRIST_BEND)   # 폼멜(-축) 쪽으로
    moves[jn["R_Elbow"]] = bend
    # 위팔: 팔꿈치를 거의 펴서 아래팔 연장선 쪽으로 (잘린 어깨 끝이 1인칭 화면 밖 멀리 가게), 그다음 손목 꺾기를 같이 받는다
    u = g("R_Shoulder") - g("R_Elbow"); u /= np.linalg.norm(u)
    d = g("R_Elbow") - g("R_Hand"); d /= np.linalg.norm(d)
    ax = np.cross(u, d); ang = np.degrees(np.arccos(np.clip(u @ d, -1, 1))) - ELBOW_BEND
    straighten = lambda p: rotate_about(p, g("R_Elbow"), ax, ang)
    moves[jn["R_Shoulder"]] = lambda p: bend(straighten(p))
    posed, nposed = np.zeros_like(P), np.zeros_like(N)
    for k in range(4):
        w = W[:, k:k + 1]
        for jid in np.unique(joint[:, k]):
            m = joint[:, k] == jid
            f = moves.get(jid)
            posed[m] += w[m] * (f(P[m]) if f else P[m])
            nposed[m] += w[m] * ((f(P[m] + N[m]) - f(P[m])) if f else N[m])
    # 검 공간: Y = 손잡이 축(날 쪽), Z = 아래팔 방향(날 폭), X = Y x Z
    Z = g("R_Hand") - g("R_Elbow"); Z -= grip_axis * (Z @ grip_axis); Z /= np.linalg.norm(Z)
    X = np.cross(grip_axis, Z)
    Rm = np.stack([X, grip_axis, Z])
    out_p = ((posed - center) @ Rm.T) * sc * 0.01
    out_n = nposed @ Rm.T
    out_n /= np.maximum(np.linalg.norm(out_n, axis=1, keepdims=True), 1e-9)
    body = next(s for s in subs if s[0] == "Yasuo_Base_Mat")
    tri = idx[body[3]:body[3] + body[4]].reshape(-1, 3).astype(np.int64)
    tri = tri[sel[tri].all(1)][:, [0, 2, 1]]          # z 를 뒤집었으니 감는 방향도 뒤집는다 (lol_champ_export.py 와 같음)
    used = np.unique(tri); remap = np.full(len(P), -1); remap[used] = np.arange(len(used))
    v = np.hstack([out_p[used], out_n[used], T[used].astype(np.float64)]).astype(np.float32)   # skn UV 는 이미 첫 줄 = v 0
    # 잘린 아래팔 끝 막기: 한 삼각형에만 쓰인 모서리 중 팔꿈치 쪽 고리를 가운데 점으로 부채꼴
    edges = {}
    for t in remap[tri]:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            edges[(a, b)] = edges.get((a, b), 0) + 1
    open_e = [(a, b) for (a, b) in edges if (b, a) not in edges]
    far = [(a, b) for a, b in open_e if v[a, 2] < -0.4 and v[b, 2] < -0.4]
    if far:
        ring = np.unique(np.array(far))
        c = v[ring].mean(0); c[3:6] = 0; c[4] = 0
        axis = v[ring, :3].mean(0) - v[:, :3].mean(0); c[3:6] = axis / np.linalg.norm(axis)
        c[6:8] = v[ring[0], 6:8]
        ci = len(v); v = np.vstack([v, c[None].astype(np.float32)])
        tri_cap = np.array([(b, a, ci) for a, b in far], np.int64)
        i = np.concatenate([remap[tri].ravel(), tri_cap.ravel()]).astype(np.uint32)
    else:
        i = remap[tri].astype(np.uint32).ravel()
    (OUT / "yasuo_hand.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(v), i.size) + v.tobytes() + i.tobytes())
    Image.open(SRC / "textures" / "yasuo_0.png").convert("RGB").save(OUT / "yasuo_hand_color.jpg", quality=90)
    Image.new("RGB", (4, 4), (255, 200, 0)).save(OUT / "yasuo_hand_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "yasuo_hand_normal.png")
    lo, hi = out_p[used].min(0), out_p[used].max(0)
    print(f"[yasuo] hand {i.size // 3} tris (cap {len(far)}), bbox {lo.round(3)} .. {hi.round(3)} m")
    return i.size // 3


def value(v, dim):
    """ValueFloat/Vector/Color → (상수, 무작위 배율 하한, 상한, 시간 곡선 [(t, 값)])"""
    if v is None: return None
    if isinstance(v, (int, float)): v = {"constantValue": v}
    if isinstance(v, list): v = {"constantValue": v}
    c = v.get("constantValue", [1.0] * dim if dim > 1 else 1.0)
    c = list(c) if isinstance(c, list) else [c]
    c = (c + [1.0] * dim)[:dim]
    lo, hi = [1.0] * dim, [1.0] * dim
    dyn = v.get("dynamics") or {}
    for i, tab in enumerate((dyn.get("probabilityTables") or [])[:dim]):
        kv = tab.get("keyValues")
        if kv: lo[i], hi[i] = min(kv), max(kv)
    keys = []
    for t, val in zip(dyn.get("times") or [], dyn.get("values") or []):
        val = list(val) if isinstance(val, list) else [val]
        keys.append((t, (val + [1.0] * dim)[:dim]))
    return c, lo, hi, keys


def asset(path):
    return Path(path.replace("\\", "/")).stem if path else ""


def export_fx(defs):
    """SYSTEMS 의 방출기를 한 줄 한 값으로 적는다 (형식은 ability_6.cpp loadFxTable 주석)"""
    lines, tex, meshes, skipped = [], set(), set(), []
    for game, name in SYSTEMS.items():
        sysdef = defs[name]
        lines.append(f"system {game} {name}")
        for e in (sysdef.get("complexEmitterDefinitionData") or []) + (sysdef.get("simpleEmitterDefinitionData") or []):
            en = e.get("emitterName", "?")
            prim = e.get("primitive") or {}
            pc = prim.get("~class", "none")
            mesh = asset(((prim.get("mMesh") or {}).get("mSimpleMeshName")) or "")
            if e.get("disabled") or e.get("distortionDefinition") or not e.get("texture") or \
               pc not in ("none", "VfxPrimitiveMesh", "VfxPrimitiveArbitraryQuad") or (pc == "VfxPrimitiveMesh" and not mesh):
                skipped.append(f"{name}:{en}({'distortion' if e.get('distortionDefinition') else pc})"); continue
            if not (SRC / "vfx" / "textures" / f"{asset(e['texture'])}.png").exists():
                skipped.append(f"{name}:{en}(no texture)"); continue
            kind = {"none": "billboard", "VfxPrimitiveMesh": "mesh", "VfxPrimitiveArbitraryQuad": "quad"}[pc]
            lines.append(f"emitter {en}")
            lines.append(f"prim {kind} {mesh or '-'}")
            if mesh: meshes.add(mesh)
            for key, path in (("tex", e.get("texture")), ("ctex", e.get("particleColorTexture")),
                              ("mult", (e.get("textureMult") or {}).get("textureMult"))):
                if path and (SRC / "vfx" / "textures" / f"{asset(path)}.png").exists():
                    lines.append(f"{key} {asset(path)}"); tex.add(asset(path))
            shape = e.get("#3bf0b4ed") or {}
            props = dict(e, emitOffset=shape.get("emitOffset"))
            props["multScroll"] = (e.get("textureMult") or {}).get("#32356474")
            for prop, dim in list(FLOAT_PROPS.items()) + list(VEC_PROPS.items()) + [("emitOffset", 3), ("multScroll", 2)]:
                r = value(props.get(prop), dim)
                if r is None: continue
                c, lo, hi, keys = r
                nums = c + lo + hi + [len(keys)] + [x for t, v in keys for x in [t] + v]
                lines.append(f"v {prop} {dim} " + " ".join("%g" % x for x in nums))
            accel = [0.0, 0.0, 0.0]
            for f in ((e.get("#ae4f2c3a") or {}).get("#5d60e987") or []):
                a = value(f.get("acceleration"), 3)
                if a: accel = [x + y for x, y in zip(accel, a[0])]
            if any(accel): lines.append("fieldaccel " + " ".join("%g" % x for x in accel))
            life = e.get("lifetime")
            texdiv = e.get("texDiv") or [1, 1]
            lines.append("n life %g delay %g single %d blend %d pass %d uniform %d local %d texdivx %g texdivy %g frames %d "
                         "framerate %g startframe %d randframe %d ctypey %d" % (
                -1 if life is None else life, e.get("timeBeforeFirstEmission", 0), e.get("isSingleParticle", 0),
                e.get("blendMode", 0), e.get("pass", 0), e.get("isUniformScale", 0), e.get("isLocalOrientation", 1),
                texdiv[0], texdiv[1], e.get("numFrames", 0), e.get("frameRate", 0), e.get("startFrame", 0),
                e.get("isRandomStartFrame", 0), e.get("colorLookUpTypeY", 0)))
            lines.append("end")
    (OUT / "vfx" / "yasuo_fx.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    tris = 0
    for m in sorted(meshes):
        tris += write_mesh(SRC / "vfx" / "meshes" / f"{m}.obj", OUT / "vfx" / f"{m}.mesh", False)
    for t in sorted(tex):
        im = Image.open(SRC / "vfx" / "textures" / f"{t}.png")
        if max(im.size) > 512: im.thumbnail((512, 512))
        im.save(OUT / "vfx" / f"{t}.png", optimize=True)
    print(f"[yasuo] fx: {len(SYSTEMS)} systems, {sum(1 for l in lines if l.startswith('emitter'))} emitters, "
          f"{len(meshes)} meshes ({tris} tris), {len(tex)} textures; skipped {len(skipped)}: {', '.join(skipped)}")
    return tris


def main():
    shutil.rmtree(OUT / "vfx", ignore_errors=True)
    (OUT / "vfx").mkdir(parents=True, exist_ok=True)
    tris = write_mesh(SRC / "weapon" / "yasuo_sword.obj", OUT / "yasuo_sword.mesh", True)
    tris += bake_hand()
    color = Image.open(SRC / "weapon" / "yasuo_0.png").convert("RGB")
    if max(color.size) > 1024: color.thumbnail((1024, 1024))
    color.save(OUT / "yasuo_sword_color.jpg", quality=90)
    Image.new("RGB", (4, 4), (255, int(255 * SWORD_ROUGHNESS), int(255 * SWORD_METAL))).save(OUT / "yasuo_sword_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "yasuo_sword_normal.png")
    tris += export_fx(json.loads((SRC / "vfx" / "vfx_defs.json").read_text(encoding="utf-8")))
    size = sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file() and "raw" not in f.parts)
    print(f"[yasuo] OK sword+hand+fx {tris} tris, {size / 1024:.0f} KB -> {OUT}")


main()
