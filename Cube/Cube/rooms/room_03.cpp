// 3번 칸: 엘리베이터 도시. 상자만으로 잡은 블록아웃 (움직이는 칸 없음, 전부 정지)
// 4x4 격자(x,z = -54,-18,18,54)에 12m 너비 열린 강철 승강로 16개(기둥 넷 + 24m 마다 테 = 그네로 빠져나갈 수 있다).
// 바닥(0~20m): 로비. 안내 데스크, 개찰구 줄, 화분, 벤치, 짐 상자. 바닥에 서 있는 칸 몇 대.
// 가운데(20~80m)·위(80m~): 승강로마다 서로 다른 높이에 멈춘 칸(밟을 수 있는 지붕), 평형추, 케이블,
//   층 높이 24·48·72·96·120·144 의 승강장과 이웃 승강로를 잇는 노란 통로. 꼭대기(156~)는 기계실과 천장 들보.
// 오르는 길: 비상계단 코어 세 곳 — (0,54) → y 48, (54,0) → y 72, (-54,0) → y 24. 코어 꼭대기에서 통로로 승강로에 닿는다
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

static void build() {
    bo::shell({ 0.36f, 0.37f, 0.40f }, { 0.62f, 0.60f, 0.56f });
    std::mt19937 r(7919u * 3u + 101u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };

    const Material steel = bo::metal({ 0.40f, 0.42f, 0.46f });
    const Material steelDark = bo::metal({ 0.20f, 0.21f, 0.24f });
    const Material car = bo::metal({ 0.78f, 0.62f, 0.32f });
    const Material carIn = bo::mat({ 0.86f, 0.82f, 0.72f }, TEX_PANEL, 3.0f);
    const Material hazard = bo::mat({ 0.95f, 0.75f, 0.10f }, TEX_METAL, 2.0f, 0.3f, 24.0f);
    const Material conc = bo::mat({ 0.70f, 0.69f, 0.66f }, TEX_CONCRETE, 6.0f);
    const Material marble = bo::mat({ 0.88f, 0.86f, 0.82f }, TEX_TILE, 4.0f, 0.4f, 48.0f);
    const Material weight = bo::mat({ 0.25f, 0.25f, 0.27f }, TEX_CONCRETE, 2.0f);
    const Material cable = bo::metal({ 0.12f, 0.12f, 0.13f });
    const Material plant = bo::mat({ 0.20f, 0.42f, 0.22f }, -1);
    const Material crate = bo::mat({ 0.70f, 0.50f, 0.30f }, TEX_CRATE, -1.0f);
    const Material lamp = bo::glow({ 1.0f, 0.92f, 0.75f }, 2.8f);
    const Material amber = bo::glow({ 1.0f, 0.55f, 0.1f }, 3.0f);
    const glm::vec3 warmL{ 2.3f, 2.0f, 1.5f }, amberL{ 2.6f, 1.4f, 0.4f };

    const float P[4] = { -54, -18, 18, 54 };
    const float LV[6] = { 24, 48, 72, 96, 120, 144 };
    const float SH = 12.0f, TOPY = 156.0f;  // 승강로 너비, 승강로 꼭대기
    // 비상계단 코어 (x, z, 꼭대기 높이): 이 둘레엔 통로·승강장·잡동사니를 두지 않는다
    const glm::vec3 CORES[3] = { { 0, 54, 48 }, { 54, 0, 72 }, { -54, 0, 24 } };
    auto nearCore = [&](float x, float z, float d) {
        for (const auto& c : CORES) if (hypotf(x - c.x, z - c.y) < d) return true;
        return false;
    };

    // ---- 승강로: 기둥 넷 + 층마다 테 (테 윗면 = 층 높이) + 꼭대기 기계실 ----
    int lit = 0;
    for (int ix = 0; ix < 4; ++ix)
        for (int iz = 0; iz < 4; ++iz) {
            float x = P[ix], z = P[iz], h = SH * 0.5f;
            for (int sx = -1; sx <= 1; sx += 2)
                for (int sz = -1; sz <= 1; sz += 2)
                    bo::column(x + sx * (h - 0.5f), z + sz * (h - 0.5f), 0, TOPY, 1.0f, steel);
            for (float L : LV) {
                bo::box({ x, L - 0.3f, z + h - 0.3f }, { SH, 0.6f, 0.6f }, steelDark);
                bo::box({ x, L - 0.3f, z - h + 0.3f }, { SH, 0.6f, 0.6f }, steelDark);
                bo::box({ x + h - 0.3f, L - 0.3f, z }, { 0.6f, 0.6f, SH }, steelDark);
                bo::box({ x - h + 0.3f, L - 0.3f, z }, { 0.6f, 0.6f, SH }, steelDark);
            }
            bo::box({ x, 2.0f, z + ((iz % 2) ? h - 0.3f : -h + 0.3f) }, { SH, 4, 0.6f }, conc);  // 승강로 밑 문틀 벽 (엄폐)
            bo::box({ x, TOPY + 4, z }, { SH + 1, 8, SH + 1 }, conc);           // 기계실
            bo::box({ x, TOPY + 8.6f, z }, { 4, 1.2f, 4 }, steelDark);          // 도르래

            // 칸 1~2대: 층 높이에 맞춰 멈추거나(반) 사이 높이에 멈춘다
            int cars = U(0, 1) < 0.35f ? 2 : 1;
            float lastY = -100;
            for (int k = 0; k < cars; ++k) {
                float y;
                if (k == 0 && (ix + iz) % 5 == 0) y = 0.0f;  // 로비에 내려온 칸
                else if (U(0, 1) < 0.5f) y = LV[(int)U(0, 5.99f)];
                else y = floorf(U(20, 140));
                if (fabsf(y - lastY) < 8) y = std::min(TOPY - 12, lastY + 30);
                lastY = y;
                float cx = x - 1.0f;   // 칸은 -x 쪽, 평형추는 +x 쪽 틈
                bool openZ = (ix + iz + k) % 2 == 0;     // 열린 문 방향
                bo::box({ cx, y + 0.25f, z }, { 8.4f, 0.5f, 9.6f }, car);       // 바닥
                bo::box({ cx, y + 3.6f, z }, { 8.4f, 0.4f, 9.6f }, car);        // 지붕 (밟을 수 있다)
                if (openZ) {
                    bo::box({ cx - 4.05f, y + 1.9f, z }, { 0.3f, 3.0f, 9.6f }, carIn);
                    bo::box({ cx + 4.05f, y + 1.9f, z }, { 0.3f, 3.0f, 9.6f }, carIn);
                    bo::box({ cx, y + 1.9f, z - 4.65f }, { 8.4f, 3.0f, 0.3f }, carIn);
                } else {
                    bo::box({ cx, y + 1.9f, z - 4.65f }, { 8.4f, 3.0f, 0.3f }, carIn);
                    bo::box({ cx, y + 1.9f, z + 4.65f }, { 8.4f, 3.0f, 0.3f }, carIn);
                    bo::box({ cx - 4.05f, y + 1.9f, z }, { 0.3f, 3.0f, 9.6f }, carIn);
                }
                bo::box({ cx, y + 3.35f, z }, { 3, 0.1f, 3 }, lamp, false);
                for (int s = -1; s <= 1; s += 2)                                   // 케이블
                    bo::column(cx + s * 1.2f, z, y + 3.8f, TOPY, 0.2f, cable);
                float wy = std::clamp(TOPY - y - 20.0f, 6.0f, TOPY - 10.0f);       // 평형추는 칸과 반대 높이
                bo::box({ x + 4.6f, wy, z }, { 1.4f, 6, 4 }, weight);
                bo::column(x + 4.6f, z, wy + 3, TOPY, 0.2f, cable);
                if (lit < 14 && k == 0 && ((ix + iz) & 1)) {
                    bo::light({ cx, y + 2.5f, z }, warmL, 20.0f);
                    ++lit;
                }
            }
            // 바깥 승강장: 층마다 확률로 한 면에 붙은 발판
            for (float L : LV)
                if (U(0, 1) < 0.35f) {
                    int f = (int)U(0, 3.99f);
                    if (nearCore(x + (f == 0 ? h : f == 1 ? -h : 0.0f), z + (f == 2 ? h : f == 3 ? -h : 0.0f), 16)) continue;
                    if (f == 0) bo::slab(x + h + 2.5f, z, L, 5, SH, hazard, 0.6f);
                    else if (f == 1) bo::slab(x - h - 2.5f, z, L, 5, SH, hazard, 0.6f);
                    else if (f == 2) bo::slab(x, z + h + 2.5f, L, SH, 5, hazard, 0.6f);
                    else bo::slab(x, z - h - 2.5f, L, SH, 5, hazard, 0.6f);
                }
        }

    // ---- 이웃 승강로를 잇는 통로 (테 윗면 높이) ----
    for (float L : LV)
        for (int a = 0; a < 4; ++a)
            for (int b = 0; b < 3; ++b) {
                // 코어를 가로지르는 가운데 칸 통로는 코어 꼭대기 위에서만
                bool blockX = false, blockZ = false;
                for (const auto& c : CORES) {
                    if (b == 1 && c.x == 0 && c.y == P[a] && L <= c.z) blockX = true;
                    if (b == 1 && c.y == 0 && c.x == P[a] && L <= c.z) blockZ = true;
                }
                if (U(0, 1) < 0.45f && !blockX) bo::bridge({ P[b] + 6, L, P[a] }, { P[b + 1] - 6, L, P[a] }, 3.0f, hazard, 1.1f, &steel);
                if (U(0, 1) < 0.45f && !blockZ) bo::bridge({ P[a], L, P[b] + 6 }, { P[a], L, P[b + 1] - 6 }, 3.0f, hazard, 1.1f, &steel);
            }

    // ---- 비상계단 코어 ----
    climb(0, 54, 9.5f, 0, 48, 3.4f, conc, 20, &conc);
    bo::bridge({ 0, 48, 54 }, { 12, 48, 54 }, 3.0f, hazard, 1.1f, &steel);
    bo::bridge({ 0, 48, 54 }, { -12, 48, 54 }, 3.0f, hazard, 1.1f, &steel);
    climb(54, 0, 9.5f, 0, 72, 3.4f, conc, 20, &conc);
    bo::bridge({ 54, 72, 0 }, { 54, 72, 12 }, 3.0f, hazard, 1.1f, &steel);
    bo::bridge({ 54, 72, 0 }, { 54, 72, -12 }, 3.0f, hazard, 1.1f, &steel);
    climb(-54, 0, 9.5f, 0, 24, 3.4f, conc, 20, &conc);
    bo::bridge({ -54, 24, 0 }, { -54, 24, 12 }, 3.0f, hazard, 1.1f, &steel);
    bo::bridge({ -54, 24, 0 }, { -54, 24, -12 }, 3.0f, hazard, 1.1f, &steel);
    for (glm::vec3 p : { glm::vec3(0, 50, 54), glm::vec3(54, 74, 0), glm::vec3(-54, 26, 0) }) {
        bo::box(p + glm::vec3(0, 1, 0), { 1, 1, 1 }, amber, false);
        bo::light(p + glm::vec3(0, 2, 0), amberL, 22.0f);
    }

    // ---- 바닥: 로비 ----
    // 안내 데스크 (전투장 엄폐)
    bo::box({ 0, 0.6f, -14 }, { 10, 1.2f, 2 }, marble);
    bo::box({ -14, 0.6f, 4 }, { 2, 1.2f, 8 }, marble);
    bo::box({ 12, 0.6f, 10 }, { 6, 1.2f, 2 }, marble);
    // 개찰구 줄
    for (int i = 0; i < 6; ++i) {
        bo::box({ -8.0f + i * 3.2f, 0.55f, 26 }, { 0.6f, 1.1f, 3 }, steel);
        bo::box({ -8.0f + i * 3.2f, 0.55f, -26 }, { 0.6f, 1.1f, 3 }, steel);
    }
    // 화분·벤치·짐 상자 무더기
    for (int i = 0; i < 26; ++i) {
        float x = floorf(U(-84, 84)), z = floorf(U(-84, 84));
        bool inCombat = fabsf(x) < 27 && fabsf(z) < 27;
        if ((fabsf(x) < 10 && fabsf(z) < 10) || nearCore(x, z, 13)) continue;
        int kind = i % 3;
        if (kind == 0) { bo::box({ x, 0.5f, z }, { 2, 1, 2 }, marble); bo::box({ x, 1.6f, z }, { 1.6f, 1.2f, 1.6f }, plant); }
        else if (kind == 1) bo::box({ x, 0.25f, z }, { 4, 0.5f, 1.2f }, steelDark);
        else {
            int n = inCombat ? 1 : 1 + (int)U(0, 2.99f);
            for (int k = 0; k < n; ++k) bo::box({ x + k * 0.4f, 0.75f + 1.5f * k, z }, glm::vec3(1.5f), crate);
        }
    }
    // 로비 기둥과 낮은 칸막이 (멀리 보이는 시선 끊기)
    for (float x : { -36.0f, 36.0f })
        for (float z : { -36.0f, 36.0f }) bo::column(x, z, 0, 18, 3, marble);
    for (float t : { -36.0f, 36.0f }) {
        bo::box({ t, 1.5f, -72 }, { 14, 3, 1 }, conc);
        bo::box({ t, 1.5f, 72 }, { 14, 3, 1 }, conc);
        bo::box({ -72, 1.5f, t }, { 1, 3, 14 }, conc);
        bo::box({ 72, 1.5f, t }, { 1, 3, 14 }, conc);
    }
    for (glm::vec3 p : { glm::vec3(-36, 16, -36), glm::vec3(36, 16, 36), glm::vec3(-36, 16, 36), glm::vec3(36, 16, -36) }) {
        bo::box(p + glm::vec3(0, 2.6f, 0), { 4, 0.3f, 4 }, lamp, false);
        bo::light(p, warmL, 30.0f);
    }

    // ---- 위: 천장 들보 (기계실 사이) ----
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j) {
            bo::box({ (P[j] + P[j + 1]) * 0.5f, 166, P[i] }, { 24, 1.4f, 1.4f }, steelDark);
            bo::box({ P[i], 169, (P[j] + P[j + 1]) * 0.5f }, { 1.4f, 1.4f, 24 }, steelDark);
        }
    for (int i = 0; i < 4; ++i) bo::light({ P[i], 150, P[3 - i] }, amberL, 28.0f);
}

REGISTER_ROOM(RoomDef{ 3, "ELEVATOR CITY", nullptr, build, nullptr, nullptr, STYLE_MINIMAL });
