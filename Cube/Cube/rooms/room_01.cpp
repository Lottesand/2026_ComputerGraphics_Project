// 1번 칸: 우주 정거장. 상자만으로 잡은 블록아웃
// 바닥(0~20m): 격납고 갑판. 착륙장 2곳, 화물 컨테이너 더미, 연료 탱크, 바닥에 누운 고장 모듈.
// 가운데(20~80m): 가운데 허브(팔각 코어 y 24~72, 고리 갑판 y 40), 사방으로 뻗은 여압 모듈(윗면 y 40)과
//   벽 쪽으로 뻗는 도킹 트러스, 태양 전지판 날개(y 58 / 66, 밟을 수 있는 판), 떠다니는 화물 포드 30개.
// 위(80m~): 왼쪽 위(-x,-z) 큰 정거장 덩어리(y 105~135), 허브 안테나 돛대, 천장 트러스 격자, 위성 발판.
// 오르는 길: 발사 갠트리 두 곳 (40,-40)·(-40,40) 나선 계단 → 다리 → 모듈 윗면(y 40), 허브 코어 둘레 계단 → 코어 꼭대기(y 72)
#include "blockout.h"

// 오르기용 나선: 한 바퀴 perTurn 칸(4의 배수), 칸마다 0.8m 이하로 오른다. 마지막 칸은 축 방향이라 가운데로 곧은 통로를 깐다
static void climb(float x, float z, float r, float y0, float y1, float step, const Material& m, int perTurn, const Material* core) {
    int q = perTurn / 4;
    int n = (int)ceilf((y1 - y0) / 0.8f);
    n = ((n - 1 + q - 1) / q) * q + 1;
    float da = 2.0f * PI / perTurn;
    for (int i = 0; i < n; ++i) {
        float a = i * da, y = y0 + (y1 - y0) * (i + 1) / n;
        bo::box({ x + cosf(a) * r, y - 0.4f, z + sinf(a) * r }, { step, 0.8f, step }, m);
    }
    float a = (n - 1) * da;
    glm::vec3 e{ x + cosf(a) * r, y1, z + sinf(a) * r }, c{ x, y1, z };
    glm::vec3 hs{ step * 0.5f, 0.0f, step * 0.5f };
    bo::span(glm::min(c, e) - hs - glm::vec3(0, 0.8f, 0), glm::max(c, e) + hs, m);
    if (core) bo::column(x, z, y0, y1 - 0.8f, (r - step * 0.5f) * 1.4f, *core);
}

// 팔각 기둥 (상자 셋): 가운데 (x, z), y0 ~ y1, 지름 w
static void octo(float x, float z, float y0, float y1, float w, const Material& m) {
    float y = (y0 + y1) * 0.5f, h = y1 - y0;
    bo::box({ x, y, z }, { w, h, w * 0.42f }, m);
    bo::box({ x, y, z }, { w * 0.42f, h, w }, m);
    bo::box({ x, y, z }, { w * 0.72f, h, w * 0.72f }, m);
}

static void build() {
    bo::shell({ 0.02f, 0.02f, 0.045f }, { 0.20f, 0.21f, 0.24f });
    std::mt19937 r(7919u * 1u + 101u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };

    const Material hull = bo::mat({ 0.84f, 0.85f, 0.87f }, TEX_PANEL, 4.0f, 0.4f, 32.0f);
    const Material hullDark = bo::mat({ 0.42f, 0.44f, 0.48f }, TEX_PANEL, 4.0f, 0.35f, 32.0f);
    const Material truss = bo::metal({ 0.52f, 0.54f, 0.58f });
    const Material deck = bo::mat({ 0.30f, 0.32f, 0.36f }, TEX_TILE, 3.0f, 0.3f, 24.0f);
    const Material solar = bo::mat({ 0.10f, 0.18f, 0.45f }, TEX_GLASS, 3.0f, 0.8f, 64.0f);
    const Material foil = bo::mat({ 0.85f, 0.65f, 0.25f }, TEX_METAL, 2.0f, 0.7f, 48.0f);
    const Material cargo = bo::mat({ 0.78f, 0.42f, 0.18f }, TEX_CRATE, -1.0f);
    const Material cargo2 = bo::mat({ 0.25f, 0.45f, 0.55f }, TEX_CRATE, -1.0f);
    const Material lamp = bo::glow({ 0.7f, 0.85f, 1.0f }, 3.0f);
    const Material beacon = bo::glow({ 1.0f, 0.2f, 0.15f }, 3.5f);
    const Material star = bo::glow({ 0.9f, 0.92f, 1.0f }, 2.5f);
    const glm::vec3 coolL{ 1.6f, 1.9f, 2.4f }, warmL{ 2.4f, 1.6f, 0.9f }, redL{ 2.4f, 0.4f, 0.3f };

    // ---- 별: 벽 네 면과 천장에 작은 빛 점 (충돌 없음) ----
    for (int i = 0; i < 170; ++i) {
        int f = (int)U(0, 4.999f);
        float a = U(-bo::H + 2, bo::H - 2), y = U(4, bo::TOP - 4), s = U(0.2f, 0.7f);
        glm::vec3 c, sz;
        if (f == 0) { c = { bo::H - 0.3f, y, a }; sz = { 0.1f, s, s }; }
        else if (f == 1) { c = { -bo::H + 0.3f, y, a }; sz = { 0.1f, s, s }; }
        else if (f == 2) { c = { a, y, bo::H - 0.3f }; sz = { s, s, 0.1f }; }
        else if (f == 3) { c = { a, y, -bo::H + 0.3f }; sz = { s, s, 0.1f }; }
        else { c = { a, bo::TOP - 0.3f, U(-bo::H + 2, bo::H - 2) }; sz = { s, 0.1f, s }; }
        bo::box(c, sz, star, false);
    }

    // ---- 바닥: 격납고 ----
    for (glm::vec2 p : { glm::vec2(-52, 54), glm::vec2(56, -10) }) {
        bo::slab(p.x, p.y, 0.6f, 22, 22, deck, 0.6f);
        for (int s = -1; s <= 1; s += 2) {
            bo::box({ p.x + s * 10.5f, 0.65f, p.y }, { 0.4f, 0.1f, 20 }, lamp, false);
            bo::box({ p.x, 0.65f, p.y + s * 10.5f }, { 20, 0.1f, 0.4f }, lamp, false);
        }
        bo::light({ p.x, 3, p.y }, coolL, 24.0f);
    }
    // 화물 컨테이너 (가끔 2~3단)
    for (int i = 0; i < 46; ++i) {
        float x = floorf(U(-82, 82)), z = floorf(U(-82, 82));
        bool inCombat = fabsf(x) < 27 && fabsf(z) < 27;
        if ((fabsf(x) < 10 && fabsf(z) < 10) || (inCombat && i % 3)) continue;
        if (hypotf(x - 40, z + 40) < 14 || hypotf(x + 40, z - 40) < 14) continue;  // 갠트리 자리
        bool ax = U(0, 1) < 0.5f;
        glm::vec3 s = ax ? glm::vec3(6.1f, 2.6f, 2.5f) : glm::vec3(2.5f, 2.6f, 6.1f);
        int n = inCombat ? 1 : 1 + (int)U(0, 2.99f);
        for (int k = 0; k < n; ++k)
            bo::box({ x + (k % 2) * 0.6f, 1.3f + 2.6f * k, z }, s, (i + k) % 2 ? cargo : cargo2);
    }
    // 전투장 엄폐: 낮은 장비 상자와 방호벽
    for (int i = 0; i < 10; ++i) {
        float x = floorf(U(-25, 25)), z = floorf(U(-25, 25));
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        bo::box({ x, 0.7f, z }, { U(2, 4), 1.4f, U(2, 4) }, hullDark);
    }
    bo::box({ -18, 1.2f, -14 }, { 10, 2.4f, 0.8f }, hull);
    bo::box({ 16, 1.2f, 18 }, { 0.8f, 2.4f, 10 }, hull);
    bo::box({ 18, 1.2f, -20 }, { 8, 2.4f, 0.8f }, hull);
    // 연료 탱크
    for (glm::vec2 p : { glm::vec2(-70, -20), glm::vec2(-70, -6), glm::vec2(70, 30), glm::vec2(70, 44), glm::vec2(10, 70), glm::vec2(24, 70) }) {
        octo(p.x, p.y, 0, 12, 7, foil);
        bo::box({ p.x, 12.5f, p.y }, { 3, 1, 3 }, hullDark);
    }
    // 바닥에 누운 고장 모듈
    bo::box({ -20, 4, -64 }, { 30, 8, 8 }, hull);
    bo::box({ -20, 4, -64 }, { 1, 8.6f, 8.6f }, hullDark);
    bo::box({ 64, 4, -66 }, { 8, 8, 24 }, hull);
    bo::box({ -66, 4, 20 }, { 8, 8, 22 }, hull);

    // ---- 가운데: 허브 ----
    octo(0, 0, 24, 72, 18, hull);
    bo::box({ 0, 23.5f, 0 }, { 10, 1, 10 }, hullDark);                // 코어 밑 노즐
    bo::box({ 0, 20, 0 }, { 6, 6, 6 }, lamp, false);
    bo::light({ 0, 18, 0 }, coolL, 30.0f);
    // 고리 갑판 y 40 (가운데 구멍 18)
    bo::box({ 0, 39.5f, 15.5f }, { 44, 1, 13 }, deck);
    bo::box({ 0, 39.5f, -15.5f }, { 44, 1, 13 }, deck);
    bo::box({ 15.5f, 39.5f, 0 }, { 13, 1, 18 }, deck);
    bo::box({ -15.5f, 39.5f, 0 }, { 13, 1, 18 }, deck);
    // 여압 모듈(윗면 y 40) + 갈비 고리 + 끝 해치, 그 너머 도킹 트러스
    const glm::vec3 dirs[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (int d = 0; d < 4; ++d) {
        glm::vec3 v = dirs[d], side = glm::abs(glm::vec3(v.z, 0, v.x));
        glm::vec3 along = glm::abs(v);
        bo::box(v * 37.0f + glm::vec3(0, 36, 0), along * 30.0f + side * 8.0f + glm::vec3(0, 8, 0), hull);
        for (float t = 25; t < 52; t += 6)
            bo::box(v * t + glm::vec3(0, 36.2f, 0), along * 0.6f + side * 8.6f + glm::vec3(0, 8.4f, 0), hullDark);
        bo::box(v * 53.0f + glm::vec3(0, 36, 0), along * 2.0f + side * 5.0f + glm::vec3(0, 5, 0), hullDark);
        // 트러스(윗면 y 40, 모듈과 같은 높이): 바닥 격자판 + 위아래 네 모서리 봉 + 6m 마다 기둥 (안으로 걸어 들어갈 수 있다)
        float t0 = 54, t1 = 82, L = t1 - t0, mid = (t0 + t1) * 0.5f;
        bo::box(v * mid + glm::vec3(0, 39.85f, 0), along * L + side * 3.0f + glm::vec3(0, 0.3f, 0), deck);
        for (int s = -1; s <= 1; s += 2) {
            glm::vec3 o = side * (s * 2.0f);
            bo::box(v * mid + o + glm::vec3(0, 39.7f, 0), along * L + side * 0.5f + glm::vec3(0, 0.5f, 0), truss);
            bo::box(v * mid + o + glm::vec3(0, 44.2f, 0), along * L + side * 0.5f + glm::vec3(0, 0.5f, 0), truss);
            for (float t = t0 + 2; t < t1; t += 6)
                bo::box(v * t + o + glm::vec3(0, 42, 0), glm::vec3(0.5f, 4.0f, 0.5f), truss);
        }
        // 도킹한 셔틀 (트러스 끝 옆)
        glm::vec3 sh = v * 74.0f + side * 9.0f + glm::vec3(0, 36, 0);
        bo::box(sh, along * 16.0f + side * 7.0f + glm::vec3(0, 5, 0), hull);
        bo::box(sh + glm::vec3(0, 3.0f, 0), along * 6.0f + side * 9.0f + glm::vec3(0, 1, 0), hullDark);
        bo::box(v * 82.5f + glm::vec3(0, 46.5f, 0), glm::vec3(1), beacon, false);
        if (d < 2) bo::light(v * 60.0f + glm::vec3(0, 42, 0), d ? redL : coolL, 26.0f);
    }
    // 오르는 길: 허브 코어 둘레 계단 (고리 갑판 → 코어 꼭대기)
    climb(0, 0, 13, 40, 72, 3.4f, deck, 28, nullptr);
    bo::light({ 0, 74, 0 }, coolL, 26.0f);
    // 태양 전지판 날개: ±z 는 y 58, ±x 는 y 66. 돛대 + 양쪽 판
    for (int d = 0; d < 4; ++d) {
        glm::vec3 v = dirs[d], side = glm::abs(glm::vec3(v.z, 0, v.x)), along = glm::abs(v);
        float Y = d < 2 ? 66.0f : 58.0f;
        bo::box(v * 44.0f + glm::vec3(0, Y - 1, 0), along * 54.0f + side * 2.0f + glm::vec3(0, 2, 0), truss);
        for (float t = 24; t < 70; t += 12)
            for (int s = -1; s <= 1; s += 2)
                bo::box(v * t + side * (s * 8.0f) + glm::vec3(0, Y - 0.2f, 0), along * 10.0f + side * 12.0f + glm::vec3(0, 0.4f, 0), solar);
    }
    // 허브 꼭대기 안테나 돛대 + 접시
    bo::column(0, 0, 72, 130, 2.0f, truss);
    bo::slab(0, 0, 100, 16, 16, hullDark, 0.6f);
    bo::slab(0, 0, 118, 8, 8, foil, 0.6f);
    bo::box({ 0, 131, 0 }, glm::vec3(1.5f), beacon, false);
    bo::light({ 0, 128, 0 }, redL, 24.0f);

    // 발사 갠트리 두 곳: 나선 계단 → 다리 → 모듈 윗면
    climb(40, -40, 7, 0, 40, 3.4f, deck, 16, &truss);
    bo::bridge({ 40, 40, -40 }, { 4, 40, -40 }, 3.0f, deck, 1.1f, &truss);
    climb(-40, 40, 7, 0, 40, 3.4f, deck, 16, &truss);
    bo::bridge({ -40, 40, 40 }, { -4, 40, 40 }, 3.0f, deck, 1.1f, &truss);
    bo::light({ 40, 20, -40 }, warmL, 22.0f);
    bo::light({ -40, 20, 40 }, warmL, 22.0f);

    // 떠다니는 화물 포드 (저중력 느낌)
    for (int i = 0; i < 30; ++i) {
        float x = floorf(U(-78, 78)), z = floorf(U(-78, 78)), y = floorf(U(22, 95));
        if (fabsf(x) < 14 && fabsf(z) < 14) continue;
        if ((fabsf(x) < 8 || fabsf(z) < 8) && y > 28 && y < 46) continue;  // 모듈 팔과 겹침
        float w = floorf(U(5, 10)), d = floorf(U(5, 10));
        bo::slab(x, z, y, w, d, i % 3 ? hullDark : deck, 1.5f);
        if (i % 3 == 0) bo::box({ x, y + 1.3f, z }, { 2.5f, 2.6f, 2.5f }, i % 2 ? cargo : cargo2);
        bo::box({ x, y - 1.55f, z }, { w * 0.6f, 0.1f, 0.4f }, lamp, false);
        if (i % 6 == 0) bo::light({ x, y - 3, z }, coolL, 18.0f);
    }

    // ---- 위: 왼쪽 위 큰 정거장 ----
    const glm::vec3 S{ -52, 120, -52 };
    bo::box(S, { 34, 22, 34 }, hull);
    bo::box(S + glm::vec3(0, 12, 0), { 26, 2, 26 }, hullDark);
    bo::box(S + glm::vec3(0, -12, 0), { 20, 2, 20 }, deck);
    for (int d = 0; d < 4; ++d) {
        glm::vec3 v = dirs[d], side = glm::abs(glm::vec3(v.z, 0, v.x)), along = glm::abs(v);
        glm::vec3 c = S + v * 26.0f + glm::vec3(0, (d % 2) ? -6.0f : 4.0f, 0);
        if (fabsf(c.x) > 80 || fabsf(c.z) > 80) c = S + v * 20.0f;
        bo::box(c, along * 18.0f + side * 8.0f + glm::vec3(0, 8, 0), hull);
        bo::box(S + side * 24.0f * (d % 2 ? -1.0f : 1.0f) + glm::vec3(0, 18, 0), along * 4.0f + side * 2.0f + glm::vec3(0, 14, 0), truss);
    }
    for (int s = -1; s <= 1; s += 2)  // 방열판
        bo::box(S + glm::vec3(s * 10.0f, -22, 0), { 0.4f, 18, 30 }, hull);
    bo::column(S.x, S.z, 72, S.y - 11, 3.0f, truss);                  // 아래로 내린 연결 돛대
    bo::bridge({ -8, 100, -8 }, { -8, 100, -52 }, 3.0f, truss, 1.1f);  // 허브 접시 → 정거장 밑
    bo::slab(-8, -52, 100, 8, 8, deck, 0.6f);
    bo::bridge({ -8, 100, -52 }, { -35, 100, -52 }, 3.0f, truss, 1.1f);
    bo::light(S + glm::vec3(0, -14, 0), coolL, 34.0f);
    bo::light(S + glm::vec3(26, 0, 0), warmL, 26.0f);

    // 위성 발판 (높은 그네 고리)
    for (int i = 0; i < 8; ++i) {
        float a = i * (2 * PI / 8) + 0.4f, rr = U(35, 70);
        float x = floorf(cosf(a) * rr), z = floorf(sinf(a) * rr), y = floorf(U(95, 145));
        if (x < -25 && z < -25) y = floorf(U(85, 95));
        bo::slab(x, z, y, 8, 8, hullDark, 1.0f);
        bo::box({ x, y + 2, z }, { 3, 3, 3 }, foil);
        for (int s = -1; s <= 1; s += 2) bo::box({ x + s * 8.0f, y - 0.2f, z }, { 8, 0.4f, 6 }, solar);
    }
    // 천장 트러스 격자 + 매달린 등
    for (int k = -2; k <= 1; ++k) {
        float p = k * 36.0f + 18.0f;  // 천장 가운데 포털을 피한다
        bo::box({ 0, 168, p }, { 172, 1.6f, 1.6f }, truss);
        bo::box({ p, 165.4f, 0 }, { 1.6f, 1.6f, 172 }, truss);
    }
    for (int i = 0; i < 4; ++i) {
        float x = (i % 2 ? 36.0f : -36.0f), z = (i < 2 ? 36.0f : -36.0f) + 0.0f;
        bo::column(x + 18, z, 140, 165, 0.4f, truss);
        bo::box({ x + 18, 139, z }, { 3, 2, 3 }, lamp);
        bo::light({ x + 18, 136, z }, coolL, 30.0f);
    }
}

REGISTER_ROOM(RoomDef{ 1, "SPACE STATION", nullptr, build, nullptr, nullptr, STYLE_REAL });
