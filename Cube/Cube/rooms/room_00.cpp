// 0번 칸: 마크 지옥 (기획 13번). 마인크래프트 네더를 블록 1개 = 1m 그대로 옮겼다: 네더 요새를 가운데 둔 176 x 176m, 높이 128m 블록 동굴.
//   원본: tools/mc_nether_export.py --crop 128 128 88 --cap 이 만든 네더 지형 OBJ (용암 호수, 소울 샌드 골짜기, 요새 다리, 발광석, 기반암 바닥·천장).
//   그림: tools/bake_level_room.py --room 0 이 같은 블록·같은 밝기로 맞닿은 면을 큰 사각형으로 합쳐 굽고(삼각형 약 47만),
//         levelmesh.cpp 가 읽고 그린다. 색 = 16px 블록 텍스처(픽셀 그대로) x 원작 면 음영·블록 빛 (rooms/level_mesh.frag),
//         해는 쓰지 않는다 (동굴이라 원작처럼 블록 빛만). 후처리 없음(STYLE_FLAT)
//   하늘: 붉은 연기와 불티 (level_mesh.frag 무늬 14). 닫힌 동굴이라 거의 안 보이지만 틈이나 먼 곳 뒤로 비친다
//   충돌: 블록 점유(occupancy.npy)로 만든 꽉 찬 상자 + 바깥 두께 3m 벽 (겉면만 막으면 천장 아래로 치고 올라가 바위 속으로 들어간다)
//   닫힌 동굴: 잘린 단면을 지나던 통로·천장 틈은 바깥에 세운 네더랙·기반암 면으로 막혔다 (mc_nether_export.py --cap).
//   방 크기 176 x 128 x 176 블록 (방 좌표 x·z ±88, y 25~153).
//   포털: 벽에 붙지 않게 동굴 안 빈 공중에 띄운 고리 6개 (벽에서 12m 이상, 반지름 4m 안이 다 빈 곳, 큰 동굴과 이어진 곳).
//         python tools/find_portal_spots.py --room 0 이 찾은 자리. 다른 방에서 넘어오면 그 고리 앞에 선다
#include "../cube.h"

namespace r00 {

LevelMesh* nether = nullptr;
// 포털 6개 (방 좌표, +x -x +y -y +z -z). 위는 천장 밑, 아래는 용암 바다 위 공중
const glm::vec3 PORTALS[6] = { { 75.5f, 115.5f, 9.5f }, { -75.5f, 80.5f, -7.5f }, { -34.5f, 140.5f, -11.5f },
                               { -0.5f, 61.5f, 22.5f }, { 2.5f, 83.5f, 75.5f }, { -0.5f, 97.5f, -64.5f } };
bool loaded = false;

void build() {
    if (!loaded) { loaded = true; nether = loadLevelMesh("assets/rooms/00/", "nether"); }
    roomOpen = true;
    addLevelCollision(nether);
}

void draw() {
    drawSkyDome(14);       // 붉은 지옥 하늘 (level_mesh.frag 무늬 14)
    drawLevelMesh(nether, roomToWorld(), 0.0f);
}

}  // namespace r00

REGISTER_ROOM(RoomDef{ 0, "NETHER", "rooms/level_mesh.frag", r00::build, nullptr, r00::draw, STYLE_FLAT, r00::PORTALS });   // 후처리 없이 원작 화면 그대로
