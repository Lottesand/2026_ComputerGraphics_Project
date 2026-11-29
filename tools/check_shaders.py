"""장면 셰이더 검사: scene_vertex.glsl 과 기본·방 셰이더(rooms/*.frag)를 #include 를 펼친 뒤 glslangValidator 로 링크까지 확인
실행: python tools/check_shaders.py        결과 한 줄: PASS 6 shaders / FAIL ...
"""
import glob, os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "Cube" / "Cube"
GV = os.environ.get("GLSLANG") or next(iter(sorted(glob.glob(r"C:\VulkanSDK\*\Bin\glslangValidator.exe"))), "glslangValidator")

def expand(p, depth=0):
    out = []
    for line in (ROOT / p).read_text(encoding="utf-8").splitlines():
        m = re.match(r'\s*#include "(.+)"', line)
        out.append(expand(m.group(1), depth + 1) if m and depth < 4 else line)
    return "\n".join(out)

frags = ["scene_fragment.glsl"] + sorted(str(Path(p).relative_to(ROOT)).replace("\\", "/") for p in glob.glob(str(ROOT / "rooms" / "*.frag")))
tmp = Path(tempfile.mkdtemp())
(tmp / "s.vert").write_text(expand("scene_vertex.glsl"), encoding="utf-8")
fails = []
for i, f in enumerate(frags):
    fp = tmp / f"f{i}.frag"
    fp.write_text(expand(f), encoding="utf-8")
    r = subprocess.run([GV, "-l", str(tmp / "s.vert"), str(fp)], capture_output=True, text=True)
    if r.returncode != 0:
        fails.append(f)
        print(f"[{f}]\n" + "\n".join(l for l in r.stdout.splitlines() if "ERROR" in l))
print(f"FAIL {len(fails)}/{len(frags)}: {', '.join(fails)}" if fails else f"PASS {len(frags)} shaders")
sys.exit(1 if fails else 0)
