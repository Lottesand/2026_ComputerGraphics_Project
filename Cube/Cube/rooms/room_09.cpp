// 9번 칸: 프루티거 에어로. 2000년대 맑은 미래: 파란 하늘 벽화, 잔디 언덕, 곡선 흰 탑, 유리 비눗방울, 초록 유리 지구본, 수족관 라운지
// 아래(0~20m): 계단식 잔디 언덕, 물웅덩이(물결빛), 분수, 유리 온실, 나무, 동쪽 "아쿠아 라운지"(흰 곡면 실내 + 수족관 벽 + 소파·알 의자·화분·고리 조명, 나선 계단 → 잔디 옥상)
// 중간(20~80m): 흰 탑 4개 + 유리 다리 + 꺾인 계단, 잔디 뜬섬, 크고 작은 비눗방울(큰 것은 줄을 걸 수 있다), 열기구
// 위(80m+): 초록 유리 지구본(100m), 구름, 해. 가장자리에 생성 모델 랜드마크: 곡선 주거탑 2, 후광 첨탑, 잔디 지붕 원형 정자
// 셰이더: room_09.frag (하늘 벽화·잔디·물·비눗방울·지구본·수족관·광택 흰 곡면, 화면 전체 색감)
#include "blockout.h"

static const char* DIR = "assets/rooms/09/";

// 무늬 번호는 room_09.frag 와 같다
static const Material GRASS = bo::mat({ 0.38f, 0.78f, 0.30f }, TEX_CONCRETE, 8.0f, 0.25f, 24.0f);
static const Material GRASS2 = bo::mat({ 0.46f, 0.84f, 0.34f }, TEX_CONCRETE, 8.0f, 0.25f, 24.0f);
static const Material WHITE{ glm::vec3(0.84f, 0.89f, 0.94f), 0.9f, 96.0f, 0.0f, 15 };
static const Material GLASS = bo::mat({ 0.60f, 0.85f, 0.98f }, TEX_GLASS, 4.0f, 0.9f, 96.0f);
static const Material WATER{ glm::vec3(0.15f, 0.55f, 0.95f), 1.0f, 128.0f, 0.0f, 16 };
static const Material LIME{ glm::vec3(0.55f, 0.92f, 0.2f), 0.8f, 64.0f, 0.0f, 15 };
static const Material AQUA{ glm::vec3(0.2f, 0.8f, 0.88f), 0.8f, 64.0f, 0.0f, 15 };
static const Material CHROME = bo::metal({ 0.85f, 0.90f, 0.95f });
static const Material TANKGLASS{ glm::vec3(0.4f, 0.9f, 1.0f), 1.0f, 128.0f, 0.0f, 12 };
static const Material TANKBACK{ glm::vec3(0.2f, 0.7f, 0.9f), 0.2f, 16.0f, 0.0f, 17 };
static const Material BUBBLE{ glm::vec3(0.85f, 0.97f, 1.0f), 1.0f, 128.0f, 0.0f, 11 };
static const Material GLOBE{ glm::vec3(0.4f, 0.9f, 0.5f), 1.0f, 128.0f, 0.15f, 13 };
static const Material CLOUD{ glm::vec3(0.97f, 0.99f, 1.0f), 0.2f, 12.0f, 0.25f, 15 };
static const Material SUN = bo::glow({ 1.0f, 0.95f, 0.72f }, 4.0f);
static const Material RINGW = bo::glow({ 0.9f, 0.98f, 1.0f }, 1.8f);
static const Material RINGB = bo::glow({ 0.25f, 0.75f, 1.0f }, 2.2f);
static const Material JET = bo::glow({ 0.55f, 0.92f, 1.0f }, 2.0f);
static const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
static const Material SKYDOME{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 18 };

// ---------------- 코드로 만드는 구·고리 메쉬 (비눗방울·지구본·구름·해·고리 조명) ----------------
static Mesh sphereMesh, torusMesh;
static void buildMeshes() {
    if (sphereMesh.vao) return;
    std::vector<float> v;
    const int LA = 18, LO = 32;
    auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < LA; ++i)
        for (int j = 0; j < LO; ++j) {
            float t0 = PI * i / LA, t1 = PI * (i + 1) / LA, p0 = 2 * PI * j / LO, p1 = 2 * PI * (j + 1) / LO;
            glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
            pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);     // 바깥에서 보아 반시계
            pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
        }
    sphereMesh = uploadMesh(v);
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
}

struct Bubble { glm::vec3 c; float r, phase; };
struct Ring { glm::vec3 c; float r; bool blue; };
struct Balloon { glm::vec3 center; float radius, speed, phase, yaw0; };
static std::vector<Bubble> bubbles, clouds;
static std::vector<Ring> rings;
static std::vector<Balloon> balloons;
static Model *mBalloon;
static const glm::vec3 GLOBE_C(0.0f, 100.0f, 0.0f), SUN_C(-62.0f, 158.0f, -62.0f);
static const float GLOBE_R = 13.0f;

namespace { struct AB { glm::vec3 lo, hi; }; }
static std::vector<AB> reserved;
static bool freeAt(glm::vec3 lo, glm::vec3 hi) {
    for (const AB& b : reserved)
        if (lo.x < b.hi.x && hi.x > b.lo.x && lo.y < b.hi.y && hi.y > b.lo.y && lo.z < b.hi.z && hi.z > b.lo.z) return false;
    return true;
}
static void reserve(glm::vec3 lo, glm::vec3 hi) { reserved.push_back({ glm::min(lo, hi), glm::max(lo, hi) }); }

// 보이지 않는 충돌 상자 (구·모델에 줄을 걸고 올라설 수 있게)
static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    if (bo::inPortal(c)) return;
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    localBoxes.push_back(b);
}
// 반투명 유리 상자 (불투명한 것을 다 그린 뒤 그려진다)
static void glassBox(glm::vec3 c, glm::vec3 s, const Material& m) {
    if (bo::inPortal(c)) return;
    Box b{ c, s, m, true };
    b.glassy = true;
    localBoxes.push_back(b);
}

static glm::mat4 place(glm::vec3 p, float yawDeg, glm::vec3 s) {
    return glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), s);
}
static void model(Model* m, glm::vec3 p, float yaw, glm::vec3 s, bool collide) {
    if (m) addModel(m, place(p, yaw, s), modelMaterial(), collide);
}

// 둥근 느낌 상자: 모서리를 e 만큼 깎은 상자 셋
static void pod(glm::vec3 c, glm::vec3 s, float e, const Material& m, bool solid = true) {
    bo::box(c, { s.x, s.y - 2 * e, s.z - 2 * e }, m, solid);
    bo::box(c, { s.x - 2 * e, s.y, s.z - 2 * e }, m, solid);
    bo::box(c, { s.x - 2 * e, s.y - 2 * e, s.z }, m, solid);
}

// 계단식 잔디 언덕: 칸마다 0.5m 오르고 0.6m 좁아짐
static float hill(float cx, float cz, float r0) {
    int n = (int)((r0 - 2.0f) / 0.6f);
    for (int i = 0; i < n; ++i) {
        float rr = r0 - 0.6f * i;
        bo::slab(cx, cz, 0.5f * (i + 1), 2.0f * rr, 2.0f * rr, (i % 2) ? GRASS2 : GRASS, 0.5f);
    }
    return 0.5f * n;
}

// 물웅덩이: 0.7m 흰 턱 + 0.4m 물
static void pool(float x, float z, float w, float d) {
    float t = 0.8f;
    bo::box({ x, 0.35f, z - d * 0.5f + t * 0.5f }, { w, 0.7f, t }, WHITE);
    bo::box({ x, 0.35f, z + d * 0.5f - t * 0.5f }, { w, 0.7f, t }, WHITE);
    bo::box({ x - w * 0.5f + t * 0.5f, 0.35f, z }, { t, 0.7f, d - 2 * t }, WHITE);
    bo::box({ x + w * 0.5f - t * 0.5f, 0.35f, z }, { t, 0.7f, d - 2 * t }, WHITE);
    bo::slab(x, z, 0.4f, w - 2 * t, d - 2 * t, WATER, 0.4f);
}

// 꺾인 계단: 칸 0.5m 오름, 5m 마다 층참
static glm::vec3 switchback(float cx, float cz, float y0, float y1, bool alongX, const Material& m, const Material& spine) {
    const float rise = 0.5f, run = 1.0f, w = 3.0f, len = 10.0f;
    glm::vec3 A = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    glm::vec3 P = alongX ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
    glm::vec3 C(cx, 0, cz), land(cx, y0, cz);
    float y = y0;
    for (int i = 0; y < y1 - 0.01f; ++i) {
        float d = (i % 2 == 0) ? 1.0f : -1.0f;
        glm::vec3 from = C - A * (len * 0.5f * d) - P * (w * 0.5f * d);
        from.y = y;
        bo::stairs(from, A * d, 10, rise, run, w, m);
        y += 10 * rise;
        glm::vec3 lc = C + A * ((len * 0.5f + w * 0.5f) * d);
        bo::slab(lc.x, lc.z, y, alongX ? w : 2 * w, alongX ? 2 * w : w, m, 0.6f);
        land = glm::vec3(lc.x, y, lc.z);
    }
    bo::box({ cx, (y0 + y1) * 0.5f, cz }, alongX ? glm::vec3(len, y1 - y0, 0.3f) : glm::vec3(0.3f, y1 - y0, len), spine);
    return land;
}

// 가는 흰 탑: 줄기 + 크롬 고리 + 20·40·60m 둥근 데크 + 꼭대기 유리 공. sz ≠ 0 이면 그쪽에 0→60m 유리 계단
static void tower(float cx, float cz, float h, float sz) {
    bo::column(cx, cz, 0.0f, h, 4.0f, WHITE);
    for (float y = 10.0f; y < h; y += 10.0f) bo::box({ cx, y, cz }, { 5.0f, 0.4f, 5.0f }, CHROME);
    for (float y : { 20.0f, 40.0f, 60.0f }) pod({ cx, y - 0.6f, cz }, { 16.0f, 1.2f, 16.0f }, 0.5f, y == 40.0f ? GLASS : WHITE);
    pod({ cx, 62.5f, cz }, { 6.0f, 5.0f, 6.0f }, 1.5f, WHITE);
    bubbles.push_back({ glm::vec3(cx, h + 4.5f, cz), 4.5f, 0.0f });
    hiddenBox({ cx, h + 4.5f, cz }, glm::vec3(6.0f));
    reserve({ cx - 9.0f, 0.0f, cz - 9.0f }, { cx + 9.0f, h + 9.0f, cz + 9.0f });
    if (sz != 0.0f) {
        switchback(cx, cz + sz * 13.0f, 0.0f, 60.0f, true, GLASS, WHITE);
        for (float y : { 20.0f, 40.0f, 60.0f })
            bo::span({ cx - 8.0f, y - 0.6f, cz + sz * 7.0f }, { cx - 5.0f, y, cz + sz * 10.0f }, GLASS);
        reserve({ cx - 9.0f, 0.0f, cz + sz * 9.0f }, { cx + 9.0f, 64.0f, cz + sz * 17.0f });
    }
}

static void glassBridge(glm::vec3 a, glm::vec3 b) {
    bo::bridge(a, b, 4.0f, GLASS, 1.0f, &CHROME);
    reserve(a - glm::vec3(3.0f, 2.0f, 3.0f), b + glm::vec3(3.0f, 3.5f, 3.0f));
}

// ---------------- 아쿠아 라운지: x 55~83, z 9~37 (서쪽이 트인 흰 곡면 실내) ----------------
static void lounge(Model* sofa, Model* table, Model* monstera, Model* kelp, Model* desk, Model* egg) {
    const float X0 = 55.0f, X1 = 83.0f, Z0 = 9.0f, Z1 = 37.0f, CEIL = 12.5f;
    reserve({ X0 - 2, 0, Z0 - 2 }, { X1 + 2, CEIL + 3, Z1 + 2 });
    bo::span({ X0, 0.0f, Z0 }, { X1, 0.3f, Z1 }, WHITE);                       // 광택 바닥
    // 옆벽 둘 (z), 모서리는 둥글게 깎은 기둥
    bo::span({ X0 + 3, 0.3f, Z0 }, { X1, CEIL, Z0 + 0.6f }, WHITE);
    bo::span({ X0 + 3, 0.3f, Z1 - 0.6f }, { X1, CEIL, Z1 }, WHITE);
    for (float z : { Z0 + 1.2f, Z1 - 1.2f }) pod({ X0 + 1.5f, CEIL * 0.5f + 0.15f, z }, { 3.0f, CEIL - 0.3f, 2.4f }, 0.9f, WHITE);
    for (glm::vec2 c : { glm::vec2(X1 - 1.4f, Z0 + 1.4f), glm::vec2(X1 - 1.4f, Z1 - 1.4f) })
        pod({ c.x, CEIL * 0.5f + 0.15f, c.y }, { 2.8f, CEIL - 0.3f, 2.8f }, 0.9f, WHITE);
    // 동쪽 벽 = 큰 수족관: 흰 받침 + 물속 뒷벽 + 해초 + 앞 유리 + 위 머리판
    bo::span({ X1 - 3.4f, 0.3f, Z0 + 2.8f }, { X1, 1.3f, Z1 - 2.8f }, WHITE);
    bo::span({ X1 - 0.4f, 1.3f, Z0 + 2.8f }, { X1, 10.5f, Z1 - 2.8f }, TANKBACK);
    bo::span({ X1 - 3.4f, 10.5f, Z0 + 2.8f }, { X1, CEIL, Z1 - 2.8f }, WHITE);
    glassBox({ X1 - 3.2f, 5.9f, (Z0 + Z1) * 0.5f }, { 0.15f, 9.2f, Z1 - Z0 - 5.6f }, TANKGLASS);
    for (int i = 0; i < 7; ++i)
        model(kelp, { X1 - 1.6f, 1.3f, Z0 + 4.5f + i * 3.2f }, i * 47.0f, glm::vec3(1.0f, 2.3f + 0.3f * (i % 3), 1.0f), false);
    // 둥근 수족관 기둥 (안쪽 모서리): 디더 유리 원통 대신 구 무늬 기둥 + 해초
    {
        glm::vec3 tc(X0 + 6.0f, 0.3f, Z1 - 5.0f);
        bo::span({ tc.x - 2.6f, 0.3f, tc.z - 2.6f }, { tc.x + 2.6f, 1.0f, tc.z + 2.6f }, WHITE);
        bo::span({ tc.x - 2.6f, CEIL - 1.0f, tc.z - 2.6f }, { tc.x + 2.6f, CEIL, tc.z + 2.6f }, WHITE);
        bo::span({ tc.x - 0.3f, 1.0f, tc.z - 2.2f }, { tc.x + 0.3f, CEIL - 1.0f, tc.z + 2.2f }, TANKBACK);
        glassBox({ tc.x, CEIL * 0.5f, tc.z }, { 4.8f, CEIL - 2.0f, 4.8f }, TANKGLASS);
        model(kelp, { tc.x + 1.2f, 1.0f, tc.z }, 10.0f, glm::vec3(0.9f, 2.6f, 0.9f), false);
        model(kelp, { tc.x - 1.2f, 1.0f, tc.z + 0.5f }, 130.0f, glm::vec3(0.8f, 2.2f, 0.8f), false);
    }
    // 천장 (나선 계단 자리 9x9 를 비움) + 잔디 옥상 + 흰 난간
    bo::span({ X0, CEIL, Z0 }, { X1, CEIL + 0.8f, Z1 - 9.0f }, WHITE);
    bo::span({ X0, CEIL, Z1 - 9.0f }, { X1 - 9.0f, CEIL + 0.8f, Z1 }, WHITE);
    bo::span({ X0 + 0.5f, CEIL + 0.8f, Z0 + 0.5f }, { X1 - 0.5f, CEIL + 1.0f, Z1 - 9.5f }, GRASS);
    bo::span({ X0, CEIL + 0.8f, Z0 }, { X1, CEIL + 2.0f, Z0 + 0.3f }, GLASS);
    bo::span({ X1 - 0.3f, CEIL + 0.8f, Z0 }, { X1, CEIL + 2.0f, Z1 }, GLASS);
    bo::spiral(X1 - 4.5f, Z1 - 4.5f, 2.6f, 0.3f, CEIL + 0.8f, 2.0f, WHITE, &WHITE);
    // 가구: 소파 둘 + 탁자, 알 의자 셋, 화분, 안내 데스크, 둥근 단
    model(sofa, { 70.0f, 0.3f, 18.0f }, 180.0f, glm::vec3(1.3f), true);
    model(sofa, { 70.0f, 0.3f, 28.5f }, 0.0f, glm::vec3(1.3f), true);
    model(table, { 70.0f, 0.3f, 23.2f }, 0.0f, glm::vec3(1.4f), true);
    model(egg, { 63.0f, 0.3f, 14.0f }, 40.0f, glm::vec3(1.1f), true);
    model(egg, { 64.5f, 0.3f, 32.0f }, 150.0f, glm::vec3(1.1f), true);
    model(egg, { 76.0f, 0.3f, 23.0f }, 270.0f, glm::vec3(1.1f), true);
    for (glm::vec3 p : { glm::vec3(57.5f, 0.3f, 11.5f), glm::vec3(78.5f, 1.3f, 12.0f), glm::vec3(66.0f, 0.3f, 35.0f), glm::vec3(74.5f, 0.3f, 34.5f), glm::vec3(58.0f, 0.3f, 24.0f) })
        model(monstera, p, p.x * 13.0f, glm::vec3(1.5f), false);
    model(desk, { 60.0f, 0.3f, 19.0f }, 0.0f, glm::vec3(0.9f), true);
    pod({ 64.0f, 0.55f, 24.5f }, { 6.0f, 0.5f, 6.0f }, 1.2f, WHITE);
    pod({ 64.0f, 0.9f, 24.5f }, { 4.0f, 0.3f, 4.0f }, 0.9f, AQUA);
    // 앞쪽(서쪽) 트인 면: 가는 흰 기둥 + 유리 차양
    for (float z : { 16.0f, 30.0f }) bo::column(X0 + 0.5f, z, 0.3f, CEIL, 0.6f, WHITE);
    bo::span({ X0 - 4.0f, CEIL + 0.2f, Z0 }, { X0, CEIL + 0.6f, Z1 }, GLASS);
    // 고리 조명 + 매다는 줄, 실내 비눗방울
    for (Ring r : { Ring{ { 69.0f, 9.6f, 23.0f }, 3.4f, false }, Ring{ { 69.5f, 8.9f, 23.5f }, 2.4f, true }, Ring{ { 68.6f, 8.3f, 22.6f }, 1.6f, false },
                    Ring{ { 62.0f, 9.2f, 15.0f }, 2.0f, true }, Ring{ { 62.5f, 8.6f, 15.3f }, 1.3f, false } }) {
        rings.push_back(r);
        for (int k = 0; k < 3; ++k) {
            float a = k * 2.094f;
            bo::box({ r.c.x + cosf(a) * r.r, (r.c.y + CEIL) * 0.5f, r.c.z + sinf(a) * r.r }, { 0.04f, CEIL - r.c.y, 0.04f }, CHROME, false);
        }
    }
    for (glm::vec4 b : { glm::vec4(74, 7.5f, 16, 0.7f), glm::vec4(72.5f, 6.0f, 14.5f, 0.35f), glm::vec4(66, 6.5f, 29, 0.55f), glm::vec4(77, 8.5f, 30, 0.9f), glm::vec4(60, 5.5f, 27, 0.4f) })
        bubbles.push_back({ glm::vec3(b), b.w, b.x });
    bo::light({ 69.0f, 9.0f, 23.0f }, glm::vec3(0.85f, 0.97f, 1.0f) * 2.0f, 16.0f);
    bo::light({ 62.0f, 8.6f, 15.0f }, glm::vec3(0.6f, 0.9f, 1.0f) * 1.5f, 12.0f);
    bo::light({ X1 - 2.0f, 6.0f, 23.0f }, glm::vec3(0.3f, 0.85f, 1.0f) * 1.8f, 14.0f);
    bo::light({ X0 + 6.0f, 6.0f, Z1 - 5.0f }, glm::vec3(0.3f, 0.85f, 1.0f) * 1.4f, 9.0f);
}

static void build() {
    buildMeshes();
    bo::shell({ 0.55f, 0.80f, 0.98f }, { 0.35f, 0.75f, 0.30f });
    std::mt19937 r(9u * 7919u + 3u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };
    reserved.clear();
    bubbles.clear(); clouds.clear(); rings.clear(); balloons.clear();
    reserve({ -10, 0, -10 }, { 10, 16, 10 });
    reserve(SUN_C - glm::vec3(9), SUN_C + glm::vec3(9));
    reserve(GLOBE_C - glm::vec3(GLOBE_R + 3), GLOBE_C + glm::vec3(GLOBE_R + 3));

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
    mBalloon = loadModel(DIR, "balloon");

    // ===== 중간: 흰 탑 4개 + 유리 다리 =====
    tower(-45.0f, -40.0f, 70.0f, -1.0f);
    tower(45.0f, -40.0f, 85.0f, 0.0f);
    tower(-45.0f, 45.0f, 75.0f, 0.0f);
    tower(45.0f, 45.0f, 70.0f, 1.0f);
    glassBridge({ -38.0f, 40.0f, -40.0f }, { 38.0f, 40.0f, -40.0f });
    glassBridge({ 45.0f, 60.0f, -33.0f }, { 45.0f, 60.0f, 38.0f });
    glassBridge({ -38.0f, 20.0f, 45.0f }, { 38.0f, 20.0f, 45.0f });
    glassBridge({ -45.0f, 60.0f, -33.0f }, { -45.0f, 60.0f, 38.0f });

    // ===== 가장자리 랜드마크 (생성 모델) =====
    // 곡선 주거탑 둘(높이 55·47m): 받침과 잎이 넓어 모델 상자 대신 가운데 몸통만 충돌 (꼭대기에 올라설 수 있다)
    if (tall) {
        model(tall, { -66.0f, 0.0f, -66.0f }, 45.0f, glm::vec3(1.0f), false);
        model(tall, { 68.0f, 0.0f, 68.0f }, 225.0f, glm::vec3(0.85f), false);
    }
    hiddenBox({ -66.0f, 26.0f, -66.0f }, { 16.0f, 52.0f, 16.0f });
    hiddenBox({ 68.0f, 22.0f, 68.0f }, { 14.0f, 44.0f, 14.0f });
    reserve({ -86, 0, -86 }, { -46, 60, -46 });
    reserve({ 50, 0, 50 }, { 86, 50, 86 });
    // 후광 첨탑(70m): 가는 줄기와 후광 고리 높이만 충돌
    if (spire) model(spire, { 64.0f, 0.0f, -64.0f }, 200.0f, glm::vec3(1.0f), false);
    hiddenBox({ 64.0f, 32.0f, -64.0f }, { 6.0f, 64.0f, 6.0f });
    reserve({ 42, 0, -86 }, { 86, 72, -42 });
    // 원형 정자(지름 32m): 계단식 둥근 단 + 지붕 고리(잔디, 위에 올라설 수 있다)
    if (pavilion) model(pavilion, { -64.0f, 0.0f, 64.0f }, 0.0f, glm::vec3(1.0f), false);
    for (int i = 0; i < 3; ++i) bo::slab(-64.0f, 64.0f, 0.4f * (i + 1), 30.0f - 4.0f * i, 30.0f - 4.0f * i, WHITE, 0.4f);
    for (int k = 0; k < 12; ++k) {
        float a = k * PI / 6.0f;
        hiddenBox({ -64.0f + cosf(a) * 10.5f, 8.6f, 64.0f + sinf(a) * 10.5f }, { 6.5f, 1.4f, 6.5f });
        if (k % 3 == 0) hiddenBox({ -64.0f + cosf(a) * 9.5f, 4.2f, 64.0f + sinf(a) * 9.5f }, { 0.8f, 7.6f, 0.8f });
    }
    reserve({ -82, 0, 46 }, { -46, 12, 82 });

    // ===== 가운데 근처: 분수, 유리 온실, 언덕 위 정자, 웅덩이 =====
    pool(18.0f, -18.0f, 16.0f, 16.0f);
    pod({ 18.0f, 5.0f, -18.0f }, { 3.0f, 10.0f, 3.0f }, 0.6f, WHITE);
    pod({ 18.0f, 4.0f, -18.0f }, { 8.0f, 0.8f, 8.0f }, 0.3f, WHITE);
    pod({ 18.0f, 8.0f, -18.0f }, { 5.0f, 0.6f, 5.0f }, 0.2f, WHITE);
    bo::box({ 18.0f, 13.0f, -18.0f }, { 0.8f, 6.0f, 0.8f }, JET, false);
    bubbles.push_back({ { 18.0f, 17.0f, -18.0f }, 1.6f, 1.0f });
    reserve({ 9, 0, -27 }, { 27, 20, -9 });
    {
        const float gx = -22.0f, gz = -20.0f, hw = 8.0f, wh = 8.0f;
        bo::span({ gx - hw, 0, gz - hw }, { gx + hw, wh, gz - hw + 0.4f }, GLASS);
        bo::span({ gx - hw, 0, gz + hw - 0.4f }, { gx - 2.0f, wh, gz + hw }, GLASS);
        bo::span({ gx + 2.0f, 0, gz + hw - 0.4f }, { gx + hw, wh, gz + hw }, GLASS);
        bo::span({ gx - hw, 0, gz - hw }, { gx - hw + 0.4f, wh, gz + hw }, GLASS);
        bo::span({ gx + hw - 0.4f, 0, gz - hw }, { gx + hw, wh, gz - 2.0f }, GLASS);
        bo::span({ gx + hw - 0.4f, 0, gz + 2.0f }, { gx + hw, wh, gz + hw }, GLASS);
        pod({ gx, wh + 1.0f, gz }, { 2 * hw + 1.0f, 2.0f, 2 * hw + 1.0f }, 0.6f, GLASS);
        pod({ gx, wh + 3.0f, gz }, { 10.0f, 2.0f, 10.0f }, 0.6f, GLASS);
        model(tree, { gx, 0.0f, gz }, 30.0f, glm::vec3(0.75f), false);
        bo::column(gx, gz, 0.0f, 3.0f, 0.6f, bo::mat({ 0.5f, 0.35f, 0.2f }, -1));
        reserve({ gx - hw - 1, 0, gz - hw - 1 }, { gx + hw + 1, 14, gz + hw + 1 });
    }
    {
        float ht = hill(-20.0f, 20.0f, 11.0f);
        pod({ -20.0f, ht + 1.5f, 20.0f }, { 3.6f, 3.0f, 3.6f }, 0.6f, WHITE);
        bo::column(-20.0f, 20.0f, ht + 3.0f, ht + 6.0f, 0.3f, CHROME);
        pod({ -20.0f, ht + 7.0f, 20.0f }, { 6.0f, 0.8f, 6.0f }, 0.3f, LIME);
        reserve({ -32, 0, 8 }, { -8, ht + 9, 32 });
    }
    pool(20.0f, 22.0f, 12.0f, 12.0f);
    reserve({ 13, 0, 15 }, { 27, 2, 29 });

    lounge(sofa, table, monstera, kelp, desk, egg);

    // ===== 아래: 언덕과 웅덩이, 언덕마다 나무 =====
    struct HillAt { float x, z, r; };
    for (HillAt hl : { HillAt{ -65, 5, 16 }, HillAt{ 0, 70, 15 }, HillAt{ 5, -70, 13 }, HillAt{ -30, -66, 10 } }) {
        float ht = hill(hl.x, hl.z, hl.r);
        reserve({ hl.x - hl.r, 0, hl.z - hl.r }, { hl.x + hl.r, ht + 12, hl.z + hl.r });
        model(tree, { hl.x + 2.0f, ht, hl.z - 1.0f }, hl.x * 7.0f, glm::vec3(1.0f), false);
        hiddenBox({ hl.x + 2.0f, ht + 6.0f, hl.z - 1.0f }, { 6.0f, 5.0f, 6.0f });     // 나무 꼭대기에 줄을 걸 수 있다
    }
    pool(-70.0f, -28.0f, 12.0f, 16.0f);
    pool(70.0f, -25.0f, 12.0f, 12.0f);
    pool(25.0f, 72.0f, 12.0f, 10.0f);
    pool(-30.0f, 70.0f, 14.0f, 10.0f);
    for (glm::vec4 p : { glm::vec4(-70, -28, 12, 16), glm::vec4(70, -25, 12, 12), glm::vec4(25, 72, 12, 10), glm::vec4(-30, 70, 14, 10) })
        reserve({ p.x - p.z * 0.5f, 0, p.y - p.w * 0.5f }, { p.x + p.z * 0.5f, 2, p.y + p.w * 0.5f });
    // 흩어진 나무
    for (int n = 0, placed = 0; n < 120 && placed < 12; ++n) {
        float x = U(-84, 84), z = U(-84, 84), s = U(0.7f, 1.2f);
        if (fabsf(x) < 14.0f && fabsf(z) < 14.0f) continue;
        glm::vec3 lo(x - 4.5f * s, 0, z - 4.5f * s), hi(x + 4.5f * s, 10 * s, z + 4.5f * s);
        if (!freeAt(lo, hi)) continue;
        reserve(lo, hi);
        ++placed;
        model(tree, { x, 0.0f, z }, U(0, 360), glm::vec3(s), false);
        hiddenBox({ x, 1.5f * s, z }, { 0.8f * s, 3.0f * s, 0.8f * s });   // 줄기
    }
    // 흰 포드·유리 포드 엄폐물, 연두 벤치, 유리 칸막이
    for (int n = 0, placed = 0; n < 80 && placed < 16; ++n) {
        float x = U(-82, 82), z = U(-82, 82), w = U(3, 7), d = U(3, 7), h = U(2.5f, 5.0f);
        if (fabsf(x) < 12.0f && fabsf(z) < 12.0f) continue;
        glm::vec3 lo(x - w * 0.5f, 0, z - d * 0.5f), hi(x + w * 0.5f, h, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(1.5f, 0, 1.5f), hi + glm::vec3(1.5f, 0, 1.5f))) continue;
        reserve(lo, hi);
        ++placed;
        pod({ x, h * 0.5f, z }, { w, h, d }, std::min({ w, h, d }) * 0.2f, r() % 3 == 0 ? GLASS : WHITE);
    }
    for (int n = 0, placed = 0; n < 40 && placed < 8; ++n) {
        float x = U(-60, 60), z = U(-60, 60);
        bool ax = r() % 2 == 0;
        if (fabsf(x) < 12.0f && fabsf(z) < 12.0f) continue;
        glm::vec3 s = ax ? glm::vec3(3.0f, 0.5f, 1.0f) : glm::vec3(1.0f, 0.5f, 3.0f);
        if (!freeAt(glm::vec3(x, 0, z) - s, glm::vec3(x, 1, z) + s)) continue;
        reserve(glm::vec3(x, 0, z) - s * 0.5f, glm::vec3(x, 1, z) + s * 0.5f);
        ++placed;
        bo::box({ x, 0.25f, z }, s, LIME);
    }
    for (glm::vec2 p : { glm::vec2(-4, 18), glm::vec2(4, -24), glm::vec2(-26, 4), glm::vec2(26, 2), glm::vec2(10, 12), glm::vec2(-10, -6) }) {
        bool ax = fabsf(p.y) > fabsf(p.x);
        glm::vec3 s = ax ? glm::vec3(6.0f, 3.0f, 0.4f) : glm::vec3(0.4f, 3.0f, 6.0f);
        if (!freeAt(glm::vec3(p.x, 0, p.y) - s * 0.5f, glm::vec3(p.x, 0, p.y) + s * 0.5f)) continue;
        bo::box({ p.x, 1.5f, p.y }, s, GLASS);
        bo::box({ p.x, 3.1f, p.y }, s * glm::vec3(1, 0, 1) + glm::vec3(0, 0.2f, 0) + (ax ? glm::vec3(0, 0, 0.2f) : glm::vec3(0.2f, 0, 0)), AQUA);
    }

    // ===== 중간: 잔디 뜬섬 (아래는 둥근 구름) =====
    for (int n = 0, placed = 0; n < 80 && placed < 14; ++n) {
        float x = U(-75, 75), z = U(-75, 75), top = U(26, 85), w = U(10, 18), d = U(10, 18);
        glm::vec3 lo(x - w * 0.5f, top - 7.0f, z - d * 0.5f), hi(x + w * 0.5f, top + 6.0f, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(2), hi + glm::vec3(2))) continue;
        reserve(lo, hi);
        ++placed;
        pod({ x, top - 0.8f, z }, { w, 1.6f, d }, 0.5f, (placed % 2) ? GRASS : GRASS2);
        clouds.push_back({ { x, top - 3.0f, z }, std::min(w, d) * 0.42f, 0.0f });
        clouds.push_back({ { x + w * 0.2f, top - 4.5f, z - d * 0.15f }, std::min(w, d) * 0.3f, 0.0f });
        hiddenBox({ x, top - 3.5f, z }, { w * 0.6f, 4.0f, d * 0.6f });
        int kind = r() % 3;
        if (kind == 0) model(tree, { x, top, z }, U(0, 360), glm::vec3(0.6f), false);
        else if (kind == 1) pod({ x, top + 1.5f, z }, { 4.0f, 3.0f, 4.0f }, 0.8f, r() % 2 ? WHITE : GLASS);
        else bo::slab(x, z, top + 0.3f, w * 0.5f, d * 0.5f, WATER, 0.3f);
    }

    // ===== 떠다니는 유리 비눗방울 (반지름 2m 이상은 줄을 걸 수 있다) =====
    for (int n = 0, placed = 0; n < 220 && placed < 70; ++n) {
        float rr = placed < 20 ? U(2.5f, 6.0f) : U(0.6f, 2.5f);
        glm::vec3 c(U(-84, 84), U(10, 160), U(-84, 84));
        if (!freeAt(c - glm::vec3(rr + 1.0f), c + glm::vec3(rr + 1.0f))) continue;
        reserve(c - glm::vec3(rr), c + glm::vec3(rr));
        ++placed;
        bubbles.push_back({ c, rr, U(0, 6.28f) });
        if (rr >= 2.0f) hiddenBox(c, glm::vec3(rr * 1.3f));
    }

    // ===== 위: 지구본, 구름, 해, 열기구 =====
    hiddenBox(GLOBE_C, glm::vec3(GLOBE_R * 1.45f));
    for (int n = 0, placed = 0; n < 60 && placed < 12; ++n) {
        float x = U(-72, 72), z = U(-72, 72), y = U(135, 165), w = U(14, 26);
        if (fabsf(x) < 20.0f && fabsf(z) < 20.0f) continue;
        glm::vec3 lo(x - w * 0.7f, y - w * 0.35f, z - w * 0.5f), hi(x + w * 0.7f, y + w * 0.35f, z + w * 0.5f);
        if (!freeAt(lo, hi)) continue;
        reserve(lo, hi);
        ++placed;
        clouds.push_back({ { x, y, z }, w * 0.32f, 0.0f });
        clouds.push_back({ { x + w * 0.35f, y - w * 0.05f, z + w * 0.1f }, w * 0.24f, 0.0f });
        clouds.push_back({ { x - w * 0.33f, y - w * 0.08f, z - w * 0.05f }, w * 0.22f, 0.0f });
        clouds.push_back({ { x + w * 0.05f, y + w * 0.16f, z - w * 0.1f }, w * 0.22f, 0.0f });
        hiddenBox({ x, y, z }, { w * 1.1f, w * 0.4f, w * 0.6f });
    }
    for (int i = 0; i < 5; ++i)
        balloons.push_back({ { U(-40, 40), U(70, 140), U(-40, 40) }, U(18, 32), U(0.05f, 0.09f) * (i % 2 ? 1.0f : -1.0f), U(0, 6.28f), U(0, 360) });

    // ===== 빛 =====
    for (float x : { -55.0f, 0.0f, 55.0f })
        for (float z : { -55.0f, 0.0f, 55.0f })
            bo::light({ x, 150.0f, z }, glm::vec3(1.0f, 0.98f, 0.93f) * 1.8f, 95.0f);
    bo::light(SUN_C - glm::vec3(0, 10, 0), glm::vec3(1.0f, 0.92f, 0.7f) * 2.5f, 90.0f);
    bo::light(GLOBE_C, glm::vec3(0.5f, 1.0f, 0.6f) * 2.0f, 40.0f);
    for (glm::vec2 p : { glm::vec2(-45, -40), glm::vec2(45, -40), glm::vec2(-45, 45), glm::vec2(45, 45) })
        bo::light({ p.x, 43.0f, p.y }, glm::vec3(0.6f, 0.9f, 1.0f) * 1.5f, 30.0f);
    for (glm::vec2 p : { glm::vec2(-70, -28), glm::vec2(70, -25), glm::vec2(25, 72), glm::vec2(20, 22) })
        bo::light({ p.x, 1.5f, p.y }, glm::vec3(0.4f, 0.8f, 1.0f) * 1.5f, 15.0f);
    bo::light({ 18.0f, 14.0f, -18.0f }, glm::vec3(0.6f, 0.95f, 1.0f) * 2.0f, 22.0f);
}

static float t9 = 0.0f;
static void update(float dt) { t9 += dt; }

static void draw() {
    if (!shadowPass) {
        // 셰이더 시간·화면 크기 (지금 쓰는 프로그램이 이 방 셰이더일 때만)
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            GLint vp[4];
            glGetIntegerv(GL_VIEWPORT, vp);
            glUniform1f(U(sceneProg, "roomTime"), t9);
            glUniform2f(U(sceneProg, "roomRes"), (float)vp[2], (float)vp[3]);
        }
    }
    glm::mat4 W = roomToWorld();
    // 열린 방(벽 없음)의 하늘: 카메라를 감싸는 큰 구 안쪽에 프루티거 에어로 하늘을 그린다 (공용 하늘 셰이더 대신)
    if (!shadowPass) drawMesh(sphereMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), SKYDOME);
    // 지구본과 해는 그림자도 드리운다
    drawMesh(sphereMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), 0.4f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R)), GLOBE);
    if (shadowPass) return;
    drawMesh(sphereMesh, W * TRS(SUN_C, glm::vec3(8.0f)), SUN);
    for (const Bubble& c : clouds) drawMesh(sphereMesh, W * TRS(c.c, glm::vec3(c.r)), CLOUD);
    for (const Bubble& b : bubbles) {
        glm::vec3 p = b.c + glm::vec3(0, sinf(t9 * 0.6f + b.phase) * std::min(0.8f, b.r * 0.2f), 0);
        drawMesh(sphereMesh, W * TRS(p, glm::vec3(b.r)), BUBBLE);
    }
    for (const Ring& r : rings) drawMesh(torusMesh, W * TRS(r.c, glm::vec3(r.r)), r.blue ? RINGB : RINGW);
    // 지구본 둘레 고리 둘
    drawMesh(torusMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), 0.35f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R * 1.35f)), RINGW);
    drawMesh(torusMesh, W * glm::translate(glm::mat4(1.0f), GLOBE_C) * glm::rotate(glm::mat4(1.0f), -0.5f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(GLOBE_R * 1.55f)), RINGB);
    if (mBalloon)
        for (const Balloon& b : balloons) {
            float a = b.phase + t9 * b.speed;
            glm::vec3 p = b.center + glm::vec3(cosf(a) * b.radius, sinf(t9 * 0.3f + b.phase) * 3.0f, sinf(a) * b.radius);
            drawModel(mBalloon, W * place(p, b.yaw0 + t9 * 6.0f, glm::vec3(1.0f)), modelMaterial());
        }
}

REGISTER_ROOM(RoomDef{ 9, "FRUTIGER AERO", "rooms/room_09.frag", build, update, draw, STYLE_REAL });
