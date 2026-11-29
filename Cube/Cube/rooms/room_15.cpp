// 15번 칸: 칼바람 나락 (Howling Abyss / ARAM 느낌. 배치는 독자 설계, 상자만 쓴 블록아웃)
// 방을 x 축으로 가로지르는 얼음 외길(윗면 30m, 폭 18m)을 교각·아치와 양 끝 절벽 위에 올린다.
// 바닥(0~20m): 길 아래 협곡. 교각 밑 동굴, 얼어붙은 폐허 기둥·무너진 벽, 얼음 가시, 양 z 벽은 계단식 얼음 절벽, 절벽 밑 동굴 6개.
// 가운데(20~80m): 외길 + 포탑 4기, 양 끝 억제기 단상·넥서스, 가운데 부서진 큰 아치, 디딤돌로 고리처럼 이은 떠 있는 얼음 폐허 섬 7개, 끝쪽 얼음 첨탑 4개.
// 위(80m~): 얼어붙은 천장 들보, 고드름, 사슬에 매달린 얼음 덩이, 높은 발판 4개와 그 사이를 잇는 다리 고리.
// 오르는 길: 길 양옆 긴 계단 둘 (x=-20 남쪽 바닥 → 길, x=+20 북쪽 바닥 → 길), 길에서 섬으로 가는 디딤돌 셋.
#include "blockout.h"

// 디딤돌: 윗면 a → 윗면 b. 칸마다 0.55m 이하로 올라 걸어 오를 수 있고, 가로 간격은 3m 이하
static void hop(glm::vec3 a, glm::vec3 b, float size, const Material& m) {
    glm::vec3 d = b - a;
    float horiz = sqrtf(d.x * d.x + d.z * d.z);
    int n = std::max(2, (int)std::ceil(std::max(fabsf(d.y) / 0.55f, horiz / 3.0f)));
    for (int i = 1; i < n; ++i) {
        glm::vec3 p = a + d * ((float)i / n);
        bo::slab(p.x, p.z, p.y, size, size, m, 0.6f);
    }
}

struct Isle15 { float x, z, top, w; };

// 섬 s 의 가장자리 중 (tx, tz) 쪽 점 (윗면 높이)
static glm::vec3 rim15(const Isle15& s, float tx, float tz) {
    glm::vec2 d(tx - s.x, tz - s.z);
    float m = std::max(std::max(fabsf(d.x), fabsf(d.y)), 0.001f);
    float k = (s.w * 0.5f) / m;
    return { s.x + d.x * k, s.top, s.z + d.y * k };
}

static void build() {
    std::mt19937 rng(15151u);
    auto U = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    const float TOP = bo::TOP;
    bo::shell({ 0.42f, 0.52f, 0.66f }, { 0.78f, 0.85f, 0.92f });

    const Material rock = bo::mat({ 0.30f, 0.34f, 0.41f }, TEX_CONCRETE, 9.0f);
    const Material darkRock = bo::mat({ 0.20f, 0.23f, 0.29f }, TEX_CONCRETE, 7.0f);
    const Material snow = bo::mat({ 0.90f, 0.94f, 0.99f }, TEX_CONCRETE, 12.0f, 0.25f, 24.0f);
    const Material ice = bo::mat({ 0.62f, 0.82f, 0.96f }, TEX_GLASS, 5.0f, 0.7f, 64.0f);
    const Material stone = bo::mat({ 0.58f, 0.60f, 0.66f }, TEX_PANEL, 4.0f);
    const Material laneMat = bo::mat({ 0.66f, 0.70f, 0.76f }, TEX_TILE, 4.0f);
    const Material turret = bo::metal({ 0.52f, 0.56f, 0.62f });
    const Material blue = bo::glow({ 0.30f, 0.65f, 1.0f }, 3.5f);
    const Material red = bo::glow({ 1.0f, 0.32f, 0.25f }, 3.5f);
    const Material frost = bo::glow({ 0.55f, 0.85f, 1.0f }, 1.6f);
    const glm::vec3 blueC(0.30f, 0.65f, 1.0f), redC(1.0f, 0.32f, 0.25f), frostC(0.55f, 0.85f, 1.0f);

    // ---------------- 외길 (윗면 LY) ----------------
    const float LY = 30.0f, LW = 9.0f, LEND = 58.0f;
    bo::span({ -LEND, LY - 2, -LW }, { -5, LY, LW }, laneMat);
    bo::span({ 5, LY - 2, -LW }, { LEND, LY, LW }, laneMat);
    bo::span({ -5, LY - 2, -LW }, { 5, LY, -4 }, laneMat);  // 가운데는 얼음 틈 (세로 포털 길)
    bo::span({ -5, LY - 2, 4 }, { 5, LY, LW }, laneMat);
    bo::box({ 0, LY - 0.1f, -4.1f }, { 10, 0.2f, 0.2f }, frost, false);
    bo::box({ 0, LY - 0.1f, 4.1f }, { 10, 0.2f, 0.2f }, frost, false);
    bo::light({ 0, LY - 3, 0 }, frostC * 2.0f, 20.0f);

    // 부서진 난간
    for (float x = -LEND + 2; x < LEND - 1; x += 4.0f)
        for (int sd = -1; sd <= 1; sd += 2) {
            if (U(0, 1) < 0.3f) continue;
            float h = U(0.5f, 1.4f);
            bo::box({ x, LY + h * 0.5f, sd * (LW - 0.5f) }, { U(2.5f, 3.8f), h, 1.0f }, U(0, 1) < 0.5f ? ice : stone);
        }
    // 길 위 부서진 기둥 줄과 떨어진 조각
    for (float x = -50; x <= 50; x += 12.0f)
        for (int sd = -1; sd <= 1; sd += 2) {
            bo::column(x + U(-1, 1), sd * 6.0f, LY, LY + U(1.0f, 7.0f), 2.0f, stone);
            if (U(0, 1) < 0.5f) bo::box({ x + 2.5f, LY + 0.5f, sd * 4.8f }, { 2.5f, 1.0f, 1.5f }, stone);
        }

    // 교각: 다리 두 짝 + 위 상인방(밑이 동굴 통로) + 아치 어깨
    const float piers[] = { -46, -30, -14, 14, 30, 46 };
    for (float px : piers) {
        bo::span({ px - 3, 0, -8 }, { px + 3, LY - 2, -2.5f }, rock);
        bo::span({ px - 3, 0, 2.5f }, { px + 3, LY - 2, 8 }, rock);
        bo::span({ px - 3, 7, -2.5f }, { px + 3, LY - 2, 2.5f }, darkRock);
        for (int k = 1; k <= 3; ++k)
            bo::span({ px - 3 - k * 2.0f, LY - 2 - (4 - k) * 1.5f, -LW }, { px + 3 + k * 2.0f, LY - 2, LW }, darkRock);
        bo::box({ px, 3.5f, 0 }, { 0.3f, 0.3f, 4.6f }, frost, false);
    }

    // 포탑: 각 편 둘 (파랑 / 빨강)
    for (int s = -1; s <= 1; s += 2) {
        const Material& team = s < 0 ? blue : red;
        glm::vec3 tc = s < 0 ? blueC : redC;
        for (float tx : { 28.0f, 44.0f }) {
            float x = s * tx;
            bo::span({ x - 3.5f, LY, -3.5f }, { x + 3.5f, LY + 2, 3.5f }, stone);
            bo::column(x, 0, LY + 2, LY + 18, 3.5f, turret);
            bo::span({ x - 3, LY + 18, -3 }, { x + 3, LY + 21, 3 }, turret);
            for (int c = 0; c < 4; ++c)
                bo::column(x + ((c & 1) ? 2.5f : -2.5f), (c & 2) ? 2.5f : -2.5f, LY + 21, LY + 24, 0.8f, turret);
            bo::box({ x, LY + 23.0f, 0 }, glm::vec3(1.6f), team, false);
            bo::light({ x, LY + 23.0f, 0 }, tc * 3.0f, 24.0f);
        }
    }

    // 양 끝: 절벽 받침 + 억제기 단상 + 넥서스
    for (int s = -1; s <= 1; s += 2) {
        float sx = (float)s;
        const Material& team = s < 0 ? blue : red;
        glm::vec3 tc = s < 0 ? blueC : redC;
        bo::span({ sx * LEND, 0, -32 }, { sx * bo::H, LY, 32 }, rock);
        bo::span({ sx * LEND, LY, -32 }, { sx * bo::H, LY + 0.4f, 32 }, snow);
        bo::stairs({ sx * (LEND + 1), LY + 0.4f, 0 }, { sx, 0, 0 }, 6, 0.5f, 1.6f, 22, snow);
        bo::span({ sx * 68.6f, LY, -16 }, { sx * bo::H, LY + 3.4f, 16 }, snow);
        // 억제기
        bo::slab(sx * 72, 0, LY + 3.9f, 8, 8, stone, 0.5f);
        for (int c = 0; c < 4; ++c)
            bo::column(sx * 72 + ((c & 1) ? 3.2f : -3.2f), (c & 2) ? 3.2f : -3.2f, LY + 3.9f, LY + 6.5f, 0.7f, turret);
        bo::box({ sx * 72, LY + 6.5f, 0 }, { 2.6f, 2.6f, 2.6f }, team, false);
        bo::light({ sx * 72, LY + 6.5f, 0 }, tc * 2.5f, 18.0f);
        // 넥서스
        bo::span({ sx * 77, LY + 3.4f, -5 }, { sx * 87, LY + 11, 5 }, stone);
        bo::span({ sx * 78.5f, LY + 11, -3.5f }, { sx * 85.5f, LY + 13, 3.5f }, turret);
        for (int c = 0; c < 4; ++c)
            bo::column(sx * 82 + ((c & 1) ? 4.2f : -4.2f), (c & 2) ? 4.2f : -4.2f, LY + 11, LY + 18, 1.0f, ice);
        bo::box({ sx * 82, LY + 16, 0 }, { 3, 5, 3 }, team, false);
        bo::light({ sx * 82, LY + 16, 0 }, tc * 3.0f, 26.0f);
    }

    // 계단식 얼음 절벽: z 벽 쪽 전체 + 끝 절벽 옆
    for (float x = -bo::H + 5; x < bo::H; x += 10)
        for (float z = -bo::H + 5; z < bo::H; z += 10) {
            float ax = fabsf(x), az = fabsf(z);
            float edge = std::max(az - 58.0f, (ax > 56 && az > 32) ? ax - 50.0f : -1.0f);
            if (edge < 0) continue;
            float h = std::min(28.0f, 6.0f + edge * 0.9f + U(-3, 5));
            float x0 = std::max(x - 5, -bo::H), x1 = std::min(x + 5, bo::H), z0 = std::max(z - 5, -bo::H), z1 = std::min(z + 5, bo::H);
            bo::span({ x0, 0, z0 }, { x1, h, z1 }, U(0, 1) < 0.25f ? ice : rock);
            bo::span({ x0 + 0.5f, h, z0 + 0.5f }, { x1 - 0.5f, h + 0.5f, z1 - 0.5f }, snow);
        }

    // 오르는 길: 바닥 → 길 긴 계단 둘
    bo::stairs({ -20, 0, -58 }, { 0, 0, 1 }, 56, LY / 56.0f, 49.0f / 56.0f, 5, snow);
    bo::stairs({ 20, 0, 58 }, { 0, 0, -1 }, 56, LY / 56.0f, 49.0f / 56.0f, 5, snow);

    // 절벽 밑 동굴 (옆벽 둘 + 지붕)
    const float caveX[] = { -40, -8, 26 };
    int caveLights = 0;
    for (float cx : caveX)
        for (int sz = -1; sz <= 1; sz += 2) {
            float z0 = sz * 44.0f, z1 = sz * 58.0f;
            bo::span({ cx - 7, 0, z0 }, { cx - 5, 9, z1 }, rock);
            bo::span({ cx + 5, 0, z0 }, { cx + 7, 9, z1 }, rock);
            bo::span({ cx - 7.5f, 9, z0 }, { cx + 7.5f, 11, z1 }, darkRock);
            bo::span({ cx - 7, 11, z0 }, { cx + 7, 11.5f, z1 }, snow);
            bo::box({ cx, 4, sz * 57.8f }, { 6, 0.3f, 0.3f }, frost, false);
            for (int k = 0; k < 3; ++k) bo::column(cx + U(-3, 3), sz * U(47, 56), 0, U(1.5f, 4.0f), U(0.6f, 1.2f), ice);
            bo::light({ cx, 5, sz * 52.0f }, frostC * 1.8f, 16.0f);
            ++caveLights;
        }

    // 협곡 바닥 폐허: 8m 격자를 흔들어 부서진 기둥·무너진 벽·쓰러진 기둥·얼음 가시
    for (float x = -52; x <= 52; x += 8)
        for (float z = -54; z <= 54; z += 8) {
            float px = x + U(-2.5f, 2.5f), pz = z + U(-2.5f, 2.5f);
            float roll = U(0, 1), pick = U(0, 1);
            bool skip = false;
            if (fabsf(pz) < 11)
                for (float p : piers) if (fabsf(px - p) < 7) skip = true;          // 교각
            if (fabsf(px + 20) < 4.5f && pz < -6) skip = true;                      // 계단
            if (fabsf(px - 20) < 4.5f && pz > 6) skip = true;
            if (fabsf(px) < 7 && fabsf(pz) > 9 && fabsf(pz) < 23) skip = true;     // 아치 다리
            if (fabsf(pz) > 41)
                for (float cx : caveX) if (fabsf(px - cx) < 9) skip = true;        // 동굴
            if (fabsf(px) < 27 && fabsf(pz) < 27 && roll < 0.55f) skip = true;     // 싸움터는 절반 넘게 비움
            if (skip) continue;
            if (pick < 0.35f) {
                float h = U(3, 18);
                bo::column(px, pz, 0, h, 2.4f, stone);
                if (h > 11 && U(0, 1) < 0.6f) bo::slab(px, pz, h + 1.0f, 4, 4, stone, 1.0f);
                bo::slab(px, pz, 0.6f, 3.6f, 3.6f, stone, 0.6f);
            } else if (pick < 0.6f) {
                float L = U(5, 10), h = U(1.2f, 3.5f);
                bool ax = U(0, 1) < 0.5f;
                bo::box({ px, h * 0.5f, pz }, ax ? glm::vec3(L, h, 1.2f) : glm::vec3(1.2f, h, L), stone);
                bo::box({ px + (ax ? L * 0.3f : 0.0f), h + 0.5f, pz + (ax ? 0.0f : L * 0.3f) }, glm::vec3(1.4f, 1.0f, 1.4f), snow);
            } else if (pick < 0.8f) {
                bool ax = U(0, 1) < 0.5f;
                float L = U(6, 10);
                bo::box({ px, 1.0f, pz }, ax ? glm::vec3(L, 2, 2) : glm::vec3(2, 2, L), stone);
            } else {
                for (int k = 0; k < 3; ++k)
                    bo::column(px + U(-2, 2), pz + U(-2, 2), 0, U(4, 12), U(0.8f, 1.8f), ice);
            }
        }

    // 가운데 큰 아치 (부서진 상인방, 가운데 틈)
    for (int sd = -1; sd <= 1; sd += 2) {
        bo::span({ -4, 0, sd * 12.0f }, { 4, 6, sd * 20.0f }, stone);
        bo::span({ -3, 6, sd * 13.0f }, { 3, 70, sd * 19.0f }, stone);
        bo::span({ -3.6f, 34, sd * 12.4f }, { 3.6f, 36, sd * 19.6f }, darkRock);
    }
    bo::span({ -4, 70, -20 }, { 4, 75, -2.5f }, stone);
    bo::span({ -4, 70, 3.5f }, { 4, 74, 20 }, stone);
    bo::span({ -2, 74, 8 }, { 2, 76, 16 }, snow);

    // 떠 있는 얼음 폐허 섬
    const Isle15 isles[] = { { -36, 28, 40, 14 }, { -16, 52, 52, 12 }, { 14, 46, 62, 14 }, { 44, 32, 40, 12 },
                             { 28, -40, 56, 14 }, { -8, -48, 66, 12 }, { -44, -34, 42, 14 } };
    const int nIsle = 7;
    for (int i = 0; i < nIsle; ++i) {
        const Isle15& is = isles[i];
        bo::slab(is.x, is.z, is.top, is.w, is.w, snow, 0.5f);
        bo::slab(is.x, is.z, is.top - 0.5f, is.w, is.w, rock, 3.0f);
        bo::slab(is.x + U(-1, 1), is.z + U(-1, 1), is.top - 3.5f, is.w * 0.65f, is.w * 0.65f, rock, 4.0f);
        bo::slab(is.x + U(-1, 1), is.z + U(-1, 1), is.top - 7.5f, is.w * 0.35f, is.w * 0.35f, darkRock, 5.0f);
        for (int k = 0; k < 4; ++k) {
            float L = U(3, 9);
            bo::box({ is.x + U(-is.w * 0.3f, is.w * 0.3f), is.top - 3.5f - L * 0.5f, is.z + U(-is.w * 0.3f, is.w * 0.3f) }, { 0.8f, L, 0.8f }, ice);
        }
        for (int k = 0; k < 2; ++k) bo::column(is.x + U(-4, 4), is.z + U(-4, 4), is.top, is.top + U(2, 7), 1.8f, stone);
        bo::box({ is.x + U(-3, 3), is.top + 0.6f, is.z + U(-3, 3) }, { U(3, 6), 1.2f, 1.0f }, stone);
        if (i % 2 == 0) bo::light({ is.x, is.top + 4, is.z }, frostC * 1.5f, 20.0f);
    }
    // 섬 고리 디딤돌
    for (int i = 0; i < nIsle; ++i) {
        const Isle15& a = isles[i];
        const Isle15& b = isles[(i + 1) % nIsle];
        hop(rim15(a, b.x, b.z), rim15(b, a.x, a.z), 2.5f, ice);
    }
    // 길 → 섬
    hop({ -36, LY, LW }, rim15(isles[0], -36, LW), 2.5f, ice);
    hop({ 44, LY, LW }, rim15(isles[3], 44, LW), 2.5f, ice);
    hop({ -44, LY, -LW }, rim15(isles[6], -44, -LW), 2.5f, ice);

    // 끝쪽 얼음 첨탑 (절벽에서 솟음)
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            for (int k = 0; k < 6; ++k) {
                float w = 10.0f - k * 1.5f;
                bo::span({ sx * 66.0f - w * 0.5f, k * 12.5f, sz * 46.0f - w * 0.5f },
                         { sx * 66.0f + w * 0.5f, (k + 1) * 12.5f, sz * 46.0f + w * 0.5f }, (k % 2) ? ice : rock);
            }

    // ---------------- 위: 천장 들보, 고드름, 매달린 덩이, 높은 발판 ----------------
    for (float c : { -60.0f, -30.0f, 30.0f, 60.0f }) {
        bo::span({ -bo::H + 3, TOP - 6, c - 1.2f }, { bo::H - 3, TOP - 3, c + 1.2f }, darkRock);
        bo::span({ c - 1.2f, TOP - 9, -bo::H + 3 }, { c + 1.2f, TOP - 6, bo::H - 3 }, darkRock);
    }
    for (int i = 0; i < 50; ++i) {
        float x = U(-82, 82), z = U(-82, 82);
        if (fabsf(x) < 12 && fabsf(z) < 12) continue;
        float L = U(8, 45), w = U(1.2f, 3.5f);
        bo::box({ x, TOP - L * 0.5f, z }, { w, L, w }, ice);
    }
    for (int i = 0; i < 8; ++i) {
        float x = U(-70, 70), z = U(-70, 70);
        if (fabsf(x) < 15 && fabsf(z) < 15) continue;
        float y = U(86, 100), s = U(5, 8);
        bo::box({ x, y, z }, glm::vec3(s), U(0, 1) < 0.5f ? ice : stone);
        bo::column(x, z, y + s * 0.5f, TOP - 3, 0.6f, darkRock);
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float x = sx * 30.0f, z = sz * 30.0f;
            bo::slab(x, z, 104, 12, 12, rock, 2.0f);
            bo::slab(x, z, 104.4f, 11, 11, snow, 0.4f);
            bo::column(x, z, 104.4f, TOP - 6, 1.0f, darkRock);
            bo::light({ x, 107, z }, frostC * 1.4f, 18.0f);
        }
    bo::bridge({ -24, 104, -30 }, { 24, 104, -30 }, 3, ice, 1.1f, &stone);
    bo::bridge({ -24, 104, 30 }, { 24, 104, 30 }, 3, ice, 1.1f, &stone);
    bo::bridge({ -30, 104, -24 }, { -30, 104, 24 }, 3, ice, 1.1f, &stone);
    bo::bridge({ 30, 104, -24 }, { 30, 104, 24 }, 3, ice, 1.1f, &stone);
    (void)caveLights;
}

REGISTER_ROOM(RoomDef{ 15, "HOWLING ABYSS", nullptr, build, nullptr, nullptr, STYLE_REAL });
