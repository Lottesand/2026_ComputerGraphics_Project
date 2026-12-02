"""10번 방 성수동: 브이월드 조각의 KTX2(Basis) 텍스처 → PNG. Python 에 Basis 디코더가 없어서 브라우저(three.js KTX2Loader)에 맡긴다.

실행: python tools/vworld_ktx_decode.py           (재료 → KTX2 를 꺼내고 작은 서버를 127.0.0.1:8765 에 띄운다)
      그다음 브라우저로 http://127.0.0.1:8765/ 을 열면 tools/vworld_ktx_decode.html 이 하나씩 풀어 서버로 보낸다 (끝나면 FINISHED)
읽음: raw/vtiles/*.glb, raw/vworld/texmap.json (vworld3d_to_obj.py 가 쓴 OBJ 재료 이름 → 조각 파일·Blender 재료 이름 "Material_N")
씀:   raw/ktx/<조각>_m<N>.ktx2, raw/ktx/jobs.json, raw/vworld/<OBJ 재료 이름>.png (가장 긴 변 1024)
짝: Blender 재료 Material_N = glTF materials[N] → baseColorTexture → textures[i].extensions.KHR_texture_basisu.source = KTX2 그림
"""
import http.server, json, os, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG       # 방마다 설정 (--room N)
RAW = CFG.RAW
PAGE = os.path.join(ROOT, "tools", "vworld_ktx_decode.html")


def extract():
    os.makedirs(os.path.join(RAW, "ktx"), exist_ok=True)
    texmap = json.load(open(os.path.join(RAW, "vworld", "texmap.json")))
    jobs, cache = [], {}
    for iname, v in sorted(texmap.items()):
        glb, mname = v[0], v[1]
        mi = int(mname.split("_")[1].split(".")[0])
        key = "%s_m%d.ktx2" % (glb[:-4], mi)
        if key not in cache:
            b = open(os.path.join(RAW, "vtiles", glb), "rb").read()
            jl = struct.unpack("<I", b[12:16])[0]
            g = json.loads(b[20:20 + jl])
            off = 20 + jl + 8
            ti = g["materials"][mi]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
            tex = g["textures"][ti]
            basis = "KHR_texture_basisu" in tex.get("extensions", {})
            src = tex["extensions"]["KHR_texture_basisu"]["source"] if basis else tex["source"]
            bv = g["bufferViews"][g["images"][src]["bufferView"]]
            o = off + bv.get("byteOffset", 0)
            data = b[o:o + bv["byteLength"]]
            if basis:
                open(os.path.join(RAW, "ktx", key), "wb").write(data)
            cache[key] = None if basis else data     # 보통 그림(PNG/JPEG) 이면 풀 필요 없이 그대로
        if cache[key] is None:
            jobs.append([iname, key])
        else:
            from PIL import Image
            import io
            Image.open(io.BytesIO(cache[key])).convert("RGB").save(os.path.join(RAW, "vworld", iname + ".png"))
    json.dump(jobs, open(os.path.join(RAW, "ktx", "jobs.json"), "w"))
    print("ktx", len(cache), "jobs", len(jobs))


class H(http.server.SimpleHTTPRequestHandler):
    def translate_path(self, path):
        p = path.split("?")[0]
        if p.startswith("/ktx/"):
            return os.path.join(RAW, "ktx", os.path.basename(p))
        return PAGE

    def do_POST(self):
        name = os.path.basename(self.path.split("?")[0])
        if not (name.endswith(".png") and name.startswith("v")):
            self.send_response(400); self.end_headers(); return
        n = int(self.headers["Content-Length"])
        open(os.path.join(RAW, "vworld", name), "wb").write(self.rfile.read(n))
        self.send_response(200); self.end_headers(); self.wfile.write(b"ok")

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    extract()
    if "--no-serve" not in sys.argv:
        print("serving http://127.0.0.1:8765/", flush=True)
        http.server.ThreadingHTTPServer(("127.0.0.1", 8765), H).serve_forever()
