"""23번 방 롯데월드 실내: 탈것·조형물 15종을 Meshy 로 생성 (로우폴리 smart topology + PBR GLB).

실행: python Cube/Cube/assets/rooms/23/meshy_gen.py            (이미 있는 GLB 는 건너뛴다. 결과 raw/meshy/<이름>.glb + _thumb.png)
      python Cube/Cube/assets/rooms/23/meshy_gen.py --only a,b  (몇 개만)
글 → 3D: text-to-3d 미리보기(meshy-t2, 목표 삼각형 수) → 다듬기(PBR). 굽기는 bake.sh
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), *[".."] * 5))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "23", "raw")
OUT = os.path.join(RAW, "meshy")
REFS = os.path.join(RAW, "ref")
ENV = {k: v for k, v in os.environ.items() if k != "MESHY_API_KEY"}
S = "theme park ride, game asset, single object, centered, clean background, bright colors"
ITEMS = {
    "horse": ("white carousel horse with golden mane trim, ornate red and gold saddle and bridle, mid gallop pose, merry-go-round horse, side view, " + S, 3000, None),
    "balloon": ("hot air balloon with red yellow blue and white vertical stripes, wicker basket hanging below with ropes, " + S, 2500, None),
    "coaster_car": ("roller coaster car, glossy red body, two rows of black seats with yellow lap bars, long along its travel direction, " + S, 2500, None),
    "mono_car": ("suspended monorail cabin car, white and teal, big side windows, rounded front and back, hanger arm on top, " + S, 2000, None),
    "lotty_engine": ("small cute kids train steam locomotive, red with gold trim and black chimney, " + S, 2000, None),
    "lotty_coach": ("small open kids train passenger coach with striped canopy roof and two benches, yellow and blue, " + S, 1500, None),
    "log_boat": ("log flume ride boat carved from a hollow brown log with two seat benches inside, " + S, 1500, None),
    "trex": ("tyrannosaurus rex dinosaur statue, green with darker stripes, mouth open roaring, standing on two legs, theme park animatronic, " + S, 3000, None),
    "triceratops": ("triceratops dinosaur statue, tan brown with orange frill, three horns, standing on four legs, theme park animatronic, " + S, 3000, None),
    "brachio": ("brachiosaurus long neck sauropod dinosaur statue, blue grey, neck raised high, standing on four legs, theme park animatronic, " + S, 3000, None),
    "bumper_car": ("amusement park bumper car, glossy red with black rubber bumper ring all around, single seat, steering wheel, tall pole at the back, " + S, 1500, None),
    "pirate_ship": ("amusement park swinging ship gondola, wooden sailing ship hull with rows of benches, decorated bow and stern, short mast with white sail, " + S, 4000, None),
    "jeep": ("open top four wheel off-road safari car, khaki green body, black roll cage, big tires, amusement park vehicle, " + S, 2000, None),
    "sinbad_boat": ("small arabian wooden boat for a dark ride, curved ornate prow, red cushioned seats, golden trim, " + S, 1500, None),
    "pharaoh_head": ("giant egyptian pharaoh head bust statue with blue and gold striped nemes headdress and false beard, sandstone face, " + S, 3000, None),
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
