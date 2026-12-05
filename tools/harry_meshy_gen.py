"""능력 10 해리 포터: Meshy 로 1인칭 모델 생성 (hogwarts_meshy_gen.py 와 같은 방식).
text-to-3d smart topology 미리보기. refine=True 인 것만 텍스처까지 다듬는다 (지팡이·수사슴은 코드 재질로 칠해서 미리보기만).

실행: python tools/harry_meshy_gen.py [--only a,b]   결과 Cube/Cube/assets/characters/harry/raw/<이름>.glb + _thumb.png
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "characters", "harry", "raw")
ENV = {k: v for k, v in os.environ.items() if k != "MESHY_API_KEY"}
S = "realistic, game asset, single object, centered, clean background"
# 이름: (글, 면 수, 텍스처 다듬기)
ITEMS = {
    "wand": ("a single slender straight wooden magic wand, Harry Potter holly wand, smooth tapered shaft with a carved ringed handle, " + S, 1500, False),
    "arm": ("a single human right forearm and hand wearing a loose black wizard school robe sleeve with a dark red inner lining at the wide cuff, "
            "the hand clenched in a fist as if gripping a stick, cut off at the elbow, isolated arm only, " + S, 8000, True),
    "stag": ("a majestic galloping stag deer with large branching antlers, mid stride, slim legs, " + S, 6000, False),
    "broom": ("a wizard racing broomstick, long straight polished dark mahogany wooden handle, bundle of neatly tied birch twigs at the tail "
              "bound with thin gold bands, " + S, 4000, True),
}


def meshy(*a):
    r = subprocess.run(["meshy", *a, "--format", "json", "--no-update-check"], capture_output=True, text=True, shell=True, encoding="utf-8", env=ENV)
    try:
        return json.loads(r.stdout)
    except Exception:
        return {"ok": False, "raw": r.stdout[-300:] + r.stderr[-300:]}


def task(e):
    res = e.get("result") or {}
    return res.get("task") or res


def sub_id(e):
    return ((e.get("result") or {}).get("submission") or {}).get("task_id")


def run(item):
    n, (prompt, poly, refine) = item
    glb = os.path.join(OUT, n + ".glb")
    if os.path.exists(glb):
        return n, ["exists"]
    log = []
    e = meshy("text-to-3d", "create", "--mode", "preview", "--prompt", prompt, "--model-type", "smart-topology", "--ai-model", "meshy-t2",
              "--target-polycount", str(poly), "--target-formats", "glb", "--async")
    rid = sub_id(e)
    if not rid:
        return n, ["preview submit failed", str(e.get("error") or e.get("raw"))[:300]]
    t = task(meshy("text-to-3d", "wait", rid, "--timeout", "1800"))
    log.append("preview %s %s %s" % (rid, t.get("status"), t.get("consumed_credits")))
    if t.get("status") == "SUCCEEDED" and refine:
        e = meshy("text-to-3d", "create", "--mode", "refine", "--preview-task-id", rid, "--enable-pbr", "true", "--target-formats", "glb", "--async")
        rid = sub_id(e)
        t = task(meshy("text-to-3d", "wait", rid, "--timeout", "2400"))
        log.append("refine %s %s %s" % (rid, t.get("status"), t.get("consumed_credits")))
    if t.get("status") != "SUCCEEDED":
        return n, log
    d = meshy("download", "--resource", "text-to-3d", "--task-id", rid, "--asset", "model.glb", "--output", glb, "--workspace", ROOT)
    meshy("download", "--resource", "text-to-3d", "--task-id", rid, "--asset", "thumbnail.primary", "--output", os.path.join(OUT, n + "_thumb.png"), "--workspace", ROOT)
    log.append("glb %s" % d.get("ok"))
    return n, log


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    items = ITEMS
    if "--only" in sys.argv:
        keep = sys.argv[sys.argv.index("--only") + 1].split(",")
        items = {k: v for k, v in ITEMS.items() if k in keep}
    print("balance before", (meshy("balance").get("result") or {}).get("balance"), "items", len(items), flush=True)
    with ThreadPoolExecutor(4) as ex:
        for n, log in ex.map(run, items.items()):
            print(n, " | ".join(log), flush=True)
    print("balance after", (meshy("balance").get("result") or {}).get("balance"))
