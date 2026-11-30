// 9번 칸: 프루티거 에어로 (블록아웃, 상자만)
// 2000년대 낙관적인 광택 미감: 하늘색 벽, 잔디 초록 바닥, 둥근 느낌의 흰 포드(모서리 깎은 상자 셋), 유리 단, 물웅덩이, 떠다니는 비눗방울.
// 아래(0~20m): 0.5m 씩 오르는 계단식 잔디 언덕 8개, 가장자리 턱이 있는 물웅덩이, 가운데 근처 분수·유리 온실·언덕 위 정자, 흰 포드 엄폐물.
// 중간(20~80m): 사분면마다 가는 흰 탑 4개(20·40·60m 둥근 데크) 를 유리 다리 4개가 잇고(20/40/60m),
//              T1(남서)·T4(북동) 옆 유리 꺾인 계단이 0→60m. 사이를 잔디 뜬섬과 비눗방울이 채운다.
// 위(80m+): 높은 비눗방울, 140~165m 큰 구름 포드, 해(빛나는 포드), 174m 채광 들보.
#include "blockout.h"

static const Material GRASS = bo::mat({ 0.38f, 0.78f, 0.30f }, TEX_CONCRETE, 8.0f, 0.25f, 24.0f);
static const Material GRASS2 = bo::mat({ 0.46f, 0.84f, 0.34f }, TEX_CONCRETE, 8.0f, 0.25f, 24.0f);
static const Material WHITE = bo::mat({ 0.96f, 0.97f, 1.0f }, -1, 6.0f, 0.9f, 96.0f);
static const Material GLASS = bo::mat({ 0.60f, 0.85f, 0.98f }, TEX_GLASS, 4.0f, 0.9f, 96.0f);
static const Material WATER{ glm::vec3(0.15f, 0.55f, 0.95f), 1.0f, 128.0f, 0.15f, PAT_PLAIN, TEX_GLASS, 8.0f };
static const Material LIME = bo::mat({ 0.55f, 0.90f, 0.20f }, -1, 6.0f, 0.8f, 64.0f);
static const Material AQUA = bo::mat({ 0.20f, 0.78f, 0.85f }, -1, 6.0f, 0.8f, 64.0f);
static const Material CHROME = bo::metal({ 0.85f, 0.90f, 0.95f });
static const Material BUBBLE = bo::glow({ 0.72f, 0.93f, 1.0f }, 1.2f);
static const Material CLOUD{ glm::vec3(0.97f, 0.98f, 1.0f), 0.3f, 16.0f, 0.35f, PAT_PLAIN };
static const Material SUN = bo::glow({ 1.0f, 0.95f, 0.72f }, 4.0f);
static const Material JET = bo::glow({ 0.55f, 0.92f, 1.0f }, 2.0f);

namespace { struct AB { glm::vec3 lo, hi; }; }
static std::vector<AB> reserved;
static bool freeAt(glm::vec3 lo, glm::vec3 hi) {
    for (const AB& b : reserved)
        if (lo.x < b.hi.x && hi.x > b.lo.x && lo.y < b.hi.y && hi.y > b.lo.y && lo.z < b.hi.z && hi.z > b.lo.z) return false;
    return true;
}
static void reserve(glm::vec3 lo, glm::vec3 hi) { reserved.push_back({ glm::min(lo, hi), glm::max(lo, hi) }); }

// 둥근 느낌 상자: 모서리를 e 만큼 깎은 상자 셋 (가운데 c, 크기 s)
static void pod(glm::vec3 c, glm::vec3 s, float e, const Material& m, bool solid = true) {
    bo::box(c, { s.x, s.y - 2 * e, s.z - 2 * e }, m, solid);
    bo::box(c, { s.x - 2 * e, s.y, s.z - 2 * e }, m, solid);
    bo::box(c, { s.x - 2 * e, s.y - 2 * e, s.z }, m, solid);
}

// 계단식 잔디 언덕: 칸마다 0.5m 오르고 0.6m 좁아짐 (걸어 오를 수 있음)
static float hill(float cx, float cz, float r0) {
    int n = (int)((r0 - 2.0f) / 0.6f);
    for (int i = 0; i < n; ++i) {
        float rr = r0 - 0.6f * i;
        bo::slab(cx, cz, 0.5f * (i + 1), 2.0f * rr, 2.0f * rr, (i % 2) ? GRASS2 : GRASS, 0.5f);
    }
    return 0.5f * n;
}

// 물웅덩이: 0.7m 흰 턱 + 0.4m 물 (위를 걸을 수 있음)
static void pool(float x, float z, float w, float d) {
    float t = 0.8f;
    bo::box({ x, 0.35f, z - d * 0.5f + t * 0.5f }, { w, 0.7f, t }, WHITE);
    bo::box({ x, 0.35f, z + d * 0.5f - t * 0.5f }, { w, 0.7f, t }, WHITE);
    bo::box({ x - w * 0.5f + t * 0.5f, 0.35f, z }, { t, 0.7f, d - 2 * t }, WHITE);
    bo::box({ x + w * 0.5f - t * 0.5f, 0.35f, z }, { t, 0.7f, d - 2 * t }, WHITE);
    bo::slab(x, z, 0.4f, w - 2 * t, d - 2 * t, WATER, 0.4f);
}

// 꺾인 계단 (room_05 와 같음): 칸 0.5m 오름, 5m 마다 층참. y1 - y0 은 5 의 배수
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

// 가는 흰 탑: 줄기 + 10m 마다 크롬 고리 + 20·40·60m 둥근 데크 + 꼭대기 유리 공. sz ≠ 0 이면 그쪽(z)에 0→60m 유리 계단
static void tower(float cx, float cz, float h, float sz) {
    bo::column(cx, cz, 0.0f, h, 4.0f, WHITE);
    for (float y = 10.0f; y < h; y += 10.0f) bo::box({ cx, y, cz }, { 5.0f, 0.4f, 5.0f }, CHROME);
    for (float y : { 20.0f, 40.0f, 60.0f }) pod({ cx, y - 0.6f, cz }, { 16.0f, 1.2f, 16.0f }, 0.5f, y == 40.0f ? GLASS : WHITE);
    pod({ cx, 62.5f, cz }, { 6.0f, 5.0f, 6.0f }, 1.5f, WHITE);
    pod({ cx, h + 4.0f, cz }, { 8.0f, 8.0f, 8.0f }, 2.0f, GLASS);
    reserve({ cx - 9.0f, 0.0f, cz - 9.0f }, { cx + 9.0f, h + 9.0f, cz + 9.0f });
    if (sz != 0.0f) {
        switchback(cx, cz + sz * 13.0f, 0.0f, 60.0f, true, GLASS, WHITE);
        for (float y : { 20.0f, 40.0f, 60.0f })   // 층참(x = cx - 6.5) → 데크
            bo::span({ cx - 8.0f, y - 0.6f, cz + sz * 7.0f }, { cx - 5.0f, y, cz + sz * 10.0f }, GLASS);
        reserve({ cx - 9.0f, 0.0f, cz + sz * 9.0f }, { cx + 9.0f, 64.0f, cz + sz * 17.0f });
    }
}

static void glassBridge(glm::vec3 a, glm::vec3 b) {
    bo::bridge(a, b, 4.0f, GLASS, 1.0f, &CHROME);
    reserve(a - glm::vec3(3.0f, 2.0f, 3.0f), b + glm::vec3(3.0f, 3.5f, 3.0f));
}

static void build() {
    bo::shell({ 0.55f, 0.80f, 0.98f }, { 0.35f, 0.75f, 0.30f });
    std::mt19937 r(9u * 7919u + 3u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };
    reserved.clear();
    reserve({ -10, 0, -10 }, { 10, 16, 10 });   // 바닥 가운데 (시작 자리)
    reserve({ -70, 150, -70 }, { -54, 166, -54 });   // 해 자리

    // ===== 중간: 탑 4개 + 유리 다리 =====
    tower(-45.0f, -40.0f, 70.0f, -1.0f);   // T1 남서 (계단 남쪽)
    tower(45.0f, -40.0f, 85.0f, 0.0f);     // T2 남동
    tower(-45.0f, 45.0f, 75.0f, 0.0f);     // T3 북서
    tower(45.0f, 45.0f, 70.0f, 1.0f);      // T4 북동 (계단 북쪽)
    glassBridge({ -38.0f, 40.0f, -40.0f }, { 38.0f, 40.0f, -40.0f });   // T1 ↔ T2
    glassBridge({ 45.0f, 60.0f, -33.0f }, { 45.0f, 60.0f, 38.0f });     // T2 ↔ T4
    glassBridge({ -38.0f, 20.0f, 45.0f }, { 38.0f, 20.0f, 45.0f });     // T3 ↔ T4
    glassBridge({ -45.0f, 60.0f, -33.0f }, { -45.0f, 60.0f, 38.0f });   // T1 ↔ T3

    // ===== 가운데 근처: 분수, 유리 온실, 언덕 위 정자, 웅덩이 =====
    pool(18.0f, -18.0f, 16.0f, 16.0f);
    pod({ 18.0f, 5.0f, -18.0f }, { 3.0f, 10.0f, 3.0f }, 0.6f, WHITE);
    pod({ 18.0f, 4.0f, -18.0f }, { 8.0f, 0.8f, 8.0f }, 0.3f, WHITE);
    pod({ 18.0f, 8.0f, -18.0f }, { 5.0f, 0.6f, 5.0f }, 0.2f, WHITE);
    bo::box({ 18.0f, 13.0f, -18.0f }, { 0.8f, 6.0f, 0.8f }, JET, false);
    pod({ 18.0f, 17.0f, -18.0f }, glm::vec3(2.4f), 0.7f, BUBBLE);
    reserve({ 9, 0, -27 }, { 27, 20, -9 });
    // 유리 온실 (-22, -20): 벽 네 면 (문틈 둘) + 둥근 지붕 + 안에 나무
    {
        const float gx = -22.0f, gz = -20.0f, hw = 8.0f, wh = 8.0f;
        bo::span({ gx - hw, 0, gz - hw }, { gx + hw, wh, gz - hw + 0.4f }, GLASS);
        bo::span({ gx - hw, 0, gz + hw - 0.4f }, { gx - 2.0f, wh, gz + hw }, GLASS);
        bo::span({ gx + 2.0f, 0, gz + hw - 0.4f }, { gx + hw, wh, gz + hw }, GLASS);
        bo::span({ gx - hw, 0, gz - hw }, { gx - hw + 0.4f, wh, gz + hw }, GLASS);
        bo::span({ gx + hw - 0.4f, 0, gz - hw }, { gx + hw, wh, gz - 2.0f }, GLASS);
        bo::span({ gx + hw - 0.4f, 0, gz + 2.0f }, { gx + hw, wh, gz + hw }, GLASS);
        pod({ gx, wh + 1.0f, gz }, { 2 * hw + 1.0f, 2.0f, 2 * hw + 1.0f }, 0.6f, GLASS);
        pod({ gx, wh + 3.0f, gz }, { 10.0f, 2.0f, 10.0f }, 0.6f, GLASS);
        bo::column(gx, gz, 0.0f, 4.0f, 0.6f, bo::mat({ 0.5f, 0.35f, 0.2f }, -1));
        pod({ gx, 5.0f, gz }, { 4.5f, 3.0f, 4.5f }, 0.8f, GRASS2);
        reserve({ gx - hw - 1, 0, gz - hw - 1 }, { gx + hw + 1, 14, gz + hw + 1 });
    }
    {
        float ht = hill(-20.0f, 20.0f, 11.0f);
        pod({ -20.0f, ht + 1.5f, 20.0f }, { 3.6f, 3.0f, 3.6f }, 0.6f, WHITE);
        bo::column(-20.0f, 20.0f, ht + 3.0f, ht + 6.0f, 0.3f, CHROME);
        pod({ -20.0f, ht + 7.0f, 20.0f }, { 6.0f, 0.8f, 6.0f }, 0.3f, LIME);
        reserve({ -32, 0, 8 }, { -8, ht + 9, 32 });
    }
    pool(20.0f, 22.0f, 12.0f, 12.0f);
    reserve({ 13, 0, 15 }, { 27, 2, 29 });

    // ===== 아래: 바깥 언덕과 웅덩이 =====
    struct HillAt { float x, z, r; };
    for (HillAt hl : { HillAt{ -65, 5, 16 }, HillAt{ 62, 8, 14 }, HillAt{ 0, 70, 15 }, HillAt{ 5, -70, 13 },
                       HillAt{ -72, -72, 12 }, HillAt{ 72, -72, 12 }, HillAt{ -72, 72, 10 } }) {
        float ht = hill(hl.x, hl.z, hl.r);
        reserve({ hl.x - hl.r, 0, hl.z - hl.r }, { hl.x + hl.r, ht + 3, hl.z + hl.r });
        if (r() % 2 == 0) pod({ hl.x, ht + 1.2f, hl.z }, { 3.0f, 2.4f, 3.0f }, 0.6f, r() % 2 ? WHITE : GLASS);
    }
    pool(-70.0f, -28.0f, 12.0f, 16.0f);
    pool(70.0f, -25.0f, 12.0f, 12.0f);
    pool(25.0f, 72.0f, 12.0f, 10.0f);
    pool(-30.0f, 70.0f, 14.0f, 10.0f);
    for (glm::vec4 p : { glm::vec4(-70, -28, 12, 16), glm::vec4(70, -25, 12, 12), glm::vec4(25, 72, 12, 10), glm::vec4(-30, 70, 14, 10) })
        reserve({ p.x - p.z * 0.5f, 0, p.y - p.w * 0.5f }, { p.x + p.z * 0.5f, 2, p.y + p.w * 0.5f });

    // 흰 포드·유리 포드 엄폐물, 연두 벤치, 유리 칸막이
    for (int n = 0, placed = 0; n < 80 && placed < 16; ++n) {
        float x = U(-82, 82), z = U(-82, 82), w = U(3, 7), d = U(3, 7), h = U(2.5f, 5.0f);
        if (fabsf(x) < 12.0f && fabsf(z) < 12.0f) continue;
        glm::vec3 lo(x - w * 0.5f, 0, z - d * 0.5f), hi(x + w * 0.5f, h, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(1.5f, 0, 1.5f), hi + glm::vec3(1.5f, 0, 1.5f))) continue;
        reserve(lo, hi);
        ++placed;
        pod({ x, h * 0.5f, z }, { w, h, d }, std::min({ w, h, d }) * 0.2f, r() % 3 == 0 ? GLASS : WHITE);
    }
    for (int n = 0, placed = 0; n < 40 && placed < 8; ++n) {
        float x = U(-60, 60), z = U(-60, 60);
        bool ax = r() % 2 == 0;
        if (fabsf(x) < 12.0f && fabsf(z) < 12.0f) continue;
        glm::vec3 s = ax ? glm::vec3(3.0f, 0.5f, 1.0f) : glm::vec3(1.0f, 0.5f, 3.0f);
        if (!freeAt(glm::vec3(x, 0, z) - s, glm::vec3(x, 1, z) + s)) continue;
        reserve(glm::vec3(x, 0, z) - s * 0.5f, glm::vec3(x, 1, z) + s * 0.5f);
        ++placed;
        bo::box({ x, 0.25f, z }, s, LIME);
    }
    for (glm::vec2 p : { glm::vec2(-4, 18), glm::vec2(4, -24), glm::vec2(-26, 4), glm::vec2(26, 2), glm::vec2(10, 12), glm::vec2(-10, -6) }) {
        bool ax = fabsf(p.y) > fabsf(p.x);
        glm::vec3 s = ax ? glm::vec3(6.0f, 3.0f, 0.4f) : glm::vec3(0.4f, 3.0f, 6.0f);
        if (!freeAt(glm::vec3(p.x, 0, p.y) - s * 0.5f, glm::vec3(p.x, 0, p.y) + s * 0.5f)) continue;
        bo::box({ p.x, 1.5f, p.y }, s, GLASS);
        bo::box({ p.x, 3.1f, p.y }, s * glm::vec3(1, 0, 1) + glm::vec3(0, 0.2f, 0) + (ax ? glm::vec3(0, 0, 0.2f) : glm::vec3(0.2f, 0, 0)), AQUA);
    }

    // ===== 중간: 잔디 뜬섬 (위 잔디 + 아래 흰 구름 포드) =====
    for (int n = 0, placed = 0; n < 80 && placed < 14; ++n) {
        float x = U(-75, 75), z = U(-75, 75), top = U(26, 85), w = U(10, 18), d = U(10, 18);
        glm::vec3 lo(x - w * 0.5f, top - 7.0f, z - d * 0.5f), hi(x + w * 0.5f, top + 6.0f, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(2), hi + glm::vec3(2))) continue;
        reserve(lo, hi);
        ++placed;
        pod({ x, top - 0.8f, z }, { w, 1.6f, d }, 0.5f, (placed % 2) ? GRASS : GRASS2);
        pod({ x, top - 2.6f, z }, { w * 0.75f, 2.4f, d * 0.75f }, 0.8f, CLOUD);
        pod({ x + U(-1, 1), top - 4.6f, z + U(-1, 1) }, { w * 0.4f, 2.2f, d * 0.4f }, 0.7f, CLOUD);
        int kind = r() % 3;
        if (kind == 0) {
            bo::slab(x, z, top + 0.5f, w * 0.5f, d * 0.5f, GRASS2, 0.5f);
            bo::slab(x, z, top + 1.0f, w * 0.25f, d * 0.25f, GRASS, 0.5f);
        } else if (kind == 1) {
            pod({ x, top + 1.5f, z }, { 4.0f, 3.0f, 4.0f }, 0.8f, r() % 2 ? WHITE : GLASS);
        } else {
            bo::slab(x, z, top + 0.3f, w * 0.5f, d * 0.5f, WATER, 0.3f);
        }
    }

    // ===== 떠다니는 비눗방울 (작은 상자 뭉치, 붙잡을 수 있음) =====
    for (int n = 0, placed = 0; n < 160 && placed < 52; ++n) {
        float rr = U(0.8f, 3.5f);
        glm::vec3 c(U(-84, 84), U(14, 150), U(-84, 84));
        if (!freeAt(c - glm::vec3(rr + 1.0f), c + glm::vec3(rr + 1.0f))) continue;
        reserve(c - glm::vec3(rr), c + glm::vec3(rr));
        ++placed;
        pod(c, glm::vec3(2.0f * rr), rr * 0.35f, BUBBLE);
    }

    // ===== 위: 구름 포드, 해, 채광 들보 =====
    for (int n = 0, placed = 0; n < 50 && placed < 12; ++n) {
        float x = U(-72, 72), z = U(-72, 72), y = U(140, 162), w = U(16, 32), d = U(12, 24), h = U(5, 9);
        if (fabsf(x) < 20.0f && fabsf(z) < 20.0f) continue;
        glm::vec3 lo(x - w * 0.5f, y - h * 0.5f, z - d * 0.5f), hi(x + w * 0.5f, y + h * 0.5f, z + d * 0.5f);
        if (!freeAt(lo, hi)) continue;
        reserve(lo, hi);
        ++placed;
        pod({ x, y, z }, { w, h, d }, h * 0.3f, CLOUD);
        pod({ x + w * 0.2f, y + h * 0.45f, z - d * 0.1f }, { w * 0.5f, h * 0.6f, d * 0.6f }, h * 0.18f, CLOUD);
    }
    pod({ -62.0f, 158.0f, -62.0f }, glm::vec3(14.0f), 4.0f, SUN);
    for (float t = -60.0f; t <= 60.1f; t += 30.0f) {
        bo::box({ 0.0f, 174.0f, t }, { 2.0f * bo::H - 0.5f, 1.0f, 1.0f }, WHITE);
        bo::box({ t, 174.0f, 0.0f }, { 1.0f, 1.0f, 2.0f * bo::H - 0.5f }, WHITE);
    }

    // ===== 빛: 하늘빛 격자 + 해 + 탑 데크 + 웅덩이 + 분수 =====
    for (float x : { -55.0f, 0.0f, 55.0f })
        for (float z : { -55.0f, 0.0f, 55.0f })
            bo::light({ x, 150.0f, z }, glm::vec3(1.0f, 0.98f, 0.93f) * 1.8f, 95.0f);
    bo::light({ -62.0f, 148.0f, -62.0f }, glm::vec3(1.0f, 0.92f, 0.7f) * 2.5f, 90.0f);
    for (glm::vec2 p : { glm::vec2(-45, -40), glm::vec2(45, -40), glm::vec2(-45, 45), glm::vec2(45, 45) })
        bo::light({ p.x, 43.0f, p.y }, glm::vec3(0.6f, 0.9f, 1.0f) * 1.5f, 30.0f);
    for (glm::vec2 p : { glm::vec2(-70, -28), glm::vec2(70, -25), glm::vec2(25, 72), glm::vec2(20, 22) })
        bo::light({ p.x, 1.5f, p.y }, glm::vec3(0.4f, 0.8f, 1.0f) * 1.5f, 15.0f);
    bo::light({ 18.0f, 14.0f, -18.0f }, glm::vec3(0.6f, 0.95f, 1.0f) * 2.0f, 22.0f);
    bo::light({ -20.0f, 12.0f, 20.0f }, glm::vec3(0.8f, 1.0f, 0.6f) * 1.5f, 18.0f);
}

REGISTER_ROOM(RoomDef{ 9, "FRUTIGER AERO", nullptr, build, nullptr, nullptr, STYLE_REAL });
