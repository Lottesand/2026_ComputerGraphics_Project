"""24번 방 한국공학대학교: Meshy 로 에셋 생성 (로우폴리 smart topology + PBR GLB). raw/research/ASSETS.md 목록.

실행: python tools/tuk_meshy_gen.py            (이미 있는 GLB 는 건너뛴다. 결과 raw/meshy/<이름>.glb + _thumb.png)
      python tools/tuk_meshy_gen.py --only a,b  (몇 개만)
글 → 3D: text-to-3d 미리보기(meshy-t2, 목표 삼각형 수) → 다듬기(PBR)
사진 → 3D: raw/research/refs/<이름>.jpg (학교 VR 사진에서 자른 것) → image-to-3d smart topology
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "24", "raw")
OUT = os.path.join(RAW, "meshy")
REFS = os.path.join(RAW, "research", "refs")
ENV = {k: v for k, v in os.environ.items() if k != "MESHY_API_KEY"}
S = "realistic, game asset, single object, centered, clean background"
K = "Korean university campus, " + S
# 이름: (글 또는 None, 삼각형 수, 사진 이름 또는 None)
ITEMS = {
    # 바깥 나무·풀
    "tree_zelkova": (f"large mature Korean zelkova street tree with a broad dense rounded green canopy and grey trunk, {K}", 1500, None),
    "tree_ginkgo": (f"tall narrow ginkgo street tree with conical green canopy, {K}", 1200, None),
    "tree_pine": (f"Korean red pine tree with irregular flat layered canopy and reddish trunk, {K}", 1500, None),
    "shrub": (f"round trimmed boxwood shrub ball, dark green, {S}", 400, None),
    "azalea": (f"low rectangular flower bed of blooming red and magenta azalea bushes, {K}", 800, None),
    # 차
    "car_sedan": (f"white Korean mid-size sedan car like Hyundai Sonata, parked, {S}", 1500, None),
    "car_suv": (f"black Korean SUV like Kia Sorento, parked, {S}", 1500, None),
    "car_compact": (f"silver Korean compact car like Kia Morning, parked, {S}", 1200, None),
    "car_van": (f"white Korean minivan like Hyundai Starex, parked, {S}", 1500, None),
    "bus": (f"red Gyeonggi province intercity city bus, Korean bus, {S}", 2500, None),
    "truck": (f"small blue Korean 1-ton cargo truck like Hyundai Porter with open flatbed, {S}", 1500, None),
    # 길가
    "lamp_campus": (None, 800, "lamp_campus"),
    "gate_pillar": (None, 2500, "gate_pillar"),
    "bench": (f"outdoor park bench with wooden slats and concrete legs, {K}", 500, None),
    "bin": (f"pair of stainless steel outdoor recycling bins, {K}", 400, None),
    "bikerack": (f"metal bicycle rack with three parked bicycles, {K}", 1500, None),
    "bollard": (f"short grey stainless steel street bollard, {S}", 150, None),
    "barrier": (f"parking lot boom barrier gate with ticket machine, red and white striped arm, {S}", 800, None),
    "busstop": (f"modern Korean bus stop shelter with glass panels, bench and route sign, {S}", 1500, None),
    "monument": (f"large natural granite boulder monument stone engraved with Korean university name, on a low stone base, {K}", 800, None),
    "noticeboard": (f"outdoor glass-front bulletin notice board on two posts with a small roof, {K}", 500, None),
    "flagpoles": (f"three tall white flagpoles with flags in a small paved base, {K}", 400, None),
    "hoop": (f"outdoor basketball hoop on a single steel pole with backboard, {S}", 800, None),
    "futsal_goal": (f"white metal futsal soccer goal with net, {S}", 600, None),
    "fence": (f"section of green chain-link sports court fence 4 meters tall with posts, {S}", 300, None),
    "bleachers": (f"outdoor concrete grandstand section with three tiers of yellow and cyan plastic bucket seats and a blue steel railing, {K}", 3000, None),
    "climbwall": (f"tall artificial rock climbing wall with grey textured surface and colorful holds, {K}", 1500, None),
    # 건물에 붙는 것
    "hvac_big": (f"large rooftop industrial air conditioning chiller unit with big fans on top, grey metal, {S}", 800, None),
    "hvac_small": (f"rooftop air conditioner outdoor condenser units in a row, beige metal, {S}", 500, None),
    "vent": (f"rooftop ventilation box with louvers, grey metal, {S}", 400, None),
    "solar": (f"row of tilted solar panels on a steel frame for a flat roof, {S}", 600, None),
    "canopy": (f"building entrance canopy with flat glass roof on two red brick piers, {K}", 1500, None),
    "steps": (f"wide granite entrance stairs, five steps, with stainless steel handrails, {K}", 600, None),
    # 실내
    "gym_hoop": (f"indoor movable basketball hoop on a wheeled base with padded blue frame and glass backboard, {S}", 1500, None),
    "lib_table": (f"long library study table for six people, light birch wood top, white metal legs, power outlets in the middle, {S}", 800, None),
    "lib_chair": (f"office chair with blue mesh back and grey frame, {S}", 1200, None),
    "lib_shelf": (f"double sided wooden library bookshelf full of books, orange-brown wood, {S}", 2000, None),
    "sofa_red": (f"curved round lounge sofa bench in glossy red-orange leather, circular backrest in the center, library furniture, {S}", 1500, None),
    "sofa_green": (f"round cylindrical lounge seat in green fabric with yellow base, library furniture, {S}", 1200, None),
    "bench_blue": (f"long padded bench in blue fabric with light wood legs, {S}", 400, None),
    "carrel": (f"single white study carrel desk with high partitions on three sides and a shelf, reading room furniture, {S}", 800, None),
    "chair_green": (f"student chair with green mesh seat and back and white frame on casters, {S}", 1000, None),
    "dorm_bed": (f"single bed with light wood frame, white mattress and blanket, dormitory, {S}", 800, None),
    "dorm_desk": (f"dormitory built-in desk with bookshelves above, light wood with an orange desktop, {S}", 1200, None),
    "wardrobe": (f"tall narrow wardrobe with a bright blue door and light wood body, dormitory, {S}", 500, None),
    "loft_bed": (None, 2500, "loft_bed"),
    "desk_chair": (f"wooden swivel desk chair with bent plywood seat and back, {S}", 800, None),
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
