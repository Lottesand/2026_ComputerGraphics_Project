// 19번 칸: 오버워치 맵 2 — 동양 산성 사원 (하나무라 느낌, 배치는 새로 짬)
// 바닥: 남쪽 안뜰(벚나무·석등·도리이 길·작은 집), 동쪽 거점 전각, 북쪽으로 4단 계단식 축대.
// 중간: 떠 있지 않은 오층탑 2채 + 축대 위 천수각, 계단탑 2개(남서·북동) → 탑 지붕·천수각 지붕으로 다리, 떠 있는 신사 섬들.
// 위: 천장 서까래 격자 + 매달린 등롱, 높은 지붕 섬 4개.
#include "blockout.h"

namespace r19 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 지그재그 계단탑: (x, z) 에서 x 방향으로 오가며 y0 → y0 + 6*flights. 줄마다 6m (0.5m × 12칸), 끝마다 계단참
static void stairTower(float x, float z, float y0, int flights, const Material& st, const Material& post) {
    float y = y0;
    for (int k = 0; k < flights; ++k) {
        float dir = (k % 2 == 0) ? 1.0f : -1.0f;
        float sx = x - dir * 4.8f;
        bo::stairs({ sx, y, z + (k % 2 == 0 ? -1.6f : 1.6f) }, { dir, 0, 0 }, 12, 0.5f, 0.8f, 3.0f, st);
        y += 6.0f;
        bo::slab(x + dir * 6.4f, z, y, 3.2f, 6.4f, st, 0.6f);
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) bo::column(x + sx * 8.2f, z + sz * 3.4f, y0, y + 3.0f, 0.6f, post);
}

static void sakuraTree(float x, float z, float base, const Material& trunk, const Material& bloom) {
    float h = rf(4.0f, 6.0f);
    bo::column(x, z, base, base + h, 1.0f, trunk);
    for (int i = 0; i < 3; ++i) {
        float w = rf(4.0f, 7.0f);
        bo::box({ x + rf(-1.5f, 1.5f), base + h + rf(0.0f, 2.0f), z + rf(-1.5f, 1.5f) }, { w, rf(2.0f, 3.0f), w * rf(0.8f, 1.2f) }, bloom);
    }
}

static void stoneLantern(float x, float z, float base, const Material& stone, const Material& lamp) {
    bo::box({ x, base + 0.8f, z }, { 0.5f, 1.6f, 0.5f }, stone);
    bo::box({ x, base + 1.9f, z }, { 0.8f, 0.6f, 0.8f }, lamp);
    bo::box({ x, base + 2.35f, z }, { 1.3f, 0.3f, 1.3f }, stone);
}

// 도리이: (x, z) 가운데, alongX 면 기둥이 x 방향으로 벌어진다 (길은 z 방향)
static void torii(float x, float z, bool alongX, float span, float h, const Material& red, const Material& black) {
    glm::vec3 a = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    for (int s = -1; s <= 1; s += 2) {
        glm::vec3 p = glm::vec3(x, 0, z) + a * (span * 0.5f * s);
        bo::column(p.x, p.z, 0.0f, h, 1.1f, red);
        bo::box({ p.x, 0.4f, p.z }, { 1.5f, 0.8f, 1.5f }, black);
    }
    glm::vec3 beam = a * (span + 4.0f) + glm::vec3(0, 0.9f, 0) + (glm::vec3(1, 0, 1) - a) * 1.4f;
    bo::box({ x, h + 0.45f, z }, beam, black);
    bo::box({ x, h - 0.2f, z }, beam - a * 1.5f - glm::vec3(0, 0.3f, 0.3f), red);
    bo::box({ x, h - 2.0f, z }, a * (span + 1.0f) + glm::vec3(0, 0.6f, 0) + (glm::vec3(1, 0, 1) - a) * 0.8f, red);
}

// 작은 집: 흰 벽 + 붉은 기둥 + 넓은 기와 지붕
static void house(float x, float z, float base, float w, float d, const Material& plaster, const Material& wood, const Material& roof) {
    bo::box({ x, base + 2.5f, z }, { w, 5.0f, d }, plaster);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) bo::column(x + sx * w * 0.5f, z + sz * d * 0.5f, base, base + 5.2f, 0.5f, wood);
    bo::slab(x, z, base + 6.0f, w + 3.0f, d + 3.0f, roof, 0.8f);
    bo::slab(x, z, base + 7.0f, w * 0.6f, d + 1.0f, roof, 1.0f);
}

// 오층탑: 층마다 몸통 + 넓은 지붕 (지붕 위가 싸움터), 처마 끝 들림, 꼭대기 상륜
static void pagoda(float x, float z, float w, int tiers, float th, const Material& plaster, const Material& wood,
                   const Material& roof, const Material& gold) {
    float y = 0.0f;
    for (int i = 0; i < tiers; ++i) {
        float bw = w - i * 1.6f, rw = bw + 8.0f;
        bo::box({ x, y + (th - 1.2f) * 0.5f, z }, { bw, th - 1.2f, bw }, plaster);
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) bo::column(x + sx * bw * 0.5f, z + sz * bw * 0.5f, y, y + th - 1.2f, 0.8f, wood);
        bo::box({ x, y + th - 2.0f, z }, { bw + 0.6f, 0.8f, bw + 0.6f }, wood);
        bo::slab(x, z, y + th, rw, rw, roof, 1.2f);
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                bo::box({ x + sx * (rw * 0.5f - 0.8f), y + th + 0.5f, z + sz * (rw * 0.5f - 0.8f) }, { 1.6f, 1.0f, 1.6f }, roof);
        y += th;
    }
    bo::box({ x, y + 1.5f, z }, { w - tiers * 1.6f, 3.0f, w - tiers * 1.6f }, roof);
    bo::column(x, z, y + 3.0f, y + 18.0f, 0.8f, gold);
    for (int i = 0; i < 5; ++i) bo::box({ x, y + 6.0f + i * 2.2f, z }, { 2.6f - i * 0.3f, 0.4f, 2.6f - i * 0.3f }, gold);
}

// 떠 있는 신사 섬: 바위 덩어리 + 마루 + 작은 전각
static void shrineIsland(float x, float z, float top, float w, const Material& rock, const Material& deck,
                         const Material& plaster, const Material& wood, const Material& roof) {
    bo::slab(x, z, top, w, w, deck, 1.0f);
    bo::box({ x, top - 3.0f, z }, { w * 0.8f, 4.0f, w * 0.8f }, rock);
    bo::box({ x + rf(-1, 1), top - 6.5f, z + rf(-1, 1) }, { w * 0.5f, 3.0f, w * 0.5f }, rock);
    bo::box({ x, top - 9.0f, z }, { w * 0.25f, 2.0f, w * 0.25f }, rock);
    house(x + w * 0.15f, z + w * 0.15f, top, w * 0.4f, w * 0.35f, plaster, wood, roof);
}

static void build() {
    rng.seed(19019u);
    bo::shell({ 0.66f, 0.74f, 0.86f }, { 0.64f, 0.58f, 0.48f });

    Material stone = bo::mat({ 0.66f, 0.63f, 0.57f }, TEX_CONCRETE, 5.0f);
    Material stoneD = bo::mat({ 0.48f, 0.46f, 0.44f }, TEX_CONCRETE, 5.0f);
    Material wood = bo::mat({ 0.82f, 0.20f, 0.14f }, TEX_PANEL, 4.0f);
    Material woodD = bo::mat({ 0.40f, 0.24f, 0.16f }, TEX_PANEL, 4.0f);
    Material black = bo::mat({ 0.14f, 0.12f, 0.12f }, -1);
    Material plaster = bo::mat({ 0.96f, 0.93f, 0.86f }, -1);
    Material roof = bo::mat({ 0.22f, 0.28f, 0.40f }, TEX_TILE, 3.0f, 0.3f, 24.0f);
    Material bloom = bo::mat({ 1.0f, 0.66f, 0.80f }, -1, 6.0f, 0.05f, 4.0f);
    Material moss = bo::mat({ 0.42f, 0.58f, 0.32f }, TEX_CONCRETE, 8.0f);
    Material gold = bo::metal({ 0.95f, 0.76f, 0.30f });
    Material lamp = bo::glow({ 1.0f, 0.72f, 0.38f }, 2.5f);
    Material point = bo::glow({ 0.35f, 0.85f, 1.0f }, 3.0f);
    Material banner = bo::mat({ 0.95f, 0.95f, 0.92f }, -1);

    // ---------- 바닥 0~20m ----------
    // 북쪽 축대 4단 (z 30 → 85, 3m 씩), 단마다 앞 계단 2곳
    for (int k = 0; k < 4; ++k) {
        float zf = 30.0f + 14.0f * k, top = 3.0f * (k + 1);
        bo::span({ -86, 0, zf }, { 86, top, 86 }, k % 2 ? stone : stoneD);
        bo::box({ 0, top + 0.2f, zf + 0.4f }, { 172, 0.4f, 0.6f }, woodD);  // 낮은 턱 (걸어서 넘음)
        for (float sx : { -40.0f + k * 4.0f, 40.0f - k * 4.0f })
            bo::stairs({ sx, top - 3.0f, zf - 4.2f }, { 0, 0, 1 }, 6, 0.5f, 0.7f, 4.0f, stone);
        for (int i = 0; i < 6; ++i) sakuraTree(rf(-80, 80), rf(zf + 3, zf + 12), top, woodD, bloom);
        for (int i = 0; i < 4; ++i) stoneLantern(rf(-80, 80), zf + 2.0f, top, stone, lamp);
        for (int i = 0; i < 2; ++i) house(rf(-70, 70), zf + 8.0f, top, rf(7, 10), 6.0f, plaster, wood, roof);
    }

    // 남쪽 안뜰: 작은 집, 벚나무, 석등
    for (int i = 0; i < 10; ++i) {
        float x = rf(-82, 82), z = rf(-84, -40);
        house(x, z, 0.0f, rf(7, 12), rf(6, 9), plaster, wood, roof);
    }
    for (int i = 0; i < 22; ++i) {
        float x = rf(-84, 84), z = rf(-84, 26);
        if (fabsf(x) < 30 && fabsf(z) < 30) continue;
        sakuraTree(x, z, 0.0f, woodD, bloom);
    }
    for (int i = 0; i < 18; ++i) {
        float x = rf(-80, 80), z = rf(-80, 25);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        stoneLantern(x, z, 0.0f, stone, lamp);
    }
    // 서쪽 도리이 길 (x 방향 참배길): 도리이 4개 + 돌길 + 양쪽 낮은 담
    bo::span({ -84, 0, -4 }, { -12, 0.2f, 4 }, stoneD);
    for (int i = 0; i < 4; ++i) torii(-72.0f + i * 15.0f, 0.0f, false, 9.0f, 9.0f + (i % 2), wood, black);
    for (float zs : { -7.0f, 7.0f })
        for (float x = -82.0f; x < -14.0f; x += 9.0f) bo::box({ x + 3.0f, 0.6f, zs }, { 6.0f, 1.2f, 0.6f }, plaster);

    // 가운데 근처 큰 덩어리: 이끼 낀 신성한 바위 + 작은 사당 (남동 사분면)
    bo::box({ -17, 1.5f, 17 }, { 12, 3, 12 }, stoneD);
    bo::box({ -17, 4.5f, 17 }, { 9, 3, 9 }, moss);
    bo::box({ -17, 7.5f, 17 }, { 6, 3, 6 }, stone);
    bo::stairs({ -17, 0, 8.5f }, { 0, 0, 1 }, 5, 0.6f, 0.5f, 3.0f, stone);
    torii(-17, 7.0f, true, 5.0f, 5.0f, wood, black);

    // 싸움터 엄폐물: 낮은 돌담, 나무 상자, 물통 (가운데 비움 지킴)
    for (int i = 0; i < 14; ++i) {
        float x = rf(-26, 26), z = rf(-26, 26);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        if (i % 3 == 0) bo::box({ x, 0.75f, z }, { 1.5f, 1.5f, 1.5f }, woodD);
        else if (i % 3 == 1) bo::box({ x, 0.6f, z }, rng() % 2 ? glm::vec3(5, 1.2f, 0.7f) : glm::vec3(0.7f, 1.2f, 5), stone);
        else bo::box({ x, 1.1f, z }, { 3, 2.2f, 3 }, plaster);
    }

    // 동쪽 거점 전각 (x 30~58, z -18~14): 기단 + 기둥 열 + 겹지붕, 안에 빛나는 거점
    {
        float cx = 44, cz = -2, W = 28, D = 32;
        bo::box({ cx, 0.3f, cz }, { W + 2, 0.6f, D + 2 }, stoneD);
        for (float x = -W / 2; x <= W / 2 + 0.1f; x += 4.0f)
            for (int s = -1; s <= 1; s += 2) bo::column(cx + x, cz + s * D / 2, 0.6f, 9.0f, 0.8f, wood);
        for (float z = -D / 2 + 4; z < D / 2; z += 4.0f)
            for (int s = -1; s <= 1; s += 2) bo::column(cx + s * W / 2, cz + z, 0.6f, 9.0f, 0.8f, wood);
        bo::box({ cx + W / 2, 4.0f, cz - 8 }, { 0.4f, 7, 8 }, plaster);  // 뒷벽 일부 (창호지)
        bo::box({ cx + W / 2, 4.0f, cz + 9 }, { 0.4f, 7, 6 }, plaster);
        bo::box({ cx, 4.0f, cz - D / 2 }, { 10, 7, 0.4f }, plaster);
        bo::slab(cx, cz, 10.2f, W + 8, D + 8, roof, 1.2f);
        bo::slab(cx, cz, 13.0f, W - 4, D, roof, 2.8f);
        bo::slab(cx, cz, 15.0f, W - 14, D - 6, roof, 2.0f);
        bo::box({ cx, 9.4f, cz }, { W + 0.6f, 0.8f, D + 0.6f }, wood);
        bo::box({ cx, 0.65f, cz }, { 9, 0.1f, 9 }, point, false);
        bo::box({ cx, 1.2f, cz }, { 2, 1.2f, 2 }, stone);
        for (int i = 0; i < 4; ++i) bo::box({ cx + rf(-10, 10), 0.6f + 0.6f, cz + rf(-12, 12) }, { 1.2f, 1.2f, 1.2f }, woodD);
        bo::light({ cx, 3.0f, cz }, { 0.4f, 0.9f, 1.2f }, 22.0f);
        // 전각 지붕으로 오르는 사다리 계단 (지붕 위 싸움)
        bo::stairs({ cx - W / 2 - 4, 0, cz + D / 2 + 6 }, { 1, 0, 0 }, 20, 0.5f, 0.8f, 3.0f, woodD);
        bo::slab(cx - W / 2 + 13.5f, cz + D / 2 + 6, 10.0f, 3.0f, 3.0f, woodD, 0.6f);
        bo::slab(cx - W / 2 + 13.5f, cz + D / 2 + 2.5f, 10.0f, 3.0f, 4.0f, woodD, 0.6f);
    }

    // ---------- 중간 20~80m ----------
    // 오층탑 A (남서): 12m 층, 지붕 높이 12·24·36·48·60
    pagoda(-50, -45, 16, 5, 12.0f, plaster, wood, roof, gold);
    pagoda(55, -55, 14, 5, 10.0f, plaster, wood, roof, gold);  // B 는 10m 층: 지붕 10·20·30·40·50

    // 계단탑 S1 (-20, -50): 0 → 36, 마지막 계단참이 -x 쪽 (x -28) → 탑 A 의 36m 지붕으로 다리
    stairTower(-20, -50, 0.0f, 6, woodD, wood);
    bo::bridge({ -27.5f, 36, -50 }, { -40.5f, 36, -50 }, 3.0f, woodD, 1.1f, &wood);
    // 30m 계단참 (+x 쪽, x -12) → 신사 섬 I5 (20, -50) 마루 30m
    shrineIsland(20, -50, 30.0f, 14.0f, stoneD, woodD, plaster, wood, roof);
    bo::bridge({ -12.5f, 30, -50 }, { 14, 30, -50 }, 3.0f, woodD, 1.1f, &wood);
    bo::bridge({ 26, 30, -50 }, { 46.5f, 30, -50 }, 3.0f, woodD, 1.1f, &wood);    // → 탑 B 30m 지붕

    // 천수각 C (0, 58): 돌 기단 0~18 + 층 4개 (지붕 27·36·45·54)
    {
        float cx = 0, cz = 58;
        for (int i = 0; i < 3; ++i) bo::box({ cx, 3.0f + i * 6.0f, cz }, { 32.0f - i * 2, 6, 30.0f - i * 2 }, i % 2 ? stone : stoneD);
        for (int i = 0; i < 4; ++i) {
            float y = 18.0f + 9.0f * i, bw = 26.0f - 4.0f * i;
            bo::box({ cx, y + 3.9f, cz }, { bw, 7.8f, bw * 0.9f }, plaster);
            for (float x = -bw / 2 + 2; x < bw / 2 - 1; x += 4.0f) bo::box({ cx + x, y + 4.0f, cz - bw * 0.45f - 0.1f }, { 1.6f, 2.0f, 0.2f }, black);
            bo::slab(cx, cz, y + 9.0f, bw + 8.0f, bw * 0.9f + 8.0f, roof, 1.2f);
            for (int sx = -1; sx <= 1; sx += 2) bo::box({ cx + sx * (bw / 2 + 3.5f), y + 9.6f, cz }, { 1.2f, 1.2f, 3.0f }, roof);
        }
        bo::box({ cx, 55.5f, cz }, { 14, 3, 6 }, roof);
        for (int sx = -1; sx <= 1; sx += 2) bo::box({ cx + sx * 6.5f, 58.0f, cz }, { 1.0f, 2.0f, 1.0f }, gold);  // 샤치호코
        bo::light({ cx, 50.0f, cz - 16 }, { 1.2f, 0.9f, 0.6f }, 30.0f);
    }
    // 계단탑 S2 (40, 65): 축대 3단(9m) 위 → 45, 마지막 계단참 -x 쪽 (x 32) → 천수각 45m 지붕
    stairTower(40, 65, 9.0f, 6, woodD, wood);
    bo::bridge({ 32.5f, 45, 65 }, { 12, 45, 65 }, 3.0f, woodD, 1.1f, &wood);
    // 천수각 36m 지붕 → 신사 섬 I4 (48, 48)
    shrineIsland(48, 46, 36.0f, 14.0f, stoneD, woodD, plaster, wood, roof);
    bo::bridge({ 14, 36, 46 }, { 42, 36, 46 }, 3.0f, woodD, 1.1f, &wood);

    // 탑 A 48m 지붕 → 섬 I1 (-50, 10) → 섬 I2 (-15, 10)
    shrineIsland(-50, 10, 48.0f, 14.0f, stoneD, woodD, plaster, wood, roof);
    bo::bridge({ -50, 48, -36.4f }, { -50, 48, 4 }, 3.0f, woodD, 1.1f, &wood);
    shrineIsland(-15, 10, 48.0f, 12.0f, stoneD, woodD, plaster, wood, roof);
    bo::bridge({ -44, 48, 10 }, { -20, 48, 10 }, 3.0f, woodD, 1.1f, &wood);
    // 가운데 위 큰 섬 (64m) 과 그 둘레 작은 섬
    shrineIsland(5, -8, 64.0f, 20.0f, stoneD, woodD, plaster, wood, roof);
    shrineIsland(-62, 55, 30.0f, 12.0f, stoneD, woodD, plaster, wood, roof);
    shrineIsland(65, 10, 26.0f, 14.0f, stoneD, woodD, plaster, wood, roof);
    shrineIsland(30, 22, 56.0f, 10.0f, stoneD, woodD, plaster, wood, roof);
    shrineIsland(-30, -15, 72.0f, 10.0f, stoneD, woodD, plaster, wood, roof);

    // 노보리 깃대 격자: 중간 띠 어디서나 25m 안에 줄 걸 데가 있게
    for (float gx = -70; gx <= 70; gx += 35)
        for (float gz = -70; gz <= 70; gz += 35) {
            float x = gx + rf(-4, 4), z = gz + rf(-4, 4);
            if ((fabsf(x) < 12 && fabsf(z) < 12) || (x < -10 && fabsf(z) < 9)) continue;
            if (glm::length(glm::vec2(x + 50, z + 45)) < 16 || glm::length(glm::vec2(x - 55, z + 55)) < 14 ||
                (fabsf(x) < 22 && fabsf(z - 58) < 20) || (fabsf(x - 44) < 18 && fabsf(z + 2) < 20)) continue;
            float h = rf(55, 78);
            bo::column(x, z, 0.0f, h, 1.0f, wood);
            bo::box({ x + 1.6f, h - 8.0f, z }, { 2.4f, 12.0f, 0.2f }, banner);
            bo::box({ x, h - 1.0f, z }, { 4.0f, 0.6f, 0.6f }, black);
        }

    // ---------- 위 80m+ ----------
    // 천장 서까래 격자 (150·154m) + 매달린 등롱
    for (float g = -60; g <= 60; g += 30) {
        bo::box({ 0, 150, g }, { 172, 2.0f, 2.0f }, woodD);
        bo::box({ g, 154, 0 }, { 2.0f, 2.0f, 172 }, woodD);
    }
    for (float gx = -60; gx <= 60; gx += 30)
        for (float gz = -60; gz <= 60; gz += 30) {
            float len = rf(10, 35);
            bo::box({ gx, 149 - len * 0.5f, gz }, { 0.3f, len, 0.3f }, black);
            bo::box({ gx, 147 - len, gz }, { 3.0f, 4.0f, 3.0f }, wood);
            bo::box({ gx, 147 - len, gz }, { 3.2f, 1.0f, 3.2f }, lamp);
        }
    // 높은 지붕 섬 4개 (95~115m): 마루 + 겹지붕 전각
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float x = sx * 45.0f + rf(-5, 5), z = sz * 45.0f + rf(-5, 5), top = rf(95, 115);
            shrineIsland(x, z, top, 22.0f, stoneD, woodD, plaster, wood, roof);
            bo::slab(x, z, top + 12.0f, 16, 16, roof, 1.2f);
            bo::column(x, z, top + 12.0f, 150.0f, 0.4f, black);  // 서까래에 매단 줄
            bo::light({ x, top + 4.0f, z }, { 1.1f, 0.75f, 0.5f }, 28.0f);
        }

    // ---------- 빛 ----------
    bo::light({ -50, 62, -45 }, { 1.2f, 0.8f, 0.5f }, 35.0f);
    bo::light({ 55, 62, -55 }, { 1.2f, 0.8f, 0.5f }, 35.0f);
    bo::light({ -20, 38, -50 }, { 1.0f, 0.7f, 0.5f }, 22.0f);
    bo::light({ 40, 47, 65 }, { 1.0f, 0.7f, 0.5f }, 22.0f);
    bo::light({ 5, 68, -8 }, { 1.0f, 0.75f, 0.55f }, 30.0f);
    bo::light({ -50, 52, 10 }, { 1.0f, 0.75f, 0.55f }, 24.0f);
    bo::light({ -45, 6, 0 }, { 1.2f, 0.6f, 0.4f }, 30.0f);   // 도리이 길
    bo::light({ -17, 11, 17 }, { 1.0f, 0.8f, 0.6f }, 18.0f);
    bo::light({ 0, 16, 45 }, { 1.0f, 0.75f, 0.55f }, 30.0f);
    bo::light({ -50, 6, -65 }, { 1.0f, 0.7f, 0.5f }, 28.0f);
    bo::light({ 40, 6, -70 }, { 1.0f, 0.7f, 0.5f }, 28.0f);
    bo::light({ 0, 130, 0 }, { 0.9f, 0.8f, 0.9f }, 60.0f);
}

}  // namespace r19

REGISTER_ROOM(RoomDef{ 19, "TEMPLE", nullptr, r19::build, nullptr, nullptr, STYLE_TOON });
