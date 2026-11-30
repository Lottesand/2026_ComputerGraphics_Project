// 23번 칸: 롯데월드 실내 (LOTTE WORLD) — 유리 돔 아래 거대한 실내 놀이공원. 상자만으로 잡은 블록아웃
// 바닥 0~20m : 매점·화단·분수·퍼레이드 차·대기줄 난간·회전목마, 벽을 따라 쇼핑 회랑 1층(16m)
// 중간 20~80m: 마법의 성(가운데 가까운 큰 덩어리), 자이로드롭 탑, 관람차 테, 방을 휘감아 도는 롤러코스터 궤도,
//               떠 있는 풍선 곤돌라, 쇼핑 회랑 2·3층(36·56m)
// 위 80m~    : 유리 돔 트러스·유리 천창·계단식 돔 테, 천장 레일에 매달린 풍선 기구, 매달린 전망대
// 오르는 길  : ① 성 옆 꺾인 계단(25) → 가운데 탑 나선 계단(55)  ② 자이로드롭 꺾인 계단(35) → 나선 계단(75)
//               ③ 롤러코스터 승강장 꺾인 계단(35)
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

// 걸어 오르는 나선 계단 (칸마다 0.5m, 한 바퀴 16칸 = 8m). 마지막 칸이 aEnd 각도에 오도록 시작 각을 맞춘다
static void helix(float x, float z, float r, float y0, float y1, float step, const Material& m, float aEnd = 0.0f) {
    int n = std::max(1, (int)((y1 - y0) / 0.5f));
    float a0 = aEnd - (n - 1) * (PI / 8.0f);
    for (int i = 0; i < n; ++i) {
        float a = a0 + i * (PI / 8.0f), y = y0 + (y1 - y0) * (i + 1) / n;
        bo::box({ x + cosf(a) * r, y - 0.3f, z + sinf(a) * r }, { step, 0.6f, step }, m);
    }
}

static void build() {
    roomRng.seed(23u * 7919u + 5u);
    bo::shell({ 0.93f, 0.87f, 0.76f }, { 0.80f, 0.72f, 0.64f });

    const Material TILE = bo::mat({ 0.88f, 0.82f, 0.74f }, TEX_TILE, 4.0f, 0.3f, 32.0f);
    const Material WHITE = bo::mat({ 0.96f, 0.94f, 0.90f }, TEX_PANEL, 6.0f);
    const Material STONE = bo::mat({ 0.94f, 0.90f, 0.84f }, TEX_CONCRETE, 5.0f);
    const Material ROOF = bo::mat({ 0.26f, 0.42f, 0.86f }, TEX_TILE, 3.0f, 0.3f, 32.0f);
    const Material PINK = bo::mat({ 0.96f, 0.56f, 0.68f }, TEX_PANEL, 5.0f);
    const Material SKY = bo::mat({ 0.50f, 0.74f, 0.96f }, TEX_PANEL, 5.0f);
    const Material GOLD = bo::metal({ 0.92f, 0.74f, 0.32f });
    const Material STEEL = bo::metal({ 0.78f, 0.80f, 0.85f });
    const Material TRACK = bo::metal({ 0.95f, 0.40f, 0.12f });
    const Material RED = bo::mat({ 0.88f, 0.18f, 0.20f }, TEX_PANEL, 4.0f);
    const Material GLASS = bo::mat({ 0.62f, 0.82f, 0.95f }, TEX_GLASS, 8.0f, 0.8f, 64.0f);
    const Material WOOD = bo::mat({ 0.66f, 0.44f, 0.26f }, TEX_CRATE, 3.0f);
    const Material GREEN = bo::mat({ 0.30f, 0.62f, 0.32f }, -1);
    const Material LAMP = bo::glow({ 1.0f, 0.86f, 0.62f }, 3.0f);
    const Material WATER = bo::glow({ 0.35f, 0.70f, 1.0f }, 1.2f);
    const Material SIGN[4] = { bo::glow({ 1.0f, 0.40f, 0.60f }, 2.5f), bo::glow({ 0.40f, 0.80f, 1.0f }, 2.5f),
                               bo::glow({ 1.0f, 0.85f, 0.30f }, 2.5f), bo::glow({ 0.50f, 1.0f, 0.50f }, 2.5f) };
    const Material BAL[6] = { bo::mat({ 0.95f, 0.30f, 0.35f }, -1), bo::mat({ 1.0f, 0.80f, 0.25f }, -1), bo::mat({ 0.35f, 0.65f, 0.95f }, -1),
                              bo::mat({ 0.55f, 0.85f, 0.40f }, -1), bo::mat({ 0.85f, 0.50f, 0.90f }, -1), bo::mat({ 1.0f, 0.60f, 0.30f }, -1) };
    const glm::vec3 WARM(2.2f, 1.8f, 1.3f);

    // ---------- 쇼핑 회랑: 벽을 따라 16·36·56m 세 층 (유리 난간, 기둥, 가게 간판) ----------
    const float GI = bo::H - 12.0f;   // 회랑 안쪽 끝
    auto wallPt = [](int s, float u, float v, float y) -> glm::vec3 {
        switch (s) {
        case 0: return { v, y, u };
        case 1: return { -v, y, u };
        case 2: return { u, y, v };
        default: return { u, y, -v };
        }
    };
    const float levels[3] = { 16.0f, 36.0f, 56.0f };
    for (int li = 0; li < 3; ++li) {
        float gy = levels[li], below = li == 0 ? 0.0f : levels[li - 1];
        for (int s = 0; s < 4; ++s) {
            float ulim = s < 2 ? bo::H : GI;   // 모서리는 x 벽 쪽 회랑이 덮는다
            int n = s < 2 ? 6 : 5;
            for (int i = 0; i < n; ++i) {
                float u0 = -ulim + 2.0f * ulim * i / n, u1 = -ulim + 2.0f * ulim * (i + 1) / n, um = (u0 + u1) * 0.5f;
                bo::span(wallPt(s, u0, GI, gy - 0.8f), wallPt(s, u1, bo::H, gy), TILE);
                bo::span(wallPt(s, u0, GI, gy), wallPt(s, u1, GI + 0.2f, gy + 1.1f), GLASS);
                bo::span(wallPt(s, u0 + 0.5f, GI + 0.3f, below), wallPt(s, u0 + 1.5f, GI + 1.3f, gy - 0.8f), WHITE);
                bo::span(wallPt(s, um - 6.0f, bo::H - 0.4f, gy + 5.0f), wallPt(s, um + 6.0f, bo::H - 0.1f, gy + 7.0f), SIGN[(i + s + li) % 4], false);
            }
            if (li != 1) bo::light(wallPt(s, 30.0f, GI + 4.0f, gy + 6.0f), WARM, 40.0f);
        }
    }

    // ---------- 마법의 성 (가운데 가까운 큰 덩어리) ----------
    const float CX = 34.0f, CZ = -32.0f;
    bo::span({ CX - 14.0f, 0.0f, CZ - 14.0f }, { CX + 14.0f, 25.0f, CZ + 14.0f }, STONE);       // 본채, 지붕 25m
    for (float t = -12.25f; t <= 12.3f; t += 3.5f) {                                          // 성가퀴
        if (fabsf(CX + t - 33.0f) > 3.0f) bo::box({ CX + t, 25.7f, CZ + 13.3f }, glm::vec3(1.4f), STONE);   // 북쪽은 계단 도착 자리 비움
        bo::box({ CX + t, 25.7f, CZ - 13.3f }, glm::vec3(1.4f), STONE);
        bo::box({ CX + 13.3f, 25.7f, CZ + t }, glm::vec3(1.4f), STONE);
        bo::box({ CX - 13.3f, 25.7f, CZ + t }, glm::vec3(1.4f), STONE);
    }
    const float cornerH[4] = { 38.0f, 42.0f, 34.0f, 40.0f };
    for (int k = 0; k < 4; ++k) {                                                              // 모서리 탑 + 파란 고깔 지붕
        float tx = CX + (k & 1 ? 14.0f : -14.0f), tz = CZ + (k & 2 ? 14.0f : -14.0f), h = cornerH[k];
        bo::column(tx, tz, 0.0f, h, 7.0f, STONE);
        bo::box({ tx, h + 1.0f, tz }, { 8.5f, 2.0f, 8.5f }, ROOF);
        bo::box({ tx, h + 3.25f, tz }, { 6.5f, 2.5f, 6.5f }, ROOF);
        bo::box({ tx, h + 6.0f, tz }, { 4.5f, 3.0f, 4.5f }, ROOF);
        bo::box({ tx, h + 9.5f, tz }, { 2.5f, 4.0f, 2.5f }, ROOF);
        bo::column(tx, tz, h + 11.5f, h + 16.0f, 0.3f, GOLD);
        bo::box({ tx + 1.2f, h + 15.0f, tz }, { 2.2f, 1.4f, 0.15f }, PINK);
    }
    bo::column(CX, CZ, 25.0f, 55.0f, 12.0f, STONE);                                           // 가운데 탑
    bo::slab(CX + 7.4f, CZ, 55.0f, 3.2f, 3.4f, STONE, 0.6f);                                  // 나선 계단 끝 → 탑 꼭대기
    helix(CX, CZ, 10.5f, 25.0f, 55.0f, 3.4f, WHITE, 0.0f);
    bo::box({ CX, 56.5f, CZ }, { 8.0f, 3.0f, 8.0f }, ROOF);
    bo::box({ CX, 60.0f, CZ }, { 6.0f, 4.0f, 6.0f }, ROOF);
    bo::box({ CX, 64.5f, CZ }, { 3.6f, 5.0f, 3.6f }, ROOF);
    bo::box({ CX, 70.0f, CZ }, { 1.6f, 6.0f, 1.6f }, GOLD);
    bo::box({ CX - 14.3f, 6.0f, CZ }, { 0.6f, 12.0f, 8.0f }, M_DARK);                          // 성문 (서쪽, 광장 쪽)
    bo::box({ CX - 14.5f, 12.5f, CZ }, { 0.6f, 1.0f, 10.0f }, GOLD);
    for (int s = -1; s <= 1; s += 2) bo::box({ CX - 14.5f, 6.0f, CZ + s * 4.5f }, { 0.6f, 12.0f, 1.0f }, GOLD);
    switchback(22.0f, -13.0f, 0.0f, 5, 3.0f, WHITE, TILE);                                    // ① 성 북쪽 계단 → 지붕 25m
    bo::slab(33.0f, -16.0f, 25.0f, 4.0f, 5.0f, TILE, 0.6f);
    bo::light({ CX - 18.0f, 10.0f, CZ }, WARM, 30.0f);
    bo::light({ CX, 50.0f, CZ + 12.0f }, { 1.6f, 1.6f, 2.2f }, 35.0f);

    // ---------- 자이로드롭 탑: 꺾인 계단(35) → 나선 계단(75) → 밖으로 내민 전망대 ----------
    const float GX = -55.0f, GZ = -50.0f;
    bo::column(GX, GZ, 0.0f, 140.0f, 5.0f, STEEL);
    for (float y = 20.0f; y < 140.0f; y += 20.0f) bo::box({ GX, y, GZ }, { 6.0f, 1.0f, 6.0f }, RED);
    switchback(-74.0f, -52.0f, 0.0f, 7, 4.0f, STEEL, TILE);
    bo::slab(-53.0f, GZ, 35.0f, 24.0f, 28.0f, TILE, 0.8f);
    bo::box({ -53.0f, 35.55f, -36.3f }, { 24.0f, 1.1f, 0.3f }, GLASS);                       // 유리 난간
    helix(GX, GZ, 6.2f, 35.0f, 75.0f, 3.0f, STEEL, 0.0f);
    bo::slab(GX + 13.0f, GZ, 75.0f, 10.0f, 10.0f, TILE, 0.8f);
    for (int k = 0; k < 4; ++k) {                                                              // 떨어지는 의자 고리 (위 띠 손잡이)
        float a = k * PI * 0.5f;
        bo::box({ GX + cosf(a) * 5.5f, 100.0f, GZ + sinf(a) * 5.5f }, { k % 2 ? 12.0f : 3.0f, 2.5f, k % 2 ? 3.0f : 12.0f }, RED);
    }
    bo::box({ GX, 142.0f, GZ }, { 9.0f, 4.0f, 9.0f }, RED);
    bo::light({ GX + 6.0f, 40.0f, GZ }, WARM, 35.0f);
    bo::light({ GX, 104.0f, GZ }, { 2.5f, 0.8f, 0.8f }, 35.0f);

    // ---------- 롤러코스터: 방을 한 바퀴 도는 궤도 (오르내림 3번) + 기둥 + 열차 + 수직 루프 ----------
    auto trackPt = [](float a) { return glm::vec3(62.0f * cosf(a), 52.0f + 15.0f * sinf(3.0f * a), 46.0f * sinf(a)); };
    const int NT = 120;
    for (int i = 0; i < NT; ++i) {
        glm::vec3 p = trackPt(2.0f * PI * i / NT);
        bo::box({ p.x, p.y - 0.25f, p.z }, { 3.2f, 0.5f, 3.2f }, TRACK);
        if (i % 6 == 0) bo::column(p.x, p.z, 0.0f, p.y - 0.5f, 0.9f, STEEL);
    }
    for (int t : { 10, 50, 95 })
        for (int c = 0; c < 4; ++c) {
            glm::vec3 p = trackPt(2.0f * PI * (t + c) / NT);
            bo::box({ p.x, p.y + 0.7f, p.z }, { 2.2f, 1.4f, 2.2f }, c == 0 ? GOLD : RED);
        }
    for (int k = 0; k < 20; ++k) {
        float a = 2.0f * PI * k / 20.0f;
        bo::box({ 62.0f, 62.0f - cosf(a) * 10.0f, sinf(a) * 10.0f }, { 3.2f, 2.4f, 3.4f }, TRACK);
    }
    bo::light({ 62.0f, 62.0f, 0.0f }, { 2.4f, 1.4f, 0.6f }, 30.0f);
    // 승강장 (궤도 가장 낮은 곳 37m 옆) + ③ 꺾인 계단 + 대기줄 난간
    switchback(-14.0f, 56.0f, 0.0f, 7, 4.0f, PINK, TILE);
    bo::slab(8.0f, 54.0f, 35.0f, 26.0f, 12.0f, TILE, 0.8f);
    bo::slab(6.0f, 48.8f, 36.0f, 8.0f, 1.6f, PINK, 1.0f);                                    // 궤도로 올라서는 턱
    bo::box({ 8.0f, 40.0f, 59.5f }, { 26.0f, 10.0f, 0.6f }, WHITE);                            // 승강장 뒷벽 + 지붕
    bo::slab(8.0f, 54.5f, 45.5f, 26.0f, 11.0f, PINK, 0.6f);
    bo::light({ 8.0f, 41.0f, 54.0f }, WARM, 30.0f);
    for (int r = 0; r < 4; ++r) bo::box({ -1.0f + (r % 2) * 3.0f, 0.55f, 30.0f + r * 3.0f }, { 18.0f, 1.1f, 0.2f }, GOLD);

    // ---------- 관람차 (x-y 평면, 축 z = 72) ----------
    const glm::vec3 HUB(-25.0f, 55.0f, 72.0f);
    const float FR = 30.0f;
    for (int k = 0; k < 40; ++k) {
        float a = 2.0f * PI * k / 40.0f;
        bo::box({ HUB.x + FR * cosf(a), HUB.y + FR * sinf(a), HUB.z }, { 4.6f, 4.6f, 1.6f }, WHITE);
    }
    for (int k = 0; k < 8; ++k) {
        float a = 2.0f * PI * k / 8.0f;
        for (int j = 0; j < 6; ++j) {
            float r = FR * (j + 0.7f) / 6.5f;
            bo::box({ HUB.x + r * cosf(a), HUB.y + r * sinf(a), HUB.z }, { 1.2f, 1.2f, 1.0f }, STEEL);
        }
    }
    bo::box(HUB, { 5.0f, 5.0f, 4.0f }, GOLD);
    for (int s = -1; s <= 1; s += 2)
        for (int j = 0; j < 11; ++j) {
            float t = (j + 0.5f) / 11.0f;
            bo::box({ HUB.x, HUB.y * t, HUB.z + s * 7.0f * (1.0f - t) }, { 1.6f, 5.6f, 1.6f }, STEEL);
        }
    for (int k = 0; k < 12; ++k) {
        float a = 2.0f * PI * k / 12.0f;
        glm::vec3 p(HUB.x + FR * cosf(a), HUB.y + FR * sinf(a), HUB.z);
        bo::box({ p.x, p.y - 2.0f, p.z }, { 0.3f, 2.0f, 0.3f }, STEEL);
        bo::box({ p.x, p.y - 4.6f, p.z }, { 3.6f, 3.2f, 3.6f }, BAL[k % 6]);
    }
    bo::light(HUB + glm::vec3(0.0f, 0.0f, -4.0f), { 2.2f, 1.2f, 1.8f }, 40.0f);

    // ---------- 회전목마 ----------
    const float KX = -36.0f, KZ = 30.0f;
    bo::box({ KX, 0.4f, KZ }, { 14.0f, 0.8f, 14.0f }, WHITE);
    bo::box({ KX, 0.4f, KZ }, { 16.0f, 0.8f, 9.0f }, WHITE);
    bo::box({ KX, 0.4f, KZ }, { 9.0f, 0.8f, 16.0f }, WHITE);
    bo::column(KX, KZ, 0.8f, 11.0f, 2.2f, GOLD);
    bo::slab(KX, KZ, 11.6f, 17.0f, 17.0f, PINK, 0.6f);
    bo::slab(KX, KZ, 12.8f, 13.0f, 13.0f, WHITE, 1.2f);
    bo::slab(KX, KZ, 14.4f, 8.0f, 8.0f, PINK, 1.6f);
    bo::slab(KX, KZ, 16.0f, 3.0f, 3.0f, GOLD, 1.6f);
    for (int k = 0; k < 12; ++k) {
        float a = 2.0f * PI * k / 12.0f, x = KX + cosf(a) * 5.5f, z = KZ + sinf(a) * 5.5f;
        bo::column(x, z, 0.8f, 11.0f, 0.2f, GOLD);
        bo::box({ x, 2.4f + (k % 2) * 0.8f, z }, { 0.9f, 1.2f, 2.2f }, k % 3 == 0 ? WHITE : (k % 3 == 1 ? PINK : SKY));
    }
    bo::light({ KX, 9.0f, KZ }, { 2.4f, 1.9f, 1.2f }, 25.0f);

    // ---------- 광장: 분수, 퍼레이드 차, 화단 (적이 나오는 자리 안의 엄폐물) ----------
    for (int s = -1; s <= 1; s += 2) {
        bo::span({ -22.0f, 0.0f, -16.0f + s * 6.0f - 0.4f }, { -10.0f, 1.0f, -16.0f + s * 6.0f + 0.4f }, STONE);
        bo::span({ -16.0f + s * 6.0f - 0.4f, 0.0f, -22.0f }, { -16.0f + s * 6.0f + 0.4f, 1.0f, -10.0f }, STONE);
    }
    bo::box({ -16.0f, 0.1f, -16.0f }, { 11.0f, 0.2f, 11.0f }, WATER, false);
    bo::column(-16.0f, -16.0f, 0.0f, 4.0f, 1.6f, STONE);
    bo::slab(-16.0f, -16.0f, 4.4f, 4.0f, 4.0f, STONE, 0.4f);
    bo::box({ -16.0f, 6.0f, -16.0f }, { 0.4f, 3.2f, 0.4f }, WATER, false);
    bo::light({ -16.0f, 6.0f, -16.0f }, { 0.8f, 1.6f, 2.4f }, 25.0f);
    bo::box({ 16.0f, 1.5f, 4.0f }, { 6.0f, 3.0f, 10.0f }, PINK);
    bo::box({ 16.0f, 4.0f, 4.0f }, { 4.0f, 2.0f, 4.0f }, GOLD);
    bo::box({ -14.0f, 0.4f, 16.0f }, { 8.0f, 0.8f, 3.0f }, GREEN);
    bo::box({ 12.0f, 0.4f, -18.0f }, { 3.0f, 0.8f, 8.0f }, GREEN);
    bo::box({ 2.0f, 0.6f, 20.0f }, { 5.0f, 1.2f, 0.6f }, STONE);
    bo::box({ -22.0f, 0.6f, 2.0f }, { 0.6f, 1.2f, 6.0f }, STONE);

    // ---------- 매점·나무·가로등 (특별한 놀이기구 자리는 피해서) ----------
    const glm::vec4 keep[6] = { { 32.0f, -30.0f, 18.0f, 24.0f }, { -58.0f, -50.0f, 20.0f, 16.0f }, { 3.0f, 55.0f, 20.0f, 10.0f },
                                { -25.0f, 72.0f, 34.0f, 10.0f }, { -36.0f, 30.0f, 11.0f, 11.0f }, { -16.0f, -16.0f, 7.0f, 7.0f } };
    auto clearAt = [&](float x, float z, float r) {
        for (const glm::vec4& k : keep)
            if (fabsf(x - k.x) < k.z + r && fabsf(z - k.y) < k.w + r) return false;
        return true;
    };
    int kiosks = 0;
    for (int tries = 0; tries < 400 && kiosks < 24; ++tries) {
        float x = rnd(-74.0f, 74.0f), z = rnd(-74.0f, 74.0f), w = rnd(4.0f, 7.0f), d = rnd(3.5f, 6.0f), h = rnd(3.0f, 4.5f);
        if (!clearAt(x, z, 4.0f) || (fabsf(x) < 27.0f && fabsf(z) < 27.0f && rnd(0.0f, 1.0f) < 0.7f)) continue;
        bo::box({ x, h * 0.5f, z }, { w, h, d }, WHITE);
        bo::box({ x, h + 0.3f, z }, { w + 1.6f, 0.6f, d + 1.6f }, kiosks % 2 ? PINK : SKY);
        bo::box({ x, h + 1.4f, z }, { w * 0.6f, 1.4f, 0.3f }, SIGN[kiosks % 4], false);
        if (kiosks % 6 == 0) bo::light({ x, h + 3.0f, z }, WARM, 22.0f);
        ++kiosks;
    }
    for (int k = 0; k < 16; ++k) {
        float x = rnd(-72.0f, 72.0f), z = rnd(-72.0f, 72.0f);
        if (!clearAt(x, z, 3.0f)) continue;
        bo::box({ x, 0.4f, z }, { 3.0f, 0.8f, 3.0f }, STONE);
        bo::column(x, z, 0.8f, 5.0f, 0.6f, WOOD);
        bo::box({ x, 6.5f, z }, { 4.0f, 3.0f, 4.0f }, GREEN);
    }
    for (int k = 0; k < 14; ++k) {
        float x = rnd(-70.0f, 70.0f), z = rnd(-70.0f, 70.0f);
        if (!clearAt(x, z, 1.0f)) continue;
        bo::column(x, z, 0.0f, 7.0f, 0.35f, GOLD);
        bo::box({ x, 7.4f, z }, { 1.0f, 0.8f, 1.0f }, LAMP, false);
    }

    // ---------- 떠 있는 풍선 곤돌라 (중간 띠의 섬, 30m 간격 격자 + 흔들림) ----------
    for (int gx = -2; gx <= 2; ++gx)
        for (int gz = -2; gz <= 2; ++gz) {
            float x = gx * 30.0f + rnd(-8.0f, 8.0f), z = gz * 30.0f + rnd(-8.0f, 8.0f), y = rnd(44.0f, 78.0f);
            if (!clearAt(x, z, 2.0f) || (std::abs(gx) == 2 && std::abs(gz) == 2)) continue;
            const Material& c = BAL[(gx + gz + 10) % 6];
            bo::box({ x, y, z }, { 6.5f, 6.0f, 6.5f }, c);
            bo::box({ x, y, z }, { 8.0f, 3.5f, 4.5f }, c);
            bo::box({ x, y, z }, { 4.5f, 3.5f, 8.0f }, c);
            bo::box({ x, y + 3.6f, z }, { 3.0f, 1.2f, 3.0f }, c);
            bo::slab(x, z, y - 7.5f, 3.4f, 3.4f, WOOD, 1.6f);                                 // 바구니 = 발판
            bo::box({ x - 1.5f, y - 5.0f, z }, { 0.15f, 4.0f, 0.15f }, STEEL);
            bo::box({ x + 1.5f, y - 5.0f, z }, { 0.15f, 4.0f, 0.15f }, STEEL);
        }

    // ---------- 유리 돔: 트러스, 천창, 계단식 돔 테 ----------
    for (float t : { -75.0f, -45.0f, -15.0f, 15.0f, 45.0f, 75.0f }) {
        longBox({ -bo::H, bo::TOP - 5.0f, t - 1.0f }, { bo::H, bo::TOP - 3.0f, t + 1.0f }, STEEL);
        longBox({ t - 1.0f, bo::TOP - 8.0f, -bo::H }, { t + 1.0f, bo::TOP - 6.0f, bo::H }, STEEL);
    }
    for (int gx = -2; gx <= 2; ++gx)
        for (int gz = -2; gz <= 2; ++gz) bo::box({ gx * 30.0f, bo::TOP - 1.0f, gz * 30.0f }, { 28.0f, 0.6f, 28.0f }, GLASS);
    for (glm::vec2 ring : { glm::vec2(80.0f, 142.0f), glm::vec2(58.0f, 160.0f) }) {
        float R = ring.x, y = ring.y;
        longBox({ -R, y - 1.0f, -R - 1.0f }, { R, y + 1.0f, -R + 1.0f }, STEEL);
        longBox({ -R, y - 1.0f, R - 1.0f }, { R, y + 1.0f, R + 1.0f }, STEEL);
        longBox({ -R - 1.0f, y - 1.0f, -R }, { -R + 1.0f, y + 1.0f, R }, STEEL);
        longBox({ R - 1.0f, y - 1.0f, -R }, { R + 1.0f, y + 1.0f, R }, STEEL);
        for (int s = 0; s < 4; ++s) bo::column(s & 1 ? R : -R, s & 2 ? R : -R, y + 1.0f, bo::TOP - 8.0f, 1.2f, STEEL);
    }
    bo::light({ 0.0f, bo::TOP - 12.0f, 40.0f }, { 1.4f, 1.6f, 2.0f }, 50.0f);
    bo::light({ 0.0f, bo::TOP - 12.0f, -40.0f }, { 1.4f, 1.6f, 2.0f }, 50.0f);

    // ---------- 천장 레일에 매달린 풍선 기구 (위 띠) ----------
    const float RR = 50.0f, RY = 150.0f;
    longBox({ -RR, RY - 0.8f, -RR - 0.8f }, { RR, RY + 0.8f, -RR + 0.8f }, GOLD);
    longBox({ -RR, RY - 0.8f, RR - 0.8f }, { RR, RY + 0.8f, RR + 0.8f }, GOLD);
    longBox({ -RR - 0.8f, RY - 0.8f, -RR }, { -RR + 0.8f, RY + 0.8f, RR }, GOLD);
    longBox({ RR - 0.8f, RY - 0.8f, -RR }, { RR + 0.8f, RY + 0.8f, RR }, GOLD);
    for (int s = 0; s < 4; ++s) bo::column(s & 1 ? RR : -RR, s & 2 ? RR : -RR, RY + 0.8f, bo::TOP - 8.0f, 0.6f, STEEL);
    for (int s = 0; s < 4; ++s)
        for (float u : { -30.0f, 0.0f, 30.0f }) {
            float x = s < 2 ? (s == 0 ? RR : -RR) : u, z = s < 2 ? u : (s == 2 ? RR : -RR);
            const Material& c = BAL[(s * 3 + (int)(u / 30.0f) + 1) % 6];
            bo::box({ x, RY - 7.0f, z }, { 0.3f, 14.0f, 0.3f }, STEEL);
            bo::box({ x, 133.0f, z }, { 6.0f, 6.5f, 6.0f }, c);
            bo::box({ x, 133.0f, z }, { 7.5f, 3.5f, 4.0f }, c);
            bo::slab(x, z, 125.3f, 3.4f, 3.4f, WOOD, 1.6f);
            bo::box({ x, 127.5f, z }, { 0.2f, 4.4f, 0.2f }, STEEL);
        }
    for (int s = 0; s < 4; ++s) bo::light({ s < 2 ? (s == 0 ? RR : -RR) : 0.0f, 138.0f, s < 2 ? 0.0f : (s == 2 ? RR : -RR) }, WARM, 35.0f);

    // ---------- 매달린 전망대 (위 띠의 발판) ----------
    for (int s = 0; s < 4; ++s) {
        float x = s & 1 ? 32.0f : -32.0f, z = s & 2 ? 32.0f : -32.0f;
        bo::slab(x, z, 108.0f, 12.0f, 12.0f, TILE, 1.0f);
        bo::box({ x, 108.6f, z + 5.8f }, { 12.0f, 1.2f, 0.3f }, GLASS);
        bo::column(x - 5.0f, z - 5.0f, 108.0f, bo::TOP - 6.0f, 0.5f, STEEL);
        bo::column(x + 5.0f, z + 5.0f, 108.0f, bo::TOP - 6.0f, 0.5f, STEEL);
    }
}

REGISTER_ROOM(RoomDef{ 23, "LOTTE WORLD", nullptr, build, nullptr, nullptr, STYLE_REAL });
