// 23번 칸: 롯데월드 어드벤처 실내 — 실측 1:1 프로토타입 (상자만). 규격 출처는 assets/rooms/23/LAYOUT.md "실측 규격 (v2)"
//   방은 건물 크기에 맞춘 직사각형 262 x 152m (방 5 처럼 roomHalfLocal, 건물 벽·지붕이 방을 닫는다). 방 x = 천창 긴 축
//   건물  : 260 x 150m, 평지붕 = 천창 처마 34.1m. 실내 1F~4F (층고 8.5m: 0 / 8.5 / 17 / 25.5)
//   천창  : 스타디움 모양 216 x 66m = 가운데 원통 볼트 150m (|x| < 75) + 양 끝 반돔 (반지름 33m).
//           단면은 원호: 처마 34.1m → 꼭대기 52.6m (반지름 38.7m 원, 브이월드 3D 단면과 ±0.4m)
//   아트리움: 천창 아래가 4층 높이로 뚫린 광장. 천창 밖 (|z| 33~57) 은 평지붕 아래 놀이 구역,
//           긴 벽 (|z| > 57) 과 양 끝 벽 (|x| > 116) 은 4층 회랑 (가게 앞 발코니)
//   놀이기구 (자리는 공식 지도·사진 보고 어림, 크기는 알려진 값):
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

const float HX = 131.0f, HZ = 76.0f;            // 방 반경 (벽 바깥면)
const float WX = 130.0f, WZ = 75.0f;            // 벽 안쪽면 (건물 260 x 150)
const float ROOF = 34.1f, CROWN = 52.6f;        // 평지붕·천창 처마 / 천창 꼭대기
const float VB = 33.0f, VL = 75.0f;             // 천창 반폭, 원통 볼트 반길이 (끝 반돔 중심 x = ±75)
const float LV[4] = { 0.0f, 8.5f, 17.0f, 25.5f };   // 층 바닥
const float GZ = 57.0f, GX = 116.0f;            // 회랑 안쪽 끝 (긴 벽 쪽 z, 끝 벽 쪽 x)
const float PIT = -10.0f, TER = -5.0f;          // 아이스링크 바닥 (지하), 링크 둘레 발코니. 광장 = 0
const float PA = 40.0f, PB = 23.0f, RINK = 0.82f;   // 구덩이 바깥 타원 (광장 가장자리) 반경, 링크 = 그 0.82 배 (66 x 38m, 실제 65 x 36m)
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
    for (int i = 0; i < n; ++i) bo::box(glm::mix(a, b, (i + 0.5f) / n), glm::vec3(w), m, solid);
}

// 후렌치 레볼루션 궤도 (t 0~2π). 아트리움을 감는 타원 + 언덕 (6~18m)
glm::vec3 coaster(float t) { return { 110.0f * cosf(t), 12.0f + 6.0f * sinf(3.0f * t), 50.0f * sinf(t) }; }

// ===================================================================
// 세부 (블록만): 유럽 거리 가게 정면, 발코니 난간 기둥·등, 천장 보, 퍼레이드 가로등, 광장 소품,
//   코스터 침목·열차, 매달린 모노레일, 해적선·파라오 신전·정글 바위산·범퍼카 (공원 구역 네 귀퉁이)
// ===================================================================
Material M(glm::vec3 c, int tex = TEX_PANEL, float sc = 4.0f) { return bo::mat(c, tex, sc); }

// 가게 하나의 정면: 바닥 y0, 정면 위치 f (법선 n 쪽으로 튀어나옴), 정면 가로 구간 [a, b] (가로축 alongX 면 x, 아니면 z)
void shopFront(float y0, float f, float n, float a, float b, bool alongX, int k, bool gable) {
    static const glm::vec3 AWN[6] = { { 0.85f, 0.20f, 0.22f }, { 0.15f, 0.45f, 0.30f }, { 0.20f, 0.35f, 0.70f },
                                      { 0.90f, 0.55f, 0.15f }, { 0.55f, 0.25f, 0.55f }, { 0.10f, 0.55f, 0.60f } };
    const Material AW = M(AWN[k % 6], -1), AW2 = M({ 0.97f, 0.95f, 0.90f }, -1);
    const Material TRIM = M({ 0.98f, 0.96f, 0.92f }, TEX_CONCRETE), DOOR = M({ 0.30f, 0.20f, 0.14f }, TEX_PANEL);
    const Material WIN = bo::glow({ 1.0f, 0.86f, 0.60f }, 1.4f), DARK = M({ 0.25f, 0.28f, 0.32f }, TEX_GLASS);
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
    const Material TRUNK = M({ 0.45f, 0.32f, 0.22f }, TEX_CONCRETE), LEAF = M({ 0.30f, 0.58f, 0.30f }, TEX_CONCRETE, 2.0f);
    const Material POT = M({ 0.80f, 0.55f, 0.40f }, TEX_TILE);
    bo::box({ x, 0.5f, z }, { 2.6f, 1.0f, 2.6f }, POT);
    bo::column(x, z, 1.0f, h * 0.6f, 0.5f, TRUNK);
    bo::box({ x, h * 0.62f, z }, { 3.4f, 1.6f, 3.4f }, LEAF, false);
    bo::box({ x, h * 0.80f, z }, { 2.6f, 1.6f, 2.6f }, LEAF, false);
    bo::box({ x, h * 0.95f, z }, { 1.4f, 1.0f, 1.4f }, LEAF, false);
}

void lampPost(float x, float z, float h) {
    const Material POLE = bo::metal({ 0.15f, 0.22f, 0.18f });
    bo::column(x, z, 0.0f, h, 0.25f, POLE);
    bo::box({ x, h - 0.5f, z }, { 1.6f, 0.15f, 0.15f }, POLE, false);
    for (float s : { -0.75f, 0.75f }) bo::box({ x + s, h - 0.9f, z }, { 0.5f, 0.6f, 0.5f }, bo::glow({ 1.0f, 0.85f, 0.55f }, 2.5f), false);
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
    bo::column(x, z, 1.4f, 3.4f, 0.12f, UMB);
    bo::box({ x, 3.4f, z }, { 3.2f, 0.25f, 3.2f }, UMB, false);
    bo::box({ x, 3.6f, z }, { 2.0f, 0.25f, 2.0f }, STRIPE, false);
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
    const Material SHOPW = bo::glow({ 1.0f, 0.90f, 0.70f }, 1.0f), SHOPD = M({ 0.25f, 0.27f, 0.30f }, TEX_GLASS);
    const int N = 160;
    auto ring = [&](float e, float y0, float y1, const Material& m, bool solid, int every = 1, int on = 1, bool glassy = false) {
        for (int i = 0; i < N; ++i) {
            if ((i % every) >= on) continue;
            glm::vec3 a = ell(PA * e, PB * e, 2.0f * PI * i / N, y0), b = ell(PA * e, PB * e, 2.0f * PI * (i + 1) / N, y0);
            glm::vec3 lo = glm::min(a, b) - glm::vec3(0.15f, 0, 0.15f), hi = glm::max(a, b) + glm::vec3(0.15f, 0, 0.15f);
            hi.y = y1;
            addBox((lo + hi) * 0.5f, hi - lo, m, solid);      // 가운데가 바닥 포털 자리에 걸려도 빠지지 않게 addBox 로
            localBoxes.back().glassy = glassy;
        }
    };
    // 링크 둘레 판 (청록, 1.1m) + 위 손잡이
    ring(RINK * 0.985f, PIT, PIT + 1.1f, BOARD, true);
    ring(RINK * 0.985f, PIT + 1.1f, PIT + 1.25f, WHITE, false);
    // 지하 2층 (링크 높이) 가게 창, 발코니 앞 빨간 띠·흰 줄 + 유리 난간
    ring(RINK * 1.01f, PIT + 2.2f, PIT + 4.4f, SHOPW, false, 4, 2);
    ring(RINK * 1.01f, PIT + 2.2f, PIT + 4.4f, SHOPD, false, 4, 4);
    ring(RINK * 1.0f, TER - 1.4f, TER - 0.2f, RED, false);
    ring(RINK * 1.0f, TER - 0.2f, TER, WHITE, false);
    ring(RINK * 1.03f, TER, TER + 1.0f, GLASSR, true, 1, 1, true);
    ring(RINK * 1.03f, TER + 1.0f, TER + 1.15f, BRASS, false);
    // 지하 1층 (발코니) 가게 창, 광장 앞 빨간 띠 + 유리 난간 (광장 가장자리)
    ring(1.01f, TER + 1.0f, TER + 3.6f, SHOPW, false, 4, 2);
    ring(1.01f, TER + 1.0f, TER + 3.6f, SHOPD, false, 4, 4);
    ring(1.0f, -1.6f, -0.2f, RED, false);
    ring(1.0f, -0.2f, 0.0f, WHITE, false);
    ring(1.03f, 0.0f, 1.0f, GLASSR, true, 1, 1, true);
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
        bo::box({ gx, -1.3f, 0 }, { 12.0f, 2.6f, 8.0f }, WHITE);
        bo::box({ gx, -1.3f, 0 }, { 8.0f, 2.6f, 12.0f }, WHITE);
        bo::box({ gx, -1.6f, 0 }, { 12.2f, 1.2f, 8.2f }, BAND, false);
        bo::box({ gx, -1.6f, 0 }, { 8.2f, 1.2f, 12.2f }, BAND, false);
        bo::span({ gx + 5.0f, -0.6f, -2.0f }, { PA + 1.0f, 0.0f, 2.0f }, WHITE);
        bo::box({ gx, 0.8f, 0 }, { 3.0f, 1.6f, 3.0f }, WHITE);
        const float R = 4.5f, cy = 6.2f;
        for (float y = -R + 0.5f; y < R; y += 1.0f) {
            float r = sqrtf(R * R - y * y);
            const Material& gm = fabsf(y) < 0.6f ? BRASS : WHITE;
            bo::box({ gx, cy + y, 0 }, { 2.0f * r * 0.86f, 1.0f, 2.0f * r * 0.86f }, gm);
            bo::box({ gx, cy + y, 0 }, { 2.0f * r, 1.0f, 2.0f * r * 0.55f }, gm, false);
            bo::box({ gx, cy + y, 0 }, { 2.0f * r * 0.55f, 1.0f, 2.0f * r }, gm, false);
        }
        static const glm::vec3 FC[4] = { { 0.9f, 0.2f, 0.25f }, { 0.98f, 0.8f, 0.2f }, { 0.25f, 0.5f, 0.9f }, { 0.3f, 0.75f, 0.4f } };
        for (int k = 0; k < 8; ++k) {     // 받침 둘레 깃발
            float a = 2.0f * PI * k / 8;
            glm::vec3 p(gx + cosf(a) * 5.4f, 0.0f, sinf(a) * 5.4f);
            bo::box({ p.x, 1.6f, p.z }, { 0.08f, 3.2f, 0.08f }, BRASS, false);
            bo::box({ p.x, 2.8f, p.z + 0.5f }, { 0.05f, 0.7f, 1.0f }, M(FC[k % 4], -1), false);
        }
        bo::light({ gx, 12.0f, 0.0f }, { 1.0f, 0.9f, 0.75f }, 25.0f);
    }
    // 링크 위: 눈 덩이 넷 + 정빙기 (엄폐, 링크 절반 이상은 비움)
    const Material SNOW = M({ 0.95f, 0.97f, 1.0f }, TEX_CONCRETE, 2.0f);
    for (glm::vec2 p : { glm::vec2(-12, -8), glm::vec2(12, 8), glm::vec2(-12, 9), glm::vec2(12, -9) })
        bo::box({ p.x, PIT + 0.75f, p.y }, { 3.0f, 1.5f, 3.0f }, SNOW);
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
void cone(float x, float z, float y0, float r, float h, const Material& m) {     // 원뿔 지붕 (줄어드는 상자)
    const int n = 6;
    for (int j = 0; j < n; ++j) {
        float w = 2.0f * r * (1.0f - (float)j / n);
        bo::box({ x, y0 + h * (j + 0.5f) / n, z }, { w, h / n, w }, m, false);
    }
    bo::box({ x, y0 + h + 0.6f, z }, { 0.12f, 1.2f, 0.12f }, bo::metal({ 0.9f, 0.75f, 0.4f }), false);
}
void plazaDetails() {
    const Material WHITE = M({ 0.97f, 0.96f, 0.94f }, TEX_PANEL), TEAL = M({ 0.25f, 0.62f, 0.62f }, TEX_TILE, 2.0f);
    const Material CREAM = M({ 0.94f, 0.88f, 0.76f }, TEX_CONCRETE, 3.0f), BLUER = M({ 0.25f, 0.42f, 0.85f }, TEX_TILE, 2.0f);
    const Material LAMPG = bo::glow({ 1.0f, 0.90f, 0.65f }, 1.8f), BRASS = bo::metal({ 0.90f, 0.75f, 0.40f });
    static const glm::vec3 FC[5] = { { 0.9f, 0.2f, 0.35f }, { 0.98f, 0.75f, 0.2f }, { 0.25f, 0.55f, 0.9f }, { 0.3f, 0.75f, 0.4f }, { 0.7f, 0.35f, 0.85f } };
    // 링크 둘레 등대탑 (30도 마다, 지구본 다리 자리 빼고) + 그 사이 깃발 가로등
    for (int k = 0; k < 12; ++k) {
        float th = 2.0f * PI * k / 12;
        if (k != 0) {
            glm::vec3 p = ell(PA * 1.08f, PB * 1.08f, th, 0.0f);
            bo::column(p.x, p.z, 0.0f, 3.8f, 1.6f, WHITE);
            bo::box({ p.x, 4.0f, p.z }, { 1.9f, 0.4f, 1.9f }, TEAL);
            bo::box({ p.x, 4.7f, p.z }, { 1.1f, 1.0f, 1.1f }, LAMPG, false);
            cone(p.x, p.z, 5.2f, 1.1f, 1.6f, TEAL);
        }
        glm::vec3 q = ell(PA * 1.08f, PB * 1.08f, th + PI / 12.0f, 0.0f);
        lampPost(q.x, q.z, 5.0f);
        bo::box({ q.x, 3.4f, q.z }, { 0.9f, 2.2f, 0.06f }, M(FC[k % 5], -1), false);
    }
    // 화분 나무 고리 (7.5도 마다, 지구본 다리·무대 쪽 시야는 비움)
    for (int k = 0; k < 48; ++k) {
        float th = 2.0f * PI * k / 48;
        float d = fabsf(remainderf(th, 2.0f * PI));
        if (d < 0.2f || fabsf(d - PI) < 0.25f) continue;
        glm::vec3 p = ell(PA * 1.22f, PB * 1.22f, th, 0.0f);
        tree(p.x, p.z, 7.5f);
    }
    // 천창을 받치는 흰 원기둥: 볼트 가장자리 (z ±33) 15m 마다 + 반돔 둘레 (코스터·승강장·무대 자리 빼고)
    auto pillar = [&](float x, float z) {
        float zc = 50.0f * sqrtf(std::max(0.0f, 1.0f - x * x / 12100.0f));
        if (fabsf(zc - fabsf(z)) < 3.5f) return;
        if (x > 96.0f && fabsf(z) < 16.0f) return;
        if (x < -90.0f && fabsf(z) < 20.0f) return;
        bo::box({ x, ROOF * 0.5f, z }, { 1.8f, ROOF, 1.8f }, WHITE);
        bo::box({ x, ROOF * 0.5f, z }, { 2.2f, ROOF, 1.2f }, WHITE, false);
        bo::box({ x, ROOF * 0.5f, z }, { 1.2f, ROOF, 2.2f }, WHITE, false);
        bo::box({ x, 0.5f, z }, { 2.8f, 1.0f, 2.8f }, CREAM);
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
        bo::box({ x, 0.75f, z }, { 1.3f, 0.1f, 1.3f }, TAB);
        bo::box({ x, 0.37f, z }, { 0.15f, 0.75f, 0.15f }, BRASS, false);
        for (glm::vec2 c : { glm::vec2(1.1f, 0), glm::vec2(-1.1f, 0), glm::vec2(0, 1.1f), glm::vec2(0, -1.1f) })
            bo::box({ x + c.x, 0.25f, z + c.y }, { 0.5f, 0.5f, 0.5f }, CH, false);
        bo::box({ x, 1.6f, z }, { 0.08f, 1.8f, 0.08f }, BRASS, false);
        bo::box({ x, 2.55f, z }, { 2.8f, 0.15f, 2.8f }, TAB, false);
        bo::box({ x, 2.7f, z }, { 1.6f, 0.15f, 1.6f }, TAB, false);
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
        for (float z : { 19.5f, 23.0f, 27.0f, 30.5f }) bo::column(111.6f, z, 0.8f, 14.0f, 0.9f, CREAM);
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
    tudor(55.0f, 71.0f, -46.0f, 1.0f, 7.5f, 11.0f, { 0.86f, 0.74f, 0.55f }, { 0.25f, 0.60f, 0.62f });     // 북동: 청록 지붕 샬레
    {   // 남서: 파란 원뿔 탑 성
        bo::span({ -70.0f, 0.0f, 46.5f }, { -56.0f, 14.0f, 53.5f }, CREAM);
        for (float x = -69.0f; x <= -56.9f; x += 2.0f) bo::box({ x, 14.6f, 46.8f }, { 1.0f, 1.2f, 0.6f }, CREAM, false);
        for (float x : { -70.0f, -56.0f }) { bo::column(x, 47.0f, 0.0f, 19.0f, 3.2f, CREAM); cone(x, 47.0f, 19.0f, 2.0f, 6.0f, BLUER); }
        bo::column(-63.0f, 50.0f, 0.0f, 23.0f, 4.0f, CREAM);
        cone(-63.0f, 50.0f, 23.0f, 2.6f, 8.0f, BLUER);
        for (float x = -68.0f; x < -58.0f; x += 3.0f) bo::span({ x, 5.0f, 46.4f }, { x + 1.2f, 8.0f, 46.5f }, M({ 0.25f, 0.35f, 0.65f }, TEX_GLASS), false);
        bo::span({ -64.5f, 0.0f, 46.4f }, { -61.5f, 4.0f, 46.5f }, M({ 0.35f, 0.22f, 0.15f }, TEX_PANEL), false);
    }
    {   // 북서: 초록 돔 궁전
        const Material GREEN = M({ 0.35f, 0.70f, 0.55f }, TEX_TILE, 2.0f);
        bo::span({ -71.0f, 0.0f, -53.5f }, { -55.0f, 17.0f, -46.0f }, CREAM);
        bo::span({ -71.5f, 17.0f, -54.0f }, { -54.5f, 18.0f, -45.5f }, CREAM);
        for (int f = 0; f < 3; ++f)
            for (float x = -70.0f; x < -56.0f; x += 2.6f)
                bo::span({ x, 2.0f + f * 5.0f, -46.1f }, { x + 1.3f, 4.6f + f * 5.0f, -45.95f }, f == 0 ? M({ 0.35f, 0.22f, 0.15f }, TEX_PANEL) : bo::glow({ 1.0f, 0.88f, 0.62f }, 0.9f), false);
        for (float x = -70.0f; x <= -55.9f; x += 3.5f) bo::column(x, -45.7f, 0.0f, 17.0f, 0.7f, WHITE);
        const float R = 5.0f;
        for (float y = 0.0f; y < R; y += 0.8f) {
            float r = sqrtf(R * R - y * y);
            bo::box({ -63.0f, 18.4f + y, -50.0f }, { 2.0f * r, 0.8f, 2.0f * r }, GREEN, false);
        }
        bo::box({ -63.0f, 24.2f, -50.0f }, { 1.4f, 1.6f, 1.4f }, CREAM, false);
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

void details() {
    const Material RAILM = bo::metal({ 0.80f, 0.68f, 0.40f }), BEAM = M({ 0.75f, 0.73f, 0.70f }, TEX_CONCRETE);
    const Material LAMP = bo::glow({ 1.0f, 0.88f, 0.62f }, 2.2f), STRIPL = bo::glow({ 1.0f, 0.95f, 0.85f }, 1.6f);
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
    // ----- 평지붕 밑 보 (10m 격자) + 매달린 등 -----
    for (float s : { -1.0f, 1.0f }) {
        for (float x = -WX; x <= WX; x += 10.0f) bo::span({ x - 0.4f, ROOF - 1.2f, s * VB }, { x + 0.4f, ROOF, s * WZ }, BEAM, false);
        for (float z = VB; z <= WZ; z += 10.0f) bo::span({ -WX, ROOF - 0.8f, s * z - 0.3f }, { WX, ROOF, s * z + 0.3f }, BEAM, false);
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
    queueRails(72.0f, -21.0f, 5, 10.0f);       // 회전목마 대기줄
    queueRails(85.0f, -24.0f, 6, 10.0f);       // 코스터 승강장 대기줄
    pitDetails();
    plazaDetails();

    // ----- 코스터: 침목 + 승강장 지붕·간판 (열차는 draw 에서 달린다) -----
    {
        const Material TIE = bo::metal({ 0.85f, 0.85f, 0.88f });
        for (int i = 0; i < 220; i += 2) {
            float t = 2.0f * PI * i / 220;
            if (fabsf(t - PI * 1.5f) < 0.12f) continue;
            glm::vec3 a = coaster(t);
            bo::box(a + glm::vec3(0, -0.7f, 0), { 1.8f, 0.2f, 1.8f }, TIE, false);
        }
        glm::vec3 p = coaster(0.0f);
        bo::span({ p.x - 4.0f, p.y + 4.5f, -12.0f }, { p.x + 4.0f, p.y + 5.0f, 12.0f }, M({ 0.20f, 0.36f, 0.85f }, TEX_PANEL), false);   // 승강장 지붕
        for (float z : { -11.5f, 11.5f }) for (float dx : { -3.5f, 3.5f }) bo::column(p.x + dx, z, p.y - 1.0f, p.y + 4.5f, 0.3f, TIE);
        bo::span({ p.x - 3.0f, p.y + 5.0f, -4.0f }, { p.x + 3.0f, p.y + 7.0f, 4.0f }, bo::glow({ 1.0f, 0.3f, 0.35f }, 2.0f), false);   // 간판
    }
    // ----- 모노레일: 구덩이 둘레 타원 (56 x 36), 기둥 위 7.5m. 청록 기둥·회색 레일 (열차는 draw) -----
    {
        const Material MRAIL = M({ 0.62f, 0.66f, 0.66f }, TEX_CONCRETE), MPOST = M({ 0.45f, 0.68f, 0.66f }, TEX_PANEL);
        const int NM = 120;
        for (int i = 0; i < NM; ++i) {
            glm::vec3 a = ell(MA, MBZ, 2.0f * PI * i / NM, MONO_Y - 0.6f), b = ell(MA, MBZ, 2.0f * PI * (i + 1) / NM, MONO_Y - 0.6f);
            bo::span(glm::min(a, b) - glm::vec3(0.6f, 0.6f, 0.6f), glm::max(a, b) + glm::vec3(0.6f, 0.6f, 0.6f), MRAIL);
            if (i % 5 == 0) {
                bo::column(a.x, a.z, 0.0f, MONO_Y - 1.2f, 0.9f, MPOST);
                bo::box({ a.x, MONO_Y - 1.4f, a.z }, { 2.4f, 0.5f, 2.4f }, MPOST, false);
            }
        }
    }
    // ----- 회전목마 더: 조명 띠, 꼭대기 깃발 (말·기둥·지붕은 draw 에서 돌린다) -----
    {
        const float cx = CAR_X;
        const Material BULB = bo::glow({ 1.0f, 0.85f, 0.55f }, 0.7f);    // 지붕 밑 꼬마전구 띠 (너무 밝으면 블룸으로 하얗게 번진다)
        bo::box({ cx, 8.6f, 0.0f }, { 21.2f, 0.3f, 15.2f }, BULB, false);
        bo::box({ cx, 8.6f, 0.0f }, { 15.2f, 0.3f, 21.2f }, BULB, false);
        bo::column(cx, 0.0f, 12.6f, 15.0f, 0.15f, RAILM);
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
    // 북동: 파라오의 분노 신전 정면 (기둥 줄 + 계단식 피라미드 + 두 오벨리스크)
    {
        const Material SAND = M({ 0.86f, 0.74f, 0.52f }, TEX_CONCRETE, 3.0f), BLUE = M({ 0.20f, 0.35f, 0.70f }, TEX_PANEL), GOLDM = bo::metal({ 0.92f, 0.74f, 0.32f });
        bo::span({ 72.0f, 0.0f, -54.0f }, { 98.0f, 1.2f, -45.0f }, SAND);
        for (int j = 0; j < 5; ++j)
            bo::span({ 75.0f + j * 2.2f, 1.2f + j * 2.2f, -54.0f + j * 0.8f }, { 95.0f - j * 2.2f, 3.4f + j * 2.2f, -50.0f }, SAND);
        for (float x = 75.0f; x <= 95.0f; x += 4.0f) {
            bo::column(x, -46.0f, 1.2f, 9.0f, 1.2f, SAND);
            bo::box({ x, 8.0f, -46.0f }, { 1.5f, 0.6f, 1.5f }, BLUE, false);
        }
        bo::span({ 74.0f, 9.0f, -47.0f }, { 96.0f, 10.4f, -45.0f }, SAND);
        bo::span({ 82.0f, 9.2f, -44.95f }, { 88.0f, 10.2f, -44.9f }, GOLDM, false);
        for (float x : { 73.0f, 97.0f }) { bo::column(x, -44.0f, 0.0f, 12.0f, 1.0f, SAND); bo::box({ x, 12.4f, -44.0f }, { 0.6f, 0.8f, 0.6f }, GOLDM, false); }
        bo::span({ 83.0f, 1.2f, -49.0f }, { 87.0f, 5.0f, -47.0f }, M({ 0.10f, 0.08f, 0.06f }, -1), false);   // 입구 어둠
    }
    // 남동: 정글 바위산 + 물길 (정글 탐험 보트)
    {
        const Material ROCK = M({ 0.55f, 0.48f, 0.40f }, TEX_CONCRETE, 3.0f), MOSS = M({ 0.30f, 0.50f, 0.28f }, TEX_CONCRETE, 2.0f);
        const Material WATER = bo::mat({ 0.20f, 0.50f, 0.60f }, TEX_GLASS, 4.0f, 0.8f, 64.0f), BOAT = M({ 0.60f, 0.40f, 0.22f }, TEX_PANEL);
        bo::span({ 72.0f, 0.0f, 45.0f }, { 98.0f, 0.4f, 48.0f }, WATER, false);
        bo::span({ 72.0f, 0.0f, 44.6f }, { 98.0f, 0.7f, 45.0f }, ROCK);
        for (int j = 0; j < 5; ++j)
            bo::span({ 74.0f + j * 1.8f + (j & 1), 0.0f, 48.0f + j * 0.3f }, { 96.0f - j * 2.0f, 3.0f + j * 2.4f, 54.0f }, j & 1 ? MOSS : ROCK);
        bo::span({ 82.0f, 0.4f, 46.0f }, { 86.0f, 1.2f, 47.5f }, BOAT, false);
        bo::span({ 88.0f, 9.0f, 48.5f }, { 90.0f, 13.0f, 49.0f }, bo::glow({ 0.6f, 0.85f, 1.0f }, 0.8f), false);   // 폭포
        tree(76.0f, 50.0f, 9.0f); tree(95.0f, 50.0f, 8.0f);
    }
    // 북서: 범퍼카 (낮은 천막 + 차)
    {
        const Material FLOORB = M({ 0.30f, 0.32f, 0.38f }, TEX_METAL), TENT = M({ 0.95f, 0.35f, 0.45f }, TEX_PANEL), TENT2 = M({ 0.98f, 0.96f, 0.92f }, TEX_PANEL);
        bo::span({ -98.0f, 0.0f, -54.0f }, { -72.0f, 0.3f, -45.0f }, FLOORB);
        for (float x : { -98.0f, -72.0f }) for (float z : { -54.0f, -45.0f }) bo::column(x, z, 0.0f, 6.0f, 0.4f, RAILM);
        for (int i = 0; i < 13; ++i) bo::span({ -98.0f + i * 2.0f, 6.0f, -54.0f }, { -96.0f + i * 2.0f, 6.6f, -44.5f }, (i & 1) ? TENT2 : TENT, false);
        const glm::vec3 CC[4] = { { 0.9f, 0.2f, 0.2f }, { 0.2f, 0.5f, 0.9f }, { 0.95f, 0.8f, 0.2f }, { 0.3f, 0.8f, 0.4f } };
        for (int i = 0; i < 8; ++i) {
            float x = -95.0f + i * 3.0f, z = -52.0f + (i % 3) * 2.8f;
            bo::box({ x, 0.75f, z }, { 1.6f, 0.9f, 2.0f }, M(CC[i % 4], -1));
            bo::box({ x, 3.6f, z }, { 0.05f, 5.0f, 0.05f }, RAILM, false);
        }
    }
    // 남서: 콘키스타도르 해적선 (A 자 틀 + 배)
    {
        const Material WOODD = M({ 0.45f, 0.28f, 0.16f }, TEX_PANEL), SAIL = M({ 0.95f, 0.92f, 0.82f }, -1), FRAME = bo::metal({ 0.30f, 0.30f, 0.35f });
        for (float x : { -95.0f, -75.0f }) { beam({ x, 0.0f, 45.5f }, { x, 13.0f, 49.0f }, 0.8f, FRAME); beam({ x, 0.0f, 52.5f }, { x, 13.0f, 49.0f }, 0.8f, FRAME); }
        bo::span({ -95.5f, 12.6f, 48.6f }, { -74.5f, 13.4f, 49.4f }, FRAME);
        bo::span({ -92.0f, 3.0f, 47.0f }, { -78.0f, 5.5f, 51.0f }, WOODD);
        bo::span({ -90.0f, 2.2f, 47.6f }, { -80.0f, 3.0f, 50.4f }, WOODD);
        bo::span({ -94.0f, 4.5f, 47.5f }, { -92.0f, 7.0f, 50.5f }, WOODD);
        bo::span({ -78.0f, 4.5f, 47.5f }, { -76.0f, 7.0f, 50.5f }, WOODD);
        bo::column(-85.0f, 49.0f, 5.5f, 12.0f, 0.3f, WOODD);
        bo::span({ -88.0f, 7.0f, 48.9f }, { -82.0f, 11.0f, 49.1f }, SAIL, false);
        for (float x = -84.0f; x <= -78.0f; x += 0.7f) bo::span({ x, 0.0f, 44.8f }, { x + 0.08f, 1.2f, 44.9f }, RAILM, false);
    }
    bo::light({ 85.0f, 8.0f, -42.0f }, { 1.0f, 0.75f, 0.4f }, 30.0f);
    bo::light({ 85.0f, 6.0f, 42.0f }, { 0.5f, 0.9f, 0.8f }, 28.0f);
    bo::light({ -85.0f, 5.0f, -42.0f }, { 1.0f, 0.5f, 0.7f }, 28.0f);
    bo::light({ -85.0f, 8.0f, 42.0f }, { 1.0f, 0.85f, 0.6f }, 28.0f);
}

// ===================================================================
// 움직이는 것: 회전목마 (말 28마리가 돌며 오르내림), 풍선 8개 (천장 레일을 따라 돌고 살짝 흔들림)
//   그림은 draw 에서 매 프레임 블록으로, 풍선 충돌은 숨은 상자를 update 에서 옮긴다 (방 9 방식: 위에 선 플레이어·걸린 줄도 같이)
// ===================================================================
float t23 = 0.0f;
const int NB = 8;
const float CX = CAR_X, BR_Y = 44.0f;
const float CAROUSEL_W = 0.35f;            // 회전목마 각속도 (rad/s, 한 바퀴 약 18초)
const float BALLOON_W = 0.06f;             // 풍선 레일 각속도 (한 바퀴 약 105초, 레일 둘레 약 270m → 2.6m/s)

glm::vec3 balloonPos(int i, float t) {     // 풍선 매단 자리 (레일 위)
    float a = 2.0f * PI * i / NB + 0.2f + t * BALLOON_W;
    return { 62.0f * cosf(a), BR_Y, 18.0f * sinf(a) };
}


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
const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
const float TAG = 1000.0f;
void movingBox(int id, glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    b.moving = true;
    b.mat.texScale = TAG + (float)id;
    localBoxes.push_back(b);
}

void update(float dt) {
    t23 += dt;
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        int id = (int)(b.mat.texScale - TAG + 0.5f);
        if (id < 0 || id >= NB * 2) continue;
        glm::vec3 p = balloonPos(id / 2, t23) + glm::vec3(0, id % 2 ? -11.5f : -7.0f, 0);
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
    const glm::mat4 W = roomToWorld();
    auto part = [](const glm::mat4& F, glm::vec3 c, glm::vec3 s, const Material& m) {
        drawPart(F * glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), s), m);
    };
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
                part(H, { 0, 4.9f, 0 }, { 0.15f, 8.2f, 0.15f }, POLE);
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
            glm::mat4 S = H * glm::translate(glm::mat4(1.0f), glm::vec3(5.0f, 10.5f, 0)) * glm::rotate(glm::mat4(1.0f), -0.30f, glm::vec3(0, 0, 1));
            part(S, { 0, 0, 0 }, { 10.6f, 0.35f, 4.2f }, k & 1 ? CANOPY : TRIM2);
        }
        part(F, { 0, 12.4f, 0 }, { 3.2f, 1.6f, 3.2f }, PINK);      // 꼭대기 작은 탑
        part(F, { 0, 13.5f, 0 }, { 2.0f, 0.6f, 2.0f }, TRIM2);
    }
    // ----- 후렌치 레볼루션 열차: 5칸, 루프에서 뒤집힌다 -----
    {
        buildCoasterPath();
        static const Material CAR = bo::mat({ 0.82f, 0.12f, 0.18f }, TEX_PANEL), SEAT = bo::mat({ 0.12f, 0.12f, 0.16f }, -1);
        static const Material BAR = bo::metal({ 0.90f, 0.75f, 0.40f }), NOSE = bo::mat({ 0.20f, 0.36f, 0.85f }, TEX_PANEL);
        float s0 = t23 * COASTER_V;
        for (int c = 0; c < 5; ++c) {
            glm::mat4 F = W * coasterFrame(s0 - c * 3.4f);
            part(F, { 0, 1.0f, 0 }, { 2.2f, 0.9f, 3.0f }, CAR);
            part(F, { 0, 1.7f, 0.4f }, { 1.9f, 0.7f, 0.5f }, SEAT);
            part(F, { 0, 1.9f, -0.5f }, { 2.0f, 0.12f, 0.12f }, BAR);
            for (float sx : { -1.15f, 1.15f }) part(F, { sx, 0.7f, 0 }, { 0.15f, 0.5f, 2.6f }, BAR);
            if (c == 0) part(F, { 0, 1.2f, 1.9f }, { 2.0f, 1.0f, 0.9f }, NOSE);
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
            part(F, { 0, 1.4f, 0 }, { 2.4f, 2.6f, 5.0f }, MC[c]);
            part(F, { 0, 1.9f, 0 }, { 2.45f, 0.9f, 4.4f }, MW);
            part(F, { 0, 2.8f, 0 }, { 2.0f, 0.3f, 4.6f }, MROOF);
        }
    }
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
    // ----- 풍선: 레일 따라 돌고, 진행 방향으로 살짝 흔들림 -----
    {
        static const Material BAL[4] = { bo::mat({ 0.95f, 0.30f, 0.30f }, -1), bo::mat({ 0.98f, 0.80f, 0.25f }, -1),
                                         bo::mat({ 0.35f, 0.65f, 0.95f }, -1), bo::mat({ 0.55f, 0.85f, 0.45f }, -1) };
        static const Material WHITE = bo::mat({ 0.98f, 0.97f, 0.92f }, -1), ROD = bo::metal({ 0.92f, 0.93f, 0.95f });
        static const Material BASKET = bo::mat({ 0.65f, 0.45f, 0.25f }, TEX_PANEL, 2.0f), FIRE = bo::glow({ 1.0f, 0.6f, 0.2f }, 3.0f);
        for (int i = 0; i < NB; ++i) {
            glm::vec3 p = balloonPos(i, t23), q = balloonPos(i, t23 + 0.5f);
            float yaw = atan2f(q.x - p.x, q.z - p.z);
            float sway = 0.05f * sinf(t23 * 0.9f + i * 1.7f);
            glm::mat4 F = W * glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                          glm::rotate(glm::mat4(1.0f), sway, glm::vec3(1, 0, 0));
            const Material& m = BAL[i % 4];
            part(F, { 0, -2.0f, 0 }, { 0.3f, 4.0f, 0.3f }, ROD);
            part(F, { 0, -7.0f, 0 }, { 6.0f, 4.0f, 6.0f }, m);
            part(F, { 0, -7.0f, 0 }, { 4.6f, 6.0f, 4.6f }, m);
            part(F, { 0, -7.0f, 0 }, { 6.1f, 0.6f, 6.1f }, WHITE);         // 줄무늬 띠
            part(F, { 0, -5.4f, 0 }, { 5.0f, 0.5f, 5.0f }, WHITE);
            part(F, { 0, -9.6f, 0 }, { 3.0f, 1.0f, 3.0f }, WHITE);
            part(F, { 0, -10.4f, 0 }, { 0.6f, 0.4f, 0.6f }, FIRE);
            for (float dx : { -0.9f, 0.9f }) for (float dz : { -0.9f, 0.9f }) part(F, { dx, -10.3f, dz }, { 0.06f, 1.6f, 0.06f }, ROD);
            part(F, { 0, -11.5f, 0 }, { 2.2f, 1.6f, 2.2f }, BASKET);
        }
    }
}

void build() {
    roomOpen = true;                         // 껍데기 없음: 건물 벽·지붕이 방을 닫는다
    roomHalfLocal = glm::vec3(HX, ROOM_HALF + 12.5f, HZ);   // 아래로 12.5m 더 (지하 아이스링크 -10 까지)
    roomExtent = HX;

    const Material FLOOR = bo::mat({ 0.70f, 0.40f, 0.32f }, TEX_TILE, 3.0f, 0.3f, 32.0f);      // 광장 테라코타 타일
    const Material ICE = bo::mat({ 0.90f, 0.95f, 1.0f }, TEX_TILE, 8.0f, 0.6f, 64.0f);
    const Material WALL = bo::mat({ 0.93f, 0.88f, 0.78f }, TEX_PANEL, 8.0f);
    const Material SLAB = bo::mat({ 0.90f, 0.86f, 0.80f }, TEX_CONCRETE, 6.0f);
    const Material CEIL = bo::mat({ 0.30f, 0.32f, 0.40f }, TEX_PANEL, 6.0f);
    const Material GLASS = bo::mat({ 0.70f, 0.86f, 0.98f }, TEX_GLASS, 6.0f, 0.8f, 96.0f);
    const Material RIB = bo::metal({ 0.92f, 0.93f, 0.95f });
    const Material RAIL = bo::metal({ 0.80f, 0.68f, 0.40f });
    const Material GLASSRAIL = bo::mat({ 0.75f, 0.88f, 0.92f }, TEX_GLASS, 3.0f, 0.8f, 96.0f);
    const Material TRACK = bo::metal({ 0.20f, 0.36f, 0.85f });
    const Material SUPPORT = bo::metal({ 0.85f, 0.85f, 0.88f });
    const Material ROAD = bo::mat({ 0.78f, 0.34f, 0.30f }, TEX_TILE, 3.0f);
    const Material GOLD = bo::metal({ 0.92f, 0.74f, 0.32f });
    const Material STAGE = bo::mat({ 0.55f, 0.20f, 0.28f }, TEX_PANEL, 4.0f);
    const Material CASTLE = bo::mat({ 0.95f, 0.92f, 0.86f }, TEX_CONCRETE, 5.0f);
    const Material ROOFBLUE = bo::mat({ 0.26f, 0.42f, 0.86f }, TEX_TILE, 3.0f);
    const Material SHOPS[5] = { bo::mat({ 0.95f, 0.78f, 0.62f }, TEX_PANEL), bo::mat({ 0.70f, 0.85f, 0.75f }, TEX_PANEL),
                                bo::mat({ 0.96f, 0.66f, 0.72f }, TEX_PANEL), bo::mat({ 0.72f, 0.80f, 0.95f }, TEX_PANEL),
                                bo::mat({ 0.98f, 0.90f, 0.60f }, TEX_PANEL) };
    const Material SIGN = bo::glow({ 1.0f, 0.85f, 0.55f }, 2.0f);

    // ===== 바닥·벽·지붕 =====
    Box fl{ glm::vec3(0.0f, PIT - 0.5f, 0.0f), glm::vec3(HX * 2.0f, 1.0f, HZ * 2.0f), ICE, true };      // 방 바닥 = 아이스링크
    fl.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(fl);
    bo::span({ -HX, 0, -HZ }, { HX, ROOF + 1.0f, -WZ }, WALL);
    bo::span({ -HX, 0, WZ }, { HX, ROOF + 1.0f, HZ }, WALL);
    bo::span({ -HX, 0, -WZ }, { -WX, ROOF + 1.0f, WZ }, WALL);
    bo::span({ WX, 0, -WZ }, { HX, ROOF + 1.0f, WZ }, WALL);
    // 광장 바닥 (윗면 0, 1.5m 줄) + 가운데 아이스링크 구덩이: 둘레 발코니 (-5) 는 바깥 타원과 링크 타원 사이
    for (float z = -HZ; z < HZ - 0.01f; z += 1.5f) {
        float zc = z + 0.75f, xo = halfW(PA, PB, zc), xi = halfW(PA * RINK, PB * RINK, zc);
        if (xo < 0.0f) { bo::span({ -HX, PIT, z }, { HX, 0.0f, z + 1.5f }, FLOOR); continue; }
        bo::span({ -HX, PIT, z }, { -xo, 0.0f, z + 1.5f }, FLOOR);
        bo::span({ xo, PIT, z }, { HX, 0.0f, z + 1.5f }, FLOOR);
        if (xi < 0.0f) bo::span({ -xo, PIT, z }, { xo, TER, z + 1.5f }, SLAB);
        else { bo::span({ -xo, PIT, z }, { -xi, TER, z + 1.5f }, SLAB); bo::span({ xi, PIT, z }, { xo, TER, z + 1.5f }, SLAB); }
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

    // ===== 4층 회랑: 긴 벽 쪽 (|z| 57~75), 끝 벽 쪽 (|x| 116~130). 바닥판 + 발코니 난간 + 기둥 + 가게 =====
    for (float s : { -1.0f, 1.0f }) {
        for (int l = 1; l < 4; ++l) {
            bo::span({ -WX, LV[l] - 0.6f, s * GZ }, { WX, LV[l], s * WZ }, SLAB);
            bo::span({ s * GX, LV[l] - 0.6f, -GZ }, { s * WX, LV[l], GZ }, SLAB);
            glassBox({ 0.0f, LV[l] + 0.55f, s * GZ }, { 2.0f * GX, 1.1f, 0.12f }, GLASSRAIL);   // 유리 난간 (실제처럼 아래가 보이게) + 손잡이
            glassBox({ s * GX, LV[l] + 0.55f, 0.0f }, { 0.12f, 1.1f, 2.0f * GZ }, GLASSRAIL);
            bo::span({ -GX, LV[l] + 1.1f, s * GZ - 0.1f }, { GX, LV[l] + 1.2f, s * GZ + 0.1f }, RAIL, false);
            bo::span({ s * GX - 0.1f, LV[l] + 1.1f, -GZ }, { s * GX + 0.1f, LV[l] + 1.2f, GZ }, RAIL, false);
        }
        for (float x = -GX; x <= GX + 0.1f; x += 14.5f) bo::column(x, s * GZ, 0.0f, ROOF, 1.2f, SLAB);
        for (float z = -GZ; z <= GZ + 0.1f; z += 14.25f) bo::column(s * GX, z, 0.0f, ROOF, 1.2f, SLAB);
        // 가게 앞면 (층마다, 벽에서 8m 깊이): 긴 벽 쪽 18m 폭, 끝 벽 쪽 14m
        int k = 0;
        for (int l = 0; l < 4; ++l) {
            for (float x = -WX + 4.0f; x < WX - 20.0f; x += 19.0f, ++k) {
                bo::span({ x, LV[l], s * (WZ - 8.0f) }, { x + 18.0f, LV[l] + 6.5f, s * WZ }, SHOPS[k % 5]);
                bo::span({ x + 2.0f, LV[l] + 5.2f, s * (WZ - 8.1f) }, { x + 16.0f, LV[l] + 6.2f, s * (WZ - 7.9f) }, SIGN, false);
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

    // ===== 후렌치 레볼루션: 궤도 + 받침 + 북쪽 루프 =====
    const int N = 220;
    for (int i = 0; i < N; ++i) {
        float t0 = 2.0f * PI * i / N, t1 = 2.0f * PI * (i + 1) / N;
        glm::vec3 a = coaster(t0), b = coaster(t1);
        if (fabsf(t0 - PI * 1.5f) < 0.10f) continue;                        // 루프 자리 (아래에서 따로)
        beam(a, b, 1.2f, TRACK);
        if (i % 8 == 0) bo::column(a.x, a.z, 0.0f, a.y - 0.6f, 0.8f, SUPPORT);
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
        bo::column(c.x - 7.5f, c.z, 0.0f, c.y, 1.0f, SUPPORT);
        bo::column(c.x + 7.5f, c.z, 0.0f, c.y, 1.0f, SUPPORT);
    }
    // 승강장 (동쪽 끝, 궤도 높이)
    {
        glm::vec3 p = coaster(0.0f);
        bo::slab(p.x - 6.0f, 0.0f, p.y - 1.0f, 8.0f, 24.0f, SLAB, 0.8f);
        bo::stairs({ p.x - 11.5f, 0.0f, -14.0f }, { 0, 0, 1 }, (int)((p.y - 1.0f) / 0.5f), 0.5f, 0.6f, 3.0f, SLAB);
    }

    // ===== 풍선 비행: 볼트 밑 천장 레일 (44m) + 풍선 8개 =====
    for (int i = 0; i < 96; ++i) {
        float a0 = 2.0f * PI * i / 96, a1 = 2.0f * PI * (i + 1) / 96;
        beam({ 62.0f * cosf(a0), BR_Y, 18.0f * sinf(a0) }, { 62.0f * cosf(a1), BR_Y, 18.0f * sinf(a1) }, 0.8f, RIB, false);
    }
    for (int i = 0; i < NB; ++i) {          // 풍선은 draw 에서 그리고, 충돌은 따라 움직이는 숨은 상자 (몸통·바구니)
        movingBox(i * 2, balloonPos(i, 0.0f) + glm::vec3(0, -7.0f, 0), { 6.0f, 6.0f, 6.0f });
        movingBox(i * 2 + 1, balloonPos(i, 0.0f) + glm::vec3(0, -11.5f, 0), { 2.2f, 1.6f, 2.2f });
    }

    // ===== 회전목마 (카멜롯, 지름 20m): 받침·가운데 기둥 고정, 말·지붕은 draw 에서 돈다. 지붕 충돌은 숨은 상자 =====
    {
        const float cx = CAR_X;
        bo::box({ cx, 0.4f, 0 }, { 20.0f, 0.8f, 14.0f }, GOLD);
        bo::box({ cx, 0.4f, 0 }, { 14.0f, 0.8f, 20.0f }, GOLD);
        bo::column(cx, 0.0f, 0.8f, 9.0f, 2.0f, GOLD);
        Box roofB{ glm::vec3(cx, 10.6f, 0.0f), glm::vec3(18.0f, 1.4f, 18.0f), GOLD, true };
        roofB.hidden = true;
        localBoxes.push_back(roofB);
        bo::light({ cx, 8.0f, 0.0f }, { 1.0f, 0.8f, 0.5f }, 30.0f);
    }

    // ===== 가든 스테이지 (서쪽 반돔 아래) + 성 모양 배경 =====
    bo::span({ -106.0f, 0.0f, -16.0f }, { -94.0f, 1.5f, 16.0f }, STAGE);
    bo::span({ -114.0f, 0.0f, -18.0f }, { -110.0f, 22.0f, 18.0f }, CASTLE);
    for (float z : { -16.0f, -6.0f, 6.0f, 16.0f }) {
        bo::column(-111.5f, z, 0.0f, 28.0f, 4.0f, CASTLE);
        bo::box({ -111.5f, 30.0f, z }, { 3.0f, 4.0f, 3.0f }, ROOFBLUE);
    }
    bo::light({ -100.0f, 12.0f, 0.0f }, { 1.0f, 0.6f, 0.8f }, 35.0f);

    // ===== 조명: 천창 낮빛 + 회랑 따뜻한 빛 =====
    for (float x = -90.0f; x <= 90.0f; x += 60.0f) bo::light({ x, 40.0f, 0.0f }, { 1.0f, 0.97f, 0.9f }, 85.0f);
    for (float s : { -1.0f, 1.0f })
        for (float x = -100.0f; x <= 100.0f; x += 50.0f)
            for (int l = 0; l < 4; l += 2) bo::light({ x, LV[l] + 6.0f, s * 64.0f }, { 1.0f, 0.82f, 0.6f }, 35.0f);
    details();
}

}  // namespace r23

REGISTER_ROOM(RoomDef{ 23, "LOTTE WORLD", nullptr, r23::build, r23::update, r23::draw, STYLE_REAL, r23::PORTALS });
