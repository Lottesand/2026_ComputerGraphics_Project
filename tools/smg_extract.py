"""슈퍼 마리오 갤럭시 원본 추출 (능력 7 마리오). 원본 ISO 는 읽기만 한다.

  python -E tools/smg_extract.py disc            ISO → out/smg/disc/files/ (ObjectData, ParticleData, AudioRes(음악 제외), KrKorean/AudioRes)
  python -E tools/smg_extract.py arcs [이름..]    ARCS 표(또는 준 이름)의 .arc(Yaz0 RARC) → out/smg/arc/<이름>/...
  python -E tools/smg_extract.py ls <이름>        .arc 안 파일 목록

도구: 메인 체크아웃 ext/wit/ 의 wit.exe (Wiimms ISO Tools v3.05a, wit.wiimm.de). 한글 경로를 못 열어서 ISO 를 out/smg/smg_k.iso 로 하드링크한다.
.arc 이후(Yaz0, RARC, J3D, BTI, BCK)는 tools/smg_lib.py 가 직접 읽는다.
"""
import os, subprocess, sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(__file__))
from smg_lib import rarc

MAIN = Path(r"C:\Users\User\source\repos\2026_ComputerGraphics_Project")
ISO = Path(r"C:\Users\User\Downloads\슈퍼마리오 갤럭시 (K).iso")
OUT = MAIN / "out" / "smg"
WIT = next((MAIN / "ext" / "wit").glob("*/bin/wit.exe"), None)
FILES = OUT / "disc" / "files"

ARCS = [
    "ObjectData/Mario", "ObjectData/MarioAnime", "ObjectData/MarioHandL", "ObjectData/MarioHandR",
    "ObjectData/InvincibleMario", "ObjectData/InvincibleMarioHandL", "ObjectData/InvincibleMarioHandR",
    "ObjectData/InvincibleMarioMat", "ObjectData/MarioFireBall", "ObjectData/PowerUpFire",
    "ObjectData/PowerUpInvincible", "ObjectData/Kinoko", "ObjectData/KinokoOneUp", "ObjectData/KinokoLifeUp",
    "ObjectData/FireBall", "ParticleData/Effect",
]


def disc():
    OUT.mkdir(parents=True, exist_ok=True)
    link = OUT / "smg_k.iso"
    if not link.exists():
        os.link(ISO, link)
    rules = ["-/files/AudioRes/Stream/", "+/files/ObjectData/", "+/files/ParticleData/", "+/files/AudioRes/",
             "+/files/KrKorean/AudioRes/", "-/files/"]
    cmd = [str(WIT), "extract", "smg_k.iso", "disc", "--psel", "data", "--overwrite"]
    for r in rules:
        cmd += ["--files", r]
    subprocess.run(cmd, cwd=OUT, check=True)


def arcs(names):
    for n in names or ARCS:
        src = FILES / (n + (".arc" if "." not in Path(n).name else ""))
        files = rarc(src.read_bytes())
        dst = OUT / "arc" / Path(n).stem
        for path, data in files.items():
            p = dst / path
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
        print(f"{n}: {len(files)} files -> {dst}")


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "arcs"
    if cmd == "disc":
        disc()
    elif cmd == "arcs":
        arcs(sys.argv[2:])
    elif cmd == "ls":
        src = FILES / (sys.argv[2] + ".arc")
        for k, v in rarc(src.read_bytes()).items():
            print(f"{len(v):9d} {k}")
