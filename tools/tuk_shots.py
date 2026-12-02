"""24번 방 한국공학대학교: 카카오 로드뷰로 사용자가 직접 찍을 자리 목록 (raw/shots.json). tools/room10_browser_tools.py --room 24 가
kakao_shoot.html 의 SHOTS 를 이 목록으로 바꿔 내보낸다. 사진은 raw/photos/<이름>.png + 카메라 기록 .json

자리: 방 좌표 (x, z) 와 바라볼 방 방향 yaw (방 북쪽 -z = 0, 시계 방향). 나침반 = yaw + ROT (방은 지도를 반시계 ROT 도 돌렸다)
"""
import json, math, os, sys

sys.argv += [] if "--room" in sys.argv else ["--room", "24"]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG
import tuk_vr_project as VP

SPOTS = [  # 이름, 건물·면, 방 x, z, yaw, 위로 숙임(tilt, 음수 = 위)
    ("g_south", "공학관 G동 남쪽 면", 96.0, -40.0, 0.0, -10),
    ("g_east", "공학관 G동 동쪽 면", 128.0, -74.0, 270.0, -10),
    ("p_south", "공학관 P동 남쪽 면", 211.0, -4.0, 0.0, -15),
    ("chang_west", "창업보육센터 서쪽 면", 192.0, 6.0, 90.0, -10),
    ("gym_north", "체육관 북쪽 면", -50.0, -108.0, 180.0, -10),
    ("gym_west", "체육관 서쪽 면 (제2기숙사와 사이 좁은 길)", -74.5, -70.0, 90.0, -25),
    ("sanhak_west", "산학융합본부 서쪽 면", 112.0, 66.0, 90.0, -15),
    ("sanhak_south", "산학융합본부 남쪽 면", 170.0, 113.0, 0.0, -15),
    ("biz_south", "시흥비즈니스센터 남쪽 면 (아래층)", -63.0, 108.0, 0.0, -15),
]


def main():
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vworld_ortho.py"), encoding="utf-8").read().split("def main():")[0]
    G = {"__file__": "vworld_ortho.py"}
    exec(compile(src, "vworld_ortho", "exec"), G)
    out = []
    for name, what, x, z, yaw, tilt in SPOTS:
        lat, lon = G["room_to_ll"](x - VP.OFF[0], z - VP.OFF[2])
        out.append({"name": name, "side": what, "x": x, "lat": round(lat, 7), "lon": round(lon, 7),
                    "pan": round((yaw + CFG.ROT_DEG) % 360, 1), "tilt": tilt, "zoom": -3})
    json.dump(out, open(os.path.join(CFG.RAW, "shots.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    for s in out:
        print(s["name"], s["lat"], s["lon"], s["pan"], s["side"])


if __name__ == "__main__":
    main()
