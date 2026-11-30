// 22번 칸: 도심지 마천루 — 스파이더맨처럼 줄 타는 빌딩 숲
// 5×5 블록(36m 간격, 블록 22m, 길 14m). 가운데 블록은 광장, 나머지는 높이 40~165m 빌딩(낮은 몸통 + 물러난 윗몸통, 8m 마다 층 띠).
// 바닥: 차·택시·트럭·버스·가판대가 차선을 엇갈려 막고, 인도 턱, 가로등. 중간: 빌딩 사이 스카이브리지(여러 높이), 물러난 테라스끼리 다리.
// 걸어 오르기: 주차 빌딩 2동(남서·북동)의 계단 → 36m 옥상 → 이웃 빌딩 36m 테라스. 공사장 철골 + 타워크레인 3대, 옥상 헬기장·물탱크·안테나, 위에 비행선과 헬기.
#include "blockout.h"

namespace r22 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 벽 4면·천장 가운데 포털 자리와 겹치는 상자인지 (큰 상자는 가운데만 보면 포털을 덮을 수 있어서)
static bool hitsPortal(glm::vec3 c, glm::vec3 s) {
    glm::vec3 lo = c - s * 0.5f, hi = c + s * 0.5f;
    const float H = bo::H, m = 1.0f;
    auto over = [&](glm::vec3 a, glm::vec3 b) { return lo.x < b.x && hi.x > a.x && lo.y < b.y && hi.y > a.y && lo.z < b.z && hi.z > a.z; };
    return over({ H - 14, H - 7 - m, -7 - m }, { H + 1, H + 7 + m, 7 + m }) || over({ -H - 1, H - 7 - m, -7 - m }, { -H + 14, H + 7 + m, 7 + m }) ||
           over({ -7 - m, H - 7 - m, H - 14 }, { 7 + m, H + 7 + m, H + 1 }) || over({ -7 - m, H - 7 - m, -H - 1 }, { 7 + m, H + 7 + m, -H + 14 }) ||
           over({ -10, bo::TOP - 16, -10 }, { 10, bo::TOP + 1, 10 });
}
static void B(glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) {
    if (!hitsPortal(c, s)) bo::box(c, s, m, solid);
}
static glm::vec3 R(bool ax, float l, float h, float w) { return ax ? glm::vec3(l, h, w) : glm::vec3(w, h, l); }
static glm::vec3 A(bool ax, float d) { return ax ? glm::vec3(d, 0, 0) : glm::vec3(0, 0, d); }

// 지그재그 계단: (x, z) 에서 x 방향으로 오가며 y0 → y0 + 6*flights. 줄마다 6m (0.5m × 12칸), 끝마다 계단참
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

// 블록 하나: kind 0 광장, 1 빌딩, 2 주차 빌딩, 3 공사장
struct Tw { float x, z, wl, wu, ts, h; int kind; };

static void build() {
    rng.seed(22022u);
    bo::shell({ 0.56f, 0.63f, 0.72f }, { 0.17f, 0.17f, 0.19f });

    const glm::vec3 glassCols[5] = { { 0.35f, 0.46f, 0.58f }, { 0.24f, 0.38f, 0.40f }, { 0.52f, 0.43f, 0.32f }, { 0.20f, 0.22f, 0.27f }, { 0.60f, 0.63f, 0.67f } };
    Material glass[5];
    for (int i = 0; i < 5; ++i) glass[i] = bo::mat(glassCols[i], TEX_GLASS, 8.0f, 0.6f, 64.0f);
    Material stone = bo::mat({ 0.70f, 0.66f, 0.60f }, TEX_PANEL, 6.0f);
    Material concrete = bo::mat({ 0.55f, 0.55f, 0.53f }, TEX_CONCRETE, 5.0f);
    Material band = bo::metal({ 0.30f, 0.32f, 0.36f });
    Material steel = bo::metal({ 0.45f, 0.47f, 0.50f });
    Material yellow = bo::metal({ 0.95f, 0.75f, 0.12f });
    Material rail = bo::mat({ 0.55f, 0.75f, 0.85f }, TEX_GLASS, 4.0f, 0.6f, 64.0f);
    Material wood = bo::mat({ 0.45f, 0.32f, 0.22f }, TEX_PANEL, 3.0f);
    Material dark = bo::mat({ 0.12f, 0.12f, 0.14f }, -1);
    Material padMark = bo::glow({ 1.0f, 0.85f, 0.3f }, 2.0f);
    Material redLamp = bo::glow({ 1.0f, 0.15f, 0.1f }, 3.0f);
    Material streetLamp = bo::glow({ 1.0f, 0.88f, 0.65f }, 2.5f);
    Material sign = bo::glow({ 0.3f, 0.8f, 1.0f }, 1.8f);
    Material line = bo::glow({ 0.9f, 0.8f, 0.3f }, 0.4f);
    Material green = bo::mat({ 0.25f, 0.45f, 0.22f }, -1);
    const glm::vec3 carCols[6] = { { 0.75f, 0.1f, 0.1f }, { 0.1f, 0.2f, 0.6f }, { 0.85f, 0.85f, 0.85f }, { 0.1f, 0.1f, 0.1f }, { 0.3f, 0.5f, 0.3f }, { 0.95f, 0.78f, 0.1f } };

    const float G[5] = { -72, -36, 0, 36, 72 };
    const float S[4] = { -54, -18, 18, 54 };   // 길 가운데
    Tw T[5][5];
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            Tw& t = T[i][j];
            t.x = G[i]; t.z = G[j]; t.kind = 1;
            bool inner = abs(i - 2) <= 1 && abs(j - 2) <= 1, corner = (i == 0 || i == 4) && (j == 0 || j == 4);
            bool portalSide = (i == 2 && (j == 0 || j == 4)) || (j == 2 && (i == 0 || i == 4));
            t.h = portalSide ? rf(50, 70) : corner ? rf(110, 165) : inner ? rf(90, 160) : rf(45, 140);
            t.wl = rf(16, 22);
            const float tsChoices[3] = { 48, 60, 72 };
            t.ts = tsChoices[rng() % 3];
            if (t.h < t.ts + 12) t.ts = t.h;
        }
    T[2][2].kind = 0;
    T[0][1].kind = 2; T[4][3].kind = 2;                    // 주차 빌딩
    T[3][0].kind = 3;                                      // 공사장
    T[1][4].h = std::min(T[1][4].h, 135.0f);               // 옥상 크레인 얹을 빌딩
    for (auto ij : { glm::ivec2(1, 1), glm::ivec2(0, 0), glm::ivec2(0, 2), glm::ivec2(3, 3), glm::ivec2(4, 4), glm::ivec2(4, 2) }) {
        Tw& t = T[ij.x][ij.y];                             // 주차 빌딩 이웃: 36m 테라스
        t.ts = 36.0f;
        t.h = std::max(t.h, 50.0f);
    }
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            Tw& t = T[i][j];
            if (t.kind == 2) { t.wl = t.wu = 22; t.ts = t.h = 36; }
            else if (t.kind == 3) { t.wl = t.wu = 22; t.ts = t.h = 54; }
            else t.wu = t.ts < t.h ? t.wl - 6.0f : t.wl;
        }

    int padLights = 0;
    // ---------- 블록 ----------
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            const Tw& t = T[i][j];
            bo::slab(t.x, t.z, 0.2f, 24, 24, stone, 0.2f);   // 인도 턱
            if (t.kind == 0) {
                // 광장: 화단 나무, 벤치 (가운데는 비움)
                for (int sx = -1; sx <= 1; sx += 2)
                    for (int sz = -1; sz <= 1; sz += 2) {
                        bo::box({ sx * 9.8f, 0.7f, sz * 9.8f }, { 3, 1.0f, 3 }, stone);
                        bo::column(sx * 9.8f, sz * 9.8f, 1.2f, 4.5f, 0.4f, wood);
                        bo::box({ sx * 9.8f, 5.5f, sz * 9.8f }, { 3.5f, 2.2f, 3.5f }, green);
                    }
                for (int s = -1; s <= 1; s += 2) {
                    bo::box({ s * 10.0f, 0.45f, 0 }, { 0.6f, 0.5f, 3 }, wood);
                    bo::box({ 0, 0.45f, s * 10.0f }, { 3, 0.5f, 0.6f }, wood);
                }
                continue;
            }
            if (t.kind == 2) {
                // 주차 빌딩: 가운데 계단 + 층마다 계단을 두른 바닥 (6·12·…·36m)
                stairTower(t.x, t.z, 0.0f, 6, concrete, steel);
                for (int k = 1; k <= 6; ++k) {
                    float y = 6.0f * k;
                    for (int s = -1; s <= 1; s += 2) {
                        bo::slab(t.x, t.z + s * 7.2f, y, 22, 7.6f, concrete, 0.5f);
                        bo::slab(t.x + s * 9.6f, t.z, y, 2.8f, 6.8f, concrete, 0.5f);
                        bo::box({ t.x, y + 0.5f, t.z + s * 10.9f }, { 22, 1.0f, 0.2f }, concrete);
                        bo::box({ t.x + rf(-8, 8), y + 0.7f, t.z + s * 7.5f }, { 4.4f, 1.4f, 1.9f }, bo::mat(carCols[rng() % 6], -1, 4.0f, 0.5f, 32.0f));
                    }
                }
                for (int sx = -1; sx <= 1; sx += 2)
                    for (int sz = -1; sz <= 1; sz += 2) bo::column(t.x + sx * 10.5f, t.z + sz * 10.5f, 0.0f, 36.0f, 0.8f, concrete);
                bo::light({ t.x, 38.0f, t.z }, { 1.0f, 0.9f, 0.7f }, 20.0f);
                continue;
            }
            if (t.kind == 3) {
                // 공사장: 철골 기둥 + 층판 (6m 마다) + 가운데 콘크리트 코어 → 그 위로 크레인
                for (float ox : { -9.0f, -3.0f, 3.0f, 9.0f })
                    for (float oz : { -9.0f, -3.0f, 3.0f, 9.0f }) bo::column(t.x + ox, t.z + oz, 0.0f, 54.0f, 0.7f, steel);
                for (float y = 6; y <= 54.0f; y += 6) bo::slab(t.x, t.z, y, 22, 22, concrete, 0.4f);
                bo::column(t.x, t.z, 0.0f, 54.0f, 6.0f, concrete);
                bo::box({ t.x, 1.5f, t.z - 12.5f }, { 24, 3, 0.3f }, wood);   // 가림막
                float my = 130.0f;
                B({ t.x, (54 + my) * 0.5f, t.z }, { 2.5f, my - 54, 2.5f }, yellow);
                B({ t.x, my, t.z + 27.5f }, { 2, 2, 55 }, yellow);                // 지브 (+z 방향)
                B({ t.x, my, t.z - 7.0f }, { 2, 2, 14 }, yellow);
                B({ t.x, my - 1.5f, t.z - 12.0f }, { 4, 5, 4 }, concrete);        // 평형추
                B({ t.x + 2.2f, my - 3.0f, t.z + 2.0f }, { 3, 3, 3 }, steel);      // 운전실
                B({ t.x, my - 18.0f, t.z + 42.0f }, { 0.25f, 35, 0.25f }, dark);  // 와이어
                B({ t.x, my - 36.0f, t.z + 42.0f }, { 1.5f, 1.5f, 1.5f }, yellow);
                B({ t.x, my - 37.5f, t.z + 42.0f }, { 8, 1, 1 }, steel);
                B({ t.x, my + 2.0f, t.z }, { 0.6f, 0.6f, 0.6f }, redLamp);
                bo::light({ t.x, my + 3.0f, t.z }, { 1.0f, 0.3f, 0.2f }, 25.0f);
                continue;
            }
            // 빌딩: 낮은 몸통 (0~ts) + 물러난 윗몸통 (ts~h)
            const Material& g1 = glass[rng() % 5];
            const Material& g2 = (rng() % 3 == 0) ? stone : glass[rng() % 5];
            B({ t.x, t.ts * 0.5f, t.z }, { t.wl, t.ts, t.wl }, g1);
            for (float y = 8; y < t.ts - 1; y += 8) B({ t.x, y, t.z }, { t.wl + 0.8f, 0.4f, t.wl + 0.8f }, band);
            if (t.h > t.ts) {
                B({ t.x, (t.ts + t.h) * 0.5f, t.z }, { t.wu, t.h - t.ts, t.wu }, g2);
                for (float y = t.ts + 8; y < t.h - 1; y += 8) B({ t.x, y, t.z }, { t.wu + 0.8f, 0.4f, t.wu + 0.8f }, band);
                bo::box({ t.x, t.ts + 0.5f, t.z + t.wl * 0.5f - 1.0f }, { 3, 1.0f, 1.2f }, green);   // 테라스 화분
            }
            bo::slab(t.x, t.z, 5.0f, t.wl + 3.0f, t.wl + 3.0f, stone, 0.3f);   // 1층 차양
            if (t.wl <= 18 && rng() % 2 == 0) {
                float sx = rng() % 2 ? 1.0f : -1.0f, sz = rng() % 2 ? 1.0f : -1.0f, h2 = rf(18, std::min(t.ts, 60.0f));
                B({ t.x + sx * 7.5f, h2 * 0.5f, t.z + sz * 7.5f }, { 7, h2, 7 }, stone);
            }
            // 옥상
            float wt = t.wu, h = t.h;
            if (i == 1 && j == 4) {   // 옥상 크레인 (+x 로 지브)
                B({ t.x, h + 11.0f, t.z }, { 2, 22, 2 }, yellow);
                B({ t.x + 22.0f, h + 21.0f, t.z }, { 45, 1.8f, 1.8f }, yellow);
                B({ t.x - 6.0f, h + 21.0f, t.z }, { 12, 1.8f, 1.8f }, yellow);
                B({ t.x - 10.0f, h + 19.0f, t.z }, { 3, 4, 3 }, concrete);
                B({ t.x + 35.0f, h + 6.0f, t.z }, { 0.25f, 30, 0.25f }, dark);
                B({ t.x + 35.0f, h - 9.5f, t.z }, { 1.5f, 1.5f, 1.5f }, yellow);
                bo::light({ t.x, h + 24.0f, t.z }, { 1.0f, 0.3f, 0.2f }, 25.0f);
                continue;
            }
            int roll = (int)(rng() % 10);
            if (roll < 3) {   // 헬기장
                bo::slab(t.x, t.z, h + 0.3f, wt - 2, wt - 2, dark, 0.3f);
                for (int s = -1; s <= 1; s += 2) bo::box({ t.x + s * 1.5f, h + 0.32f, t.z }, { 0.6f, 0.04f, 5 }, padMark, false);
                bo::box({ t.x, h + 0.32f, t.z }, { 3, 0.04f, 0.6f }, padMark, false);
                for (int sx = -1; sx <= 1; sx += 2)
                    for (int sz = -1; sz <= 1; sz += 2) bo::box({ t.x + sx * (wt * 0.5f - 1.5f), h + 0.5f, t.z + sz * (wt * 0.5f - 1.5f) }, { 0.4f, 0.4f, 0.4f }, padMark);
                if (padLights < 3) { bo::light({ t.x, h + 3.0f, t.z }, { 1.0f, 0.9f, 0.5f }, 20.0f); ++padLights; }
            } else if (roll < 7) {   // 물탱크 (다리 + 통)
                float wx = t.x + wt * 0.25f, wz = t.z - wt * 0.25f;
                for (int sx = -1; sx <= 1; sx += 2)
                    for (int sz = -1; sz <= 1; sz += 2) B({ wx + sx * 1.5f, h + 2.0f, wz + sz * 1.5f }, { 0.3f, 4, 0.3f }, steel);
                B({ wx, h + 6.0f, wz }, { 4, 4, 4 }, wood);
                B({ wx, h + 8.4f, wz }, { 3.4f, 0.8f, 3.4f }, wood);
                B({ wx, h + 9.2f, wz }, { 2, 0.8f, 2 }, dark);
            } else {   // 안테나
                float ah = rf(10, 25);
                B({ t.x, h + ah * 0.5f, t.z }, { 0.8f, ah, 0.8f }, steel);
                B({ t.x, h + ah + 0.4f, t.z }, { 0.8f, 0.8f, 0.8f }, redLamp);
            }
            for (int k = 0; k < 2; ++k) B({ t.x + rf(-wt * 0.3f, wt * 0.3f), h + 0.75f, t.z + rf(-wt * 0.3f, wt * 0.3f) }, { 3, 1.5f, 2 }, steel);
            if (rng() % 2 == 0)
                for (int s = -1; s <= 1; s += 2) {
                    B({ t.x, h + 0.5f, t.z + s * (wt * 0.5f - 0.15f) }, { wt, 1.0f, 0.3f }, band);
                    B({ t.x + s * (wt * 0.5f - 0.15f), h + 0.5f, t.z }, { 0.3f, 1.0f, wt }, band);
                }
        }

    // ---------- 스카이브리지 ----------
    auto connect = [&](const Tw& a, const Tw& b, bool ax) {
        if (a.kind == 0 || b.kind == 0) return;
        glm::vec3 ca = { a.x, 0, a.z }, cb = { b.x, 0, b.z };
        // 테라스 높이가 같으면 테라스끼리 (바닥판 끝을 몸통 안 1m 까지)
        if (fabsf(a.ts - b.ts) < 0.1f) {
            float y = a.ts;
            bo::bridge(ca + A(ax, a.wl * 0.5f - 1.0f) + glm::vec3(0, y, 0), cb - A(ax, b.wl * 0.5f - 1.0f) + glm::vec3(0, y, 0), 4.0f, band, 1.2f, &rail);
        }
        if (a.kind == 2 || b.kind == 2) return;
        int n = 1 + (int)(rng() % 2);
        float top = std::min(a.h, b.h) - 8.0f;
        for (int k = 0; k < n && top > 22.0f; ++k) {
            float y = rf(20.0f, top);
            float fa = y < a.ts ? a.wl * 0.5f : a.wu * 0.5f, fb = y < b.ts ? b.wl * 0.5f : b.wu * 0.5f;
            glm::vec3 p = ca + A(ax, fa - 0.2f) + glm::vec3(0, y, 0), q = cb - A(ax, fb - 0.2f) + glm::vec3(0, y, 0);
            bo::bridge(p, q, 4.0f, band, 1.2f, &rail);
            float L = glm::length(q - p);
            B((p + q) * 0.5f + glm::vec3(0, 3.4f, 0), R(ax, L, 0.3f, 4.4f), band);   // 지붕
        }
    };
    for (int j = 0; j < 5; ++j)
        for (int i = 0; i + 1 < 5; ++i) connect(T[i][j], T[i + 1][j], true);
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j + 1 < 5; ++j) connect(T[i][j], T[i][j + 1], false);

    // ---------- 길: 차선, 차, 가판대, 가로등 ----------
    for (float s : S) {
        bo::box({ 0, 0.01f, s }, { 176, 0.02f, 0.3f }, line, false);
        bo::box({ s, 0.01f, 0 }, { 0.3f, 0.02f, 176 }, line, false);
    }
    auto vehicle = [&](float x, float z, bool ax, int type) {
        Material body = bo::mat(type == 1 ? carCols[5] : carCols[rng() % 5], -1, 4.0f, 0.5f, 32.0f);
        glm::vec3 c = { x, 0, z };
        if (type <= 1) {        // 승용차 / 택시
            bo::box(c + glm::vec3(0, 0.7f, 0), R(ax, 4.4f, 1.0f, 1.9f), body);
            bo::box(c + glm::vec3(0, 1.55f, 0), R(ax, 2.4f, 0.7f, 1.7f), dark);
        } else if (type == 2) { // 트럭
            bo::box(c + A(ax, 3.2f) + glm::vec3(0, 1.4f, 0), R(ax, 2.2f, 2.6f, 2.4f), body);
            bo::box(c + A(ax, -1.0f) + glm::vec3(0, 2.0f, 0), R(ax, 5.6f, 3.6f, 2.5f), concrete);
        } else {                // 버스
            bo::box(c + glm::vec3(0, 1.8f, 0), R(ax, 11.0f, 3.0f, 2.6f), body);
            bo::box(c + glm::vec3(0, 2.4f, 0), R(ax, 10.4f, 0.8f, 2.65f), dark, false);
        }
    };
    int seg = 0;
    for (float s : S)
        for (int i = 0; i < 5; ++i, ++seg)
            for (int d = 0; d < 2; ++d) {
                bool ax = d == 0;   // ax: x 방향 길 (z = s), 아니면 z 방향 길 (x = s)
                float c = G[i], lane = ((seg + d) % 2 ? 1.0f : -1.0f) * 3.5f;
                auto at = [&](float along, float off) { return ax ? glm::vec2(c + along, s + off) : glm::vec2(s + off, c + along); };
                glm::vec2 p = at(rf(-6, 6), lane);
                vehicle(p.x, p.y, ax, 2 + (int)(rng() % 2));        // 키 큰 차 하나
                p = at(rf(-8, 8), -lane);
                vehicle(p.x, p.y, ax, (int)(rng() % 2));
                if (rng() % 2 == 0) { p = at(rf(-8, 8), -lane); vehicle(p.x, p.y, ax, (int)(rng() % 2)); }
                if (rng() % 5 < 2) {   // 가운데 가판대
                    p = at(rf(-5, 5), 0.0f);
                    bo::box({ p.x, 1.3f, p.y }, { 2.6f, 2.6f, 2.6f }, wood);
                    bo::slab(p.x, p.y, 2.9f, 3.4f, 3.4f, band, 0.3f);
                    bo::box({ p.x, 3.4f, p.y }, { 2.0f, 0.8f, 0.2f }, sign, false);
                }
            }
    int lamps = 0;
    for (float sx : S)
        for (float sz : S) {
            float x = sx + 6.5f, z = sz + 6.5f;
            bo::column(x, z, 0.0f, 7.0f, 0.25f, band);
            bo::box({ x - 1.0f, 7.0f, z }, { 2.0f, 0.2f, 0.2f }, band);
            bo::box({ x - 2.0f, 6.8f, z }, { 0.8f, 0.3f, 0.5f }, streetLamp);
            if (fabsf(sx) < 20 || fabsf(sz) < 20) {   // 안쪽 가로등만 빛
                if (lamps < 8) { bo::light({ x - 2.0f, 6.0f, z }, { 1.0f, 0.85f, 0.6f }, 22.0f); ++lamps; }
            }
        }

    // ---------- 거리 크레인 (교차로 54, 54): 기둥 0~110, 지브 -x ----------
    {
        float cx = 54, cz = 54, my = 110;
        B({ cx, my * 0.5f, cz }, { 2.5f, my, 2.5f }, yellow);
        B({ cx - 25.0f, my, cz }, { 50, 2, 2 }, yellow);
        B({ cx + 8.0f, my, cz }, { 16, 2, 2 }, yellow);
        B({ cx + 14.0f, my - 2.5f, cz }, { 4, 5, 4 }, concrete);
        B({ cx + 1.5f, my - 3.0f, cz + 2.2f }, { 3, 3, 3 }, steel);
        B({ cx - 34.0f, my - 20.0f, cz }, { 0.25f, 38, 0.25f }, dark);
        B({ cx - 34.0f, my - 40.0f, cz }, { 1.5f, 1.5f, 1.5f }, yellow);
        B({ cx - 34.0f, my - 41.5f, cz }, { 1, 1, 8 }, steel);
        B({ cx, my + 2.0f, cz }, { 0.6f, 0.6f, 0.6f }, redLamp);
        bo::light({ cx, my + 3.0f, cz }, { 1.0f, 0.3f, 0.2f }, 25.0f);
    }

    // ---------- 위 80m+: 비행선, 헬기 ----------
    {
        glm::vec3 b = { -30, 150, 12 };
        B(b, { 34, 9, 10 }, glass[4]);
        B(b + glm::vec3(-14, 0, 0), { 6, 7, 8 }, glass[4]);
        B(b + glm::vec3(16, 0, 0), { 4, 5, 6 }, glass[4]);
        B(b + glm::vec3(-17, 0, 0), { 3, 8, 0.4f }, band);
        B(b + glm::vec3(-17, 0, 0), { 3, 0.4f, 8 }, band);
        B(b + glm::vec3(2, -5.5f, 0), { 8, 2, 3 }, dark);
        B(b + glm::vec3(4, -1.0f, 5.05f), { 14, 4, 0.1f }, sign, false);
        bo::light(b + glm::vec3(0, -8, 0), { 0.6f, 0.85f, 1.0f }, 40.0f);
    }
    for (const glm::vec4& hc : { glm::vec4(20, 118, -30, 1), glm::vec4(-50, 104, 40, 0) }) {
        glm::vec3 c = { hc.x, hc.y, hc.z };
        bool ax = hc.w > 0.5f;
        B(c, R(ax, 6.0f, 2.6f, 2.6f), dark);
        B(c + A(ax, -5.5f) + glm::vec3(0, 0.4f, 0), R(ax, 6.0f, 0.8f, 0.8f), dark);
        B(c + A(ax, -8.2f) + glm::vec3(0, 1.2f, 0), R(ax, 0.6f, 2.0f, 0.3f), dark);
        B(c + glm::vec3(0, 1.9f, 0), { 11, 0.15f, 0.6f }, steel);
        B(c + glm::vec3(0, 1.9f, 0), { 0.6f, 0.15f, 11 }, steel);
        B(c + glm::vec3(0, -1.8f, 0), R(ax, 5.0f, 0.2f, 2.8f), steel);
        bo::light(c + glm::vec3(0, -3, 0), { 1.0f, 1.0f, 0.9f }, 22.0f);
    }
    bo::light({ 0, 100, 0 }, { 0.8f, 0.85f, 0.95f }, 70.0f);
    bo::light({ -50, 60, -50 }, { 0.8f, 0.85f, 0.95f }, 45.0f);
    bo::light({ 50, 60, 50 }, { 0.8f, 0.85f, 0.95f }, 45.0f);
}

}  // namespace r22

REGISTER_ROOM(RoomDef{ 22, "DOWNTOWN", nullptr, r22::build, nullptr, nullptr, STYLE_REAL });
