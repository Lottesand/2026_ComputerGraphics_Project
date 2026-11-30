// 15번 칸: 칼바람 나락. 원작 맵을 실제 크기(1 = 1m)로 옮겼다: 두 기지를 잇는 대각선 얼음 다리(약 165 x 168m)가 하늘에 떠 있다.
//   방 가운데 = 다리 한가운데 (윗면 약 58m). 다리는 (-x, +z) 기지 ↔ (+x, -z) 기지 방향, 기지 단상은 약 67m.
//   그림: tools/bake_level_room.py --room 15 가 OBJ 를 굽고(아래 절벽·바깥 배경·하늘 상자는 잘라냄, 텍스처 512),
//         levelmesh.cpp 가 읽고 그린다. 색 = 텍스처 x 원작 정점 음영 (rooms/level_mesh.frag), 후처리 없음(STYLE_FLAT)
//   구조물: 포탑·억제기·넥서스·우물 포탑·체력 구슬 (lol_structures_export.py → structures.cmesh, 맵과 같은 좌표·구역 설정)
//   충돌: 바닥 판 + 벽 칸으로 구운 보이지 않는 상자 (abyss_col.bin, structures_col.bin). 풀 벽·고드름·얼음 장식·체력 구슬은 충돌 없음
//   바닥 없음(열린 방): 다리 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다 (방을 깬 뒤엔 그 면 너머 방으로)
#include "../cube.h"

namespace r15 {

LevelMesh* abyss = nullptr;
LevelMesh* structures = nullptr;   // 포탑 8, 억제기 2, 넥서스 2, 우물 포탑 2, 체력 구슬 4 (원작 자리 그대로)
bool loaded = false;

void build() {
    if (!loaded) {
        loaded = true;
        abyss = loadLevelMesh("assets/rooms/15/", "abyss");
        structures = loadLevelMesh("assets/rooms/15/", "structures");
    }
    roomOpen = true;
    addLevelCollision(abyss);
    addLevelCollision(structures);
    // 두 기지의 차가운 푸른 불빛 (원작의 분수대 자리 근처)
    localLights.push_back({ glm::vec3(-60.0f, 70.0f, 60.0f), glm::vec3(0.45f, 0.7f, 1.0f) * 2.0f, 22.0f });
    localLights.push_back({ glm::vec3(60.0f, 70.0f, -60.0f), glm::vec3(1.0f, 0.5f, 0.45f) * 2.0f, 22.0f });
}

void draw() {
    glm::mat4 W = roomToWorld();
    drawLevelMesh(abyss, W, 1.0f);
    drawLevelMesh(structures, W, 1.0f);
}

}  // namespace r15

REGISTER_ROOM(RoomDef{ 15, "HOWLING ABYSS", "rooms/level_mesh.frag", r15::build, nullptr, r15::draw, STYLE_FLAT });   // 후처리 없이 원작 화면 그대로
