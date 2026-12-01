// 10번 칸: 성수동 (낮). 디올 성수(연무장5길)를 가운데 두고 실제 거리를 1:1 로 옮겼다. 방 반경을 162m(한 변 324m)로 넓혔다.
//   범위: 지도를 반시계 20도 돌려 연무장길(방 z ≈ +120, 남쪽)과 2호선 고가(방 z ≈ -115 ~ -135, 북쪽)를 x 축과 나란히 놓았다.
//         가운데에 디올 성수와 작은 공원, 동쪽(+x)에 에스타워(64m)·물류센터, 서쪽(-x)에 붉은 벽돌 골목, 동쪽 끝에 성수역.
//   원본: tools/seongsu_export.py 가 OpenStreetMap 건물 외곽선·층수·길·선로로 OBJ 를 만들고(텍스처도 코드로 그린다),
//         tools/bake_level_room.py --room 10 이 굽는다. 층수가 없는 건물은 크기·종류로 2~5층을 고른다.
//   경계: 방 경계에 걸친 건물은 자르지 않고 통째로 둔다. 방 밖 반경 ~520m 는 실제 지도 건물, 그 너머 ~1.1km 는 코드로 만든
//         서울 도시 덩어리(아파트·빌딩)를 배경으로 깔아 끊긴 맵이 아니라 도시 한가운데처럼 보이게 했다 (배경은 충돌 없음)
//   그림: levelmesh.cpp (rooms/level_mesh.frag 조명 방식 0: 텍스처 x 정점 음영(벽 밑동을 어둡게) x 해·그림자). 후처리 STYLE_OW
//   충돌: 바닥(땅·길·지붕) 판 + 벽 칸 (seongsu_col.bin). 고가 상판·기둥도 밟고 줄을 건다
//   포털: 벽 가운데는 공중 높이 162m 라 닿지 않아서, 거리 위 공중에 띄운 고리 6개 (방 좌표, +x -x +y -y +z -z)
#include "../cube.h"

namespace r10 {

LevelMesh* city = nullptr;
bool loaded = false;

// +x·-x: 연무장길 양 끝 위, +z: 남쪽 끝 골목 위, -z: 고가 너머 북쪽 끝, +y: 에스타워(64m) 위, -y: 서쪽 빈터 위
const glm::vec3 PORTALS[6] = { { 150.0f, 8.0f, 121.0f }, { -148.0f, 8.0f, 120.0f }, { 115.0f, 74.0f, -75.0f },
                               { -80.0f, 6.0f, -50.0f }, { 55.0f, 8.0f, 150.0f }, { -40.0f, 8.0f, -152.0f } };

void build() {
    if (!loaded) { loaded = true; city = loadLevelMesh("assets/rooms/10/", "seongsu"); }
    roomOpen = true;
    roomExtent = 162.0f;        // 한 변 324m (킹스 로우와 같은 크기)
    addLevelCollision(city);
    // 방 바닥 외벽 (윗면 y -0.3, 땅 메쉬 바로 밑이라 안 보인다): 테스트가 방 구조물을 다 지우고 빈 방에서 싸울 때 딛는 바닥
    Box floor{ glm::vec3(0.0f, -0.8f, 0.0f), glm::vec3(roomExtent * 2.0f + 2.0f, 1.0f, roomExtent * 2.0f + 2.0f),
               Material{ glm::vec3(0.3f), 0.0f, 1.0f, 0.0f, PAT_PLAIN }, true };
    floor.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(floor);
}

void draw() {
    drawLevelMesh(city, roomToWorld(), 1.0f, 0);
}

}  // namespace r10

REGISTER_ROOM(RoomDef{ 10, "SEONGSU", "rooms/level_mesh.frag", r10::build, nullptr, r10::draw, STYLE_OW, r10::PORTALS });
