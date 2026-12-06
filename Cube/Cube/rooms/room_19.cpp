// 19번 칸: 오버워치 일리오스 우물 (저녁). 원작 섬망 맵을 실제 크기(1 = 1m)로 옮겼다: 가운데 우물(바닥 없는 구덩이)을 두른 그리스풍 광장.
//   원본: ow_map_export.py → ow_crop_obj.py --room 19 (원본 x -303~-127, z -113~63 만) →
//         ow_decimate_obj.py --room 19 (UV 이음매를 지키며 삼각형 줄이기) → bake_level_room.py --room 19 (원본 + (215, 60, 25) = 방 좌표, 바닥 약 y 60)
//   그림: 노을 햇빛 + 그림자 + 하늘·땅 반구 빛 + 노멀맵 + 발광 (rooms/level_mesh.frag 조명 방식 2), 후처리 STYLE_OW
//   빛: 원작 .owmap 조명 그대로 점광원 (tools/ow_lights_export.py --room 19 → ilios_lights.bin)
//   하늘: 저녁 하늘 돔 (level_mesh.frag 무늬 16: 파란 하늘, 주황·분홍 노을, 해, 새털구름, 아래는 바다빛)
//   우물: 원작처럼 떨어지면 끝 → 우리 방은 바닥이 없어(열린 방) 하늘 반대쪽에서 다시 떨어진다. 적도 떨어지면 처치로 친다 (우물은 막지 않는다)
//   장벽: 광장 가장자리가 허공·절벽으로 뚫린 곳(북서 절벽, 서·남·북·동 끝)을 오버워치 출발 지점 문 장벽(빨강)으로 막았다 (rooms/ow_barrier.h)
#include "../cube.h"
#include "ow_barrier.h"

namespace r19 {

LevelMesh* ilios = nullptr;
bool loaded = false;
// 포털 6개 (방 좌표, +x -x +y -y +z -z): 장벽 안 광장·골목 위 빈 하늘 (벽 가운데 자리는 절벽 밖 허공이라)
const glm::vec3 PORTALS[6] = { { 70.0f, 75.2f, -58.0f }, { -78.0f, 75.5f, 70.0f }, { -14.0f, 91.1f, 32.0f },
                               { 38.0f, 75.3f, -12.0f }, { -48.0f, 60.7f, 56.0f }, { 24.0f, 77.1f, -24.0f } };

// 막은 자리 (방 좌표 x, z → x, z, 판 아래 y, 높이). 광장 높이 약 y 55~62. 높이 0 = 천장까지, 포털은 장벽 안 (PORTALS)
const std::vector<owb::Wall> WALLS = {
    { { 50.5f, -88 }, { 43, -79.5f }, 56.2f, 0 }, { { 43, -79.5f }, { 33, -64.5f }, 57.5f, 0 },   // 북서 절벽 (아래는 바위·바다)
    { { 33, -64.5f }, { 22, -49.5f }, 56.2f, 0 }, { { 22, -49.5f }, { 23, -32 }, 53.6f, 0 },
    { { 23, -32 }, { 13, -27 }, 57.6f, 0 }, { { 13, -27 }, { 3, -21 }, 55.9f, 0 },
    { { 3, -21 }, { -9.5f, -12 }, 56.5f, 0 }, { { -9.5f, -12 }, { -19.5f, -1 }, 57.9f, 0 },
    { { -19.5f, -1 }, { -32, 9 }, 53.8f, 0 }, { { -32, 9 }, { -42, 19 }, 52.5f, 0 },
    { { -42, 19 }, { -59.5f, 22 }, 52.5f, 0 }, { { -59.5f, 22 }, { -88, 43 }, 54.4f, 0 },
    { { -88, 43 }, { -88, 87 }, 53.7f, 0 }, { { -88, 87 }, { 8, 87 }, 55.3f, 0 },            // 서쪽·남쪽 끝 (방 경계. 포털은 PORTALS 로 장벽 안에)
    { { 50.5f, -88 }, { 88, -88 }, 53.6f, 0 }, { { 88, -88 }, { 88, -40 }, 53.6f, 0 },      // 북쪽·동쪽 끝 (방 경계)
};

void build() {
    if (!loaded) { loaded = true; ilios = loadLevelMesh("assets/rooms/19/", "ilios"); }
    roomOpen = true;
    addLevelCollision(ilios);
    owb::build(WALLS);
    addLevelLights("assets/rooms/19/", "ilios");        // 원작 맵 조명 191개 (ow_lights_export.py)
}

void draw() {
    drawSkyDome(16);       // 일리오스 저녁 하늘
    drawLevelMesh(ilios, roomToWorld(), 1.0f, 2);
    owb::draw(WALLS, glm::vec3(1.0f, 0.3f, 0.22f));      // 빨강 진영
}

}  // namespace r19

REGISTER_ROOM(RoomDef{ 19, "ILIOS WELL", "rooms/level_mesh.frag", r19::build, nullptr, r19::draw, STYLE_OW, r19::PORTALS, "rooms/room_19_post.glsl" });     // 오버워치 실제 게임 화면 후처리 (rooms/room_19_post.glsl → rooms/ow_post.glsl)
