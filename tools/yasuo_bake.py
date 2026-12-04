"""능력 6 야스오 에셋 굽기: LoL 에서 뽑은 OBJ/PNG → 게임 파일 (Cube/Cube/assets/characters/yasuo/)

원본: out/lol_yasuo/ (tools/lol_champ_export.py, tools/weapon_from_obj.py, tools/lol_vfx_dump.py 결과. git 제외)
실행: python tools/lol_vfx_dump.py Yasuo      (원작 파티클 정의 → out/lol_yasuo/vfx/vfx_defs.json, 빠진 텍스처·메쉬도 뽑음)
      python tools/yasuo_bake.py [원본 폴더]  결과 한 줄: [yasuo] OK ...

  skin_arm.bin, skin_sword.bin, yasuo_anim.bin             1인칭 오른팔·검과 원작 클립 자세 (tools/yasuo_fp.py, 겐지와 같은 형식)
  yasuo_sword / yasuo_hand .mesh _color.jpg _orm.jpg ...   검·팔 텍스처 묶음 (메쉬는 삼각형 하나짜리 자리표시)
  vfx/yasuo_fx.txt                                          아래 SYSTEMS 의 원작 방출기 값 (ability_6.cpp 가 읽어 파티클로 돌린다)
  vfx/<이름>.mesh, vfx/<이름>.png                           그 방출기들이 쓰는 메쉬(CUBM)·텍스처 (원본 그대로)

고를 것은 SYSTEMS 표만 고친다 (게임 이름 → 원작 파티클 시스템). 표는 ABILITIES.md 능력 6 절에도 있다.
"""
import json, shutil, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from yasuo_fp import bake as bake_fp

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
    tris = bake_fp(OUT, json.loads((SRC / "summary.json").read_text())["model"]["skin_scale"] * 0.01)
    for name in ("yasuo_sword", "yasuo_hand"):       # 텍스처 묶음용 자리표시 (모양은 skin_*.bin, 겐지와 같음)
        v = np.zeros((3, 8), np.float32); v[1, 0] = v[2, 1] = 0.01
        (OUT / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", 3, 3) + v.tobytes() + np.arange(3, dtype=np.uint32).tobytes())
    Image.open(SRC / "textures" / "yasuo_0.png").convert("RGB").save(OUT / "yasuo_hand_color.jpg", quality=90)
    Image.new("RGB", (4, 4), (255, 200, 0)).save(OUT / "yasuo_hand_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "yasuo_hand_normal.png")
    color = Image.open(SRC / "weapon" / "yasuo_0.png").convert("RGB")
    if max(color.size) > 1024: color.thumbnail((1024, 1024))
    color.save(OUT / "yasuo_sword_color.jpg", quality=90)
    Image.new("RGB", (4, 4), (255, int(255 * SWORD_ROUGHNESS), int(255 * SWORD_METAL))).save(OUT / "yasuo_sword_orm.jpg", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(OUT / "yasuo_sword_normal.png")
    tris += export_fx(json.loads((SRC / "vfx" / "vfx_defs.json").read_text(encoding="utf-8")))
    size = sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file() and "raw" not in f.parts)
    print(f"[yasuo] OK arm+sword+fx {tris} tris, {size / 1024:.0f} KB -> {OUT}")


main()
