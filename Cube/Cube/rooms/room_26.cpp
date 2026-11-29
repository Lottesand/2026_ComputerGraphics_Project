// 26번 칸: 데모 경기장. 방 모듈 견본 (ROOMS.md)
#include "../cube.h"

static void build() {
    // 외벽: 바닥만 밝은 타일. 바닥(면 3)을 뺀 다섯 면에는 기본 구조물을 세운다
    const Theme& t = THEMES[0];
    std::mt19937 r(7919u * 26u + 13u);
    addRoomShell(t.wall, M_FLOOR.color);
    for (int f = 0; f < 6; ++f)
        if (f != 3) addFaceProps(f, r, t);

    // 난간
    addBox({ 0, 0.6f, -22.5f }, { 46, 1.2f, 1 }, M_CONCRETE);
    addBox({ 0, 0.6f, 22.5f }, { 46, 1.2f, 1 }, M_CONCRETE);
    addBox({ -22.5f, 0.6f, 0 }, { 1, 1.2f, 46 }, M_CONCRETE);
    addBox({ 22.5f, 0.6f, 0 }, { 1, 1.2f, 46 }, M_CONCRETE);

    // 높은 벽 + 네온 띠
    addBox({ -12, 2.5f, -6 }, { 0.8f, 5, 10 }, M_CONCRETE);
    addBox({ -11.58f, 4.3f, -6 }, { 0.04f, 0.1f, 9.6f }, M_NEON, false);
    addBox({ 12, 2.5f, 8 }, { 0.8f, 5, 8 }, M_CONCRETE);
    addBox({ 11.58f, 4.3f, 8 }, { 0.04f, 0.1f, 7.6f }, M_NEON, false);
    addBox({ -4, 2.5f, -15 }, { 10, 5, 0.8f }, M_CONCRETE);
    addBox({ -4, 4.3f, -14.58f }, { 9.6f, 0.1f, 0.04f }, M_NEON, false);

    // 퍼걸러: 기둥 + 들보 + 살 → 줄무늬 그림자
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            addBox({ sx * 10.0f, 3.5f, sz * 10.0f }, { 1, 7, 1 }, M_CONCRETE);
    addBox({ 0, 7.2f, -10 }, { 21, 0.4f, 0.6f }, M_DARK);
    addBox({ 0, 7.2f, 10 }, { 21, 0.4f, 0.6f }, M_DARK);
    for (float x = -9.6f; x <= 9.7f; x += 1.2f)
        addBox({ x, 7.55f, 0 }, { 0.3f, 0.3f, 20.6f }, M_DARK);

    // 상자
    addBox({ -5, 0.6f, 3 }, glm::vec3(1.2f), M_CRATE);
    addBox({ -3.75f, 0.6f, 3.2f }, glm::vec3(1.2f), M_CRATE);
    addBox({ -4.4f, 1.8f, 3.1f }, glm::vec3(1.2f), M_CRATE);
    addBox({ 6, 0.75f, -4 }, glm::vec3(1.5f), M_CRATE);
    addBox({ 7.3f, 0.5f, -5 }, glm::vec3(1.0f), M_CRATE);
    addBox({ 3, 0.6f, 10 }, glm::vec3(1.2f), M_CRATE);
    addBox({ -8, 0.6f, 12 }, glm::vec3(1.2f), M_CRATE);
    addBox({ 16, 0.75f, 14 }, glm::vec3(1.5f), M_CRATE);

    // 엄폐 벽
    addBox({ -6, 0.6f, 7 }, { 4, 1.2f, 0.4f }, M_CONCRETE);
    addBox({ 5, 0.6f, 4 }, { 0.4f, 1.2f, 4 }, M_CONCRETE);
    addBox({ 0, 0.6f, -6 }, { 5, 1.2f, 0.4f }, M_CONCRETE);
    addBox({ -15, 0.6f, 6 }, { 0.4f, 1.2f, 5 }, M_CONCRETE);

    // 계단 + 단상
    addBox({ 15, 1.25f, -12 }, { 8, 2.5f, 8 }, M_CONCRETE);
    for (int i = 0; i < 5; ++i) {
        float h = (i + 1) * 0.5f;
        addBox({ 7.4f + 0.8f * i, h * 0.5f, -12 }, { 0.8f, h, 3 }, M_CONCRETE);
    }
    addBox({ 15, 2.52f, -7.98f }, { 8, 0.06f, 0.06f }, M_NEON, false);
    addBox({ 15, 3.1f, -15.5f }, { 6, 1.2f, 0.4f }, M_CONCRETE);

    // 네온 띠마다 점광원
    for (glm::vec3 p : { glm::vec3(-11.0f, 4.3f, -6), glm::vec3(11.0f, 4.3f, 8), glm::vec3(-4, 4.3f, -14.0f), glm::vec3(15, 2.6f, -7.4f) })
        localLights.push_back({ p, M_NEON.color * 2.5f, 13.0f });
}

REGISTER_ROOM(RoomDef{ 26, "ARENA", "rooms/room_26.frag", build });
