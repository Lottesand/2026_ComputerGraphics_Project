"""슈퍼 마리오 64 롬에서 마리오 목소리 샘플 → Cube/Cube/assets/sounds/mario/<이름>.wav

실행: python -E tools/sm64_voice.py
읽음: rom/baserom.us.z64 (실제는 JP 덤프, NSMJ), ext/sm64 (디컴파일: 효과음 뱅크 위치 assets.json, 뱅크 해석 tools/disassemble_sound.py),
      ext/vgmstream/vgmstream-cli.exe (N64 VADPCM .aifc → wav)
씀:   assets/sounds/mario/v_itsame.wav ("It's-a me, Mario!") 등 아래 PICK 표
갤럭시(smg_audio.py) 효과음 이름표에는 "It's-a me, Mario!" 가 없어서 64 타이틀 목소리를 쓴다.
disassemble_sound.py 는 .aifc 를 만든 뒤 디컴파일 저장소의 C 도구(aifc_decode)로 푸는데, 그 도구는 빌드하지 않았으니
그 한 줄만 파일 복사로 바꿔 .aifc 를 받고 vgmstream 으로 푼다. 다듬기(저음 걷기·봉우리)는 smg_audio.py 와 같은 값.
"""
import json, os, re, shutil, subprocess, sys, tempfile, wave
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = os.path.join(ROOT, "rom", "baserom.us.z64")
SM64 = os.path.join(ROOT, "ext", "sm64")
VGM = os.path.join(ROOT, "ext", "vgmstream", "vgmstream-cli.exe")
OUT = os.path.join(ROOT, "Cube", "Cube", "assets", "sounds", "mario")
PICK = {"v_itsame": "sound/samples/sfx_mario_peach/07_mario_its_a_me_mario.aiff"}   # 엔진 이름 → 디컴파일 샘플 이름
OUT_RATE, HIGHPASS, PEAK = 32000, 110.0, 0.55


def rom_version():
    code = open(ROM, "rb").read(0x40)[0x3B:0x3F]
    return {b"NSMJ": "jp", b"NSME": "us", b"NSMP": "eu"}[code]


def extract_aifc(ver, index, dst):
    """disassemble_sound.py 를 --only-samples 로 돌려 샘플 하나를 .aifc 로"""
    assets = json.load(open(os.path.join(SM64, "assets.json")))
    ctl, tbl = assets["@sound ctl " + ver], assets["@sound tbl " + ver]
    src = open(os.path.join(SM64, "tools", "disassemble_sound.py"), encoding="utf8").read()
    src, n = re.subn(r"subprocess\.run\(\[aifc_decode, temp\.name, filename\], check=True\)",
                     "shutil.copyfile(temp.name, filename)", src)
    assert n == 1, "disassemble_sound.py 모양이 바뀜"
    argv = [ROM, ctl[1][ver][0], ctl[0], tbl[1][ver][0], tbl[0], "--only-samples", "%s:%d" % (dst, index)]
    old = sys.argv
    sys.argv = ["disassemble_sound.py"] + [str(a) for a in argv]
    try:
        exec(compile("import shutil\n" + src, "disassemble_sound.py", "exec"), {"__name__": "__main__", "__file__": os.path.join(SM64, "tools", "disassemble_sound.py")})
    finally:
        sys.argv = old


def tidy(x, rate):
    """smg_audio.render 끝부분과 같은 다듬기: OUT_RATE 로, 저음 2 차 걷기, 봉우리 PEAK, 부드러운 제한"""
    x = np.interp(np.arange(int(len(x) * OUT_RATE / rate)) * rate / OUT_RATE, np.arange(len(x)), x)
    a = np.exp(-2 * np.pi * HIGHPASS / OUT_RATE)
    for _ in range(2):
        y = np.empty_like(x); px = py = 0.0
        for i, v in enumerate(x):
            py = a * (py + v - px); px = v; y[i] = py
        x = y
    x *= PEAK / max(1e-9, np.abs(x).max())
    x = np.tanh(x * 1.2) / np.tanh(1.2)
    f = int(OUT_RATE * 0.01)
    x[-f:] *= np.linspace(1, 0, f)
    return (x * 32767).astype("<i2")


def main():
    ver = rom_version()
    assets = json.load(open(os.path.join(SM64, "assets.json")))
    tmp = tempfile.mkdtemp(prefix="sm64v_")
    try:
        for name, sample in PICK.items():
            index = assets[sample][1][ver][1]
            aifc = os.path.join(tmp, name + ".aifc")
            extract_aifc(ver, index, aifc)
            raw = os.path.join(tmp, name + ".wav")
            subprocess.run([VGM, "-o", raw, aifc], check=True, stdout=subprocess.DEVNULL)
            w = wave.open(raw)
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels())[:, 0].astype(float) / 32768.0
            pcm = tidy(x, w.getframerate())
            dst = os.path.join(OUT, name + ".wav")
            with wave.open(dst, "wb") as o:
                o.setnchannels(1); o.setsampwidth(2); o.setframerate(OUT_RATE); o.writeframes(pcm.tobytes())
            print("  %-12s %s (%s #%d) %.2fs %dHz" % (name + ".wav", os.path.basename(sample), ver, index, len(pcm) / OUT_RATE, w.getframerate()))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("sm64_voice OK -> " + OUT)


if __name__ == "__main__":
    main()
