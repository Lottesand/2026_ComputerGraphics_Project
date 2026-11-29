// 7번 칸: 귀멸의 칼날 '무한성' 느낌 (블록아웃, 상자만)
// 끝없이 겹친 일본식 실내: 다다미 단, 붉은 기둥, 장지문(쇼지) 벽, 미닫이 방 상자, 사방으로 뻗는 계단, 초롱불.
// 아래(0~20m): 낮은 마루 단·미닫이 방·병풍 같은 쇼지 칸막이·석등, 가운데 근처 12층 다다미 탑(60m, 바깥 계단이 탑을 감아 오름).
// 중간(20~95m): 계단 사슬 두 줄(-72,-72 / 72,72 에서 시작, 16칸 계단 + 7m 층참을 무작위로 꺾으며 88m 까지),
//              그 사이를 아무 높이에나 떠 있는 다다미 단(쇼지·미닫이 방·허공으로 뻗은 계단) 이 채운다.
// 위(110m+): 천장에 거꾸로 매달린 다다미 단(다다미가 아래를 봄)과 거꾸로 된 탑, 172m 천장 들보.
#include "blockout.h"

static const Material WOOD = bo::mat({ 0.32f, 0.15f, 0.08f }, TEX_PANEL, 4.0f, 0.2f, 20.0f);
static const Material WOOD_LT = bo::mat({ 0.55f, 0.34f, 0.18f }, TEX_PANEL, 3.0f);
static const Material LACQUER = bo::mat({ 0.58f, 0.09f, 0.06f }, -1, 6.0f, 0.35f, 40.0f);
static const Material TATAMI = bo::mat({ 0.66f, 0.62f, 0.36f }, TEX_TILE, 1.8f, 0.1f, 12.0f);
static const Material PAPER = bo::mat({ 0.93f, 0.89f, 0.78f }, TEX_PANEL, 1.5f, 0.05f, 8.0f);
static const Material PAPER_LIT = bo::glow({ 1.0f, 0.82f, 0.55f }, 0.9f);
static const Material FRAME = bo::mat({ 0.18f, 0.09f, 0.05f }, -1);
static const Material LANTERN = bo::glow({ 1.0f, 0.5f, 0.18f }, 3.5f);
static const Material STONE = bo::mat({ 0.45f, 0.43f, 0.40f }, TEX_CONCRETE, 3.0f);
static const Material GOLD = bo::metal({ 0.85f, 0.62f, 0.22f });

// 자리 예약: 계단 사슬·탑·떠 있는 단이 서로 (머리 위 공간까지) 겹치지 않게
namespace { struct AB { glm::vec3 lo, hi; int owner; }; }
static std::vector<AB> reserved;
static int lightsLeft = 0;

static bool freeAt(glm::vec3 lo, glm::vec3 hi, int owner = -1) {
    for (const AB& b : reserved)
        if (b.owner != owner && lo.x < b.hi.x && hi.x > b.lo.x && lo.y < b.hi.y && hi.y > b.lo.y && lo.z < b.hi.z && hi.z > b.lo.z)
            return false;
    return true;
}
static void reserve(glm::vec3 lo, glm::vec3 hi, int owner = -1) { reserved.push_back({ glm::min(lo, hi), glm::max(lo, hi), owner }); }

static void glowLight(glm::vec3 p, float range) {
    if (lightsLeft <= 0) return;
    --lightsLeft;
    bo::light(p, glm::vec3(1.0f, 0.55f, 0.25f) * 2.0f, range);
}

// 다다미 단: 윗면 top. inverted 면 다다미가 아랫면(bottom = top)에 붙고 나무가 그 위
static void deck(float x, float z, float top, float w, float d, bool inverted = false) {
    if (!inverted) {
        bo::slab(x, z, top - 0.2f, w, d, WOOD, 1.2f);
        bo::slab(x, z, top, w - 0.4f, d - 0.4f, TATAMI, 0.2f);
    } else {
        bo::slab(x, z, top + 1.4f, w, d, WOOD, 1.2f);
        bo::slab(x, z, top + 0.2f, w - 0.4f, d - 0.4f, TATAMI, 0.2f);
    }
}

// 쇼지 벽: (x0,z0)→(x1,z1) 직선, 바닥 y0, 높이 h. 종이 + 위아래 살
static void shoji(float x0, float z0, float x1, float z1, float y0, float h, bool lit) {
    bool alongX = fabsf(x1 - x0) >= fabsf(z1 - z0);
    float L = alongX ? fabsf(x1 - x0) : fabsf(z1 - z0);
    glm::vec3 c((x0 + x1) * 0.5f, y0 + h * 0.5f, (z0 + z1) * 0.5f);
    glm::vec3 s = alongX ? glm::vec3(L, h, 0.15f) : glm::vec3(0.15f, h, L);
    glm::vec3 rs = alongX ? glm::vec3(L, 0.2f, 0.25f) : glm::vec3(0.25f, 0.2f, L);
    bo::box(c, s, lit ? PAPER_LIT : PAPER);
    bo::box({ c.x, y0 + 0.1f, c.z }, rs, FRAME);
    bo::box({ c.x, y0 + h - 0.1f, c.z }, rs, FRAME);
}

// 미닫이 방 상자: 바닥 y0, 가운데 (x, z), w x d, 높이 h. 앞(-z) 벽 가운데에 2m 문틈
static void slidingRoom(float x, float y0, float z, float w, float d, float h, bool lit) {
    float hx = w * 0.5f, hz = d * 0.5f;
    shoji(x - hx, z + hz, x + hx, z + hz, y0, h, lit);
    shoji(x - hx, z - hz, x - hx, z + hz, y0, h, lit);
    shoji(x + hx, z - hz, x + hx, z + hz, y0, h, lit);
    shoji(x - hx, z - hz, x - 1.0f, z - hz, y0, h, lit);
    shoji(x + 1.0f, z - hz, x + hx, z - hz, y0, h, lit);
    bo::slab(x, z, y0 + h + 0.4f, w + 1.0f, d + 1.0f, WOOD, 0.4f);
}

// 초롱: 천장 쪽 끝 ytop 에서 줄 len 만큼 내려와 매달림
static void lantern(float x, float ytop, float z, float len) {
    bo::box({ x, ytop - len * 0.5f, z }, { 0.08f, len, 0.08f }, FRAME, false);
    bo::box({ x, ytop - len - 0.1f, z }, { 1.1f, 0.2f, 1.1f }, FRAME);
    bo::box({ x, ytop - len - 0.85f, z }, { 0.9f, 1.3f, 0.9f }, LANTERN);
    bo::box({ x, ytop - len - 1.6f, z }, { 1.1f, 0.2f, 1.1f }, FRAME);
}

// 석등
static void toro(float x, float z) {
    bo::box({ x, 0.3f, z }, { 1.4f, 0.6f, 1.4f }, STONE);
    bo::box({ x, 1.2f, z }, { 0.5f, 1.2f, 0.5f }, STONE);
    bo::box({ x, 2.2f, z }, { 0.9f, 0.8f, 0.9f }, LANTERN);
    bo::box({ x, 2.75f, z }, { 1.6f, 0.3f, 1.6f }, STONE);
}

// 계단 사슬: p 에서 시작해 16칸(8m 오름) 계단 + 7m 층참을 되돌아가지 않는 방향으로 꺾으며 88m 까지
static void chain(glm::vec2 p, int owner, std::mt19937& r) {
    const glm::vec2 DIRS[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    const int N = 16;
    const float rise = 0.5f, run = 0.9f, W = 3.0f, L = N * run, LAND = 7.0f;
    float y = 0.0f;
    int last = -1;
    for (int seg = 0; y < 84.0f && seg < 14; ++seg) {
        float startOff = (seg == 0) ? 0.0f : LAND * 0.5f;
        int d = -1;
        glm::vec2 from2, q;
        for (int t = 0; t < 24; ++t) {
            int c = r() % 4;
            if (last >= 0 && c == (last + 2) % 4) continue;
            glm::vec2 f = p + DIRS[c] * startOff, e = f + DIRS[c] * L, qq = e + DIRS[c] * (LAND * 0.5f);
            if (fabsf(qq.x) > 76.0f || fabsf(qq.y) > 76.0f) continue;
            if (y < 16.0f && fabsf(qq.x) < 16.0f && fabsf(qq.y) < 16.0f) continue;
            glm::vec2 side(fabsf(DIRS[c].y), fabsf(DIRS[c].x));
            glm::vec2 lo = glm::min(f, e) - side * (W * 0.5f + 0.5f), hi = glm::max(f, e) + side * (W * 0.5f + 0.5f);
            if (!freeAt({ lo.x, y - 0.5f, lo.y }, { hi.x, y + 11.5f, hi.y }, owner)) continue;
            if (!freeAt({ qq.x - 4.0f, y + 6.0f, qq.y - 4.0f }, { qq.x + 4.0f, y + 11.5f, qq.y + 4.0f }, owner)) continue;
            d = c; from2 = f; q = qq;
            reserve({ lo.x, y - 0.5f, lo.y }, { hi.x, y + 11.5f, hi.y }, owner);
            reserve({ qq.x - 4.0f, y + 6.0f, qq.y - 4.0f }, { qq.x + 4.0f, y + 11.5f, qq.y + 4.0f }, owner);
            break;
        }
        if (d < 0) break;
        bo::stairs({ from2.x, y, from2.y }, { DIRS[d].x, 0, DIRS[d].y }, N, rise, run, W, WOOD_LT);
        y += N * rise;
        deck(q.x, q.y, y, LAND, LAND);
        // 층참 모서리에 붉은 기둥 둘 (위로 3m, 계단 줄은 피함)
        glm::vec2 side(fabsf(DIRS[d].y), fabsf(DIRS[d].x));
        for (float sg : { -1.0f, 1.0f }) {
            glm::vec2 cp = q + DIRS[d] * (LAND * 0.5f - 0.4f) + side * sg * (LAND * 0.5f - 0.4f);
            bo::column(cp.x, cp.y, y, y + 3.0f, 0.5f, LACQUER);
        }
        lantern(q.x, y - 1.4f, q.y, 1.0f);
        if (seg % 2 == 1) glowLight({ q.x, y - 3.5f, q.y }, 24.0f);
        p = q;
        last = d;
    }
}

// 가운데 근처 다다미 탑: (17, -17), 14x14, 5m 마다 12층. 바깥 계단이 남→동→북→서로 감아 오른다
static void tower(std::mt19937& r) {
    const float cx = 17.0f, cz = -17.0f, hw = 7.0f;
    const float x0 = cx - hw, x1 = cx + hw, z0 = cz - hw, z1 = cz + hw;
    reserve({ x0 - 4.0f, 0.0f, z0 - 4.0f }, { x1 + 4.0f, 73.0f, z1 + 4.0f });
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) bo::column(cx + sx * (hw - 2.0f), cz + sz * (hw - 2.0f), 0.0f, 63.0f, 0.9f, LACQUER);  // 모서리 계단 입구는 비움
    for (int k = 0; k < 12; ++k) {
        float y = 5.0f * k;
        switch (k % 4) {
        case 0: bo::stairs({ x0, y, z0 - 1.5f }, { 1, 0, 0 }, 10, 0.5f, 1.0f, 3.0f, WOOD_LT); break;
        case 1: bo::stairs({ x1 + 1.5f, y, z0 }, { 0, 0, 1 }, 10, 0.5f, 1.0f, 3.0f, WOOD_LT); break;
        case 2: bo::stairs({ x1, y, z1 + 1.5f }, { -1, 0, 0 }, 10, 0.5f, 1.0f, 3.0f, WOOD_LT); break;
        default: bo::stairs({ x0 - 1.5f, y, z1 }, { 0, 0, -1 }, 10, 0.5f, 1.0f, 3.0f, WOOD_LT); break;
        }
        int f = k + 1;
        float fy = 5.0f * f;
        deck(cx, cz, fy, 2.0f * hw, 2.0f * hw);
        lantern(cx, fy - 1.4f, cz, 0.8f);
        if (f % 3 == 2) glowLight({ cx, fy - 3.0f, cz }, 18.0f);
        // 쇼지: 도착 면((f-1)%4)과 출발 면(f%4)을 비운 나머지 한 면
        int side = (f + 1) % 4;
        float sh = 2.8f, in = 0.3f;
        bool lit = r() % 2 == 0;
        if (side == 0) shoji(x0 + 1.0f, z0 + in, x1 - 1.0f, z0 + in, fy, sh, lit);
        else if (side == 1) shoji(x1 - in, z0 + 1.0f, x1 - in, z1 - 1.0f, fy, sh, lit);
        else if (side == 2) shoji(x0 + 1.0f, z1 - in, x1 - 1.0f, z1 - in, fy, sh, lit);
        else shoji(x0 + in, z0 + 1.0f, x0 + in, z1 - 1.0f, fy, sh, lit);
    }
    bo::slab(cx, cz, 64.0f, 20.0f, 20.0f, WOOD, 1.0f);
    bo::slab(cx, cz, 65.5f, 14.0f, 14.0f, LACQUER, 1.5f);
    bo::slab(cx, cz, 67.0f, 8.0f, 8.0f, WOOD, 1.5f);
    bo::column(cx, cz, 67.0f, 72.0f, 0.6f, GOLD);
}

static void build() {
    bo::shell({ 0.30f, 0.12f, 0.08f }, { 0.62f, 0.58f, 0.34f });
    std::mt19937 r(7u * 7919u + 3u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };
    reserved.clear();
    lightsLeft = 29;
    // 포털 자리(벽 4면 가운데, 바닥·천장 가운데)와 거꾸로 된 탑 자리를 먼저 막아 둔다
    const float H = bo::H;
    reserve({ H - 16, H - 9, -9 }, { H, H + 9, 9 });
    reserve({ -H, H - 9, -9 }, { -H + 16, H + 9, 9 });
    reserve({ -9, H - 9, H - 16 }, { 9, H + 9, H });
    reserve({ -9, H - 9, -H }, { 9, H + 9, -H + 16 });
    reserve({ -10, 0, -10 }, { 10, 16, 10 });
    reserve({ -9, bo::TOP - 16, -9 }, { 9, bo::TOP, 9 });
    reserve({ -27, 116, 15 }, { -13, bo::TOP, 29 });

    // ===== 가운데 근처: 다다미 탑 =====
    tower(r);

    // ===== 계단 사슬 두 줄 =====
    chain({ -72.0f, -72.0f }, 1, r);
    chain({ 72.0f, 72.0f }, 2, r);

    // ===== 아래: 마루 단 (0.5~1.5m, 높으면 한 칸 디딤돌) =====
    for (int n = 0, placed = 0; n < 40 && placed < 10; ++n) {
        float x = U(-80, 80), z = U(-80, 80), w = U(8, 16), d = U(8, 16);
        if (fabsf(x) < 14.0f + w * 0.5f && fabsf(z) < 14.0f + d * 0.5f) continue;
        float h = 0.5f * (1 + (int)(r() % 3));
        glm::vec3 lo(x - w * 0.5f, 0.0f, z - d * 0.5f), hi(x + w * 0.5f, h + 4.0f, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(1.5f, 0, 1.5f), hi + glm::vec3(1.5f, 0, 1.5f))) continue;
        reserve(lo, hi);
        ++placed;
        deck(x, z, h, w, d);
        if (h > 0.5f) bo::box({ x, (h - 0.5f) * 0.5f, z - d * 0.5f - 0.6f }, { 3.0f, h - 0.5f, 1.2f }, WOOD_LT);
        if (r() % 2 == 0) slidingRoom(x + U(-1, 1), h, z + U(-1, 1), std::min(w, d) - 3.0f, std::min(w, d) - 3.0f, 3.2f, r() % 3 == 0);
        else shoji(x - w * 0.5f + 0.3f, z + d * 0.5f - 0.3f, x + w * 0.5f - 0.3f, z + d * 0.5f - 0.3f, h, 3.0f, false);
    }
    // 가운데 엄폐: 미닫이 방 둘, 쇼지 칸막이, 석등
    slidingRoom(-18.0f, 0.0f, 16.0f, 7.0f, 6.0f, 3.4f, true);
    slidingRoom(-16.0f, 0.0f, -20.0f, 6.0f, 6.0f, 3.4f, false);
    reserve({ -22, 0, 12 }, { -14, 4, 20 });
    reserve({ -20, 0, -24 }, { -12, 4, -16 });
    for (int n = 0, placed = 0; n < 30 && placed < 10; ++n) {
        float x = U(-26, 26), z = U(-26, 26);
        if (fabsf(x) < 11.0f && fabsf(z) < 11.0f) continue;
        bool alongX = r() % 2 == 0;
        float L = U(4, 7);
        glm::vec3 lo = alongX ? glm::vec3(x - L * 0.5f, 0, z - 0.5f) : glm::vec3(x - 0.5f, 0, z - L * 0.5f);
        glm::vec3 hi = alongX ? glm::vec3(x + L * 0.5f, 3, z + 0.5f) : glm::vec3(x + 0.5f, 3, z + L * 0.5f);
        if (!freeAt(lo - glm::vec3(1), hi + glm::vec3(1))) continue;
        reserve(lo, hi);
        ++placed;
        if (alongX) shoji(x - L * 0.5f, z, x + L * 0.5f, z, 0.0f, 2.6f, r() % 3 == 0);
        else shoji(x, z - L * 0.5f, x, z + L * 0.5f, 0.0f, 2.6f, r() % 3 == 0);
    }
    for (glm::vec2 p : { glm::vec2(-10, 24), glm::vec2(24, 10), glm::vec2(-26, -6), glm::vec2(4, -26), glm::vec2(-40, 40), glm::vec2(45, -50) }) {
        toro(p.x, p.y);
    }
    glowLight({ -10.0f, 3.0f, 24.0f }, 14.0f);
    glowLight({ 24.0f, 3.0f, 10.0f }, 14.0f);
    glowLight({ -26.0f, 3.0f, -6.0f }, 14.0f);

    // 붉은 기둥 숲 (바닥에서 20~60m, 꼭대기에 작은 단)
    for (int n = 0, placed = 0; n < 40 && placed < 9; ++n) {
        float x = U(-82, 82), z = U(-82, 82), top = U(20, 60);
        if (fabsf(x) < 30.0f && fabsf(z) < 30.0f) continue;
        if (!freeAt({ x - 3, 0, z - 3 }, { x + 3, top + 4, z + 3 })) continue;
        reserve({ x - 2.5f, 0, z - 2.5f }, { x + 2.5f, top + 3.0f, z + 2.5f });
        ++placed;
        bo::column(x, z, 0.0f, top - 1.4f, 1.0f, LACQUER);
        deck(x, z, top, 5.0f, 5.0f);
    }

    // ===== 중간: 아무 높이에 떠 있는 다다미 단 =====
    for (int n = 0, placed = 0; n < 90 && placed < 18; ++n) {
        float x = U(-78, 78), z = U(-78, 78), top = U(18, 100), w = U(6, 18), d = U(6, 18);
        glm::vec3 lo(x - w * 0.5f, top - 2.0f, z - d * 0.5f), hi(x + w * 0.5f, top + 4.0f, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(1), hi + glm::vec3(1))) continue;
        // 허공으로 뻗는 계단 (가장자리에서 위나 아래로)
        int sd = r() % 4;
        const glm::vec2 D[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
        int ns = 6 + (int)(r() % 10);
        bool up = r() % 2 == 0;
        glm::vec2 edge(x + D[sd].x * w * 0.5f, z + D[sd].y * d * 0.5f);
        glm::vec2 tip = edge + D[sd] * (ns * 0.9f);
        glm::vec2 slo = glm::min(edge, tip) - glm::vec2(2.0f), shi = glm::max(edge, tip) + glm::vec2(2.0f);
        float sy0 = up ? top - 0.5f : top - ns * 0.5f - 0.5f, sy1 = up ? top + ns * 0.5f + 3.5f : top + 3.5f;
        bool stairOk = r() % 3 != 0 && fabsf(tip.x) < 86.0f && fabsf(tip.y) < 86.0f &&
                       freeAt({ slo.x, sy0, slo.y }, { shi.x, sy1, shi.y });
        reserve(lo, hi);
        ++placed;
        deck(x, z, top, w, d);
        if (stairOk) {
            reserve({ slo.x, sy0, slo.y }, { shi.x, sy1, shi.y });
            if (up) bo::stairs({ edge.x, top, edge.y }, { D[sd].x, 0, D[sd].y }, ns, 0.5f, 0.9f, 2.5f, WOOD_LT);
            else bo::stairs({ tip.x, top - ns * 0.5f, tip.y }, { -D[sd].x, 0, -D[sd].y }, ns, 0.5f, 0.9f, 2.5f, WOOD_LT);
        }
        int extra = r() % 4;
        int wallSide = (sd + 2) % 4;  // 계단 반대편 가장자리
        if (extra == 0 && w > 9.0f && d > 9.0f) slidingRoom(x, top, z, w - 4.0f, d - 4.0f, 3.2f, r() % 2 == 0);
        else if (extra <= 2) {
            float ex = x + D[wallSide].x * (w * 0.5f - 0.3f), ez = z + D[wallSide].y * (d * 0.5f - 0.3f);
            if (D[wallSide].x != 0) shoji(ex, z - d * 0.5f + 0.5f, ex, z + d * 0.5f - 0.5f, top, 3.0f, r() % 3 == 0);
            else shoji(x - w * 0.5f + 0.5f, ez, x + w * 0.5f - 0.5f, ez, top, 3.0f, r() % 3 == 0);
        }
        // 아래로 처진 기둥 끝 + 초롱
        for (float sx : { -1.0f, 1.0f })
            for (float sz : { -1.0f, 1.0f })
                if (r() % 2 == 0) bo::column(x + sx * (w * 0.5f - 0.5f), z + sz * (d * 0.5f - 0.5f), top - 1.4f - U(2, 6), top - 1.4f, 0.6f, LACQUER);
        if (r() % 2 == 0) {
            lantern(x, top - 1.4f, z, U(0.5f, 3.0f));
            if (placed % 5 == 0) glowLight({ x, top - 4.0f, z }, 22.0f);
        }
    }

    // ===== 위: 거꾸로 매달린 다다미 단 (다다미가 아래를 봄, 쇼지·초롱도 거꾸로) =====
    for (int n = 0, placed = 0; n < 60 && placed < 12; ++n) {
        float x = U(-78, 78), z = U(-78, 78), bot = U(112, 162), w = U(8, 20), d = U(8, 20);
        glm::vec3 lo(x - w * 0.5f, bot - 9.0f, z - d * 0.5f - 3.5f), hi(x + w * 0.5f, bot + 2.0f, z + d * 0.5f);
        if (!freeAt(lo - glm::vec3(1), hi + glm::vec3(1))) continue;
        reserve(lo, hi);
        ++placed;
        deck(x, z, bot, w, d, true);
        if (r() % 3 == 0) slidingRoom(x, bot - 3.6f, z, w - 4.0f, d - 4.0f, 3.2f, true);
        else shoji(x - w * 0.5f + 0.5f, z, x + w * 0.5f - 0.5f, z, bot - 3.0f, 3.0f, r() % 2 == 0);
        bo::box({ x + w * 0.3f, bot - 0.9f, z + d * 0.3f }, { 0.9f, 1.3f, 0.9f }, LANTERN);   // 거꾸로 선 초롱
        if (r() % 2 == 0 && (fabsf(x) > 10.0f || fabsf(z) > 10.0f)) bo::column(x, z, bot + 1.4f, bo::TOP, 0.8f, LACQUER);
        else bo::stairs({ x - w * 0.5f, bot - 8.0f, z - d * 0.5f - 1.5f }, { 1, 0, 0 }, 16, 0.5f, 0.9f, 2.5f, WOOD_LT);
    }
    // 거꾸로 된 탑: (-20, 22) 에 천장부터 6m 마다 8층
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) bo::column(-20.0f + sx * 5.5f, 22.0f + sz * 5.5f, 118.0f, bo::TOP, 0.9f, LACQUER);
    for (int k = 1; k <= 8; ++k) {
        float bot = bo::TOP - 6.0f * k - 4.0f;
        deck(-20.0f, 22.0f, bot, 12.0f, 12.0f, true);
        shoji(-26.0f + 0.3f, 16.5f, -26.0f + 0.3f, 27.5f, bot - 3.0f, 3.0f, k % 2 == 0);
        if (k % 3 == 0) lantern(-20.0f, bot, 22.0f, 0.1f);   // 아래로 내민 초롱
    }
    glowLight({ -20.0f, 125.0f, 22.0f }, 26.0f);
    glowLight({ -20.0f, 150.0f, 22.0f }, 26.0f);

    // 천장 들보 격자 (172m)
    for (float t = -80.0f; t <= 80.1f; t += 20.0f) {
        bo::box({ 0.0f, 172.0f, t }, { 2.0f * bo::H - 0.5f, 1.2f, 1.2f }, WOOD);
        bo::box({ t, 173.2f, 0.0f }, { 1.2f, 1.2f, 2.0f * bo::H - 0.5f }, WOOD);
    }
    // 남은 빛: 높은 곳에 따뜻한 빛
    for (glm::vec3 p : { glm::vec3(-50, 140, 50), glm::vec3(50, 140, -50), glm::vec3(50, 140, 50), glm::vec3(-50, 140, -50) })
        glowLight(p, 60.0f);
}

REGISTER_ROOM(RoomDef{ 7, "INFINITY CASTLE", nullptr, build, nullptr, nullptr, STYLE_REAL });
