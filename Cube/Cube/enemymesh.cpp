// 적 몸: 면이 깎인 유리 같은 로우폴리 사람형. 부위마다 단면(고리)을 쌓아 만든다 (enemyRig 의 관절 좌표계 기준)
//   정점: 위치, 면 법선(각진 음영), 부드러운 법선(정점 색 자리. 외곽선은 실루엣에만 생기도록)
#include "cube.h"

Mesh enemyHeadMesh, enemyTorsoMesh, enemyArmMesh, enemyLegMesh, droneBodyMesh;

namespace {
struct Ring { float y, rx, rz, cz; };   // 높이, 가로·앞뒤 반지름, 앞쪽(+Z)으로 치우침

std::mt19937 facetRng(4242);
float jit(float a) { std::uniform_real_distribution<float> d(-a, a); return d(facetRng); }

void vert(std::vector<float>& d, glm::vec3 p, glm::vec3 n, glm::vec3 sn) {
    d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, sn.x, sn.y, sn.z });
}

void tri(std::vector<float>& d, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 sa, glm::vec3 sb, glm::vec3 sc) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-9f) return;
    n = glm::normalize(n);
    vert(d, a, n, sa); vert(d, b, n, sb); vert(d, c, n, sc);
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
            tri(d, P[i][s], P[i + 1][s], P[i + 1][t], sm(i, s), sm(i + 1, s), sm(i + 1, t));
            tri(d, P[i][s], P[i + 1][t], P[i][t], sm(i, s), sm(i + 1, t), sm(i, t));
        }
    size_t L = rings.size() - 1;
    glm::vec3 c0(0.0f, rings[0].y, rings[0].cz), c1(0.0f, rings[L].y, rings[L].cz);
    for (int s = 0; s < sides; ++s) {
        int t = (s + 1) % sides;
        tri(d, c0, P[0][s], P[0][t], glm::vec3(0, -1, 0), sm(0, s), sm(0, t));
        tri(d, c1, P[L][t], P[L][s], glm::vec3(0, 1, 0), sm(L, t), sm(L, s));
    }
}
}

void buildEnemyMeshes() {
    std::vector<float> head, torso, arm, leg;
    // 머리 (원점 = 머리 중심, 키 약 0.36): 좁은 턱 → 광대 → 정수리
    loft(head, { { -0.17f, 0.05f, 0.05f, 0.03f }, { -0.12f, 0.1f, 0.11f, 0.03f }, { -0.03f, 0.13f, 0.14f, 0.01f },
                 { 0.08f, 0.13f, 0.14f, 0.0f }, { 0.16f, 0.09f, 0.1f, -0.01f }, { 0.2f, 0.025f, 0.03f, -0.01f } }, 7, 0.1f, 1.0f);
    // 몸통 (원점 = 가슴 아래, 골반 -0.36 ~ 목 0.44): 골반 → 허리 → 가슴 → 어깨 → 목
    loft(torso, { { -0.36f, 0.19f, 0.12f, 0.0f }, { -0.2f, 0.16f, 0.11f, 0.0f }, { -0.02f, 0.19f, 0.13f, 0.01f },
                  { 0.15f, 0.25f, 0.15f, 0.02f }, { 0.28f, 0.27f, 0.14f, 0.0f }, { 0.35f, 0.15f, 0.1f, 0.0f },
                  { 0.38f, 0.065f, 0.065f, 0.0f }, { 0.48f, 0.055f, 0.055f, 0.0f } }, 8, 0.08f, 1.0f);
    // 팔 (원점 = 어깨, 아래로 0.75): 위팔 → 팔꿈치 → 아래팔 → 손
    loft(arm, { { 0.04f, 0.08f, 0.085f, 0.0f }, { -0.3f, 0.06f, 0.065f, 0.0f }, { -0.36f, 0.055f, 0.06f, 0.01f },
                { -0.6f, 0.045f, 0.045f, 0.01f }, { -0.66f, 0.055f, 0.035f, 0.015f }, { -0.76f, 0.035f, 0.025f, 0.02f } }, 6, 0.1f, 1.0f);
    // 다리 (원점 = 골반 관절, 아래로 0.9 = 바닥): 허벅지 → 무릎 → 정강이 → 발목 + 앞으로 나온 발
    loft(leg, { { 0.02f, 0.115f, 0.12f, 0.0f }, { -0.38f, 0.085f, 0.095f, 0.01f }, { -0.46f, 0.08f, 0.09f, 0.0f },
                { -0.8f, 0.055f, 0.06f, -0.01f }, { -0.84f, 0.06f, 0.065f, 0.0f } }, 6, 0.1f, 1.0f);
    loft(leg, { { -0.9f, 0.065f, 0.12f, 0.06f }, { -0.84f, 0.06f, 0.1f, 0.04f } }, 5, 0.06f);
    // 드론 몸 (원점 = 몸 가운데, 지름 약 0.85): 아래 뾰족 → 넓은 허리 → 위 뾰족, 깎인 보석 모양
    std::vector<float> drone;
    loft(drone, { { -0.38f, 0.04f, 0.04f, 0.0f }, { -0.2f, 0.3f, 0.3f, 0.0f }, { -0.02f, 0.42f, 0.42f, 0.0f },
                  { 0.12f, 0.36f, 0.36f, 0.0f }, { 0.3f, 0.06f, 0.06f, 0.0f } }, 6, 0.1f, 1.0f);
    droneBodyMesh = uploadMesh(drone);
    enemyHeadMesh = uploadMesh(head);
    enemyTorsoMesh = uploadMesh(torso);
    enemyArmMesh = uploadMesh(arm);
    enemyLegMesh = uploadMesh(leg);
}
