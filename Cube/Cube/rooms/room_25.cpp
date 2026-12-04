// 25번 칸: "잼못타" — 잼민이는 못 깨는 타워 + 왁뿌타(Wax ASMR Tower) 를 섞은 속 빈 탑 오르기 (파쿠르 방)
//   탑: 한 변 62m 속 빈 사각 기둥(벽 |x|,|z| = 30~31, 높이 172m). 안쪽 네 벽은 왁뿌타 대각 체크, 12m 마다 색이 바뀌고 네온 띠
//   길: 벽을 따라 반시계 나선 13구간(한 구간 = 벽 한 면, 12m 오름). 구간 시작 모서리에 검은 별 체크포인트 판,
//       그 사이 소품 발판 14개(칸마다 0.8m 오름). 구간마다 왁뿌타 탑 하나의 소품 (무지개 장난감, 버터, 키보드, 콜라 …)
//       소품은 전부 왁뿌: 밟고 서 있으면 금이 가다 터지고 4초 뒤 다시 생김. 몇 구간은 발판이 움직임, 철골 구간은 좁은 H 빔
//   결승: 키캡 JAMMOTTA → 버터 → 회오리 점프(가운데 축을 도는 발판 12개) → 결승 판·무지개 아치
//   바닥: 탑 안이 전투장 (적은 |x|,|z| < 27). 네 벽 가운데 아래 문(폭 14, 높이 10)으로 밖과 이어짐
//   포털: 탑 창 너머 떠 있는 고리 4곳 + 꼭대기 결승 판 위 + 바닥 가운데 (PORTALS)
//   잼못타 규칙: 킬 브릭(빨강 네온)에 닿으면 마지막으로 밟은 별 판으로 돌아간다
// 무늬 (room_25.frag): 1 바닥 체크 · 5 Meshy 별 타일 · 8 스터드 · 10 네온 · 11 킬 브릭 · 12 하늘 돔 · 13 왁스(버터·초코)
//                     14 탑 벽 대각 체크 · 15 키캡(글자) · 16 사탕 플라스틱 · 17 루빅 큐브 · 18 팝잇. 13·15~18 은 shininess 0~1 = 금
// 웹스윙 고리 자리 (아직 안 만듦, 탑 가운데 빈 곳에 구간마다 하나, 방 좌표):
//   (16, 11, 0) (0, 23, 16) (-16, 35, 0) (0, 47, -16) (16, 59, 0) (0, 71, 16) (-16, 83, 0) (0, 95, -16) (16, 107, 0) (0, 119, 16)
#include "blockout.h"

static Material stud(glm::vec3 c) { return Material{ c, 0.2f, 24.0f, 0.0f, 8 }; }

// ---------- 왁뿌 소품 묶음 ----------
// 소품 하나(상자 여러 개)가 한 묶음: 밟고 서 있으면 다 같이 금이 번지다(재질 shininess = 금 0~1) 터져서 파편으로 사라지고, 몇 초 뒤 다시 생긴다.
// 묶음은 움직일 수도 있다 (왕복·회오리). 위에 선 플레이어를 같이 옮긴다. 상자는 Box::owner = &groups[i] 로 찾는다
static const float WAX_RESPAWN = 4.0f;
static const int MAX_GROUPS = 1024;
struct Group {
    float crack = 0.0f, brokenT = 0.0f, life = 1.0f;   // life: 계속 서 있으면 이만큼(초) 뒤에 터짐
    bool wasOn = false, breakable = true;
    int motion = 0;                 // 0 가만히, 1 왕복 off = amp * sin(speed t + phase), 2 회오리 (방 가운데 세로축 둘레, 반지름 amp.x)
    glm::vec3 amp{ 0.0f }, off{ 0.0f };
    float speed = 0.0f, phase = 0.0f;
};
static Group groups[MAX_GROUPS];
static int groupN = 0, groupStart = -1;
static float roomT = 0.0f;

static void beginProp(bool breakable = true, int motion = 0, glm::vec3 amp = glm::vec3(0.0f), float speed = 0.0f, float phase = 0.0f, float life = 1.0f) {
    if (groupN >= MAX_GROUPS) { groupStart = -1; return; }
    Group g;
    g.breakable = breakable; g.motion = motion; g.amp = amp; g.speed = speed; g.phase = phase; g.life = life;
    groups[groupN] = g;
    groupStart = (int)localBoxes.size();
}
// beginProp 뒤에 생긴 상자를 묶는다 (킬 브릭은 빼고: 판정 상자가 따로 있어 움직이면 안 된다)
static void endProp() {
    if (groupStart < 0) return;
    Group& g = groups[groupN];
    for (int i = groupStart; i < (int)localBoxes.size(); ++i) {
        Box& b = localBoxes[i];
        if (b.mat.pattern == 11) continue;
        b.owner = &g;
        if (g.motion) b.moving = true;
        if (g.breakable) b.mat.shininess = 0.0f;
        if (!b.solid) b.mat.tex = -2;
    }
    ++groupN;
    groupStart = -1;
}
static glm::vec3 groupOffset(const Group& g, float t) {
    if (g.motion == 1) return g.amp * sinf(g.speed * t + g.phase);
    if (g.motion == 2) {
        float a = g.phase + g.speed * t;
        return g.amp.x * glm::vec3(cosf(a) - cosf(g.phase), 0.0f, sinf(a) - sinf(g.phase));
    }
    return glm::vec3(0.0f);
}

// 버터 막대 하나 (가운데, 크기). 긴 축 쪽 윗면에 "4oz BUTTER" 가 찍힌다. 묶음은 부르는 쪽이 연다
static void butter(glm::vec3 c, glm::vec3 s, glm::vec3 col) {
    bo::box(c, s, Material{ col, 0.35f, 0.0f, 0.0f, 13 });
}

static void shatter(const Box& b) {
    std::mt19937 r((unsigned)(b.center.x * 131.0f + b.center.z * 71.0f + globalTime * 1000.0f));
    auto U = [&](float a, float z) { return std::uniform_real_distribution<float>(a, z)(r); };
    int n = (int)glm::clamp(b.size.x * b.size.y * b.size.z * 6.0f, 6.0f, 24.0f);
    for (int i = 0; i < n; ++i) {
        Shard s;
        s.pos = b.center + glm::vec3(U(-0.5f, 0.5f), U(-0.3f, 0.5f), U(-0.5f, 0.5f)) * b.size;
        s.vel = glm::vec3(U(-2.5f, 2.5f), U(1.0f, 4.0f), U(-2.5f, 2.5f));
        s.axis = glm::normalize(glm::vec3(U(-1, 1), U(-1, 1), U(-1, 1)) + glm::vec3(0.001f));
        s.angle = U(0.0f, 6.28f);
        s.angVel = U(3.0f, 12.0f);
        s.size = U(0.12f, 0.34f);
        s.life = U(1.5f, 2.6f);
        s.glow = false;
        s.color = (b.mat.pattern == 17 ? glm::vec3(0.9f, 0.3f, 0.3f) : b.mat.color) * U(0.8f, 1.05f);
        shards.push_back(s);
    }
}

static void obbyUpdate();
static void update(float dt) {
    roomT += dt;
    obbyUpdate();
    glm::mat4 M = roomToWorld();
    glm::mat3 R3(M);
    bool upright = glm::dot(R3 * glm::vec3(0, 1, 0), glm::vec3(0, 1, 0)) > 0.99f;
    static glm::vec3 dW[MAX_GROUPS];
    static bool on[MAX_GROUPS], blocked[MAX_GROUPS], breakNow[MAX_GROUPS], back[MAX_GROUPS];
    for (int g = 0; g < groupN; ++g) {
        glm::vec3 o = groupOffset(groups[g], roomT);
        dW[g] = R3 * (o - groups[g].off);
        groups[g].off = o;
        on[g] = blocked[g] = breakNow[g] = back[g] = false;
    }
    // 1) 움직이기 전 자리로 밟았는지 보고, 옮기고, 위에 선 플레이어도 같이 옮긴다
    bool carried = false;
    const Group* g0 = groups;
    for (Box& b : boxes) {
        const Group* gp = (const Group*)b.owner;
        if (gp < g0 || gp >= g0 + groupN) continue;
        int g = (int)(gp - g0);
        glm::vec3 lo = b.bmin(), hi = b.bmax();
        bool over = player.pos.x > lo.x - PLAYER_R && player.pos.x < hi.x + PLAYER_R && player.pos.z > lo.z - PLAYER_R && player.pos.z < hi.z + PLAYER_R;
        bool standing = upright && !player.dead && over && fabsf(player.pos.y - hi.y) < (groups[g].motion ? 0.45f : 0.3f);
        if (!b.hidden && standing && b.solid) {
            if (player.onGround || groups[g].motion) on[g] = true;
            if (!carried && groups[g].motion) { player.pos += dW[g]; carried = true; }
        }
        if (b.hidden && over && player.pos.y > lo.y - 2.0f && player.pos.y < hi.y + 0.5f) blocked[g] = true;
        b.center += dW[g];
    }
    // 2) 묶음마다 금 · 터짐 · 다시 생김
    for (int g = 0; g < groupN; ++g) {
        Group& w = groups[g];
        if (!w.breakable) continue;
        if (w.brokenT > 0.0f) {
            w.brokenT -= dt;
            if (w.brokenT <= 0.0f && blocked[g]) w.brokenT = 0.5f;     // 그 자리에 사람이 있으면 조금 더 기다린다
            if (w.brokenT <= 0.0f) { back[g] = true; w.crack = 0.0f; }
        } else {
            bool o = on[g] && player.onGround;
            if (o && !w.wasOn) w.crack = std::min(1.0f, w.crack + 0.25f);   // 착지하면 바로 쩍
            if (o) w.crack += dt / w.life;
            w.wasOn = o;
            if (w.crack >= 1.0f) { breakNow[g] = true; w.brokenT = WAX_RESPAWN; w.wasOn = false; }
        }
    }
    // 3) 상자에 반영 (tex = -2 는 처음부터 안 단단한 장식)
    for (Box& b : boxes) {
        const Group* gp = (const Group*)b.owner;
        if (gp < g0 || gp >= g0 + groupN) continue;
        int g = (int)(gp - g0);
        if (!groups[g].breakable) continue;
        if (breakNow[g]) { shatter(b); b.solid = false; b.hidden = true; }
        if (back[g]) { b.solid = b.mat.tex != -2; b.hidden = false; }
        b.mat.shininess = std::min(groups[g].crack, 1.0f);
    }
}

// ---------- 체크포인트 · 킬 브릭 (방 좌표) ----------
struct AABB { glm::vec3 lo, hi; };
static std::vector<AABB> killZones;
static std::vector<glm::vec3> checkpoints;      // 별 판 윗면 가운데
static int cpIdx = 0;

static const glm::vec3 KILL_COL(1.0f, 0.08f, 0.06f);
static void killBox(glm::vec3 c, glm::vec3 s) {
    if (bo::inPortal(c) || bo::inSpawnHole(c, s)) return;
    bo::box(c, s, Material{ KILL_COL, 0.0f, 1.0f, 2.0f, 11 });
    killZones.push_back({ c - s * 0.5f - glm::vec3(0.05f), c + s * 0.5f + glm::vec3(0.05f) });
}

// 킬 브릭에 닿으면 마지막 별 판으로, 별 판을 밟으면 그 판이 체크포인트. 방이 바로 서 있을 때만 (돌아가면 위가 달라진다)
static void obbyUpdate() {
    if (player.dead || checkpoints.empty()) return;
    glm::mat4 M = roomToWorld();
    if (glm::dot(glm::vec3(M * glm::vec4(0, 1, 0, 0)), glm::vec3(0, 1, 0)) < 0.99f) return;
    glm::vec3 p = glm::vec3(glm::inverse(M) * glm::vec4(player.pos, 1.0f));
    for (int i = 0; i < (int)checkpoints.size(); ++i) {
        glm::vec3 c = checkpoints[i];
        if (player.onGround && fabsf(p.x - c.x) < 2.4f && fabsf(p.z - c.z) < 2.4f && p.y > c.y - 0.3f && p.y < c.y + 1.5f) cpIdx = i;
    }
    for (const AABB& k : killZones)
        if (p.x > k.lo.x - PLAYER_R && p.x < k.hi.x + PLAYER_R && p.z > k.lo.z - PLAYER_R && p.z < k.hi.z + PLAYER_R &&
            p.y < k.hi.y + 0.1f && p.y + PLAYER_H > k.lo.y) {
            spawnSparks(player.pos + glm::vec3(0, 0.9f, 0), KILL_COL, 30, 6.0f);
            player.pos = glm::vec3(M * glm::vec4(checkpoints[cpIdx] + glm::vec3(0, 0.3f, 0), 1.0f));
            player.vel = glm::vec3(0.0f);
            break;
        }
}

// ---------- 탑 ----------
static const float WALL = 30.0f;    // 안쪽 벽면
static const float R = 26.0f;       // 길(발판 가운데)이 도는 사각의 반
static const float BAND = 12.0f;    // 한 구간 오름 = 벽 색 띠 높이
static const float RISE = 0.8f;     // 발판 하나 오름
static const int STEPS = 14;        // 구간마다 소품 발판 수
static const int SECTIONS = 13;

// 구간 k 의 모서리 시작점과 진행 방향 (반시계: +x 벽 → +z 벽 → -x 벽 → -z 벽)
static glm::vec3 sideStart(int side) {
    const glm::vec3 S[4] = { { R, 0, -R }, { R, 0, R }, { -R, 0, R }, { -R, 0, -R } };
    return S[side & 3];
}
static glm::vec3 sideDir(int side) {
    const glm::vec3 D[4] = { { 0, 0, 1 }, { -1, 0, 0 }, { 0, 0, -1 }, { 1, 0, 0 } };
    return D[side & 3];
}
static int sideFace(int side) { const int F[4] = { 0, 2, 1, 3 }; return F[side & 3]; }   // 그 면의 벽 (0 +x 1 -x 2 +z 3 -z)
static glm::vec3 faceNormal(int f) { const glm::vec3 N[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }; return N[f]; }
static float landingTop(int k) { return BAND * k + RISE; }

// 벽 한 면의 직사각 조각. u 는 면 위 가로 좌표(-31 ~ 31)
static void wallRect(int f, float u0, float u1, float y0, float y1, const Material& m, float in = 0.0f, float th = 1.0f, bool solid = true) {
    if (u1 - u0 < 0.01f || y1 - y0 < 0.01f) return;
    float w0 = WALL - in, w1 = WALL - in + th;
    glm::vec3 a, b;
    switch (f) {
    case 0: a = { w0, y0, u0 }; b = { w1, y1, u1 }; break;
    case 1: a = { -w1, y0, u0 }; b = { -w0, y1, u1 }; break;
    case 2: a = { u0, y0, w0 }; b = { u1, y1, w1 }; break;
    default: a = { u0, y0, -w1 }; b = { u1, y1, -w0 }; break;
    }
    bo::span(a, b, m, solid);
}
// 띠 하나 (y0~y1), 구멍(가로 ±hu, 높이 hy0~hy1) 하나를 비운다
static void wallBand(int f, float y0, float y1, const Material& m, float hu, float hy0, float hy1) {
    const float E = WALL + 1.0f;
    float a = std::max(y0, hy0), b = std::min(y1, hy1);
    if (hu <= 0.0f || b <= a) { wallRect(f, -E, E, y0, y1, m); return; }
    wallRect(f, -E, E, y0, a, m);
    wallRect(f, -E, E, b, y1, m);
    wallRect(f, -E, -hu, a, b, m);
    wallRect(f, hu, E, a, b, m);
}

// ---------- 소품 재질 ----------
static Material candy(glm::vec3 c, float kind = 0.0f) { return Material{ c, 0.6f, 80.0f, 0.0f, 16, -1, kind }; }
static Material keycap(glm::vec3 c, int letter) { return Material{ c, 0.45f, 70.0f, 0.0f, 15, -1, (float)letter }; }
static glm::vec3 rainbow(float t) {
    glm::vec3 c = 0.5f + 0.5f * glm::cos(6.2832f * (t + glm::vec3(0.0f, 0.33f, 0.67f)));
    return glm::mix(c, glm::vec3(1.0f), 0.25f);
}

// 발판 자리: 윗면 가운데 p, 진행 축이 x 인지(ax). 길이(진행 방향) L, 폭 W, 두께 h 인 상자
static glm::vec3 fp(bool ax, float L, float W, float h) { return ax ? glm::vec3(L, h, W) : glm::vec3(W, h, L); }
static void pbox(glm::vec3 p, bool ax, float L, float W, float h, const Material& m, glm::vec2 off = glm::vec2(0.0f)) {
    glm::vec3 o = ax ? glm::vec3(off.x, 0, off.y) : glm::vec3(off.y, 0, off.x);
    bo::box(p + o - glm::vec3(0, h * 0.5f, 0), fp(ax, L, W, h), m);
}
static void pbutter(glm::vec3 p, bool ax, float L, float W, float h, glm::vec3 col, glm::vec2 off = glm::vec2(0.0f)) {
    glm::vec3 o = ax ? glm::vec3(off.x, 0, off.y) : glm::vec3(off.y, 0, off.x);
    butter(p + o - glm::vec3(0, h * 0.5f, 0), fp(ax, L, W, h), col);
}

static const int LETTERS[] = { 8, 12, 15, 13, 9, 14, 10, 11, 0, 1, 2, 3, 4 };   // A S D W J K M O B U T E R

// 구간 테마: 벽 색, 네온 색, 발판 j 를 만드는 함수
struct TowerTheme { glm::vec3 wall, neon; void (*prop)(int j, glm::vec3 p, bool ax); };

static void propRainbowToy(int j, glm::vec3 p, bool ax) {
    switch (j % 3) {
    case 0:       // 크레파스 둘 (가로로 누움): 몸통 + 종이 띠 + 끝 뾰족
        for (int i = 0; i < 2; ++i) {
            glm::vec3 c = rainbow((j * 2 + i) / 9.0f);
            float o = i ? 0.5f : -0.5f;
            pbox(p, ax, 0.9f, 3.0f, 0.9f, candy(c), { o, 0.0f });
            pbox(p - glm::vec3(0, 0.05f, 0), ax, 0.95f, 1.2f, 0.95f, candy(c * 0.6f), { o, 0.0f });
            pbox(p - glm::vec3(0, 0.25f, 0), ax, 0.45f, 0.6f, 0.45f, candy(c), { o, 1.8f });
        }
        break;
    case 1: pbox(p, ax, 2.2f, 2.2f, 2.2f, Material{ glm::vec3(0.1f + 0.05f * j), 0.5f, 80.0f, 0.0f, 17 }); break;   // 루빅 큐브
    default: pbox(p, ax, 2.4f, 2.4f, 0.6f, Material{ glm::vec3(1.0f), 0.5f, 60.0f, 0.0f, 18 }); break;            // 팝잇
    }
}
static void propButter(int j, glm::vec3 p, bool ax) {          // 버터 둘 나란히 (가로로), 하양·노랑 번갈아
    const glm::vec3 BUT(0.98f, 0.93f, 0.72f), WHT(0.97f, 0.96f, 0.92f);
    pbutter(p, ax, 1.2f, 3.4f, 0.7f, j % 2 ? WHT : BUT, { -0.65f, 0.0f });
    pbutter(p, ax, 1.2f, 3.4f, 0.7f, j % 2 ? BUT : WHT, { 0.65f, 0.0f });
}
static void propKeyboard(int j, glm::vec3 p, bool ax) {
    pbox(p, ax, 2.3f, 2.3f, 1.1f, keycap(rainbow(j / 14.0f), LETTERS[j % 13]));
}
static void propIceCola(int j, glm::vec3 p, bool ax) {
    const glm::vec3 RED(0.85f, 0.08f, 0.1f);
    switch (j % 4) {
    case 0:       // 서 있는 콜라 캔 + 은색 뚜껑
        pbox(p - glm::vec3(0, 0.15f, 0), ax, 1.6f, 1.6f, 2.6f, candy(RED, 2.0f));
        pbox(p, ax, 1.4f, 1.4f, 0.15f, Material{ glm::vec3(0.8f), 0.8f, 90.0f, 0.0f, 16 });
        break;
    case 1:       // 체리 둘 + 꼭지
        pbox(p, ax, 1.3f, 1.3f, 1.3f, candy(RED * 1.1f), { 0.0f, -0.75f });
        pbox(p, ax, 1.3f, 1.3f, 1.3f, candy(RED * 1.1f), { 0.0f, 0.75f });
        bo::box(p + glm::vec3(0, 0.7f, 0), glm::vec3(0.18f, 1.4f, 0.18f), candy({ 0.3f, 0.6f, 0.15f }), false);
        break;
    case 2: pbox(p, ax, 1.9f, 1.9f, 1.9f, candy({ 0.95f, 0.15f, 0.2f })); break;              // 빨간 젤리 큐브
    default: pbutter(p, ax, 2.4f, 1.7f, 0.5f, glm::vec3(0.35f, 0.2f, 0.12f)); break;           // 초콜릿 바 (밟으면 금 가고 부서짐)
    }
}
static void propStud(int j, glm::vec3 p, bool ax) {        // 잼못타: 작은 스터드 판, 사이 밑에 킬 브릭
    const Material A = stud({ 0.92f, 0.60f, 0.74f }), B = stud({ 0.58f, 0.80f, 0.92f });
    pbox(p, ax, j % 3 == 2 ? 1.2f : 1.8f, 1.8f, 0.3f, j % 2 ? B : A);
    if (j % 2 == 0) {
        glm::vec3 c = p + (ax ? glm::vec3(1.7f, -1.6f, 0) : glm::vec3(0, -1.6f, 1.7f));
        killBox(c, fp(ax, 1.4f, 2.6f, 0.3f));
    }
}
static void propTruss(int j, glm::vec3 p, bool ax) {       // 철골: 좁은 빨간 H 빔(윗날개 폭 0.7m), 몇 칸마다 세로 트러스 기둥, 사이 밑에 킬 브릭
    const Material STEEL = bo::metal({ 0.78f, 0.22f, 0.16f }), GREY = bo::metal({ 0.45f, 0.46f, 0.5f });
    float L = j % 3 == 2 ? 1.6f : 3.0f;
    pbox(p, ax, L, 0.7f, 0.18f, STEEL);
    pbox(p - glm::vec3(0, 0.18f, 0), ax, L, 0.16f, 0.6f, STEEL);
    pbox(p - glm::vec3(0, 0.78f, 0), ax, L, 0.7f, 0.18f, STEEL);
    if (j % 4 == 0) {           // 세로 트러스: 기둥 둘 + 가로대 (장식, 안 단단함)
        glm::vec3 o = ax ? glm::vec3(0, 0, 1.6f) : glm::vec3(1.6f, 0, 0);
        bo::box(p + o + glm::vec3(0, -4.0f, 0), glm::vec3(0.25f, 12.0f, 0.25f), GREY, false);
        bo::box(p + o * 1.5f + glm::vec3(0, -4.0f, 0), glm::vec3(0.25f, 12.0f, 0.25f), GREY, false);
        for (int i = 0; i < 6; ++i) bo::box(p + o * 1.25f + glm::vec3(0, -9.0f + i * 2.0f, 0), glm::vec3(0.9f, 0.15f, 0.9f), GREY, false);
    }
    if (j % 2 == 1) killBox(p + (ax ? glm::vec3(1.75f, -2.2f, 0) : glm::vec3(0, -2.2f, 1.75f)), fp(ax, 1.2f, 3.0f, 0.3f));
}
static void propHoney(int j, glm::vec3 p, bool ax) {
    const glm::vec3 AMB(1.0f, 0.68f, 0.12f);
    if (j % 3 == 1) pbox(p, ax, 2.3f, 2.3f, 1.1f, keycap(AMB, LETTERS[j % 13]));
    else if (j % 3 == 2) {    // 꿀단지 (반투명 호박색 몸통 + 갈색 뚜껑)
        pbox(p - glm::vec3(0, 0.3f, 0), ax, 1.8f, 1.8f, 2.2f, candy(AMB * 0.95f));
        pbox(p, ax, 1.4f, 1.4f, 0.3f, candy({ 0.45f, 0.28f, 0.12f }));
    } else pbox(p, ax, 2.6f, 2.6f, 0.5f, candy({ 1.0f, 0.82f, 0.3f }));     // 벌집 판
}
static void propRainbowButter(int j, glm::vec3 p, bool ax) {   // 색 버터 막대 (진행 방향으로 길게, 좁은 외길)
    pbutter(p, ax, 3.0f, 1.3f, 0.7f, rainbow(j / 7.0f));
}
static void propStrawChoc(int j, glm::vec3 p, bool ax) {
    if (j % 3 == 2) {         // 마카롱: 분홍 껍질 둘 + 크림
        pbox(p - glm::vec3(0, 0.95f, 0), ax, 2.0f, 2.0f, 0.55f, candy({ 1.0f, 0.62f, 0.72f }));
        pbox(p - glm::vec3(0, 0.55f, 0), ax, 1.8f, 1.8f, 0.3f, candy({ 1.0f, 0.95f, 0.9f }));
        pbox(p, ax, 2.0f, 2.0f, 0.55f, candy({ 1.0f, 0.62f, 0.72f }));
    } else pbutter(p, ax, 2.4f, 1.7f, 0.5f, j % 2 ? glm::vec3(0.4f, 0.22f, 0.13f) : glm::vec3(1.0f, 0.6f, 0.68f));   // 초코 판·딸기 초코 판
}
static void propMintChoc(int j, glm::vec3 p, bool ax) {        // 아이스바 (판 + 나무 막대)
    glm::vec3 c = j % 2 ? glm::vec3(0.55f, 0.95f, 0.8f) : glm::vec3(0.3f, 0.18f, 0.12f);
    pbox(p, ax, 1.5f, 2.6f, 0.6f, candy(c));
    pbox(p - glm::vec3(0, 0.15f, 0), ax, 0.35f, 1.1f, 0.25f, candy({ 0.85f, 0.7f, 0.45f }), { 0.0f, 1.8f });
}
static void propHalloween(int j, glm::vec3 p, bool ax) {
    if (j % 2 == 0) {         // 호박 + 꼭지
        pbox(p, ax, 2.4f, 2.4f, 1.8f, candy({ 1.0f, 0.5f, 0.08f }));
        bo::box(p + glm::vec3(0, 0.25f, 0), glm::vec3(0.3f, 0.5f, 0.3f), candy({ 0.25f, 0.45f, 0.12f }), false);
    } else {                  // 보라 소용돌이 막대사탕 + 막대
        pbox(p, ax, 2.2f, 2.2f, 0.4f, candy({ 0.6f, 0.25f, 0.85f }, 1.0f));
        bo::box(p - glm::vec3(0, 2.0f, 0), glm::vec3(0.25f, 3.2f, 0.25f), candy({ 0.95f, 0.95f, 0.9f }));
    }
}
static void propChristmas(int j, glm::vec3 p, bool ax) {
    const glm::vec3 RED(0.85f, 0.12f, 0.15f), GRN(0.15f, 0.6f, 0.3f);
    if (j % 3 == 0) {         // 선물 상자 + 리본 십자
        glm::vec3 c = j % 2 ? GRN : RED;
        pbox(p, ax, 2.2f, 2.2f, 2.0f, candy(c));
        bo::box(p - glm::vec3(0, 1.0f, 0), fp(ax, 2.26f, 0.35f, 2.06f), candy({ 1.0f, 0.85f, 0.3f }), false);
        bo::box(p - glm::vec3(0, 1.0f, 0), fp(ax, 0.35f, 2.26f, 2.06f), candy({ 1.0f, 0.85f, 0.3f }), false);
    } else if (j % 3 == 1) pbox(p, ax, 2.3f, 2.3f, 1.1f, keycap(j % 2 ? RED : GRN, LETTERS[j % 13]));
    else pbox(p, ax, 1.0f, 3.2f, 0.8f, candy(RED, 1.0f));     // 사탕 지팡이 막대
}
static void propBlossom(int j, glm::vec3 p, bool ax) {
    if (j % 3 == 0) pbox(p, ax, 2.4f, 2.4f, 0.6f, Material{ glm::vec3(1.0f), 0.5f, 60.0f, 0.0f, 18 });
    else if (j % 3 == 1) pbox(p, ax, 2.3f, 2.3f, 1.1f, keycap({ 1.0f, 0.75f, 0.85f }, LETTERS[(j + 5) % 13]));
    else pbutter(p, ax, 1.3f, 3.2f, 0.7f, { 1.0f, 0.85f, 0.9f });
}

static const TowerTheme TOWER[SECTIONS] = {
    { { 0.95f, 0.55f, 0.70f }, { 1.0f, 0.6f, 0.8f }, propRainbowToy },     // 0  무지개 장난감 (분홍)
    { { 1.00f, 0.85f, 0.45f }, { 1.0f, 0.9f, 0.5f }, propButter },         // 1  버터 (노랑)
    { { 0.62f, 0.85f, 0.55f }, { 0.6f, 1.0f, 0.6f }, propKeyboard },       // 2  키보드 (연두)
    { { 0.35f, 0.78f, 0.82f }, { 0.4f, 1.0f, 1.0f }, propIceCola },        // 3  아이스 콜라 (청록)
    { { 0.45f, 0.24f, 0.32f }, { 1.0f, 1.0f, 1.0f }, propStud },           // 4  잼못타 1 (어두운 자주 + 하얀 네온)
    { { 1.00f, 0.70f, 0.25f }, { 1.0f, 0.8f, 0.3f }, propHoney },          // 5  꿀 (주황)
    { { 0.72f, 0.62f, 0.95f }, { 0.8f, 0.7f, 1.0f }, propRainbowButter },  // 6  무지개 버터 (보라)
    { { 1.00f, 0.62f, 0.72f }, { 1.0f, 0.5f, 0.6f }, propStrawChoc },      // 7  딸기 초코 (분홍 + 갈색)
    { { 0.28f, 0.30f, 0.45f }, { 1.0f, 0.4f, 0.3f }, propTruss },          // 8  철골 (남색 + 주황 네온)
    { { 0.40f, 0.85f, 0.72f }, { 0.5f, 1.0f, 0.8f }, propMintChoc },       // 9  민트 초코 (민트)
    { { 0.38f, 0.20f, 0.55f }, { 0.9f, 1.0f, 0.2f }, propHalloween },      // 10 할로윈 (보라 + 네온 노랑)
    { { 0.20f, 0.55f, 0.32f }, { 1.0f, 0.3f, 0.3f }, propChristmas },      // 11 크리스마스 (초록 + 빨강)
    { { 1.00f, 0.78f, 0.86f }, { 1.0f, 0.8f, 0.9f }, propBlossom },        // 12 벚꽃 (연분홍)
};

// 포털 6곳 (+x -x +y -y +z -z). 옆 넷은 구간 4·6·9·7 가운데 창 너머 3m 위, 위는 결승 판 위, 아래는 바닥 가운데
static const glm::vec3 PORTALS[6] = { { 40.0f, 57.8f, 0.0f }, { -40.0f, 81.8f, 0.0f }, { 0.0f, 173.5f, 0.0f },
                                      { 0.0f, 0.0f, 0.0f }, { 0.0f, 117.8f, 40.0f }, { 0.0f, 93.8f, -40.0f } };
static const int WINDOW_SECTION[4] = { 4, 6, 9, 7 };   // 면(0 +x 1 -x 2 +z 3 -z)마다 창이 난 구간

static void build() {
    bo::shell({ 0.9f, 0.7f, 0.78f }, { 0.95f, 0.50f, 0.52f });   // 바닥은 셰이더가 체크 격자로 (무늬 1)
    groupN = 0;
    groupStart = -1;
    roomT = 0.0f;
    killZones.clear();
    checkpoints.clear();
    cpIdx = 0;
    Model* tile = loadModel("assets/rooms/25/", "startile");

    // 탑 벽: 12m 띠마다 구간 색. 맨 아래 띠는 네 면 가운데 문, 창 구간은 창
    const float TOWER_TOP = BAND * (SECTIONS + 1) + 4.0f;
    for (int band = 0; band * BAND < TOWER_TOP; ++band) {
        const TowerTheme& t = TOWER[std::min(band, SECTIONS - 1)];
        Material wm{ t.wall, 0.12f, 24.0f, 0.0f, 14 };
        float y0 = band * BAND, y1 = std::min(TOWER_TOP, y0 + BAND);
        for (int f = 0; f < 4; ++f) {
            float hu = 0.0f, hy0 = 0.0f, hy1 = 0.0f;
            if (band == 0) { hu = 7.0f; hy0 = 0.0f; hy1 = 10.0f; }
            int ws = WINDOW_SECTION[f];
            float wy = landingTop(ws) + RISE * 7.5f;
            if (wy + 8.0f > y0 && wy - 1.0f < y1 && band != 0) { hu = 5.0f; hy0 = wy - 1.0f; hy1 = wy + 8.0f; }
            wallBand(f, y0, y1, wm, hu, hy0, hy1);
            if (band > 0) wallRect(f, -WALL, WALL, y0 - 0.2f, y0 + 0.2f, Material{ t.neon, 0.0f, 1.0f, 2.5f, 10 }, 0.12f, 0.12f, false);   // 띠 경계 네온
        }
    }

    // 나선 길: 구간마다 모서리 별 판(체크포인트) + 소품 발판 14개
    for (int k = 0; k < SECTIONS; ++k) {
        int side = k & 3;
        glm::vec3 s0 = sideStart(side), d = sideDir(side);
        bool ax = fabsf(d.x) > 0.5f;
        float y = landingTop(k);
        const TowerTheme& t = TOWER[k];
        bo::box(s0 + glm::vec3(0, y - 0.3f, 0), glm::vec3(4.6f, 0.6f, 4.6f), stud(t.wall));
        addModel(tile, TRS(s0 + glm::vec3(0, y, 0), glm::vec3(1.2f, 0.5f, 1.2f)), modelMaterial(glm::mix(t.wall, glm::vec3(1.0f), 0.3f)), true);
        checkpoints.push_back(s0 + glm::vec3(0, y, 0));
        for (int j = 0; j < STEPS; ++j) {
            glm::vec3 p = s0 + d * (2.0f * R * (j + 1) / (STEPS + 1)) + glm::vec3(0, y + RISE * (j + 1), 0);
            // 움직이는 발판: 잼못타 1 은 위아래, 무지개 버터·철골은 옆으로 미끄러짐, 할로윈 막대사탕은 위아래
            glm::vec3 across = ax ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
            int motion = 0;
            glm::vec3 amp(0.0f);
            float sp = 0.0f;
            if (k == 4 && j % 2 == 1) { motion = 1; amp = { 0.0f, 1.0f, 0.0f }; sp = 1.8f; }
            if (k == 6 && j % 3 == 1) { motion = 1; amp = across * 1.6f; sp = 1.3f; }
            if (k == 8 && j % 2 == 1) { motion = 1; amp = across * 1.8f; sp = 1.1f; }
            if (k == 8 && j % 4 == 2) { motion = 1; amp = { 0.0f, 1.2f, 0.0f }; sp = 1.5f; }
            if (k == 10 && j % 2 == 1) { motion = 1; amp = { 0.0f, 0.8f, 0.0f }; sp = 2.0f; }
            beginProp(k != 8, motion, amp, sp, j * 1.3f);      // 철골은 안 부서짐 (대신 움직이고 좁다)
            t.prop(j, p, ax);
            endProp();
        }
        bo::light(s0 + d * R + glm::vec3(0, y + 9.0f, 0) - glm::normalize(s0 + d * R) * 6.0f, t.neon * 1.4f, 22.0f);
    }

    // 창 앞 다리: 길 옆 1m 떨어진 스터드 판이 창을 지나 고리 3m 앞까지
    for (int f = 0; f < 4; ++f) {
        int ws = WINDOW_SECTION[f];
        float wy = landingTop(ws) + RISE * 7.5f;
        glm::vec3 n = faceNormal(f);
        glm::vec3 a = n * 28.6f + glm::vec3(0, wy - 0.4f, 0), b = n * 36.8f + glm::vec3(0, wy, 0);
        glm::vec3 lo = glm::min(a, b) - glm::vec3(fabsf(n.z), 0, fabsf(n.x)) * 1.5f, hi = glm::max(a, b) + glm::vec3(fabsf(n.z), 0, fabsf(n.x)) * 1.5f;
        bo::span(lo, hi, stud({ 1.0f, 1.0f, 1.0f }));
        wallRect(f, -5.0f, 5.0f, wy + 7.6f, wy + 8.0f, Material{ { 1.0f, 1.0f, 1.0f }, 0.0f, 1.0f, 3.0f, 10 }, -0.05f, 1.1f, false);   // 창 위 네온
    }

    // 결승: 마지막 모서리 판 → 키캡 "JAMMOTTA" → 버터 넷 → 회오리 점프 → 가운데 결승 판 + 무지개 아치, 위에 +y 고리
    //   회오리: 방 가운데 세로축을 반지름 7m 로 도는 사탕 발판 12개가 한 바퀴 돌며 0.7m 씩 오른다 (위에 서면 같이 돈다)
    {
        glm::vec3 c = sideStart(SECTIONS & 3);      // (R, R)
        float y = landingTop(SECTIONS);
        bo::box(c + glm::vec3(0, y - 0.3f, 0), glm::vec3(5.0f, 0.6f, 5.0f), stud({ 1.0f, 0.78f, 0.86f }));
        addModel(tile, TRS(c + glm::vec3(0, y, 0), glm::vec3(1.2f, 0.5f, 1.2f)), modelMaterial({ 1.0f, 0.85f, 0.9f }), true);
        checkpoints.push_back(c + glm::vec3(0, y, 0));
        const int WORD[8] = { 9, 8, 10, 10, 11, 2, 2, 8 };
        for (int i = 0; i < 8; ++i) {
            beginProp();
            bo::box({ R - 5.0f - i * 2.6f, y + 0.2f - 0.55f, R }, { 2.3f, 1.1f, 2.3f }, keycap(rainbow(i / 8.0f), WORD[i]));
            endProp();
        }
        for (int i = 0; i < 4; ++i) {
            beginProp();
            butter({ 0.0f, y + 0.15f * i, R - 3.4f - 3.8f * i }, { 1.4f, 0.7f, 3.2f }, i % 2 ? glm::vec3(0.97f, 0.96f, 0.92f) : glm::vec3(0.98f, 0.93f, 0.72f));
            endProp();
        }
        const int TW = 12;
        const float TR = 7.0f;
        for (int i = 0; i < TW; ++i) {
            float ph = PI * 0.5f + i * 2.0f * PI / TW;
            beginProp(true, 2, { TR, 0.0f, 0.0f }, 0.5f, ph, 1.6f);
            bo::box({ TR * cosf(ph), y + 0.8f + i * 0.7f - 0.25f, TR * sinf(ph) }, { 2.2f, 0.5f, 2.2f }, candy(rainbow(i / (float)TW), 1.0f));
            endProp();
        }
        float fy = y + 0.8f + TW * 0.7f + 0.1f;
        bo::box({ 0.0f, fy - 0.4f, 0.0f }, { 6.0f, 0.8f, 6.0f }, stud({ 1.0f, 0.9f, 0.95f }));
        bo::box({ 0.0f, (y - 2.0f + fy - 0.8f) * 0.5f, 0.0f }, { 1.2f, fy - 0.8f - (y - 2.0f), 1.2f }, candy({ 0.95f, 0.2f, 0.3f }, 1.0f));   // 회오리 가운데 사탕 기둥
        checkpoints.push_back({ 0.0f, fy, 0.0f });
        for (int i = 0; i < 6; ++i) {           // 무지개 아치: 안으로 갈수록 작은 ㄷ 자 여섯 겹 (천장 포털 자리 검사를 피해 직접 넣는다)
            Material m = candy(rainbow(i / 6.0f));
            float hw = 2.8f - i * 0.3f, h = 4.0f - i * 0.3f;
            localBoxes.push_back({ { -hw, fy + h * 0.5f, 0.0f }, { 0.3f, h, 0.4f }, m, false });
            localBoxes.push_back({ { hw, fy + h * 0.5f, 0.0f }, { 0.3f, h, 0.4f }, m, false });
            localBoxes.push_back({ { 0.0f, fy + h - 0.15f, 0.0f }, { hw * 2.0f + 0.3f, 0.3f, 0.4f }, m, false });
        }
        bo::light({ 0.0f, fy + 3.0f, 0.0f }, { 1.6f, 1.4f, 1.6f }, 18.0f);
        bo::light({ 0.0f, y + 4.0f, 0.0f }, { 1.4f, 0.9f, 1.2f }, 16.0f);
    }

    // 탑 안 바닥 전투장 엄폐물 (바닥 가운데 |x|,|z| < 8 은 비움): 큰 루빅 큐브·키캡·버터 덩어리 (버터는 안 부서짐)
    bo::box({ 15.0f, 1.6f, 14.0f }, { 3.2f, 3.2f, 3.2f }, Material{ glm::vec3(0.3f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -16.0f, 1.6f, -13.0f }, { 3.2f, 3.2f, 3.2f }, Material{ glm::vec3(0.4f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -14.0f, 1.0f, 15.0f }, { 3.0f, 2.0f, 3.0f }, keycap({ 0.6f, 0.8f, 1.0f }, 10));
    bo::box({ 16.0f, 1.0f, -15.0f }, { 3.0f, 2.0f, 3.0f }, keycap({ 1.0f, 0.75f, 0.85f }, 9));
    bo::box({ 0.0f, 0.9f, 18.0f }, { 7.0f, 1.8f, 2.4f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 0.0f, 0.0f, 13 });
    bo::box({ 0.0f, 0.9f, -18.0f }, { 7.0f, 1.8f, 2.4f }, Material{ { 0.97f, 0.96f, 0.92f }, 0.35f, 0.0f, 0.0f, 13 });
    bo::box({ 18.0f, 0.9f, 0.0f }, { 2.4f, 1.8f, 7.0f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 0.0f, 0.0f, 13 });
    bo::box({ -18.0f, 0.9f, 0.0f }, { 2.4f, 1.8f, 7.0f }, Material{ { 0.97f, 0.96f, 0.92f }, 0.35f, 0.0f, 0.0f, 13 });

    // 탑 밖 바닥: 큰 소품 몇 개 (창·꼭대기에서 보이는 이정표)
    bo::box({ 58.0f, 6.0f, 58.0f }, { 12.0f, 12.0f, 12.0f }, Material{ glm::vec3(0.2f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -58.0f, 0.4f, -58.0f }, { 14.0f, 0.8f, 14.0f }, Material{ glm::vec3(1.0f), 0.5f, 60.0f, 0.0f, 18 });
    bo::box({ -58.0f, 9.0f, 58.0f }, { 8.0f, 18.0f, 8.0f }, candy({ 0.85f, 0.08f, 0.1f }, 2.0f));
    bo::box({ 58.0f, 2.0f, -50.0f }, { 22.0f, 4.0f, 7.0f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 0.0f, 0.0f, 13 });   // 거대 버터 (안 부서짐)
    for (int i = 0; i < 3; ++i)
        bo::box({ -66.0f + i * 7.0f, 2.5f, 0.0f + 40.0f }, { 6.0f, 5.0f, 6.0f }, keycap(rainbow(i / 3.0f), i == 0 ? 13 : (i == 1 ? 8 : 12)));   // W A S 키캡
}

// 하늘 돔 (room_25.frag 무늬 12): 복숭아 위 → 회보라 아래. 구조물 다음에 그려 빈 곳만 채운다
static void draw() {
    if (shadowPass) return;
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 12, SEGS = 16;
        auto P = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(300.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 12 });
    glDepthMask(GL_TRUE);
}

REGISTER_ROOM(RoomDef{ 25, "JAMMOTTA", "rooms/room_25.frag", build, update, draw, STYLE_OW, PORTALS });
