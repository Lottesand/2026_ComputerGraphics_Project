// 11번 칸: 드림코어 "꿈의 들판". 참고: artart.today 릴스 "아름다운 공포" (백룸 이전의 드림코어) 장면들을 한 들판에 모았다.
//   노을 하늘(분홍·보라, 무지개, 거대 적운) 아래 윈도우 XP 같은 초록 언덕. 가운데 전투 자리엔 하얀 베개·이불 더미가 엄폐물.
//   북서: 거대한 산울타리 벽 미로 조각 (높이 46~120m, 골 사이로 웹스윙). 북동: 반쯤 언덕에 묻힌 하얀 타일 풀룸스(아치, 물결빛, 주황 미끄럼틀).
//   남동: 물에 잠긴 도로 위 텅 빈 네온 주유소. 남서: 라벤더 들판의 "BAR OF DREAMS" 가판대. 서쪽 들판엔 노을 바다가 보이는 EXIT 문.
//   하늘엔 올라설 수 있는 구름 덩이들, 그중 하나에서 커다란 눈이 플레이어를 따라본다. 셰이더: room_11.frag
//   열린 방 (벽 대신 하늘 돔). 포털은 벽 가운데 그대로 (portals = nullptr)
#include "blockout.h"

namespace r11 {

const float H = ROOM_HALF;

// 무늬 번호는 room_11.frag 와 같다
enum { P_SKY = 18, P_TERRAIN = 19, P_CLOUD = 20, P_EYE = 21, P_HEDGE = 22, P_TILE = 23, P_WATER = 24, P_WET = 25, P_DREAM = 26, P_SIGN = 27, P_PILLOW = 28, P_GLOSS = 29 };

const Material SKYDOME{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, P_SKY };
const Material TERRAIN{ glm::vec3(0.42f, 0.78f, 0.26f), 0.15f, 20.0f, 0.0f, P_TERRAIN };
const Material CLOUD{ glm::vec3(1.0f, 0.97f, 0.97f), 0.05f, 6.0f, 0.0f, P_CLOUD };
const Material CLOUD_PINK{ glm::vec3(1.0f, 0.78f, 0.86f), 0.05f, 6.0f, 0.0f, P_CLOUD };
const Material EYE{ glm::vec3(1.0f), 0.9f, 128.0f, 0.0f, P_EYE };
const Material HEDGE{ glm::vec3(0.22f, 0.46f, 0.17f), 0.08f, 10.0f, 0.0f, P_HEDGE };
const Material TILE_OUT{ glm::vec3(0.93f, 0.95f, 0.98f), 0.6f, 64.0f, 0.0f, P_TILE, -1, 0.0f };
const Material TILE_IN{ glm::vec3(0.93f, 0.96f, 1.0f), 0.6f, 64.0f, 0.0f, P_TILE, -1, 1.0f };   // texScale 1: 물결빛이 비치는 실내
const Material WATER{ glm::vec3(0.3f, 0.88f, 1.0f), 1.0f, 128.0f, 0.0f, P_WATER };
const Material WET{ glm::vec3(0.13f, 0.13f, 0.17f), 1.0f, 96.0f, 0.0f, P_WET };
const Material DREAM{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, P_DREAM };
const Material PILLOW{ glm::vec3(0.96f, 0.95f, 0.97f), 0.12f, 10.0f, 0.0f, P_PILLOW };
const Material SLIDE{ glm::vec3(1.0f, 0.46f, 0.12f), 0.8f, 96.0f, 0.0f, P_GLOSS };
const Material WHITE{ glm::vec3(0.94f, 0.94f, 0.96f), 0.4f, 48.0f, 0.0f, PAT_PLAIN };
const Material KIOSK{ glm::vec3(1.0f, 0.82f, 0.9f), 0.4f, 48.0f, 0.0f, PAT_PLAIN };
const Material STEEL = bo::metal({ 0.78f, 0.8f, 0.84f });
const Material CONCRETE{ glm::vec3(0.62f, 0.6f, 0.64f), 0.1f, 12.0f, 0.0f, PAT_PLAIN };
const Material NEON_PINK = bo::glow({ 1.0f, 0.3f, 0.78f }, 2.4f);
const Material NEON_CYAN = bo::glow({ 0.3f, 0.92f, 1.0f }, 2.4f);
const Material WARM = bo::glow({ 1.0f, 0.82f, 0.58f }, 1.0f);
const Material FLUO = bo::glow({ 0.92f, 1.0f, 0.96f }, 1.4f);
const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
// 간판: texScale = 글자 줄 번호 (0 EXIT, 1 GAS, 2 BAR OF DREAMS)
Material sign(glm::vec3 c, float id) { return Material{ c, 0.0f, 1.0f, 3.5f, P_SIGN, -1, id }; }

// ---------------- 지형: XP 배경 같은 둥근 초록 언덕. 전투 자리와 건물 자리는 평평 ----------------
struct Hill { float x, z, r, h; };
const Hill HILLS[] = { { 52, -88, 22, 26 }, { 82, -64, 16, 16 }, { 24, -86, 14, 12 }, { -6, 82, 26, 15 }, { 30, 88, 16, 9 },
                       { 86, 6, 20, 13 }, { -86, -2, 15, 9 }, { 4, -82, 14, 8 }, { 88, 88, 14, 8 }, { -88, 88, 12, 7 },
                       { -26, 46, 12, 5 }, { 40, 6, 9, 3 } };
struct Rect { float x0, z0, x1, z1, edge; };     // 평평하게 할 자리 (edge: 경사 시작까지 거리)
const Rect FLATS[] = { { 26, -68, 78, -14, 3 },     // 풀룸스 + 바깥 수영장 (뒤 언덕이 바로 솟아 반쯤 묻힌다)
                       { 22, 24, 86, 80, 8 },       // 주유소
                       { -70, 40, -40, 64, 8 },     // 바 가판대
                       { -92, -92, -14, -24, 8 },   // 산울타리
                       { -38, 4, -26, 20, 6 } };    // EXIT 문

float terrainH(float x, float z) {
    float h = 0.0f;
    for (const Hill& k : HILLS) {
        float d2 = (x - k.x) * (x - k.x) + (z - k.z) * (z - k.z);
        h += k.h * expf(-d2 / (k.r * k.r * 0.5f));
    }
    h += 0.9f * (sinf(x * 0.07f) * cosf(z * 0.06f) + 0.5f * sinf(x * 0.15f + z * 0.11f));
    float flat = glm::smoothstep(26.0f, 40.0f, std::max(fabsf(x), fabsf(z)));
    for (const Rect& r : FLATS) {
        float dx = std::max({ r.x0 - x, 0.0f, x - r.x1 }), dz = std::max({ r.z0 - z, 0.0f, z - r.z1 });
        flat *= glm::smoothstep(0.0f, r.edge, sqrtf(dx * dx + dz * dz));
    }
    return std::max(0.0f, h * flat);
}

// ---------------- 코드로 만드는 메쉬 ----------------
Mesh sphereMesh, eyeMesh, terrainMesh, pillowMesh, archMesh, archMeshW, slideMesh, cylMesh;

void sphereVerts(std::vector<float>& v, int LA, int LO) {
    auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < LA; ++i)
        for (int j = 0; j < LO; ++j) {
            float t0 = PI * i / LA, t1 = PI * (i + 1) / LA, p0 = 2 * PI * j / LO, p1 = 2 * PI * (j + 1) / LO;
            glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
            pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
            pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
        }
}
// 베개: 네모난 쿠션. 구를 가로로 네모지게 펴고, 가장자리로 갈수록 얇게 (솔기 쪽이 납작). 크기 1 x 1 x 1
glm::vec3 pillowPt(float th, float ph) {
    glm::vec3 s(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
    glm::vec2 xz(s.x, s.z);
    float m = std::max(fabsf(xz.x), fabsf(xz.y));
    float r = glm::length(xz);
    if (m > 1e-4f) xz = glm::mix(xz, xz * (r / m), 0.55f);       // 둥근 → 네모
    float edge = std::max(fabsf(xz.x), fabsf(xz.y));
    float y = s.y * (1.0f - 0.75f * powf(edge, 3.0f));             // 가장자리 솔기는 얇게
    // 모서리 귀가 살짝 처지게
    float corner = fabsf(xz.x) * fabsf(xz.y);
    y -= 0.12f * corner;
    return glm::vec3(xz.x * 0.5f, y * 0.5f, xz.y * 0.5f);
}
void pillowVerts(std::vector<float>& v) {
    const int LA = 20, LO = 40;
    auto nrm = [&](float th, float ph) {
        const float e = 0.01f;
        glm::vec3 a = pillowPt(th + e, ph) - pillowPt(th - e, ph);
        glm::vec3 b = pillowPt(th, ph + e) - pillowPt(th, ph - e);
        glm::vec3 n = glm::cross(b, a);
        if (glm::length(n) < 1e-6f) return glm::vec3(0, th < PI * 0.5f ? 1.0f : -1.0f, 0);
        n = glm::normalize(n);
        if (glm::dot(n, pillowPt(th, ph)) < 0.0f) n = -n;
        return n;
    };
    for (int i = 0; i < LA; ++i)
        for (int j = 0; j < LO; ++j) {
            float t0 = PI * i / LA, t1 = PI * (i + 1) / LA, p0 = 2 * PI * j / LO, p1 = 2 * PI * (j + 1) / LO;
            glm::vec3 a = pillowPt(t0, p0), b = pillowPt(t1, p0), c = pillowPt(t1, p1), d = pillowPt(t0, p1);
            glm::vec3 na = nrm(t0, p0), nb = nrm(t1, p0), nc = nrm(t1, p1), nd = nrm(t0, p1);
            pushVert(v, a, na); pushVert(v, c, nc); pushVert(v, b, nb);
            pushVert(v, a, na); pushVert(v, d, nd); pushVert(v, c, nc);
        }
}
// 세로 원통 (반지름 1, 높이 0~1, 바깥 법선) + 윗면
void cylVerts(std::vector<float>& v, int n) {
    for (int i = 0; i < n; ++i) {
        float u0 = 2 * PI * i / n, u1 = 2 * PI * (i + 1) / n;
        glm::vec3 p0(cosf(u0), 0, sinf(u0)), p1(cosf(u1), 0, sinf(u1)), up(0, 1, 0);
        pushVert(v, p0, p0); pushVert(v, p1 + up, p1); pushVert(v, p1, p1);
        pushVert(v, p0, p0); pushVert(v, p0 + up, p0); pushVert(v, p1 + up, p1);
        pushVert(v, up, up); pushVert(v, p1 + up, up); pushVert(v, p0 + up, up);
    }
}
// 아치 벽: 폭 W, 높이 Hh, 두께 T, 아치 n 개 (폭 w, 기둥 위 시작 높이 hs, 반원 꼭대기). x 축을 따라, 앞면 +z
void archWallVerts(std::vector<float>& v, float W, float Hh, float T, int n, float w, float hs) {
    const float r = w * 0.5f, dx = 0.25f, zf = T * 0.5f, zb = -T * 0.5f;
    auto opening = [&](float x, float& cx) {
        for (int k = 0; k < n; ++k) {
            cx = -W * 0.5f + W * (k + 0.5f) / n;
            if (fabsf(x - cx) < r - 1e-4f) return true;
        }
        return false;
    };
    auto archY = [&](float x, float cx) { float d = std::min(fabsf(x - cx), r); return hs + sqrtf(std::max(r * r - d * d, 0.0f)); };
    auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 nA, glm::vec3 nB) {
        pushVert(v, a, nA); pushVert(v, b, nB); pushVert(v, c, nB);
        pushVert(v, a, nA); pushVert(v, c, nB); pushVert(v, d, nA);
    };
    int steps = (int)ceilf(W / dx);
    for (int i = 0; i < steps; ++i) {
        float x0 = -W * 0.5f + W * i / steps, x1 = -W * 0.5f + W * (i + 1) / steps, cx = 0.0f;
        bool op = opening((x0 + x1) * 0.5f, cx);
        float y0 = op ? archY(x0, cx) : 0.0f, y1 = op ? archY(x1, cx) : 0.0f;
        glm::vec3 F(0, 0, 1), B(0, 0, -1);
        quad({ x0, y0, zf }, { x1, y1, zf }, { x1, Hh, zf }, { x0, Hh, zf }, F, F);
        quad({ x1, y1, zb }, { x0, y0, zb }, { x0, Hh, zb }, { x1, Hh, zb }, B, B);
        quad({ x0, Hh, zf }, { x1, Hh, zf }, { x1, Hh, zb }, { x0, Hh, zb }, glm::vec3(0, 1, 0), glm::vec3(0, 1, 0));
        if (op) {   // 아치 안쪽 (아래를 향한 둥근 면)
            glm::vec3 nA = glm::normalize(glm::vec3(cx - x0, hs - y0 - 1e-3f, 0)), nB = glm::normalize(glm::vec3(cx - x1, hs - y1 - 1e-3f, 0));
            quad({ x0, y0, zb }, { x1, y1, zb }, { x1, y1, zf }, { x0, y0, zf }, nA, nB);
        }
    }
    for (int k = 0; k < n; ++k) {       // 기둥 옆면 (문설주)
        float cx = -W * 0.5f + W * (k + 0.5f) / n;
        glm::vec3 L(1, 0, 0), R(-1, 0, 0);
        quad({ cx - r, 0, zf }, { cx - r, 0, zb }, { cx - r, hs, zb }, { cx - r, hs, zf }, L, L);
        quad({ cx + r, 0, zb }, { cx + r, 0, zf }, { cx + r, hs, zf }, { cx + r, hs, zb }, R, R);
    }
    for (float s : { -1.0f, 1.0f }) {   // 양 끝
        glm::vec3 N(s, 0, 0);
        quad({ s * W * 0.5f, 0, zf }, { s * W * 0.5f, 0, zb }, { s * W * 0.5f, Hh, zb }, { s * W * 0.5f, Hh, zf }, N, N);
    }
}
// 관을 경로를 따라 쓸어 만든다 (미끄럼틀)
void tubeVerts(std::vector<float>& v, const std::vector<glm::vec3>& path, float rad) {
    const int S = 14;
    std::vector<std::vector<glm::vec3>> rings(path.size()), norms(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        glm::vec3 t = glm::normalize(path[std::min(i + 1, path.size() - 1)] - path[i > 0 ? i - 1 : 0]);
        glm::vec3 side = glm::normalize(glm::cross(t, glm::vec3(0, 1, 0)));
        glm::vec3 up = glm::cross(side, t);
        for (int k = 0; k <= S; ++k) {
            float a = 2 * PI * k / S;
            glm::vec3 n = side * cosf(a) + up * sinf(a);
            rings[i].push_back(path[i] + n * rad);
            norms[i].push_back(n);
        }
    }
    for (size_t i = 0; i + 1 < path.size(); ++i)
        for (int k = 0; k < S; ++k) {
            pushVert(v, rings[i][k], norms[i][k]); pushVert(v, rings[i + 1][k + 1], norms[i + 1][k + 1]); pushVert(v, rings[i + 1][k], norms[i + 1][k]);
            pushVert(v, rings[i][k], norms[i][k]); pushVert(v, rings[i][k + 1], norms[i][k + 1]); pushVert(v, rings[i + 1][k + 1], norms[i + 1][k + 1]);
        }
}

// ---------------- 배치 ----------------
const glm::vec3 SLIDE_C(79.0f, 0.0f, -27.0f);    // 미끄럼틀 나선 기둥
std::vector<glm::vec3> slidePath() {
    std::vector<glm::vec3> p;
    p.push_back({ 70.0f, 20.9f, -40.0f });           // 풀룸스 지붕 끝에서 나와
    const float r = 5.5f, a0 = -2.2f, turns = 2.25f;
    const int N = 90;
    for (int i = 0; i <= N; ++i) {
        float t = (float)i / N, a = a0 + t * turns * 2 * PI;
        p.push_back(SLIDE_C + glm::vec3(cosf(a) * r, 19.5f - 16.0f * t, sinf(a) * r));
    }
    glm::vec3 last = p.back(), end(64.0f, 1.0f, -24.0f);   // 바깥 수영장으로 쏟아진다
    for (int i = 1; i <= 12; ++i) {
        float t = i / 12.0f;
        p.push_back(glm::mix(last, end, t) + glm::vec3(0, -0.6f * t * (1 - t), 0));
    }
    return p;
}

const glm::vec3 EYE_C(14.0f, 80.0f, -80.0f);
const float EYE_R = 12.0f;
glm::vec3 eyeDir = glm::normalize(glm::vec3(0.0f, 2.0f, 0.0f) - EYE_C);

struct Puff { glm::vec3 c; float r; bool pink; };
struct Pillow { glm::vec3 p, s; float yaw, tilt; };
std::vector<Puff> puffs;
std::vector<Pillow> pillows;
float t11 = 0.0f;

void hiddenBox(glm::vec3 c, glm::vec3 s) {
    if (bo::inPortal(c)) return;
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

// 언덕 충돌: 2.5m 칸마다 높이를 0.3m 단위로 자른 보이지 않는 계단 상자 (방 9 와 같은 방식)
void terrainCollision() {
    const float S = 2.5f, Q = 0.3f;
    const int N = (int)(2.0f * H / S);
    for (int j = 0; j < N; ++j) {
        float z = -H + (j + 0.5f) * S;
        int runStart = -1;
        float runH = 0.0f;
        for (int i = 0; i <= N; ++i) {
            float q = 0.0f;
            if (i < N) q = floorf(terrainH(-H + (i + 0.5f) * S, z) / Q + 0.5f) * Q;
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

void buildMeshes() {
    if (sphereMesh.vao) return;
    std::vector<float> v;
    sphereVerts(v, 16, 28);
    sphereMesh = uploadMesh(v);
    eyeMesh = uploadMesh(v);       // 눈은 따로 (인스턴싱 묶음에 넣지 않는다)
    v.clear();
    pillowVerts(v);
    pillowMesh = uploadMesh(v);
    v.clear();
    cylVerts(v, 24);
    cylMesh = uploadMesh(v);
    v.clear();
    archWallVerts(v, 42.0f, 20.0f, 1.6f, 4, 7.0f, 8.0f);
    archMesh = uploadMesh(v);
    v.clear();
    archWallVerts(v, 32.0f, 20.0f, 1.6f, 3, 7.0f, 8.0f);
    archMeshW = uploadMesh(v);
    v.clear();
    tubeVerts(v, slidePath(), 1.25f);
    slideMesh = uploadMesh(v);
    v.clear();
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

// 산울타리 벽 (땅속 3m 부터 h 까지)
void hedge(float x0, float z0, float x1, float z1, float h) { bo::span({ x0, -3.0f, z0 }, { x1, h, z1 }, HEDGE); }

// 구름 덩이: 가운데 큰 구 + 둘레 작은 구들. 납작한 윗면에 올라설 수 있다
void cloud(glm::vec3 c, float w, bool pink, std::mt19937& r) {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    puffs.push_back({ c, w * 0.3f, pink });
    for (int k = 0; k < 7; ++k) {
        float a = k * 2 * PI / 7 + u(r) * 0.4f;
        float d = w * (0.28f + 0.08f * u(r));
        puffs.push_back({ c + glm::vec3(cosf(a) * d, w * (0.02f * u(r) - 0.04f), sinf(a) * d * 0.75f), w * (0.19f + 0.04f * u(r)), pink });
    }
    for (int k = 0; k < 3; ++k)
        puffs.push_back({ c + glm::vec3(u(r) * w * 0.18f, w * 0.16f, u(r) * w * 0.12f), w * (0.17f + 0.03f * u(r)), pink });
    hiddenBox(c + glm::vec3(0, w * 0.05f, 0), { w * 0.78f, w * 0.34f, w * 0.56f });
}

// 베개 더미: 바닥에 넓게 깔고, 그 위에 몇 개 더. 이불은 크게 납작하게
void pillowPile(glm::vec3 c, float R, int n, int duvets, std::mt19937& r) {
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    for (int k = 0; k < duvets; ++k) {
        float a = u(r) * 2 * PI, d = R * 0.35f * u(r);
        glm::vec3 s(6.5f + 2.0f * u(r), 1.5f + 0.4f * u(r), 5.5f + 1.5f * u(r));
        pillows.push_back({ c + glm::vec3(cosf(a) * d, s.y * 0.35f, sinf(a) * d), s, u(r) * 2 * PI, (u(r) - 0.5f) * 0.12f });
    }
    for (int k = 0; k < n; ++k) {
        int layer = k < n * 0.55f ? 0 : (k < n * 0.85f ? 1 : 2);
        float a = u(r) * 2 * PI, d = R * (layer == 0 ? 0.95f : (layer == 1 ? 0.6f : 0.35f)) * sqrtf(u(r));
        float s = 1.0f + 0.35f * u(r);
        glm::vec3 sz(2.0f * s, 0.95f * s, 1.35f * s);
        float y = 0.3f + layer * 0.85f + sz.y * 0.3f;
        pillows.push_back({ c + glm::vec3(cosf(a) * d, y, sinf(a) * d), sz, u(r) * 2 * PI, (u(r) - 0.5f) * (layer == 0 ? 0.5f : 1.4f) });
    }
    // 충돌: 더미 몸통 (가운데 높고 가장자리 낮게)
    hiddenBox(c + glm::vec3(0, 0.7f, 0), { R * 1.6f, 1.4f, R * 1.6f });
    hiddenBox(c + glm::vec3(0, 1.9f, 0), { R * 0.9f, 1.4f, R * 0.9f });
}

void poolrooms() {
    // 바닥·지붕·뒷벽·옆벽 (앞 +z 와 서쪽 -x 는 아치 벽 메쉬 + 보이지 않는 충돌)
    bo::span({ 30, -0.2f, -66 }, { 72, 0.06f, -34 }, TILE_IN);
    bo::span({ 30, 19.4f, -66 }, { 72, 20.8f, -34 }, TILE_OUT);
    bo::span({ 30, 0, -66 }, { 72, 19.4f, -64.4f }, TILE_IN);
    bo::span({ 70.4f, 0, -64.4f }, { 72, 19.4f, -34 }, TILE_IN);
    // 아치 벽 충돌: 기둥 + 아치 위 인방
    auto archCollide = [&](bool alongX, float fixed, float from, float W, int n) {
        const float w = 7.0f, hs = 8.0f, r = w * 0.5f;
        float prev = 0.0f;
        for (int k = 0; k <= n; ++k) {
            float edge = k < n ? W * (k + 0.5f) / n - r : W;
            if (edge > prev) {
                float a = from + prev, b = from + edge;
                if (alongX) hiddenBox({ (a + b) * 0.5f, 10.0f, fixed }, { b - a, 20.0f, 1.6f });
                else hiddenBox({ fixed, 10.0f, (a + b) * 0.5f }, { 1.6f, 20.0f, b - a });
            }
            prev = k < n ? W * (k + 0.5f) / n + r : W;
        }
        float y0 = hs + r * 0.75f;
        if (alongX) hiddenBox({ from + W * 0.5f, (y0 + 20.0f) * 0.5f, fixed }, { W, 20.0f - y0, 1.6f });
        else hiddenBox({ fixed, (y0 + 20.0f) * 0.5f, from + W * 0.5f }, { 1.6f, 20.0f - y0, W });
    };
    archCollide(true, -34.0f, 30.0f, 42.0f, 4);    // 앞 (z = -34, 가운데를 본다)
    archCollide(false, 30.8f, -66.0f, 32.0f, 3);   // 서쪽 (x = 30.8)
    // 실내 기둥 두 줄
    for (float x : { 40.0f, 51.0f, 62.0f })
        for (float z : { -58.0f, -44.0f }) bo::span({ x - 0.8f, 0, z - 0.8f }, { x + 0.8f, 19.4f, z + 0.8f }, TILE_IN);
    // 실내 수영장 테두리 (물은 draw 에서)
    for (glm::vec4 e : { glm::vec4(34, -62, 68, -61.4f), glm::vec4(34, -38.6f, 68, -38), glm::vec4(34, -62, 34.6f, -38), glm::vec4(67.4f, -62, 68, -38) })
        bo::span({ e.x, 0, e.y }, { e.z, 0.35f, e.w }, TILE_IN);
    // 바깥 수영장 테두리
    for (glm::vec4 e : { glm::vec4(31, -33.4f, 71, -33), glm::vec4(31, -17.6f, 71, -17), glm::vec4(31, -33, 31.6f, -17.6f), glm::vec4(70.4f, -33, 71, -17.6f) })
        bo::span({ e.x, 0, e.y }, { e.z, 0.4f, e.w }, TILE_OUT);
    // 미끄럼틀 기둥
    hiddenBox(SLIDE_C + glm::vec3(0, 10.5f, 0), { 1.8f, 21.0f, 1.8f });
    bo::light({ 51, 9, -50 }, glm::vec3(0.6f, 0.92f, 1.0f) * 1.2f, 30.0f);
    bo::light({ 51, 3, -26 }, glm::vec3(0.35f, 0.9f, 1.0f) * 1.6f, 22.0f);
}

void gasStation() {
    bo::span({ 24, -0.2f, 26 }, { 86, 0.07f, 78 }, WET);                 // 물에 잠긴 아스팔트
    bo::span({ 38, 7.6f, 38 }, { 66, 9.0f, 56 }, WHITE);                  // 캐노피
    bo::span({ 37.8f, 8.45f, 37.8f }, { 66.2f, 8.85f, 38.0f }, NEON_PINK, false);
    bo::span({ 37.8f, 8.45f, 56.0f }, { 66.2f, 8.85f, 56.2f }, NEON_PINK, false);
    bo::span({ 37.8f, 8.45f, 38.0f }, { 38.0f, 8.85f, 56.0f }, NEON_PINK, false);
    bo::span({ 66.0f, 8.45f, 38.0f }, { 66.2f, 8.85f, 56.0f }, NEON_PINK, false);
    bo::span({ 37.8f, 7.75f, 37.8f }, { 66.2f, 8.0f, 38.0f }, NEON_CYAN, false);
    bo::span({ 37.8f, 7.75f, 56.0f }, { 66.2f, 8.0f, 56.2f }, NEON_CYAN, false);
    for (float x : { 44.0f, 52.0f, 60.0f })                                 // 캐노피 아래 형광등
        bo::span({ x - 3.0f, 7.45f, 46.6f }, { x + 3.0f, 7.6f, 47.4f }, FLUO, false);
    for (float x : { 42.0f, 62.0f })
        for (float z : { 42.0f, 52.0f }) bo::span({ x - 0.45f, 0, z - 0.45f }, { x + 0.45f, 7.6f, z + 0.45f }, WHITE);
    for (int i = 0; i < 3; ++i) {                                          // 주유기 섬
        float x = 45.0f + i * 7.0f;
        bo::span({ x - 1.1f, 0, 44.0f }, { x + 1.1f, 0.3f, 50.0f }, CONCRETE);
        for (float z : { 45.4f, 48.6f }) {
            bo::span({ x - 0.5f, 0.3f, z - 0.35f }, { x + 0.5f, 2.4f, z + 0.35f }, WHITE);
            bo::span({ x - 0.52f, 2.1f, z - 0.37f }, { x + 0.52f, 2.4f, z + 0.37f }, i % 2 ? NEON_CYAN : NEON_PINK, false);
            bo::span({ x - 0.3f, 1.4f, z - 0.36f }, { x + 0.3f, 1.9f, z - 0.35f }, NEON_CYAN, false);
        }
    }
    // 편의점
    bo::span({ 60, 0, 62 }, { 84, 6.0f, 74 }, WHITE);
    bo::span({ 62, 0.8f, 61.85f }, { 82, 4.2f, 62.0f }, WARM, false);
    bo::span({ 60, 5.0f, 61.8f }, { 84, 5.5f, 62.0f }, NEON_PINK, false);
    bo::span({ 60, 4.4f, 61.8f }, { 84, 4.6f, 62.0f }, NEON_CYAN, false);
    // 기둥 간판 GAS
    bo::span({ 31.6f, 0, 31.6f }, { 32.4f, 12.0f, 32.4f }, WHITE);
    bo::span({ 31.8f, 12.0f, 29.0f }, { 32.2f, 15.2f, 35.0f }, sign({ 1.0f, 0.35f, 0.8f }, 1.0f));
    bo::light({ 52, 6.5f, 47 }, glm::vec3(1.0f, 0.35f, 0.8f) * 1.0f, 18.0f);
    bo::light({ 44, 6.5f, 47 }, glm::vec3(0.3f, 0.9f, 1.0f) * 0.8f, 14.0f);
    bo::light({ 72, 3.0f, 59 }, glm::vec3(1.0f, 0.82f, 0.6f) * 0.9f, 12.0f);
}

void barOfDreams() {
    bo::span({ -59, 0, 51 }, { -49, 3.6f, 57 }, KIOSK);
    bo::span({ -57.5f, 1.1f, 50.85f }, { -50.5f, 2.9f, 51.0f }, WARM, false);
    bo::span({ -58, 1.0f, 50.2f }, { -50, 1.15f, 51.0f }, WHITE);              // 카운터 선반
    bo::span({ -60, 3.6f, 50 }, { -48, 4.1f, 58 }, WHITE);                      // 지붕
    bo::span({ -60.1f, 3.65f, 49.9f }, { -47.9f, 3.95f, 50.0f }, NEON_PINK, false);
    bo::span({ -60.1f, 3.65f, 58.0f }, { -47.9f, 3.95f, 58.1f }, NEON_PINK, false);
    bo::span({ -59.0f, 4.2f, 51.2f }, { -49.0f, 6.0f, 51.4f }, sign({ 1.0f, 0.4f, 0.85f }, 2.0f));
    for (float x : { -56.5f, -54.0f, -51.5f }) {                               // 의자
        bo::span({ x - 0.12f, 0, 49.2f - 0.12f }, { x + 0.12f, 0.75f, 49.2f + 0.12f }, STEEL);
        bo::span({ x - 0.35f, 0.75f, 49.2f - 0.35f }, { x + 0.35f, 0.9f, 49.2f + 0.35f }, KIOSK);
    }
    bo::light({ -54, 2.5f, 48.5f }, glm::vec3(1.0f, 0.8f, 0.6f) * 0.9f, 10.0f);
    bo::light({ -54, 5.0f, 50.0f }, glm::vec3(1.0f, 0.4f, 0.85f) * 0.8f, 12.0f);
}

// 혼자 선 EXIT 문: 문틀 안에 노을 바다가 보인다 (P_DREAM). 문은 x 축 방향을 본다
void exitDoor(float x, float z, float y = 0.0f) {
    bo::span({ x - 0.2f, y, z - 2.0f }, { x + 0.2f, y + 6.4f, z - 1.7f }, STEEL);
    bo::span({ x - 0.2f, y, z + 1.7f }, { x + 0.2f, y + 6.4f, z + 2.0f }, STEEL);
    bo::span({ x - 0.3f, y + 6.4f, z - 2.1f }, { x + 0.3f, y + 7.2f, z + 2.1f }, STEEL);
    bo::span({ x - 0.35f, y + 6.25f, z - 1.6f }, { x + 0.35f, y + 6.4f, z + 1.6f }, FLUO, false);
    bo::span({ x - 0.12f, y + 7.3f, z - 1.0f }, { x + 0.12f, y + 8.1f, z + 1.0f }, sign({ 0.2f, 1.0f, 0.45f }, 0.0f), false);
    bo::span({ x - 0.02f, y + 0.02f, z - 1.7f }, { x + 0.02f, y + 6.25f, z + 1.7f }, DREAM, false);
    bo::span({ x - 1.2f, y, z - 2.0f }, { x + 1.2f, y + 0.08f, z + 2.0f }, STEEL);
    bo::light({ x, y + 5.8f, z }, glm::vec3(0.9f, 1.0f, 0.95f) * 1.2f, 9.0f);
}

void build() {
    buildMeshes();
    bo::shell({ 1.0f, 0.7f, 0.8f }, { 0.4f, 0.75f, 0.28f });
    std::mt19937 r(11u * 7919u + 5u);
    puffs.clear();
    pillows.clear();
    terrainCollision();

    // ===== 북서: 산울타리 미로 조각 =====
    hedge(-36, -89, -30, -40, 78);
    hedge(-89, -38, -46, -32, 96);
    hedge(-56, -80, -50, -48, 112);
    hedge(-80, -60, -62, -54, 68);
    hedge(-89, -76, -68, -70, 88);
    hedge(-48, -64, -40, -58, 46);
    hedge(-24, -72, -17, -64, 120);
    hedge(-74, -24, -67, -10, 60);
    hedge(-12, -89, 0, -84, 34);

    poolrooms();
    gasStation();
    barOfDreams();
    exitDoor(-32.0f, 12.0f);
    exitDoor(-43.0f, -46.0f);          // 미로 안에 하나 더

    // ===== 가운데: 베개·이불 더미 =====
    pillowPile({ 15, 0, -15 }, 7.0f, 30, 3, r);
    pillowPile({ -17, 0, 14 }, 5.0f, 16, 2, r);
    pillowPile({ 19, 0, 18 }, 4.0f, 10, 1, r);
    pillowPile({ -20, 0, -19 }, 3.5f, 8, 1, r);

    // ===== 하늘: 올라설 수 있는 구름 =====
    const glm::vec4 CLOUDS[] = { { -10, 44, -38, 16 }, { 26, 56, 8, 18 }, { -40, 62, 30, 20 }, { 42, 72, -20, 16 }, { -20, 86, -4, 20 },
                                 { 10, 102, 44, 18 }, { -56, 100, -22, 16 }, { 56, 112, 30, 18 }, { -26, 122, 58, 20 }, { 34, 134, -46, 22 }, { -40, 150, -40, 20 },
                                 { -62, 138, 12, 16 }, { 64, 30, -4, 14 }, { -4, 64, -60, 14 }, { 60, 150, 60, 18 } };
    for (glm::vec4 c : CLOUDS) cloud(glm::vec3(c), c.w, false, r);
    cloud({ -54, 40, 54 }, 22.0f, true, r);         // 바 위 분홍 구름
    cloud({ 52, 40, 48 }, 16.0f, true, r);          // 주유소 위
    // 눈이 박힌 구름 (눈 둘레만, 앞은 비움)
    for (int k = 0; k < 10; ++k) {
        float a = k * 2 * PI / 10;
        glm::vec3 off(cosf(a) * EYE_R * 1.25f, sinf(a) * EYE_R * 0.95f, -EYE_R * 0.35f);
        puffs.push_back({ EYE_C + off, EYE_R * (0.55f + 0.12f * (k % 3)), true });
    }
    hiddenBox(EYE_C + glm::vec3(0, -EYE_R * 0.9f, 0), { EYE_R * 2.6f, 3.0f, EYE_R * 1.6f });

    // ===== 빛: 노을 쪽 따뜻한 채움 빛 몇 개 =====
    for (glm::vec3 p : { glm::vec3(0, 60, 0), glm::vec3(-50, 60, -50), glm::vec3(50, 60, 50), glm::vec3(-50, 60, 50), glm::vec3(50, 60, -50) })
        bo::light(p, glm::vec3(1.0f, 0.7f, 0.8f) * 0.45f, 80.0f);

    for (const Mesh* m : { &sphereMesh, &pillowMesh, &cylMesh }) registerInstanced(m);
}

void update(float dt) {
    t11 += dt;
    // 눈이 플레이어를 천천히 따라본다 (방 좌표)
    glm::vec3 lp = ROOM_C + glm::transpose(worldOrient) * (player.pos - ROOM_C) + glm::vec3(0, EYE_H, 0);
    glm::vec3 want = glm::normalize(lp - EYE_C);
    eyeDir = t11 < 0.5f ? want : glm::normalize(glm::mix(eyeDir, want, 1.0f - expf(-dt * 2.5f)));
}

glm::mat4 lookRot(glm::vec3 f) {
    glm::vec3 up = fabsf(f.y) > 0.98f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    glm::vec3 x = glm::normalize(glm::cross(up, f)), y = glm::cross(f, x);
    return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(f, 0), glm::vec4(0, 0, 0, 1));
}

void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            GLint vp[4];
            glGetIntegerv(GL_VIEWPORT, vp);
            glUniform1f(U(sceneProg, "roomTime"), t11);
            glUniform2f(U(sceneProg, "roomRes"), (float)vp[2], (float)vp[3]);
        }
    }
    glm::mat4 W = roomToWorld();
    if (!shadowPass) drawMesh(sphereMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), SKYDOME);
    drawMesh(terrainMesh, W, TERRAIN);
    drawMesh(archMesh, W * glm::translate(glm::mat4(1.0f), glm::vec3(51.0f, 0.0f, -34.0f)), TILE_OUT);
    drawMesh(archMeshW, W * glm::translate(glm::mat4(1.0f), glm::vec3(30.8f, 0.0f, -50.0f)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(0, 1, 0)), TILE_OUT);
    drawMesh(slideMesh, W, SLIDE);
    drawMesh(cylMesh, W * TRS(SLIDE_C, { 0.8f, 21.0f, 0.8f }), WHITE);
    for (const Pillow& p : pillows)
        drawMesh(pillowMesh, W * glm::translate(glm::mat4(1.0f), p.p) * glm::rotate(glm::mat4(1.0f), p.yaw, glm::vec3(0, 1, 0)) *
                                 glm::rotate(glm::mat4(1.0f), p.tilt, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), p.s), PILLOW);
    if (shadowPass) return;
    // 물: 실내 수영장, 바깥 수영장
    auto waterRect = [&](float x0, float z0, float x1, float z1, float y) {
        drawMesh(cubeMesh, W * TRS({ (x0 + x1) * 0.5f, y - 0.01f, (z0 + z1) * 0.5f }, { x1 - x0, 0.02f, z1 - z0 }), WATER);
    };
    waterRect(34.6f, -61.4f, 67.4f, -38.6f, 0.2f);
    waterRect(31.6f, -33.0f, 70.4f, -17.6f, 0.22f);
    for (const Puff& p : puffs) drawMesh(sphereMesh, W * TRS(p.c, glm::vec3(p.r)), p.pink ? CLOUD_PINK : CLOUD);
    // 눈: 플레이어 쪽을 본다 (+z 가 앞)
    glm::mat4 R = lookRot(eyeDir);
    drawMesh(eyeMesh, W * glm::translate(glm::mat4(1.0f), EYE_C) * R * glm::scale(glm::mat4(1.0f), glm::vec3(EYE_R, EYE_R * 0.86f, EYE_R)), EYE);
}

}  // namespace r11

REGISTER_ROOM(RoomDef{ 11, "DREAMCORE", "rooms/room_11.frag", r11::build, r11::update, r11::draw, STYLE_REAL });
