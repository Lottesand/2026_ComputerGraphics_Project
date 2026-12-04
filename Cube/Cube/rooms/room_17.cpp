// 17번 칸: 필름 느와르 — 비 오는 1940년대 밤 도시 한 블록. 흑백 + 빨강은 room_17_post.glsl, 젖은 길·창·빛 번짐은 room_17.frag (컨셉: assets/rooms/17/LAYOUT.md)
// 벽에서 떨어져 선 벽돌 공동주택 19채가 가운데 광장을 둘러싸고, 골목은 일부러 어긋나 긴 시야가 없다.
// 바닥(0~20m): 젖은 아스팔트 광장·거리, 트럭·버스·자동차·쓰레기통·가로등·신문 가판대, 2층 모텔과 네온 간판, 고가철도 기둥.
// 가운데(20~80m): 고가철도(윗면 24m, 역·세워 둔 전동차), 건물 정면의 지그재그 비상계단 셋, x=-30 의 지붕 덮인 육교(윗면 40),
//                광장 옆 강철 격자탑 둘(광고판·전파탑), 골목 위 빨랫줄, 옥상 물탱크, 블라인드 창 불빛.
// 위(80m~): 높은 건물 옥상 안테나, 천장 아래 강철 들보 격자와 매달린 추·간판.
// 오르는 길: 역 계단 (바닥 → 고가 24), 비상계단 셋 (N2 남쪽 면 → 48 옥상·40 육교, S5 북쪽 면 → 48, W1 동쪽 면 → 32).
#include "blockout.h"

// 계단 한 줄: 얇은 디딤판(0.14m, 밟힌다) + 양옆 기울어진 옆판 + 난간 살 + 기울어진 손잡이. 옆판·살은 막지 않고 손잡이만 막는다.
// 기울기는 축 정렬 상자로만 그릴 수 있어 한 칸을 sub 조각으로 나눠 높이를 조금씩 올린다
static void stairs17(glm::vec3 from, glm::vec3 dir, int n, float rise, float run, float width,
                     const Material& tread, const Material& rail, int sub = 2) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0, dir.x)), along = glm::abs(dir);
    glm::vec3 sideV = glm::vec3(dir.z, 0, -dir.x);
    // s = 계단 시작에서 잰 거리, yOff = 디딤 모서리 선에서 위로, h = 두께
    auto bar = [&](float sgn, float yOff, float h, float w, bool solid) {
        for (int j = 0; j < n * sub; ++j) {
            float s = run * (j + 0.5f) / sub;
            glm::vec3 c = from + dir * s + sideV * sgn;
            float y = from.y + rise * (s / run + 0.5f) + yOff;
            bo::box({ c.x, y, c.z }, side * w + along * (run / sub) + glm::vec3(0, h + rise / sub, 0), rail, solid);
        }
    };
    for (int i = 0; i < n; ++i) {
        float top = from.y + rise * (i + 1);
        glm::vec3 c = from + dir * (run * (i + 0.5f));
        bo::box({ c.x, top - 0.07f, c.z }, side * width + along * run + glm::vec3(0, 0.14f, 0), tread);
        if (i % 2 == 0)
            for (float sgn : { -1.0f, 1.0f }) {
                glm::vec3 b = c + sideV * (sgn * (width * 0.5f - 0.05f));
                bo::box({ b.x, top + 0.47f, b.z }, glm::vec3(0.05f, 0.94f, 0.05f), rail, false);
            }
    }
    for (float sgn : { -1.0f, 1.0f }) {
        bar(sgn * (width * 0.5f + 0.04f), -0.3f, 0.4f, 0.08f, false);   // 옆판
        bar(sgn * (width * 0.5f - 0.05f), 0.95f, 0.06f, 0.07f, true);   // 손잡이
    }
}

// 비상계단: 건물 면 앞 지그재그. alongX 면 = z 가 face 인 면(아니면 x 가 face), out = 바깥 방향 ±1,
// a0..a1 = 면을 따라 쓰는 범위(14m 이상), floors 층 (한 층 4m, 칸 8개 0.5m씩). 층계참은 두 줄을 덮는다
static void fireEscape(bool alongX, float face, float out, float a0, float a1, int floors, const Material& m) {
    const float run = (a1 - a0 - 6.0f) / 8.0f;
    auto P = [&](float a, float depth, float y) {
        return alongX ? glm::vec3(a, y, face + out * depth) : glm::vec3(face + out * depth, y, a);
    };
    auto S = [&](float a, float depth) { return alongX ? glm::vec3(a, 0, depth) : glm::vec3(depth, 0, a); };
    glm::vec3 ax = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    for (int k = 0; k < floors; ++k) {
        bool even = (k % 2) == 0;
        stairs17(P(even ? a0 + 3 : a1 - 3, even ? 0.6f : 1.8f, 4.0f * k), even ? ax : -ax, 8, 0.5f, run, 1.2f, m, m);
        float la = even ? a1 - 1.5f : a0 + 1.5f, end = even ? a1 - 0.05f : a0 + 0.05f, y = 4.0f * (k + 1);
        bo::box(P(la, 1.2f, y - 0.07f), S(3, 2.4f) + glm::vec3(0, 0.14f, 0), m);              // 층계참 (얇은 판)
        // 층계참 난간: 바깥 긴 변과 끝 짧은 변에 손잡이(막음) + 가운데 가로대 + 살
        bo::box(P(la, 2.35f, y + 1.0f), S(3, 0.07f) + glm::vec3(0, 0.07f, 0), m);
        bo::box(P(end, 1.2f, y + 1.0f), S(0.07f, 2.4f) + glm::vec3(0, 0.07f, 0), m);
        bo::box(P(la, 2.35f, y + 0.5f), S(3, 0.05f) + glm::vec3(0, 0.05f, 0), m, false);
        bo::box(P(end, 1.2f, y + 0.5f), S(0.05f, 2.4f) + glm::vec3(0, 0.05f, 0), m, false);
        for (int b = 0; b < 6; ++b) {
            bo::box(P(la - 1.25f + b * 0.5f, 2.35f, y + 0.5f), glm::vec3(0.04f, 1.0f, 0.04f), m, false);
            if (b < 5) bo::box(P(end, 0.2f + b * 0.5f, y + 0.5f), glm::vec3(0.04f, 1.0f, 0.04f), m, false);
        }
        bo::column(alongX ? la + 1.45f * (even ? 1.0f : -1.0f) : face + out * 2.35f, alongX ? face + out * 2.35f : la + 1.45f * (even ? 1.0f : -1.0f),
                   y - 4.0f, y, 0.08f, m);                                                      // 층계참을 받치는 기둥
    }
}

struct Bld17 { float x0, x1, z0, z1, h; int look; };

static void build() {
    std::mt19937 rng(17171u);
    auto U = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    const float TOP = bo::TOP;
    bo::shell({ 0.08f, 0.08f, 0.10f }, { 0.10f, 0.10f, 0.11f });
    // 젖은 아스팔트 (무늬 10). 한 장이면 가운데가 바닥 포털 자리라 지워지므로 사분면 넷, texScale = 사분면 번호
    for (int q = 0; q < 4; ++q)
        addBox({ (q & 1 ? 0.5f : -0.5f) * bo::H, 0.04f, (q & 2 ? 0.5f : -0.5f) * bo::H }, { bo::H, 0.04f, bo::H },
               Material{ { 0.05f, 0.05f, 0.05f }, 1.0f, 200.0f, 0.0f, 10, -1, (float)q }, false);

    // 벽돌 공동주택: room_17.frag 무늬 8 (창 격자). texScale = 상자 바닥 높이 (건물은 모두 땅에서 선다)
    const Material bricks[3] = { Material{ { 0.36f, 0.22f, 0.19f }, 0.08f, 20.0f, 0.0f, 8, -1, 0.0f },
                                 Material{ { 0.30f, 0.26f, 0.24f }, 0.08f, 20.0f, 0.0f, 8, -1, 0.0f },
                                 Material{ { 0.50f, 0.44f, 0.36f }, 0.08f, 20.0f, 0.0f, 8, -1, 0.0f } };
    const Material cloth = bo::mat({ 0.75f, 0.74f, 0.70f }, -1);
    const Material cornice = bo::mat({ 0.20f, 0.19f, 0.19f }, TEX_CONCRETE, 3.0f);
    const Material iron = bo::metal({ 0.12f, 0.12f, 0.13f });
    const Material steel = bo::metal({ 0.22f, 0.22f, 0.24f });
    const Material walk{ { 0.33f, 0.33f, 0.34f }, 0.4f, 60.0f, 0.0f, 11 };   // 인도 (무늬 11)
    const Material tankWood = bo::mat({ 0.32f, 0.24f, 0.18f }, TEX_CRATE, 2.0f);
    const Material dumpster = bo::mat({ 0.16f, 0.24f, 0.18f }, TEX_METAL, 2.0f, 0.4f, 24.0f);
    const Material darkGlass = bo::mat({ 0.05f, 0.06f, 0.08f }, TEX_GLASS, 3.0f, 0.9f, 96.0f);
    const Material carPaint = bo::mat({ 0.05f, 0.05f, 0.06f }, TEX_METAL, 3.0f, 0.8f, 64.0f);
    const Material crate = bo::mat({ 0.40f, 0.32f, 0.22f }, TEX_CRATE, 1.5f);
    const Material warm = bo::glow({ 1.0f, 0.78f, 0.45f }, 2.2f);
    const Material lamp = bo::glow({ 1.0f, 0.85f, 0.6f }, 4.0f);
    const Material neonRed = bo::glow({ 1.0f, 0.15f, 0.2f }, 4.0f);
    const Material neonPink = bo::glow({ 1.0f, 0.3f, 0.7f }, 3.5f);
    const Material neonBlue = bo::glow({ 0.3f, 0.6f, 1.0f }, 3.0f);
    const Material rain = bo::glow({ 0.6f, 0.65f, 0.75f }, 0.4f);
    const glm::vec3 lampC(1.0f, 0.8f, 0.55f), blueC(0.3f, 0.6f, 1.0f);

    // ---------------- 건물 ----------------
    const Bld17 blds[] = {
        { -85, -50, 32, 60, 60, 1 }, { -44, -12, 34, 58, 48, 0 }, { -6, 24, 42, 85, 80, 2 }, { 30, 58, 30, 56, 40, 1 },
        { 64, 85, 30, 85, 72, 0 },   { -85, -50, 66, 85, 36, 2 }, { -44, -12, 64, 85, 56, 1 }, { 30, 58, 62, 85, 52, 0 },
        { -85, -56, -60, -30, 44, 0 }, { -50, -22, -56, -30, 64, 1 }, { -16, 16, -85, -46, 52, 2 }, { 22, 52, -58, -30, 76, 0 },
        { 58, 85, -52, -30, 48, 2 },  { -85, -56, -85, -66, 68, 1 }, { 22, 52, -85, -64, 44, 1 }, { 58, 85, -85, -58, 60, 0 },
        { -85, -58, -24, 26, 32, 2 }, { 46, 70, -14, 14, 12, 0 },    { 76, 85, -26, 26, 56, 1 },
    };
    const int nB = (int)(sizeof(blds) / sizeof(blds[0]));
    for (int i = 0; i < nB; ++i) {
        const Bld17& b = blds[i];
        const Material& wallM = bricks[b.look];
        bo::span({ b.x0, 0, b.z0 }, { b.x1, b.h, b.z1 }, wallM);
        bo::span({ b.x0 - 0.6f, b.h - 1.2f, b.z0 - 0.6f }, { b.x1 + 0.6f, b.h, b.z1 + 0.6f }, cornice);
        bo::span({ b.x0 - 1.5f, 0, b.z0 - 1.5f }, { b.x1 + 1.5f, 0.2f, b.z1 + 1.5f }, walk);  // 보도
        float cx = (b.x0 + b.x1) * 0.5f, cz = (b.z0 + b.z1) * 0.5f, w = b.x1 - b.x0, d = b.z1 - b.z0;
        // 옥상 계단실
        if (b.h > 30 && i % 3 != 1) bo::span({ cx - 3, b.h, cz - 3 }, { cx + 2, b.h + 4, cz + 3 }, cornice);
        // 옥상 물탱크
        if (b.h > 35 && i % 2 == 0) {
            float tx = cx + w * 0.22f, tz = cz - d * 0.2f;
            for (int c = 0; c < 4; ++c)
                bo::column(tx + ((c & 1) ? 2.2f : -2.2f), tz + ((c & 2) ? 2.2f : -2.2f), b.h, b.h + 5, 0.5f, iron);
            bo::slab(tx, tz, b.h + 5.3f, 5.6f, 5.6f, iron, 0.3f);
            bo::box({ tx, b.h + 8.3f, tz }, { 5.2f, 6, 5.2f }, tankWood);
            bo::box({ tx, b.h + 11.8f, tz }, { 4.2f, 1.0f, 4.2f }, tankWood);
            bo::box({ tx, b.h + 12.6f, tz }, { 2.2f, 0.8f, 2.2f }, tankWood);
        }
        // 광장 쪽 면: 층 띠 창 + 블라인드 불빛 창 + 차양
        bool faceX = fabsf(cx) > fabsf(cz);
        float face = faceX ? (cx > 0 ? b.x0 : b.x1) : (cz > 0 ? b.z0 : b.z1);
        float outS = faceX ? (cx > 0 ? -1.0f : 1.0f) : (cz > 0 ? -1.0f : 1.0f);
        float l0 = faceX ? b.z0 : b.x0, l1 = faceX ? b.z1 : b.x1, len = l1 - l0, lm = (l0 + l1) * 0.5f;
        auto at = [&](float lat, float y, float depth) {
            return faceX ? glm::vec3(face + outS * depth, y, lat) : glm::vec3(lat, y, face + outS * depth);
        };
        auto sz3 = [&](float lat, float y, float depth) {
            return faceX ? glm::vec3(depth, y, lat) : glm::vec3(lat, y, depth);
        };
        int lit = std::max(2, (int)(b.h / 16));
        for (int k = 0; k < lit; ++k) {
            float y = 4.0f * (1 + (int)U(0, b.h / 4.0f - 2)) + 1.2f, lat = U(l0 + 2.5f, l1 - 2.5f);
            for (int s = 0; s < 4; ++s) bo::box(at(lat, y + s * 0.4f, 0.12f), sz3(2.2f, 0.18f, 0.06f), warm, false);
        }
        if (b.h > 14) bo::box(at(lm, 4.2f, 1.2f), sz3(std::min(len - 4, 10.0f), 0.3f, 2.4f), cornice);  // 가게 차양
        if (i % 4 == 0)     // 불 켜진 가게 창: 블라인드 살 여섯 (room_17.frag blindLight 가 같은 창으로 살 그림자를 거리에 드리운다)
            for (int s = 0; s < 6; ++s) bo::box(at(lm, 0.8f + 0.4f * (s + 0.75f), 0.1f), sz3(std::min(len - 4, 9.0f), 0.2f, 0.2f), warm, false);
        else bo::box(at(lm, 2.0f, 0.1f), sz3(std::min(len - 4, 9.0f), 2.4f, 0.2f), darkGlass, false);
    }

    // 비상계단 (오르는 길)
    fireEscape(true, 34, -1, -28, -12, 12, iron);    // N2 남쪽 면 → 48 옥상 (10층 층계참 40 = 육교)
    fireEscape(true, -30, 1, 60, 76, 12, iron);      // S5 북쪽 면 → 48 옥상
    fireEscape(false, -58, 1, 2, 18, 8, iron);       // W1 동쪽 면 → 32 옥상
    // 장식 비상계단 (층계참만)
    for (int k = 1; k < 10; ++k) {
        bo::box({ 40, 4.0f * k, 29 }, { 8, 0.3f, 2.2f }, iron);   // N4 남쪽 면
        bo::box({ -36, 4.0f * k, -28.9f }, { 8, 0.3f, 2.2f }, iron);  // S2 북쪽 면
        for (auto [x, z] : { std::pair{ 40.0f, 27.95f }, std::pair{ -36.0f, -27.85f } }) {   // 발코니 난간: 손잡이 + 가로대 + 살
            bo::box({ x, 4.0f * k + 1.1f, z }, { 8, 0.07f, 0.07f }, iron, false);
            bo::box({ x, 4.0f * k + 0.6f, z }, { 8, 0.05f, 0.05f }, iron, false);
            for (int b = 0; b <= 16; ++b) bo::box({ x - 4 + b * 0.5f, 4.0f * k + 0.6f, z }, { 0.04f, 1.0f, 0.04f }, iron, false);
        }
    }

    // ---------------- 고가철도 (윗면 24) ----------------
    const float EY = 24.0f;
    bo::span({ -58, EY - 2, -22 }, { 76, EY, -14 }, steel);
    bo::span({ -58, EY - 3.5f, -22 }, { 76, EY - 2, -21.4f }, iron);
    bo::span({ -58, EY - 3.5f, -14.6f }, { 76, EY - 2, -14 }, iron);
    bo::span({ -58, EY, -20.2f }, { 76, EY + 0.3f, -19.8f }, iron);
    bo::span({ -58, EY, -16.2f }, { 76, EY + 0.3f, -15.8f }, iron);
    for (float x = -46; x <= 74; x += 12) {
        bo::column(x, -21.5f, 0, EY - 3.5f, 1.0f, steel);
        bo::column(x, -14.5f, 0, EY - 3.5f, 1.0f, steel);
        bo::span({ x - 0.5f, EY - 3.5f, -22 }, { x + 0.5f, EY - 2.5f, -14 }, iron);
    }
    // 세워 둔 전동차 셋
    for (int c = 0; c < 3; ++c) {
        float x0 = 30.0f + c * 12.0f;
        bo::span({ x0, EY + 0.3f, -19.6f }, { x0 + 11, EY + 3.9f, -16.4f }, steel);
        bo::span({ x0 + 0.2f, EY + 3.9f, -19.4f }, { x0 + 10.8f, EY + 4.3f, -16.6f }, cornice);
        bo::box({ x0 + 5.5f, EY + 2.6f, -19.65f }, { 9, 0.8f, 0.05f }, warm, false);
        bo::box({ x0 + 5.5f, EY + 2.6f, -16.35f }, { 9, 0.8f, 0.05f }, warm, false);
    }
    bo::light({ 48, EY + 3, -18 }, lampC * 1.5f, 20.0f);
    // 역: 승강장 + 지붕 + 기둥 + 간판, 거리에서 오르는 계단 (오르는 길)
    bo::span({ -24, EY - 1, -14 }, { -10, EY, -6 }, walk);
    bo::span({ -25, EY + 4.6f, -22.5f }, { -9, EY + 5, -5.5f }, cornice);
    for (float x : { -24.0f, -17.0f, -10.0f })
        for (float z : { -21.8f, -6.2f }) bo::column(x, z, EY, EY + 4.6f, 0.4f, iron);
    bo::box({ -17, EY + 4.0f, -5.6f }, { 6, 0.8f, 0.1f }, neonBlue, false);
    stairs17({ -56, 0, -8 }, { 1, 0, 0 }, 48, 0.5f, 0.8f, 4, walk, iron);
    for (float x = -54; x < -17; x += 4) bo::column(x, -8, 0, 0.5f * (x + 56) / 0.8f - 0.2f, 0.25f, iron);  // 계단 받침 기둥
    bo::light({ -17, EY + 3.5f, -10 }, blueC * 1.6f, 16.0f);
    bo::light({ -40, 12, -8 }, lampC * 1.2f, 16.0f);

    // ---------------- 육교 (x=-30, 윗면 40, N2 ↔ S2) ----------------
    bo::bridge({ -30, 40, -30 }, { -30, 40, 34 }, 4, walk, 0.0f);
    bo::span({ -32.1f, 40, -30 }, { -31.9f, 41.1f, 34 }, iron);
    bo::span({ -32.2f, 43.6f, -30 }, { -27.8f, 44, 34 }, cornice);
    for (float z = -26; z <= 30; z += 8) {
        bo::column(-31.9f, z, 40, 43.6f, 0.3f, iron);
        bo::column(-28.1f, z, 40, 43.6f, 0.3f, iron);
    }
    bo::box({ -30, 43.4f, 2 }, { 0.6f, 0.2f, 40 }, warm, false);

    // ---------------- 광장 옆 강철 격자탑 둘 ----------------
    auto lattice = [&](float x, float z, float h, float r) {
        for (int c = 0; c < 4; ++c)
            bo::column(x + ((c & 1) ? r : -r), z + ((c & 2) ? r : -r), 0, h, 0.8f, steel);
        for (float y = 10; y < h; y += 10) {
            bo::box({ x, y, z - r }, { r * 2 + 0.8f, 0.5f, 0.5f }, iron);
            bo::box({ x, y, z + r }, { r * 2 + 0.8f, 0.5f, 0.5f }, iron);
            bo::box({ x - r, y, z }, { 0.5f, 0.5f, r * 2 + 0.8f }, iron);
            bo::box({ x + r, y, z }, { 0.5f, 0.5f, r * 2 + 0.8f }, iron);
        }
    };
    lattice(16, 18, 62, 3);
    bo::slab(16, 15, 50, 20, 3, iron, 0.4f);                        // 광고판 발판
    bo::span({ 6, 50.5f, 15.8f }, { 26, 60, 16.6f }, cornice);       // 광고판
    bo::box({ 16, 50.8f, 15.7f }, { 19.6f, 0.3f, 0.1f }, neonRed, false);
    bo::box({ 16, 59.7f, 15.7f }, { 19.6f, 0.3f, 0.1f }, neonRed, false);
    bo::box({ 6.3f, 55.2f, 15.7f }, { 0.3f, 9.0f, 0.1f }, neonRed, false);
    bo::box({ 25.7f, 55.2f, 15.7f }, { 0.3f, 9.0f, 0.1f }, neonRed, false);
    lattice(-16, 20, 66, 2.5f);
    bo::slab(-16, 20, 66.4f, 8, 8, iron, 0.4f);                     // 전파탑 꼭대기 발판
    bo::column(-16, 20, 66.4f, 84, 0.5f, steel);
    bo::box({ -16, 84.4f, 20 }, glm::vec3(0.8f), neonRed, false);

    // ---------------- 모텔 (E1) 과 네온 간판 ----------------
    bo::slab(43.5f, 0, 6, 5, 28, walk, 0.4f);                       // 2층 바깥 복도
    bo::span({ 41.2f, 6, -14 }, { 41.4f, 7.1f, 14 }, iron);
    stairs17({ 43, 0, -23.6f }, { 0, 0, 1 }, 12, 0.5f, 0.8f, 2, walk, iron);
    for (int fl = 0; fl < 2; ++fl)
        for (int r = 0; r < 5; ++r) {
            float z = -11.0f + r * 5.5f, y = 1.4f + fl * 6.0f;
            if ((r + fl) % 2 == 0)
                for (int s = 0; s < 4; ++s) bo::box({ 45.9f, y + s * 0.4f, z }, { 0.06f, 0.18f, 2.2f }, warm, false);
            else bo::box({ 45.9f, y + 0.6f, z }, { 0.06f, 1.6f, 2.2f }, darkGlass, false);
        }
    bo::column(40, 18, 0, 22, 1.2f, steel);
    bo::box({ 40, 15, 18 }, { 1.0f, 12, 3.2f }, cornice);
    for (int k = 0; k < 5; ++k)
        for (int s = -1; s <= 1; s += 2) bo::box({ 40 + s * 0.55f, 10.2f + k * 2.3f, 18 }, { 0.1f, 1.8f, 2.4f }, neonRed, false);
    bo::box({ 40, 8.2f, 18 }, { 1.4f, 0.8f, 5.0f }, neonRed, false);   // 화살표 몸
    bo::box({ 40, 8.2f, 15.2f }, { 1.4f, 1.6f, 0.8f }, neonRed, false);

    // ---------------- 재즈 바 (B 1층 남쪽 면, 광장 쪽): 빨간 차양 띠, 흰 네온 간판, 블라인드 창 ----------------
    bo::box({ -28, 4.55f, 32.5f }, { 16, 0.35f, 3.0f }, bo::glow({ 0.8f, 0.02f, 0.02f }, 1.2f));
    bo::box({ -28, 6.6f, 33.85f }, { 7, 1.4f, 0.1f }, bo::glow({ 1.0f, 1.0f, 1.0f }, 1.8f), false);
    for (int s = 0; s < 6; ++s) bo::box({ -28, 0.8f + 2.6f / 6 * (s + 0.75f), 33.85f }, { 10, 0.22f, 0.1f }, bo::glow({ 1.0f, 0.78f, 0.45f }, 1.2f), false);
    bo::light({ -28, 3.0f, 30.5f }, lampC * 0.6f, 12.0f);

    // ---------------- 거리: 큰 차, 가판대, 가로등 ----------------
    auto car = [&](float x, float z, bool alongX) {
        glm::vec3 body = alongX ? glm::vec3(5, 1.1f, 2.1f) : glm::vec3(2.1f, 1.1f, 5);
        glm::vec3 cab = alongX ? glm::vec3(2.6f, 0.9f, 1.9f) : glm::vec3(1.9f, 0.9f, 2.6f);
        bo::box({ x, 0.75f, z }, body, carPaint);
        bo::box({ x, 1.75f, z }, cab, carPaint);
    };
    bo::span({ -41, 0, -1.75f }, { -34, 3.6f, 1.75f }, crate);        // 트럭 짐칸
    bo::span({ -34, 0, -1.5f }, { -31.5f, 2.6f, 1.5f }, carPaint);    // 트럭 머리
    bo::span({ 21, 0, -1.6f }, { 35, 3.4f, 1.6f }, dumpster);       // 버스
    bo::box({ 28, 2.4f, -1.65f }, { 12, 0.8f, 0.05f }, warm, false);
    bo::span({ -1, 0, -29 }, { 9, 3.4f, -24.5f }, crate);       // 배달 트럭
    bo::span({ -5, 0, 18 }, { 1, 3.6f, 22 }, cornice);        // 신문 가판대
    bo::box({ -2, 3.8f, 20 }, { 7, 0.3f, 5 }, iron);
    bo::box({ -2, 2.6f, 17.9f }, { 4, 0.6f, 0.1f }, warm, false);
    car(12, -6, true); car(-14, 4, true); car(24, 6, false); car(-24, -2, false); car(6, 30, true); car(-48, 18, false);
    car(-36, 24, true); car(36, 22, true); car(-40, -25, true); car(30, -26, true);

    int lampN = 0;
    const glm::vec2 lamps[] = { { -26, -26 }, { 26, 26 }, { -26, 26 }, { 26, -11 }, { 10, -40 }, { -40, 28 }, { 58, 22 }, { -10, 60 } };
    for (const glm::vec2& p : lamps) {
        bo::column(p.x, p.y, 0, 7, 0.3f, iron);
        bo::box({ p.x, 7.1f, p.y }, { 0.9f, 0.4f, 0.9f }, lamp, false);
        if (lampN++ < 8) bo::light({ p.x, 6.5f, p.y }, lampC * 1.5f, 22.0f);
    }

    // 골목·거리 잡동사니: 10m 격자를 흔들어 놓되 건물 안·길목은 건너뛴다
    auto inBld = [&](float x, float z, float m) {
        for (int i = 0; i < nB; ++i)
            if (x > blds[i].x0 - m && x < blds[i].x1 + m && z > blds[i].z0 - m && z < blds[i].z1 + m) return true;
        return false;
    };
    for (float x = -84; x <= 84.1f; x += 10.5f)
        for (float z = -84; z <= 84.1f; z += 10.5f) {
            float px = x + U(-2, 2), pz = z + U(-2, 2), pick = U(0, 1);
            if (inBld(px, pz, 3.5f)) continue;
            if (fabsf(px) < 10 && fabsf(pz) < 10) continue;
            if (pz > -11 && pz < -5 && px > -58 && px < -16) continue;               // 역 계단
            if (fabsf(px + 30) < 4 && pz > -30 && pz < 34) continue;                 // 육교 아래 길은 비움
            if (fabsf(px) < 27 && fabsf(pz) < 27 && U(0, 1) < 0.6f) continue;        // 싸움터는 절반 넘게 비움
            if (pick < 0.3f) {
                bool ax = U(0, 1) < 0.5f;
                bo::box({ px, 0.75f, pz }, ax ? glm::vec3(3.2f, 1.5f, 1.8f) : glm::vec3(1.8f, 1.5f, 3.2f), dumpster);
                bo::box({ px, 1.6f, pz }, ax ? glm::vec3(3.4f, 0.15f, 2.0f) : glm::vec3(2.0f, 0.15f, 3.4f), iron);
            } else if (pick < 0.5f) {
                for (int k = 0; k < 3; ++k) bo::column(px + U(-1.2f, 1.2f), pz + U(-1.2f, 1.2f), 0, 1.1f, 0.7f, iron);
            } else if (pick < 0.7f) {
                bo::box({ px, 0.8f, pz }, glm::vec3(1.6f), crate);
                bo::box({ px + 0.4f, 2.4f, pz - 0.3f }, glm::vec3(1.6f), crate);
                if (U(0, 1) < 0.5f) bo::box({ px + 1.7f, 0.8f, pz + 0.2f }, glm::vec3(1.6f), crate);
            } else if (pick < 0.85f) {
                car(px, pz, U(0, 1) < 0.5f);
            } else {
                U(3, 6), U(2, 5);     // 물웅덩이는 room_17.frag 가 그린다 (난수 순서는 그대로 둔다)
            }
        }

    // 골목 위 빨랫줄 (가는 막대, 줄 잡이) + 빨래
    for (int i = 0; i < 18; ++i) {
        const Bld17& a = blds[(int)U(0, (float)nB - 0.01f)];
        float hi = std::min(a.h - 4, 44.0f);
        if (hi < 15) continue;
        float y = U(14, hi);
        bool ax = U(0, 1) < 0.5f;
        float L = U(8, 14);
        glm::vec3 c = ax ? glm::vec3(a.x1 + L * 0.5f, y, U(a.z0 + 2, a.z1 - 2)) : glm::vec3(U(a.x0 + 2, a.x1 - 2), y, a.z1 + L * 0.5f);
        if ((ax ? a.x1 : a.z1) + L > 86) continue;  // 벽 너머로 나가는 줄은 뺌
        bo::box(c, ax ? glm::vec3(L, 0.08f, 0.08f) : glm::vec3(0.08f, 0.08f, L), iron);
        for (int k = 0; k < 3; ++k)
            bo::box(c + (ax ? glm::vec3(U(-L * 0.4f, L * 0.4f), -0.6f, 0) : glm::vec3(0, -0.6f, U(-L * 0.4f, L * 0.4f))),
                    ax ? glm::vec3(1.0f, 1.1f, 0.05f) : glm::vec3(0.05f, 1.1f, 1.0f), cloth, false);
    }

    // ---------------- 위: 안테나, 천장 들보 격자, 매달린 추·간판 ----------------
    const glm::vec3 masts[] = { { 9, 80, 70 }, { 37, 76, -44 }, { 74, 72, 58 }, { -36, 64, -43 } };
    for (const glm::vec3& m : masts) {
        bo::column(m.x, m.z, m.y, m.y + 34, 0.6f, steel);
        for (float y = m.y + 8; y < m.y + 33; y += 8) bo::box({ m.x, y, m.z }, { 5, 0.3f, 0.3f }, iron);
        bo::box({ m.x, m.y + 34.4f, m.z }, glm::vec3(0.8f), neonRed, false);
    }
    const float GY = 120.0f;
    for (float c : { -65.0f, -25.0f, 25.0f, 65.0f }) {
        bo::span({ -85, GY - 0.8f, c - 0.8f }, { 85, GY + 0.8f, c + 0.8f }, steel);
        bo::span({ c - 0.8f, GY - 2.4f, -85 }, { c + 0.8f, GY - 0.8f, 85 }, steel);
    }
    for (float x : { -65.0f, -25.0f, 25.0f, 65.0f })
        for (float z : { -65.0f, -25.0f, 25.0f, 65.0f }) {
            float y = U(90, 106);
            bo::column(x, z, y + 1.25f, GY - 2.4f, 0.25f, iron);
            bo::box({ x, y, z }, glm::vec3(2.5f), cornice);
        }
    // 높은 걸개 간판 + 발판
    bo::slab(-45, -45, 100, 14, 4, iron, 0.4f);
    bo::span({ -52, 100.5f, -46.6f }, { -38, 108, -46 }, cornice);
    bo::box({ -45, 104, -45.9f }, { 12, 0.5f, 0.1f }, neonBlue, false);
    bo::column(-52, -45, 108, TOP, 0.3f, iron);
    bo::column(-38, -45, 108, TOP, 0.3f, iron);
    bo::light({ -45, 104, -43 }, blueC * 1.6f, 18.0f);
    bo::slab(45, 45, 96, 16, 4, iron, 0.4f);
    bo::span({ 37, 96.5f, 46 }, { 53, 104, 46.6f }, cornice);
    bo::box({ 45, 100, 45.9f }, { 14, 0.5f, 0.1f }, neonPink, false);
    bo::column(37, 45, 104, TOP, 0.3f, iron);
    bo::column(53, 45, 104, TOP, 0.3f, iron);

    // 빗줄기 (밟히지 않는 가는 띠)
    for (int i = 0; i < 40; ++i)
        bo::box({ U(-84, 84), U(2, 110), U(-84, 84) }, { 0.04f, U(2.0f, 4.0f), 0.04f }, rain, false);
}

// 빨간 타점 효과: 총알이 맞은 자리(새 불꽃)와 적이 죽은 자리(새 파편 무더기)에서 빨간 불꽃이 튀고, 잠깐 빨간 빛이 번쩍여
// 주변을 물들였다가 꺼진다 (남는 물체 없음). 엔진 불꽃·파편도 빨갛게 칠한다. 후처리가 빨강만 색으로 남긴다
struct Flash17 { glm::vec3 pos; float age, life, power, range; };
static std::vector<Flash17> flashes17;
static size_t shardsSeen17 = 0;
static const glm::vec3 RED17(1.0f, 0.04f, 0.03f), PORTAL17(0.9f, 0.9f, 0.88f);   // 포털 불꽃은 흰빛으로
static const float TAG17 = 0.0017f;     // 이 방이 잠깐 넣은 빛 표시 (range 소수점). 매 프레임 지우고 다시 넣는다

static void update(float dt) {
    localLights.erase(std::remove_if(localLights.begin(), localLights.end(),
                                     [](const LightSrc& l) { return fabsf(l.range - floorf(l.range) - TAG17) < 1e-5f; }), localLights.end());
    for (auto& f : flashes17) f.age += dt;
    flashes17.erase(std::remove_if(flashes17.begin(), flashes17.end(), [](const Flash17& f) { return f.age > f.life; }), flashes17.end());
    const glm::vec3 eye = eyePosition();
    auto flash = [](glm::vec3 p, float life, float power, float range, int n, float speed) {
        for (const auto& f : flashes17)
            if (f.age < 0.05f && glm::length(f.pos - p) < 0.6f) return;   // 같은 순간 같은 자리는 하나로
        if (flashes17.size() >= 12) flashes17.erase(flashes17.begin());
        flashes17.push_back({ p, 0.0f, life, power, range });
        spawnSparks(p, RED17, n, speed);
    };
    auto nearPortalRing = [](glm::vec3 p) {     // 열린 포털이 고리 둘레(4.2m)에 계속 뿌리는 불꽃은 타점이 아니다
        for (const auto& D : FACE_DIRS)
            if (portalTarget(D) >= 0 && fabsf(glm::length(p - portalWorldPos(D)) - 4.2f) < 0.6f) return true;
        return false;
    };
    for (size_t i = 0; i < sparks.size(); ++i) {
        Spark& s = sparks[i];
        if (s.color == RED17 || s.color == PORTAL17) continue;            // 이미 본 불꽃
        if (nearPortalRing(s.pos)) { s.color = PORTAL17; continue; }
        s.color = RED17;
        glm::vec3 p = s.pos;
        if (glm::length(p - eye) > 2.0f) flash(p, 0.35f, 2.5f, 5.0f, 10, 4.0f);   // 총구 불꽃은 색만
    }
    if (shards.size() < shardsSeen17) shardsSeen17 = shards.size();       // 오래된 파편이 지워졌다 (방 이동·700개 넘음)
    if (shards.size() > shardsSeen17 + 4) {                                // 적 하나가 부서졌다: 큰 빨간 폭발 빛 + 불꽃 무더기
        glm::vec3 c(0.0f);
        for (size_t i = shardsSeen17; i < shards.size(); ++i) c += shards[i].pos;
        flash(c / (float)(shards.size() - shardsSeen17), 0.9f, 6.0f, 11.0f, 40, 9.0f);
    }
    shardsSeen17 = shards.size();
    for (auto& s : shards) s.color = s.glow ? RED17 : RED17 * 0.45f;
    const glm::mat4 toRoom = glm::inverse(roomToWorld());
    for (const auto& f : flashes17) {
        float k = 1.0f - f.age / f.life;
        localLights.push_back({ glm::vec3(toRoom * glm::vec4(f.pos, 1.0f)), RED17 * f.power * k * k, floorf(f.range) + TAG17 });
    }
}

// 비구름 밤하늘 돔 (room_17.frag 무늬 13). 구조물 다음에 깊이 검사를 켠 채 빈 곳만 채운다
static void draw() {
    if (shadowPass) return;
    GLint cur = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
    if ((GLuint)cur == sceneProg) glUniform1f(U(sceneProg, "roomTime"), globalTime);   // 맨홀 김이 흐른다
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto P = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(300.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 13, -1, globalTime });
    glDepthMask(GL_TRUE);
}

REGISTER_ROOM(RoomDef{ 17, "NOIR", "rooms/room_17.frag", build, update, draw, STYLE_NOIR, nullptr, "rooms/room_17_post.glsl" });
