// 적 몸: 면이 큰 로우폴리 사람형 15조각 + 무기. 부위마다 단면(고리)을 쌓아 만든다 (enemyRig 의 관절 좌표계 기준)
//   길고 마른 팔다리, 작은 머리, 좁은 허리. 고리 변 수를 적게 해서 면이 크고 평평하게 칠해진다
//   정점: 위치, 면 법선(각진 음영), 부드러운 법선(정점 색 자리. 외곽선은 실루엣에만 생기도록)
#include "cube.h"

Mesh enemyPartMesh[EP_COUNT], droneBodyMesh, bladeMesh, shieldMesh, grenadeMesh, bottleMesh;

// 파편 상자 (enemyRig 관절 좌표계, 메쉬와 같은 크기): 가운데, 반 크기
#define LR(v) v, v   // 왼·오른 짝
const glm::vec3 ENEMY_PART_C[EP_COUNT] = { { 0, -0.09f, 0 }, { 0, 0.3f, 0.01f }, { 0, 0.15f, 0.01f },
    LR(glm::vec3(0, -0.18f, 0)), LR(glm::vec3(0, -0.17f, 0)), LR(glm::vec3(0, -0.085f, 0)),
    LR(glm::vec3(0, -0.23f, 0)), LR(glm::vec3(0, -0.22f, 0)), LR(glm::vec3(0, -0.035f, 0.05f)) };
const glm::vec3 ENEMY_PART_H[EP_COUNT] = { { 0.16f, 0.1f, 0.1f }, { 0.24f, 0.3f, 0.12f }, { 0.08f, 0.15f, 0.1f },
    LR(glm::vec3(0.07f, 0.19f, 0.07f)), LR(glm::vec3(0.05f, 0.17f, 0.05f)), LR(glm::vec3(0.045f, 0.085f, 0.022f)),
    LR(glm::vec3(0.09f, 0.24f, 0.09f)), LR(glm::vec3(0.055f, 0.22f, 0.06f)), LR(glm::vec3(0.045f, 0.035f, 0.1f)) };
#undef LR

namespace {
struct Ring { float y, rx, rz, cz; };   // 높이, 가로·앞뒤 반지름, 앞쪽(+Z)으로 치우침

std::mt19937 facetRng(4242);
float jit(float a) { std::uniform_real_distribution<float> d(-a, a); return d(facetRng); }

void vert(std::vector<float>& d, glm::vec3 p, glm::vec3 n, glm::vec3 sn) {
    d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, sn.x, sn.y, sn.z });
}

// 몸 메쉬만 면 법선 길이에 금 선 자리를 싣는다: 길이 1.5 + 0.5 * tag. 한 면 안에서 세 법선이 평행하니 보간한 길이가
// 무게중심 좌표대로 정확히 섞이고, 셰이더(PAT_FACET)는 tag 가 0 인 두 꼭짓점을 잇는 모서리에 가는 선을 긋는다
bool seamTags = false;

void tri(std::vector<float>& d, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 sa, glm::vec3 sb, glm::vec3 sc, glm::vec3 tag = glm::vec3(0.0f)) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-9f) return;
    n = glm::normalize(n);
    glm::vec3 k = seamTags ? 1.5f + 0.5f * tag : glm::vec3(1.0f);
    vert(d, a, n * k.x, sa); vert(d, b, n * k.y, sb); vert(d, c, n * k.z, sc);
}

// 고리를 아래에서 위로 쌓아 옆면을 잇고 위아래를 막는다. 꼭짓점을 조금씩 흔들어 면마다 각도가 달라지게
void loft(std::vector<float>& d, const std::vector<Ring>& rings, int sides, float jitter, float twist = 0.0f) {
    std::vector<std::vector<glm::vec3>> P(rings.size());
    for (size_t i = 0; i < rings.size(); ++i) {
        const Ring& r = rings[i];
        for (int s = 0; s < sides; ++s) {
            float a = 2.0f * PI * (s + 0.5f * (i % 2) * twist) / sides + jit(0.12f);
            float k = 1.0f + jit(jitter);
            P[i].push_back({ cosf(a) * r.rx * k, r.y + jit(jitter * 0.4f) * r.rx, r.cz + sinf(a) * r.rz * k });
        }
    }
    auto sm = [&](size_t i, int s) {     // 부드러운 법선: 그 고리 중심에서 바깥쪽
        glm::vec3 c(0.0f, rings[i].y, rings[i].cz), v = P[i][s] - c;
        return glm::normalize(v + glm::vec3(0, (i == 0 ? -0.3f : (i + 1 == rings.size() ? 0.3f : 0.0f)), 0));
    };
    for (size_t i = 0; i + 1 < rings.size(); ++i)
        for (int s = 0; s < sides; ++s) {
            int t = (s + 1) % sides;
            tri(d, P[i][s], P[i + 1][s], P[i + 1][t], sm(i, s), sm(i + 1, s), sm(i + 1, t), { 0, 0, 1 });     // 세로 모서리
            tri(d, P[i][s], P[i + 1][t], P[i][t], sm(i, s), sm(i + 1, t), sm(i, t), { 0, 1, 0 });           // 고리 모서리 (대각선엔 선 없음)
        }
    size_t L = rings.size() - 1;
    glm::vec3 c0(0.0f, rings[0].y, rings[0].cz), c1(0.0f, rings[L].y, rings[L].cz);
    for (int s = 0; s < sides; ++s) {
        int t = (s + 1) % sides;
        tri(d, c0, P[0][s], P[0][t], glm::vec3(0, -1, 0), sm(0, s), sm(0, t), { 1, 0, 0 });
        tri(d, c1, P[L][t], P[L][s], glm::vec3(0, 1, 0), sm(L, t), sm(L, s), { 1, 0, 0 });
    }
}
}

void buildEnemyMeshes() {
    // 관절 좌표계: 팔다리는 원점(관절)에서 -Y 로 뻗고, 몸통·머리는 원점(허리·목)에서 +Y 로. 앞 = +Z
    // 짝(왼·오른)은 같은 메쉬를 짝수 칸에 하나만 만든다 (인스턴싱으로 같이 묶인다)
    std::vector<float> m[EP_COUNT];
    seamTags = true;
    // 슈퍼핫 포스터 비율: 넓은 어깨와 승모근 경사, 두꺼운 가슴, 잘록한 허리, 길쭉하고 작은 머리, 큰 손.
    // 변을 7~8 개로 늘리고 꼭짓점을 흔들어(jitter) 크기가 제각각인 삼각형 면으로 깨지게 한다
    // 골반: 허리(0) → 엉덩이 → 가랑이
    loft(m[EP_PELVIS], { { 0.0f, 0.13f, 0.09f, 0.0f }, { -0.06f, 0.165f, 0.105f, -0.005f }, { -0.13f, 0.16f, 0.1f, 0.0f }, { -0.2f, 0.09f, 0.075f, 0.0f } }, 8, 0.1f, 1.0f);
    // 가슴: 좁은 허리 → 갈비 → 두꺼운 가슴 → 넓은 어깨 → 승모근 경사 → 목
    loft(m[EP_CHEST], { { -0.02f, 0.115f, 0.085f, 0.0f }, { 0.08f, 0.13f, 0.09f, 0.0f }, { 0.18f, 0.175f, 0.11f, 0.01f },
                        { 0.28f, 0.215f, 0.13f, 0.025f }, { 0.37f, 0.245f, 0.13f, 0.02f }, { 0.44f, 0.27f, 0.11f, 0.0f },
                        { 0.5f, 0.2f, 0.09f, 0.0f }, { 0.55f, 0.08f, 0.07f, 0.0f }, { 0.62f, 0.055f, 0.055f, 0.01f } }, 8, 0.1f, 1.0f);
    // 머리 (원점 = 목 위): 위아래로 길쭉하고 앞이 평평한 달걀. 턱 → 광대 → 이마 → 정수리
    loft(m[EP_HEAD], { { 0.0f, 0.045f, 0.05f, 0.01f }, { 0.04f, 0.062f, 0.075f, 0.02f }, { 0.1f, 0.078f, 0.1f, 0.03f }, { 0.17f, 0.086f, 0.105f, 0.02f },
                       { 0.24f, 0.083f, 0.098f, 0.0f }, { 0.29f, 0.06f, 0.07f, -0.01f }, { 0.315f, 0.02f, 0.025f, -0.01f } }, 7, 0.1f, 1.0f);
    // 위팔 (어깨 → 팔꿈치 0.36, 둥근 어깻살), 아래팔 (→ 손목 0.33), 손 (크고 납작한 손바닥 0.17)
    loft(m[EP_UARM], { { 0.05f, 0.07f, 0.075f, 0.0f }, { -0.05f, 0.078f, 0.082f, 0.0f }, { -0.18f, 0.06f, 0.066f, 0.0f }, { -0.33f, 0.045f, 0.05f, 0.0f }, { -0.38f, 0.035f, 0.04f, 0.0f } }, 7, 0.1f, 1.0f);
    loft(m[EP_FARM], { { 0.02f, 0.045f, 0.05f, 0.0f }, { -0.07f, 0.055f, 0.055f, 0.005f }, { -0.2f, 0.042f, 0.045f, 0.0f }, { -0.31f, 0.03f, 0.032f, 0.0f }, { -0.345f, 0.025f, 0.028f, 0.0f } }, 7, 0.1f, 1.0f);
    loft(m[EP_HAND], { { 0.01f, 0.03f, 0.022f, 0.0f }, { -0.05f, 0.05f, 0.025f, 0.0f }, { -0.11f, 0.048f, 0.022f, 0.005f }, { -0.17f, 0.03f, 0.015f, 0.015f } }, 5, 0.08f, 1.0f);
    // 허벅지 (엉덩이 → 무릎 0.47), 정강이 (→ 발목 0.46, 뒤쪽 종아리), 발 (발목 아래 쐐기, 앞으로 길게)
    loft(m[EP_THIGH], { { 0.05f, 0.1f, 0.1f, 0.0f }, { -0.06f, 0.095f, 0.1f, 0.005f }, { -0.25f, 0.075f, 0.082f, 0.01f }, { -0.43f, 0.055f, 0.06f, 0.0f }, { -0.49f, 0.045f, 0.05f, 0.0f } }, 7, 0.1f, 1.0f);
    loft(m[EP_SHIN], { { 0.02f, 0.05f, 0.055f, 0.0f }, { -0.1f, 0.058f, 0.068f, -0.012f }, { -0.25f, 0.045f, 0.05f, -0.005f }, { -0.42f, 0.032f, 0.035f, 0.0f }, { -0.46f, 0.028f, 0.032f, 0.0f } }, 7, 0.1f, 1.0f);
    loft(m[EP_FOOT], { { -0.07f, 0.05f, 0.13f, 0.06f }, { -0.03f, 0.045f, 0.11f, 0.05f }, { 0.0f, 0.035f, 0.06f, 0.0f } }, 6, 0.06f);
    for (int p = 0; p < EP_COUNT; ++p)
        if (!m[p].empty()) enemyPartMesh[p] = uploadMesh(m[p]);
    // 드론 몸 (원점 = 몸 가운데, 지름 약 0.85): 네 면으로 깎은 팔면체 보석 모양
    std::vector<float> drone;
    loft(drone, { { -0.4f, 0.03f, 0.03f, 0.0f }, { -0.1f, 0.44f, 0.44f, 0.0f }, { 0.08f, 0.4f, 0.4f, 0.0f }, { 0.32f, 0.04f, 0.04f, 0.0f } }, 4, 0.02f);
    droneBodyMesh = uploadMesh(drone);
    seamTags = false;     // 무기는 금 선 없이
    // 무기 (원점 = 손잡이, +Y 로 뻗음): 칼날, 방패(가로 판, 앞 = +Z), 수류탄, 병
    std::vector<float> blade, shield, grenade, bottle;
    loft(blade, { { 0.0f, 0.018f, 0.018f, 0.0f }, { 0.11f, 0.018f, 0.018f, 0.0f }, { 0.12f, 0.055f, 0.012f, 0.0f },
                  { 0.14f, 0.032f, 0.006f, 0.0f }, { 0.5f, 0.026f, 0.005f, 0.0f }, { 0.6f, 0.002f, 0.002f, 0.0f } }, 4, 0.0f);
    loft(shield, { { -0.55f, 0.2f, 0.035f, 0.0f }, { -0.3f, 0.34f, 0.05f, 0.02f }, { 0.3f, 0.34f, 0.05f, 0.02f }, { 0.55f, 0.2f, 0.035f, 0.0f } }, 6, 0.0f);
    loft(grenade, { { -0.08f, 0.02f, 0.02f, 0.0f }, { -0.04f, 0.07f, 0.07f, 0.0f }, { 0.05f, 0.07f, 0.07f, 0.0f }, { 0.09f, 0.03f, 0.03f, 0.0f }, { 0.12f, 0.02f, 0.02f, 0.0f } }, 6, 0.04f, 1.0f);
    loft(bottle, { { -0.12f, 0.05f, 0.05f, 0.0f }, { 0.06f, 0.055f, 0.055f, 0.0f }, { 0.11f, 0.022f, 0.022f, 0.0f }, { 0.22f, 0.018f, 0.018f, 0.0f } }, 6, 0.03f);
    bladeMesh = uploadMesh(blade);
    shieldMesh = uploadMesh(shield);
    grenadeMesh = uploadMesh(grenade);
    bottleMesh = uploadMesh(bottle);
}
