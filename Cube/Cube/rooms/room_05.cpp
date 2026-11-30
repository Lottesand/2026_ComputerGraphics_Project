// 5번 칸: 서든어택 '웨어하우스' 느낌의 창고 (블록아웃, 상자만. 배치는 새로 짬)
// 아래(0~20m): 북서·남동 컨테이너 야적장(1~5단), 양쪽 x 벽 하역장(도크·트레일러), 남북 팔레트 줄과 지게차,
//              가운데 가까이 컨테이너 탑 두 개(30m) + 낱개 컨테이너 엄폐물.
// 중간(20~80m): 30m 가운데 캣워크 고리(동·서 꺾인 계단으로 오름) → 남쪽 계단으로 60m 갠트리 통로
//              → 북동·남서 고층 랙 블록(6m 마다 선반, 60m 지붕 데크, 옆에 0→60m 계단). 크레인에 매달린 컨테이너.
// 위(80m+): 천장 크레인 레일·거더와 훅, 150~166m 지붕 트러스, 매달린 고천장 등.
#include "blockout.h"

static const Material CONC = bo::mat({ 0.52f, 0.51f, 0.48f }, TEX_CONCRETE, 6.0f);
static const Material GRATE = bo::metal({ 0.40f, 0.42f, 0.45f });
static const Material STEEL = bo::metal({ 0.28f, 0.29f, 0.31f });
static const Material RACK_UP = bo::mat({ 0.14f, 0.28f, 0.58f }, TEX_METAL, 3.0f, 0.4f, 32.0f);
static const Material RACK_BEAM = bo::mat({ 0.92f, 0.45f, 0.08f }, TEX_METAL, 3.0f, 0.4f, 32.0f);
static const Material HAZARD = bo::mat({ 0.92f, 0.74f, 0.08f }, -1, 6.0f, 0.3f, 24.0f);
static const Material WOOD = bo::mat({ 0.62f, 0.47f, 0.28f }, TEX_CRATE, 2.0f);
static const Material DOCKDOOR = bo::mat({ 0.10f, 0.11f, 0.12f }, TEX_PANEL, 3.0f);
static const Material LAMP = bo::glow({ 1.0f, 0.9f, 0.7f }, 3.0f);
static const Material AMBER = bo::glow({ 1.0f, 0.55f, 0.1f }, 3.0f);
static const glm::vec3 BOX_COLS[] = {
    { 0.62f, 0.16f, 0.12f }, { 0.12f, 0.30f, 0.55f }, { 0.18f, 0.42f, 0.25f },
    { 0.85f, 0.48f, 0.12f }, { 0.75f, 0.72f, 0.66f }, { 0.45f, 0.20f, 0.40f },
};

static Material containerMat(std::mt19937& r) { return bo::mat(BOX_COLS[r() % 6], TEX_PANEL, 3.0f, 0.25f, 20.0f); }

// 컨테이너 하나 (14 x 3 x 3). 바닥 높이 y0
static void container(float x, float y0, float z, bool alongX, const Material& m) {
    glm::vec3 s = alongX ? glm::vec3(14.0f, 3.0f, 3.0f) : glm::vec3(3.0f, 3.0f, 14.0f);
    bo::box({ x, y0 + 1.5f, z }, s, m);
}

// 꺾인 계단: (cx, cz) 가운데 두 줄이 번갈아 오른다 (칸 0.5m 오름, 1m 나아감, 5m 마다 층참).
// y1 - y0 은 5 의 배수로. 마지막 층참 윗면 가운데를 돌려준다
static glm::vec3 switchback(float cx, float cz, float y0, float y1, bool alongX, const Material& m, const Material& spine) {
    const float rise = 0.5f, run = 1.0f, w = 3.0f, len = 10.0f;
    glm::vec3 A = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    glm::vec3 P = alongX ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
    glm::vec3 C(cx, 0, cz), land(cx, y0, cz);
    float y = y0;
    for (int i = 0; y < y1 - 0.01f; ++i) {
        float d = (i % 2 == 0) ? 1.0f : -1.0f;
        glm::vec3 from = C - A * (len * 0.5f * d) - P * (w * 0.5f * d);
        from.y = y;
        bo::stairs(from, A * d, 10, rise, run, w, m);
        y += 10 * rise;
        glm::vec3 lc = C + A * ((len * 0.5f + w * 0.5f) * d);
        bo::slab(lc.x, lc.z, y, alongX ? w : 2 * w, alongX ? 2 * w : w, m, 0.6f);
        land = glm::vec3(lc.x, y, lc.z);
    }
    bo::box({ cx, (y0 + y1) * 0.5f, cz }, alongX ? glm::vec3(len, y1 - y0, 0.3f) : glm::vec3(0.3f, y1 - y0, len), spine);
    return land;
}

// 팔레트 + 상자 1~3단
static void pallet(float x, float z, std::mt19937& r) {
    bo::box({ x, 0.08f, z }, { 1.4f, 0.16f, 1.4f }, WOOD);
    int n = 1 + r() % 3;
    for (int k = 0; k < n; ++k) bo::box({ x, 0.16f + 0.55f + 1.1f * k, z }, glm::vec3(1.1f), M_CRATE);
}

// 지게차 (s = 포크 방향 ±x)
static void forklift(float x, float z, float s) {
    bo::box({ x, 0.9f, z }, { 2.4f, 1.2f, 1.3f }, HAZARD);
    bo::box({ x - s * 0.9f, 1.0f, z }, { 0.6f, 1.4f, 1.3f }, M_DARK);       // 균형추
    bo::box({ x - s * 0.2f, 2.3f, z }, { 1.4f, 0.1f, 1.3f }, M_DARK);       // 운전석 지붕
    bo::box({ x + s * 1.3f, 1.9f, z }, { 0.2f, 3.6f, 1.0f }, M_DARK);       // 마스트
    bo::box({ x + s * 2.1f, 0.15f, z }, { 1.4f, 0.1f, 0.9f }, M_DARK);      // 포크
}

// 고층 랙 블록: x0~x1, 줄 4개(z = zs*(32 + 14k)), 6m 마다 선반, 60m 지붕 데크
static void rackBlock(float x0, float x1, float zs, std::mt19937& r) {
    float xm = (x0 + x1) * 0.5f;
    for (int k = 0; k < 4; ++k) {
        float zc = zs * (32.0f + 14.0f * k);
        for (float x = x0; x <= x1 + 0.1f; x += 10.0f)
            for (float dz : { -1.4f, 1.4f }) bo::column(x, zc + dz, 0.0f, 60.0f, 0.4f, RACK_UP);
        for (int l = 0; l <= 9; ++l) {
            float y = 6.0f * l;
            if (l > 0) bo::slab(xm, zc, y, x1 - x0, 3.0f, RACK_BEAM, 0.4f);
            int n = (l == 0) ? 3 : (int)(r() % 3);
            for (int c = 0; c < n; ++c) {
                float px = x0 + 3.0f + (float)(r() % 44);
                float hgt = 1.0f + (r() % 3) * 0.6f;
                bo::box({ px, y + hgt * 0.5f, zc }, { 2.2f, hgt, 2.2f }, M_CRATE);
            }
        }
    }
    bo::slab(xm, zs * 55.0f, 60.0f, x1 - x0, 50.0f, RACK_BEAM, 1.0f);
}

// 컨테이너 야적장 (sx, sz = 사분면 부호). 안쪽 모서리는 1단 + 오르는 상자 계단
static void yard(float sx, float sz, std::mt19937& r) {
    const float cols[] = { 41.0f, 58.0f, 75.0f };
    const float rows[] = { 36.0f, 39.2f, 50.0f, 53.2f, 64.0f, 67.2f, 78.0f };
    for (float cx : cols)
        for (float rz : rows) {
            bool corner = cx == 41.0f && rz == 36.0f;
            if (!corner && r() % 7 == 0) continue;
            int h = corner ? 1 : 1 + (int)(r() % 5);
            float jx = corner ? 0.0f : ((int)(r() % 5) - 2) * 0.4f;
            for (int l = 0; l < h; ++l)
                container(sx * cx + jx + ((l % 2) ? 0.3f : 0.0f), 3.0f * l, sz * rz, true, containerMat(r));
        }
    for (int i = 0; i < 3; ++i) {
        float top = 0.9f * (i + 1);
        bo::box({ sx * (33.4f - 1.2f * (2 - i)), top * 0.5f, sz * 36.0f }, { 1.2f, top, 3.0f }, M_CRATE);
    }
}

// 천장 크레인 훅 (레일 밑 119m 에서 yH 까지 줄). load 면 밑에 컨테이너
static void hook(float x, float z, float yH, bool load, std::mt19937& r) {
    bo::box({ x, (119.0f + yH) * 0.5f, z }, { 0.25f, 119.0f - yH, 0.25f }, STEEL);
    bo::box({ x, yH - 1.0f, z }, { 2.2f, 2.0f, 2.2f }, HAZARD);
    if (load) {
        bo::box({ x, yH - 2.5f, z }, { 0.2f, 1.0f, 2.8f }, STEEL);
        container(x, yH - 6.0f, z, true, containerMat(r));
    }
}

static void build() {
    bo::shell({ 0.36f, 0.38f, 0.37f }, { 0.42f, 0.41f, 0.38f });
    std::mt19937 r(5u * 7919u + 3u);

    // ===== 아래: 하역장 (±x 벽, z -28~28) =====
    for (float s : { -1.0f, 1.0f }) {
        bo::span({ s * 76.0f, 0.0f, -28.0f }, { s * (bo::H - 0.2f), 1.5f, 28.0f }, CONC);
        bo::box({ s * 75.9f, 1.3f, 0.0f }, { 0.2f, 0.4f, 56.0f }, HAZARD);
        for (float zc : { -21.0f, -7.0f, 7.0f, 21.0f }) {
            bo::box({ s * (bo::H - 0.15f), 4.5f, zc }, { 0.3f, 6.0f, 5.0f }, DOCKDOOR);
            bo::box({ s * (bo::H - 0.35f), 8.0f, zc }, { 0.2f, 0.35f, 5.0f }, AMBER, false);
            for (float dz : { -2.2f, 2.2f }) bo::box({ s * 75.7f, 1.0f, zc + dz }, { 0.6f, 0.8f, 0.6f }, M_DARK);
        }
        for (float zc : { s * -21.0f, s * 7.0f }) {  // 도크에 붙인 트레일러
            bo::box({ s * 69.0f, 2.9f, zc }, { 14.0f, 3.8f, 3.0f }, containerMat(r));
            bo::box({ s * 64.0f, 0.5f, zc }, { 3.0f, 1.0f, 3.2f }, M_DARK);
        }
        bo::stairs({ s * 73.0f, 0.0f, 0.0f }, { s, 0, 0 }, 3, 0.5f, 1.0f, 5.0f, CONC);
    }

    // ===== 아래: 컨테이너 야적장 (북서, 남동) =====
    yard(-1.0f, 1.0f, r);
    yard(1.0f, -1.0f, r);

    // ===== 가운데 근처: 컨테이너 탑 두 개 (30m, 층마다 방향을 엇갈림) + 고리로 잇는 판 =====
    for (float sg : { 1.0f, -1.0f }) {
        float cx = sg * 17.0f, cz = sg * 17.0f;
        for (int L = 0; L < 10; ++L)
            for (float o : { -3.0f, 0.0f, 3.0f }) {
                if (L % 2 == 0) container(cx, 3.0f * L, cz + o, true, containerMat(r));
                else container(cx + o, 3.0f * L, cz, false, containerMat(r));
            }
        bo::span({ sg * 23.0f, 29.4f, sg * 15.0f }, { sg * 27.5f, 30.0f, sg * 19.0f }, GRATE);
    }

    // ===== 가운데 엄폐물: 낱개 컨테이너, 콘크리트 방벽, 팔레트, 지게차 =====
    container(-17.0f, 0.0f, 12.0f, true, containerMat(r));
    container(-17.0f, 3.0f, 12.0f, true, containerMat(r));
    container(-22.0f, 0.0f, 22.0f, false, containerMat(r));
    container(17.0f, 0.0f, -12.0f, true, containerMat(r));
    container(22.0f, 0.0f, -21.0f, false, containerMat(r));
    container(22.0f, 3.0f, -21.0f, false, containerMat(r));
    for (glm::vec2 p : { glm::vec2(-6, 18), glm::vec2(10, -24), glm::vec2(-24, -4), glm::vec2(24, 4), glm::vec2(4, 24), glm::vec2(-12, -24) }) {
        bool alongX = fabsf(p.y) > fabsf(p.x);
        bo::box({ p.x, 0.6f, p.y }, alongX ? glm::vec3(4.0f, 1.2f, 0.7f) : glm::vec3(0.7f, 1.2f, 4.0f), CONC);
    }
    for (glm::vec2 p : { glm::vec2(-10, 20), glm::vec2(-12, 22), glm::vec2(-24, 2), glm::vec2(12, -20), glm::vec2(14, -22), glm::vec2(25, -4), glm::vec2(2, -16), glm::vec2(-3, 14) })
        pallet(p.x, p.y, r);
    forklift(-14.0f, 4.0f, 1.0f);
    forklift(13.0f, -4.0f, -1.0f);

    // ===== 남북 팔레트 줄 =====
    for (float zr : { 46.0f, 60.0f, 74.0f })
        for (float x = -26.0f; x <= 18.0f; x += 3.5f)
            if (r() % 5 < 3) pallet(x, zr, r);
    for (float zr : { -52.0f, -64.0f, -76.0f })
        for (float x = -18.0f; x <= 26.0f; x += 3.5f)
            if (r() % 5 < 3) pallet(x, zr, r);
    container(0.0f, 0.0f, 54.0f, true, containerMat(r));
    container(6.0f, 0.0f, -58.0f, true, containerMat(r));
    forklift(-4.0f, 66.0f, 1.0f);
    forklift(10.0f, -70.0f, -1.0f);

    // ===== 중간: 고층 랙 블록 (북동, 남서) + 옆 계단 0→60m, 30m·60m 에서 선반으로 이음 =====
    rackBlock(30.0f, 80.0f, 1.0f, r);
    rackBlock(-80.0f, -30.0f, -1.0f, r);
    switchback(25.0f, 55.0f, 0.0f, 60.0f, false, GRATE, STEEL);
    switchback(-25.0f, -55.0f, 0.0f, 60.0f, false, GRATE, STEEL);
    for (float y : { 30.0f, 60.0f }) {
        bo::span({ 27.0f, y - 0.6f, 45.0f }, { 31.0f, y, 50.0f }, GRATE);
        bo::span({ -31.0f, y - 0.6f, -63.0f }, { -27.0f, y, -59.0f }, GRATE);
    }

    // ===== 중간: 30m 캣워크 고리 (반지름 28) + 기둥 + 랙 모서리 연결 =====
    const float R = 28.0f, RY = 30.0f;
    bo::bridge({ -26.5f, RY, -R }, { 26.5f, RY, -R }, 3.0f, GRATE, 0.0f);
    bo::bridge({ -26.5f, RY, R }, { 26.5f, RY, R }, 3.0f, GRATE, 0.0f);
    bo::bridge({ -R, RY, -26.5f }, { -R, RY, 26.5f }, 3.0f, GRATE, 0.0f);
    bo::bridge({ R, RY, -26.5f }, { R, RY, 26.5f }, 3.0f, GRATE, 0.0f);
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) {
            bo::slab(sx * R, sz * R, RY, 3.0f, 3.0f, GRATE, 0.6f);
            bo::column(sx * R, sz * R, 0.0f, RY - 0.6f, 0.8f, STEEL);
        }
    for (glm::vec2 p : { glm::vec2(0, R), glm::vec2(0, -R), glm::vec2(R, 0), glm::vec2(-R, 0) })
        bo::column(p.x, p.y, 0.0f, RY - 0.6f, 0.8f, STEEL);
    bo::slab(31.0f, 31.0f, RY, 5.0f, 5.0f, GRATE, 0.6f);
    bo::slab(-31.0f, -31.0f, RY, 5.0f, 5.0f, GRATE, 0.6f);
    // 바닥 → 고리: 동·서 꺾인 계단
    for (float s : { -1.0f, 1.0f }) {
        glm::vec3 L = switchback(s * 40.0f, 0.0f, 0.0f, RY, false, GRATE, STEEL);
        bo::bridge({ s * 37.0f, RY, L.z }, { s * 28.0f, RY, L.z }, 3.0f, GRATE, 0.0f);
    }

    // ===== 중간: 고리 남쪽 → 60m 갠트리 → 두 랙 지붕 =====
    bo::bridge({ -6.5f, RY, -26.5f }, { -6.5f, RY, -43.0f }, 3.0f, GRATE, 0.0f);
    glm::vec3 G = switchback(0.0f, -40.0f, RY, 60.0f, true, GRATE, STEEL);
    bo::bridge({ G.x - 1.5f, 60.0f, G.z }, { -30.0f, 60.0f, G.z }, 3.0f, GRATE, 1.1f, &HAZARD);
    bo::bridge({ G.x, 60.0f, G.z + 3.0f }, { G.x, 60.0f, 38.5f }, 3.0f, GRATE, 1.1f, &HAZARD);
    bo::slab(G.x, 40.0f, 60.0f, 3.0f, 3.0f, GRATE, 0.6f);
    bo::bridge({ G.x + 1.5f, 60.0f, 40.0f }, { 30.0f, 60.0f, 40.0f }, 3.0f, GRATE, 1.1f, &HAZARD);

    // ===== 위: 천장 크레인 (레일 x = ±70, 거더 z = -55, 10, 55) + 훅 =====
    for (float s : { -1.0f, 1.0f }) bo::box({ s * 70.0f, 118.0f, 0.0f }, { 2.0f, 2.0f, 2.0f * bo::H - 1.0f }, HAZARD);
    for (float zc : { -55.0f, 10.0f, 55.0f }) bo::box({ 0.0f, 119.8f, zc }, { 142.0f, 1.6f, 2.5f }, HAZARD);
    hook(-55.0f, 55.0f, 40.0f, true, r);
    hook(55.0f, 55.0f, 75.0f, false, r);
    hook(-55.0f, -55.0f, 75.0f, false, r);
    hook(55.0f, -55.0f, 40.0f, true, r);
    hook(-60.0f, 10.0f, 56.0f, true, r);
    hook(-20.0f, 10.0f, 85.0f, false, r);
    hook(20.0f, 10.0f, 71.0f, true, r);
    hook(60.0f, 10.0f, 56.0f, true, r);

    // ===== 위: 지붕 트러스 (150 ~ 166m) =====
    for (float z = -75.0f; z <= 75.1f; z += 15.0f) {
        bo::box({ 0.0f, 150.0f, z }, { 2.0f * bo::H - 0.5f, 1.5f, 1.0f }, STEEL);
        bo::box({ 0.0f, 166.0f, z }, { 2.0f * bo::H - 0.5f, 1.5f, 1.0f }, STEEL);
        for (float x = -75.0f; x <= 75.1f; x += 15.0f) bo::box({ x, 158.0f, z }, { 0.6f, 15.0f, 0.6f }, STEEL);
    }
    for (float x = -75.0f; x <= 75.1f; x += 15.0f) bo::box({ x, 167.5f, 0.0f }, { 0.8f, 1.5f, 2.0f * bo::H - 0.5f }, STEEL);

    // ===== 고천장 등 (매달림) + 빛 =====
    for (float x : { -60.0f, -20.0f, 20.0f, 60.0f })
        for (float z : { -60.0f, -20.0f, 20.0f, 60.0f }) {
            bo::box({ x, 146.0f, z }, { 0.15f, 8.0f, 0.15f }, STEEL);
            bo::box({ x, 141.5f, z }, { 2.4f, 1.0f, 2.4f }, LAMP);
            bo::light({ x, 139.0f, z }, glm::vec3(1.0f, 0.9f, 0.72f) * 2.0f, 75.0f);
        }
    for (float s : { -1.0f, 1.0f }) bo::light({ s * 80.0f, 7.0f, 0.0f }, glm::vec3(1.0f, 0.55f, 0.15f) * 2.0f, 30.0f);
    for (glm::vec2 p : { glm::vec2(0, R), glm::vec2(0, -R), glm::vec2(R, 0), glm::vec2(-R, 0) })
        bo::light({ p.x, RY + 3.0f, p.y }, glm::vec3(0.8f, 0.9f, 1.0f) * 1.5f, 25.0f);
    bo::light({ G.x, 63.0f, 0.0f }, glm::vec3(0.8f, 0.9f, 1.0f) * 1.5f, 25.0f);
    bo::light({ 12.0f, 63.0f, 40.0f }, glm::vec3(0.8f, 0.9f, 1.0f) * 1.5f, 25.0f);
}

REGISTER_ROOM(RoomDef{ 5, "WAREHOUSE", nullptr, build, nullptr, nullptr, STYLE_REAL });
