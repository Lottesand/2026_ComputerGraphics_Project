"""LoL 챔피언 스킨 .bin 의 파티클 정의(VfxSystemDefinitionData)를 이름 붙은 JSON 으로 푼다.

python -E tools/lol_vfx_dump.py <Champion> [스킨 번호] [출력.json]       결과 한 줄: [vfx] OK systems=N emitters=M
기본 출력: out/lol_<champ>/vfx/vfx_defs.json   (원본 WAD 는 Riot 설치 폴더, tools/lol_wad.py 로 읽는다)
필드 이름은 FNV-1a 해시라서 아래 NAMES 표에 있는 이름만 풀리고 나머지는 "#xxxxxxxx" 로 남는다.
방출기마다: 이름, 텍스처, 블렌드, 수명, 개수, 크기·회전·색(상수 또는 시간 곡선), UV 흐름, 메쉬.
"""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(__file__))
from lol_wad import Wad, xxh64
from lol_mapgeo import fnv1a

CH = r"C:\Riot Games\League of Legends\Game\DATA\FINAL\Champions"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAIN_ROOT = r"C:\Users\User\source\repos\2026_ComputerGraphics_Project"    # out/ 은 메인 체크아웃에만 있다 (LOL_OUT 로 바꿀 수 있음)

NAMES = """
VfxSystemDefinitionData VfxEmitterDefinitionData complexEmitterDefinitionData simpleEmitterDefinitionData
particleName particlePath emitterName texture particleColorTexture color birthColor birthScale0 scale0 birthScale1
scale1 birthScale2 scale2 birthRotation0 rotation0 birthRotation1 rotation1 birthRotationalVelocity0
rotationalVelocity0 birthVelocity velocity acceleration drag worldAcceleration lifetime particleLifetime
particleLinger rate isSingleParticle blendMode primitive mMesh mSimpleMeshName mMeshName mMeshSkeletonName
texDiv texAddressModeBase birthUvoffset birthUVOffset birthUvScrollRate birthUVScrollRate uvScrollRate
particleUVScrollRate emitterUvScrollRate uvMode timeBeforeFirstEmission bindWeight emitOffset birthTranslation
translationOverride isLocalOrientation isUniformScale flags disabled pass alphaRef colorLookUpScales
colorLookUpTypeX colorLookUpTypeY colorLookUpOffsets fresnel fresnelColor frameRate numFrames startFrame
isRandomStartFrame times values constantValue dynamics probabilityTables keyTimes keyValues singleValue
ValueFloat ValueVector2 ValueVector3 ValueColor ValueEmbed VfxAnimatedFloatVariableData
VfxAnimatedVector2fVariableData VfxAnimatedVector3fVariableData VfxAnimatedColorVariableData
VfxPrimitiveMesh VfxMeshDefinitionData VfxPrimitiveArbitraryQuad VfxPrimitiveBeam VfxPrimitiveCameraUnbound
VfxPrimitiveAttachedMesh VfxPrimitiveArbitraryTrail VfxPrimitiveCameraTrail VfxPrimitiveCameraSegmentBeam
VfxPrimitivePlanarProjection VfxTrailDefinitionData VfxBeamDefinitionData mTrail mBeam mCutoff mMode
mBirthTilingSize mSmoothingMode mMaxAddedPerFrame mSegments mLocalSpaceSourceOffset VfxSoftParticleDefinitionData
VfxColorDefinitionData VfxProbabilityTableData VfxEmissionSurfaceData VfxPaletteDefinitionData
isDirectionOriented isGroundLayer orientation particleIsLocalOrientation directionVelocityScale
directionVelocityMinScale scaleBirthScaleByBoundObjectSize isRotationEnabled isFollowingTerrain
colorRenderFlags depthBiasFactors alphaErosionDefinition erosionDriveCurve erosionFeatherIn erosionFeatherOut
erosionMapName erosionMapAddressMode textureMult texDivMult textureMultBlendMode birthUvRotateRate
uvRotation uvScale uvTransformCenter uvTransformsMult isTexturePixelated miscRenderFlags meshRenderFlags
importance useNavmeshMask soundOnCreateDefault soundPersistentDefault visibilityRadius particleSystemFlags
emitterLinger emitterPosition emitRotationAngles emitRotationAxes birthOrbitalVelocity orbitalVelocity
birthDrag birthAcceleration birthFrameRate falloffTexture reflectionDefinition VfxReflectionDefinitionData
distortionDefinition VfxDistortionDefinitionData distortion distortionMode normalMapTexture
stencilMode stencilRef stencilReferenceId unitLookAtMode useLookAtFromParent isUniformScaleOff
scaleOverride offsetLifeScalingSymmetryMode offsetLiftimeScaling lingerScale particleLingerType
uvParallaxScale texAddressModeMult hasPostRotateOrientation maximumRateByVelocity periodicEmission
startFrameMult numFramesMult frameRateMult audio keywordsExcluded keywordsIncluded keywordsRequired
childParticleSetDefinition VfxChildParticleSetDefinitionData childrenIdentifiers childrenProbability
VfxChildIdentifier effect effectKey effectName effectNameString particleSystemFlags1 transform
mPrimitive mEnabled mAlphaRef mDisableBackfaceCull directionalLightIntensity diffuseColor emissiveColor
modulationFactor colorLookUpScale rateByVelocityFunction scaleUpFromOrigin
""".split()
H = {fnv1a(n): n for n in NAMES}
FIX = {1: "?", 2: "b", 3: "B", 4: "h", 5: "H", 6: "i", 7: "I", 8: "q", 9: "Q", 10: "f", 11: "2f", 12: "3f",
       13: "4f", 14: "16f", 15: "4B", 17: "I", 18: "Q", 0x84: "I", 0x87: "B"}


class R:
    def __init__(self, d): self.d, self.p = d, 0
    def u(self, f):
        v = struct.unpack_from("<" + f, self.d, self.p); self.p += struct.calcsize("<" + f)
        return v if len(v) > 1 else v[0]


def name(h): return H.get(h, "#%08x" % h)


def val(r, t):
    if t == 16:
        n = r.u("H"); s = r.d[r.p:r.p + n].decode("utf-8", "replace"); r.p += n; return s
    if t in FIX:
        v = r.u(FIX[t])
        if t == 17 or t == 0x84: return name(v)
        if t == 18: return "file:%016x" % v
        if t == 15: return list(v)
        return [round(x, 5) for x in v] if isinstance(v, tuple) else (round(v, 5) if isinstance(v, float) else v)
    if t in (0x80, 0x81):
        et = r.u("B"); size = r.u("I"); end = r.p + size; cnt = r.u("I")
        out = [val(r, et) for _ in range(cnt)]; r.p = end; return out
    if t in (0x82, 0x83):
        cls = r.u("I")
        if cls == 0: return None
        size = r.u("I"); end = r.p + size; n = r.u("H"); o = {"~class": name(cls)}
        for _ in range(n):
            fh = r.u("I"); ft = r.u("B"); o[name(fh)] = val(r, ft)
        r.p = end; return o
    if t == 0x85:
        et = r.u("B"); c = r.u("B"); return val(r, et) if c else None
    if t == 0x86:
        kt, vt = r.u("BB"); size = r.u("I"); end = r.p + size; cnt = r.u("I")
        o = {}
        for _ in range(cnt):
            k = val(r, kt); o[str(k)] = val(r, vt)
        r.p = end; return o
    raise ValueError("bin type %#x" % t)


def read_bin(d):
    r = R(d)
    magic = d[:4]
    if magic == b"PTCH": r.p = 12
    assert d[r.p:r.p + 4] == b"PROP"; r.p += 4
    ver = r.u("I")
    if ver >= 2:
        for _ in range(r.u("I")): n = r.u("H"); r.p += n
    n = r.u("I"); types = [r.u("I") for _ in range(n)]; out = {}
    for t in types:
        size = r.u("I"); end = r.p + size; h = r.u("I"); nf = r.u("H"); o = {"~class": name(t)}
        for _ in range(nf):
            fh = r.u("I"); ft = r.u("B"); o[name(fh)] = val(r, ft)
        out["%08x" % h] = o; r.p = end
    return out


def scb_to_obj(d, path, name):
    """파티클 메쉬 .scb → OBJ (lol_champ_export.py 와 같은 축: LoL x, y, -z * 0.01, v 뒤집음)"""
    import lol_mapgeo as L
    r = L.R(d)
    assert r.raw(8) == b"r3d2Mesh", "scb"
    major, minor = r.u("HH"); r.raw(128)
    nv, nf, _ = r.u("III"); r.u("6f")
    vtype = r.u("I") if (major, minor) >= (3, 2) else 0
    pos = [r.u("3f") for _ in range(nv)]
    if vtype == 1: r.raw(4 * nv)
    r.u("3f")
    lines = ["o " + name] + ["v %.5f %.5f %.5f" % (p[0] * 0.01, p[1] * 0.01, -p[2] * 0.01) for p in pos]
    vt, faces = [], []
    for i in range(nf):
        a, b, c = r.u("III"); r.raw(64); u = r.u("3f"); v = r.u("3f")
        vt += [(u[0], 1 - v[0]), (u[1], 1 - v[1]), (u[2], 1 - v[2])]
        k = 3 * i
        faces.append("f %d/%d %d/%d %d/%d" % (a + 1, k + 1, c + 1, k + 3, b + 1, k + 2))
    open(path, "w").write("\n".join(lines + ["vt %.5f %.5f" % t for t in vt] + faces) + "\n")


def links(d):
    o = 8 if d[:4] == b"PROP" else 20
    if struct.unpack_from("<I", d, o - 4)[0] < 2: return []
    n = struct.unpack_from("<I", d, o)[0]; o += 4; out = []
    for _ in range(n):
        l = struct.unpack_from("<H", d, o)[0]; out.append(d[o + 2:o + 2 + l].decode()); o += 2 + l
    return out


def assets(o, acc):
    if isinstance(o, dict):
        for v in o.values(): assets(v, acc)
    elif isinstance(o, list):
        for v in o: assets(v, acc)
    elif isinstance(o, str) and o.lower().endswith((".tex", ".dds", ".scb")):
        acc.add(o)


def main():
    champ = sys.argv[1]; si = int(sys.argv[2]) if len(sys.argv) > 2 else 0
    out = os.path.join(os.environ.get("LOL_OUT", os.path.join(MAIN_ROOT, "out")), "lol_" + champ.lower())
    dst = sys.argv[3] if len(sys.argv) > 3 else os.path.join(out, "vfx", "vfx_defs.json")
    w = Wad(os.path.join(CH, champ + ".wad.client"))
    # 스킨 bin 과 거기 연결된 bin (여러 스킨이 함께 쓰는 Multi_Skins 묶음) 을 모두 읽고,
    # 스킨 bin 에 직접 있는 시스템 + 스킨의 ResourceResolver(효과 키 → 시스템) 가 가리키는 시스템만 남긴다
    skin_path = "data/characters/%s/skins/skin%d.bin" % (champ.lower(), si)
    todo, seen, entries = [skin_path], set(), {}
    own = read_bin(w.read(skin_path))
    while todo:
        path = todo.pop(0)
        if path.lower() in seen or not w.has(path): continue
        seen.add(path.lower()); d = w.read(path); todo += links(d)
        for k, e in read_bin(d).items(): entries.setdefault(k, e)
    want = {k for k, e in own.items() if e["~class"] == "VfxSystemDefinitionData"}
    for e in own.values():
        for m in e.values():
            if isinstance(m, dict) and all(isinstance(v, str) and v.startswith("#") for v in m.values() if v != m.get("~class")):
                want |= {v[1:] for v in m.values() if isinstance(v, str) and v.startswith("#") and v[1:] in entries}
    systems = {}
    for k in want:
        e = entries.get(k)
        if e and e["~class"] == "VfxSystemDefinitionData": systems.setdefault(e.get("particleName", k), e)
    ne = sum(len(s.get("complexEmitterDefinitionData") or []) + len(s.get("simpleEmitterDefinitionData") or []) for s in systems.values())
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    json.dump(systems, open(dst, "w"), indent=1, ensure_ascii=False)
    # 정의가 가리키는 텍스처·메쉬 중 아직 안 뽑은 것을 out/lol_<champ>/vfx/ 에 (lol_champ_export.py 와 같은 형식)
    acc = set(); assets(systems, acc); got = 0
    import lol_mapgeo as L
    for a in sorted(acc):
        base = os.path.splitext(os.path.basename(a))[0]
        sub, ext = ("meshes", ".obj") if a.lower().endswith(".scb") else ("textures", ".png")
        f = os.path.join(out, "vfx", sub, base + ext)
        if os.path.exists(f) or not w.has(a): continue
        try:
            if ext == ".obj": scb_to_obj(w.read(a), f, base)
            else: L.decode_tex(w.read(a)).save(f)
            got += 1
        except Exception as ex:
            print("  skip", base, ex)
    print("[vfx] OK bins=%d systems=%d emitters=%d new_assets=%d -> %s" % (len(seen), len(systems), ne, got, dst))


if __name__ == "__main__":
    main()
