// 24번 칸: 한국공학대학교 (시흥 정왕동 본 캠퍼스, 낮). 실제 캠퍼스를 1:1 로 옮겼다. 방은 캠퍼스 땅에 딱 맞춘 직사각형 470 x 244m
//   (roomHalfLocal, 둘레 네 길까지). 굽기에서 off 로 방 가운데를 캠퍼스 가운데로 옮겼다 (tools/bake_level_room.py 24)
//   범위: 지도를 반시계 35도 돌려 캠퍼스 긴 축(나침반 125도)을 방 x 축과 나란히. 서쪽(-x) 제1·2기숙사·체육관부터 공학관 A~G·행정동·
//         종합교육관, 동쪽(+x) 끝 산학융합본부·창업보육센터·공학관 P동까지 캠퍼스 땅만 (그 동쪽 창조관·대학본부는 다른 학교라 경계 밖).
//         -z(북)·+z(남) 은 캠퍼스 둘레 길까지. 그 밖(북쪽 공원, 남쪽 공장, 동쪽 다른 학교)은 충돌 없는 배경
//   건물: 브이월드(국토부) 3D 건물 LoD3 (시흥은 LoD4 가 없다), 사진 텍스처. tools/realmap_cfg.py 의 방 24 설정으로
//         tools/vworld3d_fetch.py --room 24 → Blender 배경 tools/vworld3d_to_obj.py -- --room 24 → tools/vworld_ktx_decode.py --room 24 (브라우저)
//         → tools/vworld_ortho.py --room 24 → tools/bake_level_room.py --room 24
//   땅: 브이월드 항공사진 (방 둘레 줌 19 ≈ 0.24m/px, 반경 1.3km 줌 17), 방 안 건물 지붕도 항공사진
//   그림: levelmesh.cpp + rooms/room_24.frag (사진 그대로 + 살짝 언샤프, 눈높이 땅은 보도블록·잔디 결, 옅은 낮 공기). 후처리 STYLE_OW
//   충돌: 땅 판 + 방 안 건물 (ortho_col.bin, vworld_col.bin). 방 밖 배경 건물(vworld_bg)은 충돌 없음
//   벽: 학교 VR 투어 360° 사진 13곳을 벽에 투영 (tools/tuk_vr_pose.py 로 카메라 자리·방향을 풀고 tools/tuk_vr_project.py), 못 본 벽은 드론 사진
//   실내 (tools/tuk_interiors.py, 실내 360° 사진을 상자에 투영, 바깥벽에 문을 뚫었다):
//         체육관 (남쪽 문 → 농구 코트), 종합교육관 1층 도서관·열람실 (앞벽 문 두 개), 제2기숙사 1층 2인실·4인실 (남쪽 문)
//   없는 건물: 제2기숙사 (2017년, 55m) 는 브이월드에 없어 OSM 외곽선으로 세웠다 (tools/tuk_interiors.py MISSING)
//   포털: 벽 가운데는 공중 높이라 닿지 않아서, 빈 땅 위·옥상 위 공중에 띄운 고리 6개 (방 좌표, +x -x +y -y +z -z)
#include "../cube.h"

namespace r24 {

const char* DIR = "assets/rooms/24/";
LevelMesh* ortho = nullptr;
LevelMesh* vworld = nullptr;
LevelMesh* vworldBg = nullptr;
LevelMesh* interior = nullptr;     // 들어갈 수 있는 실내 (체육관): 실내 360° 사진을 상자에 투영, 해·그림자 없이
bool loaded = false;

// 방 반경 (x, 높이, z). 높이는 하늘 (열린 방)
const glm::vec3 HALF(235.0f, 235.0f, 122.0f);
// +x: 동쪽 끝 건물 옆 공중, -x: 서쪽 길 위, +y: 서쪽 체육관 쪽 높이, -y: 가운데 빈터 위, +z: 남쪽 길 위, -z: 북쪽 길 위
const glm::vec3 PORTALS[6] = { { 226.0f, 30.0f, 0.0f }, { -228.0f, 8.0f, 0.0f }, { -135.0f, 82.0f, -100.0f },
                               { 29.0f, 6.0f, -2.0f }, { 0.0f, 8.0f, 108.0f }, { 0.0f, 8.0f, -112.0f } };

void build() {
    if (!loaded) {
        loaded = true;
        ortho = loadLevelMesh(DIR, "ortho");
        vworld = loadLevelMesh(DIR, "vworld");
        vworldBg = loadLevelMesh(DIR, "vworld_bg");
        interior = loadLevelMesh(DIR, "interior");
    }
    roomOpen = true;
    roomHalfLocal = HALF;
    roomExtent = HALF.x;        // 가장 큰 축 (하늘·그림자·격자)
    addLevelCollision(ortho);
    addLevelCollision(vworld);
    addLevelCollision(interior);
    // 방 바닥 외벽 (윗면 y -0.3, 땅 메쉬 바로 밑이라 안 보인다): 테스트가 방 구조물을 다 지우고 빈 방에서 싸울 때 딛는 바닥
    Box floor{ glm::vec3(0.0f, -0.8f, 0.0f), glm::vec3(HALF.x * 2.0f + 2.0f, 1.0f, HALF.z * 2.0f + 2.0f),
               Material{ glm::vec3(0.3f), 0.0f, 1.0f, 0.0f, PAT_PLAIN }, true };
    floor.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(floor);
}

void draw() {
    glm::mat4 W = roomToWorld();
    drawLevelMesh(ortho, W, 0.3f, 0);       // 항공사진에 그늘이 이미 있어 해는 조금만
    drawLevelMesh(vworld, W, 0.3f, 0);
    drawLevelMesh(vworldBg, W, 0.3f, 0);
    drawLevelMesh(interior, W, 0.0f, 0);    // 실내 사진엔 조명이 이미 있다 (지붕 그림자도 받지 않게)
}

}  // namespace r24

REGISTER_ROOM(RoomDef{ 24, "KOREA TECH", "rooms/room_24.frag", r24::build, nullptr, r24::draw, STYLE_OW, r24::PORTALS });
