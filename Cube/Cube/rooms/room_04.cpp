// 4번 칸: 인셉션 — 대각선으로 접혀 올라가는 도시. 상자만으로 잡은 블록아웃 (중력은 그대로, 지형으로만 보여 준다)
// 접힌 거리: (-x,-z) 바닥 모서리에서 시작해 계단 거리(칸마다 0.5m)와 평평한 블록(y 14·28·42·56)을 번갈아 대각선으로 오르고,
//   그 너머 (+x,+z) 쪽에서 점점 세워져(45°→84°) 천장까지 휘어 오른다. 블록 위 건물은 기울기만큼 계단처럼 어긋나게 쌓아 기울어 보인다.
// 바닥(0~20m): 파리풍 도시 블록(대각선 띠 밖), 전투장엔 주차한 차·가판대·가로등. 가운데 띠(20~80m): 접힌 거리 블록,
//   옆으로 뻗은 다리와 떠 있는 도시 조각들, 랜드마크 탑. 위(80m~): 거꾸로 매달린 천장 도시와 세워진 거리 끝.
// 오르는 길: 접힌 거리 자체(바닥 모서리 → y 56), 랜드마크 탑 (12,-30) 둘레 계단 → y 42 → 다리 → 세 번째 거리 블록
#include "blockout.h"

// 오르기용 나선: 한 바퀴 perTurn 칸(4의 배수), 칸마다 0.8m 이하로 오른다. 마지막 칸은 축 방향이라 가운데로 곧은 통로를 깐다
static void climb(float x, float z, float r, float y0, float y1, float step, const Material& m, int perTurn, const Material* core) {
    int q = perTurn / 4;
    int n = (int)ceilf((y1 - y0) / 0.8f);
    n = ((n - 1 + q - 1) / q) * q + 1;
    float da = 2.0f * PI / perTurn;
    for (int i = 0; i < n; ++i) {
        float a = i * da, y = y0 + (y1 - y0) * (i + 1) / n;
        bo::box({ x + cosf(a) * r, y - 0.4f, z + sinf(a) * r }, { step, 0.8f, step }, m);
    }
    float a = (n - 1) * da;
    glm::vec3 e{ x + cosf(a) * r, y1, z + sinf(a) * r }, c{ x, y1, z };
    glm::vec3 hs{ step * 0.5f, 0.0f, step * 0.5f };
    bo::span(glm::min(c, e) - hs - glm::vec3(0, 0.8f, 0), glm::max(c, e) + hs, m);
    if (core) bo::column(x, z, y0, y1 - 0.8f, (r - step * 0.5f) * 1.4f, *core);
}

// 기울어진 건물: 발 base 에서 up 방향으로 두께 st 조각을 어긋나게 쌓는다. 조각마다 벽/창 띠를 번갈아
static void stackBuilding(glm::vec3 base, glm::vec3 up, float w, float h, const Material& wall, const Material& win, const Material& roof) {
    float st = std::max(2.0f, w * 0.5f);
    int n = std::max(1, (int)(h / st));
    for (int k = 0; k < n; ++k) {
        glm::vec3 c = base + up * (st * (k + 0.5f));
        bool last = k == n - 1;
        float ww = (k % 2 && !last) ? w * 0.94f : w;
        bo::box(c, { ww, st, ww }, last ? roof : ((k % 2) ? win : wall));
    }
}
// 기울기 th(라디안)의 '위' 방향: 접힌 거리는 (+x,+z) 로 오르므로 건물은 (-x,-z) 로 눕는다
static glm::vec3 leanUp(float th) { return { -sinf(th) * 0.7071f, cosf(th), -sinf(th) * 0.7071f }; }

static void build() {
    const glm::vec3 asphaltC{ 0.17f, 0.17f, 0.19f };
    bo::shell({ 0.56f, 0.60f, 0.68f }, asphaltC);
    std::mt19937 r(7919u * 4u + 101u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };

    const Material asphalt = bo::mat(asphaltC, TEX_CONCRETE, 4.0f, 0.2f, 16.0f);
    const Material walk = bo::mat({ 0.60f, 0.58f, 0.55f }, TEX_TILE, 2.0f);
    const Material cream = bo::mat({ 0.82f, 0.76f, 0.62f }, TEX_CONCRETE, 4.0f);
    const Material stone = bo::mat({ 0.60f, 0.60f, 0.62f }, TEX_CONCRETE, 4.0f);
    const Material win = bo::mat({ 0.32f, 0.42f, 0.52f }, TEX_GLASS, 3.0f, 0.8f, 64.0f);
    const Material slate = bo::mat({ 0.25f, 0.27f, 0.30f }, TEX_TILE, 2.0f, 0.3f, 24.0f);
    const Material carRed = bo::mat({ 0.62f, 0.12f, 0.10f }, TEX_METAL, 2.0f, 0.6f, 48.0f);
    const Material carGrey = bo::mat({ 0.35f, 0.37f, 0.40f }, TEX_METAL, 2.0f, 0.6f, 48.0f);
    const Material iron = bo::metal({ 0.15f, 0.16f, 0.17f });
    const Material lampM = bo::glow({ 1.0f, 0.85f, 0.6f }, 3.0f);
    const glm::vec3 lampL{ 2.4f, 1.9f, 1.2f }, skyL{ 1.6f, 1.8f, 2.2f };
    auto facade = [&](int i) -> const Material& { return i % 2 ? cream : stone; };
    auto streetLamp = [&](float x, float y, float z, bool withLight) {
        bo::box({ x, y + 2.5f, z }, { 0.25f, 5, 0.25f }, iron);
        bo::box({ x, y + 5.2f, z }, { 0.7f, 0.5f, 0.7f }, lampM, false);
        if (withLight) bo::light({ x, y + 5.5f, z }, lampL, 22.0f);
    };

    // ---- 접힌 거리: 계단 거리 + 평평한 블록, 네 번 ----
    struct Tile { float s, y; };
    Tile tiles[4];
    float s = -80, y = 0;
    for (int c = 0; c < 4; ++c) {
        for (int j = 0; j < 28; ++j) {  // 계단 거리: 축마다 0.6m 나아가고 0.5m 오른다
            float p = s + 0.6f * (j + 0.5f), top = y + 0.5f * (j + 1);
            bo::box({ p, top - 0.5f, p }, { 4.5f, 1.0f, 4.5f }, j % 7 == 6 ? walk : asphalt);
        }
        s += 16.8f; y += 14.0f;
        float cs = s + 8.0f, th = (10.0f + 8.0f * c) * PI / 180.0f;
        tiles[c] = { cs, y };
        bo::box({ cs, y - 1.5f, cs }, { 16, 3, 16 }, asphalt);
        bo::box({ cs, y - 4.0f, cs }, { 12, 2, 12 }, stone);              // 뜯겨 나온 밑면
        for (int k = -1; k <= 1; k += 2) {
            float bx = cs + k * 5.0f, bz = cs - k * 5.0f;                 // 거리 대각선 양옆 모서리
            bo::box({ bx, y + 0.12f, bz }, { 6, 0.25f, 6 }, walk);
            stackBuilding({ bx, y + 0.25f, bz }, leanUp(th), 5.0f, floorf(U(12, 24)), facade(c + k), win, slate);
        }
        streetLamp(cs + 2.5f, y, cs - 2.5f, true);
        bo::column(cs, cs, 0, y - 5.0f, c == 2 ? 4.0f : 6.0f, stone);   // 밑기둥: 바닥의 대각선 시선도 끊는다
        s += 16.0f;
    }

    // 세워지는 거리 끝: 기울기가 커지며 천장 쪽으로 휜다 (그네로만 닿는다)
    {
        const float ang[7] = { 45, 55, 65, 74, 80, 84, 84 };
        float ps = s, py = y;
        for (int k = 0; k < 7; ++k) {
            float th = ang[k] * PI / 180.0f;
            ps += 11.0f * cosf(th); py += 16.0f * sinf(th);
            float hh = 2.0f + 16.0f * sinf(th) * 0.9f;
            bo::box({ ps, py - hh * 0.5f, ps }, { 16, hh, 16 }, k % 2 ? asphalt : stone);
            for (int j = -1; j <= 1; j += 2)
                stackBuilding({ ps + j * 5.0f, py, ps - j * 5.0f }, leanUp(th), 5.0f, floorf(U(10, 20)), facade(k + j), win, slate);
            if (k % 3 == 1) bo::light({ ps - 12, py - 4, ps - 12 }, skyL, 30.0f);
        }
    }

    // 블록마다 옆으로 뻗는 다리 + 떠 있는 도시 조각
    for (int c = 0; c < 4; ++c) {
        float cs = tiles[c].s, ty = tiles[c].y;
        bool alongX = c % 2 == 0;
        glm::vec3 chunk = alongX ? glm::vec3(cs + 30, ty, cs) : glm::vec3(cs, ty, cs + 30);
        if (alongX) bo::bridge({ cs + 8, ty, cs }, { cs + 23, ty, cs }, 3.0f, walk, 1.1f, &iron);
        else bo::bridge({ cs, ty, cs + 8 }, { cs, ty, cs + 23 }, 3.0f, walk, 1.1f, &iron);
        bo::slab(chunk.x, chunk.z, ty, 14, 14, asphalt, 3.0f);
        bo::box({ chunk.x, ty - 4.5f, chunk.z }, { 9, 3, 9 }, stone);
        float th = U(-0.4f, 0.6f);
        stackBuilding({ chunk.x + 3, ty, chunk.z + 3 }, leanUp(th), 6.0f, floorf(U(10, 22)), facade(c), win, slate);
        streetLamp(chunk.x - 4, ty, chunk.z - 4, c % 2 == 1);
    }
    // 떠다니는 도시 조각 (대각선 띠 밖 두 쪽)
    for (int i = 0; i < 10; ++i) {
        float side = i % 2 ? 1.0f : -1.0f;
        float a = floorf(U(30, 66)), b = floorf(U(-20, 30));
        float x = side * a + b * 0.3f, z = -side * a + b * 0.3f, cy = floorf(U(24, 110));
        float w = floorf(U(10, 16));
        bo::slab(x, z, cy, w, w, asphalt, 2.0f);
        bo::box({ x, cy - 3.5f, z }, { w * 0.6f, 3, w * 0.6f }, stone);
        stackBuilding({ x, cy, z }, leanUp(U(-0.9f, 0.9f)), floorf(U(4, 7)), floorf(U(8, 20)), facade(i), win, slate);
        if (i % 3 == 0) bo::light({ x, cy - 6, z }, skyL, 22.0f);
    }

    // 랜드마크 탑 (12,-30): 둘레 계단 → 꼭대기 y 42 → 다리 → 세 번째 거리 블록
    const float TY = tiles[2].y;
    bo::box({ 12, TY * 0.5f - 0.4f, -30 }, { 12, TY - 0.8f, 12 }, stone);
    for (float yy = 6; yy < TY - 2; yy += 6) bo::box({ 12, yy, -30 }, { 12.4f, 1.2f, 12.4f }, win);
    climb(12, -30, 10.7f, 0, TY, 3.4f, walk, 20, nullptr);
    bo::slab(12, -30, TY, 12, 12, walk, 0.8f);                             // 옥상
    bo::bridge({ 8, TY, -24 }, { 8, TY, tiles[2].s - 8 }, 3.0f, walk, 1.1f, &iron);
    streetLamp(12, TY, -30, true);

    // ---- 바닥: 도시 블록 (대각선 띠·전투장·탑 둘레는 비움) ----
    for (int gx = -3; gx <= 3; ++gx)
        for (int gz = -3; gz <= 3; ++gz) {
            float x = gx * 24.0f, z = gz * 24.0f;
            if (fabsf(x) < 30 && fabsf(z) < 30) continue;
            if (fabsf(x - z) < 30) continue;
            if (hypotf(x - 12, z + 30) < 24) continue;
            bo::slab(x, z, 0.25f, 18, 18, walk, 0.25f);                     // 보도
            int n = 1 + (int)U(0, 2.99f);
            for (int k = 0; k < n; ++k) {
                float bx = x + (k == 1 ? 4.0f : k == 2 ? -4.0f : 0.0f), bz = z + (k == 2 ? 4.0f : k == 1 ? -4.0f : 0.0f);
                float w = n == 1 ? 14.0f : 8.0f;
                stackBuilding({ bx, 0.25f, bz }, { 0, 1, 0 }, w, floorf(U(10, 34)), facade(gx + gz + k), win, slate);
            }
        }
    // 대각선 띠 바닥의 무너진 건물 더미 (시선 끊기)
    for (glm::vec3 p : { glm::vec3(66, 0, 66), glm::vec3(-38, 0, -38), glm::vec3(28, 0, 28), glm::vec3(-70, 0, -56) }) {
        bo::box({ p.x, 4, p.z }, { 10, 8, 10 }, stone);
        bo::box({ p.x + 2, 10, p.z - 1 }, { 6, 4, 6 }, cream);
    }
    // 전투장: 주차한 차, 가판대, 가로등, 화단
    for (int i = 0; i < 12; ++i) {
        float x = floorf(U(-25, 25)), z = floorf(U(-25, 25));
        if ((fabsf(x) < 10 && fabsf(z) < 10) || hypotf(x - 12, z + 30) < 15) continue;
        bool ax = i % 2 == 0;
        glm::vec3 body = ax ? glm::vec3(4.5f, 1.1f, 2.0f) : glm::vec3(2.0f, 1.1f, 4.5f);
        glm::vec3 cab = ax ? glm::vec3(2.4f, 0.8f, 1.8f) : glm::vec3(1.8f, 0.8f, 2.4f);
        bo::box({ x, 0.75f, z }, body, i % 3 ? carGrey : carRed);
        bo::box({ x, 1.7f, z }, cab, win);
    }
    for (glm::vec2 p : { glm::vec2(-18, 14), glm::vec2(16, 20), glm::vec2(20, -12) }) {
        bo::box({ p.x, 1.5f, p.y }, { 3, 3, 3 }, slate);
        bo::box({ p.x, 3.2f, p.y }, { 3.6f, 0.4f, 3.6f }, carRed);
    }
    bo::box({ -20, 0.6f, -6 }, { 1.2f, 1.2f, 10 }, walk);
    bo::box({ 6, 0.6f, 22 }, { 10, 1.2f, 1.2f }, walk);
    streetLamp(-12, 0, 12, true);
    streetLamp(14, 0, -14, true);
    streetLamp(-24, 0, -24, false);
    streetLamp(24, 0, 24, true);

    // ---- 위: 거꾸로 매달린 천장 도시 ----
    for (int gx = -3; gx <= 2; ++gx)
        for (int gz = -3; gz <= 2; ++gz) {
            float x = gx * 24.0f, z = gz * 24.0f;
            if (x + z > 50) continue;                       // 세워진 거리 끝 쪽은 비움
            if (gx == 0 && gz == 0) continue;               // 천장 가운데 포털
            bo::box({ x, bo::TOP - 0.55f, z }, { 24, 1.0f, 24 }, asphalt);   // 천장 거리
            if (U(0, 1) < 0.25f) continue;
            float w = floorf(U(7, 12));
            stackBuilding({ x, bo::TOP - 1.05f, z }, { 0, -1, 0 }, w, floorf(U(14, 50)), facade(gx * gz), win, slate);
            if (((gx + gz) & 3) == 0) {
                bo::box({ x + w * 0.5f + 1, bo::TOP - 4, z }, { 0.25f, 6, 0.25f }, iron);
                bo::box({ x + w * 0.5f + 1, bo::TOP - 7.2f, z }, { 0.7f, 0.5f, 0.7f }, lampM, false);
            }
        }
    for (glm::vec3 p : { glm::vec3(-54, 150, -54), glm::vec3(-6, 150, -54), glm::vec3(-54, 150, -6), glm::vec3(-20, 140, 20) })
        bo::light(p, lampL, 34.0f);
}

REGISTER_ROOM(RoomDef{ 4, "INCEPTION", nullptr, build, nullptr, nullptr, STYLE_REAL });
