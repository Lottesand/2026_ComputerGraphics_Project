// 25번 칸: "잼못타" (JAMMOTTA) — 주제의 뜻을 몰라 중립적인 추상 놀이터로 잡았다: 원색 장애물 코스 / 파쿠르 체육관
// 바닥 0~20m : 뜀틀·반벽·평균대·타이어 줄·폼 구덩이, 계단 피라미드(20m), 바닥 줄무늬, 바깥 기둥 숲
// 중간 20~80m: 안쪽 고리(r35) 기둥 28개가 0.8m 씩 오르는 나선 → 바깥 고리(r58) 발판 40개가 0.85m 씩 오르는 나선,
//               가운데 탑(다리 넷 위 20~130m)과 그 둘레 걸어 오르는 나선 계단, 떠 있는 원색 정육면체
// 위 80m~    : 탑 꼭대기(130m)에서 사방으로 뻗은 다리와 발판, 천장 구름사다리 격자, 매달린 손잡이, 높은 정육면체
// 오르는 길  : ① 안쪽 고리 → 바깥 고리 → 탑 나선 계단  ② 피라미드 → 떠 있는 디딤돌 → 바깥 고리 남쪽 → 탑 데크(다리)
#include "blockout.h"

static std::mt19937 roomRng;
static float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(roomRng); }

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

static void build() {
    roomRng.seed(25u * 7919u + 11u);
    bo::shell({ 0.92f, 0.92f, 0.94f }, { 0.97f, 0.97f, 0.97f });

    const Material RED = bo::mat({ 0.92f, 0.14f, 0.14f }, -1);
    const Material YEL = bo::mat({ 1.0f, 0.82f, 0.12f }, -1);
    const Material BLU = bo::mat({ 0.12f, 0.32f, 0.92f }, -1);
    const Material WHT = bo::mat({ 0.96f, 0.96f, 0.96f }, -1);
    const Material BLK = bo::mat({ 0.10f, 0.10f, 0.12f }, -1);
    const Material* PRIM[3] = { &RED, &YEL, &BLU };
    const glm::vec3 PCOL[3] = { { 2.4f, 0.6f, 0.5f }, { 2.4f, 2.0f, 0.6f }, { 0.6f, 1.0f, 2.6f } };
    const glm::vec3 WHITE_L(2.0f, 2.0f, 2.0f);

    // ---------- 가운데 탑: 다리 넷(0~20) 위 받침(21) 위 몸통(21~130) ----------
    for (int s = 0; s < 4; ++s) bo::column(s & 1 ? 12.0f : -12.0f, s & 2 ? 12.0f : -12.0f, 0.0f, 20.0f, 4.0f, *PRIM[s % 3]);
    bo::slab(0.0f, 0.0f, 21.0f, 30.0f, 30.0f, BLK, 2.0f);
    bo::column(0.0f, 0.0f, 21.0f, 130.0f, 12.0f, WHT);
    for (int k = 0; k < 10; ++k) bo::box({ 0.0f, 30.0f + k * 10.0f, 0.0f }, { 12.6f, 1.0f, 12.6f }, *PRIM[k % 3]);
    bo::slab(0.0f, 0.0f, 130.0f, 20.0f, 20.0f, RED, 1.0f);
    for (int s = 0; s < 4; ++s) {                                     // 꼭대기에서 사방으로 다리 + 발판
        glm::vec3 d = s == 0 ? glm::vec3(1, 0, 0) : s == 1 ? glm::vec3(-1, 0, 0) : s == 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1);
        bo::bridge(d * 10.0f + glm::vec3(0, 130.0f, 0), d * 40.0f + glm::vec3(0, 130.0f, 0), 3.0f, YEL, 0.0f);
        glm::vec3 c = d * 46.0f;
        bo::slab(c.x, c.z, 130.0f, 12.0f, 12.0f, *PRIM[s % 3], 1.0f);
        bo::light(c + glm::vec3(0, 134.0f, 0), PCOL[s % 3], 30.0f);
    }

    // ---------- ① 안쪽 고리 r35: 기둥 28개, 0.6m 에서 0.8m 씩 올라 마지막이 +z 쪽 ----------
    const float D1 = 2.0f * PI / 28.0f, R1 = 35.0f;
    float y1end = 0.0f;
    for (int i = 0; i < 28; ++i) {
        float a = PI * 0.5f + (i - 27) * D1, top = 0.6f + 0.8f * i;
        float x = R1 * cosf(a), z = R1 * sinf(a);
        bo::column(x, z, 0.0f, top - 0.3f, 7.0f, i % 2 ? WHT : *PRIM[(i / 2) % 3]);
        bo::box({ x, top - 0.15f, z }, { 7.0f, 0.3f, 7.0f }, BLK);
        y1end = top;
    }
    bo::bridge({ 0.0f, y1end, R1 + 3.5f }, { 0.0f, y1end, 54.25f }, 4.0f, YEL, 0.0f);
    bo::light({ 0.0f, y1end + 6.0f, 45.0f }, PCOL[1], 30.0f);

    // ---------- 바깥 고리 r58: 발판 40개 (+z 에서 시작, 0.85m 씩), 가는 기둥으로 받친다 ----------
    const float D2 = 2.0f * PI / 40.0f, R2 = 58.0f, RISE2 = 0.85f;
    auto ring2Y = [&](int j) { return y1end + RISE2 * j; };
    for (int j = 0; j < 40; ++j) {
        float a = PI * 0.5f + j * D2, top = ring2Y(j);
        float x = R2 * cosf(a), z = R2 * sinf(a);
        bo::slab(x, z, top, 7.5f, 7.5f, *PRIM[j % 3], 1.0f);
        bo::column(x, z, 0.0f, top - 1.0f, 1.2f, WHT);
        if (j % 10 == 5) bo::light({ x, top + 5.0f, z }, PCOL[j % 3], 30.0f);
    }
    // 바깥 고리 j=30 (+x 쪽) → 탑 나선 계단 아래 끝
    const float yB = ring2Y(30);
    bo::bridge({ 54.25f, yB, 0.0f }, { 11.75f, yB, 0.0f }, 4.0f, BLU, 0.0f);
    // 탑 둘레 나선 계단 (칸마다 0.5m, 한 바퀴 16칸). 97칸 = 6바퀴 + 1 이라 시작과 끝이 모두 +x 쪽
    const int NH = 97;
    for (int i = 0; i < NH; ++i) {
        float a = i * (PI / 8.0f), y = yB + 0.5f * (i + 1);
        bo::box({ cosf(a) * 10.0f, y - 0.3f, sinf(a) * 10.0f }, { 3.5f, 0.6f, 3.5f }, i % 16 < 8 ? WHT : YEL);
    }
    const float yTop = yB + 0.5f * NH;
    bo::slab(17.75f, 0.0f, yTop, 12.0f, 12.0f, RED, 1.0f);            // 나선 끝 바깥 발코니
    bo::light({ 17.75f, yTop + 5.0f, 0.0f }, WHITE_L, 30.0f);

    // ---------- ② 계단 피라미드 (1m 단 20개) → 떠 있는 디딤돌 → 바깥 고리 j=20 (남쪽) → 탑 데크 ----------
    const float PX = -58.0f, PZ = -66.0f;   // 디딤돌 줄(z = PZ)이 바깥 고리(r58) 발판 바깥으로 지나가게
    for (int k = 0; k < 20; ++k)
        bo::span({ PX - 22.0f + k, 0.0f, PZ - 22.0f + k }, { PX + 22.0f - k, k + 1.0f, PZ + 22.0f - k }, k % 2 ? WHT : *PRIM[(k / 2) % 3]);
    const float y20 = ring2Y(20);
    for (int i = 1; i <= 19; ++i) {   // 피라미드 꼭대기 동쪽 끝(PX+3) → x≈0, 칸마다 약 0.96m. 마지막 칸은 j=20 발판 0.25m 앞까지
        float x = PX + 3.0f + (1.0f - PX - 3.0f) * (i - 0.5f) / 19.0f, top = 20.0f + (y20 - 0.9f - 20.0f) * i / 19.0f;
        bo::box({ x, top - 0.5f, i == 19 ? PZ + 1.0f : PZ }, { 2.4f, 1.0f, i == 19 ? 6.0f : 4.0f }, *PRIM[i % 3]);
    }
    bo::light({ PX, 26.0f, PZ }, PCOL[0], 30.0f);
    bo::bridge({ 0.0f, y20, -54.25f }, { 0.0f, y20, -12.0f }, 4.0f, RED, 0.0f);
    bo::slab(0.0f, -9.0f, y20, 14.0f, 6.0f, BLK, 1.0f);                // 탑 남쪽 데크
    int nUp = (int)ceilf((yB - y20) / 0.5f);                          // 데크 → 나선 다리 높이까지 계단
    bo::stairs({ 7.0f, y20, -9.0f }, { 1.0f, 0.0f, 0.0f }, nUp, (yB - y20) / nUp, 0.9f, 4.0f, YEL);
    float sx = 7.0f + 0.9f * nUp;
    bo::slab(sx + 1.0f, -5.5f, yB, 4.0f, 11.0f, YEL, 0.6f);           // 계단 끝 → 나선 다리
    bo::light({ 0.0f, y20 + 5.0f, -30.0f }, PCOL[2], 30.0f);

    // ---------- 길을 막지 않을 자리 ----------
    auto onPath = [&](float x, float z, float r) {
        float rr = sqrtf(x * x + z * z);
        if (fabsf(rr - R1) < 5.0f + r || fabsf(rr - R2) < 5.5f + r || rr < 17.0f + r) return true;
        if (fabsf(x) < 4.0f + r && z < 0.0f && z > -62.0f) return true;          // 남쪽 다리
        if (fabsf(x) < 4.0f + r && z > 0.0f && z < 62.0f) return true;           // 북쪽 다리
        if (fabsf(z) < 4.0f + r && x > 0.0f && x < 62.0f) return true;           // 동쪽 다리
        if (fabsf(z - PZ) < 4.0f + r && x < 5.0f && x > PX) return true;         // 디딤돌
        if (fabsf(x - PX) < 23.0f + r && fabsf(z - PZ) < 23.0f + r) return true; // 피라미드
        return false;
    };

    // ---------- 바깥 기둥 숲 (발 디딜 꼭대기) + 떠 있는 정육면체 ----------
    for (int k = 0, placed = 0; k < 300 && placed < 40; ++k) {
        float x = rnd(-84.0f, 84.0f), z = rnd(-84.0f, 84.0f);
        if (onPath(x, z, 2.0f)) continue;
        float h = rnd(4.0f, 45.0f), w = rnd(2.0f, 3.5f);
        bo::column(x, z, 0.0f, h, w, placed % 4 == 3 ? BLK : WHT);
        bo::box({ x, h + 0.3f, z }, { w + 0.6f, 0.6f, w + 0.6f }, *PRIM[placed % 3]);
        ++placed;
    }
    for (int k = 0, placed = 0; k < 300 && placed < 30; ++k) {
        float x = rnd(-80.0f, 80.0f), z = rnd(-80.0f, 80.0f), s = rnd(4.0f, 9.0f), y = rnd(30.0f, 85.0f);
        if (onPath(x, z, s * 0.5f)) continue;
        bo::box({ x, y, z }, glm::vec3(s), *PRIM[placed % 3]);
        ++placed;
    }

    // ---------- 바닥: 뜀틀·반벽·평균대·타이어, 폼 구덩이, 바닥 줄무늬 ----------
    for (int k = 0, placed = 0; k < 400 && placed < 60; ++k) {
        float x = rnd(-84.0f, 84.0f), z = rnd(-84.0f, 84.0f);
        bool combat = fabsf(x) < 27.0f && fabsf(z) < 27.0f;
        if (onPath(x, z, 1.0f) && !combat) continue;
        if (combat && rnd(0.0f, 1.0f) < 0.6f) continue;
        bool ax = rnd(0.0f, 1.0f) < 0.5f;
        int kind = placed % 4;
        const Material& m = *PRIM[placed % 3];
        if (kind == 0) bo::box({ x, 0.6f, z }, { 2.0f, 1.2f, 2.0f }, m);                                          // 뜀틀
        else if (kind == 1) bo::box({ x, 1.25f, z }, ax ? glm::vec3(6.0f, 2.5f, 0.6f) : glm::vec3(0.6f, 2.5f, 6.0f), m);   // 반벽
        else if (kind == 2) {                                                                                       // 평균대
            bo::box({ x, 1.0f, z }, ax ? glm::vec3(10.0f, 0.3f, 0.4f) : glm::vec3(0.4f, 0.3f, 10.0f), m);
            bo::box({ x, 0.45f, z }, { 0.4f, 0.9f, 0.4f }, BLK);
        } else
            for (int t = 0; t < 4; ++t)                                                                             // 타이어 줄
                bo::box({ x + (ax ? t * 1.6f : 0.0f), 0.3f, z + (ax ? 0.0f : t * 1.6f) }, { 1.2f, 0.6f, 1.2f }, BLK);
        ++placed;
    }
    const float FX = 70.0f, FZ = -70.0f;                                                  // 폼 구덩이
    bo::span({ FX - 8.0f, 0.0f, FZ - 8.0f }, { FX + 8.0f, 1.5f, FZ - 7.4f }, BLU);
    bo::span({ FX - 8.0f, 0.0f, FZ + 7.4f }, { FX + 8.0f, 1.5f, FZ + 8.0f }, BLU);
    bo::span({ FX - 8.0f, 0.0f, FZ - 7.4f }, { FX - 7.4f, 1.5f, FZ + 7.4f }, BLU);
    bo::span({ FX + 7.4f, 0.0f, FZ - 7.4f }, { FX + 8.0f, 1.5f, FZ + 7.4f }, BLU);
    for (int k = 0; k < 30; ++k) bo::box({ FX + rnd(-6.5f, 6.5f), rnd(0.5f, 1.2f), FZ + rnd(-6.5f, 6.5f) }, glm::vec3(1.0f), *PRIM[k % 3]);
    bo::light({ FX, 8.0f, FZ }, WHITE_L, 25.0f);
    for (float r : { 20.0f, 46.0f, 70.0f }) {                                             // 바닥 줄무늬 (밟는 판정 없음)
        bo::box({ 0.0f, 0.02f, -r }, { 2.0f * r, 0.04f, 0.5f }, BLK, false);
        bo::box({ 0.0f, 0.02f, r }, { 2.0f * r, 0.04f, 0.5f }, BLK, false);
        bo::box({ -r, 0.02f, 0.0f }, { 0.5f, 0.04f, 2.0f * r }, BLK, false);
        bo::box({ r, 0.02f, 0.0f }, { 0.5f, 0.04f, 2.0f * r }, BLK, false);
    }
    for (int s = 0; s < 4; ++s) bo::light({ s & 1 ? 45.0f : -45.0f, 12.0f, s & 2 ? 45.0f : -45.0f }, WHITE_L, 45.0f);

    // ---------- 위 띠: 천장 구름사다리 격자, 매달린 손잡이, 높은 정육면체 ----------
    for (float t : { -75.0f, -50.0f, -20.0f, 20.0f, 50.0f, 75.0f }) {
        longBox({ -bo::H, 139.0f, t - 0.6f }, { bo::H, 140.2f, t + 0.6f }, BLK);
        longBox({ t - 0.6f, 145.0f, -bo::H }, { t + 0.6f, 146.2f, bo::H }, BLK);
    }
    for (float t : { -50.0f, 50.0f })
        for (float u : { -50.0f, 50.0f }) bo::column(t, u, 146.2f, bo::TOP, 1.0f, BLK);   // 격자를 천장에 매단다
    const float GRID[6] = { -75.0f, -50.0f, -20.0f, 20.0f, 50.0f, 75.0f };
    for (int k = 0; k < 24; ++k) {
        float x = GRID[k % 6], z = rnd(-80.0f, 80.0f), y = rnd(100.0f, 125.0f);
        bo::box({ x, (y + 145.0f) * 0.5f, z }, { 0.2f, 145.0f - y, 0.2f }, BLK);   // 세로(z) 살에 매단다
        bo::box({ x, y - 0.6f, z }, { 1.6f, 1.2f, 1.6f }, *PRIM[k % 3]);
    }
    for (int k = 0, placed = 0; k < 100 && placed < 12; ++k) {
        float x = rnd(-80.0f, 80.0f), z = rnd(-80.0f, 80.0f), s = rnd(5.0f, 10.0f), y = rnd(90.0f, 128.0f);
        if (sqrtf(x * x + z * z) < 20.0f || (fabsf(x) < 5.0f || fabsf(z) < 5.0f)) continue;   // 탑과 꼭대기 다리 자리
        bo::box({ x, y, z }, glm::vec3(s), *PRIM[(placed + 1) % 3]);
        if (placed % 4 == 0) bo::light({ x, y - s, z }, PCOL[placed % 3], 30.0f);
        ++placed;
    }
}

REGISTER_ROOM(RoomDef{ 25, "JAMMOTTA", nullptr, build, nullptr, nullptr, STYLE_MINIMAL });
