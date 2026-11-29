// 16번 칸: 마리오 64 성 느낌 (상자만 쓴 블록아웃, 배치는 독자 설계)
// 가운데 큰 홀(벽 ±34~38m, 높이 56m, 지붕 가운데 구멍) 을 둘러 해자·풀밭, 네 귀퉁이 빨간 지붕 탑, 지붕 위 본탑과 작은 탑.
// 바닥(0~20m): 홀 안 바둑판 바닥·별 받침대·? 블록 엄폐물·큰 계단 아래 벽, 홀 밖은 해자(물 위로 걸을 수 있음)와 다리 넷, 풀밭의 나무·언덕·토관.
// 가운데(20~80m): 홀 안 둘레 회랑 둘(윗면 20, 40), 공중에 뜬 그림 액자 포털 8개(앞 발판 + 회랑으로 가는 디딤돌), ? 블록 줄,
//                지붕 구멍 안 나선 디딤돌 (40 → 60 지붕), 지붕 테라스 위 본탑·작은 탑, 귀퉁이 탑.
// 위(80m~): 무지개 다리 (z=-60, 양 끝 구름), 지붕에서 벽돌·? 블록 디딤돌로 오르는 길 둘, 떠 있는 구름들.
// 오르는 길: 큰 계단 (0 → 10 → 20 회랑), 벽돌·? 블록 디딤돌 (바닥 → 떠 있는 ? 발판 → 앞 회랑 20).
#include "blockout.h"

// 디딤돌: 윗면 a → 윗면 b, 칸마다 0.55m 이하로 오르고 가로 3m 이하. 재질 둘을 번갈아
static void hop(glm::vec3 a, glm::vec3 b, float size, const Material& m1, const Material& m2) {
    glm::vec3 d = b - a;
    float horiz = sqrtf(d.x * d.x + d.z * d.z);
    int n = std::max(2, (int)std::ceil(std::max(fabsf(d.y) / 0.55f, horiz / 3.0f)));
    for (int i = 1; i < n; ++i) {
        glm::vec3 p = a + d * ((float)i / n);
        bo::slab(p.x, p.z, p.y, size, size, (i % 2) ? m1 : m2, 0.6f);
    }
}

// 빨간 계단식 뾰족 지붕: 아래 폭 w, 밑 높이 y
static void spire(float x, float z, float y, float w, const Material& roof) {
    const float ws[] = { 1.15f, 0.85f, 0.6f, 0.35f, 0.12f };
    for (int k = 0; k < 5; ++k) {
        float s = w * ws[k];
        bo::box({ x, y + k * 3.5f + 1.75f, z }, { s, 3.5f, s }, roof);
    }
}

static void build() {
    std::mt19937 rng(16161u);
    auto U = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    bo::shell({ 0.50f, 0.75f, 1.0f }, { 0.38f, 0.72f, 0.30f });

    const Material cream = bo::mat({ 0.96f, 0.90f, 0.76f }, TEX_CONCRETE, 6.0f);
    const Material roofRed = bo::mat({ 0.86f, 0.16f, 0.12f }, TEX_TILE, 3.0f, 0.25f, 24.0f);
    const Material grass = bo::mat({ 0.36f, 0.74f, 0.28f }, TEX_CONCRETE, 10.0f);
    const Material brick = bo::mat({ 0.78f, 0.42f, 0.18f }, TEX_TILE, 2.0f);
    const Material qblock = bo::mat({ 1.0f, 0.78f, 0.12f }, TEX_PANEL, 2.0f, 0.4f, 32.0f);
    const Material water = bo::mat({ 0.25f, 0.55f, 0.95f }, TEX_GLASS, 6.0f, 0.8f, 64.0f);
    const Material carpet = bo::mat({ 0.80f, 0.10f, 0.15f }, -1);
    const Material tileDark = bo::mat({ 0.45f, 0.38f, 0.60f }, TEX_TILE, 4.0f);
    const Material gold = bo::metal({ 1.0f, 0.78f, 0.25f });
    const Material wood = bo::mat({ 0.55f, 0.33f, 0.16f }, TEX_CRATE, 3.0f);
    const Material pipe = bo::mat({ 0.15f, 0.70f, 0.20f }, -1, 6.0f, 0.5f, 48.0f);
    const Material trunk = bo::mat({ 0.45f, 0.28f, 0.14f }, -1);
    const Material leaf = bo::mat({ 0.18f, 0.55f, 0.18f }, -1);
    const Material cloud = bo::mat({ 1.0f, 1.0f, 1.0f }, -1, 6.0f, 0.1f, 8.0f);
    const Material starGlow = bo::glow({ 1.0f, 0.85f, 0.2f }, 3.0f);
    const Material pinkGlow = bo::glow({ 1.0f, 0.55f, 0.75f }, 2.5f);

    // ---------------- 홀 ----------------
    const float HO = 38, HI = 34, HH = 56;
    for (int s = -1; s <= 1; s += 2) {
        float f = (float)s;
        bo::span({ f * HI, 0, -HO }, { f * HO, HH, -6 }, cream);
        bo::span({ f * HI, 0, 6 }, { f * HO, HH, HO }, cream);
        bo::span({ f * HI, 18, -6 }, { f * HO, HH, 6 }, cream);
        bo::span({ -HI, 0, f * HI }, { -6, HH, f * HO }, cream);
        bo::span({ 6, 0, f * HI }, { HI, HH, f * HO }, cream);
        bo::span({ -6, 18, f * HI }, { 6, HH, f * HO }, cream);
        // 문 위 스테인드글라스
        bo::box({ f * (HO + 0.1f), 31, 0 }, { 0.2f, 9, 6 }, pinkGlow, false);
        bo::box({ 0, 31, f * (HO + 0.1f) }, { 6, 9, 0.2f }, pinkGlow, false);
    }
    // 지붕 (가운데 28m 구멍)
    bo::span({ -HO, HH, -HO }, { HO, HH + 4, -14 }, cream);
    bo::span({ -HO, HH, 14 }, { HO, HH + 4, HO }, cream);
    bo::span({ -HO, HH, -14 }, { -14, HH + 4, 14 }, cream);
    bo::span({ 14, HH, -14 }, { HO, HH + 4, 14 }, cream);
    const float RT = HH + 4;  // 지붕 윗면 60
    bo::box({ 0, RT + 0.15f, -14.2f }, { 28.8f, 0.3f, 0.4f }, gold);
    bo::box({ 0, RT + 0.15f, 14.2f }, { 28.8f, 0.3f, 0.4f }, gold);
    bo::box({ -14.2f, RT + 0.15f, 0 }, { 0.4f, 0.3f, 28.8f }, gold);
    bo::box({ 14.2f, RT + 0.15f, 0 }, { 0.4f, 0.3f, 28.8f }, gold);
    // 성가퀴 (가운데 문 쪽은 비움: 지붕 디딤돌 출발점)
    for (float t = -28; t <= 28.1f; t += 4) {
        if (fabsf(t) < 3) continue;
        bo::box({ t, RT + 0.75f, -HO + 1 }, { 2, 1.5f, 2 }, cream);
        bo::box({ t, RT + 0.75f, HO - 1 }, { 2, 1.5f, 2 }, cream);
        bo::box({ -HO + 1, RT + 0.75f, t }, { 2, 1.5f, 2 }, cream);
        bo::box({ HO - 1, RT + 0.75f, t }, { 2, 1.5f, 2 }, cream);
    }

    // 회랑 (윗면 20, 40): 안쪽 가장자리 30
    for (float y : { 20.0f, 40.0f }) {
        bo::span({ -HI, y - 1, 30 }, { HI, y, HI }, cream);
        bo::span({ -HI, y - 1, -HI }, { HI, y, -30 }, cream);
        bo::span({ -HI, y - 1, -30 }, { -30, y, 30 }, cream);
        bo::span({ 30, y - 1, -30 }, { HI, y, 30 }, cream);
        bo::box({ 0, y - 1.3f, 30.2f }, { 60, 0.4f, 0.4f }, gold);
        bo::box({ 0, y - 1.3f, -30.2f }, { 60, 0.4f, 0.4f }, gold);
    }

    // 큰 계단: 가운데 한 줄 (0 → 10) + 양옆 갈래 (10 → 20)
    bo::stairs({ 0, 0, 10 }, { 0, 0, 1 }, 20, 0.5f, 0.85f, 12, carpet);
    bo::span({ -8, 0, 27 }, { 8, 10, 30 }, cream);
    bo::stairs({ 8, 10, 28.5f }, { 1, 0, 0 }, 20, 0.5f, 0.85f, 3, carpet);
    bo::stairs({ -8, 10, 28.5f }, { -1, 0, 0 }, 20, 0.5f, 0.85f, 3, carpet);
    bo::span({ 25, 19, 26 }, { 30, 20, 34 }, cream);
    bo::span({ -30, 19, 26 }, { -25, 20, 34 }, cream);
    for (int s = -1; s <= 1; s += 2) bo::column(s * 7.0f, 10.5f, 0, 3.5f, 1.2f, gold);  // 난간 기둥

    // 바닥: 바둑판(밟히지 않는 무늬), 붉은 융단
    for (int i = -5; i < 5; ++i)
        for (int j = -5; j < 5; ++j)
            if ((i + j) & 1) bo::box({ i * 6.0f + 3, 0.01f, j * 6.0f + 3 }, { 6, 0.02f, 6 }, tileDark, false);
    bo::box({ 0, 0.03f, -22 }, { 6, 0.02f, 24 }, carpet, false);

    // 별 받침대 (엄폐)
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float x = sx * 16.0f, z = sz * 16.0f;
            bo::span({ x - 2, 0, z - 2 }, { x + 2, 3, z + 2 }, cream);
            bo::box({ x, 4.2f, z }, glm::vec3(1.4f), starGlow, false);
            bo::light({ x, 5, z }, glm::vec3(1.0f, 0.85f, 0.3f) * 1.6f, 12.0f);
        }
    // 바닥 ? 블록·벽돌 무더기와 낮은 화단
    for (int i = 0; i < 14; ++i) {
        float x = U(-30, 30), z = U(-30, 24);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        if (fabsf(x) < 9 && z > 8) continue;           // 계단
        if (fabsf(x + 24) < 3 && z > -32) continue;    // 디딤돌 길
        bool q = U(0, 1) < 0.5f;
        bo::box({ x, 1, z }, glm::vec3(2), q ? qblock : brick);
        if (U(0, 1) < 0.4f) bo::box({ x + U(-0.5f, 0.5f), 3, z + U(-0.5f, 0.5f) }, glm::vec3(2), q ? brick : qblock);
    }
    for (int i = 0; i < 6; ++i) {
        float x = U(-26, 26), z = U(-28, 4);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        if (fabsf(x + 24) < 3) continue;
        bool ax = U(0, 1) < 0.5f;
        bo::box({ x, 0.6f, z }, ax ? glm::vec3(6, 1.2f, 1.2f) : glm::vec3(1.2f, 1.2f, 6), wood);
        bo::box({ x, 1.3f, z }, ax ? glm::vec3(5.6f, 0.3f, 0.9f) : glm::vec3(0.9f, 0.3f, 5.6f), leaf);
    }

    // 오르는 길 2: 바닥 → 떠 있는 ? 발판 (윗면 9) → 앞 회랑 (윗면 20)
    for (int k = 0; k < 4; ++k)
        bo::slab(-24 + ((k & 1) ? 1.5f : -1.5f), (k & 2) ? 1.5f : -1.5f, 9, 3, 3, (k == 0 || k == 3) ? qblock : brick, 3.0f);
    hop({ -24, 0, 24 }, { -24, 9, 3 }, 2.5f, brick, qblock);
    hop({ -24, 9, -3 }, { -24, 20, -30 }, 2.5f, qblock, brick);

    // 지붕 구멍 안 나선 디딤돌: 40 회랑 → 다리 → 반지름 11 로 1.5 바퀴 → 지붕 60
    bo::bridge({ -30, 40, 0 }, { -11, 40, 0 }, 3, gold, 0.0f);
    for (int i = 1; i <= 36; ++i) {
        float a = PI + i * (2.0f * PI / 24.0f), y = 40.0f + 20.0f * i / 36.0f;
        bo::slab(cosf(a) * 11.0f, sinf(a) * 11.0f, y, 2.5f, 2.5f, (i % 2) ? qblock : brick, 0.6f);
    }

    // 공중 ? 블록 줄
    for (int i = 0; i < 6; ++i) {
        float x = -11.0f + i * 4.4f;
        bo::box({ x, 29, -12 }, glm::vec3(2), (i % 2) ? qblock : brick);
        bo::box({ x, 33, 12 }, glm::vec3(2), (i % 2) ? brick : qblock);
    }

    // 그림 액자 포털: 액자 가운데 (fx, fz), 밑 높이 yb, 앞 방향 (nx, nz). 앞 발판 + 회랑으로 가는 디딤돌
    struct Paint { float fx, fz, yb, nx, nz; glm::vec3 col, from, to; };
    const Paint paints[] = {
        { -14, -24, 28, 0, 1, { 0.3f, 0.9f, 0.4f }, { -18, 28, -21.5f }, { -30, 20, -21.5f } },
        { 14, -24, 34, 0, 1, { 1.0f, 0.5f, 0.2f }, { 18, 34, -21.5f }, { 30, 40, -21.5f } },
        { -10, 22, 32, 0, -1, { 0.3f, 0.6f, 1.0f }, { -14, 32, 19.5f }, { -30, 40, 19.5f } },
        { 10, 22, 44, 0, -1, { 0.9f, 0.9f, 1.0f }, { 14, 44, 19.5f }, { 30, 40, 19.5f } },
        { -24, -10, 30, 1, 0, { 1.0f, 0.3f, 0.3f }, { -21.5f, 30, -6 }, { -30, 40, 6 } },
        { -24, 12, 46, 1, 0, { 0.7f, 0.4f, 1.0f }, { -21.5f, 46, 16 }, { -30, 40, 26 } },
        { 24, -12, 42, -1, 0, { 0.4f, 1.0f, 1.0f }, { 21.5f, 42, -16 }, { 30, 40, -28 } },
        { 24, 10, 26, -1, 0, { 1.0f, 0.9f, 0.3f }, { 21.5f, 26, 14 }, { 30, 20, 22 } },
    };
    for (const Paint& p : paints) {
        bool faceZ = p.nz != 0;  // 앞이 z 방향이면 액자는 x-y 평면
        glm::vec3 wide = faceZ ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
        glm::vec3 thin = faceZ ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
        glm::vec3 c(p.fx, p.yb, p.fz);
        bo::box(c + glm::vec3(0, 5.6f, 0), wide * 8.0f + glm::vec3(0, 0.8f, 0) + thin * 0.6f, gold);
        bo::box(c + glm::vec3(0, 0.4f, 0), wide * 8.0f + glm::vec3(0, 0.8f, 0) + thin * 0.6f, gold);
        bo::box(c + wide * 3.6f + glm::vec3(0, 3, 0), wide * 0.8f + glm::vec3(0, 6, 0) + thin * 0.6f, gold);
        bo::box(c - wide * 3.6f + glm::vec3(0, 3, 0), wide * 0.8f + glm::vec3(0, 6, 0) + thin * 0.6f, gold);
        bo::box(c + glm::vec3(0, 3, 0), wide * 6.4f + glm::vec3(0, 4.4f, 0) + thin * 0.2f, bo::glow(p.col, 2.2f), false);
        glm::vec3 n(p.nx, 0, p.nz);
        glm::vec3 lc = c + n * 2.5f;
        bo::slab(lc.x, lc.z, p.yb, faceZ ? 8.0f : 4.0f, faceZ ? 4.0f : 8.0f, cream, 0.8f);
        hop(p.from, p.to, 2.5f, brick, qblock);
        bo::light(c + glm::vec3(0, 3, 0) + n * 2.0f, p.col * 2.0f, 14.0f);
    }
    bo::light({ 0, 48, 0 }, glm::vec3(1.0f, 0.95f, 0.8f) * 1.5f, 40.0f);

    // ---------------- 탑·지붕 위 ----------------
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float x = sx * HO, z = sz * HO;
            bo::column(x, z, 0, 84, 14, cream);
            bo::slab(x, z, 36, 18, 18, cream, 1.0f);
            bo::box({ x + sx * 7.1f, 70, z }, { 0.2f, 6, 2 }, pinkGlow, false);
            spire(x, z, 84, 14, roofRed);
        }
    // 본탑 (뒤쪽) + 분홍 창
    bo::span({ -7, RT, 19 }, { 7, 100, 33 }, cream);
    bo::box({ 0, 86, 18.9f }, { 6, 10, 0.2f }, pinkGlow, false);
    bo::light({ 0, 86, 16 }, glm::vec3(1.0f, 0.55f, 0.75f) * 2.0f, 20.0f);
    spire(0, 26, 100, 14, roofRed);
    // 작은 탑 넷
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            float x = sx * 24.0f, z = sz * 24.0f;
            bo::column(x, z, RT, RT + 16, 6, cream);
            spire(x, z, RT + 16, 6, roofRed);
        }
    // 지붕 박공 (빨간 계단 지붕, 앞쪽 가장자리)
    for (int k = 0; k < 3; ++k)
        bo::span({ -12.0f + k * 3, RT + k * 2.5f, -35 }, { 12.0f - k * 3, RT + (k + 1) * 2.5f, -29 }, roofRed);
    // 바깥 가운데 높이 줄 잡이: 떠 있는 벽돌 섬
    for (int i = 0; i < 8; ++i) {
        float a = (i + 0.5f) * (PI / 4.0f), x = cosf(a) * 66.0f, z = sinf(a) * 66.0f, y = 28.0f + i * 6.0f;
        bo::slab(x, z, y, 7, 7, brick, 2.0f);
        bo::box({ x, y + 4, z }, glm::vec3(2), qblock);
    }

    // ---------------- 홀 밖: 마당, 해자, 다리, 풀밭 ----------------
    const float MI = 42, MO = 52;  // 해자 안·바깥 경계
    bo::span({ -MO, 0, -MO }, { MO, 0.3f, -MI }, water);
    bo::span({ -MO, 0, MI }, { MO, 0.3f, MO }, water);
    bo::span({ -MO, 0, -MI }, { -MI, 0.3f, MI }, water);
    bo::span({ MI, 0, -MI }, { MO, 0.3f, MI }, water);
    // 해자 안쪽 낮은 난간 (다리 자리는 비움)
    for (int s = -1; s <= 1; s += 2) {
        float f = (float)s;
        bo::span({ -MI, 0, f * MI }, { -6, 1.2f, f * (MI - 0.8f) }, cream);
        bo::span({ 6, 0, f * MI }, { MI, 1.2f, f * (MI - 0.8f) }, cream);
        bo::span({ f * MI, 0, -MI }, { f * (MI - 0.8f), 1.2f, -6 }, cream);
        bo::span({ f * MI, 0, 6 }, { f * (MI - 0.8f), 1.2f, MI }, cream);
    }
    // 풀밭 (해자 바깥, 윗면 1.0, 가장자리 한 단)
    bo::span({ -bo::H, 0, -bo::H }, { bo::H, 1.0f, -MO - 1 }, grass);
    bo::span({ -bo::H, 0, MO + 1 }, { bo::H, 1.0f, bo::H }, grass);
    bo::span({ -bo::H, 0, -MO - 1 }, { -MO - 1, 1.0f, MO + 1 }, grass);
    bo::span({ MO + 1, 0, -MO - 1 }, { bo::H, 1.0f, MO + 1 }, grass);
    bo::span({ -MO - 1, 0, -MO - 1 }, { MO + 1, 0.6f, -MO }, grass);
    bo::span({ -MO - 1, 0, MO }, { MO + 1, 0.6f, MO + 1 }, grass);
    bo::span({ -MO - 1, 0, -MO }, { -MO, 0.6f, MO }, grass);
    bo::span({ MO, 0, -MO }, { MO + 1, 0.6f, MO }, grass);
    // 나무 다리 넷 (윗면 1.0) + 마당 쪽 디딤단
    bo::bridge({ 0, 1.0f, MI - 2 }, { 0, 1.0f, MO + 1 }, 8, wood, 1.1f);
    bo::bridge({ 0, 1.0f, -MI + 2 }, { 0, 1.0f, -MO - 1 }, 8, wood, 1.1f);
    bo::bridge({ MI - 2, 1.0f, 0 }, { MO + 1, 1.0f, 0 }, 8, wood, 1.1f);
    bo::bridge({ -MI + 2, 1.0f, 0 }, { -MO - 1, 1.0f, 0 }, 8, wood, 1.1f);
    bo::span({ -4, 0, MI - 3.5f }, { 4, 0.5f, MI - 2 }, wood);
    bo::span({ -4, 0, -MI + 2 }, { 4, 0.5f, -MI + 3.5f }, wood);
    bo::span({ MI - 3.5f, 0, -4 }, { MI - 2, 0.5f, 4 }, wood);
    bo::span({ -MI + 2, 0, -4 }, { -MI + 3.5f, 0.5f, 4 }, wood);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            bo::light({ sx * 47.0f, 3, sz * 47.0f }, glm::vec3(0.3f, 0.6f, 1.0f) * 1.5f, 18.0f);

    // 풀밭 꾸밈: 12m 격자를 흔들어 나무·언덕·토관·벽돌·울타리
    for (float x = -84; x <= 84.1f; x += 12)
        for (float z = -84; z <= 84.1f; z += 12) {
            if (std::max(fabsf(x), fabsf(z)) < 58) continue;
            if (fabsf(x) < 7 || fabsf(z) < 7) continue;  // 다리 길·벽 포털 앞
            float px = std::clamp(x + U(-3, 3), -bo::H + 5, bo::H - 5), pz = std::clamp(z + U(-3, 3), -bo::H + 5, bo::H - 5), pick = U(0, 1);
            const float g = 1.0f;  // 풀밭 윗면
            if (pick < 0.35f) {
                bo::column(px, pz, g, g + 5, 1.2f, trunk);
                bo::box({ px, g + 6.5f, pz }, { 5, 4, 5 }, leaf);
                bo::box({ px, g + 9.5f, pz }, { 3, 2, 3 }, leaf);
            } else if (pick < 0.55f) {
                float w = U(10, 14);
                px = std::clamp(px, -bo::H + w * 0.5f, bo::H - w * 0.5f);
                pz = std::clamp(pz, -bo::H + w * 0.5f, bo::H - w * 0.5f);
                for (int k = 0; k < 3; ++k) bo::slab(px, pz, g + (k + 1) * 2.0f, w * (1.0f - k * 0.3f), w * (1.0f - k * 0.3f), grass, 2.0f);
            } else if (pick < 0.75f) {
                float h = U(3, 7);
                bo::column(px, pz, g, g + h, 3.0f, pipe);
                bo::slab(px, pz, g + h + 1.0f, 3.8f, 3.8f, pipe, 1.0f);
            } else if (pick < 0.9f) {
                float y = g + U(4, 7);
                for (int k = -1; k <= 1; ++k) bo::box({ px + k * 2.0f, y, pz }, glm::vec3(2), k == 0 ? qblock : brick);
            } else {
                bool ax = U(0, 1) < 0.5f;
                bo::box({ px, g + 0.6f, pz }, ax ? glm::vec3(8, 1.2f, 0.3f) : glm::vec3(0.3f, 1.2f, 8), wood);
            }
        }

    // ---------------- 위: 지붕 → 벽돌·? 디딤돌 → 무지개 다리 ----------------
    for (int s = -1; s <= 1; s += 2) {
        float f = (float)s;
        // 떠 있는 ? 발판 둘
        bo::slab(f * 62, 0, 70, 8, 8, qblock, 2.0f);
        bo::slab(f * 66, -30, 84, 8, 8, brick, 2.0f);
        hop({ f * HO, RT, 0 }, { f * 58, 70, 0 }, 2.5f, brick, qblock);
        hop({ f * 62.5f, 70, -4 }, { f * 65.5f, 84, -26 }, 2.5f, qblock, brick);
        hop({ f * 67.9f, 84, -34 }, { f * 76, 98, -55 }, 2.5f, brick, qblock);
        // 무지개 끝 구름
        bo::slab(f * 80, -60, 98, 10, 10, cloud, 2.0f);
        bo::slab(f * 80 + f * 3, -57, 99, 6, 5, cloud, 1.0f);
        bo::slab(f * 78, -64, 97, 7, 5, cloud, 1.5f);
    }
    // 무지개: 4m 칸, 윗면 y = 106 - 8 (x/76)^2, 줄 6개
    const glm::vec3 rainbow[6] = { { 0.95f, 0.15f, 0.15f }, { 1.0f, 0.55f, 0.1f }, { 1.0f, 0.9f, 0.15f },
                                   { 0.2f, 0.8f, 0.25f }, { 0.2f, 0.45f, 1.0f }, { 0.6f, 0.25f, 0.85f } };
    Material bands[6];
    for (int c = 0; c < 6; ++c) bands[c] = Material{ rainbow[c], 0.3f, 24.0f, 0.6f, PAT_PLAIN };
    for (float x = -74; x <= 74.1f; x += 4) {
        float t = x / 76.0f, top = 106.0f - 8.0f * t * t;
        for (int c = 0; c < 6; ++c)
            bo::box({ x, top - 0.4f, -63.0f + c * 1.2f + 0.6f }, { 4, 0.8f, 1.2f }, bands[c]);
    }
    bo::light({ -40, 108, -60 }, glm::vec3(1.0f, 0.6f, 0.6f) * 1.5f, 30.0f);
    bo::light({ 0, 109, -60 }, glm::vec3(0.8f, 1.0f, 0.6f) * 1.5f, 30.0f);
    bo::light({ 40, 108, -60 }, glm::vec3(0.6f, 0.7f, 1.0f) * 1.5f, 30.0f);
    // 떠 있는 구름 (높은 줄 잡이)
    for (int i = 0; i < 8; ++i) {
        float x = U(-70, 70), z = U(-20, 75), y = U(90, 135);
        if (fabsf(x) < 14 && fabsf(z) < 14) continue;
        bo::slab(x, z, y, U(8, 14), U(6, 10), cloud, 2.0f);
        bo::slab(x + U(-3, 3), z + U(-3, 3), y + 1.5f, U(4, 7), U(4, 7), cloud, 1.5f);
    }
    // 천장 매달린 ? 블록 줄 (줄 잡이)
    for (int i = 0; i < 10; ++i) {
        float x = U(-75, 75), z = U(-75, 75), y = U(120, 160);
        if (fabsf(x) < 12 && fabsf(z) < 12) continue;
        bo::box({ x, y, z }, glm::vec3(3), (i % 2) ? qblock : brick);
        bo::column(x, z, y + 1.5f, bo::TOP, 0.3f, gold);
    }
}

REGISTER_ROOM(RoomDef{ 16, "PEACH CASTLE", nullptr, build, nullptr, nullptr, STYLE_TOON });
