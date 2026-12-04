// 10번 칸: 호그와트 본관 블록아웃 (후보 C). 자료조사·배치도는 assets/rooms/10/LAYOUT.md, concept.svg
// - 1층 대연회장 (y 0~62): 긴 탁자 4줄(엄폐물, 가운데 z -8~8 끊김), -z 쪽 교직원석 단 + 부엉이 연설대 + 모래시계 4개,
//   -z 벽 장미창·깃발, ±x 벽 뾰족 아치 창 5개 + 벽난로 4개, +z 벽 참나무 정문, y 62 나무 트러스, 떠 있는 촛불.
// - 2층 (y 62~140): 네 벽 돌 회랑 3층(y 62/100/138), 초상화, 벽 포털 앞 착지대(y 83), 떠 있는 계단참 6개를 잇는 계단.
//   아래 계단참 4곳의 나가는 계단은 6초 머물고 4초 동안 90도 돈다 (update). 촛불은 위아래로 떠다니고 줄을 걸 수 있다.
// - 3층 (y 145~179): 닫힌 유리 돔 (쇠살, 유리 너머 밤하늘, 돔 뒤는 막힘). 포털 6개는 방 안에 뜬 고리 (PORTALS). 시계는 +z 벽 y 100~138 회랑 사이, 둘레에 톱니바퀴.
#include "blockout.h"

namespace r10 {

const float H = bo::H;
static Material DOME, IRON, STONE, FLAG, OAK, GOLD, CLOTH, CREAM, FLAME, WINDOW, ROSE, EMBER, CANVAS;
static Material BANNER[4], SAND[4], CLOCK;
static std::mt19937 rng(10);
static float U(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// (x, z) 를 y 축으로 k 번 90도 돌린다 ((x,z) → (-z,x)). 네 벽에 같은 배치를 돌려 놓을 때
static glm::vec3 rot(glm::vec3 p, int k) {
    for (int i = 0; i < (k & 3); ++i) p = { -p.z, p.y, p.x };
    return p;
}
// 낮은 점 a 에서 높은 점 b 로 (같은 x 또는 z 축 위) 돌계단. 한 칸 0.5m 이하
static void flightAB(glm::vec3 a, glm::vec3 b, float width, const Material& m) {
    if (a.y > b.y) std::swap(a, b);
    glm::vec3 d = b - a;
    glm::vec3 dir = fabsf(d.x) > fabsf(d.z) ? glm::vec3(d.x > 0 ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, d.z > 0 ? 1.0f : -1.0f);
    int n = std::max(1, (int)ceilf(d.y / 0.5f - 0.001f));
    bo::stairs(a, dir, n, d.y / n, (fabsf(d.x) + fabsf(d.z)) / n, width, m);
}
// 벽에 붙인 판 (벽 k: 0 -z, 1 +x, 2 +z, 3 -x 를 rot 로). u 벽을 따라, y 높이, 크기 w×h, 벽에서 off 만큼 띄움
static void wallPanel(int k, float u, float y, float w, float h, float off, float thick, const Material& m) {
    glm::vec3 c = rot({ u, y, -H + off }, k);
    glm::vec3 s = (k & 1) ? glm::vec3(thick, h, w) : glm::vec3(w, h, thick);
    bo::box(c, s, m, false);
}
// 뾰족 아치 창: 몸통 + 위로 좁아지는 4단
static void lancet(int k, float u, float y0, float w, float h, const Material& m) {
    wallPanel(k, u, y0 + h * 0.4f, w, h * 0.8f, 0.25f, 0.3f, m);
    for (int i = 0; i < 4; ++i) wallPanel(k, u, y0 + h * (0.8f + 0.05f * (i + 0.5f)), w * (1.0f - 0.22f * (i + 1)), h * 0.05f, 0.25f, 0.3f, m);
}
// 움직이는 계단: 계단참 가운데를 축으로, 위 회랑에 닿는 방향 a0 ↔ 90도 돌아 허공으로 뻗는 방향 a1.
// 6초 머물고 4초 동안 돈다. 상자는 축 정렬만 되므로 충돌은 칸마다 2.6m 네모(moving), 모양은 draw 에서 돌린 상자로 그린다
struct Swing { glm::vec3 pivot; float a0, a1, phase; };
static std::vector<Swing> swings;
const int SW_N = 38;                                         // 19m 를 0.5m 씩
const float SW_START = 5.0f, SW_RUN = 25.7f / SW_N, SW_T = 0.8f, TAG = 2000.0f;
static float t10 = 0.0f;
static float swingAngle(const Swing& s) {
    const float HOLD = 6.0f, TURN = 4.0f;
    float u = fmodf(t10 + s.phase, 2.0f * (HOLD + TURN));
    if (u < HOLD) return s.a0;
    if ((u -= HOLD) < TURN) return glm::mix(s.a0, s.a1, glm::smoothstep(0.0f, 1.0f, u / TURN));
    if ((u -= TURN) < HOLD) return s.a1;
    return glm::mix(s.a1, s.a0, glm::smoothstep(0.0f, 1.0f, (u - HOLD) / TURN));
}
// 떠 있는 촛불: (자리, 위상). 지금 바닥 가운데 = 자리 + 위아래 0.8m 흔들림
static std::vector<glm::vec4> candles;
const float CANDLE_TAG = 5000.0f, CANDLE_H = 2.4f;
static glm::vec3 candlePos(const glm::vec4& c) {
    return glm::vec3(c) + glm::vec3(0.25f * sinf(t10 * 0.31f + c.w * 1.7f), 0.8f * sinf(t10 * 0.55f + c.w) - CANDLE_H * 0.5f, 0.25f * cosf(t10 * 0.27f + c.w));
}
static glm::vec3 stepPos(const Swing& s, int i, float a) {   // 칸 i 가운데 (방 좌표)
    float r = SW_START + SW_RUN * (i + 0.5f);
    return s.pivot + glm::vec3(cosf(a) * r, 0.5f * (i + 1) - SW_T * 0.5f, sinf(a) * r);
}

// 유리 돔: 벽 위 y 145 에서 솟아 천장(179.4)에 닿는 닫힌 돔 (room_10.frag 무늬 24). 밑동은 네모 벽에 꽉 차고(초타원)
// 위로 갈수록 둥글어진다. 방이 뒤집히면 돔 자체가 바닥(그릇)이라 돔 뒤쪽은 숨은 상자로 꽉 채워 막는다
const float DOME_Y = 145.0f, DOME_H = 179.4f - 145.0f;
static float domeShape(float el, float az) {   // 높이각 el 에서 방위 az 쪽 수평 반경 (H 단위): 밑은 네모(n 16) → 꼭대기 원(n 2)
    float n = 2.0f + 14.0f * powf(1.0f - el / 1.5707963f, 3.0f);
    return cosf(el) / powf(powf(fabsf(sinf(az)), n) + powf(fabsf(cosf(az)), n), 1.0f / n);
}
static float domeSurfaceY(float x, float z) {    // 수평 자리 (x, z) 위 돔 유리 높이 (돔 밖 모서리는 밑동 높이)
    float d = sqrtf(x * x + z * z) / H, az = atan2f(x, z);
    if (d >= domeShape(0.0f, az)) return DOME_Y;
    float lo = 0.0f, hi = 1.5707963f;
    for (int i = 0; i < 24; ++i) { float m = (lo + hi) * 0.5f; (domeShape(m, az) > d ? lo : hi) = m; }
    return DOME_Y + DOME_H * sinf(lo);
}
// 포털 6개 (+x -x +y -y +z -z): 벽·돔에 박지 않고 방 안 허공에 뜬 고리. 벽 넷은 착지대(y 83) 위, 위는 돔 아래, 아래는 연회장 가운데 통로
const glm::vec3 PORTALS[6] = { { H - 4.0f, 89.7f, 0.0f }, { -H + 4.0f, 89.7f, 0.0f }, { 0.0f, 158.0f, 0.0f },
                               { 0.0f, 1.5f, 0.0f }, { 0.0f, 89.7f, H - 4.0f }, { 0.0f, 89.7f, -H + 4.0f } };
// 시계탑 시계: +z 벽, 위 두 회랑(y 100·138) 사이 벽에 건다. 톱니바퀴 (벽 가로 u, 높이, 지름, 벽에서 거리)
const float CLOCK_Y = 120.0f, CLOCK_D = 30.0f;
static const glm::vec4 GEARS[] = {
    { -17, 131, 12, 0.8f }, { 18, 129, 10, 0.8f }, { -18, 108, 9, 0.8f }, { 17, 109, 12, 0.8f },
    { -25, 121, 7, 0.7f }, { 25, 119, 8, 0.7f },
};
static Mesh domeMesh, ribMesh;
static void pushV(std::vector<float>& v, glm::vec3 p, glm::vec3 n) { v.insert(v.end(), { p.x, p.y, p.z, n.x, n.y, n.z, 1, 1, 1 }); }
static void buildDomeMeshes() {
    if (domeMesh.vao) return;
    // 단위 돔 (y 위, 수평 반경 = domeShape), 안쪽·바깥쪽 둘 다 (면 가림이 켜져 있어도 보이게)
    std::vector<float> d;
    const int NA = 128, NE = 32;
    auto P = [&](int a, int e) {
        float el = 1.5707963f * e / NE, az = 6.2831853f * a / NA, r = domeShape(el, az);
        return glm::vec3(r * sinf(az), sinf(el), r * cosf(az));
    };
    for (int a = 0; a < NA; ++a)
        for (int e = 0; e < NE; ++e) {
            glm::vec3 q[4] = { P(a, e), P(a + 1, e), P(a + 1, e + 1), P(a, e + 1) };
            glm::vec3 n = glm::normalize(glm::cross(q[1] - q[0], q[3] - q[0]) * glm::vec3(1.0f / H, 1.0f / DOME_H, 1.0f / H));
            if (glm::dot(n, q[0]) < 0.0f) n = -n;      // 바깥쪽
            int o[6] = { 0, 1, 2, 0, 2, 3 }, r[6] = { 0, 2, 1, 0, 3, 2 };
            for (int side = 0; side < 2; ++side)
                for (int k = 0; k < 6; ++k) pushV(d, q[side ? r[k] : o[k]], side ? n : -n);
        }
    domeMesh = uploadMesh(d);

    // 쇠 뼈대 (방 좌표 m): 굵은 자오선 16 갈래 + 위도 고리 4 + 밑동 청동 테. 유리 안쪽으로 튀어나온 ㄷ자 띠
    std::vector<float> rb;
    auto S = [&](float el, float az) { float r = domeShape(el, az) * H; return glm::vec3(r * sinf(az), DOME_Y + DOME_H * sinf(el), r * cosf(az)); };
    auto inward = [&](float el, float az) {     // 유리 면의 안쪽 법선 (수치 미분)
        glm::vec3 a = S(el + 0.002f, az) - S(el - 0.002f, az), b = S(el, az + 0.002f) - S(el, az - 0.002f);
        glm::vec3 n = glm::normalize(glm::cross(a, b));
        return glm::dot(n, S(el, az) - glm::vec3(0, DOME_Y, 0)) > 0.0f ? -n : n;
    };
    // 띠 한 조각: 유리 위 두 점 (p0 p1 가 한 끝, q0 q1 이 다른 끝), 안쪽으로 dep 만큼
    auto strip = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 q0, glm::vec3 q1, glm::vec3 n0, glm::vec3 n1, float dep) {
        glm::vec3 P0 = p0 + n0 * dep, P1 = p1 + n0 * dep, Q0 = q0 + n1 * dep, Q1 = q1 + n1 * dep;
        auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 e) {
            glm::vec3 n = glm::normalize(glm::cross(b - a, e - a));
            int o[6] = { 0, 1, 2, 0, 2, 3 }, r[6] = { 0, 2, 1, 0, 3, 2 };
            glm::vec3 v[4] = { a, b, c, e };
            for (int k = 0; k < 6; ++k) pushV(rb, v[o[k]], n);
            for (int k = 0; k < 6; ++k) pushV(rb, v[r[k]], -n);
        };
        quad(P0, P1, Q1, Q0);          // 안쪽 면
        quad(p0, P0, Q0, q0);          // 옆면 둘
        quad(p1, P1, Q1, q1);
    };
    const int RE = 48;
    for (int m = 0; m < 16; ++m) {
        float az = 6.2831853f * m / 16.0f;
        for (int e = 0; e < RE; ++e) {
            float a = 1.5707963f * e / RE, b = 1.5707963f * (e + 1) / RE;
            float wa = 0.45f / std::max(domeShape(a, az) * H, 2.0f), wb = 0.45f / std::max(domeShape(b, az) * H, 2.0f);   // 폭 0.9m
            strip(S(a, az - wa), S(a, az + wa), S(b, az - wb), S(b, az + wb), inward(a, az), inward(b, az), 0.9f);
        }
    }
    const float RINGS[5] = { 0.0f, 0.32f, 0.64f, 0.96f, 1.28f };
    for (int k = 0; k < 5; ++k) {
        float el = RINGS[k], w = k == 0 ? 0.06f : 0.012f, dep = k == 0 ? 1.6f : 0.7f;
        for (int a = 0; a < 128; ++a) {
            float z0 = 6.2831853f * a / 128, z1 = 6.2831853f * (a + 1) / 128;
            strip(S(el, z0), S(el + w, z0), S(el, z1), S(el + w, z1), inward(el + w * 0.5f, z0), inward(el + w * 0.5f, z1), dep);
        }
    }
    ribMesh = uploadMesh(rb);
}

// Meshy 모델 (tools/hogwarts_meshy_gen.py → bake_model.py). bake 때 가장 긴 축 = 1, 바닥 y = 0, 앞이 +z
static const char* DIR = "assets/rooms/10/";
static Model *mTable, *mChair, *mOwl, *mGlass, *mCandle, *mFire, *mPortrait, *mArmor, *mPillar, *mTorch, *mGear;
// 모델 놓기: 바닥 가운데 p, y 축 회전 yaw, 축마다 배율 s
static void put(Model* m, glm::vec3 p, float yaw, glm::vec3 s, glm::vec3 tint = glm::vec3(1.0f), bool collide = true) {
    if (!m) return;
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), s), modelMaterial(tint), collide);
}
static float wallYaw(int k) { return -k * PI * 0.5f; }   // 벽 k 에 등을 대고 방 안을 보게

static void greatHall() {
    // 긴 탁자 4줄: 탁자 + 양옆 벤치 모델을 줄마다 이어 놓는다 (높이 1.5, 폭 8). 가운데 z -8~8 은 비운다
    for (float x : { -36.0f, -12.0f, 12.0f, 36.0f })
        for (auto zz : { glm::vec2(-50, -8), glm::vec2(8, 62) }) {
            float zc = (zz.x + zz.y) * 0.5f, L = zz.y - zz.x;
            if (!mTable) { bo::box({ x, 0.75f, zc }, { 4.0f, 1.5f, L }, OAK); continue; }
            int n = (int)roundf(L / 10.5f);
            for (int i = 0; i < n; ++i)
                put(mTable, { x, 0, zz.x + L * (i + 0.5f) / n }, PI * 0.5f, { L / n, 4.5f, 8.5f });
            // 탁자 위 금 접시·잔 (양쪽 자리마다)
            for (float z = zz.x + 1.0f; z < zz.y - 0.5f; z += 2.0f)
                for (float sx : { -0.9f, 0.9f }) {
                    bo::box({ x + sx, 1.53f, z }, { 0.55f, 0.04f, 0.55f }, GOLD, false);
                    bo::box({ x + sx * 0.55f, 1.75f, z + 0.5f }, { 0.18f, 0.45f, 0.18f }, GOLD, false);
                }
        }
    // 교직원석 단 (z -80~-68, 높이 2.5) + 앞 계단 + 긴 탁자 + 금 부엉이 연설대
    bo::span({ -64, 0, -86 }, { 64, 2.5f, -68 }, FLAG);
    bo::stairs({ 0, 0, -64 }, { 0, 0, -1 }, 5, 0.5f, 0.8f, 40.0f, FLAG);
    bo::box({ 0, 3.15f, -76 }, { 70.0f, 0.3f, 3.0f }, OAK);
    bo::box({ 0, 2.9f, -76 }, { 66.0f, 0.8f, 2.0f }, OAK);
    put(mOwl, { 0, 2.5f, -66.5f }, 0, glm::vec3(6.0f));                              // 금 부엉이 연설대
    for (float x = -30.0f; x <= 30.1f; x += 6.0f) put(mChair, { x, 2.5f, -79.0f }, 0, glm::vec3(4.0f), glm::vec3(1.0f), false);
    for (float x = -33.0f; x <= 33.1f; x += 11.0f) {                               // 교직원석 위 촛대
        put(mCandle, { x, 3.3f, -76.0f }, 0, glm::vec3(1.0f), glm::vec3(1.0f), false);
        bo::box({ x, 4.55f, -76.0f }, { 0.15f, 0.35f, 0.15f }, FLAME, false);
    }
    // 모래시계 4개 (단 뒤 벽 앞, 높이 14): 금 받침·뚜껑 + 보석 빛 유리
    for (int i = 0; i < 4; ++i) {
        float x = -45.0f + 30.0f * i;
        put(mGlass, { x, 2.5f, -84 }, 0, glm::vec3(14.0f), glm::mix(glm::vec3(1.0f), glm::vec3(SAND[i].color), 0.35f));
        bo::light({ x, 9.0f, -80 }, glm::vec3(SAND[i].color) * 0.6f, 14.0f);
    }
    // -z 벽: 장미창 (지름 30) + 아치 창 4개 + 기숙사 깃발 4장 (길이 36)
    wallPanel(0, 0, 38.0f, 33.0f, 33.0f, 0.3f, 0.3f, ROSE);   // 둥근 장미창은 room_10.frag 무늬 23
    for (float u : { -68.0f, -37.0f, 37.0f, 68.0f }) lancet(0, u, 10.0f, 9.0f, 40.0f, WINDOW);
    for (int i = 0; i < 4; ++i) {
        float u = (i < 2 ? -1.0f : 1.0f) * (i % 2 ? 22.0f : 52.0f);
        wallPanel(0, u, 40.0f, 7.0f, 36.0f, 0.6f, 0.2f, BANNER[i]);
        wallPanel(0, u, 58.4f, 8.0f, 0.8f, 0.7f, 0.8f, GOLD);
    }
    // ±x 벽: 아치 창 5개, 사이에 벽난로 4개 (돌 틀 + 불빛)
    for (int k : { 1, 3 }) {
        for (float u : { -60.0f, -30.0f, 0.0f, 30.0f, 60.0f }) lancet(k, u, 8.0f, 12.0f, 44.0f, WINDOW);
        for (float u : { -45.0f, -15.0f, 15.0f, 45.0f }) {
            put(mFire, rot({ u, 0, -H + 1.9f }, k), wallYaw(k), glm::vec3(12.0f));
            wallPanel(k, u, 3.5f, 8.0f, 7.0f, 0.2f, 0.3f, EMBER);
            bo::light(rot({ u, 4.0f, -H + 6.0f }, k), { 1.0f, 0.5f, 0.18f }, 28.0f);
        }
    }
    // +z 벽: 참나무 정문 (폭 12, 높이 10) + 돌 아치 틀
    wallPanel(2, 0, 5.0f, 12.0f, 10.0f, 0.4f, 0.6f, OAK);
    wallPanel(2, 0, 11.0f, 16.0f, 2.0f, 0.5f, 1.0f, STONE);
    for (float u : { -7.0f, 7.0f }) wallPanel(2, u, 5.0f, 2.0f, 10.0f, 0.5f, 1.0f, STONE);
    // 지붕: y 62 해머빔 트러스 (가로 보 + 벽 쪽 받침 3단). 가운데는 열려 있다
    for (float z : { -60.0f, -36.0f, -12.0f, 12.0f, 36.0f, 60.0f }) {
        bo::box({ 0, 60.5f, z }, { 143.4f, 2.0f, 1.6f }, OAK);
        for (float sx : { -1.0f, 1.0f }) {
            if (mPillar) put(mPillar, { sx * 70.0f, 0, z }, 0, { 16.0f, 60.0f, 16.0f });   // 트러스를 받치는 돌 기둥
            else bo::box({ sx * 70.0f, 55.0f, z }, { 1.6f, 10.0f, 1.6f }, OAK);
            for (int i = 0; i < 3; ++i) bo::box({ sx * (66.0f - i * 3.0f), 58.6f - i * 1.4f + 1.4f, z }, { 3.0f, 1.2f, 1.4f }, OAK, false);
        }
    }
    for (float x : { -40.0f, 40.0f }) bo::box({ x, 62.4f, 0 }, { 1.4f, 1.2f, 143.4f }, OAK);
    // 떠 있는 촛불 (y 9~58): 위아래로 천천히 떠다닌다 (draw 가 그림). 줄을 걸 수 있게 보이지 않는 움직이는 상자를 하나씩
    for (int i = 0; i < 180; ++i) {
        glm::vec3 p(U(-66, 66), U(9, 58), U(-66, 70));
        if (fabsf(p.x) < 9 && fabsf(p.z) < 9) continue;
        candles.push_back(glm::vec4(p, U(0.0f, 2.0f * PI)));
        Box b{ candlePos(candles.back()) + glm::vec3(0, 0.3f, 0), { 1.4f, 3.0f, 1.4f }, FLAME, true };
        b.hidden = b.moving = true;
        b.mat.texScale = CANDLE_TAG + (float)(candles.size() - 1);
        localBoxes.push_back(b);
    }
    // 촛불 빛: 탁자 위 낮게 (감쇠가 빨라서 높이 두면 바닥까지 안 닿는다) + 단 위
    for (float x : { -24.0f, 24.0f })
        for (float z : { -40.0f, -18.0f, 22.0f, 48.0f }) bo::light({ x, 10.0f, z }, { 1.0f, 0.66f, 0.34f }, 36.0f);
    for (float x : { -60.0f, 60.0f }) bo::light({ x, 12.0f, 0 }, { 1.0f, 0.66f, 0.34f }, 30.0f);
    bo::light({ 0, 10.0f, -74 }, { 1.0f, 0.7f, 0.4f }, 34.0f);
}

static void staircaseTower() {
    // 네 벽 돌 회랑 3층 (윗면 y, 깊이). 회랑 바닥 + 안쪽 끝 기둥 난간 + 아래 받침 기둥
    const float LV[3] = { 62.0f, 100.0f, 138.0f }, DEP[3] = { 18.0f, 14.0f, 12.0f };
    for (int l = 0; l < 3; ++l) {
        float in = H - DEP[l];
        for (int k = 0; k < 4; ++k) {
            // 벽 k 의 회랑: 모서리끼리 겹치지 않게 짝수 벽은 안쪽 폭만
            float half = (k & 1) ? H : in;
            glm::vec3 c = rot({ 0, LV[l] - 0.6f, -H + DEP[l] * 0.5f }, k);
            glm::vec3 s = (k & 1) ? glm::vec3(DEP[l], 1.2f, 2 * half) : glm::vec3(2 * half, 1.2f, DEP[l]);
            bo::box(c, s, FLAG);
            for (float u = -half + 3.0f; u < half - 2.0f; u += 6.0f) {
                bo::box(rot({ u, LV[l] + 0.6f, -in + 0.3f }, k), { 0.6f, 1.2f, 0.6f }, STONE);
                if (l > 0 && fmodf(u + half - 3.0f, 24.0f) < 1.0f && !(k == 2 && l == 2 && fabsf(u) < 18.0f))   // 아래층에서 올라오는 돌 기둥 (시계 앞은 비움)
                    bo::box(rot({ u, (LV[l - 1] + LV[l]) * 0.5f - 0.6f, -in + 1.0f }, k), { 2.0f, LV[l] - LV[l - 1] - 1.2f, 2.0f }, STONE);
            }
            glm::vec3 rc = rot({ 0, LV[l] + 1.3f, -in + 0.3f }, k);
            bo::box(rc, (k & 1) ? glm::vec3(0.3f, 0.2f, 2 * half) : glm::vec3(2 * half, 0.2f, 0.3f), GOLD, false);
        }
    }
    // 초상화: y 62·100 회랑 벽에 금박 액자 (크기 제각각)
    for (int l = 0; l < 2; ++l)
        for (int k = 0; k < 4; ++k)
            for (float u = -84.0f; u < 84.0f;) {
                float h = U(5.0f, 12.0f), w = mPortrait ? h * 0.6f : U(4.0f, 9.0f), y = LV[l] + U(4.0f, 30.0f - h);
                float uc = u + w * 0.5f;
                bool skip = (fabsf(uc) < 12.0f && fabsf(y + h * 0.5f - 89.7f) < 12.0f)   // 벽 포털 둘레는 비움
                            || fabsf(fabsf(uc) - 60.0f) < 4.0f                            // 갑옷 자리
                            || (k == 2 && l == 1 && fabsf(uc) < 28.0f);                  // 시계 자리
                if (skip) {
                } else if (mPortrait) {
                    put(mPortrait, rot({ uc, y, -H + 0.5f }, k), wallYaw(k), glm::vec3(h), glm::vec3(U(0.8f, 1.1f), U(0.8f, 1.0f), U(0.75f, 1.0f)), false);   // 같은 그림이라 색을 조금씩
                } else {
                    wallPanel(k, uc, y + h * 0.5f, w + 1.0f, h + 1.0f, 0.2f, 0.3f, GOLD);
                    wallPanel(k, uc, y + h * 0.5f, w, h, 0.4f, 0.1f, CANVAS);
                }
                u += w + U(1.5f, 4.0f);
            }
    // 갑옷 (회랑마다 벽 하나에 둘) + 착지대 옆 횃불
    for (int l = 0; l < 2; ++l)
        for (int k = 0; k < 4; ++k)
            for (float u : { -60.0f, 60.0f }) put(mArmor, rot({ u, LV[l], -H + 2.5f }, k), wallYaw(k), glm::vec3(4.5f));
    // 회랑 벽 횃불 + 불빛 (회랑마다 벽 하나에 둘). 촛불 빛이 회랑까지 안 닿아서
    for (int l = 0; l < 2; ++l)
        for (int k = 0; k < 4; ++k)
            for (float u : { -36.0f, 36.0f }) {
                put(mTorch, rot({ u, LV[l] + 5.0f, -H + 0.6f }, k), wallYaw(k), glm::vec3(2.5f), glm::vec3(1.0f), false);
                bo::box(rot({ u, LV[l] + 7.8f, -H + 1.1f }, k), { 0.4f, 0.8f, 0.4f }, FLAME, false);
                bo::light(rot({ u, LV[l] + 8.0f, -H + 5.0f }, k), { 1.0f, 0.6f, 0.28f }, 34.0f);
            }
    for (int k = 0; k < 4; ++k)
        for (float u : { -10.0f, 10.0f }) {
            put(mTorch, rot({ u, 88.0f, -H + 0.6f }, k), wallYaw(k), glm::vec3(2.5f), glm::vec3(1.0f), false);
            bo::box(rot({ u, 90.8f, -H + 1.1f }, k), { 0.4f, 0.8f, 0.4f }, FLAME, false);
        }
    // 벽 포털 착지대 (y 83, 14×14) + 아래 회랑(y 62)까지 벽 따라 내려가는 계단
    for (int k = 0; k < 4; ++k) {
        bo::box(rot({ 0, 82.5f, -H + 7.0f }, k), { 14.0f, 1.0f, 14.0f }, FLAG);
        flightAB(rot({ 49.0f, 62.0f, -H + 7.0f }, k), rot({ 7.0f, 83.0f, -H + 7.0f }, k), 2.6f, FLAG);
        bo::light(rot({ 0, 92.0f, -H + 12.0f }, k), { 1.0f, 0.6f, 0.25f }, 22.0f);   // 착지대 횃불
    }
    // 떠 있는 계단참 + 움직이는 계단 (바람개비): 아래 넷은 y 62 회랑 → 계단참(81) → 다음 벽 y 100 회랑
    for (int k = 0; k < 4; ++k) {
        glm::vec3 L = rot({ -45, 81, -45 }, k);
        bo::box(L - glm::vec3(0, 0.6f, 0), { 10.0f, 1.2f, 10.0f }, FLAG);
        bo::box(L - glm::vec3(0, 3.0f, 0), { 4.0f, 3.6f, 4.0f }, STONE);          // 계단참 아래 받침 덩어리
        flightAB(rot({ -45, 62, -(H - 18.0f) }, k), rot({ -45, 81, -50 }, k), 2.6f, FLAG);
        swings.push_back({ L, PI + k * PI * 0.5f, PI * 0.5f + k * PI * 0.5f, k * 5.0f });   // 나가는 계단은 움직인다 (아래)
    }
    for (int f = 0; f < (int)swings.size(); ++f)
        for (int i = 0; i < SW_N; ++i) {
            Box b{ stepPos(swings[f], i, swingAngle(swings[f])), { 2.6f, SW_T, 2.6f }, FLAG, true };
            b.hidden = b.moving = true;
            b.mat.texScale = TAG + (float)(f * 64 + i);
            localBoxes.push_back(b);
        }
    // 위 둘: y 100 회랑 → 계단참(119) → y 138 회랑
    for (int k : { 0, 2 }) {
        glm::vec3 L = rot({ -30, 119, 0 }, k);
        bo::box(L - glm::vec3(0, 0.6f, 0), { 10.0f, 1.2f, 10.0f }, FLAG);
        bo::box(L - glm::vec3(0, 3.0f, 0), { 4.0f, 3.6f, 4.0f }, STONE);
        flightAB(rot({ -(H - 14.0f), 100, 0 }, k), rot({ -35, 119, 0 }, k), 2.6f, FLAG);
        flightAB(rot({ -30, 119, -5 }, k), rot({ -30, 138, -(H - 12.0f) }, k), 2.6f, FLAG);
        bo::light(L + glm::vec3(0, 4, 0), { 1.0f, 0.62f, 0.3f }, 26.0f);
    }
}

static void enchantedCeiling() {
    // 돔은 draw 에서 메쉬로 그린다 (buildDomeMeshes). 돔 뒤쪽(돔 ~ 천장)은 2.5m 칸마다 숨은 기둥 상자로 채워 못 지나가게, 줄은 걸린다.
    // 칸 바닥 = 칸 네 모서리 중 가장 낮은 유리 높이 (유리 뒤로 틈이 안 생기게). x 줄에서 높이가 0.3m 안으로 같은 칸끼리는 합친다
    const float C = 2.5f;
    const int NC = (int)ceilf(2.0f * H / C);
    for (int iz = 0; iz < NC; ++iz) {
        float z0 = -H + iz * C, z1 = std::min(H, z0 + C);
        int start = 0;
        float runY = 0.0f;
        for (int ix = 0; ix <= NC; ++ix) {
            float y = 0.0f;
            if (ix < NC) {
                float x0 = -H + ix * C, x1 = std::min(H, x0 + C);
                y = std::min(std::min(domeSurfaceY(x0, z0), domeSurfaceY(x1, z0)), std::min(domeSurfaceY(x0, z1), domeSurfaceY(x1, z1)));
            }
            if (ix > start && (ix == NC || fabsf(y - runY) > 0.3f)) {
                float x0 = -H + start * C, x1 = std::min(H, -H + ix * C);
                Box b{ { (x0 + x1) * 0.5f, (runY + bo::TOP) * 0.5f, (z0 + z1) * 0.5f }, { x1 - x0, bo::TOP - runY, z1 - z0 }, STONE, true };
                b.hidden = true;
                localBoxes.push_back(b);
                start = ix;
            }
            if (ix == start) runY = y;
            else runY = std::min(runY, y);
        }
    }
    for (int k = 0; k < 4; ++k) bo::light(rot({ 0, 155, -50 }, k), { 0.42f, 0.5f, 0.85f }, 70.0f);   // 달빛 남색
    // 시계: 판 하나에 room_10.frag 무늬 22 (청록 유리·로마 숫자·작은 문자판), 둘레에 황동 톱니바퀴 (draw). 판·톱니에 줄을 걸 수 있다
    bo::box(rot({ 0, CLOCK_Y, -H + 1.6f }, 2), { CLOCK_D, CLOCK_D, 0.6f }, CLOCK);
    for (const glm::vec4& g : GEARS) {
        Box b{ rot({ g.x, g.y, -H + g.w }, 2), { g.z, g.z, 1.2f }, GOLD, true };
        b.hidden = true;
        localBoxes.push_back(b);
    }
    bo::light(rot({ 0, CLOCK_Y, -H + 12 }, 2), { 1.0f, 0.72f, 0.4f }, 34.0f);   // 시계·톱니를 비추는 주황 등
}

static void update(float dt) {
    t10 += dt;
    // 계단 칸 충돌 상자를 옮기고, 그 위에 선 플레이어와 거기 걸린 줄 끝도 같이 옮긴다 (방 3 과 같은 방식)
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        glm::vec3 target;
        if (b.mat.texScale >= CANDLE_TAG) {
            int c = (int)(b.mat.texScale - CANDLE_TAG + 0.5f);
            if (c >= (int)candles.size()) continue;
            target = candlePos(candles[c]) + glm::vec3(0, CANDLE_H * 0.5f, 0);
        } else {
            int id = (int)(b.mat.texScale - TAG + 0.5f), f = id / 64, i = id % 64;
            if (id < 0 || f >= (int)swings.size()) continue;
            target = stepPos(swings[f], i, swingAngle(swings[f]));
        }
        glm::vec3 lo = b.bmin(), hi = b.bmax();
        glm::vec3 d = ROOM_C + worldOrient * (target - ROOM_C) - b.center;
        if (glm::dot(d, d) < 1e-10f) continue;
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
}

static void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            glUniform1f(::U(sceneProg, "roomTime"), t10);   // room_10.frag: 촛불 흔들림
            glm::mat3 inv = glm::transpose(worldOrient);     // room_10.frag: 큐브가 돌아도 하늘 "위" 는 방 천장 쪽
            glUniformMatrix3fv(::U(sceneProg, "worldToRoom"), 1, GL_FALSE, &inv[0][0]);
        }
    }
    // 엔진(render.cpp)은 큐브가 돌아 맨 위로 온 외벽 면을 빼서 바깥 하늘을 보인다. 이 방은 닫힌 성이라 그 면도 그려 막는다
    if (!shadowPass)
        for (const Box& b : boxes)
            if (b.shellDir != glm::vec3(0.0f) && (b.shellDir.y > 0.5f || (rotAnimActive && glm::dot(b.shellDir, preTopDir) > 0.5f)))
                drawMesh(cubeMesh, TRS(b.center, b.size), b.mat);
    glm::mat4 W = roomToWorld();
    for (const Swing& s : swings) {
        float a = swingAngle(s);
        glm::mat4 R = glm::rotate(glm::mat4(1.0f), -a, glm::vec3(0, 1, 0));
        for (int i = 0; i < SW_N; ++i)
            drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), stepPos(s, i, a)) * R * glm::scale(glm::mat4(1.0f), { SW_RUN, SW_T, 2.6f }), FLAG);
    }
    const Material cm = modelMaterial();
    Material gm = modelMaterial({ 1.8f, 1.4f, 0.85f });   // 톱니바퀴: 밤에도 황동으로 보이게 밝히고 살짝 빛나게
    gm.emissive = 0.12f;
    // 돔 (그림자는 안 드리움: 드리우면 달빛이 다 막힌다)
    if (!shadowPass) {
        drawMesh(domeMesh, W * glm::translate(glm::mat4(1.0f), glm::vec3(0, DOME_Y, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(H, DOME_H, H)), DOME);
        drawMesh(ribMesh, W, IRON);
    }
    // 시계 톱니바퀴: 이웃끼리 반대로 돈다 (작을수록 빨리)
    for (int i = 0; i < (int)(sizeof(GEARS) / sizeof(GEARS[0])); ++i) {
        const glm::vec4& g = GEARS[i];
        float spin = (i % 2 ? -1.0f : 1.0f) * t10 * 2.2f / g.z;
        if (mGear) drawModel(mGear, W * glm::translate(glm::mat4(1.0f), rot({ g.x, g.y, -H + g.w }, 2)) * glm::rotate(glm::mat4(1.0f), spin, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.z)), gm);
    }
    for (const glm::vec4& c : candles) {
        glm::vec3 p = candlePos(c);
        if (mCandle) drawModel(mCandle, W * glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), glm::vec3(CANDLE_H)), cm);
        else drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), p + glm::vec3(0, CANDLE_H * 0.5f, 0)) * glm::scale(glm::mat4(1.0f), { 0.5f, CANDLE_H, 0.5f }), CREAM);
        if (!shadowPass) drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), p + glm::vec3(0, CANDLE_H + 0.3f, 0)) * glm::scale(glm::mat4(1.0f), { 0.3f, 0.7f, 0.3f }), FLAME);
    }
}

void build() {
    swings.clear();
    candles.clear();
    STONE = bo::mat({ 0.54f, 0.49f, 0.42f }, TEX_CONCRETE, 8.0f);
    FLAG = bo::mat({ 0.66f, 0.61f, 0.52f }, TEX_TILE, 6.0f);
    OAK = bo::mat({ 0.23f, 0.165f, 0.12f }, TEX_PANEL, 4.0f, 0.25f, 24.0f);
    GOLD = bo::metal({ 0.69f, 0.55f, 0.24f });
    CLOTH = bo::mat({ 0.86f, 0.82f, 0.72f }, -1);
    CREAM = bo::glow({ 0.95f, 0.9f, 0.78f }, 0.6f);
    FLAME = bo::glow({ 1.0f, 0.7f, 0.3f }, 4.0f);
    FLAME.pattern = 20;                   // room_10.frag: 흔들리는 불꽃
    WINDOW = bo::glow({ 0.42f, 0.5f, 0.7f }, 0.9f);
    ROSE = bo::glow({ 0.55f, 0.38f, 0.62f }, 1.2f);
    EMBER = bo::glow({ 1.0f, 0.42f, 0.12f }, 2.5f);
    CANVAS = bo::mat({ 0.25f, 0.2f, 0.16f }, -1);
    const glm::vec3 house[4] = { { 0.55f, 0.08f, 0.1f }, { 0.08f, 0.35f, 0.18f }, { 0.1f, 0.18f, 0.5f }, { 0.85f, 0.65f, 0.12f } };
    FLAG.pattern = 21;                   // room_10.frag: 요크석 판석
    DOME = bo::glow({ 0.106f, 0.137f, 0.25f }, 0.7f);
    DOME.pattern = 24;                   // room_10.frag: 유리 돔
    IRON = bo::metal({ 0.16f, 0.15f, 0.15f });
    CLOCK = bo::glow({ 0.95f, 0.9f, 0.78f }, 1.0f);
    CLOCK.pattern = 22;                  // room_10.frag: 시계판
    buildDomeMeshes();
    WINDOW.pattern = 19;                 // room_10.frag: 스테인드글라스
    ROSE.pattern = 23;                   // room_10.frag: 둥근 장미창
    for (int i = 0; i < 4; ++i) {
        BANNER[i] = bo::mat(house[i], -1);
        SAND[i] = bo::glow(house[i] * 1.4f, 1.5f);
    }
    rng.seed(10);
    preloadModels(DIR, { "long_table", "staff_chair", "owl_lectern", "hourglass", "candle", "fireplace", "portrait", "armor", "pillar", "torch", "gear" });
    mTable = loadModel(DIR, "long_table"); mChair = loadModel(DIR, "staff_chair"); mOwl = loadModel(DIR, "owl_lectern");
    mGlass = loadModel(DIR, "hourglass"); mCandle = loadModel(DIR, "candle"); mFire = loadModel(DIR, "fireplace");
    mPortrait = loadModel(DIR, "portrait"); mArmor = loadModel(DIR, "armor"); mPillar = loadModel(DIR, "pillar"); mTorch = loadModel(DIR, "torch");
    mGear = loadModel(DIR, "gear"); 
    for (Model* m : { mTable, mChair, mGlass, mCandle, mFire, mPortrait, mArmor, mPillar, mTorch, mGear })   // 여러 개 놓는 모델은 인스턴싱
        if (m) registerInstanced(&m->mesh, m->tex);
    addRoomShell(STONE.color, FLAG.color);   // 닫힌 방: 사암 벽, 요크석 바닥
    greatHall();
    staircaseTower();
    enchantedCeiling();
}

}  // namespace r10

REGISTER_ROOM(RoomDef{ 10, "HOGWARTS", "rooms/room_10.frag", r10::build, r10::update, r10::draw, STYLE_REAL, r10::PORTALS });
