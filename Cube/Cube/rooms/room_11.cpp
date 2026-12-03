// 11번 칸: 충칭 (블록아웃 4, "8D 도시"). 자료: assets/rooms/11/raw/refs/README.md
// 방을 한 변 300m (roomExtent 150) 로 넓혔다. 방 좌표 y 는 -60(진짜 땅·강) ~ 240.
// 전투 광장은 땅이 아니라 y 0 의 높은 광장(포디움 옥상, |x|,|z| < 32). 가장자리에서 내려다보면 60m 아래가 진짜 땅이다.
//   아래 (y -60 ~ 0): 광장 밑을 뚫고 지나가는 모노레일 A(y -20, x 방향, 리쯔바 동 관통), 강변 모노레일 C(y -36, 홍야동 앞),
//                     고가도로 H1(y -40, z 방향)·H2(y -10, x 방향)와 둘을 잇는 램프, 북쪽으로 홍야동 조각루가 광장 높이에서 강까지 8단 내려간다.
//   위 (y 0 ~ 240): 광장 위를 가로지르는 모노레일 B(y +30, z 방향, 남쪽 탑 관통), 고가도로 H3(y +55), 강 건너는 케이블카(y +50),
//                   광장에 붙은 탑들(광장 = 그 탑들의 중간 층), 강 건너 래플스 탑 넷 + 크리스털(y 200).
// 북(-z): 홍야동 → 강변길(y -60) → 자링강(z < -80) → 건너편 장베이 스카이라인. 서: 리쯔바 + 계단식 언덕 동네. 동·남: 초고층 숲.
#include "../cube.h"

namespace r11 {

const float E = 150.0f;             // 방 반경
const float GY = ROOM_HALF - E;     // 방 바닥 (진짜 땅) ≈ -60.3
const float P = 32.0f;              // 광장 반 폭
const float AY = -20.0f, AZ = 0.0f;     // 모노레일 A: 레일 윗면 y, 지나가는 z
const float BY = 30.0f, BX = -20.0f;    // 모노레일 B: 레일 윗면 y, 지나가는 x

// 포털 6개 (+x -x +y -y +z -z): 광장 둘레·위 빈 공중
const glm::vec3 PORTALS[6] = { { 76.0f, 8.0f, 0.0f }, { -28.0f, 8.0f, -60.0f }, { 0.0f, 90.0f, 0.0f },
                               { -60.0f, -50.0f, -100.0f }, { 0.0f, 8.0f, 48.0f }, { 0.0f, 8.0f, -110.0f } };

std::mt19937 rng;
float U(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 두 모서리로 상자 (bo::box 와 달리 옛 포털·바닥 가운데 자리를 건너뛰지 않는다: 이 방은 그 자리에 광장이 있다)
// 몸으로 부딪히는 것은 다 막는다. solid = false 는 "장식" 표시: 열차·케이블카·승강기 길에 걸리면 build 끝에서 통과로 되돌린다 (clearPaths)
std::vector<size_t> decoIdx;
void B(glm::vec3 a, glm::vec3 b, const Material& m, bool solid = true) {
    glm::vec3 lo = glm::min(a, b), hi = glm::max(a, b);
    if (!solid) decoIdx.push_back(localBoxes.size());
    addBox((lo + hi) * 0.5f, hi - lo, m, true);
}

// 굴: 탑을 가로지르는 사각 구멍 (alongX: x 방향으로 뚫림, c = 가운데 z(또는 x), 반폭 hw, 높이 y0..y1)
struct Hole { bool on = false, alongX = true; float c = 0, hw = 0, y0 = 0, y1 = 0; };
Hole holeX(float z, float y0, float y1, float hw = 4.0f) { return { true, true, z, hw, y0, y1 }; }
Hole holeZ(float x, float y0, float y1, float hw = 4.0f) { return { true, false, x, hw, y0, y1 }; }

Material glowM(Material m, float e) { m.emissive = e; return m; }
// 기운 막대 a → b (그림용 상자, 충돌 없음): 사장교 케이블처럼 축에 안 맞는 선
void rod(glm::vec3 a, glm::vec3 b, float th, const Material& m) {
    glm::vec3 d = b - a;
    float len = glm::length(d);
    glm::vec3 y(0, 1, 0), n = d / len, ax = glm::cross(y, n);
    glm::mat4 Rm = glm::length(ax) < 1e-4f ? glm::mat4(1.0f) : glm::rotate(glm::mat4(1.0f), acosf(glm::clamp(glm::dot(y, n), -1.0f, 1.0f)), glm::normalize(ax));
    localDecor.push_back({ glm::translate(glm::mat4(1.0f), (a + b) * 0.5f) * Rm * glm::scale(glm::mat4(1.0f), { th, len, th }), m });
}

// 탑 (충칭 마천루): 몸통(굴 하나까지) + 높으면 위를 한두 번 물린 단 + 왕관(첨탑·계단 왕관·열린 틀·기계실과 안테나 중 하나)
//   유리 탑: 발코니 띠 없이 커튼월, 모서리와 꼭대기 둘레에 LED 줄 (충칭 야경). 콘크리트 탑: 9~15m 마다 발코니 띠, 위쪽에 색 띠
//   모양은 탑 자리로 정한 난수라 다른 배치(차·간판 등)의 난수 순서를 바꾸지 않는다
const glm::vec3 LED[5] = { { 0.3f, 0.9f, 1.0f }, { 1.0f, 0.72f, 0.3f }, { 1.0f, 0.3f, 0.75f }, { 0.85f, 0.9f, 1.0f }, { 0.4f, 1.0f, 0.55f } };
void tower(float x0, float x1, float z0, float z1, float y0, float y1, const Material& bodyM, const Material& ledge, Hole h = {}, bool roof = true) {
    std::mt19937 tr((unsigned)(x0 * 73.0f + z0 * 131.0f + y1 * 7.0f + 99991.0f));
    auto T = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(tr); };
    Material body = bodyM;
    body.pattern = 20;      // room_11.frag: 밤 창불
    const bool glassy = bodyM.ks > 0.5f;
    const float TOP = ROOM_HALF + E - 5.0f, H = y1 - y0;
    Material led{ LED[(int)T(0, 4.99f)], 0.0f, 1.0f, 2.2f, PAT_PLAIN };
    // 물린 단: 높은 탑은 위 25~35% 를 한두 번 안으로
    int steps = (roof && H > 90.0f && T(0, 1) < 0.75f) ? (T(0, 1) < 0.5f ? 1 : 2) : 0;
    float yb = steps ? y1 - H * T(0.25f, 0.35f) : y1;
    if (h.on && h.y1 + 4.0f > yb) { steps = 0; yb = y1; }
    // 몸통 모양: 아래 받침(포디움)은 꽉 찬 상자, 그 위 줄기(ys..yb)는 0 상자 1 모서리 홈 2 쌍둥이 3 세로 리브 4 엇갈린 층
    //   광장 가까운 탑은 벽에 붙은 간판·실외기(y 76 까지)를 안 띄우려고 줄기를 y 80 위에서 시작
    float w0 = x1 - x0, d0 = z1 - z0;
    bool nearPlaza = std::max(fabsf(x0 + x1), fabsf(z0 + z1)) * 0.5f < 90.0f;
    float ys = std::max(y0 + H * T(0.18f, 0.32f), nearPlaza ? 80.0f : -1000.0f);
    if (h.on) ys = std::max(ys, h.y1 + 6.0f);
    int shape = (yb - ys > 30.0f && std::min(w0, d0) >= 12.0f) ? (int)T(0, 4.99f) : 0;
    if (shape == 2 && std::max(w0, d0) < 20.0f) shape = 1;
    const float yl = shape ? ys : yb;      // 아래 꽉 찬 몸통 끝
    float a0 = h.alongX ? z0 : x0, a1 = h.alongX ? z1 : x1;
    if (h.on && h.c - h.hw > a0 && h.c + h.hw < a1 && h.y0 > y0 && h.y1 < yl) {
        B({ x0, y0, z0 }, { x1, h.y0, z1 }, body);
        B({ x0, h.y1, z0 }, { x1, yl, z1 }, body);
        if (h.alongX) {
            B({ x0, h.y0, z0 }, { x1, h.y1, h.c - h.hw }, body);
            B({ x0, h.y0, h.c + h.hw }, { x1, h.y1, z1 }, body);
        } else {
            B({ x0, h.y0, z0 }, { h.c - h.hw, h.y1, z1 }, body);
            B({ h.c + h.hw, h.y0, z0 }, { x1, h.y1, z1 }, body);
        }
    } else B({ x0, y0, z0 }, { x1, yl, z1 }, body);
    if (shape) B({ x0 - 0.6f, ys - 1.5f, z0 - 0.6f }, { x1 + 0.6f, ys, z1 + 0.6f }, ledge);     // 받침 위 띠
    if (shape == 1) {           // 모서리 홈: 십자 평면 (네 귀를 깎아 팔각에 가깝게)
        float n = std::min(w0, d0) * T(0.14f, 0.22f);
        B({ x0, ys, z0 + n }, { x1, yb, z1 - n }, body);
        B({ x0 + n, ys, z0 }, { x1 - n, yb, z1 }, body);
        for (int c = 0; c < 4; ++c) {     // 홈 안 모서리에 세로 LED
            float cx = c & 1 ? x1 - n : x0 + n - 0.3f, cz = c & 2 ? z1 - n : z0 + n - 0.3f;
            B({ cx, ys, cz }, { cx + 0.3f, yb, cz + 0.3f }, led, false);
        }
    } else if (shape == 2) {    // 쌍둥이: 긴 축으로 둘로 갈라 가운데 4m 틈, 틈 안에 물린 코어와 12m 마다 다리
        bool alongX = w0 >= d0;
        float m = alongX ? (x0 + x1) * 0.5f : (z0 + z1) * 0.5f, g = 2.0f;
        if (alongX) {
            B({ x0, ys, z0 }, { m - g, yb, z1 }, body);
            B({ m + g, ys, z0 }, { x1, yb, z1 }, body);
            B({ m - g, ys, z0 + d0 * 0.3f }, { m + g, yb - 6.0f, z1 - d0 * 0.3f }, ledge);
            for (float y = ys + 12.0f; y < yb - 4.0f; y += 12.0f) B({ m - g, y - 0.8f, z0 + 1.0f }, { m + g, y, z1 - 1.0f }, ledge);
            B({ m - 0.2f, ys, z0 - 0.3f }, { m + 0.2f, yb - 6.0f, z0 }, led, false);
            B({ m - 0.2f, ys, z1 }, { m + 0.2f, yb - 6.0f, z1 + 0.3f }, led, false);
        } else {
            B({ x0, ys, z0 }, { x1, yb, m - g }, body);
            B({ x0, ys, m + g }, { x1, yb, z1 }, body);
            B({ x0 + w0 * 0.3f, ys, m - g }, { x1 - w0 * 0.3f, yb - 6.0f, m + g }, ledge);
            for (float y = ys + 12.0f; y < yb - 4.0f; y += 12.0f) B({ x0 + 1.0f, y - 0.8f, m - g }, { x1 - 1.0f, y, m + g }, ledge);
            B({ x0 - 0.3f, ys, m - 0.2f }, { x0, yb - 6.0f, m + 0.2f }, led, false);
            B({ x1, ys, m - 0.2f }, { x1 + 0.3f, yb - 6.0f, m + 0.2f }, led, false);
        }
    } else if (shape == 3) {    // 세로 리브: 몸통 + 4m 마다 0.7m 튀어나온 세로 지느러미 (그림자로 결이 생긴다)
        B({ x0, ys, z0 }, { x1, yb, z1 }, body);
        for (float x = x0 + 2.0f; x < x1 - 1.0f; x += 4.0f) {
            B({ x - 0.25f, ys, z0 - 0.7f }, { x + 0.25f, yb, z0 }, ledge, false);
            B({ x - 0.25f, ys, z1 }, { x + 0.25f, yb, z1 + 0.7f }, ledge, false);
        }
        for (float z = z0 + 2.0f; z < z1 - 1.0f; z += 4.0f) {
            B({ x0 - 0.7f, ys, z - 0.25f }, { x0, yb, z + 0.25f }, ledge, false);
            B({ x1, ys, z - 0.25f }, { x1 + 0.7f, yb, z + 0.25f }, ledge, false);
        }
    } else if (shape == 4) {    // 엇갈린 층: 15~20m 덩어리를 번갈아 앞뒤·좌우로 2m 밀어 쌓는다 (젠가)
        float seg = T(15.0f, 20.0f);
        int k = 0;
        for (float y = ys; y < yb - 0.1f; y += seg, ++k) {
            float top = std::min(y + seg, yb), ox = (k % 2 ? 1.0f : -1.0f) * 2.0f, oz = (k % 4 < 2 ? 1.0f : -1.0f) * 1.5f;
            float sx = w0 * 0.08f, sz = d0 * 0.08f;
            B({ x0 + sx + ox, y, z0 + sz + oz }, { x1 - sx + ox, top, z1 - sz + oz }, body);
            B({ x0 + sx + ox, top - 0.5f, z0 + sz + oz }, { x1 - sx + ox, top, z1 - sz + oz }, led, false);
        }
    }
    if (!glassy) {
        float step = T(9.0f, 15.0f);
        for (float y = y0 + step; y < yb - 6.0f; y += step) {
            if (h.on && y > h.y0 - 2.0f && y < h.y1 + 2.0f) continue;
            B({ x0 - 1.0f, y - 0.5f, z0 - 1.0f }, { x1 + 1.0f, y, z1 + 1.0f }, ledge);
        }
    } else {    // 유리 탑: 아래 2층은 어두운 로비 띠, 30m 마다 얇은 설비층 띠
        for (float y = y0 + 30.0f; y < yb - 10.0f; y += 30.0f) {
            if (h.on && y > h.y0 - 2.0f && y < h.y1 + 2.0f) continue;
            B({ x0 - 0.3f, y - 1.2f, z0 - 0.3f }, { x1 + 0.3f, y, z1 + 0.3f }, ledge);
        }
    }
    // 위로 물린 단
    float ix0 = x0, ix1 = x1, iz0 = z0, iz1 = z1, yy = yb;
    for (int k = 0; k < steps; ++k) {
        float iw = (ix1 - ix0) * T(0.1f, 0.2f), id = (iz1 - iz0) * T(0.1f, 0.2f);
        B({ ix0, yy, iz0 }, { ix1, yy + 1.2f, iz1 }, ledge);                // 단 옥상 난간 띠
        if (!glassy) B({ ix0, yy + 1.2f, iz0 }, { ix1, yy + 1.5f, iz1 }, led);   // 단 둘레 색 띠
        ix0 += iw; ix1 -= iw; iz0 += id; iz1 -= id;
        float top = k == steps - 1 ? y1 : yy + (y1 - yy) * T(0.45f, 0.6f);
        B({ ix0, yy, iz0 }, { ix1, top, iz1 }, body);
        yy = top;
    }
    // LED: 유리 탑은 네 모서리 세로 줄 (광장 높이 아래 땅부터 꼭대기까지), 모두 꼭대기 둘레
    auto ring = [&](float ax0, float ax1, float az0, float az1, float y, float t) {
        B({ ax0 - t, y - t, az0 - t }, { ax1 + t, y, az0 }, led, false);
        B({ ax0 - t, y - t, az1 }, { ax1 + t, y, az1 + t }, led, false);
        B({ ax0 - t, y - t, az0 }, { ax0, y, az1 }, led, false);
        B({ ax1, y - t, az0 }, { ax1 + t, y, az1 }, led, false);
    };
    if (glassy) {
        const float t = 0.35f;
        for (int c = 0; c < 4; ++c) {
            float cxp = c & 1 ? x1 : x0 - t, czp = c & 2 ? z1 : z0 - t;
            float ye = shape == 3 ? yb : yl;     // 리브 몸통은 모서리가 그대로라 위까지
            if (h.on) { B({ cxp, y0, czp }, { cxp + t, h.y0, czp + t }, led, false); B({ cxp, h.y1, czp }, { cxp + t, ye, czp + t }, led, false); }
            else B({ cxp, y0, czp }, { cxp + t, ye, czp + t }, led, false);
            if (steps) {
                float sx = c & 1 ? ix1 : ix0 - t, sz = c & 2 ? iz1 : iz0 - t;
                B({ sx, yb, sz }, { sx + t, y1, sz + t }, led, false);
            }
        }
    }
    if (!roof || y1 >= TOP - 4.0f) return;
    ring(ix0, ix1, iz0, iz1, y1 + 0.4f, 0.4f);
    // 왕관
    float cx = (ix0 + ix1) * 0.5f, cz = (iz0 + iz1) * 0.5f, w = ix1 - ix0, d = iz1 - iz0;
    int kind = (int)T(0, 3.99f);
    if (kind == 0) {            // 첨탑
        float bh = std::min(6.0f, TOP - y1), sh = std::min(T(12, 26), TOP - y1 - bh);
        B({ cx - w * 0.18f, y1, cz - d * 0.18f }, { cx + w * 0.18f, y1 + bh, cz + d * 0.18f }, ledge);
        if (sh > 2.0f) {
            B({ cx - 0.8f, y1 + bh, cz - 0.8f }, { cx + 0.8f, y1 + bh + sh * 0.6f, cz + 0.8f }, ledge);
            B({ cx - 0.25f, y1 + bh + sh * 0.6f, cz - 0.25f }, { cx + 0.25f, y1 + bh + sh, cz + 0.25f }, ledge, false);
            B({ cx - 0.5f, y1 + bh + sh - 0.8f, cz - 0.5f }, { cx + 0.5f, y1 + bh + sh, cz + 0.5f }, led, false);
        }
    } else if (kind == 1) {     // 계단 왕관 (세 단, 단마다 색 띠)
        float y = y1;
        for (int k = 1; k <= 3 && y + 4.0f < TOP; ++k) {
            float f = 0.5f - k * 0.12f;
            B({ cx - w * f, y, cz - d * f }, { cx + w * f, y + 4.0f, cz + d * f }, k == 2 ? body : ledge);
            ring(cx - w * f, cx + w * f, cz - d * f, cz + d * f, y + 4.0f, 0.3f);
            y += 4.0f;
        }
    } else if (kind == 2) {     // 열린 틀: 네 귀 기둥 + 위 테두리 (빛나는 왕관)
        float fh = std::min(10.0f, TOP - y1);
        for (int c = 0; c < 4; ++c) {
            float px = c & 1 ? ix1 - 1.0f : ix0, pz = c & 2 ? iz1 - 1.0f : iz0;
            B({ px, y1, pz }, { px + 1.0f, y1 + fh, pz + 1.0f }, ledge, false);
        }
        ring(ix0, ix1, iz0, iz1, y1 + fh, 0.8f);
    } else {                    // 기계실 + 안테나 둘
        B({ cx - w * 0.25f, y1, cz - d * 0.25f }, { cx + w * 0.15f, y1 + 4.0f, cz + d * 0.2f }, ledge);
        for (float o : { -0.3f, 0.3f }) {
            float ah = std::min(T(6, 14), TOP - y1);
            B({ cx + w * o - 0.15f, y1, cz - 0.15f }, { cx + w * o + 0.15f, y1 + ah, cz + 0.15f }, ledge, false);
            B({ cx + w * o - 0.3f, y1 + ah - 0.6f, cz - 0.3f }, { cx + w * o + 0.3f, y1 + ah, cz + 0.3f }, glowM({ { 1.0f, 0.1f, 0.05f }, 0, 1, 0, PAT_PLAIN }, 3.0f), false);
        }
    }
}

// 직선 계단 (from = 첫 칸 바닥 앞, dir = ±x/±z)
void stairs(glm::vec3 from, glm::vec3 dir, int n, float rise, float run, float width, const Material& m) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0, dir.x));
    for (int i = 0; i < n; ++i) {
        glm::vec3 c = from + dir * (run * (i + 0.5f));
        addBox({ c.x, from.y + rise * (i + 0.5f), c.z }, side * width + glm::abs(dir) * run + glm::vec3(0, rise, 0), m, true);
    }
}

// 난간: 1.1m 기둥 2m 간격 + 윗대·중간대 (사이로 아래가 보이게). 막힌다 (아래 겹으로는 난간 틈·계단으로)
Material railM;
void railing(glm::vec3 a, glm::vec3 b) {
    glm::vec3 d = b - a;
    float len = glm::length(d);
    glm::vec3 t = glm::abs(glm::vec3(d.z, 0, d.x)) / len * 0.06f;
    for (float u = 0; u <= len + 0.01f; u += 2.0f) {
        glm::vec3 c = a + d * (u / len);
        B(c - glm::vec3(0.06f, 0, 0.06f), c + glm::vec3(0.06f, 1.1f, 0.06f), railM, false);
    }
    B(a - t + glm::vec3(0, 1.0f, 0), b + t + glm::vec3(0, 1.12f, 0), railM, false);
    B(a - t + glm::vec3(0, 0.5f, 0), b + t + glm::vec3(0, 0.56f, 0), railM, false);
}

// 다리·고가: a → b (x 또는 z 축), 폭 w, 두께 t, 난간 (open: 사람 다리, 트인 난간 / 아니면 1.1m 막힌 방호벽)
void deck(glm::vec3 a, glm::vec3 b, float w, float t, const Material& m, const Material& rail, bool open = false) {
    bool ax = fabsf(b.x - a.x) >= fabsf(b.z - a.z);
    glm::vec3 o = ax ? glm::vec3(0, 0, w * 0.5f) : glm::vec3(w * 0.5f, 0, 0);
    B(a - o - glm::vec3(0, t, 0), b + o, m);
    for (float s : { -1.0f, 1.0f }) {
        glm::vec3 e = o * s, th = ax ? glm::vec3(0, 0, 0.2f) : glm::vec3(0.2f, 0, 0);
        if (open) railing(a + e, b + e);
        else B(a + e - th * 0.5f, b + e + th * 0.5f + glm::vec3(0, 1.1f, 0), rail);
    }
}

// 모노레일: 콘크리트 거더(폭 1) + 열차 (흰 몸통 + 파란 띠)
void monorail(glm::vec3 a, glm::vec3 b, const Material& beam) {
    bool ax = fabsf(b.x - a.x) >= fabsf(b.z - a.z);
    glm::vec3 o = ax ? glm::vec3(0, 0, 0.5f) : glm::vec3(0.5f, 0, 0);
    B(a - o - glm::vec3(0, 1.6f, 0), b + o, beam);
}
// ================= 움직이는 탈것: 모노레일 열차 셋, 케이블카 둘 =================
// 열차는 레일을 따라 한 방향으로 달리고 방 끝에서 반대쪽 끝으로 돌아온다. 케이블카 둘은 서로 엇갈려 왕복한다.
// 충돌은 탈것마다 보이지 않는 움직이는 상자 하나: 위에 서면 같이 실려 가고, 걸어 둔 줄 끝도 같이 간다 (방 3 과 같은 방식).
const float CAR_L = 15.2f;
struct Line { glm::vec3 base, dir; int cars; float speed, s0; };
const Line LINES[3] = { { { 0, AY, AZ }, { 1, 0, 0 }, 4, 14.0f, 140.0f },       // A: 광장 밑 굴 → 바닥 구멍 아래 → 동쪽
                        { { BX, BY, 0 }, { 0, 0, 1 }, 4, 12.0f, 120.0f },       // B: 광장 바로 위, 남쪽 탑 굴
                        { { 0, -36, -66 }, { -1, 0, 0 }, 3, 10.0f, 60.0f } };   // C: 홍야동 앞, 전망대 격자 밑
const float GX[2] = { 80 - 1.2f, 80 + 1.2f }, GZ0 = 2.0f, GZ1 = -124.0f, G_SPEED = 6.0f, G_WAIT = 4.0f;
const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };
const float TAG = 1100.0f;
Material trainBody, stripes[3], gondolaM[2], hangerM;

// ================= 모델 (Meshy 12종 + 방 22 에서 가져온 차·실외기 4종). 없으면 블록아웃 상자로 =================
const std::string DIR = "assets/rooms/11/";
Model *mBay, *mEave, *mGate, *mLantern, *mCar, *mGondola, *mJfb, *mStall, *mScooter, *mTree, *mGantry, *mStation, *mTaxi, *mSedan, *mBus, *mAc;
// 모델의 "앞" 이 원래 어느 쪽인지 (구운 뒤 확인한 값): 이 yaw 만큼 더 돌리면 앞이 -z 를 본다
float FRONT_YAW_BAY = PI, FRONT_YAW_GATE = 0.0f, FRONT_YAW_STATION = 0.0f, FRONT_YAW_STALL = 0.0f;
// 바닥 가운데를 p 에 두고 y 축으로 yaw
void put(Model* m, glm::vec3 p, float yaw, bool solid = false, glm::vec3 scale = glm::vec3(1.0f), float glow = 0.0f) {
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    Material mat = modelMaterial();
    mat.emissive = glow;
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), scale) *
                    glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), mat, solid);
}
// 긴 축을 dir 쪽으로 돌리는 yaw (모델의 긴 축이 x 인지 z 인지 보고)
float alongYaw(const Model* m, glm::vec3 dir) {
    bool longX = m->bmax.x - m->bmin.x >= m->bmax.z - m->bmin.z;
    return longX ? atan2f(-dir.z, dir.x) : atan2f(dir.x, dir.z);
}
// 가운데를 c 에, 긴 축을 dir 쪽으로, 크기 (길이, 높이, 폭) 에 맞춰 늘이고 줄여서 (움직이는 것 그리기용)
glm::mat4 centerMat(const Model* m, glm::vec3 c, glm::vec3 dir, glm::vec3 lhw) {
    glm::vec3 e = m->bmax - m->bmin;
    bool longX = e.x >= e.z;
    glm::vec3 sc = longX ? glm::vec3(lhw.x / e.x, lhw.y / e.y, lhw.z / e.z) : glm::vec3(lhw.z / e.x, lhw.y / e.y, lhw.x / e.z);
    return glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), alongYaw(m, dir), glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), sc) *
           glm::translate(glm::mat4(1.0f), -(m->bmin + m->bmax) * 0.5f);
}
float t11 = 0.0f;

float lineS(int i) {        // 열차 머리의 레일 위치 (-E .. E + 열차 길이)
    const Line& l = LINES[i];
    float span = 2.0f * E + l.cars * CAR_L;
    return fmodf(l.s0 + l.speed * t11, span) - E;     // 머리가 -E 에서 들어와, 꼬리가 E 를 지나면 처음으로
}
glm::vec3 lineCenter(int i) {       // 열차 전체 가운데 (방 좌표)
    const Line& l = LINES[i];
    float len = l.cars * CAR_L - 0.4f;
    return l.base + l.dir * (lineS(i) - len * 0.5f) + glm::vec3(0, 1.8f, 0);
}
glm::vec3 lineSize(int i) {
    const Line& l = LINES[i];
    glm::vec3 side = glm::abs(glm::vec3(l.dir.z, 0, l.dir.x));
    return glm::abs(l.dir) * (l.cars * CAR_L - 0.4f) + side * 2.9f + glm::vec3(0, 3.6f, 0);
}
float gondolaZ(int g) {     // 정거장 앞 대기 → 강 건너 → 대기 → 돌아옴. 둘은 반대로
    float run = fabsf(GZ1 - GZ0) / G_SPEED, cyc = 2.0f * (run + G_WAIT);
    float t = fmodf(t11 + (g ? cyc * 0.5f : 0.0f), cyc);
    float u = t < G_WAIT ? 0.0f : t < G_WAIT + run ? (t - G_WAIT) / run : t < 2.0f * G_WAIT + run ? 1.0f : 1.0f - (t - 2.0f * G_WAIT - run) / run;
    return glm::mix(GZ0, GZ1, glm::smoothstep(0.0f, 1.0f, u));
}
glm::vec3 gondolaCenter(int g) { return { GX[g], 44.0f, gondolaZ(g) }; }
const glm::vec3 G_SIZE(2.8f, 4.4f, 7.0f);

// 모노레일 B 승강기: 광장(y 0) ↔ 승강장(열차 지붕 높이 BY + 3.6). 바닥판 윗면이 y
// 승강기 둘: 0 모노레일 B 승강장 (광장 북서, 열차 지붕 높이), 1 케이블카 통로 (광장 동쪽 끝, 케이블카 지붕 높이 44 + 2.2)
const glm::vec2 LIFT_XZ[2] = { { -25.25f, -28.25f }, { 33.85f, 14.75f } };
const float LIFT_TOPS[2] = { BY + 3.6f, 44.0f + 2.2f }, LIFT_W = 3.5f;
const float LIFT_TOP = LIFT_TOPS[0];
float liftY(int i) {
    const float wait = 4.0f, run = LIFT_TOPS[i] / 5.0f, cyc = 2.0f * (wait + run);
    float t = fmodf(t11 + i * 3.0f, cyc);
    float u = t < wait ? 0.0f : t < wait + run ? (t - wait) / run : t < 2.0f * wait + run ? 1.0f : 1.0f - (t - 2.0f * wait - run) / run;
    return LIFT_TOPS[i] * glm::smoothstep(0.0f, 1.0f, u);
}
const int MOVERS = 7;
glm::vec3 moverCenter(int id) { return id < 3 ? lineCenter(id) : id < 5 ? gondolaCenter(id - 3) : glm::vec3(LIFT_XZ[id - 5].x, liftY(id - 5) - 0.2f, LIFT_XZ[id - 5].y); }
glm::vec3 moverSize(int id) { return id < 3 ? lineSize(id) : id < 5 ? G_SIZE : glm::vec3(LIFT_W, 0.4f, LIFT_W); }

void update(float dt) {
    t11 += dt;
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        int id = (int)(b.mat.texScale - TAG + 0.5f);
        if (id < 0 || id >= MOVERS) continue;
        glm::vec3 lo = b.bmin(), hi = b.bmax();
        glm::vec3 d = ROOM_C + worldOrient * (moverCenter(id) - ROOM_C) - b.center;
        b.center += d;
        if (glm::length(d) > 30.0f) continue;       // 방 끝에서 반대쪽으로 넘어간 순간: 태운 것은 두고 간다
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

// 달리는 차: 차선마다 3대가 일정 간격으로 돌고, 차선 끝에 닿으면 처음으로 돌아간다 (충돌 없음, 그림만)
struct Lane { glm::vec3 a, b; float speed; };       // a → b 로 달린다 (y = 도로 윗면)
const Lane TRAFFIC[] = {
    { { -E, GY + 0.2f, -71.0f }, { E, GY + 0.2f, -71.0f }, 13.0f }, { { E, GY + 0.2f, -77.0f }, { -E, GY + 0.2f, -77.0f }, 11.0f },   // 강변길
    { { 81.5f, -40, -128 }, { 81.5f, -40, E }, 16.0f }, { { 88.5f, -40, E }, { 88.5f, -40, -128 }, 14.0f },                         // H1
    { { -E, -10, 46.5f }, { E, -10, 46.5f }, 15.0f }, { { E, -10, 53.5f }, { -E, -10, 53.5f }, 17.0f },                               // H2
    { { -E, 55, -43.5f }, { E, 55, -43.5f }, 18.0f }, { { E, 55, -36.5f }, { -E, 55, -36.5f }, 16.0f },                               // H3
    { { 21, 18, -E }, { 21, 18, E }, 15.0f }, { { 27, 18, E }, { 27, 18, -E }, 13.0f },                                               // H4
};
const int CARS_PER_LANE = 3;
void drawTraffic(const glm::mat4& W) {
    if (!mTaxi || !mSedan) return;
    Material lit = modelMaterial();
    lit.emissive = 0.12f;       // 밤에 차 윤곽이 보이게
    int n = 0;
    for (const Lane& l : TRAFFIC) {
        glm::vec3 dir = glm::normalize(l.b - l.a);
        float len = glm::length(l.b - l.a);
        for (int i = 0; i < CARS_PER_LANE; ++i, ++n) {
            Model* m = (n * 7) % 10 < 1 && mBus ? mBus : ((n * 3) % 5 < 2 ? mTaxi : mSedan);
            float s = fmodf(t11 * l.speed + len * (i + 0.37f * (n % 3)) / CARS_PER_LANE, len);
            glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
            drawModel(m, W * glm::translate(glm::mat4(1.0f), l.a + dir * s) * glm::rotate(glm::mat4(1.0f), alongYaw(m, dir) + PI, glm::vec3(0, 1, 0)) *   // 모델 앞이 긴 축의 - 쪽
                             glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), lit);
        }
    }
}

// ================= 원통 부품: 둥근 탑 모서리(무늬 23), 둥근 라이트박스(21), 둥근 차양(25) =================
// 상자가 아니라 draw() 에서 원통 메쉬로 그린다 (충돌이 필요한 것은 build 에서 안쪽 상자를 따로 둔다)
struct Round { glm::mat4 M; Material m; };
std::vector<Round> rounds;
Mesh cylMesh;
void buildCylMesh() {
    const int SEG = 40;
    std::vector<float> d;
    auto V = [&](glm::vec3 p, glm::vec3 n) { d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, 0.0f, 0.0f, 0.0f }); };
    for (int i = 0; i < SEG; ++i) {
        float a0 = 2.0f * PI * i / SEG, a1 = 2.0f * PI * (i + 1) / SEG;
        glm::vec3 n0(cosf(a0), 0, sinf(a0)), n1(cosf(a1), 0, sinf(a1));
        glm::vec3 b0 = n0 * 0.5f - glm::vec3(0, 0.5f, 0), b1 = n1 * 0.5f - glm::vec3(0, 0.5f, 0);
        glm::vec3 t0 = b0 + glm::vec3(0, 1, 0), t1 = b1 + glm::vec3(0, 1, 0);
        V(b0, n0); V(t1, n1); V(b1, n1);        // 옆면 (바깥에서 반시계)
        V(b0, n0); V(t0, n0); V(t1, n1);
        V(glm::vec3(0, 0.5f, 0), { 0, 1, 0 }); V(t1, { 0, 1, 0 }); V(t0, { 0, 1, 0 });       // 윗면
        V(glm::vec3(0, -0.5f, 0), { 0, -1, 0 }); V(b0, { 0, -1, 0 }); V(b1, { 0, -1, 0 });   // 아랫면
    }
    cylMesh = uploadMesh(d);
}
// 세로 원통: 가운데 (c.x, c.y=z), 높이 y0..y1, 반지름 r
void drum(glm::vec2 c, float r, float y0, float y1, const Material& m) {
    rounds.push_back({ glm::translate(glm::mat4(1.0f), { c.x, (y0 + y1) * 0.5f, c.y }) * glm::scale(glm::mat4(1.0f), { 2 * r, y1 - y0, 2 * r }), m });
    for (float a : { 0.2f, 0.5f, 0.707f, 0.866f, 0.98f }) {     // 충돌: 원에 안접하는 직사각 다섯 (반폭 a·r × √(1-a²)·r), 안 보임
        Box b{ { c.x, (y0 + y1) * 0.5f, c.y }, { 2 * r * a, y1 - y0, 2 * r * sqrtf(1 - a * a) }, HIDDEN, true };
        b.hidden = true;
        localBoxes.push_back(b);
    }
}
// 눕힌 원통: 가운데 p, 축 x(alongX) 또는 z, 반지름 r, 길이 len
void hcyl(glm::vec3 p, bool alongX, float r, float len, const Material& m) {
    glm::mat4 Rm = alongX ? glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(0, 0, 1)) : glm::rotate(glm::mat4(1.0f), PI * 0.5f, glm::vec3(1, 0, 0));
    rounds.push_back({ glm::translate(glm::mat4(1.0f), p) * Rm * glm::scale(glm::mat4(1.0f), { 2 * r, len, 2 * r }), m });
    Box b{ p, alongX ? glm::vec3(len, 2 * r, 2 * r) : glm::vec3(2 * r, 2 * r, len), HIDDEN, true };
    b.hidden = true;
    decoIdx.push_back(localBoxes.size());
    localBoxes.push_back(b);
}

// ================= 네온 간판 (room_11.frag 무늬 21·22) =================
// 광장을 둘러싼 탑 벽마다: 1층 가게(불 켜진 진열창 + 간판), 벽에 붙은 판 간판, 벽에서 튀어나온 세로 칼날 간판, 세로 LED 살 벽
const glm::vec3 NEON[8] = { { 1.0f, 0.1f, 0.35f }, { 1.0f, 0.22f, 0.7f }, { 0.15f, 0.6f, 1.0f }, { 1.0f, 0.5f, 0.08f },
                            { 0.2f, 1.0f, 0.65f }, { 0.95f, 0.08f, 0.06f }, { 0.6f, 0.3f, 1.0f }, { 1.0f, 0.82f, 0.18f } };
int signSeed = 0;
Material signM(glm::vec3 c, int kind, float e) { return Material{ c, kind * 0.1f, 1.0f, e, 21, -1, (float)(++signSeed) * 1.37f }; }
// xPlane: 벽이 x = c 평면 (아니면 z = c), n: 바깥(광장 쪽) 방향 부호, 벽 위 가로 범위 a0..a1, 높이 y0..y1, skip: 비울 (a0, y0, a1, y1)
struct Facade { bool xPlane; float c, n, a0, a1, y0, y1; glm::vec4 skip; };
const Facade FACADES[] = {
    { true, 50.0f, -1.0f, -43.0f, -15.0f, 0.0f, 62.0f, {} }, { true, 50.0f, -1.0f, 15.0f, 39.0f, 0.0f, 62.0f, {} },
    { true, -36.0f, 1.0f, -13.0f, 13.0f, 0.0f, 36.0f, {} }, { true, -40.0f, 1.0f, -55.0f, -23.0f, 0.0f, 62.0f, {} },
    { true, -36.0f, 1.0f, 23.0f, 49.0f, 0.0f, 62.0f, {} },
    { false, 64.0f, -1.0f, -33.0f, -7.0f, 0.0f, 62.0f, { -27.0f, 22.0f, -13.0f, 42.0f } },
    { false, 64.0f, -1.0f, 7.0f, 33.0f, 0.0f, 62.0f, { 14.0f, 8.0f, 34.0f, 30.0f } },
    { false, 64.0f, -1.0f, -69.0f, -41.0f, 0.0f, 62.0f, {} }, { false, 70.0f, -1.0f, 37.0f, 57.0f, 0.0f, 62.0f, {} },
};
void neonFacade(const Facade& f) {
    std::mt19937 nr((unsigned)(f.c * 31.0f + f.a0 * 7.0f + 5000.0f));
    auto N = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(nr); };
    auto F = [&](float a0, float a1, float y0, float y1, float o0, float o1, const Material& m) {
        float p0 = f.c + f.n * o0, p1 = f.c + f.n * o1;
        if (f.xPlane) B({ p0, y0, a0 }, { p1, y1, a1 }, m, false);
        else B({ a0, y0, p0 }, { a1, y1, p1 }, m, false);
    };
    auto P = [&](float a, float y, float o) { return f.xPlane ? glm::vec3(f.c + f.n * o, y, a) : glm::vec3(a, y, f.c + f.n * o); };
    auto light = [&](glm::vec3 p, glm::vec3 c, float pw, float r) { localLights.push_back({ p, c * pw, r }); };
    std::vector<glm::vec4> used;
    if (f.skip.z > f.skip.x) used.push_back(f.skip);
    auto freeRect = [&](glm::vec4 r) {
        for (const glm::vec4& u : used) if (r.x < u.z + 0.6f && r.z > u.x - 0.6f && r.y < u.w + 0.6f && r.w > u.y - 0.6f) return false;
        return true;
    };
    // 1층 가게: 6m 칸마다 따뜻한 진열창 + 그 위 간판
    for (float a = f.a0; a + 5.0f < f.a1; a += 6.0f) {
        glm::vec3 win = glm::mix(glm::vec3(1.0f, 0.75f, 0.45f), glm::vec3(0.9f, 0.95f, 1.0f), N(0, 1) < 0.3f ? 1.0f : 0.0f);
        F(a + 0.3f, a + 5.7f, f.y0, f.y0 + 3.4f, 0.0f, 0.15f, Material{ win, 0, 1, 0.75f, 26, -1, (float)(++signSeed) * 1.37f });
        F(a + 0.1f, a + 5.9f, f.y0 + 3.6f, f.y0 + 5.2f, 0.0f, 0.4f, signM(NEON[(int)N(0, 7.99f)], N(0, 1) < 0.6f ? 1 : 0, 2.2f));
        light(P(a + 3.0f, f.y0 + 3.0f, 2.5f), win, 1.0f, 10.0f);
        if (N(0, 1) < 0.4f) hcyl(P(a + 3.0f, f.y0 + 6.3f, 1.0f), !f.xPlane, 1.0f, 5.6f, Material{ NEON[(int)N(0, 7.99f)], 0, 1, 1.8f, 25, -1, (float)(++signSeed) * 1.37f });
    }
    used.push_back({ f.a0, f.y0, f.a1, f.y0 + 7.4f });
    // 세로 LED 살 벽 하나 (가끔)
    if (N(0, 1) < 0.6f) {
        float w = N(7, 11), a = N(f.a0, std::max(f.a0, f.a1 - w)), y = f.y0 + N(8, 16), h = N(18, 30);
        glm::vec4 r{ a, y, a + w, y + h };
        if (freeRect(r) && r.w < f.y1) {
            F(a, a + w, y, y + h, 0.0f, 0.3f, Material{ glm::vec3(1.0f), 0, 1, 2.0f, 22, -1, (float)(int)N(0, 5.99f) });
            used.push_back(r);
            light(P(a + w * 0.5f, y + h * 0.5f, 4.0f), { 1.0f, 0.5f, 0.8f }, 1.0f, 16.0f);
        }
    }
    // 벽에 붙은 판 간판: 세로(좁고 높게)·가로, 아래쪽(눈높이 가까이)에 더 촘촘하게
    for (int i = 0; i < 40; ++i) {
        bool vert = N(0, 1) < 0.6f;
        float w = vert ? N(2.2f, 3.4f) : N(5.0f, 11.0f), h = vert ? N(7.0f, 16.0f) : N(1.8f, 3.2f);
        float t = N(0, 1);
        float y = f.y0 + 6.0f + t * t * (f.y1 - f.y0 - 6.0f - h);
        float a = N(f.a0, f.a1 - w);
        glm::vec4 r{ a, y, a + w, y + h };
        if (!freeRect(r)) continue;
        used.push_back(r);
        glm::vec3 c = NEON[(int)N(0, 7.99f)];
        F(a, a + w, y, y + h, 0.05f, 0.45f, signM(c, (int)N(0, 2.99f), N(1.8f, 2.8f)));
        light(P(a + w * 0.5f, y + h * 0.5f, 3.0f), c, 0.9f, 12.0f);
    }
    // 쌓은 정육면체 라이트박스 기둥 (한 칸에 한 글자, 거리 쪽 양면)
    for (int i = 0; i < 2; ++i) {
        int n = (int)N(6, 11);
        float a = N(f.a0 + 1.0f, f.a1 - 1.0f), y = f.y0 + 7.5f;
        glm::vec4 r{ a - 0.6f, y, a + 0.6f, y + n * 1.3f };
        if (!freeRect(r) || r.w > f.y1) continue;
        used.push_back(r);
        glm::vec3 c = NEON[(int)N(0, 7.99f)];
        for (int k = 0; k < n; ++k) F(a - 0.5f, a + 0.5f, y + k * 1.3f, y + k * 1.3f + 1.2f, 0.5f, 1.8f, signM(k % 3 == 2 ? NEON[(int)N(0, 7.99f)] : c, 1, 2.2f));
        light(P(a, y + n * 0.65f, 2.5f), c, 1.0f, 12.0f);
    }
    // 광고 화면: 큰 LED 판 + 전구 테두리 + 어두운 틀 (무늬 24)
    for (int i = 0; i < 2; ++i) {
        float w = N(8.0f, 13.0f), h = N(4.5f, 7.5f), a = N(f.a0, std::max(f.a0, f.a1 - w)), y = f.y0 + N(9.0f, 34.0f);
        glm::vec4 r{ a - 0.4f, y - 0.4f, a + w + 0.4f, y + h + 0.4f };
        if (!freeRect(r) || r.w > f.y1) continue;
        used.push_back(r);
        glm::vec3 c = NEON[(int)N(0, 7.99f)];
        F(a - 0.4f, a + w + 0.4f, y - 0.4f, y + h + 0.4f, 0.0f, 0.35f, Material{ { 0.05f, 0.05f, 0.06f }, 0.4f, 32, 0, PAT_PLAIN });
        F(a, a + w, y, y + h, 0.0f, 0.5f, Material{ c, 0, 1, 1.5f, 24, -1, (float)(++signSeed) * 1.37f });
        light(P(a + w * 0.5f, y + h * 0.5f, 5.0f), c, 1.2f, 18.0f);
    }
    // 칼날 간판: 벽에서 2.2m 튀어나온 세로 판 (거리 쪽에서 양면이 보인다)
    for (int i = 0; i < 10; ++i) {
        float a = N(f.a0 + 1.0f, f.a1 - 1.0f), h = N(6.0f, 14.0f), t = N(0, 1);
        float y = f.y0 + 6.0f + t * (f.y1 * 0.6f - h);
        glm::vec4 r{ a - 0.3f, y, a + 0.3f, y + h };
        if (!freeRect(r)) continue;
        used.push_back(r);
        glm::vec3 c = NEON[(int)N(0, 7.99f)];
        if (N(0, 1) < 0.35f) {      // 둥근 라이트박스 (거리 쪽으로 양면)
            float rr = N(1.0f, 1.6f);
            hcyl(P(a, y + rr, 0.6f + rr), !f.xPlane, rr, 0.45f, signM(c, N(0, 1) < 0.5f ? 1 : 0, N(2.0f, 2.8f)));
            F(a - 0.08f, a + 0.08f, y + rr - 0.1f, y + rr + 0.1f, 0.0f, 0.6f, Material{ { 0.1f, 0.1f, 0.1f }, 0.3f, 16, 0, PAT_PLAIN });
            light(P(a, y + rr, 2.0f), c, 0.9f, 10.0f);
            continue;
        }
        F(a - 0.25f, a + 0.25f, y, y + h, 0.4f, 2.6f, signM(c, (int)N(0, 2.99f), N(2.0f, 3.0f)));
        F(a - 0.08f, a + 0.08f, y + h * 0.5f - 0.1f, y + h * 0.5f + 0.1f, 0.0f, 0.4f, Material{ { 0.1f, 0.1f, 0.1f }, 0.3f, 16, 0, PAT_PLAIN });
        light(P(a, y + h * 0.5f, 2.0f), c, 0.9f, 10.0f);
    }
}

// 밤하늘 돔 (room_11.frag 무늬 13): 낮 하늘 위에, 구조물이 없는 곳만 덮는다
void drawNightSky() {
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto S = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = S(i, j), b = S(i + 1, j), c = S(i + 1, j + 1), e = S(i, j + 1);
                for (glm::vec3 q : { a, b, c, a, c, e }) d.insert(d.end(), { q.x, q.y, q.z, q.x, q.y, q.z, q.x, q.y, q.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(340.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 13 });
    glDepthMask(GL_TRUE);
}

void draw() {
    if (!shadowPass) drawNightSky();
    glm::mat4 W = roomToWorld();
    if (!cylMesh.vao) buildCylMesh();
    for (const Round& r : rounds) drawMesh(cylMesh, W * r.M, r.m);
    Material lit = modelMaterial();
    lit.emissive = 0.3f;    // 열차·케이블카 창불
    drawTraffic(W);
    auto box = [&](glm::vec3 c, glm::vec3 sz, const Material& m) { drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), sz), m); };
    for (int i = 0; i < 3; ++i) {
        const Line& l = LINES[i];
        glm::vec3 side = glm::abs(glm::vec3(l.dir.z, 0, l.dir.x));
        float head = lineS(i);
        for (int k = 0; k < l.cars; ++k) {
            glm::vec3 c = l.base + l.dir * (head - k * CAR_L - CAR_L * 0.5f);
            if (mCar) { drawModel(mCar, W * centerMat(mCar, c + glm::vec3(0, 1.8f, 0), l.dir, { 14.8f, 3.6f, 2.9f }), lit); continue; }
            box(c + glm::vec3(0, 1.8f, 0), glm::abs(l.dir) * 14.8f + side * 2.9f + glm::vec3(0, 3.6f, 0), trainBody);
            box(c + glm::vec3(0, 0.95f, 0), glm::abs(l.dir) * 14.4f + side * 3.0f + glm::vec3(0, 0.7f, 0), stripes[i]);
            box(c + glm::vec3(0, 2.5f, 0), glm::abs(l.dir) * 13.6f + side * 3.0f + glm::vec3(0, 1.0f, 0), hangerM);    // 창 띠
        }
    }
    {   // 모노레일 승강기 칸: 바닥판 + 네 기둥 + 지붕 + 네온 테두리 (충돌은 바닥판만)
      for (int li = 0; li < 2; ++li) {
        float y = liftY(li);
        glm::vec3 c(LIFT_XZ[li].x, y, LIFT_XZ[li].y);
        Material steelM{ { 0.25f, 0.26f, 0.3f }, 0.6f, 48.0f, 0.0f, PAT_BRUSHED, TEX_METAL, 4.0f };
        Material neonM{ { 0.3f, 0.9f, 1.0f }, 0.0f, 1.0f, 2.2f, PAT_PLAIN };
        box(c + glm::vec3(0, -0.2f, 0), glm::vec3(LIFT_W, 0.4f, LIFT_W), steelM);
        box(c + glm::vec3(0, 2.7f, 0), glm::vec3(LIFT_W, 0.2f, LIFT_W), steelM);
        for (int k = 0; k < 4; ++k) box(c + glm::vec3((k & 1 ? 0.5f : -0.5f) * (LIFT_W - 0.12f), 1.3f, (k & 2 ? 0.5f : -0.5f) * (LIFT_W - 0.12f)), glm::vec3(0.12f, 2.6f, 0.12f), steelM);
        box(c + glm::vec3(0, 0.03f, 0), glm::vec3(LIFT_W + 0.04f, 0.06f, LIFT_W + 0.04f), neonM);
        box(c + glm::vec3(0, 2.62f, 0), glm::vec3(LIFT_W + 0.04f, 0.06f, LIFT_W + 0.04f), neonM);
      }
    }
    for (int g = 0; g < 2; ++g) {
        glm::vec3 c = gondolaCenter(g);
        if (mGondola) drawModel(mGondola, W * centerMat(mGondola, c + glm::vec3(0, -0.4f, 0), { 0, 0, 1 }, { 7.0f, 4.3f, 2.7f }), [&] { Material m = modelMaterial(g ? glm::vec3(0.45f, 0.6f, 1.3f) : glm::vec3(1.0f)); m.emissive = 0.3f; return m; }());
        else {
            box(c, G_SIZE, gondolaM[g]);
            box(c + glm::vec3(0, 0.6f, 0), G_SIZE + glm::vec3(0.1f, -4.4f, 0.1f), hangerM);      // 창 띠
        }
        box(c + glm::vec3(0, 5.0f, 0), glm::vec3(0.3f, 4.0f, 0.3f), hangerM);                  // 매다는 팔
        box(c + glm::vec3(0, 7.0f, 0), glm::vec3(0.8f, 0.6f, 2.4f), hangerM);                  // 바퀴 틀
    }
}

// 탈것이 지나가는 부피 (열차 셋 방 끝에서 끝까지, 케이블카 왕복 + 줄걸이, 승강기 통로)
std::vector<std::pair<glm::vec3, glm::vec3>> moverPaths() {
    std::vector<std::pair<glm::vec3, glm::vec3>> v;
    for (int i = 0; i < 3; ++i) {
        glm::vec3 h = lineSize(i) * 0.5f, c = lineCenter(i), ax = glm::abs(LINES[i].dir);
        v.push_back({ glm::mix(c - h, glm::vec3(-E - 40), ax), glm::mix(c + h, glm::vec3(E + 40), ax) });
    }
    for (int g = 0; g < 2; ++g) v.push_back({ { GX[g] - G_SIZE.x * 0.5f, 44.0f - G_SIZE.y * 0.5f, GZ1 - G_SIZE.z * 0.5f }, { GX[g] + G_SIZE.x * 0.5f, 51.2f, GZ0 + G_SIZE.z * 0.5f } });
    for (int i = 0; i < 2; ++i) v.push_back({ { LIFT_XZ[i].x - LIFT_W * 0.5f, -0.5f, LIFT_XZ[i].y - LIFT_W * 0.5f }, { LIFT_XZ[i].x + LIFT_W * 0.5f, LIFT_TOPS[i] + 2.2f, LIFT_XZ[i].y + LIFT_W * 0.5f } });
    return v;
}
// 장식 상자가 탈것 길에 걸리면 통과로 (안 그러면 열차·케이블카에 탄 사람이 걸려 떨어진다)
void clearPaths() {
    auto paths = moverPaths();
    for (size_t i : decoIdx) {
        Box& b = localBoxes[i];
        for (const auto& p : paths)
            if (glm::all(glm::lessThan(b.bmin(), p.second)) && glm::all(glm::greaterThan(b.bmax(), p.first))) { b.solid = false; break; }
    }
}

void build() {
    rng.seed(1111u);
    preloadModels(DIR, { "hongya_bay", "hongya_eave_end", "hongya_gate", "lantern", "monorail_car", "gondola", "jiefangbei", "hotpot_stall",
                         "scooter", "huangge_tree", "highway_gantry", "cable_station", "taxi", "sedan", "bus", "acunit" });
    mBay = loadModel(DIR, "hongya_bay");
    mEave = loadModel(DIR, "hongya_eave_end");
    mGate = loadModel(DIR, "hongya_gate");
    mLantern = loadModel(DIR, "lantern");
    mCar = loadModel(DIR, "monorail_car");
    mGondola = loadModel(DIR, "gondola");
    mJfb = loadModel(DIR, "jiefangbei");
    mStall = loadModel(DIR, "hotpot_stall");
    mScooter = loadModel(DIR, "scooter");
    mTree = loadModel(DIR, "huangge_tree");
    mGantry = loadModel(DIR, "highway_gantry");
    mStation = loadModel(DIR, "cable_station");
    mTaxi = loadModel(DIR, "taxi");
    mSedan = loadModel(DIR, "sedan");
    mBus = loadModel(DIR, "bus");
    mAc = loadModel(DIR, "acunit");
    roomOpen = true;
    roomExtent = E;
    {   // 진짜 땅 (방 아래 면)
        Box floor{ glm::vec3(0.0f, GY - 0.5f, 0.0f), glm::vec3(E * 2.0f + 2.0f, 1.0f, E * 2.0f + 2.0f),
                   Material{ glm::vec3(0.22f, 0.21f, 0.20f), 0.05f, 8.0f, 0.0f, PAT_NOISE, TEX_CONCRETE, 8.0f }, true };
        // shellDir 를 두지 않는다: 외벽 바닥이 있으면 groundHeightAt 이 y 0 을 기본 땅으로 쳐서 광장 높이에 안 보이는 바닥이 깔린다 (이 방 땅은 y -60)
        localBoxes.push_back(floor);
    }
    auto flat = [](glm::vec3 c) { return Material{ c, 0.15f, 16.0f, 0.0f, PAT_PLAIN }; };
    auto tex = [](glm::vec3 c, int t, float s) { return Material{ c, 0.15f, 16.0f, 0.0f, PAT_NOISE, t, s }; };
    const Material rock = tex({ 0.30f, 0.27f, 0.24f }, TEX_CONCRETE, 8.0f);
    const Material concrete = tex({ 0.55f, 0.54f, 0.52f }, TEX_CONCRETE, 6.0f);
    Material paving = tex({ 0.5f, 0.45f, 0.42f }, TEX_TILE, 1.5f);     // 젖은 포석: 네온·가로등이 번들거리게
    paving.ks = 0.7f;
    paving.shininess = 40.0f;
    const Material stone = tex({ 0.46f, 0.45f, 0.43f }, TEX_CONCRETE, 4.0f);
    const Material asphalt = flat({ 0.18f, 0.18f, 0.19f });
    const Material steel = Material{ { 0.22f, 0.23f, 0.26f }, 0.6f, 48.0f, 0.0f, PAT_BRUSHED, TEX_METAL, 4.0f };
    const Material glass = Material{ { 0.18f, 0.26f, 0.32f }, 0.7f, 64.0f, 0.0f, PAT_NOISE, TEX_GLASS, 3.0f };
    const Material whiteTile = tex({ 0.82f, 0.80f, 0.76f }, TEX_TILE, 2.0f);
    const Material resi[3] = { tex({ 0.70f, 0.68f, 0.62f }, TEX_TILE, 2.0f), tex({ 0.56f, 0.60f, 0.58f }, TEX_TILE, 2.0f), tex({ 0.62f, 0.52f, 0.44f }, TEX_PANEL, 4.0f) };
    const Material wood = flat({ 0.16f, 0.11f, 0.08f }), plaster = flat({ 0.80f, 0.77f, 0.70f });
    const Material roofTile = tex({ 0.26f, 0.26f, 0.28f }, TEX_TILE, 1.5f);
    const Material water = Material{ { 0.06f, 0.08f, 0.10f }, 0.9f, 128.0f, 0.0f, PAT_PLAIN };
    const Material gold = flat({ 0.95f, 0.68f, 0.28f }), warm = flat({ 0.95f, 0.70f, 0.40f });
    const Material red = flat({ 0.75f, 0.12f, 0.09f }), blue = flat({ 0.15f, 0.40f, 0.85f }), trainM = flat({ 0.90f, 0.90f, 0.92f });
    const Material crystal = flat({ 0.45f, 0.75f, 0.85f });
    trainBody = trainM;
    stripes[0] = blue;
    stripes[1] = red;
    stripes[2] = flat({ 0.2f, 0.7f, 0.4f });
    gondolaM[0] = red;
    gondolaM[1] = blue;
    hangerM = flat({ 0.12f, 0.14f, 0.17f });
    t11 = 0.0f;
    rounds.clear();
    signSeed = 0;
    for (int id = 0; id < MOVERS; ++id) {
        Box b{ moverCenter(id), moverSize(id), HIDDEN, true };
        b.hidden = true;
        b.moving = true;
        b.mat.texScale = TAG + (float)id;
        localBoxes.push_back(b);
    }
    decoIdx.clear();
    railM = Material{ { 0.42f, 0.43f, 0.45f }, 0.5f, 32.0f, 0.0f, PAT_BRUSHED, TEX_METAL, 4.0f };     // 난간·격자: 밝은 회색 철
    auto R = [&]() -> const Material& { return resi[(int)U(0, 2.99f)]; };
    const float TOPY = ROOM_HALF + E - 4.0f;    // 천장 아래 (≈ 236)

    // ================= 전투 광장 (y 0) + 포디움 (y -60 ~ 0, 모노레일 A 굴) =================
    // 광장 동쪽 반은 바닥이 끝까지 트여(SX..P, |z| < SW) 발밑 20m 아래로 모노레일 A, 60m 아래로 진짜 땅이 보인다
    const float SX = 10.0f, SW = 12.0f, TY = AY - 4.0f;
    Material podium = concrete;     // 광장 = 포디움 건물 옥상: 옆면은 창 있는 건물 벽 (room_11.frag 무늬 20)
    podium.pattern = 20;
    auto slab = [&](glm::vec3 a, glm::vec3 b) {     // 포디움 덩어리 + 윗면 0.6m 보도
        B(a, { b.x, -0.6f, b.z }, podium);
        B({ a.x, -0.6f, a.z }, b, paving);
    };
    B({ -P, GY, -P }, { P, TY, -SW }, podium);
    B({ -P, GY, SW }, { P, TY, P }, podium);
    B({ -P, GY, -SW }, { SX, TY, SW }, podium);
    slab({ -P, TY, -P }, { P, 0, -SW });
    slab({ -P, TY, SW }, { P, 0, P });
    slab({ -P, AY + 8.0f, -SW }, { SX, 0, SW });
    for (float y : { -36.0f, -48.0f }) B({ -P - 1, y - 0.5f, -P - 1 }, { P + 1, y, P + 1 }, concrete);
    // 가장자리 난간: 계단·다리·전망대 자리만 비운다 (s: 0 북 z-, 1 남 z+, 2 서 x-, 3 동 x+)
    const std::vector<glm::vec2> gaps[4] = { { { -7, 5 }, { 12, 20 } }, { { -18, 5 }, { 17.5f, 22.5f } },
                                             { { -7, 5 } }, { { -31, -25 }, { 13, 16.5f }, { 23, 29 } } };
    for (int s = 0; s < 4; ++s) {
        auto at = [&](float a) { return s == 0 ? glm::vec3(a, 0, -P) : s == 1 ? glm::vec3(a, 0, P) : s == 2 ? glm::vec3(-P, 0, a) : glm::vec3(P, 0, a); };
        float from = -P;
        for (glm::vec2 g : gaps[s]) { if (g.x > from) railing(at(from), at(g.x)); from = std::max(from, g.y); }
        railing(at(from), at(P));
    }
    railing({ SX, 0, -SW }, { P, 0, -SW });     // 바닥 구멍 둘레
    railing({ SX, 0, SW }, { P, 0, SW });
    railing({ SX, 0, -SW }, { SX, 0, SW });
    // 북쪽 전망대: 광장에서 홍야동 지붕 위로 26m 튀어나온 데크 (충칭 유리 전망대 느낌).
    // 끝에 서면 바로 앞 아래로 모노레일 C(48m 아래)·강변길, 옆으로 홍야동 정면, 위로 H3
    const float OZ = -58.0f;
    B({ 12, -0.6f, -50 }, { 20, 0, -P }, paving);
    for (float z = OZ; z < -50.0f; z += 0.5f) B({ 12, -0.3f, z }, { 20, 0, z + 0.2f }, steel);     // 끝 8m 는 철 격자: 틈 0.3m 로 발밑이 보인다 (플레이어 폭 0.7m)
    for (float x : { 12.2f, 16.0f, 19.8f }) B({ x - 0.2f, -0.9f, OZ }, { x + 0.2f, -0.3f, -50 }, steel);
    B({ 12, -1.6f, OZ }, { 20, -0.6f, OZ + 1 }, steel);
    for (float x : { 12.5f, 19.5f }) {          // 버팀대: 홍야동 단 지붕에 선다
        B({ x - 0.3f, -15.0f, -44.3f }, { x + 0.3f, -0.6f, -43.7f }, steel);
        B({ x - 0.3f, -37.5f, -56.3f }, { x + 0.3f, -0.6f, -55.7f }, steel);
    }
    if (mEave) {        // 전망대 끝 정자: 기둥 넷 + 들린 기와 지붕
        for (float x : { 12.4f, 19.6f }) for (float z : { OZ + 0.4f, OZ + 7.6f }) B({ x - 0.15f, 0, z - 0.15f }, { x + 0.15f, 3.4f, z + 0.15f }, flat({ 0.45f, 0.1f, 0.08f }));
        put(mEave, { 16, 3.0f, OZ + 4.0f }, 0.0f, true, glm::vec3(2.4f));
    }
    railing({ 12, 0, -P }, { 12, 0, OZ });
    railing({ 20, 0, -P }, { 20, 0, OZ });
    railing({ 12, 0, OZ }, { 20, 0, OZ });
    if (mGate) put(mGate, { -1, 0, -34.2f }, FRONT_YAW_GATE, false, glm::vec3(1.25f));     // 광장 → 홍야동 계단 입구 패루 (지나갈 수 있게 충돌 없음)
    // 광장 위: 지에팡베이 시계탑(27m), 노점·돌담·화단·스쿠터 (가운데 |x|,|z| < 8 은 비움)
    if (mJfb) put(mJfb, { -19, 0, 19 }, 0.0f, true);
    else {
        B({ -22, 0, 16 }, { -16, 22, 22 }, whiteTile);
        B({ -21, 22, 17 }, { -17, 27, 21 }, whiteTile);
        B({ -22.3f, 18, 15.7f }, { -15.7f, 20.5f, 22.3f }, gold);
    }
    std::vector<glm::vec4> keep = { { -28.5f, -32, -21, -24.5f }, { 26, 12, 32, 17.5f }, { -24, 14, -14, 24 }, { -8, -8, 8, 8 }, { SX - 2, -SW - 2, P, SW + 2 }, { BX - 3, -P, BX + 3, -P + 6 }, { 20, -24, 28, -16 }, { 20, 16, 28, 24 } };
    auto blocked = [&](glm::vec4 r) {
        for (const auto& k : keep)
            if (r.x < k.z && r.z > k.x && r.y < k.w && r.w > k.y) return true;
        return false;
    };
    for (int placed = 0, tries = 0; placed < 18 && tries < 300; ++tries) {
        float x = U(-27, 27), z = U(-27, 27);
        glm::vec4 r{ x - 3.0f, z - 3.0f, x + 3.0f, z + 3.0f };
        if (blocked(r)) continue;
        keep.push_back(r);
        ++placed;
        int kind = (int)U(0, 3.99f);
        float yaw = (float)(int)U(0, 3.99f) * PI * 0.5f;
        if (kind == 0 && mStall) {
            put(mStall, { x, 0, z }, yaw + FRONT_YAW_STALL, true);
            if (mLantern) for (float dx : { -1.6f, 1.6f }) put(mLantern, glm::vec3(x, 2.0f, z) + glm::vec3(cosf(yaw) * dx, 0, -sinf(yaw) * dx), 0.0f, false, glm::vec3(1.0f), 2.5f);
        } else if (kind == 1 && mTree) {
            put(mTree, { x, 0, z }, yaw, true);
        } else if (kind == 2 && mScooter) {
            for (int i = 0; i < 3; ++i) put(mScooter, { x - 1.2f + i * 1.2f, 0, z }, PI * 0.5f + U(-0.2f, 0.2f), true);
        } else if (kind == 0) {        // 훠궈 노점
            B({ x - 1.5f, 0, z - 0.75f }, { x + 1.5f, 1.1f, z + 0.75f }, red);
            B({ x - 2.0f, 2.6f, z - 1.0f }, { x + 2.0f, 2.8f, z + 1.6f }, red);
            for (float dx : { -1.6f, 1.6f }) B({ x + dx - 0.08f, 0, z + 1.2f }, { x + dx + 0.08f, 2.6f, z + 1.36f }, steel);
        } else if (kind == 1) { // 화단 (돌 테두리 + 나무 자리)
            B({ x - 2.5f, 0, z - 2.5f }, { x + 2.5f, 0.9f, z + 2.5f }, stone);
            B({ x - 0.4f, 0.9f, z - 0.4f }, { x + 0.4f, 4.0f, z + 0.4f }, wood);
            B({ x - 2.0f, 4.0f, z - 2.0f }, { x + 2.0f, 6.5f, z + 2.0f }, flat({ 0.22f, 0.38f, 0.18f }), false);
        } else if (kind == 2) { // 스쿠터 줄
            for (int i = 0; i < 3; ++i) B({ x - 1.5f + i * 1.2f, 0, z - 0.85f }, { x - 0.9f + i * 1.2f, 1.0f, z + 0.85f }, i % 2 ? blue : red);
        } else {                // 돌담
            float len = U(4, 7);
            if (U(0, 1) < 0.5f) B({ x - len * 0.5f, 0, z - 0.3f }, { x + len * 0.5f, 1.2f, z + 0.3f }, stone);
            else B({ x - 0.3f, 0, z - len * 0.5f }, { x + 0.3f, 1.2f, z + len * 0.5f }, stone);
        }
    }

    // ================= 북: 홍야동 (광장 높이 y 0 에서 강변길 y -60 까지 8단) → 강 → 건너편 =================
    // 단 k: 윗면 y -7.5k, 북쪽 앞면 z -32 - 4.5(k+1). 앞면(아래 단 쪽)에 나무 기둥·회벽·창·처마
    for (int k = 0; k < 8; ++k) {
        float top = -7.5f * k, zf = -P - 4.5f * (k + 1);
        B({ -P, GY, zf }, { 40, top, -P }, rock);
        float y0 = top - 7.5f;
        if (mBay) {     // 조각루 집 9채 (8m 간격, 폭 7 높이 7.4), 단 몸통에 반쯤 박아 앞면이 zf 보다 조금 앞. 처마 사이 홍등
            for (int i = 0; i < 9; ++i) put(mBay, { -P + 4.0f + i * 8.0f, y0, zf - 0.8f }, FRONT_YAW_BAY + (i % 3 == 1 ? 0.06f : 0.0f), true, { 1.85f, 1.84f, 1.1f }, 0.45f);
            if (mLantern) for (int i = 0; i < 8; i += 2) put(mLantern, { -P + 8.0f + i * 8.0f, top - 2.6f, zf - 1.0f }, 0.0f, false, glm::vec3(1.0f), 2.5f);
        } else
        for (float x = -P; x < 40.0f; x += 6.0f) {
            B({ x, y0, zf - 0.3f }, { x + 0.5f, top, zf }, wood, false);
            B({ x + 0.5f, y0 + 4.6f, zf - 0.12f }, { x + 6.0f, top - 0.6f, zf }, plaster, false);
            if (U(0, 1) < 0.6f) B({ x + 1.6f, y0 + 1.2f, zf - 0.15f }, { x + 4.6f, y0 + 3.8f, zf }, warm, false);
            B({ x + 2.9f, top - 2.4f, zf - 2.6f }, { x + 3.5f, top - 1.6f, zf - 2.0f }, red, false);
        }
        if (!mBay) {
            B({ -P, top - 0.5f, zf - 3.0f }, { 41, top - 0.1f, zf }, roofTile, false);       // 처마 3m
            B({ -P, top - 0.65f, zf - 3.05f }, { 41, top - 0.45f, zf - 2.9f }, gold, false);
        }
        for (float x : { -18.0f, 4.0f, 26.0f }) localLights.push_back({ { x, top - 3.0f, zf - 3.5f }, glm::vec3(1.0f, 0.62f, 0.28f) * 2.2f, 16.0f });
        // 계단: 아래 단(윗면 top-7.5)에서 이 단으로, 앞면에 붙어 x 방향
        bool east = k % 2 == 0;
        stairs({ east ? -26.0f : 34.0f, top - 7.5f, zf - 1.1f }, { east ? 1.0f : -1.0f, 0, 0 }, 15, 0.5f, 0.8f, 2.2f, stone);
    }
    // 강변길 (y -60, z -68..-80) + 강 (z < -80) + 건너편 강둑
    B({ -E, GY, -80 }, { E, GY + 0.2f, -68 }, asphalt);
    B({ -E, GY, -E }, { E, GY + 0.1f, -80 }, water, false);
    {   // 강변길 위: 차선, 차, 가로등, 강 쪽 난간 (60m 아래 땅이 작게라도 또렷이 보이게 밝은 색)
        const Material white = flat({ 0.92f, 0.92f, 0.88f }), taxi = flat({ 0.95f, 0.78f, 0.15f });
        for (float x = -E; x < E; x += 9.0f) B({ x, GY + 0.2f, -74.15f }, { x + 4.5f, GY + 0.24f, -73.85f }, white, false);
        for (float x = -E + 5; x < E - 5; x += U(18, 34)) {
            float z = U(0, 1) < 0.5f ? -71.0f : -77.0f;
            bool isTaxi = U(0, 1) < 0.4f;
            Model* cm = isTaxi ? mTaxi : mSedan;
            if (cm) continue;   // 모델이 있으면 draw() 의 달리는 차 (TRAFFIC)
            const Material& m = isTaxi ? taxi : (U(0, 1) < 0.5f ? white : red);
            B({ x, GY + 0.2f, z - 0.9f }, { x + 4.6f, GY + 1.2f, z + 0.9f }, m);
            B({ x + 1.0f, GY + 1.2f, z - 0.8f }, { x + 3.4f, GY + 1.8f, z + 0.8f }, glass);
        }
        for (float x = -E + 8; x < E; x += 20.0f) {
            B({ x - 0.12f, GY + 0.2f, -68.6f }, { x + 0.12f, GY + 8.0f, -68.36f }, steel);
            B({ x - 0.12f, GY + 7.8f, -70.4f }, { x + 0.12f, GY + 8.0f, -68.36f }, steel);
            B({ x - 0.35f, GY + 7.5f, -70.6f }, { x + 0.35f, GY + 7.8f, -69.8f }, glowM(warm, 3.0f), false);
            localLights.push_back({ { x, GY + 6.5f, -71.0f }, glm::vec3(1.0f, 0.75f, 0.45f) * 1.6f, 14.0f });
        }
        B({ -E, GY + 0.2f, -80.1f }, { E, GY + 1.2f, -79.9f }, steel);
    }
    B({ -E, GY, -E }, { E, GY + 6.0f, -128 }, rock);
    // 건너편 장베이 스카이라인 + 래플스 탑 넷 + 크리스털 (y 200)
    for (float x = -140.0f; x < 40.0f; x += U(16, 24)) {
        if (fabsf(x - BX) < 10.0f || fabsf(x - 20.0f) < 10.0f) continue;     // 모노레일 B·포털 자리
        float w = U(10, 15);
        tower(x, x + w, -146, -132, GY + 6.0f, U(60, 200), U(0, 1) < 0.5f ? glass : R(), steel);
    }
    for (int i = 0; i < 4; ++i) tower(50.0f + i * 24.0f, 66.0f + i * 24.0f, -146, -130, GY + 6.0f, 196, glass, steel);
    B({ 46, 196, -148 }, { 140, 206, -128 }, crystal);
    // 첸쓰먼식 사장교: 홍야동 중턱(y -30) 에서 강 건너로 (x 50..62), 흰 주탑 하나
    deck({ 56, -30.0f, -44 }, { 56, -30.0f, -128 }, 12.0f, 1.5f, concrete, steel, true);
    {   // 주탑: 다리 양옆 두 다리 + 가로보 셋 + 꼭대기 LED, 케이블은 다리 꼭대기에서 다리 가장자리로 부채꼴
        const float ZC = -104.0f;
        const Material pylonM = tex({ 0.8f, 0.78f, 0.74f }, TEX_CONCRETE, 4.0f);
        for (float lx : { 48.5f, 62.0f }) {
            B({ lx, GY, ZC - 2.0f }, { lx + 1.5f, 46.0f, ZC + 2.0f }, pylonM);
            B({ lx + 0.55f, 0.0f, ZC + 2.0f }, { lx + 0.95f, 46.0f, ZC + 2.1f }, glowM(Material{ { 0.3f, 0.9f, 1.0f }, 0, 1, 0, PAT_PLAIN }, 2.0f), false);
            B({ lx + 0.55f, 0.0f, ZC - 2.1f }, { lx + 0.95f, 46.0f, ZC - 2.0f }, glowM(Material{ { 0.3f, 0.9f, 1.0f }, 0, 1, 0, PAT_PLAIN }, 2.0f), false);
            float cx = lx + 0.75f, ex = lx < 56.0f ? 50.2f : 61.8f;
            for (int i = 1; i <= 5; ++i)
                for (float sd : { -1.0f, 1.0f }) rod({ cx, 44.0f - i * 2.2f, ZC + sd * 1.5f }, { ex, -29.9f, ZC + sd * i * 9.5f }, 0.16f, steel);
        }
        for (float y : { -33.5f, 18.0f, 42.0f }) B({ 48.5f, y, ZC - 1.5f }, { 63.5f, y + 2.5f, ZC + 1.5f }, pylonM);
        localLights.push_back({ { 56.0f, 47.0f, ZC }, glm::vec3(0.3f, 0.9f, 1.0f) * 1.5f, 20.0f });
    }
    // 케이블카: 광장 동쪽 탑 꼭대기 쪽(y 50) → 강 건너 (x 80)
    if (mStation) {
        put(mStation, { 80, 43.5f, 13 }, FRONT_YAW_STATION + PI, true, glm::vec3(1.3f));
        put(mStation, { 80, 43.5f, -135 }, FRONT_YAW_STATION, true, glm::vec3(1.3f));
    } else {
        B({ 74, 44, 8 }, { 86, 52, 18 }, steel);
        B({ 74, 44, -140 }, { 86, 52, -130 }, steel);
    }
    for (float dx : { -1.2f, 1.2f }) B({ 80 + dx - 0.1f, 50.9f, -130 }, { 80 + dx + 0.1f, 51.1f, 8 }, steel, false);

    // ================= 서: 리쯔바 동 (x -60..-36, y -60..40, 모노레일 A 굴) + 계단식 언덕 동네 =================
    tower(-60, -36, -14, 14, GY, 40, whiteTile, concrete, holeX(AZ, AY - 4.0f, AY + 8.0f, 4.0f));
    tower(-64, -40, -56, -22, GY, 120, R(), concrete);
    tower(-60, -36, 22, 50, GY, 170, glass, steel);
    // 언덕: 서쪽으로 갈수록 높은 단 셋 (모노레일 A 자리 z -6..6 은 비움), 그 위에 주거 탑
    const float HX[3] = { -70, -95, -120 }, HT[3] = { -30, 0, 30 };
    Material hillM = resi[0];        // 언덕 단 옆면: 비탈을 덮은 낮은 집들 벽 (창, room_11.frag 무늬 20)
    hillM.pattern = 20;
    for (int i = 0; i < 3; ++i)
        for (float s : { -1.0f, 1.0f }) {
            B({ -E, GY, s * 6.0f }, { HX[i], HT[i], s * 80.0f }, hillM);
            for (float z = 10.0f; z < 76.0f; z += U(14, 20)) {
                float x0 = HX[i] - U(18, 22), zz = s * z;
                tower(x0, x0 + 12.0f, std::min(zz, zz + s * 12.0f), std::max(zz, zz + s * 12.0f), HT[i], HT[i] + U(30, 110), R(), concrete);
            }
        }
    // 스바티 계단: 광장 북서 모서리(y 0)에서 강변길(y -60)로, z 방향
    stairs({ -35, GY, -64 }, { 0, 0, 1 }, 120, 0.5f, 0.27f, 6.0f, stone);

    // ================= 동: 광장에 붙은 탑 (광장 = 중간 층) + 뒤 탑 =================
    tower(50, 72, -44, -14, GY, 160, glass, steel);      // 광장과 18m 떨어뜨려 그 사이로 아래 겹이 보이게
    tower(50, 72, 14, 40, GY, 200, R(), concrete);
    for (float z : { -28.0f, 26.0f }) deck({ P, 0, z }, { 50, 0, z }, 6.0f, 0.6f, paving, steel, true);
    tower(100, 134, -60, -20, GY, 180, R(), concrete);
    tower(100, 140, 10, 44, GY, 150, glass, steel, holeX(AZ, AY - 4.0f, AY + 8.0f));
    tower(108, 140, -110, -76, GY, 120, R(), concrete);

    // ================= 남: 초고층 숲 (z 60 ~), 광장에서 스카이브리지 =================
    tower(-70, -40, 64, 100, GY, 150, R(), concrete);
    tower(-34, -6, 64, 96, GY, 210, glass, steel, holeZ(BX, BY - 4.0f, BY + 8.0f));
    tower(6, 34, 64, 100, GY, 190, glass, steel, holeZ(24, 12, 26, 8));     // H4 가 뚫고 지나간다
    for (int t = 0; t < 3; ++t) B({ 8.0f + t * 3.0f, 190 + t * 9.0f, 66.0f + t * 3.0f }, { 32.0f - t * 3.0f, 199 + t * 9.0f, 98.0f - t * 3.0f }, gold);   // 금빛 왕관
    tower(36, 58, 70, 110, GY, 170, R(), concrete);
    tower(100, 140, 60, 100, GY, 190, glass, steel);
    for (float x = -140.0f; x < 40.0f; x += U(26, 34)) {
        float w = U(16, 22);
        if ((x < BX + 6.0f && x + w > BX - 6.0f) || (x < 34.0f && x + w > 14.0f)) continue;     // 모노레일 B·H4 자리
        tower(x, x + w, 112, 146, GY, U(90, 220), U(0, 1) < 0.5f ? glass : R(), steel);
    }
    // ================= 네온 골목 (광장 남쪽 → 남쪽 탑, z 32..64): 다리 위 폭 12m 골목, 양쪽 3~5층 상가에 간판이 빽빽하게 =================
    //   충칭 번화가 사진처럼 눈높이에서 양쪽 벽이 간판으로 덮이고, 머리 위로 가로지르는 간판·등 줄. 난수는 따로 (다른 배치 순서를 안 바꾸게)
    {
        std::mt19937 ar(424242u);
        auto A = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(ar); };
        const float XW = -26.0f, XL = -18.0f, XR = -6.0f, XE = 2.0f, Z0 = 33.0f, Z1 = 60.0f;
        B({ XW, -1.5f, P }, { XE, 0.0f, 64 }, paving);                    // 골목 바닥 (다리)
        for (float x : { XW + 1.0f, XE - 1.0f }) for (float z : { 35.0f, 61.0f }) B({ x - 1.0f, GY, z - 1.0f }, { x + 1.0f, -1.5f, z + 1.0f }, concrete);   // 다리 기둥 (H2 를 비켜서)
        const Material walls[3] = { tex({ 0.52f, 0.46f, 0.42f }, TEX_TILE, 2.0f), tex({ 0.40f, 0.42f, 0.44f }, TEX_CONCRETE, 4.0f), tex({ 0.55f, 0.50f, 0.40f }, TEX_PANEL, 4.0f) };
        for (int side = 0; side < 2; ++side) {
            float x0 = side ? XR : XW, x1 = side ? XE : XL;
            for (float z = Z0; z < Z1 - 0.5f;) {
                float len = std::min(A(5.5f, 8.0f), Z1 - z), h = A(16.0f, 22.0f);
                Material w = walls[(int)A(0, 2.99f)];
                w.pattern = 20;
                B({ x0, 0, z }, { x1, h, z + len }, w);
                B({ x0 - 0.3f, h, z - 0.1f }, { x1 + 0.3f, h + 0.6f, z + len + 0.1f }, concrete);         // 옥상 난간 턱
                for (int k = 0; k < 2; ++k) {                                                              // 옥상 물탱크·실외기
                    float cx = A(x0 + 1.0f, x1 - 2.0f), cz = A(z + 0.5f, z + len - 2.0f);
                    B({ cx, h + 0.6f, cz }, { cx + A(1.0f, 2.2f), h + A(1.2f, 2.6f), cz + A(1.0f, 2.0f) }, k ? steel : walls[1]);
                }
                z += len;
            }
            // 골목 쪽 벽: 가게·판 간판·칼날 간판·광고판·차양 (광장 둘레 탑과 같은 생성기)
            neonFacade(Facade{ true, side ? XR : XL, side ? -1.0f : 1.0f, Z0, Z1, 0.0f, 16.0f, {} });
        }
        // 머리 위: 입구 패루 간판, 가로지르는 간판, 등 줄
        B({ XL, 9.0f, Z0 + 0.2f }, { XR, 11.4f, Z0 + 0.7f }, signM(NEON[3], 1, 2.6f), false);
        localLights.push_back({ { -12.0f, 8.5f, Z0 + 2.0f }, NEON[3] * 1.4f, 16.0f });
        for (float z : { 41.0f, 49.5f, 56.0f }) {
            glm::vec3 c = NEON[(int)A(0, 7.99f)];
            float y = A(8.5f, 11.0f), w = A(4.0f, 7.0f), x = A(XL + 0.5f, XR - 0.5f - w);
            B({ x, y, z - 0.2f }, { x + w, y + A(1.4f, 2.2f), z + 0.2f }, signM(c, (int)A(0, 2.99f), A(2.2f, 2.8f)), false);
            rod({ XL, y + 2.6f, z }, { x, y + 1.5f, z }, 0.05f, steel);
            rod({ XR, y + 2.6f, z }, { x + w, y + 1.5f, z }, 0.05f, steel);
            localLights.push_back({ { x + w * 0.5f, y - 1.0f, z }, c * 1.0f, 12.0f });
        }
        const Material bulbM{ { 1.0f, 0.75f, 0.4f }, 0.0f, 1.0f, 3.0f, PAT_PLAIN };
        for (int i = 0; i < 7; ++i) {           // 등 줄: 양쪽 벽 사이 비스듬히, 1.2m 마다 전구
            float za = Z0 + 2.0f + i * 3.8f, zb = za + A(-2.0f, 2.0f), ya = A(6.5f, 8.0f), yb = A(6.5f, 8.0f);
            glm::vec3 a(XL, ya, za), b(XR, yb, zb);
            rod(a, b, 0.03f, steel);
            for (float t = 0.08f; t < 0.95f; t += 0.1f) {
                glm::vec3 p = glm::mix(a, b, t) - glm::vec3(0, 0.45f * sinf(t * PI), 0);
                B(p - glm::vec3(0.1f), p + glm::vec3(0.1f), (i % 3 == 1) ? Material{ NEON[(int)A(0, 7.99f)], 0, 1, 3.0f, PAT_PLAIN } : bulbM, false);
            }
        }
    }
    deck({ 20, 0, P }, { 20, 0, 64 }, 5.0f, 0.6f, paving, steel, true);

    // ================= 아래 겹: 모노레일 A·C, 고가 H1·H2, 램프 =================
    monorail({ -E, AY, AZ }, { E, AY, AZ }, concrete);
    for (float x : { -138.0f, 70.0f, 110.0f, 146.0f }) {
        B({ x - 0.9f, GY, AZ - 0.9f }, { x + 0.9f, AY - 2.6f, AZ + 0.9f }, concrete);
        B({ x - 0.9f, AY - 2.6f, AZ - 2.5f }, { x + 0.9f, AY - 1.6f, AZ + 2.5f }, concrete);
    }
    monorail({ -E, -36, -66 }, { E, -36, -66 }, concrete);      // C: 홍야동 정면 바로 앞, 전망대 격자 밑
    for (float x = -130.0f; x < E; x += 30.0f) B({ x - 0.8f, GY, -66.8f }, { x + 0.8f, -37.6f, -65.2f }, concrete);
    deck({ 85, -40, -128 }, { 85, -40, E }, 14.0f, 1.5f, asphalt, concrete);        // H1 (z 방향, 강 위 다리)
    for (float z = -110.0f; z < E; z += 30.0f) B({ 83, GY, z - 2 }, { 87, -41.5f, z + 2 }, concrete);
    deck({ -E, -10, 50 }, { E, -10, 50 }, 14.0f, 1.5f, asphalt, concrete);          // H2 (x 방향, 광장 남쪽 밑)
    for (float x = -130.0f; x < E; x += 30.0f) if (fabsf(x - 85.0f) > 8.0f) B({ x - 2, GY, 48 }, { x + 2, -11.5f, 52 }, concrete);
    for (int i = 0; i < 30; ++i) {      // 램프: H2(y -10) 에서 남쪽으로 내려가 H1(y -40) 에 붙는다 (x 64..76)
        float z = 57.0f + i * 2.0f, y = -10.0f - i * 1.0f;
        B({ 64, y - 1.5f, z }, { 76, y, z + 2.0f }, asphalt);
        if (i % 6 == 3) B({ 69, GY, z }, { 71, y - 1.5f, z + 2.0f }, concrete);
    }
    deck({ 76, -40, 117 }, { 78, -40, 117 }, 12.0f, 1.5f, asphalt, concrete);

    // ================= 위 겹: 모노레일 B (y 30, z 방향, 광장 위), 고가 H3 (y 55), 탑 사이 스카이워크 =================
    monorail({ BX, BY, -E }, { BX, BY, E }, concrete);
    {   // 모노레일 B 승강장: 광장 북서쪽 승강기(움직이는 것 id 5)로 올라가 열차 지붕 높이 판에 선다. 열차가 지나가면 지붕으로 걸어 탄다
        const Material neonC = glowM(Material{ { 0.3f, 0.9f, 1.0f }, 0, 1, 0, PAT_PLAIN }, 2.0f);
        // 승강로: 네 기둥 + 네온 줄 + 띠 (sides 비트: 1 서 2 동 4 남(-z) 8 북(+z) 에만 띠) + 지붕
        auto shaft = [&](int li, int sides) {
            const float TOPL = LIFT_TOPS[li];
            const float lx0 = LIFT_XZ[li].x - LIFT_W * 0.5f, lx1 = LIFT_XZ[li].x + LIFT_W * 0.5f, lz0 = LIFT_XZ[li].y - LIFT_W * 0.5f, lz1 = LIFT_XZ[li].y + LIFT_W * 0.5f;
            for (int k = 0; k < 4; ++k) {
                float x = k & 1 ? lx1 + 0.05f : lx0 - 0.35f, z = k & 2 ? lz1 + 0.05f : lz0 - 0.35f;
                B({ x, 0, z }, { x + 0.3f, TOPL + 4.0f, z + 0.3f }, steel);
                B({ x + 0.1f, 0.3f, z + (k & 2 ? 0.3f : -0.02f) }, { x + 0.2f, TOPL + 4.0f, z + (k & 2 ? 0.32f : 0.0f) }, neonC, false);
            }
            for (float y = 6.0f; y < TOPL + 4.0f; y += 6.0f) {
                if (sides & 1) B({ lx0 - 0.35f, y, lz0 - 0.35f }, { lx0 - 0.05f, y + 0.25f, lz1 + 0.35f }, steel, false);
                if (sides & 2) B({ lx1 + 0.05f, y, lz0 - 0.35f }, { lx1 + 0.35f, y + 0.25f, lz1 + 0.35f }, steel, false);
                if (sides & 4) B({ lx0 - 0.35f, y, lz0 - 0.35f }, { lx1 + 0.35f, y + 0.25f, lz0 - 0.05f }, steel, false);
                if (sides & 8) B({ lx0 - 0.35f, y, lz1 + 0.05f }, { lx1 + 0.35f, y + 0.25f, lz1 + 0.35f }, steel, false);
            }
            B({ lx0 - 0.4f, TOPL + 4.0f, lz0 - 0.4f }, { lx1 + 0.4f, TOPL + 4.6f, lz1 + 0.4f }, steel);
        };
        shaft(0, 1 | 4 | 8);
        shaft(1, 2 | 8);
        const float lx0 = LIFT_XZ[0].x - LIFT_W * 0.5f, lx1 = LIFT_XZ[0].x + LIFT_W * 0.5f, lz0 = LIFT_XZ[0].y - LIFT_W * 0.5f, lz1 = LIFT_XZ[0].y + LIFT_W * 0.5f;
        // 승강장: 승강기 동쪽 ~ 열차 옆 (열차 서쪽 끝 x = BX - 1.45), 남쪽으로 18m
        const float px1 = BX - 1.6f;
        B({ lx1, LIFT_TOP - 0.5f, lz0 - 1.0f }, { px1, LIFT_TOP, lz0 + 18.0f }, steel);
        B({ lx1, LIFT_TOP - 0.55f, lz0 - 1.0f }, { px1, LIFT_TOP - 0.5f, lz0 + 18.0f }, neonC, false);
        railing({ lx1, LIFT_TOP, lz1 }, { lx1, LIFT_TOP, lz0 + 18.0f });
        railing({ lx1, LIFT_TOP, lz0 - 1.0f }, { px1, LIFT_TOP, lz0 - 1.0f });
        railing({ lx1, LIFT_TOP, lz0 + 18.0f }, { px1, LIFT_TOP, lz0 + 18.0f });
        for (float z : { lz0 + 4.0f, lz0 + 12.0f }) B({ lx1 + 0.2f, LIFT_TOP - 9.0f, z - 0.2f }, { lx1 + 0.6f, LIFT_TOP - 0.5f, z + 0.2f }, steel, false);   // 승강장 받침 (승강로에서 내민 팔)
        B({ lx1 + 0.1f, LIFT_TOP + 2.2f, lz0 + 6.0f }, { lx1 + 0.35f, LIFT_TOP + 3.4f, lz0 + 11.0f }, signM(NEON[2], 1, 2.6f), false);   // 승강장 간판
        localLights.push_back({ { BX - 3.0f, LIFT_TOP + 2.5f, lz0 + 8.0f }, glm::vec3(0.3f, 0.9f, 1.0f) * 1.2f, 14.0f });
        // 케이블카 통로 (y 46.2 = 케이블카 지붕): 승강기 1 꼭대기에서 남(-z)으로 → 동쪽으로 정거장 앞까지 → 서 있는 케이블카 지붕으로 걸어 탄다
        //   z 4.5..7 은 동쪽 둥근 탑(50,14 반지름 7)을 스치고 지나간다. 케이블카는 x 77.4..82.6, z 2 ± 3.5 에 선다
        const float GT = LIFT_TOPS[1], wx0 = LIFT_XZ[1].x - LIFT_W * 0.5f, wx1 = LIFT_XZ[1].x + LIFT_W * 0.5f, wz1 = LIFT_XZ[1].y - LIFT_W * 0.5f;
        B({ wx0, GT - 0.5f, 4.5f }, { wx1, GT, wz1 }, steel);                         // 승강기 → 남쪽
        B({ wx1, GT - 0.5f, 4.5f }, { 77.2f, GT, 7.0f }, steel);                      // → 동쪽
        B({ 77.2f, GT - 0.5f, 5.6f }, { 82.8f, GT, 7.9f }, steel);                    // 케이블카 북쪽 끝 앞 발판
        B({ wx0, GT - 0.55f, 4.5f }, { 82.8f, GT - 0.5f, 7.0f }, neonC, false);
        railing({ wx0, GT, 4.5f }, { wx0, GT, wz1 });
        railing({ wx1, GT, 7.0f }, { wx1, GT, wz1 });
        railing({ wx0, GT, 4.5f }, { 77.2f, GT, 4.5f });
        railing({ wx1, GT, 7.0f }, { 77.2f, GT, 7.0f });
        for (float x = 42.0f; x < 77.0f; x += 9.0f) rod({ x, GT - 0.5f, 5.75f }, { x + 4.5f, GT + 8.0f, 5.75f }, 0.08f, steel);    // 통로 매단 줄 (위 케이블 쪽으로)
        B({ wx1 + 2.0f, GT + 2.0f, 6.9f }, { wx1 + 8.0f, GT + 3.4f, 7.1f }, signM(NEON[0], 1, 2.6f), false);   // 통로 간판
        localLights.push_back({ { 60.0f, GT + 2.5f, 5.75f }, glm::vec3(0.3f, 0.9f, 1.0f) * 1.0f, 16.0f });
        localLights.push_back({ { 79.0f, GT + 2.5f, 6.5f }, glm::vec3(1.0f, 0.75f, 0.45f) * 1.2f, 12.0f });
    }
    for (float z : { -100.0f, -60.0f, 130.0f }) {
        B({ BX - 0.9f, GY, z - 0.9f }, { BX + 0.9f, BY - 2.6f, z + 0.9f }, concrete);
        B({ BX - 2.5f, BY - 2.6f, z - 0.9f }, { BX + 2.5f, BY - 1.6f, z + 0.9f }, concrete);
    }
    deck({ -E, 55, -40 }, { E, 55, -40 }, 14.0f, 1.5f, asphalt, concrete);           // H3: 홍야동 위 (x 방향)
    B({ -82, GY, -42 }, { -78, 53.5f, -38 }, concrete);
    for (float x : { 75.5f, 82.8f }) B({ x, GY, -42 }, { x + 1.7f, 53.5f, -38 }, concrete);     // 동쪽은 케이블카가 사이로 지나가게 두 다리
    B({ 75.5f, 51.8f, -42 }, { 84.5f, 53.5f, -38 }, concrete);
    deck({ -36, 70, 36 }, { 50, 70, 36 }, 4.0f, 0.6f, glass, steel, true);                 // 서쪽 탑 → 동쪽 탑 스카이워크 (광장 남쪽 위)
    deck({ 61, 110, -14 }, { 61, 110, 14 }, 4.0f, 0.6f, glass, steel, true);               // 동쪽 두 탑 사이

    // H4: 광장 동쪽 바로 위 18m 를 지나는 낮은 고가 (x 18..30, z 방향). 발밑 모노레일 A 와 머리 위 H4 가 겹쳐 보이게
    deck({ 24, 18, -E }, { 24, 18, E }, 12.0f, 1.5f, asphalt, concrete);
    for (float z : { -100.0f, -60.0f, -20.0f, 20.0f, 130.0f }) {
        B({ 22, z < -50.0f || z > 100.0f ? GY : 0.0f, z - 2 }, { 26, 15.5f, z + 2 }, concrete);
        B({ 17, 15.5f, z - 1.2f }, { 31, 16.5f, z + 1.2f }, concrete);
    }
    for (float z = -E + 6; z < E; z += U(24, 44))      // 차
        if (U(0, 1) < 2.0f && mTaxi && mSedan) { U(0, 1); U(0, 1); }     // 달리는 차가 대신 (난수 순서는 그대로)
        else B({ z < 0 ? 20.0f : 26.0f, 18.0f, z }, { z < 0 ? 22.0f : 28.0f, 19.5f, z + 4.6f }, U(0, 1) < 0.4f ? flat({ 0.95f, 0.78f, 0.15f }) : trainM);

    // 고가 안내판 문, 버스, 탑 벽 실외기
    if (mGantry) {
        put(mGantry, { 85, -40, 40 }, 0.0f, true);
        put(mGantry, { 85, -40, -110 }, 0.0f, true);
        put(mGantry, { -60, -10, 50 }, PI * 0.5f, true);
        put(mGantry, { 24, 18, 90 }, 0.0f, true);
    }
    if (mAc)
        for (int i = 0; i < 7; ++i) {
            float y = 4.0f + U(0, 40);
            if (i < 3) put(mAc, { 49.0f, y, (i % 2 ? 1.0f : -1.0f) * U(16, 38) }, PI * 0.5f, true);         // 동쪽 탑 서쪽 면
            else if (i < 5) put(mAc, { -35.0f, y, U(-12, 12) }, -PI * 0.5f, true);                          // 리쯔바 동쪽 면
            else put(mAc, { (U(0, 1) < 0.5f ? -1.0f : 1.0f) * U(8, 30), y, 63.0f }, PI, true);                                             // 남쪽 탑 북쪽 면
        }
    // ================= 둥근 탑 모서리: 광장 쪽 탑 귀퉁이에 원통 (유리 띠 창 + 세로 LED 줄 + 층마다 LED 고리) =================
    {
        struct Drum { glm::vec2 c; float r, top; int led; };
        const Drum DRUMS[] = { { { 50, 14 }, 7.0f, 72.0f, 1 }, { { 50, -14 }, 6.0f, 58.0f, 0 }, { { -36, 22 }, 6.5f, 84.0f, 7 }, { { 6, 64 }, 7.0f, 66.0f, 2 } };
        for (const Drum& d : DRUMS) {
            Material m{ { 0.16f, 0.14f, 0.18f }, 0.7f, 64.0f, 0.0f, 23, -1, (float)d.led };
            drum(d.c, d.r, GY, d.top, m);
            Material ring{ NEON[d.led], 0, 1, 2.2f, PAT_PLAIN };
            for (float y = 12.0f; y < d.top; y += 24.0f) drum(d.c, d.r + 0.25f, y, y + 0.35f, ring);
            drum(d.c, d.r + 0.4f, d.top, d.top + 0.6f, ring);
            drum(d.c, d.r * 0.6f, d.top, d.top + 5.0f, Material{ { 0.12f, 0.12f, 0.14f }, 0.4f, 32, 0, PAT_PLAIN });
            localLights.push_back({ { d.c.x, d.top + 2.0f, d.c.y }, NEON[d.led] * 1.5f, 20.0f });
        }
    }
    // ================= 광장 쪽 탑 벽: 충칭 번화가 네온 (해방비 거리 사진 느낌) =================
    for (const Facade& f : FACADES) neonFacade(f);
    for (float x : { -20.0f, 0.0f, 20.0f }) for (float z : { -18.0f, 18.0f }) localLights.push_back({ { x, 7.0f, z }, glm::vec3(1.0f, 0.8f, 0.55f) * 3.0f, 24.0f });
    localLights.push_back({ { -13.0f, 4.0f, 13.0f }, glm::vec3(1.0f, 0.92f, 0.8f) * 2.5f, 30.0f });     // 해방비를 아래에서 비춤
    localLights.push_back({ { 16.0f, 4.0f, OZ + 4.0f }, glm::vec3(1.0f, 0.5f, 0.25f) * 1.8f, 14.0f }); // 전망대 정자
    for (float z : { 13.0f, -135.0f }) localLights.push_back({ { 80.0f, 47.0f, z }, glm::vec3(0.8f, 0.9f, 1.0f) * 1.6f, 18.0f });   // 케이블카 역
    clearPaths();
}

}  // namespace r11

REGISTER_ROOM(RoomDef{ 11, "CHONGQING", "rooms/room_11.frag", r11::build, r11::update, r11::draw, STYLE_REAL, r11::PORTALS, "rooms/room_11_post.glsl" });
