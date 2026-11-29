// 10번 칸: 성수동. 붉은 벽돌 공장·창고를 고친 카페 골목, 옥상 테라스, 철제 바깥 계단, 가운데 띠를 가로지르는 2호선 고가.
// 땅(0~20m): 바깥 고리에 벽돌 창고 격자(골목은 흔들어 시선을 끊음), 가운데 마당엔 컨테이너 카페·팔레트·벽돌 담·주차 차.
// 가운데(20~80m): z=12 를 따라 2호선 고가(윗면 24m, 기둥 16m 간격) + 네 귀퉁이 벽돌 공장 탑, 42m 철제 발코니 고리를 다리 4개로 잇는다.
//   오르는 길: 고가 역 계단 2곳(남·북, 0→24m), 공장 탑 바깥 지그재그 계단 2곳(0→42m). 급수탑·굴뚝 발판이 가운데 근처의 닻.
// 위(80m+): 굴뚝 꼭대기 발판(~100m), 천장 철골 트러스(146~150m)와 매달린 호이스트 블록·매달린 철판.
#include "blockout.h"

static std::vector<glm::vec4> s_keep;  // 땅 창고를 놓지 않을 사각형 (x0, z0, x1, z1)
static void keep(float x0, float z0, float x1, float z1) { s_keep.push_back({ x0, z0, x1, z1 }); }
static bool blocked(float x0, float z0, float x1, float z1) {
    for (const auto& k : s_keep)
        if (x0 < k.z && x1 > k.x && z0 < k.w && z1 > k.y) return true;
    return false;
}

// 지그재그 철제 계단: x 에서 +x 로 8m 오르고, 옆 줄(z + w)에서 되돌아온다. 줄 두 개는 z ~ z + 2w. 끝 층계참은 y1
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

static void build() {
    bo::shell({ 0.50f, 0.22f, 0.16f }, { 0.20f, 0.20f, 0.22f });
    s_keep.clear();
    std::mt19937 rng(1010u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

    const Material brick = bo::mat({ 0.62f, 0.25f, 0.17f }, TEX_TILE, 1.6f);
    const Material brickD = bo::mat({ 0.40f, 0.16f, 0.11f }, TEX_TILE, 1.6f);
    const Material brickL = bo::mat({ 0.72f, 0.36f, 0.26f }, TEX_TILE, 1.6f);
    const Material conc = bo::mat({ 0.58f, 0.57f, 0.55f });
    const Material steel = bo::metal({ 0.16f, 0.17f, 0.19f });
    const Material rust = bo::metal({ 0.50f, 0.27f, 0.14f });
    const Material glass = bo::mat({ 0.30f, 0.40f, 0.44f }, TEX_GLASS, 3.0f, 0.7f, 64.0f);
    const Material tankM = bo::metal({ 0.30f, 0.52f, 0.55f });
    const Material wood = bo::mat({ 0.55f, 0.40f, 0.24f }, TEX_CRATE, 2.0f);
    const Material green = bo::mat({ 0.22f, 0.40f, 0.20f }, -1);
    const Material trainM = bo::metal({ 0.78f, 0.80f, 0.82f });
    const Material line2 = bo::glow({ 0.15f, 0.85f, 0.30f }, 1.6f);
    const Material warm = bo::glow({ 1.0f, 0.72f, 0.42f }, 2.4f);
    const Material contM[3] = { bo::metal({ 0.15f, 0.30f, 0.45f }), bo::metal({ 0.62f, 0.50f, 0.20f }), rust };
    const Material carM[3] = { bo::metal({ 0.85f, 0.85f, 0.82f }), bo::metal({ 0.10f, 0.10f, 0.12f }), bo::metal({ 0.45f, 0.10f, 0.08f }) };
    const glm::vec3 warmL(1.0f, 0.70f, 0.42f);

    // ---- 2호선 고가 (가운데 띠, x 방향) ----
    const float VZ = 12.0f, VW = 10.0f, VT = 24.0f;
    bo::span({ -80, VT - 1.6f, VZ - VW * 0.5f }, { 80, VT, VZ + VW * 0.5f }, conc);
    for (float s : { -1.0f, 1.0f })  // 낮은 연석 (0.4m, 넘어 다닐 수 있음)
        bo::span({ -80, VT, VZ + s * VW * 0.5f - 0.2f }, { 80, VT + 0.4f, VZ + s * VW * 0.5f + 0.2f }, conc);
    for (float dz : { -2.2f, 2.2f }) bo::span({ -80, VT, VZ + dz - 0.1f }, { 80, VT + 0.25f, VZ + dz + 0.1f }, steel);
    for (float x = -72; x <= 72.1f; x += 16) {
        bo::column(x, VZ, 0, VT - 1.6f, 3.0f, conc);
        bo::span({ x - 2, VT - 3.2f, VZ - VW * 0.5f }, { x + 2, VT - 1.6f, VZ + VW * 0.5f }, conc);
    }
    for (int i = 0; i < 3; ++i) {  // 초록 띠 전동차
        float x0 = 22.0f + i * 14.0f;
        bo::span({ x0, VT + 0.3f, VZ - 1.6f }, { x0 + 13, VT + 3.9f, VZ + 1.6f }, trainM);
        bo::span({ x0 + 0.2f, VT + 1.6f, VZ - 1.65f }, { x0 + 12.8f, VT + 2.0f, VZ + 1.65f }, line2, false);
    }
    // 역 지붕 (고가 위, 닻)
    for (float x : { -34.0f, -20.0f, -6.0f })
        for (float s : { -1.0f, 1.0f }) bo::column(x, VZ + s * 4.4f, VT, VT + 5.0f, 0.4f, steel);
    bo::span({ -36, VT + 5.0f, VZ - 5.5f }, { -4, VT + 5.6f, VZ + 5.5f }, steel);
    // 역 계단: 남쪽(서) · 북쪽(동), 0 → 24m
    zigzag(-60, VZ - VW * 0.5f - 5.0f, 0, VT, 2.5f, steel);
    zigzag(46, VZ + VW * 0.5f, 0, VT, 2.5f, steel);
    keep(-64, 1, -48, 8);
    keep(42, 16, 60, 23);

    // ---- 네 귀퉁이 벽돌 공장 탑 + 42m 철제 발코니 고리 ----
    const float RING = 42.0f, HW = 8.0f;
    struct Tower { float x, z, h; };
    const Tower towers[4] = { { -38, -36, 56 }, { 38, -36, 64 }, { -38, 38, 48 }, { 38, 38, 70 } };
    for (int ti = 0; ti < 4; ++ti) {
        const Tower& t = towers[ti];
        keep(t.x - 12, t.z - 12, t.x + 12, t.z + 12);
        bo::box({ t.x, t.h * 0.5f, t.z }, { HW * 2, t.h, HW * 2 }, ti % 2 ? brick : brickL);
        for (float y = 5; y < t.h - 2; y += 6)  // 창 띠
            bo::box({ t.x, y, t.z }, { HW * 2 + 0.2f, 1.4f, HW * 2 + 0.2f }, glass, false);
        bo::box({ t.x, 2.0f, t.z }, { HW * 2 + 0.3f, 2.4f, HW * 2 + 0.3f }, warm, false);  // 1층 카페 불빛
        bo::slab(t.x, t.z, RING, HW * 2 + 6, HW * 2 + 6, steel, 0.6f);
        bo::slab(t.x, t.z, 24.0f, HW * 2 + 3, HW * 2 + 3, steel, 0.4f);  // 낮은 발코니 (닻)
        float r = t.h;
        // 옥상 난간
        bo::span({ t.x - HW, r, t.z - HW }, { t.x + HW, r + 1.1f, t.z - HW + 0.4f }, brickD);
        bo::span({ t.x - HW, r, t.z + HW - 0.4f }, { t.x + HW, r + 1.1f, t.z + HW }, brickD);
        bo::span({ t.x - HW, r, t.z - HW }, { t.x - HW + 0.4f, r + 1.1f, t.z + HW }, brickD);
        bo::span({ t.x + HW - 0.4f, r, t.z - HW }, { t.x + HW, r + 1.1f, t.z + HW }, brickD);
        // 옥상 테라스: 나무 바닥, 파라솔 둘, 급수 탱크, 내민 컨테이너 두 단
        bo::span({ t.x - 6, r, t.z - 6 }, { t.x + 1, r + 0.2f, t.z + 1 }, wood);
        for (int u = 0; u < 2; ++u) {
            float ux = t.x - 4.5f + u * 3.5f, uz = t.z - 3.5f;
            bo::column(ux, uz, r, r + 2.6f, 0.15f, steel);
            bo::box({ ux, r + 2.7f, uz }, { 2.6f, 0.2f, 2.6f }, u ? green : brickL);
        }
        bo::span({ t.x + 2, r, t.z + 2 }, { t.x + 6, r + 2.0f, t.z + 6 }, steel);
        bo::span({ t.x + 2.5f, r + 2.0f, t.z + 2.5f }, { t.x + 5.5f, r + 6.0f, t.z + 5.5f }, tankM);
        float sx = t.x < 0 ? 1.0f : -1.0f;  // 가운데 쪽으로 내민다
        bo::span({ t.x + sx * 2, r, t.z - 1.25f }, { t.x + sx * (HW + 6), r + 2.6f, t.z + 1.25f }, contM[ti % 3]);
        bo::span({ t.x + sx * 1, r + 2.6f, t.z + 2 }, { t.x + sx * 3.5f, r + 5.2f, t.z - (t.z < 0 ? -1.0f : 1.0f) * (HW + 5) }, contM[(ti + 1) % 3]);
        bo::light({ t.x, RING + 3.0f, t.z + (t.z < 0 ? 11.0f : -11.0f) }, warmL * 2.0f, 22.0f);
    }
    bo::bridge({ -27, RING, -36 }, { 27, RING, -36 }, 3.5f, steel);
    bo::bridge({ -27, RING, 38 }, { 27, RING, 38 }, 3.5f, steel);
    bo::bridge({ -38, RING, -25 }, { -38, RING, 27 }, 3.5f, steel);
    bo::bridge({ 38, RING, -25 }, { 38, RING, 27 }, 3.5f, steel);
    // 바깥 지그재그 계단 (벽 쪽, 다리와 겹치지 않는 면)
    zigzag(-42, -36 - 11 - 5, 0, RING, 2.5f, steel);
    keep(-46, -53, -30, -46);
    zigzag(34, 38 + 11, 0, RING, 2.5f, steel);
    keep(30, 48, 50, 55);

    // ---- 굴뚝 셋 (가운데 근처 하나는 큰 덩어리) ----
    const glm::vec3 chim[3] = { { 18, 105, -18 }, { 64, 112, -64 }, { -64, 98, 64 } };
    for (const auto& c : chim) {
        bo::column(c.x, c.z, 0, c.y, 4.5f, brickD);
        bo::slab(c.x, c.z, 60, 9, 9, steel, 0.5f);
        bo::slab(c.x, c.z, c.y - 6, 11, 11, steel, 0.5f);
        bo::box({ c.x, c.y + 0.5f, c.z }, { 5.4f, 1.0f, 5.4f }, conc);
        keep(c.x - 6, c.z - 6, c.x + 6, c.z + 6);
        bo::light({ c.x, c.y - 4.0f, c.z }, warmL * 1.5f, 18.0f);
    }
    bo::span({ 21, 0, -27 }, { 31, 9, -12 }, brick);  // 보일러실 (굴뚝 1 발치)
    bo::span({ 20.8f, 6.5f, -27 }, { 31.2f, 7.5f, -12 }, glass, false);

    // ---- 급수탑 (가운데 북서, 40m) ----
    for (float dx : { -3.0f, 3.0f })
        for (float dz : { -3.0f, 3.0f }) bo::column(-16 + dx, 24 + dz, 0, 40, 0.8f, steel);
    bo::slab(-16, 24, 40, 12, 12, steel, 0.5f);
    bo::span({ -20.5f, 40, 19.5f }, { -11.5f, 49, 28.5f }, tankM);
    bo::box({ -16, 49.6f, 24 }, { 6, 1.2f, 6 }, steel);
    keep(-23, 17, -9, 31);

    // ---- 가운데 마당 엄폐물 (|x|,|z| < 27) ----
    // 컨테이너 카페 두 단 + 계단
    bo::span({ -26, 0, -22 }, { -14, 2.6f, -19.5f }, contM[0]);
    bo::span({ -24, 2.6f, -20.5f }, { -12, 5.2f, -18 }, contM[1]);
    bo::span({ -25.8f, 0.6f, -19.4f }, { -14.2f, 2.0f, -19.3f }, warm, false);
    bo::stairs({ -13, 0, -10 }, { 0, 0, -1 }, 10, 0.52f, 0.8f, 1.5f, steel);  // 윗 컨테이너 지붕(5.2m)까지
    bo::light({ -20, 4.0f, -16 }, warmL * 2.0f, 14.0f);
    keep(-27, -23, -11, -9);
    int placed = 0;
    for (int tries = 0; tries < 200 && placed < 26; ++tries) {
        float x = U(-25, 25), z = U(-25, 25);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        if (fabsf(z - VZ) < 2.5f) continue;  // 고가 기둥 줄
        int kind = (int)U(0, 4.99f);
        float hw = 2.5f, hd = 2.5f;
        if (blocked(x - hw, z - hd, x + hw, z + hd)) continue;
        keep(x - hw, z - hd, x + hw, z + hd);
        ++placed;
        if (kind == 0) {  // 벽돌 담
            float len = U(4, 8), h = U(1.2f, 2.2f);
            if (U(0, 1) < 0.5f) bo::box({ x, h * 0.5f, z }, { len, h, 0.6f }, brickD);
            else bo::box({ x, h * 0.5f, z }, { 0.6f, h, len }, brickD);
        } else if (kind == 1) {  // 팔레트 더미
            int n = 1 + (int)U(0, 2.99f);
            for (int i = 0; i < n; ++i) bo::box({ x + U(-0.2f, 0.2f), 0.6f + i * 1.2f, z + U(-0.2f, 0.2f) }, { 1.4f, 1.2f, 1.4f }, wood);
            bo::box({ x + 1.5f, 0.6f, z }, { 1.4f, 1.2f, 1.4f }, wood);
        } else if (kind == 2) {  // 주차 차
            const Material& cm = carM[(int)U(0, 2.99f)];
            bool ax = U(0, 1) < 0.5f;
            bo::box({ x, 0.75f, z }, ax ? glm::vec3(4.4f, 1.1f, 1.9f) : glm::vec3(1.9f, 1.1f, 4.4f), cm);
            bo::box({ x, 1.7f, z }, ax ? glm::vec3(2.4f, 0.8f, 1.7f) : glm::vec3(1.7f, 0.8f, 2.4f), glass);
        } else if (kind == 3) {  // 화분 + 테라스 테이블
            bo::box({ x, 0.45f, z }, { 3.6f, 0.9f, 1.0f }, brickL);
            bo::box({ x, 1.2f, z }, { 3.2f, 0.6f, 0.8f }, green);
            bo::column(x, z + 2.0f, 0, 0.75f, 0.2f, steel);
            bo::box({ x, 0.8f, z + 2.0f }, { 1.0f, 0.1f, 1.0f }, wood);
        } else {  // 철판 엄폐 + 드럼
            bo::box({ x, 1.0f, z }, { 3.0f, 2.0f, 0.3f }, rust);
            bo::column(x + 1.0f, z + 1.0f, 0, 1.2f, 0.8f, tankM);
        }
    }
    for (glm::vec3 p : { glm::vec3(18, 4, 20), glm::vec3(-20, 4, 4), glm::vec3(22, 4, -4), glm::vec3(0, 4, -22) })
        bo::light(p, warmL * 1.6f, 14.0f);

    // ---- 바깥 고리: 벽돌 창고 격자 (20m 칸, 흔들어 골목을 꺾는다) ----
    for (int gx = -4; gx <= 4; ++gx)
        for (int gz = -4; gz <= 4; ++gz) {
            if (std::max(std::abs(gx), std::abs(gz)) < 2) continue;
            float cx = gx * 20.0f + U(-3, 3), cz = gz * 20.0f + U(-3, 3);
            float w = U(9, 15), d = U(9, 15), h = U(6, 17);
            float x0 = std::max(cx - w * 0.5f, -bo::H + 0.3f), x1 = std::min(cx + w * 0.5f, bo::H - 0.3f);
            float z0 = std::max(cz - d * 0.5f, -bo::H + 0.3f), z1 = std::min(cz + d * 0.5f, bo::H - 0.3f);
            if (blocked(x0 - 1.5f, z0 - 1.5f, x1 + 1.5f, z1 + 1.5f)) continue;
            if (z1 > VZ - VW * 0.5f - 1.0f && z0 < VZ + VW * 0.5f + 1.0f) h = std::min(h, 19.0f);  // 고가 밑
            int pick = (int)U(0, 2.99f);
            const Material& wm = pick == 0 ? brick : pick == 1 ? brickD : brickL;
            bo::span({ x0, 0, z0 }, { x1, h, z1 }, wm);
            bo::span({ x0 - 0.1f, 0.6f, z0 - 0.1f }, { x1 + 0.1f, 3.2f, z1 + 0.1f }, U(0, 1) < 0.5f ? warm : glass, false);
            if (h > 10) bo::span({ x0 - 0.1f, h - 4.0f, z0 - 0.1f }, { x1 + 0.1f, h - 2.8f, z1 + 0.1f }, glass, false);
            // 옥상: 낮은 난간 + 설비 / 톱니 지붕
            float roll = U(0, 1);
            if (roll < 0.35f) {
                for (float x = x0 + 1.0f; x < x1 - 1.0f; x += 3.0f)
                    bo::span({ x, h, z0 }, { x + 1.5f, h + 1.6f, z1 }, brickD);
            } else {
                bo::span({ x0, h, z0 }, { x1, h + 0.8f, z0 + 0.3f }, conc);
                bo::span({ x0, h, z1 - 0.3f }, { x1, h + 0.8f, z1 }, conc);
                float px = U(x0 + 2, x1 - 3), pz = U(z0 + 2, z1 - 3);
                if (roll < 0.7f) bo::span({ px, h, pz }, { px + 2.5f, h + 3.0f, pz + 2.5f }, tankM);
                else bo::span({ px, h, pz }, { px + 1.8f, h + 1.2f, pz + 1.2f }, steel);
            }
            if (U(0, 1) < 0.25f) bo::column(x1 - 1.5f, z1 - 1.5f, h, h + U(8, 16), 1.2f, brickD);  // 작은 굴뚝
        }

    // ---- 위: 천장 철골 트러스, 매달린 호이스트, 매달린 철판 ----
    for (float z = -60; z <= 60.1f; z += 30) bo::span({ -bo::H, 148, z - 0.8f }, { bo::H, 150, z + 0.8f }, steel);
    for (float x = -60; x <= 60.1f; x += 40) bo::span({ x - 0.8f, 146, -bo::H }, { x + 0.8f, 148, bo::H }, steel);
    for (int i = 0; i < 14; ++i) {
        float z = -60.0f + 30.0f * (int)U(0, 4.99f), x = U(-78, 78), y = U(95, 128);
        bo::column(x, z, y + 3.0f, 148, 0.3f, steel);
        bo::box({ x, y + 1.5f, z }, { 3, 3, 3 }, i % 2 ? rust : contM[0]);
    }
    const glm::vec3 decks[5] = { { 0, 86, 0 }, { 0, 90, -52 }, { 0, 84, 56 }, { -56, 88, 0 }, { 56, 92, -8 } };
    for (const auto& d : decks) {
        bo::slab(d.x, d.z, d.y, 10, 10, steel, 0.5f);
        for (float s : { -4.5f, 4.5f }) bo::column(d.x + s, d.z, d.y, 146, 0.3f, steel);
    }
    bo::light({ 0, 84, 0 }, warmL * 1.2f, 30.0f);
    bo::light({ -48, 20, VZ }, warmL * 1.5f, 18.0f);
    bo::light({ 0, 20, VZ }, warmL * 1.5f, 18.0f);
    bo::light({ 48, 20, VZ }, warmL * 1.5f, 18.0f);
    bo::light({ 40, VT + 3.0f, VZ }, glm::vec3(0.2f, 1.0f, 0.4f) * 1.5f, 16.0f);
}

REGISTER_ROOM(RoomDef{ 10, "SEONGSU", nullptr, build, nullptr, nullptr, STYLE_REAL });
