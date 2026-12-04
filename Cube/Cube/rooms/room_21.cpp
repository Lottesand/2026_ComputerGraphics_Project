// 21번 칸: 진격의 거인 거목숲 (배치는 assets/rooms/21/LAYOUT.md, layout.svg)
// 불규칙한 거목 30그루 사이로 굽은 흙 숲길 하나가 지나고, 방 가운데에서 길이 폭 29m 로 넓어진다 (함정 길목 = 싸움터).
// 길목 길가 거목 4그루(1, 11, 13, 22)에 조사병단 18·36m 발판, 와이어 발사대, 36m 밧줄 다리, 나선 계단(13, 1).
// 줄기·가지·발판은 둥글게 보이게 회전 장식(localDecor)으로 그리고, 충돌·와이어는 안쪽에 숨은 상자로 받는다.
#include "blockout.h"
#include <iostream>

namespace r21 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

static float roadX(float z) { return 9.0f * sinf(z / 38.0f + 0.4f); }                   // 숲길 가운데 x
static float roadHW(float z) { return 5.5f + 9.0f * expf(-(z / 22.0f) * (z / 22.0f)); }  // 숲길 반폭 (가운데 14.5)
static bool onRoad(float x, float z, float pad) { return fabsf(x - roadX(z)) < roadHW(z) + pad; }

// Meshy 모델 (assets/rooms/21, bake 때 가장 긴 축 = 1, 바닥 y = 0). 없으면 상자 장식으로 대신한다
static const std::string DIR = "assets/rooms/21/";
static Model *mStump, *mLauncher, *mWagon, *mLog, *mBranch, *mRock;
// 밑동 모델 크기: 옆 SXZ·r, 위 SY·r. 잰 값 (모델 크기 1 기준): 높이 0.373, 반지름 바닥 0.37 → 중간 0.25 → 윗면 0.2
const float SXZ = 4.2f, SY = 5.2f, STUMP_R[3] = { 0.37f, 0.25f, 0.2f };
static float stumpTop(float r) { return 0.36f * SY * r; }
// 밑동 모델을 잰 값 (stump.mesh): 높이 6칸 × 둘레 12방향의 가장 먼 반지름 (모델 단위). 판뿌리 충돌을 이것으로 채운다
//   방향 k 의 가운데 각 = -π + (k + 0.5)·2π/12 (모델 x 에서 z 쪽으로)
const float STUMP_TOP = 0.3730f;
const float STUMP_PROF[6][12] = {
    { 0.556f, 0.476f, 0.503f, 0.486f, 0.461f, 0.532f, 0.374f, 0.526f, 0.546f, 0.480f, 0.594f, 0.450f },
    { 0.453f, 0.402f, 0.419f, 0.407f, 0.377f, 0.429f, 0.264f, 0.440f, 0.436f, 0.339f, 0.494f, 0.286f },
    { 0.354f, 0.301f, 0.326f, 0.318f, 0.271f, 0.320f, 0.212f, 0.287f, 0.271f, 0.268f, 0.325f, 0.253f },
    { 0.309f, 0.272f, 0.304f, 0.293f, 0.231f, 0.275f, 0.193f, 0.227f, 0.230f, 0.187f, 0.237f, 0.243f },
    { 0.261f, 0.252f, 0.283f, 0.272f, 0.223f, 0.249f, 0.177f, 0.184f, 0.195f, 0.168f, 0.194f, 0.224f },
    { 0.253f, 0.256f, 0.269f, 0.266f, 0.220f, 0.220f, 0.178f, 0.170f, 0.174f, 0.164f, 0.187f, 0.224f },
};

// 줄기 반지름: 위로 30% 가늘어지고, 밑동은 판뿌리로 1.6배까지 넓어진다.
// 밑동 모델이 있으면 그 굵기를 따르고, 밑동 윗면(0.84r)에서 40m 까지 고르게 굵어진다
static float trunkR(float r, float h) {
    auto base = [r](float y) { return std::min(1.6f * r, r * (1.0f - 0.3f * y / bo::TOP) + r * 1.4f * expf(-y / 5.0f)); };
    if (mStump && h < 40.0f) {
        float hs = stumpTop(r);
        if (h < hs) return SXZ * r * (h < hs * 0.4f ? STUMP_R[0] : h < hs * 0.8f ? STUMP_R[1] : STUMP_R[2]);
        return glm::mix(STUMP_R[2] * SXZ * r, base(40.0f), (h - hs) / (40.0f - hs));
    }
    return base(h);
}

// 벽 4면·천장 가운데 포털 자리와 겹치는지 (상자 범위로)
static bool hitsPortal(glm::vec3 c, glm::vec3 s) {
    glm::vec3 lo = c - s * 0.5f, hi = c + s * 0.5f;
    const float H = bo::H, m = 1.0f;
    auto over = [&](glm::vec3 a, glm::vec3 b) { return lo.x < b.x && hi.x > a.x && lo.y < b.y && hi.y > a.y && lo.z < b.z && hi.z > a.z; };
    return over({ H - 14, H - 7 - m, -7 - m }, { H + 1, H + 7 + m, 7 + m }) || over({ -H - 1, H - 7 - m, -7 - m }, { -H + 14, H + 7 + m, 7 + m }) ||
           over({ -7 - m, H - 7 - m, H - 14 }, { 7 + m, H + 7 + m, H + 1 }) || over({ -7 - m, H - 7 - m, -H - 1 }, { 7 + m, H + 7 + m, -H + 14 }) ||
           over({ -10, bo::TOP - 16, -10 }, { 10, bo::TOP + 1, 10 });
}
// 숨은 충돌 상자 (와이어도 여기 걸린다)
static void hid(glm::vec3 c, glm::vec3 s) {
    if (hitsPortal(c, s) || bo::inSpawnHole(c, s)) return;
    Box b{ c, s, bo::mat({ 0, 0, 0 }), true };
    b.hidden = true;
    localBoxes.push_back(b);
}
// 회전 장식 상자: 가운데 c, 크기 s (x = 길이 방향), 수평 방향 ang (xz 평면 각, x 축에서 z 쪽으로), 기울기 pitch (위로 +)
static void D(glm::vec3 c, glm::vec3 s, float ang, float pitch, const Material& m, float roll = 0.0f) {
    float e = std::max({ s.x, s.y, s.z });
    if (hitsPortal(c, glm::vec3(e))) return;
    glm::mat4 M = glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), -ang, glm::vec3(0, 1, 0)) *
                  glm::rotate(glm::mat4(1.0f), pitch, glm::vec3(0, 0, 1)) *
                  glm::rotate(glm::mat4(1.0f), roll, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), s);
    localDecor.push_back({ M, m });
}
// a → b 막대 (장식). 굵기 w × t
static void rod(glm::vec3 a, glm::vec3 b, float w, float t, const Material& m, float roll = 0.0f) {
    glm::vec3 d = b - a;
    float L = glm::length(d), hz = glm::length(glm::vec2(d.x, d.z));
    if (L < 0.01f) return;
    D((a + b) * 0.5f, { L, t, w }, atan2f(d.z, d.x), atan2f(d.y, hz), m, roll);
}
// a → b 사이를 걸을 수 있게 숨은 상자를 줄줄이 (윗면 = 선 높이)
static void hidChain(glm::vec3 a, glm::vec3 b, float w, float t, float stepLen = 0.9f) {
    int n = std::max(1, (int)ceilf(glm::length(b - a) / stepLen));
    for (int i = 0; i <= n; ++i) {
        glm::vec3 p = a + (b - a) * (float(i) / n);
        hid(p - glm::vec3(0, t * 0.5f, 0), { w, t, w });
    }
}

// 거목 표 (LAYOUT.md 2절과 같다: x, z, 줄기 반지름). 씨앗 2124 로 뽑은 자리
struct Tree { float x, z, r; };
const Tree TREES[30] = {
    { 63.8f, -57.9f, 5.0f }, { 27.7f, 22.1f, 5.7f }, { -54.7f, -58.0f, 7.8f }, { -64.7f, 2.5f, 7.7f }, { -65.3f, 46.4f, 7.9f },
    { -41.0f, 64.4f, 6.1f }, { 27.9f, -48.4f, 6.3f }, { 55.0f, -6.4f, 6.7f }, { 77.6f, -18.6f, 5.8f }, { -55.7f, -29.7f, 5.6f },
    { 46.0f, 44.3f, 7.3f }, { -10.3f, 30.5f, 5.4f }, { 32.3f, 66.5f, 7.6f }, { -26.8f, -3.7f, 7.0f }, { 22.0f, -77.0f, 6.2f },
    { -24.7f, -34.3f, 6.5f }, { 77.7f, 54.3f, 5.1f }, { 72.1f, 19.8f, 6.8f }, { 46.8f, -34.7f, 5.1f }, { -42.0f, 23.4f, 6.8f },
    { -16.4f, 76.8f, 5.1f }, { -34.6f, -74.8f, 7.2f }, { 27.4f, -12.3f, 5.1f }, { -75.7f, -41.6f, 6.5f }, { 58.9f, 74.3f, 8.0f },
    { -76.9f, 73.4f, 5.9f }, { -77.3f, -77.6f, 6.3f }, { 45.5f, -76.5f, 5.8f }, { -8.8f, 53.6f, 5.2f }, { 75.6f, -78.4f, 5.0f },
};
const int STAIR[2] = { 13, 1 };                           // 나선 계단 (길 서쪽, 동쪽)
const int BRIDGE[3][2] = { { 1, 11 }, { 1, 22 }, { 11, 13 } };   // 36m 밧줄 다리
static bool isLine(int i) { return i == 1 || i == 11 || i == 13 || i == 22; }
static bool isStair(int i) { return i == 13 || i == 1; }

// ---- 땅 고저차: 완만한 둔덕 (길·거목 밑동·가운데 도착 자리는 평평하게 둔다) ----
// 둔덕 기울기는 0.17 이하: 2.5m 칸 충돌 상자 높이 차가 오를 수 있는 턱(STEP_H 0.6) 안에 든다
static std::vector<glm::vec4> mounds;   // x, z, 반지름, 높이
static float groundH(float x, float z) {
    float h = 0.0f;
    for (const glm::vec4& m : mounds) {
        float dx = x - m.x, dz = z - m.y;
        h += m.w * expf(-(dx * dx + dz * dz) / (m.z * m.z));
    }
    h += 0.5f * std::max(0.0f, sinf(x * 0.09f + 1.3f) * sinf(z * 0.07f + 0.4f));   // 잔물결
    float k = glm::smoothstep(roadHW(z) + 1.0f, roadHW(z) + 8.0f, fabsf(x - roadX(z)));   // 길은 평평
    for (const Tree& t : TREES) k *= glm::smoothstep(1.5f * t.r, 1.5f * t.r + 7.0f, glm::length(glm::vec2(x - t.x, z - t.z)));   // 판뿌리 끝까지만 평평 (그 밖은 둔덕이 뿌리를 덮는다)
    k *= glm::smoothstep(10.0f, 18.0f, std::max(fabsf(x), fabsf(z)));                  // 가운데 도착 자리
    k *= glm::smoothstep(89.5f, 84.0f, std::max(fabsf(x), fabsf(z)));                  // 벽에 닿을 땐 0
    return h * k;
}
static std::vector<float> terrVerts;
static Mesh terrMesh;
static const Material TERRMAT{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 15 };   // room_21.frag 무늬 15 = 땅 칠
static void terrain() {
    std::mt19937 g(4141u);   // 방 배치 rng 와 따로 (다른 배치가 안 바뀌게)
    auto R = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(g); };
    mounds.clear();
    for (int i = 0; i < 24; ++i) {
        float h = R(1.5f, 4.0f);
        mounds.push_back({ R(-85, 85), R(-85, 85), std::max(R(12, 26), 6.0f * h), h });
    }
    // 보이는 둔덕: 1.5m 격자, 땅보다 높은 칸만
    terrVerts.clear();
    const float S = 1.5f, E = 0.02f;
    auto V = [&](float x, float z) {
        float h = groundH(x, z);
        glm::vec3 n = glm::normalize(glm::vec3(groundH(x - 0.5f, z) - groundH(x + 0.5f, z), 1.0f, groundH(x, z - 0.5f) - groundH(x, z + 0.5f)));
        pushVert(terrVerts, { x, h + E, z }, n);
    };
    for (float x = -89.5f; x < 89.4f; x += S)
        for (float z = -89.5f; z < 89.4f; z += S) {
            float x1 = std::min(x + S, 89.5f), z1 = std::min(z + S, 89.5f);
            if (std::max({ groundH(x, z), groundH(x1, z), groundH(x, z1), groundH(x1, z1) }) < 0.02f) continue;
            V(x, z); V(x, z1); V(x1, z1);
            V(x, z); V(x1, z1); V(x1, z);
        }
    // 충돌: 2.5m 칸마다 숨은 상자 (윗면 = 칸 가운데 높이)
    const float C = 2.5f;
    for (float x = -90.0f + C * 0.5f; x < 90.0f; x += C)
        for (float z = -90.0f + C * 0.5f; z < 90.0f; z += C) {
            float h = groundH(x, z);
            if (h > 0.25f) hid({ x, h * 0.5f, z }, { C, h, C });
        }
}

// 무늬 11 = 거목 껍질: room_21.frag 가 모델 텍스처 대신 깊은 세로 골을 그린다 (진격거 배경 그림의 거목 껍질)
static const Material BARK{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 11 };
// 무늬 9 = 방 밖 숲 배경 (카메라를 감싸는 뒤집힌 공)
static const Material BACKDROP{ glm::vec3(0.0f), 0.0f, 1.0f, 0.0f, 9 };
static Mesh skyMesh;
// 거목 껍질 텍스처 4장 (Meshy 로 그린 애니 배경풍, 이음매 없이 반복): 1 깊은 세로 골, 2 이끼 낀 어두운 껍질, 3 지의류 핀 밝은 껍질, 4 꼬인 섬유
// 네 장을 배열 텍스처 하나로 묶는다 (픽셀마다 고른 장을 한 번에 읽는다)
static GLuint barkArr;
const int BARK_UNIT = 10;   // 모델 텍스처(4~6번)와 겹치지 않는 자리
static void loadBark() {
    if (barkArr) return;
    std::vector<uint8_t> all, px;
    unsigned W = 0, H = 0;
    const char* NAMES[8] = { "bark1", "bark2", "bark3", "bark4", "ground", "road", "planks", "crate" };   // 층 0~3 껍질, 4 숲 바닥, 5 흙길, 6 널판, 7 상자 면
    for (int i = 0; i < 8; ++i) {
        unsigned w = 0, h = 0;
        if (!decodeImageRGBA(DIR + NAMES[i] + ".jpg", px, w, h) || (i > 0 && (w != W || h != H))) {
            std::cerr << "[room21] 텍스처를 읽지 못함: " << NAMES[i] << ".jpg\n";
            return;
        }
        W = w; H = h;
        all.insert(all.end(), px.begin(), px.end());
    }
    glGenTextures(1, &barkArr);
    glBindTexture(GL_TEXTURE_2D_ARRAY, barkArr);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, W, H, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, all.data());
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (GLEW_EXT_texture_filter_anisotropic) {
        float a = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &a);
        glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.0f, a));
    }
}

// 모델을 p 에 놓는다: 수평 방향 ang (모델 +x 가 이쪽), 축별 크기 s
static void put(Model* m, glm::vec3 p, float ang, glm::vec3 s, bool collide = false, glm::vec3 tint = glm::vec3(1.0f), bool bark = false) {
    float e = std::max(s.x, s.z);
    if (!m || hitsPortal(p + glm::vec3(0, s.y * 0.5f, 0), { e, s.y, e })) return;   // 포털 자리는 비운다
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), -ang, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), s),
             bark ? BARK : modelMaterial(tint), collide);
}

// 잎 판: 얇은 상자에 room_21.frag(무늬 8)가 잎을 그리고 잎 바깥은 오려낸다. 그림자 패스는 오려내기를 못 해 draw 에서 따로 그린다
struct Card { glm::mat4 m; Material mat; };
static std::vector<Card> cards;
// 잎 뭉치: 가운데 c, 반지름 rad(타원), 판 n 장. 판은 방향을 엇갈려 겹치고, 아래·안쪽 판은 그늘(objColor.g)로 어둡다
static void clump(glm::vec3 c, glm::vec3 rad, int n, float size) {
    if (hitsPortal(c, rad * 2.0f)) return;
    for (int i = 0; i < n; ++i) {
        glm::vec3 d(rf(-1, 1), rf(-1, 1), rf(-1, 1));
        if (glm::length(d) > 1.0f) d *= 0.7f / glm::length(d);
        glm::vec3 p = c + d * rad * 0.75f;
        float out = glm::length(d), up = d.y;
        float ao = glm::clamp(0.45f + 0.35f * out + 0.25f * up, 0.35f, 1.0f);
        float sz = size * rf(0.8f, 1.2f);
        glm::mat4 M = glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), rf(0, 6.28f), glm::vec3(0, 1, 0)) *
                      glm::rotate(glm::mat4(1.0f), rf(-1.1f, 1.1f), glm::vec3(1, 0, 0)) * glm::rotate(glm::mat4(1.0f), rf(-1.1f, 1.1f), glm::vec3(0, 0, 1)) *
                      glm::scale(glm::mat4(1.0f), { sz, 0.04f, sz * rf(0.8f, 1.1f) });
        cards.push_back({ M, Material{ { rf(0, 1), ao, 0.0f }, 0.0f, 1.0f, 0.0f, 8, -1, 1.0f } });
    }
}

struct Mats {
    Material bark, barkL, barkD, moss, leaves, leavesL, planks, planksD, rope, rock, crate, iron, fern, lamp;
};

// 줄기 한 그루: 높이 띠마다 12각 판 껍질 + 안쪽 숨은 상자 5개 (십자 둘 + 정사각).
// 밑동 모델이 있으면 그 위 첫 띠(윗면 → 40m)는 판을 기울여 아래가 가는 원뿔대로 잇는다
// 줄기: 거목마다 밑동 속(판뿌리가 넓은 높이)에서 꼭대기까지 한 통으로 이어진 관 (이음매·굵기 단차 없음).
// 모든 거목을 메쉬 하나에 모아 한 번에 그린다. 정점 색 자리에 줄기 축 기준 좌표(x, 높이, z)를 넣어 셰이더(무늬 12)가 껍질 골을 그린다
static std::vector<float> trunkVerts;
static Mesh trunkMesh;
static const Material TRUNKMAT{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 12 };
// 줄기 관 반지름 (울퉁불퉁 빼고). 충돌 상자도 이 값을 따른다 (보이는 줄기와 같은 굵기여야 웹스윙이 줄기를 뚫지 않는다)
static float tubeR(const Tree& t, float hs, float y) {
    float R = hs > 0.0f && y < hs ? STUMP_R[2] * SXZ * t.r : trunkR(t.r, y);
    if (hs > 0.0f) {   // 밑동 윗면 테두리(턱)를 겨우 덮는 굵기로 밑동 위 끝에서 나와 위로 매끄럽게 줄기 굵기가 된다
        float lip = 0.275f * SXZ * t.r, top = hs + 12.0f;   // 잰 값: 밑동 모델 위 20% 반지름 최대 0.27 (그 아래는 밑동이 더 굵어 관이 묻힌다)
        if (y > hs * 0.8f && y < top) R = glm::mix(lip, trunkR(t.r, top), glm::smoothstep(hs, top, y));
    }
    return R;
}
static void roundHit(glm::vec3 c, float Rc, float h);
static void tube(const Tree& t, float hs, const std::vector<float>& bands) {
    const int SEG = 40;
    float y0 = hs > 0.0f ? hs * 0.25f : 0.0f, ph1 = rf(0, 6.28f), ph2 = rf(0, 6.28f);
    float R0 = hs > 0.0f ? STUMP_R[2] * SXZ * t.r : t.r;   // 밑동(무늬 11)과 같은 값이라 이음매에서 무늬가 이어진다
    std::vector<float> ys;
    for (float y = y0; y < bo::TOP; y += 2.5f) ys.push_back(y);
    ys.push_back(bo::TOP);
    auto P = [&](float y, float a) {
        float R = tubeR(t, hs, y);
        R *= 1.0f + 0.05f * sinf(3 * a + ph1 + y * 0.01f) + 0.03f * sinf(7 * a + ph2 - y * 0.02f);   // 둥근 기둥이 아니라 울퉁불퉁
        return glm::vec3(cosf(a) * R, y, sinf(a) * R);
    };
    for (size_t i = 0; i + 1 < ys.size(); ++i)
        for (int k = 0; k < SEG; ++k) {
            float a0 = k * 2 * PI / SEG, a1 = (k + 1) * 2 * PI / SEG;
            glm::vec3 q[4] = { P(ys[i], a0), P(ys[i], a1), P(ys[i + 1], a1), P(ys[i + 1], a0) };
            auto vert = [&](glm::vec3 lp, float a, float y) {
                glm::vec3 du = P(y, a + 0.01f) - P(y, a - 0.01f), dv = P(y + 0.5f, a) - P(y - 0.5f, a);
                glm::vec3 n = glm::normalize(glm::cross(dv, du));
                glm::vec3 w = lp + glm::vec3(t.x, 0.0f, t.z);
                // 껍질 텍스처 좌표: (둘레 각 0~2π, 높이, 줄기 고정 반지름 R0). 각은 삼각형 안에서 끊기지 않게 정점마다 그대로 넣는다
                trunkVerts.insert(trunkVerts.end(), { w.x, w.y, w.z, n.x, n.y, n.z, a, lp.y, R0 });
            };
            float A[4] = { a0, a1, a1, a0 }, Y[4] = { ys[i], ys[i], ys[i + 1], ys[i + 1] };
            for (int j : { 0, 2, 1, 0, 3, 2 }) vert(q[j], A[j], Y[j]);
        }
    // 충돌: 띠마다 둘레 24방향의 실제 반지름 (울퉁불퉁 포함, 띠 위·가운데·아래 중 가장 가는 값).
    //   가장 가는 방향까지는 둥근 기둥, 불룩 나온 방향은 그 겉까지 상자를 하나씩 더한다 (불룩한 곳에 박혀도 뚫리지 않게)
    const int NA = 24;
    for (int b = 0; b + 1 < (int)bands.size(); ++b) {
        float b0 = bands[b], b1 = bands[b + 1], ym = (b0 + b1) * 0.5f, h = b1 - b0 + 0.05f;
        float Rj[NA], Rmin = 1e9f;
        for (int j = 0; j < NA; ++j) {
            float a = j * 2.0f * PI / NA;
            Rj[j] = 1e9f;
            for (float y : { b0 + 0.01f, ym, b1 - 0.01f }) Rj[j] = std::min(Rj[j], glm::length(glm::vec2(P(y, a).x, P(y, a).z)));
            Rmin = std::min(Rmin, Rj[j]);
        }
        float core = Rmin * 0.98f;
        roundHit({ t.x, ym, t.z }, core, h);
        for (int j = 0; j < NA; ++j) {
            if (Rj[j] < core + 0.35f) continue;
            float a = j * 2.0f * PI / NA, w = glm::clamp(2.0f * PI * Rj[j] / NA * 1.1f, 1.2f, 3.0f);
            glm::vec3 d(cosf(a), 0.0f, sinf(a));
            float rc = Rj[j] * 0.97f - w * 0.5f;
            hid(glm::vec3(t.x, ym, t.z) + d * rc, { w, h, w });
            if (rc - w * 0.5f > core) hid(glm::vec3(t.x, ym, t.z) + d * ((core + rc - w * 0.5f) * 0.5f + 0.1f), { w, h, w });   // 기둥과 사이 틈
        }
    }
}

// 둥근 기둥 충돌: 상자 다섯으로 반지름 Rc 원을 채운다
static void roundHit(glm::vec3 c, float Rc, float h) {
    hid(c, { 1.9f * Rc, h, 0.62f * Rc });
    hid(c, { 0.62f * Rc, h, 1.9f * Rc });
    hid(c, { 1.7f * Rc, h, 1.06f * Rc });
    hid(c, { 1.06f * Rc, h, 1.7f * Rc });
    hid(c, { 1.414f * Rc, h, 1.414f * Rc });
}
// 밑동 충돌: 잰 모양 칸마다 가운데 원 + 방향마다 판뿌리 끝까지 상자를 늘어놓는다 (판뿌리 속으로 걸어 들어가거나 웹스윙으로 박히지 않게)
static void stumpHit(const Tree& t) {
    float S = SXZ * t.r, H = STUMP_TOP * SY * t.r, sh = H / 6.0f;
    for (int s = 0; s < 6; ++s) {
        float ym = sh * (s + 0.5f), core = 1e9f;
        for (int k = 0; k < 12; ++k) core = std::min(core, STUMP_PROF[s][k]);
        core *= S * 0.95f;
        roundHit({ t.x, ym, t.z }, core, sh + 0.05f);
        for (int k = 0; k < 12; ++k) {
            float a = -PI + (k + 0.5f) * 2.0f * PI / 12.0f, rs = STUMP_PROF[s][k] * S * 0.92f;
            glm::vec3 d(cosf(a), 0.0f, sinf(a));
            for (float rad = core + 0.75f; rad < rs; rad += 2.0f) {
                float w = glm::clamp(2.0f * PI * rad / 12.0f * 0.85f, 1.5f, 4.0f);
                float rc = std::min(rad, rs - w * 0.35f);
                hid(glm::vec3(t.x, ym, t.z) + d * rc, { w, sh + 0.05f, w });
            }
        }
    }
}

static void trunk(const Tree& t, const Mats& M) {
    std::vector<float> bands = { 0, 4, 7, 11, 17, 40, 70, 100, 130, 160, bo::TOP };
    float hs = 0.0f;
    if (mStump) {
        hs = stumpTop(t.r);
        put(mStump, { t.x, 0.0f, t.z }, 0.0f, { SXZ * t.r, SY * t.r, SXZ * t.r }, false, glm::vec3(1.0f), true);
        bands = { hs * 0.8f };   // 밑동 아래는 stumpHit 이 잰 모양대로 채운다
        for (float y = hs * 0.8f + 3.0f; y < 40.0f; y += 3.0f) bands.push_back(y);   // 턱·굵기가 빨리 바뀌는 곳은 촘촘히
        for (float y = 40.0f; y < bo::TOP - 1.0f; y += 15.0f) bands.push_back(y);
        bands.push_back(bo::TOP);
    }
    tube(t, hs, bands);   // 줄기 관 메쉬 + 띠마다 충돌
    if (hs > 0.0f) stumpHit(t);
}

// 판뿌리 갈래 3~4: 밑동에서 6~12m 땅으로 비스듬히. 길·계단 들머리는 피한다
static void roots(int i, const Tree& t, float stairA, const Mats& M) {
    int n = 3 + (int)(rng() % 2);
    float a0 = rf(0, 6.28f);
    for (int k = 0; k < n; ++k) {
        float a = a0 + k * 6.2832f / n + rf(-0.3f, 0.3f);
        if (isStair(i) && fabsf(remainderf(a - stairA, 6.2832f)) < 1.3f) continue;
        float R = 1.6f * t.r, len = rf(6, 12), hb = rf(3.0f, 4.5f);
        glm::vec3 d(cosf(a), 0, sinf(a));
        glm::vec3 p0 = glm::vec3(t.x, hb, t.z) + d * (R - 1.0f), p1 = glm::vec3(t.x, 0.5f, t.z) + d * (R + len);
        if (onRoad(p1.x, p1.z, 0.5f)) continue;
        float w = rf(1.6f, 2.6f);
        rod(p0, p1, w, hb * 0.9f, M.bark);
        rod(p0 + glm::vec3(0, hb * 0.45f, 0), p1 + glm::vec3(0, 0.3f, 0), w * 0.5f, 0.5f, M.moss);
        for (int s = 1; s <= 4; ++s) {   // 충돌: 계단처럼 낮아지는 상자
            glm::vec3 p = glm::mix(p0, p1, (s - 0.5f) / 4.0f);
            hid({ p.x, p.y * 0.5f, p.z }, { w * 0.8f, p.y, w * 0.8f });
        }
    }
}

// 가지 모델을 잰 값 (branch.mesh): 길이 방향 24칸마다 모델 x, 가운데 y·z, 반지름 (잔가지 빼고 92%)
const float BRANCH_PROF[24][4] = {
    { -0.479f, 0.121f, -0.008f, 0.116f },
    { -0.438f, 0.119f, -0.002f, 0.117f },
    { -0.396f, 0.122f, 0.052f, 0.165f },
    { -0.354f, 0.117f, -0.093f, 0.169f },
    { -0.313f, 0.150f, -0.020f, 0.121f },
    { -0.271f, 0.112f, -0.000f, 0.109f },
    { -0.229f, 0.034f, 0.010f, 0.121f },
    { -0.187f, 0.060f, -0.002f, 0.097f },
    { -0.146f, 0.115f, -0.068f, 0.121f },
    { -0.104f, 0.103f, -0.053f, 0.103f },
    { -0.062f, 0.066f, 0.028f, 0.113f },
    { -0.021f, 0.073f, 0.024f, 0.109f },
    { 0.021f, 0.112f, -0.024f, 0.063f },
    { 0.062f, 0.139f, -0.013f, 0.066f },
    { 0.104f, 0.157f, -0.022f, 0.055f },
    { 0.146f, 0.167f, -0.010f, 0.054f },
    { 0.187f, 0.164f, -0.002f, 0.072f },
    { 0.229f, 0.170f, 0.016f, 0.098f },
    { 0.271f, 0.129f, 0.049f, 0.173f },
    { 0.312f, 0.294f, -0.024f, 0.244f },
    { 0.354f, 0.217f, 0.080f, 0.183f },
    { 0.396f, 0.317f, -0.042f, 0.227f },
    { 0.437f, 0.280f, -0.032f, 0.230f },
    { 0.479f, 0.209f, 0.094f, 0.179f },
};

// 가지 하나: 줄기 겉에서 수평으로 뻗고 끝은 위로 꺾인다. 끝에 잎 뭉치
static void branch(const Tree& t, float h, float ang, float ln, float th, const Mats& M) {
    glm::vec3 d(cosf(ang), 0, sinf(ang));
    float R = trunkR(t.r, h);
    glm::vec3 p0 = glm::vec3(t.x, h, t.z) + d * (R * 0.85f), p1 = glm::vec3(t.x, h, t.z) + d * (R + ln * 0.72f);
    glm::vec3 p2 = p1 + d * (ln * 0.28f) + glm::vec3(0, ln * 0.12f, 0);
    if (mBranch) {   // 가지 모델: 잘린 끝(-x, 굵기 0.17, 가운데 y 0.11)을 줄기 속 p0 에, 끝이 위로 휜다. 축 둘레로 조금씩 비튼다
        float L = glm::length(p2 - p0) + R * 0.15f, sc = th / 0.17f, twist = rf(-0.5f, 0.5f);
        glm::mat4 Mb = glm::translate(glm::mat4(1.0f), p0) * glm::rotate(glm::mat4(1.0f), -ang, glm::vec3(0, 1, 0)) *
                       glm::rotate(glm::mat4(1.0f), twist, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), { L, sc, sc }) *
                       glm::translate(glm::mat4(1.0f), { 0.5f, -0.11f, 0.02f });
        addModel(mBranch, Mb, modelMaterial(), false);
        // 충돌: 잰 모양 칸마다 가지 굵기 상자 (끝의 갈라진 잔가지는 가는 가운데만)
        for (const auto& b : BRANCH_PROF) {
            glm::vec3 c = glm::vec3(Mb * glm::vec4(b[0], b[1], b[2], 1.0f));
            float r = std::min(b[3], b[0] > 0.25f ? 0.09f : 1.0f) * sc;
            hid(c, glm::vec3(1.8f * r));
        }
    } else {
        rod(p0, p1, th, th, M.bark);
        rod(p0 + glm::vec3(0, th * 0.5f, 0), p1 + glm::vec3(0, th * 0.5f, 0), th * 0.6f, 0.25f, M.moss);
        rod(p1, p2, th * 0.7f, th * 0.7f, M.barkL);
    }
    if (!mBranch) {
        hidChain(p0 + glm::vec3(0, th * 0.45f, 0), p1 + glm::vec3(0, th * 0.45f, 0), th * 0.8f, th * 0.8f, th * 0.7f);
        hidChain(p1, p2, th * 0.55f, th * 0.55f, th * 0.5f);
    }
    // 잎: 가지 끝에 큰 뭉치, 가지 중간에 작은 뭉치
    float s = rf(5.0f, 7.0f);
    glm::vec3 c = p2 + glm::vec3(0, s * 0.35f, 0);
    c.x = glm::clamp(c.x, -87.0f + s, 87.0f - s);
    c.z = glm::clamp(c.z, -87.0f + s, 87.0f - s);
    clump(c, { s, s * 0.6f, s }, 18, s * 1.1f);
    clump(glm::mix(p0, p1, rf(0.5f, 0.8f)) + glm::vec3(0, th + 1.5f, 0), glm::vec3(3.5f, 2.2f, 3.5f), 8, 5.0f);
}

// 줄기를 두른 고리 발판 (폭 2.2m): 판 + 버팀대 + 숨은 상자 고리
static void ringDeck(const Tree& t, float y, const Mats& M) {
    float R = trunkR(t.r, y), W = 2.2f, rm = R + W * 0.5f;
    int n = std::max(16, (int)ceilf(2.0f * PI * (R + W) / 1.6f));
    for (int k = 0; k < n; ++k) {
        float a = k * 2.0f * PI / n;
        glm::vec3 d(cosf(a), 0, sinf(a));
        float chord = 2.0f * (R + W) * tanf(PI / n) + 0.05f;
        D(glm::vec3(t.x, y - 0.25f, t.z) + d * rm, { W, 0.5f, chord }, a, 0.0f, k % 2 ? M.planks : M.planksD);
        hid(glm::vec3(t.x, y - 0.3f, t.z) + d * rm, { 1.9f, 0.6f, 1.9f });
        if (k % 4 == 0) {   // 버팀대 (줄기 → 발판 바깥 아래)
            rod(glm::vec3(t.x, y - 3.2f, t.z) + d * (trunkR(t.r, y - 3.2f) - 0.2f), glm::vec3(t.x, y - 0.5f, t.z) + d * (R + W - 0.3f), 0.35f, 0.35f, M.planksD);
            D(glm::vec3(t.x, y + 0.55f, t.z) + d * (R + W - 0.1f), { 0.25f, 1.1f, 0.25f }, a, 0.0f, M.planksD);   // 난간 기둥
        }
    }
}

// 와이어 발사대 (포획 작전 장치): 받침 + 길목을 겨눈 포신
static void launcher(glm::vec3 base, float aim, const Mats& M) {
    if (mLauncher) {   // 길이 2.6m, 포신이 모델 +x
        put(mLauncher, base, aim, glm::vec3(2.6f));
        hid(base + glm::vec3(0, 0.45f, 0), { 1.3f, 0.9f, 1.3f });
        return;
    }
    bo::box(base + glm::vec3(0, 0.4f, 0), { 1.4f, 0.8f, 1.4f }, M.iron);
    glm::vec3 d(cosf(aim), 0, sinf(aim));
    rod(base + glm::vec3(0, 1.0f, 0), base + d * 3.0f + glm::vec3(0, 1.9f, 0), 0.55f, 0.55f, M.iron);
    D(base + glm::vec3(0, 1.2f, 0), { 0.9f, 0.9f, 1.6f }, aim, 0.0f, M.iron);
}

// 36m 밧줄 다리: 두 고리 발판 바깥끝 사이. 가운데 2.5m 처짐
static void ropeBridge(const Tree& A, const Tree& B, float y, const Mats& M) {
    glm::vec2 a(A.x, A.z), b(B.x, B.z), d = glm::normalize(b - a), side(-d.y, d.x);
    glm::vec2 s = a + d * (trunkR(A.r, y) + 1.6f), e = b - d * (trunkR(B.r, y) + 1.6f);
    float L = glm::length(e - s);
    int n = std::max(8, (int)ceilf(L / 0.9f));
    auto P = [&](float u, float off, float up) {
        glm::vec2 q = glm::mix(s, e, u) + side * off;
        return glm::vec3(q.x, y - 2.5f * 4.0f * u * (1.0f - u) + up, q.y);
    };
    for (int i = 0; i < n; ++i) {
        float u0 = float(i) / n, u1 = float(i + 1) / n;
        rod(P(u0, 0, -0.15f), P(u1, 0, -0.15f), 2.0f, 0.3f, i % 2 ? M.planks : M.planksD);
        for (float o : { -1.0f, 1.0f }) {
            rod(P(u0, o, 1.1f), P(u1, o, 1.1f), 0.12f, 0.12f, M.rope);
            if (i % 3 == 0) rod(P(u0, o, 0), P(u0, o, 1.1f), 0.1f, 0.1f, M.rope);
        }
    }
    for (int i = 0; i <= n; ++i) hid(P(float(i) / n, 0, -0.25f), { 1.5f, 0.5f, 1.5f });
}

// 줄기 바깥을 도는 나선 계단 0 → 18 → 36m. 칸 높이 0.5m, 발판 고리 바깥 끝에 닿는다
//   디딤판 = 널판 두 장 (틈), 밑에 줄기에서 뻗은 까치발, 바깥 옆판(계단 테두리)이 디딤판 끝을 잇고, 3칸마다 난간 기둥 + 밧줄 손잡이
static void spiralStairs(const Tree& t, float a0, const Mats& M) {
    float a = a0;
    glm::vec3 prevEdge(0), prevPost(0);
    bool havePost = false;
    for (int i = 0; i < 72; ++i) {
        float y = 0.5f * (i + 1), R = trunkR(t.r, y), rs = R + 2.2f + 1.2f;
        glm::vec3 d(cosf(a), 0, sinf(a)), tg(-sinf(a), 0, cosf(a)), O(t.x, 0, t.z);
        glm::vec3 c = O + glm::vec3(0, y - 0.09f, 0) + d * rs;
        float jit = 0.04f * sinf(i * 12.9898f);   // 손으로 박은 널판: 살짝 어긋난다 (rng 를 안 써서 뒤 배치가 안 바뀐다)
        for (float o : { -0.36f, 0.36f })
            D(c + tg * o, { 2.6f, 0.16f, 0.66f }, a + jit, 0.0f, (i + (o > 0)) % 2 ? M.planks : M.planksD);
        hid(c - glm::vec3(0, 0.16f, 0), { 1.9f, 0.5f, 1.9f });
        // 까치발: 줄기 → 디딤판 바깥 아래
        if (i % 2 == 0) rod(O + glm::vec3(0, y - 1.9f, 0) + d * (trunkR(t.r, y - 1.9f) - 0.2f), c + d * 1.0f - glm::vec3(0, 0.15f, 0), 0.22f, 0.22f, M.planksD);
        D(O + glm::vec3(0, y - 0.3f, 0) + d * (R + 0.9f), { 0.5f, 0.35f, 1.2f }, a, 0.0f, M.planksD);   // 줄기에 박은 받침목
        // 바깥 옆판: 이전 칸 끝 → 이번 칸 끝 (디딤판 아래로 이어진 테두리)
        glm::vec3 edge = c + d * 1.25f - glm::vec3(0, 0.2f, 0);
        if (i > 0) rod(prevEdge, edge, 0.14f, 0.38f, M.planksD);
        prevEdge = edge;
        // 난간 기둥과 밧줄 손잡이
        if (i % 3 == 0) {
            glm::vec3 post = c + d * 1.18f + glm::vec3(0, 0.6f, 0);
            D(post, { 0.18f, 1.3f, 0.18f }, a, 0.0f, M.planksD);
            glm::vec3 top = post + glm::vec3(0, 0.62f, 0);
            if (havePost) {
                rod(prevPost, top, 0.09f, 0.09f, M.rope);
                rod(prevPost - glm::vec3(0, 0.5f, 0), top - glm::vec3(0, 0.5f, 0), 0.06f, 0.06f, M.rope);
            }
            prevPost = top; havePost = true;
        }
        a -= 1.2f / rs;   // 시계 방향으로 한 칸 (1.2m)
    }
    // 들머리: 땅에 박은 굵은 기둥 둘과 첫 칸 앞 디딤돌
    glm::vec3 d0(cosf(a0), 0, sinf(a0)), t0(-sinf(a0), 0, cosf(a0));
    glm::vec3 foot = glm::vec3(t.x, 0, t.z) + d0 * (trunkR(t.r, 0.5f) + 3.4f) + t0 * 1.3f;
    for (float o : { -1.4f, 1.4f }) D(foot + d0 * o + glm::vec3(0, 1.0f, 0), { 0.35f, 2.0f, 0.35f }, a0, 0.0f, M.planksD);
    D(foot + glm::vec3(0, 0.1f, 0), { 2.4f, 0.2f, 1.4f }, a0, 0.0f, M.rock);
}

static void build() {
    rng.seed(2124u);
    preloadModels(DIR, { "stump", "launcher", "wagon", "log", "branch", "rock" });
    loadBark();
    cards.clear();
    trunkVerts.clear();
    if (trunkMesh.vao) { glDeleteVertexArrays(1, &trunkMesh.vao); glDeleteBuffers(1, &trunkMesh.vbo); trunkMesh = Mesh{}; }
    if (terrMesh.vao) { glDeleteVertexArrays(1, &terrMesh.vao); glDeleteBuffers(1, &terrMesh.vbo); terrMesh = Mesh{}; }
    mBranch = loadModel(DIR, "branch");
    mStump = loadModel(DIR, "stump");
    mLauncher = loadModel(DIR, "launcher");
    mWagon = loadModel(DIR, "wagon");
    mLog = loadModel(DIR, "log");
    mRock = loadModel(DIR, "rock");
    for (Model* m : { mStump, mLauncher, mLog, mBranch, mRock }) if (m) registerInstanced(&m->mesh, m->tex);   // 여러 번 놓는 모델은 한 번에 그린다
    bo::shell({ 0.22f, 0.30f, 0.20f }, { 0.20f, 0.23f, 0.13f });   // 숲 바닥: 그늘진 풀흙

    Mats M;
    M.bark = bo::mat({ 0.33f, 0.22f, 0.16f }, TEX_CONCRETE, 7.0f);     // #54392a
    M.barkL = bo::mat({ 0.48f, 0.34f, 0.23f }, TEX_CONCRETE, 7.0f);    // #9e704e 쪽으로
    M.barkD = bo::mat({ 0.25f, 0.17f, 0.12f }, TEX_CONCRETE, 7.0f);
    M.moss = bo::mat({ 0.36f, 0.42f, 0.23f }, TEX_CONCRETE, 5.0f);     // #5c6c3a
    M.leaves = bo::mat({ 0.18f, 0.28f, 0.15f }, TEX_CONCRETE, 9.0f, 0.05f, 4.0f);    // #2e4826
    M.leavesL = bo::mat({ 0.44f, 0.57f, 0.25f }, TEX_CONCRETE, 9.0f, 0.05f, 4.0f);   // #709240
    // 나무판·상자: room_21.frag 가 널판(무늬 13)·상자 면(무늬 14) 텍스처를 입힌다. 색은 텍스처에 곱하는 밝기
    M.planks = bo::mat({ 0.95f, 0.92f, 0.88f }, TEX_PANEL, 3.0f);
    M.planksD = bo::mat({ 0.70f, 0.66f, 0.62f }, TEX_PANEL, 3.0f);
    M.planks.pattern = M.planksD.pattern = 13;
    M.rope = bo::mat({ 0.72f, 0.62f, 0.44f }, -1);
    M.rock = bo::mat({ 0.43f, 0.43f, 0.39f }, TEX_CONCRETE, 5.0f);
    M.crate = bo::mat({ 0.95f, 0.92f, 0.88f }, TEX_CRATE, 1.5f);
    M.crate.pattern = 14;
    M.iron = bo::metal({ 0.24f, 0.24f, 0.25f });                         // #3c3c3e
    M.fern = bo::mat({ 0.24f, 0.36f, 0.17f }, -1, 4.0f, 0.05f, 4.0f);
    M.lamp = bo::glow({ 1.0f, 0.75f, 0.40f }, 2.5f);

    // ---------- 흙 숲길: 바닥 셰이더(room_21.frag groundColor)가 roadX·roadHW 로 직접 그린다 (가장자리가 풀로 번진다) ----------

    // ---------- 거목 ----------
    float stairA[30] = {};
    for (int i = 0; i < 30; ++i) {
        const Tree& t = TREES[i];
        stairA[i] = atan2f(0.0f, roadX(t.z) - t.x);   // 계단 들머리는 길 쪽
        trunk(t, M);
        if (!mStump) roots(i, t, stairA[i], M);
        // 가지 5~7개 (40~150m). 길목 거목은 둘을 길 쪽으로 40~70m 에
        int nb = 5 + (int)(rng() % 3);
        for (int b = 0; b < nb; ++b) {
            float h = rf(40, 150), ang = rf(0, 6.2832f);
            if (isLine(i) && b < 2) { ang = atan2f(0.0f, roadX(t.z) - t.x) + rf(-0.5f, 0.5f); h = rf(40, 70); }
            float ln = rf(16, 28), th = rf(1.6f, 2.8f);
            while (ln > 4 && std::max(fabsf(t.x + cosf(ang) * (t.r + ln)), fabsf(t.z + sinf(ang) * (t.r + ln))) > 86.0f) ln -= 2;
            if (ln > 4) branch(t, h, ang, ln, th, M);
        }
        // 잎 덮개 110~179m: 8~11 덩어리. 머리 위를 거의 덮고 틈으로 하늘과 빛줄기가 든다
        int nc = 8 + (int)(rng() % 4);
        for (int c = 0; c < nc; ++c) {
            glm::vec3 s = { rf(16, 26), rf(8, 14), rf(16, 26) };
            glm::vec3 cc = { t.x + rf(-20, 20), rf(112, 172), t.z + rf(-20, 20) };
            cc.x = glm::clamp(cc.x, -88.0f + s.x * 0.5f, 88.0f - s.x * 0.5f);
            cc.z = glm::clamp(cc.z, -88.0f + s.z * 0.5f, 88.0f - s.z * 0.5f);
            cc.y = std::min(cc.y, bo::TOP - s.y * 0.5f - 0.5f);
            float yaw = rf(0, 6.28f);
            (void)yaw;
            clump(cc, s * 0.5f, 30, 11.0f);   // 덮개 덩어리 = 큰 잎 판 뭉치
            hid(cc, s * glm::vec3(0.68f, 0.8f, 0.68f));
        }
        // 덩굴 둘 (덮개에서 아래로)
        for (int v = 0; v < 2; ++v) {
            float a = rf(0, 6.28f), rr = trunkR(t.r, 120) + rf(2, 10), len = rf(25, 55);
            glm::vec3 top(t.x + cosf(a) * rr, 132.0f, t.z + sinf(a) * rr);
            if (fabsf(top.x) < 87 && fabsf(top.z) < 87) D(top - glm::vec3(0, len * 0.5f, 0), { 0.35f, len, 0.35f }, 0.0f, 0.0f, M.moss);
        }
    }

    // ---------- 조사병단 발판 ----------
    int lanterns = 0;
    for (int i = 0; i < 30; ++i) {
        const Tree& t = TREES[i];
        bool deep = !isLine(i) && i % 3 == 0;
        if (!isLine(i) && !deep) continue;
        const float lv[2][2] = { { 30.0f, 60.0f }, { 18.0f, 36.0f } };
        for (float y : lv[isLine(i)]) {
            ringDeck(t, y, M);
            float R = trunkR(t.r, y), aRoad = atan2f(0.0f, roadX(t.z) - t.x), aBack = aRoad + PI;
            glm::vec3 back = glm::vec3(t.x, y, t.z) + glm::vec3(cosf(aBack), 0, sinf(aBack)) * (R + 1.1f);
            // 보급 상자·신호탄 상자 (길 반대쪽)
            bo::box(back + glm::vec3(0, 0.55f, 0), glm::vec3(1.1f), M.crate);
            if (isLine(i)) bo::box(back + glm::vec3(cosf(aBack + 1.57f) * 1.3f, 0.4f, sinf(aBack + 1.57f) * 1.3f), { 0.9f, 0.8f, 0.9f }, M.crate);
            if (isLine(i) && y == 18.0f)
                for (float da : { -0.35f, 0.0f, 0.35f })
                    launcher(glm::vec3(t.x, y, t.z) + glm::vec3(cosf(aRoad + da), 0, sinf(aRoad + da)) * (R + 1.1f), aRoad + da, M);
            if ((deep || y == 36.0f) && lanterns < 14) {   // 등불
                float al = aBack + 1.0f;
                glm::vec3 p = glm::vec3(t.x, y, t.z) + glm::vec3(cosf(al), 0, sinf(al)) * (R + 1.9f);
                bo::box(p + glm::vec3(0, 1.4f, 0), { 0.5f, 0.7f, 0.5f }, M.lamp, false);
                bo::light(p + glm::vec3(0, 2.0f, 0), { 1.1f, 0.8f, 0.45f }, 18.0f);
                ++lanterns;
            }
        }
    }
    for (const auto& br : BRIDGE) ropeBridge(TREES[br[0]], TREES[br[1]], 36.0f, M);
    for (int s : STAIR) spiralStairs(TREES[s], stairA[s], M);

    // ---------- 땅: 둔덕, 쓰러진 통나무, 바위, 고사리 ----------
    terrain();
    auto clearOf = [&](glm::vec2 p, float pad) {
        if (onRoad(p.x, p.y, pad)) return false;
        for (const Tree& t : TREES)
            if (glm::length(p - glm::vec2(t.x, t.z)) < 1.6f * t.r + 12.0f + pad) return false;   // 판뿌리 갈래까지 피함
        return true;
    };
    for (int i = 0, made = 0; i < 400 && made < 7; ++i) {
        glm::vec2 c(rf(-80, 80), rf(-80, 80));
        float a = rf(0, 3.1416f), len = rf(18, 30), dm = rf(3.0f, 4.0f);
        glm::vec2 d(cosf(a), sinf(a)), e0 = c - d * (len * 0.5f), e1 = c + d * (len * 0.5f);
        if (std::max({ fabsf(e0.x), fabsf(e0.y), fabsf(e1.x), fabsf(e1.y) }) > 84 || !clearOf(c, dm) || !clearOf(e0, dm * 0.5f) || !clearOf(e1, dm * 0.5f)) continue;
        float gy = std::min({ groundH(c.x, c.y), groundH(e0.x, e0.y), groundH(e1.x, e1.y) });   // 둔덕에 묻히게 가장 낮은 땅에
        glm::vec3 p0(e0.x, gy + dm * 0.45f, e0.y), p1(e1.x, gy + dm * 0.45f, e1.y);
        if (mLog) put(mLog, { c.x, gy, c.y }, a + (rng() % 2 ? PI : 0.0f), { len, dm / 0.33f, dm / 0.33f });   // 모델 굵기 0.31~0.38 (길이 1)
        else {
            for (int k = 0; k < 3; ++k) rod(p0, p1, dm * 0.9f, dm * 0.9f, k == 1 ? M.barkL : M.bark, k * 0.5236f);   // 축 둘레로 30° 씩 돌린 세 상자 = 둥근 통나무
            rod(p0 + glm::vec3(0, dm * 0.5f, 0), p1 + glm::vec3(0, dm * 0.5f, 0), dm * 0.5f, 0.3f, M.moss);
        }
        hidChain(p0 + glm::vec3(0, dm * 0.4f, 0), p1 + glm::vec3(0, dm * 0.4f, 0), dm * 0.75f, dm * 0.85f, 1.5f);
        ++made;
    }
    for (int i = 0, made = 0; i < 300 && made < 22; ++i) {
        glm::vec2 c(rf(-84, 84), rf(-84, 84));
        float s = rf(1.2f, 4.0f);
        if (onRoad(c.x, c.y, 1.0f) || bo::inSpawnHole({ c.x, 0, c.y }, glm::vec3(s))) continue;
        bool inTree = false;
        for (const Tree& t : TREES) inTree |= glm::length(c - glm::vec2(t.x, t.z)) < 1.6f * t.r + s;
        if (inTree) continue;
        float yaw = rf(0, 6.28f), tall = 1.0f + rf(-0.2f, 0.2f);
        // 이끼 바위 모델 (크기 1 × 0.58 × 0.82, 바닥 y = 0): 살짝 묻어 놓는다. 없으면 상자
        float gy = groundH(c.x, c.y);
        if (mRock) put(mRock, { c.x, gy - 0.08f * s, c.y }, yaw, { s * 1.3f, s * 1.3f * tall, s * 1.3f });
        else D({ c.x, s * 0.35f, c.y }, { s * 1.3f, s * 0.75f, s }, yaw, tall - 1.0f, M.rock);
        hid({ c.x, gy + s * 0.3f, c.y }, { s * 0.8f, s * 0.6f, s * 0.7f });
        ++made;
    }
    for (int i = 0; i < 70; ++i) {   // 고사리 덤불 (충돌 없음)
        glm::vec2 c(rf(-86, 86), rf(-86, 86));
        if (onRoad(c.x, c.y, 0.5f)) continue;
        float s = rf(1.2f, 3.0f), a = rf(0, 6.28f);
        (void)a;
        clump({ c.x, groundH(c.x, c.y) + s * 0.4f, c.y }, { s * 0.6f, s * 0.3f, s * 0.6f }, 5, s * 1.4f);   // 바닥 덤불도 잎 판 뭉치
    }

    // ---------- 함정 길목: 부서진 보급 마차, 짐수레 바퀴, 상자 더미 (빈 땅을 절반 넘게 남긴다) ----------
    {
        glm::vec3 w(roadX(16.0f) - 3.0f, 0, 16.0f);   // 마차: 앞바퀴 하나가 빠져 기울었다
        if (mWagon) put(mWagon, w, 1.45f, glm::vec3(6.5f), true);   // 길이 6.5m (빠진 바퀴 포함)
        else {
            D(w + glm::vec3(0, 1.5f, 0), { 6.0f, 1.4f, 2.8f }, 1.45f, 0.12f, M.planksD);
            D(w + glm::vec3(0, 2.6f, 0), { 5.4f, 0.9f, 2.5f }, 1.45f, 0.12f, M.planks);
            for (float o : { -1.5f, 1.5f }) D(w + glm::vec3(o, 0.9f, -1.8f), { 1.8f, 1.8f, 0.25f }, 1.45f + 1.57f, 0.0f, M.planksD);
            D(w + glm::vec3(1.7f, 0.15f, 3.5f), { 1.8f, 0.25f, 1.8f }, 0.4f, 0.0f, M.planksD);   // 빠진 바퀴
            hid(w + glm::vec3(0, 1.4f, 0), { 2.4f, 2.8f, 5.4f });
        }
        glm::vec3 wl(roadX(-17.0f) + 6.0f, 0.0f, -17.0f);   // 쓰러진 짐수레 바퀴
        D(wl + glm::vec3(0, 0.15f, 0), { 2.0f, 0.25f, 2.0f }, 0.3f, 0.0f, M.planksD);
        const glm::vec2 piles[] = { { -6.0f, -14.0f }, { 14.0f, 4.0f }, { 2.0f, 21.0f } };
        for (glm::vec2 p : piles) {
            bo::box({ p.x, 0.6f, p.y }, glm::vec3(1.2f), M.crate);
            bo::box({ p.x + 1.3f, 0.6f, p.y + 0.2f }, glm::vec3(1.2f), M.crate);
            bo::box({ p.x + 0.6f, 1.8f, p.y + 0.1f }, glm::vec3(1.2f), M.crate);
        }
    }

    // ---------- 빛: 잎 사이 햇빛(+x+z 위쪽) + 땅 근처 녹색 산란광 ----------
    for (const glm::vec3& p : { glm::vec3(40, 150, 40), glm::vec3(-30, 150, 30), glm::vec3(30, 150, -30), glm::vec3(-40, 150, -40) })
        bo::light(p, { 0.95f, 1.0f, 0.78f }, 60.0f);
    for (const glm::vec3& p : { glm::vec3(4, 12, 0), glm::vec3(-50, 10, 0), glm::vec3(50, 10, 0), glm::vec3(0, 10, -55), glm::vec3(0, 10, 55),
                                glm::vec3(0, 80, 0), glm::vec3(-45, 70, -45), glm::vec3(45, 70, 45) })
        bo::light(p, { 0.72f, 0.84f, 0.58f }, 40.0f);
}

// 잎 판은 그림자 패스에서 빼고 그린다 (그림자 셰이더는 잎 모양을 오려낼 수 없어 네모 그림자가 된다)
static void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {   // room_21.frag: 방 좌표(안개·빛줄기 높이), 껍질 텍스처
            glUniformMatrix4fv(U(sceneProg, "roomInv"), 1, GL_FALSE, glm::value_ptr(glm::inverse(roomToWorld())));
            glActiveTexture(GL_TEXTURE0 + BARK_UNIT);
            glBindTexture(GL_TEXTURE_2D_ARRAY, barkArr);
            glUniform1i(U(sceneProg, "barkArr"), BARK_UNIT);
            glActiveTexture(GL_TEXTURE0);
        }
    }
    if (!trunkMesh.vao && !trunkVerts.empty()) trunkMesh = uploadMesh(trunkVerts);
    if (trunkMesh.vao) drawMesh(trunkMesh, roomToWorld(), TRUNKMAT);
    if (!terrMesh.vao && !terrVerts.empty()) terrMesh = uploadMesh(terrVerts);
    if (terrMesh.vao) drawMesh(terrMesh, roomToWorld(), TERRMAT);   // 줄기는 그림자도 드리운다
    if (shadowPass) return;
    if (!skyMesh.vao) {
        std::vector<float> v;
        auto P = [](float th, float ph) { return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)); };
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < 16; ++j) {
                float t0 = PI * i / 8, t1 = PI * (i + 1) / 8, p0 = 2 * PI * j / 16, p1 = 2 * PI * (j + 1) / 16;
                glm::vec3 a = P(t0, p0), b = P(t1, p0), c = P(t1, p1), d = P(t0, p1);
                pushVert(v, a, a); pushVert(v, c, c); pushVert(v, b, b);
                pushVert(v, a, a); pushVert(v, d, d); pushVert(v, c, c);
            }
        skyMesh = uploadMesh(v);
    }
    glm::mat4 W = roomToWorld();
    drawMesh(skyMesh, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(-330.0f)), BACKDROP);
    for (const Card& c : cards) drawMesh(cubeMesh, W * c.m, c.mat);
}

}  // namespace r21

REGISTER_ROOM(RoomDef{ 21, "TITAN", "rooms/room_21.frag", r21::build, nullptr, r21::draw, STYLE_FLAT });   // 애니 배경 그림 칠은 room_21.frag 가 다 한다 (방 20 처럼 엔진 후처리 없이)
