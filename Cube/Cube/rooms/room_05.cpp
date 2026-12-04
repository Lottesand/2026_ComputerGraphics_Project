// 5번 칸: 서든어택 '웨어하우스' (블록아웃 3, 12/03). 원작처럼 창고 한 동이 곧 방이다 (180m 큐브 규격을 따르지 않는다).
// 배치는 원작 탑뷰(assets/rooms/05/raw/refs/gamemeca_bluemap.jpg, 560 x 334)를 그대로 옮겼다: 1px = 0.2154m, 탑뷰 홀 가운데 (267, 162) = 방 (0, 0).
//   비율도 원작대로: 컨테이너는 실제의 약 2배 (긴 것 13.4m, 짧은 것 9.5m, 폭·높이 5.6m), 벽은 컨테이너 세 개 높이 (17m).
//   홀 x -42~42, z -20.5~20.5. 서쪽 벽은 '<' 로 꺾여 (꼭짓점 x -47.4) 그 너머가 레드 베이스, 동쪽 곧은 벽 너머가 블루 베이스 (문 둘씩).
//   개구(환풍구 통로): 북쪽은 홀 서쪽 가운데에서 블루 베이스까지, 남쪽은 레드 베이스에서 홀 동쪽 가운데까지 (원작처럼 엇갈림).
//   컨테이너 17개: 5번 벽 앞 가로, 서쪽 '>' 두 개, 가운데 비스듬한 것들, 3번 무더기는 두 개 위에 하나가 엇갈려 얹힘, 본통은 기울어 옆 컨테이너에 걸침.
//   목조 트러스 10.5m 간격 + 트러스 아래 매달린 백열등, 지붕 마루 채광창 띠.
// 재질·빛은 rooms/room_05.frag (원작 톤: 어둑한 목조 창고 + 백열등 빛 웅덩이).
// 엔진 상자는 축 정렬만 되어서, 비스듬한 컨테이너·벽·트러스 사선은 돌린 큐브 모델로 그리고 충돌은 길이를 잘라 보이지 않는 상자 여러 개로 잡는다.
// 포털 6개는 모두 창고 안 허공 (PORTALS).
#include "blockout.h"

namespace r05 {

const float HX = 42.0f, HZ = 20.5f, APEX = 47.4f, BASE = 57.0f;   // 홀 반폭, 서쪽 꺾인 벽 꼭짓점, 베이스 바깥벽
const float WALL = 17.0f, SKY = 21.0f, SKY_W = 5.0f, CHORD = 13.0f;
const float CW = 5.6f, CH = 5.6f, LONG = 13.4f, SHORT = 9.5f;      // 컨테이너
const float VW = 4.5f, VH = 3.0f;                                    // 개구 폭·높이

// 무늬 번호는 room_05.frag: 8 콘크리트 · 9 벽돌 · 10 루버 · 11 골판 컨테이너 · 12 목재 · 13 나무 상자 · 14 채광창
const Material FLOOR{ { 0.40f, 0.39f, 0.37f }, 0.08f, 12.0f, 0.0f, 8 };   // 원작 바닥은 컨테이너보다 확실히 어둡다
const Material BRICK{ { 0.60f, 0.46f, 0.33f }, 0.06f, 10.0f, 0.0f, 9 };
const Material BRICK_UP{ { 0.50f, 0.39f, 0.29f }, 0.06f, 10.0f, 0.0f, 9 };
const Material LOUVER{ { 0.44f, 0.46f, 0.47f }, 0.25f, 24.0f, 0.0f, 10 };
const Material WOOD{ { 0.26f, 0.18f, 0.12f }, 0.05f, 8.0f, 0.0f, 12 };
const Material PLANK{ { 0.22f, 0.155f, 0.105f }, 0.05f, 8.0f, 0.0f, 12 };
const Material CONT{ { 0.66f, 0.72f, 0.77f }, 0.3f, 24.0f, 0.0f, 11 };     // 원작: 푸른 회색
const Material CONT2{ { 0.58f, 0.64f, 0.70f }, 0.3f, 24.0f, 0.0f, 11 };
const Material CRATE{ { 0.64f, 0.46f, 0.28f }, 0.05f, 8.0f, 0.0f, 13 };
const Material GLASS{ { 0.6f, 0.68f, 0.75f }, 0.5f, 64.0f, 0.0f, 14 };
const Material DUCT = bo::metal({ 0.30f, 0.33f, 0.36f });
const Material RED{ { 0.62f, 0.19f, 0.16f }, 0.15f, 16.0f, 0.0f, 0 };
const Material BLUE{ { 0.18f, 0.30f, 0.54f }, 0.15f, 16.0f, 0.0f, 0 };
const Material DOOR{ { 0.85f, 0.74f, 0.26f }, 0.15f, 16.0f, 0.0f, 0 };
const Material LAMP = bo::glow({ 1.0f, 0.85f, 0.6f }, 3.0f);
const Material EXIT = bo::glow({ 0.24f, 0.86f, 0.35f }, 2.5f);

// 컨테이너: x, z, 돌림(도, 위에서 볼 때 +x 에서 +z(남) 쪽으로), 길이, 층(0 바닥, 1 한 단 위), 기울기(도, 로컬 +x 끝을 든다)
// open: 0 꽉 찬 상자, 1 양 끝이 열린 통로, 2 남쪽(로컬 +z) 옆면에 문 구멍 (들여다보기). 속 빈 것은 판 다섯 장, 충돌도 판마다
struct Cont { float x, z, yaw, len; int level; float tilt; int open = 0; };
const Cont CONTS[] = {
    { -13.8f, -15.5f, 0, LONG, 0, 0, 2 },    // 5번: 북벽 앞 가로, 남쪽 옆문
    { -27.4f, -10.8f, 35, LONG, 0, 0 },      // 서쪽 '>' 위
    { -27.4f, -4.4f, -35, LONG, 0, 0 },      // 서쪽 '>' 아래
    { -38.6f, 0.6f, 90, SHORT, 0, 0 },       // 6번: 꺾인 벽 꼭짓점 앞
    { -29.3f, 11.8f, 90, LONG, 0, 0, 1 },    // 7번: 통로
    { -16.6f, 17.4f, 0, LONG, 0, 0 },        // 9번: 남벽 앞 가로
    { -15.5f, -2.6f, -53, LONG, 0, 0, 1 },   // 가운데 서쪽 비스듬: 통로
    { 3.7f, -12.3f, 52, LONG, 0, 0 },        // 3번 무더기 (두 개 나란히 + 위에 하나 엇갈려)
    { 12.6f, -3.2f, 55, LONG, 0, 0 },
    { 8.6f, -7.6f, 35, LONG, 1, 0 },        // 위 칸: 아래 둘에 양 끝을 걸침
    { -0.2f, 8.5f, 35, LONG, 0, 25 },        // 본통: 동쪽 끝을 들어 옆 컨테이너에 걸침
    { 6.6f, 6.4f, 90, SHORT, 0, 0 },
    { 7.6f, 13.6f, 0, LONG, 0, 0, 1 },       // 4번: 통로
    { 23.9f, 3.4f, 50, LONG, 0, 0 },         // 동쪽 비스듬
    { 26.5f, -11.6f, 90, LONG, 0, 0, 1 },    // 1번: 통로
    { 35.8f, 1.7f, 90, SHORT, 0, 0 },        // 블루 문 앞
    { 27.8f, 17.4f, 180, LONG, 0, 0, 2 },    // 2번: 남벽 앞 가로, 옆문 (180 도라 문이 북쪽 홀로)
};
const glm::vec2 CRATES[] = { { -3.7f, -2.0f }, { 14.6f, -16.8f }, { 26.5f, 11.8f }, { 33.5f, 12.0f }, { -22.5f, 6.0f }, { -38.0f, -17.0f } };

// +x -x +y -y +z -z. 트러스(x = -31.5 + 10.5k) 사이, 컨테이너(5.6m) 위
const glm::vec3 PORTALS[6] = { { 37.5f, 10.0f, -8.0f }, { -40.5f, 10.5f, 0.0f }, { 5.25f, 18.5f, 0.0f },
                               { -14.0f, 1.5f, 9.0f }, { -5.25f, 10.5f, 16.0f }, { 5.25f, 10.5f, -16.0f } };

Model cube;     // 돌린 상자용 (엔진 큐브 메쉬, 단위 크기)
const char* DIR = "assets/rooms/05/";

// 사진 텍스처 (Poly Haven CC0, raw/textures/SOURCES.md): 같은 큐브 메쉬에 텍스처만 다른 모델. 모델 경로가 modelColor 에 묶어 준다.
// 무늬 8 바닥 · 9 벽돌 · 11 컨테이너 · 12 목재 를 이 모델로 그리면 무늬 번호에 8 을 더한다 (room_05.frag 가 사진을 섞는다)
Model photo[4];         // 0 바닥, 1 벽돌, 2 컨테이너, 3 목재
Model* photoFor(int pattern) {
    int i = pattern == 8 ? 0 : pattern == 9 ? 1 : pattern == 11 ? 2 : pattern == 12 ? 3 : -1;
    return i >= 0 && photo[i].ok ? &photo[i] : nullptr;
}
void loadPhotos() {
    const char* names[4] = { "tex_floor.jpg", "tex_brick.jpg", "tex_cont.jpg", "tex_wood.jpg" };
    for (int i = 0; i < 4; ++i) {
        Model& m = photo[i];
        m.mesh = cubeMesh;
        m.bmin = glm::vec3(-0.5f);
        m.bmax = glm::vec3(0.5f);
        m.pinned = true;
        if (!m.tex[0]) m.tex[0] = loadTexture2D(std::string(DIR) + names[i], false);   // 한 번만 읽고 계속 둔다
        m.ok = m.tex[0] != 0;
    }
}
Material photoMat(Material m) { m.pattern += 8; return m; }

// Meshy 모델 하나: 바닥 가운데를 p 에, 위에서 yaw 도 돌림. 모델이 없으면 false (상자로 대신 그린다)
bool put(Model* m, glm::vec3 p, float yaw, bool collide = true, glm::vec3 tint = glm::vec3(1.0f)) {
    if (!m) return false;
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    c.y = m->bmin.y;
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(-yaw), glm::vec3(0, 1, 0)) *
                glm::translate(glm::mat4(1.0f), -c), modelMaterial(tint), collide);
    return true;
}

// 돌린 상자: 가운데 c, 크기 s (긴 축 = 로컬 x), 위에서 yaw, 로컬 z 축 둘레 tilt
glm::mat4 orient(glm::vec3 c, float yaw, float tilt) {
    float y = glm::radians(yaw), t = glm::radians(tilt);
    glm::mat4 R(1.0f);
    R[0] = glm::vec4(cosf(y), 0, sinf(y), 0);      // 로컬 x → 위에서 yaw 만큼
    R[2] = glm::vec4(-sinf(y), 0, cosf(y), 0);
    glm::mat4 T(1.0f);
    T[0] = glm::vec4(cosf(t), sinf(t), 0, 0);
    T[1] = glm::vec4(-sinf(t), cosf(t), 0, 0);
    return glm::translate(glm::mat4(1.0f), c) * R * T;
}

// 돌린 상자 하나: 그림은 모델, 충돌은 긴 축을 n 조각으로 잘라 조각마다 감싸는 축 정렬 상자
void obox(glm::vec3 c, glm::vec3 s, float yaw, float tilt, const Material& m, bool solid = true, int n = 0) {
    glm::mat4 M = orient(c, yaw, tilt);
    if (Model* pm = photoFor(m.pattern)) addModel(pm, M * glm::scale(glm::mat4(1.0f), s), photoMat(m), false);
    else addModel(&cube, M * glm::scale(glm::mat4(1.0f), s), m, false);
    if (!solid) return;
    if (n <= 0) n = std::max(1, (int)ceilf(s.x / 1.5f));
    for (int i = 0; i < n; ++i) {
        float x0 = -s.x * 0.5f + s.x * i / n, x1 = x0 + s.x / n;
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (int k = 0; k < 8; ++k) {
            glm::vec3 p((k & 1) ? x1 : x0, (k & 2) ? s.y * 0.5f : -s.y * 0.5f, (k & 4) ? s.z * 0.5f : -s.z * 0.5f);
            p = glm::vec3(M * glm::vec4(p, 1.0f));
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
        }
        lo.y = std::max(lo.y, 0.0f);
        if (tilt != 0.0f) lo.y = std::max(lo.y, hi.y - s.y);    // 기운 상자: 윗면 아래 상자 높이만큼 (계단처럼 밟고 오른다)
        Box b{ (lo + hi) * 0.5f, hi - lo, M_DARK, true };
        b.hidden = true;
        localBoxes.push_back(b);
    }
}

// 속 빈 컨테이너: 바닥·지붕·옆면 둘 (+ open 2 는 끝면 둘, 남쪽 옆면에 3 x 3.2m 문 구멍). 판마다 돌린 상자, 충돌 조각 0.5m
// shortcut: open 2 의 끝면은 돌리면 충돌 상자가 안쪽을 막는다, open 2 는 축 정렬(0·90도) 컨테이너에만 쓴다
void hollow(const Cont& c, const Material& m) {
    const float T = 0.15f, H = CH - 2 * T, DW = 3.0f, DH = 3.2f;
    float a = glm::radians(c.yaw);
    glm::vec3 base(c.x, CH * c.level, c.z), ux(cosf(a), 0, sinf(a)), uz(-sinf(a), 0, cosf(a));
    auto panel = [&](float lx, float ly, float lz, glm::vec3 s, const Material& mm) {
        obox(base + ux * lx + glm::vec3(0, ly, 0) + uz * lz, s, c.yaw, 0.0f, mm, true, std::max(1, (int)ceilf(s.x / 0.5f)));
    };
    float L = c.len, zs = CW * 0.5f - T * 0.5f;
    panel(0, T * 0.5f, 0, { L, T, CW }, WOOD);
    panel(0, CH - T * 0.5f, 0, { L, T, CW }, m);
    panel(0, CH * 0.5f, -zs, { L, H, T }, m);
    if (c.open == 2) {
        float side = (L - DW) * 0.5f;
        for (float s : { -1.0f, 1.0f }) panel(s * (DW + side) * 0.5f, CH * 0.5f, zs, { side, H, T }, m);
        panel(0, T + DH + (H - DH) * 0.5f, zs, { DW, H - DH, T }, m);
        for (float s : { -1.0f, 1.0f }) panel(s * (L * 0.5f - T * 0.5f), CH * 0.5f, 0, { T, H, CW - 2 * T }, m);
    } else {
        panel(0, CH * 0.5f, zs, { L, H, T }, m);
    }
}

// 축 정렬 상자 (가운데 비움 검사 없이)
// 사진 텍스처 재질이면 모델로 그리고 충돌은 보이지 않는 상자
void abox(glm::vec3 lo, glm::vec3 hi, const Material& m, bool solid = true) {
    glm::vec3 c = (lo + hi) * 0.5f, s = hi - lo;
    Model* pm = photoFor(m.pattern);
    if (!pm) { addBox(c, s, m, solid); return; }
    addModel(pm, glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), s), photoMat(m), false);
    if (!solid) return;
    Box b{ c, s, M_DARK, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

// 벽 띠 세 겹 (벽돌 0~6, 루버 6~10, 위 벽돌 10~WALL). x0~x1, z0~z1 상자. 아래 띠는 y0 부터 (구멍 위)
void wallBands(float x0, float x1, float z0, float z1, float y0 = 0.0f) {
    if (y0 < 6.0f) abox({ x0, y0, z0 }, { x1, 6.0f, z1 }, BRICK);
    abox({ x0, 6.0f, z0 }, { x1, 10.0f, z1 }, LOUVER);
    abox({ x0, 10.0f, z0 }, { x1, WALL + 0.6f, z1 }, BRICK_UP);
}

// 돌린 벽 a → b (두께 1.2): 문 하나 (길이 비율 d0~d1, 높이 4) 를 뚫는다
void slantWall(glm::vec2 a, glm::vec2 b, float d0, float d1, const Material& team) {
    glm::vec2 d = b - a;
    float L = glm::length(d), yaw = glm::degrees(atan2f(d.y, d.x));
    auto seg = [&](float t0, float t1, float y0, float y1, const Material& m) {
        glm::vec2 c = a + d * ((t0 + t1) * 0.5f);
        obox({ c.x, (y0 + y1) * 0.5f, c.y }, { L * (t1 - t0), y1 - y0, 1.2f }, yaw, 0.0f, m);
    };
    seg(0.0f, d0, 0.0f, 6.0f, BRICK);
    seg(d1, 1.0f, 0.0f, 6.0f, BRICK);
    seg(d0, d1, 4.0f, 6.0f, BRICK);
    seg(0.0f, 1.0f, 6.0f, 10.0f, LOUVER);
    seg(0.0f, 1.0f, 10.0f, WALL + 0.6f, BRICK_UP);
    glm::vec2 c = a + d * ((d0 + d1) * 0.5f);
    obox({ c.x, 4.2f, c.y }, { L * (d1 - d0) + 0.4f, 0.4f, 1.4f }, yaw, 0.0f, DOOR, false);
    obox({ c.x, 4.8f, c.y }, { 1.4f, 0.6f, 1.5f }, yaw, 0.0f, EXIT, false);
    obox({ c.x, 7.5f, c.y }, { L, 1.0f, 1.3f }, yaw, 0.0f, team, false);
}

void build() {
    cube.mesh = cubeMesh;
    cube.bmin = glm::vec3(-0.5f);
    cube.bmax = glm::vec3(0.5f);
    cube.ok = cube.pinned = true;
    loadPhotos();
    preloadModels(DIR, { "lamp", "crate", "drums", "pallets", "spool", "panel", "forklift" });
    Model *lamp = loadModel(DIR, "lamp"), *crate = loadModel(DIR, "crate"), *drums = loadModel(DIR, "drums"), *pallets = loadModel(DIR, "pallets"),
          *spool = loadModel(DIR, "spool"), *panel = loadModel(DIR, "panel"), *forklift = loadModel(DIR, "forklift");

    const float ZO = HZ + 1.5f + VW + 0.8f;            // 개구 바깥벽 바깥면
    roomOpen = true;                                   // 바깥 껍데기 없음: 창고 벽·지붕이 방을 닫는다
    roomHalfLocal = glm::vec3(BASE + 3.0f, ROOM_HALF, ZO + 3.0f);
    roomExtent = ROOM_HALF;

    // 바닥 (방 바닥 외벽: 테스트가 구조물을 다 지워도 딛는다)
    Box fl{ glm::vec3(0.0f, -0.5f, 0.0f), glm::vec3(2.0f * BASE + 2.0f, 1.0f, 2.0f * ZO), FLOOR, true };
    fl.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    if (Model* pm = photoFor(FLOOR.pattern)) {
        fl.hidden = true;
        addModel(pm, glm::translate(glm::mat4(1.0f), fl.center) * glm::scale(glm::mat4(1.0f), fl.size), photoMat(FLOOR), false);
    }
    localBoxes.push_back(fl);

    // ===== 긴 벽 (북·남) + 그 바깥 개구 =====
    // 북쪽 개구: x -16.6 (홀로 나는 구멍) ~ 53 (블루 베이스로 꺾여 들어감). 남쪽 개구: x -44 (레드 베이스) ~ 20 (홀로 나는 구멍)
    struct Vent { float s, x0, x1, hall, base; };
    const Vent vents[2] = { { -1.0f, -18.0f, 53.0f, -16.6f, 51.0f }, { 1.0f, -53.0f, 21.5f, 19.4f, -51.0f } };
    for (const Vent& v : vents) {
        float zi = v.s * HZ, zw = v.s * (HZ + 1.5f), zv = v.s * (HZ + 1.5f + VW), zo = v.s * ZO;
        auto Z = [](float a, float b) { return glm::vec2(std::min(a, b), std::max(a, b)); };
        glm::vec2 w = Z(zi, zw), c = Z(zw, zv), o = Z(zv, zo);
        // 긴 벽: 개구로 나는 구멍 둘 (홀 쪽, 베이스 쪽. 폭 4, 높이 VH)
        float h0 = std::min(v.hall, v.base), h1 = std::max(v.hall, v.base);
        wallBands(-BASE - 1.0f, h0 - 2.0f, w.x, w.y);
        wallBands(h0 + 2.0f, h1 - 2.0f, w.x, w.y);
        wallBands(h1 + 2.0f, BASE + 1.0f, w.x, w.y);
        for (float h : { h0, h1 }) wallBands(h - 2.0f, h + 2.0f, w.x, w.y, VH);
        // 개구 통로: 천장(VH 부터 벽 높이까지 막힘 = 두꺼운 벽 속), 바깥벽, 막힌 끝. 통로 밖 같은 띠는 막힘
        abox({ v.x0, VH, c.x }, { v.x1, WALL + 0.6f, c.y }, BRICK_UP);
        abox({ -BASE - 1.0f, 0.0f, c.x }, { v.x0, WALL + 0.6f, c.y }, BRICK_UP);
        abox({ v.x1, 0.0f, c.x }, { BASE + 1.0f, WALL + 0.6f, c.y }, BRICK_UP);
        abox({ -BASE - 1.0f, 0.0f, o.x }, { BASE + 1.0f, WALL + 0.6f, o.y }, BRICK_UP);
        for (float x = v.x0 + 6.0f; x < v.x1 - 3.0f; x += 12.0f)
            abox({ x - 0.5f, VH - 0.15f, (c.x + c.y) * 0.5f - 0.5f }, { x + 0.5f, VH - 0.05f, (c.x + c.y) * 0.5f + 0.5f }, LAMP, false);
        bo::light({ (v.x0 + v.x1) * 0.5f, 2.2f, (c.x + c.y) * 0.5f }, glm::vec3(0.6f, 0.75f, 1.0f) * 0.9f, 30.0f);
        abox({ v.x0, 0.0f, c.x }, { v.x1, 0.12f, c.y }, DUCT, false);    // 통로 바닥 철판
    }

    // ===== 서쪽 '<' 꺾인 벽 (문 둘: 격자문 북, 2문 남) + 레드 베이스 =====
    slantWall({ -HX, -HZ }, { -APEX, 0.0f }, 0.45f, 0.66f, RED);
    slantWall({ -APEX, 0.0f }, { -HX, HZ }, 0.34f, 0.55f, RED);
    // ===== 동쪽 곧은 벽 (문 둘: 1문 북, 본문 남) + 블루 베이스 =====
    for (auto [z0, z1, y0] : { std::tuple{ -HZ, -9.0f, 0.0f }, std::tuple{ -9.0f, -5.0f, 4.0f }, std::tuple{ -5.0f, 4.0f, 0.0f },
                               std::tuple{ 4.0f, 8.0f, 4.0f }, std::tuple{ 8.0f, HZ, 0.0f } })
        wallBands(HX, HX + 1.2f, z0, z1, y0);
    for (float z : { -7.0f, 6.0f }) {
        abox({ HX - 0.1f, 3.8f, z - 2.2f }, { HX + 1.3f, 4.2f, z + 2.2f }, DOOR, false);
        abox({ HX - 0.2f, 4.5f, z - 0.7f }, { HX + 1.4f, 5.1f, z + 0.7f }, EXIT, false);
    }
    abox({ HX - 0.15f, 7.0f, -HZ }, { HX + 1.35f, 8.0f, HZ }, BLUE, false);
    for (float s : { -1.0f, 1.0f }) {                  // 베이스 바깥벽, 팀 색 판, 리스폰 엄폐 상자, 빛
        abox({ s > 0 ? BASE : -BASE - 1.0f, 0.0f, -HZ - 1.5f }, { s > 0 ? BASE + 1.0f : -BASE, WALL + 0.6f, HZ + 1.5f }, BRICK);
        const Material& team = s < 0 ? RED : BLUE;
        abox({ s * (BASE - 0.15f) - 0.15f, 1.0f, -8.0f }, { s * (BASE - 0.15f) + 0.15f, 7.0f, 8.0f }, team, false);
        for (float z : { -13.0f, 13.0f }) obox({ s * 52.0f, 1.4f, z }, { 4.5f, 2.8f, 2.4f }, 0.0f, 0.0f, CONT2);
        bo::light({ s * 51.0f, 8.0f, 0.0f }, s < 0 ? glm::vec3(1.0f, 0.55f, 0.45f) * 1.5f : glm::vec3(0.55f, 0.7f, 1.0f) * 1.5f, 24.0f);
    }

    // ===== 지붕 판자 (베이스까지), 마루 채광창 띠 (홀 위만) =====
    abox({ -BASE - 1.0f, WALL, -ZO }, { BASE + 1.0f, WALL + 0.6f, -SKY_W }, PLANK);
    abox({ -BASE - 1.0f, WALL, SKY_W }, { BASE + 1.0f, WALL + 0.6f, ZO }, PLANK);
    abox({ -BASE - 1.0f, WALL, -SKY_W }, { -HX, WALL + 0.6f, SKY_W }, PLANK);
    abox({ HX, WALL, -SKY_W }, { BASE + 1.0f, WALL + 0.6f, SKY_W }, PLANK);
    for (float s : { -1.0f, 1.0f }) {
        abox({ -HX, WALL, s * SKY_W - 0.3f }, { HX, SKY, s * SKY_W + 0.3f }, PLANK);
        abox({ -HX, WALL + 0.6f, s * SKY_W - 0.15f }, { HX, SKY - 0.4f, s * SKY_W + 0.15f }, GLASS, false);
        abox({ s > 0 ? HX - 0.3f : -HX, WALL, -SKY_W }, { s > 0 ? HX : -HX + 0.3f, SKY, SKY_W }, PLANK);
    }
    abox({ -HX, SKY, -SKY_W - 0.3f }, { HX, SKY + 0.3f, SKY_W + 0.3f }, GLASS);
    for (float x = -HX + 3.5f; x < HX; x += 3.5f) abox({ x - 0.12f, SKY - 0.25f, -SKY_W }, { x + 0.12f, SKY, SKY_W }, WOOD, false);   // 유리 틀

    // ===== 목조 트러스 (10.5m 간격): 벽 기둥, 아래 현, 마루로 오르는 사선, 가운데 세로재 + 도리 =====
    for (float x = -31.5f; x <= 31.6f; x += 10.5f) {
        for (float s : { -1.0f, 1.0f }) {
            abox({ x - 0.4f, 0, s > 0 ? HZ - 0.8f : -HZ }, { x + 0.4f, WALL, s > 0 ? HZ : -HZ + 0.8f }, WOOD);
            float dz = HZ - SKY_W, dy = WALL - CHORD;
            obox({ x, CHORD + dy * 0.5f, s * (SKY_W + dz * 0.5f) }, { sqrtf(dz * dz + dy * dy), 0.45f, 0.45f },
                 s > 0 ? 90.0f : -90.0f, -glm::degrees(atanf(dy / dz)), WOOD, false);
            abox({ x - 0.2f, CHORD + 0.25f, s * 11.0f - 0.2f }, { x + 0.2f, CHORD + 0.25f + dy * (1.0f - (11.0f - SKY_W) / dz), s * 11.0f + 0.2f }, WOOD, false);
        }
        abox({ x - 0.25f, CHORD - 0.25f, -HZ }, { x + 0.25f, CHORD + 0.25f, HZ }, WOOD);
        abox({ x - 0.2f, CHORD + 0.25f, -0.2f }, { x + 0.2f, WALL, 0.2f }, WOOD, false);
    }
    for (float z : { -12.5f, 12.5f }) abox({ -HX, 14.8f, z - 0.2f }, { HX, 15.2f, z + 0.2f }, WOOD, false);

    // ===== 컨테이너 =====
    for (const Cont& c : CONTS) {
        const Material& m = c.level ? CONT2 : CONT;
        if (c.tilt != 0.0f) {
            float t = glm::radians(c.tilt);
            obox({ c.x, CH * 0.5f * cosf(t) + sinf(t) * c.len * 0.5f - 0.3f, c.z }, { c.len, CH, CW }, c.yaw, c.tilt, m, true, 12);
        } else if (!c.open) {
            obox({ c.x, CH * 0.5f + CH * c.level, c.z }, { c.len, CH, CW }, c.yaw, 0.0f, m);
        } else {
            hollow(c, m);
        }
    }
    // 나무 상자 무더기 (2.4m, 두셋): 컨테이너 위로 오르는 발판
    const float CRH = crate ? crate->bmax.y - crate->bmin.y : 2.4f;    // 상자 높이 (모델은 2.22m)
    for (glm::vec2 p : CRATES)
        for (glm::vec3 o : { glm::vec3(0, 0, 0), glm::vec3(2.5f, 0, 0.2f), glm::vec3(0.6f, CRH, 0.1f) })
            if (!put(crate, { p.x + o.x, o.y, p.y + o.z }, 0.0f, true, { 0.55f, 0.42f, 0.32f }))   // 원작 상자는 어두운 갈색
                abox({ p.x + o.x - 1.2f, o.y, p.y + o.z - 1.2f }, { p.x + o.x + 1.2f, o.y + 2.4f, p.y + o.z + 1.2f }, CRATE);

    // ===== Meshy 소품 (assets/rooms/05, raw/ASSETS.md) =====
    for (auto [x, z] : { std::pair{ 39.2f, -18.3f }, std::pair{ 39.2f, 18.3f }, std::pair{ -40.6f, -13.5f }, std::pair{ 54.5f, 17.5f } })
        put(drums, { x, 0, z }, x * 7.0f);
    for (auto [x, z] : { std::pair{ -54.5f, 17.5f }, std::pair{ -54.5f, -17.5f }, std::pair{ 40.8f, -14.0f }, std::pair{ 12.0f, 18.6f } })
        put(pallets, { x, 0, z }, z * 5.0f);
    for (auto [x, z, yaw] : { std::tuple{ -6.0f, -10.0f, 20.0f }, std::tuple{ 17.5f, 9.0f, 70.0f }, std::tuple{ -24.0f, -16.5f, -15.0f } })
        put(spool, { x, 0, z }, yaw);
    put(forklift, { 47.5f, 0, -17.5f }, 90.0f);     // 모델 긴 축 = x
    put(forklift, { -47.0f, 0, 16.5f }, -90.0f);
    for (float x : { -26.25f, -5.25f, 15.75f, 36.75f }) put(panel, { x, 1.2f, -HZ + 0.2f }, 0.0f, false);    // 벽 배전반: 북벽은 남쪽을 봄
    for (float x : { -36.75f, -26.25f, 5.25f, 36.75f }) put(panel, { x, 1.2f, HZ - 0.2f }, 180.0f, false);

    // ===== 매달린 등 (트러스 아래 두 줄) =====
    for (float x = -31.5f; x <= 31.6f; x += 10.5f)
        for (float z : { -8.5f, 8.5f }) {
            abox({ x - 0.04f, 11.1f, z - 0.04f }, { x + 0.04f, CHORD - 0.25f, z + 0.04f }, M_DARK, false);
            if (put(lamp, { x, 10.15f, z }, 0.0f, false)) abox({ x - 0.15f, 10.05f, z - 0.15f }, { x + 0.15f, 10.35f, z + 0.15f }, LAMP, false);   // 갓 속 전구
            else abox({ x - 0.55f, 10.7f, z - 0.55f }, { x + 0.55f, 11.2f, z + 0.55f }, LAMP, false);
            bo::light({ x, 10.3f, z }, glm::vec3(1.0f, 0.82f, 0.58f) * 1.5f, 22.0f);
        }
}

}  // namespace r05

REGISTER_ROOM(RoomDef{ 5, "WAREHOUSE", "rooms/room_05.frag", r05::build, nullptr, nullptr, STYLE_OW, r05::PORTALS, "rooms/room_05_post.glsl" });   // 후처리: AO·블룸·ACES·FXAA
