"""24번 방 한국공학대학교: Meshy GLB (raw/meshy, tools/tuk_meshy_gen.py) → 게임 모델 (assets/rooms/24/<이름>.mesh + 텍스처).
실제 크기: (가로 긴 쪽 m, 높이 m). bake_model.py 가 그 상자 안에 비율을 지켜 맞춘다 (가로 두 축은 긴 쪽 값으로 같이)

실행: python tools/tuk_bake_models.py
"""
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "24")
SRC = os.path.join(DIR, "raw", "meshy")
SIZES = {
    "tree_zelkova": (10, 12), "tree_ginkgo": (5, 12), "tree_pine": (7, 10), "shrub": (1.2, 1.0), "azalea": (3, 0.8),
    "car_sedan": (4.9, 1.45), "car_suv": (4.8, 1.75), "car_compact": (3.6, 1.5), "car_van": (5.1, 1.95), "bus": (11, 3.2), "truck": (5.1, 2.0),
    "lamp_campus": (1.6, 6.0), "gate_pillar": (4.0, 2.8), "bench": (1.8, 0.8), "bin": (1.2, 1.0), "bikerack": (3.0, 1.1), "bollard": (0.3, 0.9),
    "barrier": (4.0, 1.2), "busstop": (5.0, 2.7), "monument": (3.0, 2.0), "noticeboard": (2.0, 2.2), "flagpoles": (4.0, 10.0),
    "hoop": (3.0, 3.9), "futsal_goal": (3.0, 2.0), "fence": (4.0, 4.0), "bleachers": (12.0, 3.0), "climbwall": (6.0, 12.0),
    "hvac_big": (4.0, 2.0), "hvac_small": (3.0, 1.2), "vent": (1.5, 1.5), "solar": (6.0, 1.2), "canopy": (6.0, 4.0), "steps": (6.0, 1.0),
    "gym_hoop": (3.5, 3.9), "lib_table": (3.6, 0.75), "lib_chair": (0.65, 1.0), "lib_shelf": (3.0, 2.0), "sofa_red": (3.0, 1.1),
    "sofa_green": (1.6, 0.9), "bench_blue": (2.4, 0.45), "carrel": (1.1, 1.4), "chair_green": (0.6, 0.95), "dorm_bed": (2.0, 0.6),
    "dorm_desk": (1.2, 2.0), "wardrobe": (0.8, 2.1), "loft_bed": (2.0, 2.3), "desk_chair": (0.5, 0.9),
}
BIG = {"tree_zelkova", "tree_pine", "bus", "bleachers", "climbwall", "gate_pillar", "loft_bed", "sofa_red", "lib_shelf"}

if __name__ == "__main__":
    for n, (L, H) in SIZES.items():
        glb = os.path.join(SRC, n + ".glb")
        if not os.path.exists(glb):
            print("missing", n); continue
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bake_model.py"), glb, "--name", n, "--out", DIR,
                            "--size", str(L), str(H), str(L), "--ground", "--tex", "1024" if n in BIG else "512"], capture_output=True, text=True)
        print((r.stdout or r.stderr).strip().splitlines()[-1])
