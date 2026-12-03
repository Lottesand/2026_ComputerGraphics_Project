// 14번 칸: 오징어 게임 "그 계단" (보필 「라 무랄라 로하」 + 에셔). 회색 바닥 위에 높이가 제각각인(18~140m) 분홍·노랑·청회색·민트 탑.
// - 탑 5x5 격자(가운데 칸은 낮은 벽 광장). 북서쪽일수록 높고, 높은 탑은 중간에 한 번 들어가(테라스) 위 몸통이 가늘다.
// - 탑마다 계단: 네 면을 감아 오르는 계단(모서리 층계참) 또는 한 면에 두 줄로 지그재그 계단. 바깥쪽에 톱니 난간벽.
// - 이웃 탑 지붕끼리 공중 계단(높이 차가 크면 높은 탑 벽의 발코니·문까지). 계단은 아래가 꽉 찬 덩어리 (보필식).
// - 장식: 뾰족 지붕 문(집 모양), 튀어나온 네모 창틀, 벽등.
// - 계단 한 칸 0.5m 이하 (STEP_H 0.6). 바닥 가운데 16m 는 비움 (bo::inSpawnHole). 벽면 가운데 칸 탑은 포털 높이 아래(70m)로.
#include "blockout.h"

namespace r14 {

const float H = bo::H, CELL = 2.0f * bo::H / 5.0f, W = 3.0f;   // 계단 폭
struct Rect { float x0, z0, x1, z1; };
struct Tower { Rect lo, hi; float split, h; int c; bool alive; };
static Tower tw[5][5];

static Material M[5], MD[5], DARK, LAMP;
static std::mt19937 rng;
static float U(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 꽉 찬 계단: from 에서 dir 로 n 칸 (칸마다 run, rise). 칸은 from.y 부터 채운다. par = 난간 쪽 (+1 왼쪽, -1 오른쪽, 0 없음), 두 칸마다 톱니
static void flight(glm::vec3 from, glm::vec3 dir, int n, float run, float rise, float width, const Material& m, int par) {
    glm::vec3 side(-dir.z, 0, dir.x);
    glm::vec3 ad = glm::abs(dir), as = glm::abs(side);
    for (int t = 0; t < n; ++t) {
        float top = from.y + rise * (t + 1);
        glm::vec3 c = from + dir * (run * (t + 0.5f));
        bo::box({ c.x, (from.y + top) * 0.5f, c.z }, ad * run + as * width + glm::vec3(0, top - from.y, 0), m);
    }
    if (!par) return;
    for (int t = 0; t < n; t += 2) {
        int k = std::min(2, n - t);
        float top = from.y + rise * (t + k) + 1.1f;
        glm::vec3 c = from + dir * (run * (t + k * 0.5f)) + side * (par * (width * 0.5f - 0.15f));
        bo::box({ c.x, (from.y + top) * 0.5f, c.z }, ad * (run * k) + as * 0.3f + glm::vec3(0, top - from.y, 0), m);
    }
}
static void slabAt(float x0, float z0, float x1, float z1, float top, const Material& m) {
    bo::span({ x0, top - 1.0f, z0 }, { x1, top, z1 }, m);
}
// 집 모양 문 (벽면 p, 바깥 방향 n, 아래 높이 y)
static void door(glm::vec3 p, glm::vec3 n, float y, const Material& frame) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    auto part = [&](float w, float y0, float y1, float out, const Material& m) {
        glm::vec3 c = p + n * (out * 0.5f);
        bo::box({ c.x, y + (y0 + y1) * 0.5f, c.z }, a * w + an * out + glm::vec3(0, y1 - y0, 0), m, false);
    };
    part(3.4f, 0.0f, 4.2f, 0.4f, frame); part(2.4f, 4.2f, 5.0f, 0.4f, frame); part(1.2f, 5.0f, 5.8f, 0.4f, frame);
    part(2.2f, 0.0f, 3.8f, 0.5f, DARK);  part(1.2f, 3.8f, 4.6f, 0.5f, DARK);
    glm::vec3 l = p + n * 0.3f + a * 2.6f;   // 문 옆 벽등
    bo::box({ l.x, y + 4.6f, l.z }, glm::vec3(0.5f), LAMP, false);
}
static void window(glm::vec3 p, glm::vec3 n, float y, float s, const Material& frame, const Material& inner) {
    glm::vec3 a = glm::abs(glm::vec3(n.z, 0, n.x)), an = glm::abs(n);
    glm::vec3 c = p + n * 0.25f;
    bo::box({ c.x, y, c.z }, a * (s + 1.0f) + an * 0.5f + glm::vec3(0, s + 1.0f, 0), frame, false);
    c = p + n * 0.3f;
    bo::box({ c.x, y, c.z }, a * s + an * 0.52f + glm::vec3(0, s, 0), inner, false);
}

// 네 면 감는 계단: 몸통 r 바깥 폭 W 띠를 반시계(남 +x → 동 +z → 북 -x → 서 -z)로 y0 → y1
static void ring(const Rect& r, float y0, float y1, const Material& m) {
    float y = y0;
    slabAt(r.x0 - W, r.z0 - W, r.x0, r.z0, y0 + 0.01f, m);
    for (int f = 0; y < y1 - 0.01f; f = (f + 1) % 4) {
        glm::vec3 from, dir;
        float len;
        if (f == 0) { from = { r.x0, y, r.z0 - W * 0.5f }; dir = { 1, 0, 0 }; len = r.x1 - r.x0; }
        else if (f == 1) { from = { r.x1 + W * 0.5f, y, r.z0 }; dir = { 0, 0, 1 }; len = r.z1 - r.z0; }
        else if (f == 2) { from = { r.x1, y, r.z1 + W * 0.5f }; dir = { -1, 0, 0 }; len = r.x1 - r.x0; }
        else { from = { r.x0 - W * 0.5f, y, r.z1 }; dir = { 0, 0, -1 }; len = r.z1 - r.z0; }
        int nmax = (int)(len / 0.8f);
        int n = std::min(nmax, (int)ceilf((y1 - y) / 0.5f - 0.001f));
        float rise = n < nmax ? (y1 - y) / n : 0.5f;
        flight(from, dir, n, len / n, rise, W, m, -1);
        y += n * rise;
        glm::vec3 e = from + dir * len;   // 다음 모서리 층계참
        glm::vec3 side(-dir.z, 0, dir.x);
        glm::vec3 a = e - side * (W * 0.5f), b = e + dir * W + side * (W * 0.5f);
        slabAt(std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.x, b.x), std::max(a.z, b.z), y, m);
    }
}
// 한 면 지그재그: 몸통 r 의 n 쪽 면, 벽에서 W·2W 두 줄로 번갈아 오름, 양끝 층계참(2W)
static void zigzag(const Rect& r, glm::vec3 n, float y0, float y1, const Material& m) {
    glm::vec3 a(n.z, 0, -n.x);   // 면을 따라가는 방향
    glm::vec3 fc((r.x0 + r.x1) * 0.5f, 0, (r.z0 + r.z1) * 0.5f);
    float half = fabsf(n.x) > 0.5f ? (r.x1 - r.x0) * 0.5f : (r.z1 - r.z0) * 0.5f;
    float L = fabsf(n.x) > 0.5f ? (r.z1 - r.z0) : (r.x1 - r.x0);
    fc += n * half;   // 벽면 가운데
    auto landing = [&](float e, float y) {
        glm::vec3 c = fc + a * (e * (L * 0.5f - W * 0.5f)) + n * W;
        glm::vec3 s = glm::abs(a) * W + glm::abs(n) * (2.0f * W);
        slabAt(c.x - s.x * 0.5f, c.z - s.z * 0.5f, c.x + s.x * 0.5f, c.z + s.z * 0.5f, y, m);
    };
    float y = y0;
    landing(-1.0f, y0 + 0.01f);
    float len = L - 2.0f * W;
    for (int k = 0; y < y1 - 0.01f; ++k) {
        float o = (k % 2 == 0) ? W * 0.5f : W * 1.5f;
        glm::vec3 dir = (k % 2 == 0) ? a : -a;
        glm::vec3 from = fc + n * o - dir * (L * 0.5f - W);
        from.y = y;
        int nmax = (int)(len / 0.8f);
        int cnt = std::min(nmax, (int)ceilf((y1 - y) / 0.5f - 0.001f));
        float rise = cnt < nmax ? (y1 - y) / cnt : 0.5f;
        glm::vec3 left(-dir.z, 0, dir.x);
        flight(from, dir, cnt, len / cnt, rise, W, m, glm::dot(left, n) > 0 ? 1 : -1);
        y += cnt * rise;
        landing(k % 2 == 0 ? 1.0f : -1.0f, y);
    }
}

static void build() {
    bo::shell({ 0.93f, 0.56f, 0.64f }, { 0.34f, 0.34f, 0.37f });
    rng.seed(1414u);
    const glm::vec3 PC[5] = { { 0.93f, 0.56f, 0.64f }, { 0.86f, 0.38f, 0.50f }, { 0.92f, 0.80f, 0.47f }, { 0.38f, 0.56f, 0.68f }, { 0.55f, 0.80f, 0.66f } };
    for (int k = 0; k < 5; ++k) {
        M[k] = bo::mat(PC[k], -1, 6.0f, 0.06f, 8.0f);
        MD[k] = bo::mat(PC[k] * 0.82f, -1, 6.0f, 0.04f, 8.0f);
    }
    DARK = bo::mat({ 0.10f, 0.09f, 0.11f }, -1);
    LAMP = bo::glow({ 1.0f, 0.86f, 0.62f }, 3.0f);
    auto pickColor = [&]() { float r = U(0, 1); return r < 0.45f ? 0 : r < 0.55f ? 1 : r < 0.78f ? 2 : r < 0.92f ? 3 : 4; };

    // ---- 탑 자리·높이 ----
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            Tower& t = tw[i][j];
            t.alive = !(i == 2 && j == 2);
            if (!t.alive) continue;
            float cx = -H + CELL * (i + 0.5f) + U(-2, 2), cz = -H + CELL * (j + 0.5f) + U(-2, 2);
            float w = U(13, 18), d = U(13, 18);
            if (i == 0) cx = std::max(cx, -H + w * 0.5f + 7.0f);  // 바깥 계단 띠가 방 안에
            if (i == 4) cx = std::min(cx, H - w * 0.5f - 7.0f);
            if (j == 0) cz = std::max(cz, -H + d * 0.5f + 7.0f);
            if (j == 4) cz = std::min(cz, H - d * 0.5f - 7.0f);
            float f = 0.45f + 0.3f * ((2 - i) + (j - 2)) / 4.0f + U(-0.3f, 0.3f);
            if (std::max(std::abs(i - 2), std::abs(j - 2)) == 1) f -= 0.15f;   // 광장 둘레는 낮게 → 가운데가 우물처럼
            float h = std::clamp(18.0f + 125.0f * f, 18.0f, 140.0f);
            bool edgeMid = (i == 2 && (j == 0 || j == 4)) || (j == 2 && (i == 0 || i == 4));
            if (edgeMid) h = std::min(h, 70.0f);
            t.h = roundf(h * 2.0f) * 0.5f;
            t.lo = { cx - w * 0.5f, cz - d * 0.5f, cx + w * 0.5f, cz + d * 0.5f };
            t.split = t.h > 65.0f ? roundf(t.h * 0.55f * 2.0f) * 0.5f : t.h;
            t.hi = t.split < t.h ? Rect{ t.lo.x0 + 3.5f, t.lo.z0 + 3.5f, t.lo.x1 - 3.5f, t.lo.z1 - 3.5f } : t.lo;
            t.c = pickColor();
        }

    int nLights = 0;
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) {
            Tower& t = tw[i][j];
            if (!t.alive) continue;
            const Material& body = M[t.c];
            bo::span({ t.lo.x0, 0, t.lo.z0 }, { t.lo.x1, t.split, t.lo.z1 }, body);
            if (t.split < t.h) bo::span({ t.hi.x0, t.split, t.hi.z0 }, { t.hi.x1, t.h, t.hi.z1 }, body);
            // 계단: 같은 색 70%
            int sc = U(0, 1) < 0.7f ? t.c : pickColor();
            float cx = (t.lo.x0 + t.lo.x1) * 0.5f, cz = (t.lo.z0 + t.lo.z1) * 0.5f;
            glm::vec3 toC = fabsf(cx) > fabsf(cz) ? glm::vec3(cx > 0 ? -1.0f : 1.0f, 0, 0) : glm::vec3(0, 0, cz > 0 ? -1.0f : 1.0f);
            if ((i + j) % 2 == 0) ring(t.lo, 0.0f, t.split, M[sc]);
            else zigzag(t.lo, toC, 0.0f, t.split, M[sc]);
            if (t.split < t.h) ring(t.hi, t.split, t.h, M[(sc + 2) % 5]);
            // 문·창
            const glm::vec3 nrm[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
            const Material& frameM = t.c == 3 ? M[0] : M[3];
            for (const auto& n : nrm) {
                const Rect& r = t.lo;
                glm::vec3 fc((r.x0 + r.x1) * 0.5f + n.x * (r.x1 - r.x0) * 0.5f, 0, (r.z0 + r.z1) * 0.5f + n.z * (r.z1 - r.z0) * 0.5f);
                glm::vec3 a(n.z, 0, -n.x);
                float L = fabsf(n.x) > 0.5f ? r.z1 - r.z0 : r.x1 - r.x0;
                if (n == toC || U(0, 1) < 0.3f) door(fc + a * U(-L * 0.25f, L * 0.25f), n, 0.0f, U(0, 1) < 0.5f ? M[2] : M[(t.c + 1) % 5]);
                for (int k = 0; k < 3 && t.split > 14.0f; ++k)
                    window(fc + a * U(-L * 0.3f, L * 0.3f), n, U(8.0f, t.split - 5.0f), U(2.2f, 3.4f), frameM, MD[t.c]);
            }
            if (nLights < 30) {
                bo::light({ cx + toC.x * 14.0f, t.split * 0.6f, cz + toC.z * 14.0f }, glm::vec3(1.0f, 0.82f, 0.62f) * 1.3f, 26.0f);
                ++nLights;
            }
        }

    // ---- 이웃 탑 지붕 잇는 공중 계단 ----
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j)
            for (int ax = 0; ax < 2; ++ax) {
                int a = i + (ax == 0), b = j + (ax == 1);
                if (a >= 5 || b >= 5 || !tw[i][j].alive || !tw[a][b].alive || U(0, 1) > 0.6f) continue;
                Tower *A = &tw[i][j], *B = &tw[a][b];
                const Rect &ra = A->hi, &rb = B->hi;
                float lat0 = ax == 0 ? std::max(ra.z0, rb.z0) : std::max(ra.x0, rb.x0);
                float lat1 = ax == 0 ? std::min(ra.z1, rb.z1) : std::min(ra.x1, rb.x1);
                if (lat1 - lat0 < W + 2.0f) continue;
                float lat = U(lat0 + W * 0.5f + 1.0f, lat1 - W * 0.5f - 1.0f);
                float ea = ax == 0 ? ra.x1 : ra.z1, eb = ax == 0 ? rb.x0 : rb.z0;   // A 면 → B 면
                float g = eb - ea;
                if (g < 6.0f) continue;
                bool aLow = A->h <= B->h;
                Tower *lo = aLow ? A : B, *hi = aLow ? B : A;
                glm::vec3 dir = ax == 0 ? glm::vec3(aLow ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, aLow ? 1.0f : -1.0f);
                float startE = aLow ? ea : eb;
                glm::vec3 from = ax == 0 ? glm::vec3(startE, lo->h, lat) : glm::vec3(lat, lo->h, startE);
                float dh = hi->h - lo->h;
                const Material& bm = M[U(0, 1) < 0.5f ? lo->c : hi->c];
                if (dh < 0.3f) {
                    glm::vec3 c = from + dir * (g * 0.5f);
                    bo::box({ c.x, lo->h - 0.5f, c.z }, glm::abs(dir) * g + glm::abs(glm::vec3(dir.z, 0, dir.x)) * W + glm::vec3(0, 1, 0), bm);
                    continue;
                }
                int n = std::max(1, (int)(g / 0.8f));
                float target = std::min(hi->h, lo->h + n * 0.5f);
                n = std::min(n, (int)ceilf((target - lo->h) / 0.5f - 0.001f));
                flight(from, dir, n, g / n, (target - lo->h) / n, W, bm, U(0, 1) < 0.5f ? 1 : -1);
                if (target < hi->h - 0.1f) {   // 높은 탑 벽에 발코니 + 문 (에셔: 벽에서 끝나는 계단)
                    glm::vec3 e = from + dir * g;
                    glm::vec3 s = glm::abs(glm::vec3(dir.z, 0, dir.x));
                    glm::vec3 p0 = e - s * 2.5f - dir * 3.0f, p1 = e + s * 2.5f;
                    slabAt(std::min(p0.x, p1.x), std::min(p0.z, p1.z), std::max(p0.x, p1.x), std::max(p0.z, p1.z), target, bm);
                    door(e, -dir, target, M[2]);
                }
            }

    // ---- 가운데 광장: 낮은 청회색 벽 (문 자리 비움) ----
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) {
            bo::span({ sx * 9.0f, 0, sz * 9.0f }, { sx * 16.0f, 3.0f, sz * 9.6f }, M[3]);
            bo::span({ sx * 9.0f, 0, sz * 9.0f }, { sx * 9.6f, 3.0f, sz * 16.0f }, M[3]);
        }
    for (float x : { -50.0f, 0.0f, 50.0f })
        for (float z : { -50.0f, 50.0f }) bo::light({ x, 120.0f, z }, glm::vec3(1.0f, 0.95f, 0.95f) * 0.7f, 90.0f);
    bo::light({ 0, 8, 0 }, glm::vec3(1.0f, 0.85f, 0.7f) * 1.2f, 24.0f);
}

}  // namespace r14

REGISTER_ROOM(RoomDef{ 14, "SQUID", nullptr, r14::build, nullptr, nullptr, STYLE_TOON });
