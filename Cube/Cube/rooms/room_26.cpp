// 26번 칸: 진구의 방 (도라에몽) — 닫힌 방. 4.5첩 다다미방(실제 2.7m 정사각형)을 약 66배로: 플레이어 1.8m = 실제 2.7cm 소인
// 설계·출처·크기표: assets/rooms/26/LAYOUT.md, 그림: assets/rooms/26/concept.svg
// 축: +z 벽 = 창(초록 커튼) + 책상, +x 벽 = 벽장(오시이레, 가운데 칸 = 도라에몽 잠자리), -x 벽 = 책장, -z 벽 = 미닫이 출입문
// 높이: 밥상 22, 의자 25, 책상 45, 벽장 가운데 칸 54, 창 52~116, 나게시 118~124, 책장 120, 덴부쿠로 124~152, 전등 148~160, 천장 179.4
// 걸어 오르는 길: ① 만화책 계단 (바닥 → 밥상 22)  ② 장난감 블록 꺾인 계단 (바닥 → 의자 25 → 책상 45)
#include "blockout.h"

static std::mt19937 roomRng;
static float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(roomRng); }

static const float H = bo::H, TOP = bo::TOP;
static const Material WALL = bo::mat({ 0.85f, 0.72f, 0.49f }, TEX_CONCRETE, 3.0f, 0.05f, 8.0f);   // 흙벽 베이지
static const Material WOOD = bo::mat({ 0.66f, 0.44f, 0.23f }, TEX_PANEL, 8.0f);                     // 기둥·나게시
static const Material DWOOD = bo::mat({ 0.43f, 0.27f, 0.14f }, TEX_PANEL, 8.0f);
static const Material CEILW = bo::mat({ 0.79f, 0.60f, 0.36f }, TEX_PANEL, 20.0f);
static const Material TAT = bo::mat({ 0.72f, 0.72f, 0.40f }, TEX_PANEL, 4.0f, 0.05f, 8.0f);        // 다다미 (누런 연두)
static const Material TATE = bo::mat({ 0.18f, 0.23f, 0.16f }, -1);                                  // 다다미 가장자리 천
static const Material FUS = bo::mat({ 0.94f, 0.89f, 0.77f }, -1);                                   // 후스마 크림
static const Material FUSB = bo::mat({ 0.81f, 0.35f, 0.23f }, -1);                                  // 후스마 아래 붉은 띠
static const Material DESK = bo::mat({ 0.89f, 0.71f, 0.42f }, TEX_PANEL, 10.0f);                     // 연한 원목
static const Material GREEN = bo::mat({ 0.25f, 0.71f, 0.30f }, -1);
static const Material CURT = bo::mat({ 0.24f, 0.62f, 0.23f }, -1);
static const Material BLUE = bo::mat({ 0.18f, 0.56f, 0.85f }, -1);
static const Material WHITE = bo::mat({ 0.96f, 0.96f, 0.94f }, -1);
static const Material PAPER = bo::mat({ 0.98f, 0.97f, 0.93f }, -1);
static const Material FUTON = bo::mat({ 0.96f, 0.92f, 0.82f }, -1);
static const Material PILLOW = bo::mat({ 0.35f, 0.42f, 0.56f }, -1);
static const Material CUSH = bo::mat({ 0.49f, 0.35f, 0.66f }, -1);
static const Material CUSH2 = bo::mat({ 0.78f, 0.29f, 0.42f }, -1);
static const Material BROWN = bo::mat({ 0.55f, 0.30f, 0.12f }, -1);
static const Material YEL = bo::mat({ 0.94f, 0.75f, 0.25f }, -1);
static const Material RED = bo::mat({ 0.88f, 0.29f, 0.23f }, -1);
static const Material BLACK = bo::mat({ 0.10f, 0.10f, 0.12f }, -1, 6.0f, 0.4f, 32.0f);
static const Material GRAYM = bo::metal({ 0.62f, 0.62f, 0.66f });
static const Material HALL = bo::mat({ 0.10f, 0.08f, 0.06f }, -1);                                 // 열린 문 너머 어두운 복도
static const Material SKY = bo::glow({ 1.0f, 0.97f, 0.88f }, 2.2f);                                 // 창 밖 오후 하늘
static const Material LAMPG = bo::glow({ 1.0f, 0.98f, 0.92f }, 3.0f);
static const Material TUNNEL = bo::glow({ 0.62f, 0.35f, 0.95f }, 2.0f);                            // 타임머신 서랍 속
static const Material BOOKS[6] = { bo::mat({ 0.88f, 0.29f, 0.23f }, -1), bo::mat({ 0.18f, 0.56f, 0.85f }, -1), bo::mat({ 0.94f, 0.75f, 0.25f }, -1),
                                   bo::mat({ 0.25f, 0.71f, 0.30f }, -1), bo::mat({ 0.97f, 0.97f, 0.95f }, -1), bo::mat({ 0.69f, 0.42f, 0.75f }, -1) };
static const glm::vec3 SUN(2.4f, 2.2f, 1.8f), WARM(2.0f, 1.8f, 1.4f);

// 긴 상자는 조각내 둔다: 포털 자리에 걸린 조각만 빠진다 (a, b = 두 모서리)
static void longBox(glm::vec3 a, glm::vec3 b, const Material& m, float piece = 30.0f, bool solid = true) {
    glm::vec3 d = b - a;
    int ax = (fabsf(d.x) >= fabsf(d.y) && fabsf(d.x) >= fabsf(d.z)) ? 0 : (fabsf(d.y) >= fabsf(d.z) ? 1 : 2);
    int n = std::max(1, (int)ceilf(fabsf(d[ax]) / piece));
    for (int i = 0; i < n; ++i) {
        glm::vec3 p = a, q = b;
        p[ax] = a[ax] + d[ax] * i / n;
        q[ax] = a[ax] + d[ax] * (i + 1) / n;
        bo::span(p, q, m, solid);
    }
}

// 면 하나를 덮는 얇은 판 (그림 전용). 면 가운데 16m 는 포털 자리라 비운다.
// n = 면 법선 축(0 x, 1 y, 2 z), at = 판이 붙는 면 위치, out = 두께를 쌓을 쪽(+1/-1, 방 안쪽), (a0..a1, b0..b1) = 나머지 두 축 범위, (ca, cb) = 구멍 가운데
static void facePlate(int n, float at, float out, float a0, float a1, float b0, float b1, float ca, float cb, const Material& m, float t = 0.4f) {
    int ia = (n + 1) % 3, ib = (n + 2) % 3;
    auto rect = [&](float p0, float p1, float q0, float q1) {
        if (p1 - p0 < 0.1f || q1 - q0 < 0.1f) return;
        glm::vec3 c, s;
        c[n] = at + out * t * 0.5f; s[n] = t;
        c[ia] = (p0 + p1) * 0.5f; s[ia] = p1 - p0;
        c[ib] = (q0 + q1) * 0.5f; s[ib] = q1 - q0;
        addBox(c, s, m, false);
    };
    const float r = 8.0f;
    rect(a0, a1, b0, cb - r);
    rect(a0, a1, cb + r, b1);
    rect(a0, ca - r, cb - r, cb + r);
    rect(ca + r, a1, cb - r, cb + r);
}

// 꺾인 계단 (장난감 블록): (x, z) 에서 +x 로 10칸(5m) 오르고, 층참에서 z+w 줄로 옮겨 -x 로 되돌아온다. flights 번.
// flights 가 홀수면 끝 칸은 (x+9, y0+5*flights, z) 에서 +x, 짝수면 (x, y0+5*flights, z+w) 에서 -x 를 본다
static void switchback(float x, float z, float y0, int flights, float w) {
    for (int k = 0; k < flights; ++k) {
        bool fwd = (k % 2 == 0);
        float y = y0 + 5.0f * k;
        bo::stairs({ fwd ? x : x + 9.0f, y, z + (fwd ? 0.0f : w) }, { fwd ? 1.0f : -1.0f, 0.0f, 0.0f }, 10, 0.5f, 0.9f, w, k % 3 == 0 ? RED : (k % 3 == 1 ? YEL : BLUE));
        if (k + 1 < flights) bo::slab(fwd ? x + 10.5f : x - 1.5f, z + w * 0.5f, y + 5.0f, 3.0f, w * 2.0f, BOOKS[(k + 3) % 6], 0.6f);
    }
}

// 만화책 계단: 한 권 = 한 칸 (0.5m 오르고 0.9m 나아감), 권마다 색이 다르다
static void bookStairs(glm::vec3 from, glm::vec3 dir, int n, float w) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0.0f, dir.x));
    for (int i = 0; i < n; ++i) {
        glm::vec3 c = from + dir * (0.9f * i + 0.45f);
        float top = from.y + 0.5f * (i + 1);
        bo::box({ c.x, top - 0.25f, c.z }, side * (w + ((i * 5) % 3) * 0.6f) + glm::abs(dir) * 0.9f + glm::vec3(0.0f, 0.5f, 0.0f), BOOKS[(i * 7 + 3) % 6]);
        float base = from.y + 0.5f * i;   // 바닥부터 채운 책 더미
        if (base > 0.0f) bo::box({ c.x, base * 0.5f, c.z }, side * w + glm::abs(dir) * 0.9f + glm::vec3(0.0f, base, 0.0f), BOOKS[(i * 3) % 6]);
    }
}

static void build() {
    roomRng.seed(26u * 7919u + 11u);
    addRoomShell({ 0.85f, 0.72f, 0.49f }, { 0.72f, 0.72f, 0.40f });   // 닫힌 방: 벽 다섯 면 + 바닥. 천장은 엔진이 안 그리므로 아래에서 판으로 덮는다

    // ---------- 면 덮개: 흙벽 넷, 나무 천장 (외벽은 면마다 색이 섞여 있어 덮는다) ----------
    facePlate(0, H, -1.0f, 0.0f, TOP, -H, H, ROOM_HALF, 0.0f, WALL);     // +x (a = y, b = z)
    facePlate(0, -H, 1.0f, 0.0f, TOP, -H, H, ROOM_HALF, 0.0f, WALL);   // -x
    facePlate(2, H, -1.0f, -H, H, 0.0f, TOP, 0.0f, ROOM_HALF, WALL);     // +z (a = x, b = y)
    facePlate(2, -H, 1.0f, -H, H, 0.0f, TOP, 0.0f, ROOM_HALF, WALL);   // -z
    facePlate(1, TOP - 1.5f, 1.0f, -H, H, -H, H, 0.0f, 0.0f, CEILW, 1.5f);   // 천장 (a = z, b = x). 단단하지 않은 판: 그림자는 막는다
    for (float x = -80.0f; x <= 81.0f; x += 20.0f)                                                     // 천장 살 (사오부치)
        if (fabsf(x) > 9.0f) longBox({ x - 1.0f, TOP - 4.0f, -H }, { x + 1.0f, TOP - 1.5f, H }, DWOOD);

    // ---------- 바닥: 4.5첩 (가운데 반 장 + 바람개비 넷), 다다미 가장자리 천 ----------
    const float t = 29.9f;
    struct Mat4 { float x0, z0, x1, z1; bool alongX; };
    const Mat4 mats[5] = { { -H, -H, t, -t, true }, { t, -H, H, t, false }, { -t, t, H, H, true }, { -H, -t, -t, H, false }, { -t, -t, t, t, true } };
    for (int i = 0; i < 5; ++i) {
        const Mat4& m = mats[i];
        Material tm = TAT;
        tm.color *= 0.95f + 0.025f * i;
        if (i == 4) facePlate(1, 0.0f, 1.0f, -t, t, -t, t, 0.0f, 0.0f, tm, 0.06f);     // 가운데 반 장: 포털 자리를 비운다 (판은 바닥 위로 0.06)
        else addBox({ (m.x0 + m.x1) * 0.5f, 0.03f, (m.z0 + m.z1) * 0.5f }, { m.x1 - m.x0, 0.06f, m.z1 - m.z0 }, tm, false);
        if (m.alongX) {
            longBox({ m.x0, 0.0f, m.z0 }, { m.x1, 0.3f, m.z0 + 1.8f }, TATE);
            longBox({ m.x0, 0.0f, m.z1 - 1.8f }, { m.x1, 0.3f, m.z1 }, TATE);
        } else {
            longBox({ m.x0, 0.0f, m.z0 }, { m.x0 + 1.8f, 0.3f, m.z1 }, TATE);
            longBox({ m.x1 - 1.8f, 0.0f, m.z0 }, { m.x1, 0.3f, m.z1 }, TATE);
        }
    }

    // ---------- 뼈대: 네 모서리 기둥, 나게시(118~124), 걸레받이 ----------
    for (int s = 0; s < 4; ++s) bo::column(s & 1 ? H - 4.0f : -H + 4.0f, s & 2 ? H - 4.0f : -H + 4.0f, 0.0f, TOP - 1.5f, 8.0f, WOOD);
    longBox({ -H, 118.0f, H - 3.0f }, { H, 124.0f, H }, WOOD);
    longBox({ -H, 118.0f, -H }, { H, 124.0f, -H + 3.0f }, WOOD);
    longBox({ -H, 118.0f, -H }, { -H + 3.0f, 124.0f, H }, WOOD);
    longBox({ H - 3.0f, 118.0f, -H }, { H, 124.0f, H }, WOOD);
    longBox({ -H, 0.0f, H - 1.5f }, { H, 5.0f, H }, DWOOD);
    longBox({ -H, 0.0f, -H }, { -H + 1.5f, 5.0f, H }, DWOOD);
    longBox({ -H, 0.0f, -H }, { H, 5.0f, -H + 1.5f }, DWOOD);

    // ---------- +z 벽: 창 (x -62~42, 높이 52~116) + 창틀 + 초록 커튼 ----------
    addBox({ -10.0f, 84.0f, H - 0.7f }, { 104.0f, 64.0f, 0.4f }, SKY, false);
    for (float x : { -62.0f, -10.0f, 42.0f }) bo::span({ x - 2.2f, 50.0f, H - 3.0f }, { x + 2.2f, 118.0f, H }, WOOD);
    longBox({ -64.0f, 48.0f, H - 4.0f }, { 44.0f, 52.0f, H }, WOOD);                 // 창턱 (52, 디딜 수 있다)
    longBox({ -64.0f, 82.0f, H - 3.0f }, { 44.0f, 86.0f, H }, WOOD);
    longBox({ -64.0f, 114.0f, H - 3.0f }, { 44.0f, 118.0f, H }, WOOD);
    for (float c0 : { -76.0f, 38.0f })
        for (int k = 0; k < 4; ++k) {
            Material cm = CURT;
            cm.color *= 0.85f + 0.12f * (k % 2);
            bo::span({ c0 + k * 4.0f, 46.0f, H - 7.0f + (k % 2) * 2.0f }, { c0 + k * 4.0f + 4.0f, 124.0f, H - 3.0f + (k % 2) * 2.0f }, cm);
        }
    longBox({ -80.0f, 124.0f, H - 5.0f }, { 58.0f, 127.0f, H - 2.0f }, DWOOD);      // 커튼 레일
    for (float x : { -50.0f, -10.0f, 30.0f }) bo::light({ x, 90.0f, H - 14.0f }, SUN, 55.0f);
    bo::light({ -10.0f, 20.0f, 40.0f }, SUN * 0.7f, 50.0f);                          // 창 앞 바닥 햇빛 웅덩이

    // ---------- 책상 (윗면 45, x -48~26, z 46~88, 오른쪽 서랍 3단, 가운데 서랍 = 반쯤 열린 타임머신 서랍) ----------
    const float DT = 45.0f;
    bo::span({ -48.0f, DT - 2.5f, 46.0f }, { 26.0f, DT, 88.0f }, DESK);
    bo::span({ -48.0f, 0.0f, 48.0f }, { -44.0f, DT - 2.5f, 52.0f }, DESK);
    bo::span({ -48.0f, 0.0f, 82.0f }, { -44.0f, DT - 2.5f, 86.0f }, DESK);
    bo::span({ -48.0f, 0.0f, 84.0f }, { -2.0f, 30.0f, 86.0f }, DESK);                 // 뒤판
    bo::span({ 0.0f, 0.0f, 46.0f }, { 26.0f, DT - 2.5f, 88.0f }, DESK);
    Material dfront = DESK;
    dfront.color *= 0.9f;
    for (float y0 : { 2.0f, 15.5f, 29.0f }) {
        bo::box({ 13.0f, y0 + 6.0f, 45.6f }, { 23.0f, 12.0f, 0.8f }, dfront, false);
        bo::box({ 13.0f, y0 + 6.0f, 45.0f }, { 6.0f, 1.0f, 1.0f }, GRAYM, false);
    }
    // 타임머신 서랍: 책상 아래로 18m 끌려 나와 있다 (바닥판 위에 설 수 있고, 안에서 보랏빛)
    bo::span({ -44.0f, 36.0f, 28.0f }, { -2.0f, 37.0f, 64.0f }, DESK);
    bo::span({ -44.0f, 37.0f, 28.0f }, { -42.0f, 42.0f, 64.0f }, DESK);
    bo::span({ -4.0f, 37.0f, 28.0f }, { -2.0f, 42.0f, 64.0f }, DESK);
    bo::span({ -44.0f, 37.0f, 28.0f }, { -2.0f, 42.0f, 29.5f }, dfront);
    bo::box({ -23.0f, 39.5f, 27.6f }, { 6.0f, 1.0f, 0.8f }, GRAYM, false);
    bo::box({ -23.0f, 37.05f, 46.0f }, { 38.0f, 0.1f, 32.0f }, TUNNEL, false);
    bo::light({ -23.0f, 39.0f, 40.0f }, { 1.4f, 0.8f, 2.4f }, 30.0f);
    // 책상 위: 파란 스탠드 (받침, 기둥, 팔, 갓), 책, 연필꽂이, 공책
    bo::span({ -36.0f, DT, 70.0f }, { -24.0f, DT + 2.0f, 82.0f }, BLUE);
    bo::span({ -31.5f, DT + 2.0f, 74.5f }, { -28.5f, DT + 26.0f, 77.5f }, BLUE);
    bo::span({ -44.0f, DT + 26.0f, 70.0f }, { -8.0f, DT + 28.5f, 84.0f }, BLUE);
    bo::box({ -26.0f, DT + 25.8f, 77.0f }, { 30.0f, 0.4f, 10.0f }, LAMPG, false);
    bo::light({ -26.0f, DT + 18.0f, 74.0f }, WARM * 1.2f, 40.0f);
    for (int k = 0; k < 5; ++k) bo::span({ 8.0f + k * 3.0f, DT, 72.0f }, { 10.6f + k * 3.0f, DT + 18.0f - (k % 2) * 3.0f, 86.0f }, BOOKS[k]);
    bo::span({ -6.0f, DT, 74.0f }, { 2.0f, DT + 10.0f, 82.0f }, RED);
    for (int k = 0; k < 3; ++k) bo::box({ -4.5f + k * 2.5f, DT + 14.0f, 77.0f + (k % 2) * 2.0f }, { 0.8f, 9.0f, 0.8f }, k == 1 ? BLUE : YEL);
    bo::slab(-14.0f, 58.0f, DT + 0.6f, 20.0f, 14.0f, PAPER, 0.6f);

    // ---------- 의자 (좌판 25, 등판 54, 초록, 회색 기둥 + 다리 넷). 책상에서 빼 둔 자리: 열린 서랍(36~42)이 좌판 위로 나와 있다 ----------
    bo::span({ -28.0f, 21.0f, 10.0f }, { 2.0f, 25.0f, 36.0f }, GREEN);
    bo::span({ -26.0f, 25.0f, 8.0f }, { 0.0f, 54.0f, 11.0f }, GREEN);
    bo::box({ -13.0f, 45.0f, 7.6f }, { 20.0f, 11.0f, 0.6f }, WHITE, false);
    bo::column(-13.0f, 23.0f, 2.5f, 21.0f, 4.0f, GRAYM);
    bo::span({ -27.0f, 0.0f, 21.5f }, { 1.0f, 2.5f, 24.5f }, BLACK);
    bo::span({ -14.5f, 0.0f, 11.0f }, { -11.5f, 2.5f, 35.0f }, BLACK);
    // ② 장난감 블록 계단: 바닥 → 의자 (서쪽에서 +x 로 올라 좌판 x -28 에 닿는다), 좌판 위 → 45 → 책상으로 잇는 판
    switchback(-37.0f, 28.0f, 0.0f, 5, 3.0f);
    switchback(-20.0f, 20.0f, 25.0f, 4, 3.0f);
    bo::slab(-22.0f, 36.0f, DT, 4.0f, 22.0f, BOOKS[1], 0.6f);

    // ---------- +x 벽: 벽장 (x 44~H, z -54~68). 가운데 칸(54) 위에 도라에몽 이불·베개, 미닫이 한 짝은 열림 ----------
    const float KX = 44.0f, KZ0 = -54.0f, KZ1 = 68.0f, KM = 6.0f;
    bo::span({ KX - 2.0f, 0.0f, KZ0 - 4.0f }, { KX + 4.0f, TOP - 1.5f, KZ0 }, WOOD);     // 양옆 기둥
    bo::span({ KX - 2.0f, 0.0f, KZ1 }, { KX + 4.0f, TOP - 1.5f, KZ1 + 4.0f }, WOOD);
    longBox({ KX, 0.0f, KZ0 }, { H, 3.0f, KZ1 }, WOOD);                                    // 문지방
    longBox({ KX, 50.0f, KZ0 }, { H, 54.0f, KZ1 }, WOOD);                                  // 가운데 칸
    longBox({ KX, 116.0f, KZ0 }, { H, 124.0f, KZ1 }, WOOD);                                // 가모이 (문틀 위) = 덴부쿠로 바닥
    longBox({ KX, 152.0f, KZ0 }, { H, 155.0f, KZ1 }, WOOD);                                // 덴부쿠로 지붕
    bo::span({ KX + 2.0f, 3.0f, KM - 1.0f }, { H, 116.0f, KM }, DWOOD);                   // 가운데 칸막이
    longBox({ KX, 3.0f, KZ0 }, { KX + 2.0f, 116.0f, KM - 1.0f }, FUS, 20.0f);              // 닫힌 후스마
    longBox({ KX + 2.2f, 3.0f, KZ0 + 2.0f }, { KX + 4.0f, 116.0f, KM - 1.0f }, FUS, 20.0f); // 그 뒤로 밀어 둔 한 짝
    bo::box({ KX - 0.15f, 9.0f, (KZ0 + KM) * 0.5f }, { 0.3f, 12.0f, KM - KZ0 }, FUSB, false);
    bo::box({ KX - 0.2f, 60.0f, KM - 8.0f }, { 0.4f, 6.0f, 3.0f }, DWOOD, false);          // 문고리 (히키테)
    longBox({ KX, 124.0f, KZ0 }, { KX + 2.0f, 152.0f, KZ1 }, FUS, 20.0f);                  // 덴부쿠로 문 (닫힘)
    bo::span({ KX + 4.0f, 54.0f, 10.0f }, { H - 2.0f, 60.0f, 66.0f }, FUTON);             // 도라에몽 이불
    bo::span({ H - 24.0f, 60.0f, 16.0f }, { H - 6.0f, 66.0f, 40.0f }, PILLOW);           // 베개
    bo::span({ KX + 6.0f, 60.0f, 44.0f }, { H - 4.0f, 62.0f, 66.0f }, CUSH2);           // 덮는 이불
    for (int k = 0; k < 4; ++k) bo::span({ KX + 6.0f, 3.0f + k * 11.0f, 12.0f }, { H - 6.0f - k * 3.0f, 13.0f + k * 11.0f, 64.0f }, k % 2 ? FUTON : CUSH);   // 아래 칸 이불 더미
    bo::light({ KX + 20.0f, 85.0f, 38.0f }, { 1.6f, 1.7f, 2.2f }, 40.0f);
    bo::light({ KX + 16.0f, 30.0f, 38.0f }, WARM * 0.8f, 35.0f);

    // ---------- -x 벽: 책장 (x -H~-70, z 8~70, 120, 칸 26m) ----------
    const float BX0 = -H, BX1 = -70.0f, BZ0 = 8.0f, BZ1 = 70.0f;
    bo::span({ BX0, 0.0f, BZ0 }, { BX1, 120.0f, BZ0 + 2.0f }, WOOD);
    bo::span({ BX0, 0.0f, BZ1 - 2.0f }, { BX1, 120.0f, BZ1 }, WOOD);
    bo::span({ BX0, 0.0f, BZ0 }, { BX0 + 1.0f, 120.0f, BZ1 }, DWOOD);
    for (int sh = 0; sh < 5; ++sh) {
        float y = sh * 26.0f + (sh == 4 ? 14.0f : 0.0f);
        bo::span({ BX0, y, BZ0 }, { BX1, y + 1.5f, BZ1 }, WOOD);
        if (sh == 4) break;
        for (float z = BZ0 + 2.5f; z < BZ1 - 5.0f;) {
            float w = rnd(2.5f, 4.5f), h = rnd(15.0f, 22.0f);
            bo::box({ BX0 + 9.0f, y + 1.5f + h * 0.5f, z + w * 0.5f }, { 14.0f, h, w - 0.2f }, BOOKS[(int)rnd(0.0f, 5.99f)]);
            z += w + (rnd(0.0f, 1.0f) < 0.12f ? 6.0f : 0.0f);
        }
    }
    bo::light({ -62.0f, 60.0f, 39.0f }, WARM * 0.8f, 40.0f);

    // ---------- -z 벽: 미닫이 출입문 (x -64~-2, 높이 0~120). 한 짝은 열려 어두운 복도가 보인다 ----------
    bo::span({ -64.0f, 0.0f, -H }, { -60.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -6.0f, 0.0f, -H }, { -2.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -60.0f, 112.0f, -H }, { -6.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -60.0f, 0.0f, -H + 1.0f }, { -32.0f, 112.0f, -H + 3.0f }, RED);           // 닫힌 문짝 (재현 사진의 붉은 문)
    bo::span({ -59.0f, 0.0f, -H + 0.4f }, { -31.0f, 112.0f, -H + 1.0f }, RED);           // 그 뒤로 밀어 둔 한 짝
    bo::box({ -19.0f, 56.0f, -H + 0.5f }, { 26.0f, 112.0f, 0.4f }, HALL, false);
    bo::light({ -19.0f, 40.0f, -H + 12.0f }, WARM * 0.5f, 30.0f);

    // ---------- 가운데: 둥근 밥상 (윗면 22, (-20, -22), 지름 50) + 도라야키 접시·찻잔 ----------
    const float TX = -20.0f, TZ = -22.0f, TT = 22.0f;
    bo::slab(TX, TZ, TT, 42.0f, 42.0f, BROWN, 2.5f);
    bo::slab(TX, TZ, TT, 50.0f, 30.0f, BROWN, 2.5f);
    bo::slab(TX, TZ, TT, 30.0f, 50.0f, BROWN, 2.5f);
    for (int s = 0; s < 4; ++s) bo::column(TX + (s & 1 ? 12.0f : -12.0f), TZ + (s & 2 ? 12.0f : -12.0f), 0.0f, TT - 2.5f, 3.0f, DWOOD);
    bo::slab(TX + 6.0f, TZ + 6.0f, TT + 0.6f, 16.0f, 16.0f, WHITE, 0.6f);
    for (int k = 0; k < 3; ++k) {
        float x = TX + 2.5f + (k % 2) * 6.0f, z = TZ + 3.0f + k * 3.0f;
        bo::box({ x, TT + 1.6f, z }, { 6.0f, 1.0f, 6.0f }, BROWN);
        bo::box({ x, TT + 2.5f, z }, { 5.2f, 0.8f, 5.2f }, BROWN);
    }
    bo::box({ TX - 8.0f, TT + 3.5f, TZ - 6.0f }, { 5.5f, 7.0f, 5.5f }, WHITE);
    // ① 만화책 계단: (-60, -66) 에서 +x 로 11m 올라 책 무더기 층참, +z 로 11m 더 올라 밥상 가장자리 (z -43)
    bookStairs({ -60.0f, 0.0f, -66.0f }, { 1.0f, 0.0f, 0.0f }, 22, 7.0f);
    bo::span({ -41.2f, 0.0f, -69.5f }, { -36.0f, 11.0f, -62.5f }, BOOKS[2]);
    bookStairs({ -38.5f, 11.0f, -62.5f }, { 0.0f, 0.0f, 1.0f }, 22, 5.0f);

    // ---------- 바닥 소품: 방석, 0점 시험지, 만화책 무더기, 연필, 종이 뭉치, 란도셀 ----------
    bo::box({ 46.0f, 2.0f, -70.0f }, { 33.0f, 4.0f, 33.0f }, CUSH);
    bo::box({ -70.0f, 2.0f, -4.0f }, { 33.0f, 4.0f, 33.0f }, CUSH2);
    bo::box({ 25.0f, 0.1f, 16.0f }, { 14.0f, 0.2f, 20.0f }, PAPER, false);              // 0점 시험지 (빨간 0)
    bo::box({ 28.0f, 0.22f, 22.0f }, { 4.0f, 0.04f, 4.0f }, bo::glow({ 1.0f, 0.15f, 0.12f }, 1.2f), false);
    for (int b = 0; b < 3; ++b) bo::box({ 14.0f + b * 1.5f, 0.6f + b * 1.2f, -14.0f - b }, { 12.0f, 1.2f, 17.0f }, BOOKS[b + 1]);   // 엄폐물
    for (int b = 0; b < 2; ++b) bo::box({ -14.0f - b * 1.2f, 0.6f + b * 1.2f, 16.0f + b }, { 17.0f, 1.2f, 12.0f }, BOOKS[b + 4]);
    bo::box({ 8.0f, 0.6f, -58.0f }, { 24.0f, 1.2f, 1.2f }, YEL);                        // 연필
    bo::box({ 20.6f, 0.6f, -58.0f }, { 1.4f, 0.8f, 0.8f }, BROWN);
    bo::box({ 34.0f, 1.5f, 32.0f }, glm::vec3(3.0f), WHITE);                             // 종이 뭉치
    bo::box({ 38.0f, 1.2f, 25.0f }, glm::vec3(2.4f), WHITE);
    bo::box({ -2.0f, 1.3f, -38.0f }, glm::vec3(2.6f), WHITE);
    bo::span({ -84.0f, 0.0f, -48.0f }, { -64.0f, 22.0f, -34.0f }, BLACK);                // 란도셀
    bo::span({ -84.5f, 12.0f, -34.0f }, { -63.5f, 23.0f, -32.0f }, BLACK);
    bo::box({ -74.0f, 15.0f, -31.6f }, { 3.0f, 3.0f, 0.6f }, YEL, false);
    for (int s = 0; s < 4; ++s) bo::light({ s & 1 ? 45.0f : -45.0f, 12.0f, s & 2 ? 45.0f : -45.0f }, WARM * 0.8f, 45.0f);

    // ---------- 천장: 네모 일본식 전등 (갓 36 각, 148~160) + 매단 줄 + 당기는 끈 (끝 92) ----------
    const float LY0 = 148.0f, LY1 = 160.0f;
    for (float a : { -19.0f, 17.0f }) {
        bo::span({ a, LY0, -19.0f }, { a + 2.0f, LY1, 19.0f }, WOOD);
        bo::span({ -19.0f, LY0, a }, { 19.0f, LY1, a + 2.0f }, WOOD);
    }
    bo::span({ -17.0f, LY0 + 1.0f, -17.0f }, { 17.0f, LY1 - 1.0f, 17.0f }, LAMPG, false);
    bo::span({ -8.0f, LY1, -8.0f }, { 8.0f, LY1 + 2.0f, 8.0f }, WOOD);
    for (float s : { -8.5f, 8.5f }) bo::column(s, s, LY1 + 2.0f, TOP - 4.0f, 0.6f, DWOOD);   // 매단 줄 (가운데 포털 자리를 비켜 둘)
    bo::box({ 13.0f, (92.0f + LY0) * 0.5f, 13.0f }, { 0.5f, LY0 - 92.0f, 0.5f }, PAPER);
    bo::box({ 13.0f, 90.5f, 13.0f }, { 2.4f, 3.0f, 2.4f }, BLUE);
    bo::light({ 0.0f, LY0 - 8.0f, 0.0f }, WARM * 1.6f, 90.0f);
    bo::light({ 40.0f, 120.0f, -40.0f }, WARM * 0.8f, 60.0f);
    bo::light({ -40.0f, 120.0f, 40.0f }, WARM * 0.8f, 60.0f);
}

REGISTER_ROOM(RoomDef{ 26, "NOBITA ROOM", nullptr, build, nullptr, nullptr, STYLE_TOON });
