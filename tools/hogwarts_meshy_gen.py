"""10번 방 호그와트: Meshy 로 소품 생성 (text-to-3d smart topology 미리보기 → PBR 다듬기). tuk_meshy_gen.py 와 같은 방식.

실행: python tools/hogwarts_meshy_gen.py            (이미 있는 GLB 는 건너뛴다. 결과 raw/meshy/<이름>.glb + _thumb.png)
      python tools/hogwarts_meshy_gen.py --only a,b  (몇 개만)
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "10", "raw")
OUT = os.path.join(RAW, "meshy")
REFS = os.path.join(RAW, "refs")
ENV = {k: v for k, v in os.environ.items() if k != "MESHY_API_KEY"}
S = "realistic, game asset, single object, centered, clean background"
G = "gothic medieval castle great hall, " + S
# 이름: (글, 삼각형 수, 사진 이름 또는 None)
ITEMS = {
    "long_table": (f"very long dark oak feast table with thick carved legs and two long wooden benches on both sides, {G}", 1500, None),
    "staff_chair": (f"tall high-backed carved dark oak gothic throne chair with pointed arch back, {G}", 1200, None),
    "owl_lectern": (f"golden gilded lectern podium shaped like an owl with spread wings, {G}", 3000, None),
    "hourglass": (f"giant ornate gold-framed hourglass filled with gems instead of sand, four twisted gold columns, {G}", 2500, None),
    "candle": (f"single tall white wax pillar candle with wax drips and a small lit flame, {S}", 200, None),
    "fireplace": (f"large carved sandstone gothic fireplace with pointed arch opening, mantel shelf and iron log grate, {G}", 2500, None),
    "portrait": (f"ornate gilded gold baroque picture frame with an old oil painting portrait of a wizard, {S}", 800, None),
    "armor": (f"medieval knight suit of plate armour standing on a stone plinth holding a halberd, {G}", 3000, None),
    "pillar": (f"tall gothic sandstone cluster column with carved capital and base, {G}", 1200, None),
    "torch": (f"medieval wrought iron wall sconce torch bracket with burning torch, {S}", 600, None),
    "gear": (f"single large flat ornate antique brass clockwork gear wheel with many teeth and decorative spokes, thin disc, {S}", 1500, None),
    "pendulum": (f"giant antique bronze clock pendulum, long iron rod with a big round flat bronze disc engraved with a star and runes, {S}", 1500, None),
    "stair": (f"single flight of old stone castle staircase with carved stone balustrade railing on both sides, straight, {G}", 2500, None),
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
    n, (prompt, poly, ref) = item
    glb = os.path.join(OUT, n + ".glb")
    if os.path.exists(glb):
        return n, ["exists"]
    log = []
    if ref:
        e = meshy("image-to-3d", "create", "--image-url", os.path.join(REFS, ref + ".jpg"), "--model-type", "smart-topology",
                  "--target-polycount", str(poly), "--enable-pbr", "true", "--texture-resolution", "2k", "--target-formats", "glb", "--async")
        tid = sub_id(e)
        if not tid:
            return n, ["submit failed", str(e.get("error") or e.get("raw"))[:300]]
        t = task(meshy("image-to-3d", "wait", tid, "--timeout", "2400"))
        log.append("img %s %s" % (t.get("status"), t.get("consumed_credits")))
        res, rid = "image-to-3d", tid
    else:
        e = meshy("text-to-3d", "create", "--mode", "preview", "--prompt", prompt, "--model-type", "smart-topology", "--ai-model", "meshy-t2",
                  "--target-polycount", str(poly), "--target-formats", "glb", "--async")
        tid = sub_id(e)
        if not tid:
            return n, ["preview submit failed", str(e.get("error") or e.get("raw"))[:300]]
        t = task(meshy("text-to-3d", "wait", tid, "--timeout", "1800"))
        log.append("preview %s %s" % (t.get("status"), t.get("consumed_credits")))
        if t.get("status") != "SUCCEEDED":
            return n, log
        e = meshy("text-to-3d", "create", "--mode", "refine", "--preview-task-id", tid, "--enable-pbr", "true", "--target-formats", "glb", "--async")
        rid = sub_id(e)
        t = task(meshy("text-to-3d", "wait", rid, "--timeout", "2400"))
        log.append("refine %s %s" % (t.get("status"), t.get("consumed_credits")))
        res = "text-to-3d"
    if t.get("status") != "SUCCEEDED":
        return n, log
    d = meshy("download", "--resource", res, "--task-id", rid, "--asset", "model.glb", "--output", glb, "--workspace", ROOT)
    meshy("download", "--resource", res, "--task-id", rid, "--asset", "thumbnail.primary", "--output", os.path.join(OUT, n + "_thumb.png"), "--workspace", ROOT)
    log.append("glb %s" % d.get("ok"))
    return n, log


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    items = ITEMS
    if "--only" in sys.argv:
        keep = sys.argv[sys.argv.index("--only") + 1].split(",")
        items = {k: v for k, v in ITEMS.items() if k in keep}
    print("balance before", (meshy("balance").get("result") or {}).get("balance"), "items", len(items), flush=True)
    with ThreadPoolExecutor(8) as ex:
        for n, log in ex.map(run, items.items()):
            print(n, " | ".join(log), flush=True)
    print("balance after", (meshy("balance").get("result") or {}).get("balance"))
