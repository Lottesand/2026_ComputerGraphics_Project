// 18번 칸: 마블 스타크 타워 (상자만 쓴 블록아웃, 배치는 독자 설계)
// 방 가운데에 속이 빈 유리 타워(바깥 반폭 16m → 104m 위로 13m, 가운데 16m 통로는 세로 포털 길로 비움)가 천장 가까이까지 솟고,
// 둘레 벽 쪽으로 맨해튼 아르데코 빌딩 9채가 계단식으로 서서 다리로 타워의 내민 데크와 이어진다.
// 바닥(0~20m): 로비(네 모서리 기둥, 문이 어긋난 유리벽, 안내 데스크), 노란 택시·화단·바리케이드·정류장·가판대, 공사 크레인 기둥.
// 가운데(20~80m): 타워 데크 D1(24, +x) D2(40, -x, 유리 바닥) D3(56, +z, 아이언맨 슈트 갠트리 5칸) D4(72, +x, 유리 바닥),
//                데크 ↔ 이웃 빌딩 다리 (D1-F, D2-B, D3-D), 빌딩 계단식 옥상, 떠 있는 아이언 리전 드론.
// 위(80m~): D5(88, -z)-H 다리, D6(104, -x)-I 다리, 착륙장(128, -z), 꼭대기 아크 리액터 고리·날개벽, 크레인 지브, 첨탑 둘.
// 오르는 길: 남쪽 긴 계단 (바닥 → D1 24), B 빌딩 동쪽 면 비상계단 (바닥 → 40, B-D2 다리).
#include "blockout.h"

// 비상계단: 건물 면 앞 지그재그. alongX 면 = z 가 face 인 면(아니면 x 가 face), out = 바깥 방향 ±1,
// a0..a1 = 면을 따라 쓰는 범위(14m 이상), floors 층 (한 층 4m, 칸 8개 0.5m씩). 층계참은 두 줄을 덮는다
static void fireEscape(bool alongX, float face, float out, float a0, float a1, int floors, const Material& m) {
    const float run = (a1 - a0 - 6.0f) / 8.0f;
    auto P = [&](float a, float depth, float y) {
        return alongX ? glm::vec3(a, y, face + out * depth) : glm::vec3(face + out * depth, y, a);
    };
    glm::vec3 ax = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    for (int k = 0; k < floors; ++k) {
        bool even = (k % 2) == 0;
        bo::stairs(P(even ? a0 + 3 : a1 - 3, even ? 0.6f : 1.8f, 4.0f * k), even ? ax : -ax, 8, 0.5f, run, 1.2f, m);
        float la = even ? a1 - 1.5f : a0 + 1.5f;
        bo::box(P(la, 1.2f, 4.0f * (k + 1) - 0.15f), alongX ? glm::vec3(3, 0.3f, 2.4f) : glm::vec3(2.4f, 0.3f, 3), m);
        bo::box(P(la, 2.35f, 4.0f * (k + 1) + 0.5f), alongX ? glm::vec3(3, 1.0f, 0.1f) : glm::vec3(0.1f, 1.0f, 3), m);
    }
}

struct Bld18 { float x0, x1, z0, z1, h, spire; int look; };

static void build() {
    std::mt19937 rng(18181u);
    auto U = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    bo::shell({ 0.55f, 0.62f, 0.72f }, { 0.28f, 0.28f, 0.30f });

    const Material glassT = bo::mat({ 0.45f, 0.60f, 0.72f }, TEX_GLASS, 4.0f, 0.9f, 96.0f);
    const Material glassFloor = bo::mat({ 0.55f, 0.78f, 0.90f }, TEX_GLASS, 3.0f, 0.9f, 96.0f);
    const Material glassRail = bo::mat({ 0.70f, 0.85f, 0.92f }, TEX_GLASS, 2.0f, 0.9f, 96.0f);
    const Material steelW = bo::metal({ 0.78f, 0.80f, 0.84f });
    const Material steelD = bo::metal({ 0.25f, 0.26f, 0.29f });
    const Material white = bo::mat({ 0.90f, 0.91f, 0.93f }, TEX_PANEL, 4.0f, 0.3f, 32.0f);
    const Material dark = bo::mat({ 0.18f, 0.19f, 0.22f }, TEX_PANEL, 4.0f);
    const Material walk = bo::mat({ 0.55f, 0.55f, 0.56f }, TEX_CONCRETE, 3.0f);
    const Material arc = bo::glow({ 0.45f, 0.9f, 1.0f }, 4.5f);
    const Material suitRed = bo::mat({ 0.70f, 0.08f, 0.06f }, TEX_METAL, 2.0f, 0.7f, 64.0f);
    const Material gold = bo::metal({ 0.90f, 0.72f, 0.30f });
    const Material silver = bo::metal({ 0.62f, 0.64f, 0.68f });
    const Material taxi = bo::mat({ 0.95f, 0.75f, 0.10f }, TEX_METAL, 3.0f, 0.6f, 48.0f);
    const Material planter = bo::mat({ 0.48f, 0.46f, 0.43f }, TEX_CONCRETE, 3.0f);
    const Material leaf = bo::mat({ 0.22f, 0.45f, 0.20f }, -1);
    const Material crate = bo::mat({ 0.55f, 0.50f, 0.42f }, TEX_CRATE, 2.0f);
    const Material craneY = bo::mat({ 0.95f, 0.70f, 0.10f }, TEX_METAL, 3.0f, 0.5f, 32.0f);
    const Material lampG = bo::glow({ 1.0f, 0.95f, 0.85f }, 3.0f);
    const Material redLight = bo::glow({ 1.0f, 0.2f, 0.15f }, 4.0f);
    const Material looks[4] = { bo::mat({ 0.70f, 0.66f, 0.58f }, TEX_CONCRETE, 5.0f),            // 석회암
                                bo::mat({ 0.45f, 0.34f, 0.28f }, TEX_TILE, 2.0f),                // 갈색 사암
                                bo::metal({ 0.55f, 0.57f, 0.60f }),                              // 강철
                                bo::mat({ 0.30f, 0.40f, 0.52f }, TEX_GLASS, 4.0f, 0.8f, 80.0f) };  // 파란 유리
    const glm::vec3 arcC(0.45f, 0.9f, 1.0f), lampC(1.0f, 0.95f, 0.85f), redC(1.0f, 0.25f, 0.2f);

    // 유리 난간 (축 정렬 선분, 윗면 y 위)
    auto rail = [&](float x0, float z0, float x1, float z1, float y) {
        bo::box({ (x0 + x1) * 0.5f, y + 0.55f, (z0 + z1) * 0.5f },
                { std::max(fabsf(x1 - x0), 0.1f), 1.1f, std::max(fabsf(z1 - z0), 0.1f) }, glassRail);
    };
    // 데크: 범위 + 윗면 + 재질, 밑에 받침
    auto deck = [&](float x0, float x1, float z0, float z1, float top, const Material& m) {
        bo::span({ x0, top - 1, z0 }, { x1, top, z1 }, m);
        float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, w = fabsf(x1 - x0), d = fabsf(z1 - z0);
        bo::box({ cx, top - 2.5f, cz }, { w * 0.6f, 2, d * 0.6f }, dark);
        bo::box({ cx, top - 4.0f, cz }, { w * 0.3f, 1.2f, d * 0.3f }, dark);
    };

    // ---------------- 스타크 타워 ----------------
    auto halfAt = [](float y) { return y <= 104.0f ? 16.0f : 13.0f; };
    // 문이 날 자리: (층 윗면, 면) 0:+x 1:-x 2:+z 3:-z
    struct Open { float y; int face; };
    const Open opens[] = { { 24, 0 }, { 40, 1 }, { 56, 2 }, { 72, 0 }, { 88, 3 }, { 104, 1 }, { 128, 3 } };
    for (int k = 0; k <= 17; ++k) {
        float y = 16.0f + 8.0f * k, h = halfAt(y);
        bo::span({ -h, y - 1.2f, -h }, { h, y, -8 }, white);
        bo::span({ -h, y - 1.2f, 8 }, { h, y, h }, white);
        bo::span({ -h, y - 1.2f, -8 }, { -8, y, 8 }, white);
        bo::span({ 8, y - 1.2f, -8 }, { h, y, 8 }, white);
        if (k == 17) break;
        float hu = halfAt(y + 8.0f);  // 위층 반폭에 맞춘 유리 띠
        for (int f = 0; f < 4; ++f) {
            bool open = false;
            for (const Open& o : opens) if (o.y == y && o.face == f) open = true;
            if (open) continue;
            float s = (f % 2 == 0) ? 1.0f : -1.0f;
            if (f < 2) bo::box({ s * (hu - 0.15f), y + 3.4f, 0 }, { 0.3f, 6.8f, hu * 2 }, glassT);
            else bo::box({ 0, y + 3.4f, s * (hu - 0.15f) }, { hu * 2, 6.8f, 0.3f }, glassT);
        }
    }
    // 모서리 기둥 (아래·위) + 세로 날개
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            bo::column(sx * 13.0f, sz * 13.0f, 0, 104, 6, steelW);
            bo::column(sx * 10.5f, sz * 10.5f, 104, 152, 5, steelW);
        }
    for (int s = -1; s <= 1; s += 2)
        for (float off : { -6.0f, 6.0f }) {
            bo::box({ s * 16.3f, 60, off }, { 0.6f, 88, 0.5f }, steelW);
            bo::box({ off, 60, s * 16.3f }, { 0.5f, 88, 0.6f }, steelW);
            bo::box({ s * 13.3f, 128, off * 0.8f }, { 0.6f, 48, 0.5f }, steelW);
            if (s > 0) bo::box({ off * 0.8f, 128, 13.3f }, { 0.5f, 48, 0.6f }, steelW);  // -z 면은 착륙장·리액터 자리라 비움
        }
    // 로비 (0~14.8): 문이 어긋난 유리벽 → 가운데를 지나는 긴 시야를 끊는다
    bo::span({ 15.7f, 0, -10 }, { 16, 14.8f, 2 }, glassT);
    bo::span({ -16, 0, -2 }, { -15.7f, 14.8f, 10 }, glassT);
    bo::span({ -10, 0, 15.7f }, { 2, 14.8f, 16 }, glassT);
    bo::span({ -2, 0, -16 }, { 10, 14.8f, -15.7f }, glassT);
    bo::span({ -6, 0, 9.5f }, { 6, 1.1f, 11.5f }, white);     // 안내 데스크
    bo::span({ -6, 1.1f, 9.5f }, { 6, 1.2f, 11.5f }, steelD);
    bo::light({ 0, 12, 12 }, lampC * 1.4f, 20.0f);
    bo::light({ 0, 12, -12 }, lampC * 1.4f, 20.0f);

    // 데크 + 난간
    deck(16, 38, -18, 6, 24, white);                  // D1
    rail(16, 6, 38, 6, 24); rail(38, -6, 38, 6, 24); rail(16, -18, 26, -18, 24); rail(34, -18, 38, -18, 24);
    deck(-40, -16, -6, 18, 40, glassFloor);           // D2
    rail(-40, -6, -16, -6, 40); rail(-40, -6, -40, 12, 40); rail(-40, 18, -16, 18, 40);
    deck(-10, 18, 16, 36, 56, white);                 // D3
    rail(-10, 16, -10, 36, 56); rail(18, 16, 18, 36, 56); rail(-10, 36, 14, 36, 56);
    deck(16, 34, -4, 20, 72, glassFloor);             // D4
    rail(16, -4, 34, -4, 72); rail(34, -4, 34, 20, 72); rail(16, 20, 34, 20, 72);
    deck(-20, 4, -34, -16, 88, white);                // D5
    rail(-20, -34, -20, -16, 88); rail(4, -34, 4, -16, 88); rail(-16, -34, 4, -34, 88);
    deck(-32, -16, -20, 4, 104, white);               // D6
    rail(-32, 4, -16, 4, 104); rail(-32, -16, -32, 4, 104); rail(-32, -20, -16, -20, 104);
    bo::light({ -28, 43, 6 }, arcC * 1.2f, 18.0f);
    bo::light({ 25, 75, 8 }, arcC * 1.2f, 18.0f);

    // 아이언맨 슈트 갠트리 (D3 위, 뒤쪽 줄)
    const float GT = 56.0f;
    for (int i = 0; i < 5; ++i) {
        float bx = -7.0f + i * 4.5f, bz = 32.0f;
        const Material& body = (i == 2) ? silver : suitRed;
        const Material& trim = (i == 2) ? steelD : gold;
        bo::slab(bx, bz, GT + 0.3f, 3, 3, dark, 0.3f);
        bo::column(bx - 1.6f, bz, GT, GT + 5, 0.4f, steelW);
        bo::column(bx + 1.6f, bz, GT, GT + 5, 0.4f, steelW);
        bo::box({ bx, GT + 5.2f, bz }, { 3.6f, 0.5f, 1.0f }, steelW);
        bo::box({ bx, GT + 2.5f, bz + 1.6f }, { 3.6f, 5.0f, 0.3f }, dark);
        bo::column(bx - 0.35f, bz, GT + 0.3f, GT + 1.8f, 0.45f, body);
        bo::column(bx + 0.35f, bz, GT + 0.3f, GT + 1.8f, 0.45f, body);
        bo::box({ bx, GT + 2.25f, bz }, { 1.1f, 0.9f, 0.6f }, body);
        bo::column(bx - 0.75f, bz, GT + 1.5f, GT + 2.6f, 0.35f, trim);
        bo::column(bx + 0.75f, bz, GT + 1.5f, GT + 2.6f, 0.35f, trim);
        bo::box({ bx, GT + 3.0f, bz }, glm::vec3(0.55f), body);
        bo::box({ bx, GT + 3.0f, bz - 0.29f }, { 0.4f, 0.3f, 0.05f }, trim);
        bo::box({ bx, GT + 2.3f, bz - 0.32f }, { 0.3f, 0.3f, 0.05f }, arc, false);
    }
    bo::light({ 2, GT + 4, 28 }, arcC * 1.5f, 18.0f);

    // 착륙장 (128, -z)
    bo::span({ -14, 126, -42 }, { 14, 128, -13 }, dark);
    bo::box({ 0, 124, -28 }, { 16, 4, 14 }, steelD);
    bo::box({ 0, 120.5f, -22 }, { 8, 3, 8 }, steelD);
    for (int i = 0; i < 12; ++i) {
        float a = i * (PI / 6.0f);
        bo::box({ cosf(a) * 9.0f, 128.03f, -28.0f + sinf(a) * 9.0f }, { 2.2f, 0.05f, 2.2f }, bo::glow({ 1.0f, 0.85f, 0.3f }, 1.5f), false);
    }
    for (int c = 0; c < 4; ++c)
        bo::box({ (c & 1) ? 13.3f : -13.3f, 128.3f, (c & 2) ? -13.7f : -41.3f }, glm::vec3(0.6f), redLight, false);
    bo::light({ 0, 131, -28 }, glm::vec3(1.0f, 0.85f, 0.4f) * 1.5f, 24.0f);

    // 꼭대기: 난간 고리, 날개벽, 아크 리액터
    bo::span({ -13, 152, -13 }, { 13, 153, -12.4f }, steelW);
    bo::span({ -13, 152, 12.4f }, { 13, 153, 13 }, steelW);
    bo::span({ -13, 152, -12.4f }, { -12.4f, 153, 12.4f }, steelW);
    bo::span({ 11, 152, -10 }, { 13, 172, 10 }, steelW);          // 날개벽
    for (int k = 0; k < 5; ++k) bo::box({ 13.05f, 162, -7.0f + k * 3.5f }, { 0.1f, 4, 2.4f }, arc, false);  // 이름판 글자
    for (int i = 0; i < 12; ++i) {
        float a = i * (PI / 6.0f);
        bo::box({ cosf(a) * 10.5f, 153.4f, sinf(a) * 10.5f }, { 2.2f, 0.6f, 2.2f }, arc, false);
        bo::box({ cosf(a) * 5.0f, 140 + sinf(a) * 5.0f, -13.25f }, { 1.6f, 1.6f, 0.3f }, arc, false);
    }
    bo::box({ 0, 140, -13.3f }, { 3.4f, 3.4f, 0.4f }, arc, false);
    bo::light({ 0, 140, -17 }, arcC * 3.0f, 40.0f);
    bo::light({ 0, 156, 0 }, arcC * 2.5f, 40.0f);

    // ---------------- 이웃 맨해튼 빌딩 (계단식) ----------------
    const Bld18 blds[] = {
        { -85, -56, -85, -56, 128, 16, 0 },   // A
        { -84, -60, 14, 44, 96, 0, 1 },       // B
        { -50, -24, 58, 85, 150, 18, 2 },     // C (뾰족 첨탑)
        { 14, 44, 60, 85, 110, 0, 3 },        // D
        { 56, 85, 40, 85, 84, 0, 0 },         // E
        { 60, 85, -40, -10, 138, 0, 3 },      // F
        { 30, 60, -85, -60, 100, 0, 1 },      // G
        { -34, -10, -85, -62, 120, 0, 0 },    // H
        { -84, -58, -44, -10, 112, 0, 2 },    // I
    };
    const int nB = (int)(sizeof(blds) / sizeof(blds[0]));
    for (int i = 0; i < nB; ++i) {
        const Bld18& b = blds[i];
        const Material& m = looks[b.look];
        float h1 = b.h * 0.62f, h2 = b.h * 0.82f;
        bo::span({ b.x0, 0, b.z0 }, { b.x1, h1, b.z1 }, m);
        bo::span({ b.x0 + 3, h1, b.z0 + 3 }, { b.x1 - 3, h2, b.z1 - 3 }, m);
        bo::span({ b.x0 + 6, h2, b.z0 + 6 }, { b.x1 - 6, b.h, b.z1 - 6 }, m);
        bo::span({ b.x0 - 1.5f, 0, b.z0 - 1.5f }, { b.x1 + 1.5f, 0.2f, b.z1 + 1.5f }, walk);
        bo::span({ b.x0 - 0.4f, h1 - 1, b.z0 - 0.4f }, { b.x1 + 0.4f, h1, b.z1 + 0.4f }, steelD);  // 띠 처마
        float cx = (b.x0 + b.x1) * 0.5f, cz = (b.z0 + b.z1) * 0.5f, w = b.x1 - b.x0, d = b.z1 - b.z0;
        for (float t : { -1.0f / 6.0f, 1.0f / 6.0f }) {  // 세로 기둥 띠
            bo::box({ cx + t * w, h1 * 0.5f, b.z0 - 0.2f }, { 0.8f, h1, 0.4f }, steelD);
            bo::box({ cx + t * w, h1 * 0.5f, b.z1 + 0.2f }, { 0.8f, h1, 0.4f }, steelD);
            bo::box({ b.x0 - 0.2f, h1 * 0.5f, cz + t * d }, { 0.4f, h1, 0.8f }, steelD);
            if (i != 1) bo::box({ b.x1 + 0.2f, h1 * 0.5f, cz + t * d }, { 0.4f, h1, 0.8f }, steelD);  // B 동쪽 면은 비상계단 자리
        }
        float top = b.h;
        if (w > 20 && d > 20) {
            for (int k = 0; k < 3; ++k) {
                float in = 9.0f + k * 2.0f;
                if (w - 2 * in < 2 || d - 2 * in < 2) break;
                bo::span({ b.x0 + in, top, b.z0 + in }, { b.x1 - in, top + 3, b.z1 - in }, m);
                top += 3;
            }
        }
        if (b.spire > 0) {
            bo::column(cx, cz, top, top + b.spire, 1.2f, steelW);
            bo::box({ cx, top + b.spire + 0.4f, cz }, glm::vec3(0.8f), redLight, false);
            bo::light({ cx, top + b.spire, cz }, redC * 1.2f, 14.0f);
        }
    }
    // 데크 ↔ 빌딩 다리
    bo::bridge({ 38, 24, -12 }, { 60, 24, -12 }, 4, white, 1.1f, &glassRail);        // D1 - F
    bo::bridge({ -40, 40, 15 }, { -60, 40, 15 }, 6, glassFloor, 0.0f);              // D2 - B (북쪽 난간은 비상계단 자리 비움)
    rail(-60, 12, -40, 12, 40); rail(-57, 18, -40, 18, 40);
    bo::bridge({ 16, 56, 36 }, { 16, 56, 60 }, 4, white, 1.1f, &glassRail);         // D3 - D
    bo::bridge({ -18, 88, -34 }, { -18, 88, -65 }, 4, glassFloor, 1.1f, &glassRail); // D5 - H (둘째 단 면)
    bo::bridge({ -32, 104, -18 }, { -64, 104, -18 }, 4, white, 1.1f, &glassRail);   // D6 - I (셋째 단 면)

    // 오르는 길 1: 남쪽 긴 계단 → D1
    bo::stairs({ 30, 0, -60 }, { 0, 0, 1 }, 48, 0.5f, 0.875f, 5, white);
    // 오르는 길 2: B 동쪽 면 비상계단 → 40 (B-D2 다리)
    fireEscape(false, -60, 1, 17, 33, 10, steelD);

    // ---------------- 공사 크레인 ----------------
    bo::column(44, -44, 0, 140, 3, craneY);
    bo::span({ 0, 136, -45.5f }, { 44, 139, -42.5f }, craneY);          // 지브 (타워 쪽)
    bo::span({ 44, 136, -45 }, { 60, 138.5f, -43 }, craneY);            // 반대 지브
    bo::span({ 55, 131, -46 }, { 60, 136, -42 }, dark);                 // 평형추
    bo::span({ 42, 132, -48 }, { 46, 136, -45.5f }, white);             // 운전실
    bo::column(12, -44, 100.5f, 136, 0.15f, steelD);                    // 줄 + 갈고리 덩이
    bo::box({ 12, 99.5f, -44 }, { 2, 2, 2 }, craneY);
    bo::box({ 44, 140.4f, -44 }, glm::vec3(0.8f), redLight, false);
    bo::light({ 44, 141, -44 }, redC * 1.2f, 14.0f);

    // ---------------- 떠 있는 아이언 리전 드론 ----------------
    auto inBld = [&](float x, float z, float m) {
        for (int i = 0; i < nB; ++i)
            if (x > blds[i].x0 - m && x < blds[i].x1 + m && z > blds[i].z0 - m && z < blds[i].z1 + m) return true;
        return false;
    };
    for (int i = 0, tries = 0; i < 12 && tries < 200; ++tries) {
        float a = U(0, 2 * PI), r = U(26, 62), x = cosf(a) * r, z = sinf(a) * r, y = U(70, 130);
        if (inBld(x, z, 3) || fabsf(x) < 20 || fabsf(z) < 20) continue;
        bo::box({ x, y, z }, { 1.2f, 1.6f, 0.8f }, (i % 3 == 0) ? silver : suitRed);
        bo::box({ x, y + 1.15f, z }, glm::vec3(0.6f), gold);
        bo::box({ x, y - 1.0f, z }, { 0.6f, 0.2f, 0.6f }, arc, false);
        ++i;
    }

    // ---------------- 바닥: 길 위 엄폐물 ----------------
    auto cab = [&](float x, float z, bool alongX) {
        bo::box({ x, 0.75f, z }, alongX ? glm::vec3(4.6f, 1.1f, 2.0f) : glm::vec3(2.0f, 1.1f, 4.6f), taxi);
        bo::box({ x, 1.7f, z }, alongX ? glm::vec3(2.4f, 0.8f, 1.8f) : glm::vec3(1.8f, 0.8f, 2.4f), taxi);
        bo::box({ x, 2.2f, z }, { 0.8f, 0.2f, 0.3f }, lampG, false);
    };
    auto van = [&](float x, float z, bool alongX) {
        bo::box({ x, 1.4f, z }, alongX ? glm::vec3(6, 2.8f, 2.4f) : glm::vec3(2.4f, 2.8f, 6), white);
    };
    auto tree = [&](float x, float z) {
        bo::span({ x - 1.6f, 0, z - 1.6f }, { x + 1.6f, 1.0f, z + 1.6f }, planter);
        bo::column(x, z, 1.0f, 3.5f, 0.4f, crate);
        bo::box({ x, 4.5f, z }, { 3, 2.4f, 3 }, leaf);
    };
    auto shelter = [&](float x, float z) {
        bo::span({ x - 3, 0, z - 0.1f }, { x + 3, 2.6f, z + 0.1f }, glassRail);
        bo::span({ x - 3.2f, 2.6f, z - 1.4f }, { x + 3.2f, 2.8f, z + 0.2f }, steelD);
        bo::column(x - 3, z - 1.2f, 0, 2.6f, 0.15f, steelD);
        bo::column(x + 3, z - 1.2f, 0, 2.6f, 0.15f, steelD);
    };
    // 긴 시야를 끊는 자리 (손으로 둔 것)
    bo::span({ 34, 0, 18.5f }, { 38, 3, 21.5f }, dark);   // 가판대
    shelter(-36, 22); van(62, 20, true); van(-30, -20, true);
    bo::span({ -2.5f, 0, -22.6f }, { 2.5f, 1.2f, -21.4f }, walk);   // 바리케이드
    bo::span({ 18, 0, -41.5f }, { 22, 3, -38.5f }, dark);
    tree(20, 26); shelter(-20, -40); van(-20, 40, false);
    bo::span({ -21.5f, 0, 1 }, { -18.5f, 1.2f, 5 }, walk);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) bo::span({ sx * 22.0f - 2, 0, sz * 22.0f - 0.6f }, { sx * 22.0f + 2, 1.2f, sz * 22.0f + 0.6f }, walk);
    // 가로등
    const glm::vec2 lamps[] = { { 24, 24 }, { -24, 24 }, { 24, -24 }, { -24, -24 }, { 48, 0 }, { -48, 0 }, { 0, 48 }, { 0, -48 } };
    for (const glm::vec2& p : lamps) {
        bo::column(p.x, p.y, 0, 6, 0.25f, steelD);
        bo::box({ p.x, 6.1f, p.y }, { 0.7f, 0.3f, 0.7f }, lampG, false);
        bo::light({ p.x, 5.8f, p.y }, lampC * 1.3f, 15.0f);
    }
    // 잡동사니: 11m 격자를 흔들어 (빌딩·타워·계단·비상계단·크레인 자리는 건너뜀)
    for (float x = -82.5f; x <= 82.6f; x += 11)
        for (float z = -82.5f; z <= 82.6f; z += 11) {
            float px = x + U(-2.5f, 2.5f), pz = z + U(-2.5f, 2.5f), pick = U(0, 1);
            if (inBld(px, pz, 4) || (fabsf(px) < 20 && fabsf(pz) < 20)) continue;
            if (px > 25 && px < 35 && pz > -62 && pz < -16) continue;
            if (px > -63 && px < -54 && pz > 12 && pz < 36) continue;
            if (fabsf(px - 44) < 5 && fabsf(pz + 44) < 5) continue;
            if (fabsf(px) < 27 && fabsf(pz) < 27 && U(0, 1) < 0.5f) continue;
            bool ax = U(0, 1) < 0.5f;
            if (pick < 0.35f) cab(px, pz, ax);
            else if (pick < 0.55f) tree(px, pz);
            else if (pick < 0.75f) bo::box({ px, 0.6f, pz }, ax ? glm::vec3(5, 1.2f, 0.7f) : glm::vec3(0.7f, 1.2f, 5), walk);
            else if (pick < 0.9f) {
                bo::box({ px, 1, pz }, glm::vec3(2), crate);
                bo::box({ px + 0.3f, 3, pz - 0.2f }, glm::vec3(2), crate);
                if (U(0, 1) < 0.5f) bo::box({ px + 2.1f, 1, pz }, glm::vec3(2), crate);
            } else van(px, pz, ax);
        }
}

REGISTER_ROOM(RoomDef{ 18, "STARK TOWER", nullptr, build, nullptr, nullptr, STYLE_REAL });
