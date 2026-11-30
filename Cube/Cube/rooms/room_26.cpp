// 26번 칸: 도라에몽 집 (DORAEMON HOUSE) — 우리는 아주 작다. 노진구네 다다미방이 180m 거인의 방이 된다 (약 75배)
// 바닥 0~20m : 다다미와 테두리, 방석·쓰러진 만화책·연필·빵점 시험지·종이 뭉치·도라야키, 장난감 블록 계단
// 중간 20~80m: 둥근 밥상(26.4m), 의자(35m)와 책상(50m) 위 스탠드·연필꽂이·공책, 반쯤 열린 벽장(가운데 칸 60m = 도라에몽 잠자리),
//               책장(30·60·90m 칸), 분홍 어디로든 문(80m), 만화책 탑, 책가방, 떠 있는 대나무 헬리콥터
// 위 80m~    : 천장 둥근 형광등 고리(140m)와 끈, 벽장 윗칸(107·135m), 문틀 위 상인방(135m), 천장 반자틀
// 오르는 길  : ① 쓰러진 만화책 더미가 네 번 꺾이며 밥상 위로 (0 → 26.4)
//               ② 장난감 블록 꺾인 계단 → 의자 (35) → 의자 위 블록 계단 → 책상 (50)
#include "blockout.h"

static std::mt19937 roomRng;
static float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(roomRng); }

static const Material WOOD = bo::mat({ 0.70f, 0.48f, 0.28f }, TEX_PANEL, 8.0f);
static const Material DWOOD = bo::mat({ 0.44f, 0.28f, 0.16f }, TEX_PANEL, 8.0f);
static const Material EDGE = bo::mat({ 0.16f, 0.26f, 0.18f }, -1);
static const Material PAPER = bo::mat({ 0.96f, 0.93f, 0.84f }, -1);
static const Material DBLUE = bo::mat({ 0.10f, 0.55f, 0.92f }, -1);
static const Material PINKD = bo::mat({ 0.98f, 0.52f, 0.72f }, -1);
static const Material RED = bo::mat({ 0.90f, 0.20f, 0.18f }, -1);
static const Material YEL = bo::mat({ 1.0f, 0.85f, 0.20f }, -1);
static const Material WHITE = bo::mat({ 0.97f, 0.97f, 0.97f }, -1);
static const Material CUSHION = bo::mat({ 0.58f, 0.36f, 0.70f }, -1);
static const Material BROWN = bo::mat({ 0.64f, 0.38f, 0.16f }, -1);
static const Material GRAYM = bo::metal({ 0.72f, 0.72f, 0.74f });
static const Material LAMPG = bo::glow({ 1.0f, 0.97f, 0.88f }, 3.0f);
static const Material BOOKS[6] = { bo::mat({ 0.90f, 0.30f, 0.25f }, -1), bo::mat({ 0.25f, 0.55f, 0.90f }, -1), bo::mat({ 0.98f, 0.80f, 0.25f }, -1),
                                   bo::mat({ 0.35f, 0.75f, 0.40f }, -1), bo::mat({ 0.95f, 0.95f, 0.92f }, -1), bo::mat({ 0.80f, 0.45f, 0.80f }, -1) };
static const glm::vec3 WARM(2.2f, 2.0f, 1.6f);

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

// 꺾인 계단 (장난감 블록): (x, z) 에서 +x 로 10칸(5m) 오르고, 층참에서 z+w 줄로 옮겨 -x 로 되돌아온다. flights 번.
// flights 가 홀수면 끝 칸은 (x+9, y0+5*flights, z) 에서 +x 를 본다
static void switchback(float x, float z, float y0, int flights, float w) {
    for (int k = 0; k < flights; ++k) {
        bool fwd = (k % 2 == 0);
        float y = y0 + 5.0f * k;
        bo::stairs({ fwd ? x : x + 9.0f, y, z + (fwd ? 0.0f : w) }, { fwd ? 1.0f : -1.0f, 0.0f, 0.0f }, 10, 0.5f, 0.9f, w, k % 3 == 0 ? RED : (k % 3 == 1 ? YEL : DBLUE));
        if (k + 1 < flights) bo::slab(fwd ? x + 10.5f : x - 1.5f, z + w * 0.5f, y + 5.0f, 3.0f, w * 2.0f, BOOKS[(k + 3) % 6], 0.6f);
    }
}

// 쓰러진 만화책 더미: 한 권 두께 0.6, 길이 6, 권마다 1.2 씩 비켜 쌓여 계단이 된다 (끝 권의 먼 끝 = 1.2(n-1)+6)
static void bookRun(glm::vec3 from, glm::vec3 dir, int n, float w) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0.0f, dir.x));
    for (int i = 0; i < n; ++i) {
        glm::vec3 c = from + dir * (1.2f * i + 3.0f);
        bo::box({ c.x, from.y + 0.6f * i + 0.3f, c.z }, side * w + glm::abs(dir) * 6.0f + glm::vec3(0.0f, 0.6f, 0.0f), BOOKS[(i + (int)from.y) % 6]);
    }
}

static void build() {
    roomRng.seed(26u * 7919u + 7u);
    bo::shell({ 0.90f, 0.84f, 0.68f }, { 0.76f, 0.72f, 0.46f });

    // ---------- 다다미 테두리 ----------
    for (float x : { -45.0f, 45.0f }) longBox({ x - 0.8f, 0.0f, -bo::H }, { x + 0.8f, 0.15f, bo::H }, EDGE);
    for (float z : { -45.0f, 0.0f, 45.0f }) longBox({ -bo::H, 0.0f, z - 0.8f }, { bo::H, 0.15f, z + 0.8f }, EDGE);

    // ---------- 둥근 밥상 (윗면 26.4m) ----------
    const float TX = 26.0f, TZ = 22.0f, TT = 26.4f;
    bo::slab(TX, TZ, TT, 34.0f, 34.0f, WOOD, 2.0f);
    bo::slab(TX, TZ, TT, 40.0f, 26.0f, WOOD, 2.0f);
    bo::slab(TX, TZ, TT, 26.0f, 40.0f, WOOD, 2.0f);
    for (int s = 0; s < 4; ++s) bo::column(TX + (s & 1 ? 10.0f : -10.0f), TZ + (s & 2 ? 10.0f : -10.0f), 0.0f, TT - 2.0f, 3.0f, DWOOD);
    bo::box({ TX - 6.0f, TT + 4.0f, TZ + 4.0f }, { 6.0f, 8.0f, 6.0f }, WHITE);              // 찻잔
    bo::box({ TX - 6.0f, TT + 7.8f, TZ + 4.0f }, { 4.4f, 0.4f, 4.4f }, BROWN, false);
    bo::slab(TX + 6.0f, TZ - 4.0f, TT + 0.6f, 14.0f, 14.0f, WHITE, 0.6f);                     // 접시 + 도라야키 셋
    for (int k = 0; k < 3; ++k) {
        float x = TX + 3.0f + (k % 2) * 6.0f, z = TZ - 7.0f + k * 3.0f;
        bo::box({ x, TT + 1.5f, z }, { 6.0f, 1.0f, 6.0f }, BROWN);
        bo::box({ x, TT + 2.5f, z }, { 5.2f, 1.0f, 5.2f }, BROWN);
    }
    bo::light({ TX, TT + 10.0f, TZ }, WARM, 35.0f);

    // ① 쓰러진 만화책 더미: 네 번 꺾여 오르고(6.6m 씩) 마지막 줄이 밥상 동쪽 끝에 닿는다. 꺾이는 곳은 사전 더미
    {
        glm::vec3 p(41.0f, 0.0f, 30.0f);
        const glm::vec3 dirs[4] = { { 0.0f, 0.0f, -1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { -1.0f, 0.0f, 0.0f } };
        for (int r = 0; r < 4; ++r) {
            bookRun(p, dirs[r], 11, 7.0f);
            glm::vec3 next = p + dirs[r] * 21.0f;
            next.y = p.y + 6.6f;
            if (r < 3) {
                bo::span({ next.x - 3.5f, 0.0f, next.z - 3.5f }, { next.x + 3.5f, next.y - 0.4f, next.z + 3.5f }, DWOOD);
                bo::span({ next.x - 3.6f, next.y - 0.4f, next.z - 3.6f }, { next.x + 3.6f, next.y, next.z + 3.6f }, BOOKS[r]);
            }
            p = next;
        }
    }

    // ---------- 의자 (앉는 판 35m, 등받이 75m) ----------
    const float CXc = 40.0f, CZc = -30.0f;
    bo::slab(CXc, CZc, 35.0f, 26.0f, 26.0f, WOOD, 3.0f);
    for (int s = 0; s < 4; ++s) bo::column(CXc + (s & 1 ? 11.75f : -11.75f), CZc + (s & 2 ? 11.75f : -11.75f), 0.0f, 32.0f, 2.5f, DWOOD);
    bo::span({ CXc - 12.0f, 35.0f, CZc + 11.5f }, { CXc + 12.0f, 75.0f, CZc + 13.0f }, WOOD);
    bo::light({ CXc, 42.0f, CZc }, WARM, 30.0f);
    // ② 장난감 블록 계단: 바닥 → 의자 (끝 칸 x 27 에서 판 위로), 판 위 블록 계단 → 50m → 책상 앞 끝으로 잇는 판
    switchback(18.0f, -38.0f, 0.0f, 7, 3.0f);
    switchback(30.0f, -41.0f, 35.0f, 3, 3.0f);
    bo::slab(41.0f, -43.0f, 50.0f, 6.0f, 3.5f, BOOKS[1], 0.6f);

    // ---------- 책상 (윗면 50m, 오른쪽 서랍장, 위에 스탠드·연필꽂이·공책) ----------
    bo::span({ 10.0f, 48.0f, -84.0f }, { 80.0f, 50.0f, -44.0f }, WOOD);
    bo::column(12.0f, -46.0f, 0.0f, 48.0f, 3.0f, DWOOD);
    bo::column(12.0f, -82.0f, 0.0f, 48.0f, 3.0f, DWOOD);
    bo::span({ 56.0f, 0.0f, -84.0f }, { 80.0f, 48.0f, -44.0f }, WOOD);
    for (float y : { 12.0f, 24.0f, 36.0f }) {
        bo::span({ 56.5f, y - 0.3f, -44.0f }, { 79.5f, y + 0.3f, -43.7f }, DWOOD);
        bo::box({ 68.0f, y + 5.0f, -43.4f }, { 4.0f, 1.2f, 1.2f }, GRAYM);
    }
    bo::span({ 58.0f, 38.0f, -44.0f }, { 78.0f, 46.0f, -38.0f }, WOOD);                     // 반쯤 열린 맨 위 서랍 (타임머신 서랍)
    bo::box({ 68.0f, 42.0f, -37.6f }, { 4.0f, 1.2f, 1.2f }, GRAYM);
    bo::box({ 70.0f, 51.0f, -74.0f }, { 10.0f, 2.0f, 10.0f }, GRAYM);                       // 스탠드: 받침, 기둥, 팔, 갓
    bo::column(70.0f, -74.0f, 52.0f, 82.0f, 1.6f, GRAYM);
    bo::span({ 48.0f, 81.0f, -75.0f }, { 71.0f, 83.0f, -73.0f }, GRAYM);
    bo::span({ 42.0f, 76.0f, -79.0f }, { 54.0f, 81.0f, -69.0f }, GRAYM);
    bo::box({ 48.0f, 75.8f, -74.0f }, { 10.0f, 0.4f, 8.0f }, LAMPG, false);
    bo::light({ 48.0f, 72.0f, -74.0f }, WARM * 1.3f, 45.0f);
    bo::span({ 20.0f, 50.0f, -80.0f }, { 27.0f, 62.0f, -73.0f }, DBLUE);                    // 연필꽂이 + 연필
    for (int k = 0; k < 3; ++k) bo::box({ 21.5f + k * 2.0f, 66.0f, -76.5f + (k % 2) }, { 0.9f, 10.0f, 0.9f }, BOOKS[k]);
    bo::slab(36.0f, -62.0f, 50.8f, 22.0f, 15.0f, PAPER, 0.8f);                             // 공책
    bo::box({ 30.0f, 51.8f, -52.0f }, { 5.0f, 2.0f, 2.5f }, PINKD);                          // 지우개
    for (int k = 0; k < 3; ++k) bo::box({ 45.0f + k * 0.8f, 50.9f + k * 1.8f, -78.0f + k * 0.6f }, { 12.0f, 1.8f, 16.0f }, BOOKS[k + 2]);

    // ---------- 벽장 (오시이레): 서쪽 벽에서 4m 떨어진 큰 장, 남쪽 반은 열려 있다 ----------
    const float KX0 = -86.0f, KX1 = -50.0f, KZ0 = -60.0f, KZ1 = 20.0f;
    bo::span({ KX0, 0.0f, KZ0 }, { KX0 + 2.0f, 135.0f, KZ1 }, WOOD);
    bo::span({ KX0, 0.0f, KZ0 }, { KX1, 135.0f, KZ0 + 2.0f }, WOOD);
    bo::span({ KX0, 0.0f, KZ1 - 2.0f }, { KX1, 135.0f, KZ1 }, WOOD);
    for (float y : { 60.0f, 107.0f, 135.0f }) bo::span({ KX0, y - 2.0f, KZ0 }, { KX1, y, KZ1 }, WOOD);   // 가운데 칸, 윗칸(덴부쿠로), 지붕
    bo::span({ KX1 - 1.0f, 0.0f, -19.0f }, { KX1, 105.0f, KZ1 - 2.0f }, PAPER);              // 닫힌 미닫이 한 짝
    bo::span({ KX1 - 2.2f, 0.0f, -21.0f }, { KX1 - 1.2f, 105.0f, KZ1 - 2.0f }, PAPER);       // 그 뒤로 밀어 둔 한 짝
    for (float z : { -10.0f, 0.0f, 10.0f }) bo::box({ KX1 + 0.05f, 52.0f, z }, { 0.1f, 104.0f, 0.6f }, DWOOD, false);
    bo::span({ KX1 - 1.0f, 107.0f, KZ0 + 2.0f }, { KX1, 133.0f, KZ1 - 2.0f }, PAPER);        // 윗칸 문 (닫힘)
    bo::span({ -84.0f, 60.0f, -57.0f }, { -54.0f, 63.0f, -27.0f }, WHITE);                   // 도라에몽 이불·베개
    bo::span({ -82.0f, 63.0f, -55.0f }, { -74.0f, 67.0f, -46.0f }, DBLUE);
    bo::span({ -84.0f, 63.0f, -40.0f }, { -56.0f, 64.5f, -28.0f }, PINKD);
    for (int k = 0; k < 4; ++k) bo::span({ -84.0f, k * 8.0f, -57.0f + k }, { -60.0f + k * 2.0f, k * 8.0f + 7.0f, -30.0f - k }, k % 2 ? WHITE : CUSHION);   // 아래 칸 이불 더미
    bo::light({ -60.0f, 75.0f, -40.0f }, { 1.6f, 1.8f, 2.4f }, 35.0f);
    bo::light({ -58.0f, 20.0f, -40.0f }, WARM, 30.0f);

    // ---------- 책장 (북쪽 벽에서 떨어져 선다, 칸 30m 씩) ----------
    const float BX0 = -40.0f, BX1 = 10.0f, BZ0 = 66.0f, BZ1 = 84.0f;
    bo::span({ BX0, 0.0f, BZ0 }, { BX0 + 2.0f, 121.5f, BZ1 }, DWOOD);
    bo::span({ BX1 - 2.0f, 0.0f, BZ0 }, { BX1, 121.5f, BZ1 }, DWOOD);
    bo::span({ BX0, 0.0f, BZ1 - 1.0f }, { BX1, 121.5f, BZ1 }, DWOOD);
    int bookIdx = 0;
    for (int sh = 0; sh < 5; ++sh) {
        float y = sh * 30.0f;
        bo::span({ BX0, y, BZ0 }, { BX1, y + 1.5f, BZ1 }, DWOOD);
        if (sh == 4) break;
        for (float x = BX0 + 2.5f; x < BX1 - 4.0f;) {
            float w = rnd(2.0f, 4.0f), h = rnd(18.0f, 26.0f);
            bo::box({ x + w * 0.5f, y + 1.5f + h * 0.5f, BZ0 + 9.0f }, { w - 0.2f, h, 14.0f }, BOOKS[bookIdx++ % 6]);
            x += w + (rnd(0.0f, 1.0f) < 0.15f ? 5.0f : 0.0f);
        }
    }
    bo::light({ -15.0f, 45.0f, 60.0f }, WARM, 35.0f);
    bo::light({ -15.0f, 105.0f, 60.0f }, WARM, 35.0f);

    // ---------- 어디로든 문 (분홍 문틀 80m, 문짝은 -z 로 활짝 열림, 문 안은 다른 곳의 빛) ----------
    const float DZ = 45.0f;
    bo::span({ -37.0f, 0.0f, DZ - 1.5f }, { -34.0f, 80.0f, DZ + 1.5f }, PINKD);
    bo::span({ -6.0f, 0.0f, DZ - 1.5f }, { -3.0f, 80.0f, DZ + 1.5f }, PINKD);
    bo::span({ -37.0f, 77.0f, DZ - 1.5f }, { -3.0f, 80.0f, DZ + 1.5f }, PINKD);
    bo::span({ -38.0f, 0.0f, DZ - 2.5f }, { -2.0f, 1.0f, DZ + 2.5f }, PINKD);
    bo::span({ -5.0f, 1.0f, DZ - 29.0f }, { -3.0f, 77.0f, DZ - 1.5f }, PINKD);
    bo::box({ -5.6f, 38.0f, DZ - 25.0f }, { 1.2f, 2.5f, 2.5f }, YEL);
    bo::box({ -20.0f, 39.0f, DZ }, { 28.0f, 76.0f, 0.2f }, bo::glow({ 0.55f, 0.85f, 1.0f }, 1.6f), false);
    bo::light({ -20.0f, 30.0f, DZ - 4.0f }, { 1.2f, 1.8f, 2.6f }, 35.0f);
    bo::light({ -20.0f, 30.0f, DZ + 4.0f }, { 1.2f, 1.8f, 2.6f }, 35.0f);

    // ---------- 만화책 탑 (북동쪽 구석, 60m), 책가방 (남서쪽) ----------
    for (int k = 0; k < 25; ++k)
        bo::box({ 70.0f + rnd(-1.5f, 1.5f), 1.2f + k * 2.4f, 68.0f + rnd(-1.5f, 1.5f) }, { 13.0f, 2.4f, 18.0f }, BOOKS[k % 6]);
    bo::light({ 70.0f, 64.0f, 60.0f }, WARM, 30.0f);
    bo::span({ -42.0f, 0.0f, -82.0f }, { -18.0f, 30.0f, -64.0f }, RED);
    bo::span({ -42.5f, 18.0f, -64.0f }, { -17.5f, 31.0f, -62.0f }, RED);
    bo::span({ -42.5f, 30.0f, -82.5f }, { -17.5f, 31.5f, -62.0f }, RED);
    bo::box({ -30.0f, 22.0f, -61.6f }, { 3.0f, 3.0f, 0.6f }, YEL);
    bo::light({ -30.0f, 36.0f, -72.0f }, WARM, 25.0f);

    // ---------- 바닥: 방석, 만화책, 연필, 빵점 시험지, 종이 뭉치, 도라야키 (가구 자리는 피해서) ----------
    const glm::vec4 keep[9] = { { TX, TZ, 22.0f, 22.0f }, { 52.0f, 18.0f, 16.0f, 16.0f }, { 40.0f, -30.0f, 25.0f, 15.0f }, { 45.0f, -64.0f, 37.0f, 22.0f },
                                { -68.0f, -20.0f, 20.0f, 42.0f }, { -15.0f, 75.0f, 27.0f, 11.0f }, { -20.0f, 30.0f, 20.0f, 17.0f },
                                { 70.0f, 68.0f, 9.0f, 11.0f }, { -30.0f, -72.0f, 14.0f, 12.0f } };
    auto spot = [&](float r, glm::vec2& out) {
        for (int t = 0; t < 40; ++t) {
            out = { rnd(-82.0f, 82.0f), rnd(-82.0f, 82.0f) };
            bool ok = !(fabsf(out.x) < 9.0f + r && fabsf(out.y) < 9.0f + r);
            for (const glm::vec4& k : keep)
                if (fabsf(out.x - k.x) < k.z + r && fabsf(out.y - k.y) < k.w + r) ok = false;
            if (ok) return true;
        }
        return false;
    };
    bo::box({ -18.0f, 1.0f, -18.0f }, { 14.0f, 2.0f, 14.0f }, CUSHION);                    // 싸움 자리 안 엄폐물
    bo::box({ 16.0f, 1.0f, -4.0f }, { 12.0f, 2.0f, 12.0f }, YEL);
    bo::box({ -14.0f, 0.5f, 12.0f }, { 12.0f, 1.0f, 17.0f }, BOOKS[0]);
    bo::box({ -13.0f, 1.5f, 13.0f }, { 12.0f, 1.0f, 17.0f }, BOOKS[1]);
    bo::box({ 4.0f, 0.4f, -20.0f }, { 18.0f, 0.8f, 0.8f }, YEL);
    bo::box({ 22.0f, 1.25f, -16.0f }, { 2.5f, 2.5f, 2.5f }, WHITE);
    glm::vec2 p;
    for (int k = 0; k < 28; ++k) {
        int kind = k % 5;
        if (!spot(kind == 3 ? 10.0f : 7.0f, p)) continue;
        bool ax = k % 2 == 0;
        if (kind == 0) bo::box({ p.x, 1.5f, p.y }, { 22.0f, 3.0f, 22.0f }, k % 3 ? CUSHION : PINKD);                      // 방석
        else if (kind == 1)                                                                                                 // 만화책 무더기
            for (int b = 0; b < 3; ++b) bo::box({ p.x + b * 1.5f, 0.5f + b, p.y - b * 1.0f }, ax ? glm::vec3(17.0f, 1.0f, 12.0f) : glm::vec3(12.0f, 1.0f, 17.0f), BOOKS[(k + b) % 6]);
        else if (kind == 2) {                                                                                               // 연필
            bo::box({ p.x, 0.5f, p.y }, ax ? glm::vec3(18.0f, 1.0f, 1.0f) : glm::vec3(1.0f, 1.0f, 18.0f), YEL);
            bo::box({ p.x + (ax ? 9.6f : 0.0f), 0.5f, p.y + (ax ? 0.0f : 9.6f) }, glm::vec3(1.2f, 0.6f, 1.2f), BROWN);
        } else if (kind == 3) {                                                                                             // 빵점 시험지 + 종이 뭉치
            bo::box({ p.x, 0.05f, p.y }, { 15.0f, 0.1f, 21.0f }, PAPER, false);
            bo::box({ p.x + 4.0f, 0.12f, p.y - 6.0f }, { 3.0f, 0.04f, 3.0f }, bo::glow({ 1.0f, 0.2f, 0.2f }, 1.5f), false);
            bo::box({ p.x - 9.0f, 1.25f, p.y + 9.0f }, glm::vec3(2.5f), WHITE);
            bo::box({ p.x + 10.0f, 1.0f, p.y + 4.0f }, glm::vec3(2.0f), WHITE);
        } else {                                                                                                            // 도라야키
            bo::box({ p.x, 0.6f, p.y }, { 6.0f, 1.2f, 6.0f }, BROWN);
            bo::box({ p.x, 1.6f, p.y }, { 5.2f, 0.8f, 5.2f }, BROWN);
        }
    }
    for (int s = 0; s < 4; ++s) bo::light({ s & 1 ? 55.0f : -55.0f, 10.0f, s & 2 ? 40.0f : -40.0f }, WARM, 40.0f);

    // ---------- 떠 있는 대나무 헬리콥터 (중간 띠 발판) ----------
    for (int k = 0, placed = 0; k < 200 && placed < 10; ++k) {
        float y = rnd(40.0f, 95.0f);
        if (!spot(6.0f, p)) continue;
        bo::box({ p.x, y - 1.5f, p.y }, { 6.0f, 3.0f, 6.0f }, YEL);
        bo::column(p.x, p.y, y, y + 5.0f, 0.6f, YEL);
        bo::box({ p.x, y + 5.2f, p.y }, { 16.0f, 0.4f, 1.4f }, YEL);
        bo::box({ p.x, y + 5.6f, p.y }, { 1.4f, 0.4f, 16.0f }, YEL);
        if (placed % 4 == 0) bo::light({ p.x, y - 4.0f, p.y }, { 2.2f, 2.0f, 1.0f }, 25.0f);
        ++placed;
    }

    // ---------- 위 띠: 둥근 형광등 고리 + 끈, 천장 반자틀, 벽 둘레 상인방 ----------
    const float LY = 140.0f;
    bo::span({ -20.0f, LY - 2.0f, -20.0f }, { 20.0f, LY + 2.0f, -15.0f }, WHITE);
    bo::span({ -20.0f, LY - 2.0f, 15.0f }, { 20.0f, LY + 2.0f, 20.0f }, WHITE);
    bo::span({ -20.0f, LY - 2.0f, -15.0f }, { -15.0f, LY + 2.0f, 15.0f }, WHITE);
    bo::span({ 15.0f, LY - 2.0f, -15.0f }, { 20.0f, LY + 2.0f, 15.0f }, WHITE);
    bo::span({ -19.0f, LY - 2.4f, -19.0f }, { 19.0f, LY - 2.0f, -16.0f }, LAMPG, false);
    bo::span({ -19.0f, LY - 2.4f, 16.0f }, { 19.0f, LY - 2.0f, 19.0f }, LAMPG, false);
    bo::span({ -5.0f, LY + 2.0f, -5.0f }, { 5.0f, LY + 6.0f, 5.0f }, WHITE);
    for (int s = 0; s < 4; ++s) bo::column(s & 1 ? 17.5f : -17.5f, s & 2 ? 17.5f : -17.5f, LY + 2.0f, bo::TOP, 0.5f, GRAYM);
    bo::box({ 17.5f, (LY - 2.0f + 100.0f) * 0.5f, 0.0f }, { 0.4f, LY - 2.0f - 100.0f, 0.4f }, PAPER);   // 끈 + 손잡이
    bo::box({ 17.5f, 98.5f, 0.0f }, { 2.0f, 3.0f, 2.0f }, DBLUE);
    bo::light({ 0.0f, LY - 8.0f, 15.0f }, WARM * 1.4f, 60.0f);
    bo::light({ 0.0f, LY - 8.0f, -15.0f }, WARM * 1.4f, 60.0f);
    for (float z = -82.5f; z <= 83.0f; z += 15.0f) longBox({ -bo::H, bo::TOP - 1.5f, z - 0.6f }, { bo::H, bo::TOP, z + 0.6f }, DWOOD);
    longBox({ -bo::H, 133.0f, -bo::H }, { bo::H, 135.0f, -bo::H + 2.0f }, DWOOD);
    longBox({ -bo::H, 133.0f, bo::H - 2.0f }, { bo::H, 135.0f, bo::H }, DWOOD);
    longBox({ -bo::H, 133.0f, -bo::H }, { -bo::H + 2.0f, 135.0f, bo::H }, DWOOD);
    longBox({ bo::H - 2.0f, 133.0f, -bo::H }, { bo::H, 135.0f, bo::H }, DWOOD);
}

REGISTER_ROOM(RoomDef{ 26, "DORAEMON HOUSE", nullptr, build, nullptr, nullptr, STYLE_TOON });
