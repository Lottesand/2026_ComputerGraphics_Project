// 4번 칸: 인셉션 — 파리가 접혀 만든 "큐브 도시" (블록아웃 v2). 설계·숫자는 assets/rooms/04/LAYOUT.md, 그림은 layout.png
//   여섯 면이 모두 동네: A 바닥 파리 카페 거리, B(+z) 접혀 세워진 파리 지붕, C 천장 림보, D(-z) 비르아켐 다리 + 설산 요새,
//   E(+x) 펜로즈 계단 아트리움, F(-x) 호텔 로비. 가운데엔 x 축을 따라 회전 호텔 복도 (네 안쪽 면이 다 바닥),
//   x = -45 에서 A~D 네 면의 엘리베이터 샤프트가 복도에 꽂힌다. A→B, C→D 모서리엔 45° 로 접힌 거리.
//   네 이음매(x 축과 나란한 모서리)는 45° 계단 경사. 싸우는 동안 방이 저절로 x 축 둘레로 90° 돈다
//   (update: 웨이브 시작 25초 뒤, 그다음 40초마다. 앞 4초는 옆 힘 + 화면 기울기로 대각선 중력)
#include "blockout.h"

namespace r04 {

const float H = bo::H, TOP = bo::TOP, CY = bo::H;

// 면 좌표 (u, h, v): u·v 는 면 위, h 는 면에서 방 안쪽 높이. 면 가운데가 원점
struct Face { glm::vec3 o, u, up, v; };
const Face FACE[6] = {
    { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } },        // A 바닥 (-y)
    { { 0, CY, H }, { 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 } },      // B +z
    { { 0, TOP, 0 }, { 1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 } },    // C 천장 (+y)
    { { 0, CY, -H }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } },     // D -z
    { { H, CY, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, { 0, 1, 0 } },      // E +x
    { { -H, CY, 0 }, { 0, 0, -1 }, { 1, 0, 0 }, { 0, 1, 0 } },     // F -x
};
glm::vec3 P(const Face& f, glm::vec3 l) { return f.o + f.u * l.x + f.up * l.y + f.v * l.z; }
glm::vec3 S(const Face& f, glm::vec3 s) { return glm::abs(f.u) * s.x + glm::abs(f.up) * s.y + glm::abs(f.v) * s.z; }
// 면 좌표 상자 (가운데, 크기). 면 가운데 포털·시작 자리(|u|,|v| < 8, h < 14)는 건너뛴다
void fbox(const Face& f, glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) {
    if (fabsf(c.x) - s.x * 0.5f < 8.0f && fabsf(c.z) - s.z * 0.5f < 8.0f && c.y - s.y * 0.5f < 14.0f) return;
    bo::box(P(f, c), S(f, s), m, solid);
}
// 두 모서리 (u0,h0,v0)-(u1,h1,v1)
void fspan(const Face& f, glm::vec3 a, glm::vec3 b, const Material& m, bool solid = true) {
    fbox(f, (a + b) * 0.5f, glm::abs(b - a), m, solid);
}
void flight(const Face& f, glm::vec3 l, glm::vec3 col, float range) { bo::light(P(f, l), col, range); }

std::mt19937 rng;

// ---------- Meshy 소품 (assets/rooms/04, bake_model --ground: 밑면 y 0) ----------
const char* DIR = "assets/rooms/04/";
Model *mSconce, *mDoor, *mCafeSet, *mCafeFront, *mLamp, *mKiosk, *mCar, *mColumn, *mElevDoor, *mCart, *mTop, *mHouse;
// 면 좌표 (u, h, v) 에 모델을 세운다. 모델 +y = 면 위쪽, 앞(+z)은 면 위 (sin yaw, cos yaw) 쪽. 밑면 가운데가 그 점에 온다
//   E·F 면은 (u, up, v) 가 거울 틀이라 셋째 축을 u × up 으로 바꿔 진짜 회전으로 쓴다
glm::mat4 faceFrame(const Face& f, glm::vec3 l, float yaw) {
    glm::vec3 w = glm::cross(f.u, f.up);
    if (glm::dot(w, f.v) < 0.0f) yaw = PI - yaw;     // 모델 앞(+z)이 늘 면 좌표 (sin yaw, cos yaw) 쪽을 보게
    glm::mat4 R(glm::vec4(f.u, 0), glm::vec4(f.up, 0), glm::vec4(w, 0), glm::vec4(P(f, l), 1));
    return R * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
}
// 그림용 기운 상자: 면 위 점 o 에서 yaw (로컬 z = 바깥) 틀, 그 안 c 에 x 축 둘레 ax 기울여 크기 sz
void fdec(const Face& f, glm::vec3 o, float yaw, glm::vec3 c, float ax, glm::vec3 sz, const Material& m) {
    localDecor.push_back({ faceFrame(f, o, yaw) * glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), ax, glm::vec3(1, 0, 0)) *
                           glm::scale(glm::mat4(1.0f), sz), m });
}
// 그림용 각재: 방 좌표 a → b, 굵기 t
void beam(glm::vec3 a, glm::vec3 b, float t, const Material& m) {
    glm::vec3 z = b - a;
    float len = glm::length(z);
    z /= len;
    glm::vec3 x = glm::normalize(glm::cross(fabsf(z.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), z)), y = glm::cross(z, x);
    localDecor.push_back({ glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4((a + b) * 0.5f, 1)) *
                           glm::scale(glm::mat4(1.0f), { t, t, len + t }), m });
}
void fbeam(const Face& f, glm::vec3 a, glm::vec3 b, float t, const Material& m) { beam(P(f, a), P(f, b), t, m); }
void putM(Model* m, const glm::mat4& T, bool solid, glm::vec3 tint = glm::vec3(1.0f), glm::vec3 scale = glm::vec3(1.0f)) {
    if (!m) return;
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    addModel(m, T * glm::scale(glm::mat4(1.0f), scale) * glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), modelMaterial(tint), solid);
}
void fmodel(const Face& f, Model* m, glm::vec3 l, float yaw, bool solid = true, glm::vec3 tint = glm::vec3(1.0f), glm::vec3 scale = glm::vec3(1.0f)) {
    if (fabsf(l.x) < 8.0f && fabsf(l.z) < 8.0f && l.y < 14.0f) return;     // 포털·시작 자리
    putM(m, faceFrame(f, l, yaw), solid, tint, scale);
}
float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// ---- 재질 (LAYOUT.md 팔레트) ----
Material LIME, ZINC, IRON, ASPH, WALK, CREAM, BEIGE, WOOD, CARPET, CONC, CONC2, TEAL, MARBLE, SNOW, CANVAS_R, CANVAS_G, CAR_R, CAR_B, GLASS;
Material LAMP, SCONCE, TERRA, MARBLE2, TRAV, SAND, DARKSTONE;
const glm::vec3 WARM{ 2.2f, 1.7f, 1.1f }, COOL{ 1.4f, 1.7f, 2.1f };

void initMats() {
    LIME = bo::mat({ 0.85f, 0.80f, 0.69f }, TEX_CONCRETE, 5.0f);           // 오스만 석회석 #D8CBB0
    ZINC = bo::mat({ 0.50f, 0.54f, 0.58f }, TEX_METAL, 3.0f, 0.4f, 32.0f);  // 아연 지붕 #7F8A93
    IRON = bo::metal({ 0.24f, 0.29f, 0.31f });                              // 철제 고가 #3E4A4F
    ASPH = bo::mat({ 0.17f, 0.19f, 0.21f }, TEX_CONCRETE, 4.0f, 0.3f, 24.0f);
    WALK = bo::mat({ 0.55f, 0.53f, 0.50f }, TEX_TILE, 2.0f);
    CREAM = bo::mat({ 0.89f, 0.82f, 0.69f }, TEX_PANEL, 3.0f);              // 호텔 벽 #E3D2B0
    BEIGE = bo::mat({ 0.78f, 0.69f, 0.54f }, TEX_PANEL, 3.0f);              // #C8B08A
    WOOD = bo::mat({ 0.35f, 0.23f, 0.14f }, TEX_PANEL, 2.0f, 0.3f, 32.0f);  // 몰딩 #5A3A24
    CARPET = bo::mat({ 0.43f, 0.16f, 0.13f }, TEX_TILE, 1.5f, 0.05f, 8.0f); // #6E2A22
    CONC = bo::mat({ 0.66f, 0.68f, 0.66f }, TEX_CONCRETE, 6.0f);            // 림보 회백 #A8ADA8
    CONC2 = bo::mat({ 0.56f, 0.57f, 0.59f }, TEX_CONCRETE, 6.0f);           // 요새 #8E9196
    TEAL = Material{ { 0.25f, 0.42f, 0.43f }, 0.8f, 96.0f, 0.0f, PAT_PLAIN }; // 림보 바다 #3F6A6E
    MARBLE = bo::mat({ 0.86f, 0.87f, 0.88f }, TEX_TILE, 4.0f, 0.5f, 64.0f);
    SNOW = bo::mat({ 0.91f, 0.93f, 0.95f }, TEX_CONCRETE, 8.0f, 0.1f, 8.0f);
    CANVAS_R = bo::mat({ 0.55f, 0.12f, 0.12f }, -1);
    CANVAS_G = bo::mat({ 0.12f, 0.32f, 0.20f }, -1);
    CAR_R = bo::mat({ 0.55f, 0.14f, 0.10f }, TEX_METAL, 2.0f, 0.6f, 48.0f);
    CAR_B = bo::mat({ 0.20f, 0.28f, 0.42f }, TEX_METAL, 2.0f, 0.6f, 48.0f);
    GLASS = bo::mat({ 0.30f, 0.38f, 0.45f }, TEX_GLASS, 3.0f, 0.8f, 64.0f);
    LAMP = bo::glow({ 1.0f, 0.85f, 0.6f }, 3.0f);
    SCONCE = bo::glow({ 1.0f, 0.82f, 0.55f }, 2.5f);
    MARBLE2 = bo::mat({ 0.36f, 0.39f, 0.45f }, TEX_TILE, 4.0f, 0.5f, 64.0f);  // 기둥·난간 회청 대리석
    TRAV = bo::mat({ 0.80f, 0.70f, 0.56f }, TEX_TILE, 4.0f, 0.4f, 48.0f);    // 계단 디딤판 트래버틴
    SAND = bo::mat({ 0.80f, 0.66f, 0.48f }, TEX_CONCRETE, 4.0f);              // 에셔 건물 사암
    DARKSTONE = bo::mat({ 0.36f, 0.31f, 0.27f }, TEX_CONCRETE, 4.0f);         // 처마·난간 갓돌
    TERRA = bo::mat({ 0.62f, 0.33f, 0.22f }, -1);                          // 굴뚝 테라코타 통
    // room_04.frag 무늬 (텍스처 대신 셰이더가 그린다)
    auto pat = [](Material& m, int p) { m.pattern = p; m.tex = -1; m.texScale = 0.0f; };
    pat(LIME, 8); pat(ZINC, 9); pat(CARPET, 10); pat(CREAM, 11); pat(BEIGE, 11); pat(ASPH, 12); pat(WALK, 18);
    pat(CONC, 14); pat(CONC2, 14); pat(MARBLE, 15); pat(MARBLE2, 15); pat(TRAV, 15); pat(SAND, 19); pat(TEAL, 16); pat(SNOW, 17);
}
// 무늬 8·14 는 texScale 에 건물이 선 면 번호를 담는다 (그 면의 위 축으로 층·창을 그린다)
Material onFace(Material m, const Face& f) { m.texScale = float(&f - FACE); return m; }

// 면 하나 땅판: 두께 2, |u|,|v| <= 62, 사분면 넷 (한 장이면 가운데가 포털 자리라 지워진다)
void landPlate(const Face& f, const Material& m) {
    for (int q = 0; q < 4; ++q) {
        float su = q & 1 ? 1.0f : -1.0f, sv = q & 2 ? 1.0f : -1.0f;
        bo::box(P(f, { su * 31.0f, 1.0f, sv * 31.0f }), S(f, { 62.0f, 2.0f, 62.0f }), m);
    }
}

// 오스만 블록: 블록을 높이가 다른 건물 둘로 나눈다. 건물마다 튀어나온 석재 1층, 3층(étage noble)·맨 위층 발코니
//   (석판 + 철 난간), 처마 두 단, 세 단 맨사드 아연 지붕 + 도머 창, 경계벽 굴뚝(테라코타 통). 창은 셰이더(무늬 8)가 그린다
void haussmannOne(const Face& f, float u0, float u1, float v0, float v1, float g, float h, bool chimneyLo, bool chimneyHi) {
    Material lime = onFace(LIME, f);
    fspan(f, { u0, g, v0 }, { u1, g + h, v1 }, lime);
    fspan(f, { u0 - 0.3f, g, v0 - 0.3f }, { u1 + 0.3f, g + 4.5f, v1 + 0.3f }, lime);                  // 석재 1층
    fspan(f, { u0 - 0.45f, g + 4.3f, v0 - 0.45f }, { u1 + 0.45f, g + 4.6f, v1 + 0.45f }, LIME, false);  // 1층 띠 돌림
    int floors = int((h - 4.5f) / 3.4f);
    for (int fl : { 1, floors - 1 }) {          // 발코니 층: 3층과 맨 위층
        if (fl < 1 || (fl == floors - 1 && floors < 3)) continue;
        float y = g + 4.5f + 3.4f * fl;
        const float o = 0.8f;
        fspan(f, { u0 - o, y - 0.25f, v0 - o }, { u1 + o, y, v1 + o }, LIME, false);              // 석판
        fspan(f, { u0 - o, y, v0 - o }, { u1 + o, y + 0.9f, v0 - o + 0.08f }, IRON, false);        // 철 난간 네 변
        fspan(f, { u0 - o, y, v1 + o - 0.08f }, { u1 + o, y + 0.9f, v1 + o }, IRON, false);
        fspan(f, { u0 - o, y, v0 - o }, { u0 - o + 0.08f, y + 0.9f, v1 + o }, IRON, false);
        fspan(f, { u1 + o - 0.08f, y, v0 - o }, { u1 + o, y + 0.9f, v1 + o }, IRON, false);
    }
    fspan(f, { u0 - 0.25f, g + h - 1.2f, v0 - 0.25f }, { u1 + 0.25f, g + h - 0.9f, v1 + 0.25f }, LIME, false);   // 처마 아래 띠
    fspan(f, { u0 - 0.7f, g + h - 0.5f, v0 - 0.7f }, { u1 + 0.7f, g + h, v1 + 0.7f }, LIME);                    // 처마
    // 맨사드: 네 변에 기운 아연 판 (72°, 높이 3) + 납작한 위 지붕. 판 뒤에는 보이지 않는 아연 속(충돌용)
    const float LEAN = 0.32f, MH = 3.0f, TL = tanf(LEAN), top = g + h;
    float uc = (u0 + u1) * 0.5f, vc = (v0 + v1) * 0.5f;
    auto dec = [&](const glm::mat4& F, glm::vec3 c, float ax, float az, glm::vec3 sz, const Material& m) {
        localDecor.push_back({ F * glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), ax, glm::vec3(1, 0, 0)) *
                               glm::rotate(glm::mat4(1.0f), az, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), sz), m });
    };
    const float in1 = 0.3f + MH * TL;     // 맨사드 꼭대기 안쪽 거리
    fspan(f, { u0 + in1, top, v0 + in1 }, { u1 - in1, top + MH, v1 - in1 }, ZINC);
    fspan(f, { u0 + in1 - 0.1f, top + MH, v0 + in1 - 0.1f }, { u1 - in1 + 0.1f, top + MH + 0.18f, v1 - in1 + 0.1f }, IRON, false);   // 꼭대기 테
    fspan(f, { u0 + in1 + 1.2f, top + MH + 0.18f, v0 + in1 + 1.2f }, { u1 - in1 - 1.2f, top + MH + 0.55f, v1 - in1 - 1.2f }, ZINC);
    struct Edge { glm::vec3 o; float yaw, len; };
    const Edge edges[4] = { { { u1, top, vc }, PI * 0.5f, v1 - v0 }, { { u0, top, vc }, -PI * 0.5f, v1 - v0 },
                            { { uc, top, v1 }, 0.0f, u1 - u0 }, { { uc, top, v0 }, PI, u1 - u0 } };
    for (const Edge& e : edges) {
        glm::mat4 F = faceFrame(f, e.o, e.yaw);     // 로컬: x 변 따라, y 위, z 바깥
        dec(F, { 0, MH * 0.5f, -(0.45f + MH * 0.5f * TL) }, -LEAN, 0.0f, { e.len - 0.2f, MH / cosf(LEAN), 0.3f }, ZINC);
        // 도머 창: 3.2m 마다. 석회석 몸 + 창틀·유리 + 작은 처마 + 박공 지붕 두 장
        int nd = int((e.len - 2.4f) / 3.2f);
        for (int k = 0; k < nd; ++k) {
            float x = (k - (nd - 1) * 0.5f) * 3.2f;
            dec(F, { x, 1.35f, -1.15f }, 0, 0, { 1.25f, 1.7f, 1.4f }, LIME);
            dec(F, { x, 1.3f, -0.43f }, 0, 0, { 0.95f, 1.25f, 0.06f }, IRON);
            dec(F, { x, 1.3f, -0.41f }, 0, 0, { 0.75f, 1.05f, 0.06f }, GLASS);
            dec(F, { x, 1.3f, -0.40f }, 0, 0, { 0.06f, 1.05f, 0.07f }, IRON);                // 창 가운데 살
            dec(F, { x, 2.22f, -0.42f }, 0, 0, { 1.45f, 0.14f, 0.22f }, LIME);               // 처마 돌림
            for (int sd = -1; sd <= 1; sd += 2)
                dec(F, { x + sd * 0.36f, 2.5f, -1.15f }, 0, -sd * 0.68f, { 0.92f, 0.09f, 1.6f }, ZINC);
            dec(F, { x, 2.78f, -1.15f }, 0, 0, { 0.1f, 0.1f, 1.6f }, IRON);                  // 용마루
        }
    }
    // 경계벽 굴뚝 (u 끝): 긴 석재 덩어리 + 테라코타 통 줄
    for (int s = 0; s < 2; ++s) {
        if (!(s ? chimneyHi : chimneyLo)) continue;
        float u = s ? u1 - 0.6f : u0 + 0.6f, vc = (v0 + v1) * 0.5f;
        fspan(f, { u - 0.6f, g + h, vc - 2.2f }, { u + 0.6f, g + h + 4.6f, vc + 2.2f }, lime);
        for (int k = -2; k <= 2; ++k) fbox(f, { u, g + h + 4.9f, vc + k * 0.8f }, { 0.35f, 0.6f, 0.35f }, TERRA, false);
    }
}
void haussmann(const Face& f, float u0, float u1, float v0, float v1, float g, float h) {
    float um = (u0 + u1) * 0.5f + rf(-2.5f, 2.5f);
    float h1 = h + rf(-3.4f, 3.4f), h2 = h + rf(-3.4f, 3.4f);
    haussmannOne(f, u0, um, v0, v1, g, std::max(h1, 8.0f), false, true);
    haussmannOne(f, um, u1, v0, v1, g, std::max(h2, 8.0f), h2 > h1 + 1.0f, false);   // 높은 쪽 경계에 굴뚝
}

// 파리 소품 (면 좌표, 바닥 높이 g)
void cafe(const Face& f, float u, float v, float g, bool alongU) {
    for (int k = -1; k <= 1; ++k) {
        glm::vec3 o = alongU ? glm::vec3(k * 2.6f, 0, 0) : glm::vec3(0, 0, k * 2.6f);
        fmodel(f, mCafeSet, { u + o.x, g, v + o.z }, (k + 1) * 0.9f);                   // 대리석 테이블 + 의자 둘 (낮은 엄폐)
        // 테이블마다 파라솔 (기둥 + 두 단 갓): 빨강·초록 번갈아
        const Material& c = k == 0 ? CANVAS_G : CANVAS_R;
        fbox(f, { u + o.x, g + 1.5f, v + o.z }, { 0.08f, 3.0f, 0.08f }, IRON, false);
        fbox(f, { u + o.x, g + 2.85f, v + o.z }, { 2.4f, 0.12f, 2.4f }, c, false);
        fbox(f, { u + o.x, g + 3.0f, v + o.z }, { 1.3f, 0.2f, 1.3f }, c, false);
        fbox(f, { u + o.x, g + 3.18f, v + o.z }, { 0.3f, 0.16f, 0.3f }, c, false);
    }
}
void kiosk(const Face& f, float u, float v, float g) {
    fmodel(f, mKiosk, { u, g, v }, 0.4f);
}
void car(const Face& f, float u, float v, float g, bool alongU, const Material& m) {
    fmodel(f, mCar, { u, g, v }, alongU ? PI * 0.5f : 0.0f, true, m.color * 1.6f);
}
void lampPost(const Face& f, float u, float v, float g, bool withLight) {
    fmodel(f, mLamp, { u, g, v }, 0.0f);
    if (withLight) flight(f, { u, g + 5.6f, v }, WARM, 22.0f);
}

// 바깥 링 블록 칸 (24m 격자, 가운데 전투 구역 |u|,|v| < 30 밖). skip 이 true 면 비운다
// 블록의 전투장 쪽 면 1층에 카페 정면 (Meshy, 깊이 5m 라 반은 건물 속에 묻는다)
void storefront(const Face& f, float u0, float u1, float v0, float v1, float g) {
    float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    if (fabsf(cu) >= fabsf(cv)) {
        float su = cu > 0 ? -1.0f : 1.0f;
        fmodel(f, mCafeFront, { (su > 0 ? u1 : u0) + su * 0.5f, g, cv }, su * PI * 0.5f);
    } else {
        float sv = cv > 0 ? -1.0f : 1.0f;
        fmodel(f, mCafeFront, { cu, g, (sv > 0 ? v1 : v0) + sv * 0.5f }, sv > 0 ? 0.0f : PI);
    }
}

template <class Skip> void ringBlocks(const Face& f, Skip skip, void (*build)(const Face&, float, float, float, float)) {
    for (int gu = -2; gu <= 2; ++gu)
        for (int gv = -2; gv <= 2; ++gv) {
            float cu = gu * 24.0f, cv = gv * 24.0f;
            if (std::max(fabsf(cu), fabsf(cv)) < 30.0f) continue;
            float u0 = cu - 9, u1 = cu + 9, v0 = cv - 9, v1 = cv + 9;
            if (u0 < -37 && u1 > -53 && fabsf(cv) < 12) continue;     // 엘리베이터 샤프트 (u -42)
            if (skip(u0, u1, v0, v1)) continue;
            build(f, u0, u1, v0, v1);
        }
}

// ---------- 가운데 전투장: 파리 카페 거리 (여섯 면 모두. rot = 90° 돌린 횟수로 면마다 배치를 바꾼다) ----------
void cafeStreet(const Face& f, float g, int rot) {
    auto R = [&](glm::vec2 p) { for (int i = 0; i < rot; ++i) p = glm::vec2(-p.y, p.x); return p; };
    bool flip = rot % 2 == 1;
    if (g > 0.5f)     // 땅판 위엔 포석 판을 얹는다 (A 는 방 바닥이 포석). 포털 자리 포함 네 조각
        for (int q = 0; q < 4; ++q) {
            float su = q & 1 ? 1.0f : -1.0f, sv = q & 2 ? 1.0f : -1.0f;
            bo::box(P(f, { su * 16.0f, g + 0.02f, sv * 16.0f }), S(f, { 32.0f, 0.04f, 32.0f }), ASPH, false);
        }
    struct C { glm::vec2 p; bool along; };
    for (C c : { C{ { -18, 14 }, true }, C{ { 20, -16 }, true }, C{ { -14, -22 }, false }, C{ { 22, 18 }, false } }) {
        glm::vec2 p = R(c.p);
        cafe(f, p.x, p.y, g, c.along != flip);
    }
    for (glm::vec2 k : { glm::vec2(-24, -4), glm::vec2(12, 24) }) { glm::vec2 p = R(k); kiosk(f, p.x, p.y, g); }
    struct V { glm::vec2 p; bool along; bool red; };
    for (V c : { V{ { 4, -20 }, true, true }, V{ { -22, 22 }, false, false }, V{ { 25, 2 }, false, true }, V{ { -10, 12 }, true, false } }) {
        glm::vec2 p = R(c.p);
        car(f, p.x, p.y, g, c.along != flip, c.red ? CAR_R : CAR_B);
    }
    for (glm::vec4 b : { glm::vec4(-4, 18, 6, 19.2f), glm::vec4(14, -6, 15.2f, 6) }) {     // 화단 턱
        glm::vec2 a = R({ b.x, b.y }), c = R({ b.z, b.w });
        fspan(f, { a.x, g, a.y }, { c.x, g + 1.1f, c.y }, LIME);
    }
    for (glm::vec2 k : { glm::vec2(-12, -12), glm::vec2(12, 12), glm::vec2(-26, 26), glm::vec2(26, -26), glm::vec2(12, -12) }) {
        glm::vec2 p = R(k);
        lampPost(f, p.x, p.y, g, true);
    }
}

// ---------- 면별 동네: 가운데 카페 거리, 테마는 둘레 (|u| 또는 |v| > 30) ----------
void districtA() {     // 바닥: 오스만 블록 둘레
    const Face& f = FACE[0];
    ringBlocks(f, [](float u0, float u1, float, float v1) { return u1 > 16 && u0 < 46 && v1 > 34; },
               [](const Face& f, float u0, float u1, float v0, float v1) { haussmann(f, u0, u1, v0, v1, 0.0f, rf(18, 23)); storefront(f, u0, u1, v0, v1, 0.0f); });
    cafeStreet(f, 0.0f, 0);
}

// 둘레 오스만 블록 (땅판 위 g 2): D·E·F 도 바닥이 되면 사방에 건물이 서 있게
void ringHaussmann(const Face& f, float u0, float u1, float v0, float v1) { haussmann(f, u0, u1, v0, v1, 2.0f, rf(18, 23)); storefront(f, u0, u1, v0, v1, 2.0f); }

void districtB() {     // +z: 접혀 세워진 파리 지붕 (낮은 오스만 블록 둘레)
    const Face& f = FACE[1];
    landPlate(f, ZINC);
    ringBlocks(f, [](float u0, float u1, float v0, float) { return u1 > 16 && u0 < 46 && v0 < -30; },
               [](const Face& f, float u0, float u1, float v0, float v1) { haussmann(f, u0, u1, v0, v1, 2.0f, rf(18, 23)); storefront(f, u0, u1, v0, v1, 2.0f); });
    cafeStreet(f, 2.0f, 1);
}

void limboTower(const Face& f, float u0, float u1, float v0, float v1) {
    // 림보 판상 건물: 빙하처럼 밑으로 갈수록 깎여 좁아지는 네 단. 단마다 제 둘레에 맞춘 층 슬래브(살짝 나온 테)와
    //   그 사이 짙은 띠창, 세로 멀리온. 단이 바뀌는 곳은 밑면이 드러난 깎인 턱. 꼭대기는 옥상 난간 + 기계실
    float h = rf(22, 44), g = 2.0f;
    const float tiers[4] = { 0.62f, 0.78f, 0.9f, 1.0f };
    // 네 벽 바깥에만 붙는 얇은 띠 (통째 상자면 밑에서 볼 때 단 밑면이 띠 재질로 덮인다)
    static const Material MULL = bo::mat({ 0.70f, 0.71f, 0.70f }, -1);     // 멀리온: 무늬 없는 회백 (얇은 상자에 무늬 14 를 쓰면 화면이 검게 번진다)
    auto ring = [&](float a0, float a1, float b0, float b1, float y0, float y1, float o, const Material& m) {
        fspan(f, { a0 - o, y0, b0 - o }, { a1 + o, y1, b0 + 0.05f }, m, false);
        fspan(f, { a0 - o, y0, b1 - 0.05f }, { a1 + o, y1, b1 + o }, m, false);
        fspan(f, { a0 - o, y0, b0 }, { a0 + 0.05f, y1, b1 }, m, false);
        fspan(f, { a1 - 0.05f, y0, b0 }, { a1 + o, y1, b1 }, m, false);
    };
    float y = g;
    for (int t = 0; t < 4; ++t) {
        float in = (3 - t) * 1.6f, y1 = g + h * tiers[t];
        float a0 = u0 + in, a1 = u1 - in, b0 = v0 + in * 0.5f, b1 = v1 - in * 0.5f;
        fspan(f, { a0, y, b0 }, { a1, y1, b1 }, onFace(t % 2 ? CONC : CONC2, f));
        if (t > 0) fspan(f, { a0 - 0.05f, y - 0.3f, b0 - 0.05f }, { a1 + 0.05f, y, b1 + 0.05f }, DARKSTONE, false);   // 깎인 턱 밑면
        float yy = y + 0.6f;
        for (; yy + 3.2f < y1 - 0.4f; yy += 3.6f) {
            ring(a0, a1, b0, b1, yy + 0.5f, yy + 2.9f, 0.08f, GLASS);         // 띠창
            ring(a0, a1, b0, b1, yy + 2.9f, yy + 3.3f, 0.18f, CONC);          // 층 슬래브 테
        }
        if (yy - y > 1.2f) {     // 창 줄이 하나도 안 들어가는 단은 건너뛴다 (높이 0 상자는 법선 행렬이 NaN → 화면이 검게 번진다)
        for (float u = a0 + 1.5f; u < a1 - 0.5f; u += 3.0f)          // 세로 멀리온 (v 쪽 두 면)
            for (float v : { b0 - 0.12f, b1 + 0.12f }) fspan(f, { u - 0.1f, y + 0.6f, v - 0.06f }, { u + 0.1f, yy, v + 0.06f }, MULL, false);
        for (float v = b0 + 1.5f; v < b1 - 0.5f; v += 3.0f)          // (u 쪽 두 면)
            for (float u : { a0 - 0.12f, a1 + 0.12f }) fspan(f, { u - 0.06f, y + 0.6f, v - 0.1f }, { u + 0.06f, yy, v + 0.1f }, MULL, false);
        }
        y = y1;
    }
    // 옥상: 낮은 난간 + 기계실
    float ty = g + h;
    for (int s = -1; s <= 1; s += 2) {
        fspan(f, { u0, ty, s > 0 ? v1 - 0.3f : v0 }, { u1, ty + 1.0f, s > 0 ? v1 : v0 + 0.3f }, CONC2, false);
        fspan(f, { s > 0 ? u1 - 0.3f : u0, ty, v0 }, { s > 0 ? u1 : u0 + 0.3f, ty + 1.0f, v1 }, CONC2, false);
    }
    float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    fspan(f, { cu - 3.0f, ty, cv - 2.2f }, { cu + 2.0f, ty + 3.2f, cv + 2.2f }, CONC2);
}
int topIdx = -1;
glm::mat4 topFrame(1.0f);
float topSpin = 0.0f;
void districtC() {     // 천장: 림보
    const Face& f = FACE[2];
    landPlate(f, CONC);
    ringBlocks(f, [](float u0, float u1, float, float v1) {
        return (u1 > -46 && u0 < -16 && v1 > 30) || (u1 > 30 && v1 > 30); },
        limboTower);
    // 바다 (v 50~62 띠)
    fspan(f, { -62, 2.0f, 50 }, { 62, 2.3f, 62 }, TEAL);
    cafeStreet(f, 2.0f, 2);
    // 코브의 목조 집 (u 40, v 40)
    fmodel(f, mHouse, { 40, 2.0f, 40 }, -PI * 0.75f);
    // 거대한 팽이 토템 (높이 10m): update 가 돌린다
    if (mTop) { topFrame = faceFrame(f, { 22, 2.0f, 40 }, 0.0f); topIdx = (int)localModels.size(); fmodel(f, mTop, { 22, 2.0f, 40 }, 0.0f); }
    flight(f, { 40, 12, 40 }, WARM, 20.0f);
    flight(f, { 0, 30, 0 }, COOL, 50.0f);
}

void districtD() {     // -z: 비르아켐 다리 + 설산 요새
    const Face& f = FACE[3];
    landPlate(f, SNOW);
    // 2층 철제 고가 다리 (둘레 u 46 을 따라 v 방향): 아래 보행로 h 7, 위 철로 h 14, 철기둥 쌍 8m 마다, 32m 마다 돌 교각
    const float bu = 46.0f;
    fspan(f, { bu - 5, 6.4f, -62 }, { bu + 5, 7.0f, 62 }, WALK);
    fspan(f, { bu - 3, 13.4f, -62 }, { bu + 3, 14.0f, 62 }, IRON);
    for (int s = -1; s <= 1; s += 2) {
        fspan(f, { bu + s * 5 - 0.1f, 7.0f, -62 }, { bu + s * 5 + 0.1f, 8.1f, 62 }, IRON);
        if (s > 0) fspan(f, { bu + s * 3 - 0.1f, 14.0f, -62 }, { bu + s * 3 + 0.1f, 15.1f, 62 }, IRON);
        else {      // 서쪽 철로 난간은 트러스 다리 들머리 (v 42~46) 를 비운다
            fspan(f, { bu - 3.1f, 14.0f, -62 }, { bu - 2.9f, 15.1f, 42 }, IRON);
            fspan(f, { bu - 3.1f, 14.0f, 46 }, { bu - 2.9f, 15.1f, 62 }, IRON);
        }
    }
    for (float v = -60; v <= 60; v += 8)
        for (int s = -1; s <= 1; s += 2) fmodel(f, mColumn, { bu + s * 3.2f, 2.0f, v }, 0.0f, true, glm::vec3(1.0f), { 0.2f, 1.0f, 0.2f });     // 모델이 뭉툭해 옆으로 좁힌다
    for (float v : { -48.0f, -16.0f, 16.0f, 48.0f }) fspan(f, { bu - 6, 2.0f, v - 2 }, { bu + 6, 6.4f, v + 2 }, LIME);
    for (float v : { -40.0f, 0.0f, 40.0f }) flight(f, { bu, 12, v }, COOL, 26.0f);
    // 설산 요새 (u -57~-29, v 31~57): 눈 쌓인 경사 기단 → 띠창 + 세로 핀 콘크리트 몸 → 위로 내민 전망층 (긴 유리 띠)
    //   → 눈 덮인 지붕판, 통신 철탑, 접시 안테나, 계단탑. 동쪽(u -29) 3층 발코니에서 철제 다리 철로로 트러스 다리가 건너간다
    fspan(f, { -57, 2, 31 }, { -29, 7, 57 }, CONC2);
    struct Ed { glm::vec3 o; float yaw, len; };
    for (Ed e : { Ed{ { -29, 2, 44 }, PI * 0.5f, 26 }, Ed{ { -57, 2, 44 }, -PI * 0.5f, 26 }, Ed{ { -43, 2, 57 }, 0.0f, 28 }, Ed{ { -43, 2, 31 }, PI, 28 } }) {
        fdec(f, e.o, e.yaw, { 0, 2.5f, 0.75f }, -0.35f, { e.len + 3.6f, 5.3f, 0.3f }, CONC2);          // 기운 기단 벽
        fdec(f, e.o, e.yaw, { 0, 0.6f, 2.4f }, -1.05f, { e.len + 6.0f, 2.6f, 0.5f }, SNOW);           // 바람에 쌓인 눈 둔덕
    }
    fspan(f, { -57.2f, 7, 30.8f }, { -28.8f, 7.35f, 57.2f }, SNOW, false);
    fspan(f, { -53, 7, 35 }, { -33, 22, 53 }, CONC2);                                                   // 몸
    for (float y : { 9.0f, 12.6f, 16.2f, 19.8f }) fspan(f, { -53.12f, y, 34.88f }, { -32.88f, y + 1.5f, 53.12f }, GLASS, false);
    for (float t = -52.0f; t <= -34.0f; t += 2.5f)
        for (float v : { 34.6f, 53.4f }) fbox(f, { t, 14.5f, v }, { 0.3f, 15.0f, 0.8f }, CONC, false);
    for (float t = 36.5f; t <= 52.0f; t += 2.5f)
        for (float u : { -53.4f, -32.6f }) fbox(f, { u, 14.5f, t }, { 0.8f, 15.0f, 0.3f }, CONC, false);
    fspan(f, { -56, 21.6f, 33 }, { -31, 22.0f, 56 }, DARKSTONE, false);                                // 내민 층 밑면
    fspan(f, { -56, 22, 33 }, { -31, 29, 56 }, CONC2);                                                  // 전망층
    fspan(f, { -56.15f, 23.8f, 32.85f }, { -30.85f, 27.4f, 56.15f }, GLASS, false);
    for (float t = -54.0f; t <= -33.0f; t += 3.0f)
        for (float v : { 32.75f, 56.25f }) fbox(f, { t, 25.6f, v }, { 0.25f, 3.8f, 0.3f }, IRON, false);
    for (float t = 35.0f; t <= 54.0f; t += 3.0f)
        for (float u : { -56.25f, -30.75f }) fbox(f, { u, 25.6f, t }, { 0.3f, 3.8f, 0.25f }, IRON, false);
    fspan(f, { -56.6f, 29, 32.4f }, { -30.4f, 29.6f, 56.6f }, CONC);                                  // 지붕판 + 눈
    fspan(f, { -56.3f, 29.6f, 32.7f }, { -30.7f, 30.0f, 56.3f }, SNOW, false);
    fspan(f, { -35, 2, 54 }, { -31, 33, 58 }, CONC2);                                                   // 계단탑
    fspan(f, { -33.6f, 9, 58.05f }, { -32.4f, 30, 58.15f }, GLASS, false);
    fspan(f, { -35.3f, 33, 53.7f }, { -30.7f, 33.4f, 58.3f }, SNOW, false);
    // 통신 철탑 (높이 16, 세 기둥 + 가로대 + 꼭대기 경고등)
    {
        glm::vec3 b(-40, 30, 40);
        glm::vec3 leg[3] = { b + glm::vec3(-1.4f, 0, -1.0f), b + glm::vec3(1.4f, 0, -1.0f), b + glm::vec3(0, 0, 1.6f) };
        glm::vec3 tip = b + glm::vec3(0, 16, 0);
        for (int i = 0; i < 3; ++i) {
            fbeam(f, leg[i], tip, 0.18f, IRON);
            for (float k : { 0.25f, 0.5f, 0.75f }) fbeam(f, glm::mix(leg[i], tip, k), glm::mix(leg[(i + 1) % 3], tip, k), 0.1f, IRON);
            fbeam(f, glm::mix(leg[i], tip, 0.25f), glm::mix(leg[(i + 1) % 3], tip, 0.5f), 0.08f, IRON);
        }
        fbox(f, tip + glm::vec3(0, 3, 0), { 0.12f, 6.0f, 0.12f }, IRON, false);
        fbox(f, tip + glm::vec3(0, 6.1f, 0), { 0.4f, 0.4f, 0.4f }, CANVAS_R, false);
    }
    // 접시 안테나 둘 (받침 + 기운 접시)
    for (glm::vec2 d : { glm::vec2(-51, 50), glm::vec2(-51, 39) }) {
        fbox(f, { d.x, 31.0f, d.y }, { 0.5f, 2.0f, 0.5f }, IRON, false);
        fdec(f, { d.x, 32.6f, d.y }, PI * 0.5f, { 0, 0, 0 }, -0.8f, { 3.2f, 3.2f, 0.25f }, CONC);
        fdec(f, { d.x, 32.6f, d.y }, PI * 0.5f, { 0, 0.3f, 0.9f }, -0.8f, { 0.12f, 0.12f, 1.8f }, IRON);
    }
    // 3층 발코니 (다리 들머리) + 문
    fspan(f, { -33, 13.4f, 39 }, { -29, 14.0f, 49 }, CONC);
    fspan(f, { -32.95f, 14.0f, 42 }, { -32.85f, 16.8f, 46 }, GLASS, false);
    // 트러스 다리: 발코니(u -29) → 철로 상판(u 43), 상판 윗면 h 14. 양옆 난간(밟는 판정) + 워런 트러스 + 콘크리트 기둥 둘
    const float tu0 = -29.0f, tu1 = bu - 3.0f;
    fspan(f, { tu0, 13.4f, 42 }, { tu1, 14.0f, 46 }, WALK);
    for (float v : { 42.0f, 46.0f }) {
        fspan(f, { tu0, 14.0f, v - 0.1f }, { tu1, 15.1f, v + 0.1f }, IRON);
        fbeam(f, { tu0, 17.0f, v }, { tu1, 17.0f, v }, 0.3f, IRON);
        fbeam(f, { tu0, 13.7f, v }, { tu1, 13.7f, v }, 0.35f, IRON);
        int nseg = int((tu1 - tu0) / 4.0f);
        for (int i = 0; i < nseg; ++i) {
            float ua = tu0 + (tu1 - tu0) * i / nseg, ub = tu0 + (tu1 - tu0) * (i + 1) / nseg;
            fbeam(f, { ua, i % 2 ? 17.0f : 13.7f, v }, { ub, i % 2 ? 13.7f : 17.0f, v }, 0.16f, IRON);
            fbeam(f, { ua, 13.7f, v }, { ua, 17.0f, v }, 0.12f, IRON);
        }
    }
    for (float t = tu0; t <= tu1; t += 8.0f) fbeam(f, { t, 17.0f, 42 }, { t, 17.0f, 46 }, 0.12f, IRON);     // 윗 가로대
    for (float t : { -8.0f, 16.0f }) {
        fspan(f, { t - 0.7f, 2, 43.3f }, { t + 0.7f, 13.4f, 44.7f }, CONC2);
        fspan(f, { t - 1.2f, 12.6f, 41.6f }, { t + 1.2f, 13.4f, 46.4f }, CONC2);
    }
    flight(f, { -43, 10, 44 }, COOL, 24.0f);
    ringBlocks(f, [](float u0, float u1, float v0, float v1) {
        return u0 > 30 || v1 > 30 || (u1 > -46 && u0 < -16 && v0 < -30); },     // 다리, 요새·연결 다리, C 에서 오는 접힌 거리
        ringHaussmann);
    cafeStreet(f, 2.0f, 3);
}

void districtE() {     // +x: 에셔 '오르기와 내리기' 펜로즈 계단. 둘레 (v 44) 사각 건물 (한 변 24, 폭 5) 지붕 위를 도는 계단,
                       //   변마다 4m 오르고 넷째 변 끝에서 끊긴다. 아래는 아치 창이 난 사암 벽 (무늬 19), 모서리마다 탑
    const Face& f = FACE[4];
    landPlate(f, MARBLE);
    ringBlocks(f, [](float u0, float u1, float v0, float) { return v0 > 30 && u1 > -20 && u0 < 20; }, ringHaussmann);   // 펜로즈 건물 자리
    cafeStreet(f, 2.0f, 0);
    const float R = 12.0f, W = 5.0f, RUN = (2.0f * R - W) / 8.0f;     // 모서리 탑 사이 한 변 길이 = RUN × 8 (19m)
    const glm::vec2 O(0.0f, 44.0f);
    const glm::vec2 corner[4] = { O + glm::vec2(-R, -R), O + glm::vec2(R, -R), O + glm::vec2(R, R), O + glm::vec2(-R, R) };
    Material wall = onFace(SAND, f);
    auto box2 = [&](glm::vec2 c, glm::vec2 sz, float y0, float y1, const Material& m, bool solid = true) {
        if (y1 - y0 < 0.01f) return;
        fbox(f, { c.x, (y0 + y1) * 0.5f, c.y }, { sz.x, y1 - y0, sz.y }, m, solid);
    };
    for (int k = 0; k < 4; ++k) {
        glm::vec2 a = corner[k], b = corner[(k + 1) % 4], dir = glm::normalize(b - a), side(-dir.y, dir.x);
        glm::vec2 ad = glm::abs(dir), as = glm::abs(side);
        float L = 2.5f + 4.0f * k;                         // 이 변이 시작하는 높이 (모서리 탑 꼭대기)
        // 모서리 탑: 벽보다 조금 굵고, 꼭대기 처마 + 낮은 난간 네 귀
        box2(a, glm::vec2(W + 0.6f), 2.0f, L, wall);
        box2(a, glm::vec2(W + 1.2f), L - 0.35f, L - 0.05f, DARKSTONE, false);
        box2(a, glm::vec2(W), L - 0.05f, L, TRAV);
        // 변 아래 벽 (한 덩어리라 창 줄이 이어진다) + 그 위 처마 띠
        glm::vec2 mid = a + dir * (W * 0.5f + RUN * 4.0f);
        glm::vec2 wsz = ad * (RUN * 8.0f) + as * W;
        box2(mid, wsz, 2.0f, L - 0.1f, wall);
        box2(mid, wsz + as * 0.6f, L - 0.35f, L - 0.05f, DARKSTONE, false);
        // 변 = 평지 통로 10m + 계단 16단 (단 높이 0.25, 너비 0.5 = 8m) + 위 통로 10m. 계단은 가운데
        const float SIDE = RUN * 8.0f, FLIGHT = 8.0f, WALK = (SIDE - FLIGHT) * 0.5f, RISE = 0.25f, TREAD = 0.5f;
        float s0 = W * 0.5f;                                           // 변 시작 (모서리 탑 끝)에서 거리
        auto along = [&](float d) { return a + dir * (s0 + d); };
        auto rails = [&](float d0, float d1, float top) {               // 양쪽 낮은 돌 난간 + 갓돌
            glm::vec2 c = along((d0 + d1) * 0.5f);
            for (int s = -1; s <= 1; s += 2) {
                glm::vec2 rc = c + side * (s * (W * 0.5f - 0.15f));
                box2(rc, ad * (d1 - d0) + as * 0.3f, top, top + 0.75f, wall, false);
                box2(rc, ad * (d1 - d0) + as * 0.42f, top + 0.75f, top + 0.88f, DARKSTONE, false);
            }
        };
        // 아래 통로
        box2(along(WALK * 0.5f), ad * WALK + as * W, L - 0.1f, L, TRAV);
        rails(0.0f, WALK, L);
        // 계단: 몸(사암) + 디딤판(트래버틴, 0.04 앞으로 나온 코) + 코 밑 그림자 줄
        for (int i = 0; i < 16; ++i) {
            float d0 = WALK + TREAD * i, top = L + RISE * (i + 1);
            glm::vec2 c = along(d0 + TREAD * 0.5f);
            box2(c, ad * TREAD + as * (W - 0.6f), L - 0.1f, top - 0.07f, wall);
            box2(along(d0 + TREAD * 0.5f - 0.02f), ad * (TREAD + 0.04f) + as * (W - 0.6f), top - 0.07f, top, TRAV);
            box2(along(d0 - 0.02f), ad * 0.04f + as * (W - 0.62f), top - 0.13f, top - 0.07f, DARKSTONE, false);
            rails(d0, d0 + TREAD, top);
        }
        // 위 통로 (다음 모서리 탑 높이 L + 4)
        box2(along(WALK + FLIGHT + WALK * 0.5f), ad * WALK + as * W, L, L + 4.0f - 0.1f, wall);
        box2(along(WALK + FLIGHT + WALK * 0.5f), ad * WALK + as * W, L + 4.0f - 0.1f, L + 4.0f, TRAV);
        rails(WALK + FLIGHT, SIDE, L + 4.0f);
    }
    flight(f, { O.x, 14, O.y }, WARM * 0.7f, 30.0f);
}

void districtF() {     // -x: 호텔 로비 / 엘리베이터 홀 (둘레 u < -30)
    const Face& f = FACE[5];
    landPlate(f, BEIGE);
    ringBlocks(f, [](float u0, float, float, float) { return u0 < -40; }, ringHaussmann);     // 로비 (u < -30)
    cafeStreet(f, 2.0f, 1);
    fspan(f, { -62, 2, -34 }, { -32, 2.06f, 34 }, CARPET, false);                            // 로비 카펫
    for (float u : { -34.0f, -48.0f })
        for (int sv = -1; sv <= 1; sv += 2) fbox(f, { u, 2.0f + 9.0f, sv * 22.0f }, { 1.6f, 18.0f, 1.6f }, CREAM);   // 로비 기둥
    fspan(f, { -54, 2, -30 }, { -52, 10, 30 }, CREAM);                                    // 엘리베이터 벽
    for (float v = -24; v <= 24; v += 8) fmodel(f, mElevDoor, { -51.7f, 2, v }, PI * 0.5f, false);                // 엘리베이터 문
    for (glm::vec2 p : { glm::vec2(-46, -12), glm::vec2(-46, 12), glm::vec2(-38, 28), glm::vec2(-38, -28) }) fmodel(f, mCart, { p.x, 2, p.y }, p.y * 0.05f);   // 짐 카트
    fspan(f, { -41.2f, 2, -8 }, { -40, 3.2f, 8 }, WOOD);                                    // 프런트 데스크
    for (glm::vec2 p : { glm::vec2(-36, -16), glm::vec2(-36, 16), glm::vec2(-58, 40), glm::vec2(-58, -40) })
        fbox(f, { p.x, 2.6f, p.y }, { 1.4f, 1.2f, 3.2f }, CANVAS_R);                      // 소파
    fspan(f, { -62, 2, -62 }, { 62, 2.06f, -58 }, CARPET, false);
    flight(f, { -42, 16, 0 }, WARM, 34.0f);
    fbox(f, { -42, 18, 0 }, { 3, 1.2f, 3 }, LAMP, false);    // 샹들리에
}

const float SHAFT_X = -42.0f;     // 엘리베이터 샤프트 자리 (면 u). -x 복도 팔의 넷째 칸 가운데
// ---------- 엘리베이터 샤프트 (A~D, u -42 v 0): 철골 틀 + 나선 계단, 복도 바깥면(h 82.7) 까지 ----------
void shaft(const Face& f, float g) {
    const float u = SHAFT_X, top = CY - 6.0f;    // 복도 안쪽 바닥면 높이 (h 83.7)
    for (int su = -1; su <= 1; su += 2)
        for (int sv = -1; sv <= 1; sv += 2) fspan(f, { u + su * 4 - 0.3f, g, sv * 4 - 0.3f }, { u + su * 4 + 0.3f, top - 1.0f, sv * 4 + 0.3f }, IRON);
    for (float h = g + 12; h < top - 4; h += 12)
        for (int s = -1; s <= 1; s += 2) {
            fspan(f, { u - 4.3f, h, s * 4 - 0.3f }, { u + 4.3f, h + 0.4f, s * 4 + 0.3f }, IRON);
            fspan(f, { u + s * 4 - 0.3f, h, -4.3f }, { u + s * 4 + 0.3f, h + 0.4f, 4.3f }, IRON);
        }
    // 나선 계단: 한 바퀴 16단, 단마다 0.45 이하로 오른다. 디딤판은 가운데 기둥에서 바깥으로 뻗은 나무판 (그림),
    //   밟는 건 판 가운데 숨은 상자. 바깥 끝을 따라 철 난간 (단마다 손잡이 토막, 두 단마다 난간동자)
    int n = (int)ceilf((top - g) / 0.45f);
    const float STEP = PI / 8.0f;
    auto at = [&](int i, float r, float dh) {
        float a = i * STEP, hh = g + (top - g) * (i + 1) / n;
        return P(f, { u + cosf(a) * r, hh + dh, sinf(a) * r });
    };
    for (int i = 0; i < n; ++i) {
        float a = i * STEP, hh = g + (top - g) * (i + 1) / n;
        glm::mat4 F = faceFrame(f, { u + cosf(a) * 1.85f, hh, sinf(a) * 1.85f }, atan2f(cosf(a), sinf(a)));     // z: 바깥 (반지름)
        localDecor.push_back({ F * glm::translate(glm::mat4(1.0f), { 0, -0.06f, 0 }) * glm::scale(glm::mat4(1.0f), { 1.05f, 0.12f, 2.6f }), WOOD });
        localDecor.push_back({ F * glm::translate(glm::mat4(1.0f), { 0, -0.2f, 0.1f }) * glm::scale(glm::mat4(1.0f), { 0.12f, 0.16f, 2.4f }), IRON });   // 받침 철
        fbox(f, { u + cosf(a) * 1.9f, hh - 0.06f, sinf(a) * 1.9f }, { 0.75f, 0.12f, 0.75f }, WOOD);                       // 밟는 상자
        // 손잡이: 이 단 바깥 끝 → 다음 단 바깥 끝 (높이 +0.95)
        glm::vec3 p0 = at(i, 3.0f, 0.95f), p1 = at(i + 1, 3.0f, 0.95f), z = p1 - p0;
        float len = glm::length(z); z /= len;
        glm::vec3 x = glm::normalize(glm::cross(f.up, z)), y = glm::cross(z, x);
        glm::mat4 M(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4((p0 + p1) * 0.5f, 1));
        localDecor.push_back({ M * glm::scale(glm::mat4(1.0f), { 0.08f, 0.08f, len + 0.04f }), IRON });
        if (i % 2 == 0) {
            glm::vec3 b = at(i, 3.0f, 0.0f);
            localDecor.push_back({ glm::translate(glm::mat4(1.0f), b + f.up * 0.47f) * glm::scale(glm::mat4(1.0f), glm::abs(f.u) * 0.05f + glm::abs(f.up) * 0.95f + glm::abs(f.v) * 0.05f), IRON });
        }
    }
    fbox(f, { u, (g + top) * 0.5f, 0 }, { 1.0f, top - g, 1.0f }, IRON);     // 가운데 기둥
}

// ---------- 회전 호텔 복도 (x -70~70, 안쪽 단면 12×12, 벽 1) ----------
// 복도 칸: 가운데 교차로(한 변 14) 밖으로 팔마다 10m 칸 6개 (7 ~ 67). -x 팔 넷째 칸(x -37~-47)이 샤프트 교차로
const int ARM_CELLS = 6;
const float ARM0 = 7.0f, CELL = 10.0f, ARM1 = ARM0 + CELL * ARM_CELLS;
// x 축 복도 좌표 → 축 a (0 x, 1 y, 2 z) 복도 좌표: 성분을 돌려 놓는다 (오른손 좌표계 유지)
glm::vec3 perm(glm::vec3 v, int a) { return a == 0 ? v : (a == 1 ? glm::vec3(v.z, v.x, v.y) : glm::vec3(v.y, v.z, v.x)); }

// 호텔 복도 팔 하나 (축 a, 방향 s). 네 안쪽 면이 다 바닥: 카펫·몰딩·벽등·객실 문·짐 카트, 칸마다 창, 끝에 몰딩 테
void corridorArm(int a, int s) {
    const glm::vec3 C(0, CY, 0);
    const glm::vec3 N[4] = { { 0, -1, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, -1 } };
    const glm::vec3 T[4] = { { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, -1, 0 } };
    auto wp = [&](float x, int k, float l, float d) { return C + perm(glm::vec3(x, 0, 0) + T[k] * l + N[k] * (6.0f + d), a); };
    auto wall = [&](int k, float x0, float x1, float l0, float l1, float d0, float d1, const Material& m, bool solid = true) {
        glm::vec3 p = wp(x0, k, l0, d0), q = wp(x1, k, l1, d1);
        bo::span(glm::min(p, q), glm::max(p, q), m, solid);
    };
    auto X = [&](float d) { return s * d; };     // 가운데에서 거리 → 축 좌표
    for (int k = 0; k < 4; ++k) {
        const Material& shell = (k + a) % 2 ? CREAM : BEIGE;
        for (int c = 0; c < ARM_CELLS; ++c) {
            float x0 = X(ARM0 + c * CELL), x1 = X(ARM0 + (c + 1) * CELL), xm = (x0 + x1) * 0.5f;
            bool junction = a == 0 && s < 0 && c == 3;                     // x -37~-47: 샤프트 구멍 8×8
            bool window = !junction && (c + k + (s > 0)) % 2 == 0;        // 4×4 창
            float hw = junction ? 4.0f : 2.0f, lo = std::min(x0, x1), hi = std::max(x0, x1);
            if (!junction && !window) {
                wall(k, lo, hi, -7, 7, 0, 1, shell);
                wall(k, lo, hi, -2, 2, -0.04f, 0, CARPET, false);
                continue;
            }
            wall(k, lo, xm - hw, -7, 7, 0, 1, shell);
            wall(k, xm + hw, hi, -7, 7, 0, 1, shell);
            wall(k, xm - hw, xm + hw, -7, -hw, 0, 1, shell);
            wall(k, xm - hw, xm + hw, hw, 7, 0, 1, shell);
            wall(k, lo, xm - hw, -2, 2, -0.04f, 0, CARPET, false);
            wall(k, xm + hw, hi, -2, 2, -0.04f, 0, CARPET, false);
        }
        wall(k, std::min(X(ARM0), X(ARM1)), std::max(X(ARM0), X(ARM1)), 5.6f, 6.0f, -0.4f, 0, WOOD, false);
        // 복도 바닥 k 의 틀: 위 = -N, 앞 = +T (l -6 벽에서 안쪽을 본다)
        auto frame = [&](float x, float l, float h, glm::vec3 front) {
            glm::vec3 up = perm(-N[k], a), fr = perm(front, a);
            return glm::mat4(glm::vec4(glm::cross(up, fr), 0), glm::vec4(up, 0), glm::vec4(fr, 0), glm::vec4(wp(x, k, l, -h), 1));
        };
        for (int c = 0; c < ARM_CELLS; ++c) {
            if (a == 0 && s < 0 && c == 3) continue;
            float x = X(ARM0 + (c + 0.5f) * CELL);
            putM(mSconce, frame(x, -5.63f, 2.0f, T[k]), false);                                     // 벽등 (칸 가운데)
            wall(k, x - 0.1f, x + 0.1f, -5.75f, -5.55f, -2.5f, -2.25f, SCONCE, false);              // 갓 속 불빛
            if (c % 2 == 1) putM(mDoor, frame(X(ARM0 + c * CELL), -5.89f, 0.0f, T[k]), false);      // 객실 문 (칸 경계, 20m 마다)
        }
        putM(mCart, frame(X(ARM0 + CELL * (k % 2 ? 2.3f : 4.6f)), 3.5f, 0.0f, glm::vec3(1, 0, 0)), true);   // 짐 카트 (엄폐)
    }
    // 끝 몰딩 테 (엘리베이터 홀 입구)
    float xe = X(ARM1);
    for (int k = 0; k < 4; ++k) wall(k, xe - 0.5f, xe + 0.5f, -7.6f, 7.6f, 1.0f, 1.6f, WOOD);
    for (float d : { 20.0f, 45.0f }) bo::light(C + perm(glm::vec3(X(d), 0, 0), a), WARM * 0.8f, 16.0f);
}

// ---------- 호텔 복도: x·y·z 세 축 여섯 팔 + 가운데 교차로 (한 변 14 철골 틀, 여섯 면 모두 열림) ----------
void corridor() {
    for (int a = 0; a < 3; ++a)
        for (int s = -1; s <= 1; s += 2) corridorArm(a, s);
    const glm::vec3 C(0, CY, 0);
    for (int a = 0; a < 3; ++a)        // 교차로 모서리 기둥 12개 (축 a 를 따라, 다른 두 축은 ±6.5)
        for (int q = 0; q < 4; ++q) {
            float p1 = q & 1 ? 6.5f : -6.5f, p2 = q & 2 ? 6.5f : -6.5f;
            glm::vec3 c = C + perm(glm::vec3(0, p1, p2), a), sz = perm(glm::vec3(14.0f, 1.0f, 1.0f), a);
            bo::box(c, sz, WOOD);
        }
    bo::light(C, WARM, 18.0f);
    bo::box(C, glm::vec3(1.6f), LAMP, false);     // 교차로 한가운데 샹들리에
}

// ---------- 접힌 거리 (A→B 모서리, x 20~42). T 로 C→D 모서리에도 같은 모양 ----------
void foldStreet(glm::mat3 R, glm::vec3 shift) {
    auto B = [&](glm::vec3 lo, glm::vec3 hi, const Material& m, bool solid = true) {
        glm::vec3 a = R * (lo - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0) + shift, b = R * (hi - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0) + shift;
        bo::span(glm::min(a, b), glm::max(a, b), m, solid);
    };
    // 거울(행렬식 -1)이면 그림용 상자는 같은 자리의 회전으로 (상자는 x 대칭이라 모양이 같고, 면이 뒤집혀 안 보이는 일이 없다)
    glm::mat3 Ro = glm::determinant(R) < 0.0f ? R * glm::mat3(glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)) : R;
    auto D = [&](glm::vec3 c, glm::vec3 s, float tilt, const Material& m) {     // 45° 기운 그림용 상자 (x 축 둘레)
        glm::vec3 cc = R * (c - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0) + shift;
        glm::mat4 M = glm::translate(glm::mat4(1.0f), cc) * glm::mat4(Ro) * glm::rotate(glm::mat4(1.0f), tilt, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), s);
        localDecor.push_back({ M, m });
    };
    const float x0 = 20.0f, x1 = 42.0f;
    for (int k = 0; k < 96; ++k) {      // 칸마다 0.5 나아가고 0.5 오른다: z 40 → 88, y 0 → 48
        float z = 40.0f + 0.5f * k, top = 0.5f * (k + 1);
        B({ x0, 0, z }, { x1, top, z + 0.5f }, k % 8 == 7 ? WALK : ASPH);
    }
    // 45° 인도 판 (그림만) + 기울어 선 오스만 건물 (그림만, 거리 면에 수직으로 선다)
    //   건물 틀: x 그대로, 위 n = (0, s2, -s2), 깊이 w = (0, s2, s2). 무늬 8 은 상자 위(+y) 축으로 층·창을 그린다
    const float s2 = 0.70710678f;
    const glm::vec3 n(0, s2, -s2), wdir(0, s2, s2);
    for (int side = 0; side < 2; ++side) {
        float sx = side ? 1.0f : -1.0f;                    // 거리 바깥쪽
        float xc = side ? x1 + 4.6f : x0 - 4.6f;
        D({ xc, 24.0f, 64.0f }, { 9.0f, 0.4f, 48.0f * 1.41421f }, -PI * 0.25f, WALK);
        for (int j = 0; j < 6; ++j) {
            float sl = 4.5f + j * 9.0f;                    // 경사 따라 거리
            glm::vec3 base(xc, sl * s2, 40.0f + sl * s2);
            float h = (j % 2 ? 17.0f : 21.0f) + rf(-1.5f, 1.5f), W = 8.8f, Dd = 8.6f;
            auto Bx = [&](float lx, float ly, float lz, glm::vec3 sz, const Material& m) {     // 건물 틀 상자 (밑면 가운데 기준)
                D(base + glm::vec3(lx, 0, 0) + n * ly + wdir * lz, sz, -PI * 0.25f, m);
            };
            Bx(0, h * 0.5f, 0, { W, h, Dd }, LIME);
            Bx(0, 2.25f, 0, { W + 0.6f, 4.5f, Dd + 0.6f }, LIME);                               // 석재 1층
            Bx(-sx * (W * 0.5f + 0.05f), 1.8f, 0, { 0.12f, 2.6f, 6.0f }, GLASS);               // 거리 쪽 가게 유리
            Bx(-sx * (W * 0.5f + 0.6f), 3.6f, 0, { 1.2f, 0.25f, 6.6f }, j % 2 ? CANVAS_G : CANVAS_R);   // 차양
            for (float fl : { 7.9f, h - 3.2f }) {                                               // 발코니 석판 + 철 난간
                Bx(0, fl - 0.12f, 0, { W + 1.6f, 0.25f, Dd + 1.6f }, LIME);
                Bx(-sx * (W * 0.5f + 0.76f), fl + 0.45f, 0, { 0.08f, 0.9f, Dd + 1.6f }, IRON);
                Bx(sx * (W * 0.5f + 0.76f), fl + 0.45f, 0, { 0.08f, 0.9f, Dd + 1.6f }, IRON);
            }
            Bx(0, h - 0.25f, 0, { W + 1.4f, 0.5f, Dd + 1.4f }, LIME);                          // 처마
            Bx(0, h + 0.8f, 0, { W - 1.0f, 1.6f, Dd - 1.0f }, ZINC);                           // 맨사드 세 단
            Bx(0, h + 2.3f, 0, { W - 2.2f, 1.4f, Dd - 2.2f }, ZINC);
            Bx(0, h + 3.35f, 0, { W - 4.8f, 0.7f, Dd - 4.8f }, ZINC);
            for (int d = -1; d <= 1; d += 2) {                                                   // 거리 쪽 도머 둘
                Bx(-sx * (W * 0.5f - 0.9f), h + 1.6f, d * 2.0f, { 1.2f, 2.0f, 1.3f }, LIME);
                Bx(-sx * (W * 0.5f - 0.27f), h + 1.45f, d * 2.0f, { 0.06f, 1.1f, 0.75f }, GLASS);
            }
            Bx(sx * 1.5f, h + 3.0f, Dd * 0.5f - 0.7f, { 3.4f, 4.4f, 1.2f }, LIME);             // 경계벽 굴뚝 + 통
            for (int k = -1; k <= 1; ++k) Bx(sx * 1.5f + k * 0.9f, h + 5.5f, Dd * 0.5f - 0.7f, { 0.35f, 0.6f, 0.35f }, TERRA);
        }
    }
    B({ x0 + 10.5f, 0.5f * 30, 40 + 0.5f * 29 }, { x0 + 11.5f, 0.5f * 30 + 5, 40 + 0.5f * 30 }, IRON);     // 경사 가로등 둘
    B({ x0 + 10.5f, 0.5f * 70, 40 + 0.5f * 69 }, { x0 + 11.5f, 0.5f * 70 + 5, 40 + 0.5f * 70 }, IRON);
    glm::vec3 lp = R * (glm::vec3(31, 30, 64) - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0) + shift;
    bo::light(lp, WARM, 30.0f);
}

// ---------- 이음매 경사: x 축과 나란한 네 모서리(A/B, B/C, C/D, D/A)를 45° 계단으로 채운다 ----------
//   중력이 바뀌면 옛 바닥 가운데 있던 사람은 벽이 된 옛 바닥을 따라 떨어져 이음매에 닿는다 → 여기서 새 바닥으로 걸어 내려온다.
//   기울어지는 단계(update)에서 미끄러져 오는 곳도 여기. A/B 를 짓고 x 축 둘레 90° 씩 돌려 넷
glm::mat3 rotX(int quarter) {
    glm::mat3 R(glm::rotate(glm::mat4(1.0f), quarter * PI * 0.5f, glm::vec3(1, 0, 0)));
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) R[c][r] = roundf(R[c][r]);
    return R;
}
void seams() {
    const int N = 52;                        // 땅판 끝(v 62)에서 이웃 면 땅판 윗면(h 2)까지, 칸마다 약 0.5m
    const float z0 = 62.0f, run = (H - 2.0f - z0) / N, rise = (H - 62.0f) / N;
    for (int q = 0; q < 4; ++q) {
        glm::mat3 R = rotX(q);
        auto B = [&](glm::vec3 lo, glm::vec3 hi, const Material& m) {
            glm::vec3 a = R * (lo - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0), b = R * (hi - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0);
            bo::span(glm::min(a, b), glm::max(a, b), m);
        };
        const Material& top = q == 0 ? TRAV : q == 1 ? ZINC : q == 2 ? CONC : SNOW;
        auto W = [&](glm::vec3 v) { return R * (v - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0); };
        for (int j = 0; j < N; ++j) {
            float zf = z0 + run * j, yt = rise * (j + 1);
            B({ -60, 0, zf }, { 60, yt, z0 + run * (j + 1) }, j % 13 == 12 ? WALK : top);
            beam(W({ -60, yt - 0.05f, zf + 0.04f }), W({ 60, yt - 0.05f, zf + 0.04f }), 0.12f, DARKSTONE);     // 디딤판 코 (그림자 줄)
        }
        // 양옆 낮은 돌 난간벽 (경사 따라 단마다) + 가운데·옆 철 손잡이 (기둥 네 단마다) + 가로등 13 단마다
        for (int j = 0; j < N; ++j) {
            float zf = z0 + run * j, yt = rise * (j + 1);
            for (float x : { -60.4f, 60.4f }) {
                glm::vec3 a = W({ x - 0.4f, 0, zf }), b = W({ x + 0.4f, yt + 1.0f, zf + run });
                bo::span(glm::min(a, b), glm::max(a, b), top);
            }
        }
        for (float x : { -60.4f, 0.0f, 60.4f }) {
            float hy = x == 0.0f ? 1.0f : 1.6f;
            beam(W({ x, rise + hy, z0 }), W({ x, rise * N + hy, z0 + run * (N - 1) }), 0.12f, IRON);
            for (int j = 0; j < N; j += 4) beam(W({ x, rise * (j + 1), z0 + run * (j + 0.5f) }), W({ x, rise * (j + 1) + hy, z0 + run * (j + 0.5f) }), 0.08f, IRON);
        }
        for (int j = 6; j < N; j += 13)
            for (float x : { -60.4f, 60.4f }) {
                float zc = z0 + run * (j + 0.5f), yb = rise * (j + 1) + 1.0f;
                beam(W({ x, yb, zc }), W({ x, yb + 4.5f, zc }), 0.18f, IRON);
                beam(W({ x, yb + 4.5f, zc }), W({ x * 0.985f, yb + 4.5f, zc }), 0.12f, IRON);
                glm::vec3 lc = W({ x * 0.985f, yb + 4.2f, zc });
                localDecor.push_back({ glm::translate(glm::mat4(1.0f), lc) * glm::scale(glm::mat4(1.0f), glm::vec3(0.45f)), LAMP });
            }
        bo::light(R * (glm::vec3(0, 20, 80) - glm::vec3(0, CY, 0)) + glm::vec3(0, CY, 0), WARM * 0.7f, 30.0f);
    }
}

void build() {
    rng.seed(4044u);
    initMats();
    preloadModels(DIR, { "sconce", "hotel_door", "cafe_set", "cafe_front", "paris_lamp", "kiosk", "car", "bir_column", "elevator_door",
                         "luggage_cart", "spinning_top", "cobb_house" });
    mSconce = loadModel(DIR, "sconce");
    mDoor = loadModel(DIR, "hotel_door");
    mCafeSet = loadModel(DIR, "cafe_set");
    mCafeFront = loadModel(DIR, "cafe_front");
    mLamp = loadModel(DIR, "paris_lamp");
    mKiosk = loadModel(DIR, "kiosk");
    mCar = loadModel(DIR, "car");
    mColumn = loadModel(DIR, "bir_column");
    mElevDoor = loadModel(DIR, "elevator_door");
    mCart = loadModel(DIR, "luggage_cart");
    mTop = loadModel(DIR, "spinning_top");
    mHouse = loadModel(DIR, "cobb_house");
    topIdx = -1;
    bo::shell({ 0.56f, 0.60f, 0.68f }, { 0.17f, 0.19f, 0.21f });
    districtA();
    districtB();
    districtC();
    districtD();
    districtE();
    districtF();
    for (int i = 0; i < 4; ++i) shaft(FACE[i], i == 0 ? 0.0f : 2.0f);
    corridor();
    seams();
    foldStreet(glm::mat3(1.0f), glm::vec3(0.0f));
    // C→D 모서리: x 축 둘레 180° 돌리고 x 를 뒤집는다 (x -42~-20)
    foldStreet(glm::mat3(glm::vec3(-1, 0, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, -1)), glm::vec3(0.0f));
}

// ---------- 자동 중력 전환: 2초 흔들림 경고 → 7초 동안 천천히 90° 기울기 (대각선 중력) → 끝에서 방을 실제로 돌린다 ----------
//   큐브 칸(cubies orient)은 건드리지 않는다: 도는 건 이 방 안의 구조물뿐이다 (spinRoom). 도는 중에 플레이어가 큐브 칸을
//   돌리면 칸은 돌아간 채로 두고, 방 회전은 그 뒤에 마저 끝난다 (회전 축을 방 좌표로 기억하므로).
//   기우는 동안 방은 아직 옛 방향 그대로다. 화면만 기존 회전 연출 시점(rotAnimFrom)으로 방 가운데 둘레 θ 만큼 돌려 보여 주고,
//   중력도 같은 θ 만큼 다음 바닥 쪽으로 돌린다 (옆 힘 + 위로 덜어 주는 힘). θ = 90° 가 되면 applyCubeToWorld 로 방을 실제로
//   돌린다. 그때 화면은 이미 새 방향이라 이음매 없이 이어진다. 엔진은 rotAnimActive 면 update 를 멈추므로, 매 프레임
//   그리기(draw)에서 끄고 update 끝에서 다시 켠다
const float WARN_T = 2.0f, TURN_T = 7.0f, GRAV = 18.0f;
float flipT = -1.0f, turnT = -1.0f;     // turnT: 기울기 진행 (0~1, 음수면 안 도는 중)
glm::vec3 turnAxisL(1, 0, 0);     // 회전 축 (방 좌표)
bool ownAnim = false;             // rotAnimActive 를 이 방이 켰는지 (큐브 칸 회전 연출은 끄지 않게)
int lastCell = -1;
// 다음 회전 축 (방 좌표): 방 x 축 (A→B→C→D). 지금 x 축이 세로면 z 축
glm::vec3 nextAxisL() {
    return fabsf((worldOrient * glm::vec3(1, 0, 0)).y) > 0.5f ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
}
glm::mat3 axisRotation(glm::vec3 axis) {
    glm::mat3 R(glm::rotate(glm::mat4(1.0f), PI * 0.5f, axis));
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) R[c][r] = roundf(R[c][r]);     // 원소를 0, ±1 로 (회전 비교가 정확히 맞게)
    return R;
}
// 이 방 안의 구조물만 방 가운데 둘레로 Rl (방 좌표) 만큼 돌린다. 큐브 칸 방향(worldOrient)은 그대로
void spinRoom(const glm::mat3& Rl) {
    glm::mat4 R4 = glm::translate(glm::mat4(1.0f), ROOM_C) * glm::mat4(Rl) * glm::translate(glm::mat4(1.0f), -ROOM_C);
    auto remapFace = [&](Material& m) {     // 무늬 8·14·19 는 texScale 에 '선 면' 번호 → 돈 뒤의 면으로
        if (m.pattern != 8 && m.pattern != 14 && m.pattern != 19) return;
        int k = (int)m.texScale;
        if (k < 0 || k > 5) return;
        glm::vec3 up = Rl * FACE[k].up;
        for (int j = 0; j < 6; ++j)
            if (glm::dot(FACE[j].up, up) > 0.5f) { m.texScale = float(j); break; }
    };
    for (Box& b : localBoxes) {
        b.center = ROOM_C + Rl * (b.center - ROOM_C);
        b.size = glm::abs(Rl * b.size);
        b.shellDir = Rl * b.shellDir;
        remapFace(b.mat);
    }
    for (Decor& d : localDecor) { d.model = R4 * d.model; remapFace(d.mat); }
    for (ModelInst& mi : localModels) mi.local = R4 * mi.local;
    for (LightSrc& l : localLights) l.pos = ROOM_C + Rl * (l.pos - ROOM_C);
    topFrame = R4 * topFrame;
    rebuildWorld();
    // 사람·적·탄도 방과 함께 돈다 (월드 기준 회전)
    glm::mat3 Rw = worldOrient * Rl * glm::transpose(worldOrient);
    auto rot = [&](glm::vec3 p) { return ROOM_C + Rw * (p - ROOM_C); };
    player.pos = rot(eyePosition()) - glm::vec3(0, EYE_H, 0);
    player.pos.y = glm::clamp(player.pos.y, 0.0f, ROOM_HALF * 2.0f - 2.5f);
    player.vel = Rw * player.vel;     // 떨어지던 속도를 새 방향으로 이어 준다
    player.onGround = false;
    for (auto& e : enemies) { e.pos = rot(e.pos); e.vy = 0.0f; }
    for (auto& b : bullets) { b.pos = rot(b.pos); b.vel = Rw * b.vel; }
    for (auto& sh : shards) { sh.pos = rot(sh.pos); sh.vel = Rw * sh.vel; sh.axis = Rw * sh.axis; }
    for (auto& sp : sparks) { sp.pos = rot(sp.pos); sp.vel = Rw * sp.vel; }
    placeAugmentPickup();
    placeEncounter();
}

void update(float dt) {
    if (lastCell != currentCell) { lastCell = currentCell; flipT = -1.0f; turnT = -1.0f; }
    bool warning = flipT > 0.0f && flipT < WARN_T;
    // 팽이 토템: 늘 천천히, 경고·기울기 중엔 빠르게 돈다
    if (topIdx >= 0 && topIdx < (int)localModels.size() && localModels[topIdx].model == mTop) {
        topSpin += dt * (warning || turnT >= 0.0f ? 14.0f : 1.5f);
        glm::vec3 c = (mTop->bmin + mTop->bmax) * 0.5f;
        localModels[topIdx].local = topFrame * glm::rotate(glm::mat4(1.0f), topSpin, glm::vec3(0, 1, 0)) *
                                    glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, mTop->bmin.y, c.z));
    }
    if (turnT >= 0.0f) {              // 기울기 진행 (방을 깨거나 죽어도 끝까지)
        turnT += dt / TURN_T;
        if (turnT >= 1.0f) {          // 90°: 방을 실제로 돌린다. 화면은 이미 새 방향이므로 기존 1.1초 연출은 끈다
            turnT = -1.0f;
            spinRoom(axisRotation(turnAxisL));
            player.camRoll = 0.0f;
            return;
        }
        float th = glm::smoothstep(0.0f, 1.0f, turnT) * PI * 0.5f;
        glm::vec3 turnAxis = glm::round(worldOrient * turnAxisL);     // 큐브 칸이 돌았으면 축도 따라 돈다
        glm::quat q = glm::angleAxis(th, turnAxis);
        rotAnimFrom = q; rotAnimT = 0.0f; rotAnimActive = true; ownAnim = true;     // 화면: 방 가운데 둘레로 θ 돌려 보여 준다
        // 중력: 화면의 '아래'를 옛 방 좌표로 = q⁻¹ (0,-1,0). 엔진 중력(아래 18)과의 차이만 더한다
        glm::vec3 down(0, -1, 0), g = glm::inverse(q) * down, n = glm::normalize(glm::inverse(glm::angleAxis(PI * 0.5f, turnAxis)) * down);
        if (player.onGround) player.vel += n * 126.0f * sinf(th) * dt;     // 땅: 걷기 마찰(14/s)을 이겨 미끄러진다
        else player.vel += (g - down) * GRAV * dt;
        player.camRoll = sinf(globalTime * 26.0f) * 0.02f * sinf(th * 2.0f);
        for (auto& e : enemies) {     // 적도 미끄러진다 (막히면 멈춤)
            if (!e.alive || e.drone) continue;
            glm::vec3 d = n * 7.0f * sinf(th) * dt, c = e.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
            if (!segmentBlocked(c, c + d * 4.0f, nullptr)) e.pos += d;
        }
        return;
    }
    if (roomCleared[currentCell] || wave < 1 || player.dead) { flipT = -1.0f; return; }
    if (flipT < 0.0f) flipT = 8.0f;
    flipT -= dt;
    if (warning) {                    // 경고: 점점 세지는 화면 떨림
        float s = (WARN_T - flipT) / WARN_T;
        player.camRoll = sinf(globalTime * 23.0f) * 0.035f * s + sinf(globalTime * 9.0f) * 0.02f * s;
    }
    if (flipT > 0.0f) return;
    flipT = 20.0f;
    player.camRoll = 0.0f;
    turnAxisL = nextAxisL();
    turnT = 0.0f;
}

// 하늘 돔 (room_04.frag 무늬 13: 해 질 녘 + 머리 위로 뒤집혀 걸린 먼 파리). 구조물 다음이라 깊이 검사를 켠 채 빈 곳만 채운다
void draw() {
    if (shadowPass) return;
    if (ownAnim) { rotAnimActive = false; ownAnim = false; }     // 이번 화면의 시점은 이미 계산됨 → 다음 update 가 멈추지 않게 끈다 (update 끝에서 다시 켠다)
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto Q = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = Q(i, j), b = Q(i + 1, j), c = Q(i + 1, j + 1), e = Q(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(300.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 13, -1, globalTime });
    glDepthMask(GL_TRUE);
}

}  // namespace r04

REGISTER_ROOM(RoomDef{ 4, "INCEPTION", "rooms/room_04.frag", r04::build, r04::update, r04::draw, STYLE_REAL });
