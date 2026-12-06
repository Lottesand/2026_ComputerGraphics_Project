// 14번 칸: 오징어 게임 계단 미로 (원작: 에셔 "상대성" 을 닮았지만 중력은 보통. 칠한 석고 벽, 한 계단 한 색, 무릎 높이 칠한 난간벽,
// 분홍 옷 진행요원이 줄 세워 걷는 통로). 우리 방에 맞게 짠 길:
// - 가운데 72m 홀을 진분홍·노랑·하늘색 덩어리가 둘러싼다. 홀 벽면마다 층 1~6 (10/22/34/46/58/70m) 회랑. 회랑은 네 벽을 한 바퀴 돌아 층마다 고리
// - 벽마다 ㄹ자 계단 하나 (바닥 → 6층, 두 줄, 꺾이는 끝마다 층계참이 회랑에 붙는다). 네 벽이 바람개비로 돌려 놓여 있다
// - 허공 다리 계단 넷: 한 벽의 회랑(u = +10.7) → 맞은편 벽 ㄹ자 계단의 층계참(u = -10.7). 높이가 엇갈려 옆·천장에서 보면 에셔 그림
//     A 서1→동3, B 남2→북3, C 동4→서5, D 북6→남5. 다리끼리 10m 이상 떨어져 엇갈린다
// - 가운데 21m 는 바닥부터 천장까지 비움 (바닥·천장 포털, 웹스윙), 70m 위도 비움. 벽 가운데 토막은 76m 까지 (그 위 가벽 포털)
// - 모든 계단 한 칸 0.5m 이하, 끝은 회랑이나 층계참. 회랑 난간은 계단·다리가 닿는 자리만 튼다. 문마다 번호판 (room_14.frag 가 숫자를 그림)
#include "blockout.h"

namespace r14 {

const float H = bo::H, D = 36.0f;            // 홀 반 폭 (벽면까지)
const float SEG = 2.0f * D / 3.0f;           // 벽면 한 토막 폭
const float LV[7] = { 0, 10, 22, 34, 46, 58, 70 };   // 층 바닥 높이 (0 = 홀 바닥)
const float WALK = 4.0f;                     // 회랑 폭
const float LANE = 3.0f;                     // 계단 한 줄 폭 (ㄹ자 계단은 벽에서 4~7m, 7~10m 두 줄)
const float SB0 = -29.0f, SB1 = -12.2f;      // ㄹ자 계단이 오르는 u 구간. 층계참: 짝수 층 [-32,-29], 홀수 층 [-12.2,-9.2]
const float BU = 10.7f;                      // 다리 줄 (회랑 쪽 u = +BU, 층계참 쪽 u = -BU)
static Material PINK, PINK2, YEL, CYAN, MINT, DARK, LAMP, PLATE;
static std::mt19937 rng;
static float U(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 벽면 s (0 서, 1 동, 2 남, 3 북): 안쪽 방향 n, 벽을 따라 a. 점 = 벽면 + a*u + n*v + y
struct Side { glm::vec3 n, a; };
static const Side SIDES[4] = { { { 1, 0, 0 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 0, 0, -1 } }, { { 0, 0, 1 }, { -1, 0, 0 } }, { { 0, 0, -1 }, { 1, 0, 0 } } };
static glm::vec3 P(int s, float u, float v, float y) { return -SIDES[s].n * D + SIDES[s].a * u + SIDES[s].n * v + glm::vec3(0, y, 0); }
static void fbox(int s, float u0, float u1, float v0, float v1, float y0, float y1, const Material& m, bool solid = true) {
    bo::span(P(s, u0, v0, y0), P(s, u1, v1, y1), m, solid);
}

// 계단 한 줄: from 에서 dir 로 n 칸. 디딤판(무늬 9, 계단 색) + 양옆 무릎 높이 칠한 난간벽 (디딤판 아래까지 내려와 옆에서 보면 통짜 벽)
static void flight(glm::vec3 from, glm::vec3 dir, int n, float run, float rise, const Material& col) {
    glm::vec3 left(-dir.z, 0, dir.x);
    glm::vec3 ad = glm::abs(dir), al = glm::abs(left);
    Material tread = col;
    tread.pattern = 9;
    for (int t = 0; t < n; ++t) {
        float top = from.y + rise * (t + 1);
        glm::vec3 c = from + dir * (run * (t + 0.5f));
        bo::box({ c.x, top - 0.4f, c.z }, ad * run + al * LANE + glm::vec3(0, 0.8f, 0), tread);
        for (float sg : { -1.0f, 1.0f }) {
            glm::vec3 w = c + left * (sg * (LANE * 0.5f + 0.18f));
            bo::box({ w.x, top - 0.35f, w.z }, ad * run + al * 0.36f + glm::vec3(0, 2.8f, 0), col);
        }
    }
}
// 낮은 점 a 에서 높은 점 b 로 (같은 축 위) 계단. 한 칸 0.5m 이하, 디딤 폭 1.2m 안팎
static void flightAB(glm::vec3 a, glm::vec3 b, const Material& col) {
    if (a.y > b.y) std::swap(a, b);
    glm::vec3 d = b - a;
    glm::vec3 dir = fabsf(d.x) > fabsf(d.z) ? glm::vec3(d.x > 0 ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, d.z > 0 ? 1.0f : -1.0f);
    float len = fabsf(d.x) + fabsf(d.z);
    int n = std::max((int)ceilf(d.y / 0.5f - 0.001f), (int)roundf(len / 1.2f));
    flight(a, dir, n, len / n, d.y / n, col);
}
// 네모 문 (벽면 위 p, 바깥 방향 n, 바닥 높이 = p.y): 칠한 문틀 + 어두운 문 + 위에 번호판 (무늬 10, 숫자는 room_14.frag)
static void door(glm::vec3 p, glm::vec3 n, const Material& frame) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    auto part = [&](float w, float y0, float y1, float out, const Material& m) {
        glm::vec3 c = p + n * (out * 0.5f);
        bo::box({ c.x, p.y + (y0 + y1) * 0.5f, c.z }, a * w + an * out + glm::vec3(0, y1 - y0, 0), m, false);
    };
    part(3.0f, 0.0f, 3.9f, 0.3f, frame);
    part(2.2f, 0.0f, 3.5f, 0.4f, DARK);
    part(1.5f, 4.2f, 4.9f, 0.35f, PLATE);
}
static void window(glm::vec3 p, glm::vec3 n, float s, const Material& frame, const Material& inner) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    bo::box(p + n * 0.25f, a * (s + 0.9f) + an * 0.5f + glm::vec3(0, s * 1.4f + 0.9f, 0), frame, false);
    bo::box(p + n * 0.3f, a * s + an * 0.52f + glm::vec3(0, s * 1.4f, 0), inner, false);
}

static void build() {
    addRoomShell({ 0.92f, 0.50f, 0.56f }, { 0.26f, 0.26f, 0.29f });   // 닫힌 방: 가벽 다섯 면 + 바닥 (room_14.frag 가 다시 칠함)
    rng.seed(1414u);
    // 세트장 색: 연어빛 분홍·겨자빛 노랑·회청색·민트. 무늬 8 = 무광 석고, 9 = 디딤판, 10 = 문 번호판 (room_14.frag)
    PINK = Material{ { 0.92f, 0.50f, 0.56f }, 0.05f, 8.0f, 0.0f, 8 };
    PINK2 = Material{ { 0.82f, 0.33f, 0.42f }, 0.05f, 8.0f, 0.0f, 8 };
    YEL = Material{ { 0.92f, 0.78f, 0.42f }, 0.05f, 8.0f, 0.0f, 8 };
    CYAN = Material{ { 0.42f, 0.62f, 0.78f }, 0.05f, 8.0f, 0.0f, 8 };
    MINT = Material{ { 0.52f, 0.80f, 0.68f }, 0.05f, 8.0f, 0.0f, 8 };
    DARK = bo::mat({ 0.08f, 0.06f, 0.10f }, -1);
    PLATE = Material{ { 0.96f, 0.94f, 0.90f }, 0.05f, 8.0f, 0.0f, 10 };
    LAMP = bo::glow({ 1.0f, 0.86f, 0.66f }, 3.0f);
    const Material* walls[3] = { &PINK, &YEL, &CYAN };
    const Material* walkCol[7] = { nullptr, &PINK2, &YEL, &CYAN, &PINK2, &YEL, &CYAN };   // 층마다 회랑 색
    const Material* stairCol[4] = { &YEL, &MINT, &PINK2, &CYAN };                           // 벽마다 ㄹ자 계단 색
    const Material* doorCol[4] = { &CYAN, &YEL, &PINK2, &MINT };

    // ---- 바깥 모서리 덩어리 ----
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) bo::span({ sx * D, 0, sz * D }, { sx * H, bo::TOP - 1.5f, sz * H }, U(0, 1) < 0.65f ? PINK : YEL);

    for (int s = 0; s < 4; ++s) {
        // ---- 벽면 세 토막: 양옆은 천장까지, 가운데는 76m (그 위로 가벽 포털이 보인다). 가운데 토막 바닥에 대문 (회랑 1층 아래) ----
        for (int g = 0; g < 3; ++g) {
            float u0 = -D + SEG * g, u1 = u0 + SEG;
            const Material& wall = *walls[(s + g) % 3];
            if (g == 1) {
                fbox(s, u0, -10.0f, -(H - D), 0.0f, 0.0f, 76.0f, wall);
                fbox(s, 10.0f, u1, -(H - D), 0.0f, 0.0f, 76.0f, wall);
                fbox(s, -10.0f, 10.0f, -(H - D), 0.0f, 9.2f, 76.0f, wall);
            } else {
                fbox(s, u0, u1, -(H - D), 0.0f, 0.0f, bo::TOP - 1.5f, wall);
                for (float y = 84.0f; y < bo::TOP - 8.0f; y += 12.0f)
                    for (float u = u0 + 5.0f; u < u1 - 3.0f; u += 9.0f) window(P(s, u, 0.0f, y), SIDES[s].n, 2.0f, *walls[(s + g + 1 + (int)(y / 12.0f)) % 3], PINK2);
            }
        }

        // ---- 층마다 회랑 + 난간벽 (계단·다리가 닿는 자리만 튼다) + 문 ----
        for (int k = 0; k <= 6; ++k) {
            float y = LV[k];
            if (k > 0) {
                fbox(s, -D, D, 0.0f, WALK, y - 0.8f, y, *walkCol[k]);
                std::vector<std::pair<float, float>> gaps;
                gaps.push_back(k % 2 ? std::make_pair(SB1, SB1 + 3.0f) : std::make_pair(SB0 - 3.0f, SB0));   // ㄹ자 계단 층계참
                int bridgeFrom[4] = { 1, 4, 2, 6 };   // 벽 s 회랑에서 다리가 떠나는 층 (A 서1, C 동4, B 남2, D 북6)
                if (bridgeFrom[s] == k) gaps.push_back({ BU - 1.5f, BU + 1.5f });
                float u = -D + WALK - 0.4f;
                for (auto& gp : gaps) {
                    if (gp.first > u) fbox(s, u, gp.first, WALK - 0.4f, WALK, y, y + 1.1f, *walkCol[k]);
                    u = std::max(u, gp.second);
                }
                fbox(s, u, D - WALK + 0.4f, WALK - 0.4f, WALK, y, y + 1.1f, *walkCol[k]);
            }
            for (float u = -D + 7.0f; u < D - 5.0f; u += 8.0f) {
                if (k == 0 && fabsf(u) < 12.0f) continue;   // 바닥 대문 자리
                door(P(s, u, 0.0f, y), SIDES[s].n, *doorCol[(s + k + (int)(u + 40) / 8) % 4]);
            }
            if (k % 2 == 1) bo::light(P(s, -10.7f, 7.0f, y + 4.0f), glm::vec3(1.0f, 0.84f, 0.70f) * 1.1f, 24.0f);
        }

        // ---- ㄹ자 계단: 짝수 줄(벽에서 4~7m)은 +u 로, 홀수 줄(7~10m)은 -u 로. 꺾이는 끝마다 층계참 ----
        const Material& sc = *stairCol[s];
        int bridgeTo[4] = { 5, 3, 5, 3 };   // 이 벽 층계참에 다리가 닿는 층 (C→서5, A→동3, D→남5, B→북3)
        for (int k = 0; k < 6; ++k) {
            bool even = k % 2 == 0;
            float v = even ? WALK + LANE * 0.5f : WALK + LANE * 1.5f;
            glm::vec3 a = P(s, even ? SB0 : SB1, v, LV[k]), b = P(s, even ? SB1 : SB0, v, LV[k + 1]);
            flightAB(a, b, sc);
            // 위 끝 층계참 (회랑에 붙음) + 홀 쪽·끝 난간벽. 다리가 닿는 층계참은 홀 쪽을 튼다
            float l0 = even ? SB1 : SB0 - 3.0f, l1 = l0 + 3.0f, y = LV[k + 1];
            fbox(s, l0, l1, WALK, WALK + 2 * LANE, y - 0.8f, y, sc);
            if (bridgeTo[s] != k + 1) fbox(s, l0, l1, WALK + 2 * LANE - 0.4f, WALK + 2 * LANE, y, y + 1.1f, sc);
            float ue = even ? l1 - 0.4f : l0;
            fbox(s, ue, ue + 0.4f, WALK, WALK + 2 * LANE, y, y + 1.1f, sc);
        }
    }

    // ---- 허공 다리 계단: 회랑(u = +BU) → 맞은편 벽 층계참(u = -BU) ----
    struct Bridge { int s, ks, t, kt; const Material* m; };
    const Bridge BR[4] = { { 0, 1, 1, 3, &PINK }, { 2, 2, 3, 3, &YEL }, { 1, 4, 0, 5, &MINT }, { 3, 6, 2, 5, &CYAN } };
    for (const auto& br : BR) {
        glm::vec3 a = P(br.s, BU, WALK, LV[br.ks]), b = P(br.t, -BU, WALK + 2 * LANE, LV[br.kt]);
        flightAB(a, b, *br.m);
        bo::light((a + b) * 0.5f + glm::vec3(0, 5.0f, 0), glm::vec3(1.0f, 0.88f, 0.80f) * 1.2f, 30.0f);
    }

    // ---- 지붕: 천장 바로 아래 판 (가운데 16m 는 천장 포털 자리로 비움) + 천장등 ----
    {
        const float y0 = bo::TOP - 1.5f, y1 = bo::TOP;
        const Material ceil{ { 0.92f, 0.62f, 0.66f }, 0.03f, 8.0f, 0.0f, 8 };
        bo::span({ -H, y0, -H }, { -8, y1, H }, ceil);
        bo::span({ 8, y0, -H }, { H, y1, H }, ceil);
        bo::span({ -8, y0, -H }, { 8, y1, -8 }, ceil);
        bo::span({ -8, y0, 8 }, { 8, y1, H }, ceil);
        for (float x : { -24.0f, 24.0f })
            for (float z : { -24.0f, 24.0f }) {
                bo::box({ x, y0 - 0.2f, z }, { 6, 0.4f, 6 }, bo::glow({ 1.0f, 0.95f, 0.92f }, 2.0f), false);
                bo::light({ x, y0 - 6.0f, z }, glm::vec3(1.0f, 0.93f, 0.95f) * 1.0f, 90.0f);
            }
    }

    // ---- 홀 바닥: 분홍 줄 + 신원 확인 키오스크 줄 ----
    bo::box({ 0.0f, 0.02f, -D + 13.4f }, { 40.0f, 0.04f, 0.4f }, bo::glow({ 0.95f, 0.35f, 0.6f }, 1.2f), false);
    for (float x = -16.0f; x <= 16.1f; x += 8.0f) {
        bo::box({ x, 1.6f, -D + 11.0f }, { 1.3f, 3.2f, 0.7f }, PINK);
        bo::box({ x, 2.2f, -D + 11.4f }, { 0.9f, 0.7f, 0.1f }, bo::glow({ 0.55f, 0.75f, 0.70f }, 0.8f), false);
        bo::box({ x, 3.0f, -D + 11.4f }, { 0.4f, 0.15f, 0.1f }, LAMP, false);
    }
    for (float x : { -20.0f, 20.0f })
        for (float z : { -20.0f, 20.0f }) bo::light({ x, 14.0f, z }, glm::vec3(0.95f, 0.85f, 0.95f) * 1.3f, 40.0f);
    bo::light({ 0, 70.0f, 0 }, glm::vec3(1.0f, 0.92f, 0.95f) * 1.0f, 80.0f);
}

}  // namespace r14

REGISTER_ROOM(RoomDef{ 14, "SQUID", "rooms/room_14.frag", r14::build, nullptr, nullptr, STYLE_REAL });   // 툰 외곽선 없이, 석고 질감·문 번호는 room_14.frag
