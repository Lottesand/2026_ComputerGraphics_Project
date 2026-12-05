// 22번 칸: FALLGRADE 콘크리트 바다 (블록아웃). 자료·배치: assets/rooms/22/RESEARCH.md, LAYOUT.md
//   바닥 = 잿빛 얕은 바다 + 반쯤 잠긴 엄폐물, 천장 = 매달린 브루탈리즘 메가스트럭처(아랫면 격자 보, 가운데 포털 우물),
//   벽 4면 = 면에서 수평으로 튀어나온 건물 (큐브가 돌면 똑바로 선다), 공중 = 검은 구체. 화면은 room_22_post.glsl (흑백 디더)
#include "blockout.h"

namespace r22 {

using bo::H;
using bo::TOP;

static const Material CONC = bo::mat({ 0.46f, 0.46f, 0.46f }, TEX_CONCRETE, 8.0f);
static const Material CONC_D = bo::mat({ 0.24f, 0.24f, 0.24f }, TEX_CONCRETE, 8.0f);
static const Material STEEL = bo::metal({ 0.18f, 0.18f, 0.18f });
static const Material BLACK{ glm::vec3(0.025f), 0.5f, 64.0f, 0.0f, PAT_PLAIN };
static const Material WIN{ glm::vec3(0.40f), 0.1f, 16.0f, 0.0f, 8 };          // 판상 아파트 (room_22.frag 무늬 8: 창 격자)
static const Material WIN_D{ glm::vec3(0.22f), 0.1f, 16.0f, 0.0f, 8 };

// 천장 덩어리: 15m 칸 10x10 (가운데 2x2 = 포털 우물). 아랫면은 가운데(전투장 위)가 높고 가장자리로 갈수록 내려와 짓누른다.
// 몇 칸은 거꾸로 선 탑처럼 바다 가까이까지 늘어진다
const int N = 10;
const float CELL = 15.0f;
static float hash2(int i, int j) { return glm::fract(sinf(i * 127.1f + j * 311.7f) * 43758.5453f); }
static bool isShaft(int i, int j) { return (i == 4 || i == 5) && (j == 4 || j == 5); }
static float cellX(int i) { return -75.0f + (i + 0.5f) * CELL; }
struct Hang { int i, j; float bottom; };
static const Hang HANGS[] = { { 1, 2, 34 }, { 7, 1, 52 }, { 2, 8, 28 }, { 8, 6, 44 }, { 6, 8, 62 }, { 3, 3, 72 }, { 0, 5, 40 }, { 9, 1, 58 } };
static float cellBottom(int i, int j) {
    for (const Hang& h : HANGS) if (h.i == i && h.j == j) return h.bottom;
    float r = glm::length(glm::vec2(cellX(i), cellX(j))) / 75.0f;
    return 130.0f - 46.0f * powf(std::min(r, 1.0f), 1.4f) + (hash2(i, j) - 0.5f) * 16.0f;
}
static float bottomAt(float x, float z) { return cellBottom(glm::clamp((int)((x + 75.0f) / CELL), 0, N - 1), glm::clamp((int)((z + 75.0f) / CELL), 0, N - 1)); }

// 벽 면 f (0 +x, 1 -x, 2 +z, 3 -z) 에 붙은 상자: u = 면 안 가로, y = 높이, d = 면에서 안쪽으로 들어온 거리
static void wallBox(int f, float u0, float u1, float y0, float y1, float d0, float d1, const Material& m) {
    auto P = [&](float u, float y, float d) {
        float n = H - d;
        switch (f) {
        case 0: return glm::vec3(n, y, u);
        case 1: return glm::vec3(-n, y, -u);
        case 2: return glm::vec3(-u, y, n);
        default: return glm::vec3(u, y, -n);
        }
    };
    bo::span(P(u0, y0, d0), P(u1, y1, d1), m);
}
// 면 가운데 높이(H) 기준으로 단면 su x sy, 깊이 len 인 건물
static void jut(int f, float u, float y, float su, float sy, float len, const Material& m, float d0 = 3.0f) {
    wallBox(f, u - su * 0.5f, u + su * 0.5f, y - sy * 0.5f, y + sy * 0.5f, d0, d0 + len, m);
}

struct Orb { glm::vec3 p; float r, phase; };
static const Orb ORBS[] = { { { 6, 46, -38 }, 3.5f, 0.0f }, { { -40, 30, 22 }, 5.0f, 1.3f }, { { 52, 70, 30 }, 7.0f, 2.1f },
                            { { -60, 85, -50 }, 6.0f, 3.7f }, { { 30, 24, 58 }, 3.0f, 4.4f }, { { -18, 62, -72 }, 4.0f, 5.2f },
                            { { 70, 38, -70 }, 4.5f, 0.8f }, { { -72, 52, 66 }, 8.0f, 2.9f } };

static void collectSolids();
static const float ORB_TAG = 2000.0f;

void build() {
    bo::shell({ 0.5f, 0.5f, 0.5f }, { 0.20f, 0.20f, 0.21f });   // 바닥 = 잿빛 바다 (나중에 셰이더로 잔물결)

    // ---- 바닥 전투장: 반쯤 잠긴 덩어리, 계단처럼 기운 슬래브, 층진 둔덕 ----
    bo::box({ -14, 1.2f, -10 }, { 7, 2.4f, 4 }, CONC);
    bo::box({ 16, 2.0f, -6 }, { 3, 4.0f, 10 }, CONC_D);
    bo::box({ -6, 1.0f, 18 }, { 11, 2.0f, 3 }, CONC);
    for (int k = 0; k < 4; ++k) bo::box({ 12.0f + k * 2.5f, 0.6f + k * 0.9f, 16 }, { 2.5f, 1.2f + k * 1.8f, 6 }, CONC_D);
    bo::box({ -21, 2.5f, 7 }, { 3, 5, 3 }, CONC_D);
    bo::box({ 4, 1.25f, -22 }, { 9, 2.5f, 5 }, CONC);
    bo::box({ 23, 1.5f, 22 }, { 5, 3, 5 }, CONC);
    for (int k = 0; k < 3; ++k) bo::box({ -20, 0.75f + k * 1.5f, -20 }, { 13.0f - k * 4.0f, 1.5f + k * 3.0f, 13.0f - k * 4.0f }, k & 1 ? CONC : CONC_D);
    bo::slab(20, -20, 4.0f, 8, 10, CONC, 4.0f);
    bo::stairs({ 20, 0, -26.5f }, { 0, 0, -1 }, 8, 0.5f, 0.9f, 4, CONC_D);   // 둔덕 오르는 계단 (반대쪽에서)

    // ---- 바다에서 메가스트럭처로 비스듬히 기댄 거대 슬래브 ----
    // 1) 걸어서 오르는 무너진 판: -z 끝 바다에서 +z 로 45m 까지, 끝에 기둥에 붙은 착지판
    bo::stairs({ -56, 0, -84 }, { 0, 0, 1 }, 90, 0.5f, 1.0f, 9, CONC);
    bo::slab(-56, 12, 45.0f, 18, 14, CONC_D, 2.0f);
    // 2) 웹스윙용 큰 기운 판 둘 (계단 폭이 커서 걷지는 못한다)
    for (int k = 0; k < 13; ++k) bo::box({ 78.0f - k * 4.0f, 2.5f + k * 5.0f, 40 }, { 4.5f, 5.5f, 22 }, k & 1 ? CONC_D : CONC);
    for (int k = 0; k < 11; ++k) bo::box({ 30, 2.5f + k * 4.5f, -86.0f + k * 4.5f }, { 18, 5.0f, 5.0f }, k & 1 ? CONC : CONC_D);

    // ---- 공중에 뜬 콘크리트 파편 (웹스윙 거점) ----
    const glm::vec4 FLOAT[] = { { -40, 38, 4, 9 }, { 40, 52, -12, 12 }, { -10, 66, -48, 8 }, { 56, 30, 64, 7 }, { -66, 58, -24, 10 }, { 14, 44, 58, 6 } };
    for (const glm::vec4& f : FLOAT) {
        bo::box({ f.x, f.y, f.z }, { f.w, f.w * 0.55f, f.w * 1.3f }, CONC_D);
        bo::box({ f.x + f.w * 0.2f, f.y + f.w * 0.4f, f.z - f.w * 0.2f }, { f.w * 0.6f, f.w * 0.3f, f.w * 0.6f }, CONC);
    }

    // ---- 바다의 먼 잔해 ----
    bo::box({ 46, 3, -14 }, { 14, 6, 9 }, CONC_D);
    bo::box({ -38, 5, -58 }, { 10, 10, 18 }, CONC);
    bo::box({ 28, 2, 72 }, { 22, 4, 8 }, CONC_D);

    // ---- 바다에서 메가스트럭처까지 이어진 거대 기둥 ----
    const glm::vec3 PIL[] = { { -48, 0, -40 }, { 50, 0, -30 }, { -30, 0, 55 }, { 42, 0, 48 }, { -64, 0, 12 }, { 68, 0, -62 }, { 8, 0, -66 }, { -76, 0, -70 } };
    const float PW[] = { 9, 7, 8, 10, 7, 8, 6, 9 };
    for (int i = 0; i < 8; ++i) bo::column(PIL[i].x, PIL[i].z, 0.0f, bottomAt(PIL[i].x, PIL[i].z) + 1.0f, PW[i], CONC_D);

    // ---- 천장 메가스트럭처 ----
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
            if (isShaft(i, j)) continue;
            float cx = cellX(i), cz = cellX(j), b = cellBottom(i, j), hsh = hash2(j, i);
            bool hang = b < 80.0f;
            float top = TOP - 2.0f - (hsh > 0.8f ? 6.0f : 0.0f);
            if (hang) {     // 거꾸로 선 탑: 위쪽 덩어리에서 가늘게 늘어진다
                bo::span({ cx - 7.5f, 92, cz - 7.5f }, { cx + 7.5f, top, cz + 7.5f }, CONC_D);
                bo::span({ cx - 5.5f, b, cz - 5.5f }, { cx + 5.5f, 92, cz + 5.5f }, WIN);
                for (float y = b + 6.0f; y < 90.0f; y += 9.0f) bo::span({ cx - 6.3f, y, cz - 6.3f }, { cx + 6.3f, y + 1.2f, cz + 6.3f }, CONC_D);   // 층 띠
                continue;
            }
            bo::span({ cx - 7.5f, b, cz - 7.5f }, { cx + 7.5f, top, cz + 7.5f }, ((i + j) & 1) ? CONC : CONC_D);
            // 아랫면 격자 보 (웹스윙 거점)
            bo::span({ cx - 7.5f, b - 2.5f, cz - 0.8f }, { cx + 7.5f, b, cz + 0.8f }, STEEL);
            bo::span({ cx - 0.8f, b - 2.5f, cz - 7.5f }, { cx + 0.8f, b, cz + 7.5f }, STEEL);
            if (hsh < 0.3f) bo::span({ cx - 4, b - 8.0f, cz - 3 }, { cx + 5, b - 2.5f, cz + 5 }, CONC);   // 툭 튀어나온 덩어리
        }
    // 옥상 (큐브가 뒤집히면 광장): 바깥 난간과 환기탑
    for (int s : { -1, 1 }) {
        bo::span({ -75, TOP - 2, s * 75.0f - 0.5f }, { 75, TOP - 0.8f, s * 75.0f + 0.5f }, CONC_D);
        bo::span({ s * 75.0f - 0.5f, TOP - 2, -75 }, { s * 75.0f + 0.5f, TOP - 0.8f, 75 }, CONC_D);
    }
    bo::span({ -42, TOP - 8, 28 }, { -34, TOP - 2, 36 }, CONC);
    bo::span({ 30, TOP - 6, -50 }, { 40, TOP - 2, -40 }, CONC);

    // ---- 벽 4면: 면 판(가운데 포털 구멍) + 옆으로 누운 건물 ----
    for (int f = 0; f < 4; ++f) {
        wallBox(f, -32, 32, H + 14, H + 32, 1.0f, 3.0f, CONC_D);
        wallBox(f, -32, 32, H - 32, H - 14, 1.0f, 3.0f, CONC_D);
        wallBox(f, -32, -14, H - 14, H + 14, 1.0f, 3.0f, CONC_D);
        wallBox(f, 14, 32, H - 14, H + 14, 1.0f, 3.0f, CONC_D);
    }
    // +x 판상 아파트
    jut(0, -24, H - 18, 12, 26, 42, WIN);
    jut(0, 22, H - 26, 16, 18, 30, WIN_D);
    jut(0, 2, H - 42, 30, 8, 24, CONC);
    // -x 계단식 테라스
    jut(1, -20, H - 14, 26, 22, 30, CONC);
    jut(1, -20, H - 18, 18, 14, 44, CONC_D);
    jut(1, -20, H - 20, 10, 8, 56, CONC);
    jut(1, 24, H - 28, 14, 30, 28, WIN_D);
    // +z 누운 송전탑 (격자 뼈대) + 전선
    for (float a : { -4.0f, 4.0f })
        for (float b : { -4.0f, 4.0f }) jut(2, -22 + a, H + 2 + b, 0.8f, 0.8f, 66, STEEL);
    for (int k = 0; k < 9; ++k) {
        float d = 6.0f + k * 8.0f;
        wallBox(2, -26.4f, -17.6f, H + 2 - 4.4f, H + 2 - 3.6f, d, d + 0.6f, STEEL);
        wallBox(2, -26.4f, -17.6f, H + 2 + 3.6f, H + 2 + 4.4f, d, d + 0.6f, STEEL);
        wallBox(2, -26.4f, -25.6f, H - 2.4f, H + 6.4f, d, d + 0.6f, STEEL);
        wallBox(2, -18.4f, -17.6f, H - 2.4f, H + 6.4f, d, d + 0.6f, STEEL);
    }
    wallBox(2, -40, -12, H + 9.8f, H + 10.2f, 69.0f, 69.4f, STEEL);     // 가로대
    jut(2, 22, H - 24, 18, 20, 34, CONC);
    // -z 크레인 (누운 마스트 + 끝에서 늘어진 사슬) + 건물
    jut(3, 20, H + 6, 3, 3, 72, STEEL);
    for (int k = 0; k < 12; ++k) wallBox(3, 19.5f, 20.5f, H + 4.5f - (k + 1) * 3.0f, H + 4.5f - k * 3.0f - 0.4f, 70.0f, 71.0f, STEEL);
    jut(3, -22, H - 20, 18, 22, 36, WIN_D);
    jut(3, -22, H - 34, 26, 6, 22, CONC);


    collectSolids();   // 돌려서 그리는 것들(아파트·메카·끼인 물체)도 충돌되게
}

// ---------------- 기괴한 것들 (그리기만, 충돌 없음) ----------------
static glm::mat4 W;
static const Material* curM = &BLACK;
static const float STILL = 0.0f;   // 돌린 물체는 멈춰 둔다 (충돌 상자가 그대로 맞게)
static bool collect = false;       // true 면 그리지 않고 충돌 상자를 만든다 (build 에서 한 번)
enum Kind { K_BOX, K_SPHERE, K_TORUS };
static void solidOf(const glm::mat4& M, Kind k);
static void obox(const glm::mat4& M) { if (collect) solidOf(M, K_BOX); else drawMesh(cubeMesh, W * M, *curM); }
static glm::mat4 tr(glm::vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
static glm::mat4 sc(glm::vec3 s) { return glm::scale(glm::mat4(1.0f), s); }
static glm::mat4 rot(float deg, glm::vec3 ax) { return glm::rotate(glm::mat4(1.0f), glm::radians(deg), ax); }
// 비틀린 판상 아파트: 바다에 비스듬히 박힌 것, 천장에 거꾸로 매달린 것, 공중에서 아주 천천히 도는 것
struct Block { glm::vec3 c, s, ax; float deg, spin; };
static const Block BLOCKS[] = {
    { { 64, 12, 70 }, { 14, 52, 26 }, { 0.3f, 0.2f, 1.0f }, 36.0f, 0.0f },
    { { -48, 70, -12 }, { 12, 46, 24 }, { 1.0f, 0.15f, 0.3f }, 165.0f, 0.0f },
    { { -12, 84, 74 }, { 12, 40, 20 }, { 0.4f, 1.0f, 0.7f }, 0.0f, 1.6f },
    { { 72, 64, -46 }, { 10, 34, 18 }, { 1.0f, 0.0f, 0.4f }, 90.0f, -1.1f },
    { { -70, 22, -40 }, { 16, 30, 30 }, { 0.0f, 0.3f, 1.0f }, -24.0f, 0.0f },
};

// ---- 꼬인 배치: 모두 판상 아파트(창 무늬) 상자를 돌려 쌓는다 ----
static glm::mat4 orient(glm::vec3 fwd, float roll) {      // z 축을 fwd 로, 그 둘레로 roll
    glm::vec3 z = glm::normalize(fwd), x = glm::normalize(glm::cross(fabsf(z.y) < 0.95f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), z)), y = glm::cross(z, x);
    return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(0, 0, 0, 1)) * glm::rotate(glm::mat4(1.0f), roll, { 0, 0, 1 });
}
static float rnd(int i) { return glm::fract(sinf(i * 91.7f + 3.1f) * 43758.5453f); }

// ---- 메시: 구, 원통(반지름 1, z -0.5~0.5), 고리(큰 반지름 1, 굵기 0.22) ----
static Mesh sphereM, cylM, torusM;
static void pushV(std::vector<float>& d, glm::vec3 p, glm::vec3 n) { d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, n.x, n.y, n.z }); }
static void buildMeshes() {
    if (sphereM.vao) return;
    std::vector<float> d;
    const int RINGS = 16, SEGS = 24;
    auto Q = [&](int i, int j) { float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS; return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < RINGS; ++i)
        for (int j = 0; j < SEGS; ++j) {
            glm::vec3 a = Q(i, j), b = Q(i + 1, j), c = Q(i + 1, j + 1), e = Q(i, j + 1);
            for (glm::vec3 p : { a, c, b, a, e, c }) pushV(d, p, p);
        }
    sphereM = uploadMesh(d);
    d.clear();
    const int CS = 20;
    for (int j = 0; j < CS; ++j) {
        float a0 = 2 * PI * j / CS, a1 = 2 * PI * (j + 1) / CS;
        glm::vec3 n0(cosf(a0), sinf(a0), 0), n1(cosf(a1), sinf(a1), 0);
        glm::vec3 lo(0, 0, -0.5f), hi(0, 0, 0.5f);
        pushV(d, n0 + lo, n0); pushV(d, n1 + hi, n1); pushV(d, n1 + lo, n1);
        pushV(d, n0 + lo, n0); pushV(d, n0 + hi, n0); pushV(d, n1 + hi, n1);
        pushV(d, hi, { 0, 0, 1 }); pushV(d, n1 + hi, { 0, 0, 1 }); pushV(d, n0 + hi, { 0, 0, 1 });
        pushV(d, lo, { 0, 0, -1 }); pushV(d, n0 + lo, { 0, 0, -1 }); pushV(d, n1 + lo, { 0, 0, -1 });
    }
    cylM = uploadMesh(d);
    d.clear();
    const int TU = 32, TV = 12;
    const float r = 0.22f;
    auto T = [&](int i, int j, glm::vec3& n) {
        float u = 2 * PI * i / TU, v = 2 * PI * j / TV;
        glm::vec3 c(cosf(u), sinf(u), 0);
        n = c * cosf(v) + glm::vec3(0, 0, sinf(v));
        return c + n * r;
    };
    for (int i = 0; i < TU; ++i)
        for (int j = 0; j < TV; ++j) {
            glm::vec3 na, nb, nc, ne;
            glm::vec3 a = T(i, j, na), b = T(i + 1, j, nb), c = T(i + 1, j + 1, nc), e = T(i, j + 1, ne);
            pushV(d, a, na); pushV(d, b, nb); pushV(d, c, nc);
            pushV(d, a, na); pushV(d, c, nc); pushV(d, e, ne);
        }
    torusM = uploadMesh(d);
}
static void mesh(const Mesh& m, const glm::mat4& M) {
    if (collect) solidOf(M, &m == &sphereM ? K_SPHERE : (&m == &torusM ? K_TORUS : K_BOX));   // 원통은 상자로
    else drawMesh(m, W * M, *curM);
}
// a → b 를 잇는 원통 (반지름 r)
static void tube(glm::vec3 a, glm::vec3 b, float r) { mesh(cylM, tr((a + b) * 0.5f) * orient(b - a, 0.0f) * sc({ r, r, glm::length(b - a) })); }

// ---- 메카 구조물 ----
static const Material MECH = bo::metal({ 0.30f, 0.30f, 0.31f });
static const Material MECH_D = bo::metal({ 0.12f, 0.12f, 0.12f });
static const Material PIPE{ glm::vec3(0.20f), 0.7f, 60.0f, 0.0f, PAT_PLAIN };

// 배관: 제어점을 Catmull-Rom 으로 잇는 굵은 관 + 4m 마다 굵은 고리(이음매). 아파트를 그대로 뚫고 지나간다
static glm::vec3 cr(glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, float t) {
    return 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
}
static void pipe(const std::vector<glm::vec3>& P, float r) {
    std::vector<glm::vec3> pts;
    for (size_t i = 0; i + 1 < P.size(); ++i)
        for (int k = 0; k < 10; ++k) pts.push_back(cr(P[i ? i - 1 : 0], P[i], P[i + 1], P[std::min(i + 2, P.size() - 1)], k / 10.0f));
    pts.push_back(P.back());
    float acc = 0.0f;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        curM = &PIPE;
        tube(pts[i], pts[i + 1], r);
        mesh(sphereM, tr(pts[i]) * sc(glm::vec3(r)));
        acc += glm::length(pts[i + 1] - pts[i]);
        if (acc > 4.0f) {
            acc = 0.0f;
            curM = &MECH_D;
            glm::vec3 dir = pts[i + 1] - pts[i];
            mesh(cylM, tr(pts[i]) * orient(dir, 0) * sc({ r * 1.3f, r * 1.3f, 0.9f }));
        }
    }
}
// 거대 톱니 고리: 테두리 상자 + 바깥 톱니, 축을 중심으로 아주 천천히 돈다. 가운데로 아파트가 꿰여 있다
static void gearRing(glm::vec3 c, glm::vec3 axis, float R, float speed) {
    glm::mat4 base = tr(c) * orient(axis, STILL * speed);
    const int N = 40;
    curM = &MECH;
    for (int k = 0; k < N; ++k) {
        float a = 2 * PI * k / N;
        glm::mat4 m = base * glm::rotate(glm::mat4(1.0f), a, { 0, 0, 1 });
        obox(m * tr({ R, 0, 0 }) * sc({ 3.2f, 2 * PI * R / N + 0.4f, 6.0f }));                 // 테두리
        if (k % 2 == 0) obox(m * tr({ R + 3.0f, 0, 0 }) * sc({ 3.0f, 2.4f, 5.0f }));           // 톱니
        if (k % 5 == 0) { curM = &MECH_D; obox(m * tr({ R * 0.5f, 0, 0 }) * sc({ R, 1.2f, 1.2f })); curM = &MECH; }   // 바큇살
    }
    curM = &MECH_D;
    mesh(cylM, base * sc({ 5.0f, 5.0f, 9.0f }));                                                 // 허브
}
// 피스톤: 바다에서 천장까지, 굵은 실린더 위로 막대가 느리게 오르내린다
static void piston(glm::vec2 p, float phase) {
    float top = bottomAt(p.x, p.y), body = top * 0.45f + sinf(STILL * 0.35f + phase) * 8.0f;
    curM = &MECH_D;
    mesh(cylM, tr({ p.x, body * 0.5f, p.y }) * rot(-90, { 1, 0, 0 }) * sc({ 4.5f, 4.5f, body }));
    for (float y = 4.0f; y < body; y += 7.0f) mesh(cylM, tr({ p.x, y, p.y }) * rot(-90, { 1, 0, 0 }) * sc({ 5.2f, 5.2f, 1.0f }));
    curM = &MECH;
    mesh(cylM, tr({ p.x, (body + top) * 0.5f, p.y }) * rot(-90, { 1, 0, 0 }) * sc({ 2.2f, 2.2f, top - body }));
    curM = &MECH_D;
    obox(tr({ p.x, top - 2.0f, p.y }) * sc({ 12, 4, 12 }));
}
// 거대 기계 팔: 천장에 붙은 어깨 → 팔꿈치 → 손목, 마디마다 유압 실린더. 집게로 아파트 한 동을 비스듬히 쥐고 있다
static void arm(glm::vec3 base, float yaw, float phase) {
    float t = STILL * 0.08f + phase;
    glm::mat4 m = tr(base) * rot(yaw, { 0, 1, 0 });
    glm::vec3 j0(0), dir1 = glm::normalize(glm::vec3(0.0f, -0.75f + sinf(t) * 0.08f, 0.65f));
    glm::vec3 j1 = j0 + dir1 * 42.0f;
    glm::vec3 dir2 = glm::normalize(glm::vec3(0.15f, -0.35f + cosf(t * 1.3f) * 0.1f, 1.0f));
    glm::vec3 j2 = j1 + dir2 * 36.0f;
    auto P = [&](glm::vec3 v) { return glm::vec3(m * glm::vec4(v, 1)); };
    curM = &MECH_D;
    obox(m * sc({ 16, 6, 16 }));
    mesh(sphereM, tr(P(j0)) * sc(glm::vec3(7.0f)));
    mesh(sphereM, tr(P(j1)) * sc(glm::vec3(5.5f)));
    mesh(sphereM, tr(P(j2)) * sc(glm::vec3(4.5f)));
    curM = &MECH;
    obox(tr(P((j0 + j1) * 0.5f)) * orient(P(j1) - P(j0), 0) * sc({ 7, 5, 42 }));
    obox(tr(P((j1 + j2) * 0.5f)) * orient(P(j2) - P(j1), 0) * sc({ 5.5f, 4, 36 }));
    curM = &PIPE;   // 유압 실린더 (마디 옆에 나란히)
    for (float sx : { -4.5f, 4.5f }) {
        glm::vec3 o(sx, 2.0f, 0);
        tube(P(j0 + o + dir1 * 4.0f), P(j1 + o - dir1 * 6.0f), 1.3f);
        tube(P(j1 + o * 0.7f + dir2 * 3.0f), P(j2 + o * 0.7f - dir2 * 5.0f), 1.0f);
    }
    curM = &MECH_D;
    glm::vec3 hand = P(j2 + dir2 * 4.0f);
    glm::mat4 hm = tr(hand) * orient(P(j2 + dir2) - P(j2), 0.4f);
    for (float sx : { -1.0f, 1.0f }) obox(hm * tr({ sx * 9.0f, 0, 7 }) * rot(sx * -12.0f, { 0, 1, 0 }) * sc({ 2.5f, 5, 16 }));   // 집게
    curM = &WIN;
    obox(hm * tr({ 0, 0, 12 }) * rot(70, { 1, 0, 0 }) * rot(20, { 0, 0, 1 }) * sc({ 14, 44, 11 }));   // 쥐고 있는 아파트
}
// 아파트 사이에 끼인 것: 마주 선 두 동 사이에 물체가 꽉 끼어 양쪽 벽을 파고든다
static void wedgePair(glm::vec3 c, float yaw, float gap, float h) {
    curM = &WIN_D;
    glm::mat4 m = tr(c) * rot(yaw, { 0, 1, 0 });
    obox(m * tr({ -gap * 0.5f - 6.0f, 0, 0 }) * rot(-4, { 0, 0, 1 }) * sc({ 12, h, 26 }));
    obox(m * tr({ gap * 0.5f + 6.0f, 0, 0 }) * rot(5, { 0, 0, 1 }) * sc({ 12, h, 26 }));
}

// 2) 소용돌이: 한 점을 향해 아파트들이 방사형으로 꽂혀 천천히 돈다
static void vortex(glm::vec3 c, glm::vec3 axis, float R, int n, float speed) {
    glm::mat4 base = tr(c) * glm::rotate(glm::mat4(1.0f), STILL * speed, glm::normalize(axis)) * orient(axis, 0.0f);
    for (int k = 0; k < n; ++k) {
        float a = k * 2.0f * PI / n, ring = (k & 1) ? 1.0f : 0.62f;
        glm::vec3 d(cosf(a), sinf(a), (rnd(k) - 0.5f) * 0.8f);
        float L = 20.0f + rnd(k + 9) * 18.0f;
        obox(base * tr(d * (R * ring + L * 0.5f)) * orient(d, a * 2.0f) * sc({ 7.0f + rnd(k + 3) * 6.0f, 9.0f, L }));
    }
}
// 3) 엉킨 덩어리: 같은 자리에 아파트 4~5동이 서로 다른 각도로 박혀 하나로 엉겨 있다
static void tangle(glm::vec3 c, int seed) {
    for (int k = 0; k < 5; ++k) {
        int r = seed * 13 + k;
        glm::vec3 ax = glm::normalize(glm::vec3(rnd(r) - 0.5f, rnd(r + 1) - 0.5f, rnd(r + 2) - 0.5f) + glm::vec3(0, 0.01f, 0));
        glm::vec3 off = (glm::vec3(rnd(r + 3), rnd(r + 4), rnd(r + 5)) - 0.5f) * 10.0f;
        obox(tr(c + off) * orient(ax, rnd(r + 6) * 6.0f) * sc({ 8.0f + rnd(r + 7) * 8.0f, 10.0f + rnd(r + 8) * 6.0f, 28.0f + rnd(r + 9) * 24.0f }));
    }
}
// 4) 매듭 통로: 세잎 매듭을 따라 이어진 납작한 통로가 길을 따라 뒤틀리며 공중에 감겨 있다
static void knot(glm::vec3 c, float s, glm::mat4 tilt) {
    const int SEG = 140;
    auto P = [&](float t) { return glm::vec3(sinf(t) + 2.0f * sinf(2 * t), cosf(t) - 2.0f * cosf(2 * t), -sinf(3 * t)) * s; };
    for (int k = 0; k < SEG; ++k) {
        float t0 = k * 2.0f * PI / SEG, t1 = (k + 1) * 2.0f * PI / SEG;
        glm::vec3 a = P(t0), b = P(t1);
        obox(tr(c) * tilt * tr((a + b) * 0.5f) * orient(b - a, t0 * 3.0f) * sc({ 7.0f, 0.8f, glm::length(b - a) + 0.3f }));
    }
}

static void scene() {
    curM = &WIN;
    for (const Block& b : BLOCKS)
        obox(tr(b.c) * glm::rotate(glm::mat4(1.0f), glm::radians(b.deg) + STILL * glm::radians(b.spin), glm::normalize(b.ax)) * sc(b.s));
    vortex({ -56, 52, -58 }, { 0.6f, 0.3f, 1.0f }, 8.0f, 14, 0.02f);
    vortex({ 62, 58, 52 }, { 0.2f, 1.0f, -0.5f }, 6.0f, 10, -0.03f);
    curM = &WIN_D;
    tangle({ 8, 52, -72 }, 3);
    tangle({ -74, 70, 40 }, 4);
    buildMeshes();

    // 메카 구조물
    gearRing({ -62, 22, 46 }, { 1.0f, 0.1f, 0.45f }, 24.0f, 0.04f);
    curM = &WIN;
    obox(tr({ -62, 22, 46 }) * orient({ 1.0f, 0.1f, 0.45f }, 0.6f) * sc({ 12, 10, 70 }));        // 고리에 꿰인 아파트
    arm({ -50, bottomAt(-50, 66) - 3.0f, 66 }, 143.0f, 0.0f);     // 벽 포털 앞(면 가운데 높이)은 비워 둔다
    arm({ 50, bottomAt(50, -64) - 3.0f, -64 }, -38.0f, 2.0f);
    piston({ 40, 8 }, 0.0f);
    piston({ -10, 44 }, 1.7f);
    piston({ -36, -44 }, 3.1f);
    pipe({ { 89, 70, 30 }, { 70, 64, 10 }, { 66, 34, 4 }, { 48, 20, -4 }, { 44, 6, -22 }, { 40, 30, -50 }, { 46, 92, -62 } }, 2.2f);
    pipe({ { -20, 160, 89 }, { -22, 110, 70 }, { -40, 70, 60 }, { -62, 40, 40 }, { -76, 12, 20 }, { -89, 30, 6 } }, 3.0f);
    pipe({ { 10, 120, -40 }, { 20, 80, -60 }, { 8, 52, -72 }, { -14, 30, -66 }, { -30, 4, -52 } }, 1.6f);

    // 아파트 사이에 끼인 것들
    wedgePair({ 68, 30, -6 }, 15.0f, 16.0f, 54.0f);
    curM = &BLACK;
    mesh(sphereM, tr({ 68, 36, -6 }) * sc(glm::vec3(10.5f)));                                     // 끼인 검은 구체
    wedgePair({ -22, 44, 70 }, -30.0f, 12.0f, 40.0f);
    curM = &MECH;
    mesh(torusM, tr({ -22, 52, 70 }) * rot(-30, { 0, 1, 0 }) * rot(80, { 1, 0, 0 }) * sc(glm::vec3(9.5f)));   // 끼인 쇠 고리
    curM = &CONC;
    obox(tr({ -38, 50, -30 }) * rot(37, { 1, 0.4f, 0.2f }) * sc(glm::vec3(17.0f)));            // 두 늘어진 탑 사이에 박힌 거대 정육면체
    curM = &BLACK;
    obox(tr({ 30, 74, 30 }) * rot(-20, { 0.3f, 0, 1 }) * sc({ 3.0f, 30.0f, 3.0f }));            // 늘어진 탑 사이를 꿰뚫은 검은 막대
    curM = &CONC_D;
    knot({ 0, 74, 0 }, 13.0f, rot(28, { 1, 0, 0.3f }) * rot(STILL * 0.6f, { 0, 1, 0 }));
    curM = &BLACK;
}

// 돌린 상자(단위 정육면체 * M)를 겉껍질만 작은 축 정렬 상자로 채운다. 숨은 충돌 상자라 그려지지 않는다
static void solidAt(glm::vec3 c, float side) {
    glm::vec3 s(side);
    if (bo::inPortal(c) || bo::inSpawnHole(c, s)) return;
    Box b{ c, s, CONC_D, true };
    b.hidden = true;
    localBoxes.push_back(b);
}
static void solidOf(const glm::mat4& M, Kind k) {
    glm::vec3 ax[3] = { glm::vec3(M[0]), glm::vec3(M[1]), glm::vec3(M[2]) }, o(M[3]);
    float dim[3] = { glm::length(ax[0]), glm::length(ax[1]), glm::length(ax[2]) };
    if (k == K_TORUS) {     // 고리: 둘레를 따라 굵기만 한 상자
        float R = dim[0], th = R * 0.44f;
        int n = std::max(8, (int)(2 * PI * R / th));
        for (int i = 0; i < n; ++i) { float a = 2 * PI * i / n; solidAt(o + ax[0] * cosf(a) + ax[1] * sinf(a), th); }
        return;
    }
    float full[3] = { dim[0] * (k == K_SPHERE ? 2.0f : 1.0f), dim[1] * (k == K_SPHERE ? 2.0f : 1.0f), dim[2] * (k == K_SPHERE ? 2.0f : 1.0f) };
    float step = glm::clamp(std::max({ full[0], full[1], full[2] }) / 8.0f, 1.5f, 4.5f);
    int n[3];
    float edge[3], side = 0.0f;
    for (int i = 0; i < 3; ++i) { n[i] = std::max(1, (int)ceilf(full[i] / step)); edge[i] = full[i] / n[i]; side = std::max(side, edge[i]); }
    for (int i = 0; i < n[0]; ++i)
        for (int j = 0; j < n[1]; ++j)
            for (int l = 0; l < n[2]; ++l) {
                bool shell = i == 0 || j == 0 || l == 0 || i == n[0] - 1 || j == n[1] - 1 || l == n[2] - 1;
                glm::vec3 f((i + 0.5f) / n[0] - 0.5f, (j + 0.5f) / n[1] - 0.5f, (l + 0.5f) / n[2] - 0.5f);   // -0.5~0.5
                if (k == K_SPHERE) { if (glm::length(f) > 0.5f) continue; shell = glm::length(f) > 0.5f - 1.0f / std::max({ n[0], n[1], n[2] }); f *= 2.0f; }
                if (shell) solidAt(o + ax[0] * f.x + ax[1] * f.y + ax[2] * f.z, side * 1.05f);
            }
}
static void collectSolids() {
    W = glm::mat4(1.0f);
    buildMeshes();
    collect = true;
    scene();
    collect = false;
    // 떠다니는 검은 구체: 움직이는 숨은 상자 하나씩 (update 가 옮긴다)
    for (int i = 0; i < (int)(sizeof(ORBS) / sizeof(ORBS[0])); ++i) {
        Box b{ ORBS[i].p, glm::vec3(ORBS[i].r * 1.6f), BLACK, true };
        b.hidden = true;
        b.moving = true;
        b.mat.texScale = ORB_TAG + (float)i;
        localBoxes.push_back(b);
    }
}
static glm::vec3 orbPos(int i) { return ORBS[i].p + glm::vec3(0, sinf(globalTime * 0.15f + ORBS[i].phase) * 2.0f, 0); }

static void update(float) {
    bool carried = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        int id = (int)(b.mat.texScale - ORB_TAG + 0.5f);
        if (id < 0 || id >= (int)(sizeof(ORBS) / sizeof(ORBS[0]))) continue;
        glm::vec3 lo = b.bmin(), hi = b.bmax();
        glm::vec3 d = ROOM_C + worldOrient * (orbPos(id) - ROOM_C) - b.center;
        b.center += d;
        if (!carried && !player.dead && fabsf(player.pos.y - hi.y) < 0.4f &&
            player.pos.x > lo.x - PLAYER_R && player.pos.x < hi.x + PLAYER_R && player.pos.z > lo.z - PLAYER_R && player.pos.z < hi.z + PLAYER_R) {
            player.pos += d;
            carried = true;
        }
        if (grap.active && !grap.onTrain && !grap.portal && glm::all(glm::greaterThan(grap.anchor, lo - 0.6f)) && glm::all(glm::lessThan(grap.anchor, hi + 0.6f)))
            grap.anchor += d;
    }
}

static void draw() {
    W = roomToWorld();
    scene();
    if (shadowPass) return;
    for (int i = 0; i < (int)(sizeof(ORBS) / sizeof(ORBS[0])); ++i) drawMesh(sphereM, W * tr(orbPos(i)) * sc(glm::vec3(ORBS[i].r)), BLACK);
}

}  // namespace r22

REGISTER_ROOM(RoomDef{ 22, "FALLGRADE", "rooms/room_22.frag", r22::build, r22::update, r22::draw, -1, nullptr, "rooms/room_22_post.glsl" });
