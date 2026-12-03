// 14번 칸: 오징어 게임 계단 미로 (참고: 3dmodels.org "Squid Game Stairs" 렌더 사진들). 사방이 막힌 높은 아트리움.
// - 가운데 홀(72m 네모, 남색 바닥, 분홍 줄 + 분홍 신원 확인 키오스크 줄)을 진분홍·연노랑·하늘색 건물 덩어리가 둘러싼다 (66~135m).
// - 홀을 보는 네 벽면은 각각 세 토막. 토막마다 층(10m, 그 위 12m 간격)마다 회랑, 회랑 앞으로 두 줄 지그재그 계단
//   (남색 디딤판, 바깥쪽 톱니 난간). 남·북 가운데 토막은 분홍 기둥 + 하늘색 벽 + 노랑 발코니 (사진 안쪽 벽).
// - 홀 안 분홍 기둥 넷(바람개비): 자기 벽 회랑 → 기둥 꼭대기 → 다음 벽 회랑으로 허공을 가로지르는 계단 (양쪽 톱니 난간, 끝에 둥근 링).
// - 홀 네 구석 계단탑: 꺾인 계단 두 줄이 층마다 엇갈려 쌓이고, 층계참에서 벽 회랑으로 다리.
// - 집 모양 문, 네모 창틀, 벽등. 계단 한 칸 0.5m 이하. 바닥 가운데 16m 비움, 벽면 가운데 토막은 포털 높이(83m) 아래.
#include "blockout.h"

namespace r14 {

const float H = bo::H, D = 36.0f;            // 홀 반 폭 (벽면까지). 72m 홀: 계단이 서로 가깝게 엇갈리도록 작게
const float SEG = 2.0f * D / 3.0f;           // 벽면 한 토막 폭
static Material PINK, PINK2, YEL, CYAN, NAVY, DARK, LAMP, RED;
static std::mt19937 rng;
static float U(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 벽면 s (0 서, 1 동, 2 남, 3 북): 안쪽 방향 n, 벽을 따라 a. 점 = 벽면 + a*u + n*v + y
struct Side { glm::vec3 n, a; };
static const Side SIDES[4] = { { { 1, 0, 0 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 0, 0, -1 } }, { { 0, 0, 1 }, { -1, 0, 0 } }, { { 0, 0, -1 }, { 1, 0, 0 } } };
static glm::vec3 P(int s, float u, float v, float y) { return -SIDES[s].n * D + SIDES[s].a * u + SIDES[s].n * v + glm::vec3(0, y, 0); }
static void fbox(int s, float u0, float u1, float v0, float v1, float y0, float y1, const Material& m, bool solid = true) {
    bo::span(P(s, u0, v0, y0), P(s, u1, v1, y1), m, solid);
}

// 계단: from 에서 dir 로 n 칸. 디딤판(남색, 두께 0.8) + 난간 (stringer: -1 오른쪽, +1 왼쪽, 2 양쪽, 0 없음), 두 칸마다 톱니
static void flight(glm::vec3 from, glm::vec3 dir, int n, float run, float rise, float width, const Material& side, int stringer) {
    glm::vec3 left(-dir.z, 0, dir.x);
    glm::vec3 ad = glm::abs(dir), al = glm::abs(left);
    for (int t = 0; t < n; ++t) {
        float top = from.y + rise * (t + 1);
        glm::vec3 c = from + dir * (run * (t + 0.5f));
        bo::box({ c.x, top - 0.4f, c.z }, ad * run + al * width + glm::vec3(0, 0.8f, 0), NAVY);
    }
    for (int sg : { -1, 1 }) {
        if (stringer == 0 || (stringer != 2 && stringer != sg)) continue;
        for (int t = 0; t < n; t += 2) {
            int k = std::min(2, n - t);
            float top = from.y + rise * (t + k);
            glm::vec3 c = from + dir * (run * (t + k * 0.5f)) + left * (sg * (width * 0.5f + 0.2f));
            bo::box({ c.x, top - 0.6f, c.z }, ad * (run * k) + al * 0.4f + glm::vec3(0, 3.2f, 0), side);
        }
    }
}
// 낮은 점 a 에서 높은 점 b 로 (같은 축 위) 계단. 한 칸 0.5m 이하
static void flightAB(glm::vec3 a, glm::vec3 b, float width, const Material& side, int stringer) {
    if (a.y > b.y) std::swap(a, b);
    glm::vec3 d = b - a;
    glm::vec3 dir = fabsf(d.x) > fabsf(d.z) ? glm::vec3(d.x > 0 ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, d.z > 0 ? 1.0f : -1.0f);
    float len = fabsf(d.x) + fabsf(d.z);
    int n = std::max(1, (int)ceilf(d.y / 0.5f - 0.001f));
    flight(a, dir, n, len / n, d.y / n, width, side, stringer);
}
// 둥근 링 (계단이 지나가는 고리): 가운데 c, 고리 면의 법선이 축 dir, 반지름 r. 디딤판 아래 조각은 뺀다
static void ring(glm::vec3 c, glm::vec3 dir, float r, const Material& m) {
    glm::vec3 lat = glm::abs(glm::vec3(dir.z, 0, dir.x));
    for (int k = 0; k < 20; ++k) {
        float t = k * 2.0f * PI / 20.0f;
        glm::vec3 p = c + lat * (cosf(t) * r) + glm::vec3(0, sinf(t) * r, 0);
        if (p.y < c.y - r * 0.55f) continue;
        bo::box(p, glm::abs(dir) * 0.8f + lat * 1.7f + glm::vec3(0, 1.7f, 0), m, false);
    }
}
// 집 모양 문 (벽면 위 p, 바깥 방향 n, 바닥 높이 = p.y)
static void door(glm::vec3 p, glm::vec3 n, const Material& frame) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    auto part = [&](float w, float y0, float y1, float out, const Material& m) {
        glm::vec3 c = p + n * (out * 0.5f);
        bo::box({ c.x, p.y + (y0 + y1) * 0.5f, c.z }, a * w + an * out + glm::vec3(0, y1 - y0, 0), m, false);
    };
    part(3.2f, 0.0f, 4.0f, 0.35f, frame); part(2.2f, 4.0f, 4.8f, 0.35f, frame); part(1.0f, 4.8f, 5.5f, 0.35f, frame);
    part(2.0f, 0.0f, 3.7f, 0.45f, DARK);  part(1.0f, 3.7f, 4.4f, 0.45f, DARK);
    glm::vec3 l = p + n * 0.3f + a * 2.5f;
    bo::box({ l.x, p.y + 4.4f, l.z }, glm::vec3(0.45f), LAMP, false);
}
static void window(glm::vec3 p, glm::vec3 n, float s, const Material& frame, const Material& inner) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    glm::vec3 c = p + n * 0.25f;
    bo::box(c, a * (s + 0.9f) + an * 0.5f + glm::vec3(0, s * 1.4f + 0.9f, 0), frame, false);
    c = p + n * 0.3f;
    bo::box(c, a * s + an * 0.52f + glm::vec3(0, s * 1.4f, 0), inner, false);
}

static float levelY(int j) { return j == 0 ? 0.0f : 10.0f + 12.0f * (j - 1); }   // 층 바닥 (0 = 홀 바닥)

static void build() {
    addRoomShell({ 0.92f, 0.50f, 0.56f }, { 0.26f, 0.26f, 0.29f });   // 닫힌 방: 가벽 다섯 면 + 바닥 (room_14.frag 가 다시 칠함)
    rng.seed(1414u);
    // 세트장 사진 색: 연어빛 분홍·겨자빛 노랑·회청색, 회색 고무 디딤판. 무늬 8 = 무광 석고, 9 = 남색 고무 디딤판 (room_14.frag)
    PINK = Material{ { 0.92f, 0.50f, 0.56f }, 0.05f, 8.0f, 0.0f, 8 };
    PINK2 = Material{ { 0.82f, 0.33f, 0.42f }, 0.05f, 8.0f, 0.0f, 8 };
    YEL = Material{ { 0.90f, 0.76f, 0.42f }, 0.05f, 8.0f, 0.0f, 8 };
    CYAN = Material{ { 0.38f, 0.55f, 0.68f }, 0.05f, 8.0f, 0.0f, 8 };
    NAVY = Material{ { 0.20f, 0.20f, 0.23f }, 0.10f, 12.0f, 0.0f, 9 };
    DARK = bo::mat({ 0.08f, 0.06f, 0.10f }, -1);
    RED = Material{ { 0.75f, 0.10f, 0.25f }, 0.05f, 8.0f, 0.0f, 8 };
    LAMP = bo::glow({ 1.0f, 0.86f, 0.66f }, 3.0f);
    const Material* trims[3] = { &YEL, &CYAN, &PINK };

    // ---- 바깥 모서리 덩어리 ----
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) {
            // 양옆 토막 사이에 묻히는 덩어리: 천장까지 꽉 채워 틈이 보이지 않게
            bo::span({ sx * D, 0, sz * D }, { sx * H, bo::TOP - 1.5f, sz * H }, U(0, 1) < 0.65f ? PINK : YEL);
        }

    // ---- 네 벽면 × 세 토막: 덩어리 + 회랑 + 지그재그 계단 ----
    float segTop[4][3];
    int nLights = 0;
    for (int s = 0; s < 4; ++s)
        for (int g = 0; g < 3; ++g) {
            float u0 = -D + SEG * g, u1 = u0 + SEG;
            bool mid = g == 1;
            float h = mid ? U(66, 78) : U(84, 135);
            segTop[s][g] = h;
            bool apt = mid && s >= 2;   // 남·북 가운데: 기둥 + 발코니 벽
            const Material& wall = apt ? CYAN : (U(0, 1) < 0.62f ? PINK : (U(0, 1) < 0.6f ? YEL : CYAN));
            if (mid) {
                // 가운데 토막 바닥: 기차가 내려 주는 벽 가운데에서 홀로 나가는 대문 (폭 20m, 높이 14m)
                fbox(s, u0, -10.0f, -(H - D), 0.0f, 0.0f, h, wall);
                fbox(s, 10.0f, u1, -(H - D), 0.0f, 0.0f, h, wall);
                fbox(s, -10.0f, 10.0f, -(H - D), 0.0f, 14.0f, h, wall);
                fbox(s, -11.0f, 11.0f, -0.6f, 0.6f, 13.0f, 15.0f, PINK2);   // 문틀
            } else fbox(s, u0, u1, -(H - D), 0.0f, 0.0f, h, wall);
            // 계단 줄 자리: 가운데 토막은 가운데, 양옆 토막은 바깥쪽 (안쪽 끝 6m 는 공중 계단 자리)
            float uS = mid ? -9.6f : (g == 0 ? u0 + 1.0f : u1 - 20.2f);
            float uE = uS + 19.2f;
            int top = 0;
            while (levelY(top + 1) + 4.0f < h) ++top;
            const Material& trim = *trims[(s + g) % 3];
            const Material& lane = *trims[(s + g + 1) % 3];
            if (apt)
                for (float u = u0 + 2.0f; u < u1 - 1.0f; u += 5.0f) fbox(s, u - 0.8f, u + 0.8f, 0.0f, 1.2f, fabsf(u) < 11.0f ? 15.0f : 0.0f, h, PINK);
            for (int j = 0; j < top; ++j) {
                // 계단 j: 층 j → j+1, 짝수 줄은 벽에서 4~7m(+u), 홀수 줄은 7~10m(-u)
                bool even = j % 2 == 0;
                float v = even ? 5.5f : 8.5f;
                float y0 = levelY(j), y1 = levelY(j + 1);
                glm::vec3 from = even ? P(s, uS, v, y0) : P(s, uE, v, y0);
                glm::vec3 dir = SIDES[s].a * (even ? 1.0f : -1.0f);
                int n = (int)roundf((y1 - y0) / 0.5f);
                glm::vec3 left(-dir.z, 0, dir.x);
                flight(from, dir, n, 19.2f / n, (y1 - y0) / n, 3.0f, lane, even ? 0 : (glm::dot(left, SIDES[s].n) > 0 ? 1 : -1));
                // 회랑 (층 j+1): 벽에서 4m, 끝 1m 비움. 난간은 계단 양끝 3m 를 비운 가운데만
                float ly = y1;
                fbox(s, u0 + 1.0f, u1 - 1.0f, 0.0f, 4.0f, ly - 0.8f, ly, trim);
                if (g == 0) {   // 계단탑 다리(u -26~-23) 자리만 난간을 비운다
                    fbox(s, uS + 3.0f, -26.0f, 3.6f, 4.0f, ly, ly + 1.1f, trim);
                    fbox(s, -23.0f, uE - 3.0f, 3.6f, 4.0f, ly, ly + 1.1f, trim);
                } else fbox(s, uS + 3.0f, uE - 3.0f, 3.6f, 4.0f, ly, ly + 1.1f, trim);
                if (apt)   // 기둥 사이 노랑 발코니
                    for (float u = u0 + 4.5f; u < u1 - 2.0f; u += 5.0f) fbox(s, u - 1.4f, u + 1.4f, 1.2f, 2.6f, ly, ly + 1.6f, YEL, false);
                // 문·창 (세트장 사진처럼 회랑을 따라 촘촘히): 6m 칸마다 집 모양 문 또는 낮은 창, 그 위로 작은 창 한 줄
                if (!apt && !(mid && ly < 15.0f)) {
                    const Material* frames[4] = { &CYAN, &YEL, &PINK2, &RED };
                    for (float u = u0 + 3.0f; u < u1 - 2.0f; u += 6.0f) {
                        glm::vec3 w = P(s, u, 0.0f, ly);
                        if (U(0, 1) < 0.6f) door(w, SIDES[s].n, *frames[(int)U(0, 3.99f)]);
                        else window(w + glm::vec3(0, 2.6f, 0), SIDES[s].n, U(1.4f, 2.0f), *frames[(int)U(0, 3.99f)], DARK);
                        if (U(0, 1) < 0.65f) window(P(s, u + 3.0f, 0.0f, ly + 8.0f), SIDES[s].n, U(1.2f, 1.8f), *trims[(int)U(0, 2.99f)], U(0, 1) < 0.5f ? PINK2 : DARK);
                    }
                }
                if (nLights < 26 && (j % 2 == 1) && g != 1) {
                    bo::light(P(s, (uS + uE) * 0.5f, 6.0f, ly + 3.0f), glm::vec3(1.0f, 0.82f, 0.66f) * 1.2f, 22.0f);
                    ++nLights;
                }
            }
            // 위: 양옆 토막은 벽면이 천장까지 이어진다 (아트리움 우물). 가운데 토막은 위가 트여 가벽의 포털이 보인다
            if (mid) fbox(s, u0, u1, -1.0f, 0.0f, h, h + 1.2f, wall);
            else {
                fbox(s, u0, u1, -(H - D), 0.0f, h, bo::TOP - 1.5f, wall);   // 속까지 채운 덩어리 (얇은 벽이면 가운데 토막 위에서 옆면이 뚫려 보인다)
                for (float y = h + 8.0f; y < bo::TOP - 8.0f; y += 12.0f)
                    for (float u = u0 + 5.0f; u < u1 - 3.0f; u += 9.0f) window(P(s, u, 0.0f, y), SIDES[s].n, 2.0f, *trims[(s + g + (int)(y / 12.0f)) % 3], PINK2);
            }
        }

    // ---- 홀 안 바람개비 기둥 넷 + 허공을 가로지르는 계단 ----
    for (int s = 0; s < 4; ++s) {
        // 기둥: 벽 s 에서 24m (홀 가운데에서 18m), 옆으로 u = 11.8
        int j = 2 + (int)U(0, 2.99f);
        float py = levelY(j) + 8.0f;
        glm::vec3 pc = P(s, 11.8f, D - 18.0f, 0.0f);
        bo::span(pc - glm::vec3(4, 0, 4), pc + glm::vec3(4, py, 4), s % 2 ? PINK2 : PINK);
        door(pc - SIDES[s].n * 4.0f, -SIDES[s].n, YEL);
        // 벽 s 의 가운데 토막 회랑(층 j) 끝 → 기둥 (10m, 8m 오름)
        glm::vec3 a = P(s, 11.8f, 4.0f, levelY(j));
        glm::vec3 b = P(s, 11.8f, D - 22.0f, py);
        flightAB(a, b, 3.0f, *trims[s % 3], 2);
        // 기둥 → 다음 벽 (바람개비): 기둥에서 -a 쪽 벽 t 의 옆 토막 (u = 18, 기둥 줄과 같은 선) 회랑
        int t = s == 0 ? 2 : s == 2 ? 1 : s == 1 ? 3 : 0;
        glm::vec3 e = pc - SIDES[s].a * 4.0f + glm::vec3(0, py, 0);    // 기둥 면
        float span = glm::length(glm::vec2(e.x - P(t, 18.0f, 4.0f, 0).x, e.z - P(t, 18.0f, 4.0f, 0).z));
        int best = -1;
        for (int k = 1; levelY(k) + 4.0f < segTop[t][2]; ++k)
            if (fabsf(levelY(k) - py) <= span * 0.6f && (best < 0 || levelY(k) > levelY(best))) best = k;
        if (best < 0) continue;
        glm::vec3 f = P(t, 18.0f, 4.0f, levelY(best));
        flightAB(e, f, 3.0f, *trims[(s + 1) % 3], 2);
        ring(f + SIDES[t].n * 2.0f + glm::vec3(0, 2.2f, 0), SIDES[t].n, 4.0f, PINK2);
        ring(e - SIDES[s].a * 2.0f + glm::vec3(0, 2.2f, 0), SIDES[s].a, 4.0f, PINK2);
        bo::light(pc + glm::vec3(0, py + 4.0f, 0), glm::vec3(1.0f, 0.85f, 0.75f) * 1.4f, 30.0f);
    }

    // ---- 홀 네 구석 계단탑 (바람개비 방향): 두 줄 꺾인 계단이 층마다 엇갈려 쌓이고, 층계참마다 벽 회랑으로 다리 ----
    // 벽 s 의 왼쪽(g=0) 토막 앞, u -26~-8, 벽에서 10.5~16.5m (옆 벽 계단과 공중 계단 사이). 아래층 계단 위로 위층 계단이 겹쳐 보인다
    for (int s = 0; s < 4; ++s) {
        int top = 0;
        while (levelY(top + 1) + 4.0f < segTop[s][0]) ++top;
        top = std::min(top, 6);
        const Material& t1 = *trims[(s + 2) % 3];
        const Material& t2 = *trims[(s + 1) % 3];
        for (int k = 0; k < top; ++k) {
            float y0 = levelY(k), y1 = levelY(k + 1), ym = (y0 + y1) * 0.5f;
            flightAB(P(s, -23.0f, 12.0f, y0), P(s, -11.0f, 12.0f, ym), 3.0f, t2, 2);
            flightAB(P(s, -11.0f, 15.0f, ym), P(s, -23.0f, 15.0f, y1), 3.0f, t2, 2);
            // 가운데 층계참 (먼 쪽 끝) + 끝 난간
            fbox(s, -11.0f, -8.0f, 10.5f, 16.5f, ym - 0.8f, ym, t1);
            fbox(s, -8.4f, -8.0f, 10.5f, 16.5f, ym, ym + 1.1f, t2);
            // 층 층계참 (벽 쪽 끝) + 회랑으로 건너는 다리 + 바깥 난간
            fbox(s, -26.0f, -23.0f, 10.5f, 16.5f, y1 - 0.8f, y1, t1);
            fbox(s, -26.0f, -23.0f, 4.0f, 10.5f, y1 - 0.8f, y1, t1);
            fbox(s, -26.0f, -23.0f, 16.1f, 16.5f, y1, y1 + 1.1f, t2);
            for (float u : { -26.0f, -23.4f }) fbox(s, u, u + 0.4f, 5.0f, 10.0f, y1, y1 + 1.1f, t2);
            if (k % 2 == 1) door(P(s, -24.5f, 16.5f, y1), SIDES[s].n, k % 4 == 1 ? RED : CYAN);   // 바깥 벽 없이 허공에 선 문틀
        }
        float yt = levelY(top);
        for (float u : { -26.0f, -9.0f }) fbox(s, u, u + 1.0f, 15.5f, 16.5f, 0.0f, (u < -15.0f ? yt : yt - 6.0f) - 0.8f, PINK2);   // 가는 기둥
        bo::light(P(s, -17.0f, 13.5f, yt + 4.0f), glm::vec3(1.0f, 0.85f, 0.75f) * 1.2f, 26.0f);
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
    for (float x = -16.0f; x <= 16.1f; x += 8.0f) {   // 구석 계단탑을 피해 다섯 대
        bo::box({ x, 1.6f, -D + 11.0f }, { 1.3f, 3.2f, 0.7f }, PINK);
        bo::box({ x, 2.2f, -D + 11.4f }, { 0.9f, 0.7f, 0.1f }, bo::glow({ 0.55f, 0.75f, 0.70f }, 0.8f), false);
        bo::box({ x, 3.0f, -D + 11.4f }, { 0.4f, 0.15f, 0.1f }, LAMP, false);
    }
    for (float x : { -20.0f, 20.0f })
        for (float z : { -20.0f, 20.0f }) bo::light({ x, 14.0f, z }, glm::vec3(0.95f, 0.85f, 0.95f) * 1.3f, 40.0f);
    bo::light({ 0, 70.0f, 0 }, glm::vec3(1.0f, 0.92f, 0.95f) * 1.0f, 80.0f);
}

}  // namespace r14

REGISTER_ROOM(RoomDef{ 14, "SQUID", "rooms/room_14.frag", r14::build, nullptr, nullptr, STYLE_REAL });   // 툰 외곽선 없이, 석고·고무 질감은 room_14.frag
