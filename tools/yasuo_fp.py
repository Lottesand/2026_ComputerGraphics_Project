"""능력 6 야스오 1인칭 팔·검: 원작 skn/skl 메쉬·뼈에 1인칭용으로 짠 동작을 입혀 겐지와 같은 형식으로 굽는다 (yasuo_bake.py 가 부른다)

  python -E tools/yasuo_fp.py --preview <폴더> [클립..]   클립마다 6 프레임을 그린 확인용 PNG (화면 비율, 1인칭 시점)

원작 그대로 쓰는 것: 메쉬(오른팔·검), 뼈 가중치, 텍스처, 손가락이 검을 쥔 자세(yasuo_idle1 첫 프레임).
1인칭용으로 새로 짠 것 (LoL 클립은 3인칭이라 1인칭에 옮기면 팔이 튀고 날이 화면을 가로막는다. 겐지처럼 1인칭 전용 동작을 쓴다):
  - KEYS: 클립마다 키 (시간 0~1, 손목 화면 x·y, 손목 깊이, 날 끝 화면 x·y). 날 끝 깊이는 검 길이로 정해지고
    화면 밖(|x|,|y| > 1)을 가리키면 날이 옆·위로 눕는다. 키 사이는 Catmull-Rom 3차 곡선 (휘두름이 키에서 멈추지 않음).
  - 손 방향: 날이 날 끝 쪽을 향하고, 아래팔이 FOREARM_AIM(화면 오른쪽 아래 뒤) 에 가장 가깝게 손목 둘레로 돈다.
  - 아래팔은 손에 원작 손목 각도 그대로 붙고, 위팔은 팔꿈치에서 화면 밖 어깨 SHOULDER_CAM 쪽으로 (잘린 어깨 끝은 화면 밖).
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
GRIP_ANM = "1a2e91c33dc85e21"             # yasuo_idle1: 손가락 쥔 자세만 가져온다
FPS = 30.0

# 손목 자리(화면 x, y, 깊이 LoL 단위)와 날 끝 화면 자리. 대기 = 화면 오른쪽 아래에서 날 끝을 앞쪽 오른편으로 (화면을 덜 가림)
IDLE = (0.55, -0.74, 55.0, 0.40, 0.05)
def K(u, w=None, t=None, d=None):
    """키: u (0~1), 손목 화면 (x, y), 날 끝 화면 (x, y), 손목 깊이. 빠지면 대기 값"""
    w = w or IDLE[:2]; t = t or IDLE[3:]; d = d if d is not None else IDLE[2]
    return (u, w[0], w[1], d, t[0], t[1])
# 게임 이름: (길이 초, 되풀이, 키들). 이름·순서는 ability_6.cpp 의 FP_NAMES 와 같아야 한다
CLIPS = {
    "idle":    (4.0, True, [K(0.0), K(0.5, (0.56, -0.72), (0.42, 0.09), 56), K(1.0, (0.545, -0.75), (0.39, 0.03))]),
    # 평타 4 연속: 오른쪽 위 → 왼쪽 아래 / 왼쪽 아래 → 오른쪽 위 / 오른쪽 → 왼쪽 가로 / 위 → 아래 내려베기
    "attack1": (0.8, False, [K(0.0), K(0.22, (0.66, -0.30), (1.4, 1.2)), K(0.42, (0.28, -0.60), (-1.5, -0.9), 62),
                             K(0.60, (0.30, -0.70), (-1.3, -1.4), 60), K(1.0)]),
    "attack2": (0.8, False, [K(0.0), K(0.22, (0.30, -0.72), (-1.3, -0.8)), K(0.42, (0.66, -0.36), (1.5, 1.0), 60),
                             K(0.60, (0.68, -0.42), (1.6, 1.3), 58), K(1.0)]),
    "attack3": (0.8, False, [K(0.0), K(0.22, (0.72, -0.48), (1.7, 0.15)), K(0.42, (0.24, -0.52), (-1.7, -0.1), 62),
                             K(0.60, (0.26, -0.58), (-1.8, -0.3), 60), K(1.0)]),
    "attack4": (0.8, False, [K(0.0), K(0.22, (0.48, -0.18), (0.35, 1.7)), K(0.42, (0.36, -0.72), (0.05, -1.5), 62),
                             K(0.60, (0.38, -0.76), (0.10, -1.6), 60), K(1.0)]),
    # 찌르기 (게임 E): 당겼다가 앞으로 깊게
    "q1":      (0.6, False, [K(0.0), K(0.22, (0.58, -0.66), (0.22, -0.02), 42), K(0.42, (0.40, -0.44), (0.03, 0.02), 92),
                             K(0.68, (0.41, -0.46), (0.04, 0.01), 88), K(1.0)]),
    "q2":      (0.6, False, [K(0.0), K(0.22, (0.60, -0.62), (0.25, 0.06), 42), K(0.42, (0.40, -0.40), (0.0, 0.06), 92),
                             K(0.68, (0.41, -0.42), (0.01, 0.05), 88), K(1.0)]),
    # 회오리 (E 3타): 왼쪽 아래에서 오른쪽 위로 크게 올려베기
    "q3":      (0.7, False, [K(0.0), K(0.20, (0.30, -0.78), (-1.5, -1.2)), K(0.45, (0.60, -0.12), (1.1, 1.7), 62),
                             K(0.65, (0.62, -0.18), (1.3, 1.6), 60), K(1.0)]),
    # 바람 장막 (우클릭): 왼쪽에서 오른쪽으로 펼치듯 가로로
    "w":       (0.7, False, [K(0.0), K(0.25, (0.22, -0.42), (-1.4, 0.55)), K(0.50, (0.66, -0.36), (1.6, 0.5), 60),
                             K(0.70, (0.66, -0.40), (1.6, 0.4), 58), K(1.0)]),
    # 돌진 (Shift): 날을 오른쪽 뒤로 눕혀 낮게 들고 달린다
    "e":       (0.7, False, [K(0.0), K(0.20, (0.62, -0.80), (1.8, -0.55), 50), K(0.70, (0.63, -0.82), (1.8, -0.6), 50), K(1.0)]),
    # 궁 (게임 Q): 머리 위로 들어 내려베기 → 가로 → 다시 내려베기
    "r":       (1.37, False, [K(0.0), K(0.14, (0.48, -0.05), (0.40, 1.8)), K(0.27, (0.32, -0.72), (-0.30, -1.5), 62),
                              K(0.42, (0.68, -0.30), (1.6, 0.6)), K(0.56, (0.24, -0.52), (-1.7, -0.3), 62),
                              K(0.72, (0.50, -0.12), (0.50, 1.7)), K(0.85, (0.34, -0.74), (0.00, -1.6), 62), K(1.0)]),
}
ARM_KEYS = ("Shoulder", "Elbow", "Hand", "Thumb", "Index", "Middle", "Ring", "Pinky")
EYE = np.array([0.0, 40.0, 12.0])         # 상체(Spine3) 공간의 눈 (LoL 단위, 머리 관절 (0, 34, 3) 의 앞·위)
PITCH = np.radians(15.0)                  # 내려다보는 각
FOVY, ASPECT = 75.0, 16.0 / 9.0           # 화면 비율 (게임 기본 시야)
FOREARM_AIM = np.array([0.55, -0.70, -0.45])    # 아래팔이 손목에서 뻗는 쪽 (카메라 공간: 오른쪽 아래 뒤)
SHOULDER_CAM = np.array([70.0, -90.0, -10.0])   # 위팔이 향하는 어깨 자리 (카메라 공간, 오른쪽 아래 뒤 = 화면 밖)

TV = np.tan(np.radians(FOVY / 2)); TH = TV * ASPECT
CR = np.array([[1, 0, 0], [0, np.cos(PITCH), -np.sin(PITCH)], [0, np.sin(PITCH), np.cos(PITCH)]])  # 카메라 축 → 상체 축


def cam(p):
    """상체 공간 → 카메라 (오른쪽, 위, 앞)"""
    r = p - EYE; c, s = np.cos(PITCH), np.sin(PITCH)
    return np.array([r[..., 0], r[..., 1] * c + r[..., 2] * s, r[..., 2] * c - r[..., 1] * s])


def uncam(q):
    c, s = np.cos(PITCH), np.sin(PITCH); x, y, z = q
    return EYE + np.array([x, y * c - z * s, y * s + z * c])


def rot_between(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b
    if np.linalg.norm(v) < 1e-9: return np.eye(3)
    K_ = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K_ + K_ @ K_ * (1 / (1 + c))


def frame(a, b):
    """a 를 첫 축으로, b 의 a 수직 성분을 둘째 축으로 하는 직교 틀 (열 벡터)"""
    a = a / np.linalg.norm(a); b = b - a * (a @ b); b /= np.linalg.norm(b)
    return np.stack([a, b, np.cross(a, b)], 1)


def sample_keys(keys, u):
    """키 (u, 값...) 를 Catmull-Rom 접선의 3차 Hermite 로 잇는다. 처음·끝 키는 접선 0 (대기에서 부드럽게 나가고 들어옴)"""
    us = np.array([k[0] for k in keys]); vs = np.array([k[1:] for k in keys], float)
    if u <= us[0]: return vs[0]
    if u >= us[-1]: return vs[-1]
    i = int(np.searchsorted(us, u, side="right")) - 1
    def tan(j):
        if j == 0 or j == len(us) - 1: return np.zeros_like(vs[0])
        return (vs[j + 1] - vs[j - 1]) / (us[j + 1] - us[j - 1])
    h = us[i + 1] - us[i]; s = (u - us[i]) / h
    h00, h10, h01, h11 = 2 * s**3 - 3 * s**2 + 1, s**3 - 2 * s**2 + s, -2 * s**3 + 3 * s**2, s**3 - s**2
    return h00 * vs[i] + h10 * h * tan(i) + h01 * vs[i + 1] + h11 * h * tan(i + 1)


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
        self.G0 = None

    def _under(self, i, root):
        while i >= 0:
            if i == root: return True
            i = self.sk.parent[i]
        return False

    def grip(self):
        """원작 yasuo_idle1 첫 프레임 (상체 공간): 손가락이 검을 쥔 모양과 손 → 날·팔꿈치 방향"""
        if self.G0 is None:
            G = self.sk.globals(Animation(next(RIG.glob("anim/*%s.anm" % GRIP_ANM)).read_bytes()).pose(self.sk, 0.0))
            self.G0 = np.einsum("ab,jbc->jac", np.linalg.inv(G[self.SPINE]), G)
            R, w = self.G0[self.HA][:3, :3], self.G0[self.HA][:3, 3]
            self.blade_len = np.linalg.norm(self.G0[self.TIP][:3, 3] - w)
            self.grip_frame = frame(R.T @ (self.G0[self.TIP][:3, 3] - w), R.T @ (self.G0[self.EL][:3, 3] - w))   # 손 축 기준
        return self.G0

    def pose(self, name, u):
        """클립 진행 u (0~1) 의 1인칭 관절 행렬 (상체 공간)"""
        Gt = self.grip()
        wx, wy, wz, tx, ty = sample_keys(CLIPS[name][2], u)
        w_cam = np.array([wx * wz * TH, wy * wz * TV, wz])
        a = np.array([tx * TH, ty * TV, 1.0])                 # 날 끝 = a·z, 손목에서 검 길이만큼 (앞쪽 근)
        A, B, C = a @ a, a @ w_cam, w_cam @ w_cam - self.blade_len ** 2
        z_tip = (B + np.sqrt(max(B * B - A * C, 0.0))) / A
        blade = CR @ (a * z_tip - w_cam)                      # 상체 축
        R = frame(blade, CR @ FOREARM_AIM) @ self.grip_frame.T    # 날 → 날 끝 쪽, 아래팔 → FOREARM_AIM 에 가깝게
        N = Gt.copy()
        N[self.HA] = np.eye(4); N[self.HA][:3, :3] = R; N[self.HA][:3, 3] = uncam(w_cam)
        # 아래팔은 손에 원작 손목 각도 그대로 붙인다 (손목이 꺾여 보이지 않게)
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
    for name, (length, _, _) in CLIPS.items():
        n = max(2, int(round(length * FPS)) + 1); frames_total += n
        data = np.zeros((n, nb, 3, 4), np.float32)
        for f in range(n):
            N = rig.pose(name, f / (n - 1))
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


def preview(outdir, names):
    """클립마다 6 프레임을 1인칭 화면(640×360)에 그린다: 팔 살색, 검 파랑, 화면 가운데 십자"""
    from PIL import Image, ImageDraw
    rig = Rig(); parts = rig.parts(); inv_bind = np.array(rig.sk.inv_bind)
    tri = np.vstack([parts["arm"], parts["sword"]]); col = [(205, 165, 135)] * len(parts["arm"]) + [(90, 115, 235)] * len(parts["sword"])
    L = np.array([0.3, 0.8, -0.5]); L /= np.linalg.norm(L)
    outdir.mkdir(parents=True, exist_ok=True)
    for name in names:
        sheet = Image.new("RGB", (960, 360), (40, 44, 52))
        for k, u in enumerate((0.0, 0.2, 0.35, 0.5, 0.7, 0.9)):
            M = np.einsum("jab,jbc->jac", rig.pose(name, u), inv_bind)
            V = np.zeros_like(rig.P)
            for i in range(4): V += rig.W[:, i:i + 1] * (np.einsum("nab,nb->na", M[rig.J[:, i]][:, :3, :3], rig.P) + M[rig.J[:, i]][:, :3, 3])
            r_ = V - EYE; c_, s_ = np.cos(PITCH), np.sin(PITCH)
            q = np.stack([r_[:, 0], r_[:, 1] * c_ + r_[:, 2] * s_, r_[:, 2] * c_ - r_[:, 1] * s_], 1); ok = q[:, 2] > 1
            sx = 320 * (1 + q[:, 0] / (np.maximum(q[:, 2], 1) * TH)); sy = 180 * (1 - q[:, 1] / (np.maximum(q[:, 2], 1) * TV))
            im = Image.new("RGB", (640, 360), (150, 160, 175)); d = ImageDraw.Draw(im)
            order = np.argsort(-q[tri, 2].mean(1))
            for t in order:
                if not ok[tri[t]].all(): continue
                p = q[tri[t]]; n = np.cross(p[1] - p[0], p[2] - p[0]); nl = np.linalg.norm(n)
                lit = 0.45 + 0.55 * abs(n @ L) / nl if nl > 0 else 0.5
                d.polygon([(sx[v], sy[v]) for v in tri[t]], fill=tuple(int(c * lit) for c in col[t]))
            d.line([(312, 180), (328, 180)], fill=(255, 255, 255)); d.line([(320, 172), (320, 188)], fill=(255, 255, 255))
            d.text((4, 4), "%s %.2f" % (name, u), fill=(0, 0, 0))
            im.thumbnail((320, 180)); sheet.paste(im, (320 * (k % 3), 180 * (k // 3)))
        sheet.save(outdir / ("fp_%s.png" % name))


if __name__ == "__main__" and "--preview" in sys.argv:
    i = sys.argv.index("--preview")
    preview(Path(sys.argv[i + 1]), sys.argv[i + 2:] or list(CLIPS))
