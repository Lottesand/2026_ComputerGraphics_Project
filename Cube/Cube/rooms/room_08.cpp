// 8번 칸: 도서관 프랙탈 구조 (바스콘셀로스 도서관 모티프)
// 밝은 유리 지붕 아트리움. 세이지색 철골 기둥과 유리 바닥 층이 네 벽을 따라 쌓이고, 책장 블록이 층층이 떠 있다.
// "프랙탈": 같은 책장 블록이 크기만 바뀌어 반복된다 — 천장에서 매달린 24m → 12m → 6m 샹들리에,
// 모서리 탑 18m → 8m → 책 더미, 벽 갤러리 8m, 다리 밑 8m. 가운데에는 고래 뼈가 매달려 있다.
#include "../cube.h"

static Model *mShelf, *mCase, *mTable, *mLadder, *mStack, *mLamp, *mTrolley, *mWhale;

static const Material STEEL{ glm::vec3(0.42f, 0.56f, 0.45f), 0.35f, 48.0f, 0.0f, PAT_PLAIN };
static const Material GLASS{ glm::vec3(0.6f, 0.86f, 0.76f), 1.0f, 128.0f, 0.12f, PAT_PLAIN };
static const Material PLATE{ glm::vec3(0.93f, 0.93f, 0.9f), 0.1f, 8.0f, 0.2f, PAT_PLAIN };
static const Material TAG_RED{ glm::vec3(0.85f, 0.2f, 0.15f), 0.1f, 8.0f, 0.3f, PAT_PLAIN };
static const Material TAG_TEAL{ glm::vec3(0.1f, 0.62f, 0.55f), 0.1f, 8.0f, 0.3f, PAT_PLAIN };
static const Material CABLE{ glm::vec3(0.15f, 0.16f, 0.17f), 0.3f, 32.0f, 0.0f, PAT_PLAIN };

const float LV = 14.0f;         // 갤러리 층 높이
const int NL = 5;               // 갤러리 층 수
const float TOP = LV * NL + 2;  // 기둥 꼭대기

static void glass(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, GLASS, true };
    b.glassy = true;
    localBoxes.push_back(b);
}

static glm::mat4 place(glm::vec3 p, float yawDeg, glm::vec3 s) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), p);
    m = glm::rotate(m, glm::radians(yawDeg), glm::vec3(0, 1, 0));
    return glm::scale(m, s);
}

// 모델 앞(+z)이 d 쪽을 보게 하는 각도
static float yawTo(glm::vec3 d) { return glm::degrees(atan2f(d.x, d.z)); }

// 책장 블록 (모델 8 x 8 x 5.2m). cube 면 한 변 s 인 정육면체로 늘린다 (프랙탈용)
static void shelf(glm::vec3 base, float s, float yaw, bool cube) {
    float k = s / 8.0f;
    addModel(mShelf, place(base, yaw, glm::vec3(k, k, cube ? s / 5.22f : k)), modelMaterial(), true);
}

static void lamp(glm::vec3 top) {
    addModel(mLamp, place(top - glm::vec3(0, 1.2f, 0), 0.0f, glm::vec3(1.0f)), modelMaterial(), false);
    localLights.push_back({ top - glm::vec3(0, 1.5f, 0), glm::vec3(1.0f, 0.82f, 0.6f) * 2.2f, 16.0f });
}

// 천장에서 아래로 매달린 프랙탈: 블록 아래 네 귀퉁이에 반 크기 블록이 줄에 매달린다
static void hang(glm::vec3 top, float s, int depth, float yaw) {
    glm::vec3 base = top - glm::vec3(0, s, 0);
    shelf(base, s, yaw, true);
    if (depth == 0) return;
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 1.0f : -1.0f, oz = (i & 2) ? 1.0f : -1.0f;
        glm::vec3 ct = base + glm::vec3(ox * 0.45f * s, -0.25f * s, oz * 0.45f * s);
        addBox(ct + glm::vec3(0, 0.125f * s, 0), glm::vec3(0.12f, 0.25f * s, 0.12f), CABLE, false);
        hang(ct, s * 0.5f, depth - 1, yaw + 90.0f);
    }
}

// 바닥에서 위로 쌓이는 프랙탈 탑: 블록 위 네 귀퉁이에 작은 블록, 그 위에 책 더미
static void tower(glm::vec3 base, float s, int depth, float yaw) {
    if (depth < 0) {
        float k = s / 0.6f;
        addModel(mStack, place(base, yaw, glm::vec3(k)), modelMaterial(), true);
        return;
    }
    shelf(base, s, yaw, true);
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 1.0f : -1.0f, oz = (i & 2) ? 1.0f : -1.0f;
        tower(base + glm::vec3(ox * 0.28f * s, s, oz * 0.28f * s), s * 0.45f, depth - 1, yaw + 90.0f * (i + 1));
    }
}

// 벽 하나를 따라 쌓인 갤러리. d = 벽 방향(바깥), 깊이는 방 중심에서 벽 쪽으로
static void gallery(glm::vec3 d) {
    glm::vec3 t(-d.z, 0, d.x), ad = glm::abs(d), at = glm::abs(t);
    auto P = [&](float depth, float along, float y) { return d * depth + t * along + glm::vec3(0, y, 0); };
    auto S = [&](float sd, float sa, float sy) { return ad * sd + at * sa + glm::vec3(0, sy, 0); };
    float in = yawTo(-d);

    for (int k = 0; k < 10; ++k) {          // 기둥 두 줄 + 안쪽 기둥의 번호판
        float a = -54.0f + 12.0f * k;
        addBox(P(57, a, TOP * 0.5f), S(0.9f, 0.9f, TOP), STEEL);
        addBox(P(71, a, TOP * 0.5f), S(0.9f, 0.9f, TOP), STEEL);
        for (int L = 1; L <= NL; ++L) {
            addBox(P(56.5f, a, L * LV + 2.4f), S(0.08f, 0.85f, 0.45f), PLATE, false);
            addBox(P(56.48f, a, L * LV + 2.75f), S(0.08f, 0.85f, 0.1f), (k + L) % 3 ? TAG_RED : TAG_TEAL, false);
        }
    }
    for (int L = 1; L <= NL; ++L) {
        float y = L * LV;
        glass(P(62, 0, y), S(18, 108, 0.3f));                      // 유리 바닥
        for (float dep : { 53.2f, 57.0f, 71.0f })                   // 철골 보
            addBox(P(dep, 0, y - 0.35f), S(0.35f, 108, 0.5f), STEEL);
        for (auto [a0, a1] : { std::pair{ -54.0f, -26.0f }, std::pair{ -22.0f, 22.0f }, std::pair{ 26.0f, 54.0f } }) {   // 난간 (다리 자리 비움)
            float c = (a0 + a1) * 0.5f, len = a1 - a0;
            glass(P(53.3f, c, y + 0.7f), S(0.1f, len, 1.1f));
            addBox(P(53.3f, c, y + 1.3f), S(0.14f, len, 0.08f), STEEL);
        }
        for (int i = 0; i < 9; ++i)                                 // 책장 블록: 칸마다 꽉 차게 (11m)
            shelf(P(64, -48.0f + 12.0f * i, y + 0.15f), 11.0f, in, false);
    }
    for (int i = 0; i < 9; ++i)                                     // 1층: 갤러리 아래 낮은 나무 책장
        addModel(mCase, place(P(64, -48.0f + 12.0f * i, 0), in, glm::vec3(1.0f)), modelMaterial(), true);
    for (int i = 0; i < 5; ++i) lamp(P(55, -48.0f + 24.0f * i, LV - 0.4f));
    addModel(mLadder, place(P(56.2f, 36, 0), in, glm::vec3(2.8f)), modelMaterial(), false);   // 1층 갤러리까지 닿는 사다리
}

// 아트리움을 가로지르는 유리 다리. axis 0 = x 방향, 2 = z 방향
static void bridge(int axis, float off, float y) {
    glm::vec3 c(0, y, 0), s(3.0f, 0.3f, 3.0f);
    int other = 2 - axis;
    c[other] = off;
    s[axis] = 106.0f;
    glass(c, s);
    for (float side : { -1.6f, 1.6f }) {
        glm::vec3 bc = c, bs = s;
        bc[other] += side; bs[other] = 0.3f; bs.y = 0.5f; bc.y -= 0.35f;
        addBox(bc, bs, STEEL);
        glm::vec3 rc = c, rs = s;
        rc[other] += side; rs[other] = 0.1f; rs.y = 1.1f; rc.y += 0.7f;
        glass(rc, rs);
        rc.y += 0.6f; rs.y = 0.08f; rs[other] = 0.14f;
        addBox(rc, rs, STEEL);
    }
    for (float a = -45.0f; a <= 45.0f; a += 15.0f) {
        glm::vec3 p = c;
        p[axis] = a;
        lamp(p - glm::vec3(0, 0.45f, 0));
    }
    for (float a : { -14.0f, 14.0f }) {     // 다리 밑에 매달린 책장 블록
        glm::vec3 p = c;
        p[axis] = a;
        glm::vec3 face(0.0f);
        face[other] = off > 0 ? -1.0f : 1.0f;
        shelf(p - glm::vec3(0, 8.6f, 0), 8.0f, yawTo(face), false);
    }
}

static void build() {
    mShelf = loadModel("assets/rooms/08/", "shelf_block");
    mCase = loadModel("assets/rooms/08/", "ground_bookcase");
    mTable = loadModel("assets/rooms/08/", "reading_table");
    mLadder = loadModel("assets/rooms/08/", "rolling_ladder");
    mStack = loadModel("assets/rooms/08/", "book_stack");
    mLamp = loadModel("assets/rooms/08/", "pendant_lamp");
    mTrolley = loadModel("assets/rooms/08/", "book_trolley");
    mWhale = loadModel("assets/rooms/08/", "whale");

    // 외벽: 밝은 콘크리트. 천장은 유리 지붕(무늬 8), 벽 위쪽은 유리창(무늬 9)
    addRoomShell(glm::vec3(0.86f, 0.86f, 0.82f), glm::vec3(0.6f, 0.58f, 0.54f));
    for (Box& b : localBoxes) {
        if (b.shellDir == glm::vec3(0, 1, 0)) { b.mat.pattern = 8; b.mat.tex = -1; }
        else if (b.shellDir.y == 0.0f) { b.mat.pattern = 9; b.mat.tex = -1; b.mat.color = glm::vec3(0.8f, 0.8f, 0.76f); }
    }

    for (glm::vec3 d : { glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1) })
        gallery(d);
    bridge(2, -24.0f, 2 * LV);
    bridge(2, 24.0f, 2 * LV);
    bridge(0, -24.0f, 3 * LV);
    bridge(0, 24.0f, 3 * LV);

    // 천장 샹들리에 프랙탈 24 → 12 → 6m. 맨 위 블록은 지붕에 줄 네 가닥
    const float ceil = ROOM_HALF * 2.0f, top = 150.0f;
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 10.0f : -10.0f, oz = (i & 2) ? 10.0f : -10.0f;
        addBox({ ox, (top + ceil) * 0.5f, oz }, { 0.15f, ceil - top, 0.15f }, CABLE, false);
    }
    hang({ 0, top, 0 }, 24.0f, 2, 45.0f);

    // 모서리 탑 18 → 8m → 책 더미
    for (int i = 0; i < 4; ++i) {
        float sx = (i & 1) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f;
        tower({ sx * 72.0f, 0, sz * 72.0f }, 18.0f, 1, yawTo({ -sx, 0, -sz }));
    }

    // 고래 뼈: 5층 높이 철골 보 두 개에 매달림
    for (float x : { -10.0f, 10.0f }) {
        addBox({ x, 5 * LV - 0.4f, 0 }, { 0.8f, 1.2f, 106.0f }, STEEL);
        for (float z : { -3.0f, 3.0f }) addBox({ x, 64.0f + (5 * LV - 64.0f) * 0.5f, z }, { 0.1f, 5 * LV - 64.0f, 0.1f }, CABLE, false);
    }
    addModel(mWhale, place({ 0, 55.0f, 0 }, 0.0f, glm::vec3(1.0f)), modelMaterial(), false);
    Box spine{ { 0, 61.0f, 0 }, { 30.0f, 3.0f, 3.0f }, M_DARK, true };     // 줄을 걸 수 있는 등뼈 (보이지 않는 충돌)
    spine.hidden = true;
    localBoxes.push_back(spine);

    // 1층 전투 구역: 낮은 책장 두 겹(엄폐), 열람 책상, 북카트, 책 더미
    const float PI = 3.14159265f;
    for (int i = 0; i < 8; ++i) {
        float a = (i + 0.5f) * PI / 4.0f;
        glm::vec3 p(cosf(a) * 13.0f, 0, sinf(a) * 13.0f);
        addModel(mCase, place(p, glm::degrees(-a), glm::vec3(1.0f)), modelMaterial(), true);
        if (i % 2 == 0) addModel(mStack, place(p + glm::vec3(0, 2.36f, 0), glm::degrees(a), glm::vec3(1.0f)), modelMaterial(), false);
    }
    for (int i = 0; i < 12; ++i) {
        float a = i * PI / 6.0f;
        addModel(mCase, place({ cosf(a) * 27.0f, 0, sinf(a) * 27.0f }, glm::degrees(-a), glm::vec3(1.0f)), modelMaterial(), true);
    }
    for (int i = 0; i < 4; ++i) {
        float a = i * PI / 2.0f;
        addModel(mTable, place({ cosf(a) * 20.0f, 0, sinf(a) * 20.0f }, glm::degrees(-a), glm::vec3(1.0f)), modelMaterial(), true);
        float b = a + PI / 4.0f;
        addModel(mTrolley, place({ cosf(b) * 34.0f, 0, sinf(b) * 34.0f }, glm::degrees(b), glm::vec3(1.0f)), modelMaterial(), true);
        addModel(mStack, place({ cosf(b) * 20.0f, 0, sinf(b) * 20.0f }, glm::degrees(a), glm::vec3(1.6f)), modelMaterial(), true);
    }
}

REGISTER_ROOM(RoomDef{ 8, "FRACTAL LIBRARY", "rooms/room_08.frag", build, nullptr, nullptr, STYLE_REAL });
