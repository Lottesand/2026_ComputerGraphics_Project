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
//   포털: 벽 가운데는 지붕 위라 닿지 않아, 실내 공중에 띄운 고리 6개 (PORTALS)
#include "blockout.h"

namespace r23 {

const float HX = 131.0f, HZ = 76.0f;            // 방 반경 (벽 바깥면)
const float WX = 130.0f, WZ = 75.0f;            // 벽 안쪽면 (건물 260 x 150)
const float ROOF = 34.1f, CROWN = 52.6f;        // 평지붕·천창 처마 / 천창 꼭대기
const float VB = 33.0f, VL = 75.0f;             // 천창 반폭, 원통 볼트 반길이 (끝 반돔 중심 x = ±75)
const float LV[4] = { 0.0f, 8.5f, 17.0f, 25.5f };   // 층 바닥
const float GZ = 57.0f, GX = 116.0f;            // 회랑 안쪽 끝 (긴 벽 쪽 z, 끝 벽 쪽 x)

// +x 동쪽 반돔 아래, -x 서쪽 무대 앞, +y 천창 볼트 밑, -y 아트리움 바닥 위, +z / -z 긴 벽 회랑 1층
const glm::vec3 PORTALS[6] = { { 86.0f, 6.0f, 0.0f }, { -85.0f, 6.0f, 0.0f }, { 0.0f, 42.0f, 0.0f },
                               { 0.0f, 4.0f, -18.0f }, { 7.0f, 4.5f, 62.0f }, { 7.0f, 4.5f, -62.0f } };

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

void build() {
    roomOpen = true;                         // 껍데기 없음: 건물 벽·지붕이 방을 닫는다
    roomHalfLocal = glm::vec3(HX, ROOM_HALF, HZ);
    roomExtent = HX;

    const Material FLOOR = bo::mat({ 0.86f, 0.80f, 0.70f }, TEX_TILE, 4.0f, 0.3f, 32.0f);
    const Material WALL = bo::mat({ 0.93f, 0.88f, 0.78f }, TEX_PANEL, 8.0f);
    const Material SLAB = bo::mat({ 0.90f, 0.86f, 0.80f }, TEX_CONCRETE, 6.0f);
    const Material CEIL = bo::mat({ 0.30f, 0.32f, 0.40f }, TEX_PANEL, 6.0f);
    const Material GLASS = bo::mat({ 0.70f, 0.86f, 0.98f }, TEX_GLASS, 6.0f, 0.8f, 96.0f);
    const Material RIB = bo::metal({ 0.92f, 0.93f, 0.95f });
    const Material RAIL = bo::metal({ 0.80f, 0.68f, 0.40f });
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
    const Material BALLOON[4] = { bo::mat({ 0.95f, 0.30f, 0.30f }, -1), bo::mat({ 0.98f, 0.80f, 0.25f }, -1),
                                  bo::mat({ 0.35f, 0.65f, 0.95f }, -1), bo::mat({ 0.55f, 0.85f, 0.45f }, -1) };

    // ===== 바닥·벽·지붕 =====
    Box fl{ glm::vec3(0.0f, -0.5f, 0.0f), glm::vec3(HX * 2.0f, 1.0f, HZ * 2.0f), FLOOR, true };
    fl.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(fl);
    bo::span({ -HX, 0, -HZ }, { HX, ROOF + 1.0f, -WZ }, WALL);
    bo::span({ -HX, 0, WZ }, { HX, ROOF + 1.0f, HZ }, WALL);
    bo::span({ -HX, 0, -WZ }, { -WX, ROOF + 1.0f, WZ }, WALL);
    bo::span({ WX, 0, -WZ }, { HX, ROOF + 1.0f, WZ }, WALL);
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
            bo::span({ -GX, LV[l], s * GZ - 0.15f }, { GX, LV[l] + 1.1f, s * GZ + 0.15f }, RAIL);   // 난간
            bo::span({ s * GX - 0.15f, LV[l], -GZ }, { s * GX + 0.15f, LV[l] + 1.1f, GZ }, RAIL);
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
    const float BR_Y = 44.0f;
    for (int i = 0; i < 96; ++i) {
        float a0 = 2.0f * PI * i / 96, a1 = 2.0f * PI * (i + 1) / 96;
        beam({ 62.0f * cosf(a0), BR_Y, 18.0f * sinf(a0) }, { 62.0f * cosf(a1), BR_Y, 18.0f * sinf(a1) }, 0.8f, RIB, false);
    }
    for (int i = 0; i < 8; ++i) {
        float a = 2.0f * PI * i / 8 + 0.2f;
        glm::vec3 p(62.0f * cosf(a), 0.0f, 18.0f * sinf(a));
        const Material& m = BALLOON[i % 4];
        bo::box({ p.x, BR_Y - 2.0f, p.z }, { 0.3f, 4.0f, 0.3f }, RIB, false);
        bo::box({ p.x, BR_Y - 7.0f, p.z }, { 6.0f, 4.0f, 6.0f }, m);           // 풍선 몸통 (가운데 굵게)
        bo::box({ p.x, BR_Y - 7.0f, p.z }, { 4.6f, 6.0f, 4.6f }, m);
        bo::box({ p.x, BR_Y - 11.5f, p.z }, { 2.2f, 1.6f, 2.2f }, GOLD);       // 바구니
    }

    // ===== 회전목마 (아트리움 서쪽 1층, 지름 20m) =====
    {
        const float cx = -45.0f, cz = 0.0f;
        bo::box({ cx, 0.4f, cz }, { 20.0f, 0.8f, 14.0f }, GOLD);
        bo::box({ cx, 0.4f, cz }, { 14.0f, 0.8f, 20.0f }, GOLD);
        bo::column(cx, cz, 0.8f, 9.0f, 2.0f, GOLD);
        bo::box({ cx, 9.4f, cz }, { 21.0f, 0.8f, 15.0f }, ROOFBLUE);
        bo::box({ cx, 9.4f, cz }, { 15.0f, 0.8f, 21.0f }, ROOFBLUE);
        bo::box({ cx, 10.8f, cz }, { 8.0f, 2.0f, 8.0f }, ROOFBLUE);
        for (int k = 0; k < 12; ++k) {
            float a = 2.0f * PI * k / 12;
            glm::vec3 p(cx + cosf(a) * 7.0f, 0.0f, cz + sinf(a) * 7.0f);
            bo::column(p.x, p.z, 0.8f, 9.0f, 0.2f, GOLD);
            bo::box({ p.x, 2.4f, p.z }, { 1.0f, 1.2f, 1.0f }, CASTLE);          // 말 (나중에 모델)
        }
        bo::light({ cx, 8.0f, cz }, { 1.0f, 0.8f, 0.5f }, 30.0f);
    }

    // ===== 가든 스테이지 (서쪽 반돔 아래) + 성 모양 배경 =====
    bo::span({ -106.0f, 0.0f, -16.0f }, { -94.0f, 1.5f, 16.0f }, STAGE);
    bo::span({ -114.0f, 0.0f, -18.0f }, { -110.0f, 22.0f, 18.0f }, CASTLE);
    for (float z : { -16.0f, -6.0f, 6.0f, 16.0f }) {
        bo::column(-111.5f, z, 0.0f, 28.0f, 4.0f, CASTLE);
        bo::box({ -111.5f, 30.0f, z }, { 3.0f, 4.0f, 3.0f }, ROOFBLUE);
    }
    bo::light({ -100.0f, 12.0f, 0.0f }, { 1.0f, 0.6f, 0.8f }, 35.0f);

    // ===== 아트리움 바닥 엄폐 (화단·매점, |x|,|z| < 27 에 듬성듬성) =====
    for (glm::vec2 p : { glm::vec2(-18, -14), glm::vec2(18, 14), glm::vec2(-16, 16), glm::vec2(16, -16), glm::vec2(0, 22), glm::vec2(24, 0) })
        bo::box({ p.x, 0.6f, p.y }, { 5.0f, 1.2f, 5.0f }, SHOPS[(int)(p.x + p.y) & 3]);

    // ===== 조명: 천창 낮빛 + 회랑 따뜻한 빛 =====
    for (float x = -90.0f; x <= 90.0f; x += 45.0f) bo::light({ x, 40.0f, 0.0f }, { 1.0f, 0.97f, 0.9f }, 80.0f);
    for (float s : { -1.0f, 1.0f })
        for (float x = -100.0f; x <= 100.0f; x += 50.0f)
            for (int l = 0; l < 4; l += 2) bo::light({ x, LV[l] + 6.0f, s * 64.0f }, { 1.0f, 0.82f, 0.6f }, 35.0f);
}

}  // namespace r23

REGISTER_ROOM(RoomDef{ 23, "LOTTE WORLD", nullptr, r23::build, nullptr, nullptr, STYLE_REAL, r23::PORTALS });
