// 1번 칸: 우주 함선 격납고. 닫힌 방, 상자 블록아웃. 분위기는 사용자가 준 참고 사진: 어둡고 푸른 안개, 철골 갠트리 탑에 붙들린
//   거대 함선, 주황 작업등이 박힌 빽빽한 바닥 장비, 줄지어 정박한 함선, 천장에 줄지은 등. 자료: assets/rooms/01/raw/refs/README.md
// 북쪽(+z) 벽: 격납고 입구 (x ±60, y 0~76) 를 힘장 판(무늬 8)으로 막고, 그 너머 우주·행성은 room_01.frag 가 보는 방향으로 그린다
// 가운데: 거대 함선 "N-01" (모델: y 24~42, z −52~48) 을 갠트리 탑 넷 (±26, ±28) 이 붙든다. 그 아래 y 0~24 가 전투 구역
// 동·서 벽: 정비 갤러리 3층 (y 14·30·46, 깊이 20m) + 갤러리 앞 긴 계단, y 14·46 에 줄지어 정박한 함선, 서쪽 요람에 밀라노풍 함선,
//   동쪽 벽에 노바 금·청 띠와 엠블럼. 남쪽 벽: 지휘 갤러리 (y 24, 계단 두 줄), 그 위 함교 (y 120~150)
// 네 모서리 (±55, ±55): 갠트리 탑 (바닥 → 천장) + 둘레 나선 계단 → 탑 갑판 y 60 → 갑판끼리 캣워크 고리 y 60
//   남쪽 두 탑은 나선이 y 120 까지 이어져 함교로 건너간다. 공중: 남북 다리 y 100 (x ±30), 천장 크레인 레일 y 162, 매달린 함선 둘
// 저중력 (중력 40%, 낙하 속도 14 m/s): update 가 공중의 플레이어에 위쪽 힘을 준다
// 바닥: 착륙장 둘 (전투기), 셔틀 둘, 전투 구역엔 낮은 컨테이너·연료 카트, 바깥은 8m 칸 정비 블록 도시 + 레일 길 (x ±34), 노랑 유도선
#include "blockout.h"

static const float H = bo::H, TOP = bo::TOP;

// 오르기용 나선: 한 바퀴 perTurn 칸(4의 배수), 칸마다 0.8m 이하로 오른다. 마지막 칸은 축 방향이라 가운데로 곧은 통로를 깐다
static void climb(float x, float z, float r, float y0, float y1, float step, const Material& m, int perTurn) {
    int q = perTurn / 4;
    int n = (int)ceilf((y1 - y0) / 0.8f);
    n = ((n - 1 + q - 1) / q) * q + 1;
    float da = 2.0f * PI / perTurn;
    for (int i = 0; i < n; ++i) {
        float a = i * da, y = y0 + (y1 - y0) * (i + 1) / n;
        bo::box({ x + cosf(a) * r, y - 0.4f, z + sinf(a) * r }, { step, 0.8f, step }, m);
    }
}

// 철골 모델 (tools/room01_truss.py 가 코드로 만든 것): 12m 격자탑 6마디 (48m), 2.4m 기둥 16마디 (96m). 원점 = 바닥 가운데
static Model *gantryM, *mastM;
static const float GANTRY_H = 48.0f, MAST_H = 96.0f, TRUSS_W = 12.0f, MAST_W = 2.4f;
// 쌓인 철골 모델을 y0~y1 에 늘여 놓는다 (가로 배율 sxz, 세로는 길이에 맞춤). 충돌은 따로 (속이 빈 탑이라)
static void steel(Model* m, float x, float z, float y0, float y1, float sxz, float nominalH) {
    addModel(m, glm::translate(glm::mat4(1.0f), { x, y0, z }) * glm::scale(glm::mat4(1.0f), { sxz, (y1 - y0) / nominalH, sxz }),
             modelMaterial(glm::vec3(1.0f)), false);
}
static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, M_DARK, true };
    b.hidden = true;
    localBoxes.push_back(b);
}
// 기둥: 격자 기둥 모델 (없으면 상자 기둥). 충돌은 기둥 굵기 상자
static void mastCol(float x, float z, float y0, float y1, float w, const Material& m) {
    if (!mastM) { bo::column(x, z, y0, y1, w, m); return; }
    steel(mastM, x, z, y0, y1, w / MAST_W, MAST_H);
    hiddenBox({ x, (y0 + y1) * 0.5f, z }, { w, y1 - y0, w });
}

// 발판 모델 (tools/room01_walk.py): 원래 상자는 보이지 않는 충돌로 남기고 (발 디딤 그대로) 모델만 그린다
static Model *catwalkM, *stairGalM, *stairCmdM, *spiralM;
static void hideFrom(size_t n0) {
    for (size_t i = n0; i < localBoxes.size(); ++i) localBoxes[i].hidden = true;
}
static void place(Model* m, glm::vec3 p, float yaw, glm::vec3 s) {
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), s),
             modelMaterial(glm::vec3(1.0f)), false);
}
// 다리: catwalk 모델 (폭 3, 길이 48) 을 폭·길이에 맞춰 늘인다
static void walkBridge(glm::vec3 a, glm::vec3 b, float w, const Material& m, float rail, const Material* rm) {
    size_t n0 = localBoxes.size();
    bo::bridge(a, b, w, m, rail, rm);
    if (!catwalkM) return;
    hideFrom(n0);
    glm::vec3 d = b - a;
    bool alongX = fabsf(d.x) >= fabsf(d.z);
    place(catwalkM, (a + b) * 0.5f, alongX ? PI * 0.5f : 0.0f, { w / 3.0f, 1.0f, (alongX ? fabsf(d.x) : fabsf(d.z)) / 48.0f });
}
// 계단: 모델은 +z 로 오르고 원점 = 첫 칸 앞 모서리 (stair_gal 92칸 폭 3, stair_cmd 48칸 폭 4)
static void walkStairs(Model* sm, glm::vec3 from, glm::vec3 dir, int n, float rise, float run, float w, const Material& m) {
    size_t n0 = localBoxes.size();
    bo::stairs(from, dir, n, rise, run, w, m);
    if (!sm) return;
    hideFrom(n0);
    place(sm, from, atan2f(dir.x, dir.z), glm::vec3(1.0f));
}
// 모서리 탑 나선 (r 14, 16칸/바퀴): spiral 모델은 0→60 한 벌, 60→120 도 모양이 같아 y0 만 올린다
static void walkClimb(float x, float z, float y0, float y1, const Material& m) {
    size_t n0 = localBoxes.size();
    climb(x, z, 14, y0, y1, 3.4f, m, 16);
    if (!spiralM || fabsf(y1 - y0 - 60.0f) > 0.01f) return;
    hideFrom(n0);
    place(spiralM, { x, y0, z }, 0.0f, glm::vec3(1.0f));
}

// 철골 갠트리 탑 (참고 사진의 파란 불 철탑): 네 모서리 기둥 + 8m 마다 가로 띠 + 기둥 따라 파란 빛 줄. 가운데는 비어 있다
// 모델이 있으면 H형강 기둥·X 가새·연결판 격자탑 모델 + 모서리 기둥 충돌 상자
static void gantry(float x, float z, float y0, float y1, float w, const Material& m, const Material& glow) {
    float o = w * 0.5f - 0.6f;
    Model* tm = gantryM;
    int nStack = std::max(1, (int)roundf((y1 - y0) / GANTRY_H));     // 천장까지 가는 탑은 48m 모델을 넷 쌓는다
    for (int k = 0; tm && k < nStack; ++k)
        steel(tm, x, z, y0 + (y1 - y0) * k / nStack, y0 + (y1 - y0) * (k + 1) / nStack, w / TRUSS_W, GANTRY_H);
    for (int i = 0; i < 4; ++i) {
        float px = x + ((i & 1) ? o : -o), pz = z + ((i & 2) ? o : -o);
        if (tm) hiddenBox({ px, (y0 + y1) * 0.5f, pz }, { 1.2f, y1 - y0, 1.2f });
        else bo::column(px, pz, y0, y1, 1.2f, m);
        bo::box({ px + ((i & 1) ? 0.65f : -0.65f), (y0 + y1) * 0.5f, pz }, { 0.15f, y1 - y0, 0.4f }, glow, false);
    }
    for (float y = y0 + 8; !tm && y < y1; y += 8) {
        bo::box({ x, y, z - o }, { w, 0.6f, 0.6f }, m);
        bo::box({ x, y, z + o }, { w, 0.6f, 0.6f }, m);
        bo::box({ x - o, y, z }, { 0.6f, 0.6f, w }, m);
        bo::box({ x + o, y, z }, { 0.6f, 0.6f, w }, m);
    }
}

// 선체에 쓰는 큰 글자 (5x7 점, 점 하나 cell m). 면은 x = fx, 글자는 dz 방향(±1)으로 이어진다
static void hullText(const char* t, float fx, float y, float z, float dz, float cell, const Material& m) {
    static const char* G[6][7] = {
        { "10001", "11001", "10101", "10011", "10001", "10001", "10001" },   // N
        { "00000", "00000", "00000", "11111", "00000", "00000", "00000" },   // -
        { "01110", "10001", "10011", "10101", "11001", "10001", "01110" },   // 0
        { "00100", "01100", "00100", "00100", "00100", "00100", "01110" },   // 1
        { "01110", "10001", "00001", "00010", "00100", "01000", "11111" },   // 2
        { "11110", "00001", "00001", "01110", "00001", "00001", "11110" } }; // 3
    for (int k = 0; t[k]; ++k) {
        int g = t[k] == 'N' ? 0 : t[k] == '-' ? 1 : t[k] == '0' ? 2 : t[k] == '1' ? 3 : t[k] == '2' ? 4 : 5;
        for (int r = 0; r < 7; ++r)
            for (int c = 0; c < 5; ++c)
                if (G[g][r][c] == '1') bo::box({ fx, y + (6 - r) * cell, z + dz * (k * 6 + c) * cell }, { 0.1f, cell * 0.9f, cell * 0.9f }, m, false);
    }
}

// 거대 함선: c = 몸통 가운데, 길이 L (z 방향, dir = +1 이면 뱃머리가 +z), 폭 W. 몸통 높이 12, 아래로 엔진 통 넷 (몸통 밑 9m)
static void bigShip(glm::vec3 c, float L, float W, float dir, const char* label, const Material& hull, const Material& dark,
                    const Material& glow, const Material& lamp) {
    auto Z = [&](float f) { return c.z + dir * f * L; };
    bo::box(c, { W, 12, L * 0.8f }, hull);                                                      // 몸통
    bo::box({ c.x, c.y - 1, Z(0.455f) }, { W * 0.69f, 10, L * 0.11f }, hull);                   // 앞 (좁아짐)
    bo::box({ c.x, c.y - 2, Z(0.545f) }, { W * 0.38f, 8, L * 0.07f }, hull);                    // 뱃머리
    bo::box({ c.x, c.y - 5, c.z }, { W * 0.81f, 2, L * 0.73f }, dark);                          // 배 밑판
    bo::box({ c.x, c.y + 9, Z(-0.16f) }, { W * 0.44f, 6, L * 0.2f }, hull);                     // 등 위 함교탑
    bo::box({ c.x, c.y + 10.5f, Z(-0.06f) }, { W * 0.38f, 1.2f, 0.3f }, bo::glow({ 0.6f, 0.85f, 1.0f }, 2.0f), false);
    bo::box({ c.x, c.y, Z(-0.41f) }, { W * 0.88f, 10, 2 }, dark);                              // 고물
    for (int k = -1; k <= 1; k += 2) {
        bo::box({ c.x + k * W * 0.28f, c.y, Z(-0.423f) }, { W * 0.22f, 7, 0.4f }, glow, false);  // 엔진 빛
        bo::box({ c.x + k * W * 0.75f, c.y + 2, Z(-0.07f) }, { W * 0.5f, 1.2f, L * 0.24f }, hull);   // 날개
        bo::box({ c.x + k * W * 0.94f, c.y - 3, Z(-0.07f) }, { 3, 9, L * 0.09f }, dark);         // 날개 끝 아래로 꺾임
        for (float f : { -0.36f, 0.09f }) {                                                       // 아래로 내린 엔진 통
            bo::box({ c.x + k * W * 0.62f, c.y - 9, Z(f) }, { 7, 7, 10 }, dark);
            bo::box({ c.x + k * W * 0.62f, c.y - 9, Z(f) - dir * 5.2f }, { 5, 5, 0.3f }, glow, false);
        }
        for (float f = -0.36f; f <= 0.37f; f += 0.09f)                                            // 옆구리 등
            bo::box({ c.x + k * (W * 0.5f + 0.05f), c.y - 3, Z(f) }, { 0.1f, 0.4f, 3 }, lamp, false);
    }
    float tl = 21.6f * 0.5f;     // 글자 길이 절반 (4자 × 6칸 × 0.9m)
    hullText(label, c.x + W * 0.5f + 0.1f, c.y - 0.5f, c.z + tl, -1, 0.9f, lamp);
    hullText(label, c.x - W * 0.5f - 0.1f, c.y - 0.5f, c.z - tl, 1, 0.9f, lamp);
}

// Meshy 모델 (assets/rooms/01, 원본·프롬프트는 raw/ASSETS.md). 못 읽으면 nullptr → 그 자리는 상자 블록아웃으로 남는다
// 함선 모델은 모두 뱃머리가 모델 −x: yaw +π/2 면 뱃머리 +z, −π/2 면 −z
static const char* DIR = "assets/rooms/01/";
static Model *capA, *capB, *fighterM, *shuttleM, *dockM, *courierM, *containerM, *cartM, *machA, *machB, *tugM, *tanksM, *hoistM,
    *clampM, *holoM, *consoleM;
static glm::vec3 msize(Model* m) { return m->bmax - m->bmin; }
// p = 놓을 자리의 바닥 가운데. s = 크기 배율. 충돌은 엔진이 돌린 모델을 감싸는 축 정렬 상자로 만든다
// hull > 0: 함선 표시 (room_01.frag 가 선체 판·창·엔진 빛을 덧그린다). tex = 종류(1 큰 함선, 2 작은 배), texScale = 고물 쪽 끝 x (크기 반영)
static void put(Model* m, glm::vec3 p, float yaw, float s = 1.0f, bool solid = true, int hull = 0) {
    if (!m) return;
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    Material mat = modelMaterial(glm::vec3(1.0f));
    if (hull) { mat.tex = hull; mat.texScale = m->bmax.x * s; }
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(s)) *
                    glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), mat, solid);
}

// 함교 비상 창: F 로 열면 유리가 위로 말려 올라가고, 함교 안의 것을 창 쪽으로 세게 빨아낸다
static const float HATCH_TAG = 7777.0f;
static bool hatchOpen = false, fWasDown = false, nearLever = false;
static float hatchT = 0.0f;     // 0 닫힘 ~ 1 열림

static void build() {
    preloadModels(DIR, { "capital_a", "capital_b", "fighter", "shuttle", "dock_ship", "courier", "container", "fuel_cart", "machine_a",
                         "machine_b", "tug", "fuel_tanks", "crane_hoist", "ship_clamp", "holo_table", "console", "truss_gantry", "mast", "catwalk", "stair_gal", "stair_cmd", "spiral" });
    capA = loadModel(DIR, "capital_a");      capB = loadModel(DIR, "capital_b");    fighterM = loadModel(DIR, "fighter");
    shuttleM = loadModel(DIR, "shuttle");    dockM = loadModel(DIR, "dock_ship");   courierM = loadModel(DIR, "courier");
    containerM = loadModel(DIR, "container"); cartM = loadModel(DIR, "fuel_cart");  machA = loadModel(DIR, "machine_a");
    machB = loadModel(DIR, "machine_b");     tugM = loadModel(DIR, "tug");          tanksM = loadModel(DIR, "fuel_tanks");
    hoistM = loadModel(DIR, "crane_hoist");  clampM = loadModel(DIR, "ship_clamp"); holoM = loadModel(DIR, "holo_table");
    consoleM = loadModel(DIR, "console");
    catwalkM = loadModel(DIR, "catwalk");     stairGalM = loadModel(DIR, "stair_gal"); stairCmdM = loadModel(DIR, "stair_cmd");
    spiralM = loadModel(DIR, "spiral");
    gantryM = loadModel(DIR, "truss_gantry"); mastM = loadModel(DIR, "mast");
    const float QT = PI * 0.5f;
    addRoomShell({ 0.42f, 0.44f, 0.48f }, { 0.10f, 0.11f, 0.13f });   // 닫힌 방: 제국 회색 벽, 어두운 갑판
    for (Box& b : localBoxes)                                          // 바닥: 엔진 타일 대신 room_01.frag 의 갑판 무늬 (무늬 11)
        if (b.shellDir.y < -0.5f) b.mat = Material{ b.mat.color, 0.35f, 48.0f, 0.0f, 11 };
    std::mt19937 r(7919u * 1u + 101u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };

    // 재질 (팔레트: refs/README.md 3절)
    const Material panel = bo::mat({ 0.54f, 0.56f, 0.59f }, TEX_PANEL, 4.0f, 0.35f, 32.0f);    // 제국 회색 #8A8F96
    const Material dark = bo::mat({ 0.17f, 0.18f, 0.21f }, TEX_PANEL, 4.0f, 0.4f, 32.0f);      // 어두운 판넬 #2B2F36
    const Material deck = bo::mat({ 0.08f, 0.09f, 0.11f }, TEX_TILE, 4.0f, 0.8f, 96.0f);       // 반짝이는 갑판 #15181D
    const Material grate = bo::mat({ 0.17f, 0.18f, 0.21f }, TEX_TILE, 2.0f, 0.4f, 32.0f);      // 갤러리·캣워크 바닥
    const Material truss = bo::metal({ 0.40f, 0.42f, 0.46f });
    const Material yellow = bo::mat({ 0.90f, 0.70f, 0.16f }, TEX_METAL, 3.0f, 0.4f, 32.0f);   // 경고 노랑 #E5B22A
    const Material gold = bo::metal({ 0.79f, 0.64f, 0.29f });                                  // 노바 금 #C9A24A
    const Material orange = bo::mat({ 0.89f, 0.44f, 0.17f }, TEX_PANEL, 3.0f, 0.5f, 48.0f);    // 밀라노 주황 #E2702B
    const Material blue = bo::mat({ 0.18f, 0.44f, 0.71f }, TEX_PANEL, 3.0f, 0.5f, 48.0f);
    const Material cargo = bo::mat({ 0.36f, 0.39f, 0.42f }, TEX_CRATE, -1.0f);
    const Material pill = bo::glow({ 0.91f, 0.95f, 1.0f }, 3.0f);                                // 알약 빛 #E8F1FF
    const Material line = bo::glow({ 0.90f, 0.70f, 0.16f }, 1.2f);                               // 바닥 유도선
    const Material red = bo::glow({ 0.85f, 0.20f, 0.16f }, 3.0f);                                // 경고 빨강 (조금만)
    const Material novaBlue = bo::glow({ 0.25f, 0.66f, 0.96f }, 2.5f);                           // 노바 하늘 #3FA9F5
    const Material space{ { 1, 1, 1 }, 0.0f, 1.0f, 1.0f, 8 };                                // 무늬 8: 우주 + 힘장 (room_01.frag)
    const glm::vec3 coolL{ 1.7f, 1.9f, 2.3f }, fieldL{ 0.8f, 1.6f, 2.6f }, redL{ 2.2f, 0.4f, 0.3f }, goldL{ 2.2f, 1.7f, 0.9f };

    // ---------------- 북쪽: 격납고 입구 ----------------
    const float MX = 60.0f, MY = 76.0f;
    bo::box({ 0, MY * 0.5f, H - 0.6f }, { MX * 2, MY, 1.2f }, space);                    // 힘장 판: 너머 우주는 셰이더가 보는 방향으로 그린다
    bo::box({ 0, 0.4f, H - 1.6f }, { MX * 2, 0.8f, 0.6f }, novaBlue, false);           // 힘장 밑 발광 띠
    for (int s = -1; s <= 1; s += 2) {                                                   // 두꺼운 문틀 + 경고 띠
        bo::box({ s * (MX + 3), MY * 0.5f, H - 4 }, { 6, MY, 8 }, dark);
        bo::box({ s * (MX + 0.2f), MY * 0.5f, H - 6 }, { 0.4f, MY, 0.4f }, yellow, false);
    }
    bo::box({ 0, MY + 2.5f, H - 4 }, { MX * 2 + 12, 5, 8 }, dark);                       // 머리 보 (y 76~81, 포털 자리 82.7 아래)
    bo::box({ 0, MY + 0.2f, H - 8.1f }, { MX * 2, 0.4f, 0.2f }, yellow, false);
    bo::light({ -30, 20, H - 10 }, fieldL, 40.0f);
    bo::light({ 30, 20, H - 10 }, fieldL, 40.0f);
    bo::light({ 0, 60, H - 10 }, fieldL, 36.0f);

    // ---------------- 바닥 갑판 ----------------
    // 유도선: 입구에서 가운데로 (x ±8), 착륙장 원 둘 (조각 상자 24개)
    for (int s = -1; s <= 1; s += 2) bo::box({ s * 8.0f, 0.03f, 50 }, { 0.5f, 0.04f, 76 }, line, false);
    for (glm::vec2 p : { glm::vec2(-46, 14), glm::vec2(46, 14) }) {
        for (int i = 0; i < 24; ++i) {
            float a = i * PI / 12.0f;
            bo::box({ p.x + cosf(a) * 14.0f, 0.03f, p.y + sinf(a) * 14.0f }, { 3.6f, 0.04f, 3.6f }, line, false);
        }
        bo::slab(p.x, p.y, 0.3f, 20, 20, grate, 0.3f);
        // 전투기 (육각 날개 변형): 공 조종석 + 양쪽 세운 날개판 + 날개 잇는 팔
        if (fighterM) put(fighterM, { p.x, 0.3f, p.y }, QT, 1.0f, true, 2);
        else {
            bo::box({ p.x, 4.0f, p.y }, { 4.4f, 4.4f, 4.4f }, panel);
            bo::box({ p.x, 4.0f, p.y + 2.3f }, { 2.2f, 2.2f, 0.4f }, dark, false);
            bo::box({ p.x, 4.0f, p.y }, { 10, 0.8f, 0.8f }, dark);
            for (int s = -1; s <= 1; s += 2) bo::box({ p.x + s * 5.4f, 4.6f, p.y }, { 0.5f, 8.6f, 7.4f }, dark);
        }
        bo::light({ p.x, 9, p.y }, coolL, 22.0f);
    }
    // 셔틀 둘 (남서·남동, 큰 엄폐물): 몸통 + 솟은 꼬리 날개 + 접힌 날개
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 54.0f, z = -30.0f;
        if (shuttleM) { put(shuttleM, { x, 0, z }, QT, 1.0f, true, 2); continue; }
        bo::box({ x, 3.0f, z }, { 10, 6, 18 }, panel);
        bo::box({ x, 2.0f, z + 10.5f }, { 6, 4, 3 }, dark);
        bo::box({ x, 11.0f, z - 2 }, { 1.2f, 10, 10 }, panel);
        for (int k = -1; k <= 1; k += 2) bo::box({ x + k * 8.0f, 6.0f, z - 2 }, { 6, 0.8f, 12 }, dark);
        bo::box({ x, 0.6f, z - 9.5f }, { 6, 1.2f, 1 }, red, false);   // 엔진 빛
    }
    // 전투 구역 엄폐물: 낮은 화물 컨테이너·연료 카트·장비 상자 (빈 바닥 절반 이상)
    const glm::vec4 covers[] = { { -16, 12, 7, 2.6f }, { 18, -14, 2.6f, 7 }, { 15, 16, 3, 3 }, { -17, -16, 3, 3 },
                                 { -2, 22, 8, 1.6f }, { 2, -22, 8, 1.6f }, { 24, 4, 2.6f, 6 }, { -24, -4, 2.6f, 6 } };
    int ci = 0;
    for (glm::vec4 c : covers) {
        bool cart = ci++ % 4 == 2;
        float h = cart ? 1.8f : 2.6f;
        Model* cm = cart ? cartM : containerM;
        if (cm) { put(cm, { c.x, 0, c.y }, c.z > c.w ? 0.0f : QT); continue; }
        bo::box({ c.x, h * 0.5f, c.y }, { c.z, h, c.w }, cart ? yellow : cargo);
        if (cart) bo::box({ c.x, h + 0.6f, c.y }, { 1.4f, 1.2f, 1.4f }, novaBlue, false);
    }
    // 바깥 바닥 = 정비 블록 도시 (참고 사진: 빽빽한 장비 덩어리 + 주황 작업등). 8m 칸마다 덩어리 하나, 길은 비워 둔다
    const Material warm = bo::glow({ 1.0f, 0.55f, 0.2f }, 3.0f);
    int warmLights = 0, tanksPlaced = 0;
    for (float cx = -64; cx <= 64; cx += 8)
        for (float cz = -64; cz <= 56; cz += 8) {
            if (fabsf(cx) < 34 && fabsf(cz) < 34) continue;                                       // 전투 구역 + 갠트리 둘레
            if (fabsf(cx) < 14 && cz > 30) continue;                                              // 입구 → 가운데 유도로
            if (fabsf(fabsf(cx) - 34) < 3) continue;                                              // 레일 길
            if (hypotf(fabsf(cx) - 46, cz - 14) < 17 || hypotf(fabsf(cx) - 54, cz + 30) < 14) continue;   // 착륙장·셔틀
            if (hypotf(fabsf(cx) - 55, fabsf(cz) - 55) < 18) continue;                            // 모서리 탑 나선
            if (fabsf(fabsf(cx) - 30) < 5 && cz < -30) continue;                                  // 지휘 갤러리 계단
            if (fabsf(cx) > 62) continue;                                                         // 갤러리 앞 계단
            if (U(0, 1) < 0.08f) continue;
            float w = U(4, 6.5f), d = U(4, 6.5f), h = U(1.5f, 5.5f);
            int kind = (int)U(0, 3.99f);
            const Material& m = kind == 0 ? cargo : kind == 1 ? panel : dark;
            // 모델: 0 컨테이너 (가끔 2단), 1 발전기, 2 정비 장비, 3 연료 탱크 묶음 (6개까지, 칸에 맞게 0.75배) 아니면 발전기
            Model* mm = kind == 0 ? containerM : kind == 1 ? machA : kind == 2 ? machB : (tanksPlaced < 6 ? tanksM : machA);
            if (mm) {
                float sc = mm == tanksM ? 0.75f : 1.0f, yaw = (float)(int)U(0, 3.99f) * QT;
                put(mm, { cx, 0, cz }, yaw, sc);
                glm::vec3 e = msize(mm) * sc;
                if (mm == tanksM) ++tanksPlaced;
                if (mm == containerM && U(0, 1) < 0.4f) { put(mm, { cx, e.y, cz }, yaw + U(-0.2f, 0.2f)); e.y *= 2.0f; }
                w = d = std::max(e.x, e.z); h = e.y;
                kind = 1;   // 아래 등 높이: 모델엔 "위에 얹은 장비" 가 없다
            } else {
                bo::box({ cx, h * 0.5f, cz }, { w, h, d }, m);
                if (kind == 3) bo::box({ cx, h + 1.0f, cz }, { w * 0.5f, 2.0f, d * 0.6f }, panel);      // 위에 얹은 장비
            }
            if (U(0, 1) < 0.6f) bo::box({ cx + w * 0.5f, h * 0.7f, cz }, { 0.2f, 0.5f, 1.2f }, warm, false);   // 작업등
            if (U(0, 1) < 0.3f) bo::box({ cx, h + (kind == 3 ? 2.2f : 0.15f), cz }, { 1.0f, 0.3f, 1.0f }, warm, false);
            if (warmLights < 8 && U(0, 1) < 0.15f) { bo::light({ cx, h + 3, cz }, glm::vec3(2.4f, 1.3f, 0.5f), 16.0f); ++warmLights; }
        }
    // 통로 바닥 유도등: 레일 길·입구 유도로·바깥 갑판 가장자리 (사진의 바닥 불빛 줄)
    const Material dotL = bo::glow({ 0.55f, 0.8f, 1.0f }, 2.5f);
    for (float z = -78; z <= 82; z += 4) {
        for (int s = -1; s <= 1; s += 2) {
            bo::box({ s * 31.4f, 0.05f, z }, { 0.4f, 0.1f, 0.8f }, dotL, false);
            bo::box({ s * 36.6f, 0.05f, z + 2 }, { 0.4f, 0.1f, 0.8f }, warm, false);
            bo::box({ s * 67.0f, 0.05f, z }, { 0.4f, 0.1f, 0.8f }, dotL, false);
        }
    }
    for (float x = -64; x <= 64; x += 4) bo::box({ x, 0.05f, -66 }, { 0.8f, 0.1f, 0.4f }, dotL, false);
    // 레일 길: x ±34 에 두 줄 궤도 (낮아서 걸어 넘는다) + 노랑 가장자리
    for (int s = -1; s <= 1; s += 2) {
        for (int k = -1; k <= 1; k += 2) bo::box({ s * 34.0f + k * 0.8f, 0.08f, -10 }, { 0.25f, 0.16f, 150 }, truss, false);
        for (int k = -1; k <= 1; k += 2) bo::box({ s * 34.0f + k * 2.4f, 0.03f, -10 }, { 0.3f, 0.04f, 150 }, line, false);
        for (float z : { -60.0f, -24.0f, 18.0f, 54.0f }) put(tugM, { s * 34.0f, 0, z + s * 4.0f }, s * QT);   // 레일 위 견인차
    }

    // ---------------- 동·서 정비 갤러리 3층 ----------------
    const float GX = 70.0f;   // 갤러리 안쪽 끝 (|x| > 70)
    for (int s = -1; s <= 1; s += 2) {
        float cx = s * (GX + H) * 0.5f, w = H - GX;
        for (float y : { 14.0f, 30.0f, 46.0f }) {
            bo::box({ cx, y - 0.4f, 0 }, { w, 0.8f, 2 * H - 2 }, grate);
            bo::box({ s * (GX + 0.1f), y + 0.55f, 0 }, { 0.2f, 1.1f, 2 * H - 2 }, truss);              // 난간
            for (float z = -78; z <= 78; z += 13) bo::box({ s * (H - 0.3f), y + 5.5f, z }, { 0.2f, 1.0f, 4.5f }, pill, false);   // 벽 알약 빛
            for (float z = -84; z <= 84; z += 24) bo::box({ s * (GX + 0.2f), y - 1.2f, z }, { 0.6f, 0.4f, 3.0f }, pill, false); // 처마 밑 빛
        }
        for (float z = -84; z <= 84; z += 12) mastCol(s * (GX + 0.6f), z, 0, 46, 1.2f, truss);   // 갤러리 기둥
        // 긴 계단: 갤러리 앞 (x ±68.5) 바닥 → 14 → 30 → 46, z −44 에서 +z 로. 층마다 갤러리로 옆걸음
        walkStairs(stairGalM, { s * 68.5f, 0, -44 }, { 0, 0, 1 }, 92, 0.5f, 0.8f, 3.0f, grate);
        for (float y : { 14.0f, 30.0f, 46.0f })                                                   // 갤러리에 줄지어 정박한 함선
            for (float z = -70; z <= 70; z += 28) {
                float x = s * 81.0f;
                if (dockM) { put(dockM, { x, y, z }, (int)(z / 28) % 2 ? QT : -QT, 1.0f, true, 2); continue; }
                bo::box({ x, y + 2.0f, z }, { 6, 3, 13 }, panel);
                bo::box({ x, y + 2.6f, z + 7.5f }, { 3, 1.8f, 2 }, dark);
                bo::box({ x, y + 1.6f, z - 2 }, { 16, 0.5f, 5 }, dark);
                bo::box({ x, y + 0.25f, z }, { 2, 0.5f, 2 }, truss);
                bo::box({ x, y + 2.0f, z - 6.7f }, { 4, 1.5f, 0.3f }, (int)(z / 28) % 2 ? warm : novaBlue, false);
            }
        bo::light({ s * 80.0f, 10, -40 }, coolL, 26.0f);
        bo::light({ s * 80.0f, 26, 40 }, coolL, 26.0f);
    }
    // 서쪽 요람: 밀라노풍 소형 함선 (주황 몸통 + 파란 띠 + 조종석 유리), 갤러리 30 에서 팔로 붙잡음. 윗면은 발판
    {
        glm::vec3 c{ -58, 21, 4 };
        if (courierM) put(courierM, { c.x, 20.5f, c.z }, QT, 1.0f, true, 2);
        else {
            bo::box(c, { 8, 4, 22 }, orange);
            bo::box(c + glm::vec3(0, 0.2f, -12.5f), { 5, 3, 3 }, orange);
            bo::box(c + glm::vec3(0, 2.4f, 6), { 4.5f, 1.2f, 6 }, blue);
            bo::box(c + glm::vec3(0, 1.2f, 10.5f), { 4, 2, 2 }, bo::glow({ 0.6f, 0.85f, 1.0f }, 1.2f));
            for (int k = -1; k <= 1; k += 2) bo::box(c + glm::vec3(k * 7.0f, -0.6f, -3), { 6, 0.6f, 10 }, orange);   // 날개
            bo::box(c + glm::vec3(0, -1.6f, -14.5f), { 4, 1.5f, 1 }, novaBlue, false);                           // 엔진
        }
        for (float z : { -6.0f, 14.0f }) bo::box({ -64, 27.5f, c.z + z - 4 }, { 12, 1.0f, 1.2f }, yellow);    // 요람 팔 → 갤러리
        bo::light(c + glm::vec3(4, 6, 0), goldL, 18.0f);
    }
    // 동쪽 벽: 노바 군단 금·청 띠 (y 52) + 별 엠블럼 (z +40, y 66)
    bo::box({ H - 0.3f, 52.0f, 0 }, { 0.3f, 1.4f, 2 * H - 4 }, gold, false);
    bo::box({ H - 0.35f, 53.2f, 0 }, { 0.3f, 0.5f, 2 * H - 4 }, novaBlue, false);
    {
        glm::vec3 e{ H - 0.4f, 66, 40 };
        bo::box(e, { 0.3f, 14, 14 }, dark, false);
        bo::box(e - glm::vec3(0.1f, 0, 0), { 0.3f, 11, 2.2f }, gold, false);
        bo::box(e - glm::vec3(0.1f, 0, 0), { 0.3f, 2.2f, 11 }, gold, false);
        bo::box(e - glm::vec3(0.2f, 0, 0), { 0.3f, 2.4f, 2.4f }, novaBlue, false);
        bo::light(e - glm::vec3(6, 0, 0), goldL, 20.0f);
    }
    // 동쪽 화물 리프트 둘 (갤러리 안 세로 통)
    for (float z : { -60.0f, 50.0f }) {
        bo::box({ GX - 3, 23, z }, { 4, 46, 4 }, dark);
        bo::box({ GX - 3, 23, z - 2.2f }, { 4.2f, 46, 0.3f }, yellow, false);
    }

    // ---------------- 남쪽: 지휘 갤러리 (y 24) + 함교 (y 120~150) ----------------
    const float CZ = -74.0f;   // 지휘 갤러리 앞 끝
    bo::box({ 0, 23.4f, (CZ - H) * 0.5f }, { 120, 1.2f, H + CZ }, grate);
    bo::box({ 0, 24.6f, CZ + 0.1f }, { 120, 1.2f, 0.2f }, gold);                                   // 금 난간
    bo::box({ 0, 32, -H + 2 }, { 100, 16, 4 }, dark);                                               // 관제실 뒷벽
    bo::box({ 0, 34, -H + 4.1f }, { 90, 4, 0.2f }, novaBlue, false);                               // 창 너머 화면 띠
    if (holoM) {
        put(holoM, { 0, 24, -82 }, 0.0f);
        bo::box({ 0, 24 + msize(holoM).y + 0.4f, -82 }, { 8.5f, 0.08f, 2.4f }, novaBlue, false);     // 홀로그램 판
    } else {
        bo::box({ 0, 26, -82 }, { 14, 1.2f, 4 }, novaBlue, false);                                 // 홀로그램 테이블
        bo::box({ 0, 25, -82 }, { 12, 1.0f, 3 }, dark);
    }
    for (float x = -40; x <= 40; x += 16) if (fabsf(x) > 10) put(consoleM, { x, 24, -86 }, PI);
    for (float x = -56; x <= 56; x += 16) mastCol(x, CZ + 1, 0, 23, 1.2f, truss);
    for (int s = -1; s <= 1; s += 2) walkStairs(stairCmdM, { s * 30.0f, 0, -36 }, { 0, 0, -1 }, 48, 0.5f, 0.8f, 4.0f, grate);
    bo::light({ 0, 30, -80 }, goldL, 28.0f);
    bo::light({ 0, 18, -70 }, coolL, 30.0f);
    // 함교: 갑판 y 120, 유리창 띠, 지붕 y 150
    bo::box({ 0, 119.4f, -70 }, { 80, 1.2f, 40 }, grate);
    bo::box({ 0, 150.5f, -70 }, { 84, 1.0f, 44 }, dark);
    bo::box({ 0, 135, -H + 1 }, { 84, 30, 2 }, dark);
    for (int s = -1; s <= 1; s += 2) bo::box({ s * 41.5f, 135, -82 }, { 1, 30, 16 }, dark);   // 옆벽은 뒤쪽만: 앞쪽 옆으로 기둥 나선이 들어온다
    bo::box({ 0, 120.6f, -50.5f }, { 80, 1.2f, 1 }, dark);                                          // 창턱 (y 120~121.2)
    for (float x = -30; x <= 30; x += 15) bo::box({ x, 133, -50.5f }, { 0.6f, 24, 0.6f }, dark, false);   // 창살
    bo::box({ 0, 147.5f, -50.5f }, { 80, 5, 1 }, dark);
    if (consoleM) for (float x : { -9.0f, -3.0f, 3.0f, 9.0f }) put(consoleM, { x, 120, -62 }, PI);   // 함교 콘솔
    else bo::box({ 0, 121, -62 }, { 20, 1.0f, 4 }, novaBlue, false);
    bo::light({ 0, 130, -70 }, coolL, 32.0f);
    {   // 함교 꾸밈: 양옆 승무원 콘솔 줄, 가운데 홀로 탁자, 뒷벽 큰 화면 셋, 천장 빛 띠·보, 바닥 유도등, 창틀 빛
        if (consoleM)
            for (float x : { -32.0f, -26.0f, -20.0f, 20.0f, 26.0f, 32.0f }) put(consoleM, { x, 120, -70 }, PI);
        if (holoM) put(holoM, { 0, 120, -76 }, 0.0f);
        bo::box({ 0, 120.03f, -76 }, { 5, 0.06f, 5 }, bo::glow({ 0.25f, 0.66f, 0.96f }, 0.8f), false);   // 홀로 탁자 밑 빛 판
        bo::light({ 0, 125, -76 }, glm::vec3(0.6f, 1.5f, 2.8f), 16.0f);
        for (float x : { -24.0f, 0.0f, 24.0f }) {                                                 // 뒷벽 화면 (테두리 + 화면)
            bo::box({ x, 134, -88.6f }, { 18, 10, 0.4f }, dark, false);
            bo::box({ x, 134, -88.3f }, { 16.6f, 8.6f, 0.2f }, bo::glow({ 0.20f, 0.45f, 0.75f }, 1.1f), false);
            for (int k = 0; k < 4; ++k) bo::box({ x - 6 + k * 3.2f, 131.5f + (k % 2) * 1.6f, -88.15f }, { 2.4f, 0.25f, 0.1f }, novaBlue, false);
        }
        for (float x : { -28.0f, -14.0f, 14.0f, 28.0f }) {                                        // 천장 보 + 빛 띠 (앞뒤로)
            bo::box({ x, 149.4f, -70 }, { 1.2f, 1.6f, 40 }, dark, false);
            bo::box({ x, 148.5f, -70 }, { 0.5f, 0.2f, 34 }, pill, false);
        }
        for (int s = -1; s <= 1; s += 2) {
            bo::box({ s * 4.0f, 120.04f, -70 }, { 0.25f, 0.08f, 36 }, novaBlue, false);           // 가운데 통로 유도등
            bo::box({ s * 16.0f, 120.04f, -70 }, { 0.25f, 0.08f, 36 }, line, false);
        }
        bo::box({ 0, 121.35f, -51.1f }, { 80, 0.12f, 0.12f }, novaBlue, false);                   // 창턱 빛
        bo::box({ 0, 144.85f, -51.1f }, { 80, 0.12f, 0.12f }, novaBlue, false);
        // 비상 개방 레버 (창 앞 가운데): F 로 창을 열고 닫는다. 받침 노랑, 버튼 빨강
        bo::box({ 0, 120.6f, -55.5f }, { 1.4f, 1.2f, 1.4f }, yellow);
        bo::box({ 0, 121.35f, -55.5f }, { 0.7f, 0.3f, 0.7f }, red, false);
        // 창 유리: 움직이는 상자 (update 가 위 창틀로 말아 올린다). texScale = 표시
        Box g{ { 0, 133.1f, -50.9f }, { 80, 23.8f, 0.3f }, Material{ { 0.55f, 0.75f, 0.95f }, 1.0f, 96.0f, 0.0f, 0, -1, HATCH_TAG }, true };
        g.glassy = true;
        g.moving = true;
        localBoxes.push_back(g);
        hatchOpen = false;
        hatchT = 0.0f;
    }

    // ---------------- 네 모서리 반응로 기둥 + 나선 + 캣워크 고리 y 60 ----------------
    const float PC = 55.0f;
    for (int i = 0; i < 4; ++i) {
        float x = (i & 1) ? PC : -PC, z = (i & 2) ? PC : -PC;
        gantry(x, z, 0, TOP, 12, truss, novaBlue);
        // 경고 테: 판 대신 철골 네 면을 두르는 가는 빨강 빛 띠 둘 + 모서리 경광등 + 띠 사이 어두운 강판 받침 (안이 비어 철골이 보인다)
        for (float y = 20; y < TOP - 10; y += 40) {
            for (int f = 0; f < 4; ++f) {
                glm::vec3 o = f < 2 ? glm::vec3(f ? 6.4f : -6.4f, 0, 0) : glm::vec3(0, 0, f == 3 ? 6.4f : -6.4f);
                glm::vec3 sz = f < 2 ? glm::vec3(0.3f, 0.25f, 12.4f) : glm::vec3(12.4f, 0.25f, 0.3f);
                bo::box(glm::vec3(x, y + 0.6f, z) + o, sz, red, false);
                bo::box(glm::vec3(x, y - 0.6f, z) + o, sz, red, false);
                bo::box(glm::vec3(x, y, z) + o * 1.01f, f < 2 ? glm::vec3(0.2f, 0.9f, 12.6f) : glm::vec3(12.6f, 0.9f, 0.2f), dark, false);
            }
            for (int k = 0; k < 4; ++k) bo::box({ x + ((k & 1) ? 6.5f : -6.5f), y, z + ((k & 2) ? 6.5f : -6.5f) }, { 0.7f, 1.6f, 0.7f }, red, false);
        }
        bo::slab(x, z, 60, 22, 22, grate, 0.8f);                                                    // 기둥 갑판
        walkClimb(x, z, 0, 60, grate);                                                           // 나선 끝 = (x, z − 14)
        bo::box({ x, 59.6f, z - 12 }, { 3.4f, 0.8f, 4 }, grate);                                     // 나선 끝 → 갑판
        if (z < 0) {                                                                                // 남쪽은 함교까지 (y 120)
            walkClimb(x, z, 60, 120, grate);
            bo::box({ x * (48.5f / 55.0f), 119.6f, z - 14 }, { 17, 0.8f, 3.4f }, grate);           // 나선 끝 → 함교 갑판 옆
        }
        bo::light({ x, 62, z }, redL, 20.0f);
    }
    for (int s = -1; s <= 1; s += 2) {                                                             // 갑판끼리 캣워크 (y 60)
        walkBridge({ -PC + 11, 60, s * PC }, { PC - 11, 60, s * PC }, 3.0f, grate, 1.1f, &truss);
        walkBridge({ s * PC, 60, -PC + 11 }, { s * PC, 60, PC - 11 }, 3.0f, grate, 1.1f, &truss);
    }
    for (int i = 0; i < 6; ++i) bo::box({ -40.0f + i * 16, 59.0f, PC }, { 1.0f, 0.4f, 0.4f }, red, false);

    // ---------------- 거대 함선 셋 (참고 사진처럼 높이를 달리해 겹겹이) ----------------
    {
        const Material hullM = bo::mat({ 0.40f, 0.42f, 0.46f }, TEX_PANEL, 6.0f, 0.35f, 32.0f);
        const Material hullB = bo::mat({ 0.30f, 0.32f, 0.36f }, TEX_PANEL, 6.0f, 0.35f, 32.0f);
        // N-01: 가운데 낮게 (몸통 y 30~42), 갠트리 탑 넷 (±26, ±28) 이 노랑 팔로 붙든다. 그 아래 y 0~30 이 전투 구역
        // 모델: N-01 = 날씬한 capital_b 를 100m 로 (폭 ±21.6, 갠트리 안쪽 기둥 22.6 바로 안), N-02·N-03 = 날개 넓은 capital_a 를 0.8·0.72배
        if (capB) put(capB, { 0, 24, -2 }, QT, 100.0f / msize(capB).x, true, 1);
        else bigShip({ 0, 36, -2 }, 110, 32, 1, "N-01", hullM, dark, novaBlue, pill);
        for (int i = 0; i < 4; ++i) {
            float x = (i & 1) ? 26.0f : -26.0f, z = (i & 2) ? 28.0f : -28.0f;
            gantry(x, z, 0, 50, 8, truss, novaBlue);
            bo::box({ x * 0.79f, 36, z }, { 9, 2, 2 }, yellow);
            bo::box({ x, 50.5f, z }, { 9, 1, 9 }, grate);
            bo::box({ x, 51.2f, z }, { 0.8f, 0.4f, 0.8f }, red, false);
        }
        bo::light({ 0, 26, 0 }, glm::vec3(0.9f, 1.3f, 2.0f), 34.0f);                             // 함선 밑 (전투 구역)
        bo::light({ 0, 52, 10 }, coolL, 30.0f);
        bo::light({ 0, 36, -56 }, glm::vec3(0.8f, 1.6f, 2.6f), 24.0f);
        // N-02: 서쪽 중간 (몸통 y 70~82), 캣워크 고리 위. 천장에서 내린 집게 기둥 둘이 붙든다. 뱃머리 남쪽
        const float S2 = 0.8f, S3 = 0.72f, B2 = 64.0f, B3 = 104.0f;   // 배율, 바닥 높이
        if (capA) put(capA, { -48, B2, 2 }, -QT, S2, true, 1);
        else bigShip({ -48, 76, 2 }, 72, 24, -1, "N-02", hullB, dark, novaBlue, pill);
        // N-03: 동쪽 높이 (몸통 y 106~118), 남북 다리(y 100) 위. 뱃머리 북쪽
        if (capA) put(capA, { 50, B3, -4 }, QT, S3, true, 1);
        else bigShip({ 50, 112, -4 }, 64, 22, 1, "N-03", hullM, dark, warm, pill);
        // 집게: 모델이면 선체 등(높이 55%) 에 얹는다. 함교탑은 고물(뱃머리 반대) 쪽이라 집게는 몸통 가운데·앞쪽
        float t2 = capA ? B2 + msize(capA).y * S2 * 0.55f : 82.0f, t3 = capA ? B3 + msize(capA).y * S3 * 0.55f : 118.0f;
        for (glm::vec3 k : { glm::vec3(-48, t2, -14), glm::vec3(-48, t2, 18), glm::vec3(50, t3, -16), glm::vec3(50, t3, 10) }) {
            float ch = clampM ? msize(clampM).y : 3.0f;
            mastCol(k.x, k.z, k.y + ch, TOP - 2, 2.4f, truss);                                   // 집게 기둥
            if (clampM) put(clampM, k, 0.0f);
            else bo::box({ k.x, k.y + 1.5f, k.z }, { 8, 3, 4 }, yellow);                             // 집게
            bo::box({ k.x, k.y + ch + 3, k.z }, { 3, 1, 3 }, red, false);
        }
        // 엔진 불빛 (고물 뒤 파랑) + 등 위 빨강 경광등
        const glm::vec3 engL(0.6f, 1.4f, 3.0f);
        if (capA) {
            bo::light({ -48, B2 + 12, 2 + 44 * S2 + 6 }, engL, 26.0f);
            bo::light({ 50, B3 + 11, -4 - 44 * S3 - 6 }, engL, 24.0f);
            for (glm::vec3 b : { glm::vec3(-48, B2 + msize(capA).y * S2, 2), glm::vec3(50, B3 + msize(capA).y * S3, -4) })
                bo::box(b + glm::vec3(0, 0.4f, 0), { 0.8f, 0.8f, 0.8f }, red, false);
        }
        bo::light({ -48, 92, 2 }, coolL, 30.0f);
        bo::light({ 50, 126, -4 }, coolL, 30.0f);
        bo::light({ -48, 64, -30 }, glm::vec3(0.8f, 1.6f, 2.6f), 22.0f);
    }
    // 벽 위쪽: 층층이 불 켜진 관측창 줄 (네 벽, 높이 64~170). 포털 자리(벽 가운데)는 bo::box 가 건너뛴다
    const Material winL = bo::glow({ 0.75f, 0.85f, 1.0f }, 1.3f);
    for (float y = 64; y <= 170; y += 14)
        for (float t = -84; t <= 84; t += 7) {
            if (U(0, 1) < 0.6f) continue;
            const Material& m = U(0, 1) < 0.8f ? winL : warm;
            if (y > 84) bo::box({ t, y, H - 0.3f }, { 4.0f, 1.2f, 0.2f }, m, false);              // 북 (입구 위)
            if (y > 154) bo::box({ t, y, -H + 0.3f }, { 4.0f, 1.2f, 0.2f }, m, false);            // 남 (함교 위)
            bo::box({ H - 0.3f, y, t }, { 0.2f, 1.2f, 4.0f }, m, false);                          // 동
            bo::box({ -H + 0.3f, y, t }, { 0.2f, 1.2f, 4.0f }, m, false);                         // 서
        }
    // 천장 등 격자 (사진처럼 줄지은 등) + 북쪽 높이 매달린 함선 둘
    for (float x = -78; x <= 78; x += 12)
        for (float z = -72; z <= 72; z += 16) {
            if (fabsf(x) < 12 && fabsf(z) < 12) continue;
            bo::box({ x, TOP - 0.4f, z }, { 3, 0.3f, 1.2f }, pill, false);
            // 빛줄기 (참고 스틸의 천장 빛 기둥): 등 하나 건너 하나, X자로 엇갈린 반투명 판 둘. room_01.frag 무늬 12 가
            //   위는 좁고 밝게, 아래로 넓고 옅게 그린다. 깊이를 안 쓰는 반투명 패스라 충돌·그림자 없음
            if ((int)((x + 78) / 12) % 2 == 0 && (int)((z + 72) / 16) % 2 == 0) {
                const float BL = 150.0f, BW = 20.0f;
                const Material beam{ { 0.62f, 0.80f, 1.0f }, 0.0f, 1.0f, 0.0f, 12 };
                for (int k = 0; k < 2; ++k) {
                    Box b{ { x, TOP - 1.0f - BL * 0.5f, z }, k ? glm::vec3(0.02f, BL, BW) : glm::vec3(BW, BL, 0.02f), beam, false };
                    b.glassy = true;
                    localBoxes.push_back(b);
                }
            }
        }
    for (int s = -1; s <= 1; s += 2) {
        glm::vec3 c{ s * 44.0f, 128, 58 };
        if (dockM) {
            put(dockM, { c.x, c.y - 4.5f, c.z }, -QT, 1.5f, true, 2);
            bo::column(c.x, c.z, c.y - 4.5f + msize(dockM).y * 1.5f, TOP - 2, 0.4f, truss);
            continue;
        }
        bo::box(c, { 10, 5, 24 }, panel);
        bo::box(c + glm::vec3(0, -1, 13), { 6, 3, 2 }, dark);
        bo::box(c + glm::vec3(0, 0, -12.2f), { 6, 3, 0.4f }, novaBlue, false);
        bo::column(c.x, c.z, c.y + 2.5f, TOP - 2, 0.4f, truss);
    }

    // ---------------- 공중: 남북 다리 y 100, 천장 크레인 레일 y 160 ----------------
    for (int s = -1; s <= 1; s += 2) {
        walkBridge({ s * 30.0f, 100, -50 }, { s * 30.0f, 100, H - 1 }, 3.0f, grate, 1.1f, &truss);
        for (float z = -40; z < 85; z += 25) bo::box({ s * 30.0f, 99.2f, z }, { 1.0f, 0.3f, 1.0f }, red, false);
    }
    for (int s = -1; s <= 1; s += 2) bo::box({ 0, 162, s * 20.0f }, { 2 * H - 2, 1.6f, 1.6f }, yellow);
    // 크레인 둘: 레일 사이 보 + 매달린 화물
    for (float x : { -34.0f, 10.0f }) {   // N-03 등과 안 겹치게
        bo::box({ x, 160.4f, 0 }, { 3, 2, 44 }, yellow);
        float hb = 159.4f - (hoistM ? msize(hoistM).y : 0.0f);
        put(hoistM, { x, hb, 6 }, QT);
        bo::column(x, 6, 128, hb, 0.3f, truss);
        bo::box({ x, 125.6f, 6 }, { 6.1f, 5, 2.5f }, cargo);
    }
    // 천장 트러스 + 알약 빛 줄 (천장 포털 자리 피해서)
    for (int k = -2; k <= 1; ++k) {
        float p = k * 36.0f + 18.0f;
        bo::box({ p, TOP - 2, 0 }, { 1.6f, 1.6f, 2 * H - 2 }, truss);
        for (float z = -72; z <= 72; z += 24) bo::box({ p + 1.4f, TOP - 2.6f, z }, { 1.0f, 0.3f, 6 }, pill, false);
    }
    bo::light({ -40, 150, 30 }, coolL, 40.0f);
    bo::light({ 40, 150, 30 }, coolL, 40.0f);
    bo::light({ 0, 150, -10 }, coolL, 40.0f);
    bo::light({ 0, 30, 0 }, coolL, 44.0f);
    bo::light({ -40, 40, 50 }, coolL, 36.0f);
    bo::light({ 40, 40, 50 }, coolL, 36.0f);
}

// 저중력: 우주 함선 안이라 중력을 40% 로. game.cpp 가 공중에서 매 프레임 18 m/s² 를 빼므로 그중 60% 를 되돌려 주고,
// 떨어지는 속도도 14 m/s 로 묶는다 (기본 30). 플레이어 물리는 playerDt 로 돌아서 방 update 의 worldDt 를 거꾸로 환산한다
static const float GRAVITY_KEEP = 0.4f, LOW_G_FALL = 14.0f;
static glm::vec3 toLocal(glm::vec3 w) { return ROOM_C + glm::transpose(worldOrient) * (w - ROOM_C); }
static glm::vec3 toWorld(glm::vec3 l) { return ROOM_C + worldOrient * (l - ROOM_C); }

static void updateHatch(float worldDt, float pdt) {
    // 레버 가까이서 F
    glm::vec3 pl = toLocal(player.pos + glm::vec3(0, 0.9f, 0));
    bool near = !player.dead && glm::length(pl - glm::vec3(0, 121, -55.5f)) < 4.0f;
    if (near && !nearLever) { bannerText = hatchOpen ? "F : CLOSE HATCH" : "F : EMERGENCY HATCH"; bannerT = 1.5f; }
    nearLever = near;
    bool fDown = gWindow && glfwGetKey(gWindow, GLFW_KEY_F) == GLFW_PRESS;
    if (near && fDown && !fWasDown) {
        hatchOpen = !hatchOpen;
        bannerText = hatchOpen ? "HULL BREACH" : "HATCH SEALED";
        bannerT = 1.5f;
    }
    fWasDown = fDown;
    hatchT = glm::clamp(hatchT + (hatchOpen ? 1.0f : -1.0f) * worldDt / 1.2f, 0.0f, 1.0f);

    // 유리: 아래부터 창 위틀(y 145)로 말려 올라간다
    float hgt = 23.8f * (1.0f - hatchT) + 0.02f;
    glm::vec3 lc(0, 145.0f - hgt * 0.5f, -50.9f), ls(80, hgt, 0.3f);
    for (Box& b : boxes)
        if (b.moving && b.mat.texScale == HATCH_TAG) {
            b.center = toWorld(lc);
            b.size = glm::abs(worldOrient * ls);
        }
    if (hatchT < 0.3f) return;

    // 빨아들임: 함교 안(창 앞 z −50 까지)은 세게, 창 밖 20m 까지는 점점 약하게. 창 가운데로 모이며 밖으로 던진다
    const float pull = 70.0f * hatchT;
    auto force = [&](glm::vec3 l) -> float {
        if (fabsf(l.x) > 44.0f || l.y < 117.0f || l.y > 153.0f || l.z < -90.0f || l.z > -30.0f) return 0.0f;
        return l.z < -50.5f ? 0.55f + 0.45f * glm::smoothstep(-90.0f, -52.0f, l.z) : glm::smoothstep(-30.0f, -50.0f, l.z);
    };
    auto dirAt = [&](glm::vec3 l) { return worldOrient * glm::normalize(glm::vec3(-l.x * 0.03f, (133.0f - l.y) * 0.06f, 1.0f)); };
    if (!player.dead) {
        float k = force(pl);
        if (k > 0.0f) {
            player.vel += dirAt(pl) * pull * k * pdt;
            if (player.onGround) { player.onGround = false; player.vel.y = std::max(player.vel.y, 4.0f); }   // 발이 떠서 끌려간다
            float sp = glm::length(player.vel);
            if (sp > 45.0f) player.vel *= 45.0f / sp;
        }
    }
    for (Enemy& e : enemies) {
        if (!e.alive) continue;
        glm::vec3 l = toLocal(e.pos);
        float k = force(l);
        if (k > 0.0f) e.pos += dirAt(l) * 16.0f * k * worldDt;
    }
    // 바람 줄기: 함교 안 아무 데서나 창 쪽으로 날아가는 옅은 불티
    static std::mt19937 rr(99u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    for (int i = 0; i < (int)(10 * hatchT); ++i) {
        glm::vec3 l(u(rr) * 76 - 38, 121 + u(rr) * 22, -88 + u(rr) * 36);
        sparks.push_back(Spark{ toWorld(l), dirAt(l) * (30.0f + 20.0f * u(rr)), glm::vec3(0.7f, 0.85f, 1.0f), 0.5f + 0.4f * u(rr) });
    }
}

static void update(float worldDt) {
    float pdt = timeScale < 0.001f ? 0.0f : worldDt / timeScale * (0.45f + 0.55f * timeScale);   // game.cpp update() 의 playerDt
    updateHatch(worldDt, pdt);
    if (player.dead || player.onGround || timeScale < 0.001f) return;
    player.vel.y += 18.0f * (1.0f - GRAVITY_KEEP) * pdt;
    player.vel.y = std::max(player.vel.y, -LOW_G_FALL);
}

REGISTER_ROOM(RoomDef{ 1, "STAR HANGAR", "rooms/room_01.frag", build, update, nullptr, STYLE_REAL, nullptr, "rooms/room_01_post.glsl" });
