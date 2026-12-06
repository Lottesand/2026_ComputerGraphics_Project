// 12번 칸: 오버워치 킹스 로우 (밤). 먼 배경(수 km)만 빼고 맵 전체(원본 x 320m, z 225m, 출발지 안쪽까지)를 원본 크기 그대로. 방 반경을 162m 로 넓혔다.
//   원본: ow_map_export.py (DataTool .owmap 직접 파싱) → ow_crop_obj.py --room 12 (원본 x -250~70, z -150~75) →
//         ow_decimate_obj.py --room 12 (UV 이음매를 지키며 삼각형 줄이기, 작은 부스러기 빼기) →
//         bake_level_room.py --room 12 (방 좌표 = 원본 + (90, 70, 37.5). 거리 높이 약 y 70)
//   차단 벽: 원작의 보이지 않는 벽(안이 빈 건물 입구 등)을 충돌로만 넣었다 (ow_map_export.py --only-blockers → ow_kings_row_blockers.obj)
//   그림: levelmesh.cpp 가 읽고 그린다. 구운 조명이 없어서 달빛 + 그림자 + 하늘·땅 반구 빛 + 노멀맵 + 발광(창문·가로등·간판)으로
//         오버워치 느낌을 낸다 (rooms/level_mesh.frag 조명 방식 1). AO 텍스처는 두 번째 UV 용이라 쓰지 않는다. 후처리 STYLE_OW
//   빛: 원작 .owmap 에 든 조명(가로등·창 안·간판) 위치·색·세기 그대로 점광원으로 (tools/ow_lights_export.py --room 12 → kingsrow_lights.bin)
//   하늘: 밤 하늘 돔 (level_mesh.frag 무늬 15: 짙은 남색, 도시 불빛 안개, 별, 달)
//   충돌: 바닥 판 + 벽 칸 + 천장 판 (kingsrow_col.bin). 알파 재질(잎·철망)은 충돌 없음. 화물·문 같은 엔티티도 정적 위치 그대로 충돌
//   창: 원작 창 뒤 검은 가림판이 빠져 건물 속이 보여서, 충돌 1m 점유 격자로 사방·천장이 닫힌 건물 속을 어둡게·몇 칸은 불 켠 방으로 (rooms/ow_interior.h)
//   바닥 없음(열린 방): 잘린 가장자리 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다
//   장벽: 거리 끝이 허공으로 뚫린 곳 7군데를 오버워치 출발 지점 문 장벽(파랑)으로 막았다 (rooms/ow_barrier.h)
#include "../cube.h"
#include "ow_barrier.h"
#include "ow_interior.h"

namespace r12 {

LevelMesh* city = nullptr;
bool loaded = false;
owi::Grid inside;    // 창 너머 건물 속 가리기 (rooms/ow_interior.h)
// 포털 6개 (방 좌표, +x -x +y -y +z -z): 장벽 안 거리 위 빈 하늘. 충돌 상자와 장벽에서 떨어진 자리를 골랐다 (벽 가운데 자리는 허공이라)
const glm::vec3 PORTALS[6] = { { 151.0f, 80.3f, -21.0f }, { -23.0f, 80.9f, -1.0f }, { 87.0f, 92.0f, 5.0f },
                               { 117.0f, 72.4f, -49.0f }, { 33.0f, 76.7f, 75.0f }, { 111.0f, 74.7f, -63.0f } };

// 막은 자리 (방 좌표 x, z → x, z, 판 아래 y, 높이). 거리 높이 약 y 67~77. 높이 0 = 천장까지
const std::vector<owb::Wall> WALLS = {
    { { -33, 10 }, { -32, -12 }, 66.3f, 0 }, { { -32, -12 }, { -28, -25 }, 65.8f, 0 },     // 서쪽: 둥근 거리 끝 (밖은 허공)
    { { -28, -25 }, { -20, -36 }, 65.9f, 0 }, { { -20, -36 }, { -5, -47 }, 65.0f, 0 },
    { { -5, -47 }, { 28, -47 }, 69.3f, 0 },                                                // 북쪽: 건물 줄 사이 틈
    { { 84, -71 }, { 126, -71 }, 66.9f, 0 }, { { 126, -71 }, { 126, -29 }, 66.9f, 0 },    // 북동 마당 끝
    { { 126, -29 }, { 161, -29 }, 66.9f, 0 },
    { { 161, -29 }, { 161, 28 }, 72.5f, 0 },                                                // 동쪽 끝 (방 경계. 포털은 PORTALS 로 장벽 안에 두어 구멍이 없다)
    { { 161, 28 }, { 138, 30 }, 72.5f, 0 }, { { 138, 30 }, { 148, 47 }, 72.5f, 0 },       // 남동 건물 사이
    { { 148, 47 }, { 120, 74 }, 67.1f, 0 },
    { { 8, 98 }, { 38, 98 }, 75.8f, 0 },                                                   // 남쪽 골목 1
    { { 46, 90 }, { 68, 90 }, 72.0f, 0 }, { { 58.5f, 66 }, { 58.5f, 90 }, 70.2f, 0 },     // 남쪽 골목 2 + 건물 사이 틈
};

void build() {
    if (!loaded) { loaded = true; city = loadLevelMesh("assets/rooms/12/", "kingsrow"); }
    roomOpen = true;
    roomExtent = 162.0f;        // 원본 x 320m 가 다 들어가게 (기본 89.7). 경계·포털 고리·넘어가기가 이 거리에서
    addLevelCollision(city);
    owi::build(inside, glm::vec3(-165, 40, -120), glm::vec3(165, 165, 155));
    owb::build(WALLS);
    addLevelLights("assets/rooms/12/", "kingsrow");     // 원작 맵의 가로등·실내등 359개 (ow_lights_export.py). 엔진이 가까운 24개를 고른다
}

void draw() {
    drawSkyDome(15);       // 킹스 로우 밤 하늘
    owi::bind(inside, true);
    drawLevelMesh(city, roomToWorld(), 1.0f, 1);
    owi::bind(inside, false);
    owb::draw(WALLS, glm::vec3(0.25f, 0.6f, 1.0f));      // 파랑 진영
}

}  // namespace r12

REGISTER_ROOM(RoomDef{ 12, "KING'S ROW", "rooms/level_mesh.frag", r12::build, nullptr, r12::draw, STYLE_OW, r12::PORTALS, "rooms/room_12_post.glsl" });     // 오버워치 실제 게임 화면 후처리 (rooms/room_12_post.glsl → rooms/ow_post.glsl)
