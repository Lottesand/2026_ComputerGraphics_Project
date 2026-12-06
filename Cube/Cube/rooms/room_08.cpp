// 8번 칸: 도서관 프랙탈 구조 (바스콘셀로스 도서관 모티프)
// 밝은 유리 지붕 아트리움. 세이지색 철골 기둥과 유리 바닥 층이 네 벽을 따라 쌓이고, 책장 블록이 층층이 떠 있다.
// "프랙탈": 같은 책장 블록이 크기만 바뀌어 반복된다 — 천장에서 매달린 24m → 12m → 6m 샹들리에,
// 모서리 탑 18m → 8m → 책 더미, 벽 갤러리 8m, 다리 밑 8m. 가운데에는 고래 뼈가 매달려 있다.
// 안쪽(상자로 싸게): 사분면마다 3x3칸 서가 탑(18m, 유리 바닥 6층, 칸마다 층을 엇갈려 세우고 매단 6m 책 블록 기둥, 기둥마다 번호 띠), x축 위 나선 계단탑 두 개가
// 층마다 유리 통로로 탑에 이어지고, z축 위에는 천장에 매달린 12m 서가 섬과 그 아래 6m → 2.4m 책 블록 프랙탈.
// 맨 위는 탑 지붕(84m)을 잇는 고리 통로, 매달린 책 블록 격자, 천장 트러스. 1층은 탑 밑 열람실, 낮은 단, 줄지은 낮은 책장.
// 색·빛은 room_08.frag (천장 확산광, 회녹색 공기), 사진 톤 보정은 room_08_post.glsl.
#include "blockout.h"

static Model *mShelf, *mCase, *mTable, *mLadder, *mStack, *mLamp, *mTrolley, *mWhale;

static const Material STEEL{ glm::vec3(0.42f, 0.45f, 0.37f), 0.2f, 32.0f, 0.0f, PAT_PLAIN };   // 바스콘셀로스: 칙칙한 올리브 회녹색 철골
static const Material BOOKS{ glm::vec3(0.9f), 0.05f, 8.0f, 0.0f, 10 };     // 무늬 10: 셰이더가 옆면에 알록달록한 책등을 그린다
static const Material GLASS{ glm::vec3(0.42f, 0.7f, 0.66f), 1.0f, 128.0f, 0.04f, PAT_PLAIN };  // 청록 반투명 유리 바닥
static const Material PLATE{ glm::vec3(0.93f, 0.93f, 0.9f), 0.1f, 8.0f, 0.2f, PAT_PLAIN };
static const Material TAG_RED{ glm::vec3(0.85f, 0.2f, 0.15f), 0.1f, 8.0f, 0.3f, PAT_PLAIN };
static const Material TAG_TEAL{ glm::vec3(0.1f, 0.62f, 0.55f), 0.1f, 8.0f, 0.3f, PAT_PLAIN };
static const Material CABLE{ glm::vec3(0.15f, 0.16f, 0.17f), 0.3f, 32.0f, 0.0f, PAT_PLAIN };

const float LV = 14.0f;         // 갤러리 층 높이
const int NL = 5;               // 갤러리 층 수
const float TOP = LV * NL + 2;  // 기둥 꼭대기

static void glass(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, GLASS, true };
    b.glassy = true;
    localBoxes.push_back(b);
}

static glm::mat4 place(glm::vec3 p, float yawDeg, glm::vec3 s) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), p);
    m = glm::rotate(m, glm::radians(yawDeg), glm::vec3(0, 1, 0));
    return glm::scale(m, s);
}

// 모델 앞(+z)이 d 쪽을 보게 하는 각도
static float yawTo(glm::vec3 d) { return glm::degrees(atan2f(d.x, d.z)); }

// 책장 블록 (모델 8 x 8 x 5.2m). cube 면 한 변 s 인 정육면체로 늘린다 (프랙탈용)
static void shelf(glm::vec3 base, float s, float yaw, bool cube) {
    float k = s / 8.0f;
    addModel(mShelf, place(base, yaw, glm::vec3(k, k, cube ? s / 5.22f : k)), modelMaterial(), true);
}

static void lamp(glm::vec3 top) {
    addModel(mLamp, place(top - glm::vec3(0, 1.2f, 0), 0.0f, glm::vec3(1.0f)), modelMaterial(), false);
    localLights.push_back({ top - glm::vec3(0, 1.5f, 0), glm::vec3(1.0f, 0.82f, 0.6f) * 2.2f, 16.0f });
}

// 천장에서 아래로 매달린 프랙탈: 블록 아래 네 귀퉁이에 반 크기 블록이 줄에 매달린다
static void hang(glm::vec3 top, float s, int depth, float yaw) {
    glm::vec3 base = top - glm::vec3(0, s, 0);
    shelf(base, s, yaw, true);
    if (depth == 0) return;
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 1.0f : -1.0f, oz = (i & 2) ? 1.0f : -1.0f;
        glm::vec3 ct = base + glm::vec3(ox * 0.45f * s, -0.25f * s, oz * 0.45f * s);
        addBox(ct + glm::vec3(0, 0.125f * s, 0), glm::vec3(0.12f, 0.25f * s, 0.12f), CABLE, false);
        hang(ct, s * 0.5f, depth - 1, yaw + 90.0f);
    }
}

// 바닥에서 위로 쌓이는 프랙탈 탑: 블록 위 네 귀퉁이에 작은 블록, 그 위에 책 더미
static void tower(glm::vec3 base, float s, int depth, float yaw) {
    if (depth < 0) {
        float k = s / 0.6f;
        addModel(mStack, place(base, yaw, glm::vec3(k)), modelMaterial(), true);
        return;
    }
    shelf(base, s, yaw, true);
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 1.0f : -1.0f, oz = (i & 2) ? 1.0f : -1.0f;
        tower(base + glm::vec3(ox * 0.28f * s, s, oz * 0.28f * s), s * 0.45f, depth - 1, yaw + 90.0f * (i + 1));
    }
}

// 벽 하나를 따라 쌓인 갤러리. d = 벽 방향(바깥), 깊이는 방 중심에서 벽 쪽으로
static void gallery(glm::vec3 d) {
    glm::vec3 t(-d.z, 0, d.x), ad = glm::abs(d), at = glm::abs(t);
    auto P = [&](float depth, float along, float y) { return d * depth + t * along + glm::vec3(0, y, 0); };
    auto S = [&](float sd, float sa, float sy) { return ad * sd + at * sa + glm::vec3(0, sy, 0); };
    float in = yawTo(-d);

    for (int k = 0; k < 10; ++k) {          // 기둥 두 줄 + 안쪽 기둥의 번호판
        float a = -54.0f + 12.0f * k;
        addBox(P(57, a, TOP * 0.5f), S(0.9f, 0.9f, TOP), STEEL);
        addBox(P(71, a, TOP * 0.5f), S(0.9f, 0.9f, TOP), STEEL);
        for (int L = 1; L <= NL; ++L) {
            addBox(P(56.5f, a, L * LV + 2.4f), S(0.08f, 0.85f, 0.45f), PLATE, false);
            addBox(P(56.48f, a, L * LV + 2.75f), S(0.08f, 0.85f, 0.1f), (k + L) % 3 ? TAG_RED : TAG_TEAL, false);
        }
    }
    for (int L = 1; L <= NL; ++L) {
        float y = L * LV;
        glass(P(62, 0, y), S(18, 108, 0.3f));                      // 유리 바닥
        for (float dep : { 53.2f, 57.0f, 71.0f })                   // 철골 보
            addBox(P(dep, 0, y - 0.35f), S(0.35f, 108, 0.5f), STEEL);
        for (auto [a0, a1] : { std::pair{ -54.0f, -26.0f }, std::pair{ -22.0f, 22.0f }, std::pair{ 26.0f, 54.0f } }) {   // 난간 (다리 자리 비움)
            float c = (a0 + a1) * 0.5f, len = a1 - a0;
            glass(P(53.3f, c, y + 0.7f), S(0.1f, len, 1.1f));
            addBox(P(53.3f, c, y + 1.3f), S(0.14f, len, 0.08f), STEEL);
        }
        for (int i = 0; i < 9; ++i)                                 // 책장 블록: 칸마다 꽉 차게 (11m)
            shelf(P(64, -48.0f + 12.0f * i, y + 0.15f), 11.0f, in, false);
    }
    for (int i = 0; i < 9; ++i)                                     // 1층: 갤러리 아래 낮은 나무 책장
        addModel(mCase, place(P(64, -48.0f + 12.0f * i, 0), in, glm::vec3(1.0f)), modelMaterial(), true);
    for (int i = 0; i < 5; ++i) lamp(P(55, -48.0f + 24.0f * i, LV - 0.4f));
    addModel(mLadder, place(P(56.2f, 36, 0), in, glm::vec3(2.8f)), modelMaterial(), false);   // 1층 갤러리까지 닿는 사다리
}

// 폭 3m 유리 통로: a → b (같은 높이, x 또는 z 축으로 나란한 두 점). 철골 보 + 유리 난간 + 손잡이
static void catwalk(glm::vec3 a, glm::vec3 b) {
    glm::vec3 d = b - a;
    bool ax = fabsf(d.x) > fabsf(d.z);
    glm::vec3 c = (a + b) * 0.5f, len = ax ? glm::vec3(fabsf(d.x), 0, 0) : glm::vec3(0, 0, fabsf(d.z));
    glm::vec3 side = ax ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
    glass(c, len + side * 3.0f + glm::vec3(0, 0.3f, 0));
    for (float s : { -1.6f, 1.6f }) {
        addBox(c + side * s - glm::vec3(0, 0.35f, 0), len + side * 0.3f + glm::vec3(0, 0.5f, 0), STEEL);
        glass(c + side * s + glm::vec3(0, 0.7f, 0), len + side * 0.1f + glm::vec3(0, 1.1f, 0));
        addBox(c + side * s + glm::vec3(0, 1.3f, 0), len + side * 0.14f + glm::vec3(0, 0.08f, 0), STEEL);
    }
}

// 상자 책 블록: 가운데 c, 크기 s. 옆면은 책등(무늬 10), 밑에 철판
static void bookBlock(glm::vec3 c, glm::vec3 s) {
    bo::box(c, s, BOOKS);
    bo::box(c - glm::vec3(0, s.y * 0.5f + 0.1f, 0), { s.x + 0.3f, 0.2f, s.z + 0.3f }, STEEL);
}

// 매달린 책 블록 프랙탈 (상자판 hang): 윗면 top, 한 변 s. 아래 네 귀퉁이에 0.4배 블록이 줄에 매달린다
static void hangBooks(glm::vec3 top, float s, int depth) {
    bookBlock(top - glm::vec3(0, s * 0.5f, 0), { s * 0.9f, s, s * 0.9f });
    if (depth == 0) return;
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 0.35f : -0.35f, oz = (i & 2) ? 0.35f : -0.35f;
        glm::vec3 ct = top + glm::vec3(ox * s, -1.3f * s, oz * s);
        addBox(ct + glm::vec3(0, 0.15f * s, 0), glm::vec3(0.12f, 0.3f * s, 0.12f), CABLE, false);
        hangBooks(ct, s * 0.4f, depth - 1);
    }
}

// 번호판 + 빨강/청록 띠. p = 기둥 면 위 자리, n = 면 바깥 방향(±x 또는 ±z)
static void plate(glm::vec3 p, glm::vec3 n, int k) {
    glm::vec3 t = glm::abs(glm::vec3(n.z, 0, n.x)) * 0.85f + glm::abs(n) * 0.08f;
    addBox(p, t + glm::vec3(0, 0.45f, 0), PLATE, false);
    addBox(p + glm::vec3(0, 0.35f, 0), t + glm::vec3(0, 0.1f, 0), k % 3 ? TAG_RED : TAG_TEAL, false);
}

// 사분면 서가 탑: 3x3칸(6m) = 18m, 층 높이 LV 로 6층(맨 위 84m 지붕). 칸마다 바닥 밑에 책 블록이 매달리고,
// 바닥 위에는 가운데 십자 통로를 남긴 책장 네 줄. 난간은 변마다 가운데 칸을 비워 통로가 들어온다
static void stackTower(float cx, float cz) {
    const float C = 6.0f, HW = 9.0f;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            bo::column(cx - HW + C * i, cz - HW + C * j, 0.0f, 6 * LV + 0.6f, 0.9f, STEEL);
    for (int L = 1; L <= 6; ++L) {
        float y = L * LV;
        glass({ cx, y, cz }, { 2 * HW, 0.3f, 2 * HW });
        for (float s : { -HW, HW }) {
            addBox({ cx + s, y - 0.35f, cz }, { 0.35f, 0.5f, 2 * HW }, STEEL);
            addBox({ cx, y - 0.35f, cz + s }, { 2 * HW, 0.5f, 0.35f }, STEEL);
            for (float a : { -C, C }) {
                glass({ cx + s, y + 0.7f, cz + a }, { 0.1f, 1.1f, C });
                glass({ cx + a, y + 0.7f, cz + s }, { C, 1.1f, 0.1f });
            }
        }
        // 서가 블록(사진의 매달린 책장 덩어리): 모서리 칸 둘(층마다 대각선이 바뀜)과 홀수 층 가운데 칸에 6m 블록을 세우고,
        // 그 칸 위층 바닥 밑에도 블록을 매달아 세로로 쌓인 블록 기둥처럼 보이게 한다. 변 가운데 칸은 통로 자리라 비운다
        for (int c = 0; c < 9; ++c) {
            int i = c % 3, j = c / 3;
            if ((i + j) % 2) continue;                           // 변 가운데 칸
            int q = c == 4 ? 1 : (i / 2 + j / 2);                // 모서리 대각선 0/1, 가운데는 홀수 층
            glm::vec3 cc(cx + C * (i - 1), 0, cz + C * (j - 1));
            if (L <= 5 && (q + L) % 2 == 0 && (c != 4 || L % 2))
                bookBlock(cc + glm::vec3(0, y + 0.35f + 3.0f, 0), { 5.2f, 6.0f, 5.2f });
            if (L >= 2 && (q + L) % 2 == 1 && (c != 4 || (L - 1) % 2))
                bookBlock(cc + glm::vec3(0, y - 0.15f - 3.0f, 0), { 5.2f, 6.0f, 5.2f });
        }
        if (L <= 5)                                              // 기둥마다 흰 번호 띠 + 빨강/청록 띠 (사진의 190·320·610 표지)
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j) {
                    glm::vec3 p(cx - HW + C * i, y + 2.6f, cz - HW + C * j);
                    addBox(p, { 1.02f, 0.7f, 1.02f }, PLATE, false);
                    addBox(p + glm::vec3(0, 0.5f, 0), { 1.02f, 0.14f, 1.02f }, (i + j + L) % 3 ? TAG_RED : TAG_TEAL, false);
                }
    }
    // 1층 열람실: 탑 밑 책장 두 줄과 책상
    for (float a : { -6.0f, 6.0f }) bo::box({ cx + a, 1.1f, cz }, { 0.9f, 2.2f, 14.0f }, BOOKS);
    addModel(mTable, place({ cx, 0, cz }, 0.0f, glm::vec3(1.0f)), modelMaterial(), true);
}

// 나선 계단탑: 굵은 기둥 둘레로 한 층(14m)에 24칸(0.58m씩, 걸어서 오른다). 층마다 네모 테 발판(계단 구멍 비움),
// 테에서 ±z 쪽 서가 탑으로 유리 통로. 3층(42m)은 기존 다리와 겹쳐서 통로를 뺀다
static void stairTower(float cx) {
    const float R = 5.3f, FI = 6.7f, FO = 8.7f, RISE = LV / 24.0f;
    float sx = cx > 0 ? 1.0f : -1.0f;
    bo::column(cx, 0, 0.0f, 6 * LV, 6.0f, STEEL);
    for (int i = 0; i < 24 * 6; ++i) {
        float a = (i + 1) * (PI / 12.0f), y = RISE * (i + 1);
        bo::box({ cx + cosf(a) * R, y - 0.3f, sinf(a) * R }, { 2.4f, 0.6f, 2.4f }, STEEL);
    }
    for (float s : { -1.0f, 1.0f })
        for (float t : { -1.0f, 1.0f }) bo::column(cx + s * (FO - 0.5f), t * (FO - 0.5f), 0.0f, 6 * LV + 1.4f, 0.8f, STEEL);
    float m = (FI + FO) * 0.5f, w = FO - FI;
    for (int L = 1; L <= 6; ++L) {
        float y = L * LV;
        for (float s : { -m, m }) {
            bo::box({ cx, y - 0.3f, s }, { 2 * FO, 0.6f, w }, STEEL);
            bo::box({ cx + s, y - 0.3f, 0 }, { w, 0.6f, 2 * FI }, STEEL);
        }
        plate({ cx - sx * 3.05f, y + 2.4f, 0 }, { -sx, 0, 0 }, L);
        if (L != 3)
            for (float s : { -1.0f, 1.0f }) catwalk({ cx, y, s * FO }, { cx, y, s * 27.0f });
    }
}

// z축 위에 천장에 매달린 서가 섬 (12m): 56m 유리 바닥, 아래로 6m → 2.4m 책 블록 프랙탈
static void island(float cz) {
    const float y = 4 * LV;
    glass({ 0, y, cz }, { 12.0f, 0.3f, 12.0f });
    for (float s : { -6.0f, 6.0f }) {
        addBox({ s, y - 0.35f, cz }, { 0.35f, 0.5f, 12.0f }, STEEL);
        addBox({ 0, y - 0.35f, cz + s }, { 12.0f, 0.5f, 0.35f }, STEEL);
        glass({ 0, y + 0.7f, cz + s }, { 12.0f, 1.1f, 0.1f });
        bo::box({ 0, y + 1.15f, cz + s * 0.6f }, { 8.0f, 2.0f, 0.9f }, BOOKS);
        for (float t : { -5.5f, 5.5f })      // 천장까지 철봉 (줄을 걸 수 있다)
            bo::box({ t, (y + bo::TOP) * 0.5f, cz + s * 0.92f }, { 0.3f, bo::TOP - y, 0.3f }, STEEL);
    }
    hangBooks({ 0, y - 0.6f, cz }, 6.0f, 1);
}

// 아트리움을 가로지르는 유리 다리. axis 0 = x 방향, 2 = z 방향
static void bridge(int axis, float off, float y) {
    glm::vec3 c(0, y, 0), e(0.0f);
    int other = 2 - axis;
    c[other] = off;
    e[axis] = 53.0f;
    catwalk(c - e, c + e);
    for (float a = -45.0f; a <= 45.0f; a += 15.0f) {
        glm::vec3 p = c;
        p[axis] = a;
        lamp(p - glm::vec3(0, 0.45f, 0));
    }
    for (float a : { -14.0f, 14.0f }) {     // 다리 밑에 매달린 책장 블록
        glm::vec3 p = c;
        p[axis] = a;
        glm::vec3 face(0.0f);
        face[other] = off > 0 ? -1.0f : 1.0f;
        shelf(p - glm::vec3(0, 8.6f, 0), 8.0f, yawTo(face), false);
    }
}

static void build() {
    mShelf = loadModel("assets/rooms/08/", "shelf_block");
    mCase = loadModel("assets/rooms/08/", "ground_bookcase");
    mTable = loadModel("assets/rooms/08/", "reading_table");
    mLadder = loadModel("assets/rooms/08/", "rolling_ladder");
    mStack = loadModel("assets/rooms/08/", "book_stack");
    mLamp = loadModel("assets/rooms/08/", "pendant_lamp");
    mTrolley = loadModel("assets/rooms/08/", "book_trolley");
    mWhale = loadModel("assets/rooms/08/", "whale");

    // 외벽: 밝은 콘크리트. 천장은 유리 지붕(무늬 8), 벽 위쪽은 유리창(무늬 9)
    addRoomShell(glm::vec3(0.86f, 0.86f, 0.82f), glm::vec3(0.6f, 0.58f, 0.54f));
    for (Box& b : localBoxes) {
        if (b.shellDir == glm::vec3(0, 1, 0)) { b.mat.pattern = 8; b.mat.tex = -1; }
        else if (b.shellDir.y < 0.0f) b.mat = bo::mat(glm::vec3(0.64f, 0.62f, 0.57f), TEX_CONCRETE, 12.0f);   // 회색 콘크리트 바닥
        else if (b.shellDir.y == 0.0f) { b.mat.pattern = 9; b.mat.tex = -1; b.mat.color = glm::vec3(0.8f, 0.8f, 0.76f); }
    }

    for (glm::vec3 d : { glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1) })
        gallery(d);
    bridge(2, -24.0f, 2 * LV);
    bridge(2, 24.0f, 2 * LV);
    bridge(0, -24.0f, 3 * LV);
    bridge(0, 24.0f, 3 * LV);

    // 안쪽 가운데 띠: 사분면 서가 탑 4, 나선 계단탑 2(x축), 매달린 서가 섬 2(z축)과 이를 잇는 통로
    for (int i = 0; i < 4; ++i) stackTower((i & 1) ? 36.0f : -36.0f, (i & 2) ? 36.0f : -36.0f);
    for (float x : { -36.0f, 36.0f }) stairTower(x);
    const Material STONE = bo::mat(glm::vec3(0.74f, 0.72f, 0.66f), TEX_TILE, 2.0f);
    for (float z : { -36.0f, 36.0f }) {
        island(z);
        for (float s : { -1.0f, 1.0f }) catwalk({ s * 27.0f, 4 * LV, z }, { s * 6.0f, 4 * LV, z });
        catwalk({ -27.0f, 6 * LV, z }, { 27.0f, 6 * LV, z });     // 84m: 탑 지붕끼리 잇는 고리
        // 1층: 섬 밑 낮은 열람 단(0.6m, 걸어서 오른다)과 낮은 책장 줄
        float tz = z * 1.17f;
        bo::slab(0, tz, 0.6f, 26.0f, 12.0f, STONE, 0.6f);
        for (float x : { -7.0f, 7.0f })
            for (float dz : { -3.0f, 3.0f }) bo::box({ x, 1.35f, tz + dz }, { 8.0f, 1.5f, 0.9f }, BOOKS);
        addModel(mTable, place({ 0, 0.6f, tz }, 90.0f, glm::vec3(1.0f)), modelMaterial(), true);
    }

    // 맨 위 띠: 천장 철봉에 매달린 책 블록 격자(체크무늬, 두 높이, 반은 4m → 1.6m 프랙탈)와 천장 트러스
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 6; ++j) {
            float x = -45.0f + 18.0f * i, z = -45.0f + 18.0f * j;
            if ((i + j) % 2 || (fabsf(x) < 20.0f && fabsf(z) < 20.0f)) continue;
            float top = (i % 2) ? 104.0f : 118.0f;
            bo::box({ x, (top + bo::TOP) * 0.5f, z }, { 0.3f, bo::TOP - top, 0.3f }, STEEL);
            hangBooks({ x, top, z }, 4.0f, (i / 2 + j / 2) % 2);
        }
    for (float a : { -81.0f, -63.0f, -45.0f, -27.0f, -9.0f, 9.0f, 27.0f, 45.0f, 63.0f, 81.0f }) {
        bo::box({ a, bo::TOP - 2.0f, 0 }, { 1.0f, 1.6f, 2 * bo::H }, STEEL);
        bo::box({ 0, bo::TOP - 3.6f, a }, { 2 * bo::H, 1.6f, 1.0f }, STEEL);
    }

    // 천장 샹들리에 프랙탈 24 → 12 → 6m. 맨 위 블록은 지붕에 줄 네 가닥
    const float ceil = ROOM_HALF * 2.0f, top = 150.0f;
    for (int i = 0; i < 4; ++i) {
        float ox = (i & 1) ? 10.0f : -10.0f, oz = (i & 2) ? 10.0f : -10.0f;
        addBox({ ox, (top + ceil) * 0.5f, oz }, { 0.15f, ceil - top, 0.15f }, CABLE, false);
    }
    hang({ 0, top, 0 }, 24.0f, 2, 45.0f);

    // 모서리 탑 18 → 8m → 책 더미
    for (int i = 0; i < 4; ++i) {
        float sx = (i & 1) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f;
        tower({ sx * 72.0f, 0, sz * 72.0f }, 18.0f, 1, yawTo({ -sx, 0, -sz }));
    }

    // 고래 뼈: 5층 높이 철골 보 두 개에 매달림
    for (float x : { -10.0f, 10.0f }) {
        addBox({ x, 5 * LV - 0.4f, 0 }, { 0.8f, 1.2f, 106.0f }, STEEL);
        for (float z : { -3.0f, 3.0f }) addBox({ x, 64.0f + (5 * LV - 64.0f) * 0.5f, z }, { 0.1f, 5 * LV - 64.0f, 0.1f }, CABLE, false);
    }
    addModel(mWhale, place({ 0, 55.0f, 0 }, 0.0f, glm::vec3(1.0f)), modelMaterial(), false);
    Box spine{ { 0, 61.0f, 0 }, { 30.0f, 3.0f, 3.0f }, M_DARK, true };     // 줄을 걸 수 있는 등뼈 (보이지 않는 충돌)
    spine.hidden = true;
    localBoxes.push_back(spine);

    // 1층 전투 구역: 사진 아래층처럼 낮은 나무 책장이 줄지어 선다 (엄폐). 가운데 시작 자리(|x|,|z| < 8)는 비우고
    // 줄 사이 9m 통로에 북카트, 양옆에 열람 책상과 책 더미
    for (float z : { -21.0f, -12.0f, 12.0f, 21.0f })
        for (float x : { -16.0f, 0.0f, 16.0f }) {
            addModel(mCase, place({ x, 0, z }, z > 0 ? 180.0f : 0.0f, glm::vec3(1.0f)), modelMaterial(), true);
            if (x == 0.0f) addModel(mStack, place({ x, 2.36f, z }, z * 7.0f, glm::vec3(1.0f)), modelMaterial(), false);
        }
    for (int i = 0; i < 4; ++i) {
        float sx = (i & 1) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f;
        addModel(mTrolley, place({ sx * 8.0f, 0, sz * 16.5f }, 90.0f * i, glm::vec3(1.0f)), modelMaterial(), true);
        addModel(mStack, place({ sx * 24.0f, 0, sz * 5.0f }, 45.0f * i, glm::vec3(1.6f)), modelMaterial(), true);
    }
    for (float x : { -20.0f, 20.0f })
        addModel(mTable, place({ x, 0, 0 }, 90.0f, glm::vec3(1.0f)), modelMaterial(), true);
}

REGISTER_ROOM(RoomDef{ 8, "FRACTAL LIBRARY", "rooms/room_08.frag", build, nullptr, nullptr, STYLE_REAL, nullptr, "rooms/room_08_post.glsl" });   // 사진 톤 후처리
