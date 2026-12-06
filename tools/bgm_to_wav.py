"""방 BGM (mp3/ogg) -> 게임용 WAV (PCM 16bit 모노 24kHz, 끝을 짧게 페이드해 반복 이음매를 부드럽게).

python tools/bgm_to_wav.py <입력> <출력.wav> [최대초]
디코딩은 ext/vgmstream/vgmstream-cli.exe (로컬, 커밋 안 함).
"""
import os, sys, subprocess, tempfile, wave
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VGM = os.path.join(ROOT, "ext", "vgmstream", "vgmstream-cli.exe")
RATE, FADE = 24000, 1.5


def convert(src, dst, max_sec=None):
    with tempfile.TemporaryDirectory() as td:
        tmp = os.path.join(td, "d.wav")
        subprocess.run([VGM, "-o", tmp, src], check=True, stdout=subprocess.DEVNULL)
        with wave.open(tmp) as w:
            ch, sr, n = w.getnchannels(), w.getframerate(), w.getnframes()
            a = np.frombuffer(w.readframes(n), np.int16).astype(np.float32).reshape(-1, ch).mean(1)
    if max_sec: a = a[: int(max_sec * sr)]
    k = max(1, int(round(sr / RATE * 1.0)))
    a = np.convolve(a, np.ones(k) / k, "same")           # 간단한 저역 통과 (다운샘플 전 앨리어싱 줄이기)
    t = np.arange(0, len(a) * RATE // sr) * (sr / RATE)
    a = np.interp(t, np.arange(len(a)), a)
    f = int(FADE * RATE)
    a[:f] *= np.linspace(0, 1, f); a[-f:] *= np.linspace(1, 0, f)
    rms = max(1.0, np.sqrt((a ** 2).mean()))
    a *= min(0.15 * 32767 / rms, 0.89 * 32767 / max(1.0, np.abs(a).max()))   # 방마다 크기를 RMS 0.15 로 맞추되 피크 -1 dB 넘지 않게
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with wave.open(dst, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(a.astype(np.int16).tobytes())
    print(f"{dst}: {len(a) / RATE:.1f}s")


if __name__ == "__main__":
    convert(sys.argv[1], sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else None)
