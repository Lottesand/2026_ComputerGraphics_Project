"""능력 13 손오공: Meshy 로 만든 GLB → 1인칭 게임 파일

  python -E tools/wukong_bake.py     Cube/Cube/assets/characters/wukong/raw/{arm,staff}.glb → Cube/Cube/assets/characters/wukong/

소리: Cube/Cube/assets/sounds/wukong/raw/*.wav (Unity AI 생성) → assets/sounds/wukong/*.wav (모노 44.1kHz, 앞 무음 자르기, 정규화,
      tools/sound_convert.py 와 같은 처리. 1.5초에서 자른다)
raw/ 의 GLB 는 커밋하지 않는다 (ABILITIES.md 능력 13 절에 프롬프트·작업 ID).
  arm            오른팔. 팔꿈치 원점, 주먹 가운데가 (0, 0, -1). 코드는 팔꿈치→주먹 길이로 키우기만 하면 된다.
                 왼팔은 코드에서 X 를 뒤집어 그린다 (텍스처를 두 벌 두지 않으려고)
  staff_cap      여의봉 금테 한쪽: 끝이 z=0, 봉 안쪽으로 +Z, 지름 1
  staff_shaft    붉은 몸통: z 0~1, 지름 1 (길이 방향으로 늘여 쓴다)
  body           분신 전신: 발바닥 y=0, 키(깃털 끝까지) 1, 얼굴이 +Z
마지막 줄에 금테 길이(지름 배수)를 찍는다 → ability_13.cpp 의 CapLength
"""
import shutil, struct, subprocess, sys, wave
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Cube" / "Cube" / "assets" / "characters" / "wukong"
RAW, TMP = OUT / "raw", OUT / "raw" / "_bake"


def bake(glb, tex):
    subprocess.run([sys.executable, "-E", str(ROOT / "tools" / "bake_model.py"), str(RAW / glb), "--out", str(TMP),
                    "--tex", str(tex)], check=True)
    d = (TMP / (Path(glb).stem + ".mesh")).read_bytes()
    nv, ni = struct.unpack("<II", d[4:12])
    v = np.frombuffer(d, "<f4", nv * 8, 12).reshape(nv, 8).astype(np.float64)
    return v, np.frombuffer(d, "<u4", ni, 12 + nv * 32).reshape(-1, 3).astype(np.int64)


def write(name, src, v, t):
    keep = np.unique(t)
    remap = np.full(len(v), -1); remap[keep] = np.arange(len(keep))
    v, t = v[keep], remap[t]
    assert np.isfinite(v).all() and len(t)
    (OUT / f"{name}.mesh").write_bytes(b"CUBM" + struct.pack("<II", len(v), t.size) + v.astype("<f4").tobytes() +
                                       t.astype("<u4").tobytes())
    for suffix in ("_color.jpg", "_orm.jpg"):
        shutil.copy(TMP / f"{src}{suffix}", OUT / f"{name}{suffix}")
    # 노멀 맵은 512 면 충분하다 (1024 PNG 는 1.2 MB)
    Image.open(TMP / f"{src}_normal.png").resize((512, 512), Image.LANCZOS).save(OUT / f"{name}_normal.png", optimize=True)
    print(f"{name}: {len(v)} verts {len(t)} tris, z {v[:, 2].min():.3f}..{v[:, 2].max():.3f}")


def transform(v, M):
    v = v.copy()
    v[:, :3] = v[:, :3] @ M[:3, :3].T + M[:3, 3]
    n = v[:, 3:6] @ np.linalg.inv(M[:3, :3])        # 법선은 역전치
    v[:, 3:6] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return v


def rotation_to(a, b):
    """단위 벡터 a 를 b 로 돌리는 3x3"""
    c, axis = np.dot(a, b), np.cross(a, b)
    s = np.linalg.norm(axis)
    if s < 1e-9:
        return np.eye(3)
    k = axis / s
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + s * K + (1 - c) * K @ K


def arms():
    v, t = bake("arm.glb", 1024)
    p = v[:, :3]
    lo, hi = p[:, 2].min(), p[:, 2].max()
    # Meshy 팔은 +Z 끝이 주먹. 팔꿈치 = -Z 끝 단면 가운데, 주먹 = +Z 끝 13 % 가운데
    elbow = p[p[:, 2] < lo + 0.04 * (hi - lo)].mean(0)
    fist = p[p[:, 2] > hi - 0.13 * (hi - lo)].mean(0)
    length = np.linalg.norm(fist - elbow)
    M = np.eye(4)
    M[:3, :3] = rotation_to((fist - elbow) / length, np.array([0, 0, -1.0])) / length
    M[:3, 3] = -M[:3, :3] @ elbow
    r = transform(v, M)
    write("arm", "arm", r, t)


def staff():
    v, t = bake("staff.glb", 512)
    p = v[:, :3]
    diameter = (np.ptp(p[:, 1]) + np.ptp(p[:, 2])) / 2
    # 봉은 X 축. 지름 1, -X 끝을 z=0 으로, 봉이 +Z 로 가게
    M = np.eye(4)
    M[:3, :3] = np.array([[0, 0, -1.0], [0, 1, 0], [1, 0, 0]]) / diameter   # (x,y,z) → (-z, y, x)
    M[:3, 3] = -M[:3, :3] @ np.array([p[:, 0].min(), (p[:, 1].min() + p[:, 1].max()) / 2, (p[:, 2].min() + p[:, 2].max()) / 2])
    s = transform(v, M)
    z = s[:, 2]
    total = z.max()
    # 금테 경계: 색이 붉은 정점과 금색 정점의 경계 대신 길이 비율 (참조 그림에서 한쪽 금테가 약 21 %)
    cap = 0.215 * total
    cz = z[t].mean(1)
    near, far = cz < cap, cz > total - cap
    write("staff_cap", "staff", s, t[near])
    shaft = s.copy()
    shaft[:, 2] = (shaft[:, 2] - cap) / (total - 2 * cap)
    write("staff_shaft", "staff", shaft, t[~near & ~far])
    print(f"CapLength {cap:.3f}  (봉 전체 {total:.2f} 지름)")


def body():
    v, t = bake("body.glb", 1024)
    p = v[:, :3]
    M = np.eye(4) / np.ptp(p[:, 1]); M[3, 3] = 1
    M[:3, 3] = -M[:3, :3] @ np.array([(p[:, 0].min() + p[:, 0].max()) / 2, p[:, 1].min(), (p[:, 2].min() + p[:, 2].max()) / 2])
    write("body", "body", transform(v, M), t)


def sounds():
    sys.path.insert(0, str(ROOT / "tools"))
    from sound_convert import process, write_wav
    src = ROOT / "Cube" / "Cube" / "assets" / "sounds" / "wukong"
    for f in sorted((src / "raw").glob("*.wav")):
        if f.stem in ("swing", "hit", "slam", "land"):      # 이 넷은 wukong_sounds.py 가 마블 라이벌즈 소리로 굽는다
            continue
        with wave.open(str(f)) as w:
            ch, sr = w.getnchannels(), w.getframerate()
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float32).reshape(-1, ch).mean(1) / 32768
        x, rate = process(x, sr, {"max": 2.5} if f.stem == "death" else {})     # 사망 소리는 끝 반짝임까지 살린다
        write_wav(str(src / f.name), x, rate)
        print(f"sound {f.stem}: {len(x) / rate:.2f}s")


if __name__ == "__main__":
    TMP.mkdir(parents=True, exist_ok=True)
    arms()
    staff()
    if (RAW / "body.glb").exists():
        body()
    sounds()
    total = sum(f.stat().st_size for f in OUT.glob("*.*"))
    print(f"[wukong_bake] OK {total / 1e6:.2f} MB -> {OUT}")
