// 23번 칸: 롯데월드 어드벤처 실내 — 실측 1:1 프로토타입 (상자만). 규격 출처는 assets/rooms/23/LAYOUT.md "실측 규격 (v2)"
//   방은 건물 크기에 맞춘 직사각형 262 x 152m (방 5 처럼 roomHalfLocal, 건물 벽·지붕이 방을 닫는다). 방 x = 천창 긴 축
//   건물  : 260 x 150m, 평지붕 = 천창 처마 34.1m. 실내 1F~4F (층고 8.5m: 0 / 8.5 / 17 / 25.5)
//   천창  : 스타디움 모양 216 x 66m = 가운데 원통 볼트 150m (|x| < 75) + 양 끝 반돔 (반지름 33m).
//           단면은 원호: 처마 34.1m → 꼭대기 52.6m (반지름 38.7m 원, 브이월드 3D 단면과 ±0.4m)
//   아트리움: 천창 아래가 4층 높이로 뚫린 광장. 천창 밖 (|z| 33~57) 은 평지붕 아래 놀이 구역,
//           긴 벽 (|z| > 57) 과 양 끝 벽 (|x| > 116) 은 4층 회랑 (가게 앞 발코니)
//   놀이기구 자리는 공식 안내 지도 (assets/rooms/23/LAYOUT.md "배치 v5") 를 방 좌표로 옮긴 것. 크기는 알려진 값:
//     후렌치 레볼루션 — 아트리움을 감는 궤도 약 600m (실제 630m) + 북쪽 루프 1개, 2~3층 높이
//     풍선 비행 — 볼트 밑 천장 레일 (44m) 에 매달린 풍선 8개
//     회전목마 (카멜롯) — 아트리움 서쪽 1층, 지름 20m
//     가든 스테이지 — 서쪽 반돔 아래 무대 + 성 모양 배경
//     퍼레이드 길 — 아트리움 둘레 1층 바닥 띠 (폭 8m)
//   아이스링크: 아트리움 가운데 지하로 꺼진 타원 링크 (약 66 x 38m, 바닥 -10) + 둘레 발코니 (-5), 빨간 띠·아치 2개·지구본
//   참고 사진: assets/rooms/23/raw/ref (위키미디어 커먼즈, 목록·출처 index.tsv, git 에 안 올림). 무엇을 보고 넣었는지는 LAYOUT.md
//   포털: 벽 가운데는 지붕 위라 닿지 않아, 실내 공중에 띄운 고리 6개 (PORTALS)
#include "blockout.h"

namespace r23 {

// Meshy 모델 (assets/rooms/23, meshy_gen.py → bake_model.py --size). 못 읽으면 nullptr → 상자 그림 그대로
enum { MD_HORSE, MD_BALLOON, MD_COASTER, MD_MONO, MD_LENGINE, MD_LCOACH, MD_LOG, MD_TREX, MD_TRICER, MD_BRACHIO,
       MD_BUMPER, MD_SHIP, MD_JEEP, MD_SBOAT, MD_PHARAOH, MD_TREE, MD_SHRUB, MD_N };
const char* const MD_NAME[MD_N] = { "horse", "balloon", "coaster_car", "mono_car", "lotty_engine", "lotty_coach", "log_boat", "trex",
                                    "triceratops", "brachio", "bumper_car", "pirate_ship", "jeep", "sinbad_boat", "pharaoh_head",
                                    "tree", "shrub" };   // 나무: 방 9 (프루티거 에어로) 모델, 덤불: 방 24 모델
const float H_PI = 1.5707963f;       // Meshy 탈것은 앞이 -x 로 나온다 → +z 로
const float MD_YAW[MD_N] = { 3.1415927f, 0, H_PI, H_PI, H_PI, H_PI, H_PI, 0, 0, 0, H_PI, H_PI, H_PI, H_PI, 0, 0, 0 };   // 모델 앞을 +z 로 돌리는 각
Model* mdl[MD_N] = {};
const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
glm::mat4 mfit(int k) {              // 바닥 가운데를 원점에, 앞을 +z 로
    const Model* m = mdl[k];
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    return glm::rotate(glm::mat4(1.0f), MD_YAW[k], glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z));
}
bool dm(int k, const glm::mat4& F, glm::vec3 tint = glm::vec3(1.0f)) {
    if (!mdl[k]) return false;
    drawModel(mdl[k], F * mfit(k), modelMaterial(tint));
    return true;
}
void swapStatic(int k, size_t b0, size_t b1, glm::vec3 p, float yaw) {    // 상자 [b0, b1) 을 숨기고 (충돌은 남김) 그 자리에 모델
    if (!mdl[k]) return;
    for (size_t i = b0; i < b1; ++i) localBoxes[i].hidden = true;
    addModel(mdl[k], glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * mfit(k), modelMaterial(), false);
}
struct ModelSwap {                   // 블록 안에서 만든 상자를 블록 끝에 모델로 바꾼다
    int k; glm::vec3 p; float yaw; size_t b0 = localBoxes.size();
    ModelSwap(int k, glm::vec3 p, float yaw) : k(k), p(p), yaw(yaw) {}
    ~ModelSwap() { swapStatic(k, b0, localBoxes.size(), p, yaw); }
};
size_t headB0 = 0, headB1 = 0;       // 파라오 얼굴 상자 범위
size_t shipB0 = 0, shipB1 = 0;       // 해적선 상자 범위 (모델이 있으면 draw 에서 흔들고 충돌은 움직이는 상자)
// 나무·덤불 모델: 표시 상자 (줄기 기둥·덤불 상자) 를 build 끝 (구역 옮기기 뒤) 에 숨기고 그 자리 바닥에 높이 h 로 모델을 놓는다
struct Plant { size_t i; float y0, h; int k; };
std::vector<Plant> plants;
void bakePlants() {
    for (const Plant& p : plants) {
        Box& b = localBoxes[p.i];
        const Model* m = mdl[p.k];
        b.hidden = true;
        float s = p.h / std::max(m->bmax.y - m->bmin.y, 0.01f), yaw = (float)(p.i * 2654435761u % 6283u) * 0.001f;
        glm::vec3 base(b.center.x, p.y0, b.center.z);
        addModel(mdl[p.k], glm::translate(glm::mat4(1.0f), base) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                 glm::scale(glm::mat4(1.0f), glm::vec3(s)) * mfit(p.k), modelMaterial(), false);
        if (p.k == MD_TREE) {        // 잎 덩어리 (모델 폭 = 높이): 안쪽 상자 하나로 막는다. 줄기는 위 기둥
            Box c{ base + glm::vec3(0.0f, p.h * 0.66f, 0.0f), glm::vec3(p.h * 0.62f, p.h * 0.56f, p.h * 0.62f), HIDDEN, true };
            c.hidden = true;
            localBoxes.push_back(c);
        }
    }
    plants.clear();
}
// 사진 텍스처 (방 12 킹스로우 텍스처에서): 파란 슬레이트 지붕·돌 판석 바닥·사암 벽·회벽 → room_23.frag 무늬 13~16
const char* const TX_NAME[4] = { "tex_roof", "tex_floor", "tex_stone", "tex_plaster" };
const char* const TX_UNI[4] = { "r23Roof", "r23Floor", "r23Stone", "r23Plaster" };
GLuint tx[4] = {};

// ----- 둥근 도형: 상자를 만들며 표시해 두면 build 끝 (구역 옮기기 뒤) 에 상자를 숨기고 (충돌은 상자 그대로) 같은 크기의 원기둥·구·원뿔로 그린다 -----
//   메쉬는 상자처럼 단위 크기 가운데 원점 (-0.5~0.5). 쐐기 = 원뿔의 1/16 조각 (회전목마 줄무늬 지붕)
enum { SH_CYL, SH_SPH, SH_CONE, SH_WEDGE, SH_TUBE, SH_TUBE2, SH_CAP, SH_N };   // 관: 반지름 1 고리 벽 (안쪽 반지름 0.99 / 0.975 / 0.96), y -0.5~0.5
Mesh shMesh[SH_N];
struct Shape { int k; glm::mat4 m; Material mat; };
std::vector<Shape> shapes;
std::vector<std::pair<size_t, int>> shTag;
struct Seg { size_t i0, i1; float w; Material m; };      // beam 상자 줄 [i0, i1] → 기울인 막대 하나 (구역 옮기기 뒤 첫·끝 상자 자리로)
std::vector<Seg> segs;
void tube(int k, float rx, float rz, float y0, float y1, const Material& m) {     // 방 가운데 타원 고리 (겉모습만)
    shapes.push_back({ k, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, (y0 + y1) * 0.5f, 0.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(rx, y1 - y0, rz)), m });
}
void tagFrom(size_t n, int k) { for (size_t i = n; i < localBoxes.size(); ++i) shTag.push_back({ i, k }); }
void rbox(int k, glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) { size_t n = localBoxes.size(); bo::box(c, s, m, solid); tagFrom(n, k); }
void col(float x, float z, float y0, float y1, float w, const Material& m) { size_t n = localBoxes.size(); bo::column(x, z, y0, y1, w, m); tagFrom(n, SH_CYL); }
void hideFrom(size_t n) { for (size_t i = n; i < localBoxes.size(); ++i) localBoxes[i].hidden = true; }    // 충돌만 남김 (둥근 겉모습은 rbox(..., false) 로)
void bakeShapes() {
    for (const Seg& g : segs) {
        if (localBoxes[g.i0].hidden) continue;
        glm::vec3 p0 = localBoxes[g.i0].center, p1 = localBoxes[g.i1].center, d = (p1 - p0) * (0.5f / (float)(g.i1 - g.i0));
        glm::vec3 a = p0 - d, b = p1 + d, f = b - a;
        float L = glm::length(f);
        f /= L;
        glm::vec3 side = fabsf(f.y) > 0.99f ? glm::vec3(1, 0, 0) : glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
        glm::vec3 up = glm::cross(side, f);
        for (size_t i = g.i0; i <= g.i1; ++i) localBoxes[i].hidden = true;
        shapes.push_back({ -1, glm::mat4(glm::vec4(side * g.w, 0), glm::vec4(up * g.w, 0), glm::vec4(f * (L + g.w * 0.3f), 0), glm::vec4((a + b) * 0.5f, 1)), g.m });
    }
    segs.clear();
    for (auto [i, k] : shTag) {
        Box& b = localBoxes[i];
        if (b.hidden) continue;
        b.hidden = true;
        shapes.push_back({ k, glm::translate(glm::mat4(1.0f), b.center) * glm::scale(glm::mat4(1.0f), b.size), b.mat });
    }
    shTag.clear();
}
void buildShapeMeshes() {
    if (shMesh[SH_CYL].vao) return;
    const int N = 24;
    auto ring = [](float a) { return glm::vec3(cosf(a), 0.0f, sinf(a)); };
    std::vector<float> v;
    for (int i = 0; i < N; ++i) {            // 원기둥: 옆 + 위·아래 뚜껑
        glm::vec3 p0 = ring(2 * PI * i / N), p1 = ring(2 * PI * (i + 1) / N), T(0, 0.5f, 0), B(0, -0.5f, 0);
        glm::vec3 a = p0 * 0.5f + T, b = p0 * 0.5f + B, c = p1 * 0.5f + B, d = p1 * 0.5f + T;
        pushVert(v, a, p0); pushVert(v, c, p1); pushVert(v, b, p0);
        pushVert(v, a, p0); pushVert(v, d, p1); pushVert(v, c, p1);
        pushVert(v, T, { 0, 1, 0 }); pushVert(v, d, { 0, 1, 0 }); pushVert(v, a, { 0, 1, 0 });
        pushVert(v, B, { 0, -1, 0 }); pushVert(v, b, { 0, -1, 0 }); pushVert(v, c, { 0, -1, 0 });
    }
    shMesh[SH_CYL] = uploadMesh(v);
    v.clear();
    const int LA = 9, LO = 18;              // 구 (방 9 sphereVerts 와 같은 감김)
    auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
    for (int i = 0; i < LA; ++i)
        for (int j = 0; j < LO; ++j) {
            float t0 = PI * i / LA, t1 = PI * (i + 1) / LA, q0 = 2 * PI * j / LO, q1 = 2 * PI * (j + 1) / LO;
            glm::vec3 a = P(t0, q0), b = P(t1, q0), c = P(t1, q1), d = P(t0, q1);
            pushVert(v, a * 0.5f, a); pushVert(v, c * 0.5f, c); pushVert(v, b * 0.5f, b);
            pushVert(v, a * 0.5f, a); pushVert(v, d * 0.5f, d); pushVert(v, c * 0.5f, c);
        }
    shMesh[SH_SPH] = uploadMesh(v);
    auto coneVerts = [&](float a0, float a1, int n, bool cap) {
        v.clear();
        glm::vec3 T(0, 0.5f, 0), B(0, -0.5f, 0);
        for (int i = 0; i < n; ++i) {
            float u0 = a0 + (a1 - a0) * i / n, u1 = a0 + (a1 - a0) * (i + 1) / n;
            glm::vec3 b = ring(u0) * 0.5f + B, c = ring(u1) * 0.5f + B;
            glm::vec3 nb = glm::normalize(ring(u0) + glm::vec3(0, 0.5f, 0)), nc = glm::normalize(ring(u1) + glm::vec3(0, 0.5f, 0));
            pushVert(v, T, glm::normalize(nb + nc)); pushVert(v, c, nc); pushVert(v, b, nb);
            if (cap) { pushVert(v, B, { 0, -1, 0 }); pushVert(v, b, { 0, -1, 0 }); pushVert(v, c, { 0, -1, 0 }); }
        }
        return uploadMesh(v);
    };
    shMesh[SH_CONE] = coneVerts(0.0f, 2 * PI, N, true);
    auto tubeVerts = [&](float ri) {          // 고리 벽: 바깥·안 벽 + 위·아래 테 (180 조각: 큰 타원도 매끈하게)
        v.clear();
        const int M = 180;
        for (int i = 0; i < M; ++i) {
            glm::vec3 p0 = ring(2 * PI * i / M), p1 = ring(2 * PI * (i + 1) / M), T(0, 0.5f, 0), B(0, -0.5f, 0);
            glm::vec3 a = p0 + T, b = p0 + B, c = p1 + B, d = p1 + T;
            glm::vec3 ai = p0 * ri + T, bi = p0 * ri + B, ci = p1 * ri + B, di = p1 * ri + T;
            pushVert(v, a, p0); pushVert(v, c, p1); pushVert(v, b, p0); pushVert(v, a, p0); pushVert(v, d, p1); pushVert(v, c, p1);
            pushVert(v, ai, -p0); pushVert(v, bi, -p0); pushVert(v, ci, -p1); pushVert(v, ai, -p0); pushVert(v, ci, -p1); pushVert(v, di, -p1);
            pushVert(v, ai, { 0, 1, 0 }); pushVert(v, di, { 0, 1, 0 }); pushVert(v, d, { 0, 1, 0 }); pushVert(v, ai, { 0, 1, 0 }); pushVert(v, d, { 0, 1, 0 }); pushVert(v, a, { 0, 1, 0 });
            pushVert(v, bi, { 0, -1, 0 }); pushVert(v, b, { 0, -1, 0 }); pushVert(v, c, { 0, -1, 0 }); pushVert(v, bi, { 0, -1, 0 }); pushVert(v, c, { 0, -1, 0 }); pushVert(v, ci, { 0, -1, 0 });
        }
        return uploadMesh(v);
    };
    shMesh[SH_TUBE] = tubeVerts(0.99f);
    shMesh[SH_TUBE2] = tubeVerts(0.975f);
    shMesh[SH_CAP] = tubeVerts(0.96f);
    shMesh[SH_WEDGE] = coneVerts(-PI / 16, PI / 16, 3, true);
}

const float HX = 131.0f, HZ = 76.0f;            // 방 반경 (벽 바깥면)
const float WX = 130.0f, WZ = 75.0f;            // 벽 안쪽면 (건물 260 x 150)
const float ROOF = 34.1f, CROWN = 52.6f;        // 평지붕·천창 처마 / 천창 꼭대기
const float VB = 33.0f, VL = 75.0f;             // 천창 반폭, 원통 볼트 반길이 (끝 반돔 중심 x = ±75)
const float LV[4] = { 0.0f, 8.5f, 17.0f, 25.5f };   // 층 바닥
const float GZ = 57.0f, GX = 116.0f;            // 회랑 안쪽 끝 (긴 벽 쪽 z, 끝 벽 쪽 x)
const float PIT = -10.0f, TER = -5.0f;          // 아이스링크 바닥 (지하), 링크 둘레 발코니. 광장 = 0
const float PA = 40.0f, PB = 23.0f, RINK = 0.82f;   // 구덩이 바깥 타원 (광장 가장자리) 반경, 링크 = 그 0.82 배 (66 x 38m, 실제 65 x 36m)
// 장난감 나라 (북서 다크라이드): 장난감 기차 네모 길, 네온 관람차 가운데, 꼬마 회전목마 가운데 (기차·관람차·말은 draw 에서 돈다)
const float TOY_X0 = -108.0f, TOY_X1 = -78.0f, TOY_Z0 = -50.5f, TOY_Z1 = -43.0f;
const glm::vec3 TOY_WHEEL(-93.0f, 5.0f, -51.6f);
const glm::vec2 TOY_CAR(-89.0f, -46.75f);
// 범퍼카 (지도 17번 키디 범퍼카: 동쪽, 회전목마와 코스터 승강장 사이): 바닥 가운데와 반폭. 차는 draw 에서 돌아다닌다
const glm::vec2 BUMP_C(89.0f, 9.0f), BUMP_H(7.0f, 5.0f);
// 드렁큰 바스켓 (지도 9번, 남서 무대 객석 옆): 도는 판 가운데. 바구니는 draw
const glm::vec2 BASKET_C(-66.0f, 25.0f);
// 유레카 (지도 21번, 북동 어린이 구역): 가운데 기둥, 팔 끝 차는 draw / 해님달님 낙하 탑 (지도 18번, 동쪽 끝)
const glm::vec2 EUREKA_C(63.0f, -50.0f), DROP_C(106.0f, -28.0f);
// 점핑피쉬 (19, 동쪽: 회전목마와 코스터 승강장 사이), 스윙팡팡 (22, 북쪽), 매직붕붕카 (23, 북동 회전목마 뒤): 움직이는 부분은 draw
const glm::vec2 JFISH_C(91.5f, -5.0f), SWING_C(53.0f, -36.5f), BOONG_C(72.0f, -28.0f);
const float CAR_X = 70.0f;                      // 회전목마 가운데 (x, 0, 0)
const float MA = 56.0f, MBZ = 36.0f, MONO_Y = 7.5f; // 모노레일 타원 반경, 레일 윗면

// 타원 (a, b) 의 z 줄에서 반폭 (밖이면 -1)
float halfW(float a, float b, float z) { float t = 1.0f - (z / b) * (z / b); return t > 0.0f ? a * sqrtf(t) : -1.0f; }
glm::vec3 ell(float a, float b, float th, float y) { return { a * cosf(th), y, b * sinf(th) }; }

// +x 동쪽 반돔 아래, -x 서쪽 무대 객석 위, +y 천창 볼트 밑, -y 아이스링크 위, +z / -z 긴 벽 회랑 1층
const glm::vec3 PORTALS[6] = { { 86.0f, 6.0f, 0.0f }, { -85.0f, 6.0f, 0.0f }, { 0.0f, 42.0f, 0.0f },
                               { 0.0f, -5.0f, 0.0f }, { 7.0f, 4.5f, 62.0f }, { 7.0f, 4.5f, -62.0f } };

// 천창 높이: 처마에서 d 만큼 안쪽 (볼트는 |z|, 반돔은 끝 중심에서 거리). 원호 반지름 38.7
float vaultY(float d) {
    const float R = (VB * VB + (CROWN - ROOF) * (CROWN - ROOF)) / (2.0f * (CROWN - ROOF));
    d = std::min(fabsf(d), VB);
    return CROWN - R + sqrtf(R * R - d * d);
}
// 천창 안인지, 안이면 처마까지 기준 거리
bool inVault(float x, float z, float& d) {
    float ax = fabsf(x);
    d = ax <= VL ? fabsf(z) : glm::length(glm::vec2(ax - VL, z));
    return d < VB;
}

// a → b 를 작은 상자로 잇는다 (기울어진 궤도·레일)
void beam(glm::vec3 a, glm::vec3 b, float w, const Material& m, bool solid = true) {
    int n = std::max(1, (int)ceilf(glm::length(b - a) / (w * 0.8f)));
    size_t i0 = localBoxes.size();
    for (int i = 0; i < n; ++i) bo::box(glm::mix(a, b, (i + 0.5f) / n), glm::vec3(w), m, solid);
    if (n > 1 && localBoxes.size() == i0 + n) segs.push_back({ i0, i0 + n - 1, w, m });      // 보이는 건 기울인 막대 하나 (bakeShapes)
}

// 후렌치 레볼루션 궤도 (t 0~2π). 아트리움을 감는 타원 + 언덕 (6~18m)
//   동쪽 승강장 (t = 0 둘레, z ±7) 은 곧고 평평하게: 승강장 판과 나란히 서야 탄다. 그 밖 (|t| > 0.5) 은 원래 길
glm::vec3 coaster(float t) {
    float d = fabsf(atan2f(sinf(t), cosf(t))), w = glm::smoothstep(0.14f, 0.5f, d);
    return { 110.0f - 110.0f * (1.0f - cosf(t)) * w, 12.0f + 6.0f * sinf(3.0f * t) * w, 50.0f * sinf(t) };
}

// ===================================================================
// 세부 (블록만): 유럽 거리 가게 정면, 발코니 난간 기둥·등, 천장 보, 퍼레이드 가로등, 광장 소품,
//   코스터 침목·열차, 매달린 모노레일, 해적선·범퍼카, 들어가는 파라오 신전 (빨간 홀·큰 얼굴)·신밧드 동굴 (물길·궁전 창·등불), 지프·보트 왕복
// ===================================================================
Material M(glm::vec3 c, int tex = TEX_PANEL, float sc = 4.0f) { return bo::mat(c, tex, sc); }
Material PT(Material m, int p) { m.pattern = p; return m; }    // room_23.frag 무늬: 8 나뭇잎 · 9 물 · 10 얼음 · 11 바위

// 가게 하나의 정면: 바닥 y0, 정면 위치 f (법선 n 쪽으로 튀어나옴), 정면 가로 구간 [a, b] (가로축 alongX 면 x, 아니면 z)
void shopFront(float y0, float f, float n, float a, float b, bool alongX, int k, bool gable) {
    static const glm::vec3 AWN[6] = { { 0.85f, 0.20f, 0.22f }, { 0.15f, 0.45f, 0.30f }, { 0.20f, 0.35f, 0.70f },
                                      { 0.90f, 0.55f, 0.15f }, { 0.55f, 0.25f, 0.55f }, { 0.10f, 0.55f, 0.60f } };
    const Material AW = M(AWN[k % 6], -1), AW2 = M({ 0.97f, 0.95f, 0.90f }, -1);
    const Material TRIM = M({ 0.88f, 0.82f, 0.72f }, TEX_CONCRETE), DOOR = M({ 0.30f, 0.20f, 0.14f }, TEX_PANEL);
    const Material WIN = bo::glow({ 1.0f, 0.78f, 0.50f }, 0.35f), DARK = M({ 0.25f, 0.28f, 0.32f }, TEX_GLASS);
    const Material ROOFS[3] = { M({ 0.55f, 0.22f, 0.18f }, TEX_TILE), M({ 0.25f, 0.30f, 0.45f }, TEX_TILE), M({ 0.30f, 0.45f, 0.35f }, TEX_TILE) };
    auto put = [&](float u0, float u1, float y0_, float y1, float d0, float d1, const Material& m, bool solid) {   // d: 정면에서 바깥으로
        glm::vec3 p, q;
        if (alongX) { p = { u0, y0_, f + n * d0 }; q = { u1, y1, f + n * d1 }; }
        else        { p = { f + n * d0, y0_, u0 }; q = { f + n * d1, y1, u1 }; }
        bo::span(glm::min(p, q), glm::max(p, q), m, solid);
    };
    float w = b - a, mid = (a + b) * 0.5f;
    put(a, a + 0.6f, y0, y0 + 6.5f, 0.0f, 0.4f, TRIM, true);             // 양쪽 기둥
    put(b - 0.6f, b, y0, y0 + 6.5f, 0.0f, 0.4f, TRIM, true);
    put(mid - 1.2f, mid + 1.2f, y0, y0 + 3.2f, -0.1f, 0.05f, DOOR, false); // 문
    put(a + 1.2f, mid - 2.0f, y0 + 0.9f, y0 + 3.4f, -0.1f, 0.05f, WIN, false);   // 진열창
    put(mid + 2.0f, b - 1.2f, y0 + 0.9f, y0 + 3.4f, -0.1f, 0.05f, WIN, false);
    for (float u = a + 1.5f; u < b - 1.0f; u += 3.0f)                     // 위층 창 (덧창 어둡게)
        put(u, u + 1.4f, y0 + 4.3f, y0 + 5.8f, -0.1f, 0.05f, DARK, false);
    for (int i = 0; i < (int)(w / 1.0f); ++i)                             // 줄무늬 차양 (1m 마다 색 번갈아)
        put(a + i * 1.0f, a + i * 1.0f + 1.0f, y0 + 3.6f, y0 + 3.9f, 0.0f, 1.8f, (i & 1) ? AW2 : AW, false);
    put(a, b, y0 + 6.3f, y0 + 6.8f, 0.0f, 0.5f, TRIM, false);            // 처마 돌림띠
    if (gable)                                                            // 박공 지붕 (계단 모양 3단)
        for (int j = 0; j < 3; ++j) put(a + 1.0f + j * 2.2f, b - 1.0f - j * 2.2f, y0 + 6.8f + j * 0.45f, y0 + 7.25f + j * 0.45f, -2.0f, 0.3f, ROOFS[k % 3], false);
}

void tree(float x, float z, float h) {
    const Material TRUNK = M({ 0.45f, 0.32f, 0.22f }, TEX_CONCRETE), LEAF = PT(M({ 0.30f, 0.58f, 0.30f }, TEX_CONCRETE, 2.0f), 8);
    const Material POT = M({ 0.80f, 0.55f, 0.40f }, TEX_TILE);
    rbox(SH_CYL, { x, 0.5f, z }, { 2.6f, 1.0f, 2.6f }, POT);
    if (mdl[MD_TREE]) {                      // 모델 나무: 줄기 기둥은 충돌만
        plants.push_back({ localBoxes.size(), 0.9f, h, MD_TREE });
        bo::column(x, z, 1.0f, h * 0.5f, 0.5f, TRUNK);
        return;
    }
    col(x, z, 1.0f, h * 0.6f, 0.5f, TRUNK);
    rbox(SH_SPH, { x, h * 0.68f, z }, { 3.8f, 2.8f, 3.8f }, LEAF, false);
    rbox(SH_SPH, { x, h * 0.86f, z }, { 2.8f, 2.4f, 2.8f }, LEAF, false);
    rbox(SH_SPH, { x + 0.9f, h * 0.74f, z - 0.6f }, { 2.0f, 1.8f, 2.0f }, LEAF, false);
}

void lampPost(float x, float z, float h) {
    const Material POLE = bo::metal({ 0.15f, 0.22f, 0.18f });
    col(x, z, 0.0f, h, 0.25f, POLE);
    bo::box({ x, h - 0.5f, z }, { 1.6f, 0.15f, 0.15f }, POLE, false);
    for (float s : { -0.75f, 0.75f }) rbox(SH_SPH, { x + s, h - 0.9f, z }, { 0.6f, 0.6f, 0.6f }, bo::glow({ 1.0f, 0.85f, 0.55f }, 2.5f), false);
}

void bench(float x, float z, bool alongX) {
    const Material WOOD = M({ 0.60f, 0.40f, 0.25f }, TEX_PANEL), IRON = bo::metal({ 0.15f, 0.15f, 0.15f });
    glm::vec3 L = alongX ? glm::vec3(2.4f, 0, 0.7f) : glm::vec3(0.7f, 0, 2.4f);
    bo::box({ x, 0.45f, z }, L + glm::vec3(0, 0.12f, 0), WOOD);
    bo::box({ x, 0.2f, z }, L * 0.9f + glm::vec3(0, 0.4f, 0), IRON, false);
}

void cart(float x, float z, int k) {     // 팝콘·풍선 수레 + 파라솔
    const Material BODY = M(k & 1 ? glm::vec3(0.9f, 0.3f, 0.3f) : glm::vec3(0.3f, 0.5f, 0.9f), TEX_PANEL);
    const Material UMB = M({ 0.98f, 0.95f, 0.85f }, -1), STRIPE = M(k & 1 ? glm::vec3(0.95f, 0.75f, 0.2f) : glm::vec3(0.95f, 0.4f, 0.6f), -1);
    bo::box({ x, 0.7f, z }, { 2.2f, 1.4f, 1.2f }, BODY);
    bo::box({ x, 1.7f, z }, { 1.2f, 0.6f, 0.9f }, bo::glow({ 1.0f, 0.95f, 0.7f }, 1.2f), false);
    col(x, z, 1.4f, 3.4f, 0.12f, UMB);
    rbox(SH_CONE, { x, 3.75f, z }, { 3.4f, 0.8f, 3.4f }, UMB, false);
    rbox(SH_SPH, { x, 4.2f, z }, { 0.3f, 0.3f, 0.3f }, STRIPE, false);
}

void churros(float x, float z, float yaw, int kind = 0) {     // kind 0 츄러스, 1 팝콘, 2 핫도그. 츄러스 가게 (노점 부스): 몸통·계산대·줄무늬 차양·불 켜진 간판 + 지붕 위 큰 츄러스. yaw = 앞 (0 = -z)
    const glm::vec3 f(sinf(yaw), 0.0f, -cosf(yaw)), r(cosf(yaw), 0.0f, sinf(yaw));
    auto sz = [&](float w, float h, float d) { return glm::abs(r) * w + glm::vec3(0, h, 0) + glm::abs(f) * d; };
    const Material BODY = M({ 0.55f, 0.30f, 0.16f }, TEX_PANEL), CREAM = M({ 0.98f, 0.90f, 0.72f }, TEX_PANEL), CHURRO = M({ 0.80f, 0.52f, 0.22f }, TEX_CONCRETE, 2.0f);
    const glm::vec3 SC[3] = { { 0.92f, 0.22f, 0.25f }, { 0.20f, 0.45f, 0.90f }, { 0.25f, 0.65f, 0.30f } };
    const Material S1 = M(SC[kind], -1), S2 = M({ 0.99f, 0.96f, 0.90f }, -1);
    glm::vec3 c(x, 0.0f, z);
    bo::box(c + glm::vec3(0, 1.3f, 0), sz(3.0f, 2.6f, 2.2f), BODY);
    bo::box(c + f * 1.25f + glm::vec3(0, 0.55f, 0), sz(3.0f, 1.1f, 0.3f), CREAM);                    // 계산대
    bo::box(c + f * 1.12f + glm::vec3(0, 1.75f, 0), sz(2.4f, 0.9f, 0.05f), bo::glow({ 1.0f, 0.85f, 0.55f }, 1.0f), false);   // 창 안 불빛
    for (int i = 0; i < 6; ++i)                                                                    // 줄무늬 차양 (앞으로 비스듬히)
        bo::box(c + f * 1.6f + r * (-1.25f + i * 0.5f) + glm::vec3(0, 2.55f, 0), sz(0.5f, 0.12f, 1.0f), i & 1 ? S2 : S1, false);
    bo::box(c + glm::vec3(0, 2.75f, 0), sz(3.3f, 0.3f, 2.5f), CREAM, false);                       // 지붕
    bo::box(c + f * 1.0f + glm::vec3(0, 3.3f, 0), sz(2.6f, 0.8f, 0.15f), bo::glow({ 1.0f, 0.75f, 0.25f }, 1.4f), false);    // CHURROS 간판
    for (int k = 0; k < 4; ++k) bo::box(c + f * 1.08f + r * (-0.9f + k * 0.6f) + glm::vec3(0, 3.3f, 0), sz(0.35f, 0.45f, 0.05f), S1, false);
    if (kind == 1) {                                                                               // 지붕 위 큰 팝콘 통 (빨강·흰 줄 + 노란 팝콘)
        for (int k = 0; k < 6; ++k) bo::box(c - f * 0.3f + r * (-0.55f + k * 0.22f) + glm::vec3(0, 3.9f, 0), sz(0.22f, 1.6f, 1.2f), k & 1 ? S2 : M({ 0.92f, 0.22f, 0.25f }, -1), false);
        bo::box(c - f * 0.3f + glm::vec3(0, 4.9f, 0), sz(1.5f, 0.5f, 1.4f), M({ 1.0f, 0.92f, 0.60f }, TEX_CONCRETE, 2.0f), false);
        return;
    }
    if (kind == 2) {                                                                               // 지붕 위 큰 핫도그 (빵 + 소시지 + 겨자)
        bo::box(c - f * 0.3f + glm::vec3(0, 3.35f, 0), sz(2.6f, 0.5f, 0.9f), CHURRO, false);
        bo::box(c - f * 0.3f + glm::vec3(0, 3.7f, 0), sz(3.0f, 0.45f, 0.5f), M({ 0.75f, 0.22f, 0.15f }, -1), false);
        bo::box(c - f * 0.3f + glm::vec3(0, 3.95f, 0), sz(2.4f, 0.08f, 0.15f), M({ 1.0f, 0.85f, 0.1f }, -1), false);
        return;
    }
    for (int k = 0; k < 7; ++k) {                                                                  // 지붕 위 큰 츄러스 (비스듬히 선 별 모양 막대)
        glm::vec3 q = c - f * 0.4f + r * (0.15f * k) + glm::vec3(0, 3.2f + 0.45f * k, 0);
        bo::box(q, sz(0.55f, 0.5f, 0.55f), CHURRO, false);
        bo::box(q, sz(0.75f, 0.12f, 0.2f), CHURRO, false);
        bo::box(q, sz(0.2f, 0.12f, 0.75f), CHURRO, false);
    }
}

void queueRails(float x0, float z0, int rows, float len) {     // 대기줄 지그재그 난간
    const Material R = bo::metal({ 0.75f, 0.70f, 0.55f });
    for (int r = 0; r <= rows; ++r) {
        float z = z0 + r * 1.6f;
        float a = (r & 1) ? x0 + 1.8f : x0, b = (r & 1) ? x0 + len : x0 + len - 1.8f;
        bo::span({ a, 0.9f, z - 0.05f }, { b, 1.0f, z + 0.05f }, R, false);
        for (float x = a; x <= b + 0.01f; x += 2.0f) bo::box({ x, 0.5f, z }, { 0.12f, 1.0f, 0.12f }, R);
    }
}

// 반투명 유리 상자 (불투명한 것을 다 그린 뒤 그린다)
void glassBox(glm::vec3 c, glm::vec3 sz, const Material& m) {
    Box b{ c, sz, m, true };
    b.glassy = true;
    localBoxes.push_back(b);
}

// 구덩이 링크: 둘레 판·빨간 띠·유리 난간·지하 가게 창·빨간 아치 2개·지구본·링크 위 소품
void pitDetails() {
    const Material RED = M({ 0.80f, 0.12f, 0.16f }, TEX_PANEL), WHITE = M({ 0.97f, 0.96f, 0.94f }, TEX_PANEL);
    const Material BOARD = M({ 0.10f, 0.52f, 0.48f }, TEX_PANEL), BRASS = bo::metal({ 0.90f, 0.75f, 0.40f });
    const Material GLASSR = bo::mat({ 0.75f, 0.88f, 0.92f }, TEX_GLASS, 3.0f, 0.8f, 96.0f);
    const Material SHOPW = bo::glow({ 1.0f, 0.86f, 0.62f }, 0.6f), SHOPD = M({ 0.25f, 0.27f, 0.30f }, TEX_GLASS);
    const Material CAPM = M({ 0.92f, 0.88f, 0.80f }, TEX_CONCRETE, 2.0f), PITW = M({ 0.93f, 0.89f, 0.82f }, TEX_CONCRETE, 3.0f);
    const int N = 160;
    auto ring = [&](float e, float y0, float y1, const Material& m, bool solid, int every = 1, int on = 1, bool glassy = false) {
        // 겉모습은 매끈한 타원 고리 (유리 난간만 반투명이라 상자 그대로). 불 켜진 가게 창 줄은 고리 무늬 12 가 그린다
        if (every == 4 && on == 2) return;
        if (glassy) {      // 유리 난간 → 금속 난간 (기둥 + 가운데 가로대): 반투명은 상자만 그려져 타원이 계단처럼 보이므로
            const Material RAILP = bo::metal({ 0.88f, 0.76f, 0.45f });
            for (int i = 0; i < N; ++i) {
                glm::vec3 a = ell(PA * e, PB * e, 2.0f * PI * i / N, (y0 + y1) * 0.5f);
                shapes.push_back({ SH_CYL, glm::translate(glm::mat4(1.0f), a) * glm::scale(glm::mat4(1.0f), glm::vec3(0.08f, y1 - y0, 0.08f)), RAILP });
            }
            tube(SH_TUBE, PA * e + 0.05f, PB * e + 0.05f, y0 + 0.42f, y0 + 0.5f, RAILP);
            return;
        }
        size_t b0 = localBoxes.size();
        // 구덩이 벽 (아래 tube SH_TUBE2, 안쪽 면 0.975) 에 붙는 띠·창은 그 안쪽 면 바로 앞에
        const float g = e > 0.9f ? 1.0f : RINK, er = e <= g * 1.015f ? g * 0.974f : e;
        if (!glassy) tube(SH_TUBE, PA * er + 0.15f, PB * er + 0.15f, y0, y1, every == 4 ? PT(m, 12) : m);
        if (!glassy && !solid) return;
        for (int i = 0; i < N; ++i) {
            if ((i % every) >= on) continue;
            glm::vec3 a = ell(PA * e, PB * e, 2.0f * PI * i / N, y0), b = ell(PA * e, PB * e, 2.0f * PI * (i + 1) / N, y0);
            glm::vec3 lo = glm::min(a, b) - glm::vec3(0.15f, 0, 0.15f), hi = glm::max(a, b) + glm::vec3(0.15f, 0, 0.15f);
            hi.y = y1;
            addBox((lo + hi) * 0.5f, hi - lo, m, solid);      // 가운데가 바닥 포털 자리에 걸려도 빠지지 않게 addBox 로
            localBoxes.back().glassy = glassy;
        }
        if (!glassy) for (size_t i = b0; i < localBoxes.size(); ++i) localBoxes[i].hidden = true;
    };
    // 링크 둘레 판 (청록, 1.1m) + 위 손잡이
    tube(SH_TUBE2, PA, PB, TER, 0.0f, PITW);                                   // 매끈한 구덩이 벽 (계단 진 바닥 줄 끝을 덮는다)
    tube(SH_TUBE2, PA * RINK, PB * RINK, PIT, TER, PITW);
    tube(SH_CAP, PA * 1.045f, PB * 1.045f, -0.02f, 0.03f, CAPM);                 // 광장·발코니 구멍 가장자리 돌 테 (계단 진 바닥 끝을 덮는다)
    tube(SH_CAP, PA * RINK * 1.045f, PB * RINK * 1.045f, TER - 0.02f, TER + 0.03f, CAPM);
    ring(RINK * 0.985f, PIT, PIT + 1.1f, BOARD, true);
    ring(RINK * 0.985f, PIT + 1.1f, PIT + 1.25f, WHITE, false);
    // 지하 2층 (링크 높이) 가게 창, 발코니 앞 빨간 띠·흰 줄 + 유리 난간
    ring(RINK * 1.01f, PIT + 2.2f, PIT + 4.4f, SHOPW, false, 4, 2);
    ring(RINK * 1.01f, PIT + 2.2f, PIT + 4.4f, SHOPD, false, 4, 4);
    ring(RINK * 1.0f, TER - 1.4f, TER - 0.2f, RED, false);
    ring(RINK * 1.0f, TER - 0.2f, TER, WHITE, false);
    ring(RINK * 1.03f, TER, TER + 1.0f, GLASSR, false, 1, 1, true);     // 유리 난간은 보이기만 (넘어서 링크로 뛰어내릴 수 있게)
    ring(RINK * 1.03f, TER + 1.0f, TER + 1.15f, BRASS, false);
    // 지하 1층 (발코니) 가게 창, 광장 앞 빨간 띠 + 유리 난간 (광장 가장자리)
    ring(1.01f, TER + 1.0f, TER + 3.6f, SHOPW, false, 4, 2);
    ring(1.01f, TER + 1.0f, TER + 3.6f, SHOPD, false, 4, 4);
    ring(1.0f, -1.6f, -0.2f, RED, false);
    ring(1.0f, -0.2f, 0.0f, WHITE, false);
    ring(1.03f, 0.0f, 1.0f, GLASSR, false, 1, 1, true);
    ring(1.03f, 1.0f, 1.15f, BRASS, false);
    // 링크 위를 건너는 빨간 강철 아치 둘 (발코니에서 발코니로, 꼭대기 9m)
    for (float x : { -16.0f, 16.0f }) {
        float zf = halfW(PA, PB, x);
        glm::vec3 prev(x, TER, zf);
        for (int k = 1; k <= 40; ++k) {
            float ph = PI * k / 40;
            glm::vec3 q(x, TER + 14.0f * sinf(ph), zf * cosf(ph));
            beam(prev, q, 1.3f, RED);
            prev = q;
        }
    }
    // 지구본: 링크 동쪽 끝 위에 뜬 원통 받침 (윗면 = 광장) + 다리 + 흰 지구본 (금색 띠)
    {
        const float gx = 31.0f;
        const Material BAND = bo::glow({ 0.95f, 0.75f, 0.45f }, 0.6f);
        size_t g0 = localBoxes.size();
        bo::box({ gx, -1.3f, 0 }, { 12.0f, 2.6f, 8.0f }, WHITE);
        bo::box({ gx, -1.3f, 0 }, { 8.0f, 2.6f, 12.0f }, WHITE);
        hideFrom(g0);
        rbox(SH_CYL, { gx, -1.3f, 0 }, { 12.0f, 2.6f, 12.0f }, WHITE, false);
        rbox(SH_CYL, { gx, -1.6f, 0 }, { 12.2f, 1.2f, 12.2f }, BAND, false);
        bo::span({ gx + 5.0f, -0.6f, -2.0f }, { PA + 1.0f, 0.0f, 2.0f }, WHITE);
        rbox(SH_CYL, { gx, 0.8f, 0 }, { 3.0f, 1.6f, 3.0f }, WHITE);
        const float R = 4.5f, cy = 6.2f;
        size_t s0 = localBoxes.size();
        for (float y = -R + 0.5f; y < R; y += 1.0f) {      // 충돌 (보이지 않음)
            float r = sqrtf(R * R - y * y);
            bo::box({ gx, cy + y, 0 }, { 2.0f * r * 0.86f, 1.0f, 2.0f * r * 0.86f }, WHITE);
        }
        hideFrom(s0);
        rbox(SH_SPH, { gx, cy, 0 }, glm::vec3(2.0f * R), WHITE, false);
        rbox(SH_CYL, { gx, cy, 0 }, { 2.0f * R + 0.15f, 0.5f, 2.0f * R + 0.15f }, BRASS, false);       // 적도 띠
        rbox(SH_CYL, { gx, cy, 0 }, { 0.5f, 2.0f * R + 0.6f, 0.5f }, BRASS, false);                    // 축
        static const glm::vec3 FC[4] = { { 0.9f, 0.2f, 0.25f }, { 0.98f, 0.8f, 0.2f }, { 0.25f, 0.5f, 0.9f }, { 0.3f, 0.75f, 0.4f } };
        for (int k = 0; k < 8; ++k) {     // 받침 둘레 깃발
            float a = 2.0f * PI * k / 8;
            glm::vec3 p(gx + cosf(a) * 5.4f, 0.0f, sinf(a) * 5.4f);
            rbox(SH_CYL, { p.x, 1.6f, p.z }, { 0.08f, 3.2f, 0.08f }, BRASS, false);
            bo::box({ p.x, 2.8f, p.z + 0.5f }, { 0.05f, 0.7f, 1.0f }, M(FC[k % 4], -1), false);
        }
        bo::light({ gx, 12.0f, 0.0f }, { 1.0f, 0.9f, 0.75f }, 25.0f);
    }
    // 링크 위: 눈 덩이 넷 + 정빙기 (엄폐, 링크 절반 이상은 비움)
    const Material SNOW = M({ 0.95f, 0.97f, 1.0f }, TEX_CONCRETE, 2.0f);
    for (glm::vec2 p : { glm::vec2(-12, -8), glm::vec2(12, 8), glm::vec2(-12, 9), glm::vec2(12, -9) })
        rbox(SH_SPH, { p.x, PIT + 1.1f, p.y }, { 3.0f, 2.2f, 3.0f }, SNOW);
    bo::box({ -22.0f, PIT + 0.9f, 4.0f }, { 2.2f, 1.8f, 4.0f }, M({ 0.20f, 0.35f, 0.75f }, TEX_PANEL));
    bo::light({ 0.0f, -3.0f, 0.0f }, { 0.85f, 0.92f, 1.0f }, 45.0f);
}

// 광장: 링크 둘레 등대탑·깃발 가로등·나무 고리, 흰 원기둥, 카페, 가든 스테이지 객석, 트레비 분수, 유럽 마을 넷, 큰 현수막
void tudor(float x0, float x1, float zf, float n, float depth, float h, glm::vec3 wall, glm::vec3 roof) {
    const Material W = M(wall, TEX_CONCRETE, 3.0f), T = M({ 0.30f, 0.20f, 0.14f }, TEX_PANEL), R = M(roof, TEX_TILE, 2.0f);
    const Material WIN = bo::glow({ 1.0f, 0.86f, 0.60f }, 1.0f), DOOR = M({ 0.35f, 0.22f, 0.15f }, TEX_PANEL);
    float zb = zf - n * depth, za = std::min(zf, zb), zz = std::max(zf, zb);
    auto front = [&](float u0, float u1, float y0, float y1, float out, const Material& m) {   // 앞면에 붙는 판 (out: 튀어나옴)
        float a = zf, b = zf + n * out;
        bo::span({ u0, y0, std::min(a, b) }, { u1, y1, std::max(a, b) }, m, false);
    };
    bo::span({ x0, 0.0f, za }, { x1, h, zz }, W);
    for (float x = x0; x <= x1 + 0.01f; x += 2.5f) front(x - 0.18f, x + 0.18f, 0.0f, h, 0.12f, T);
    for (float y : { h / 3.0f, h * 2.0f / 3.0f, h - 0.3f }) front(x0, x1, y - 0.18f, y + 0.18f, 0.12f, T);
    for (int f = 0; f < 3; ++f)
        for (float x = x0 + 0.6f; x < x1 - 1.6f; x += 2.5f) front(x, x + 1.3f, f * h / 3.0f + 1.2f, f * h / 3.0f + 2.9f, 0.06f, f == 0 ? DOOR : WIN);
    for (int j = 0; j < 6; ++j) {     // 가파른 박공 (z 로 좁아지는 6단)
        float in = depth * 0.5f * j / 6.0f;
        bo::span({ x0 - 0.6f, h + j * 1.2f, za + in - 0.6f }, { x1 + 0.6f, h + (j + 1) * 1.2f, zz - in + 0.6f }, R, false);
    }
    bo::span({ x1 - 2.5f, h, za + depth * 0.4f }, { x1 - 1.3f, h + 8.5f, za + depth * 0.6f }, M({ 0.55f, 0.30f, 0.25f }, TEX_TILE), false);   // 굴뚝
}
void cone(float x, float z, float y0, float r, float h, const Material& m) {     // 원뿔 지붕 + 꼭대기 금 막대
    rbox(SH_CONE, { x, y0 + h * 0.5f, z }, { 2.0f * r, h, 2.0f * r }, m, false);
    rbox(SH_CYL, { x, y0 + h + 0.6f, z }, { 0.12f, 1.2f, 0.12f }, bo::metal({ 0.9f, 0.75f, 0.4f }), false);
}
void plazaDetails() {
    const Material WHITE = M({ 0.93f, 0.89f, 0.82f }, TEX_PANEL), TEAL = M({ 0.25f, 0.62f, 0.62f }, TEX_TILE, 2.0f);
    const Material CREAM = M({ 0.94f, 0.88f, 0.76f }, TEX_CONCRETE, 3.0f), BLUER = PT(M({ 0.10f, 0.26f, 0.80f }, TEX_TILE, 2.0f), 13);
    const Material LAMPG = bo::glow({ 1.0f, 0.90f, 0.65f }, 1.8f), BRASS = bo::metal({ 0.90f, 0.75f, 0.40f });
    static const glm::vec3 FC[5] = { { 0.9f, 0.2f, 0.35f }, { 0.98f, 0.75f, 0.2f }, { 0.25f, 0.55f, 0.9f }, { 0.3f, 0.75f, 0.4f }, { 0.7f, 0.35f, 0.85f } };
    // 링크 둘레 등대탑 (30도 마다, 지구본 다리 자리 빼고) + 그 사이 깃발 가로등
    for (int k = 0; k < 12; ++k) {
        float th = 2.0f * PI * k / 12;
        if (k != 0) {
            glm::vec3 p = ell(PA * 1.08f, PB * 1.08f, th, 0.0f);
            col(p.x, p.z, 0.0f, 3.8f, 1.6f, WHITE);
            rbox(SH_CYL, { p.x, 4.0f, p.z }, { 1.9f, 0.4f, 1.9f }, TEAL);
            rbox(SH_CYL, { p.x, 4.7f, p.z }, { 1.1f, 1.0f, 1.1f }, LAMPG, false);
            cone(p.x, p.z, 5.2f, 1.1f, 1.6f, TEAL);
        }
        glm::vec3 q = ell(PA * 1.08f, PB * 1.08f, th + PI / 12.0f, 0.0f);
        lampPost(q.x, q.z, 5.0f);
        bo::box({ q.x, 3.4f, q.z }, { 0.9f, 2.2f, 0.06f }, M(FC[k % 5], -1), false);
    }
    // 화분 나무 고리 (7.5도 마다, 지구본 다리·무대 쪽 시야는 비움)
    for (int k = 0; k < 20; ++k) {
        float th = 2.0f * PI * (k + 0.5f) / 20;
        float d = fabsf(remainderf(th, 2.0f * PI));
        if (d < 0.2f || fabsf(d - PI) < 0.25f) continue;
        glm::vec3 p = ell(PA * 1.22f, PB * 1.22f, th, 0.0f);
        tree(p.x, p.z, 8.5f);
    }
    // 천창을 받치는 흰 원기둥: 볼트 가장자리 (z ±33) 15m 마다 + 반돔 둘레 (코스터·승강장·무대 자리 빼고)
    auto pillar = [&](float x, float z) {
        float zc = 50.0f * sqrtf(std::max(0.0f, 1.0f - x * x / 12100.0f));
        if (fabsf(zc - fabsf(z)) < 3.5f) return;
        if (x > 96.0f && fabsf(z) < 16.0f) return;
        if (x < -90.0f && fabsf(z) < 20.0f) return;
        for (int k = 0; k < 120; ++k)       // 모노레일 열차 길에 걸리면 뺀다
            if (glm::length(glm::vec2(x, z) - glm::vec2(MA * cosf(2.0f * PI * k / 120), MBZ * sinf(2.0f * PI * k / 120))) < 3.0f) return;
        rbox(SH_CYL, { x, ROOF * 0.5f, z }, { 2.1f, ROOF, 2.1f }, WHITE);
        rbox(SH_CYL, { x, 0.5f, z }, { 2.9f, 1.0f, 2.9f }, CREAM);
        rbox(SH_CYL, { x, 1.15f, z }, { 2.4f, 0.3f, 2.4f }, CREAM, false);
    };
    for (float x = -75.0f; x <= 75.1f; x += 15.0f) { pillar(x, VB); pillar(x, -VB); }
    for (float s : { -1.0f, 1.0f })
        for (int k = 1; k < 12; ++k) {
            float a = -PI * 0.5f + PI * k / 12.0f;
            pillar(s * (VL + cosf(a) * VB), sinf(a) * VB);
        }
    // 회전목마 남쪽 카페 (흰 파라솔 탁자 8)
    for (int i = 0; i < 8; ++i) {
        float x = 60.0f + (i % 4) * 7.0f, z = 16.0f + (i / 4) * 7.0f;
        const Material TAB = M({ 0.95f, 0.95f, 0.92f }, -1), CH = M({ 0.85f, 0.35f, 0.30f }, -1);
        rbox(SH_CYL, { x, 0.75f, z }, { 1.4f, 0.1f, 1.4f }, TAB);
        bo::box({ x, 0.37f, z }, { 0.15f, 0.75f, 0.15f }, BRASS, false);
        for (glm::vec2 c : { glm::vec2(1.1f, 0), glm::vec2(-1.1f, 0), glm::vec2(0, 1.1f), glm::vec2(0, -1.1f) })
            rbox(SH_CYL, { x + c.x, 0.25f, z + c.y }, { 0.55f, 0.5f, 0.55f }, CH, false);
        bo::box({ x, 1.6f, z }, { 0.08f, 1.8f, 0.08f }, BRASS, false);
        rbox(SH_CONE, { x, 2.8f, z }, { 3.0f, 0.6f, 3.0f }, TAB, false);
    }
    // 가든 스테이지 객석 (무대를 보는 벤치 줄)
    for (float x = -90.0f; x <= -62.0f; x += 3.5f)
        for (float z = -13.0f; z <= 13.1f; z += 3.25f) bench(x, z, false);
    // 트레비 분수 (동쪽 끝 남쪽, 회랑 앞): 물웅덩이 + 뒷벽·기둥 4·가운데 벽감·조각상·바위
    {
        const Material WATER = bo::glow({ 0.45f, 0.75f, 0.95f }, 0.5f), STONE = M({ 0.90f, 0.86f, 0.76f }, TEX_CONCRETE, 2.0f);
        bo::span({ 104.0f, 0.0f, 18.0f }, { 112.0f, 0.8f, 32.0f }, STONE);
        bo::span({ 104.5f, 0.8f, 18.5f }, { 111.5f, 0.85f, 31.5f }, WATER, false);
        bo::span({ 112.0f, 0.0f, 17.0f }, { 115.5f, 14.0f, 33.0f }, CREAM);
        bo::span({ 111.4f, 14.0f, 16.5f }, { 116.0f, 15.0f, 33.5f }, CREAM);
        bo::span({ 112.5f, 15.0f, 20.0f }, { 115.5f, 18.0f, 30.0f }, CREAM);
        for (float z : { 19.5f, 23.0f, 27.0f, 30.5f }) col(111.6f, z, 0.8f, 14.0f, 0.9f, CREAM);
        bo::span({ 111.6f, 2.0f, 23.6f }, { 112.05f, 11.0f, 26.4f }, M({ 0.45f, 0.42f, 0.38f }, TEX_CONCRETE), false);
        for (int j = 0; j < 4; ++j) bo::span({ 106.0f + j * 0.8f, 0.8f, 20.0f + j * 0.6f }, { 111.5f, 1.6f + j * 0.7f, 30.0f - j * 0.6f }, STONE);
        bo::box({ 110.3f, 5.6f, 25.0f }, { 1.4f, 2.6f, 1.1f }, WHITE);
        bo::box({ 110.3f, 7.3f, 25.0f }, { 0.7f, 0.8f, 0.7f }, WHITE);
        for (float z : { 21.5f, 28.5f }) bo::box({ 108.8f, 2.9f, z }, { 2.4f, 1.6f, 1.0f }, WHITE);
        bo::span({ 109.5f, 1.6f, 24.0f }, { 110.5f, 3.0f, 26.0f }, WATER, false);
        bo::light({ 106.0f, 6.0f, 25.0f }, { 1.0f, 0.9f, 0.7f }, 25.0f);
    }
    // 유럽 마을 넷 (공원 구역, 코스터 궤도 밖 |x| 55~71, |z| 46~53.5)
    tudor(55.0f, 66.0f, 46.0f, -1.0f, 7.5f, 13.0f, { 0.97f, 0.95f, 0.90f }, { 0.70f, 0.25f, 0.18f });     // 남동: 풍차 집
    bo::span({ 66.0f, 0.0f, 47.0f }, { 71.0f, 20.0f, 52.0f }, WHITE);
    cone(68.5f, 49.5f, 20.0f, 3.0f, 5.0f, M({ 0.70f, 0.25f, 0.18f }, TEX_TILE, 2.0f));
    bo::box({ 68.5f, 18.0f, 46.7f }, { 1.2f, 1.2f, 0.8f }, M({ 0.35f, 0.22f, 0.15f }, TEX_PANEL), false);
    // (북동 샬레는 뺐다: 지도에서 그 자리는 유레카)
    // (남서 파란 탑 성은 뺐다: 지도에서 그 자리는 후룸라이드 물길)
    {   // 북서: 초록 돔 궁전
        const Material GREEN = M({ 0.35f, 0.70f, 0.55f }, TEX_TILE, 2.0f);
        bo::span({ -71.0f, 0.0f, -53.5f }, { -55.0f, 17.0f, -46.0f }, CREAM);
        bo::span({ -71.5f, 17.0f, -54.0f }, { -54.5f, 18.0f, -45.5f }, CREAM);
        for (int f = 0; f < 3; ++f)
            for (float x = -70.0f; x < -56.0f; x += 2.6f)
                bo::span({ x, 2.0f + f * 5.0f, -46.1f }, { x + 1.3f, 4.6f + f * 5.0f, -45.95f }, f == 0 ? M({ 0.35f, 0.22f, 0.15f }, TEX_PANEL) : bo::glow({ 1.0f, 0.88f, 0.62f }, 0.9f), false);
        for (float x = -70.0f; x <= -55.9f; x += 3.5f) col(x, -45.7f, 0.0f, 17.0f, 0.7f, WHITE);
        const float R = 5.0f;
        rbox(SH_SPH, { -63.0f, 18.0f, -50.0f }, { 2.0f * R, 2.0f * R, 2.0f * R }, GREEN, false);     // 아래 반은 지붕 속
        rbox(SH_CYL, { -63.0f, 23.4f, -50.0f }, { 1.2f, 1.2f, 1.2f }, CREAM, false);
        rbox(SH_CONE, { -63.0f, 24.6f, -50.0f }, { 1.2f, 1.2f, 1.2f }, M({ 0.92f, 0.75f, 0.35f }, -1), false);
    }
    // 천창에 매단 큰 깃발 현수막 둘 (흰 바탕 초록 줄, 아래로 좁아지는 역삼각형)
    for (float x : { -35.0f, 35.0f }) {
        bo::box({ x, (vaultY(0.0f) + 36.0f) * 0.5f, 0.0f }, { 0.06f, vaultY(0.0f) - 36.0f, 0.06f }, BRASS, false);
        bo::box({ x, 36.5f, 0.0f }, { 0.6f, 1.2f, 6.6f }, M({ 0.85f, 0.15f, 0.25f }, -1), false);
        for (int j = 0; j < 14; ++j) {
            float w = 6.0f * (1.0f - j / 14.0f) + 0.3f;
            bo::box({ x, 35.5f - j, 0.0f }, { 0.12f, 1.0f, w }, j % 2 ? M({ 0.25f, 0.6f, 0.35f }, -1) : M({ 0.98f, 0.97f, 0.93f }, -1), false);
        }
    }
}

const float LOT_A = 58.0f, LOT_B = 40.0f, LOT_W = 0.06f;
const float FL_X0 = -78.0f, FL_X1 = 36.0f, FL_ZC = 50.1f, FL_R = 3.5f, FL_V = 3.0f;
// 구역 옮기기: [b0, 끝) 상자·[l0, 끝) 빛의 x, z 에 sx, sz 를 곱하고 dx 를 더한다 (상자는 축 정렬이라 뒤집어도 그대로 상자)
void zoneXf(size_t b0, size_t l0, float sx, float sz, float dx = 0.0f, float dz = 0.0f) {
    for (size_t i = b0; i < localBoxes.size(); ++i) { localBoxes[i].center.x = localBoxes[i].center.x * sx + dx; localBoxes[i].center.z = localBoxes[i].center.z * sz + dz; }
    for (size_t i = l0; i < localLights.size(); ++i) { localLights[i].pos.x = localLights[i].pos.x * sx + dx; localLights[i].pos.z = localLights[i].pos.z * sz + dz; }
}
// 지도에 있는데 없던 기구들 (움직이는 부분은 draw): 드렁큰 바스켓, 유레카, 해님달님 낙하 탑, 드래곤 와일드 슈팅 성, 데스페라도 술집, 배틀그라운드, 플라이벤처 간판
void newRides() {
    const Material WOOD = M({ 0.55f, 0.36f, 0.20f }, TEX_PANEL), CREAM = M({ 0.95f, 0.90f, 0.80f }, TEX_PANEL), RAILM = bo::metal({ 0.85f, 0.75f, 0.45f });
    const Material STONE = M({ 0.72f, 0.70f, 0.66f }, TEX_CONCRETE, 3.0f), ROOFR = M({ 0.75f, 0.20f, 0.22f }, TEX_TILE, 2.0f), ROOFB = PT(M({ 0.10f, 0.26f, 0.80f }, TEX_TILE, 2.0f), 13);
    auto sign = [&](glm::vec3 c, float w, bool alongX, glm::vec3 col) {
        glm::vec3 sz = alongX ? glm::vec3(w, 1.3f, 0.2f) : glm::vec3(0.2f, 1.3f, w);
        bo::box(c, sz, M({ 0.15f, 0.12f, 0.20f }, -1), false);
        int n = (int)(w / 1.2f);
        for (int i = 0; i < n; ++i) {
            float o = -w * 0.5f + 0.6f + i * 1.2f;
            bo::box(c + (alongX ? glm::vec3(o, 0, 0.12f) : glm::vec3(0.12f, 0, o)), alongX ? glm::vec3(0.8f, 0.8f, 0.05f) : glm::vec3(0.05f, 0.8f, 0.8f), bo::glow(col, 1.3f), false);
        }
    };
    // 드렁큰 바스켓 (9): 둥근 판 (8각) + 가운데 축 + 낮은 울타리 (입구 -x)
    {
        const glm::vec3 c(BASKET_C.x, 0.0f, BASKET_C.y);
        size_t p0 = localBoxes.size();
        for (int k = 0; k < 4; ++k) bo::box(c + glm::vec3(0, 0.2f, 0), k & 1 ? glm::vec3(13.0f, 0.4f, 5.4f) : glm::vec3(5.4f, 0.4f, 13.0f), M({ 0.95f, 0.75f, 0.30f }, TEX_TILE, 2.0f));
        bo::box(c + glm::vec3(0, 0.2f, 0), { 10.0f, 0.41f, 10.0f }, M({ 0.95f, 0.75f, 0.30f }, TEX_TILE, 2.0f));
        hideFrom(p0);
        rbox(SH_CYL, c + glm::vec3(0, 0.2f, 0), { 13.6f, 0.4f, 13.6f }, M({ 0.95f, 0.75f, 0.30f }, TEX_TILE, 2.0f), false);
        col(c.x, c.z, 0.4f, 3.0f, 1.2f, RAILM);
        for (int k = 0; k < 24; ++k) {
            float a = 2.0f * PI * k / 24;
            if (cosf(a) < -0.9f) continue;
            rbox(SH_CYL, c + glm::vec3(7.6f * cosf(a), 0.5f, 7.6f * sinf(a)), { 0.15f, 1.0f, 0.15f }, RAILM, false);
        }
        sign(c + glm::vec3(-8.2f, 3.0f, 0.0f), 6.0f, false, { 1.0f, 0.6f, 0.2f });
        col(c.x - 8.2f, c.z - 3.2f, 0.0f, 3.7f, 0.25f, RAILM);
        col(c.x - 8.2f, c.z + 3.2f, 0.0f, 3.7f, 0.25f, RAILM);
    }
    // 유레카 (21): 판 + 가운데 기둥 (팔·차는 draw)
    {
        const glm::vec3 c(EUREKA_C.x, 0.0f, EUREKA_C.y);
        rbox(SH_CYL, c + glm::vec3(0, 0.15f, 0), { 13.0f, 0.3f, 13.0f }, M({ 0.35f, 0.55f, 0.85f }, TEX_TILE, 2.0f));
        col(c.x, c.z, 0.3f, 6.5f, 1.4f, M({ 0.95f, 0.80f, 0.25f }, TEX_PANEL));
        rbox(SH_SPH, c + glm::vec3(0, 6.9f, 0), { 2.6f, 1.6f, 2.6f }, M({ 0.90f, 0.25f, 0.30f }, TEX_PANEL), false);
        sign(c + glm::vec3(0.0f, 1.2f, 5.6f), 5.0f, true, { 0.3f, 0.8f, 1.0f });
    }
    // 해님달님 낙하 탑 (18): 받침 + 탑 (좌석 고리는 draw 에서 오르내림) + 꼭대기 해·달
    {
        const glm::vec3 c(DROP_C.x, 0.0f, DROP_C.y);
        rbox(SH_CYL, c + glm::vec3(0, 0.3f, 0), { 7.0f, 0.6f, 7.0f }, M({ 0.30f, 0.30f, 0.55f }, TEX_TILE, 2.0f));
        col(c.x, c.z, 0.6f, 18.0f, 1.4f, M({ 0.85f, 0.85f, 0.90f }, TEX_METAL));
        rbox(SH_SPH, c + glm::vec3(-0.9f, 19.0f, 0), { 1.6f, 1.6f, 1.6f }, bo::glow({ 1.0f, 0.75f, 0.2f }, 1.5f), false);
        rbox(SH_SPH, c + glm::vec3(0.9f, 19.0f, 0), { 1.4f, 1.4f, 1.4f }, bo::glow({ 0.8f, 0.85f, 1.0f }, 1.2f), false);
    }
    // 드래곤 와일드 슈팅 성 (16): 돌 성 + 네 귀 탑 (파란 원뿔) + 성벽 위 초록 용 머리
    {
        bo::span({ 84.0f, 0.0f, 19.0f }, { 90.0f, 11.0f, 26.0f }, STONE);
        for (float x : { 84.0f, 90.0f }) for (float z : { 19.0f, 26.0f }) { col(x, z, 0.0f, 14.0f, 2.4f, STONE); cone(x, z, 14.0f, 1.6f, 4.0f, ROOFB); }
        for (float x = 85.0f; x < 91.5f; x += 1.6f) bo::box({ x, 11.5f, 19.2f }, { 0.8f, 1.0f, 0.5f }, STONE, false);
        bo::span({ 86.5f, 0.0f, 18.7f }, { 89.5f, 4.0f, 19.0f }, M({ 0.30f, 0.20f, 0.12f }, TEX_PANEL), false);
        const Material DR = M({ 0.25f, 0.55f, 0.30f }, TEX_CONCRETE, 2.0f);
        bo::box({ 88.0f, 12.4f, 21.0f }, { 2.0f, 1.6f, 2.6f }, DR, false);
        bo::box({ 88.0f, 12.1f, 19.3f }, { 1.4f, 1.0f, 1.4f }, DR, false);
        for (float x : { 87.5f, 86.5f }) bo::box({ x, 12.6f, 18.65f }, { 0.25f, 0.25f, 0.1f }, bo::glow({ 1.0f, 0.3f, 0.1f }, 2.0f), false);
        sign({ 88.0f, 6.0f, 18.8f }, 6.0f, true, { 1.0f, 0.4f, 0.2f });
    }
    // 데스페라도 (14): 서부 술집 정면 (나무 판자 벽·2층 발코니·스윙 문·간판), 북쪽 회랑 앞
    {
        bo::span({ 40.0f, 0.0f, -54.0f }, { 53.0f, 7.5f, -48.5f }, WOOD);
        bo::span({ 40.0f, 7.5f, -54.0f }, { 53.0f, 9.0f, -48.3f }, M({ 0.45f, 0.28f, 0.15f }, TEX_PANEL));
        bo::span({ 40.0f, 3.8f, -48.5f }, { 53.0f, 4.1f, -46.8f }, WOOD, false);
        for (float x = 40.3f; x < 53.0f; x += 3.2f) col(x, -47.0f, 0.0f, 3.8f, 0.25f, WOOD);
        for (float x : { 45.8f, 47.2f }) bo::box({ x, 1.5f, -48.4f }, { 1.3f, 1.4f, 0.1f }, M({ 0.70f, 0.50f, 0.25f }, TEX_PANEL), false);
        for (float x = 41.5f; x < 52.0f; x += 3.0f) bo::box({ x, 5.6f, -48.45f }, { 1.2f, 1.4f, 0.05f }, bo::glow({ 1.0f, 0.75f, 0.4f }, 0.8f), false);
        sign({ 46.5f, 8.3f, -48.2f }, 8.0f, true, { 1.0f, 0.8f, 0.3f });
    }
    // 배틀그라운드 (11): 국방색 막사 + 모래주머니 + 간판 (링크 남동, 로티 선로 밖)
    {
        const Material KH = M({ 0.42f, 0.45f, 0.30f }, TEX_PANEL), SAND = M({ 0.75f, 0.66f, 0.48f }, TEX_CONCRETE, 2.0f);
        bo::span({ 44.0f, 0.0f, 24.0f }, { 54.0f, 5.0f, 31.0f }, KH);
        bo::span({ 43.5f, 5.0f, 23.5f }, { 54.5f, 5.6f, 31.5f }, M({ 0.30f, 0.32f, 0.22f }, TEX_PANEL));
        for (float x = 44.0f; x < 54.0f; x += 1.4f) bo::box({ x + 0.6f, 0.4f, 23.2f }, { 1.2f, 0.8f, 0.8f }, SAND);
        sign({ 49.0f, 4.2f, 23.9f }, 7.0f, true, { 0.6f, 1.0f, 0.4f });
    }
    // 점핑피쉬 (19): 파도 무늬 판 + 가운데 기둥 (물고기 차는 draw)
    {
        const glm::vec3 c(JFISH_C.x, 0.0f, JFISH_C.y);
        rbox(SH_CYL, c + glm::vec3(0, 0.15f, 0), { 7.5f, 0.3f, 7.5f }, M({ 0.30f, 0.60f, 0.85f }, TEX_TILE, 2.0f));
        col(c.x, c.z, 0.3f, 4.5f, 0.8f, M({ 0.95f, 0.55f, 0.20f }, TEX_PANEL));
        rbox(SH_CONE, c + glm::vec3(0, 4.9f, 0), { 1.8f, 0.8f, 1.8f }, M({ 0.30f, 0.80f, 0.85f }, -1), false);
        sign(c + glm::vec3(-3.9f, 1.4f, 0.0f), 5.0f, false, { 0.4f, 0.9f, 1.0f });
    }
    // 스윙팡팡 (22): A 자 틀 둘 + 위 축 (흔들리는 배는 draw)
    {
        const Material FR = bo::metal({ 0.95f, 0.75f, 0.30f });
        for (float dx : { -3.0f, 3.0f }) {
            beam({ SWING_C.x + dx, 0.0f, SWING_C.y - 1.8f }, { SWING_C.x + dx, 5.5f, SWING_C.y }, 0.35f, FR);
            beam({ SWING_C.x + dx, 0.0f, SWING_C.y + 1.8f }, { SWING_C.x + dx, 5.5f, SWING_C.y }, 0.35f, FR);
        }
        bo::span({ SWING_C.x - 3.2f, 5.35f, SWING_C.y - 0.15f }, { SWING_C.x + 3.2f, 5.65f, SWING_C.y + 0.15f }, FR);
        bo::box({ SWING_C.x, 0.05f, SWING_C.y }, { 7.0f, 0.1f, 4.4f }, M({ 0.95f, 0.85f, 0.40f }, TEX_TILE, 2.0f), false);
    }
    // 매직붕붕카 (23): 낮은 물웅덩이 + 둘레 턱 (복어 차는 draw)
    {
        const glm::vec3 c(BOONG_C.x, 0.0f, BOONG_C.y);
        bo::box(c + glm::vec3(0, 0.15f, 0), { 6.0f, 0.3f, 6.0f }, bo::mat({ 0.25f, 0.65f, 0.80f }, TEX_GLASS, 4.0f, 0.8f, 64.0f), false);
        for (int k = 0; k < 4; ++k) {
            glm::vec3 o = k < 2 ? glm::vec3(0, 0, k ? 3.2f : -3.2f) : glm::vec3(k == 3 ? 3.2f : -3.2f, 0, 0);
            bo::box(c + o + glm::vec3(0, 0.35f, 0), k < 2 ? glm::vec3(6.8f, 0.7f, 0.4f) : glm::vec3(0.4f, 0.7f, 6.8f), M({ 0.98f, 0.75f, 0.80f }, TEX_TILE, 2.0f));
        }
        sign(c + glm::vec3(0.0f, 1.6f, 3.5f), 5.0f, true, { 1.0f, 0.5f, 0.8f });
    }
    // 카트라이더 레이싱 월드 (25, 지하 언더랜드): 북쪽 회랑 앞 내려가는 입구 문 (체크무늬 아치 + 간판)
    {
        const Material CK1 = M({ 0.05f, 0.05f, 0.05f }, -1), CK2 = M({ 0.97f, 0.97f, 0.97f }, -1);
        for (float dx : { -4.0f, 4.0f }) for (int k = 0; k < 10; ++k) bo::box({ 11.0f + dx, 0.35f + k * 0.7f, -55.5f }, { 0.7f, 0.7f, 0.7f }, (k + (dx > 0)) & 1 ? CK1 : CK2);
        for (int k = 0; k < 12; ++k) bo::box({ 7.0f + k * 0.7333f + 0.37f, 7.35f, -55.5f }, { 0.7333f, 0.7f, 0.7f }, k & 1 ? CK1 : CK2, false);
        bo::span({ 7.4f, 0.0f, -56.9f }, { 14.6f, 0.05f, -54.0f }, M({ 0.25f, 0.25f, 0.28f }, TEX_CONCRETE), false);
        sign({ 11.0f, 8.6f, -55.4f }, 8.0f, true, { 1.0f, 0.85f, 0.2f });
    }
    // 동화극장 (24): 북쪽 1층 가게 정면에 빨간 막·금 틀·간판
    {
        bo::span({ 31.0f, 0.0f, -64.95f }, { 45.0f, 7.5f, -64.75f }, M({ 0.75f, 0.55f, 0.20f }, TEX_PANEL), false);
        bo::span({ 32.0f, 0.0f, -64.75f }, { 44.0f, 6.5f, -64.6f }, M({ 0.70f, 0.08f, 0.12f }, TEX_PANEL), false);
        sign({ 38.0f, 7.2f, -64.5f }, 10.0f, true, { 1.0f, 0.7f, 0.9f });
    }
    // 킹콩 X 고질라 (28, 3층): 동쪽 끝 3층 가게 정면에 큰 고릴라 얼굴 + 간판
    {
        const float x = WX - 8.9f, y = LV[2];      // 가게 정면 (x 123) 의 차양·기둥 앞
        const Material FUR = M({ 0.22f, 0.16f, 0.12f }, TEX_CONCRETE, 2.0f), FACE = M({ 0.45f, 0.35f, 0.28f }, TEX_CONCRETE, 2.0f);
        bo::span({ x - 0.3f, y, -26.0f }, { x, y + 7.8f, -10.0f }, M({ 0.12f, 0.20f, 0.12f }, TEX_PANEL), false);
        bo::box({ x - 1.0f, y + 4.0f, -18.0f }, { 1.4f, 5.0f, 5.0f }, FUR, false);
        bo::box({ x - 1.8f, y + 3.4f, -18.0f }, { 0.4f, 2.6f, 3.4f }, FACE, false);
        for (float dz : { -0.8f, 0.8f }) bo::box({ x - 2.05f, y + 4.3f, -18.0f + dz }, { 0.1f, 0.4f, 0.5f }, bo::glow({ 1.0f, 0.6f, 0.1f }, 2.0f), false);
        sign({ x - 0.5f, y + 7.2f, -18.0f }, 10.0f, false, { 0.5f, 1.0f, 0.5f });
    }
    // 어크로스 다크 (31, 4층): 동쪽 끝 4층 가게 정면에 별 박힌 남보라 벽 + 간판
    {
        const float x = WX - 8.9f, y = LV[3];
        bo::span({ x - 0.3f, y, 10.0f }, { x, y + 7.8f, 26.0f }, M({ 0.10f, 0.08f, 0.22f }, TEX_PANEL), false);
        for (int k = 0; k < 18; ++k) bo::box({ x - 0.35f, y + 1.0f + fmodf(k * 2.7f, 6.0f), 11.0f + k * 0.83f }, { 0.05f, 0.18f, 0.18f }, bo::glow({ 0.8f, 0.85f, 1.0f }, 1.8f), false);
        sign({ x - 0.5f, y + 7.2f, 18.0f }, 10.0f, false, { 0.6f, 0.5f, 1.0f });
    }
    // 플라이벤처 (12): 남동 풍차 집 앞 간판
    sign({ 60.5f, 11.0f, 45.6f }, 9.0f, true, { 1.0f, 0.5f, 0.6f });
    bo::light({ 63.0f, 8.0f, -48.0f }, { 0.6f, 0.8f, 1.0f }, 22.0f);
    bo::light({ 86.0f, 10.0f, 14.0f }, { 1.0f, 0.6f, 0.4f }, 22.0f);
    bo::light({ BASKET_C.x, 6.0f, BASKET_C.y }, { 1.0f, 0.85f, 0.5f }, 18.0f);
}

void details() {
    const Material RAILM = bo::metal({ 0.80f, 0.68f, 0.40f }), BEAM = M({ 0.75f, 0.73f, 0.70f }, TEX_CONCRETE);
    const Material LAMP = bo::glow({ 1.0f, 0.88f, 0.62f }, 2.2f), STRIPL = bo::glow({ 1.0f, 0.88f, 0.70f }, 0.8f);
    const Material CURB = M({ 0.92f, 0.88f, 0.80f }, TEX_CONCRETE), MOSAIC1 = M({ 0.55f, 0.75f, 0.92f }, TEX_TILE, 2.0f);
    const Material MOSAIC2 = M({ 0.95f, 0.90f, 0.78f }, TEX_TILE, 2.0f);

    // ----- 가게 정면 (긴 벽 쪽: 정면 z = ±67, 끝 벽 쪽: 정면 x = ±123) -----
    for (float s : { -1.0f, 1.0f }) {
        int k = (s > 0) ? 3 : 0;
        for (int l = 0; l < 4; ++l) {
            for (float x = -WX + 4.0f; x < WX - 20.0f; x += 19.0f, ++k) shopFront(LV[l], s * (WZ - 8.0f), -s, x, x + 18.0f, true, k, l < 2);
            for (float z = -GZ + 4.0f; z < GZ - 14.0f; z += 15.0f, ++k) shopFront(LV[l], s * (WX - 7.0f), -s, z, z + 14.0f, false, k, l < 2);
        }
    }
    // ----- 발코니: 난간 기둥 (2m), 난간 등 (14.5m), 화분 상자, 슬래브 밑 조명 띠 -----
    for (float s : { -1.0f, 1.0f })
        for (int l = 1; l < 4; ++l) {
            for (float x = -GX; x <= GX; x += 2.0f) bo::box({ x, LV[l] + 0.55f, s * GZ }, { 0.12f, 1.1f, 0.12f }, RAILM, false);
            for (float z = -GZ; z <= GZ; z += 2.0f) bo::box({ s * GX, LV[l] + 0.55f, z }, { 0.12f, 1.1f, 0.12f }, RAILM, false);
            for (float x = -GX + 7.25f; x < GX; x += 14.5f) {
                bo::box({ x, LV[l] + 1.6f, s * GZ }, { 0.5f, 0.7f, 0.5f }, LAMP, false);
                bo::box({ x + 3.5f, LV[l] - 0.2f, s * (GZ + 0.4f) }, { 3.0f, 0.6f, 0.8f }, M({ 0.35f, 0.62f, 0.30f }, TEX_CONCRETE, 2.0f), false);
                bo::box({ x + 3.5f, LV[l] - 0.6f, s * (GZ + 0.4f) }, { 3.2f, 0.4f, 0.9f }, M({ 0.70f, 0.45f, 0.30f }, TEX_TILE), false);
            }
            bo::span({ -GX, LV[l] - 0.75f, s * (GZ + 2.0f) - 0.3f }, { GX, LV[l] - 0.6f, s * (GZ + 2.0f) + 0.3f }, STRIPL, false);
            bo::span({ -GX, LV[l] - 1.0f, s * GZ - 0.3f }, { GX, LV[l] - 0.6f, s * GZ + 0.3f }, BEAM, false);   // 바닥판 끝 테
        }
    // ----- 평지붕 밑 보 (10m 격자, 흰 철골) + 매달린 등 -----
    const Material STEEL = bo::metal({ 0.90f, 0.91f, 0.92f });
    for (float s : { -1.0f, 1.0f }) {
        for (float x = -WX; x <= WX; x += 10.0f) bo::span({ x - 0.4f, ROOF - 1.2f, s * VB }, { x + 0.4f, ROOF, s * WZ }, STEEL, false);
        for (float z = VB; z <= WZ; z += 10.0f) bo::span({ -WX, ROOF - 0.8f, s * z - 0.3f }, { WX, ROOF, s * z + 0.3f }, STEEL, false);
        for (float x = -95.0f; x <= 95.0f; x += 19.0f) {
            bo::box({ x, ROOF - 3.0f, s * 45.0f }, { 0.08f, 6.0f, 0.08f }, RAILM, false);
            bo::box({ x, ROOF - 6.3f, s * 45.0f }, { 1.4f, 0.8f, 1.4f }, LAMP, false);
        }
    }
    // ----- 퍼레이드 길: 연석, 가운데 점선, 양쪽 가로등 (12m) -----
    for (float s : { -1.0f, 1.0f }) {
        for (float e : { 36.0f, 44.0f }) bo::span({ -100.0f, 0.0f, s * e - 0.25f }, { 100.0f, 0.18f, s * e + 0.25f }, CURB, false);
        for (float x = -98.0f; x < 98.0f; x += 4.0f) bo::span({ x, 0.06f, s * 40.0f - 0.15f }, { x + 2.0f, 0.09f, s * 40.0f + 0.15f }, MOSAIC2, false);
        for (float x = -96.0f; x <= 96.0f; x += 12.0f) { lampPost(x, s * 34.8f, 5.0f); }
    }
    // ----- 광장 소품: 수레, 대기줄 (회전목마·코스터) -----
    int ck = 0;
    for (glm::vec2 p : { glm::vec2(7.5f, 31), glm::vec2(-22.5f, -30), glm::vec2(22.5f, 30), glm::vec2(-7.5f, -31), glm::vec2(-92, 20), glm::vec2(80, -24) })
        cart(p.x, p.y, ck++);
    for (glm::vec3 k : { glm::vec3(14.0f, -31.0f, PI), glm::vec3(-14.0f, 31.0f, 0.0f), glm::vec3(48.0f, 0.0f, -PI * 0.5f), glm::vec3(-48.0f, 0.0f, PI * 0.5f),
                         glm::vec3(28.0f, 27.0f, 0.0f), glm::vec3(-28.0f, -27.0f, PI) })      // 모두 링크 쪽을 본다
        churros(k.x, k.y, k.z);
    // 지도 음식점 자리 (8·11·13: 서쪽 마을·무대 옆, 동쪽 회전목마 옆): 팝콘·핫도그 가게
    churros(-38.0f, 29.0f, 0.0f, 1); churros(-67.0f, -31.0f, PI, 2); churros(-78.0f, -19.0f, PI * 0.5f, 1); churros(57.0f, 22.0f, -PI * 0.5f, 2);
    queueRails(72.0f, -21.0f, 5, 10.0f);       // 회전목마 대기줄
    queueRails(85.0f, -24.0f, 6, 10.0f);       // 코스터 승강장 대기줄
    pitDetails();
    plazaDetails();

    // ----- 코스터: 승강장 지붕·간판 (궤도 겉모습·열차는 draw 에서 기울여 그린다) -----
    {
        const Material TIE = bo::metal({ 0.85f, 0.85f, 0.88f });
        glm::vec3 p = coaster(0.0f);
        bo::span({ p.x - 4.0f, p.y + 4.5f, -7.5f }, { p.x + 4.0f, p.y + 5.0f, 7.5f }, M({ 0.20f, 0.36f, 0.85f }, TEX_PANEL), false);   // 승강장 지붕
        for (float z : { -7.0f, 7.0f }) for (float dx : { -3.5f, 3.5f }) col(p.x + dx, z, p.y - 1.0f, p.y + 4.5f, 0.3f, TIE);   // 궤도가 z ±8 부터 오르므로 지붕은 z ±7.5 까지
        bo::span({ p.x - 3.0f, p.y + 5.0f, -4.0f }, { p.x + 3.0f, p.y + 7.0f, 4.0f }, bo::glow({ 1.0f, 0.3f, 0.35f }, 2.0f), false);   // 간판
    }
    // ----- 모노레일: 구덩이 둘레 타원 (56 x 36), 기둥 위 7.5m. 청록 기둥·회색 레일 (열차는 draw) -----
    {
        const Material MRAIL = M({ 0.62f, 0.66f, 0.66f }, TEX_CONCRETE), MPOST = M({ 0.45f, 0.68f, 0.66f }, TEX_PANEL);
        const int NM = 120;
        for (int i = 0; i < NM; ++i) {
            glm::vec3 a = ell(MA, MBZ, 2.0f * PI * i / NM, MONO_Y - 0.6f), b = ell(MA, MBZ, 2.0f * PI * (i + 1) / NM, MONO_Y - 0.6f);
            bo::span(glm::min(a, b) - glm::vec3(0.6f, 0.6f, 0.6f), glm::max(a, b) + glm::vec3(0.6f, 0.6f, 0.6f), MRAIL);
            localBoxes.back().hidden = true;                    // 보이는 건 매끈한 타원 레일 (아래)
            if (i % 5 == 0) {
                col(a.x, a.z, 0.0f, MONO_Y - 1.2f, 0.9f, MPOST);
                rbox(SH_CYL, { a.x, MONO_Y - 1.4f, a.z }, { 2.4f, 0.5f, 2.4f }, MPOST, false);
            }
        }
        tube(SH_TUBE2, MA + 0.6f, MBZ + 0.6f, MONO_Y - 1.2f, MONO_Y, MRAIL);
    }
    // ----- 회전목마 더: 조명 띠, 꼭대기 깃발 (말·기둥·지붕은 draw 에서 돌린다) -----
    {
        const float cx = CAR_X;
        const Material BULB = bo::glow({ 1.0f, 0.85f, 0.55f }, 0.7f);    // 지붕 밑 꼬마전구 띠 (너무 밝으면 블룸으로 하얗게 번진다)
        bo::box({ cx, 8.6f, 0.0f }, { 21.2f, 0.3f, 15.2f }, BULB, false);
        bo::box({ cx, 8.6f, 0.0f }, { 15.2f, 0.3f, 21.2f }, BULB, false);
        col(cx, 0.0f, 12.6f, 15.0f, 0.15f, RAILM);
        bo::box({ cx + 0.8f, 14.5f, 0.0f }, { 1.4f, 0.8f, 0.05f }, M({ 0.9f, 0.2f, 0.3f }, -1), false);
    }
    // ----- 천창 밑 깃발 줄 (아트리움 가로, 28m) -----
    for (float x = -90.0f; x <= 90.0f; x += 30.0f)
        for (float z = -32.0f; z < 32.0f; z += 2.0f) {
            static const glm::vec3 F[4] = { { 0.9f, 0.2f, 0.25f }, { 0.98f, 0.8f, 0.2f }, { 0.25f, 0.5f, 0.9f }, { 0.3f, 0.75f, 0.4f } };
            float sag = 28.0f - 2.0f * (1.0f - (z / 32.0f) * (z / 32.0f));
            bo::box({ x, sag, z }, { 0.06f, 0.06f, 2.0f }, RAILM, false);
            bo::box({ x, sag - 0.5f, z }, { 0.05f, 0.8f, 0.8f }, M(F[(int)((z + 32.0f) / 2.0f) % 4], -1), false);
        }

    // ===== 공원 구역 네 귀퉁이 놀이기구 (코스터 궤도 밖: |x| 72~98, |z| 45~53) =====
    // 아래 세 구역은 처음 지은 자리 그대로 짓고 지도 자리로 옮긴다 (zoneXf)
    size_t zb = localBoxes.size(), zl = localLights.size();
    // 파라오의 분노 신전 (지은 자리 북동 → 남동, 지도: 동쪽 끝 위층). 들어간다. 정면 연꽃 기둥 줄 + 지붕 계단 피라미드 + 오벨리스크 둘.
    //   안은 빨간 빛 홀 (참고 c062): 연꽃 기둥 두 줄, 상형문자 띠, 별 천장, 안쪽 계단 제단 위 큰 파라오 얼굴, 금 화로, 자칼 석상, 지프 레일 (지프는 draw)
    {
        const float X0 = 76.0f, X1 = 112.0f, ZB = -56.0f, ZF = -40.0f, H = 11.0f, cx = 94.0f;
        const Material SAND = M({ 0.86f, 0.74f, 0.52f }, TEX_CONCRETE, 3.0f), SANDD = M({ 0.45f, 0.24f, 0.19f }, TEX_TILE, 2.0f), LINE = M({ 0.48f, 0.17f, 0.13f }, TEX_TILE, 2.0f);
        const Material BLUE = M({ 0.15f, 0.30f, 0.65f }, TEX_PANEL), REDM = M({ 0.70f, 0.18f, 0.12f }, -1), GOLDM = bo::metal({ 0.92f, 0.74f, 0.32f });
        const Material DARK = M({ 0.08f, 0.06f, 0.05f }, -1), NIGHT = M({ 0.06f, 0.08f, 0.22f }, -1), FACE = bo::metal({ 0.95f, 0.70f, 0.45f });
        const Material REDG = bo::glow({ 1.0f, 0.15f, 0.12f }, 1.2f), FIRE = bo::glow({ 1.0f, 0.55f, 0.15f }, 2.0f);
        // 바닥·벽·지붕 (앞벽 가운데 문 8 x 7)
        bo::span({ X0, 0.0f, ZB }, { X1, 0.3f, ZF }, SANDD);
        bo::span({ X0, 0.0f, ZB }, { X1, H, ZB + 1.0f }, SAND);
        bo::span({ X0, 0.0f, ZB }, { X0 + 1.0f, H, ZF }, SAND);
        bo::span({ X1 - 1.0f, 0.0f, ZB }, { X1, H, ZF }, SAND);
        bo::span({ X0, 0.0f, ZF - 1.0f }, { cx - 4.0f, H, ZF }, SAND);
        bo::span({ cx + 4.0f, 0.0f, ZF - 1.0f }, { X1, H, ZF }, SAND);
        bo::span({ cx - 4.0f, 7.0f, ZF - 1.0f }, { cx + 4.0f, H, ZF }, SAND);
        bo::span({ X0 - 0.5f, H, ZB }, { X1 + 0.5f, H + 0.8f, ZF + 0.5f }, SAND);
        // 안벽은 어두운 붉은 흙빛 (사진처럼 빨간 홀)
        bo::span({ X0 + 1.0f, 0.3f, ZB + 1.0f }, { X1 - 1.0f, H - 0.3f, ZB + 1.02f }, LINE, false);
        bo::span({ X0 + 1.0f, 0.3f, ZB + 1.0f }, { X0 + 1.02f, H - 0.3f, ZF - 1.0f }, LINE, false);
        bo::span({ X1 - 1.02f, 0.3f, ZB + 1.0f }, { X1 - 1.0f, H - 0.3f, ZF - 1.0f }, LINE, false);
        bo::span({ X0 + 1.0f, 0.3f, ZF - 1.02f }, { cx - 4.0f, H - 0.3f, ZF - 1.0f }, LINE, false);
        bo::span({ cx + 4.0f, 0.3f, ZF - 1.02f }, { X1 - 1.0f, H - 0.3f, ZF - 1.0f }, LINE, false);
        for (int j = 0; j < 5; ++j)
            bo::span({ X0 + 3.0f + j * 2.6f, H + 0.8f + j * 2.0f, ZB + 1.0f + j * 1.3f }, { X1 - 3.0f - j * 2.6f, H + 2.8f + j * 2.0f, ZF - 2.0f - j * 1.3f }, SAND);
        bo::box({ cx, H + 11.4f, -48.5f }, { 2.0f, 1.2f, 2.0f }, GOLDM, false);
        // 정면: 연꽃 기둥 줄 (문 자리 빼고) + 처마 + 날개 해 + 오벨리스크
        for (float x = 78.0f; x <= 110.1f; x += 4.0f) {
            if (fabsf(x - cx) < 1.0f) continue;
            col(x, ZF + 1.6f, 0.0f, 8.4f, 1.3f, SAND);
            bo::box({ x, 2.0f, ZF + 1.6f }, { 1.4f, 0.3f, 1.4f }, BLUE, false);
            bo::box({ x, 8.6f, ZF + 1.6f }, { 2.0f, 0.5f, 2.0f }, BLUE, false);
            bo::box({ x, 8.9f, ZF + 1.6f }, { 2.2f, 0.2f, 2.2f }, GOLDM, false);
        }
        bo::span({ X0, 9.0f, ZF }, { X1, 10.4f, ZF + 2.6f }, SAND);
        bo::span({ cx - 6.0f, 9.2f, ZF + 2.6f }, { cx + 6.0f, 10.2f, ZF + 2.65f }, GOLDM, false);
        bo::box({ cx, 9.7f, ZF + 2.7f }, { 3.0f, 0.8f, 0.1f }, BLUE, false);
        for (float x : { cx - 6.5f, cx + 6.5f }) { col(x, ZF + 4.0f, 0.0f, 13.0f, 1.0f, SAND); bo::box({ x, 13.4f, ZF + 4.0f }, { 0.6f, 0.8f, 0.6f }, GOLDM, false); }
        // 별 천장
        bo::span({ X0 + 1.0f, H - 0.3f, ZB + 1.0f }, { X1 - 1.0f, H, ZF - 1.0f }, NIGHT, false);
        for (int i = 0; i < 70; ++i)
            bo::box({ X0 + 2.0f + fmodf(i * 7.31f, 32.0f), H - 0.35f, ZB + 2.0f + fmodf(i * 3.77f, 12.0f) }, { 0.18f, 0.05f, 0.18f }, GOLDM, false);
        // 상형문자 띠: a 에서 d 방향으로 cnt 칸, 세 줄. n 은 벽 바깥 방향 (글자는 벽 안쪽 면에 붙는다)
        static const glm::vec3 GC[4] = { { 0.92f, 0.74f, 0.32f }, { 0.15f, 0.30f, 0.65f }, { 0.70f, 0.18f, 0.12f }, { 0.08f, 0.06f, 0.05f } };
        auto glyphs = [&](glm::vec3 a, glm::vec3 d, glm::vec3 n, int cnt) {
            for (int r = 0; r < 3; ++r)
                for (int i = 0; i < cnt; ++i) {
                    int k = (i * 7 + r * 3) % 5;
                    if (k == 4) continue;
                    glm::vec3 c = a + d * (i * 0.9f) + glm::vec3(0.0f, r * 1.6f, 0.0f) - n * 0.03f;
                    bo::box(c, glm::abs(d) * 0.45f + glm::vec3(0.0f, k == 3 ? 0.9f : 0.55f, 0.0f) + glm::abs(n) * 0.06f, M(GC[k], -1), false);
                }
            bo::box(a + d * (cnt * 0.45f - 0.45f) + glm::vec3(0.0f, -0.8f, 0.0f) - n * 0.03f, glm::abs(d) * (cnt * 0.9f) + glm::vec3(0.0f, 0.15f, 0.0f) + glm::abs(n) * 0.06f, GOLDM, false);
        };
        glyphs({ X0 + 1.0f, 3.5f, ZB + 2.0f }, { 0, 0, 1 }, { -1, 0, 0 }, 14);
        glyphs({ X1 - 1.0f, 3.5f, ZB + 2.0f }, { 0, 0, 1 }, { 1, 0, 0 }, 14);
        glyphs({ X0 + 2.0f, 3.5f, ZB + 1.0f }, { 1, 0, 0 }, { 0, 0, -1 }, 10);
        glyphs({ cx + 8.0f, 3.5f, ZB + 1.0f }, { 1, 0, 0 }, { 0, 0, -1 }, 10);
        glyphs({ X0 + 2.0f, 3.5f, ZF - 1.0f }, { 1, 0, 0 }, { 0, 0, 1 }, 12);
        glyphs({ cx + 5.0f, 3.5f, ZF - 1.0f }, { 1, 0, 0 }, { 0, 0, 1 }, 12);
        // 안 연꽃 기둥 두 줄 (가운데는 얼굴이 보이게 비움)
        for (float z : { ZF - 4.0f, ZB + 4.5f })
            for (float x : { 80.0f, 86.0f, 102.0f, 108.0f }) {
                col(x, z, 0.3f, H - 1.2f, 1.4f, M({ 0.70f, 0.45f, 0.32f }, TEX_CONCRETE, 3.0f));
                for (float y : { 1.5f, 3.0f, 6.0f }) bo::box({ x, y, z }, { 1.5f, 0.25f, 1.5f }, y == 3.0f ? REDM : BLUE, false);
                bo::box({ x, H - 1.0f, z }, { 2.4f, 0.8f, 2.4f }, BLUE, false);
                bo::box({ x, H - 0.5f, z }, { 2.0f, 0.3f, 2.0f }, GOLDM, false);
            }
        // 지프 레일 (홀 가로질러)
        for (float z : { -48.3f, -46.7f }) bo::span({ X0 + 1.0f, 0.3f, z - 0.1f }, { X1 - 1.0f, 0.45f, z + 0.1f }, RAILM, false);
        // 계단 제단 + 파라오 얼굴 (네메스 두건 파랑·금 줄무늬, 금 얼굴, 빨간 눈빛)
        bo::span({ cx - 7.0f, 0.3f, ZB + 1.0f }, { cx + 7.0f, 1.0f, ZB + 6.0f }, SANDD);
        bo::span({ cx - 5.5f, 1.0f, ZB + 1.0f }, { cx + 5.5f, 1.7f, ZB + 4.5f }, SANDD);
        bo::span({ cx - 4.5f, 1.7f, ZB + 1.0f }, { cx + 4.5f, 2.4f, ZB + 3.0f }, SANDD);
        const float hz = ZB + 2.0f;
        headB0 = localBoxes.size();
        bo::span({ cx - 4.2f, 2.4f, ZB + 1.0f }, { cx + 4.2f, 9.6f, hz + 0.8f }, BLUE);
        bo::span({ cx - 3.2f, 9.6f, ZB + 1.0f }, { cx + 3.2f, 10.4f, hz + 0.6f }, BLUE, false);
        for (float y = 2.8f; y < 9.4f; y += 0.8f)
            for (float sx : { -1.0f, 1.0f }) bo::box({ cx + sx * 3.2f, y, hz + 0.82f }, { 1.8f, 0.4f, 0.05f }, GOLDM, false);
        bo::span({ cx - 2.2f, 4.0f, hz + 0.8f }, { cx + 2.2f, 9.3f, hz + 2.2f }, FACE);
        bo::box({ cx, 9.45f, hz + 1.6f }, { 4.6f, 0.3f, 1.4f }, GOLDM, false);       // 이마 띠
        bo::box({ cx, 9.9f, hz + 2.1f }, { 0.5f, 1.1f, 0.4f }, GOLDM, false);        // 코브라
        for (float sx : { -1.0f, 1.0f }) {
            bo::box({ cx + sx * 1.0f, 7.6f, hz + 2.22f }, { 1.2f, 0.5f, 0.06f }, DARK, false);
            bo::box({ cx + sx * 1.0f, 7.6f, hz + 2.26f }, { 0.4f, 0.3f, 0.05f }, REDG, false);
            bo::box({ cx + sx * 1.0f, 8.15f, hz + 2.24f }, { 1.3f, 0.15f, 0.05f }, DARK, false);
        }
        bo::box({ cx, 6.6f, hz + 2.45f }, { 0.7f, 1.4f, 0.5f }, FACE, false);
        bo::box({ cx, 5.2f, hz + 2.22f }, { 1.5f, 0.3f, 0.06f }, M({ 0.45f, 0.10f, 0.08f }, -1), false);
        bo::span({ cx - 0.5f, 1.7f, hz + 1.4f }, { cx + 0.5f, 4.0f, hz + 2.0f }, GOLDM, false);   // 턱수염
        headB1 = localBoxes.size();
        bo::box({ cx, 1.85f, ZB + 4.6f }, { 6.0f, 0.15f, 0.15f }, REDG, false);                 // 밑에서 비추는 빨간 띠
        // 금 화로 둘 + 자칼 석상 둘
        for (float sx : { -1.0f, 1.0f }) {
            float x = cx + sx * 6.2f;
            col(x, ZB + 4.0f, 1.0f, 2.6f, 0.5f, GOLDM);
            bo::box({ x, 2.8f, ZB + 4.0f }, { 1.4f, 0.4f, 1.4f }, GOLDM, false);
            bo::box({ x, 3.3f, ZB + 4.0f }, { 0.9f, 0.7f, 0.9f }, FIRE, false);
            float jx = cx + sx * 10.5f, jz = ZB + 2.5f;
            bo::box({ jx, 1.0f, jz }, { 2.0f, 2.0f, 3.0f }, SANDD);
            bo::box({ jx, 3.2f, jz - 0.3f }, { 1.4f, 2.4f, 1.6f }, DARK);
            bo::box({ jx, 4.0f, jz + 0.5f }, { 1.6f, 0.4f, 0.4f }, GOLDM, false);
            bo::box({ jx, 4.9f, jz + 0.1f }, { 0.9f, 1.0f, 1.0f }, DARK, false);
            bo::box({ jx, 4.8f, jz + 0.9f }, { 0.5f, 0.45f, 0.8f }, DARK, false);
            for (float ex : { -0.3f, 0.3f }) bo::box({ jx + ex, 5.7f, jz }, { 0.2f, 0.8f, 0.3f }, DARK, false);
        }
        bo::light({ cx, 6.0f, -47.0f }, { 1.0f, 0.25f, 0.2f }, 24.0f);
        bo::light({ cx, 4.0f, -51.0f }, { 1.0f, 0.6f, 0.3f }, 10.0f);
    }
    zoneXf(zb, zl, 1.0f, -1.0f);
    swapStatic(MD_PHARAOH, headB0, headB1, { 94.0f, 2.4f, 53.6f }, PI);     // 남쪽으로 뒤집혀 얼굴이 -z
    zb = localBoxes.size(); zl = localLights.size();
    // 정글 바위산 = 신밧드의 모험 보트 (지은 자리 남동 → 북서, 지도 6번: 스페인 마을 옆). 들어간다. 바깥은 울퉁불퉁 이끼 바위산·폭포·연못, 안은 물길 따라 세 장면 (참고 c059·c065·c067·c069):
    //   보라·파랑 바위 동굴의 금빛 전사상과 항아리, 아라비아 궁전 벽 (분홍·청록·초록 뾰족 창) + 격자 난간, 벽돌 아치 천장 + 샹들리에 등불. 보트는 draw
    {
        const float X0 = 76.0f, X1 = 112.0f, ZF = 40.0f, ZB = 56.0f, H = 12.0f;
        const Material ROCK = PT(M({ 0.50f, 0.44f, 0.40f }, TEX_CONCRETE, 3.0f), 11), ROCKD = PT(M({ 0.30f, 0.26f, 0.30f }, TEX_CONCRETE, 3.0f), 11), MOSS = PT(M({ 0.30f, 0.50f, 0.28f }, TEX_CONCRETE, 2.0f), 8);
        const Material WATER = PT(bo::mat({ 0.15f, 0.35f, 0.55f }, TEX_GLASS, 4.0f, 0.8f, 64.0f), 9), BRICK = M({ 0.42f, 0.30f, 0.32f }, TEX_TILE, 1.5f);
        const Material GOLDM = bo::metal({ 0.85f, 0.58f, 0.18f }), CLAY = M({ 0.72f, 0.45f, 0.28f }, TEX_TILE), TEAL = M({ 0.20f, 0.55f, 0.55f }, TEX_PANEL);
        const Material PURG = bo::glow({ 0.40f, 0.15f, 0.70f }, 0.35f), BLUG = bo::glow({ 0.12f, 0.30f, 0.75f }, 0.35f), REDG = bo::glow({ 1.0f, 0.20f, 0.12f }, 0.9f);
        const Material LAMPG = bo::glow({ 1.0f, 0.85f, 0.55f }, 1.6f), AMBER = bo::glow({ 1.0f, 0.55f, 0.25f }, 0.5f), DARKW = M({ 0.18f, 0.12f, 0.10f }, TEX_PANEL);
        // 껍데기: 벽 (앞 가운데 동굴 입구 8 x 7.5) + 지붕 + 위 계단 바위산
        bo::span({ X0, 0.0f, ZB - 1.0f }, { X1, H, ZB }, ROCK);
        bo::span({ X0, 0.0f, ZF }, { X0 + 1.0f, H, ZB }, ROCK);
        bo::span({ X1 - 1.0f, 0.0f, ZF }, { X1, H, ZB }, ROCK);
        bo::span({ X0, 0.0f, ZF }, { 86.0f, H, ZF + 1.0f }, ROCK);
        bo::span({ 94.0f, 0.0f, ZF }, { X1, H, ZF + 1.0f }, ROCK);
        bo::span({ 86.0f, 7.5f, ZF }, { 94.0f, H, ZF + 1.0f }, ROCK);
        bo::span({ X0, H, ZF }, { X1, H + 1.0f, ZB }, ROCK);
        for (int j = 0; j < 4; ++j)
            bo::span({ X0 + 2.0f + j * 3.0f + (j & 1) * 2.0f, H + 1.0f + j * 2.0f, ZF + 1.0f + j * 1.5f }, { X1 - 3.0f - j * 3.0f, H + 3.0f + j * 2.0f, ZB - 1.0f - j * 1.0f }, (j & 1) ? MOSS : ROCK);
        for (int i = 0; i < 11; ++i) {        // 앞벽 바위 덩이 (입구·폭포 자리 빼고)
            float x = X0 + 1.5f + i * 3.3f, h = 4.0f + fmodf(i * 5.3f, 7.0f);
            if ((x > 84.0f && x < 96.0f) || (x > 97.0f && x < 104.0f)) continue;
            bo::box({ x, h * 0.5f, ZF - 0.6f }, { 2.6f + fmodf(i * 1.7f, 1.5f), h, 1.4f }, (i & 1) ? MOSS : ROCK);
        }
        bo::span({ 85.0f, 7.0f, ZF - 0.8f }, { 95.0f, 8.5f, ZF }, ROCK);       // 입구 위 바위 처마
        bo::span({ 99.0f, 0.3f, ZF - 1.0f }, { 102.0f, H + 1.0f, ZF - 0.8f }, bo::glow({ 0.6f, 0.85f, 1.0f }, 0.8f), false);   // 폭포
        bo::span({ 96.0f, 0.0f, ZF - 3.5f }, { 106.0f, 0.35f, ZF - 0.8f }, WATER, false);                                  // 연못
        tree(84.0f, 38.5f, 9.0f); tree(108.0f, 37.0f, 8.0f);      // 옮긴 뒤 코스터 (x -80, z -34) 를 비킨다
        // 안: 바닥, 걷는 길 (앞), 물길 (가운데, 보트), 장면 단 (뒤, 1.2m) + 격자 난간
        bo::span({ X0 + 1.0f, 0.0f, ZF + 1.0f }, { X1 - 1.0f, 0.2f, ZB - 1.0f }, ROCKD);
        bo::span({ X0 + 1.0f, 0.2f, ZB - 1.02f }, { X1 - 1.0f, H, ZB - 1.0f }, ROCKD, false);      // 안벽은 어두운 바위
        bo::span({ X0 + 1.0f, 0.2f, ZF + 1.0f }, { X0 + 1.02f, H, ZB - 1.0f }, ROCKD, false);
        bo::span({ X1 - 1.02f, 0.2f, ZF + 1.0f }, { X1 - 1.0f, H, ZB - 1.0f }, ROCKD, false);
        bo::span({ X0 + 1.0f, 0.2f, ZF + 1.0f }, { 86.0f, H, ZF + 1.02f }, ROCKD, false);
        bo::span({ 94.0f, 0.2f, ZF + 1.0f }, { X1 - 1.0f, H, ZF + 1.02f }, ROCKD, false);
        bo::span({ X0 + 1.0f, H - 0.02f, ZF + 1.0f }, { X1 - 1.0f, H, ZB - 1.0f }, ROCKD, false);
        bo::span({ X0 + 1.0f, 0.2f, 43.5f }, { X1 - 1.0f, 0.45f, 48.0f }, WATER, false);
        bo::span({ X0 + 1.0f, 0.2f, 43.3f }, { X1 - 1.0f, 0.6f, 43.5f }, ROCKD, false);
        bo::span({ X0 + 1.0f, 0.2f, 48.0f }, { X1 - 1.0f, 1.4f, ZB - 1.0f }, ROCKD);
        for (float x = X0 + 1.3f; x < X1 - 1.0f; x += 0.5f) bo::box({ x, 1.85f, 48.2f }, { 0.12f, 0.9f, 0.12f }, DARKW, false);
        bo::span({ X0 + 1.0f, 1.5f, 48.33f }, { X1 - 1.0f, 2.2f, 48.38f }, AMBER, false);
        bo::span({ X0 + 1.0f, 2.3f, 48.1f }, { X1 - 1.0f, 2.45f, 48.3f }, DARKW, false);
        // 장면 A (x 77~88): 보라·파랑 빛 바위 동굴 + 종유석 + 금빛 전사상 (쌍칼, 터번, 뒤 방패) + 항아리
        for (int i = 0; i < 16; ++i) {
            float sz = 1.8f + fmodf(i * 1.7f, 2.0f), x = 77.8f + fmodf(i * 4.7f, 10.0f), y = 1.4f + fmodf(i * 2.9f, 9.5f), z = ZB - 1.0f - sz * 0.4f;
            bo::box({ x, y, z }, { sz, sz, sz * 0.8f }, i & 1 ? ROCK : ROCKD, false);
            if (i % 3 != 2) bo::box({ x, y, z - sz * 0.4f - 0.02f }, { sz * 0.7f, sz * 0.6f, 0.04f }, i % 3 == 0 ? PURG : BLUG, false);
        }
        for (int i = 0; i < 40; ++i) {
            float x = X0 + 2.0f + fmodf(i * 3.7f, 24.0f), z = ZF + 2.0f + fmodf(i * 2.3f, 13.0f), len = 0.8f + fmodf(i * 1.9f, 3.0f);
            bo::box({ x, H - len * 0.5f, z }, { 0.6f, len, 0.6f }, ROCKD, false);
        }
        bo::box({ 82.5f, 1.7f, 52.0f }, { 3.0f, 0.6f, 2.4f }, CLAY);
        for (float lx : { -0.45f, 0.45f }) bo::box({ 82.5f + lx, 2.9f, 52.0f }, { 0.45f, 1.8f, 0.5f }, GOLDM, false);
        bo::box({ 82.5f, 4.6f, 52.0f }, { 1.3f, 1.8f, 0.8f }, GOLDM, false);
        bo::box({ 82.5f, 5.9f, 52.0f }, { 0.7f, 0.75f, 0.7f }, GOLDM, false);
        bo::box({ 82.5f, 6.45f, 52.0f }, { 0.95f, 0.55f, 0.95f }, M({ 0.95f, 0.92f, 0.85f }, -1), false);
        for (float sx : { -1.0f, 1.0f }) {
            beam({ 82.5f + sx * 0.75f, 5.2f, 52.0f }, { 82.5f + sx * 1.9f, 6.6f, 52.3f }, 0.35f, GOLDM, false);
            beam({ 82.5f + sx * 1.9f, 6.6f, 52.3f }, { 82.5f + sx * 2.5f, 8.2f, 52.6f }, 0.15f, bo::metal({ 0.85f, 0.85f, 0.9f }), false);
        }
        bo::box({ 82.5f, 4.5f, 53.3f }, { 2.4f, 2.4f, 0.15f }, bo::metal({ 0.70f, 0.45f, 0.25f }), false);
        for (int i = 0; i < 7; ++i) {
            float h = 0.6f + fmodf(i * 0.37f, 0.6f), x = 78.0f + i * 1.4f + (i > 2 ? 2.5f : 0.0f), z = 49.5f + fmodf(i * 1.1f, 2.0f);
            bo::box({ x, 1.4f + h * 0.5f, z }, { 0.7f, h, 0.7f }, CLAY, false);
            bo::box({ x, 1.4f + h + 0.15f, z }, { 0.35f, 0.3f, 0.35f }, CLAY, false);
        }
        // 장면 B (x 89~101): 아라비아 궁전 벽돌 벽 + 뾰족 아치 창 셋 (빛나는 색 창살) + 청록 기둥 + 등 + 보물 상자 + 사람
        bo::span({ 89.0f, 1.4f, ZB - 2.0f }, { 101.0f, H, ZB - 1.0f }, BRICK);
        const Material WIN[3] = { bo::glow({ 1.0f, 0.45f, 0.75f }, 0.9f), bo::glow({ 0.30f, 0.90f, 0.85f }, 0.9f), bo::glow({ 0.55f, 0.95f, 0.40f }, 0.9f) };
        for (int w = 0; w < 3; ++w) {
            float x = 92.0f + w * 3.5f, z = ZB - 2.05f;
            static const float AW[4] = { 1.6f, 1.1f, 0.6f, 0.2f };
            bo::box({ x, 5.25f, z }, { 2.4f, 3.9f, 0.1f }, GOLDM, false);
            bo::box({ x, 5.25f, z - 0.05f }, { 2.0f, 3.5f, 0.1f }, WIN[w], false);
            for (int k = 0; k < 4; ++k) {
                bo::box({ x, 7.2f + k * 0.4f, z }, { AW[k] + 0.4f, 0.4f, 0.1f }, GOLDM, false);
                bo::box({ x, 7.2f + k * 0.4f, z - 0.05f }, { AW[k], 0.4f, 0.1f }, WIN[w], false);
            }
            for (float dx : { -0.5f, 0.0f, 0.5f }) bo::box({ x + dx, 5.8f, z - 0.12f }, { 0.06f, 4.6f, 0.05f }, DARKW, false);
            for (float y : { 4.3f, 5.6f, 6.9f }) bo::box({ x, y, z - 0.12f }, { 2.0f, 0.06f, 0.05f }, DARKW, false);
        }
        for (float x : { 90.25f, 93.75f, 97.25f, 100.25f }) {
            col(x, ZB - 2.4f, 1.4f, 9.0f, 0.6f, TEAL);
            bo::box({ x, 9.2f, ZB - 2.4f }, { 0.9f, 0.4f, 0.9f }, GOLDM, false);
        }
        bo::span({ 89.0f, H - 1.0f, 49.0f }, { 101.0f, H - 0.4f, 49.8f }, DARKW, false);   // 천장 보
        bo::box({ 95.5f, 9.8f, 51.0f }, { 0.05f, 2.4f, 0.05f }, RAILM, false);
        bo::box({ 95.5f, 8.3f, 51.0f }, { 0.6f, 0.9f, 0.6f }, GOLDM, false);
        bo::box({ 95.5f, 8.3f, 51.0f }, { 0.45f, 0.6f, 0.65f }, LAMPG, false);
        bo::box({ 94.0f, 1.9f, 51.0f }, { 1.6f, 1.0f, 1.0f }, DARKW);
        bo::box({ 94.0f, 2.45f, 51.0f }, { 1.7f, 0.15f, 1.1f }, GOLDM, false);
        bo::box({ 94.0f, 2.6f, 51.0f }, { 1.2f, 0.3f, 0.7f }, GOLDM, false);
        static const glm::vec3 ROBE[3] = { { 0.70f, 0.15f, 0.25f }, { 0.20f, 0.35f, 0.75f }, { 0.90f, 0.80f, 0.40f } };
        for (int i = 0; i < 3; ++i) {
            float x = 91.5f + i * 3.6f, z = 52.5f;
            bo::box({ x, 2.0f, z }, { 0.6f, 1.2f, 0.4f }, DARKW, false);
            bo::box({ x, 3.2f, z }, { 0.85f, 1.3f, 0.5f }, M(ROBE[i], -1), false);
            bo::box({ x, 4.1f, z }, { 0.45f, 0.5f, 0.45f }, M({ 0.80f, 0.60f, 0.45f }, -1), false);
            bo::box({ x, 4.45f, z }, { 0.6f, 0.3f, 0.6f }, M(ROBE[(i + 1) % 3], -1), false);
        }
        // 장면 C (x 101~111): 벽돌 아치 천장 (물길 위) + 빨간 빛 띠 + 샹들리에 등불 둘
        for (float x = 102.0f; x < 111.0f; x += 1.8f)
            for (int k = 0; k <= 10; ++k) {
                float a = PI * k / 10.0f;
                bo::box({ x, 7.0f + sinf(a) * 4.5f, 48.0f + cosf(a) * 7.0f }, { 1.8f, 0.7f, 1.6f }, BRICK, false);
            }
        for (int k = 0; k <= 10; ++k) {
            float a = PI * k / 10.0f;
            bo::box({ 101.05f, 6.5f + sinf(a) * 4.5f, 48.0f + cosf(a) * 7.0f }, { 0.1f, 0.35f, 1.6f }, REDG, false);
        }
        for (glm::vec2 c : { glm::vec2(104.5f, 45.5f), glm::vec2(108.5f, 50.5f) }) {
            bo::box({ c.x, 10.3f, c.y }, { 0.06f, 1.4f, 0.06f }, RAILM, false);
            bo::box({ c.x, 9.5f, c.y }, { 1.8f, 0.12f, 1.8f }, DARKW, false);
            for (int k = 0; k < 4; ++k) {
                glm::vec2 o = glm::vec2(cosf(PI * 0.5f * k), sinf(PI * 0.5f * k)) * 0.75f;
                bo::box({ c.x + o.x, 9.0f, c.y + o.y }, { 0.4f, 0.65f, 0.4f }, LAMPG, false);
                bo::box({ c.x + o.x, 9.4f, c.y + o.y }, { 0.5f, 0.12f, 0.5f }, DARKW, false);
            }
        }
        bo::light({ 82.5f, 6.0f, 49.0f }, { 0.6f, 0.35f, 1.0f }, 16.0f);
        bo::light({ 95.5f, 6.0f, 49.0f }, { 1.0f, 0.5f, 0.7f }, 14.0f);
        bo::light({ 106.5f, 7.0f, 47.0f }, { 1.0f, 0.75f, 0.45f }, 14.0f);
    }
    zoneXf(zb, zl, -1.0f, -1.0f, 0.0f, 2.0f);     // 뒤 (z -54) 는 회랑 계단 (z -57~-54) 앞
    zb = localBoxes.size(); zl = localLights.size();
    // 장난감·사탕 나라 다크라이드 (지은 자리 북서 → 북동, 지도: 어린이 구역 키즈토리아·언더씨킹덤 자리) (들어간다, 참고 c055~c058·c066·c070~c074·c078·c079)
    //   바깥: 분홍 장난감 상자 건물, 입구 무지개 네온 고리 터널, 양옆 큰 사탕 지팡이, 지붕 선물 상자·막대사탕 간판
    //   안 (어두운 남보라): 초록 카펫 위 장난감 기차 네모 길, 빛나는 공 풀장 + 천장 큰 빛 공, 네온 꼬마 회전목마, 네온 관람차,
    //       장난감 선반 (곰 인형·선물 상자), 과자 집·막대사탕, 아이스크림, 천장 네온 줄
    {
        const float X0 = -111.0f, X1 = -75.0f, ZB = -53.5f, ZF = -40.0f, H = 10.0f, cx = -93.0f;
        const Material PINK = M({ 0.95f, 0.62f, 0.75f }, TEX_PANEL), MINT = M({ 0.55f, 0.88f, 0.78f }, TEX_PANEL), WHITE2 = M({ 0.98f, 0.96f, 0.94f }, -1);
        const Material NIGHTP = M({ 0.16f, 0.10f, 0.28f }, TEX_PANEL), CARPET = M({ 0.20f, 0.50f, 0.25f }, TEX_CONCRETE, 1.5f), CANER = M({ 0.90f, 0.12f, 0.20f }, -1);
        const Material DARKE = M({ 0.05f, 0.04f, 0.04f }, -1), GING = M({ 0.62f, 0.38f, 0.20f }, TEX_TILE, 1.5f), GOLDM = bo::metal({ 0.92f, 0.74f, 0.32f });
        static const glm::vec3 NEON[6] = { { 1.0f, 0.2f, 0.3f }, { 1.0f, 0.6f, 0.1f }, { 1.0f, 0.95f, 0.3f }, { 0.3f, 1.0f, 0.4f }, { 0.2f, 0.7f, 1.0f }, { 0.8f, 0.3f, 1.0f } };
        auto neon = [](int k, float e) { return bo::glow(NEON[((k % 6) + 6) % 6], e); };
        // 껍데기 (앞 가운데 문 6 x 6) + 안벽·천장 남보라
        bo::span({ X0, 0.0f, ZB }, { X1, 0.2f, ZF }, CARPET);
        bo::span({ X0, 0.0f, ZB }, { X1, H, ZB + 0.8f }, PINK);
        bo::span({ X0, 0.0f, ZB }, { X0 + 0.8f, H, ZF }, PINK);
        bo::span({ X1 - 0.8f, 0.0f, ZB }, { X1, H, ZF }, PINK);
        bo::span({ X0, 0.0f, ZF - 0.8f }, { cx - 3.0f, H, ZF }, PINK);
        bo::span({ cx + 3.0f, 0.0f, ZF - 0.8f }, { X1, H, ZF }, PINK);
        bo::span({ cx - 3.0f, 6.0f, ZF - 0.8f }, { cx + 3.0f, H, ZF }, PINK);
        bo::span({ X0 - 0.4f, H, ZB }, { X1 + 0.4f, H + 0.8f, ZF + 0.4f }, WHITE2);
        bo::span({ X0 + 0.8f, 0.2f, ZB + 0.8f }, { X1 - 0.8f, H, ZB + 0.82f }, NIGHTP, false);
        bo::span({ X0 + 0.8f, 0.2f, ZB + 0.8f }, { X0 + 0.82f, H, ZF - 0.8f }, NIGHTP, false);
        bo::span({ X1 - 0.82f, 0.2f, ZB + 0.8f }, { X1 - 0.8f, H, ZF - 0.8f }, NIGHTP, false);
        bo::span({ X0 + 0.8f, 0.2f, ZF - 0.82f }, { cx - 3.0f, H, ZF - 0.8f }, NIGHTP, false);
        bo::span({ cx + 3.0f, 0.2f, ZF - 0.82f }, { X1 - 0.8f, H, ZF - 0.8f }, NIGHTP, false);
        bo::span({ X0 + 0.8f, H - 0.02f, ZB + 0.8f }, { X1 - 0.8f, H, ZF - 0.8f }, NIGHTP, false);
        // 바깥 꾸밈: 민트 띠, 처마 물결 (민트·흰), 지붕 선물 상자 셋, 막대사탕 간판
        bo::span({ X0, 3.0f, ZF }, { cx - 3.0f, 3.8f, ZF + 0.1f }, MINT, false);
        bo::span({ cx + 3.0f, 3.0f, ZF }, { X1, 3.8f, ZF + 0.1f }, MINT, false);
        for (int i = 0; i < 24; ++i) bo::box({ X0 + 0.75f + i * 1.5f, H - 0.4f, ZF + 0.15f }, { 1.1f, 0.8f, 0.3f }, (i & 1) ? MINT : WHITE2, false);
        auto gift = [&](glm::vec3 c, float sz, int k, bool solid) {     // c = 바닥 가운데, 리본 십자 + 매듭
            static const glm::vec3 GC[4] = { { 0.30f, 0.60f, 0.95f }, { 0.98f, 0.80f, 0.25f }, { 0.60f, 0.35f, 0.85f }, { 0.40f, 0.85f, 0.55f } };
            glm::vec3 m = c + glm::vec3(0.0f, sz * 0.5f, 0.0f);
            bo::box(m, glm::vec3(sz), M(GC[k % 4], -1), solid);
            bo::box(m, { sz * 0.2f, sz + 0.04f, sz + 0.04f }, CANER, false);
            bo::box(m, { sz + 0.04f, sz + 0.04f, sz * 0.2f }, CANER, false);
            bo::box(c + glm::vec3(0.0f, sz + sz * 0.1f, 0.0f), { sz * 0.5f, sz * 0.2f, sz * 0.2f }, CANER, false);
        };
        gift({ -105.0f, H + 0.8f, -47.0f }, 5.0f, 0, true); gift({ -83.0f, H + 0.8f, -48.0f }, 4.0f, 1, true); gift({ -99.0f, H + 0.8f, -50.0f }, 3.0f, 2, true);
        col(cx, -41.0f, H + 0.8f, H + 5.0f, 0.3f, WHITE2);
        for (int k = 0; k < 5; ++k) bo::box({ cx, H + 7.0f, -41.0f + k * 0.03f }, { 5.0f - k, 5.0f - k, 0.3f }, (k & 1) ? WHITE2 : M(NEON[k], -1), false);
        // 입구 네온 고리 터널 (c057·c079): 무지개 고리 다섯
        for (int k = 0; k < 5; ++k) {
            float z = ZF + 0.5f + k * 0.8f, r = 3.6f + k * 0.12f;
            const Material n = neon(k, 1.4f);
            for (int a = 0; a <= 16; ++a) {
                float t = -0.72f + (PI + 1.44f) * a / 16.0f;
                bo::box({ cx + cosf(t) * r, 2.6f + sinf(t) * r, z }, { 0.45f, 0.45f, 0.18f }, n, false);
            }
        }
        // 사탕 지팡이 (빨강·흰 줄 + 꼭대기 갈고리, dir 쪽으로 굽음)
        auto cane = [&](float x, float z, float h, float dir) {
            for (int i = 0; i * 0.6f < h; ++i) bo::box({ x, i * 0.6f + 0.3f, z }, { 0.8f, 0.6f, 0.8f }, (i & 1) ? WHITE2 : CANER);
            for (int k = 1; k <= 8; ++k) {
                float a = PI * k / 8.0f;
                bo::box({ x + dir * (1.4f - cosf(a) * 1.4f), h + sinf(a) * 1.4f, z }, { 0.8f, 0.8f, 0.8f }, (k & 1) ? WHITE2 : CANER, false);
            }
            bo::box({ x + dir * 2.8f, h - 0.5f, z }, { 0.8f, 0.8f, 0.8f }, CANER, false);
        };
        cane(cx - 5.5f, ZF + 1.5f, 8.0f, -1.0f); cane(cx + 5.5f, ZF + 1.5f, 8.0f, 1.0f);
        cane(cx - 5.5f, ZB + 2.0f, 6.0f, 1.0f); cane(cx + 5.5f, ZB + 2.0f, 6.0f, -1.0f);
        // 장난감 기차 네모 길: 레일 둘 + 침목 (기차는 draw)
        const Material TIE = M({ 0.45f, 0.28f, 0.16f }, TEX_PANEL);
        for (float o : { -0.5f, 0.5f }) {
            for (float z : { TOY_Z0, TOY_Z1 }) bo::span({ TOY_X0 - 0.5f, 0.2f, z + o - 0.06f }, { TOY_X1 + 0.5f, 0.32f, z + o + 0.06f }, RAILM, false);
            for (float x : { TOY_X0, TOY_X1 }) bo::span({ x + o - 0.06f, 0.2f, TOY_Z0 - 0.5f }, { x + o + 0.06f, 0.32f, TOY_Z1 + 0.5f }, RAILM, false);
        }
        for (float x = TOY_X0; x <= TOY_X1 + 0.1f; x += 1.0f)
            for (float z : { TOY_Z0, TOY_Z1 }) bo::box({ x, 0.23f, z }, { 0.25f, 0.06f, 1.5f }, TIE, false);
        // 빛나는 공 풀장 (c074) + 천장에 매달린 큰 빛 공
        bo::span({ -106.0f, 0.2f, -49.5f }, { -97.0f, 0.8f, -49.2f }, PINK);
        bo::span({ -106.0f, 0.2f, -44.3f }, { -97.0f, 0.8f, -44.0f }, PINK);
        bo::span({ -106.0f, 0.2f, -49.5f }, { -105.7f, 0.8f, -44.0f }, PINK);
        bo::span({ -97.3f, 0.2f, -49.5f }, { -97.0f, 0.8f, -44.0f }, PINK);
        for (int i = 0; i < 17; ++i)
            for (int j = 0; j < 10; ++j) {
                int k = (i * 5 + j * 3 + (i * j) % 4) % 6;
                bo::box({ -105.5f + i * 0.5f, 0.45f + ((i + j) & 1) * 0.2f, -49.0f + j * 0.5f }, { 0.45f, 0.45f, 0.45f }, neon(k, 0.8f), false);
            }
        for (int i = 0; i < 9; ++i) {
            float sz = 0.9f + fmodf(i * 0.53f, 0.9f), x = -105.0f + fmodf(i * 3.3f, 8.0f), z = -48.8f + fmodf(i * 1.9f, 4.5f), y = 6.2f + fmodf(i * 1.3f, 2.5f);
            bo::box({ x, y, z }, glm::vec3(sz), neon(i, 0.9f), false);
            bo::box({ x, (y + H) * 0.5f, z }, { 0.04f, H - y, 0.04f }, WHITE2, false);
        }
        // 네온 꼬마 회전목마 (c055·c070): 받침·기둥·지붕은 여기, 말은 draw 에서 돈다
        {
            const float px = TOY_CAR.x, pz = TOY_CAR.y;
            bo::box({ px, 0.45f, pz }, { 5.0f, 0.5f, 5.0f }, WHITE2);
            bo::box({ px, 0.75f, pz }, { 5.2f, 0.1f, 5.2f }, neon(0, 1.0f), false);
            col(px, pz, 0.7f, 4.6f, 0.4f, GOLDM);
            bo::box({ px, 4.6f, pz }, { 5.4f, 0.4f, 5.4f }, PINK, false);
            bo::box({ px, 5.1f, pz }, { 3.6f, 0.6f, 3.6f }, WHITE2, false);
            bo::box({ px, 5.6f, pz }, { 1.8f, 0.6f, 1.8f }, PINK, false);
            for (int k = 0; k < 8; ++k) {          // 지붕 네온 살 (청록·분홍 번갈아)
                float a = PI * 0.25f * k;
                bo::box({ px + cosf(a) * 1.8f, 4.35f, pz + sinf(a) * 1.8f }, { 0.12f + fabsf(cosf(a)) * 3.2f, 0.1f, 0.12f + fabsf(sinf(a)) * 3.2f }, neon(k & 1 ? 4 : 0, 1.5f), false);
            }
            bo::box({ px, 6.1f, pz }, { 0.5f, 0.5f, 0.5f }, neon(2, 2.0f), false);
        }
        // 과자 집 (c058): 생강빵 벽, 분홍 계단 지붕, 흰 크림 처마, 젤리 사탕, 막대사탕 둘
        {
            const float hx0 = -85.0f, hx1 = -79.6f, hz0 = -49.3f, hz1 = -44.2f;
            bo::span({ hx0, 0.2f, hz0 }, { hx1, 3.6f, hz1 }, GING);
            for (int j = 0; j < 4; ++j)
                bo::span({ hx0 - 0.3f + j * 0.7f, 3.6f + j * 0.7f, hz0 - 0.3f }, { hx1 + 0.3f - j * 0.7f, 4.3f + j * 0.7f, hz1 + 0.3f }, j & 1 ? WHITE2 : PINK, false);
            for (int i = 0; i < 7; ++i) bo::box({ hx0 + 0.4f + i * 0.8f, 3.5f, hz1 + 0.35f }, { 0.5f, 0.5f, 0.3f }, WHITE2, false);
            bo::span({ -83.0f, 0.2f, hz1 }, { -81.6f, 2.4f, hz1 + 0.08f }, M({ 0.98f, 0.55f, 0.70f }, -1), false);
            for (int i = 0; i < 6; ++i) bo::box({ hx0 + 0.6f + i * 0.9f, 4.65f + (i % 2) * 0.7f - (i > 2 ? (i - 3) * 0.6f : 0.0f), hz1 + 0.1f }, { 0.4f, 0.4f, 0.4f }, neon(i, 0.7f), false);
            for (float x : { hx0 - 0.9f, hx1 + 0.3f }) {
                bo::box({ x, 1.4f, hz1 + 0.6f }, { 0.1f, 2.4f, 0.1f }, WHITE2, false);
                for (int k = 0; k < 3; ++k) bo::box({ x, 3.0f, hz1 + 0.6f + k * 0.02f }, { 1.4f - k * 0.4f, 1.4f - k * 0.4f, 0.12f }, (k & 1) ? WHITE2 : M(NEON[(k + (x > -82.0f)) % 6], -1), false);
            }
        }
        // 뒷벽: 장난감 선반 (곰 인형·선물 상자), 네온 관람차 받침 (바퀴는 draw), 아이스크림 셋
        auto bear = [&](glm::vec3 c, float sz, const Material& m) {     // c = 발 밑 가운데, 얼굴은 +z
            bo::box(c + glm::vec3(0.0f, sz * 0.45f, 0.0f), glm::vec3(sz * 0.8f, sz * 0.9f, sz * 0.6f), m, false);
            bo::box(c + glm::vec3(0.0f, sz * 1.2f, 0.0f), glm::vec3(sz * 0.7f), m, false);
            for (float ex : { -0.3f, 0.3f }) bo::box(c + glm::vec3(ex * sz, sz * 1.6f, 0.0f), glm::vec3(sz * 0.25f), m, false);
            bo::box(c + glm::vec3(0.0f, sz * 1.1f, sz * 0.38f), glm::vec3(sz * 0.3f, sz * 0.22f, sz * 0.12f), WHITE2, false);
            for (float ex : { -0.15f, 0.15f }) bo::box(c + glm::vec3(ex * sz, sz * 1.3f, sz * 0.36f), glm::vec3(sz * 0.08f), DARKE, false);
            for (float ex : { -0.45f, 0.45f }) bo::box(c + glm::vec3(ex * sz, sz * 0.55f, sz * 0.1f), glm::vec3(sz * 0.25f, sz * 0.5f, sz * 0.25f), m, false);
        };
        const Material BEARS[3] = { M({ 0.95f, 0.70f, 0.78f }, -1), M({ 0.80f, 0.60f, 0.42f }, -1), M({ 0.97f, 0.95f, 0.92f }, -1) };
        for (float y : { 0.2f, 2.0f, 3.8f, 5.6f }) bo::span({ -110.2f, y, ZB + 0.8f }, { -99.5f, y + 0.15f, ZB + 2.4f }, WHITE2, y < 0.5f);
        for (float x : { -110.2f, -99.6f }) bo::span({ x, 0.2f, ZB + 0.8f }, { x + 0.15f, 5.75f, ZB + 2.4f }, WHITE2, false);
        for (int l = 0; l < 3; ++l)
            for (int i = 0; i < 6; ++i) {
                glm::vec3 c(-109.3f + i * 1.75f, 0.35f + l * 1.8f, ZB + 1.6f);
                if ((i + l) & 1) gift(c, 0.9f - 0.15f * (i % 2), i + l, false);
                else bear(c, 0.9f, BEARS[(i + l) % 3]);
            }
        bear({ -108.6f, 0.2f, -41.8f }, 2.0f, BEARS[0]);                  // 입구 옆 큰 분홍 곰 (c055·c078)
        bear({ -77.6f, 0.2f, -41.8f }, 1.6f, BEARS[2]);
        for (float sx : { -1.0f, 1.0f }) beam({ TOY_WHEEL.x + sx * 2.6f, 0.2f, TOY_WHEEL.z }, { TOY_WHEEL.x, TOY_WHEEL.y, TOY_WHEEL.z }, 0.35f, GOLDM, false);
        for (int i = 0; i < 3; ++i) {         // 아이스크림 콘 (와플 콘 + 세 덩이)
            float x = -86.0f + i * 3.6f, z = ZB + 2.0f;
            for (int k = 0; k < 4; ++k) bo::box({ x, 0.6f + k * 0.5f, z }, { 0.4f + k * 0.3f, 0.5f, 0.4f + k * 0.3f }, GING, k == 0);
            for (int k = 0; k < 3; ++k) bo::box({ x, 2.7f + k * 0.9f, z }, glm::vec3(1.6f - k * 0.35f), M(NEON[(i + k * 2) % 6] * 0.5f + 0.5f, -1), false);
            bo::box({ x, 5.25f, z }, { 0.35f, 0.35f, 0.35f }, CANER, false);
        }
        // 천장 네온 줄 (c073): 무지개 줄 x 방향, 뒷벽 관람차 둘레 네온 틀
        for (int k = 0; k < 6; ++k) bo::span({ X0 + 1.0f, H - 0.35f, -51.5f + k * 1.9f }, { X1 - 1.0f, H - 0.25f, -51.4f + k * 1.9f }, neon(k, 1.2f), false);
        for (float y : { 0.4f, 9.6f }) bo::span({ TOY_WHEEL.x - 4.6f, y, ZB + 0.85f }, { TOY_WHEEL.x + 4.6f, y + 0.12f, ZB + 0.9f }, neon(5, 1.5f), false);
        for (float x : { TOY_WHEEL.x - 4.6f, TOY_WHEEL.x + 4.48f }) bo::span({ x, 0.4f, ZB + 0.85f }, { x + 0.12f, 9.72f, ZB + 0.9f }, neon(5, 1.5f), false);
        bo::light({ cx, 6.0f, -47.0f }, { 1.0f, 0.45f, 0.85f }, 18.0f);
        bo::light({ -102.0f, 5.0f, -47.0f }, { 0.4f, 0.8f, 1.0f }, 14.0f);
    }
    zoneXf(zb, zl, -1.0f, 1.0f);
    zb = localBoxes.size();
    // 키디 범퍼카 (지도 17번, 동쪽). 바닥 + 낮은 울타리 (입구 +z) + 기둥 다섯 + 줄무늬 천막 + 전기 그물 천장 + 간판
    {
        const Material FLOORB = M({ 0.30f, 0.32f, 0.38f }, TEX_METAL), TENT = M({ 0.95f, 0.35f, 0.45f }, TEX_PANEL), TENT2 = M({ 0.98f, 0.96f, 0.92f }, TEX_PANEL);
        const Material BUMPER = M({ 0.15f, 0.15f, 0.18f }, -1), GRID = bo::metal({ 0.35f, 0.35f, 0.38f });
        const float x0 = BUMP_C.x - BUMP_H.x, x1 = BUMP_C.x + BUMP_H.x, z0 = BUMP_C.y - BUMP_H.y, z1 = BUMP_C.y + BUMP_H.y;
        bo::span({ x0, 0.0f, z0 }, { x1, 0.3f, z1 }, FLOORB);
        bo::span({ x0, 0.3f, z0 }, { x1, 0.9f, z0 + 0.4f }, BUMPER);
        bo::span({ x0, 0.3f, z0 }, { x0 + 0.4f, 0.9f, z1 }, BUMPER);
        bo::span({ x1 - 0.4f, 0.3f, z0 }, { x1, 0.9f, z1 }, BUMPER);
        bo::span({ x0, 0.3f, z1 - 0.4f }, { BUMP_C.x - 2.0f, 0.9f, z1 }, BUMPER);
        bo::span({ BUMP_C.x + 2.0f, 0.3f, z1 - 0.4f }, { x1, 0.9f, z1 }, BUMPER);
        for (float x : { x0, x1 }) for (float z : { z0, z1 }) col(x, z, 0.0f, 6.0f, 0.4f, RAILM);
        col(BUMP_C.x, z0, 0.0f, 6.0f, 0.4f, RAILM);      // 가운데 기둥은 뒤에만 (앞은 입구)
        for (int i = 0; i < 10; ++i) bo::span({ x0 + i * 2.0f, 6.0f, z0 - 0.5f }, { x0 + (i + 1) * 2.0f, 6.6f, z1 + 0.5f }, (i & 1) ? TENT2 : TENT, false);
        for (int i = 0; i < 10; ++i) bo::box({ x0 + 1.0f + i * 2.0f, 5.75f, z1 + 0.5f }, { 1.6f, 0.5f, 0.1f }, (i & 1) ? TENT : TENT2, false);   // 처마 술
        for (float x = x0 + 2.0f; x < x1; x += 2.0f) bo::span({ x - 0.03f, 5.6f, z0 }, { x + 0.03f, 5.66f, z1 }, GRID, false);
        for (float z = z0 + 2.0f; z < z1; z += 2.0f) bo::span({ x0, 5.6f, z - 0.03f }, { x1, 5.66f, z + 0.03f }, GRID, false);
        bo::box({ BUMP_C.x, 7.4f, z1 + 0.3f }, { 6.0f, 1.2f, 0.2f }, M({ 0.98f, 0.80f, 0.20f }, -1), false);
        for (int i = 0; i < 4; ++i) bo::box({ BUMP_C.x - 2.1f + i * 1.4f, 7.4f, z1 + 0.42f }, { 0.9f, 0.7f, 0.05f }, bo::glow(i & 1 ? glm::vec3(0.2f, 0.6f, 1.0f) : glm::vec3(1.0f, 0.25f, 0.3f), 1.2f), false);
        bo::light({ BUMP_C.x, 5.0f, BUMP_C.y }, { 1.0f, 0.6f, 0.75f }, 20.0f);
    }
    // 로티 트레인 (실제 지도 10번): 링크·무대를 감싸는 타원 레일 (58 x 40, 땅바닥) + 북쪽 승강장 (지붕·간판). 기차는 draw, 올라타기는 움직이는 상자
    {
        const int NL = 200;
        for (int i = 0; i < NL; ++i) {
            float u0 = 2.0f * PI * i / NL, u1 = 2.0f * PI * (i + 1) / NL;
            for (float o : { -0.55f, 0.55f }) {
                auto at = [&](float u) {
                    glm::vec2 n = glm::normalize(glm::vec2(LOT_B * cosf(u), LOT_A * sinf(u)));     // 타원 바깥 법선
                    return glm::vec3(LOT_A * cosf(u) + n.x * o, 0.1f, LOT_B * sinf(u) + n.y * o);
                };
                beam(at(u0), at(u1), 0.12f, RAILM, false);
            }
        }
        const Material PLAT = M({ 0.80f, 0.72f, 0.60f }, TEX_TILE), STRIPE_R = M({ 0.90f, 0.20f, 0.22f }, -1), STRIPE_W = M({ 0.98f, 0.96f, 0.92f }, -1);
        bo::span({ -7.0f, 0.0f, -43.6f }, { 7.0f, 0.5f, -41.2f }, PLAT);
        for (float x : { -6.5f, 6.5f }) col(x, -43.2f, 0.5f, 4.2f, 0.25f, RAILM);
        for (int i = 0; i < 7; ++i) bo::span({ -7.0f + i * 2.0f, 4.2f, -44.0f }, { -5.0f + i * 2.0f, 4.6f, -40.8f }, (i & 1) ? STRIPE_W : STRIPE_R, false);
        bo::box({ 0.0f, 5.3f, -42.4f }, { 6.0f, 1.0f, 0.2f }, M({ 0.98f, 0.80f, 0.25f }, -1), false);
        for (int i = 0; i < 5; ++i) bo::box({ -2.4f + i * 1.2f, 5.3f, -42.28f }, { 0.8f, 0.6f, 0.05f }, bo::glow(i & 1 ? glm::vec3(1.0f, 0.3f, 0.35f) : glm::vec3(0.3f, 0.7f, 1.0f), 1.2f), false);
    }
    // 남쪽: 후룸라이드 (실제 지도 8번, 공룡 사는 정글 물길). 경기장 모양 물길 + 바위 둑 + 가운데 정글 섬 (공룡) + 서쪽 바위산 굴·폭포 + 동쪽 타는 곳.
    //   코스터가 섬 위 5.4m 까지 내려오므로 섬 위 것은 4.5m 아래. 큰 목 긴 공룡은 동쪽 끝 밖 (코스터 길에서 떨어진 곳)
    {
        const Material ROCKF = PT(M({ 0.55f, 0.45f, 0.36f }, TEX_CONCRETE, 3.0f), 11), ROCKG = PT(M({ 0.40f, 0.34f, 0.28f }, TEX_CONCRETE, 3.0f), 11), MOSS = PT(M({ 0.30f, 0.50f, 0.28f }, TEX_CONCRETE, 2.0f), 8);
        const Material WATERF = PT(bo::mat({ 0.20f, 0.55f, 0.62f }, TEX_GLASS, 4.0f, 0.8f, 64.0f), 9), LEAF = PT(M({ 0.22f, 0.55f, 0.25f }, TEX_CONCRETE, 2.0f), 8), TRUNK = M({ 0.45f, 0.32f, 0.20f }, TEX_PANEL);
        const Material DINO = M({ 0.35f, 0.55f, 0.30f }, TEX_CONCRETE, 2.0f), DINO2 = M({ 0.62f, 0.48f, 0.30f }, TEX_CONCRETE, 2.0f), DINO3 = M({ 0.45f, 0.50f, 0.62f }, TEX_CONCRETE, 2.0f);
        const Material WH = M({ 0.95f, 0.93f, 0.88f }, -1), BLK = M({ 0.05f, 0.04f, 0.04f }, -1), WOOD = M({ 0.50f, 0.32f, 0.18f }, TEX_PANEL);
        const float zA = FL_ZC - FL_R, zB = FL_ZC + FL_R, HW = 1.2f;
        // 물: 곧은 물길 둘 + 양 끝 반원
        bo::span({ FL_X0, 0.0f, zA - HW }, { FL_X1, 0.35f, zA + HW }, WATERF, false);
        bo::span({ FL_X0, 0.0f, zB - HW }, { FL_X1, 0.35f, zB + HW }, WATERF, false);
        for (int k = 0; k <= 16; ++k)
            for (float sx : { -1.0f, 1.0f }) {
                float a = (sx > 0.0f ? -PI * 0.5f : PI * 0.5f) + PI * k / 16.0f, cx = sx > 0.0f ? FL_X1 : FL_X0;
                bo::box({ cx + FL_R * cosf(a), 0.175f, FL_ZC + FL_R * sinf(a) }, { 2.4f, 0.35f, 2.4f }, WATERF, false);
                bo::box({ cx + (FL_R + HW + 0.3f) * cosf(a), 0.4f, FL_ZC + (FL_R + HW + 0.3f) * sinf(a) }, { 0.9f, 0.8f, 0.9f }, ROCKF);
            }
        // 바깥 둑 (앞 둑은 동쪽 타는 곳 자리를 비움) + 가운데 섬 (양 끝 둥근 머리)
        bo::span({ FL_X0, 0.0f, zA - HW - 0.5f }, { 26.0f, 0.8f, zA - HW }, ROCKF);
        bo::span({ FL_X0, 0.0f, zB + HW }, { FL_X1, 0.8f, zB + HW + 0.5f }, ROCKF);
        bo::span({ FL_X0, 0.0f, zA + HW }, { FL_X1, 0.9f, zB - HW }, ROCKG);
        for (float sx : { -1.0f, 1.0f }) bo::box({ (sx > 0.0f ? FL_X1 : FL_X0) + sx * 0.8f, 0.45f, FL_ZC }, { 1.6f, 0.9f, 3.0f }, ROCKG);
        // 섬 정글: 고사리 덤불, 낮은 야자 (4.5m 아래)
        for (int i = 0; i < (int)((FL_X1 - FL_X0) / 6.0f); ++i) {
            float x = FL_X0 + 3.0f + i * 6.0f + fmodf(i * 2.3f, 2.0f), z = FL_ZC + (i & 1 ? 1.2f : -1.2f);
            if (x > -55.0f && x < -39.0f) continue;      // 바위산 굴 안
            if (fabsf(x + 18.0f) < 4.0f || fabsf(x - 10.0f) < 4.0f || fabsf(x + 3.1f) < 1.2f || fabsf(x - 21.9f) < 1.2f) continue;   // 공룡·코스터 기둥 자리
            if (mdl[MD_SHRUB]) plants.push_back({ localBoxes.size(), 0.9f, 1.4f, MD_SHRUB });
            bo::box({ x, 1.3f, z }, { 1.8f, 0.8f, 1.4f }, LEAF, false);
            if (i % 3 == 0 && mdl[MD_TREE]) {
                plants.push_back({ localBoxes.size(), 0.9f, 5.5f, MD_TREE });
                bo::column(x, z, 0.9f, 3.0f, 0.35f, TRUNK);
            } else if (i % 3 == 0) {
                col(x, z, 0.9f, 4.0f, 0.35f, TRUNK);
                bo::box({ x, 4.1f, z }, { 3.0f, 0.25f, 0.8f }, LEAF, false);
                bo::box({ x, 4.1f, z }, { 0.8f, 0.25f, 3.0f }, LEAF, false);
            }
        }
        // 티라노 (x -18, 서쪽을 보고 입을 벌림)
        {
            const float x = -18.0f, z = FL_ZC, y = 0.9f;
            ModelSwap sw(MD_TREX, { x, y, z }, -PI * 0.5f);
            for (float dz : { -0.45f, 0.45f }) bo::box({ x + 0.2f, y + 0.8f, z + dz }, { 0.6f, 1.6f, 0.5f }, DINO);
            bo::box({ x, y + 2.3f, z }, { 2.8f, 1.5f, 1.4f }, DINO);
            bo::box({ x + 2.0f, y + 2.0f, z }, { 1.8f, 0.8f, 0.8f }, DINO, false);
            bo::box({ x + 3.4f, y + 1.6f, z }, { 1.4f, 0.5f, 0.5f }, DINO, false);
            bo::box({ x - 1.6f, y + 3.1f, z }, { 0.9f, 1.0f, 0.9f }, DINO, false);
            bo::box({ x - 2.4f, y + 3.6f, z }, { 1.6f, 0.8f, 1.0f }, DINO, false);
            bo::box({ x - 2.5f, y + 3.0f, z }, { 1.3f, 0.3f, 0.8f }, DINO, false);
            for (float dz : { -0.35f, 0.35f }) bo::box({ x - 2.9f, y + 3.85f, z + dz }, { 0.15f, 0.15f, 0.06f }, BLK, false);
            for (int t = 0; t < 4; ++t) bo::box({ x - 3.0f + t * 0.3f, y + 3.25f, z }, { 0.1f, 0.2f, 0.9f }, WH, false);
            for (float dz : { -0.6f, 0.6f }) bo::box({ x - 1.3f, y + 2.4f, z + dz }, { 0.5f, 0.15f, 0.15f }, DINO, false);
        }
        // 트리케라톱스 (x 10)
        {
            const float x = 10.0f, z = FL_ZC, y = 0.9f;
            ModelSwap sw(MD_TRICER, { x, y, z }, -PI * 0.5f);
            for (float dx : { -0.8f, 0.8f }) for (float dz : { -0.45f, 0.45f }) bo::box({ x + dx, y + 0.5f, z + dz }, { 0.45f, 1.0f, 0.45f }, DINO2);
            bo::box({ x, y + 1.5f, z }, { 2.6f, 1.2f, 1.4f }, DINO2);
            bo::box({ x - 1.7f, y + 1.4f, z }, { 0.9f, 0.8f, 0.9f }, DINO2, false);
            bo::box({ x - 1.4f, y + 2.0f, z }, { 0.25f, 1.6f, 1.8f }, DINO3, false);       // 목 주름
            for (float dz : { -0.35f, 0.35f }) bo::box({ x - 2.4f, y + 1.9f, z + dz }, { 1.0f, 0.12f, 0.12f }, WH, false);
            bo::box({ x - 2.3f, y + 1.35f, z }, { 0.5f, 0.12f, 0.12f }, WH, false);
            bo::box({ x + 1.9f, y + 1.3f, z }, { 1.4f, 0.5f, 0.5f }, DINO2, false);
        }
        // 작은 랩터 둘 + 알 둥지
        for (float x : { 24.5f, 27.5f }) {
            const float z = FL_ZC + (x > 26.0f ? 0.8f : -0.8f), y = 0.9f;
            for (float dz : { -0.2f, 0.2f }) bo::box({ x, y + 0.45f, z + dz }, { 0.25f, 0.9f, 0.2f }, DINO3, false);
            bo::box({ x, y + 1.1f, z }, { 1.2f, 0.5f, 0.45f }, DINO3, false);
            bo::box({ x - 0.8f, y + 1.45f, z }, { 0.6f, 0.4f, 0.35f }, DINO3, false);
            bo::box({ x + 0.9f, y + 1.0f, z }, { 0.9f, 0.2f, 0.2f }, DINO3, false);
        }
        for (int e = 0; e < 4; ++e) bo::box({ 31.0f + (e & 1) * 0.5f, 1.1f, FL_ZC - 0.3f + (e / 2) * 0.6f }, { 0.4f, 0.5f, 0.4f }, WH, false);
        // 목 긴 공룡 (동쪽 끝 밖, x 47): 네 다리 + 몸 + 비스듬한 목·머리 + 꼬리
        {
            const float x = 47.0f, z = FL_ZC;
            ModelSwap sw(MD_BRACHIO, { x, 0.0f, z }, PI * 0.5f);
            for (float dx : { -1.4f, 1.4f }) for (float dz : { -0.7f, 0.7f }) col(x + dx, z + dz, 0.0f, 2.6f, 0.7f, DINO3);
            bo::box({ x, 3.4f, z }, { 4.2f, 2.0f, 2.0f }, DINO3);
            beam({ x + 1.8f, 3.8f, z }, { x + 5.0f, 9.4f, z }, 0.8f, DINO3, false);
            bo::box({ x + 5.6f, 9.6f, z }, { 1.5f, 0.7f, 0.7f }, DINO3, false);
            for (float dz : { -0.36f, 0.36f }) bo::box({ x + 5.9f, 9.75f, z + dz }, { 0.15f, 0.15f, 0.05f }, BLK, false);
            beam({ x - 2.0f, 3.6f, z }, { x - 5.0f, 1.2f, z }, 0.6f, DINO3, false);
        }
        // 서쪽 바위산 굴 (물길이 밑 3.6m 을 지나간다) + 폭포
        bo::span({ -53.0f, 0.0f, 44.7f }, { -41.0f, 3.6f, zA - HW - 0.4f }, ROCKF);
        bo::span({ -53.0f, 0.0f, zB + HW + 0.4f }, { -41.0f, 3.6f, 55.8f }, ROCKF);
        bo::span({ -53.0f, 0.9f, zA + HW + 0.3f }, { -41.0f, 3.6f, zB - HW - 0.3f }, ROCKG);
        bo::span({ -53.0f, 3.6f, 44.7f }, { -41.0f, 7.0f, 55.8f }, ROCKF);
        bo::span({ -53.0f, 7.0f, 45.5f }, { -47.5f, 8.6f, 54.5f }, MOSS);
        for (int i = 0; i < 6; ++i) bo::box({ -52.0f + i * 2.0f, 7.4f + (i & 1) * 0.5f, 45.8f + fmodf(i * 3.7f, 9.0f) }, { 1.6f, 1.2f, 1.6f }, i & 1 ? MOSS : ROCKG, false);
        bo::span({ -41.1f, 0.35f, zB - HW + 0.2f }, { -40.95f, 7.0f, zB + HW - 0.2f }, bo::glow({ 0.6f, 0.85f, 1.0f }, 0.8f), false);
        // 동쪽 타는 곳 (앞 물길 끝, x 26~34): 나무 판 + 지붕 + 간판
        bo::span({ 26.0f, 0.0f, zA - HW - 1.8f }, { 34.0f, 0.8f, zA - HW }, WOOD);
        for (float x : { 26.5f, 33.5f }) col(x, zA - HW - 1.4f, 0.8f, 4.4f, 0.3f, TRUNK);
        bo::span({ 25.5f, 4.4f, zA - HW - 2.2f }, { 34.5f, 4.8f, zA - HW + 0.4f }, M({ 0.70f, 0.60f, 0.35f }, TEX_PANEL), false);
        bo::box({ 30.0f, 5.5f, zA - HW - 2.0f }, { 6.0f, 1.2f, 0.2f }, M({ 0.30f, 0.55f, 0.25f }, -1), false);
        for (int i = 0; i < 5; ++i) bo::box({ 27.6f + i * 1.2f, 5.5f, zA - HW - 2.12f }, { 0.8f, 0.7f, 0.05f }, bo::glow({ 1.0f, 0.85f, 0.4f }, 1.2f), false);
        bo::light({ -10.0f, 5.0f, FL_ZC }, { 0.7f, 1.0f, 0.75f }, 24.0f);
    }
    // 남서: 콘키스타도르 해적선 (A 자 틀 + 배). 지도 7번 (다시 열 준비) 서쪽 끝. 지은 자리에서 서쪽으로 17m (후룸라이드 자리를 비움)
    zb = localBoxes.size(); zl = localLights.size();
    {
        const Material WOODD = M({ 0.45f, 0.28f, 0.16f }, TEX_PANEL), SAIL = M({ 0.95f, 0.92f, 0.82f }, -1), FRAME = bo::metal({ 0.30f, 0.30f, 0.35f });
        for (float x : { -95.0f, -75.0f }) { beam({ x, 0.0f, 45.5f }, { x, 13.0f, 49.0f }, 0.8f, FRAME); beam({ x, 0.0f, 52.5f }, { x, 13.0f, 49.0f }, 0.8f, FRAME); }
        bo::span({ -95.5f, 12.6f, 48.6f }, { -74.5f, 13.4f, 49.4f }, FRAME);
        size_t s0 = shipB0 = localBoxes.size();
        bo::span({ -92.0f, 3.0f, 47.0f }, { -78.0f, 5.5f, 51.0f }, WOODD);
        bo::span({ -90.0f, 2.2f, 47.6f }, { -80.0f, 3.0f, 50.4f }, WOODD);
        bo::span({ -94.0f, 4.5f, 47.5f }, { -92.0f, 7.0f, 50.5f }, WOODD);
        bo::span({ -78.0f, 4.5f, 47.5f }, { -76.0f, 7.0f, 50.5f }, WOODD);
        col(-85.0f, 49.0f, 5.5f, 12.0f, 0.3f, WOODD);
        bo::span({ -88.0f, 7.0f, 48.9f }, { -82.0f, 11.0f, 49.1f }, SAIL, false);
        shipB1 = localBoxes.size();
        if (mdl[MD_SHIP]) for (size_t i = s0; i < localBoxes.size(); ++i) localBoxes[i].hidden = true;   // 모델 배는 draw 에서 흔든다
        for (float x = -84.0f; x <= -78.0f; x += 0.7f) bo::span({ x, 0.0f, 44.8f }, { x + 0.08f, 1.2f, 44.9f }, RAILM, false);
    }
    zoneXf(zb, localLights.size(), 1.0f, 1.0f, -17.0f);
    newRides();
    bo::light({ 85.0f, 8.0f, -42.0f }, { 1.0f, 0.75f, 0.4f }, 30.0f);
    bo::light({ 85.0f, 6.0f, 42.0f }, { 0.5f, 0.9f, 0.8f }, 28.0f);
    bo::light({ -85.0f, 8.0f, 42.0f }, { 1.0f, 0.85f, 0.6f }, 28.0f);
}

// ===================================================================
// 움직이는 것: 회전목마 (말 28마리가 돌며 오르내림), 열기구 12개 (건물 둘레 천장 레일을 한 바퀴), 탈것들
//   그림은 draw 에서 매 프레임 블록으로, 충돌은 숨은 상자를 update 에서 옮긴다 (방 9 방식: 위에 선 플레이어·걸린 줄도 같이)
// ===================================================================
float t23 = 0.0f;
const int NB = 12;
const float CX = CAR_X;
const float CAROUSEL_W = 0.35f;            // 회전목마 각속도 (rad/s, 한 바퀴 약 18초)
// 열기구 여행 (실제: 4층 동쪽 승강장, 건물 둘레 천장 가까이를 돈다). 레일 = 평지붕 (34.1) 바로 밑 둥근 네모,
// 회랑 안쪽 끝 (x 116, z 57) 바로 안. 몸통 반지름 2.4 (28.2~33.0), 바구니 바닥 25.6 (4층 25.5 와 같은 높이: 승강장에서 탄다)
const float BR_Y = 33.3f, BAL_X = 111.6f, BAL_Z = 53.0f, BAL_R = 12.0f, BAL_V = 2.5f;
const float BAL_ENV = -2.9f, BAL_BASKET = -7.85f;     // 레일에서 몸통 가운데, 바구니 바닥 판 가운데까지

// 둥근 네모 길 (반폭 hx·hz, 모서리 반지름 r) 위 길이 s 자리. +x 변 (-z→+z) 부터 반시계 아닌 +z 쪽으로 돈다
glm::vec3 rrect(float s, float hx, float hz, float r, float y) {
    float ax = hx - r, az = hz - r, q = PI * 0.5f * r;
    float P = 4.0f * (ax + az) + 2.0f * PI * r;
    s = fmodf(s, P); if (s < 0.0f) s += P;
    if (s < 2.0f * az) return { hx, y, -az + s };                                                  s -= 2.0f * az;
    if (s < q) { float a = s / r; return { ax + r * cosf(a), y, az + r * sinf(a) }; }               s -= q;
    if (s < 2.0f * ax) return { ax - s, y, hz };                                                    s -= 2.0f * ax;
    if (s < q) { float a = PI * 0.5f + s / r; return { -ax + r * cosf(a), y, az + r * sinf(a) }; } s -= q;
    if (s < 2.0f * az) return { -hx, y, az - s };                                                   s -= 2.0f * az;
    if (s < q) { float a = PI + s / r; return { -ax + r * cosf(a), y, -az + r * sinf(a) }; }       s -= q;
    if (s < 2.0f * ax) return { -ax + s, y, -hz };                                                  s -= 2.0f * ax;
    float a = PI * 1.5f + s / r;
    return { ax + r * cosf(a), y, -az + r * sinf(a) };
}
float rrectLen(float hx, float hz, float r) { return 4.0f * ((hx - r) + (hz - r)) + 2.0f * PI * r; }

glm::vec3 balloonPos(int i, float t) {     // 열기구 매단 자리 (레일 위)
    return rrect(rrectLen(BAL_X, BAL_Z, BAL_R) * i / NB + t * BAL_V, BAL_X, BAL_Z, BAL_R, BR_Y);
}
float pingpong(float t, float a, float b, float& dir) {     // a~b 사이 왕복, dir 은 진행 방향 (+1/-1)
    float u = fmodf(t, 2.0f * (b - a));
    dir = u < b - a ? 1.0f : -1.0f;
    return u < b - a ? a + u : b - (u - (b - a));
}
glm::vec3 mirX(glm::vec3 p) { return { -p.x, p.y, p.z }; }     // 장난감 나라는 지은 자리 (북서) 를 x 로 뒤집은 북동에 있다
glm::vec3 toyPos(float s, float& yaw) {    // 장난감 나라 기차 네모 길 위 자리와 진행 방향
    const float LX = TOY_X1 - TOY_X0, LZ = TOY_Z1 - TOY_Z0, P = 2.0f * (LX + LZ);
    s = fmodf(s, P); if (s < 0.0f) s += P;
    if (s < LX) { yaw = PI * 0.5f; return glm::vec3(TOY_X0 + s, 0.3f, TOY_Z0); }
    s -= LX;
    if (s < LZ) { yaw = 0.0f; return glm::vec3(TOY_X1, 0.3f, TOY_Z0 + s); }
    s -= LZ;
    if (s < LX) { yaw = -PI * 0.5f; return glm::vec3(TOY_X1 - s, 0.3f, TOY_Z1); }
    s -= LX;
    yaw = PI; return glm::vec3(TOY_X0, 0.3f, TOY_Z1 - s);
}
// 로티 트레인 (실제 지도 10번): 링크·무대를 감싸는 타원 (58 x 40) 을 도는 꼬마 기차
glm::vec3 lottyPos(int c, float t, float& yaw) {
    float u = t * LOT_W - c * 0.055f;
    glm::vec3 f(-LOT_A * sinf(u), 0.0f, LOT_B * cosf(u));
    yaw = atan2f(f.x, f.z);
    return { LOT_A * cosf(u), 0.0f, LOT_B * sinf(u) };
}
// 후룸라이드 (실제 지도 8번, 공룡 사는 정글 물길): 남쪽 회랑 앞 경기장 모양 물길. 앞 물길 z 46.6 (+x 로), 뒤 물길 z 53.6 (-x 로),
// 양 끝 반원 (반지름 3.5, 가운데 z 50.1). 서쪽 끝은 바위산 굴. 통나무배 6척
const int NLOG = 6;
glm::vec3 flumePos(float s, float& yaw) {
    const float L = FL_X1 - FL_X0, A = PI * FL_R, P = 2.0f * (L + A);
    s = fmodf(s, P); if (s < 0.0f) s += P;
    if (s < L) { yaw = PI * 0.5f; return { FL_X0 + s, 0.4f, FL_ZC - FL_R }; }
    s -= L;
    if (s < A) { float a = -PI * 0.5f + s / FL_R; yaw = PI * 0.5f + s / FL_R; return { FL_X1 + FL_R * cosf(a), 0.4f, FL_ZC + FL_R * sinf(a) }; }
    s -= A;
    if (s < L) { yaw = -PI * 0.5f; return { FL_X1 - s, 0.4f, FL_ZC + FL_R }; }
    s -= L;
    float a = PI * 0.5f + s / FL_R; yaw = -PI * 0.5f + s / FL_R;
    return { FL_X0 + FL_R * cosf(a), 0.4f, FL_ZC + FL_R * sinf(a) };
}
float flumeLen() { return 2.0f * ((FL_X1 - FL_X0) + PI * FL_R); }


// 코스터 열차 길: 궤도 점 (루프 넣음) + 옆 방향 (루프 안은 +z 고정이라 꼭대기에서 뒤집힌다) + 누적 길이
std::vector<glm::vec3> cPath, cSide;
std::vector<float> cLen;
void buildCoasterPath() {
    if (!cPath.empty()) return;
    const int N = 220;
    std::vector<char> inLoop;
    bool loopDone = false;
    for (int i = 0; i < N; ++i) {
        float t = 2.0f * PI * i / N;
        if (fabsf(t - PI * 1.5f) < 0.10f) {
            if (!loopDone) {
                glm::vec3 c = coaster(PI * 1.5f) + glm::vec3(0.0f, 6.0f, 0.0f);
                for (int k = 0; k <= 36; ++k) {
                    float a = -PI * 0.5f + 2.0f * PI * k / 36.0f;
                    cPath.push_back(c + glm::vec3(cosf(a), sinf(a), 0.0f) * 6.0f);
                    inLoop.push_back(1);
                }
                loopDone = true;
            }
            continue;
        }
        cPath.push_back(coaster(t));
        inLoop.push_back(0);
    }
    const size_t n = cPath.size();
    cLen.assign(n + 1, 0.0f);
    for (size_t i = 0; i < n; ++i) {
        glm::vec3 f = glm::normalize(cPath[(i + 1) % n] - cPath[(i + n - 1) % n]);
        cSide.push_back(inLoop[i] ? glm::vec3(0, 0, 1) : glm::normalize(glm::cross(f, glm::vec3(0, 1, 0))));
        cLen[i + 1] = cLen[i] + glm::length(cPath[(i + 1) % n] - cPath[i]);
    }
}
// 길 위 s (m) 의 자리와 방향 (열 기준: x 옆, y 위, z 앞)
glm::mat4 coasterFrame(float s) {
    const size_t n = cPath.size();
    float L = cLen[n];
    s = fmodf(s, L);
    if (s < 0.0f) s += L;
    size_t i = 0;
    while (i + 1 < n && cLen[i + 1] < s) ++i;
    float u = (s - cLen[i]) / std::max(1e-4f, cLen[i + 1] - cLen[i]);
    glm::vec3 a = cPath[i], b = cPath[(i + 1) % n];
    glm::vec3 p = glm::mix(a, b, u), f = glm::normalize(b - a);
    glm::vec3 side = glm::normalize(glm::mix(cSide[i], cSide[(i + 1) % n], u));
    glm::vec3 up = glm::normalize(glm::cross(side, f));
    side = glm::cross(f, up);
    return glm::mat4(glm::vec4(side, 0), glm::vec4(up, 0), glm::vec4(f, 0), glm::vec4(p, 1));
}
const float COASTER_V = 14.0f;     // 열차 속도 (m/s)
const float MONO_W = 0.11f;        // 모노레일 각속도 (rad/s, 약 5m/s)
const float TAG = 1000.0f;
const int NBUMP = 8, BUMP_ID = NB * 2;      // 움직이는 상자 번호: 열기구 0~23 (몸통·바구니), 범퍼카 24~31, 그 뒤 탈것들
const int JEEP_ID = BUMP_ID + NBUMP, BOAT_ID = JEEP_ID + 1, TOY_ID = BOAT_ID + 1, MONO_ID = TOY_ID + 4, LOTTY_ID = MONO_ID + 3, LOG_ID = LOTTY_ID + 4,
          COAST_ID = LOG_ID + NLOG, HORSE_ID = COAST_ID + 5, GOND_ID = HORSE_ID + 28, MHORSE_ID = GOND_ID + 8, BASK_ID = MHORSE_ID + 4,
          EUR_ID = BASK_ID + 6, DROP_ID = EUR_ID + 6, FISH_ID = DROP_ID + 1, SWING_ID = FISH_ID + 6, PUFF_ID = SWING_ID + 1, SHIP_ID = PUFF_ID + 4,
          MILL_ID = SHIP_ID + 5, MOVE_END = MILL_ID + 8;      // draw 에서만 돌던 기구들: 코스터 열차, 회전목마 말, 장난감 나라·작은 기구, 해적선, 풍차 날개
const float BUMP_TOP = 1.2f;                // 범퍼카 충돌 상자 윗면 (바닥 0.3 위, 올라타는 자리)
glm::vec2 bumpPos(int i, float t) {         // 범퍼카 i 의 자리: 바닥 안에서 제각각 리사주 길
    float a = 0.31f + 0.07f * i, b = 0.43f + 0.05f * ((i * 3) % 7);
    return BUMP_C + glm::vec2((BUMP_H.x - 1.8f) * sinf(a * t + i * 1.7f), (BUMP_H.y - 1.8f) * sinf(b * t + i * 2.3f));
}
void movingBox(int id, glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    b.moving = true;
    b.mat.texScale = TAG + (float)id;
    localBoxes.push_back(b);
}

// 움직이는 상자 id 의 지금 가운데 (방 좌표). 크기는 build 에서 정한다
glm::vec3 movingPos(int id, float t) {
    float d, yaw;
    if (id < BUMP_ID) return balloonPos(id / 2, t) + glm::vec3(0, id % 2 ? BAL_BASKET : BAL_ENV, 0);
    if (id < JEEP_ID) { glm::vec2 q = bumpPos(id - BUMP_ID, t); return { q.x, (0.3f + BUMP_TOP) * 0.5f, q.y }; }
    if (id == JEEP_ID) return { pingpong(t * 3.0f, 79.0f, 109.0f, d), 1.35f, 47.5f };
    if (id == BOAT_ID) return { -pingpong(t * 1.6f, 79.0f, 109.0f, d), 0.65f, -43.75f };
    if (id < MONO_ID) return mirX(toyPos(t * 2.5f - (id - TOY_ID) * 2.3f, yaw)) + glm::vec3(0, 0.6f, 0);
    if (id < LOTTY_ID) { float u = t * MONO_W - (id - MONO_ID) * 0.115f; return { MA * cosf(u), MONO_Y + 1.55f, MBZ * sinf(u) }; }
    if (id < LOG_ID) return lottyPos(id - LOTTY_ID, t, yaw) + glm::vec3(0, 0.8f, 0);
    if (id < COAST_ID) return flumePos(flumeLen() * (id - LOG_ID) / NLOG + t * FL_V, yaw) + glm::vec3(0, 0.6f, 0);
    // 아래는 draw 의 같은 기구 식을 그대로 옮긴 것 (기구 몸통 가운데)
    if (id < HORSE_ID) return glm::vec3(coasterFrame(t * COASTER_V - (id - COAST_ID) * 3.4f) * glm::vec4(0, 1.35f, 0, 1));
    if (id < GOND_ID) {
        int k = id - HORSE_ID, ring = k >= 12; k -= ring * 12;
        int n = ring ? 16 : 12;
        float R = ring ? 4.6f : 7.0f, th = t * CAROUSEL_W - 2.0f * PI * (k + ring * 0.5f) / n;
        return { CX + R * cosf(th), 2.3f + 0.6f * sinf(t * 2.2f + k * PI), -R * sinf(th) };
    }
    if (id < MHORSE_ID) {
        float a = PI - (t * 0.4f + PI * 0.25f * (id - GOND_ID));
        return mirX(TOY_WHEEL) + glm::vec3(3.8f * cosf(a), 3.8f * sinf(a) - 0.55f, 0.45f);
    }
    if (id < BASK_ID) {
        int k = id - MHORSE_ID;
        float th = -t * 0.6f + PI * 0.5f * k;
        return { -TOY_CAR.x + 1.8f * cosf(th), 1.85f + 0.3f * sinf(t * 2.0f + k * 1.6f), TOY_CAR.y - 1.8f * sinf(th) };
    }
    if (id < EUR_ID) { float th = t * 0.5f + PI / 3.0f * (id - BASK_ID); return { BASKET_C.x + 4.3f * cosf(th), 1.05f, BASKET_C.y - 4.3f * sinf(th) }; }
    if (id < DROP_ID) {
        int k = id - EUR_ID;
        float a = t * 0.6f + PI / 3.0f * k;
        return { EUREKA_C.x + 5.0f * cosf(a), 2.4f + 2.2f * sinf(t * 0.9f + k * 1.3f), EUREKA_C.y + 5.0f * sinf(a) };
    }
    if (id < FISH_ID) return { DROP_C.x, 0.85f + 15.0f * powf(0.5f + 0.5f * sinf(t * 0.7f), 3.0f), DROP_C.y };
    if (id < SWING_ID) {
        int k = id - FISH_ID;
        float a = t * 0.7f + PI / 3.0f * k;
        return { JFISH_C.x + 2.7f * cosf(a), 1.4f + 1.6f * fabsf(sinf(t * 1.8f + k * 1.1f)), JFISH_C.y + 2.7f * sinf(a) };
    }
    if (id < PUFF_ID) { float sw = 0.9f * sinf(t * 1.1f); return { SWING_C.x, 5.5f - 4.3f * cosf(sw), SWING_C.y - 4.3f * sinf(sw) }; }
    if (id < SHIP_ID) {
        int k = id - PUFF_ID;
        float a = t * 0.5f + PI * 0.5f * k;
        return { BOONG_C.x + 1.6f * cosf(a), 0.9f + 0.1f * sinf(t * 3.0f + k), BOONG_C.y + 1.6f * sinf(a) };
    }
    if (id < MILL_ID) {               // 해적선: 선체 넷 (배 길이 방향 x) + 돛대. 틀 꼭대기에서 z 축으로 흔들린다
        const glm::vec2 L[5] = { { -5.1f, -8.7f }, { -1.7f, -8.7f }, { 1.7f, -8.7f }, { 5.1f, -8.7f }, { 0.0f, -4.0f } };
        glm::vec2 q = L[id - SHIP_ID];
        float f = 0.7f * sinf(t * 0.8f), c = cosf(f), sn = sinf(f);
        return { -102.0f + q.x * c - q.y * sn, 12.6f + q.x * sn + q.y * c, 49.0f };
    }
    int k = id - MILL_ID;              // 풍차 날개 넷 x 두 칸 (허브에서 3m, 7m)
    float th = t * 0.5f + PI * 0.5f * (k / 2), r = k % 2 ? 7.0f : 3.0f;
    return { 68.5f - r * sinf(th) + 0.5f * cosf(th), 18.0f + r * cosf(th) + 0.5f * sinf(th), 46.2f };
}

void update(float dt) {
    t23 += dt;
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        int id = (int)(b.mat.texScale - TAG + 0.5f);
        if (id < 0 || id >= MOVE_END) continue;
        glm::vec3 p = movingPos(id, t23);
        glm::vec3 lo = b.bmin(), hi = b.bmax();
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
}

void draw() {
    {   // 사진 텍스처를 유닛 8~11 에 (방 셰이더일 때만: 그림자 셰이더엔 이 이름이 없다)
        GLint prog = 0, act = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &act);
        for (int i = 0; i < 4; ++i) {
            GLint loc = glGetUniformLocation(prog, TX_UNI[i]);
            if (loc < 0 || !tx[i]) continue;
            glUniform1i(loc, 8 + i);
            glActiveTexture(GL_TEXTURE8 + i);
            glBindTexture(GL_TEXTURE_2D, tx[i]);
        }
        glActiveTexture(act);
    }
    const glm::mat4 W = roomToWorld();
    auto part = [](const glm::mat4& F, glm::vec3 c, glm::vec3 s, const Material& m) {
        drawPart(F * glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), s), m);
    };
    auto shp = [](int k, const glm::mat4& F, glm::vec3 c, glm::vec3 s, const Material& m) {     // part 의 둥근 판
        drawMesh(shMesh[k], F * glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), s), m);
    };
    for (const Shape& sh : shapes) drawMesh(sh.k < 0 ? cubeMesh : shMesh[sh.k], W * sh.m, sh.mat);
    // ----- 회전목마: 바깥 고리 12마리 + 안쪽 고리 16마리, 이웃끼리 반대로 오르내림 -----
    {
        static const Material HORSE[3] = { bo::mat({ 0.97f, 0.97f, 0.95f }, -1), bo::mat({ 0.95f, 0.75f, 0.80f }, -1), bo::mat({ 0.70f, 0.55f, 0.40f }, -1) };
        static const Material POLE = bo::metal({ 0.92f, 0.74f, 0.32f }), SADDLE = bo::mat({ 0.80f, 0.15f, 0.25f }, -1);
        glm::mat4 F = W * glm::translate(glm::mat4(1.0f), glm::vec3(CX, 0.0f, 0.0f)) *
                      glm::rotate(glm::mat4(1.0f), t23 * CAROUSEL_W, glm::vec3(0, 1, 0));
        for (int ring = 0; ring < 2; ++ring) {
            int n = ring ? 16 : 12;
            float R = ring ? 4.6f : 7.0f;
            for (int k = 0; k < n; ++k) {
                float a = 2.0f * PI * (k + ring * 0.5f) / n;
                float bob = 0.6f * sinf(t23 * 2.2f + k * PI);       // 이웃끼리 반대로
                glm::mat4 H = F * glm::rotate(glm::mat4(1.0f), -a, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), glm::vec3(R, 0, 0));
                // H 의 -z 가 도는 방향: 말 몸은 z 로 길게
                const Material& m = HORSE[k % 3];
                shp(SH_CYL, H, { 0, 4.9f, 0 }, { 0.15f, 8.2f, 0.15f }, POLE);
                if (dm(MD_HORSE, H * glm::translate(glm::mat4(1.0f), glm::vec3(0, 1.0f + bob, 0)), HORSE[k % 3].color)) continue;
                part(H, { 0, 2.3f + bob, 0 }, { 0.6f, 0.8f, 1.6f }, m);              // 몸
                part(H, { 0, 3.0f + bob, -0.9f }, { 0.4f, 0.9f, 0.45f }, m);         // 목·머리
                part(H, { 0, 3.35f + bob, -1.2f }, { 0.35f, 0.35f, 0.6f }, m);
                part(H, { 0, 2.75f + bob, 0.2f }, { 0.65f, 0.15f, 0.6f }, SADDLE);   // 안장
                for (float lz : { -0.6f, 0.6f }) part(H, { 0, 1.6f + bob, lz }, { 0.4f, 0.7f, 0.2f }, m);   // 다리
                part(H, { 0, 2.5f + bob, 0.9f }, { 0.15f, 0.6f, 0.25f }, m);         // 꼬리
            }
        }
        static const Material CANOPY = bo::mat({ 0.98f, 0.97f, 0.92f }, -1), TRIM2 = bo::mat({ 0.15f, 0.58f, 0.55f }, -1);
        static const Material GOLDT = bo::metal({ 0.92f, 0.74f, 0.32f }), PINK = bo::mat({ 0.95f, 0.70f, 0.75f }, -1);
        for (int k = 0; k < 16; ++k) {        // 청록·흰 줄무늬 원뿔 지붕 + 둘레 장식판 (같이 돈다)
            glm::mat4 H = F * glm::rotate(glm::mat4(1.0f), 2.0f * PI * k / 16, glm::vec3(0, 1, 0));
            part(H, { 9.6f, 8.0f, 0 }, { 0.15f, 1.0f, 3.8f }, k & 1 ? GOLDT : TRIM2);
            shp(SH_WEDGE, H, { 0, 10.5f, 0 }, { 20.4f, 3.2f, 20.4f }, k & 1 ? CANOPY : TRIM2);      // 줄무늬 원뿔 지붕 한 조각
        }
        shp(SH_CYL, F, { 0, 12.4f, 0 }, { 3.2f, 1.6f, 3.2f }, PINK);      // 꼭대기 작은 탑
        shp(SH_CONE, F, { 0, 13.8f, 0 }, { 3.6f, 1.2f, 3.6f }, TRIM2);
        shp(SH_SPH, F, { 0, 14.6f, 0 }, { 0.5f, 0.5f, 0.5f }, GOLDT);
    }
    // ----- 후렌치 레볼루션 열차: 5칸, 루프에서 뒤집힌다 -----
    {
        buildCoasterPath();
        static const Material CAR = bo::mat({ 0.82f, 0.12f, 0.18f }, TEX_PANEL), SEAT = bo::mat({ 0.12f, 0.12f, 0.16f }, -1);
        static const Material BAR = bo::metal({ 0.90f, 0.75f, 0.40f }), NOSE = bo::mat({ 0.20f, 0.36f, 0.85f }, TEX_PANEL);
        float s0 = t23 * COASTER_V;
        for (int c = 0; c < 5; ++c) {
            glm::mat4 F = W * coasterFrame(s0 - c * 3.4f);
            if (dm(MD_COASTER, F * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.55f, 0)))) continue;
            part(F, { 0, 1.0f, 0 }, { 2.2f, 0.9f, 3.0f }, CAR);
            part(F, { 0, 1.7f, 0.4f }, { 1.9f, 0.7f, 0.5f }, SEAT);
            part(F, { 0, 1.9f, -0.5f }, { 2.0f, 0.12f, 0.12f }, BAR);
            for (float sx : { -1.15f, 1.15f }) part(F, { sx, 0.7f, 0 }, { 0.15f, 0.5f, 2.6f }, BAR);
            if (c == 0) part(F, { 0, 1.2f, 1.9f }, { 2.0f, 1.0f, 0.9f }, NOSE);
        }
    }
    // ----- 후렌치 레볼루션 궤도: 마디마다 기울인 파란 들보 + 은색 레일 둘 + 침목 (열차 바닥 0.55 아래) -----
    {
        static const Material GIRDER = bo::mat({ 0.20f, 0.36f, 0.85f }, TEX_PANEL), RAIL = bo::metal({ 0.85f, 0.85f, 0.88f }), TIEM = bo::metal({ 0.55f, 0.57f, 0.62f });
        const size_t n = cPath.size();
        for (size_t i = 0; i < n; ++i) {
            glm::vec3 a = cPath[i], b = cPath[(i + 1) % n], f = b - a;
            float L = glm::length(f);
            f /= L;
            glm::vec3 side = glm::normalize(cSide[i] + cSide[(i + 1) % n]), up = glm::normalize(glm::cross(side, f));
            side = glm::cross(f, up);
            glm::mat4 F = W * glm::mat4(glm::vec4(side, 0), glm::vec4(up, 0), glm::vec4(f, 0), glm::vec4((a + b) * 0.5f, 1));
            part(F, { 0, -0.3f, 0 }, { 0.9f, 0.6f, L + 0.08f }, GIRDER);
            for (float sx : { -0.75f, 0.75f }) part(F, { sx, 0.2f, 0 }, { 0.16f, 0.16f, L + 0.04f }, RAIL);
            if (i % 2 == 0) part(F, { 0, 0.05f, 0 }, { 1.8f, 0.12f, 0.3f }, TIEM);
        }
    }
    // ----- 모노레일 열차: 3칸, 구덩이 둘레 타원 -----
    {
        static const Material MC[3] = { bo::mat({ 0.85f, 0.18f, 0.20f }, TEX_PANEL), bo::mat({ 0.98f, 0.80f, 0.20f }, TEX_PANEL), bo::mat({ 0.20f, 0.65f, 0.62f }, TEX_PANEL) };
        static const Material MW = bo::glow({ 0.80f, 0.92f, 1.0f }, 0.7f), MROOF = bo::mat({ 0.95f, 0.95f, 0.95f }, -1);
        for (int c = 0; c < 3; ++c) {
            float u = t23 * MONO_W - c * 0.115f;
            glm::vec3 p(MA * cosf(u), MONO_Y, MBZ * sinf(u)), f(-MA * sinf(u), 0.0f, MBZ * cosf(u));
            float yaw = atan2f(f.x, f.z);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
            if (dm(MD_MONO, F * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.1f, 0)))) continue;
            part(F, { 0, 1.4f, 0 }, { 2.4f, 2.6f, 5.0f }, MC[c]);
            part(F, { 0, 1.9f, 0 }, { 2.45f, 0.9f, 4.4f }, MW);
            part(F, { 0, 2.8f, 0 }, { 2.0f, 0.3f, 4.6f }, MROOF);
        }
    }
    // ----- 파라오 신전 지프 (홀 레일을 왔다 갔다) + 신밧드 동굴 보트 (물길을 왔다 갔다) -----
    {
        static const Material JEEP = bo::mat({ 0.42f, 0.45f, 0.28f }, TEX_METAL), TIRE = bo::mat({ 0.08f, 0.06f, 0.05f }, -1), BAR = bo::metal({ 0.3f, 0.3f, 0.3f });
        static const Material BOAT = bo::mat({ 0.60f, 0.40f, 0.22f }, TEX_PANEL), SEAT = bo::mat({ 0.75f, 0.20f, 0.20f }, -1);
        float d;
        float jx = pingpong(t23 * 3.0f, 79.0f, 109.0f, d);
        glm::mat4 F = W * glm::translate(glm::mat4(1.0f), glm::vec3(jx, 0.45f, 47.5f)) * glm::rotate(glm::mat4(1.0f), PI - d * PI * 0.5f, glm::vec3(0, 1, 0));
        if (!dm(MD_JEEP, F)) {
            part(F, { 0, 0.9f, 0 }, { 2.0f, 1.0f, 3.6f }, JEEP);
            part(F, { 0, 2.1f, -0.3f }, { 2.0f, 0.12f, 0.12f }, BAR);
            for (float sx : { -0.95f, 0.95f }) part(F, { sx, 1.6f, -0.3f }, { 0.12f, 1.1f, 0.12f }, BAR);
            for (float sx : { -1.0f, 1.0f }) for (float sz : { -1.2f, 1.2f }) part(F, { sx, 0.4f, sz }, { 0.3f, 0.8f, 0.8f }, TIRE);
        }
        float bx = pingpong(t23 * 1.6f, 79.0f, 109.0f, d);
        F = W * glm::translate(glm::mat4(1.0f), glm::vec3(-bx, 0.35f, -43.75f)) * glm::rotate(glm::mat4(1.0f), PI + d * PI * 0.5f, glm::vec3(0, 1, 0));
        if (!dm(MD_SBOAT, F)) {
            part(F, { 0, 0.3f, 0 }, { 1.9f, 0.6f, 4.2f }, BOAT);
            part(F, { 0, 0.7f, 2.3f }, { 1.0f, 0.5f, 0.6f }, BOAT);
            for (float sz : { -1.0f, 0.4f }) part(F, { 0, 0.75f, sz }, { 1.6f, 0.4f, 0.5f }, SEAT);
        }
    }
    // ----- 장난감 나라: 장난감 기차 (네모 길을 돈다), 네온 관람차 (돈다, 곤돌라는 똑바로), 꼬마 회전목마 말 넷 -----
    {
        static const Material TC[4] = { bo::mat({ 0.90f, 0.15f, 0.20f }, -1), bo::mat({ 0.25f, 0.55f, 0.95f }, -1), bo::mat({ 0.98f, 0.80f, 0.20f }, -1), bo::mat({ 0.35f, 0.80f, 0.45f }, -1) };
        static const Material BLK = bo::mat({ 0.08f, 0.06f, 0.06f }, -1), GOLD = bo::metal({ 0.92f, 0.74f, 0.32f });
        for (int c = 0; c < 4; ++c) {
            float yaw;
            glm::vec3 p = mirX(toyPos(t23 * 2.5f - c * 2.3f, yaw));
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), -yaw, glm::vec3(0, 1, 0));
            part(F, { 0, 0.6f, 0 }, { 1.3f, 0.8f, 2.0f }, TC[c]);
            for (float sx : { -0.7f, 0.7f }) for (float sz : { -0.6f, 0.6f }) part(F, { sx, 0.25f, sz }, { 0.12f, 0.45f, 0.45f }, BLK);
            if (c == 0) { part(F, { 0, 1.4f, -0.4f }, { 1.1f, 0.9f, 1.0f }, TC[1]); part(F, { 0, 1.4f, 0.6f }, { 0.35f, 0.8f, 0.35f }, BLK); part(F, { 0, 1.9f, -0.4f }, { 1.3f, 0.12f, 1.2f }, GOLD); }
        }
        static const glm::vec3 NC[6] = { { 1.0f, 0.2f, 0.3f }, { 1.0f, 0.6f, 0.1f }, { 1.0f, 0.95f, 0.3f }, { 0.3f, 1.0f, 0.4f }, { 0.2f, 0.7f, 1.0f }, { 0.8f, 0.3f, 1.0f } };
        static Material NM[6];
        static bool nmInit = false;
        if (!nmInit) { for (int k = 0; k < 6; ++k) NM[k] = bo::glow(NC[k], 1.4f); nmInit = true; }
        const float R = 3.8f, a0 = t23 * 0.4f;
        glm::mat4 Wh = W * glm::translate(glm::mat4(1.0f), mirX(TOY_WHEEL) + glm::vec3(0.0f, 0.0f, 0.3f));
        for (int k = 0; k < 8; ++k) {
            float a = PI - (a0 + PI * 0.25f * k);
            glm::mat4 S = Wh * glm::rotate(glm::mat4(1.0f), a, glm::vec3(0, 0, 1));
            part(S, { R * 0.5f, 0, 0 }, { R, 0.1f, 0.1f }, NM[k % 6]);                                  // 살
            part(S, { R * cosf(PI / 8.0f), R * sinf(PI / 8.0f), 0 }, { 0.12f, 2.0f * R * sinf(PI / 8.0f), 0.12f }, NM[(k + 3) % 6]);   // 테 한 마디
            part(Wh, { R * cosf(a), R * sinf(a) - 0.55f, 0.15f }, { 0.8f, 0.7f, 0.6f }, TC[k % 4]);     // 곤돌라 (안 돈다)
        }
        shp(SH_SPH, Wh, { 0, 0, 0 }, { 0.7f, 0.7f, 0.7f }, NM[2]);
        static const Material HORSE = bo::mat({ 0.97f, 0.97f, 0.95f }, -1);
        glm::mat4 Fc = W * glm::translate(glm::mat4(1.0f), glm::vec3(-TOY_CAR.x, 0.0f, TOY_CAR.y)) * glm::rotate(glm::mat4(1.0f), -t23 * 0.6f, glm::vec3(0, 1, 0));
        for (int k = 0; k < 4; ++k) {
            glm::mat4 H = Fc * glm::rotate(glm::mat4(1.0f), PI * 0.5f * k, glm::vec3(0, 1, 0));
            float bob = 0.3f * sinf(t23 * 2.0f + k * 1.6f);
            part(H, { 1.8f, 1.6f + bob, 0 }, { 0.5f, 0.6f, 1.3f }, HORSE);
            part(H, { 1.8f, 2.1f + bob, 0.55f }, { 0.35f, 0.6f, 0.35f }, HORSE);
            shp(SH_CYL, H, { 1.8f, 2.6f, 0 }, { 0.06f, 3.6f, 0.06f }, GOLD);
        }
    }
    // ----- 범퍼카 8대: 바닥 안에서 제각각 리사주 길로 돌아다닌다 (방향은 움직이는 쪽). 충돌 상자는 update 가 옮긴다 (올라타기) -----
    {
        static const Material CC[4] = { bo::mat({ 0.90f, 0.20f, 0.20f }, -1), bo::mat({ 0.20f, 0.50f, 0.90f }, -1), bo::mat({ 0.95f, 0.80f, 0.20f }, -1), bo::mat({ 0.30f, 0.80f, 0.40f }, -1) };
        static const Material RUB = bo::mat({ 0.10f, 0.10f, 0.12f }, -1), POLE = bo::metal({ 0.80f, 0.68f, 0.40f });
        for (int i = 0; i < NBUMP; ++i) {
            glm::vec2 p = bumpPos(i, t23), v = bumpPos(i, t23 + 0.05f) - p;
            float yaw = atan2f(v.x, v.y);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), glm::vec3(p.x, 0.3f, p.y)) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
            if (dm(MD_BUMPER, F * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.05f, 0)))) continue;
            part(F, { 0, 0.25f, 0 }, { 1.9f, 0.35f, 2.3f }, RUB);
            part(F, { 0, 0.6f, 0 }, { 1.6f, 0.5f, 2.0f }, CC[i % 4]);
            part(F, { 0, 0.95f, -0.4f }, { 1.2f, 0.5f, 0.3f }, CC[i % 4]);
            part(F, { 0, 3.0f, -0.6f }, { 0.06f, 4.4f, 0.06f }, POLE);
        }
    }
    // ----- 로티 트레인 (빨간 기관차 + 객차 셋, 타원 길) + 후룸라이드 통나무배 6척 -----
    {
        static const Material LC[4] = { bo::mat({ 0.85f, 0.15f, 0.18f }, -1), bo::mat({ 0.98f, 0.80f, 0.25f }, -1), bo::mat({ 0.30f, 0.65f, 0.95f }, -1), bo::mat({ 0.45f, 0.80f, 0.45f }, -1) };
        static const Material BLK = bo::mat({ 0.08f, 0.06f, 0.06f }, -1), WH = bo::mat({ 0.98f, 0.96f, 0.92f }, -1), GOLD = bo::metal({ 0.92f, 0.74f, 0.32f });
        static const Material LOG = bo::mat({ 0.50f, 0.32f, 0.18f }, TEX_PANEL, 2.0f), LOGD = bo::mat({ 0.36f, 0.22f, 0.12f }, TEX_PANEL, 2.0f);
        for (int c = 0; c < 4; ++c) {
            float yaw;
            glm::vec3 p = lottyPos(c, t23, yaw);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
            if (dm(c ? MD_LCOACH : MD_LENGINE, F)) continue;
            part(F, { 0, 0.8f, 0 }, { 1.5f, 1.0f, 2.4f }, LC[c]);
            for (float sx : { -0.8f, 0.8f }) for (float sz : { -0.7f, 0.7f }) part(F, { sx, 0.35f, sz }, { 0.15f, 0.6f, 0.6f }, BLK);
            if (c == 0) {
                part(F, { 0, 1.8f, -0.5f }, { 1.4f, 1.1f, 1.2f }, LC[0]);
                part(F, { 0, 2.45f, -0.5f }, { 1.6f, 0.15f, 1.4f }, GOLD);
                part(F, { 0, 1.8f, 0.8f }, { 0.4f, 1.0f, 0.4f }, BLK);
                part(F, { 0, 1.0f, 1.25f }, { 1.2f, 0.4f, 0.12f }, WH);
            } else {
                for (float sz : { -0.6f, 0.6f }) part(F, { 0, 1.45f, sz }, { 1.3f, 0.3f, 0.3f }, WH);
                part(F, { 0, 2.6f, 0 }, { 1.7f, 0.12f, 2.5f }, WH);
                for (float sx : { -0.7f, 0.7f }) for (float sz : { -1.1f, 1.1f }) part(F, { sx, 2.0f, sz }, { 0.06f, 1.2f, 0.06f }, GOLD);
            }
        }
        for (int k = 0; k < NLOG; ++k) {
            float yaw;
            glm::vec3 p = flumePos(flumeLen() * k / NLOG + t23 * FL_V, yaw);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
            if (dm(MD_LOG, F)) continue;
            part(F, { 0, 0.4f, 0 }, { 1.6f, 0.8f, 3.4f }, LOG);
            part(F, { 0, 0.55f, 1.6f }, { 1.3f, 0.7f, 0.5f }, LOGD);
            for (float sz : { -0.9f, 0.3f }) part(F, { 0, 0.85f, sz }, { 1.3f, 0.12f, 0.35f }, LOGD);
        }
    }
    // ----- 드렁큰 바스켓 (판 위 바구니 6개가 돌며 제자리에서도 빙글), 유레카 (팔 6개 끝 차가 돌며 오르내림), 낙하 탑 좌석 고리 -----
    {
        static const Material BC[3] = { bo::mat({ 0.85f, 0.55f, 0.25f }, TEX_PANEL), bo::mat({ 0.70f, 0.40f, 0.20f }, TEX_PANEL), bo::mat({ 0.90f, 0.70f, 0.35f }, TEX_PANEL) };
        static const Material EC[3] = { bo::mat({ 0.95f, 0.25f, 0.30f }, -1), bo::mat({ 0.25f, 0.60f, 0.95f }, -1), bo::mat({ 0.98f, 0.82f, 0.25f }, -1) };
        static const Material ARM = bo::metal({ 0.85f, 0.85f, 0.88f }), SEATM = bo::mat({ 0.85f, 0.20f, 0.45f }, -1);
        glm::mat4 B = W * glm::translate(glm::mat4(1.0f), glm::vec3(BASKET_C.x, 0.4f, BASKET_C.y)) * glm::rotate(glm::mat4(1.0f), t23 * 0.5f, glm::vec3(0, 1, 0));
        for (int k = 0; k < 6; ++k) {
            glm::mat4 C = B * glm::rotate(glm::mat4(1.0f), PI / 3.0f * k, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), glm::vec3(4.3f, 0, 0)) *
                          glm::rotate(glm::mat4(1.0f), t23 * (1.2f + 0.3f * (k % 3)), glm::vec3(0, 1, 0));
            shp(SH_CYL, C, { 0, 0.6f, 0 }, { 2.2f, 1.2f, 2.2f }, BC[k % 3]);
            shp(SH_CYL, C, { 0, 1.2f, 0 }, { 2.4f, 0.2f, 2.4f }, BC[(k + 1) % 3]);        // 테두리
            shp(SH_CYL, C, { 0, 1.0f, 0 }, { 0.6f, 0.5f, 0.6f }, ARM);                    // 가운데 손잡이
        }
        const glm::vec3 ec(EUREKA_C.x, 6.2f, EUREKA_C.y);
        for (int k = 0; k < 6; ++k) {
            float a = t23 * 0.6f + PI / 3.0f * k, h = 1.8f + 2.2f * sinf(t23 * 0.9f + k * 1.3f);
            glm::vec3 car(ec.x + 5.0f * cosf(a), h, ec.z + 5.0f * sinf(a));
            for (int j = 1; j < 8; ++j) shp(SH_SPH, W, glm::mix(ec, car + glm::vec3(0, 0.9f, 0), j / 8.0f), glm::vec3(0.4f), ARM);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), car) * glm::rotate(glm::mat4(1.0f), -a, glm::vec3(0, 1, 0));
            shp(SH_SPH, F, { 0, 0.5f, 0 }, { 1.5f, 1.1f, 2.1f }, EC[k % 3]);
            part(F, { 0, 1.1f, 0.6f }, { 1.2f, 0.4f, 0.3f }, EC[(k + 1) % 3]);
        }
        float yd = 1.2f + 15.0f * powf(0.5f + 0.5f * sinf(t23 * 0.7f), 3.0f);       // 천천히 올라가 툭 떨어짐
        glm::mat4 D = W * glm::translate(glm::mat4(1.0f), glm::vec3(DROP_C.x, yd, DROP_C.y));
        shp(SH_CYL, D, { 0, 0, 0 }, { 5.2f, 0.6f, 5.2f }, ARM);
        for (int k = 0; k < 4; ++k) {
            glm::mat4 S = D * glm::rotate(glm::mat4(1.0f), PI * 0.5f * k, glm::vec3(0, 1, 0));
            part(S, { 0, -0.5f, 2.1f }, { 2.4f, 1.0f, 0.6f }, SEATM);
        }
    }
    // ----- 점핑피쉬 (팔 6개 끝 물고기가 돌며 통통 뜀), 스윙팡팡 (배가 앞뒤로 흔들림), 매직붕붕카 (복어 넷이 물 위를 빙글빙글) -----
    {
        static const Material FC[3] = { bo::mat({ 1.0f, 0.55f, 0.15f }, -1), bo::mat({ 0.25f, 0.75f, 0.95f }, -1), bo::mat({ 0.95f, 0.85f, 0.25f }, -1) };
        static const Material WHT = bo::mat({ 0.98f, 0.98f, 0.98f }, -1), BLK = bo::mat({ 0.05f, 0.05f, 0.05f }, -1), BOATM = bo::mat({ 0.85f, 0.25f, 0.35f }, TEX_PANEL);
        static const Material PUFF = bo::mat({ 0.98f, 0.80f, 0.30f }, TEX_CONCRETE, 2.0f), SPIKE = bo::mat({ 0.90f, 0.45f, 0.20f }, -1), ROD = bo::metal({ 0.85f, 0.85f, 0.88f });
        for (int k = 0; k < 6; ++k) {
            float a = t23 * 0.7f + PI / 3.0f * k, h = 1.0f + 1.6f * fabsf(sinf(t23 * 1.8f + k * 1.1f));
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), glm::vec3(JFISH_C.x + 2.7f * cosf(a), h, JFISH_C.y + 2.7f * sinf(a))) * glm::rotate(glm::mat4(1.0f), -a, glm::vec3(0, 1, 0));
            shp(SH_SPH, F, { 0, 0.4f, 0 }, { 1.0f, 1.0f, 1.8f }, FC[k % 3]);
            shp(SH_CONE, F * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.4f, -1.1f)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)), { 0, 0, 0 }, { 0.9f, 0.6f, 0.3f }, FC[(k + 1) % 3]);   // 꼬리
            for (float sx : { -0.46f, 0.46f }) part(F, { sx, 0.6f, 0.5f }, { 0.05f, 0.2f, 0.2f }, BLK);
            shp(SH_SPH, W, glm::vec3(JFISH_C.x + 1.4f * cosf(a), h + 1.5f, JFISH_C.y + 1.4f * sinf(a)), { 0.3f, 0.3f, 0.3f }, ROD);
        }
        float sw = 0.9f * sinf(t23 * 1.1f);
        glm::mat4 S = W * glm::translate(glm::mat4(1.0f), glm::vec3(SWING_C.x, 5.5f, SWING_C.y)) * glm::rotate(glm::mat4(1.0f), sw, glm::vec3(1, 0, 0));
        for (float dx : { -2.2f, 2.2f }) shp(SH_CYL, S, { dx, -2.0f, 0 }, { 0.12f, 4.0f, 0.12f }, ROD);
        part(S, { 0, -4.3f, 0 }, { 5.0f, 0.9f, 1.8f }, BOATM);
        part(S, { 0, -3.8f, 0 }, { 4.4f, 0.2f, 1.4f }, WHT);
        for (float dx : { -2.7f, 2.7f }) part(S, { dx, -3.9f, 0 }, { 0.6f, 1.2f, 1.6f }, BOATM);
        for (int k = 0; k < 4; ++k) {
            float a = t23 * 0.5f + PI * 0.5f * k;
            glm::mat4 B = W * glm::translate(glm::mat4(1.0f), glm::vec3(BOONG_C.x + 1.6f * cosf(a), 0.35f + 0.1f * sinf(t23 * 3.0f + k), BOONG_C.y + 1.6f * sinf(a))) *
                          glm::rotate(glm::mat4(1.0f), t23 * 1.5f + k, glm::vec3(0, 1, 0));
            shp(SH_SPH, B, { 0, 0.55f, 0 }, { 1.4f, 1.2f, 1.4f }, PUFF);
            for (int j = 0; j < 8; ++j)       // 가시 (옆으로 눕힌 원뿔)
                shp(SH_CONE, B * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.55f + (j & 1 ? 0.3f : -0.1f), 0)) * glm::rotate(glm::mat4(1.0f), PI * 0.25f * j + 0.4f, glm::vec3(0, 1, 0)) *
                                    glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, 0.75f)) * glm::rotate(glm::mat4(1.0f), PI * 0.5f, glm::vec3(1, 0, 0)), { 0, 0, 0 }, { 0.2f, 0.35f, 0.2f }, SPIKE);
            for (float sx : { -0.3f, 0.3f }) part(B, { sx, 0.75f, 0.61f }, { 0.18f, 0.18f, 0.05f }, BLK);
        }
    }
    // ----- 해적선 (모델이 있을 때): 틀 꼭대기 (-102, 13, 49) 에 매달려 앞뒤로 흔들림 -----
    dm(MD_SHIP, W * glm::translate(glm::mat4(1.0f), glm::vec3(-102.0f, 12.6f, 49.0f)) * glm::rotate(glm::mat4(1.0f), 0.7f * sinf(t23 * 0.8f), glm::vec3(0, 0, 1)) *
                    glm::translate(glm::mat4(1.0f), glm::vec3(0, -10.9f, 0)) * glm::rotate(glm::mat4(1.0f), PI * 0.5f, glm::vec3(0, 1, 0)));
    // ----- 풍차 날개 (남동 마을 집) -----
    {
        static const Material BLADE = bo::mat({ 0.80f, 0.20f, 0.20f }, TEX_PANEL), FRAME = bo::mat({ 0.95f, 0.93f, 0.88f }, -1);
        glm::mat4 F = W * glm::translate(glm::mat4(1.0f), glm::vec3(68.5f, 18.0f, 46.2f)) * glm::rotate(glm::mat4(1.0f), t23 * 0.5f, glm::vec3(0, 0, 1));
        for (int k = 0; k < 4; ++k) {
            glm::mat4 B = F * glm::rotate(glm::mat4(1.0f), PI * 0.5f * k, glm::vec3(0, 0, 1));
            part(B, { 0, 5.0f, 0 }, { 0.3f, 9.0f, 0.3f }, FRAME);
            part(B, { 0.9f, 5.8f, 0 }, { 1.6f, 7.2f, 0.12f }, BLADE);
        }
    }
    // ----- 열기구 12개: 건물 둘레 레일을 돌고, 진행 방향으로 살짝 흔들림. 몸통 (줄무늬) + 버너 + 줄 넷 + 바구니 (안에 서서 탄다) -----
    {
        static const Material BAL[4] = { bo::mat({ 0.95f, 0.30f, 0.30f }, -1), bo::mat({ 0.98f, 0.80f, 0.25f }, -1),
                                         bo::mat({ 0.35f, 0.65f, 0.95f }, -1), bo::mat({ 0.55f, 0.85f, 0.45f }, -1) };
        static const Material WHITE = bo::mat({ 0.98f, 0.97f, 0.92f }, -1), ROD = bo::metal({ 0.92f, 0.93f, 0.95f });
        static const Material BASKET = bo::mat({ 0.65f, 0.45f, 0.25f }, TEX_PANEL, 2.0f), FIRE = bo::glow({ 1.0f, 0.6f, 0.2f }, 3.0f);
        for (int i = 0; i < NB; ++i) {
            glm::vec3 p = balloonPos(i, t23), q = balloonPos(i, t23 + 0.5f);
            float yaw = atan2f(q.x - p.x, q.z - p.z);
            float sway = 0.03f * sinf(t23 * 0.9f + i * 1.7f);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                          glm::rotate(glm::mat4(1.0f), sway, glm::vec3(1, 0, 0));
            const Material& m = BAL[i % 4];
            const float e = BAL_ENV, b = BAL_BASKET;
            part(F, { 0, -0.15f, 0 }, { 0.25f, 0.3f, 0.25f }, ROD);
            if (dm(MD_BALLOON, F * glm::translate(glm::mat4(1.0f), glm::vec3(0, BAL_BASKET - 0.15f, 0)))) continue;
            part(F, { 0, e, 0 }, { 4.8f, 3.4f, 4.8f }, m);
            part(F, { 0, e, 0 }, { 3.6f, 4.8f, 3.6f }, m);
            part(F, { 0, e, 0 }, { 4.9f, 0.5f, 4.9f }, WHITE);              // 줄무늬 띠
            part(F, { 0, e + 1.3f, 0 }, { 4.0f, 0.4f, 4.0f }, WHITE);
            part(F, { 0, e - 2.7f, 0 }, { 2.4f, 0.8f, 2.4f }, WHITE);        // 아래 목
            part(F, { 0, e - 3.3f, 0 }, { 0.5f, 0.35f, 0.5f }, FIRE);       // 버너
            for (float dx : { -0.85f, 0.85f }) for (float dz : { -0.85f, 0.85f }) part(F, { dx, (e - 3.1f + b) * 0.5f, dz }, { 0.06f, e - 3.1f - b, 0.06f }, ROD);
            part(F, { 0, b, 0 }, { 2.0f, 0.3f, 2.0f }, BASKET);                // 바닥 (충돌 상자와 같은 자리)
            for (float sgn : { -1.0f, 1.0f }) {                                // 바구니 벽 (허리 높이)
                part(F, { sgn * 0.95f, b + 0.55f, 0 }, { 0.1f, 0.8f, 2.0f }, BASKET);
                part(F, { 0, b + 0.55f, sgn * 0.95f }, { 2.0f, 0.8f, 0.1f }, BASKET);
            }
        }
    }
}

// 보이는 장식도 보이는 그대로 막는다 (build 끝, 둥근 도형 굽기 전). 장식 상자는 거의 solid = false 로 지어져 있어 플레이어·줄·적이 뚫고 지나갔다.
//   상자는 그대로 solid, 둥근 도형 (원기둥·구·원뿔) 은 안쪽에 드는 숨은 상자로 (모서리에 안 보이는 벽이 생기지 않게).
//   빼는 것: 물·폭포 (지나간다), 흔드는 해적선 (움직이는 상자가 맡는다), 0.5m 안 되는 잔장식. 포털 고리 둘레 3m 는 world.cpp 가 치운다
void solidifyDecor() {
    std::vector<int> kind(localBoxes.size(), -2);
    for (auto [i, k] : shTag) kind[i] = k;
    auto soft = [](const Box& b) {
        const glm::vec3 c = b.mat.color;
        if (b.mat.tex == TEX_GLASS && b.size.y < 0.6f) return true;                                       // 물 면
        if (b.mat.emissive > 0.0f && (glm::length(c - glm::vec3(0.6f, 0.85f, 1.0f)) < 0.02f || glm::length(c - glm::vec3(0.45f, 0.75f, 0.95f)) < 0.02f)) return true;   // 폭포·분수 물
        return false;
    };
    const size_t n = localBoxes.size();
    for (size_t i = 0; i < n; ++i) {
        Box b = localBoxes[i];
        if (b.solid || b.moving || (mdl[MD_SHIP] && i >= shipB0 && i < shipB1)) continue;
        if (std::max(b.size.x, std::max(b.size.y, b.size.z)) < 0.5f || soft(b)) continue;
        const int k = kind[i];
        auto inner = [&](glm::vec3 c, glm::vec3 sz) { Box h{ c, sz, HIDDEN, true }; h.hidden = true; localBoxes.push_back(h); };
        if (k == SH_CYL) inner(b.center, b.size * glm::vec3(0.8f, 1.0f, 0.8f));
        else if (k == SH_SPH) inner(b.center, b.size * 0.8f);
        else if (k == SH_CONE) {          // 아래 45% 는 반지름 절반 폭, 그 위 35% 는 4분의 1
            inner(b.center + glm::vec3(0, b.size.y * -0.275f, 0), b.size * glm::vec3(0.5f, 0.45f, 0.5f));
            inner(b.center + glm::vec3(0, b.size.y * 0.125f, 0), b.size * glm::vec3(0.25f, 0.35f, 0.25f));
        } else if (k == -2) localBoxes[i].solid = true;          // 상자 (모델 자리 숨은 상자 포함)
        else continue;
    }
}

void build() {
    roomOpen = true;                         // 껍데기 없음: 건물 벽·지붕이 방을 닫는다
    roomHalfLocal = glm::vec3(HX, ROOM_HALF + 12.5f, HZ);   // 아래로 12.5m 더 (지하 아이스링크 -10 까지)
    roomExtent = HX;
    shapes.clear(); shTag.clear(); segs.clear();
    preloadModels("assets/rooms/23/", { std::begin(MD_NAME), std::end(MD_NAME) });
    for (int k = 0; k < MD_N; ++k) mdl[k] = loadModel("assets/rooms/23/", MD_NAME[k]);
    plants.clear();
    for (int i = 0; i < 4; ++i) if (!tx[i]) tx[i] = loadTexture2D(std::string("assets/rooms/23/") + TX_NAME[i] + ".jpg", false);

    const Material FLOOR = PT(bo::mat({ 0.86f, 0.78f, 0.66f }, TEX_TILE, 3.0f, 0.3f, 32.0f), 14);      // 광장 베이지 돌 판석 (사진 텍스처)
    const Material ICE = PT(bo::mat({ 0.90f, 0.95f, 1.0f }, TEX_TILE, 8.0f, 0.6f, 64.0f), 10);
    const Material WALL = PT(bo::mat({ 0.78f, 0.62f, 0.47f }, TEX_PANEL, 8.0f), 15);
    const Material SLAB = PT(bo::mat({ 0.80f, 0.68f, 0.54f }, TEX_CONCRETE, 6.0f), 16);
    const Material CEIL = PT(bo::mat({ 0.10f, 0.30f, 0.33f }, TEX_PANEL, 6.0f), 18);      // 안: 짙은 청록 칠 천장, 밖: 초록 평지붕 (frag 18)
    const Material GLASS = PT(bo::mat({ 0.70f, 0.86f, 0.98f }, TEX_GLASS, 6.0f, 0.8f, 96.0f), 17);   // 천창: 낮빛에 빛나는 유리 + 창살 (frag 17)
    const Material RIB = bo::glow({ 0.86f, 0.89f, 0.90f }, 0.55f);     // 흰 철골: 금속이면 옆면이 따뜻한 빛에 갈색으로 보여 살짝 빛나게
    const Material RAIL = bo::metal({ 0.80f, 0.68f, 0.40f });
    const Material GLASSRAIL = bo::mat({ 0.75f, 0.88f, 0.92f }, TEX_GLASS, 3.0f, 0.8f, 96.0f);
    const Material TRACK = bo::metal({ 0.20f, 0.36f, 0.85f });
    const Material SUPPORT = bo::metal({ 0.85f, 0.85f, 0.88f });
    const Material ROAD = bo::mat({ 0.78f, 0.34f, 0.30f }, TEX_TILE, 3.0f);
    const Material GOLD = bo::metal({ 0.92f, 0.74f, 0.32f });
    const Material STAGE = bo::mat({ 0.55f, 0.20f, 0.28f }, TEX_PANEL, 4.0f);
    const Material CASTLE = PT(bo::mat({ 0.95f, 0.90f, 0.82f }, TEX_CONCRETE, 5.0f), 15);
    const Material ROOFBLUE = PT(bo::mat({ 0.10f, 0.26f, 0.80f }, TEX_TILE, 3.0f), 13);
    const Material SHOPS[5] = { bo::mat({ 0.95f, 0.78f, 0.62f }, TEX_PANEL), bo::mat({ 0.70f, 0.85f, 0.75f }, TEX_PANEL),
                                bo::mat({ 0.96f, 0.66f, 0.72f }, TEX_PANEL), bo::mat({ 0.72f, 0.80f, 0.95f }, TEX_PANEL),
                                bo::mat({ 0.98f, 0.90f, 0.60f }, TEX_PANEL) };
    const Material SIGNS[5] = { bo::glow({ 0.85f, 0.18f, 0.20f }, 0.7f), bo::glow({ 0.10f, 0.30f, 0.75f }, 0.7f), bo::glow({ 0.95f, 0.60f, 0.10f }, 0.6f),
                                bo::glow({ 0.15f, 0.55f, 0.35f }, 0.7f), bo::glow({ 0.60f, 0.20f, 0.60f }, 0.7f) };   // 간판: 가게마다 색 (하얗게 빛나면 회랑이 흰 띠로 보인다)

    // ===== 바닥·벽·지붕 =====
    Box fl{ glm::vec3(0.0f, PIT - 0.5f, 0.0f), glm::vec3(HX * 2.0f, 1.0f, HZ * 2.0f), ICE, true };      // 방 바닥 = 아이스링크
    // shellDir 를 주지 않는다: 바닥 면이 '막힌 면' 이 되면 게임이 땅을 월드 y 0 (광장) 아래로 못 내려가게 해서 링크로 내려갈 수 없다
    localBoxes.push_back(fl);
    bo::span({ -HX, 0, -HZ }, { HX, ROOF + 1.0f, -WZ }, WALL);
    bo::span({ -HX, 0, WZ }, { HX, ROOF + 1.0f, HZ }, WALL);
    bo::span({ -HX, 0, -WZ }, { -WX, ROOF + 1.0f, WZ }, WALL);
    bo::span({ WX, 0, -WZ }, { HX, ROOF + 1.0f, WZ }, WALL);
    // 광장 바닥 (윗면 0, 1.5m 줄) + 가운데 아이스링크 구덩이: 둘레 발코니 (-5) 는 바깥 타원과 링크 타원 사이
    for (float z = -HZ, dz; z < HZ - 0.01f; z += dz) {        // 구덩이 둘레는 0.5m 줄 (끝이 구덩이 벽 안에 숨게), 그 밖은 1.5m
        dz = fabsf(z + 0.75f) < PB + 2.0f ? 0.5f : 1.5f;
        float zc = z + dz * 0.5f, xo = halfW(PA, PB, zc), xi = halfW(PA * RINK, PB * RINK, zc);
        if (xo < 0.0f) { bo::span({ -HX, PIT, z }, { HX, 0.0f, z + dz }, FLOOR); continue; }
        bo::span({ -HX, PIT, z }, { -xo, 0.0f, z + dz }, FLOOR);
        bo::span({ xo, PIT, z }, { HX, 0.0f, z + dz }, FLOOR);
        if (xi < 0.0f) bo::span({ -xo, PIT, z }, { xo, TER, z + dz }, SLAB);
        else { bo::span({ -xo, PIT, z }, { -xi, TER, z + dz }, SLAB); bo::span({ xi, PIT, z }, { xo, TER, z + dz }, SLAB); }
    }
    // 평지붕: 천창 밖 띠 둘 (긴 쪽) + 양 끝 띠 + 반돔 모서리 칸 (3m 격자)
    bo::span({ -WX, ROOF, VB }, { WX, ROOF + 1.0f, WZ }, CEIL);
    bo::span({ -WX, ROOF, -WZ }, { WX, ROOF + 1.0f, -VB }, CEIL);
    for (float s : { -1.0f, 1.0f }) {
        bo::span({ s * (VL + VB), ROOF, -VB }, { s * WX, ROOF + 1.0f, VB }, CEIL);
        for (float x = VL; x < VL + VB; x += 3.0f)
            for (float z = -VB; z < VB; z += 3.0f) {
                float d;
                if (!inVault(s * (x + 1.5f), z + 1.5f, d)) bo::span({ s * x, ROOF, z }, { s * (x + 3.0f), ROOF + 1.0f, z + 3.0f }, CEIL);
            }
    }

    // ===== 천창: 원통 볼트 (z 3m 띠) + 양 끝 반돔 (3m 칸). 유리 판 + 흰 철골 아치 =====
    // 판은 칸 안에서 가장 낮은 곳 ~ 가장 높은 곳까지 세워 이웃 판과 틈이 없게 한다 (틈으로 지붕 위로 나가지 못하게)
    for (float z = -VB; z < VB; z += 3.0f) {
        float dMin = (z < 0.0f && z + 3.0f > 0.0f) ? 0.0f : std::min(fabsf(z), fabsf(z + 3.0f));
        float dMax = std::max(fabsf(z), fabsf(z + 3.0f));
        bo::span({ -VL, vaultY(dMax), z }, { VL, vaultY(dMin) + 0.4f, z + 3.0f }, GLASS);
    }
    for (float s : { -1.0f, 1.0f })
        for (float x = VL; x < VL + VB; x += 3.0f)
            for (float z = -VB; z < VB; z += 3.0f) {
                glm::vec2 lo(x - VL, z), hi(x + 3.0f - VL, z + 3.0f);      // 반돔 중심 기준 칸
                glm::vec2 nearP = glm::clamp(glm::vec2(0.0f), lo, hi);
                float dMin = glm::length(nearP);
                float dMax = glm::length(glm::max(glm::abs(lo), glm::abs(hi)));
                if (dMin >= VB) continue;
                bo::span({ s * x, vaultY(dMax), z }, { s * (x + 3.0f), vaultY(dMin) + 0.4f, z + 3.0f }, GLASS);
            }
    for (float x = -VL; x <= VL + 0.1f; x += 7.5f)       // 볼트 아치 (7.5m 마다)
        for (float z = -VB; z < VB; z += 1.5f) bo::box({ x, vaultY(z + 0.75f) - 0.5f, z + 0.75f }, { 0.6f, 0.7f, 1.6f }, RIB, false);
    for (float s : { -1.0f, 1.0f })                       // 반돔 갈비 (방사 7줄)
        for (int k = 0; k < 7; ++k) {
            float a = -PI * 0.5f + PI * k / 6.0f;
            for (float r = 0.75f; r < VB; r += 1.5f)
                bo::box({ s * (VL + cosf(a) * r), vaultY(r) - 0.5f, sinf(a) * r }, { 0.7f, 0.7f, 0.7f }, RIB, false);
        }
    for (float z : { -22.0f, -11.0f, 0.0f, 11.0f, 22.0f })   // 볼트 세로 보
        bo::span({ -VL, vaultY(z) - 0.9f, z - 0.3f }, { VL, vaultY(z) - 0.3f, z + 0.3f }, RIB, false);
    // 천창 처마 (c053): 청록 띠 + 아래 꼬마전구 줄. 볼트 긴 변 둘 + 양 끝 반원
    {
        const Material EAVE = bo::mat({ 0.12f, 0.50f, 0.52f }, TEX_PANEL, 4.0f, 0.4f, 48.0f);
        const Material BULB = bo::glow({ 1.0f, 0.85f, 0.55f }, 3.0f);
        for (float s : { -1.0f, 1.0f }) {
            bo::span({ -VL, ROOF - 1.4f, s * VB - 0.3f }, { VL, ROOF, s * VB + 0.3f }, EAVE, false);
            for (float x = -VL; x <= VL; x += 1.5f) bo::box({ x, ROOF - 1.6f, s * (VB - 0.4f) }, { 0.22f, 0.22f, 0.22f }, BULB, false);
            for (int k = 0; k < 48; ++k) {
                float a = -PI * 0.5f + PI * (k + 0.5f) / 48.0f;
                glm::vec3 c(s * (VL + cosf(a) * VB), ROOF - 0.7f, sinf(a) * VB);
                bo::box(c, { 2.4f, 1.4f, 2.4f }, EAVE, false);
                bo::box(c - glm::vec3(s * cosf(a), 0.0f, sinf(a)) * 0.6f - glm::vec3(0, 0.9f, 0), { 0.22f, 0.22f, 0.22f }, BULB, false);
            }
        }
    }

    // ===== 4층 회랑: 긴 벽 쪽 (|z| 57~75), 끝 벽 쪽 (|x| 116~130). 바닥판 + 발코니 난간 + 기둥 + 가게 =====
    for (float s : { -1.0f, 1.0f }) {
        for (int l = 1; l < 4; ++l) {
            bo::span({ -WX, LV[l] - 0.6f, s * GZ }, { WX, LV[l], s * WZ }, SLAB);
            bo::span({ s * GX, LV[l] - 0.6f, -GZ }, { s * WX, LV[l], GZ }, SLAB);
            glassBox({ 0.0f, LV[l] + 0.55f, s * GZ }, { 2.0f * GX, 1.1f, 0.12f }, GLASSRAIL);   // 유리 난간 (실제처럼 아래가 보이게) + 손잡이
            if (l == 3 && s > 0.0f)       // 4층 동쪽: 열기구 승강장 자리 (z -9~9) 를 튼다
                for (float sz : { -1.0f, 1.0f }) glassBox({ GX, LV[l] + 0.55f, sz * (GZ + 9.0f) * 0.5f }, { 0.12f, 1.1f, GZ - 9.0f }, GLASSRAIL);
            else glassBox({ s * GX, LV[l] + 0.55f, 0.0f }, { 0.12f, 1.1f, 2.0f * GZ }, GLASSRAIL);
            bo::span({ -GX, LV[l] + 1.1f, s * GZ - 0.1f }, { GX, LV[l] + 1.2f, s * GZ + 0.1f }, RAIL, false);
            bo::span({ s * GX - 0.1f, LV[l] + 1.1f, -GZ }, { s * GX + 0.1f, LV[l] + 1.2f, GZ }, RAIL, false);
        }
        for (float x = -GX; x <= GX + 0.1f; x += 14.5f) col(x, s * GZ, 0.0f, ROOF, 1.2f, SLAB);
        for (float z = -GZ; z <= GZ + 0.1f; z += 14.25f) col(s * GX, z, 0.0f, ROOF, 1.2f, SLAB);
        // 가게 앞면 (층마다, 벽에서 8m 깊이): 긴 벽 쪽 18m 폭, 끝 벽 쪽 14m
        int k = 0;
        for (int l = 0; l < 4; ++l) {
            for (float x = -WX + 4.0f; x < WX - 20.0f; x += 19.0f, ++k) {
                bo::span({ x, LV[l], s * (WZ - 8.0f) }, { x + 18.0f, LV[l] + 6.5f, s * WZ }, SHOPS[k % 5]);
                bo::span({ x + 2.0f, LV[l] + 5.2f, s * (WZ - 8.1f) }, { x + 16.0f, LV[l] + 6.2f, s * (WZ - 7.9f) }, SIGNS[(k * 3) % 5], false);
            }
            for (float z = -GZ + 4.0f; z < GZ - 14.0f; z += 15.0f, ++k)
                bo::span({ s * (WX - 7.0f), LV[l], z }, { s * WX, LV[l] + 6.5f, z + 14.0f }, SHOPS[k % 5]);
        }
        // 계단: 긴 벽 회랑 앞 (z = ±55.5) 을 따라 +x 로 한 층씩 (17칸 x 0.5m)
        for (int l = 0; l < 3; ++l) bo::stairs({ -100.0f + 20.0f * l, LV[l], s * 55.5f }, { 1, 0, 0 }, 17, 0.5f, 0.9f, 3.0f, SLAB);
        for (int l = 0; l < 3; ++l) bo::stairs({ 40.0f + 20.0f * l, LV[l], s * 55.5f }, { 1, 0, 0 }, 17, 0.5f, 0.9f, 3.0f, SLAB);
    }

    // ===== 퍼레이드 길 (1층 바닥 띠, 폭 8m): 아트리움 둘레 =====
    for (float s : { -1.0f, 1.0f }) {
        bo::span({ -100.0f, 0.0f, s * 36.0f }, { 100.0f, 0.06f, s * 44.0f }, ROAD, false);
        bo::span({ s * 100.0f, 0.0f, -44.0f }, { s * 108.0f, 0.06f, 44.0f }, ROAD, false);
    }

    // ===== 후렌치 레볼루션: 궤도 충돌 (안 보이는 상자, 겉모습은 draw) + 받침 + 북쪽 루프 =====
    const size_t trk0 = localBoxes.size();
    const int N = 220;
    for (int i = 0; i < N; ++i) {
        float t0 = 2.0f * PI * i / N, t1 = 2.0f * PI * (i + 1) / N;
        glm::vec3 a = coaster(t0), b = coaster(t1);
        if (fabsf(t0 - PI * 1.5f) < 0.10f) continue;                        // 루프 자리 (아래에서 따로)
        beam(a, b, 1.2f, TRACK);
        if (i % 8 == 0) col(a.x, a.z, 0.0f, a.y - 0.6f, 0.8f, SUPPORT);
    }
    {
        glm::vec3 c = coaster(PI * 1.5f) + glm::vec3(0.0f, 6.0f, 0.0f);     // 루프 (반지름 6, x-y 평면, 꼭대기 30m < 지붕)
        glm::vec3 p0 = coaster(PI * 1.5f - 0.10f), p1 = coaster(PI * 1.5f + 0.10f);
        glm::vec3 prev = p0;
        for (int k = 0; k <= 36; ++k) {
            float a = -PI * 0.5f + 2.0f * PI * k / 36.0f;
            glm::vec3 q = c + glm::vec3(cosf(a), sinf(a), 0.0f) * 6.0f;
            beam(prev, q, 1.2f, TRACK);
            prev = q;
        }
        beam(prev, p1, 1.2f, TRACK);
        col(c.x - 7.5f, c.z, 0.0f, c.y, 1.0f, SUPPORT);
        col(c.x + 7.5f, c.z, 0.0f, c.y, 1.0f, SUPPORT);
    }
    for (size_t k = trk0; k < localBoxes.size(); ++k)       // beam 상자 (1.2 정육면체) 만 숨긴다. 받침 기둥은 보인다
        if (localBoxes[k].size == glm::vec3(1.2f)) localBoxes[k].hidden = true;
    // 승강장 (동쪽 끝, 궤도 높이)
    {
        glm::vec3 p = coaster(0.0f);
        bo::slab(p.x - 5.5f, 0.0f, p.y, 9.0f, 14.0f, SLAB, 0.8f);      // 윗면 = 궤도 높이, 열차 옆 (x 109) 까지
        bo::stairs({ p.x - 11.5f, 0.0f, -14.0f }, { 0, 0, 1 }, (int)(p.y / 0.5f), 0.5f, 0.6f, 3.0f, SLAB);
    }

    // ===== 열기구 여행: 건물 둘레 천장 레일 (33.3m, 둥근 네모 223 x 106) + 지붕에 매단 걸이 + 4층 동쪽 승강장 =====
    {
        const float P = rrectLen(BAL_X, BAL_Z, BAL_R);
        const int NR = (int)(P / 2.0f);
        for (int i = 0; i < NR; ++i) {
            glm::vec3 a = rrect(P * i / NR, BAL_X, BAL_Z, BAL_R, BR_Y + 0.2f), b = rrect(P * (i + 1) / NR, BAL_X, BAL_Z, BAL_R, BR_Y + 0.2f);
            beam(a, b, 0.6f, RIB, false);
            if (i % 5 == 0) bo::box({ a.x, (BR_Y + 0.5f + ROOF) * 0.5f, a.z }, { 0.15f, ROOF - BR_Y - 0.5f, 0.15f }, RIB, false);
        }
        // 승강장: 4층 동쪽 끝 회랑 (25.5) 에서 바구니 자리까지 내민 판 + 양옆 난간 + 간판
        bo::span({ BAL_X + 1.3f, LV[3] - 0.5f, -9.0f }, { GX, LV[3], 9.0f }, SLAB);
        for (float z : { -9.0f, 9.0f }) glassBox({ (BAL_X + 1.3f + GX) * 0.5f, LV[3] + 0.55f, z }, { GX - BAL_X - 1.3f, 1.1f, 0.12f }, GLASSRAIL);
        bo::span({ GX - 0.2f, LV[3] + 3.0f, -5.0f }, { GX, LV[3] + 4.4f, 5.0f }, bo::glow({ 1.0f, 0.45f, 0.55f }, 1.4f), false);
        bo::light({ BAL_X + 2.0f, LV[3] + 3.0f, 0.0f }, { 1.0f, 0.8f, 0.6f }, 14.0f);
    }
    for (int i = 0; i < NB; ++i) {          // 열기구는 draw 에서 그리고, 충돌은 따라 움직이는 숨은 상자 (몸통·바구니 바닥)
        movingBox(i * 2, balloonPos(i, 0.0f) + glm::vec3(0, BAL_ENV, 0), { 4.8f, 4.8f, 4.8f });
        movingBox(i * 2 + 1, balloonPos(i, 0.0f) + glm::vec3(0, BAL_BASKET, 0), { 2.0f, 0.3f, 2.0f });
    }
    // 탈것 위에 올라탄다: 지프·보트 (왕복 방향이 x 라 길쭉하게), 장난감 기차 4칸, 모노레일 3칸 (지붕), 로티 트레인 4칸, 통나무배 6척 (도는 것은 네모 상자)
    movingBox(JEEP_ID, movingPos(JEEP_ID, 0.0f), { 3.6f, 1.7f, 1.9f });
    movingBox(BOAT_ID, movingPos(BOAT_ID, 0.0f), { 4.2f, 1.2f, 1.8f });
    for (int i = 0; i < 4; ++i) movingBox(TOY_ID + i, movingPos(TOY_ID + i, 0.0f), { 1.4f, 0.8f, 1.4f });
    for (int i = 0; i < 3; ++i) movingBox(MONO_ID + i, movingPos(MONO_ID + i, 0.0f), { 3.4f, 3.0f, 3.4f });
    for (int i = 0; i < 4; ++i) movingBox(LOTTY_ID + i, movingPos(LOTTY_ID + i, 0.0f), { 2.0f, 1.6f, 2.0f });
    for (int i = 0; i < NLOG; ++i) movingBox(LOG_ID + i, movingPos(LOG_ID + i, 0.0f), { 2.2f, 1.2f, 2.2f });
    buildCoasterPath();
    const struct { int id0, n; glm::vec3 sz; } MV[] = {
        { COAST_ID, 5, glm::vec3(2.2f) }, { HORSE_ID, 28, { 1.6f, 2.2f, 1.6f } }, { GOND_ID, 8, { 0.9f, 0.8f, 0.7f } }, { MHORSE_ID, 4, { 1.0f, 1.2f, 1.0f } },
        { BASK_ID, 6, { 1.9f, 1.3f, 1.9f } }, { EUR_ID, 6, { 1.6f, 1.2f, 1.6f } }, { DROP_ID, 1, { 5.0f, 1.3f, 5.0f } }, { FISH_ID, 6, { 1.3f, 1.0f, 1.3f } },
        { SWING_ID, 1, { 6.0f, 1.6f, 2.2f } }, { PUFF_ID, 4, { 1.4f, 1.2f, 1.4f } }, { SHIP_ID, mdl[MD_SHIP] ? 4 : 0, { 3.4f, 3.4f, 5.0f } },
        { SHIP_ID + 4, mdl[MD_SHIP] ? 1 : 0, { 2.0f, 4.0f, 1.0f } }, { MILL_ID, 8, { 2.4f, 2.4f, 0.6f } } };
    for (const auto& m : MV) for (int i = 0; i < m.n; ++i) movingBox(m.id0 + i, movingPos(m.id0 + i, 0.0f), m.sz);
    for (int i = 0; i < NBUMP; ++i) {        // 범퍼카 위에 올라탄다 (윗면 1.2m, 차는 draw 에서 그린다)
        glm::vec2 q = bumpPos(i, 0.0f);
        movingBox(BUMP_ID + i, { q.x, (0.3f + BUMP_TOP) * 0.5f, q.y }, { 1.9f, BUMP_TOP - 0.3f, 2.1f });
    }

    // ===== 회전목마 (카멜롯, 지름 20m): 받침·가운데 기둥 고정, 말·지붕은 draw 에서 돈다. 지붕 충돌은 숨은 상자 =====
    {
        const float cx = CAR_X;
        size_t c0 = localBoxes.size();
        bo::box({ cx, 0.4f, 0 }, { 20.0f, 0.8f, 14.0f }, GOLD);
        bo::box({ cx, 0.4f, 0 }, { 14.0f, 0.8f, 20.0f }, GOLD);
        hideFrom(c0);
        rbox(SH_CYL, { cx, 0.4f, 0 }, { 20.0f, 0.8f, 20.0f }, GOLD, false);
        col(cx, 0.0f, 0.8f, 9.0f, 2.0f, GOLD);
        Box roofB{ glm::vec3(cx, 10.6f, 0.0f), glm::vec3(18.0f, 1.4f, 18.0f), GOLD, true };
        roofB.hidden = true;
        localBoxes.push_back(roofB);
        bo::light({ cx, 8.0f, 0.0f }, { 1.0f, 0.8f, 0.5f }, 30.0f);
    }

    // ===== 가든 스테이지 (서쪽 반돔 아래) + 성 모양 배경 =====
    bo::span({ -106.0f, 0.0f, -16.0f }, { -94.0f, 1.5f, 16.0f }, STAGE);
    bo::span({ -116.8f, 0.0f, -18.0f }, { -113.3f, 22.0f, 18.0f }, CASTLE);      // 코스터 (x -110 ± 1.3) 뒤로 붙임
    for (float z : { -16.0f, -6.0f, 6.0f, 16.0f }) {
        col(-115.05f, z, 0.0f, 25.5f, 3.5f, CASTLE);
        rbox(SH_CONE, { -115.05f, 26.75f, z }, { 4.2f, 2.5f, 4.2f }, ROOFBLUE);            // 꼭대기 28 < 열기구 몸통 밑 28.2
    }
    bo::light({ -100.0f, 12.0f, 0.0f }, { 1.0f, 0.6f, 0.8f }, 35.0f);

    // ===== 조명: 천창 낮빛 + 회랑 따뜻한 빛 =====
    for (float x = -90.0f; x <= 90.0f; x += 60.0f) bo::light({ x, 40.0f, 0.0f }, { 1.0f, 0.97f, 0.9f }, 85.0f);
    for (float s : { -1.0f, 1.0f })
        for (float x = -100.0f; x <= 100.0f; x += 50.0f)
            for (int l = 0; l < 4; l += 2) bo::light({ x, LV[l] + 6.0f, s * 58.0f }, { 0.45f, 0.36f, 0.26f }, 35.0f);   // 가게 앞 벽에 바짝 붙으면 하얀 띠가 생긴다
    details();
    bakePlants();
    solidifyDecor();
    bakeShapes();
    buildShapeMeshes();
    for (const Mesh& m : shMesh) registerInstanced(&m);
}

}  // namespace r23

REGISTER_ROOM(RoomDef{ 23, "LOTTE WORLD", "rooms/room_23.frag", r23::build, r23::update, r23::draw, STYLE_OW, r23::PORTALS });
