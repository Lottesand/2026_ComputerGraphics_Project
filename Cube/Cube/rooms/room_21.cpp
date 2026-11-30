// 21번 칸: 진격의 거인 거목숲 — 입체기동(줄 타기) 전용 방
// 거목 20그루(굵기 6~14m)가 바닥에서 천장까지. 줄기마다 가지가 여러 높이로 뻗고, 조사병단 나무 발판(24·42·66·90·114·138m)이 둘러 있다.
// 바닥: 뿌리(엄폐), 쓰러진 통나무, 바위, 보급 상자. 중간: 발판 사이 밧줄 다리, 가운데 양옆 계단 망루 2개(0→24, 0→42) 로 걸어 오름.
// 위: 잎 덮개(천장 가까이), 늘어진 덩굴, 높은 발판. 어디서든 줄 걸 데가 25m 안에 있다.
#include "blockout.h"

namespace r21 {

static std::mt19937 rng;
static float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 벽 4면·천장 가운데 포털 자리와 겹치는 상자인지 (큰 상자는 가운데만 보면 포털을 덮을 수 있어서)
static bool hitsPortal(glm::vec3 c, glm::vec3 s) {
    glm::vec3 lo = c - s * 0.5f, hi = c + s * 0.5f;
    const float H = bo::H, m = 1.0f;
    auto over = [&](glm::vec3 a, glm::vec3 b) { return lo.x < b.x && hi.x > a.x && lo.y < b.y && hi.y > a.y && lo.z < b.z && hi.z > a.z; };
    return over({ H - 14, H - 7 - m, -7 - m }, { H + 1, H + 7 + m, 7 + m }) || over({ -H - 1, H - 7 - m, -7 - m }, { -H + 14, H + 7 + m, 7 + m }) ||
           over({ -7 - m, H - 7 - m, H - 14 }, { 7 + m, H + 7 + m, H + 1 }) || over({ -7 - m, H - 7 - m, -H - 1 }, { 7 + m, H + 7 + m, -H + 14 }) ||
           over({ -10, bo::TOP - 16, -10 }, { 10, bo::TOP + 1, 10 });
}
static void B(glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) {
    if (!hitsPortal(c, s)) bo::box(c, s, m, solid);
}

// 지그재그 계단탑: (x, z) 에서 x 방향으로 오가며 y0 → y0 + 6*flights. 줄마다 6m (0.5m × 12칸), 끝마다 계단참
static void stairTower(float x, float z, float y0, int flights, const Material& st, const Material& post) {
    float y = y0;
    for (int k = 0; k < flights; ++k) {
        float dir = (k % 2 == 0) ? 1.0f : -1.0f;
        float sx = x - dir * 4.8f;
        bo::stairs({ sx, y, z + (k % 2 == 0 ? -1.6f : 1.6f) }, { dir, 0, 0 }, 12, 0.5f, 0.8f, 3.0f, st);
        y += 6.0f;
        bo::slab(x + dir * 6.4f, z, y, 3.2f, 6.4f, st, 0.6f);
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) bo::column(x + sx * 8.2f, z + sz * 3.4f, y0, y + 3.0f, 0.6f, post);
    bo::slab(x, z, y + 3.6f, 18.0f, 8.0f, post, 0.6f);   // 망루 지붕
}

const int NL = 6;
const float LEVELS[NL] = { 24, 42, 66, 90, 114, 138 };
struct Trunk { float x, z, w; bool lv[NL]; bool on; };

static void build() {
    rng.seed(21021u);
    bo::shell({ 0.22f, 0.30f, 0.20f }, { 0.28f, 0.23f, 0.16f });

    Material bark = bo::mat({ 0.34f, 0.25f, 0.18f }, TEX_CONCRETE, 8.0f);
    Material barkL = bo::mat({ 0.42f, 0.32f, 0.22f }, TEX_CONCRETE, 8.0f);
    Material moss = bo::mat({ 0.30f, 0.40f, 0.18f }, TEX_CONCRETE, 6.0f);
    Material leaves = bo::mat({ 0.20f, 0.38f, 0.16f }, TEX_CONCRETE, 10.0f, 0.05f, 4.0f);
    Material leavesL = bo::mat({ 0.28f, 0.46f, 0.20f }, TEX_CONCRETE, 10.0f, 0.05f, 4.0f);
    Material planks = bo::mat({ 0.62f, 0.48f, 0.32f }, TEX_PANEL, 3.0f);
    Material planksD = bo::mat({ 0.45f, 0.34f, 0.22f }, TEX_PANEL, 3.0f);
    Material rope = bo::mat({ 0.70f, 0.60f, 0.42f }, -1);
    Material rock = bo::mat({ 0.45f, 0.45f, 0.42f }, TEX_CONCRETE, 5.0f);
    Material crate = bo::mat({ 0.55f, 0.42f, 0.28f }, TEX_CRATE, 1.5f);
    Material lamp = bo::glow({ 1.0f, 0.75f, 0.40f }, 2.5f);

    // ---------- 거목 배치: 5×5 격자에서 가운데와 (0,±24),(±24,0) 를 뺀 20 자리 ----------
    const float G[5] = { -62, -24, 0, 24, 62 };
    Trunk T[5][5];
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            Trunk& t = T[i][j];
            t.on = !((i == 2 && j != 0 && j != 4) || (j == 2 && i != 0 && i != 4));
            bool mid = (i == 2 || j == 2);
            t.x = G[i] + (mid ? 0.0f : rf(-3, 3));
            t.z = G[j] + (mid ? 0.0f : rf(-3, 3));
            t.w = mid ? rf(6, 8) : rf(8, 14);
            for (int l = 0; l < NL; ++l) t.lv[l] = l < 2 || rf(0, 1) < 0.7f;
        }

    // 계단 망루 자리 (뿌리·통나무가 막지 않게)
    const float s1z = T[1][1].z, s2z = T[1][3].z;
    auto inTower = [&](glm::vec3 c, glm::vec3 s) {
        for (float tz : { s1z, s2z })
            if (fabsf(c.x) - s.x * 0.5f < 10.0f && fabsf(c.z - tz) - s.z * 0.5f < 5.0f) return true;
        return false;
    };

    int lanterns = 0;
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            const Trunk& t = T[i][j];
            if (!t.on) continue;
            // 밑동 + 줄기 (구간마다 굵기·중심 조금씩 달리)
            B({ t.x, 2.0f, t.z }, { t.w + 5, 4, t.w + 5 }, barkL);
            B({ t.x, 6.5f, t.z }, { t.w + 2.5f, 5, t.w + 2.5f }, bark);
            float y = 9.0f;
            for (int k = 0; k < 4; ++k) {
                float y1 = k == 3 ? bo::TOP : y + rf(35, 50), ww = t.w - k * 0.5f;
                B({ t.x + rf(-0.5f, 0.5f), (y + y1) * 0.5f, t.z + rf(-0.5f, 0.5f) }, { ww, y1 - y, ww }, k % 2 ? bark : barkL);
                y = y1;
            }
            B({ t.x, 22.0f, t.z }, { t.w + 0.6f, 6, t.w * 0.4f }, moss);   // 이끼 띠
            // 뿌리 3방향 (2토막: 굵은 뿌리 + 끝)
            int skipRoot = (int)(rng() % 4);
            for (int d = 0; d < 4; ++d) {
                if (d == skipRoot) continue;
                glm::vec3 dir = d == 0 ? glm::vec3(1, 0, 0) : d == 1 ? glm::vec3(-1, 0, 0) : d == 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1);
                glm::vec3 side = glm::vec3(fabsf(dir.z), 0, fabsf(dir.x));
                float len = rf(6, 12), h = rf(1.6f, 3.0f), wd = rf(2.0f, 3.5f), off = rf(-t.w * 0.3f, t.w * 0.3f);
                glm::vec3 c0 = glm::vec3(t.x, 0, t.z) + dir * (t.w * 0.5f + 2.5f + len * 0.5f) + side * off;
                glm::vec3 s0 = glm::abs(dir) * len + side * wd + glm::vec3(0, h, 0);
                glm::vec3 c1 = c0 + dir * (len * 0.5f + 2.5f);
                glm::vec3 s1 = glm::abs(dir) * 5.0f + side * (wd * 0.6f) + glm::vec3(0, h * 0.5f, 0);
                if (!inTower(c0 + glm::vec3(0, h * 0.5f, 0), s0)) B(c0 + glm::vec3(0, h * 0.5f, 0), s0, bark);
                if (!inTower(c1 + glm::vec3(0, h * 0.25f, 0), s1)) B(c1 + glm::vec3(0, h * 0.25f, 0), s1, barkL);
            }
            // 가지: 여러 높이로 4방향 아무 데나 (끝이 벽에 닿지 않게)
            int nb = (int)rf(5, 8);
            for (int b = 0; b < nb; ++b) {
                int d = (int)(rng() % 4);
                glm::vec3 dir = d == 0 ? glm::vec3(1, 0, 0) : d == 1 ? glm::vec3(-1, 0, 0) : d == 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1);
                float along = glm::dot(glm::vec3(t.x, 0, t.z), dir) + t.w * 0.5f;
                float len = std::min(rf(10, 22), 84.0f - along);
                if (len < 4.0f) continue;
                float by = rf(14, 160), th = rf(2.0f, 3.0f);
                glm::vec3 c = glm::vec3(t.x, by, t.z) + dir * (t.w * 0.5f + len * 0.5f);
                glm::vec3 s = glm::abs(dir) * len + glm::vec3(fabsf(dir.z), 0, fabsf(dir.x)) * (th + 0.8f) + glm::vec3(0, th, 0);
                B(c, s, bark);
                B(c + dir * (len * 0.5f - 1.5f) + glm::vec3(0, th * 0.5f + 2.0f, 0), { 2.0f, 4.0f, 2.0f }, barkL);       // 위로 꺾인 끝
                B(c + dir * (len * 0.5f - 1.5f) + glm::vec3(0, th * 0.5f + 5.0f, 0), { 6.0f, 2.5f, 6.0f }, leavesL);   // 잎 뭉치
            }
            // 조사병단 발판: 줄기를 두른 판 + 아래 버팀대 + 몇 곳엔 등불·상자
            for (int l = 0; l < NL; ++l) {
                if (!t.lv[l]) continue;
                float top = LEVELS[l], pw = t.w + 9.0f;
                bo::slab(t.x, t.z, top, pw, pw, planks, 0.6f);
                for (int sx = -1; sx <= 1; sx += 2)
                    bo::box({ t.x + sx * (pw * 0.5f - 0.6f), top - 2.1f, t.z + sx * (pw * 0.5f - 0.6f) }, { 0.4f, 3.0f, 0.4f }, planksD);
                if (rng() % 3 == 0) bo::box({ t.x + pw * 0.5f - 1.5f, top + 0.6f, t.z - pw * 0.5f + 1.5f }, { 1.2f, 1.2f, 1.2f }, crate);
                if (l < 2 && lanterns < 12 && rng() % 2 == 0) {
                    bo::box({ t.x - pw * 0.5f + 1.0f, top + 0.5f, t.z + pw * 0.5f - 1.0f }, { 0.6f, 1.0f, 0.6f }, lamp);
                    bo::light({ t.x - pw * 0.5f + 1.0f, top + 2.0f, t.z + pw * 0.5f - 1.0f }, { 1.1f, 0.8f, 0.45f }, 20.0f);
                    ++lanterns;
                }
            }
            // 잎 덮개 (천장 아래 140~172m)
            int nc = (int)rf(4, 7);
            for (int c = 0; c < nc; ++c) {
                glm::vec3 cc = { t.x + rf(-14, 14), rf(146, 168), t.z + rf(-14, 14) };
                glm::vec3 cs = { rf(14, 26), rf(5, 10), rf(14, 26) };
                cc.x = glm::clamp(cc.x, -88.0f + cs.x * 0.5f, 88.0f - cs.x * 0.5f);
                cc.z = glm::clamp(cc.z, -88.0f + cs.z * 0.5f, 88.0f - cs.z * 0.5f);
                cc.y = std::min(cc.y, bo::TOP - cs.y * 0.5f - 0.5f);
                B(cc, cs, c % 2 ? leaves : leavesL);
            }
            // 늘어진 덩굴 (덮개에서 아래로)
            for (int v = 0; v < 2; ++v) {
                float vx = t.x + rf(-12, 12), vz = t.z + rf(-12, 12), len = rf(20, 50);
                B({ vx, 146.0f - len * 0.5f, vz }, { 0.4f, len, 0.4f }, moss);
            }
        }

    // ---------- 밧줄 다리: 이웃 거목 사이 (같은 높이 발판끼리) ----------
    auto rowBridge = [&](const Trunk& a, const Trunk& b, bool alongX, int minLevel) {
        int made = 0;
        for (int tries = 0; tries < 6 && made < 2; ++tries) {
            int l = minLevel + (int)(rng() % (NL - minLevel));
            if (!a.lv[l] || !b.lv[l]) continue;
            float y = LEVELS[l];
            if (alongX) {
                float z = (a.z + b.z) * 0.5f;
                bo::bridge({ a.x + (a.w + 9) * 0.5f - 1.0f, y, z }, { b.x - (b.w + 9) * 0.5f + 1.0f, y, z }, 2.2f, planks, 1.1f, &rope);
            } else {
                float x = (a.x + b.x) * 0.5f;
                bo::bridge({ x, y, a.z + (a.w + 9) * 0.5f - 1.0f }, { x, y, b.z - (b.w + 9) * 0.5f + 1.0f }, 2.2f, planks, 1.1f, &rope);
            }
            ++made;
        }
    };
    for (int j = 0; j < 5; ++j) {
        int prev = -1;
        for (int i = 0; i < 5; ++i) {
            if (!T[i][j].on) continue;
            if (prev >= 0 && G[i] - G[prev] < 50) rowBridge(T[prev][j], T[i][j], true, (j == 1 || j == 3) && prev == 1 ? 2 : 0);
            prev = i;
        }
    }
    for (int i = 0; i < 5; ++i) {
        int prev = -1;
        for (int j = 0; j < 5; ++j) {
            if (!T[i][j].on) continue;
            if (prev >= 0 && G[j] - G[prev] < 50) rowBridge(T[i][prev], T[i][j], false, 0);
            prev = j;
        }
    }

    // ---------- 걸어 오르는 길: 계단 망루 2개 ----------
    // S1 (0, s1z): 0 → 24, 마지막 참 -x (x -8) → 거목 T[1][1] 24m 발판
    stairTower(0, s1z, 0.0f, 4, planks, planksD);
    bo::bridge({ -7.5f, 24, s1z }, { T[1][1].x + (T[1][1].w + 9) * 0.5f - 1.0f, 24, s1z }, 2.5f, planks, 1.1f, &rope);
    // S2 (0, s2z): 0 → 42. 24m 참 (-x) → T[1][3], 42m 참 (+x) → T[3][3]
    stairTower(0, s2z, 0.0f, 7, planks, planksD);
    bo::bridge({ -7.5f, 24, s2z }, { T[1][3].x + (T[1][3].w + 9) * 0.5f - 1.0f, 24, s2z }, 2.5f, planks, 1.1f, &rope);
    bo::bridge({ 7.5f, 42, s2z }, { T[3][3].x - (T[3][3].w + 9) * 0.5f + 1.0f, 42, s2z }, 2.5f, planks, 1.1f, &rope);

    // ---------- 바닥: 쓰러진 통나무, 바위, 보급 상자, 고사리 ----------
    for (int i = 0; i < 9; ++i) {
        float x = rf(-80, 80), z = rf(-80, 80), len = rf(18, 30), d = rf(2.5f, 4.0f);
        bool ax = rng() % 2 == 0;
        glm::vec3 s = ax ? glm::vec3(len, d, d) : glm::vec3(d, d, len);
        glm::vec3 c = { x, d * 0.5f, z };
        if ((fabsf(x) < 30 && fabsf(z) < 30) || inTower(c, s)) continue;
        c.x = glm::clamp(c.x, -88.0f + s.x * 0.5f, 88.0f - s.x * 0.5f);
        c.z = glm::clamp(c.z, -88.0f + s.z * 0.5f, 88.0f - s.z * 0.5f);
        B(c, s, barkL);
        B(c + glm::vec3(0, d * 0.5f + 0.3f, 0), ax ? glm::vec3(len * 0.6f, 0.6f, d * 0.6f) : glm::vec3(d * 0.6f, 0.6f, len * 0.6f), moss);
    }
    for (int i = 0; i < 22; ++i) {
        float x = rf(-84, 84), z = rf(-84, 84), s = rf(1.0f, 4.0f);
        glm::vec3 c = { x, s * 0.4f, z }, sz = { s * 1.3f, s * 0.8f, s };
        if ((fabsf(x) < 10 && fabsf(z) < 10) || inTower(c, sz)) continue;
        B(c, sz, rock);
    }
    for (int i = 0; i < 40; ++i) {
        float x = rf(-86, 86), z = rf(-86, 86);
        if (fabsf(x) < 27 && fabsf(z) < 27) continue;
        bo::box({ x, 0.5f, z }, { rf(1.0f, 2.5f), 1.0f, rf(1.0f, 2.5f) }, leavesL, false);
    }
    // 싸움터 안: 보급 상자 더미와 나무 방책 (가운데는 비움)
    const glm::vec2 cover[] = { { -16, -6 }, { 15, 8 }, { -12, 12 }, { 18, -12 }, { 2, -14 }, { -4, 15 } };
    for (int i = 0; i < 6; ++i) {
        glm::vec2 p = cover[i];
        if (i % 2 == 0) {
            bo::box({ p.x, 0.6f, p.y }, glm::vec3(1.2f), crate);
            bo::box({ p.x + 1.3f, 0.6f, p.y + 0.2f }, glm::vec3(1.2f), crate);
            bo::box({ p.x + 0.6f, 1.8f, p.y + 0.1f }, glm::vec3(1.2f), crate);
        } else {
            bo::box({ p.x, 1.0f, p.y }, (i % 4 == 1) ? glm::vec3(5, 2, 0.5f) : glm::vec3(0.5f, 2, 5), planksD);
        }
    }

    // ---------- 빛 ----------
    for (const glm::vec3& p : { glm::vec3(-40, 150, -40), glm::vec3(40, 150, 40), glm::vec3(40, 150, -40), glm::vec3(-40, 150, 40) })
        bo::light(p, { 0.9f, 1.0f, 0.75f }, 60.0f);   // 잎 사이로 드는 햇빛
    for (const glm::vec3& p : { glm::vec3(0, 10, 0), glm::vec3(-50, 8, 0), glm::vec3(50, 8, 0), glm::vec3(0, 8, -50), glm::vec3(0, 8, 50),
                                glm::vec3(0, 90, 0), glm::vec3(-45, 80, -45), glm::vec3(45, 80, 45) })
        bo::light(p, { 0.75f, 0.85f, 0.6f }, 40.0f);
    bo::light({ 0, 27, s1z }, { 1.1f, 0.8f, 0.45f }, 18.0f);
    bo::light({ 0, 45, s2z }, { 1.1f, 0.8f, 0.45f }, 18.0f);
}

}  // namespace r21

REGISTER_ROOM(RoomDef{ 21, "TITAN", nullptr, r21::build, nullptr, nullptr, STYLE_REAL });
