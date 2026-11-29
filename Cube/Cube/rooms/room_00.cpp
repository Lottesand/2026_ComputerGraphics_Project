// 0번 칸: 마크 지옥(네더). 상자만으로 잡은 블록아웃
// 바닥(0~20m): 8m 격자 네더랙 블록 지형(높이 1~18m)과 용암 호수 4곳, 가운데 전투장은 낮은 블록 엄폐물·작은 용암 웅덩이.
// 가운데(20~80m): 검은 네더 벽돌 요새 다리망(y 36, 기둥이 바닥까지), +x 쪽 요새 성채(지붕 y 36 + 탑 y 50),
//   떠 있는 블록 섬 12개(층마다 아래로 좁아짐)와 용암 폭포.
// 위(80m~): 천장에서 내려오는 네더랙 종유석 끝의 발광석 덩어리, y 100 높은 다리 두 줄.
// 오르는 길: (-52,-50) 요새 기둥 나선 계단 → z=-36 다리, 성채 둘레 블록 계단 → 성채 지붕(y 36)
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

static void build() {
    const glm::vec3 rackC{ 0.44f, 0.12f, 0.10f };
    bo::shell({ 0.30f, 0.07f, 0.06f }, rackC);
    std::mt19937 r(7919u * 0u + 101u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };

    const Material rack = bo::mat(rackC, TEX_CONCRETE, 2.0f);
    const Material rackDark = bo::mat({ 0.32f, 0.08f, 0.07f }, TEX_CONCRETE, 2.0f);
    const Material brick = bo::mat({ 0.16f, 0.06f, 0.07f }, TEX_TILE, 1.5f, 0.25f, 24.0f);
    const Material soul = bo::mat({ 0.30f, 0.22f, 0.16f }, TEX_CONCRETE, 2.0f);
    const Material quartz = bo::mat({ 0.88f, 0.82f, 0.76f }, TEX_TILE, 2.0f);
    const Material lava = bo::glow({ 1.0f, 0.42f, 0.06f }, 2.6f);
    const Material glowstone = bo::glow({ 1.0f, 0.82f, 0.45f }, 2.2f);
    const Material fire = bo::glow({ 1.0f, 0.6f, 0.15f }, 3.0f);
    const glm::vec3 lavaL{ 3.0f, 1.1f, 0.25f }, glowL{ 2.4f, 1.9f, 1.0f };

    // ---- 바닥: 블록 지형 + 용암 호수 ----
    struct Lake { float x, z, rad; };
    const Lake lakes[] = { { -60, 52, 22 }, { 60, 62, 16 }, { 64, -58, 18 }, { -28, -68, 12 } };
    for (float x = -84; x <= 84.1f; x += 8)
        for (float z = -84; z <= 84.1f; z += 8) {
            if (fabsf(x) < 30 && fabsf(z) < 30) continue;
            if (hypotf(x - 36, z) < 24 || hypotf(x + 52, z + 50) < 14) continue;  // 계단 자리
            float edge = 1e9f;
            for (const auto& l : lakes) edge = std::min(edge, hypotf(x - l.x, z - l.z) - l.rad);
            if (edge < 0) { bo::slab(x, z, 0.4f, 8, 8, lava, 0.4f); continue; }
            float h = 7 + 5 * sinf(x * 0.07f + 1.3f) * cosf(z * 0.05f) + 4 * sinf((x + z) * 0.11f) + U(-2, 2);
            if (edge < 8) h *= 0.4f;  // 호숫가는 낮게
            h = std::clamp(floorf(h), 1.0f, 18.0f);
            float pick = U(0, 1);
            const Material& m = pick < 0.12f ? soul : (pick < 0.27f ? rackDark : rack);
            bo::box({ x, h * 0.5f, z }, { 8, h, 8 }, m);
            if (U(0, 1) < 0.25f) {
                float s = floorf(U(2, 4));
                bo::box({ x + U(-2, 2), h + s * 0.5f, z + U(-2, 2) }, glm::vec3(s), U(0, 1) < 0.3f ? quartz : rack);
            }
        }
    for (const auto& l : lakes) bo::light({ l.x, 3.0f, l.z }, lavaL, l.rad * 1.6f);

    // 전투장 엄폐물: 블록 무더기 + 낮은 벽 + 작은 용암 웅덩이
    for (int i = 0; i < 16; ++i) {
        float x = floorf(U(-26, 26)), z = floorf(U(-26, 26));
        if (fabsf(x) < 11 && fabsf(z) < 11) continue;
        float s = floorf(U(2, 5)), hgt = floorf(U(2, 4));
        bo::box({ x, hgt * 0.5f, z }, { s, hgt, s }, U(0, 1) < 0.2f ? soul : rack);
        if (U(0, 1) < 0.4f) bo::box({ x + s * 0.25f, hgt + 1.0f, z }, { s * 0.5f, 2, s * 0.5f }, rackDark);
    }
    bo::box({ -16, 1.5f, -20 }, { 12, 3, 2 }, rack);
    bo::box({ 20, 1.5f, 10 }, { 2, 3, 12 }, rack);
    bo::box({ -4, 1.5f, 22 }, { 10, 3, 2 }, rackDark);
    bo::slab(16, -18, 0.3f, 8, 6, lava, 0.3f);
    bo::slab(-18, 16, 0.3f, 6, 8, soul, 0.3f);
    bo::light({ 16, 2.0f, -18 }, lavaL, 14.0f);

    // ---- 가운데: 네더 요새 다리 (톱니 난간, 기둥은 바닥까지) ----
    auto skipPost = [](glm::vec3 p, bool ax) {
        if (ax) return fabsf(p.x - 36) < 4.5f || fabsf(p.x + 40) < 4.5f || fabsf(p.x + 52) < 3.5f || fabsf(p.x + 10) < 4.5f;
        return fabsf(p.z + 36) < 4.5f || fabsf(p.z - 40) < 4.5f || fabsf(p.z) < 9.0f || fabsf(p.z - 10) < 4.5f;
    };
    auto fbridge = [&](glm::vec3 a, glm::vec3 b, bool toFloor) {
        bool ax = fabsf(b.x - a.x) > fabsf(b.z - a.z);
        glm::vec3 lo = glm::min(a, b), c = (a + b) * 0.5f;
        float L = ax ? fabsf(b.x - a.x) : fabsf(b.z - a.z), w = 7, Y = a.y;
        bo::box({ c.x, Y - 1, c.z }, ax ? glm::vec3(L, 2, w) : glm::vec3(w, 2, L), brick);
        for (float t = 2.0f; t < L; t += 4.0f)
            for (int s = -1; s <= 1; s += 2) {
                glm::vec3 p = ax ? glm::vec3(lo.x + t, Y + 0.7f, c.z + s * (w * 0.5f - 0.5f))
                                 : glm::vec3(c.x + s * (w * 0.5f - 0.5f), Y + 0.7f, lo.z + t);
                if (!skipPost(p, ax)) bo::box(p, { 1, 1.4f, 1 }, brick);
            }
        for (float t = 10; t < L; t += 20) {
            float px = ax ? lo.x + t : c.x, pz = ax ? c.z : lo.z + t;
            if (toFloor) bo::column(px, pz, 0, Y - 2, 5, brick);
            else bo::column(px, pz, Y, bo::TOP, 1.2f, brick);  // 높은 다리는 천장에 매단다
            if (!(fabsf(px - 36) < 1 && fabsf(pz) < 20))  // 성채 계단 위는 비운다
                bo::box({ px, Y - 3, pz }, ax ? glm::vec3(11, 2, 7) : glm::vec3(7, 2, 11), brick);
        }
    };
    const float FY = 36;
    fbridge({ -80, FY, -36 }, { 80, FY, -36 }, true);
    fbridge({ 36, FY, -80 }, { 36, FY, 80 }, true);
    fbridge({ -60, FY, 40 }, { 36, FY, 40 }, true);
    fbridge({ -40, FY, -36 }, { -40, FY, 60 }, true);
    for (glm::vec3 p : { glm::vec3(36, FY, -36), glm::vec3(-40, FY, -36), glm::vec3(36, FY, 40), glm::vec3(-40, FY, 40) }) {
        bo::box({ p.x, FY + 1.0f, p.z }, { 2, 2, 2 }, fire, false);  // 교차점 화로
    }
    bo::light({ 36, FY + 3, -36 }, lavaL, 26.0f);
    bo::light({ -40, FY + 3, 40 }, lavaL, 26.0f);

    // 요새 성채: 지붕이 다리 높이, +x 쪽에 탑
    bo::box({ 36, FY * 0.5f, 0 }, { 20, FY, 16 }, brick);
    bo::box({ 42, FY + 7, 0 }, { 6, 14, 10 }, brick);
    bo::box({ 42, FY + 15, 0 }, { 2, 2, 2 }, fire, false);
    bo::light({ 42, FY + 17, 0 }, lavaL, 30.0f);
    for (int k = -1; k <= 1; k += 2) bo::box({ 26.5f, 12, k * 5.0f }, { 1.2f, 6, 3 }, fire, false);  // 창문 불빛
    // 오르는 길 1: 성채 둘레 블록 계단 → 지붕
    climb(36, 0, 16, 0, FY, 3.4f, rack, 32, nullptr);
    // 오르는 길 2: 요새 기둥 나선 계단 → z=-36 다리
    climb(-52, -50, 6, 0, FY, 3.5f, brick, 12, &brick);
    bo::span({ -54.5f, FY - 0.5f, -50 }, { -49.5f, FY, -39.5f }, brick);

    // 떠 있는 블록 섬 + 용암 폭포
    for (int i = 0; i < 12; ++i) {
        float a = i * (2 * PI / 12) + U(-0.2f, 0.2f), rr = U(26, 70);
        float x = floorf(cosf(a) * rr), z = floorf(sinf(a) * rr), y = 26 + (i % 3) * 18 + floorf(U(0, 6));
        float w = floorf(U(10, 18)), d = floorf(w * U(0.8f, 1.2f));
        bo::slab(x, z, y, w, d, rack, 2);
        for (int k = 0; k < 3; ++k)
            if (U(0, 1) < 0.6f) {
                float s = floorf(U(1, 3));
                bo::box({ x + floorf(U(-w * 0.35f, w * 0.35f)), y + s * 0.5f, z + floorf(U(-d * 0.35f, d * 0.35f)) }, glm::vec3(s), U(0, 1) < 0.3f ? quartz : rackDark);
            }
        float lw = w, ld = d, ly = y - 2;
        for (int k = 0; k < 4; ++k) {
            lw -= floorf(U(2, 4)); ld -= floorf(U(2, 4));
            if (lw < 2 || ld < 2) break;
            bo::slab(x + floorf(U(-1, 1)), z + floorf(U(-1, 1)), ly, lw, ld, k % 2 ? rack : rackDark, 2);
            ly -= 2;
        }
        bo::box({ x, ly - 1, z }, { 2, 2, 2 }, glowstone);
        if (i % 4 == 0) bo::box({ x + 2, ly * 0.5f, z + 1 }, { 1.5f, ly, 1.5f }, lava, false);
        if (i % 2 == 0) bo::light({ x, ly - 3, z }, i % 4 == 0 ? lavaL : glowL, 24.0f);
    }

    // ---- 위: 천장 종유석 + 발광석 덩어리, 높은 다리 ----
    int lit = 0;
    for (int gx = -2; gx <= 2; ++gx)
        for (int gz = -2; gz <= 2; ++gz) {
            if (gx == 0 && gz == 0) continue;  // 천장 가운데 포털
            float x = gx * 32.0f + floorf(U(-6, 6)), z = gz * 32.0f + floorf(U(-6, 6));
            float y = bo::TOP, w = floorf(U(6, 10)), len = floorf(U(18, 60));
            for (int k = 0; k < 3; ++k) {
                float seg = len / 3.0f;
                bo::box({ x, y - seg * 0.5f, z }, { w, seg, w }, k == 2 ? rackDark : rack);
                y -= seg; w = std::max(2.0f, w - 2.0f);
                x += floorf(U(-1, 1)); z += floorf(U(-1, 1));
            }
            for (int k = 0; k < 3; ++k)
                bo::box({ x + floorf(U(-2, 2)), y - 1.5f - k * 1.5f, z + floorf(U(-2, 2)) }, glm::vec3(floorf(U(2, 4))), glowstone);
            if (((gx + gz) & 1) == 0 && lit < 10) { bo::light({ x, y - 6, z }, glowL, 30.0f); ++lit; }
        }
    fbridge({ -10, 100, -64 }, { -10, 100, 64 }, false);
    fbridge({ -64, 100, 10 }, { 64, 100, 10 }, false);
}

REGISTER_ROOM(RoomDef{ 0, "NETHER", nullptr, build, nullptr, nullptr, STYLE_PIXEL });
