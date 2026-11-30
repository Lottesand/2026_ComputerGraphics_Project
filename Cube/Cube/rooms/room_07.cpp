// 7번 칸: 끝없는 성 — 사방으로 쌓이고 뒤집히고 옆으로 누운 일본식 목조 방들로 위아래 끝까지 꽉 찬 세로 미궁.
// 포털로 들어오면 가운데 빈 수직 통로(|x|,|z| < 15)를 따라 떨어지며 사방을 본다.
//   탑: 방 모듈을 6~16층 쌓은 기둥(층마다 방향이 바뀌고, 몇 층마다 기와 처마와 회랑, 처마 밑 초롱)
//   떠 있는 방 덩어리: 바로 선 것·거꾸로 매달린 것·옆으로 누운 것, 허공으로 뻗은 계단
//   탑과 탑 사이 회랑 다리, 층과 층을 잇는 계단, 바닥부터 천장까지 긴 기둥, 장지문·후스마 칸막이
//   벽과 천장은 셰이더가 그리는 끝없이 반복되는 목조 외벽(무늬 8), 그 너머 하늘은 붉은 빛띠가 지나는 끝없는 공간(무늬 18)
// 모델(Meshy): room, shoji, balcony, stair, lantern, roof, pillar, fusuma — 같은 모델은 인스턴싱 + 화면 밖 잘라내기
#include "blockout.h"

static const char* DIR = "assets/rooms/07/";
static const float H = ROOM_HALF, TOP = ROOM_HALF * 2.0f;

static const Material FACADE{ glm::vec3(0.32f, 0.16f, 0.08f), 0.2f, 16.0f, 0.01f, 8 };     // 발광 > 0: 그림자 패스에서 빠진다 (해를 가리지 않게)
static const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
static const Material SKYDOME{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 18 };
static Material LANTERN_MAT, WOOD;      // WOOD: 발광 0.002 = 눈엔 안 보이고 그림자 패스만 건너뛴다 (어두운 방이라 해 그림자가 거의 안 보임)

static Mesh sphereMesh;
static void buildMeshes() {
    if (sphereMesh.vao) return;
    std::vector<float> v;
    auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 24; ++j) {
            float t0 = PI * i / 16, t1 = PI * (i + 1) / 16, p0 = 2 * PI * j / 24, p1 = 2 * PI * (j + 1) / 24;
            glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
            pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
            pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
        }
    sphereMesh = uploadMesh(v);
}

static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    if (bo::inPortal(c)) return;
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

// 비워 둘 자리: 가운데 수직 통로(바닥·천장 포털), 벽 포털 앞, 벽 포털에서 가운데 통로까지 이어지는 빈 길
static bool keepClear(glm::vec3 p, float r) {
    if (std::max(fabsf(p.x), fabsf(p.z)) < 15.0f + r) return true;
    for (const glm::vec3& d : FACE_DIRS) {
        if (d.y != 0.0f) continue;
        glm::vec3 portal = ROOM_C + d * (H - 2.0f);
        if (glm::length(p - portal) < 18.0f + r) return true;
        glm::vec3 inner = ROOM_C + d * 15.0f;                   // 포털 → 통로 사이 선분까지 거리
        glm::vec3 ab = inner - portal;
        float t = glm::clamp(glm::dot(p - portal, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        if (glm::length(p - (portal + ab * t)) < 9.0f + r) return true;
    }
    return false;
}

// 놓는 방향: 0 바로, 1 거꾸로(위아래 뒤집힘), 2 옆으로 누움
static glm::mat4 orientM(glm::vec3 p, float yawDeg, int mode, glm::vec3 s) {
    glm::mat4 M = glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0, 1, 0));
    if (mode == 1) M = M * glm::rotate(glm::mat4(1.0f), PI, glm::vec3(1, 0, 0));
    if (mode == 2) M = M * glm::rotate(glm::mat4(1.0f), PI * 0.5f, glm::vec3(0, 0, 1));
    return M * glm::scale(glm::mat4(1.0f), s);
}
static void put(Model* m, glm::vec3 p, float yaw, glm::vec3 s, int mode = 0, bool collide = true, const Material* mat = nullptr) {
    if (!m || keepClear(p, 3.0f * std::min(s.x, s.z))) return;     // 모델 반쯤 크기만큼 여유 (포털·통로에 걸치지 않게)
    addModel(m, orientM(p, yaw, mode, s), mat ? *mat : WOOD, collide);
}

// 계단 모델 + 걸어 오를 수 있는 보이지 않는 발판 (모델은 상자 하나로 막으면 오를 수 없으므로)
static void stairs(Model* stair, glm::vec3 base, float yawDeg, float rise, float run) {
    if (!stair || keepClear(base, 6.0f)) return;
    addModel(stair, orientM(base, yawDeg, 0, glm::vec3(rise / 4.5f)), WOOD, false);
    glm::vec3 dir(sinf(glm::radians(yawDeg)), 0, cosf(glm::radians(yawDeg)));
    int n = std::max(2, (int)(rise / 0.5f));
    for (int i = 0; i < n; ++i) {
        glm::vec3 c = base + dir * (run * ((i + 0.5f) / n - 0.5f)) + glm::vec3(0, rise * (i + 1) / n - 0.25f, 0);
        bool alongX = fabsf(dir.x) > 0.5f;
        hiddenBox(c, alongX ? glm::vec3(run / n, 0.5f, 2.6f) : glm::vec3(2.6f, 0.5f, run / n));
    }
}

static std::vector<glm::vec3> lanternSpots;
static void lantern(Model* lan, glm::vec3 p, float s = 1.6f) {
    if (!lan || keepClear(p, 0.0f)) return;
    addModel(lan, orientM(p, p.x * 7.0f, 0, glm::vec3(s)), LANTERN_MAT, false);
    lanternSpots.push_back(p);
}

static void build() {
    buildMeshes();
    preloadModels(DIR, { "room", "shoji", "balcony", "stair", "lantern", "roof", "pillar", "fusuma" });
    Model* room = loadModel(DIR, "room");
    Model* shoji = loadModel(DIR, "shoji");
    Model* balcony = loadModel(DIR, "balcony");
    Model* stair = loadModel(DIR, "stair");
    Model* lan = loadModel(DIR, "lantern");
    Model* roof = loadModel(DIR, "roof");
    Model* pillar = loadModel(DIR, "pillar");
    Model* fusuma = loadModel(DIR, "fusuma");
    LANTERN_MAT = modelMaterial(glm::vec3(1.0f, 0.85f, 0.7f));
    LANTERN_MAT.emissive = 1.4f;
    lanternSpots.clear();
    WOOD = modelMaterial();
    WOOD.emissive = 0.002f;

    bo::shell({ 0.30f, 0.12f, 0.08f }, { 0.28f, 0.16f, 0.09f });
    std::mt19937 r(7u * 7919u + 11u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };
    auto yaw90 = [&]() { return 90.0f * (float)(r() % 4); };

    // ===== 벽·천장: 끝없이 반복되는 목조 외벽 (셰이더). 면마다 가운데 포털 자리 14m 를 비운 네 조각 =====
    const float h = 7.0f, T = 2.0f;
    for (int f = 0; f < 6; ++f) {
        glm::vec3 d = FACE_DIRS[f];
        if (d.y < -0.5f) continue;                                  // 바닥은 외벽 상자
        glm::vec3 ad = glm::abs(d), c = ROOM_C + d * (H - T * 0.5f);
        int a = ad.x > 0.5f ? 1 : 0, b = ad.z > 0.5f ? 1 : 2;     // 면 위의 두 축
        if (ad.y > 0.5f) { a = 0; b = 2; }
        for (int k = 0; k < 4; ++k) {
            glm::vec3 lo = c - ad * (T * 0.5f), hi = c + ad * (T * 0.5f);
            float lo0 = -H, hi0 = H, lo1 = -H, hi1 = H;
            if (k == 0) hi0 = -h; else if (k == 1) lo0 = h; else { lo0 = -h; hi0 = h; if (k == 2) hi1 = -h; else lo1 = h; }
            lo[a] = ROOM_C[a] + lo0; hi[a] = ROOM_C[a] + hi0;
            lo[b] = ROOM_C[b] + lo1; hi[b] = ROOM_C[b] + hi1;
            addBox((lo + hi) * 0.5f, hi - lo, FACADE);
        }
    }

    // ===== 탑: 방 모듈 쌓기 (모듈 12 x 8 x 12m) =====
    const float MW = 12.0f, MH = 8.0f;
    std::vector<glm::vec3> towerTops;      // (x, 층 높이, z) 다리·계단을 이을 자리
    std::vector<glm::vec2> grid;
    for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4; ++j)
            if (std::max(abs(i), abs(j)) >= 1) grid.push_back({ i * 19.0f, j * 19.0f });
    std::shuffle(grid.begin(), grid.end(), r);
    int towers = 0;
    for (glm::vec2 g : grid) {
        if (towers >= 28) break;
        glm::vec2 c = g + glm::vec2(U(-2, 2), U(-2, 2));
        if (std::max(fabsf(c.x), fabsf(c.y)) < 15.0f + MW * 0.5f + 2.0f) continue;
        ++towers;
        bool hanging = towers % 4 == 0;                 // 넷에 하나는 천장에서 거꾸로 내려온다
        int levels = 9 + (int)(r() % 14);
        float y0 = hanging ? TOP - MH : (r() % 3 == 0 ? U(10, 50) : 0.0f);
        for (int l = 0; l < levels; ++l) {
            float y = hanging ? y0 - l * MH : y0 + l * MH;
            if (y < 0.0f || y > TOP - MH) break;
            glm::vec3 p(c.x + U(-1.5f, 1.5f), y, c.y + U(-1.5f, 1.5f));
            if (keepClear(p + glm::vec3(0, MH * 0.5f, 0), MW * 0.5f)) continue;
            put(room, hanging ? p + glm::vec3(0, MH, 0) : p, yaw90(), glm::vec3(2.0f), hanging ? 1 : 0);
            towerTops.push_back(glm::vec3(c.x, y + (hanging ? 0.0f : 0.0f), c.y));
            if (l % 3 == 2) {           // 처마 네 면 + 처마 밑 초롱
                for (int k = 0; k < 4; ++k) {
                    float a = k * 90.0f;
                    glm::vec3 off(sinf(glm::radians(a)) * (MW * 0.5f + 1.0f), MH + 0.3f, cosf(glm::radians(a)) * (MW * 0.5f + 1.0f));
                    put(roof, p + off - glm::vec3(0, hanging ? MH + 0.6f : 0.0f, 0), a, glm::vec3(2.2f, 1.6f, 1.6f), hanging ? 1 : 0, false);
                    lantern(lan, p + off * 1.12f - glm::vec3(0, hanging ? MH + 2.0f : 2.0f, 0));
                }
            }
            if (l % 4 == 1) {           // 회랑 고리: 방 둘레 네 면 툇마루
                for (int k = 0; k < 4; ++k) {
                    float a = k * 90.0f;
                    glm::vec3 off(sinf(glm::radians(a)) * (MW * 0.5f + 1.6f), 0.0f, cosf(glm::radians(a)) * (MW * 0.5f + 1.6f));
                    put(balcony, p + off, a + 90.0f, glm::vec3(2.2f, 1.0f, 1.2f), 0, true);
                }
            }
        }
    }

    // ===== 벽에 붙어 바닥부터 천장까지 쌓인 방 (벽 포털 자리는 keepClear 가 비워 자연스러운 빈 틈이 된다) =====
    for (const glm::vec3& d : FACE_DIRS) {
        if (d.y != 0.0f) continue;
        glm::vec3 side(d.z, 0.0f, -d.x);
        for (float s = -76.0f; s <= 76.0f; s += 13.0f) {
            float yaw = glm::degrees(atan2f(-d.x, -d.z));          // 방 쪽을 바라본다
            for (float y = 0.0f; y <= TOP - MH; y += MH) {
                if (u(r) < 0.3f) continue;                           // 군데군데 빈 층 (안쪽 외벽이 보이게)
                glm::vec3 p = d * U(79.0f, 81.0f) + side * (s + U(-1.0f, 1.0f)) + glm::vec3(0, y, 0);
                if (keepClear(p + glm::vec3(0, MH * 0.5f, 0), MW * 0.5f)) continue;
                put(room, p, yaw + (r() % 2) * 180.0f, glm::vec3(2.0f));
                if (u(r) < 0.12f) lantern(lan, p - d * 7.5f + glm::vec3(0, MH - 1.5f, 0));
                if (u(r) < 0.08f) put(roof, p - d * 7.0f + glm::vec3(0, MH + 0.3f, 0), yaw, glm::vec3(2.2f, 1.6f, 1.6f), 0, false);
            }
        }
    }

    // ===== 탑 사이 회랑 다리 (같은 높이, 가까운 두 탑) =====
    int bridges = 0;
    for (size_t i = 0; i < towerTops.size() && bridges < 34; ++i)
        for (size_t j = i + 1; j < towerTops.size() && bridges < 34; ++j) {
            glm::vec3 a = towerTops[i], b = towerTops[j];
            if (fabsf(a.y - b.y) > 0.5f || (r() % 3)) continue;
            glm::vec3 dv = b - a;
            bool alongX = fabsf(dv.x) > fabsf(dv.z);
            float L = alongX ? fabsf(dv.x) : fabsf(dv.z);
            if (L < 20.0f || L > 30.0f || (alongX ? fabsf(dv.z) : fabsf(dv.x)) > 6.0f) continue;
            int segs = (int)((L - MW) / 12.0f + 0.999f);
            for (int s = 0; s < segs; ++s) {
                float t = (MW * 0.5f + 6.0f + s * 12.0f) / L;
                glm::vec3 p = a + dv * t;
                put(balcony, p, alongX ? 90.0f : 0.0f, glm::vec3(2.0f, 1.0f, 1.2f), 0, true);
                if (s == segs / 2) lantern(lan, p + glm::vec3(0, 6.0f, 0), 1.4f);
            }
            ++bridges;
        }

    // ===== 떠 있는 방 덩어리 (바로·거꾸로·옆으로) + 허공으로 뻗은 계단 =====
    for (int n = 0, placed = 0; n < 300 && placed < 40; ++n) {
        glm::vec3 p(U(-80, 80), U(14, TOP - 20), U(-80, 80));
        if (keepClear(p, 14.0f)) continue;
        ++placed;
        int mode = r() % 4 == 0 ? 1 : (r() % 2 == 0 ? 2 : 0);       // 옆으로 누운 것은 세로로 길게 쌓인다
        int k = 1 + (int)(r() % (mode == 2 ? 5 : 3));
        for (int i = 0; i < k; ++i) {
            glm::vec3 q = p + glm::vec3(i * (mode == 2 ? 0.0f : MW), mode == 2 ? i * MW : 0.0f, 0);
            put(room, q, yaw90(), glm::vec3(2.0f), mode);
        }
        if (mode != 1) stairs(stair, p + glm::vec3(0, 0, -MW * 0.5f - 4.0f), 180.0f, 8.0f, 8.0f);
        lantern(lan, p + glm::vec3(0, mode == 1 ? -2.0f : MH + 2.5f, MW * 0.5f + 1.0f));
        put(fusuma, p + glm::vec3(MW * 0.5f + 0.6f, mode == 1 ? -MH : 0.0f, 0), 90.0f, glm::vec3(2.0f, 2.6f, 2.0f), mode == 1 ? 1 : 0, true);
    }

    // ===== 층과 층을 잇는 계단 (탑 옆) =====
    for (size_t i = 0; i < towerTops.size(); i += 2) {
        glm::vec3 t = towerTops[i];
        float a = yaw90();
        glm::vec3 off(sinf(glm::radians(a + 90.0f)) * (MW * 0.5f + 5.0f), 0, cosf(glm::radians(a + 90.0f)) * (MW * 0.5f + 5.0f));
        stairs(stair, t + off, a, 8.0f, 9.0f);
    }

    // ===== 바닥부터 천장까지 긴 기둥 (줄을 걸 곳) =====
    for (int n = 0, placed = 0; n < 300 && placed < 70; ++n) {
        glm::vec3 p(U(-84, 84), 0.0f, U(-84, 84));
        if (keepClear(p, 2.0f) || keepClear(glm::vec3(p.x, ROOM_C.y, p.z), 2.0f)) continue;     // 벽 포털 높이에서도 비켜 선다
        ++placed;
        put(pillar, p, yaw90(), glm::vec3(1.6f, TOP / 1.54f, 1.6f), 0, true);     // 구운 기둥 높이 1.54m → 천장까지 늘림
    }

    // ===== 장지문·후스마 칸막이가 허공 여기저기 =====
    for (int n = 0, placed = 0; n < 200 && placed < 36; ++n) {
        glm::vec3 p(U(-82, 82), U(0, TOP - 10), U(-82, 82));
        if (keepClear(p, 8.0f)) continue;
        ++placed;
        put(r() % 2 ? shoji : fusuma, p, yaw90(), glm::vec3(2.0f), r() % 5 == 0 ? 1 : 0, true);
        if (placed % 3 == 0) lantern(lan, p + glm::vec3(0, 7.0f, 0));
    }

    // ===== 바닥: 낮은 방과 초롱 (전투 구역 바깥) =====
    for (int n = 0, placed = 0; n < 100 && placed < 10; ++n) {
        glm::vec3 p(U(-60, 60), 0.0f, U(-60, 60));
        if (std::max(fabsf(p.x), fabsf(p.z)) < 30.0f || keepClear(p, 8.0f)) continue;
        ++placed;
        put(room, p, yaw90(), glm::vec3(2.0f));
    }

    // ===== 빛: 초롱 자리 몇 군데 + 가운데 통로를 따라 =====
    for (size_t i = 0; i < lanternSpots.size(); i += 4) bo::light(lanternSpots[i], glm::vec3(1.0f, 0.55f, 0.25f) * 2.2f, 22.0f);
    for (float y = 15.0f; y < TOP; y += 30.0f) bo::light({ 0.0f, y, 0.0f }, glm::vec3(1.0f, 0.45f, 0.2f) * 1.5f, 40.0f);

    // 같은 모델은 인스턴싱으로
    registerInstanced(&sphereMesh);
    for (Model* m : { room, shoji, balcony, stair, lan, roof, pillar, fusuma })
        if (m) registerInstanced(&m->mesh, m->tex);
}

static float t7 = 0.0f;
static void update(float dt) { t7 += dt; }

static void draw() {
    if (shadowPass) return;
    GLint cur = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
    if ((GLuint)cur == sceneProg) glUniform1f(U(sceneProg, "roomTime"), t7);
    // 열린 방의 하늘 대신: 붉은 빛띠가 지나는 끝없는 공간
    drawMesh(sphereMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), SKYDOME);
}

REGISTER_ROOM(RoomDef{ 7, "ENDLESS CASTLE", "rooms/room_07.frag", build, update, draw, STYLE_REAL });
