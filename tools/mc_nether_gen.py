"""Generate a Minecraft Nether area with the local 1.21.1 client jar (dedicated server main class).

python -E tools/mc_nether_gen.py
Runs a headless local server in out/mc_server, finds the nearest fortress, force-loads a
CHUNKS x CHUNKS square around it in the Nether, saves and stops. Prints one summary line.
"""
import os, re, json, subprocess, threading, queue, time

CF = os.path.join(os.environ["USERPROFILE"], "curseforge", "minecraft", "Install")
VER = "1.21.1"
JAVA = os.path.join(CF, "runtime", "java-runtime-delta", "windows-x64", "java-runtime-delta", "bin", "java.exe")
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRV = os.path.join(ROOT, "out", "mc_server")
SEED = "2026"
CHUNKS = 16           # 16x16 chunks = 256x256 blocks (forceload max per command)


def classpath():
    meta = json.load(open(os.path.join(CF, "versions", VER, VER + ".json")))
    cp = []
    for lib in meta["libraries"]:
        rules = lib.get("rules")
        if rules and not any(r["action"] == "allow" and r.get("os", {}).get("name", "windows") == "windows"
                             for r in rules):
            continue
        art = lib.get("downloads", {}).get("artifact")
        if art:
            p = os.path.join(CF, "libraries", art["path"])
            if os.path.exists(p):
                cp.append(p)
    cp.append(os.path.join(CF, "versions", VER, VER + ".jar"))
    return os.pathsep.join(cp)


def main():
    os.makedirs(SRV, exist_ok=True)
    open(os.path.join(SRV, "eula.txt"), "w").write("eula=true\n")
    open(os.path.join(SRV, "server.properties"), "w").write(
        "level-seed=%s\nonline-mode=false\nserver-ip=127.0.0.1\nserver-port=25599\n"
        "spawn-protection=0\nmax-players=1\nsync-chunk-writes=true\n" % SEED)
    p = subprocess.Popen([JAVA, "-Xmx4G", "-cp", classpath(), "net.minecraft.server.Main", "--nogui"],
                         cwd=SRV, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, encoding="utf-8", errors="replace")
    q = queue.Queue()
    log = open(os.path.join(SRV, "gen.log"), "w", encoding="utf-8")

    def pump():
        for line in p.stdout:
            log.write(line); log.flush(); q.put(line)
        q.put(None)
    threading.Thread(target=pump, daemon=True).start()

    def wait_for(pat, timeout):
        end = time.time() + timeout
        while time.time() < end:
            try:
                line = q.get(timeout=1)
            except queue.Empty:
                continue
            if line is None:
                raise RuntimeError("server exited")
            m = re.search(pat, line)
            if m:
                return m
        raise TimeoutError(pat)

    def cmd(c):
        p.stdin.write(c + "\n"); p.stdin.flush()

    wait_for(r"Done \(", 600)
    cmd("execute in minecraft:the_nether run locate structure minecraft:fortress")
    m = wait_for(r"nearest .*?at \[(-?\d+), [~\d-]+, (-?\d+)\]", 300)
    fx, fz = int(m.group(1)), int(m.group(2))
    cx, cz = fx >> 4, fz >> 4
    h = CHUNKS // 2
    x0, z0, x1, z1 = (cx - h) * 16, (cz - h) * 16, (cx + h) * 16 - 1, (cz + h) * 16 - 1
    cmd("execute in minecraft:the_nether run forceload add %d %d %d %d" % (x0, z0, x1, z1))
    wait_for(r"[Mm]arked .* chunks|forceloaded", 600)
    time.sleep(20)   # let chunk generation + lighting finish
    cmd("save-all flush")
    wait_for(r"Saved the game", 600)
    cmd("stop")
    p.wait(timeout=300)
    json.dump({"fortress": [fx, fz], "box": [x0, z0, x1, z1], "seed": SEED},
              open(os.path.join(SRV, "nether_area.json"), "w"))
    print("[mcgen] OK fortress=%d,%d box=%d,%d..%d,%d" % (fx, fz, x0, z0, x1, z1))


if __name__ == "__main__":
    main()
