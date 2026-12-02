"""실제 지도로 만드는 방(브이월드 3D 건물 + 항공사진)의 방마다 설정. vworld3d_fetch / vworld3d_to_obj / vworld_ktx_decode / vworld_ortho 가 같이 쓴다.

방 고르기: 명령줄 --room N (Blender 배경 실행은 '-- --room N'), 없으면 환경 변수 CUBE_ROOM, 그것도 없으면 10.
좌표: (LAT0, LON0) 에서 지도를 반시계 ROT 도 돌리고 돌린 북쪽으로 CY m 옮긴 곳이 방 가운데. 방 x = 돌린 동쪽, 방 z = 돌린 남쪽, 땅 y = 0.
"""
import os, sys

ROOMS = {
    # 10 성수동: 디올 성수(연무장5길 7) 기준, 연무장길·2호선 고가와 나란히
    10: dict(lat0=37.5440233, lon0=127.0524975, rot=20.0, cy=45.0, ext=162.0, tileset="TG9ENA"),
    # 24 한국공학대학교 (시흥 정왕동): 본 캠퍼스 긴 축(나침반 125도)과 나란히, 서쪽 제1기숙사 ~ 동쪽 산학융합본부까지 캠퍼스 땅만
    #    (그 동쪽 창조관·대학본부 쪽은 다른 학교라 뺐다)
    24: dict(lat0=37.3402118, lon0=126.7335077, rot=35.0, cy=0.0, ext=212.0, tileset="TG9EMw"),     # 시흥은 LoD4 가 없고 LoD3(카카오) 만
}


def room_id():
    argv = sys.argv
    if "--room" in argv:
        return int(argv[argv.index("--room") + 1])
    return int(os.environ.get("CUBE_ROOM", "10"))


ROOM = room_id()
C = ROOMS[ROOM]
LAT0, LON0, ROT_DEG, CY, EXT = C["lat0"], C["lon0"], C["rot"], C["cy"], C["ext"]
TILESET = "https://cdn.vworld.kr/TDServer/services/map4/%s.json" % C["tileset"]     # 브이월드 3D 건물 층 (TG9ENA = LoD4 = 서울 등, TG9EMw = LoD3)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Cube", "Cube", "assets", "rooms", "%02d" % ROOM, "raw")
