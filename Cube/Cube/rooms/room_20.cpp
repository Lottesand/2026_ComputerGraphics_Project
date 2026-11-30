// 20번 칸: 스폰지밥 물 안 맵 — 비키니 시티 (모든 색에 바다색을 조금 섞는다)
// 바닥: 모래 언덕(0.6m 층이라 걸어 오름), 파인애플 집·돌 집·이스터 머리 집(북쪽 동네), 집게리아(남동, 안이 비어 들어감), 보트카 엄폐물.
// 중간: 다시마 숲(바닥~천장 가까이 솟은 녹색 기둥 + 잎), 산호 기둥, 떠 있는 산호초 섬, 해파리(분홍 빛). 계단탑 2개(남서 산호·북동 다시마) → 섬으로 다리.
// 위: 큰 해파리 떼, 유령선 플라잉 더치맨 선체, 수면에 뜬 배 바닥.
#include "blockout.h"

namespace r20 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
static glm::vec3 sea(float r, float g, float b) { return glm::mix(glm::vec3(r, g, b), glm::vec3(0.15f, 0.50f, 0.78f), 0.2f); }
static Material M(float r, float g, float b, int tex = -1, float sc = 6.0f) { return bo::mat(sea(r, g, b), tex, sc, 0.12f, 10.0f); }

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

// 모래 언덕: 0.6m 씩 4층 (걸어서 오른다)
static void dune(float x, float z, float w, const Material& sand) {
    for (int i = 0; i < 4; ++i) {
        float k = 1.0f - i * 0.22f;
        bo::box({ x + i * 0.6f, 0.3f + i * 0.6f, z - i * 0.4f }, { w * k, 0.6f, w * 0.7f * k }, sand);
    }
}

// 다시마: 녹색 줄기 + 12m 마다 잎 (줄 걸 데)
static void kelp(float x, float z, float h, const Material& stalk, const Material& leaf) {
    bo::column(x, z, 0.0f, h, rf(1.4f, 2.6f), stalk);
    int n = (int)(h / 12.0f);
    for (int i = 1; i <= n; ++i) {
        float y = i * 12.0f + rf(-3, 3);
        int d = (int)(rng() % 4);
        glm::vec3 off = d == 0 ? glm::vec3(2.5f, 0, 0) : d == 1 ? glm::vec3(-2.5f, 0, 0) : d == 2 ? glm::vec3(0, 0, 2.5f) : glm::vec3(0, 0, -2.5f);
        glm::vec3 sz = (d < 2) ? glm::vec3(4.0f, 0.5f, 1.6f) : glm::vec3(1.6f, 0.5f, 4.0f);
        bo::box(glm::vec3(x, y, z) + off, sz, leaf);
    }
    bo::box({ x, h + 0.8f, z }, { 2.2f, 1.6f, 2.2f }, leaf);
}

// 산호 더미: 엇갈려 쌓인 상자
static void coral(float x, float z, float y0, int n, const Material* pal, int npal) {
    float y = y0, cx = x, cz = z;
    for (int i = 0; i < n; ++i) {
        float w = rf(2.5f, 6.0f), h = rf(2.0f, 5.0f);
        bo::box({ cx, y + h * 0.5f, cz }, { w, h, w * rf(0.7f, 1.3f) }, pal[rng() % npal]);
        y += h;
        cx += rf(-1.8f, 1.8f);
        cz += rf(-1.8f, 1.8f);
    }
}

// 해파리: 빛나는 갓(단단함) + 늘어진 촉수(통과)
static void jelly(float x, float y, float z, float s, const Material& bell, const Material& tent) {
    bo::box({ x, y, z }, { 4.0f * s, 1.6f * s, 4.0f * s }, bell);
    bo::box({ x, y + 1.3f * s, z }, { 2.6f * s, 1.0f * s, 2.6f * s }, bell);
    for (int i = 0; i < 4; ++i) {
        float ox = (i % 2 ? 1.0f : -1.0f) * 1.2f * s, oz = (i / 2 ? 1.0f : -1.0f) * 1.2f * s, len = rf(4, 9) * s;
        bo::box({ x + ox, y - 0.8f * s - len * 0.5f, z + oz }, { 0.25f, len, 0.25f }, tent, false);
    }
}

// 산호초 섬: 판판한 바위 + 위에 산호 몇 무더기 + 아래로 늘어진 바위
static void reefIsland(float x, float z, float top, float w, const Material& rock, const Material* pal, int npal) {
    bo::slab(x, z, top, w, w * rf(0.8f, 1.1f), rock, 1.5f);
    bo::box({ x + rf(-1, 1), top - 3.5f, z + rf(-1, 1) }, { w * 0.6f, 2.5f, w * 0.6f }, rock);
    bo::box({ x + rf(-1, 1), top - 6.0f, z + rf(-1, 1) }, { w * 0.3f, 2.5f, w * 0.3f }, rock);
    for (int i = 0; i < 3; ++i) coral(x + rf(-w * 0.35f, w * 0.35f), z + rf(-w * 0.35f, w * 0.35f), top, (int)rf(2, 4), pal, npal);
}

static void boatCar(float x, float z, bool alongX, const Material& body, const Material& cabin, const Material& fin) {
    glm::vec3 L = alongX ? glm::vec3(4.6f, 0, 2.0f) : glm::vec3(2.0f, 0, 4.6f);
    bo::box({ x, 0.7f, z }, L + glm::vec3(0, 1.2f, 0), body);
    bo::box({ x, 1.7f, z }, L * 0.55f + glm::vec3(0, 0.8f, 0), cabin);
    glm::vec3 back = alongX ? glm::vec3(-2.2f, 0, 0) : glm::vec3(0, 0, -2.2f);
    bo::box(glm::vec3(x, 1.6f, z) + back, { 0.6f, 1.2f, 0.6f }, fin);
}

static void build() {
    rng.seed(20020u);
    bo::shell(sea(0.18f, 0.48f, 0.70f), sea(0.92f, 0.84f, 0.62f));

    Material sand = M(0.93f, 0.85f, 0.60f, TEX_CONCRETE, 10.0f);
    Material sandD = M(0.80f, 0.70f, 0.48f, TEX_CONCRETE, 10.0f);
    Material rock = M(0.55f, 0.50f, 0.48f, TEX_CONCRETE, 6.0f);
    Material stalk = M(0.30f, 0.62f, 0.25f);
    Material leaf = M(0.45f, 0.75f, 0.30f);
    Material orange = M(1.0f, 0.62f, 0.12f, TEX_TILE, 3.0f);
    Material orangeD = M(0.90f, 0.48f, 0.08f, TEX_TILE, 3.0f);
    Material green = M(0.25f, 0.70f, 0.25f);
    Material navy = M(0.15f, 0.25f, 0.55f);
    Material window = bo::glow(sea(0.6f, 0.9f, 1.0f), 1.5f);
    Material patrick = M(0.55f, 0.38f, 0.28f, TEX_CONCRETE, 4.0f);
    Material moai = M(0.42f, 0.55f, 0.68f, TEX_CONCRETE, 5.0f);
    Material moaiD = M(0.30f, 0.40f, 0.52f, TEX_CONCRETE, 5.0f);
    Material planks = M(0.62f, 0.42f, 0.24f, TEX_PANEL, 3.0f);
    Material planksD = M(0.42f, 0.28f, 0.16f, TEX_PANEL, 3.0f);
    Material red = M(0.90f, 0.18f, 0.15f);
    Material porthole = bo::glow(sea(0.9f, 0.85f, 0.5f), 1.8f);
    Material jellyBell = bo::glow(sea(1.0f, 0.45f, 0.75f), 2.2f);
    Material jellyTent = bo::glow(sea(1.0f, 0.65f, 0.85f), 1.2f);
    Material ghost = bo::glow(sea(0.45f, 0.95f, 0.55f), 0.8f);
    Material hull = M(0.22f, 0.30f, 0.26f, TEX_PANEL, 4.0f);
    Material boatW = M(0.95f, 0.95f, 0.92f);
    Material boatB = M(0.30f, 0.55f, 0.95f);
    Material pal[5] = { M(1.0f, 0.45f, 0.60f), M(1.0f, 0.60f, 0.30f), M(0.70f, 0.40f, 0.90f), M(1.0f, 0.85f, 0.35f), M(0.40f, 0.85f, 0.80f) };

    // ---------- 바닥 0~20m ----------
    // 모래 언덕: 가장자리는 빽빽, 싸움터 안은 몇 개만
    for (int i = 0; i < 46; ++i) {
        float x = rf(-82, 82), z = rf(-82, 82);
        bool inner = fabsf(x) < 27 && fabsf(z) < 27;
        if (inner && (i % 4 != 0 || (fabsf(x) < 12 && fabsf(z) < 12))) continue;
        dune(x, z, inner ? rf(6, 9) : rf(10, 22), i % 2 ? sand : sandD);
    }
    // 바위와 조개
    for (int i = 0; i < 24; ++i) {
        float x = rf(-84, 84), z = rf(-84, 84);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        float s = rf(1.0f, 3.5f);
        bo::box({ x, s * 0.5f, z }, { s * 1.4f, s, s }, rock);
    }
    // 보트카 엄폐물 (싸움터 안)
    for (int i = 0; i < 8; ++i) {
        float x = rf(-24, 24), z = rf(-24, 24);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        boatCar(x, z, i % 2 == 0, i % 3 ? boatW : boatB, window, red);
    }

    // 파인애플 집 (-52, 45): 타원체 층 + 잎
    {
        float cx = -52, cz = 45, R = 9.0f;
        for (int i = 0; i < 13; ++i) {
            float yc = i * 2.0f + 1.0f, t = (yc - 10.0f) / 16.0f, r = std::max(2.5f, R * sqrtf(std::max(0.0f, 1.0f - t * t)));
            bo::box({ cx, yc, cz }, { r * 2, 2.0f, r * 2 }, i % 2 ? orange : orangeD);
        }
        for (int d = 0; d < 8; ++d) {
            float a = d * PI / 4.0f, ca = cosf(a), sa = sinf(a);
            for (int k = 0; k < 3; ++k)
                bo::box({ cx + ca * (1.0f + k * 1.8f), 27.0f + k * 2.5f, cz + sa * (1.0f + k * 1.8f) }, { 1.6f, 3.0f, 1.6f }, green);
        }
        bo::column(cx, cz, 26.0f, 36.0f, 2.0f, green);
        bo::box({ cx + 7.6f, 2.6f, cz - 3.0f }, { 1.0f, 5.0f, 3.0f }, navy);      // 문 (+x 쪽)
        bo::box({ cx + 9.0f, 12.0f, cz }, { 1.0f, 2.4f, 2.4f }, window);
        bo::box({ cx, 16.0f, cz - 8.4f }, { 2.4f, 2.4f, 1.0f }, window);
        bo::light({ cx + 12, 6, cz - 3 }, sea(1.2f, 0.9f, 0.5f), 22.0f);
    }
    // 돌 집 (-18, 64): 낮은 반구 + 안테나
    {
        float cx = -18, cz = 64, R = 10.0f;
        for (int i = 0; i < 8; ++i) {
            float t = (i + 0.5f) / 8.0f, r = R * sqrtf(1.0f - t * t);
            bo::box({ cx, i + 0.5f, cz }, { r * 2, 1.0f, r * 1.8f }, patrick);
        }
        bo::column(cx + 1, cz, 8.0f, 16.0f, 0.3f, rock);
        bo::box({ cx + 1, 16.2f, cz }, { 2.4f, 0.4f, 0.4f }, rock);
    }
    // 이스터 머리 집 (14, 60): 몸통 + 이마 + 긴 코(-z 쪽) + 귀 + 눈 창
    {
        float cx = 14, cz = 60;
        bo::box({ cx, 11.0f, cz }, { 9, 22, 8 }, moai);
        bo::box({ cx, 20.0f, cz - 0.5f }, { 10, 3, 9 }, moaiD);
        bo::box({ cx, 12.0f, cz - 6.0f }, { 2.6f, 9, 4 }, moai);
        bo::box({ cx, 8.2f, cz - 7.5f }, { 3.2f, 1.6f, 2.0f }, moai);
        for (int s = -1; s <= 1; s += 2) {
            bo::box({ cx + s * 5.2f, 12.0f, cz }, { 1.4f, 7, 2.4f }, moaiD);
            bo::box({ cx + s * 2.4f, 16.0f, cz - 4.1f }, { 2.0f, 2.4f, 0.4f }, window);
        }
        bo::box({ cx, 2.5f, cz - 4.1f }, { 3, 5, 0.4f }, planksD);
        bo::box({ cx, 6.0f, cz - 4.2f }, { 4, 0.8f, 0.6f }, moaiD);
    }
    // 집게리아 (48, -40): 바닷가재 통발 건물, 안이 비고 -x 쪽 문
    {
        float cx = 48, cz = -40, W = 30, D = 22, Hh = 9;
        bo::box({ cx, 0.15f, cz }, { W, 0.3f, D }, planksD);
        bo::box({ cx + W / 2, Hh / 2, cz }, { 0.8f, Hh, D }, planks);
        for (int s = -1; s <= 1; s += 2) {
            bo::box({ cx, Hh / 2, cz + s * D / 2 }, { W, Hh, 0.8f }, planks);
            bo::box({ cx - W / 2, Hh / 2, cz + s * 6.5f }, { 0.8f, Hh, 9.0f }, planks);
            for (float x = -W / 2 + 4; x < W / 2 - 2; x += 5.0f)
                bo::box({ cx + x, 5.0f, cz + s * (D / 2 + 0.45f) }, { 2.0f, 2.0f, 0.2f }, porthole, false);
        }
        bo::box({ cx - W / 2, Hh - 1.2f, cz }, { 0.8f, 2.4f, 4.0f }, planks);   // 문 위
        // 통발 살: 바깥 둘레 세로 살 + 가로 띠
        for (float x = -W / 2; x <= W / 2 + 0.1f; x += 3.0f)
            for (int s = -1; s <= 1; s += 2) bo::box({ cx + x, Hh / 2 + 1, cz + s * (D / 2 + 0.6f) }, { 0.4f, Hh + 2, 0.4f }, planksD);
        for (float z = -D / 2 + 3; z < D / 2; z += 3.0f) bo::box({ cx + W / 2 + 0.6f, Hh / 2 + 1, cz + z }, { 0.4f, Hh + 2, 0.4f }, planksD);
        for (float y : { 2.0f, 7.0f }) {   // 가로 띠 (문 쪽 -x 면은 비움)
            for (int s = -1; s <= 1; s += 2) bo::box({ cx, y, cz + s * (D / 2 + 0.6f) }, { W + 1.6f, 0.4f, 0.4f }, planksD);
            bo::box({ cx + W / 2 + 0.6f, y, cz }, { 0.4f, 0.4f, D + 1.6f }, planksD);
        }
        bo::slab(cx, cz, Hh + 1.0f, W + 2, D + 2, planksD, 1.0f);
        bo::slab(cx, cz, Hh + 3.0f, W - 4, D - 4, planks, 2.0f);
        bo::slab(cx, cz, Hh + 5.0f, W - 12, D - 10, planksD, 2.0f);
        bo::column(cx + 8, cz, Hh + 5.0f, Hh + 12.0f, 1.5f, planksD);     // 굴뚝
        // 안: 탁자(통) · 계산대 · 주방
        for (int i = 0; i < 6; ++i) bo::box({ cx - 8 + (i % 3) * 6.0f, 1.0f, cz + (i / 3 ? 5.0f : -5.0f) }, { 2.0f, 2.0f, 2.0f }, planksD);
        bo::box({ cx + 6, 1.2f, cz }, { 2.0f, 2.4f, 8.0f }, red);
        bo::box({ cx + 12, 2.5f, cz }, { 4.0f, 5.0f, 16.0f }, planks);
        bo::light({ cx, 6, cz }, sea(1.2f, 0.95f, 0.6f), 22.0f);
        // 간판 기둥 + 빨간 간판
        bo::column(cx - 22, cz - 14, 0.0f, 20.0f, 0.8f, planksD);
        bo::box({ cx - 22, 21.5f, cz - 14 }, { 12, 5, 0.8f }, red);
        bo::box({ cx - 22, 21.5f, cz - 13.5f }, { 10, 3, 0.2f }, porthole, false);
        bo::light({ cx - 22, 21, cz - 11 }, sea(1.2f, 0.5f, 0.4f), 18.0f);
    }

    // ---------- 다시마 숲 (바닥 → 중간·위) ----------
    struct Grove { float x, z, r; int n; };
    const Grove groves[] = { { -70, -62, 12, 7 }, { 68, 66, 12, 7 }, { -68, 20, 9, 6 }, { -25, -70, 9, 6 }, { 70, -20, 7, 5 },
                             { -40, -18, 6, 4 }, { 40, 12, 6, 4 }, { 70, 30, 6, 3 }, { -70, 70, 8, 4 } };
    for (const Grove& g : groves)
        for (int i = 0; i < g.n; ++i) kelp(g.x + rf(-g.r, g.r), g.z + rf(-g.r, g.r), rf(40, 135), stalk, leaf);

    // 산호 기둥 (바닥 → 20~55m)
    for (int i = 0; i < 12; ++i) {
        float x = rf(-78, 78), z = rf(-78, 78);
        if (fabsf(x) < 30 && fabsf(z) < 30) continue;
        coral(x, z, 0.0f, (int)rf(5, 12), pal, 5);
    }

    // ---------- 중간 20~80m ----------
    // 계단탑 S1 (산호, -30, -40): 0 → 36. 30m 참 (+x, x -22) → 섬 (5, -40), 36m 참 (-x, x -38) → 섬 (-56, -40)
    stairTower(-30, -40, 0.0f, 6, pal[0], rock);
    reefIsland(-56, -40, 36.0f, 16.0f, rock, pal, 5);
    bo::bridge({ -37.5f, 36, -40 }, { -49, 36, -40 }, 3.0f, planks, 1.1f, &stalk);
    reefIsland(6, -40, 30.0f, 14.0f, rock, pal, 5);
    bo::bridge({ -22.5f, 30, -40 }, { 0, 30, -40 }, 3.0f, planks, 1.1f, &stalk);
    // 계단탑 S2 (다시마, 35, 34): 0 → 42. 36m 참 (-x, x 27) → 섬 (14, 34), 42m 참 (+x, x 43) → 섬 (60, 34)
    stairTower(35, 34, 0.0f, 7, stalk, leaf);
    reefIsland(14, 34, 36.0f, 12.0f, rock, pal, 5);
    bo::bridge({ 27.5f, 36, 34 }, { 19, 36, 34 }, 3.0f, planks, 1.1f, &stalk);
    reefIsland(60, 34, 42.0f, 14.0f, rock, pal, 5);
    bo::bridge({ 42.5f, 42, 34 }, { 54, 42, 34 }, 3.0f, planks, 1.1f, &stalk);
    // 섬끼리 다리 (같은 높이)
    reefIsland(60, -2, 42.0f, 12.0f, rock, pal, 5);
    bo::bridge({ 60, 42, 30 }, { 60, 42, 1 }, 2.5f, planks, 1.1f, &stalk);
    reefIsland(-56, 0, 36.0f, 12.0f, rock, pal, 5);
    bo::bridge({ -56, 36, -35 }, { -56, 36, -3 }, 2.5f, planks, 1.1f, &stalk);
    // 그 밖의 떠 있는 섬 (x, 윗면 높이, z, 폭)
    const glm::vec4 isl[] = { { -20, 52, 10, 14 }, { -35, 22, 44, 12 }, { 20, -62, 48, 14 }, { 42, -10, 60, 12 },
                              { -5, 8, 66, 16 }, { -62, 52, 58, 12 }, { 30, 62, 54, 14 }, { -40, -62, 64, 12 }, { 62, -60, 30, 12 } };
    for (const glm::vec4& v : isl) reefIsland(v.x, v.z, v.y, v.w, rock, pal, 5);
    // 해파리 떼 (중간 띠 격자에 흩어서)
    for (float gx = -60; gx <= 60; gx += 40)
        for (float gz = -60; gz <= 60; gz += 40)
            for (int k = 0; k < 2; ++k) jelly(gx + rf(-12, 12), rf(24, 78), gz + rf(-12, 12), rf(0.8f, 1.4f), jellyBell, jellyTent);

    // ---------- 위 80m+ ----------
    for (int i = 0; i < 12; ++i) {
        float x = rf(-70, 70), z = rf(-70, 70);
        jelly(x, rf(88, 150), z, rf(2.0f, 3.5f), jellyBell, jellyTent);
    }
    // 유령선 플라잉 더치맨 (y 115, x 방향)
    {
        float cy = 115, cz = 40;
        bo::box({ 0, cy - 4.0f, cz }, { 34, 3, 5 }, hull);
        bo::box({ 0, cy - 1.0f, cz }, { 44, 4, 10 }, hull);
        bo::box({ 0, cy + 1.5f, cz }, { 48, 1, 12 }, planksD);
        bo::box({ -20, cy + 4.0f, cz }, { 8, 4, 12 }, hull);     // 고물 선실
        for (float mx : { -8.0f, 10.0f }) {
            bo::column(mx, cz, cy + 2.0f, cy + 28.0f, 1.0f, planksD);
            bo::box({ mx, cy + 16.0f, cz }, { 0.4f, 12, 14 }, ghost, false);
            bo::box({ mx, cy + 23.0f, cz }, { 1.0f, 0.6f, 16 }, planksD);
        }
        bo::light({ 0, cy + 8, cz }, sea(0.5f, 1.2f, 0.6f), 35.0f);
    }
    // 수면에 뜬 배 바닥 (천장 근처 줄 걸 데)
    for (const glm::vec3& p : { glm::vec3(-50, 168, -30), glm::vec3(40, 168, 55), glm::vec3(55, 168, -50), glm::vec3(-45, 168, 50) }) {
        bo::box(p, { 14, 3, 6 }, boatW);
        bo::box(p + glm::vec3(0, -2.0f, 0), { 10, 1.5f, 3 }, boatB);
    }

    // ---------- 빛 ----------
    for (const glm::vec3& p : { glm::vec3(-40, 50, -40), glm::vec3(40, 55, 40), glm::vec3(0, 70, 0), glm::vec3(-50, 60, 40),
                                glm::vec3(50, 45, -45), glm::vec3(-30, 120, -30), glm::vec3(35, 130, -20), glm::vec3(-20, 140, 45),
                                glm::vec3(0, 30, -40), glm::vec3(-56, 40, -40), glm::vec3(60, 46, 34) })
        bo::light(p, sea(1.1f, 0.55f, 0.9f), 34.0f);
    bo::light({ -60, 8, -60 }, sea(0.6f, 1.0f, 0.6f), 30.0f);
    bo::light({ 60, 8, 60 }, sea(0.6f, 1.0f, 0.6f), 30.0f);
    bo::light({ 0, 12, 60 }, sea(0.9f, 0.95f, 1.0f), 30.0f);
    bo::light({ 0, 160, 0 }, sea(0.8f, 0.95f, 1.1f), 70.0f);   // 수면 햇빛
}

}  // namespace r20

REGISTER_ROOM(RoomDef{ 20, "BIKINI", nullptr, r20::build, nullptr, nullptr, STYLE_TOON });
