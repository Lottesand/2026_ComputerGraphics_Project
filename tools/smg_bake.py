"""능력 7 마리오: 슈퍼 마리오 갤럭시 원본 → 게임 파일 굽기

  python -E tools/smg_bake.py            out/smg/arc (tools/smg_extract.py arcs 결과) → Cube/Cube/assets/characters/mario/
  python -E tools/smg_bake.py --preview  확인용 그림 out/smg/preview_*.png (손 자세, 이펙트 텍스처)

원작 그대로 쓰는 것과 근거:
  손        MarioHandR/L.bdl 의 손 모양 8개 중 HANDS (0 주먹, 1 살짝 편 손, 4 쥔 손, 6 쫙 편 손). 바인드 자세의 손 관절(HandR0)에 붙여
  팔        Mario.bdl 몸(Body1_v)에서 아래팔(ArmR2/ArmL2 가 주 관절인 정점)만, 파이어 마리오 옷 텍스처 MarioBody.2 (흰 셔츠)
            팔·손은 같은 "1인칭 팔 공간"에 굽는다 (arm_frame: 팔꿈치 원점, 팔 -Z, 손바닥 아래)
  파이어볼   MarioFireBall.bdl + 재질 계산 (TEV: 색 = C0(roll.brk) × 램프 KoopaFireBall(uv + 노이즈 surface03 간접 오프셋), 노이즈 스크롤 roll.btk)
  스타      PowerUpInvincible.bdl (색 = C0(무지개 brk) + 2 × 반사광 HighLight × 조명)
  무적 손   InvincibleMarioHand 재질 (색 = C0(무지개 brk) × (1+텍스처) + 환경 반사 MutekiKankyo2, 조명 없음)
  버섯      Kinoko.bdl (슈퍼 버섯, KinokoRed)
  이펙트    ParticleData/Effect.arc 의 particles.jpc. 게임 동작 → 원작 이펙트는 autoeffectlist.bcsv 의 연결 (EFFECTS 표)
단위: 원작 1 = 1 cm → 0.01 m. 좌표축은 원작 그대로 (+Y 위)
"""
import os, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
from smg_lib import J3D, BRK, BTK, bcsv, jpa_resources, bti_decode, cstr, be16, be32

MAIN = Path(r"C:\Users\User\source\repos\2026_ComputerGraphics_Project")
ARC = MAIN / "out" / "smg" / "arc"
OUT = Path(__file__).resolve().parent.parent / "Cube" / "Cube" / "assets" / "characters" / "mario"
UNIT = 0.01

HANDS = {0: "fist", 1: "relax", 4: "grip", 6: "open"}
# 게임 이름 → [(원작 파티클 이름, 크기)]. 근거: autoeffectlist.bcsv (이름 옆 주석)
EFFECTS = {
    "fire_trail":   [("KameckBeamFire00", 0.7), ("KameckBeamFire01", 0.7), ("KameckBeamFire03", 0.7)],   # MarioFireBall Roll "Fire"
    "fire_break":   [("FireBallBreak00", 0.65), ("FireBallBreak01", 0.65), ("FireBallBreak02", 0.65)],    # MarioFireBall Break
    "hipdrop_land": [("HipDropSmoke00", 1.0), ("HipDropSmoke01", 1.0), ("HipDropSmoke02", 1.0)],          # Mario HipDropFlower 가 쓰는 엉덩이 찍기 연기
    "smoke_circle": [("SmokeCircle00", 1.0)],                                                              # Mario LandRubber / StageStartGroundSmoke
    "invincible":   [("InvincibleMario00", 1.0), ("InvincibleMario01", 1.0), ("InvincibleMario02", 1.0)], # Mario Invincible (Center)
    "star_glow":    [("PowerUpInvincibleGlow00", 1.0), ("PowerUpInvincibleGlow01", 1.0), ("PowerUpInvincibleGlow02", 1.0)],
    "morph":        [("MetamorphosisMarioStart%02d" % i, 1.0) for i in range(10)],                         # Mario Metamorphosis (Center)
}


def load(arc, name):
    return J3D((ARC / arc / arc.lower() / name).read_bytes())


def write_mesh(path, pos, nrm, uv, tris):
    pos = np.asarray(pos, np.float32); nrm = np.asarray(nrm, np.float32); uv = np.asarray(uv, np.float32)
    verts = np.hstack([pos, nrm, uv]).astype("<f4")
    idx = np.asarray(tris, "<u4").reshape(-1)
    assert len(idx) and idx.max() < len(verts) and np.isfinite(verts).all()
    path.write_bytes(b"CUBM" + struct.pack("<II", len(verts), idx.size) + verts.tobytes() + idx.tobytes())


def write_textures(base, color_rgba, orm=(255, 200, 0)):
    """loadModel 이 읽는 3장: _color.jpg (속은 PNG, 무손실), _orm.jpg, _normal.png"""
    img = Image.fromarray(np.ascontiguousarray(color_rgba[..., :3]))
    img.save(str(base) + "_color.jpg", format="PNG")
    Image.new("RGB", (4, 4), orm).save(str(base) + "_orm.jpg", format="JPEG", quality=95)
    Image.new("RGB", (4, 4), (128, 128, 255)).save(str(base) + "_normal.png")


def model_part(m, shape, world=None, frame=None, uv_v_flip=False):
    """도형 하나 → (위치 m, 법선, uv). frame: 이 4x4 의 역으로 옮긴다 (관절 공간)"""
    P = m.posed(world)[shape]
    pos, nrm = P["pos"], P["nrm"]
    if frame is not None:
        inv = np.linalg.inv(frame)
        pos = pos @ inv[:3, :3].T + inv[:3, 3]
        nrm = nrm @ inv[:3, :3].T
    return pos * UNIT, nrm, P["uv"], P["tris"], P["joint"]


def compact(pos, nrm, uv, tris):
    used = np.unique(tris)
    remap = -np.ones(len(pos), np.int64); remap[used] = np.arange(len(used))
    return pos[used], nrm[used], uv[used], remap[tris]


def arm_frame(W, names, side):
    """바인드(T 자세) 모델 공간 → 1인칭 팔 공간: 팔꿈치(Arm?2) 원점, 팔이 -Z(화면 안), 손바닥 아래(-Y), 엄지 안쪽. 미터"""
    yaw = -np.pi / 2 if side == "R" else np.pi / 2
    c, s = np.cos(yaw), np.sin(yaw)
    R = np.array([[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]])
    T = np.eye(4); T[:3, 3] = -W[names.index(f"Arm{side}2")][:3, 3]
    S = np.diag([UNIT, UNIT, UNIT, 1])
    return S @ R @ T


def apply(M, pos, nrm):
    return pos @ M[:3, :3].T + M[:3, 3], nrm @ M[:3, :3].T / np.linalg.norm(M[:3, 0])


def bake_arms_hands():
    """파이어 마리오 아래팔 + 손 자세 (HANDS). 모두 같은 팔 공간이라 코드는 한 행렬로 그린다. wrist 줄 = 손 관절 위치"""
    m = load("Mario", "mario.bdl")
    names = [j["name"] for j in m.joints]
    W = m.joint_world()
    body = next(i for i, sh in enumerate(m.shapes) if m.materials[m.shape_mat[i]]["name"] == "Body1_v")
    tex = m.texture([t["name"] for t in m.textures].index("MarioBody.2"))       # 파이어 마리오 (흰 셔츠)
    P = m.posed()[body]
    rig = []
    for side in ("R", "L"):
        F = arm_frame(W, names, side)
        # 윗팔(Arm?1)까지 넣는다: 바인드 자세에서 아래팔과 일직선이라 팔꿈치 뒤로 소매가 이어져, 팔을 앞으로 뻗어도 잘린 끝이 안 보인다
        keep = np.isin(P["joint"], [names.index(f"Arm{side}1"), names.index(f"Arm{side}2"), names.index(f"Hand{side}")])
        t = P["tris"][keep[P["tris"]].all(1)]
        pos, nrm = apply(F, P["pos"], P["nrm"])
        pos, nrm, uv, t = compact(pos, nrm, P["uv"], t)
        write_mesh(OUT / f"arm_{side.lower()}.mesh", pos, nrm, uv, t)
        write_textures(OUT / f"arm_{side.lower()}", tex, (255, 220, 0))
        HW = F @ W[names.index(f"Hand{side}0")]
        rig.append(f"wrist_{side.lower()} " + " ".join(f"{v:.5f}" for v in HW[:3, 3]))
        h = load(f"MarioHand{side}", f"mariohand{side.lower()}.bdl")
        htex = h.texture(h.materials[0]["tex"][0])
        for k, name in HANDS.items():
            Q = h.posed()[k]
            hp, hn = apply(HW, Q["pos"], Q["nrm"])     # HW 에 이미 cm → m (UNIT) 가 들어 있다 (전에 1/UNIT 를 또 곱해 손이 100 배였다)
            hp, hn, huv, ht = compact(hp, hn, Q["uv"], Q["tris"])
            write_mesh(OUT / f"hand_{side.lower()}_{name}.mesh", hp, hn, huv, ht)
            write_textures(OUT / f"hand_{side.lower()}_{name}", htex, (255, 160, 0))
        print("arm", side, len(t), "tris; z", pos[:, 2].min().round(3), pos[:, 2].max().round(3), "wrist", HW[:3, 3].round(3))
    return rig


def bake_props():
    lines = []
    # 버섯 (조명 받는 보통 모델)
    m = load("Kinoko", "kinoko.bdl")
    pos, nrm, uv, tris, _ = model_part(m, 0)
    write_mesh(OUT / "kinoko.mesh", pos, nrm, uv, tris)
    write_textures(OUT / "kinoko", m.texture(0), (255, 150, 0))
    # 파이어볼 (자기 셰이더: 램프 + 노이즈)
    m = load("MarioFireBall", "mariofireball.bdl")
    pos, nrm, uv, tris, _ = model_part(m, 0)
    write_mesh(OUT / "fireball.mesh", pos, nrm, uv, tris)
    names = [t["name"] for t in m.textures]
    Image.fromarray(m.texture(names.index("KoopaFireBall"))).save(OUT / "fx" / "fireball_ramp.png")
    Image.fromarray(m.texture(names.index("surface03"))).save(OUT / "fx" / "fireball_noise.png")
    # 스타 (자기 셰이더: 무지개 + 반사광)
    m = load("PowerUpInvincible", "powerupinvincible.bdl")
    pos, nrm, uv, tris, _ = model_part(m, 0)
    write_mesh(OUT / "star.mesh", pos, nrm, uv, tris)
    Image.fromarray(m.texture(0)).save(OUT / "fx" / "star_highlight.png")
    m = load("InvincibleMarioHandR", "invinciblemariohandr.bdl")
    Image.fromarray(m.texture([t["name"] for t in m.textures].index("MutekiKankyo2"))).save(OUT / "fx" / "muteki_env.png")
    return lines


def anim_lines():
    """색·스크롤 애니메이션 (원작 brk/btk 를 프레임마다 굽는다, 60fps)"""
    out = []
    def colors(path, mat=None):
        a = BRK(path.read_bytes())
        vals = []
        for t in range(a.length + 1):
            s = [x for x in a.sample(t) if mat is None or x[1] == mat][0]
            vals.append([min(max(v / 255.0, 0.0), 4.0) for v in s[3][:3]])
        return vals
    for name, path, mat in (("rainbow", ARC / "InvincibleMarioHandR/invinciblemariohandr/invinciblemariohandr.brk", "hand_Hand_v"),
                            ("star_rainbow", ARC / "PowerUpInvincible/powerupinvincible/powerupinvincible.brk", None),
                            ("fireball_color", ARC / "MarioFireBall/mariofireball/roll.brk", None)):
        v = colors(path, mat)
        out.append(f"anim {name} 60 {len(v)} " + " ".join(f"{c:.4f}" for rgb in v for c in rgb))
    b = BTK((ARC / "MarioFireBall/mariofireball/roll.btk").read_bytes())
    v0, v1 = b.sample(0)[0][4][1], b.sample(b.length)[0][4][1]
    out.append(f"fireball_scroll {(v1 - v0) / b.length * 60:.5f}")        # 노이즈 v 이동 (초당)
    # 간접 오프셋: 행렬 0.5·I × 2^-1, 8비트 값 -128 → 텍셀, 램프 16×64 로 나눠 uv. 기본 uv 이동 (0, 0.4) (texmtx0)
    out.append(f"fireball_ind {0.25 * 255 / 16:.4f} {0.25 * 255 / 64:.4f} 0.4")
    return out


def fx_lines():
    A = ARC / "Effect" / "effect"
    pn = {r[0]: r[1] for r in bcsv((A / "particlenames.bcsv").read_bytes())}
    data = (A / "particles.jpc").read_bytes()
    res, tex_names = jpa_resources(data)
    # 텍스처 표 (이름 → 위치)
    toff, tex_at = be32(data, 12), {}
    p = toff
    for i in range(be16(data, 10)):
        tex_at[cstr(data, p + 0x0C)] = p + 0x20
        p += be32(data, p + 4)
    used, lines = set(), []
    fmt = lambda v: f"{v:.4g}"
    for game, parts in EFFECTS.items():
        for pname, scale in parts:
            r = res[pn[pname]]
            bem, bsp, esp = r["bem"], r["bsp"], r.get("esp")
            texs = [tex_names[t] for t in r["tdb"]]
            frames = bsp["tex_anim"] or [bsp["tex"]]
            names = [texs[i] for i in frames if i < len(texs)]
            etx = r.get("etx")
            tex2 = texs[etx["second"]] if etx and 0 <= etx["second"] < len(texs) else ""
            used.update(names + ([tex2] if tex2 else []))
            kv = dict(scale=scale, tex=",".join(names), tex2=tex2, texrnd=int(bsp["tex_random"]), life=bem["life"],
                      liferndm=bem["life_rndm"], rate=bem["rate"], raterndm=bem["rate_rndm"], step=bem["rate_step"],
                      maxf=bem["max_frame"], startf=bem["start_frame"], volume=bem["volume"], volsize=bem["vol_size"],
                      minrad=bem["min_rad"], sweep=bem["sweep"], scl=",".join(map(fmt, bem["scl"])),
                      trs=",".join(map(fmt, bem["trs"])), dir=",".join(map(fmt, bem["dir"])),
                      omni=bem["vel_omni"], axis=bem["vel_axis"], rndm=bem["vel_rndm"], spread=bem["spread"],
                      ratio=bem["vel_ratio"], air=bem["air"], shape=bsp["shape"],
                      add=int(((bsp["blend"] >> 6) & 0xF) == 1), cin=bsp["color_in"],
                      size=",".join(map(fmt, bsp["size"])), cmax=bsp["color_max"], cloop=int(bool(bsp["color_flags"] & 0x40)),
                      prm=",".join(map(str, bsp["prm"])), env=",".join(map(str, bsp["env"])),
                      prmanim=";".join(f"{t}:{','.join(map(str, c))}" for t, c in bsp["prm_anim"]),
                      envanim=";".join(f"{t}:{','.join(map(str, c))}" for t, c in bsp["env_anim"]))
            if esp:
                kv.update(sc=int(esp["scale"]), scin=esp["scale_in_t"], scout=esp["scale_out_t"], scinx=esp["scale_in_x"],
                          scoutx=esp["scale_out_x"], al=int(esp["alpha"]), alin=esp["alpha_in_t"], alout=esp["alpha_out_t"],
                          alinv=esp["alpha_in"], albase=esp["alpha_base"], aloutv=esp["alpha_out"],
                          rot=int(esp["rotate"]), rotang=esp["rot_angle"], rotrnd=esp["rot_angle_rnd"],
                          rotspd=esp["rot_speed"], rotspdrnd=esp["rot_speed_rnd"])
            for i, f in enumerate(r["fld"][:3]):
                kv[f"fld{i}"] = f"{f['type']},{fmt(f['dis'][0])},{fmt(f['dis'][1])},{fmt(f['dis'][2])},{fmt(f['p1'])}"
            body = " ".join(f"{k}={fmt(v) if isinstance(v, float) else v}" for k, v in kv.items() if v != "")
            lines.append(f"emitter {game} {pname} {body}")
    for n in sorted(used):
        img, _ = bti_decode(data, tex_at[n])
        Image.fromarray(img).save(OUT / "fx" / f"{n}.png")
    print("fx", len(lines), "emitters,", len(used), "textures")
    return lines


def preview():
    from PIL import ImageDraw
    fx = sorted((OUT / "fx").glob("*.png"))
    S, cols = 96, 8
    sheet = Image.new("RGB", (cols * S, ((len(fx) + cols - 1) // cols) * (S + 12)), (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    for i, f in enumerate(fx):
        im = Image.open(f).convert("RGBA"); im.thumbnail((S, S))
        bg = Image.new("RGBA", im.size, (0, 0, 0, 255)); bg.alpha_composite(im)
        x, y = (i % cols) * S, (i // cols) * (S + 12)
        sheet.paste(bg.convert("RGB"), (x, y + 12)); d.text((x + 1, y), f.stem[:16], fill=(255, 255, 0))
    sheet.save(MAIN / "out" / "smg" / "preview_fx.png")
    print("preview", MAIN / "out" / "smg" / "preview_fx.png")


if __name__ == "__main__":
    (OUT / "fx").mkdir(parents=True, exist_ok=True)
    if "--preview" in sys.argv:
        preview(); sys.exit(0)
    rig = bake_arms_hands()
    bake_props()
    lines = ["# tools/smg_bake.py 가 만든다. 손으로 고치지 말 것"] + rig + anim_lines() + fx_lines()
    (OUT / "mario_fx.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    total = sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file())
    print(f"[smg_bake] OK {sum(1 for _ in OUT.rglob('*'))} files {total / 1e6:.2f} MB -> {OUT}")
