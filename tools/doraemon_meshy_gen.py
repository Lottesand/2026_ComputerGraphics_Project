"""능력 5 도라에몽: Meshy 로 1인칭 손·도구 모델 생성 (치이카와·프로존과 같은 방식).
text-to-image (nano-banana-2) → image-to-3d (smart topology meshy-t2, meshy-n1 텍스처).

실행: python -E tools/doraemon_meshy_gen.py [--only a,b]
결과: Cube/Cube/assets/characters/doraemon/raw/<이름>_img/ (참고 그림), <이름>3d/model.glb (커밋 안 함)
굽기: python -E tools/bake_model.py <raw>/<이름>3d/model.glb --name <이름> --out Cube/Cube/assets/characters/doraemon --tex 512|1024
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "characters", "doraemon", "raw")
ENV = {k: v for k, v in os.environ.items() if k != "MESHY_API_KEY"}
S = ("Doraemon anime style, clean smooth toy-like cartoon shapes, flat bright cel colors, plain white background, "
     "whole object visible, centered, product shot, no characters, no text.")
# 이름: (그림 프롬프트, 삼각형 수)
ITEMS = {
    "arm": ("The right arm of Doraemon the robot cat, cut off at the shoulder, isolated: a short stubby smooth bright sky-blue "
            "cartoon arm ending in a perfectly round white ball hand with no fingers at all, like a white rubber ball, "
            "arm held straight out horizontally, side view. " + S, 6000),
    "cannon": ("Doraemon's Air Cannon gadget (Kuuki Hou): a single wide hollow cylinder tube worn over the forearm, "
               "smooth light grey metallic body with a slightly flared open muzzle ring at the front and a dark blue band "
               "near the back, round open back end to slide the arm in, side three-quarter view. " + S, 4000),
    "light": ("Doraemon's Big Light gadget: a cartoon flashlight with a large round flared lamp head and a glowing pale yellow "
              "glass lens, short cylindrical handle, pastel sky blue body with a white ring around the lens and a small red "
              "button, side three-quarter view. " + S, 3000),
    "door": ("Doraemon's Anywhere Door (Dokodemo Door): a single standalone plain flat bright pink wooden door in its pink "
             "door frame, standing upright on a thin pink base, a round golden yellow door knob on the right, simple rounded "
             "edges, closed, front three-quarter view. " + S, 3000),
    "copter": ("Doraemon's Bamboo Copter gadget (Takecopter): a tiny bright yellow two-bladed propeller on top of a short "
               "thin yellow stick, standing on a small round yellow suction cup base, simple toy, side view. " + S, 2000),
}


def meshy(*a):
    r = subprocess.run(["meshy", *a, "--format", "json", "--no-update-check"], capture_output=True, text=True,
                       shell=True, encoding="utf-8", env=ENV)
    try:
        return json.loads(r.stdout)
    except Exception:
        return {"ok": False, "raw": r.stdout[-300:] + r.stderr[-300:]}


def task_id(e):
    res = e.get("result") or {}
    return (res.get("task") or {}).get("id") or (res.get("submission") or {}).get("task_id")


def run(item):
    n, (prompt, poly) = item
    glb = os.path.join(OUT, n + "3d", "model.glb")
    if os.path.exists(glb):
        return n, ["exists"]
    e = meshy("text-to-image", "create", "--ai-model", "nano-banana-2", "--prompt", prompt, "--timeout", "900",
              "-o", os.path.join(OUT, n + "_img"))
    img = task_id(e)
    if not e.get("ok") or not img:
        return n, ["image failed", str(e.get("error") or e.get("raw"))[:300]]
    e = meshy("image-to-3d", "create", "--input-task-id", img, "--model-type", "smart-topology", "--ai-model", "meshy-t2",
              "--target-polycount", str(poly), "--texture-model", "meshy-n1", "--target-formats", "glb",
              "--timeout", "1800", "-o", os.path.join(OUT, n + "3d"))
    return n, ["image %s" % img, "3d %s ok=%s" % (task_id(e), e.get("ok")), str(e.get("error") or "")[:200]]


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    items = ITEMS
    if "--only" in sys.argv:
        keep = sys.argv[sys.argv.index("--only") + 1].split(",")
        items = {k: v for k, v in ITEMS.items() if k in keep}
    print("balance before", (meshy("balance").get("result") or {}).get("balance"), "items", len(items), flush=True)
    with ThreadPoolExecutor(5) as ex:
        for n, log in ex.map(run, items.items()):
            print(n, " | ".join(log), flush=True)
    print("balance after", (meshy("balance").get("result") or {}).get("balance"))
