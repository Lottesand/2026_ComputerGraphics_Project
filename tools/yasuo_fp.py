"""능력 6 야스오 1인칭 팔·검: 원작 skn/skl/anm 을 CPU 스키닝으로 굳혀 겐지와 같은 형식으로 쓴다 (yasuo_bake.py 가 부른다)

  python -E tools/yasuo_fp.py --fit [클립..]   클립마다 손 방향 보정(RC) 을 다시 찾는다 (값을 CLIPS 표에 옮겨 적는다)

원작 그대로 쓰는 것: 메쉬(오른팔·검), 뼈 가중치, 텍스처, 클립(아래 CLIPS)의 손·손가락·검 움직임(상체 기준 회전).
1인칭에 맞춰 바꾸는 것 (LoL 클립은 3인칭이라 팔이 화면 밖·뒤로 크게 돈다):
  - 카메라: 상체(Spine3) 에 붙은 눈 EYE, PITCH 만큼 내려다봄. 몸이 돌고 뛰는 것(루트 이동)은 빠진다.
  - 손 위치: 원작 손 궤적(상체 기준)을 HAND_FOLLOW 배로 줄여 화면 오른쪽 아래 ANCHOR 둘레에 놓고 화면 안으로 자른다.
  - 아래팔: 손에 원작 손목 각도 그대로 붙는다. 위팔: 팔꿈치에서 화면 밖 어깨 SHOULDER_CAM 쪽으로 (잘린 어깨 끝은 화면 밖).
  - RC: 클립마다 손목 둘레 고정 회전 하나 (날이 화면 안에 보이게, 작을수록 좋게 --fit 으로 찾음).
출력 (assets/characters/yasuo/, 형식은 bake_genji.py 와 같음):
  skin_arm.bin, skin_sword.bin   'CUBK', 정점 수, 인덱스 수, 정점(바인드 위치3 법선3 UV2, LoL 단위), 뼈 4×u16, 가중치 4×u8, 인덱스 u32
  yasuo_anim.bin                 'CUBA', 뼈 수, 클립 수, 클립마다 [이름16, fps, 프레임 수, 프레임×뼈×3×4 행 우선 f32]
                                 행렬 = 바인드 정점 → 1인칭 카메라 공간 (OpenGL: x 오른쪽, y 위, -z 앞, 미터).
                                 마지막 뼈 = 검 틀 (손잡이 원점, +Y = 날 끝, 검에 붙는 효과용. 바인드 역행렬 없음)
"""
import os, struct, sys
from pathlib import Path
import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from lol_anim import Skeleton, Animation, read_skn

RIG = Path(r"C:\Users\User\source\repos\2026_ComputerGraphics_Project\out\lol_yasuo\rig")
FPS = 30.0
# 게임 이름: (원작 anm 파일 해시, 쓰는 구간 시작·끝 초, 되풀이, 손 방향 보정 RC 도). 파일 이름은
# assets/characters/yasuo/skins/base/animations/yasuo_<원작 클립>.anm 의 WAD 경로 해시 (lol_wad.path_hash)
CLIPS = {
    "idle":    ("1a2e91c33dc85e21", 0.0, 4.0, True, (-24.5, 33.3, -44.1)),     # yasuo_idle1
    "attack1": ("e7981d9ae639c666", 0.0, 0.8, False, (15.6, -111.9, -102.2)),     # yasuo_attack1~4
    "attack2": ("9b7d384ecf7cb6e3", 0.0, 0.8, False, (14.1, -102.1, -22.8)),
    "attack3": ("a5f039cb35d6f796", 0.0, 0.8, False, (68.4, -25.9, -11.8)),
    "attack4": ("76b8eab2d2aaa5eb", 0.0, 0.8, False, (-5.3, 64.0, 66.6)),
    "q1":      ("094984a8ace32050", 0.0, 0.6, False, (-3.2, -4.6, 9.9)),      # yasuo_spell1a (원작 Q 1타 = 게임 E 찌르기)
    "q2":      ("5e59998e6d955c70", 0.0, 0.6, False, (10.8, -12.2, 7.5)),      # yasuo_spell1b
    "q3":      ("8ac970374e309fe6", 0.0, 0.7, False, (36.3, 13.6, 12.4)),      # yasuo_spell1c (회오리)
    "w":       ("Run_a0a8567f730d0bd9", 0.0, 0.7, False, (-21.0, -12.9, 28.5)),  # yasuo_spell2 (바람 장막)
    "e":       ("b552d9ec8bc6b19a", 0.0, 0.7, False, (-59.5, 98.8, 46.4)),   # yasuo_spell3 (돌진 = 게임 Shift)
    "r":       ("Spell4_485a89afd1b29bc2", 0.0, 1.37, False, (-104.0, -32.4, -32.8)),  # yasuo_spell4 (게임 Q)
}
ARM_KEYS = ("Shoulder", "Elbow", "Hand", "Thumb", "Index", "Middle", "Ring", "Pinky")
EYE = np.array([0.0, 40.0, 12.0])         # 상체(Spine3) 공간의 눈 (LoL 단위, 머리 관절 (0, 34, 3) 의 앞·위)
PITCH = np.radians(15.0)                  # 내려다보는 각
FOVY, ASPECT = 75.0, 16.0 / 9.0           # 화면 판정용 (게임 기본 시야)
ANCHOR_NDC, ANCHOR_DEPTH = np.array([0.48, -0.55]), 70.0   # 대기 자세 손목 자리 (화면 좌표, 눈에서 깊이)
HAND_FOLLOW = 0.35                        # 원작 손 궤적을 이만큼 줄여 따라간다
HAND_X, HAND_Y = (0.05, 0.72), (-0.88, -0.08)   # 손목이 머무는 화면 범위
SHOULDER_CAM = np.array([70.0, -90.0, -10.0])   # 위팔이 향하는 어깨 자리 (카메라 공간, 오른쪽 아래 뒤 = 화면 밖)

TV = np.tan(np.radians(FOVY / 2)); TH = TV * ASPECT


def cam(p):
    """상체 공간 → 카메라 (오른쪽, 위, 앞)"""
    r = p - EYE; c, s = np.cos(PITCH), np.sin(PITCH)
    return np.array([r[..., 0], r[..., 1] * c + r[..., 2] * s, r[..., 2] * c - r[..., 1] * s])


def uncam(q):
    c, s = np.cos(PITCH), np.sin(PITCH); x, y, z = q
    return EYE + np.array([x, y * c - z * s, y * s + z * c])


def ndc(p):
    q = cam(p); return np.array([q[0] / (q[2] * TH), q[1] / (q[2] * TV)]), q[2]


def rotv(r):
    a = np.linalg.norm(r)
    if a < 1e-9: return np.eye(3)
    k = r / a; K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def rot_between(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b
    if np.linalg.norm(v) < 1e-9: return np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K * (1 / (1 + c))


class Rig:
    def __init__(self):
        self.sk = Skeleton((RIG / "yasuo.skl").read_bytes())
        self.subs, self.idx, self.P, self.N, self.T, B, self.W = read_skn((RIG / "yasuo.skn").read_bytes())
        self.J = np.array(self.sk.influences)[B]
        ix = self.sk.index
        self.SH, self.EL, self.HA = ix["R_Shoulder"], ix["R_Elbow"], ix["R_Hand"]
        self.SPINE, self.SWORD, self.TIP = ix["Spine3"], ix["Sword"], ix["Cstm_Buffbone_Weapon_Tip"]
        desc = lambda root: [i for i in range(len(self.sk.names)) if self._under(i, root)]
        self.hand_sub = desc(self.HA)
        self.elb_sub = [j for j in desc(self.EL) if j not in self.hand_sub]
        self.sh_sub = [j for j in desc(self.SH) if j not in self.hand_sub and j not in self.elb_sub]
        G0 = self.sk.globals(self.sk.local)
        self.L1 = np.linalg.norm(G0[self.EL][:3, 3] - G0[self.SH][:3, 3])
        self.L2 = np.linalg.norm(G0[self.HA][:3, 3] - G0[self.EL][:3, 3])
        self.clips = {}
        self.href = None

    def _under(self, i, root):
        while i >= 0:
            if i == root: return True
            i = self.sk.parent[i]
        return False

    def clip(self, name):
        if name not in self.clips:
            h = CLIPS[name][0]
            self.clips[name] = Animation(next(RIG.glob("anim/*%s.anm" % h)).read_bytes())
        return self.clips[name]

    def torso_globals(self, name, t):
        G = self.sk.globals(self.clip(name).pose(self.sk, t))
        return np.einsum("ab,jbc->jac", np.linalg.inv(G[self.SPINE]), G)

    def hand_ref(self):
        if self.href is None:
            s, e = CLIPS["idle"][1:3]
            self.href = np.mean([self.torso_globals("idle", t)[self.HA][:3, 3] for t in np.linspace(s, e, 12)], 0)
        return self.href

    def fp(self, Gt, rc_deg):
        """상체 공간 관절 행렬 → 1인칭 자세 (손 방향 원작 + RC, 손 위치 줄임, 팔 IK)"""
        anchor = uncam(np.array([ANCHOR_NDC[0] * ANCHOR_DEPTH * TH, ANCHOR_NDC[1] * ANCHOR_DEPTH * TV, ANCHOR_DEPTH]))
        q = cam(anchor + HAND_FOLLOW * (Gt[self.HA][:3, 3] - self.hand_ref()))
        q[2] = max(q[2], 50.0)
        q[0] = np.clip(q[0], HAND_X[0] * q[2] * TH, HAND_X[1] * q[2] * TH)
        q[1] = np.clip(q[1], HAND_Y[0] * q[2] * TV, HAND_Y[1] * q[2] * TV)
        wrist = uncam(q)
        N = Gt.copy()
        CR = np.array([[1, 0, 0], [0, np.cos(PITCH), -np.sin(PITCH)], [0, np.sin(PITCH), np.cos(PITCH)]])  # 카메라 축 → 상체 축
        N[self.HA] = Gt[self.HA].copy()
        N[self.HA][:3, :3] = CR @ rotv(np.radians(rc_deg)) @ CR.T @ Gt[self.HA][:3, :3]
        N[self.HA][:3, 3] = wrist
        # 아래팔은 손에 원작 손목 각도 그대로 붙인다 (손목이 꺾여 보이지 않게). 위팔은 아래팔 연장선으로 곧게 (팔꿈치는 화면 밖)
        N[self.EL] = N[self.HA] @ np.linalg.inv(Gt[self.HA]) @ Gt[self.EL]
        elbow = N[self.EL][:3, 3]
        d_new = uncam(SHOULDER_CAM) - elbow; d_new /= np.linalg.norm(d_new)     # 위팔은 팔꿈치에서 화면 밖 어깨 쪽으로
        M = np.eye(4); M[:3, :3] = rot_between(Gt[self.EL][:3, 3] - Gt[self.SH][:3, 3], -d_new) @ Gt[self.SH][:3, :3]
        M[:3, 3] = elbow + d_new * self.L1
        N[self.SH] = M
        for sub, j in ((self.sh_sub, self.SH), (self.elb_sub, self.EL), (self.hand_sub, self.HA)):
            D = N[j] @ np.linalg.inv(Gt[j])
            for k in sub:
                if k != j: N[k] = D @ Gt[k]
        return N

    def parts(self):
        """오른팔(몸 재질에서 팔 뼈 가중치 ≥ 0.5) 과 검(무기 재질 + 몸 재질의 검 뼈) 삼각형"""
        names = self.sk.names
        arm = [i for i, n in enumerate(names) if n.startswith("R_") and any(k in n for k in ARM_KEYS)]
        sword = [i for i, n in enumerate(names) if n.startswith("Sword") and n not in ("Sword_Sheathed", "Sword_World")]
        w_arm = (self.W * np.isin(self.J, arm)).sum(1); w_sw = (self.W * np.isin(self.J, sword)).sum(1)
        sub = {s[0]: s for s in self.subs}
        tri = lambda s: self.idx[s[3]:s[3] + s[4]].reshape(-1, 3).astype(np.int64)
        body, weapon = tri(sub["Yasuo_Base_Mat"]), tri(sub["Yasuo_Base_Weapon_Mat"])
        t_arm = body[((w_arm >= 0.5) & (w_sw < 0.5))[body].all(1)]
        t_sw = np.vstack([weapon, body[(w_sw >= 0.5)[body].all(1)]])
        return {"arm": t_arm, "sword": t_sw}


def near_camera(p, depth):
    """화면 안(조금 넉넉히)에서 눈에 depth 보다 가까우면 그만큼 벌점"""
    q, z = ndc(p)
    return max(0.0, depth - z) / depth if (z <= 3 or np.abs(q).max() < 1.25) else 0.0


def score_clip(rig, name, rc, n=12):
    _, s, e, _, _ = CLIPS[name]; total = 0.0
    for t in np.linspace(s, e, n):
        N = rig.fp(rig.torso_globals(name, t), rc)
        hq, _ = ndc(N[rig.HA][:3, 3])
        pts = [ndc(N[rig.HA][:3, 3] + (N[rig.TIP][:3, 3] - N[rig.HA][:3, 3]) * f) for f in (0.3, 0.55)]
        for q, z in pts: total += max(0, np.abs(q).max() - 0.95) if z > 8 else 2.0
        q2, z2 = pts[-1]
        if z2 > 8: total += 0.6 * max(0, 0.45 - np.linalg.norm(q2 - hq)) + 0.3 * max(0, hq[1] + 0.1 - q2[1])
        tq, tz = ndc(N[rig.TIP][:3, 3])           # 날이 화면을 너무 가로지르지 않게 (손 → 날 끝 화면 길이)
        if tz > 8: total += 0.8 * max(0, np.linalg.norm(tq - hq) - 1.1)
        eq, ez = ndc(N[rig.EL][:3, 3])            # 팔꿈치는 화면 오른쪽·아래 밖
        if ez > 3: total += 2.0 * max(0, min(1.08 - eq[0], 1.08 + eq[1])) + 1.0 * max(0, eq[1] - hq[1] + 0.2)   # 팔은 아래에서 올라온다
        wr, el, tip = N[rig.HA][:3, 3], N[rig.EL][:3, 3], N[rig.TIP][:3, 3]
        total += 1.5 * sum(near_camera(wr + (tip - wr) * f, 40.0) for f in (0.15, 0.4, 0.7, 1.0))   # 날이 눈앞을 가리지 않게
        total += 1.5 * sum(near_camera(wr + (el - wr) * f, 24.0) for f in (0.3, 0.6, 0.9))         # 아래팔이 눈앞에 크게 오지 않게
        sh = N[rig.SH][:3, 3]
        total += 1.5 * sum(near_camera(el + (sh - el) * f, 24.0) for f in (0.3, 0.6, 1.0))         # 위팔도
    total = total / n + 0.08 * np.linalg.norm(np.radians(rc))
    if name != "idle":                          # 클립을 섞을 때 손이 크게 돌지 않게 대기 보정에 가깝게
        R = rotv(np.radians(rc)) @ rotv(np.radians(CLIPS["idle"][4])).T
        total += 0.25 * np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1))
    return total


def fit(rig, name, seed=0):
    rng = np.random.default_rng(seed)
    starts = [np.zeros(3), np.array(CLIPS[name][4], float)] + [rng.uniform(-150, 150, 3) for _ in range(12)]
    best = min(starts, key=lambda c: score_clip(rig, name, c, 5)); bs = score_clip(rig, name, best)
    for sigma in (60.0, 30.0, 14.0, 6.0, 2.5):
        for _ in range(110):
            c = best + rng.normal(0, sigma, 3)
            if np.linalg.norm(c) > 180: continue
            cs = score_clip(rig, name, c)
            if cs < bs: best, bs = c, cs
    return best, bs


def bake(out, scale):
    """scale = LoL 단위 → 미터 (skin_scale × 0.01)"""
    rig = Rig()
    parts = rig.parts()
    used = sorted(set(np.unique(rig.J[np.unique(np.vstack(list(parts.values())))][rig.W[np.unique(np.vstack(list(parts.values())))] > 0])))
    remap = {j: i for i, j in enumerate(used)}
    nb = len(used) + 1                                   # + 검 틀
    for name, tri in parts.items():
        vids = np.unique(tri); vmap = np.full(len(rig.P), -1); vmap[vids] = np.arange(len(vids))
        v = np.hstack([rig.P[vids], rig.N[vids], rig.T[vids].astype(np.float64)]).astype(np.float32)
        jo = np.array([[remap.get(int(j), 0) for j in row] for row in rig.J[vids]], np.uint16)
        w = rig.W[vids] * np.isin(rig.J[vids], used); w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
        wq = np.round(w * 255).astype(np.int32); wq[:, 0] += 255 - wq.sum(1); wq = wq.astype(np.uint8)
        i = vmap[tri][:, [0, 2, 1]].astype(np.uint32).ravel()      # 카메라 행렬이 z 를 뒤집어서 감는 방향도 뒤집는다
        (out / ("skin_%s.bin" % name)).write_bytes(b"CUBK" + struct.pack("<II", len(v), i.size) + v.tobytes() + jo.tobytes() + wq.tobytes() + i.tobytes())
    c, s = np.cos(PITCH), np.sin(PITCH)
    V = np.eye(4); V[:3, :3] = np.array([[1, 0, 0], [0, c, s], [0, -s, c]]); V[:3, 3] = -V[:3, :3] @ EYE   # 상체 → (오른쪽, 위, 앞)
    V = np.diag([scale, scale, -scale, 1.0]) @ V                                                        # → OpenGL 미터
    inv_bind = np.array(rig.sk.inv_bind)
    blob, frames_total = b"", 0
    for name, (_, start, end, _, rc) in CLIPS.items():
        n = max(2, int(round((end - start) * FPS)) + 1); frames_total += n
        data = np.zeros((n, nb, 3, 4), np.float32)
        for f in range(n):
            N = rig.fp(rig.torso_globals(name, start + f / FPS), rc)
            M = np.einsum("ab,jbc->jac", V, np.einsum("jab,jbc->jac", N[used], inv_bind[used]))
            data[f, :-1] = M[:, :3, :]
            o = V @ np.append(N[rig.SWORD][:3, 3], 1); tip = V @ np.append(N[rig.TIP][:3, 3], 1)
            y = tip[:3] - o[:3]; length = np.linalg.norm(y); y /= length
            z = (V[:3, :3] @ N[rig.SWORD][:3, 0]); z -= y * (z @ y); z /= np.linalg.norm(z); x = np.cross(y, z)
            F = np.eye(4); F[:3, 0], F[:3, 1], F[:3, 2], F[:3, 3] = x * length / 1.65, y * length / 1.65, z * length / 1.65, o[:3]
            data[f, -1] = F[:3, :]
        blob += name.encode().ljust(16, b"\0") + struct.pack("<fI", FPS, n) + data.tobytes()
    (out / "yasuo_anim.bin").write_bytes(b"CUBA" + struct.pack("<II", nb, len(CLIPS)) + blob)
    print("[yasuo] 1인칭: 팔 %d·검 %d 삼각형, 뼈 %d, 클립 %d (%d 프레임, %.0f fps)" % (
        len(parts["arm"]), len(parts["sword"]), nb, len(CLIPS), frames_total, FPS))
    return len(parts["arm"]) + len(parts["sword"])


if __name__ == "__main__" and "--fit" in sys.argv:
    rig = Rig()
    for name in [a for a in sys.argv[1:] if a != "--fit"] or list(CLIPS):
        r, s = fit(rig, name)
        print('    "%s": RC (%.1f, %.1f, %.1f)  score %.3f (지금 값 %.3f)' % (name, *r, s, score_clip(rig, name, np.array(CLIPS[name][4]))), flush=True)
