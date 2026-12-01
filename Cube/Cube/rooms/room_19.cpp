// 19번 칸: 오버워치 일리오스 우물 (저녁). 원작 섬망 맵을 실제 크기(1 = 1m)로 옮겼다: 가운데 우물(바닥 없는 구덩이)을 두른 그리스풍 광장.
//   원본: ow_map_export.py → ow_crop_obj.py --room 19 (원본 x -303~-127, z -113~63 만) →
//         ow_decimate_obj.py --room 19 (UV 이음매를 지키며 삼각형 줄이기) → bake_level_room.py --room 19 (원본 + (215, 60, 25) = 방 좌표, 바닥 약 y 60)
//   그림: 노을 햇빛 + 그림자 + 하늘·땅 반구 빛 + 노멀맵 + 발광 (rooms/level_mesh.frag 조명 방식 2), 후처리 STYLE_OW
//   빛: 원작 .owmap 조명 그대로 점광원 (tools/ow_lights_export.py --room 19 → ilios_lights.bin)
//   하늘: 저녁 하늘 돔 (level_mesh.frag 무늬 16: 파란 하늘, 주황·분홍 노을, 해, 새털구름, 아래는 바다빛)
//   우물: 원작처럼 떨어지면 끝 → 우리 방은 바닥이 없어(열린 방) 하늘 반대쪽에서 다시 떨어진다. 적도 떨어지면 처치로 친다
#include "../cube.h"

namespace r19 {

LevelMesh* ilios = nullptr;
bool loaded = false;

void build() {
    if (!loaded) { loaded = true; ilios = loadLevelMesh("assets/rooms/19/", "ilios"); }
    roomOpen = true;
    addLevelCollision(ilios);
    addLevelLights("assets/rooms/19/", "ilios");        // 원작 맵 조명 191개 (ow_lights_export.py)
}

void draw() {
    drawSkyDome(16);       // 일리오스 저녁 하늘
    drawLevelMesh(ilios, roomToWorld(), 1.0f, 2);
}

}  // namespace r19

REGISTER_ROOM(RoomDef{ 19, "ILIOS WELL", "rooms/level_mesh.frag", r19::build, nullptr, r19::draw, STYLE_OW });     // 오버워치 후처리 (AO·블룸·톤·색 보정·FXAA, composite_fragment.glsl owMain)
