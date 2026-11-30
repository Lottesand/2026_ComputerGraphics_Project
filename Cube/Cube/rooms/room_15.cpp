// 15번 칸: 칼바람 나락. 원작 맵을 실제 크기(1 = 1m)로 옮겼다: 두 기지를 잇는 대각선 얼음 다리(약 165 x 168m)가 하늘에 떠 있다.
//   방 가운데 = 다리 한가운데 (윗면 약 58m). 다리는 (-x, +z) 기지 ↔ (+x, -z) 기지 방향, 기지 단상은 약 67m.
//   그림: tools/bake_level_room.py --room 15 가 OBJ 를 굽고(아래 절벽·바깥 배경·하늘 상자는 잘라냄, 텍스처 512),
//         levelmesh.cpp 가 읽고 그린다. 색 = 텍스처 x 원작 정점 음영 (rooms/level_mesh.frag), 후처리 없음(STYLE_FLAT)
//   하늘: 원작은 위에서 내려다보는 카메라라 하늘이 없다 → 칼바람 분위기의 하늘 돔을 셰이더로 그린다 (level_mesh.frag 무늬 13:
//         차가운 남색, 눈구름, 옅은 오로라, 지평선 아래는 어두운 나락). 카메라를 감싸는 구라 늘 맨 뒤
//   구조물: 포탑·억제기·넥서스·우물 포탑 (lol_structures_export.py → structures.cmesh, 맵과 같은 좌표·구역 설정)
//   체력 구슬: 원작에선 파티클이라 메쉬가 없어 넣지 않았다
//   충돌: 바닥 판 + 벽 칸으로 구운 보이지 않는 상자 (abyss_col.bin, structures_col.bin). 풀 벽·고드름·얼음 장식은 충돌 없음
//   바닥 없음(열린 방): 다리 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다 (이 방에서 땅을 밟은 뒤 방을 깼으면 그 면 너머 방으로)
#include "../cube.h"

namespace r15 {

LevelMesh* abyss = nullptr;
LevelMesh* structures = nullptr;   // 포탑 8, 억제기 2, 넥서스 2, 우물 포탑 2 (원작 자리 그대로)
Mesh sphereMesh;                   // 하늘 돔 (반지름 1 구)
bool loaded = false;

const float SKY_R = 300.0f;         // 하늘 돔 반지름 (보이는 거리 360m 안)

// 위도·경도로 나눈 구. 정점: 위치, 법선, 부드러운 법선 (uploadMesh 형식)
Mesh buildSphere(int rings, int segs) {
    std::vector<float> d;
    auto P = [&](int i, int j) {
        float th = PI * i / rings, ph = 2.0f * PI * j / segs;
        return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
    };
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < segs; ++j) {
            glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
            for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
        }
    return uploadMesh(d);
}

void build() {
    if (!loaded) {
        loaded = true;
        abyss = loadLevelMesh("assets/rooms/15/", "abyss");
        structures = loadLevelMesh("assets/rooms/15/", "structures");
        sphereMesh = buildSphere(16, 24);
    }
    roomOpen = true;
    addLevelCollision(abyss);
    addLevelCollision(structures);
    // 두 기지의 불빛 (파랑 / 빨강)
    localLights.push_back({ glm::vec3(-60.0f, 70.0f, 60.0f), glm::vec3(0.45f, 0.7f, 1.0f) * 2.0f, 22.0f });
    localLights.push_back({ glm::vec3(60.0f, 70.0f, -60.0f), glm::vec3(1.0f, 0.5f, 0.45f) * 2.0f, 22.0f });
}

void draw() {
    glm::mat4 W = roomToWorld();
    if (!shadowPass) {
        // 하늘 돔: 카메라를 감싸는 구. 깊이를 쓰지도 보지도 않고 맨 먼저 그려 늘 맨 뒤 (이 방은 보이는 상자가 없다)
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        drawMesh(sphereMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(SKY_R)),
                 Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 13 });
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }
    drawLevelMesh(abyss, W, 1.0f);
    drawLevelMesh(structures, W, 1.0f);
}

}  // namespace r15

REGISTER_ROOM(RoomDef{ 15, "HOWLING ABYSS", "rooms/level_mesh.frag", r15::build, nullptr, r15::draw, STYLE_FLAT });   // 후처리 없이 원작 화면 그대로
