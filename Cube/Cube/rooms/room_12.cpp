// 12번 칸: 오버워치풍 거점 호위 맵 (자체 배치). 밝은 지중해·미래 마을, 화물 길이 공격 출발지(남서)에서 방어 출발지(북동)로 굽이친다.
// 땅(0~20m): 화물 길 6구간 + 길목마다 아치(양옆 담에 측면 통로 틈), 길가 2~3층 집들(지붕까지 오르는 바깥 계단 = 고지대),
//   가운데 광장(분수 테두리·화분·벤치)과 그 북서쪽의 큰 랜드마크 시계탑.
// 가운데(20~80m): 탑 네 개 + 시계탑의 30m 발코니를 다리로 고리처럼 잇고, 하드라이트 발판이 떠 있다.
//   오르는 길: 남서·북동 탑의 바깥 지그재그 계단(0→30m), 길가 집 지붕 계단.
// 위(80m+): 시계탑 꼭대기 전망대(92m)·첨탑, 광장 위 떠 있는 홀로 고리(100m), 천장 트러스와 매달린 깃발.
#include "blockout.h"

static std::vector<glm::vec4> s_keep;  // 집을 놓지 않을 사각형 (x0, z0, x1, z1)
static void keep(float x0, float z0, float x1, float z1) { s_keep.push_back({ x0, z0, x1, z1 }); }
static bool blocked(float x0, float z0, float x1, float z1) {
    for (const auto& k : s_keep)
        if (x0 < k.z && x1 > k.x && z0 < k.w && z1 > k.y) return true;
    return false;
}

// 지그재그 계단: x 에서 +x 로 8m 오르고, 옆 줄(z + w)에서 되돌아온다. 줄 두 개는 z ~ z + 2w
static void zigzag(float x, float z, float y0, float y1, float w, const Material& m) {
    const float rise = 0.5f, run = 0.8f;
    const int n = 10;
    const float L = n * run;
    float y = y0;
    bool fwd = true;
    while (y < y1 - 0.01f) {
        int k = std::min(n, (int)ceilf((y1 - y) / rise - 0.001f));
        float zl = z + (fwd ? 0.5f : 1.5f) * w;
        bo::stairs({ fwd ? x : x + L, y, zl }, { fwd ? 1.0f : -1.0f, 0, 0 }, k, rise, run, w, m);
        y += k * rise;
        float endX = fwd ? x + k * run + 1.5f : x + L - k * run - 1.5f;
        bo::slab(endX, z + w, y, 3.0f, 2.0f * w, m, 0.5f);
        fwd = !fwd;
    }
}

// 길목 아치: 길이 alongX 방향일 때 아치는 z 쪽으로 걸친다. 양옆 담 사이 2.5m 틈이 측면 통로
static void archway(float x, float z, bool alongX, const Material& stone, const Material& trim, const Material& sign) {
    auto P = [&](float a, float y) { return alongX ? glm::vec3(x, y, z + a) : glm::vec3(x + a, y, z); };
    auto S = [&](float a, float y, float t) { return alongX ? glm::vec3(t, y, a) : glm::vec3(a, y, t); };
    for (float s : { -1.0f, 1.0f }) {
        bo::box(P(s * 5.0f, 5.0f), S(2.0f, 10.0f, 2.0f), stone);
        bo::box(P(s * 7.75f, 3.5f), S(3.5f, 7.0f, 1.5f), stone);
        bo::box(P(s * 14.0f, 3.5f), S(4.0f, 7.0f, 1.5f), stone);
        bo::box(P(s * 11.0f, 6.0f), S(2.5f, 2.0f, 1.5f), stone);  // 틈 위 상인방
    }
    bo::box(P(0, 11.0f), S(12.0f, 2.0f, 2.6f), stone);
    bo::box(P(0, 12.3f), S(13.0f, 0.6f, 3.2f), trim);
    bo::box(P(0, 10.2f), S(5.0f, 1.0f, 2.8f), sign, false);
}

static void build() {
    bo::shell({ 0.95f, 0.88f, 0.74f }, { 0.78f, 0.70f, 0.56f });
    s_keep.clear();
    std::mt19937 rng(1212u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

    const Material stone = bo::mat({ 0.90f, 0.82f, 0.66f }, TEX_TILE, 3.0f);
    const Material road = bo::mat({ 0.55f, 0.52f, 0.50f }, TEX_TILE, 2.0f);
    const Material rail = bo::metal({ 0.25f, 0.27f, 0.30f });
    const Material white = bo::mat({ 0.96f, 0.95f, 0.92f }, -1);
    const Material teal = bo::mat({ 0.25f, 0.62f, 0.68f }, -1);
    const Material orange = bo::mat({ 0.98f, 0.60f, 0.22f }, -1);
    const Material roofR = bo::mat({ 0.80f, 0.36f, 0.24f }, TEX_TILE, 1.5f);
    const Material roofB = bo::mat({ 0.22f, 0.40f, 0.70f }, TEX_TILE, 1.5f);
    const Material green = bo::mat({ 0.40f, 0.70f, 0.30f }, -1);
    const Material wallM[6] = { bo::mat({ 0.95f, 0.88f, 0.72f }, -1), bo::mat({ 0.92f, 0.78f, 0.55f }, -1),
                                bo::mat({ 0.85f, 0.48f, 0.32f }, -1), bo::mat({ 0.35f, 0.66f, 0.72f }, -1),
                                bo::mat({ 0.96f, 0.95f, 0.92f }, -1), bo::mat({ 0.98f, 0.66f, 0.30f }, -1) };
    const Material holo = bo::glow({ 0.35f, 0.85f, 1.0f }, 1.4f);
    const Material holoO = bo::glow({ 1.0f, 0.62f, 0.20f }, 2.0f);
    const Material lamp = bo::glow({ 1.0f, 0.85f, 0.55f }, 2.5f);
    const Material atkC = bo::glow({ 1.0f, 0.35f, 0.25f }, 2.5f);
    const Material defC = bo::glow({ 0.25f, 0.55f, 1.0f }, 2.5f);
    const glm::vec3 lampL(1.0f, 0.85f, 0.6f);

    // ---- 화물 길 ----
    const glm::vec2 path[7] = { { -82, -62 }, { -30, -62 }, { -30, -14 }, { 20, -14 }, { 20, 30 }, { 60, 30 }, { 60, 82 } };
    for (int i = 0; i < 6; ++i) {
        glm::vec2 a = glm::min(path[i], path[i + 1]) - glm::vec2(3.5f), b = glm::max(path[i], path[i + 1]) + glm::vec2(3.5f);
        bo::span({ a.x, 0, a.y }, { b.x, 0.12f, b.y }, road);
        bool ax = path[i].y == path[i + 1].y;
        glm::vec2 ra = glm::min(path[i], path[i + 1]), rb = glm::max(path[i], path[i + 1]);
        bo::span({ ra.x - (ax ? 0 : 0.3f), 0.12f, ra.y - (ax ? 0.3f : 0) }, { rb.x + (ax ? 0 : 0.3f), 0.18f, rb.y + (ax ? 0.3f : 0) }, rail);
        keep(a.x - 2, a.y - 2, b.x + 2, b.y + 2);
    }
    // 화물 수레 (엄폐)
    bo::span({ -31.5f, 0.2f, -42 }, { -28.5f, 2.4f, -37.5f }, white);
    bo::span({ -31.6f, 1.2f, -41 }, { -28.4f, 1.8f, -38.5f }, holoO, false);
    bo::light({ -30, 3.0f, -39.5f }, glm::vec3(1.0f, 0.6f, 0.2f) * 2.0f, 12.0f);

    // ---- 출발지 건물: 공격(남서, 빨강) · 방어(북동, 파랑) ----
    bo::span({ -bo::H, 0, -76 }, { -74, 12, -66 }, stone);
    bo::span({ -bo::H, 0, -58 }, { -74, 12, -48 }, stone);
    bo::span({ -bo::H, 8, -66 }, { -74, 12, -58 }, stone);
    bo::span({ -74.1f, 7.6f, -66 }, { -73.9f, 8.0f, -58 }, atkC, false);
    bo::span({ -bo::H, 12, -77 }, { -73, 12.8f, -47 }, roofR);
    bo::span({ 46, 0, 76 }, { 56, 12, bo::H }, stone);
    bo::span({ 64, 0, 76 }, { 74, 12, bo::H }, stone);
    bo::span({ 56, 8, 76 }, { 64, 12, bo::H }, stone);
    bo::span({ 56, 7.6f, 75.9f }, { 64, 8.0f, 76.1f }, defC, false);
    bo::span({ 45, 12, 75 }, { 75, 12.8f, bo::H }, roofB);
    keep(-bo::H, -78, -72, -46);
    keep(44, 74, 76, bo::H);
    bo::light({ -72, 6, -62 }, glm::vec3(1.0f, 0.35f, 0.25f) * 2.0f, 16.0f);
    bo::light({ 60, 6, 74 }, glm::vec3(0.3f, 0.55f, 1.0f) * 2.0f, 16.0f);

    // ---- 길목 아치 ----
    struct Arch { float x, z; bool ax; };
    const Arch arches[6] = { { -55, -62, true }, { -30, -36, false }, { 0, -14, true }, { 20, 10, false }, { 40, 30, true }, { 60, 47, false } };
    for (int i = 0; i < 6; ++i) {
        const Arch& a = arches[i];
        archway(a.x, a.z, a.ax, stone, i % 2 ? roofB : roofR, lamp);
        if (a.ax) keep(a.x - 3, a.z - 17, a.x + 3, a.z + 17);
        else keep(a.x - 17, a.z - 3, a.x + 17, a.z + 3);
        bo::light({ a.x, 9.0f, a.z }, lampL * 1.8f, 16.0f);
    }

    // ---- 높은 탑 넷 + 랜드마크 시계탑, 30m 발코니 고리와 다리 ----
    const float RING = 30.0f, HW = 6.0f;
    struct Tw { float x, z, h; };
    const Tw tws[4] = { { -60, -30, 40 }, { -60, 20, 50 }, { 40, -30, 45 }, { 40, 60, 38 } };
    for (int i = 0; i < 4; ++i) {
        const Tw& t = tws[i];
        bo::box({ t.x, t.h * 0.5f, t.z }, { HW * 2, t.h, HW * 2 }, wallM[(i * 2 + 1) % 6]);
        bo::slab(t.x, t.z, RING, HW * 2 + 6, HW * 2 + 6, white, 0.6f);
        bo::slab(t.x, t.z, 15.0f, HW * 2 + 3, HW * 2 + 3, teal, 0.4f);
        bo::slab(t.x, t.z, t.h + 0.8f, HW * 2 + 2, HW * 2 + 2, i % 2 ? roofB : roofR, 0.8f);
        bo::box({ t.x, RING + 4.0f, t.z }, { HW * 2 + 0.2f, 2.0f, HW * 2 + 0.2f }, holo, false);
        bo::column(t.x, t.z, t.h + 0.8f, t.h + 8.0f, 1.0f, white);
        bo::box({ t.x, t.h + 8.5f, t.z }, { 3, 1, 3 }, holoO);
        keep(t.x - 10, t.z - 10, t.x + 10, t.z + 10);
        bo::light({ t.x, RING + 3.0f, t.z + (t.z < 0 ? 10.0f : -10.0f) }, lampL * 1.5f, 20.0f);
    }
    // 시계탑 (가운데 북서, 광장의 큰 덩어리)
    const float LX = -16, LZ = 20;
    bo::column(LX, LZ, 0, 60, 12, stone);
    bo::column(LX, LZ, 60, 92, 8, white);
    bo::column(LX, LZ, 92, 112, 3, orange);
    bo::box({ LX, 113, LZ }, { 4, 2, 4 }, holoO);
    bo::slab(LX, LZ, RING, 18, 18, white, 0.6f);
    bo::slab(LX, LZ, 50, 16, 16, teal, 0.5f);
    bo::slab(LX, LZ, 70, 13, 13, teal, 0.5f);
    bo::slab(LX, LZ, 92, 14, 14, roofR, 0.8f);
    bo::box({ LX, 80, LZ }, { 8.3f, 5, 5 }, lamp, false);  // 시계판
    bo::box({ LX, 80, LZ }, { 5, 5, 8.3f }, lamp, false);
    bo::box({ LX, 6, LZ }, { 12.2f, 1.0f, 12.2f }, teal, false);
    keep(LX - 10, LZ - 10, LX + 10, LZ + 10);
    bo::light({ LX, 86, LZ }, lampL * 2.0f, 26.0f);
    bo::light({ LX + 10, 33, LZ - 10 }, lampL * 1.5f, 18.0f);
    // 다리 (난간 없음: 이음목에서 막히지 않게)
    bo::bridge({ -60, RING, -21 }, { -60, RING, 11 }, 3.5f, white, 0.0f);
    bo::bridge({ -51, RING, 20 }, { -25, RING, 20 }, 3.5f, white, 0.0f);
    bo::bridge({ -51, RING, -30 }, { 31, RING, -30 }, 3.5f, white, 0.0f);
    bo::bridge({ 40, RING, -21 }, { 40, RING, 51 }, 3.5f, white, 0.0f);
    bo::bridge({ -7, RING, 20 }, { 38.5f, RING, 20 }, 3.5f, white, 0.0f);
    bo::slab(-10, -30, RING, 10, 10, teal, 0.6f);  // 긴 다리 가운데 쉼터
    bo::slab(40, 20, RING, 7, 7, teal, 0.6f);      // 이음목
    // 바깥 지그재그 계단 (벽 쪽)
    zigzag(-64, -30 - 9 - 5, 0, RING, 2.5f, white);
    keep(-68, -45, -48, -38);
    zigzag(36, 60 + 9, 0, RING, 2.5f, white);
    keep(32, 68, 52, 75);

    // ---- 가운데 광장 (|x|,|z| < 27) ----
    bo::box({ 0, 0.4f, -9.5f }, { 20, 0.8f, 1 }, stone);  // 분수 테두리 (가운데 8m 는 비움)
    bo::box({ 0, 0.4f, 9.5f }, { 20, 0.8f, 1 }, stone);
    bo::box({ -9.5f, 0.4f, 0 }, { 1, 0.8f, 18 }, stone);
    bo::box({ 9.5f, 0.4f, 0 }, { 1, 0.8f, 18 }, stone);
    keep(-11, -11, 11, 11);
    for (int placed = 0, tries = 0; placed < 18 && tries < 200; ++tries) {
        float x = U(-25, 25), z = U(-25, 25);
        if (blocked(x - 2.5f, z - 2.5f, x + 2.5f, z + 2.5f)) continue;
        keep(x - 2.5f, z - 2.5f, x + 2.5f, z + 2.5f);
        ++placed;
        int kind = (int)U(0, 3.99f);
        bool ax = U(0, 1) < 0.5f;
        if (kind == 0) {  // 화분 + 나무
            bo::box({ x, 0.5f, z }, { 2.4f, 1.0f, 2.4f }, stone);
            bo::column(x, z, 1.0f, 3.5f, 0.4f, roofR);
            bo::box({ x, 4.5f, z }, { 3.2f, 2.2f, 3.2f }, green);
        } else if (kind == 1) {  // 낮은 담
            bo::box({ x, 0.7f, z }, ax ? glm::vec3(5, 1.4f, 0.8f) : glm::vec3(0.8f, 1.4f, 5), wallM[(int)U(0, 5.99f)]);
        } else if (kind == 2) {  // 노점 수레
            bo::box({ x, 0.6f, z }, { 2.6f, 1.2f, 1.6f }, orange);
            bo::box({ x, 2.6f, z }, { 3.2f, 0.2f, 2.2f }, teal);
            bo::column(x, z, 1.2f, 2.5f, 0.15f, rail);
        } else {  // 상자 둘
            bo::box({ x, 0.6f, z }, glm::vec3(1.2f), M_CRATE);
            bo::box({ x + (ax ? 1.3f : 0), 0.6f, z + (ax ? 0 : 1.3f) }, glm::vec3(1.2f), M_CRATE);
        }
    }
    for (glm::vec3 p : { glm::vec3(16, 4, -22), glm::vec3(-22, 4, -4), glm::vec3(10, 4, 22) })
        bo::light(p, lampL * 1.5f, 14.0f);

    // ---- 길가 집들 (16m 격자, 길·탑·아치 피함) ----
    for (int gx = -5; gx <= 5; ++gx)
        for (int gz = -5; gz <= 5; ++gz) {
            float cx = gx * 16.0f + U(-2, 2), cz = gz * 16.0f + U(-2, 2);
            if (fabsf(cx) < 24 && fabsf(cz) < 24) continue;
            float w = U(8, 12), d = U(8, 12), h = U(6, 14);
            float x0 = std::max(cx - w * 0.5f, -bo::H + 0.3f), x1 = std::min(cx + w * 0.5f, bo::H - 0.3f);
            float z0 = std::max(cz - d * 0.5f, -bo::H + 0.3f), z1 = std::min(cz + d * 0.5f, bo::H - 0.3f);
            if (blocked(x0 - 1, z0 - 1, x1 + 1, z1 + 1)) continue;
            keep(x0, z0, x1, z1);
            const Material& wm = wallM[(int)U(0, 5.99f)];
            bo::span({ x0, 0, z0 }, { x1, h, z1 }, wm);
            bo::span({ x0 - 0.1f, 2.0f, z0 - 0.1f }, { x1 + 0.1f, 2.6f, z1 + 0.1f }, U(0, 1) < 0.5f ? teal : orange, false);  // 차양 띠
            bool steps = h <= 11 && U(0, 1) < 0.5f;
            if (steps) {  // 지붕까지 바깥 계단 (+z 면)
                int n = (int)ceilf(h / 0.5f);
                float run = std::min(0.7f, (x1 - x0 - 0.5f) / n);
                if (!blocked(x0, z1, x0 + n * run, z1 + 2.2f)) {
                    bo::stairs({ x0, 0, z1 + 1.0f }, { 1, 0, 0 }, n, h / n, run, 2.0f, stone);
                    keep(x0, z1, x0 + n * run, z1 + 2.2f);
                } else steps = false;
            }
            if (steps) {
                bo::span({ x0, h, z0 }, { x1, h + 0.4f, z1 }, roofR);
            } else {
                bo::span({ x0 - 0.8f, h, z0 - 0.8f }, { x1 + 0.8f, h + 0.6f, z1 + 0.8f }, U(0, 1) < 0.5f ? roofR : roofB);
                if (h > 8 && U(0, 1) < 0.6f) {  // 발코니 (고지대)
                    float by = h * 0.55f;
                    bool south = U(0, 1) < 0.5f;
                    float bz0 = south ? z0 - 2.5f : z1, bz1 = south ? z0 : z1 + 2.5f;
                    bo::span({ x0 + 1, by - 0.4f, bz0 }, { x1 - 1, by, bz1 }, white);
                    bo::span({ x0 + 1, by, south ? bz0 : bz1 - 0.2f }, { x1 - 1, by + 1.0f, south ? bz0 + 0.2f : bz1 }, rail);
                }
            }
        }

    // ---- 하드라이트 발판 (가운데 띠 닻) ----
    const glm::vec3 pads[6] = { { 12, 40, -12 }, { -12, 48, -10 }, { 14, 56, 12 }, { 0, 64, 0 }, { -40, 45, -50 }, { 62, 50, -4 } };
    for (const auto& p : pads) bo::slab(p.x, p.z, p.y, 6, 6, holo, 0.4f);
    for (int placed = 0, tries = 0; placed < 10 && tries < 100; ++tries) {
        float x = U(-75, 75), z = U(-75, 75);
        if (blocked(x - 4, z - 4, x + 4, z + 4) && U(0, 1) < 0.7f) continue;
        ++placed;
        bo::slab(x, z, U(38, 76), 6, 6, holo, 0.4f);
    }
    bo::light({ 0, 62, 0 }, glm::vec3(0.35f, 0.85f, 1.0f) * 1.5f, 24.0f);

    // ---- 위: 홀로 고리, 트러스, 매달린 깃발 ----
    bo::box({ 0, 100, -15 }, { 31, 1.5f, 1.5f }, holoO);
    bo::box({ 0, 100, 15 }, { 31, 1.5f, 1.5f }, holoO);
    bo::box({ -15, 100, 0 }, { 1.5f, 1.5f, 28 }, holoO);
    bo::box({ 15, 100, 0 }, { 1.5f, 1.5f, 28 }, holoO);
    for (float s : { -15.0f, 15.0f }) bo::column(s, 0, 100.75f, 150, 0.3f, rail);
    bo::light({ 0, 98, 0 }, glm::vec3(1.0f, 0.6f, 0.2f) * 1.5f, 28.0f);
    for (float z = -60; z <= 60.1f; z += 30) bo::span({ -bo::H, 150, z - 0.8f }, { bo::H, 152, z + 0.8f }, white);
    for (float x = -45; x <= 45.1f; x += 30) bo::span({ x - 0.8f, 148, -bo::H }, { x + 0.8f, 150, bo::H }, white);
    for (int i = 0; i < 16; ++i) {
        float z = -60.0f + 30.0f * (int)U(0, 4.99f), x = U(-80, 80), y = U(108, 135);
        bo::column(x, z, y + 8.0f, 150, 0.25f, rail);
        bo::box({ x, y, z }, { 4, 16, 0.3f }, i % 3 == 0 ? roofR : i % 3 == 1 ? roofB : orange);
    }
}

REGISTER_ROOM(RoomDef{ 12, "WATCHPOINT", nullptr, build, nullptr, nullptr, STYLE_TOON });
