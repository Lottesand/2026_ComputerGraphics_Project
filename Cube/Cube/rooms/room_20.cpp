// 20번 칸: 스폰지밥 물속 맵 — 비키니 시티 (모든 색에 바다색을 조금 섞는다). 자료: assets/rooms/20/raw/refs/README.md
// 바닥 배치는 사용자가 준 비키니 시티 지도대로 (북 = -z). 건물은 원작 비율로 짜서 1.5~1.8 배로 키운다.
//   컨치 스트리트 (z = -22, 동서 관통) 북쪽에 서→동 집게리아 · 뚱이 돌 · 징징이 모아이 · 파인애플, 남쪽 집게리아 맞은편에 미끼식당.
//   그 뒤 닻 길 (z = -74) 에 닻 집. 남쪽 나무 돔, 남서 산호 거리와 장갑 월드 롤러코스터, 남동 해파리 동산. 가장자리는 보라 산호 언덕 띠.
// 중간: 다시마 숲, 산호 기둥, 계단탑 2개 → 떠 있는 산호초 섬, 해파리. 위: 꽃구름 발판, 큰 해파리, 유령선, 수면 배 바닥.
#include "blockout.h"

namespace r20 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
static glm::vec3 sea(float r, float g, float b) { return glm::mix(glm::vec3(r, g, b), glm::vec3(0.15f, 0.50f, 0.78f), 0.2f); }
static Material M(float r, float g, float b, int tex = -1, float sc = 6.0f) { return bo::mat(sea(r, g, b), tex, sc, 0.12f, 10.0f); }

// ---- Meshy 모델 (raw/ASSETS.md). 없으면 상자 블록아웃 그대로 ----
static const char* DIR = "assets/rooms/20/";
static Model *mPine, *mSquid, *mPatrick, *mKrusty, *mClam, *mChum, *mAnchor, *mOak, *mBoat, *mJelly, *mCoralTree, *mShip, *mCoral, *mBarrel;
// gHide 동안 상자는 그리지 않고 충돌만 남긴다 (모델이 그 자리를 그린다)
static bool gHide = false;
static void obox(glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) {
    if (!gHide) { bo::box(c, s, m, solid); return; }
    if (!solid || bo::inPortal(c) || bo::inSpawnHole(c, s)) return;
    Box b{ c, s, m, true };
    b.hidden = true;
    localBoxes.push_back(b);
}
static void hbox(glm::vec3 c, glm::vec3 s) { bool h = gHide; gHide = true; obox(c, s, Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 }); gHide = h; }
// 모델은 구울 때(bake_model --size --ground) 실제 크기로 맞춰 두었다: p = 바닥 가운데, yaw 도, s 배율
static void model(Model* m, glm::vec3 p, float yawDeg, float s = 1.0f) {
    if (m) addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(s)), modelMaterial(), false);
}
static const float BOAT_YAW = 0.0f;   
static const float SHIP_YAW = 0.0f;   // 유령선 모델의 긴 축이 x 가 되게   // 보트카 모델의 긴 축이 x 가 되게 돌리는 각
static float yawOf(float x, float z) { return fmodf(fabsf(x * 37.0f + z * 11.0f), 360.0f); }   // 자리로 정하는 방향 (난수 순서를 안 건드린다)

// 지그재그 계단탑: (x, z) 에서 x 방향으로 오가며 y0 → y0 + 6*flights. 줄마다 6m (0.5m × 12칸), 끝마다 계단참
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

// 다시마 나선 계단: 굵은 줄기 둘레를 잎 발판이 15°·0.5m 씩 돌아 오른다 (STEP_H 0.6 안이라 걸어 오른다).
// n 번째 잎 윗면 = 0.5n, 각 = 180° + 15n → 36m 에서 -x, 42m 에서 +x 를 지나서 그쪽에 넓은 잎 참을 붙인다
static void kelpSpiral(float x, float z, const Material& stalk, const Material& leaf) {
    bo::column(x, z, 0.0f, 52.0f, 4.4f, stalk);
    for (int n = 1; n <= 88; ++n) {
        float a = glm::radians(180.0f + 15.0f * n);
        bo::slab(x + 3.8f * cosf(a), z + 3.8f * sinf(a), 0.5f * n, 2.6f, 2.6f, leaf, 0.4f);
    }
    bo::slab(x - 6.6f, z, 36.0f, 3.2f, 3.6f, leaf, 0.4f);   // 36m 참 → 서쪽 섬 다리
    bo::slab(x + 6.6f, z, 42.0f, 3.2f, 3.6f, leaf, 0.4f);   // 42m 참 → 동쪽 섬 다리
    for (int i = 0; i < 4; ++i) {                            // 꼭대기 잎 다발
        float a = glm::radians(45.0f + 90.0f * i);
        bo::box({ x + 3.0f * cosf(a), 53.0f + i * 0.6f, z + 3.0f * sinf(a) }, { 4.5f, 0.4f, 4.5f }, leaf);
    }
}

// 다시마: 녹색 줄기 + 12m 마다 잎 (줄 걸 데)
static void kelp(float x, float z, float h, const Material& stalk, const Material& leaf) {
    bo::column(x, z, 0.0f, h, rf(1.4f, 2.6f), stalk);
    int n = (int)(h / 12.0f);
    for (int i = 1; i <= n; ++i) {
        float y = i * 12.0f + rf(-3, 3);
        int d = (int)(rng() % 4);
        glm::vec3 off = d == 0 ? glm::vec3(2.5f, 0, 0) : d == 1 ? glm::vec3(-2.5f, 0, 0) : d == 2 ? glm::vec3(0, 0, 2.5f) : glm::vec3(0, 0, -2.5f);
        glm::vec3 sz = (d < 2) ? glm::vec3(4.0f, 0.5f, 1.6f) : glm::vec3(1.6f, 0.5f, 4.0f);
        bo::box(glm::vec3(x, y, z) + off, sz, leaf);
    }
    bo::box({ x, h + 0.8f, z }, { 2.2f, 1.6f, 2.2f }, leaf);
}

// 산호 더미: 엇갈려 쌓인 상자
static void coral(float x, float z, float y0, int n, const Material* pal, int npal) {
    float y = y0, cx = x, cz = z;
    for (int i = 0; i < n; ++i) {
        float w = rf(2.5f, 6.0f), h = rf(2.0f, 5.0f);
        bo::box({ cx, y + h * 0.5f, cz }, { w, h, w * rf(0.7f, 1.3f) }, pal[rng() % npal]);
        y += h;
        cx += rf(-1.8f, 1.8f);
        cz += rf(-1.8f, 1.8f);
    }
}

// 해파리: 빛나는 갓(단단함) + 늘어진 촉수(통과)
static void jelly(float x, float y, float z, float s, const Material& bell, const Material& tent) {
    if (mJelly) {   // 모델 높이 8 (갓이 위). 갓 = y 에 오게
        float ms = s * 0.75f;   // 모델이 갓보다 커 보여 조금 줄인다
        model(mJelly, { x, y - 6.0f * ms, z }, yawOf(x, z), ms);
        hbox({ x, y, z }, { 3.0f * s, 1.4f * s, 3.0f * s });   // 갓 위에 설 수 있게
        return;
    }
    bo::box({ x, y, z }, { 4.0f * s, 1.6f * s, 4.0f * s }, bell);
    bo::box({ x, y + 1.3f * s, z }, { 2.6f * s, 1.0f * s, 2.6f * s }, bell);
    for (int i = 0; i < 4; ++i) {
        float ox = (i % 2 ? 1.0f : -1.0f) * 1.2f * s, oz = (i / 2 ? 1.0f : -1.0f) * 1.2f * s, len = rf(4, 9) * s;
        bo::box({ x + ox, y - 0.8f * s - len * 0.5f, z + oz }, { 0.25f, len, 0.25f }, tent, false);
    }
}

// 산호초 섬: 판판한 바위 + 위에 산호 몇 무더기 + 아래로 늘어진 바위
static void reefIsland(float x, float z, float top, float w, const Material& rock, const Material* pal, int npal) {
    bo::slab(x, z, top, w, w * rf(0.8f, 1.1f), rock, 1.5f);
    bo::box({ x + rf(-1, 1), top - 3.5f, z + rf(-1, 1) }, { w * 0.6f, 2.5f, w * 0.6f }, rock);
    bo::box({ x + rf(-1, 1), top - 6.0f, z + rf(-1, 1) }, { w * 0.3f, 2.5f, w * 0.3f }, rock);
    for (int i = 0; i < 3; ++i) {
        float cx = x + rf(-w * 0.35f, w * 0.35f), cz = z + rf(-w * 0.35f, w * 0.35f);
        int n = (int)rf(2, 4);
        coral(cx, cz, top, n, pal, npal);   // 섬 위 산호는 상자 (가는 가지 모델은 멀리서 외곽선만 남아 까맣다)
    }
}

static void boatCar(float x, float z, bool alongX, const Material& body, const Material& cabin, const Material& fin) {
    if (mBoat) {
        model(mBoat, { x, 0, z }, alongX ? BOAT_YAW : BOAT_YAW + 90.0f);
        hbox({ x, 1.2f, z }, alongX ? glm::vec3(6.0f, 2.4f, 2.6f) : glm::vec3(2.6f, 2.4f, 6.0f));
        return;
    }
    glm::vec3 L = alongX ? glm::vec3(4.6f, 0, 2.0f) : glm::vec3(2.0f, 0, 4.6f);
    bo::box({ x, 0.7f, z }, L + glm::vec3(0, 1.2f, 0), body);
    bo::box({ x, 1.7f, z }, L * 0.55f + glm::vec3(0, 0.8f, 0), cabin);
    glm::vec3 back = alongX ? glm::vec3(-2.2f, 0, 0) : glm::vec3(0, 0, -2.2f);
    bo::box(glm::vec3(x, 1.6f, z) + back, { 0.6f, 1.2f, 0.6f }, fin);
}

// 동그란 층 쌓기: 가운데 (x, z), 아래 y0, 층 높이 dy, 층마다 반지름 r(i) — 원형 건물을 상자로 흉내
static void roundStack(float x, float z, float y0, int n, float dy, float (*r)(float), const Material& a, const Material& b, float rs = 1.0f) {
    for (int i = 0; i < n; ++i) {
        float t = (i + 0.5f) / n, rr = r(t) * rs;
        const Material& m = i % 2 ? a : b;
        obox({ x, y0 + dy * (i + 0.5f), z }, { rr * 2.0f, dy, rr * 1.2f }, m);   // 십자로 두 장 겹쳐 팔각에 가깝게
        obox({ x, y0 + dy * (i + 0.5f), z }, { rr * 1.2f, dy, rr * 2.0f }, m);
    }
}

// 꽃구름 발판: 가운데 원 + 꽃잎 5장 (납작, 밟을 수 있다)
static void flowerCloud(float x, float y, float z, float s, const Material& petal, const Material& core) {
    for (int k = 0; k < 5; ++k) {
        float a = k * 2.0f * PI / 5.0f;
        bo::box({ x + cosf(a) * 4.2f * s, y, z + sinf(a) * 4.2f * s }, { 4.2f * s, 0.8f, 4.2f * s }, petal);
    }
    bo::box({ x, y + 0.1f, z }, { 4.0f * s, 1.0f, 4.0f * s }, core);
}

// 산호 나무 (해파리 동산): 가는 줄기 + 둥근 꼭지 두세 개
static void coralTree(float x, float z, float h, const Material& stem, const Material& top) {
    if (mCoralTree) { model(mCoralTree, { x, 0, z }, yawOf(x, z), (h + 2.0f) / 12.0f); hbox({ x, h * 0.5f, z }, { 1.2f, h, 1.2f }); return; }
    bo::column(x, z, 0.0f, h, 0.6f, stem);
    bo::box({ x, h + 1.0f, z }, { 4.0f, 2.0f, 4.0f }, top);
    bo::box({ x, h + 2.2f, z }, { 2.6f, 1.0f, 2.6f }, top);
    float ox = rf(-2.5f, 2.5f);
    bo::column(x + ox, z + 1.5f, h * 0.5f, h * 0.75f, 0.4f, stem);
    bo::box({ x + ox, h * 0.75f + 0.6f, z + 1.5f }, { 2.4f, 1.2f, 2.4f }, top);
}

static float rPine(float t) { float u = (t - 0.45f) / 0.62f; return std::max(3.0f, 9.0f * sqrtf(std::max(0.0f, 1.0f - u * u))); }
static float rRock(float t) { return 11.0f * sqrtf(std::max(0.0f, 1.0f - t * t)); }
static float rDome(float t) { return 21.0f * sqrtf(std::max(0.0f, 1.0f - t * t)); }

// ================= 물속 (이 방의 기믹) =================
// 방 전체가 물: 부력으로 천천히 떨어지고, 떠오르는 거품, 셰이더(room_20.frag)에서 물빛 안개·코스틱·수면 물결·빛줄기
static float t20 = 0.0f;
static Mesh bubbleMesh, domeMesh;
static const Material DOMEGLASS{ glm::vec3(0.80f, 0.95f, 1.0f), 1.0f, 128.0f, 0.0f, 10 };   // 무늬 10 = 나무 돔 유리 (frag)
static const glm::vec3 DOME_C(24.0f, 1.5f, 58.0f), DOME_S(31.5f, 33.0f, 31.5f);   // 다람이 나무 돔: 바닥 가운데, 반지름 (x, 높이, z)
static const Material BUBBLE{ glm::vec3(0.80f, 0.95f, 1.0f), 1.0f, 128.0f, 0.1f, 8 };   // 무늬 8 = 거품 (frag)
static const Material WATERDOME{ glm::vec3(0.2f, 0.6f, 0.8f), 0.0f, 1.0f, 0.0f, 9 };   // 무늬 9 = 열린 방 밖의 물 (frag)
struct Bubble { glm::vec3 p; float r, speed, phase; };
static std::vector<Bubble> bubbles;

static void bubbleSetup() {
    if (!bubbleMesh.vao) {
        std::vector<float> v;
        auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
        const int LA = 6, LO = 10;
        for (int i = 0; i < LA; ++i)
            for (int j = 0; j < LO; ++j) {
                float t0 = PI * i / LA, t1 = PI * (i + 1) / LA, p0 = 2 * PI * j / LO, p1 = 2 * PI * (j + 1) / LO;
                glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
                pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
                pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
            }
        bubbleMesh = uploadMesh(v);
        // 매끈한 반구 (안팎 두 겹: 돔 안에서도 유리가 보이게)
        v.clear();
        const int DA = 16, DO = 48;
        for (int i = 0; i < DA; ++i)
            for (int j = 0; j < DO; ++j) {
                float t0 = 0.5f * PI * i / DA, t1 = 0.5f * PI * (i + 1) / DA, p0 = 2 * PI * j / DO, p1 = 2 * PI * (j + 1) / DO;
                glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
                pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
                pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
                pushVert(v, a, -a); pushVert(v, b, -b); pushVert(v, c, -c);
                pushVert(v, a, -a); pushVert(v, c, -c); pushVert(v, d, -d);
            }
        domeMesh = uploadMesh(v);
    }
    bubbles.clear();
    for (int i = 0; i < 90; ++i) bubbles.push_back({ { rf(-86, 86), rf(0, 176), rf(-86, 86) }, rf(0.4f, 1.1f), rf(1.5f, 4.0f), rf(0, 6.28f) });
    // 거품 줄기: 파인애플 굴뚝 · 다시마 숲 · 해파리 동산 바닥 틈
    for (const glm::vec3& s : { glm::vec3(58.6f, 36.5f, -45.6f), glm::vec3(-82, 0, -80), glm::vec3(82, 0, 20), glm::vec3(72, 0, 60), glm::vec3(-60, 0, 30) })
        for (int i = 0; i < 12; ++i) bubbles.push_back({ s + glm::vec3(rf(-1, 1), rf(0, 176 - s.y), rf(-1, 1)), rf(0.35f, 0.7f), rf(3.0f, 5.0f), rf(0, 6.28f) });
}

// 부력: 엔진 중력(18) 중 10 을 되돌리고 가라앉는 속도를 6m/s 로 막는다. 줄에 매달렸을 땐 스윙이 죽지 않게 절반만, 물 저항도 빼고
// shortcut: 방 update 는 worldDt 로 불려 집중 모드(느린 시간)에선 부력이 약해진다. 공용 updatePlayer 에 방별 중력 배율이 생기면 그쪽으로
static void update(float dt) {
    t20 += dt;
    if (player.dead || player.onGround) return;
    player.vel.y += (grap.active ? 5.0f : 10.0f) * dt;
    player.vel.y = std::max(player.vel.y, -6.0f);
    if (!grap.active) {
        float drag = expf(-0.5f * dt);
        player.vel.x *= drag;
        player.vel.z *= drag;
    }
}

static void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            glUniform1f(U(sceneProg, "roomTime"), t20);
            glm::mat3 rr = glm::transpose(worldOrient);
            glUniformMatrix3fv(U(sceneProg, "roomRot"), 1, GL_FALSE, glm::value_ptr(rr));
            glUniform3fv(U(sceneProg, "roomC"), 1, glm::value_ptr(ROOM_C));
        }
    }
    if (shadowPass || !bubbleMesh.vao) return;
    // 방이 열려 있어(벽 없음) 엔진 하늘이 보이는 자리를 물로 덮는다: 카메라를 감싸는 뒤집힌 공
    drawMesh(bubbleMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), WATERDOME);
    glm::mat4 W = roomToWorld();
    drawMesh(domeMesh, W * TRS(DOME_C, DOME_S), DOMEGLASS);
    glm::vec3 eye = eyePosition();
    for (const Bubble& b : bubbles) {
        glm::vec3 p = b.p;
        p.y = fmodf(p.y + t20 * b.speed, 176.0f);
        p.x += sinf(t20 * 1.7f + b.phase) * 0.5f;
        p.z += cosf(t20 * 1.3f + b.phase) * 0.5f;
        float r = b.r * (1.0f + p.y / 176.0f * 0.6f);   // 올라갈수록 조금 커진다
        glm::vec3 wp = glm::vec3(W * glm::vec4(p, 1.0f));
        if (glm::length(wp - eye) > 45.0f) continue;     // 멀면 외곽선만 남아 검은 점이 되므로 가까운 것만
        drawMesh(bubbleMesh, W * TRS(p, glm::vec3(r)), BUBBLE);
    }
}

static void build() {
    rng.seed(20020u);
    preloadModels(DIR, { "pineapple_house", "squid_house", "patrick_rock", "krusty_krab", "clam_sign", "chum_bucket", "anchor_house", "oak_tree",
                         "boatcar", "jellyfish", "coral_tree", "dutchman_ship", "coral_cluster", "barrel" });
    mPine = loadModel(DIR, "pineapple_house"); mSquid = loadModel(DIR, "squid_house"); mPatrick = loadModel(DIR, "patrick_rock");
    mKrusty = loadModel(DIR, "krusty_krab"); mClam = loadModel(DIR, "clam_sign"); mChum = loadModel(DIR, "chum_bucket");
    mAnchor = loadModel(DIR, "anchor_house"); mOak = loadModel(DIR, "oak_tree"); mBoat = loadModel(DIR, "boatcar");
    mJelly = loadModel(DIR, "jellyfish"); mCoralTree = loadModel(DIR, "coral_tree"); mShip = loadModel(DIR, "dutchman_ship");
    mCoral = loadModel(DIR, "coral_cluster"); mBarrel = loadModel(DIR, "barrel");
    // 원작 바닥은 노랗지 않은 밝은 회백 모래 (refs/conch_street)
    bo::shell(sea(0.30f, 0.78f, 0.85f), sea(0.80f, 0.84f, 0.72f));

    Material sand = M(0.82f, 0.85f, 0.72f, TEX_CONCRETE, 10.0f);
    Material road = M(0.33f, 0.37f, 0.40f, TEX_CONCRETE, 8.0f);
    Material stone = M(0.70f, 0.72f, 0.68f, TEX_CONCRETE, 3.0f);
    Material rock = M(0.55f, 0.52f, 0.56f, TEX_CONCRETE, 6.0f);
    Material purpleHill = M(0.54f, 0.47f, 0.78f, TEX_CONCRETE, 8.0f);
    Material grass = M(0.42f, 0.78f, 0.30f, TEX_CONCRETE, 8.0f);
    Material grassD = M(0.30f, 0.62f, 0.24f, TEX_CONCRETE, 8.0f);
    Material stalk = M(0.24f, 0.54f, 0.20f);
    Material leaf = M(0.42f, 0.74f, 0.25f);
    Material orange = M(0.97f, 0.64f, 0.15f, TEX_TILE, 3.0f);
    Material orangeD = M(0.72f, 0.40f, 0.11f, TEX_TILE, 3.0f);
    Material green = M(0.25f, 0.56f, 0.17f);
    Material greenL = M(0.42f, 0.75f, 0.23f);
    Material blueDoor = M(0.29f, 0.50f, 0.69f, TEX_METAL, 2.0f);
    Material window = bo::glow(sea(0.55f, 0.85f, 1.0f), 1.2f);
    Material patrick = M(0.55f, 0.35f, 0.28f, TEX_CONCRETE, 4.0f);
    Material vane = M(0.82f, 0.66f, 0.41f);
    Material moai = M(0.26f, 0.45f, 0.62f, TEX_CONCRETE, 5.0f);
    Material moaiD = M(0.17f, 0.31f, 0.45f, TEX_CONCRETE, 5.0f);
    Material planks = M(0.66f, 0.46f, 0.25f, TEX_PANEL, 3.0f);
    Material planksD = M(0.42f, 0.27f, 0.14f, TEX_PANEL, 3.0f);
    Material red = M(0.85f, 0.20f, 0.16f);
    Material porthole = bo::glow(sea(0.45f, 0.75f, 0.90f), 1.4f);
    Material bucket = bo::metal(sea(0.56f, 0.61f, 0.66f));
    Material bucketD = bo::metal(sea(0.38f, 0.42f, 0.47f));
    Material glove = M(0.30f, 0.32f, 0.70f);
    Material chumSign = bo::glow(sea(0.95f, 0.25f, 0.18f), 1.2f);
    Material steelCan = bo::metal(sea(0.62f, 0.66f, 0.70f));
    Material steelCanD = bo::metal(sea(0.46f, 0.50f, 0.55f));
    Material anchor = M(0.12f, 0.12f, 0.16f, TEX_METAL, 3.0f);
    Material domeGlass = Material{ sea(0.75f, 0.95f, 1.0f), 1.0f, 96.0f, 0.15f, PAT_PLAIN };
    Material oak = M(0.42f, 0.28f, 0.16f, TEX_PANEL, 3.0f);
    Material oakLeaf = M(0.26f, 0.58f, 0.20f);
    Material white = M(0.94f, 0.94f, 0.90f);
    Material lhRed = M(0.86f, 0.18f, 0.16f);
    Material cone = M(1.0f, 0.55f, 0.10f);
    Material coaster = M(0.25f, 0.55f, 0.92f, TEX_METAL, 3.0f);
    Material jellyBell = bo::glow(sea(1.0f, 0.50f, 0.78f), 2.0f);
    Material jellyTent = bo::glow(sea(1.0f, 0.68f, 0.86f), 1.0f);
    Material ghost = bo::glow(sea(0.45f, 0.95f, 0.55f), 0.8f);
    Material hull = M(0.22f, 0.30f, 0.26f, TEX_PANEL, 4.0f);
    Material boatW = M(0.95f, 0.95f, 0.92f);
    Material boatB = M(0.30f, 0.55f, 0.95f);
    Material pal[5] = { M(0.96f, 0.48f, 0.56f), M(0.96f, 0.64f, 0.29f), M(0.64f, 0.44f, 0.82f), M(0.96f, 0.82f, 0.30f), M(0.40f, 0.85f, 0.80f) };
    Material petals[5] = { bo::glow(sea(0.62f, 0.92f, 0.88f), 0.5f), bo::glow(sea(0.92f, 0.92f, 0.56f), 0.5f), bo::glow(sea(0.95f, 0.66f, 0.82f), 0.5f),
                           bo::glow(sea(0.63f, 0.85f, 0.95f), 0.5f), bo::glow(sea(0.75f, 0.62f, 0.90f), 0.5f) };

    // 건물 한 채를 원래 크기로 짜고 s 배로 키워 (ox, oz) 에 놓는다
    glm::vec3 O(0.0f); float S = 1.0f;
    auto at = [&](float ox, float oz, float s) { O = { ox, 0.0f, oz }; S = s; };
    auto B = [&](glm::vec3 c, glm::vec3 sz, const Material& m, bool solid = true) { obox(O + c * S, sz * S, m, solid); };
    auto L = [&](glm::vec3 c, glm::vec3 col, float range) { bo::light(O + c * S, col, range * S); };

    // ================= 바닥: 길 (지도대로) =================
    bo::box({ 0, 0.04f, -22 }, { 176, 0.08f, 10 }, road);       // 컨치 스트리트 (동서 관통, 세 집 앞)
    bo::box({ 34, 0.04f, -74 }, { 108, 0.08f, 8 }, road);       // 닻 길 (북, 닻 집 앞)
    bo::box({ -28, 0.04f, 28.5f }, { 8, 0.08f, 91 }, road);     // 남북 길 (미끼식당 동쪽)
    bo::box({ -55.5f, 0.04f, 74 }, { 65, 0.08f, 10 }, road);    // 산호 거리 (남서)
    for (float x = -80; x <= 80; x += 8) bo::box({ x, 0.09f, -22 }, { 3.0f, 0.02f, 0.4f }, sand);   // 가운데 점선

    // ================= 컨치 스트리트 북쪽: 세 집이 남쪽(+z)을 본다 (서→동: 뚱이 돌 · 징징이 · 파인애플) =================
    // 뚱이 돌 집 ×1.8 (8, -48): 낮고 넓은 갈색 반구 + 화살표 풍향계
    at(8, -48, 1.8f);
    gHide = mPatrick; model(mPatrick, O, 0.0f);
    roundStack(O.x, O.z, 0.0f, 9, 1.0f * S, rRock, patrick, patrick, S);
    B({ 0, 11.0f, 0 }, { 0.4f, 4.0f, 0.4f }, vane);
    B({ 0, 13.2f, 0 }, { 6.0f, 0.5f, 0.5f }, vane);
    B({ 3.2f, 13.2f, 0 }, { 1.2f, 1.2f, 0.5f }, vane);   // 화살촉

    // 징징이 이스터 머리 집 ×1.8 (44, -44): 셋 중 가장 높다. 코·눈썹·귀, 눈 창 2개, 입 = 나무 문
    at(44, -44, 1.8f);
    gHide = mSquid; model(mSquid, O, 0.0f);
    B({ 0, 15.5f, 0 }, { 11, 31, 10 }, moai);
    B({ 0, 31.5f, 0 }, { 10, 1, 9 }, moaiD);                         // 정수리
    B({ 0, 23.0f, 5.4f }, { 10, 1.6f, 1.4f }, moaiD);                // 눈썹
    B({ 0, 16.5f, 6.2f }, { 3.0f, 12, 2.6f }, moai);                 // 긴 코
    B({ 0, 10.6f, 6.9f }, { 4.0f, 1.4f, 1.6f }, moaiD);              // 콧방울
    for (int s = -1; s <= 1; s += 2) {
        B({ s * 6.2f, 18.0f, 0 }, { 1.6f, 9, 3.0f }, moaiD);         // 귀
        B({ s * 2.8f, 20.5f, 5.1f }, { 2.4f, 2.4f, 0.4f }, window);  // 눈 = 창
    }
    B({ 0, 3.0f, 5.1f }, { 3.4f, 6, 0.4f }, planks);                 // 입 = 나무 문
    B({ 0, 6.6f, 5.4f }, { 5.0f, 1.0f, 1.0f }, moaiD);               // 윗입술
    for (int i = 0; i < 4; ++i) B({ 0, 0.06f, 8.0f + i * 2.2f }, { 1.6f, 0.12f, 1.4f }, stone);
    L({ 0, 6, 12 }, sea(0.8f, 0.95f, 1.1f), 18.0f);

    // 스폰지밥 파인애플 집 ×1.6 (72, -44): 주황 몸 + 짙은 초록 잎 다발, 파란 둥근 문 · 창 둘 · 옆 굴뚝 관
    at(72, -44, 1.6f);
    gHide = mPine; model(mPine, O + glm::vec3(1.5f, 0, 0), 0.0f);   // 징징이 집과 안 겹치게 조금 동쪽
    roundStack(O.x, O.z, 0.0f, 12, 2.0f * S, rPine, orange, orangeD, S);
    for (int d = 0; d < 8; ++d) {
        float a = d * PI / 4.0f, ca = cosf(a), sa = sinf(a);
        for (int k = 0; k < 3; ++k)
            B({ ca * (1.0f + k * 1.7f), 25.5f + k * 2.6f, sa * (1.0f + k * 1.7f) }, { 1.6f, 3.2f, 1.6f }, k % 2 ? greenL : green);
    }
    B({ 0, 29.0f, 0 }, { 2.0f, 10.0f, 2.0f }, green);
    B({ 0, 2.8f, 8.6f }, { 3.4f, 5.6f, 0.6f }, blueDoor);            // 둥근 철문
    B({ -4.0f, 13.0f, 7.8f }, { 2.6f, 2.6f, 0.6f }, window);
    B({ 4.4f, 8.0f, 7.6f }, { 2.2f, 2.2f, 0.6f }, window);
    B({ -8.4f, 17.0f, -1.0f }, { 1.0f, 10.0f, 1.0f }, blueDoor);     // 굴뚝 관
    B({ -8.4f, 22.4f, -1.0f }, { 2.0f, 0.8f, 2.0f }, blueDoor);
    for (int i = 0; i < 4; ++i) B({ 0, 0.06f, 11.0f + i * 2.2f }, { 1.6f, 0.12f, 1.4f }, stone);
    L({ 0, 8, 14 }, sea(1.2f, 0.9f, 0.5f), 22.0f);

    // ================= 집게리아 ×1.6 (-50, -48): 컨치 스트리트 북서, 남쪽(+z) 문. 안이 비어 들어간다 =================
    at(-50, -48, 1.6f);
    gHide = mKrusty; model(mKrusty, O, 0.0f);
    {
        const float W = 30, D = 22, Hh = 9;   // x 30 · z 22 → 48m × 35m × 14m
        B({ 0, 0.15f, 0 }, { W, 0.3f, D }, planksD);
        B({ 0, Hh / 2, -D / 2 }, { W, Hh, 0.8f }, planks);              // 뒷벽
        for (int s = -1; s <= 1; s += 2) {
            B({ s * W / 2, Hh / 2, 0 }, { 0.8f, Hh, D }, planks);        // 옆벽
            B({ s * 8.5f, Hh / 2, D / 2 }, { 13.0f, Hh, 0.8f }, planks); // 앞벽 (가운데 문 4m)
            B({ s * 9.0f, 5.0f, D / 2 + 0.45f }, { 2.4f, 2.4f, 0.2f }, porthole, false);   // 앞 둥근 창
        }
        B({ 0, Hh - 1.2f, D / 2 }, { 4.0f, 2.4f, 0.8f }, planks);       // 문 위
        // 통발 살 (앞뒤) + 가로 띠
        for (float x = -W / 2; x <= W / 2 + 0.1f; x += 3.0f)
            for (int s = -1; s <= 1; s += 2) B({ x, Hh / 2 + 1, s * (D / 2 + 0.6f) }, { 0.4f, Hh + 2, 0.4f }, planksD);
        for (float y : { 2.0f, 7.0f })
            for (int s = -1; s <= 1; s += 2) B({ s * (W / 2 + 0.6f), y, 0 }, { 0.4f, 0.4f, D + 1.6f }, planksD);
        // 위로 볼록한 통발 지붕 (x 축으로 긴 반원통)
        for (int i = 0; i < 4; ++i) B({ 0, Hh + 1.8f + i * 1.6f, 0 }, { W + 2, 1.6f, D + 2 - i * 6.0f }, i % 2 ? planks : planksD);
        for (int k = 0; k < 5; ++k) B({ -6 + k * 3.0f, Hh + 0.8f, D / 2 + 0.6f }, { 2.0f, 1.4f, 0.3f }, pal[k], false);   // 깃발 5개
        gHide = false;   // 안 소품은 모델이 있어도 보인다
        for (int i = 0; i < 6; ++i) {                                   // 통 탁자
            glm::vec3 c(-7 + (i % 3) * 7.0f, 0.0f, (i / 3 ? 4.0f : -1.0f));
            if (mBarrel) { model(mBarrel, O + c * S, yawOf(c.x, c.z), 1.5f); hbox(O + (c + glm::vec3(0, 1.0f, 0)) * S, glm::vec3(2.0f * S)); }
            else B(c + glm::vec3(0, 1.0f, 0), { 2.0f, 2.0f, 2.0f }, planksD);
        }
        B({ 0, 1.2f, -7 }, { 10.0f, 2.4f, 2.0f }, red);                 // 계산대
        gHide = mKrusty;
        L({ 0, 6, 0 }, sea(1.2f, 0.95f, 0.6f), 22.0f);
        L({ 0, 6, D / 2 + 6 }, sea(1.2f, 0.95f, 0.6f), 16.0f);
    }
    // 조개 간판 기둥 ×1.4 (-82, -30): 집게리아 서쪽 앞, 길을 본다
    at(-82, -30, 1.4f);
    gHide = mClam; model(mClam, O, 0.0f);
    B({ 0, 9.0f, 0 }, { 0.8f, 18.0f, 0.8f }, planksD);
    B({ 0, 20.5f, 0 }, { 9, 5, 0.8f }, M(0.95f, 0.80f, 0.86f));
    B({ 0, 20.5f, 0.5f }, { 7, 3, 0.2f }, chumSign, false);
    L({ 0, 20, 4 }, sea(1.2f, 0.6f, 0.5f), 18.0f);

    // ================= 미끼식당 ×1.6 (-50, 10): 컨치 스트리트 남쪽, 집게리아 맞은편. 북쪽(-z) 양문 =================
    at(-50, 10, 1.6f);
    gHide = mChum; model(mChum, O, 180.0f);   // 문이 북쪽(-z)
    roundStack(O.x, O.z, 0.0f, 8, 2.5f * S, [](float t) { return 8.0f + t * 2.0f; }, bucket, bucketD, S);
    B({ 0, 20.5f, 0 }, { 21, 1.0f, 21 }, bucketD);                     // 테두리
    B({ 0, 11.0f, -10.4f }, { 12.0f, 3.0f, 0.4f }, chumSign, false);   // CHUM BUCKET 띠
    B({ 0, 3.0f, -9.4f }, { 5.0f, 6.0f, 1.0f }, steelCanD);            // 양문
    for (int s = -1; s <= 1; s += 2) B({ s * 1.25f, 4.0f, -10.0f }, { 1.2f, 1.2f, 0.2f }, porthole, false);
    for (int s = -1; s <= 1; s += 2) B({ s * 10.4f, 25.0f, 0 }, { 0.8f, 9.0f, 0.8f }, bucketD);   // 손잡이
    B({ 0, 29.6f, 0 }, { 21.6f, 0.8f, 0.8f }, bucketD);
    B({ 0, 30.0f, 0 }, { 7.0f, 5.0f, 6.0f }, glove);                   // 주먹 장갑
    B({ 0, 34.0f, 0 }, { 4.0f, 3.0f, 4.0f }, glove);
    L({ 0, 6, -14 }, sea(0.9f, 0.5f, 0.4f), 20.0f);

    // ================= 집게 사장 닻 집 ×1.6 (5, -84): 닻 길 북쪽, 남쪽 문 =================
    at(5, -84, 1.6f);
    gHide = mAnchor; model(mAnchor, O, 0.0f);
    B({ 0, 15.0f, 0 }, { 4, 30, 4 }, anchor);                         // 몸대
    B({ 0, 30.5f, 0 }, { 10, 2, 2.4f }, anchor);                      // 가로대
    B({ 0, 33.5f, 0 }, { 4, 4, 1.6f }, anchor);                       // 고리
    B({ 0, 3.0f, 0 }, { 22, 4, 5 }, anchor);                          // 아래 갈고리 몸
    for (int s = -1; s <= 1; s += 2) {
        B({ s * 11.0f, 7.0f, 0 }, { 4, 8, 5 }, anchor);               // 팔 끝 방
        B({ s * 11.0f, 11.6f, 0 }, { 5, 1.4f, 6 }, red);              // 빨간 지붕
        B({ s * 11.0f, 7.0f, 2.6f }, { 1.6f, 1.6f, 0.3f }, porthole, false);
    }
    B({ 0, 5.5f, 2.6f }, { 2.2f, 3.5f, 0.3f }, planks);               // 문
    L({ 0, 8, 8 }, sea(1.0f, 0.6f, 0.5f), 18.0f);

    // ================= 다람이 나무 돔 ×1.5 (24, 58): 남쪽, 풀 언덕 위 유리 돔 + 참나무, 북쪽(-z) 에어록 =================
    at(24, 58, 1.5f);
    gHide = false;
    B({ 0, 0.3f, 0 }, { 46, 0.6f, 40 }, grassD);
    B({ 0, 0.8f, 0 }, { 40, 0.4f, 34 }, grass);
    gHide = true;   // 유리 돔은 draw() 의 매끈한 반구가 그린다. 상자 층은 충돌만
    roundStack(O.x, O.z, 1.0f * S, 10, 2.2f * S, rDome, domeGlass, domeGlass, S);
    gHide = false;
    gHide = mOak; model(mOak, O + glm::vec3(0, 1.2f, 0), 0.0f);
    B({ 0, 6.5f, 0 }, { 3.0f, 11.0f, 3.0f }, oak);
    B({ 0, 14.0f, 0 }, { 14, 6, 12 }, oakLeaf);
    B({ 0, 17.5f, 0 }, { 9, 3, 8 }, oakLeaf);
    gHide = false;
    for (int i = 0; i < 4; ++i) B({ 0, 2.6f, -(20.0f + i * 1.5f) }, { 4.4f, 4.4f, 1.5f }, i % 2 ? steelCan : steelCanD);   // 에어록 원통
    L({ 0, 10, 0 }, sea(0.7f, 1.1f, 0.7f), 30.0f);

    // ================= 남서: 장갑 월드 롤러코스터 (산호 거리 북쪽) =================
    {
        // 타원 궤도 (x -78..-44, z 50..62), 높이는 오르내린다. 1.6m 마다 레일 조각, 다섯 번째마다 받침 기둥
        const float cx = -61, cz = 56, rx = 17, rz = 6;
        for (int i = 0; i < 64; ++i) {
            float a = i * 2.0f * PI / 64.0f;
            float x = cx + cosf(a) * rx, z = cz + sinf(a) * rz, y = 12.0f + 7.0f * sinf(a * 2.0f) + 3.0f * cosf(a * 3.0f);
            bo::box({ x, y, z }, { 2.2f, 0.6f, 2.2f }, coaster);
            if (i % 5 == 0) bo::column(x, z, 0.0f, y - 0.3f, 0.5f, white);
        }
        for (int k = 0; k < 3; ++k) {   // 차 세 칸
            float a = 0.3f + k * 0.1f, x = cx + cosf(a) * rx, z = cz + sinf(a) * rz, y = 12.0f + 7.0f * sinf(a * 2.0f) + 3.0f * cosf(a * 3.0f);
            bo::box({ x, y + 1.0f, z }, { 2.0f, 1.4f, 2.0f }, k % 2 ? cone : lhRed);
        }
        // 입구 아치 (산호 거리 쪽) + 장갑 간판
        for (int s = -1; s <= 1; s += 2) bo::column(-61 + s * 6.0f, 68, 0.0f, 9.0f, 1.0f, lhRed);
        bo::box({ -61, 9.6f, 68 }, { 14, 1.6f, 1.2f }, white);
        bo::box({ -61, 13.0f, 68 }, { 5.0f, 5.0f, 1.2f }, M(0.95f, 0.95f, 0.95f));   // 흰 장갑
        bo::light({ -61, 14, 60 }, sea(1.2f, 0.9f, 0.6f), 26.0f);
    }

    // ================= 남동: 해파리 동산 (초록 둥근 언덕 + 산호 나무) =================
    for (int i = 0; i < 7; ++i) {
        float x = rf(62, 82), z = rf(38, 84), w = rf(14, 22);
        for (int k = 0; k < 4; ++k) {
            float s = 1.0f - k * 0.22f;
            bo::box({ x, 0.3f + k * 0.6f, z }, { w * s, 0.6f, w * 0.8f * s }, k % 2 ? grass : grassD);
        }
    }
    for (int i = 0; i < 9; ++i) coralTree(rf(60, 86), rf(36, 86), rf(5, 11), stalk, pal[i % 5]);
    bo::column(58, 32, 0.0f, 4.5f, 0.5f, planksD);
    bo::box({ 58, 4.8f, 32 }, { 6.0f, 2.4f, 0.4f }, planks);          // JELLYFISH FIELDS 간판

    // ---- 광장 엄폐: 보트카 · 통 · 바위 (가운데 |x|,|z|<8 은 비움) ----
    for (const glm::vec3& b : { glm::vec3(-18, 0, 4), glm::vec3(16, 1, 9), glm::vec3(-12, 1, 18), glm::vec3(22, 0, -20), glm::vec3(-14, 0, -24), glm::vec3(10, 1, 24) })
        boatCar(b.x, b.z, b.y < 0.5f, (int)b.x % 3 ? boatW : boatB, window, red);
    for (const glm::vec2& p : { glm::vec2(-20, 26), glm::vec2(26, 22), glm::vec2(-20, -8), glm::vec2(28, -6) }) {
        if (mBarrel) {
            model(mBarrel, { p.x, 0, p.y }, yawOf(p.x, p.y));
            model(mBarrel, { p.x + 2.2f, 0, p.y + 0.4f }, yawOf(p.y, p.x), 0.9f);
            hbox({ p.x + 1.1f, 1.2f, p.y + 0.2f }, { 4.2f, 2.4f, 2.4f });
            continue;
        }
        bo::box({ p.x, 1.0f, p.y }, { 2.0f, 2.0f, 2.0f }, planksD);
        bo::box({ p.x + 2.2f, 0.9f, p.y + 0.4f }, { 1.8f, 1.8f, 1.8f }, planks);
    }
    for (int i = 0; i < 20; ++i) {
        float x = rf(-86, 86), z = rf(-86, 86);
        if (fabsf(x) < 30 && fabsf(z) < 30) continue;
        float s = rf(0.8f, 2.6f);
        bo::box({ x, s * 0.5f, z }, { s * 1.4f, s, s }, rock);
    }

    // ---- 지평선: 보라 산호 언덕 띠 (가장자리, 큰 건물 뒤는 비운다) ----
    for (int i = 0; i < 28; ++i) {
        float t = rf(-84, 84), w = rf(10, 22), h = rf(4, 12);
        int side = i % 4;   // 0 북 1 남 2 서 3 동
        if ((side == 0 && t > -24 && t < 34) || (side == 1 && t > -12 && t < 60) || (side == 3 && t > -64 && t < -24)) continue;
        glm::vec3 c = side == 0 ? glm::vec3(t, h * 0.5f, -86) : side == 1 ? glm::vec3(t, h * 0.5f, 86) : side == 2 ? glm::vec3(-86, h * 0.5f, t) : glm::vec3(86, h * 0.5f, t);
        bo::box(c, side < 2 ? glm::vec3(w, h, 6) : glm::vec3(6, h, w), purpleHill);
    }

    // ================= 다시마 숲 (구석) · 산호 기둥 =================
    struct Grove { float x, z, r; int n; };
    const Grove groves[] = { { -82, -80, 6, 5 }, { 82, -80, 6, 5 }, { -82, 24, 6, 5 }, { 82, 20, 6, 5 }, { -50, 86, 4, 4 } };
    for (const Grove& g : groves)
        for (int i = 0; i < g.n; ++i) kelp(g.x + rf(-g.r, g.r), g.z + rf(-g.r, g.r), rf(40, 135), stalk, leaf);
    for (const glm::vec2& p : { glm::vec2(-86, -8), glm::vec2(86, -12), glm::vec2(-10, 86), glm::vec2(50, -86), glm::vec2(-86, 86) })
    {
        coral(p.x, p.y, 0.0f, (int)rf(6, 11), pal, 5);
        float ox = p.x > 0 ? -5.0f : 5.0f;   // 기둥 발치에 큰 산호 무더기 (가까이서 보는 자리)
        model(mCoral, { p.x + ox, 0, p.y + (p.y > 0 ? -5.0f : 5.0f) }, yawOf(p.x, p.y), 2.2f);
    }

    // ================= 중간 20~80m =================
    // 계단탑 S1 (산호, -58, 40): 0 → 36. 30m 참 → 섬 (-22, 40), 36m 참 → 섬 (-80, 40)
    stairTower(-58, 40, 0.0f, 6, pal[0], rock);
    reefIsland(-22, 40, 30.0f, 14.0f, rock, pal, 5);
    bo::bridge({ -50.5f, 30, 40 }, { -29, 30, 40 }, 3.0f, planks, 1.1f, &stalk);
    reefIsland(-80, 40, 36.0f, 12.0f, rock, pal, 5);
    bo::bridge({ -65.5f, 36, 40 }, { -74, 36, 40 }, 3.0f, planks, 1.1f, &stalk);
    // 다시마 나선 S2 (40, 2): 0 → 44. 36m 참 → 섬 (19, 2), 42m 참 → 섬 (65, 2)
    kelpSpiral(40, 2, stalk, leaf);
    reefIsland(19, 2, 36.0f, 12.0f, rock, pal, 5);
    bo::bridge({ 32.5f, 36, 2 }, { 25, 36, 2 }, 3.0f, planks, 1.1f, &stalk);
    reefIsland(65, 2, 42.0f, 14.0f, rock, pal, 5);
    bo::bridge({ 47.5f, 42, 2 }, { 58, 42, 2 }, 3.0f, planks, 1.1f, &stalk);
    // 지붕·잎 꼭대기에서 뛰어 닿는 섬
    const glm::vec4 isl[] = { { -8, 50, -45, 12 }, { -40, 58, -20, 14 }, { 60, 60, -10, 12 }, { -20, 64, 62, 14 },
                              { 40, 70, -62, 12 }, { -66, 66, -36, 12 }, { 20, 76, 58, 12 } };
    for (const glm::vec4& v : isl) reefIsland(v.x, v.z, v.y, v.w, rock, pal, 5);
    for (float gx = -60; gx <= 60; gx += 40)
        for (float gz = -60; gz <= 60; gz += 40)
            for (int k = 0; k < 2; ++k) jelly(gx + rf(-12, 12), rf(24, 78), gz + rf(-12, 12), rf(0.8f, 1.4f), jellyBell, jellyTent);

    // ================= 위 80m+ : 꽃구름 발판 · 큰 해파리 · 유령선 · 수면 배 =================
    for (int i = 0; i < 14; ++i) {
        float x = rf(-72, 72), z = rf(-72, 72), y = rf(86, 140);
        if (glm::length(glm::vec2(x, z - 50.0f)) < 48.0f) continue;   // 남쪽 위 하늘은 비워 위에서 바닥이 보이게
        flowerCloud(x, y, z, rf(1.2f, 2.2f), petals[i % 5], petals[(i + 2) % 5]);
    }
    for (int i = 0; i < 10; ++i) jelly(rf(-70, 70), rf(88, 150), rf(-70, 70), rf(2.0f, 3.5f), jellyBell, jellyTent);
    {
        float cy = 124, cz = -62;    // 플라잉 더치맨 (x 방향, 세 집 위)
        gHide = mShip; model(mShip, { 0, cy - 5.5f, cz }, SHIP_YAW);
        obox({ 0, cy - 4.0f, cz }, { 34, 3, 5 }, hull);
        obox({ 0, cy - 1.0f, cz }, { 44, 4, 10 }, hull);
        obox({ 0, cy + 1.5f, cz }, { 48, 1, 12 }, planksD);
        obox({ -20, cy + 4.0f, cz }, { 8, 4, 12 }, hull);
        for (float mx : { -8.0f, 10.0f }) {
            obox({ mx, cy + 15.0f, cz }, { 1.0f, 26.0f, 1.0f }, planksD);
            obox({ mx, cy + 16.0f, cz }, { 0.4f, 12, 14 }, ghost, false);
            obox({ mx, cy + 23.0f, cz }, { 1.0f, 0.6f, 16 }, planksD);
        }
        gHide = false;
        bo::light({ 0, cy + 8, cz }, sea(0.5f, 1.2f, 0.6f), 35.0f);
    }
    for (const glm::vec3& p : { glm::vec3(-50, 170, -30), glm::vec3(40, 170, 55), glm::vec3(55, 170, -50), glm::vec3(-45, 170, 50) }) {
        bo::box(p, { 14, 3, 6 }, boatW);
        bo::box(p + glm::vec3(0, -2.0f, 0), { 10, 1.5f, 3 }, boatB);
    }

    // ================= 빛 =================
    for (const glm::vec3& p : { glm::vec3(-40, 50, 40), glm::vec3(40, 55, -40), glm::vec3(0, 70, 0), glm::vec3(-50, 60, -40),
                                glm::vec3(50, 45, 45), glm::vec3(-30, 120, -30), glm::vec3(35, 130, -20), glm::vec3(-20, 140, 45),
                                glm::vec3(0, 30, 40), glm::vec3(65, 46, 2) })
        bo::light(p, sea(1.1f, 0.55f, 0.9f), 34.0f);
    bo::light({ 72, 6, 60 }, sea(0.6f, 1.0f, 0.6f), 30.0f);
    bo::light({ 0, 12, -30 }, sea(0.9f, 0.95f, 1.0f), 40.0f);
    bo::light({ 0, 160, 0 }, sea(0.8f, 0.95f, 1.1f), 70.0f);   // 수면 햇빛
    bubbleSetup();
}

}  // namespace r20

REGISTER_ROOM(RoomDef{ 20, "BIKINI", "rooms/room_20.frag", r20::build, r20::update, r20::draw, STYLE_FLAT });   // 카툰 칠은 room_20.frag 가 다 한다 (엔진 외곽선·톤 보정 없이)
