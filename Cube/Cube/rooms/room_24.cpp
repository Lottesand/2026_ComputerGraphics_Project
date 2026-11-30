// 24번 칸: 한국공학대학교 캠퍼스 (KOREA TECH) — 높이가 다른 강의동·도서관·유리 공학관이 광장을 둘러싸고 35m 구름다리로 이어진다
// 바닥 0~20m : 가운데 잔디 광장(잔디판·계단식 스탠드), 큰 계단과 도서관 앞 테라스(10m), 자전거 거치대·벤치·나무·가로등·생울타리, 학생회관
// 중간 20~80m: E 자 본관(45m, 날개 셋), 도서관(60m + 70m 유리 왕관), 강의동(25m + 35m 무대탑), 연구동 판상형(70m), 공학관 유리탑(100m),
//               건물마다 35m 발코니 고리와 그 사이 구름다리 다섯, 광장 위 60m 차양(천장에서 매단 살)
// 위 80m~    : 공학관 꼭대기(100m)와 안테나, 그 옆 매달린 전망대, 천장 트러스에 매단 태양광 패널
// 오르는 길  : ① 본관 가운데 날개 앞 꺾인 계단 → 35m 발코니  ② 광장 큰 계단 → 테라스(10m) → 꺾인 계단 → 도서관 발코니(35m)
#include "blockout.h"

static std::mt19937 roomRng;
static float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(roomRng); }

static const Material BRICK = bo::mat({ 0.64f, 0.34f, 0.26f }, TEX_PANEL, 4.0f);
static const Material CONC = bo::mat({ 0.82f, 0.82f, 0.80f }, TEX_CONCRETE, 5.0f);
static const Material GLASSF = bo::mat({ 0.42f, 0.62f, 0.80f }, TEX_GLASS, 6.0f, 0.8f, 64.0f);
static const Material NAVY = bo::mat({ 0.16f, 0.26f, 0.52f }, TEX_PANEL, 4.0f);
static const Material LAWN = bo::mat({ 0.36f, 0.60f, 0.30f }, -1);
static const Material PAVE = bo::mat({ 0.72f, 0.70f, 0.64f }, TEX_TILE, 3.0f, 0.2f, 24.0f);
static const Material STEEL = bo::metal({ 0.70f, 0.72f, 0.75f });
static const Material WOOD = bo::mat({ 0.60f, 0.42f, 0.26f }, TEX_CRATE, 2.0f);
static const Material LEAF = bo::mat({ 0.28f, 0.52f, 0.26f }, -1);
static const Material SOLAR = bo::metal({ 0.14f, 0.20f, 0.40f });
static const Material LAMPG = bo::glow({ 1.0f, 0.90f, 0.70f }, 3.0f);
static const Material COOLG = bo::glow({ 0.70f, 0.90f, 1.0f }, 2.0f);
static const glm::vec3 WARM(2.0f, 1.7f, 1.3f);

// 긴 상자는 조각내 둔다: 포털 자리에 걸린 조각만 빠진다 (a, b = 두 모서리)
static void longBox(glm::vec3 a, glm::vec3 b, const Material& m, float piece = 30.0f) {
    glm::vec3 d = b - a;
    int ax = (fabsf(d.x) >= fabsf(d.y) && fabsf(d.x) >= fabsf(d.z)) ? 0 : (fabsf(d.y) >= fabsf(d.z) ? 1 : 2);
    int n = std::max(1, (int)ceilf(fabsf(d[ax]) / piece));
    for (int i = 0; i < n; ++i) {
        glm::vec3 p = a, q = b;
        p[ax] = a[ax] + d[ax] * i / n;
        q[ax] = a[ax] + d[ax] * (i + 1) / n;
        bo::span(p, q, m);
    }
}

// 꺾인 계단: (x, z) 에서 +x 로 10칸(5m) 오르고, 층참에서 z+w 줄로 옮겨 -x 로 되돌아온다. flights 번.
// flights 가 홀수면 끝 칸은 (x+9, y0+5*flights, z) 에서 +x 를 본다
static void switchback(float x, float z, float y0, int flights, float w, const Material& step, const Material& landing) {
    for (int k = 0; k < flights; ++k) {
        bool fwd = (k % 2 == 0);
        float y = y0 + 5.0f * k;
        bo::stairs({ fwd ? x : x + 9.0f, y, z + (fwd ? 0.0f : w) }, { fwd ? 1.0f : -1.0f, 0.0f, 0.0f }, 10, 0.5f, 0.9f, w, step);
        if (k + 1 < flights) bo::slab(fwd ? x + 10.5f : x - 1.5f, z + w * 0.5f, y + 5.0f, 3.0f, w * 2.0f, landing, 0.6f);
    }
}

// 건물 덩어리 (속이 찬 상자): 5m 마다 층 띠, 긴 두 면에 세로 기둥살, 옥상 난간. garden 이면 옥상 정원
static void building(float x0, float z0, float x1, float z1, float y0, float h, const Material& body, const Material& band, bool garden) {
    bo::span({ x0, y0, z0 }, { x1, h, z1 }, body);
    for (float y = y0 + 5.0f; y < h - 0.5f; y += 5.0f) bo::span({ x0 - 0.4f, y - 0.3f, z0 - 0.4f }, { x1 + 0.4f, y + 0.3f, z1 + 0.4f }, band);
    bool alongX = (x1 - x0) >= (z1 - z0);
    float L = alongX ? x1 - x0 : z1 - z0;
    int fins = std::max(2, (int)(L / 6.0f));
    for (int i = 1; i < fins; ++i) {
        float u = (alongX ? x0 : z0) + L * i / fins;
        if (alongX) {
            bo::span({ u - 0.25f, y0, z0 - 0.7f }, { u + 0.25f, h, z0 }, band);
            bo::span({ u - 0.25f, y0, z1 }, { u + 0.25f, h, z1 + 0.7f }, band);
        } else {
            bo::span({ x0 - 0.7f, y0, u - 0.25f }, { x0, h, u + 0.25f }, band);
            bo::span({ x1, y0, u - 0.25f }, { x1 + 0.7f, h, u + 0.25f }, band);
        }
    }
    bo::span({ x0, h, z0 }, { x1, h + 0.5f, z0 + 0.4f }, band);   // 옥상 턱 (0.5m: 걸어 넘는다)
    bo::span({ x0, h, z1 - 0.4f }, { x1, h + 0.5f, z1 }, band);
    bo::span({ x0, h, z0 }, { x0 + 0.4f, h + 0.5f, z1 }, band);
    bo::span({ x1 - 0.4f, h, z0 }, { x1, h + 0.5f, z1 }, band);
    if (!garden) return;
    bo::span({ x0 + 2.0f, h, z0 + 2.0f }, { x1 - 2.0f, h + 0.3f, z1 - 2.0f }, LAWN);
    for (int k = 0; k < 3; ++k) {
        float x = rnd(x0 + 4.0f, x1 - 4.0f), z = rnd(z0 + 4.0f, z1 - 4.0f);
        bo::box({ x, h + 0.9f, z }, { 2.4f, 1.2f, 2.4f }, CONC);
        bo::column(x, z, h + 1.5f, h + 4.0f, 0.4f, WOOD);
        bo::box({ x, h + 5.0f, z }, { 3.0f, 2.4f, 3.0f }, LEAF);
    }
}

// 35m 발코니 고리: 건물 둘레로 폭 w 의 길
static void ring(float x0, float z0, float x1, float z1, float y, float w) {
    bo::span({ x0 - w, y - 0.6f, z0 - w }, { x1 + w, y, z0 }, PAVE);
    bo::span({ x0 - w, y - 0.6f, z1 }, { x1 + w, y, z1 + w }, PAVE);
    bo::span({ x0 - w, y - 0.6f, z0 }, { x0, y, z1 }, PAVE);
    bo::span({ x1, y - 0.6f, z0 }, { x1 + w, y, z1 }, PAVE);
}

static void build() {
    roomRng.seed(24u * 7919u + 3u);
    bo::shell({ 0.72f, 0.80f, 0.88f }, { 0.62f, 0.62f, 0.56f });

    // ---------- 건물 ----------
    // A: E 자 본관 (등뼈 + 남쪽으로 뻗은 날개 셋, 45m)
    building(-66.0f, 62.0f, 14.0f, 72.0f, 0.0f, 45.0f, BRICK, CONC, true);
    const float wingX[3] = { -66.0f, -32.0f, 2.0f };
    for (float wx : wingX) {
        building(wx, 32.0f, wx + 12.0f, 62.0f, 0.0f, 45.0f, BRICK, CONC, true);
        bo::span({ wx + 1.0f, 1.0f, 31.6f }, { wx + 11.0f, 44.0f, 32.0f }, GLASSF);   // 날개 끝 유리면
        bo::span({ wx + 3.0f, 0.0f, 30.0f }, { wx + 9.0f, 4.0f, 32.0f }, M_DARK);     // 입구
        if (wx != -32.0f) bo::slab(wx + 6.0f, 29.0f, 5.0f, 10.0f, 6.0f, CONC, 0.5f);  // 입구 차양 (가운데 날개 앞은 계단 자리)
        bo::light({ wx + 6.0f, 6.0f, 27.0f }, WARM, 25.0f);
        ring(wx, 32.0f, wx + 12.0f, 62.0f, 35.0f, 3.0f);
    }
    // B: 도서관 (60m, 서쪽 유리 벽, 70m 유리 왕관)
    building(36.0f, 20.0f, 66.0f, 56.0f, 0.0f, 60.0f, BRICK, CONC, true);
    bo::span({ 35.4f, 2.0f, 22.0f }, { 36.0f, 58.0f, 54.0f }, GLASSF);
    building(42.0f, 27.0f, 60.0f, 49.0f, 60.0f, 70.0f, GLASSF, NAVY, false);
    ring(36.0f, 20.0f, 66.0f, 56.0f, 35.0f, 3.0f);
    bo::light({ 32.0f, 14.0f, 38.0f }, WARM, 30.0f);
    bo::light({ 51.0f, 74.0f, 38.0f }, { 1.4f, 1.8f, 2.4f }, 35.0f);
    // C: 공학관 유리탑 (100m) + 안테나
    building(-70.0f, -70.0f, -46.0f, -40.0f, 0.0f, 100.0f, GLASSF, CONC, false);
    ring(-70.0f, -70.0f, -46.0f, -40.0f, 35.0f, 3.0f);
    bo::column(-58.0f, -55.0f, 100.0f, 140.0f, 2.0f, STEEL);
    bo::box({ -58.0f, 128.0f, -55.0f }, { 8.0f, 0.6f, 8.0f }, STEEL);
    bo::box({ -58.0f, 141.0f, -55.0f }, { 1.2f, 2.0f, 1.2f }, bo::glow({ 1.0f, 0.2f, 0.2f }, 4.0f));
    bo::light({ -58.0f, 104.0f, -55.0f }, WARM, 35.0f);
    bo::light({ -42.0f, 8.0f, -55.0f }, WARM, 25.0f);
    // D: 강의동 (25m) + 무대탑 (35m, 구름다리 둘이 닿는다)
    building(30.0f, -70.0f, 70.0f, -36.0f, 0.0f, 25.0f, CONC, NAVY, true);
    building(30.0f, -60.0f, 70.0f, -40.0f, 25.0f, 35.0f, BRICK, CONC, false);
    bo::light({ 26.0f, 8.0f, -50.0f }, WARM, 25.0f);
    // E: 연구동 판상형 (70m, 유리 앞면)
    building(-76.0f, -24.0f, -56.0f, 20.0f, 0.0f, 70.0f, GLASSF, NAVY, true);
    ring(-76.0f, -24.0f, -56.0f, 20.0f, 35.0f, 3.0f);
    bo::light({ -52.0f, 8.0f, 0.0f }, WARM, 25.0f);
    // S: 학생회관 (광장 남동쪽 가까운 큰 덩어리, 30m 옥상 정원)
    building(10.0f, -26.0f, 26.0f, -10.0f, 0.0f, 30.0f, GLASSF, CONC, true);
    bo::span({ 12.0f, 0.0f, -10.0f }, { 18.0f, 4.0f, -9.6f }, M_DARK);
    bo::light({ 15.0f, 6.0f, -6.0f }, WARM, 22.0f);

    // ---------- 35m 구름다리 (발코니 고리끼리) ----------
    bo::bridge({ 17.0f, 35.0f, 44.0f }, { 33.0f, 35.0f, 44.0f }, 4.0f, PAVE, 1.1f, &GLASSF);      // 본관 동쪽 날개 - 도서관
    bo::bridge({ -61.0f, 35.0f, 29.0f }, { -61.0f, 35.0f, 23.0f }, 4.0f, PAVE, 1.1f, &GLASSF);    // 본관 서쪽 날개 - 연구동
    bo::bridge({ -63.0f, 35.0f, -27.0f }, { -63.0f, 35.0f, -37.0f }, 4.0f, PAVE, 1.1f, &GLASSF);  // 연구동 - 공학관
    bo::bridge({ -43.0f, 35.0f, -50.0f }, { 30.0f, 35.0f, -50.0f }, 4.0f, PAVE, 1.1f, &GLASSF);   // 공학관 - 무대탑
    bo::bridge({ 60.0f, 35.0f, -40.0f }, { 60.0f, 35.0f, 17.0f }, 4.0f, PAVE, 1.1f, &GLASSF);     // 무대탑 - 도서관
    bo::column(-8.0f, -50.0f, 0.0f, 34.4f, 3.0f, CONC);
    bo::column(60.0f, -12.0f, 0.0f, 34.4f, 3.0f, CONC);
    for (glm::vec3 p : { glm::vec3(25.0f, 38.0f, 44.0f), glm::vec3(-8.0f, 38.0f, -50.0f), glm::vec3(60.0f, 38.0f, -12.0f), glm::vec3(-62.0f, 38.0f, -32.0f) })
        bo::light(p, { 1.4f, 1.6f, 2.0f }, 30.0f);

    // ---------- 오르는 길 ----------
    // ① 본관 가운데 날개 앞 꺾인 계단 (0 → 35) + 발코니로 잇는 판
    switchback(-37.0f, 25.0f, 0.0f, 7, 3.0f, CONC, PAVE);
    bo::slab(-26.0f, 26.75f, 35.0f, 4.0f, 6.5f, PAVE, 0.6f);
    // ② 광장 큰 계단 (속이 찬 단, 0 → 10) → 도서관 앞 테라스 → 꺾인 계단 (10 → 35) → 도서관 발코니
    for (int i = 0; i < 20; ++i) bo::span({ 12.0f + 0.9f * i, 0.0f, 2.0f }, { 12.9f + 0.9f * i, 0.5f * (i + 1), 14.0f }, PAVE);
    bo::span({ 30.0f, 0.0f, 0.0f }, { 40.0f, 10.0f, 16.0f }, CONC);
    switchback(40.0f, 4.0f, 10.0f, 5, 3.0f, CONC, PAVE);
    bo::slab(51.0f, 10.25f, 35.0f, 4.0f, 15.5f, PAVE, 0.6f);

    // ---------- 광장 위 60m 차양: 천장 트러스에서 매단 살 ----------
    for (float z = -24.0f; z <= 24.1f; z += 6.0f) bo::box({ 0.0f, 59.7f, z }, { 50.0f, 0.6f, 2.4f }, CONC);
    for (int s = -1; s <= 1; s += 2) {
        bo::box({ s * 25.0f, 59.0f, 0.0f }, { 1.2f, 1.2f, 50.0f }, STEEL);
        bo::column(s * 25.0f, -24.0f, 60.0f, bo::TOP, 0.4f, STEEL);
        bo::column(s * 25.0f, 24.0f, 60.0f, bo::TOP, 0.4f, STEEL);
        bo::light({ s * 12.0f, 56.0f, 0.0f }, WARM, 40.0f);
    }

    // ---------- 광장 바닥: 잔디판, 계단식 스탠드, 조형물 ----------
    bo::box({ -17.0f, 0.2f, -17.0f }, { 12.0f, 0.4f, 12.0f }, LAWN);
    bo::box({ -17.0f, 0.2f, 15.0f }, { 12.0f, 0.4f, 10.0f }, LAWN);
    bo::box({ 18.0f, 0.2f, 22.0f }, { 10.0f, 0.4f, 6.0f }, LAWN);
    for (int t = 0; t < 3; ++t) bo::span({ -16.0f, 0.0f, 20.0f + t * 2.7f }, { 8.0f, 0.5f * (t + 1), 22.7f + t * 2.7f }, CONC);
    bo::span({ -20.0f, 0.0f, -2.0f }, { -18.0f, 6.0f, 2.0f }, NAVY);       // 학교 상징 조형물
    bo::span({ -20.0f, 6.0f, -4.0f }, { -18.0f, 8.0f, 4.0f }, NAVY);
    bo::box({ 0.0f, 0.5f, -20.0f }, { 8.0f, 1.0f, 1.0f }, LEAF);           // 생울타리
    bo::box({ -2.0f, 0.5f, -14.0f }, { 1.0f, 1.0f, 6.0f }, LEAF);

    // ---------- 바닥 덮개: 나무, 벤치, 가로등, 생울타리, 자전거 거치대 (건물·계단 자리는 피해서) ----------
    const glm::vec4 keep[14] = {
        { -26.0f, 52.0f, 44.0f, 22.0f }, { 51.0f, 38.0f, 19.0f, 22.0f }, { -58.0f, -55.0f, 16.0f, 19.0f }, { 50.0f, -53.0f, 24.0f, 21.0f },
        { -66.0f, -2.0f, 14.0f, 26.0f }, { 18.0f, -18.0f, 11.0f, 11.0f }, { -31.0f, 26.5f, 11.0f, 5.0f }, { 30.0f, 8.0f, 24.0f, 9.0f },
        { -8.0f, -50.0f, 3.0f, 3.0f }, { 60.0f, -12.0f, 3.0f, 3.0f }, { -4.0f, 24.0f, 13.0f, 5.0f }, { -17.0f, -17.0f, 7.0f, 7.0f },
        { -17.0f, 15.0f, 7.0f, 6.0f }, { -19.0f, 0.0f, 2.0f, 5.0f } };
    auto clearAt = [&](float x, float z, float r) {
        for (const glm::vec4& k : keep)
            if (fabsf(x - k.x) < k.z + r && fabsf(z - k.y) < k.w + r) return false;
        return true;
    };
    auto spot = [&](float r, float lim, glm::vec2& out) {
        for (int t = 0; t < 40; ++t) {
            out = { rnd(-lim, lim), rnd(-lim, lim) };
            if (clearAt(out.x, out.y, r) && !(fabsf(out.x) < 10.0f && fabsf(out.y) < 10.0f)) return true;
        }
        return false;
    };
    glm::vec2 p;
    for (int k = 0; k < 30; ++k)
        if (spot(2.5f, 82.0f, p)) {
            float h = rnd(5.0f, 8.0f);
            bo::column(p.x, p.y, 0.0f, h, 0.7f, WOOD);
            bo::box({ p.x, h + 1.5f, p.y }, { 5.0f, 3.0f, 5.0f }, LEAF);
            bo::box({ p.x, h + 3.6f, p.y }, { 3.0f, 1.5f, 3.0f }, LEAF);
        }
    for (int k = 0; k < 20; ++k)
        if (spot(1.5f, 80.0f, p)) {
            bool ax = k % 2 == 0;
            bo::box({ p.x, 0.5f, p.y }, ax ? glm::vec3(2.4f, 0.15f, 0.7f) : glm::vec3(0.7f, 0.15f, 2.4f), WOOD);
            bo::box({ p.x, 0.22f, p.y }, ax ? glm::vec3(2.0f, 0.44f, 0.5f) : glm::vec3(0.5f, 0.44f, 2.0f), STEEL);
            bo::box({ p.x + (ax ? 0.0f : 0.35f), 0.9f, p.y + (ax ? 0.35f : 0.0f) }, ax ? glm::vec3(2.4f, 0.7f, 0.1f) : glm::vec3(0.1f, 0.7f, 2.4f), WOOD);
        }
    int lamps = 0;
    for (int k = 0; k < 16; ++k)
        if (spot(1.0f, 80.0f, p)) {
            bo::column(p.x, p.y, 0.0f, 6.0f, 0.3f, STEEL);
            bo::box({ p.x, 6.2f, p.y }, { 1.2f, 0.4f, 0.6f }, LAMPG, false);
            if (lamps++ < 4) bo::light({ p.x, 6.0f, p.y }, WARM, 22.0f);
        }
    for (int k = 0; k < 12; ++k)
        if (spot(3.5f, 80.0f, p)) bo::box({ p.x, 0.6f, p.y }, k % 2 ? glm::vec3(6.0f, 1.2f, 1.2f) : glm::vec3(1.2f, 1.2f, 6.0f), LEAF);
    const glm::vec2 racks[5] = { { -45.0f, 25.0f }, { 22.0f, -32.0f }, { -38.0f, -36.0f }, { 74.0f, 10.0f }, { -10.0f, -32.0f } };
    for (int r = 0; r < 5; ++r) {
        const glm::vec2& c = racks[r];
        bo::box({ c.x, 0.1f, c.y }, { 9.0f, 0.2f, 0.4f }, STEEL);
        for (int i = 0; i < 8; ++i) {
            float x = c.x - 3.9f + i * 1.1f;
            bo::box({ x, 0.6f, c.y }, { 0.1f, 1.0f, 0.8f }, STEEL);
            if ((i + r) % 3 != 0) bo::box({ x + 0.3f, 0.6f, c.y }, { 0.15f, 1.1f, 1.8f }, (i + r) % 2 ? NAVY : BRICK);
        }
    }
    bo::box({ -45.0f, 3.2f, -8.0f }, { 3.0f, 0.3f, 8.0f }, GLASSF);       // 버스 정류장
    bo::box({ -46.4f, 1.6f, -8.0f }, { 0.2f, 3.2f, 8.0f }, GLASSF);
    bo::box({ -45.0f, 0.5f, -8.0f }, { 1.0f, 0.2f, 6.0f }, WOOD);

    // ---------- 위 띠: 천장 트러스, 매단 태양광 패널, 공학관 옆 매달린 전망대 ----------
    for (float t : { -70.0f, -30.0f, 30.0f, 70.0f }) {
        longBox({ -bo::H, bo::TOP - 5.0f, t - 1.0f }, { bo::H, bo::TOP - 3.0f, t + 1.0f }, STEEL);
        longBox({ t - 1.0f, bo::TOP - 8.0f, -bo::H }, { t + 1.0f, bo::TOP - 6.0f, bo::H }, STEEL);
    }
    for (int k = 0; k < 12; ++k) {
        float x = (k % 4 < 2 ? -1.0f : 1.0f) * (k % 2 ? 30.0f : 70.0f), z = rnd(-75.0f, 75.0f), y = rnd(95.0f, 135.0f);
        bo::column(x, z, y, bo::TOP - 8.0f, 0.3f, STEEL);
        bo::box({ x, y - 0.3f, z }, { 14.0f, 0.6f, 8.0f }, SOLAR);
        bo::box({ x, y - 0.8f, z }, { 14.0f, 0.3f, 0.4f }, COOLG, false);
        if (k % 3 == 0) bo::light({ x, y - 3.0f, z }, { 1.2f, 1.6f, 2.2f }, 35.0f);
    }
    bo::bridge({ -46.0f, 100.0f, -55.0f }, { -26.0f, 100.0f, -55.0f }, 3.0f, PAVE, 1.1f, &GLASSF);
    bo::slab(-20.0f, -55.0f, 100.0f, 12.0f, 12.0f, PAVE, 1.0f);
    bo::column(-25.0f, -60.0f, 100.0f, bo::TOP, 0.5f, STEEL);
    bo::column(-15.0f, -50.0f, 100.0f, bo::TOP, 0.5f, STEEL);
}

REGISTER_ROOM(RoomDef{ 24, "KOREA TECH", nullptr, build, nullptr, nullptr, STYLE_REAL });
