// 6번 칸: 구멍 뚫린 테마 (블록아웃, 상자만, 미니멀)
// 큰 덩어리를 6m 칸으로 쪼개 칸을 비워 네모난 구멍·터널을 낸다 (holey). 가로로 이어진 칸은 상자 하나로 합친다.
// 아래(0~20m): 바닥에 붙은 구멍 덩어리(B1·B3·B8·B12·B15·B16), 가운데 근처 작은 치즈 엄폐물, 2m 두께 스위스 치즈 벽 3장.
// 가운데 근처: 스펀지 덩어리(42 x 54 x 42m, 구멍 28% + 터널, 바닥 터널로 지나갈 수 있음).
// 중간(20~80m): 떠 있는 구멍 덩어리(B2·B4·B7·B9·B10·B13·B14). 꺾인 계단 셋: R1 0→40m 는 B2 터널로,
//              R2 0→70m 는 B4 터널로, R3 0→50m 는 스펀지 꼭대기 홈으로 들어간다.
// 위(80m+): 천장에 매달린 구멍 덩어리(B5·B6·B11)와 160m 격자 들보.
#include "blockout.h"

static const glm::vec3 WHITES[] = { { 0.93f, 0.93f, 0.91f }, { 0.86f, 0.87f, 0.88f }, { 0.78f, 0.79f, 0.81f } };
static const Material ACCENT = bo::mat({ 0.95f, 0.42f, 0.32f }, -1, 6.0f, 0.2f, 24.0f);
static const Material STAIR = bo::mat({ 0.30f, 0.31f, 0.34f }, TEX_CONCRETE, 6.0f);
static const Material BEAM = bo::mat({ 0.70f, 0.71f, 0.74f }, TEX_CONCRETE, 8.0f);

static Material pick(std::mt19937& r) {
    if (r() % 11 == 0) return ACCENT;
    return bo::mat(WHITES[r() % 3], TEX_CONCRETE, 8.0f, 0.1f, 12.0f);
}

// 터널: axis 0 = x 방향 (a = j, b = k), 1 = y 방향 수직 굴 (a = i, b = k), 2 = z 방향 (a = i, b = j)
namespace { struct Tunnel { int axis, a, b; }; }

// 구멍 덩어리: 모서리 o 에서 칸 (nx, ny, nz), 칸 크기 cs. porosity 만큼 칸을 무작위로 비우고 터널을 뚫는다
static void holey(glm::vec3 o, int nx, int ny, int nz, glm::vec3 cs, float porosity, int tunnels, std::mt19937& r,
                  std::initializer_list<Tunnel> forced = {}) {
    std::vector<char> s(nx * ny * nz, 1);
    auto at = [&](int i, int j, int k) -> char& { return s[(j * nz + k) * nx + i]; };
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    if (porosity > 0.0f)
        for (auto& c : s)
            if (u(r) < porosity) c = 0;
    auto carve = [&](Tunnel t) {
        if (t.axis == 0) for (int i = 0; i < nx; ++i) at(i, t.a, t.b) = 0;
        else if (t.axis == 1) for (int j = 0; j < ny; ++j) at(t.a, j, t.b) = 0;
        else for (int k = 0; k < nz; ++k) at(t.a, t.b, k) = 0;
    };
    for (int t = 0; t < tunnels; ++t) {
        int ax = r() % 3;
        if (ax == 0) carve({ 0, (int)(r() % ny), (int)(r() % nz) });
        else if (ax == 1) carve({ 1, (int)(r() % nx), (int)(r() % nz) });
        else carve({ 2, (int)(r() % nx), (int)(r() % ny) });
    }
    for (const Tunnel& t : forced) carve(t);
    for (int j = 0; j < ny; ++j)
        for (int k = 0; k < nz; ++k)
            for (int i = 0; i < nx;) {
                if (!at(i, j, k)) { ++i; continue; }
                int i0 = i;
                while (i < nx && at(i, j, k)) ++i;
                glm::vec3 lo = o + cs * glm::vec3((float)i0, (float)j, (float)k);
                glm::vec3 hi = o + cs * glm::vec3((float)i, (float)(j + 1), (float)(k + 1));
                bo::span(lo, hi, pick(r));
            }
}

// 꺾인 계단 (room_05 와 같음): 칸 0.5m 오름, 5m 마다 층참. y1 - y0 은 5 의 배수. 마지막 층참 윗면 가운데를 돌려준다
static glm::vec3 switchback(float cx, float cz, float y0, float y1, bool alongX, const Material& m) {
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
    bo::box({ cx, (y0 + y1) * 0.5f, cz }, alongX ? glm::vec3(len, y1 - y0, 0.3f) : glm::vec3(0.3f, y1 - y0, len), STAIR);
    return land;
}

static void build() {
    bo::shell({ 0.86f, 0.85f, 0.82f }, { 0.70f, 0.70f, 0.72f });
    std::mt19937 r(6u * 7919u + 3u);
    const glm::vec3 C6(6.0f);

    // ===== 스펀지 (가운데 근처) : x 9~51, y 0~54, z 9~51 =====
    holey({ 9, 0, 9 }, 7, 9, 7, C6, 0.28f, 8, r, { { 0, 0, 3 }, { 2, 3, 0 }, { 2, 2, 8 }, { 1, 3, 3 } });

    // ===== 바닥에 붙은 구멍 덩어리 =====
    holey({ -62, 0, 30 }, 4, 5, 4, C6, 0.0f, 6, r, { { 0, 0, 1 } });   // B1
    holey({ 20, 0, -70 }, 6, 4, 3, C6, 0.0f, 6, r, { { 0, 0, 1 } });   // B3
    holey({ -30, 0, -80 }, 5, 3, 4, C6, 0.0f, 5, r);                    // B8
    holey({ 60, 0, 30 }, 4, 3, 5, C6, 0.0f, 5, r, { { 2, 1, 0 } });    // B12
    holey({ -75, 0, -12 }, 3, 2, 4, C6, 0.0f, 3, r);                    // B15
    holey({ 56, 0, -20 }, 3, 2, 3, C6, 0.0f, 3, r);                     // B16

    // ===== 스위스 치즈 벽 (2m 두께, 5m 구멍) =====
    holey({ -21, 0, 10 }, 1, 10, 11, { 2, 5, 5 }, 0.35f, 0, r);         // W1: x = -20 평면
    holey({ -70, 0, -31 }, 16, 10, 1, { 5, 5, 2 }, 0.35f, 0, r);        // W2: z = -30 평면
    holey({ 0, 0, 64 }, 16, 12, 1, { 5, 5, 2 }, 0.35f, 0, r);           // W3: z = 65 평면

    // ===== 가운데 작은 치즈 엄폐물 (2m 칸) =====
    for (glm::vec2 p : { glm::vec2(-24, -20), glm::vec2(-12, -22), glm::vec2(14, -20), glm::vec2(22, -6),
                         glm::vec2(-22, 2), glm::vec2(-26, 20), glm::vec2(-12, 14) })
        holey({ p.x - 3.0f, 0.0f, p.y - 3.0f }, 3, 2, 3, glm::vec3(2.0f), 0.3f, 1, r);

    // ===== 중간: 떠 있는 구멍 덩어리 =====
    holey({ -50, 34, -20 }, 5, 4, 5, C6, 0.0f, 4, r, { { 2, 2, 1 } });  // B2 (R1 이 j=1 터널로)
    holey({ -15, 64, -40 }, 5, 5, 5, C6, 0.0f, 5, r, { { 2, 1, 1 } });  // B4 (R2 가 j=1 터널로)
    holey({ 55, 30, -10 }, 3, 6, 4, C6, 0.0f, 4, r);                     // B7
    holey({ -82, 45, -82 }, 4, 4, 4, C6, 0.0f, 4, r);                    // B9
    holey({ 50, 45, -82 }, 4, 3, 4, C6, 0.0f, 4, r);                     // B10
    holey({ -86, 20, -12 }, 2, 6, 4, C6, 0.0f, 3, r);                    // B13
    holey({ -40, 40, 66 }, 4, 4, 3, C6, 0.0f, 4, r);                     // B14

    // ===== 위: 천장에 매달린 구멍 덩어리 + 매다는 기둥 =====
    holey({ 30, 110, -30 }, 5, 5, 5, C6, 0.1f, 5, r);                    // B5
    bo::column(45.0f, -15.0f, 140.0f, bo::TOP, 4.0f, BEAM);
    holey({ -66, 100, 40 }, 4, 6, 4, C6, 0.1f, 5, r);                    // B6
    bo::column(-54.0f, 52.0f, 136.0f, bo::TOP, 4.0f, BEAM);
    holey({ -12, 125, 10 }, 4, 4, 4, C6, 0.1f, 4, r);                    // B11
    bo::column(0.0f, 22.0f, 149.0f, bo::TOP, 4.0f, BEAM);

    // 160m 격자 들보: 12m 칸의 네모 구멍
    for (float t = -84.0f; t <= 84.1f; t += 12.0f) {
        bo::box({ 0.0f, 160.0f, t }, { 2.0f * bo::H - 0.5f, 1.5f, 1.5f }, BEAM);
        bo::box({ t, 160.0f, 0.0f }, { 1.5f, 1.5f, 2.0f * bo::H - 0.5f }, BEAM);
    }

    // ===== 오르는 길 =====
    // R1: 0→40m, 끝 층참(z 13.5)에서 B2 의 z 터널(x -38~-32, 바닥 40m)로
    glm::vec3 L1 = switchback(-35.0f, 20.0f, 0.0f, 40.0f, false, STAIR);
    bo::bridge({ L1.x, 40.0f, L1.z }, { L1.x, 40.0f, 6.0f }, 3.0f, STAIR, 0.0f);
    // R2: 0→70m, 끝 층참(x -6.5)에서 B4 의 z 터널(x -9~-3, 바닥 70m)로
    glm::vec3 L2 = switchback(0.0f, -50.0f, 0.0f, 70.0f, true, STAIR);
    bo::bridge({ L2.x, 70.0f, -47.0f }, { L2.x, 70.0f, -36.0f }, 3.0f, STAIR, 0.0f);
    // R3: 0→50m, 끝 층참(x 23.5)에서 스펀지 꼭대기 홈(x 21~27, 48~54m)으로
    glm::vec3 L3 = switchback(30.0f, 57.0f, 0.0f, 50.0f, true, STAIR);
    bo::bridge({ L3.x, 50.0f, 54.0f }, { L3.x, 50.0f, 49.0f }, 3.0f, STAIR, 0.0f);

    // ===== 빛: 부드러운 흰빛 격자 + 아래 몇 개 + 스펀지 바닥 터널 교차점 =====
    for (float x : { -50.0f, 0.0f, 50.0f })
        for (float z : { -50.0f, 0.0f, 50.0f })
            bo::light({ x, 100.0f, z }, glm::vec3(1.0f, 0.98f, 0.94f) * 1.6f, 80.0f);
    for (glm::vec3 p : { glm::vec3(-30, 10, -15), glm::vec3(-45, 10, 60), glm::vec3(45, 10, -45), glm::vec3(-5, 10, 40) })
        bo::light(p, glm::vec3(1.0f, 0.97f, 0.92f) * 1.2f, 35.0f);
    bo::box({ 30.0f, 3.0f, 30.0f }, glm::vec3(0.8f), bo::glow({ 0.95f, 0.42f, 0.32f }, 3.0f), false);
    bo::light({ 30.0f, 3.0f, 30.0f }, glm::vec3(1.0f, 0.5f, 0.4f) * 2.0f, 20.0f);
}

REGISTER_ROOM(RoomDef{ 6, "HOLES", nullptr, build, nullptr, nullptr, STYLE_MINIMAL });
