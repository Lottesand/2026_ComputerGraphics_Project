"""10번 방 성수동: 브라우저에서 돌리는 텍스처 작업용 작은 서버 (127.0.0.1:8765).
Python 에 Basis(KTX2) 디코더가 없어서 앱 안 브라우저가 three.js 로 처리하고 결과를 이 서버로 보낸다.
카카오 로드뷰 쪽은 건물 앞면을 그릴 때 눈으로 참고하는 용도 (사진을 저장하지 않는다).

실행: python tools/room10_browser_tools.py
      브라우저로 http://127.0.0.1:8765/vworld_ktx_decode.html   (KTX2 → PNG, tools/vworld_ktx_decode.py 가 jobs 를 만든다)
                  http://127.0.0.1:8765/kakao_rv.html           (카카오 로드뷰: 키는 홈 .kakao_key 에서 채운다)
                  http://127.0.0.1:8765/kakao_shoot.html        (사용자가 직접 캡처하는 촬영 순서 + 카메라 위치·각도 기록 → raw/photos/)
GET  /raw/<경로>          raw 폴더 파일 (읽기만)
GET  /<이름>.html·.js     tools 폴더 페이지
POST /save/<폴더>/<이름>.png   raw/<폴더>/ 에 저장 (폴더: vworld, vworld_hi)
"""
import http.server, json, os

import sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG       # 방마다 설정 (--room N)
RAW = CFG.RAW
TOOLS = os.path.join(ROOT, "tools")
SAVE_DIRS = ("vworld", "vworld_hi", "rv")


class H(http.server.SimpleHTTPRequestHandler):
    def translate_path(self, path):
        p = path.split("?")[0]
        if p.startswith("/raw/"):
            q = os.path.normpath(os.path.join(RAW, p[5:]))
            return q if q.startswith(RAW) else ""
        if p.startswith("/ktx/"):          # vworld_ktx_decode.html 이 쓰는 옛 경로
            return os.path.join(RAW, "ktx", os.path.basename(p))
        return os.path.join(TOOLS, os.path.basename(p))

    def do_GET(self):
        # 카카오 로드뷰 페이지: 키 자리를 사용자 홈 .kakao_key 로 채워 준다
        if self.path.split("?")[0] in ("/kakao_rv.html", "/kakao_shoot.html"):
            html = open(os.path.join(TOOLS, self.path.split("?")[0][1:]), encoding="utf-8").read()
            html = html.replace("__KAKAO_KEY__", open(os.path.expanduser("~/.kakao_key")).read().strip())
            shots = os.path.join(RAW, "shots.json")          # 방마다 찍을 자리 (예: tools/tuk_shots.py 가 만든 방 24 목록)
            if os.path.exists(shots):
                import re
                html = re.sub(r"const SHOTS = \[.*?\];", lambda m: "const SHOTS = " + json.dumps(json.load(open(shots, encoding="utf-8")), ensure_ascii=False) + ";", html, count=1, flags=re.S)
            html = html.encode("utf-8")
            self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.end_headers(); self.wfile.write(html)
            return
        return super().do_GET()

    def do_POST(self):
        parts = self.path.split("?")[0].strip("/").split("/")
        if parts[0] == "meta" and len(parts) == 2 and parts[1].endswith(".json") and ".." not in parts[1]:
            # 촬영 페이지의 카메라 위치·각도 기록 (숫자만)
            os.makedirs(os.path.join(RAW, "photos"), exist_ok=True)
            n = int(self.headers["Content-Length"])
            open(os.path.join(RAW, "photos", parts[1]), "wb").write(self.rfile.read(min(n, 4096)))
            self.send_response(200); self.end_headers(); self.wfile.write(b"ok"); return
        if parts[0] == "save" and len(parts) == 2:          # 옛 경로 /save/<이름>.png → vworld
            parts = ["save", "vworld", parts[1]]
        if len(parts) != 3 or parts[0] != "save" or parts[1] not in SAVE_DIRS or not parts[2].endswith(".png") or "/" in parts[2] or ".." in parts[2]:
            self.send_response(400); self.end_headers(); return
        os.makedirs(os.path.join(RAW, parts[1]), exist_ok=True)
        n = int(self.headers["Content-Length"])
        open(os.path.join(RAW, parts[1], parts[2]), "wb").write(self.rfile.read(n))
        self.send_response(200); self.end_headers(); self.wfile.write(b"ok")

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    print("serving http://127.0.0.1:8765/", flush=True)
    http.server.ThreadingHTTPServer(("127.0.0.1", 8765), H).serve_forever()
