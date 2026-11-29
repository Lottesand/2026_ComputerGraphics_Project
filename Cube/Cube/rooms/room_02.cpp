// 2번 칸: 시계태엽. 어두운 시계탑 홀, 벽의 거대한 톱니, 샹들리에, 흔들리는 진자, 톱니 무늬 창으로 드는 따뜻한 빛
#include "../cube.h"

static const char* DIR = "assets/rooms/02/";
static const float H = ROOM_HALF, TOP = ROOM_HALF * 2.0f;

// 무늬 8 = 나무 마루 (room_02.frag). ks 0.96 / 0.97 은 frag 가 알아보는 표시: 창 유리·샹들리에 전구의 밝은 텍셀을 빛나게 한다
static const Material WOOD{ glm::vec3(0.46f, 0.28f, 0.15f), 0.45f, 40.0f, 0.0f, 8 };
static const Material IRON{ glm::vec3(0.16f, 0.14f, 0.12f), 0.6f, 48.0f, 0.0f, PAT_PLAIN, TEX_METAL, 4.0f };
static const Material BRASS{ glm::vec3(0.75f, 0.55f, 0.25f), 0.9f, 64.0f, 0.0f, PAT_PLAIN, TEX_METAL, 3.0f };
static const Material DUST{ glm::vec3(1.0f, 0.8f, 0.5f), 0.0f, 1.0f, 2.2f, 0 };

static Model *mGear, *mPendulum, *mChain, *mChandelier;
static float floorGearAng = 0.0f;

struct Spinner { glm::vec3 c; float yaw, size, speed; };          // 축(모델 z)을 yaw 로 돌린 톱니
struct Pendulum { glm::vec3 pivot; float len, period, phase; };
static std::vector<Spinner> wallGears, floorGears;
static std::vector<Pendulum> pendulums;
static std::vector<glm::vec3> dust;

static glm::mat4 rotY(float a) { return glm::rotate(glm::mat4(1.0f), a, glm::vec3(0, 1, 0)); }

static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, M_DARK, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

// 모델을 가장 긴 축 = size 로 놓는다 (bake 때 가장 긴 축을 1 로 맞췄다)
static void place(Model* m, glm::vec3 p, float size, float yaw, const Material& mat, bool collide = true) {
    addModel(m, glm::translate(glm::mat4(1.0f), p) * rotY(yaw) * glm::scale(glm::mat4(1.0f), glm::vec3(size)), mat, collide);
}

static void build() {
    addRoomShell(glm::vec3(0.30f, 0.22f, 0.15f), glm::vec3(0.40f, 0.27f, 0.16f));

    Model* tower = loadModel(DIR, "towerclock");
    Model* window = loadModel(DIR, "window");
    Model* stair = loadModel(DIR, "stair");
    Model* cluster = loadModel(DIR, "gear_cluster");
    Model* wallclock = loadModel(DIR, "wallclock");
    Model* armchair = loadModel(DIR, "armchair");
    Model* drum = loadModel(DIR, "drum");
    Model* grandfather = loadModel(DIR, "grandfather");
    Model* pillar = loadModel(DIR, "pillar");
    mGear = loadModel(DIR, "gear_big");
    mPendulum = loadModel(DIR, "pendulum");
    mChain = loadModel(DIR, "chain");
    mChandelier = loadModel(DIR, "chandelier");
    const Material model = modelMaterial();

    // 나무 마루: 바닥 가운데 포털 자리(16m)는 비운다
    const float e = 8.0f, w = H - e;
    addBox({ 0, 0.02f, (e + H) * 0.5f }, { 2 * H, 0.04f, w }, WOOD);
    addBox({ 0, 0.02f, -(e + H) * 0.5f }, { 2 * H, 0.04f, w }, WOOD);
    addBox({ (e + H) * 0.5f, 0.02f, 0 }, { w, 0.04f, 2 * e }, WOOD);
    addBox({ -(e + H) * 0.5f, 0.02f, 0 }, { w, 0.04f, 2 * e }, WOOD);

    // 천장: 엔진은 방의 천장 외벽을 그리지 않는다(하늘). 시계탑 홀은 어두워야 하니 판을 덮고, 가운데 포털 자리만 천창으로 남긴다
    addBox({ 0, TOP - 0.5f, (e + H) * 0.5f }, { 2 * H, 1, w }, IRON);
    addBox({ 0, TOP - 0.5f, -(e + H) * 0.5f }, { 2 * H, 1, w }, IRON);
    addBox({ (e + H) * 0.5f, TOP - 0.5f, 0 }, { w, 1, 2 * e }, IRON);
    addBox({ -(e + H) * 0.5f, TOP - 0.5f, 0 }, { w, 1, 2 * e }, IRON);

    // 창 벽(-Z): 톱니 무늬 아치 창을 벽 가득. 가운데 포털 자리(y = H) 는 비운다
    Material glass = model; glass.ks = 0.96f;
    for (int row = 0; row < 5; ++row)
        for (int col = -3; col <= 3; ++col) {
            float x = col * 22.0f, y = 20.0f + row * 34.0f;
            if (col == 0 && std::abs(y - H) < 25.0f) continue;
            place(window, { x, y, -H + 2.6f }, 31.0f, 0.0f, glass, false);
        }
    // 창 뒤 어두운 쇠 벽 (외벽의 밝은 타일이 창 사이로 보이지 않게). 가운데 포털 자리는 비운다
    addBox({ -(e + H) * 0.5f, H, -H + 0.2f }, { w, 2 * H, 0.4f }, IRON);
    addBox({ (e + H) * 0.5f, H, -H + 0.2f }, { w, 2 * H, 0.4f }, IRON);
    addBox({ 0, (H - e) * 0.5f, -H + 0.2f }, { 2 * e, H - e, 0.4f }, IRON);
    addBox({ 0, (3 * H + e) * 0.5f, -H + 0.2f }, { 2 * e, H - e, 0.4f }, IRON);
    for (int col = -3; col <= 3; ++col)       // 창 사이 쇠 기둥
        if (col != 0) addBox({ col * 22.0f + 11.0f * (col > 0 ? -1.0f : 1.0f), H, -H + 1.0f }, { 1.6f, 2 * H, 2.0f }, IRON);

    // 회랑 두 층 (±X, +Z 벽). 창 벽은 비워서 빛이 막히지 않게
    for (float y : { 36.0f, 104.0f }) {
        for (int s = -1; s <= 1; s += 2) {
            addBox({ s * (H - 5), y, 0 }, { 10, 1, 2 * H }, IRON);
            addBox({ s * (H - 5), y + 0.52f, 0 }, { 10, 0.04f, 2 * H }, WOOD);
            addBox({ s * (H - 10), y + 1.1f, 0 }, { 0.3f, 1.2f, 2 * H - 20 }, BRASS);
        }
        addBox({ 0, y, H - 5 }, { 2 * H - 20, 1, 10 }, IRON);
        addBox({ 0, y + 0.52f, H - 5 }, { 2 * H - 20, 0.04f, 10 }, WOOD);
        addBox({ 0, y + 1.1f, H - 10 }, { 2 * H - 20, 1.2f, 0.3f }, BRASS);
    }
    // 1층 회랑을 받치는 장식 기둥, 2층은 쇠 기둥
    for (int s = -1; s <= 1; s += 2)
        for (float z : { -60.0f, -30.0f, 30.0f, 60.0f }) {
            addModel(pillar, glm::translate(glm::mat4(1.0f), glm::vec3(s * (H - 9), 0, z)) * glm::scale(glm::mat4(1.0f), glm::vec3(14, 35.5f, 14)), model);
            addBox({ s * (H - 9), 70, z }, { 1.5f, 68, 1.5f }, IRON);
        }
    for (float x : { -60.0f, -30.0f, 30.0f, 60.0f }) {
        addModel(pillar, glm::translate(glm::mat4(1.0f), glm::vec3(x, 0, H - 9)) * glm::scale(glm::mat4(1.0f), glm::vec3(14, 35.5f, 14)), model);
        addBox({ x, 70, H - 9 }, { 1.5f, 68, 1.5f }, IRON);
    }

    // 나선 계단: 네 모서리에서 1층 회랑, 뒤쪽 두 모서리는 2층까지
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            glm::vec3 p(sx * 72.0f, 0, sz * 70.0f);
            place(stair, p + glm::vec3(0, 18, 0), 36.0f, 0.0f, model);
            if (sz > 0) {
                place(stair, p + glm::vec3(0, 54, 0), 34.0f, 1.0f, model);
                place(stair, p + glm::vec3(0, 87, 0), 34.0f, 2.0f, model);
            }
        }

    // 천장 들보 (줄 걸 곳). 천장 가운데 포털 자리는 피한다
    for (float z : { -60.0f, -30.0f, 30.0f, 60.0f }) addBox({ 0, TOP - 4, z }, { 2 * H, 3, 2 }, IRON);
    for (float x : { -60.0f, -30.0f, 30.0f, 60.0f }) addBox({ x, TOP - 7, 0 }, { 2, 3, 2 * H }, IRON);

    // 큰 시계: +Z 벽 위쪽 (포털 위)
    place(tower, { 0, 142, H - 6 }, 46.0f, glm::pi<float>(), model);

    // 벽의 거대한 톱니 (돌아간다): ±X 벽 두 개씩, +Z 벽 양옆
    wallGears = {
        { {  H - 4, 70, -40 }, -glm::half_pi<float>(), 40, 0.12f }, { {  H - 4, 70, 40 }, -glm::half_pi<float>(), 30, -0.16f },
        { { -H + 4, 70, -40 }, glm::half_pi<float>(), 30, 0.16f }, { { -H + 4, 70, 40 }, glm::half_pi<float>(), 40, -0.12f },
        { { -45, 70, H - 4 }, glm::pi<float>(), 36, 0.1f }, { { 45, 70, H - 4 }, glm::pi<float>(), 36, -0.1f },
        { { -42, 140, H - 4 }, glm::pi<float>(), 22, -0.2f }, { { 42, 140, H - 4 }, glm::pi<float>(), 22, 0.2f },
    };
    for (auto& g : wallGears) {
        glm::vec3 n(std::sin(g.yaw), 0, std::cos(g.yaw));          // 모델 z 축이 향하는 쪽 (방 안쪽)
        glm::vec3 s = glm::abs(n) * 5.0f + (glm::vec3(1.0f) - glm::abs(n)) * g.size;
        hiddenBox(g.c, s);
    }
    // 바닥에 눕힌 톱니 (천천히 도는 낮은 단)
    floorGears = { { { -24, 0, 8 }, 0, 18, 0.15f }, { { 22, 0, -12 }, 0, 14, -0.2f } };
    for (auto& g : floorGears) hiddenBox(g.c + glm::vec3(0, 1.2f, 0), { g.size, 2.4f, g.size });

    // 톱니 뭉치 패널, 벽시계
    for (int s = -1; s <= 1; s += 2) {
        place(cluster, { s * (H - 2), 54, -76 }, 18.0f, -s * glm::half_pi<float>(), model, false);
        place(cluster, { s * (H - 2), 125, 10 }, 24.0f, -s * glm::half_pi<float>(), model, false);
        for (float z : { -10.0f, 12.0f, 66.0f }) place(wallclock, { s * (H - 3), 20, z }, 8.0f, -s * glm::half_pi<float>(), model, false);
        for (float z : { -70.0f, -20.0f, 25.0f, 72.0f }) place(wallclock, { s * (H - 4), 128 + std::abs(z) * 0.2f, z }, 12.0f, -s * glm::half_pi<float>(), model, false);
    }
    for (float x : { -70.0f, -24.0f, 24.0f, 70.0f }) place(wallclock, { x, 18, H - 3 }, 9.0f, glm::pi<float>(), model, false);

    // 진자 (흔들린다): 천장 들보에 매단다
    pendulums = { { { -50, TOP - 9, 30 }, 92, 7.0f, 0.0f }, { { 50, TOP - 9, -30 }, 92, 7.0f, 1.7f }, { { 0, TOP - 9, 40 }, 60, 5.5f, 0.6f } };
    for (const auto& p : pendulums) addBox(p.pivot + glm::vec3(0, 1.5f, 0), { 4, 3, 24 }, BRASS);

    // 샹들리에 네 개 + 사슬 (줄 걸 곳, 따뜻한 불빛)
    Material bulbs = model; bulbs.ks = 0.97f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            glm::vec3 p(sx * 34.0f, 118, sz * 34.0f);
            place(mChandelier, p, 16.0f, 0.4f * sx * sz, bulbs);
            for (float y = p.y + 8.0f; y < TOP - 2; y += 12.0f)
                addModel(mChain, glm::translate(glm::mat4(1.0f), { p.x, y + 6, p.z }) * glm::scale(glm::mat4(1.0f), glm::vec3(12.0f)), model, false);
            localLights.push_back({ p, glm::vec3(1.0f, 0.72f, 0.42f) * 3.5f, 55.0f });
        }
    // 늘어진 사슬
    std::mt19937 r(202u);
    std::uniform_real_distribution<float> U(-1.0f, 1.0f);
    for (int i = 0; i < 14; ++i) {
        glm::vec3 p(U(r) * 70.0f, 0, U(r) * 70.0f);
        if (glm::length(glm::vec2(p.x, p.z)) < 20.0f) continue;
        int n = 2 + i % 3;
        for (int k = 0; k < n; ++k)
            addModel(mChain, glm::translate(glm::mat4(1.0f), { p.x, TOP - 6 - 10.5f * (k + 0.5f), p.z }) * rotY(i * 0.7f) * glm::scale(glm::mat4(1.0f), glm::vec3(11.0f)), model, false);
    }

    // 바닥 전투 구역 엄폐물: 괘종시계, 북통, 안락의자
    const glm::vec3 clocks[] = { { -12, 0, -18 }, { 14, 0, 16 }, { -16, 0, 22 }, { 26, 0, 4 }, { -30, 0, -6 } };
    for (int i = 0; i < 5; ++i) place(grandfather, clocks[i], 8.0f, i * 1.3f, model);
    const glm::vec3 drums[] = { { 8, 0, -22 }, { -6, 0, 14 }, { 30, 0, -24 }, { -26, 0, -26 }, { 12, 0, 28 } };
    for (int i = 0; i < 5; ++i) place(drum, drums[i], 6.0f, i * 0.9f, model);
    place(drum, drums[2] + glm::vec3(0, 3.2f, 0), 6.0f, 2.2f, model);
    place(armchair, { -10, 0, 4 }, 1.7f, 1.0f, model);
    place(armchair, { -12.5f, 0, 6.5f }, 1.7f, 2.4f, model);
    place(armchair, { 18, 0, -4 }, 1.7f, -2.0f, model);
    // 놋쇠 난간 엄폐물
    addBox({ 0, 0.6f, -12 }, { 8, 1.2f, 0.5f }, BRASS);
    addBox({ 12, 0.6f, 0 }, { 0.5f, 1.2f, 8 }, BRASS);
    addBox({ -4, 0.6f, 12 }, { 8, 1.2f, 0.5f }, BRASS);

    // 창으로 드는 빛 (창 앞 공중)과 바닥 등
    for (float x : { -44.0f, 0.0f, 44.0f })
        for (float y : { 30.0f, 120.0f })
            localLights.push_back({ { x, y, -H + 10 }, glm::vec3(1.0f, 0.82f, 0.55f) * 5.0f, 75.0f });
    for (glm::vec3 p : { glm::vec3(-14, 9, -18), glm::vec3(16, 9, 16), glm::vec3(26, 9, 4), glm::vec3(-30, 9, -6) })
        localLights.push_back({ p, glm::vec3(1.0f, 0.6f, 0.3f) * 1.6f, 22.0f });

    // 먼지: 창 쪽에 더 많이
    dust.clear();
    std::uniform_real_distribution<float> U01(0.0f, 1.0f);
    for (int i = 0; i < 260; ++i) {
        float t = U01(r);
        dust.push_back({ U(r) * 80.0f, 3.0f + U01(r) * 160.0f, -H + 4 + t * t * 150.0f });
    }
}

static void update(float dt) {
    floorGearAng += dt;
    for (size_t i = 0; i < dust.size(); ++i) {
        glm::vec3& p = dust[i];
        p.y += dt * (0.25f + 0.2f * std::sin(i * 1.7f));
        p.x += dt * 0.3f * std::sin(globalTime * 0.3f + i);
        if (p.y > TOP - 8) p.y = 3.0f;
    }
}

static void draw() {
    glm::mat4 W = roomToWorld();
    const Material model = modelMaterial();
    float t = globalTime;
    for (const auto& g : wallGears)
        drawModel(mGear, W * glm::translate(glm::mat4(1.0f), g.c) * rotY(g.yaw) *
                  glm::rotate(glm::mat4(1.0f), t * g.speed, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.size)), model);
    for (const auto& g : floorGears)   // 눕힌 톱니: 모델 z 축을 위로
        drawModel(mGear, W * glm::translate(glm::mat4(1.0f), g.c + glm::vec3(0, 0.07f * g.size, 0)) *
                  glm::rotate(glm::mat4(1.0f), floorGearAng * g.speed, glm::vec3(0, 1, 0)) *
                  glm::rotate(glm::mat4(1.0f), -glm::half_pi<float>(), glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.size)), model);
    if (mPendulum)
        for (const auto& p : pendulums) {
            float a = 0.32f * std::sin(t * glm::two_pi<float>() / p.period + p.phase);
            drawModel(mPendulum, W * glm::translate(glm::mat4(1.0f), p.pivot) * glm::rotate(glm::mat4(1.0f), a, glm::vec3(1, 0, 0)) *
                      glm::scale(glm::mat4(1.0f), glm::vec3(p.len)) * glm::translate(glm::mat4(1.0f), glm::vec3(0, -mPendulum->bmax.y, 0)), model);
        }
    if (shadowPass) return;
    for (size_t i = 0; i < dust.size(); ++i)
        drawMesh(cubeMesh, W * TRS(dust[i], glm::vec3(0.07f + 0.05f * float(i % 3))), DUST);
}

REGISTER_ROOM(RoomDef{ 2, "CLOCKWORK", "rooms/room_02.frag", build, update, draw, STYLE_REAL });
