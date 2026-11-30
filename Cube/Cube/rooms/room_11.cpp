// 11번 칸: 충칭. 절벽 계단식 산 도시 — 바닥(강가 분지)에서 벽 쪽으로 8·20·32·44m 계단 단지가 둘러싸고,
// 단지 앞 끝에 붙은 건물 지붕이 바로 윗단 길과 같은 높이라 다리로 이어진다(어느 건물의 10층이 다른 곳의 1층).
// 땅(0~20m): 분지 가운데 노점·낮은 담·단상, 단 사이 절벽면을 따라 옆으로 오르는 계단(면마다 1개 × 4면 × 4단).
// 가운데(20~80m): 분지 네 귀퉁이 마천루(12m 마다 발코니) + 탑 사이 다리(20·32·56m), 탑에서 단지로 가는 다리,
//   x 방향 모노레일(윗면 44m)이 서쪽 건물 한가운데를 뚫고 지나간다(리쯔바). 분지 둘레 가는 탑들과 네온 간판.
// 위(80m+): 마천루 꼭대기·안테나, 장강 케이블카 줄(112·120m)과 곤돌라, 천장에 매달린 네온 광고판.
#include "blockout.h"

static std::vector<glm::vec4> s_keep;  // 건물을 놓지 않을 사각형 (x0, z0, x1, z1)
static glm::vec4 rectXZ(glm::vec3 a, glm::vec3 b) {
    return { std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.x, b.x), std::max(a.z, b.z) };
}
static void keepR(glm::vec4 r) { s_keep.push_back(r); }
static bool blockedR(glm::vec4 r) {
    for (const auto& k : s_keep)
        if (r.x < k.z && r.z > k.x && r.y < k.w && r.w > k.y) return true;
    return false;
}
// 면 좌표: s = 0..3 (-z, +x, +z, -x 쪽 면), u = 면을 따라, v = 가운데에서 바깥으로
static glm::vec3 P(int s, float u, float v, float y) {
    switch (s & 3) {
    case 0: return { u, y, -v };
    case 1: return { v, y, u };
    case 2: return { -u, y, v };
    default: return { -v, y, -u };
    }
}
static glm::vec3 DU(int s) {
    switch (s & 3) {
    case 0: return { 1, 0, 0 };
    case 1: return { 0, 0, 1 };
    case 2: return { -1, 0, 0 };
    default: return { 0, 0, -1 };
    }
}
static glm::vec4 rectOf(int s, float u0, float u1, float v0, float v1) { return rectXZ(P(s, u0, v0, 0), P(s, u1, v1, 0)); }
static void sbox(int s, float u0, float u1, float v0, float v1, float y0, float y1, const Material& m, bool solid = true) {
    bo::span(P(s, u0, v0, y0), P(s, u1, v1, y1), m, solid);
}

static void build() {
    bo::shell({ 0.16f, 0.15f, 0.17f }, { 0.12f, 0.13f, 0.15f });
    s_keep.clear();
    std::mt19937 rng(1111u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

    const Material rock = bo::mat({ 0.36f, 0.32f, 0.28f }, TEX_CONCRETE, 8.0f);
    const Material stairM = bo::mat({ 0.50f, 0.48f, 0.44f });
    const Material steel = bo::metal({ 0.20f, 0.21f, 0.24f });
    const Material win = bo::mat({ 0.25f, 0.30f, 0.36f }, TEX_GLASS, 3.0f, 0.7f, 64.0f);
    const Material bodyM[4] = { bo::mat({ 0.55f, 0.52f, 0.48f }), bo::mat({ 0.42f, 0.44f, 0.46f }),
                                bo::mat({ 0.62f, 0.56f, 0.46f }, TEX_TILE, 2.0f), bo::mat({ 0.30f, 0.32f, 0.36f }, TEX_PANEL, 4.0f) };
    const glm::vec3 neonC[6] = { { 1.0f, 0.2f, 0.6f }, { 0.2f, 0.9f, 1.0f }, { 1.0f, 0.85f, 0.2f },
                                 { 1.0f, 0.15f, 0.1f }, { 0.6f, 0.3f, 1.0f }, { 0.2f, 1.0f, 0.5f } };
    Material neon[6];
    for (int i = 0; i < 6; ++i) neon[i] = bo::glow(neonC[i], 3.0f);
    const Material trainM = bo::metal({ 0.80f, 0.82f, 0.86f });
    const Material redM = bo::mat({ 0.70f, 0.12f, 0.10f }, -1);
    int lightsLeft = 11;  // 단지 건물 네온에 쓸 조명 수

    // ---- 계단식 단지 (벽까지 네 고리) ----
    const float A[5] = { 36, 48, 60, 72, bo::H };
    const float TOPS[4] = { 8, 20, 32, 44 };
    const float LOW[4] = { 0, 8, 20, 32 };
    for (int s = 0; s < 4; ++s)
        for (int k = 0; k < 4; ++k) sbox(s, -A[k + 1], A[k + 1], A[k], A[k + 1], 0, TOPS[k], rock);

    // ---- 모노레일 (z = 10, 윗면 44m) + 건물을 뚫는 굴 ----
    const float MZ = 10.0f, MT = 44.0f;
    bo::span({ -72, MT - 1.5f, MZ - 1 }, { 72, MT, MZ + 1 }, steel);
    for (float x : { -58.0f, -14.0f, 14.0f, 50.0f }) {
        float ax = fabsf(x), base = 0.0f;
        for (int k = 0; k < 4; ++k) if (ax >= A[k]) base = TOPS[k];
        bo::column(x, MZ, base, MT - 1.5f, 1.6f, steel);
        bo::span({ x - 1.5f, MT - 3.0f, MZ - 1.5f }, { x + 1.5f, MT - 1.5f, MZ + 1.5f }, steel);
    }
    keepR({ -90, MZ - 5, 90, MZ + 5 });
    {   // 리쯔바: 굴이 난 건물 (x -40..-28, z 5..15, 굴 y 44..50, z 7..13)
        const Material& bm = bodyM[2];
        bo::span({ -40, 0, 5 }, { -28, MT, 15 }, bm);
        bo::span({ -40, 50, 5 }, { -28, 70, 15 }, bm);
        bo::span({ -40, MT, 5 }, { -28, 50, 7 }, bm);
        bo::span({ -40, MT, 13 }, { -28, 50, 15 }, bm);
        for (float y = 12; y < 68; y += 8) bo::span({ -40.1f, y, 4.9f }, { -27.9f, y + 1.2f, 15.1f }, win, false);
        bo::span({ -27.8f, 52, 6 }, { -27.5f, 56, 14 }, neon[0], false);
        bo::span({ -27.8f, 30, 9.5f }, { -27.5f, 42, 10.5f }, neon[1], false);
        bo::slab(-34, 10, 70.6f, 14, 12, steel, 0.6f);
        keepR({ -42, 3, -26, 17 });
        for (int i = 0; i < 3; ++i) {  // 굴로 들어가는 전동차
            float x0 = -46.0f + i * 9.2f;
            bo::span({ x0, MT + 0.1f, MZ - 1.5f }, { x0 + 8.6f, MT + 3.6f, MZ + 1.5f }, trainM);
            bo::span({ x0 + 0.3f, MT + 1.8f, MZ - 1.55f }, { x0 + 8.3f, MT + 2.6f, MZ + 1.55f }, neon[1], false);
        }
        bo::light({ -22, MT + 4.0f, MZ }, neonC[1] * 2.0f, 18.0f);
        bo::light({ -26, 54, 10 }, neonC[0] * 2.0f, 16.0f);
    }

    // ---- 분지 네 귀퉁이 마천루 + 다리 ----
    struct BT { float x, z, h; };
    const BT bts[4] = { { -22, -22, 64 }, { 22, -22, 70 }, { -22, 22, 84 }, { 22, 22, 90 } };
    for (int i = 0; i < 4; ++i) {
        const BT& t = bts[i];
        bo::column(t.x, t.z, 0, t.h, 10, bodyM[(i + 1) % 4]);
        int c = 0;
        for (float y = 20; y < t.h - 4; y += 12, ++c) {
            bo::slab(t.x, t.z, y, 15, 15, steel, 0.6f);
            bo::box({ t.x, y - 2.5f, t.z }, { 10.2f, 0.8f, 10.2f }, neon[(i + c) % 6], false);
        }
        bo::slab(t.x, t.z, t.h + 0.5f, 11, 11, steel, 0.5f);
        bo::column(t.x + 3, t.z + 3, t.h, t.h + 22, 0.5f, steel);
        bo::box({ t.x, t.h - 6.0f, t.z }, { 10.4f, 4.0f, 10.4f }, neon[(i + 3) % 6], false);
        keepR({ t.x - 8, t.z - 8, t.x + 8, t.z + 8 });
        bo::light({ t.x, t.h - 4.0f, t.z + (t.z < 0 ? 8.0f : -8.0f) }, neonC[(i + 3) % 6] * 2.5f, 24.0f);
    }
    // 탑 사이 다리
    bo::bridge({ -14.5f, 20, -22 }, { 14.5f, 20, -22 }, 3.0f, steel);
    bo::bridge({ 22, 56, -14.5f }, { 22, 56, 14.5f }, 3.0f, steel);
    bo::bridge({ -14.5f, 32, 22 }, { 14.5f, 32, 22 }, 3.0f, steel);
    bo::bridge({ -22, 56, -14.5f }, { -22, 56, 14.5f }, 3.0f, steel);
    // 탑 → 단지 다리 (끝은 단지 윗면과 같은 높이)
    bo::bridge({ 29.5f, 32, -22 }, { 60.4f, 32, -22 }, 3.0f, steel);
    keepR({ 29, -25, 62, -19 });
    bo::bridge({ -29.5f, 20, 22 }, { -48.4f, 20, 22 }, 3.0f, steel);
    keepR({ -50, 19, -29, 25 });
    bo::bridge({ -22, 44, -29.5f }, { -22, 44, -72.4f }, 3.0f, steel);
    keepR({ -25, -74, -19, -29 });
    bo::bridge({ 22, 32, 29.5f }, { 22, 32, 60.4f }, 3.0f, steel);
    keepR({ 19, 29, 25, 62 });

    // ---- 절벽면을 따라 옆으로 오르는 계단 (면마다, 단마다) ----
    const float U0[4] = { -20, 5, -40, 20 };
    const glm::vec4 lanes[5] = { { 29, -25, 62, -19 }, { -50, 19, -29, 25 }, { -25, -74, -19, -29 }, { 19, 29, 25, 62 }, { -42, 3, -26, 17 } };
    auto hitsLane = [&](glm::vec4 r) {
        for (const auto& k : lanes)
            if (r.x < k.z && r.z > k.x && r.y < k.w && r.w > k.y) return true;
        return false;
    };
    for (int s = 0; s < 4; ++s)
        for (int i = 0; i < 4; ++i) {
            int n = (int)((TOPS[i] - LOW[i]) / 0.5f + 0.5f);
            float len = n * 0.8f, u0 = U0[i] + s * 4.0f;
            if (s & 1) u0 = -(u0 + len);
            // 다리 밑을 지나면 거울 자리로, 그래도 걸리면 옆으로 민다
            if (hitsLane(rectOf(s, u0 - 1, u0 + len + 1, A[i] - 3.6f, A[i]))) u0 = -(u0 + len);
            for (int t = 0; t < 4 && hitsLane(rectOf(s, u0 - 1, u0 + len + 1, A[i] - 3.6f, A[i])); ++t)
                u0 = std::clamp(u0 + 12.0f, -A[i] + 4.0f, A[i] - 4.0f - len);
            bo::stairs(P(s, u0, A[i] - 1.75f, LOW[i]), DU(s), n, 0.5f, 0.8f, 3.0f, stairM);
            sbox(s, u0, u0 + len, A[i] - 3.4f, A[i] - 3.25f, LOW[i], LOW[i] + 0.3f, neon[(s + i) % 6], false);  // 계단 발광 띠
            keepR(rectOf(s, u0 - 1, u0 + len + 1, A[i] - 3.6f, A[i]));
            keepR(rectOf(s, u0 + len - 5, u0 + len + 5, A[i], A[i] + 9));  // 오른 자리 비움
        }

    // ---- 단지 앞 끝 건물들 ----
    for (int k = 0; k < 4; ++k)
        for (int s = 0; s < 4; ++s) {
            float vmax = k < 3 ? 8.0f : 13.0f;
            float u = -A[k] + 2.0f;
            while (true) {
                float w = U(6, 10);
                if (u + w > A[k] - 2.0f) break;
                float dep = U(5, vmax), v0 = A[k] + 0.5f, v1 = v0 + dep;
                if (!blockedR(rectOf(s, u, u + w, v0, v1))) {
                    bool flush = k < 3 && U(0, 1) < 0.45f;
                    float top = flush ? TOPS[k + 1] : TOPS[k] + U(8, k == 3 ? 40.0f : 34.0f);
                    const Material& bm = bodyM[(int)U(0, 3.99f)];
                    sbox(s, u, u + w, v0, v1, TOPS[k], top, bm);
                    for (float y = TOPS[k] + 3.0f; y < top - 2.0f; y += 7.0f)
                        sbox(s, u - 0.1f, u + w + 0.1f, v0 - 0.1f, v1 + 0.1f, y, y + 1.0f, win, false);
                    int nc = (int)U(0, 5.99f);
                    float su = u + U(1, w - 1), sy = TOPS[k] + U(2, std::max(3.0f, top - TOPS[k] - 8.0f));
                    sbox(s, su - 0.25f, su + 0.25f, v0 - 1.4f, v0, sy, sy + U(4, 8), neon[nc], false);  // 세로 간판
                    if (U(0, 1) < 0.5f) {
                        float hy = TOPS[k] + U(1, std::max(2.0f, top - TOPS[k] - 3.0f));
                        sbox(s, u + 0.5f, u + w - 0.5f, v0 - 0.3f, v0, hy, hy + 1.0f, neon[(nc + 2) % 6], false);
                    }
                    if (flush) {
                        float uc = u + w * 0.5f;
                        if (!blockedR(rectOf(s, uc - 1.25f, uc + 1.25f, v1, A[k + 1] + 0.4f)))
                            sbox(s, uc - 1.25f, uc + 1.25f, v1, A[k + 1] + 0.4f, top - 0.5f, top, steel);
                    } else if (U(0, 1) < 0.4f) {
                        sbox(s, u + 1, u + 3.5f, v0 + 1, v0 + 3.5f, top, top + 2.5f, bm);
                        bo::column(P(s, u + w - 1, v1 - 1, 0).x, P(s, u + w - 1, v1 - 1, 0).z, top, top + U(4, 10), 0.3f, steel);
                    }
                    if (lightsLeft > 0 && U(0, 1) < 0.08f) {
                        bo::light(P(s, su, v0 - 2.5f, sy + 3.0f), neonC[nc] * 2.0f, 16.0f);
                        --lightsLeft;
                    }
                }
                u += w + U(2, 4.5f);
            }
        }

    // ---- 분지 둘레 가는 탑 (가운데 띠 닻) ----
    for (int placed = 0, tries = 0; placed < 12 && tries < 120; ++tries) {
        int s = (int)U(0, 3.99f);
        float u = U(-30, 30), v = U(28, 31);
        glm::vec4 r = rectOf(s, u - 3, u + 3, v - 3, v + 3);
        if (blockedR(r)) continue;
        keepR(r);
        ++placed;
        glm::vec3 c = P(s, u, v, 0);
        float h = U(24, 56);
        bo::column(c.x, c.z, 0, h, 5, bodyM[placed % 4]);
        bo::slab(c.x, c.z, h, 8, 8, steel, 0.5f);
        bo::slab(c.x, c.z, h * 0.5f, 7, 7, steel, 0.4f);
        int nc = placed % 6;
        bo::box(P(s, u, v - 2.6f, h * 0.6f), glm::abs(DU(s)) * 0.6f + glm::vec3(0, h * 0.4f, 0) + glm::abs(glm::vec3(DU(s).z, 0, DU(s).x)) * 0.3f, neon[nc], false);
    }

    // ---- 분지 바닥: 노점·담·단상 (|x|,|z| < 27, 절반 넘게 빈 채로) ----
    keepR({ -15.5f, MZ - 1.5f, -12.5f, MZ + 1.5f });
    keepR({ 12.5f, MZ - 1.5f, 15.5f, MZ + 1.5f });
    int stallLights = 4;
    for (int placed = 0, tries = 0; placed < 22 && tries < 220; ++tries) {
        float x = U(-25, 25), z = U(-25, 25);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        glm::vec4 r{ x - 2.5f, z - 2.5f, x + 2.5f, z + 2.5f };
        if (blockedR(r)) continue;
        keepR(r);
        ++placed;
        int kind = (int)U(0, 4.99f);
        if (kind == 0) {  // 훠궈 노점
            bo::box({ x, 0.55f, z }, { 3.0f, 1.1f, 1.5f }, redM);
            for (float dx : { -1.6f, 1.6f }) bo::column(x + dx, z + 0.6f, 0, 2.6f, 0.15f, steel);
            bo::box({ x, 2.7f, z + 0.3f }, { 4.0f, 0.2f, 2.6f }, steel);
            bo::box({ x, 2.5f, z + 1.55f }, { 4.0f, 0.2f, 0.1f }, neon[(int)U(0, 5.99f)], false);
            if (stallLights-- > 0) bo::light({ x, 2.2f, z + 1.0f }, neonC[3] * 1.8f, 10.0f);
        } else if (kind == 1) {  // 낮은 담
            float len = U(4, 7);
            if (U(0, 1) < 0.5f) bo::box({ x, 0.6f, z }, { len, 1.2f, 0.5f }, stairM);
            else bo::box({ x, 0.6f, z }, { 0.5f, 1.2f, len }, stairM);
        } else if (kind == 2) {  // 스쿠터 줄
            for (int i = 0; i < 3; ++i) bo::box({ x - 1.2f + i * 1.2f, 0.5f, z }, { 0.6f, 1.0f, 1.7f }, bodyM[i % 4]);
        } else if (kind == 3) {  // 단상 + 한 계단
            bo::box({ x, 0.5f, z }, { 4.6f, 1.0f, 4.6f }, rock);
            bo::box({ x, 0.25f, z + 2.8f }, { 2.0f, 0.5f, 1.0f }, rock);
        } else {  // 상자 더미
            bo::box({ x, 0.6f, z }, glm::vec3(1.2f), M_CRATE);
            bo::box({ x + 1.3f, 0.6f, z + 0.2f }, glm::vec3(1.2f), M_CRATE);
            bo::box({ x + 0.6f, 1.8f, z + 0.1f }, glm::vec3(1.2f), M_CRATE);
        }
    }

    // ---- 위: 케이블카, 매달린 네온 광고판, 천장 들보 ----
    for (float dz : { -1.0f, 1.0f }) bo::span({ -bo::H, 111.8f, -52 + dz - 0.15f }, { bo::H, 112.1f, -52 + dz + 0.15f }, steel);
    for (float dx : { -1.0f, 1.0f }) bo::span({ 52 + dx - 0.15f, 119.8f, -bo::H }, { 52 + dx + 0.15f, 120.1f, bo::H }, steel);
    for (float x : { -34.0f, 30.0f }) {
        bo::column(x, -52, 104, 112, 0.3f, steel);
        bo::span({ x - 3, 100, -54 }, { x + 3, 104, -50 }, redM);
        bo::span({ x - 3.05f, 101.5f, -54.05f }, { x + 3.05f, 102.5f, -49.95f }, neon[2], false);
    }
    for (float z : { -20.0f, 40.0f }) {
        bo::column(52, z, 112, 120, 0.3f, steel);
        bo::span({ 50, 108, z - 3 }, { 54, 112, z + 3 }, redM);
    }
    for (int i = 0; i < 10; ++i) {
        float x = U(-68, 68), z = U(-68, 68), y = U(92, 132);
        bool ax = (i & 1) != 0;
        glm::vec3 sz = ax ? glm::vec3(10, 6, 0.6f) : glm::vec3(0.6f, 6, 10);
        bo::box({ x, y, z }, sz, steel);
        bo::box({ x, y, z }, sz + glm::vec3(ax ? -0.6f : 0.1f, -0.6f, ax ? 0.1f : -0.6f), neon[i % 6], false);
        bo::column(x, z, y + 3.0f, bo::TOP, 0.25f, steel);
        if (i < 3) bo::light({ x, y - 5.0f, z }, neonC[i % 6] * 2.0f, 22.0f);
    }
    for (float z = -60; z <= 60.1f; z += 40) bo::span({ -bo::H, 166, z - 0.8f }, { bo::H, 168, z + 0.8f }, steel);
    for (float x = -45; x <= 45.1f; x += 30) bo::span({ x - 0.8f, 164, -bo::H }, { x + 0.8f, 166, bo::H }, steel);
}

REGISTER_ROOM(RoomDef{ 11, "CHONGQING", nullptr, build, nullptr, nullptr, STYLE_NEON });
