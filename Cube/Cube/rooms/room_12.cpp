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
//   바닥 없음(열린 방): 잘린 가장자리 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다
#include "../cube.h"

namespace r12 {

LevelMesh* city = nullptr;
bool loaded = false;

void build() {
    if (!loaded) { loaded = true; city = loadLevelMesh("assets/rooms/12/", "kingsrow"); }
    roomOpen = true;
    roomExtent = 162.0f;        // 원본 x 320m 가 다 들어가게 (기본 89.7). 경계·포털 고리·넘어가기가 이 거리에서
    addLevelCollision(city);
    addLevelLights("assets/rooms/12/", "kingsrow");     // 원작 맵의 가로등·실내등 359개 (ow_lights_export.py). 엔진이 가까운 24개를 고른다
}

void draw() {
    drawSkyDome(15);       // 킹스 로우 밤 하늘
    drawLevelMesh(city, roomToWorld(), 1.0f, 1);
}

}  // namespace r12

REGISTER_ROOM(RoomDef{ 12, "KING'S ROW", "rooms/level_mesh.frag", r12::build, nullptr, r12::draw, STYLE_OW });     // 오버워치 후처리 (AO·블룸·톤·색 보정·FXAA, composite_fragment.glsl owMain)
