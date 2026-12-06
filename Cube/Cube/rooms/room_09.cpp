// 9번 칸: 프루티거 에어로. 네모 없이 둥글게: 부드러운 잔디 언덕(지형 메쉬), 돌길, 동그란 연못, 유리 돔 라운지,
// 생성 모델 건물(곡선 주거탑·후광 첨탑·잔디 지붕 정자·유리 돔 온실·아치 다리·떠 있는 섬), 하늘을 자유롭게 떠다니는 유리 구슬과 열기구.
// 하늘: 열린 방이라 방 전용 하늘 돔 (파란 하늘, 뭉게구름, 지평선의 푸른 유리 빌딩 숲, 해). 셰이더: room_09.frag
// 충돌: 둥근 모양은 보이지 않는 상자로 (언덕 = 0.3m 계단 상자, 건물 = 몸통, 섬·지구본 = 윗면) — 보이는 네모는 없다
#include "blockout.h"
#include <fstream>
#include <set>
#include <tuple>
#include <cstring>

static const char* DIR = "assets/rooms/09/";
static const float H = ROOM_HALF;

// 무늬 번호는 room_09.frag 와 같다
static const Material WHITE{ glm::vec3(0.84f, 0.89f, 0.94f), 0.9f, 96.0f, 0.0f, 15 };
static const Material TERRAIN{ glm::vec3(0.4f, 0.78f, 0.3f), 0.25f, 24.0f, 0.0f, 19 };
static const Material WATER{ glm::vec3(0.15f, 0.55f, 0.95f), 1.0f, 128.0f, 0.0f, 16 };
static const Material TANKGLASS{ glm::vec3(0.4f, 0.9f, 1.0f), 1.0f, 128.0f, 0.0f, 21 };
static const Material TANKBACK{ glm::vec3(0.2f, 0.7f, 0.9f), 0.2f, 16.0f, 0.0f, 17 };
static const Material BUBBLE{ glm::vec3(0.85f, 0.97f, 1.0f), 1.0f, 128.0f, 0.0f, 11 };
static const Material GLOBE{ glm::vec3(0.4f, 0.9f, 0.5f), 1.0f, 128.0f, 0.15f, 13 };
static const Material CLOUD{ glm::vec3(0.97f, 0.99f, 1.0f), 0.2f, 12.0f, 0.25f, 15 };
static const Material SUN = bo::glow({ 1.0f, 0.95f, 0.72f }, 4.0f);
static const Material RINGW = bo::glow({ 0.9f, 0.98f, 1.0f }, 1.8f);
static const Material RINGB = bo::glow({ 0.25f, 0.75f, 1.0f }, 2.2f);
static const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
static const Material SKYDOME{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 18 };
static const Material ORB_COL[4] = { { glm::vec3(0.2f, 0.85f, 1.0f), 1.0f, 128.0f, 0.2f, 20 }, { glm::vec3(0.45f, 0.95f, 0.3f), 1.0f, 128.0f, 0.2f, 20 },
                                     { glm::vec3(0.25f, 0.5f, 1.0f), 1.0f, 128.0f, 0.2f, 20 }, { glm::vec3(0.85f, 0.97f, 1.0f), 1.0f, 128.0f, 0.0f, 11 } };

// ---------------- 지형: 가운데(전투 구역)와 건물 자리는 평평, 그 밖은 둥근 언덕 ----------------
struct Hill { float x, z, r, h; };
static const Hill HILLS[] = { { -40, -30, 20, 8 }, { 38, -38, 17, 7 }, { -36, 38, 17, 7 }, { 8, 74, 16, 6 }, { 80, -18, 13, 6 },
                              { -8, -78, 15, 6 }, { 26, 50, 11, 4 }, { -78, -78, 12, 5 }, { -82, 30, 12, 5 }, { 50, 82, 10, 4 } };
struct Site { float x, z, r; };
static const Site SITES[] = { { 58, 24, 22 }, { -64, -64, 20 }, { 66, 66, 18 }, { 64, -64, 18 }, { -64, 64, 20 }, { -72, 6, 14 }, { 28, -72, 14 }, { 0, 52, 10 } };

static float terrainH(float x, float z) {
    float h = 0.0f;
    for (const Hill& k : HILLS) {
        float d2 = (x - k.x) * (x - k.x) + (z - k.z) * (z - k.z);
        h += k.h * expf(-d2 / (k.r * k.r * 0.5f));
    }
    h += 0.8f * (sinf(x * 0.09f) * cosf(z * 0.07f) + 0.5f * sinf(x * 0.17f + z * 0.13f));   // 잔잔한 기복
    float flat = glm::smoothstep(24.0f, 38.0f, std::max(fabsf(x), fabsf(z)));           // 가운데 전투 구역은 평평
    for (const Site& s : SITES) flat *= glm::smoothstep(s.r, s.r + 10.0f, glm::length(glm::vec2(x - s.x, z - s.z)));
    return std::max(0.0f, h * flat);
}

// ---------------- 코드로 만드는 메쉬 ----------------
static Mesh sphereMesh, torusMesh, terrainMesh, domeMesh, cylMesh, arcMesh;
static void sphereVerts(std::vector<float>& v, int LA, int LO, float thMax, bool (*skip)(float th, float ph)) {
    auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < LA; ++i)
        for (int j = 0; j < LO; ++j) {
            float t0 = thMax * i / LA, t1 = thMax * (i + 1) / LA, p0 = 2 * PI * j / LO, p1 = 2 * PI * (j + 1) / LO;
            if (skip && skip((t0 + t1) * 0.5f, (p0 + p1) * 0.5f)) continue;
            glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
            pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
            pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
        }
}
// 세로 원통 조각: 반지름 1, 높이 0~1, 각도 a0~a1 (안쪽을 향한 법선)
static void cylVerts(std::vector<float>& v, float a0, float a1, int n) {
    for (int i = 0; i < n; ++i) {
        float u0 = a0 + (a1 - a0) * i / n, u1 = a0 + (a1 - a0) * (i + 1) / n;
        glm::vec3 p0(cosf(u0), 0, sinf(u0)), p1(cosf(u1), 0, sinf(u1));
        glm::vec3 n0 = -p0, n1 = -p1;
        pushVert(v, p0, n0); pushVert(v, p1, n1); pushVert(v, p1 + glm::vec3(0, 1, 0), n1);
        pushVert(v, p0, n0); pushVert(v, p1 + glm::vec3(0, 1, 0), n1); pushVert(v, p0 + glm::vec3(0, 1, 0), n0);
    }
}
static bool domeOpening(float th, float ph) { return cosf(ph) < -0.78f && th > 0.75f; }     // -x 쪽 아래를 입구로 비움

static void buildMeshes() {
    if (sphereMesh.vao) return;
    std::vector<float> v;
    sphereVerts(v, 18, 32, PI, nullptr);
    sphereMesh = uploadMesh(v);
    v.clear();
    sphereVerts(v, 12, 40, PI * 0.5f, domeOpening);
    domeMesh = uploadMesh(v);
    v.clear();
    cylVerts(v, 0.0f, 2.0f * PI, 32);
    cylMesh = uploadMesh(v);
    v.clear();
    cylVerts(v, -0.95f, 0.95f, 24);      // 라운지 수족관 벽 (+x 쪽 곡면)
    arcMesh = uploadMesh(v);
    v.clear();
    const int SA = 64, SB = 10;
    const float tube = 0.045f;
    auto T = [&](int i, int j, glm::vec3& n) {
        float a = 2 * PI * i / SA, b = 2 * PI * j / SB;
        glm::vec3 ring(cosf(a), 0, sinf(a));
        n = ring * cosf(b) + glm::vec3(0, sinf(b), 0);
        return ring + n * tube;
    };
    for (int i = 0; i < SA; ++i)
        for (int j = 0; j < SB; ++j) {
            glm::vec3 na, nb, nc, nd;
            glm::vec3 a = T(i, j, na), b = T(i + 1, j, nb), c = T(i + 1, j + 1, nc), d = T(i, j + 1, nd);
            pushVert(v, a, na); pushVert(v, c, nc); pushVert(v, b, nb);
            pushVert(v, a, na); pushVert(v, d, nd); pushVert(v, c, nc);
        }
    torusMesh = uploadMesh(v);
    v.clear();
    // 지형: 2.5m 격자, 부드러운 법선. 바닥 상자보다 2cm 위
    const float S = 2.5f;
    const int N = (int)(2.0f * H / S);
    auto at = [&](int i, int j) { float x = -H + i * S, z = -H + j * S; return glm::vec3(x, terrainH(x, z) + 0.02f, z); };
    auto nrm = [&](int i, int j) {
        float x = -H + i * S, z = -H + j * S;
        return glm::normalize(glm::vec3(terrainH(x - 1, z) - terrainH(x + 1, z), 2.0f, terrainH(x, z - 1) - terrainH(x, z + 1)));
    };
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
            glm::vec3 a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
            pushVert(v, a, nrm(i, j)); pushVert(v, c, nrm(i + 1, j + 1)); pushVert(v, b, nrm(i + 1, j));
            pushVert(v, a, nrm(i, j)); pushVert(v, d, nrm(i, j + 1)); pushVert(v, c, nrm(i + 1, j + 1));
        }
    terrainMesh = uploadMesh(v);
}

// ---------------- 움직이는 것들 ----------------
// 구슬: base + amp * sin(freq * t + phase). amp·freq·phase 를 축마다 달리 줘서 위아래·옆·대각선·원·8자 궤도
struct Orb { glm::vec3 base, amp, freq, phase; float r; int mat; };
// 열기구: 건물과 겹치지 않는 둥근 항로를 돈다 (반지름 r, 높이 y 에서 위아래로 bob 만큼 출렁)
struct Balloon { float r, y, speed, phase, bob, yaw0; };
struct Ring { glm::vec3 c; float r; bool blue; };
struct Ball { glm::vec3 c; float r; };
static std::vector<Orb> orbs;
static std::vector<Balloon> balloons;
static std::vector<Ring> rings;
static std::vector<Ball> clouds, staticBubbles;
static Model* mBalloon;
static const glm::vec3 GLOBE_C(42.0f, 112.0f, -32.0f), SUN_C(-62.0f, 160.0f, -62.0f), BIG_BUBBLE(-40.0f, 120.0f, -30.0f);
static const float GLOBE_R = 12.0f;
static const glm::vec3 LC(58.0f, 0.0f, 24.0f);      // 라운지 돔 가운데
static const float LR = 16.0f, LH = 11.0f;

static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    if (bo::inPortal(c)) return;
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    localBoxes.push_back(b);
}
static glm::mat4 place(glm::vec3 p, float yawDeg, glm::vec3 s) {
    return glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), s);
}
static void model(Model* m, glm::vec3 p, float yaw, glm::vec3 s, bool collide = false) {
    if (m) addModel(m, place(p, yaw, s), modelMaterial(), collide);
}
static glm::vec3 onGround(float x, float z) { return { x, terrainH(x, z), z }; }

// ---------------- 모델 모양대로 충돌 (뚫고 지나가지 않게) ----------------
// 구운 .mesh 의 삼각형 표면에 0.7m 간격으로 점을 찍고, 놓인 자리에서 2m 칸에 들어가는 칸마다 보이지 않는 상자.
// 같은 줄(x)로 이어진 칸은 상자 하나로 합친다. 껍데기만 막히므로 속이 빈 모델은 안으로 들어갈 수도 있다
static std::map<std::string, std::vector<glm::vec3>> surfPts;
static const std::vector<glm::vec3>& surfacePoints(const std::string& name) {
    auto it = surfPts.find(name);
    if (it != surfPts.end()) return it->second;
    std::vector<glm::vec3>& pts = surfPts[name];
    std::ifstream f(std::string(DIR) + name + ".mesh", std::ios::binary);
    char tag[4] = {};
    uint32_t nv = 0, ni = 0;
    if (!f.read(tag, 4) || std::memcmp(tag, "CUBM", 4) != 0) return pts;
    f.read((char*)&nv, 4);
    f.read((char*)&ni, 4);
    std::vector<float> v((size_t)nv * 8);
    std::vector<uint32_t> idx(ni);
    f.read((char*)v.data(), v.size() * 4);
    f.read((char*)idx.data(), idx.size() * 4);
    if (!f) { pts.clear(); return pts; }
    auto P = [&](uint32_t i) { return glm::vec3(v[i * 8], v[i * 8 + 1], v[i * 8 + 2]); };
    for (size_t t = 0; t + 2 < idx.size(); t += 3) {
        if (idx[t] >= nv || idx[t + 1] >= nv || idx[t + 2] >= nv) continue;
        glm::vec3 a = P(idx[t]), b = P(idx[t + 1]), c = P(idx[t + 2]);
        int n = std::max(1, (int)ceilf(std::max({ glm::length(b - a), glm::length(c - a), glm::length(c - b) }) / 0.7f));
        for (int i = 0; i <= n; ++i)
            for (int j = 0; j <= n - i; ++j) pts.push_back(a + (b - a) * ((float)i / n) + (c - a) * ((float)j / n));
    }
    return pts;
}
// fill: 줄(y, z)마다 처음 칸부터 끝 칸까지 꽉 채운다 → 속이 빈 곳에 갇히지 않는다 (아치처럼 밑으로 지나가야 하는 것은 false)
static void solidModel(const std::string& name, const glm::mat4& M, bool fill, float vox = 2.0f) {
    std::vector<std::tuple<int, int, int>> cells;     // (y, z, x) 로 정렬하면 x 로 이어진 칸이 붙어 나온다
    const std::vector<glm::vec3>& pts = surfacePoints(name);
    cells.reserve(pts.size());
    for (const glm::vec3& p : pts) {
        glm::vec3 q = glm::vec3(M * glm::vec4(p, 1.0f));
        cells.push_back({ (int)floorf(q.y / vox), (int)floorf(q.z / vox), (int)floorf(q.x / vox) });
    }
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    size_t i = 0;
    while (i < cells.size()) {
        auto [y, z, x0] = cells[i];
        int x1 = x0;
        size_t j = i + 1;
        if (fill) {
            while (j < cells.size() && std::get<0>(cells[j]) == y && std::get<1>(cells[j]) == z) x1 = std::get<2>(cells[j++]);
        } else {
            while (j < cells.size() && std::get<0>(cells[j]) == y && std::get<1>(cells[j]) == z && std::get<2>(cells[j]) == x1 + 1) { ++x1; ++j; }
        }
        hiddenBox({ (x0 + x1 + 1) * 0.5f * vox, (y + 0.5f) * vox, (z + 0.5f) * vox }, { (x1 - x0 + 1) * vox, vox, vox });
        i = j;
    }
}
static void building(Model* m, const char* name, glm::vec3 p, float yaw, glm::vec3 s, bool fill = true) {
    if (!m) return;
    glm::mat4 M = place(p, yaw, s);
    addModel(m, M, modelMaterial(), false);
    solidModel(name, M, fill);
}

// 움직이는 것(구슬·열기구·돌고래)에 줄을 걸 수 있게: 보이지 않는 상자에 번호표(재질 texScale)를 달고, 매 프레임 그 자리로 옮긴다
static const float TAG = 1000.0f;
static void movingBox(int id, glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    b.moving = true;
    b.mat.texScale = TAG + (float)id;
    localBoxes.push_back(b);
}

// 언덕 충돌: 2.5m 칸마다 높이를 0.3m 단위로 잘라 보이지 않는 계단 상자 (x 방향으로 같은 높이는 하나로 합침)
static void terrainCollision() {
    const float S = 2.5f, Q = 0.3f;
    const int N = (int)(2.0f * H / S);
    for (int j = 0; j < N; ++j) {
        float z = -H + (j + 0.5f) * S;
        int runStart = -1;
        float runH = 0.0f;
        for (int i = 0; i <= N; ++i) {
            float q = 0.0f;
            if (i < N) {
                float x = -H + (i + 0.5f) * S;
                q = floorf(terrainH(x, z) / Q + 0.5f) * Q;
            }
            if (i < N && runStart >= 0 && fabsf(q - runH) < 1e-4f) continue;
            if (runStart >= 0 && runH > 0.01f) {
                float x0 = -H + runStart * S, x1 = -H + i * S;
                hiddenBox({ (x0 + x1) * 0.5f, runH * 0.5f, z }, { x1 - x0, runH, S });
            }
            runStart = i;
            runH = q;
        }
    }
}

// ---------------- 유리 돔 라운지 ----------------
static void lounge(Model* sofa, Model* table, Model* monstera, Model* kelp, Model* desk, Model* egg) {
    // 돔 벽 충돌: 입구(-x) 를 뺀 둘레 + 지붕 위 (올라설 수 있다)
    for (int k = 0; k < 24; ++k) {
        float a = k * 2.0f * PI / 24.0f;
        if (cosf(a) < -0.7f) continue;
        hiddenBox(LC + glm::vec3(cosf(a) * (LR - 0.6f), 3.5f, sinf(a) * (LR - 0.6f)), { 3.6f, 7.0f, 3.6f });
    }
    hiddenBox(LC + glm::vec3(0, LH - 0.6f, 0), { 12.0f, 1.2f, 12.0f });
    // 수족관 곡면 벽 (+x 쪽 안): 물속 뒷벽 + 해초 + 디더 유리, 충돌은 유리 자리
    for (int i = 0; i < 9; ++i) {
        float a = -0.85f + 1.7f * i / 8.0f;
        model(kelp, LC + glm::vec3(cosf(a) * 13.9f, 1.0f, sinf(a) * 13.9f), i * 47.0f, glm::vec3(0.9f, 2.0f + 0.3f * (i % 3), 0.9f));
    }
    // 둥근 원통 수조 + 해초
    glm::vec3 tank = LC + glm::vec3(-6.0f, 0.0f, 8.5f);
    model(kelp, tank + glm::vec3(0.8f, 0.6f, 0.0f), 10.0f, glm::vec3(0.8f, 2.4f, 0.8f));
    model(kelp, tank + glm::vec3(-0.8f, 0.6f, 0.4f), 130.0f, glm::vec3(0.7f, 2.0f, 0.7f));
    hiddenBox(tank + glm::vec3(0, 5.0f, 0), { 4.6f, 10.0f, 4.6f });
    // 가구: 둥근 소파 둘 + 탁자, 알 의자, 화분, 안내 데스크
    model(sofa, LC + glm::vec3(1.0f, 0.05f, -4.5f), 180.0f, glm::vec3(1.3f), true);
    model(sofa, LC + glm::vec3(1.0f, 0.05f, 5.0f), 0.0f, glm::vec3(1.3f), true);
    model(table, LC + glm::vec3(1.0f, 0.05f, 0.3f), 0.0f, glm::vec3(1.4f), true);
    model(egg, LC + glm::vec3(-6.0f, 0.05f, -9.0f), 40.0f, glm::vec3(1.1f), true);
    model(egg, LC + glm::vec3(7.0f, 0.05f, -8.0f), 300.0f, glm::vec3(1.1f), true);
    model(egg, LC + glm::vec3(8.0f, 0.05f, 6.5f), 230.0f, glm::vec3(1.1f), true);
    for (glm::vec3 p : { glm::vec3(-11.0f, 0, -6.5f), glm::vec3(-11.0f, 0, 6.5f), glm::vec3(4.5f, 0, -11.5f), glm::vec3(4.5f, 0, 11.5f), glm::vec3(-3.0f, 0, -12.0f) })
        model(monstera, LC + p + glm::vec3(0, 0.05f, 0), p.x * 13.0f + p.z, glm::vec3(1.5f));
    model(desk, LC + glm::vec3(-9.5f, 0.05f, 0.0f), 0.0f, glm::vec3(0.9f), true);
    for (Ring r : { Ring{ LC + glm::vec3(1.0f, 8.4f, 0.0f), 3.4f, false }, Ring{ LC + glm::vec3(1.5f, 7.7f, 0.4f), 2.4f, true },
                    Ring{ LC + glm::vec3(0.6f, 7.1f, -0.4f), 1.6f, false }, Ring{ LC + glm::vec3(-6.0f, 7.8f, -6.0f), 2.0f, true } })
        rings.push_back(r);
    for (glm::vec4 b : { glm::vec4(6, 6.5f, -6, 0.7f), glm::vec4(4.5f, 5.0f, -7.5f, 0.35f), glm::vec4(-2, 5.5f, 8, 0.55f), glm::vec4(9, 7.5f, 2, 0.9f) })
    {
        staticBubbles.push_back({ LC + glm::vec3(b), b.w });
        hiddenBox(LC + glm::vec3(b), glm::vec3(b.w * 1.5f));
    }
    bo::light(LC + glm::vec3(1.0f, 8.0f, 0.0f), glm::vec3(0.85f, 0.97f, 1.0f) * 2.0f, 16.0f);
    bo::light(LC + glm::vec3(11.0f, 5.0f, 0.0f), glm::vec3(0.3f, 0.85f, 1.0f) * 1.8f, 14.0f);
    bo::light(tank + glm::vec3(0, 5.0f, 0), glm::vec3(0.3f, 0.85f, 1.0f) * 1.4f, 9.0f);
}

// ---------------- 가운데 아쿠아 타워: 높이 150m 유리 원통, 속이 빈 아트리움 ----------------
// 층(12m 마다)은 가운데가 뚫린 고리 바닥, 안쪽 가장자리엔 빛나는 청록 고리. 물방울이 오르는 수족관 기둥 넷,
// 바람으로 띄워 올리는 유리 리프트(+x 쪽, 층마다 옆으로 내리면 된다), 아트리움을 헤엄치는 유리 돌고래, 가운데 매달린 구슬 샹들리에
static float t9 = 0.0f;     // 방 시간 (움직이는 것들)
static const float TR = 20.0f, TH = 150.0f, TIN = 9.5f, LIFT_GAP = 0.3f;
static const glm::vec3 LIFT(14.5f, 0.0f, 0.0f);
static Mesh annulusMesh, capMesh, curtainMesh;
// 문: 동서남북 네 곳. 1층은 바닥~7m, 위층은 층마다 바닥~6m 가 뚫려 밖으로 나가 줄을 걸 수 있다
static const float DOOR_HALF = 0.07f;      // 유리 구멍 반폭(라디안, 약 1.4m). 충돌 틈(약 1.43m)과 맞춘다
static bool doorBand(float y0, float y1);   // 아래에서 정의 (floorY 다음)
static bool nearDoorAngle(float a, float half) { return fabsf(remainderf(a, PI * 0.5f)) < half; }
static Model* mDolphin;
static const Material GLASSWALL{ glm::vec3(0.35f, 0.7f, 1.0f), 1.0f, 128.0f, 0.0f, 22 };
static const Material ATRIUM{ glm::vec3(0.5f, 0.66f, 0.86f), 0.7f, 96.0f, 0.0f, 15 };       // 아트리움 바닥: 옅은 파랑 (흰색은 눈부시게 날아간다)
static const Material ATRIUM_UNDER{ glm::vec3(0.16f, 0.3f, 0.55f), 0.3f, 32.0f, 0.0f, 0 };   // 층 바닥 아랫면
static const Material LIFTGLASS{ glm::vec3(0.5f, 0.9f, 1.0f), 1.0f, 128.0f, 0.0f, 21 };
static float floorY(int k) { return 16.0f + 12.0f * k; }
static const int FLOORS = 11;
// 문 높이 구간들: [0,7], [층, 층+6]
static std::vector<glm::vec2> doorRanges() {
    std::vector<glm::vec2> r{ { 0.0f, 7.0f } };
    for (int k = 0; k < FLOORS; ++k) r.push_back({ floorY(k), floorY(k) + 6.0f });
    return r;
}
static bool doorBand(float y0, float y1) {
    for (glm::vec2 d : doorRanges()) if (y0 >= d.x - 0.01f && y1 <= d.y + 0.01f) return true;
    return false;
}

static void buildTowerMeshes() {
    if (annulusMesh.vao) return;
    std::vector<float> v;
    const int S = 96;
    const float a0 = LIFT_GAP, a1 = 2.0f * PI - LIFT_GAP, ro = TR - 0.4f;
    for (int i = 0; i < S; ++i) {
        float u0 = a0 + (a1 - a0) * i / S, u1 = a0 + (a1 - a0) * (i + 1) / S;
        glm::vec3 i0(cosf(u0) * TIN, 0, sinf(u0) * TIN), i1(cosf(u1) * TIN, 0, sinf(u1) * TIN);
        glm::vec3 o0(cosf(u0) * ro, 0, sinf(u0) * ro), o1(cosf(u1) * ro, 0, sinf(u1) * ro);
        glm::vec3 up(0, 1, 0);
        pushVert(v, i0, up); pushVert(v, o1, up); pushVert(v, o0, up);
        pushVert(v, i0, up); pushVert(v, i1, up); pushVert(v, o1, up);
    }
    annulusMesh = uploadMesh(v);
    v.clear();
    sphereVerts(v, 10, 40, PI * 0.5f, nullptr);
    capMesh = uploadMesh(v);
    v.clear();
    // 유리 외벽: 문 자리를 비운 원통 (단위 m, 높이 구간은 문 경계에서 끊는다)
    std::vector<float> ys{ 0.0f, TH };
    for (glm::vec2 d : doorRanges()) { ys.push_back(d.x); ys.push_back(d.y); }
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    const int AS = 160;
    for (int i = 0; i < AS; ++i) {
        float u0 = 2.0f * PI * i / AS, u1 = 2.0f * PI * (i + 1) / AS;
        bool doorCol = nearDoorAngle((u0 + u1) * 0.5f, DOOR_HALF);
        glm::vec3 p0(cosf(u0) * TR, 0, sinf(u0) * TR), p1(cosf(u1) * TR, 0, sinf(u1) * TR);
        glm::vec3 n0 = -glm::normalize(p0), n1 = -glm::normalize(p1);
        for (size_t b = 0; b + 1 < ys.size(); ++b) {
            if (doorCol && doorBand(ys[b], ys[b + 1])) continue;
            glm::vec3 y0(0, ys[b], 0), y1(0, ys[b + 1], 0);
            pushVert(v, p0 + y0, n0); pushVert(v, p1 + y0, n1); pushVert(v, p1 + y1, n1);
            pushVert(v, p0 + y0, n0); pushVert(v, p1 + y1, n1); pushVert(v, p0 + y1, n0);
        }
    }
    curtainMesh = uploadMesh(v);
}

static void ringBoxes(float y, float thick, bool gap) {
    for (float r : { 12.2f, 17.0f })
        for (int s = 0; s < 30; ++s) {
            float a = s * 2.0f * PI / 30.0f, w = a > PI ? a - 2.0f * PI : a;
            if (gap && fabsf(w) < LIFT_GAP + 0.05f) continue;
            hiddenBox({ cosf(a) * r, y - thick * 0.5f, sinf(a) * r }, { 5.2f, thick, 5.2f });
        }
}

static void atriumTower(Model* tree, Model* bench, Model* monstera) {
    buildTowerMeshes();
    // 바깥 벽: 동서남북 네 곳은 아래 7m 를 비워 문
    for (int s = 0; s < 40; ++s) {
        float a = s * 2.0f * PI / 40.0f;
        glm::vec3 c(cosf(a) * TR, 0, sinf(a) * TR);
        if (!nearDoorAngle(a, 0.05f)) { hiddenBox(c + glm::vec3(0, TH * 0.5f, 0), { 3.4f, TH, 3.4f }); continue; }
        // 문 칸: 문 높이 구간 사이만 막는다
        float y = 0.0f;
        for (glm::vec2 d : doorRanges()) {
            if (d.x > y + 0.01f) hiddenBox(c + glm::vec3(0, (y + d.x) * 0.5f, 0), { 3.4f, d.x - y, 3.4f });
            y = d.y;
        }
        hiddenBox(c + glm::vec3(0, (y + TH) * 0.5f, 0), { 3.4f, TH - y, 3.4f });
    }
    for (int k = 0; k < FLOORS; ++k) ringBoxes(floorY(k), 0.6f, true);
    ringBoxes(TH, 1.0f, false);
    for (int t = 0; t < 4; ++t) {      // 수족관 기둥
        float a = PI * 0.25f + t * PI * 0.5f;
        hiddenBox({ cosf(a) * 14.5f, 32.0f, sinf(a) * 14.5f }, { 4.4f, 64.0f, 4.4f });
    }
    // 가운데 매달린 구슬 샹들리에 (줄을 걸 수 있다)
    for (int i = 0; i < 9; ++i) {
        glm::vec3 c(cosf(i * 2.4f) * (i % 3) * 2.2f, 74.0f + i * 2.6f, sinf(i * 2.4f) * (i % 3) * 2.2f);
        staticBubbles.push_back({ c, 1.0f + 0.25f * (i % 3) });
        hiddenBox(c, glm::vec3(2.2f));
    }
    // 층마다 화분 나무·몬스테라·벤치 (리프트 자리 피함)
    for (int k = -1; k < FLOORS; ++k) {
        float y = k < 0 ? 0.0f : floorY(k);
        for (int j = 0; j < 3; ++j) {
            float a = 0.9f + k * 0.8f + j * 2.094f;
            glm::vec3 p(cosf(a) * 16.8f, y, sinf(a) * 16.8f);
            if (j == 0) {
                model(tree, p, a * 50.0f, glm::vec3(0.32f));
            } else if (j == 1) {
                model(monstera, p, a * 40.0f, glm::vec3(2.0f));
            } else {
                model(bench, p, glm::degrees(-a) + 90.0f, glm::vec3(1.2f), true);
            }
        }
    }
    for (int k = 0; k < FLOORS; k += 2)
        bo::light({ 0.0f, floorY(k) + 4.0f, 0.0f }, glm::vec3(0.3f, 0.85f, 1.0f) * 1.8f, 24.0f);
    bo::light({ 0.0f, 6.0f, 0.0f }, glm::vec3(0.6f, 0.95f, 1.0f) * 2.0f, 26.0f);
    bo::light(LIFT + glm::vec3(0, 20, 0), glm::vec3(0.3f, 0.8f, 1.0f) * 1.5f, 14.0f);
}

static glm::vec3 dolphinPos(int i, float& yaw) {
    float a = t9 * (0.32f + 0.06f * i) + i * 2.1f, r = 6.0f + 1.5f * i;
    yaw = glm::degrees(-a) + (i % 2 ? 180.0f : 0.0f);
    if (i % 2) a = -a;
    return { cosf(a) * r, 34.0f + i * 28.0f + sinf(t9 * 0.8f + i) * 4.0f, sinf(a) * r };
}

static void drawTower(const glm::mat4& W) {
    auto T = [&](glm::vec3 p, glm::vec3 s) { return W * glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), s); };
    drawMesh(curtainMesh, W, GLASSWALL);
    // 문틀: 문 양옆의 빛나는 청록 기둥 (어디로 나가는지 보이게)
    for (int q = 0; q < 4; ++q)
        for (glm::vec2 d : doorRanges())
            for (float s : { -1.0f, 1.0f }) {
                float a = q * PI * 0.5f + s * (DOOR_HALF + 0.01f);
                drawMesh(cylMesh, T({ cosf(a) * TR, d.x, sinf(a) * TR }, { 0.2f, d.y - d.x, 0.2f }), RINGB);
            }
    drawMesh(capMesh, T({ 0, TH, 0 }, { TR, 16.0f, TR }), GLASSWALL);
    drawMesh(diskMesh, W * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.05f, 0)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(TR)), ATRIUM);
    drawMesh(diskMesh, W * glm::translate(glm::mat4(1.0f), glm::vec3(0, TH, 0)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(TR)), WHITE);
    drawMesh(cylMesh, T({ 0, TH + 14.0f, 0 }, { 0.6f, 12.0f, 0.6f }), WHITE);
    for (int k = 0; k < FLOORS; ++k) {
        float y = floorY(k);
        drawMesh(annulusMesh, T({ 0, y, 0 }, glm::vec3(1.0f)), ATRIUM);
        drawMesh(annulusMesh, T({ 0, y - 0.6f, 0 }, { 1.0f, -1.0f, 1.0f }), ATRIUM_UNDER);    // 뒤집어 아래를 향하게
        drawMesh(torusMesh, T({ 0, y, 0 }, glm::vec3(TIN)), RINGB);                  // 안쪽 가장자리 빛 고리
        drawMesh(torusMesh, T({ 0, y, 0 }, glm::vec3(TR + 0.2f)), WHITE);            // 바깥 흰 띠
        drawMesh(cylMesh, T({ 0, y, 0 }, { TIN, 1.1f, TIN }), LIFTGLASS);           // 안쪽 유리 난간
    }
    for (int t = 0; t < 4; ++t) {      // 수족관 기둥 + 오르는 물방울
        float a = PI * 0.25f + t * PI * 0.5f;
        glm::vec3 c(cosf(a) * 14.5f, 0, sinf(a) * 14.5f);
        drawMesh(cylMesh, T(c, { 2.4f, 64.0f, 2.4f }), TANKGLASS);
        drawMesh(cylMesh, T(c, { 2.7f, 1.0f, 2.7f }), WHITE);
        drawMesh(cylMesh, T(c + glm::vec3(0, 63.5f, 0), { 2.7f, 1.0f, 2.7f }), WHITE);
        drawMesh(torusMesh, T(c + glm::vec3(0, 32.0f, 0), glm::vec3(2.6f)), RINGW);
        for (int b = 0; b < 10; ++b) {
            float y = fmodf(t9 * (2.0f + 0.3f * b) + b * 6.7f + t * 3.1f, 63.0f);
            glm::vec3 p = c + glm::vec3(cosf(b * 2.3f + y * 0.3f) * 1.2f, y + 0.5f, sinf(b * 1.7f + y * 0.3f) * 1.2f);
            drawMesh(sphereMesh, T(p, glm::vec3(0.15f + 0.05f * (b % 3))), BUBBLE);
        }
    }
    drawMesh(cylMesh, T(LIFT, { 2.6f, TH, 2.6f }), LIFTGLASS);     // 바람 리프트
    for (int b = 0; b < 24; ++b) {
        float y = fmodf(t9 * 9.0f + b * 6.25f, TH);
        drawMesh(sphereMesh, T(LIFT + glm::vec3(cosf(b * 2.1f) * 1.3f, y, sinf(b * 1.3f) * 1.3f), glm::vec3(0.22f)), BUBBLE);
    }
    if (mDolphin)
        for (int i = 0; i < 3; ++i) {
            float yaw;
            glm::vec3 p = dolphinPos(i, yaw);
            static const glm::vec3 tint[3] = { { 0.55f, 1.0f, 0.5f }, { 0.85f, 0.95f, 1.0f }, { 0.4f, 0.7f, 1.0f } };
            drawModel(mDolphin, W * place(p, yaw, glm::vec3(2.0f)), modelMaterial(tint[i]));
        }
}

static void build() {
    buildMeshes();
    preloadModels(DIR, { "dolphin", "sofa", "table", "monstera", "kelp", "tree", "desk", "eggchair", "tower", "spire", "pavilion",
                         "greenhouse", "arch", "island", "bench", "lamp", "balloon" });
    mDolphin = loadModel(DIR, "dolphin");
    bo::shell({ 0.55f, 0.80f, 0.98f }, { 0.35f, 0.75f, 0.30f });
    std::mt19937 r(9u * 7919u + 3u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };
    orbs.clear(); balloons.clear(); rings.clear(); clouds.clear(); staticBubbles.clear();

    Model* sofa = loadModel(DIR, "sofa");
    Model* table = loadModel(DIR, "table");
    Model* monstera = loadModel(DIR, "monstera");
    Model* kelp = loadModel(DIR, "kelp");
    Model* tree = loadModel(DIR, "tree");
    Model* desk = loadModel(DIR, "desk");
    Model* egg = loadModel(DIR, "eggchair");
    Model* tall = loadModel(DIR, "tower");
    Model* spire = loadModel(DIR, "spire");
    Model* pavilion = loadModel(DIR, "pavilion");
    Model* greenhouse = loadModel(DIR, "greenhouse");
    Model* arch = loadModel(DIR, "arch");
    Model* island = loadModel(DIR, "island");
    Model* bench = loadModel(DIR, "bench");
    Model* lamp = loadModel(DIR, "lamp");
    mBalloon = loadModel(DIR, "balloon");
    terrainCollision();

    // ===== 생성 모델 건물: 모양대로 충돌 (줄을 걸 수 있고, 뚫고 지나가지 않는다) =====
    building(tall, "tower", onGround(-64, -64), 45.0f, glm::vec3(1.0f));
    building(tall, "tower", onGround(66, 66), 225.0f, glm::vec3(0.85f));
    building(tall, "tower", onGround(-84, -20), 100.0f, glm::vec3(0.6f));
    building(spire, "spire", onGround(64, -64), 200.0f, glm::vec3(1.0f), false);   // 후광 고리 안을 꽉 채우지 않게
    building(spire, "spire", onGround(-20, 84), 30.0f, glm::vec3(0.7f), false);
    building(pavilion, "pavilion", onGround(-64, 64), 0.0f, glm::vec3(1.0f));
    building(greenhouse, "greenhouse", onGround(-72, 6), 60.0f, glm::vec3(1.0f));
    building(greenhouse, "greenhouse", onGround(28, -72), 200.0f, glm::vec3(0.8f));
    building(arch, "arch", onGround(0, 56), 0.0f, glm::vec3(1.0f), false);  // 연못 위를 건너는 아치 다리 (밑으로 지나갈 수 있게 채우지 않음)
    // 떠 있는 섬: 중간 높이
    for (glm::vec4 p : { glm::vec4(-36, 46, -26, 1.0f), glm::vec4(36, 58, 34, 0.8f), glm::vec4(-14, 74, -48, 1.2f), glm::vec4(48, 82, -20, 0.9f),
                         glm::vec4(-54, 66, 26, 0.9f), glm::vec4(10, 92, 46, 1.1f), glm::vec4(-50, 98, -52, 0.8f) })
        building(island, "island", glm::vec3(p), p.x * 3.0f, glm::vec3(p.w));

    atriumTower(tree, bench, monstera);

    lounge(sofa, table, monstera, kelp, desk, egg);

    // ===== 나무, 벤치, 가로등 (언덕 위 높이에 맞춰) =====
    for (int n = 0, placed = 0; n < 300 && placed < 34; ++n) {
        float x = U(-86, 86), z = U(-86, 86);
        if (std::max(fabsf(x), fabsf(z)) < 30.0f) continue;
        bool nearSite = false;
        for (const Site& s : SITES) nearSite |= glm::length(glm::vec2(x - s.x, z - s.z)) < s.r;
        if (nearSite) continue;
        float s = U(0.65f, 1.25f);
        model(tree, onGround(x, z) - glm::vec3(0, 0.3f, 0), U(0, 360), glm::vec3(s));
        hiddenBox(onGround(x, z) + glm::vec3(0, 1.5f * s, 0), { 0.8f * s, 3.0f * s, 0.8f * s });
        hiddenBox(onGround(x, z) + glm::vec3(0, 6.5f * s, 0), { 5.0f * s, 4.0f * s, 5.0f * s });     // 나무 꼭대기: 줄 걸기
        ++placed;
    }
    for (int k = 0; k < 10; ++k) {      // 가운데 원형 길 둘레
        float a = k * 2.0f * PI / 10.0f + 0.3f;
        glm::vec3 p(cosf(a) * 38.0f, 0, sinf(a) * 38.0f);
        p.y = terrainH(p.x, p.z);
        if (k % 2 == 0) model(lamp, p * glm::vec3(1.06f, 1, 1.06f), glm::degrees(-a), glm::vec3(1.0f), true);
        else model(bench, p * glm::vec3(1.08f, 1, 1.08f), glm::degrees(-a) + 90.0f, glm::vec3(1.0f), true);
        if (k % 2 == 0) bo::light(p * glm::vec3(1.06f, 1, 1.06f) + glm::vec3(0, 4.2f, 0), glm::vec3(0.6f, 0.95f, 1.0f) * 1.2f, 10.0f);
    }

    // ===== 자유롭게 떠다니는 유리 구슬 =====
    for (int i = 0; i < 46; ++i) {
        Orb o;
        o.base = { U(-70, 70), U(14, 140), U(-70, 70) };
        o.r = i < 10 ? U(2.5f, 5.0f) : U(0.6f, 2.2f);
        o.mat = i % 4;
        float A = U(6, 22), w = 6.2832f / U(8, 22);
        switch (i % 6) {
        case 0: o.amp = { 0, A, 0 }; o.freq = { 0, w, 0 }; o.phase = { 0, U(0, 6.28f), 0 }; break;                      // 위아래
        case 1: o.amp = { A, 0, 0 }; o.freq = { w, 0, 0 }; o.phase = { U(0, 6.28f), 0, 0 }; break;                      // 좌우
        case 2: o.amp = { A, A * 0.6f, 0 }; o.freq = { w, w, 0 }; o.phase = glm::vec3(U(0, 6.28f)); break;             // 대각선
        case 3: o.amp = { A, 0, A }; o.freq = { w, 0, w }; o.phase = { 0, 0, 1.5708f }; break;                          // 원
        case 4: o.amp = { A, A * 0.4f, A * 0.7f }; o.freq = { w, w * 2.0f, w * 1.5f }; o.phase = { 0, 0.7f, 1.3f }; break;   // 8자
        default: o.amp = { 0, A * 0.5f, A }; o.freq = { 0, w * 1.3f, w }; o.phase = { 0, 0.4f, U(0, 6.28f) }; break;   // 앞뒤 + 출렁
        }
        orbs.push_back(o);
    }
    // 지구본 둘레를 도는 작은 구슬
    for (int i = 0; i < 8; ++i) {
        float w = 6.2832f / 14.0f;
        orbs.push_back({ GLOBE_C, glm::vec3(GLOBE_R * 1.9f, 3.0f, GLOBE_R * 1.9f), glm::vec3(w, w * 2.0f, w), glm::vec3(i * 0.785f, i, i * 0.785f + 1.5708f), 1.1f, i % 3 });
    }
    hiddenBox(GLOBE_C, glm::vec3(GLOBE_R * 1.45f));
    // 열기구: 높이와 위치가 제각각 천천히 떠다닌다
    for (int i = 0; i < 8; ++i)
    {
        // 안쪽 항로: 가운데 타워(반지름 20) 바로 바깥, 떠 있는 섬(반지름 44 이상)보다 안쪽. 바깥 항로: 모서리 건물·섬·지구본보다 높이
        bool inner = i < 4;
        balloons.push_back({ inner ? U(27, 31) : U(74, 78), inner ? U(28, 135) : U(110, 126), (i % 2 ? 1.0f : -1.0f) * U(0.05f, 0.09f),
                             U(0, 6.28f), inner ? U(3, 6) : U(2, 3), U(0, 360) });
    }
    // 움직이는 것마다 따라다니는 충돌 상자 (줄을 걸 수 있다)
    for (size_t i = 0; i < orbs.size(); ++i) movingBox((int)i, orbs[i].base, glm::vec3(orbs[i].r * 1.4f));
    for (size_t i = 0; i < balloons.size(); ++i) movingBox(200 + (int)i, glm::vec3(balloons[i].r, balloons[i].y, 0), { 7.0f, 9.0f, 7.0f });
    movingBox(300, BIG_BUBBLE, glm::vec3(36.0f));
    for (int i = 0; i < 3; ++i) movingBox(400 + i, glm::vec3(0, 40, 0), { 3.0f, 2.0f, 3.0f });
    // 구름: 둥근 구 뭉치 (충돌 없음, 천천히 흐른다)
    for (int n = 0; n < 12; ++n) {
        float x = U(-80, 80), z = U(-80, 80), y = U(135, 168), w = U(14, 26);
        clouds.push_back({ { x, y, z }, w * 0.32f });
        clouds.push_back({ { x + w * 0.35f, y - w * 0.05f, z + w * 0.1f }, w * 0.24f });
        clouds.push_back({ { x - w * 0.33f, y - w * 0.08f, z - w * 0.05f }, w * 0.22f });
        clouds.push_back({ { x + w * 0.05f, y + w * 0.16f, z - w * 0.1f }, w * 0.22f });
    }

    // ===== 빛 =====
    for (float x : { -55.0f, 0.0f, 55.0f })
        for (float z : { -55.0f, 0.0f, 55.0f })
            bo::light({ x, 150.0f, z }, glm::vec3(1.0f, 0.98f, 0.93f) * 1.8f, 95.0f);
    bo::light(SUN_C - glm::vec3(0, 10, 0), glm::vec3(1.0f, 0.92f, 0.7f) * 2.5f, 90.0f);
    bo::light(GLOBE_C, glm::vec3(0.5f, 1.0f, 0.6f) * 2.0f, 40.0f);

    // 같은 메쉬·모델을 여러 번 그리는 것은 한 번의 인스턴싱 호출로 (구슬·구름·고리·기둥·층 바닥·연못, 나무·화분·벤치 등)
    for (const Mesh* m : { &sphereMesh, &torusMesh, &cylMesh, &annulusMesh, &diskMesh }) registerInstanced(m);
    for (Model* m : { sofa, table, monstera, kelp, tree, desk, egg, tall, spire, pavilion, greenhouse, arch, island, bench, lamp, mBalloon, mDolphin })
        if (m) registerInstanced(&m->mesh, m->tex);
}

static glm::vec3 orbPos(const Orb& o) { return o.base + o.amp * glm::sin(o.freq * t9 + o.phase); }
static glm::vec3 balloonPos(const Balloon& b) {
    float a = b.phase + t9 * b.speed;
    return { cosf(a) * b.r, b.y + sinf(t9 * 0.3f + b.phase) * b.bob, sinf(a) * b.r };
}

// 번호표 id 의 지금 자리 (방 좌표)
static bool anchorPos(int id, glm::vec3& p) {
    if (id < 200) { if (id >= (int)orbs.size()) return false; p = orbPos(orbs[id]); return true; }
    if (id < 300) { if (id - 200 >= (int)balloons.size()) return false; p = balloonPos(balloons[id - 200]) + glm::vec3(0, 8.0f, 0); return true; }
    if (id == 300) { p = BIG_BUBBLE + glm::vec3(0, sinf(t9 * 0.25f) * 3.0f, 0); return true; }
    if (id >= 400 && id < 403) { float yaw; p = dolphinPos(id - 400, yaw); return true; }
    return false;
}

static void update(float dt) {
    t9 += dt;
    // 움직이는 것의 충돌 상자를 따라 옮긴다 (월드 좌표: 방 회전 적용)
    // 그 위에 선 플레이어와 거기 걸린 줄 끝도 같은 만큼 옮긴다 (공·열기구를 타고 가고, 매달린 채 끌려간다)
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        glm::vec3 p;
        if (!anchorPos((int)(b.mat.texScale - TAG + 0.5f), p)) continue;
        glm::vec3 lo = b.bmin(), hi = b.bmax();     // 옮기기 전 자리
        glm::vec3 d = ROOM_C + worldOrient * (p - ROOM_C) - b.center;
        b.center += d;
        if (!carried && !player.dead && fabsf(player.pos.y - hi.y) < 0.4f &&
            player.pos.x > lo.x - PLAYER_R && player.pos.x < hi.x + PLAYER_R && player.pos.z > lo.z - PLAYER_R && player.pos.z < hi.z + PLAYER_R) {
            player.pos += d;
            carried = true;
        }
        if (!hookMoved && grap.active && !grap.onTrain && !grap.portal &&
            glm::all(glm::greaterThan(grap.anchor, lo - 0.6f)) && glm::all(glm::lessThan(grap.anchor, hi + 0.6f))) {
            grap.anchor += d;
            hookMoved = true;
        }
    }
    // 바람 리프트: 유리 관 안에 들어오면 위로 띄운다 (방의 위쪽 방향으로)
    glm::vec3 lp = ROOM_C + glm::transpose(worldOrient) * (player.pos - ROOM_C);
    if (!player.dead && glm::length(glm::vec2(lp.x - LIFT.x, lp.z - LIFT.z)) < 2.3f && lp.y < TH - 2.0f) {
        glm::vec3 up = worldOrient * glm::vec3(0, 1, 0);
        player.vel += up * (16.0f - glm::dot(player.vel, up));
        player.onGround = false;
    }
}

static void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            GLint vp[4];
            glGetIntegerv(GL_VIEWPORT, vp);
            glUniform1f(U(sceneProg, "roomTime"), t9);
            glUniform2f(U(sceneProg, "roomRes"), (float)vp[2], (float)vp[3]);
            glm::mat3 inv = glm::transpose(worldOrient);     // room_09.frag: 하늘 돔이 방과 같이 돈다
            glUniformMatrix3fv(U(sceneProg, "worldToRoom"), 1, GL_FALSE, &inv[0][0]);
        }
    }
    glm::mat4 W = roomToWorld();
    if (!shadowPass) drawMesh(sphereMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), SKYDOME);
    // 지형·라운지 돔·지구본은 그림자도 드리운다
    drawMesh(terrainMesh, W, TERRAIN);
    drawMesh(domeMesh, W * glm::translate(glm::mat4(1.0f), LC) * glm::scale(glm::mat4(1.0f), glm::vec3(LR, LH, LR)), WHITE);
    drawMesh(sphereMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), 0.4f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R)), GLOBE);
    if (shadowPass) return;
    drawTower(W);
    // 라운지 바닥·수족관
    drawMesh(diskMesh, W * glm::translate(glm::mat4(1.0f), LC + glm::vec3(0, 0.06f, 0)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(LR - 0.2f)), WHITE);
    drawMesh(arcMesh, W * glm::translate(glm::mat4(1.0f), LC + glm::vec3(0, 1.0f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(14.6f, 8.0f, 14.6f)), TANKBACK);
    drawMesh(arcMesh, W * glm::translate(glm::mat4(1.0f), LC + glm::vec3(0, 1.0f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(13.4f, 8.0f, 13.4f)), TANKGLASS);
    drawMesh(arcMesh, W * glm::translate(glm::mat4(1.0f), LC) * glm::scale(glm::mat4(1.0f), glm::vec3(13.3f, 1.0f, 13.3f)), WHITE);
    glm::vec3 tank = LC + glm::vec3(-6.0f, 0.0f, 8.5f);
    drawMesh(cylMesh, W * glm::translate(glm::mat4(1.0f), tank + glm::vec3(0, 0.6f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(2.3f, 8.8f, 2.3f)), TANKGLASS);
    drawMesh(cylMesh, W * glm::translate(glm::mat4(1.0f), tank) * glm::scale(glm::mat4(1.0f), glm::vec3(2.5f, 0.6f, 2.5f)), WHITE);
    drawMesh(cylMesh, W * glm::translate(glm::mat4(1.0f), tank + glm::vec3(0, 9.4f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(2.5f, 0.6f, 2.5f)), WHITE);
    // 연못 (동그란 물)
    for (glm::vec4 p : { glm::vec4(0, 52, 9, 0), glm::vec4(-22, -50, 7, 0), glm::vec4(48, -14, 6, 0), glm::vec4(-56, 24, 6, 0) })
        drawMesh(diskMesh, W * glm::translate(glm::mat4(1.0f), glm::vec3(p.x, terrainH(p.x, p.y) + 0.08f, p.y)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(p.z)), WATER);
    drawMesh(sphereMesh, W * TRS(SUN_C, glm::vec3(8.0f)), SUN);
    for (const Ball& c : clouds) {
        glm::vec3 p = c.c;
        p.x = fmodf(p.x + t9 * 1.2f + H * 3.0f, 2.0f * H) - H;      // 천천히 흐르다 반대편에서 다시
        drawMesh(sphereMesh, W * TRS(p, glm::vec3(c.r)), CLOUD);
    }
    drawMesh(sphereMesh, W * TRS(BIG_BUBBLE + glm::vec3(0, sinf(t9 * 0.25f) * 3.0f, 0), glm::vec3(26.0f)), BUBBLE);
    for (const Ball& b : staticBubbles) drawMesh(sphereMesh, W * TRS(b.c + glm::vec3(0, sinf(t9 + b.c.x) * 0.3f, 0), glm::vec3(b.r)), BUBBLE);
    for (const Orb& o : orbs) drawMesh(sphereMesh, W * TRS(orbPos(o), glm::vec3(o.r)), ORB_COL[o.mat]);
    for (const Ring& r : rings) drawMesh(torusMesh, W * TRS(r.c, glm::vec3(r.r)), r.blue ? RINGB : RINGW);
    drawMesh(torusMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), 0.35f + t9 * 0.05f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R * 1.35f)), RINGW);
    drawMesh(torusMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), -0.5f - t9 * 0.04f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R * 1.55f)), RINGB);
    if (mBalloon)
        for (const Balloon& b : balloons) {
            glm::vec3 p = balloonPos(b);
            drawModel(mBalloon, W * place(p, b.yaw0 + t9 * 5.0f, glm::vec3(1.0f)), modelMaterial());
        }
}

REGISTER_ROOM(RoomDef{ 9, "FRUTIGER AERO", "rooms/room_09.frag", build, update, draw, STYLE_REAL });
