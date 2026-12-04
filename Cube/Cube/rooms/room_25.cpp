// 25번 칸: "잼못타" — 잼민이는 못 깨는 타워(원작 구조) + 왁뿌타(Wax ASMR Tower) 소품 (파쿠르 방)
//   원작 클리어 영상(youtu.be/dcdK0ixgiZ8)대로: 좁은 속 빈 사각 통을 위로 오른다. 벽은 스터드 + 네모 돌기, 구간마다 색
//   (빨강 → 회색·흰 → 연두 → 베이지 → 보라 → 청록 → 검정) → 꼭대기 구름 위 파스텔 판 길 → 결승 방(흰 소파·벚꽃 나무)
//   아래 전투장(벽 |x|,|z| = 30, 높이 16, 네 면 문)이 빨강 구간: 벽 따라 계단 → 보 → 천장 구멍 속 트러스로 통(폭 20m)에 들어감
//   장애물: 흰 격자 트러스(붙어서 W 로 기어오름), 통을 가로지르는 보(스터드·네온·점선·킬 바), 벽 돌기, 네온 가로대·십자 판,
//           미로 판, 움직이는 판, 보라 구간 회오리(가운데 축을 도는 발판), 사이사이 왁뿌 소품(밟으면 재질 소리 + 금 가고 부서지지만 발판은 남음, 6초 비우면 다시 말랑)
//   체크포인트: 구간 시작마다 검은 별 판. 킬 브릭(빨강 네온)에 닿으면 마지막 별 판으로
//   포털: 옆 넷은 전투장 안 공중, 위는 결승 방 위, 아래는 바닥 가운데 (PORTALS)
// 무늬 (room_25.frag): 1 바닥 체크 · 5 Meshy 별 타일 · 8 스터드 · 10 네온 · 11 킬 브릭 · 12 하늘 돔 · 13 왁스(버터·공)
//                     15 키캡(글자) · 16 사탕 플라스틱 · 17 루빅 큐브 · 18 팝잇 · 19 돌기 벽 · 20 트러스. 8·13·15~18 은 shininess 0~1 = 금
// 웹스윙 고리 자리 (아직 안 만듦, 통 가운데, 방 좌표): (0, 30, 0) (0, 45, 0) (0, 60, 0) (0, 75, 0) (0, 90, 0) (0, 105, 0)
//   (0, 120, 0) (0, 135, 0) (0, 150, 0) (0, 165, 20)   ※ 회오리(보라) 높이는 가운데 기둥이 있어 피한다
#include "blockout.h"

static Material stud(glm::vec3 c) { return Material{ c, 0.2f, 24.0f, 0.0f, 8 }; }

// ---------- 왁뿌 소품 묶음 ----------
// 소품 하나(상자 여러 개)가 한 묶음: 밟고 서 있으면 다 같이 금이 번지다(재질 shininess = 금 0~1) 부서진다 (파편이 튀고 금이 꽉 차지만 발판은 남는다). 몇 초 비워 두면 다시 말랑해진다.
// 묶음은 움직일 수도 있다 (왕복·회오리). 위에 선 플레이어를 같이 옮긴다. 상자는 Box::owner = &groups[i] 로 찾는다
static const float WAX_HEAL = 6.0f;      // 부서진 소품을 이만큼(초) 안 밟으면 다시 말랑
static const int MAX_GROUPS = 1024;
struct Group {
    float crack = 0.0f, healT = 0.0f, stepT = 0.0f, life = 1.0f;   // life: 계속 서 있으면 이만큼(초) 뒤에 부서짐
    bool wasOn = false, breakable = true, broken = false;
    int snd = 0;                    // 소리 재질: SND_NAMES 번호
    int motion = 0;                 // 0 가만히, 1 왕복 off = amp * sin(speed t + phase), 2 회오리 (방 가운데 세로축 둘레, 반지름 amp.x)
    glm::vec3 amp{ 0.0f }, off{ 0.0f };
    float speed = 0.0f, phase = 0.0f;
};
static Group groups[MAX_GROUPS];
static const char* SND_NAMES[] = { "wax", "candy", "key", "popit", "plastic" };
static int sndOf(int pattern) { return pattern == 13 ? 0 : pattern == 16 ? 1 : pattern == 15 ? 2 : pattern == 18 ? 3 : 4; }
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
    bool sndSet = false;
    for (int i = groupStart; i < (int)localBoxes.size(); ++i) {
        Box& b = localBoxes[i];
        if (b.mat.pattern == 11) continue;
        if (!sndSet && b.solid) { g.snd = sndOf(b.mat.pattern); sndSet = true; }   // 처음 단단한 상자 재질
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
    int n = (int)glm::clamp(b.size.x * b.size.y * b.size.z * 3.0f, 4.0f, 12.0f);   // 겉 부스러기만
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
#define SFX "../rooms/25/sfx/"   // 소리는 방 폴더에 (assets/sounds/ 기준 경로)
// 발밑이 왁뿌 소품이면 그 재질로 착지·걸음 소리 (스터드 판·벽 돌기·바닥 같은 일반 바닥은 조용). 부서진 왁스 소품은 더 크게 바삭
static void groundSound(float dt) {
    static bool wasGround = false;
    static float stepT = 0.0f;
    bool g = player.onGround && !player.dead;
    const Box* under = nullptr;
    if (g) {
        float best = -1e9f;
        for (const Box& b : boxes) {
            if (!b.solid || b.hidden) continue;
            glm::vec3 lo = b.bmin(), hi = b.bmax();
            if (player.pos.x < lo.x - PLAYER_R || player.pos.x > hi.x + PLAYER_R || player.pos.z < lo.z - PLAYER_R || player.pos.z > hi.z + PLAYER_R) continue;
            if (fabsf(player.pos.y - hi.y) < 0.3f && hi.y > best) { best = hi.y; under = &b; }
        }
    }
    int pat = under ? under->mat.pattern : 0;
    if (pat != 13 && pat != 15 && pat != 16 && pat != 17 && pat != 18) { wasGround = g; return; }   // 왁뿌 소품(왁스·키캡·사탕·루빅·팝잇)만 소리, 일반 바닥은 조용
    int kind = sndOf(pat);
    bool cracked = under && under->mat.shininess >= 0.99f && under->mat.shininess <= 1.0f;
    auto play = [&](const char* what, float vol) {
        playSound(std::string(SFX) + SND_NAMES[kind] + "_" + what + std::to_string(1 + rand() % (what[0] == 'l' ? 6 : 8)), vol, frand(0.85f, 1.18f));
    };
    float spd = glm::length(glm::vec2(player.vel.x, player.vel.z));
    if (g && !wasGround) { play("land", 1.5f); if (cracked) play("crackle", 1.0f); stepT = frand(0.18f, 0.3f); }
    else if (g && spd > 1.0f && (stepT -= dt) <= 0.0f) {
        play("step", cracked ? 1.3f : 1.0f);
        stepT = frand(0.2f, 0.34f) * (spd > 7.0f ? 0.7f : 1.0f);
    }
    wasGround = g;
}
static void update(float dt) {
    roomT += dt;
    obbyUpdate();
    glm::mat4 M = roomToWorld();
    glm::mat3 R3(M);
    bool upright = glm::dot(R3 * glm::vec3(0, 1, 0), glm::vec3(0, 1, 0)) > 0.99f;
    static glm::vec3 dW[MAX_GROUPS];
    static bool on[MAX_GROUPS], breakNow[MAX_GROUPS], back[MAX_GROUPS];
    for (int g = 0; g < groupN; ++g) {
        glm::vec3 o = groupOffset(groups[g], roomT);
        dW[g] = R3 * (o - groups[g].off);
        groups[g].off = o;
        on[g] = breakNow[g] = back[g] = false;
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
        b.center += dW[g];
    }
    // 2) 묶음마다 소리 · 금 · 부서짐 · 다시 말랑
    auto sfx = [](const Group& w, const char* what, int n, float vol) {
        playSound(std::string(SFX) + SND_NAMES[w.snd] + "_" + what + std::to_string(1 + rand() % n), vol, frand(0.88f, 1.15f));
    };
    groundSound(dt);
    for (int g = 0; g < groupN; ++g) {
        Group& w = groups[g];
        bool o = on[g] && player.onGround;
        if (o && !w.wasOn && w.breakable && !w.broken) w.crack = std::min(1.0f, w.crack + 0.25f);   // 착지하면 바로 쩍
        w.wasOn = o;
        if (!w.breakable) continue;
        if (!w.broken) {
            float before = w.crack;
            if (o) w.crack += dt / w.life;
            for (float th : { 0.5f, 0.8f })                   // 금이 번질 때 바스락
                if (before < th && w.crack >= th && w.crack < 1.0f) sfx(w, "crackle", 8, 1.2f);
            if (w.crack >= 1.0f) { w.crack = 1.0f; w.broken = true; breakNow[g] = true; sfx(w, "break", 2, 1.6f); }
        }
        // 부서진 채로 두고, 한동안 아무도 안 밟으면 다시 말랑해진다
        w.healT = (w.broken && !o) ? w.healT + dt : 0.0f;
        if (w.healT > WAX_HEAL) { w.broken = false; w.crack = 0.0f; w.healT = 0.0f; back[g] = true; }
    }
    // 3) 상자에 반영: 파편만 튀고 발판은 남는다
    static bool once[MAX_GROUPS];
    for (int g = 0; g < groupN; ++g) once[g] = false;
    for (Box& b : boxes) {
        const Group* gp = (const Group*)b.owner;
        if (gp < g0 || gp >= g0 + groupN) continue;
        int g = (int)(gp - g0);
        if (!groups[g].breakable) continue;
        if (breakNow[g] && !b.hidden) shatter(b);
        if (back[g] && !once[g]) { playSoundAt(std::string(SFX "heal") + std::to_string(1 + rand() % 3), b.center, 0.9f, frand(0.9f, 1.2f), 40.0f); once[g] = true; }
        b.mat.shininess = std::min(groups[g].crack, 1.0f);
    }
}

// ---------- 체크포인트 · 킬 브릭 (방 좌표) ----------
struct AABB { glm::vec3 lo, hi; };
static std::vector<AABB> killZones;
static std::vector<AABB> trusses;       // 기어오르는 트러스 (방 좌표)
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
            return;
        }
    // 트러스: 몸이 닿아 있으면 W 로 기어오르고, 손을 떼면 천천히 미끄러진다 (로블록스 트러스처럼)
    bool climb = glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS;
    for (const AABB& t : trusses) {
        float dx = std::max({ t.lo.x - p.x, 0.0f, p.x - t.hi.x }), dz = std::max({ t.lo.z - p.z, 0.0f, p.z - t.hi.z });
        if (dx * dx + dz * dz < (PLAYER_R + 0.15f) * (PLAYER_R + 0.15f) && p.y < t.hi.y + 0.05f && p.y + PLAYER_H > t.lo.y) {
            player.vel.y = climb ? 5.0f : std::max(player.vel.y, -1.5f);
            break;
        }
    }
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
// ---------- 원작 잼못타 탑 ----------
// 아래 전투장: 벽 |x|,|z| = 30~31, 천장판 y 16~17 (가운데 20m 구멍). 위 통: 벽 |x|,|z| = 10~11, 17 ~ 꼭대기
static const float AW = 30.0f;          // 전투장 벽 안쪽
static const float AH = 16.0f;          // 전투장 천장판 아랫면
static const float SW = 10.0f;          // 통 벽 안쪽
static const float RING = 7.5f;         // 통 안 길(발판 가운데)이 도는 사각의 반

// 길 커서: p = 지금 디딘 윗면 가운데, dir = 진행 방향 (반시계: +x 벽에서 +z → +z 벽에서 -x → -x 벽에서 -z → -z 벽에서 +x)
static const glm::vec3 DIRS[4] = { { 0, 0, 1 }, { -1, 0, 0 }, { 0, 0, -1 }, { 1, 0, 0 } };
struct Cur { glm::vec3 p; int dir; float ring; };
static bool axX(const Cur& c) { return fabsf(DIRS[c.dir].x) > 0.5f; }
// 한 걸음 앞 자리. 링 밖으로 나가면 모서리에서 멈추고 다음부터 왼쪽으로 꺾는다
static glm::vec3 stepOn(Cur& c, float dist) {
    glm::vec3 d = DIRS[c.dir], q = c.p + d * dist;
    int a = fabsf(d.x) > 0.5f ? 0 : 2;
    if (fabsf(q[a]) > c.ring) { q[a] = glm::sign(q[a]) * c.ring; c.dir = (c.dir + 1) & 3; }
    return q;
}
static glm::vec3 wallNormalAt(glm::vec3 q) {     // 가장 가까운 벽 쪽 (바깥 방향)
    return fabsf(q.x) >= fabsf(q.z) ? glm::vec3(glm::sign(q.x), 0, 0) : glm::vec3(0, 0, glm::sign(q.z));
}
static int ccwDirAt(glm::vec3 q) {
    if (fabsf(q.x) >= fabsf(q.z)) return q.x > 0.0f ? 0 : 2;
    return q.z > 0.0f ? 1 : 3;
}

static const Material NEON{ { 1.0f, 1.0f, 1.0f }, 0.0f, 1.0f, 3.0f, 10 };
static const Material TRUSS{ { 0.95f, 0.95f, 0.97f }, 0.3f, 30.0f, 0.0f, 20 };

// 떠 있는 판 n 개. move 1 = 하나 걸러 위아래, 2 = 하나 걸러 옆으로
static void plates(Cur& c, int n, const Material& m, float rise = 0.75f, float size = 2.0f, int move = 0) {
    for (int i = 0; i < n; ++i) {
        bool ax = axX(c);
        glm::vec3 q = stepOn(c, size + 1.3f);
        q.y = c.p.y + rise;
        bool mv = move && i % 2 == 1;
        glm::vec3 amp = move == 1 ? glm::vec3(0, 1.0f, 0) : (ax ? glm::vec3(0, 0, 1.4f) : glm::vec3(1.4f, 0, 0));
        if (mv) beginProp(false, 1, amp, 1.6f, i * 1.7f);
        bo::box(q - glm::vec3(0, 0.2f, 0), glm::vec3(size, 0.4f, size), m);
        if (mv) endProp();
        c.p = q;
    }
}
// 벽에 붙은 작은 돌기 n 개 (1m 네모, 0.8m 씩 오름)
static void ledges(Cur& c, int n, const Material& m) {
    for (int i = 0; i < n; ++i) {
        glm::vec3 q = stepOn(c, 2.3f);
        q.y = c.p.y + 0.8f;
        glm::vec3 o = wallNormalAt(q);
        glm::vec3 nub = q;
        if (o.x != 0.0f) nub.x = o.x * (SW - 0.5f); else nub.z = o.z * (SW - 0.5f);
        bo::box(nub - glm::vec3(0, 0.25f, 0), glm::vec3(1.0f, 0.5f, 1.0f), m);
        c.p = nub;
    }
    glm::vec3 o = wallNormalAt(c.p);       // 다음은 다시 링 위에서
    if (o.x != 0.0f) c.p.x = o.x * c.ring; else c.p.z = o.z * c.ring;
}
// 통을 가로지르는 보 (맞은편 링까지). kind 0 스터드 판, 1 네온, 2 점선(끊긴 조각), 3 킬 바를 넘어가는 판
static void beam(Cur& c, int kind, const Material& m) {
    glm::vec3 in = DIRS[(c.dir + 1) & 3];
    bool ax = fabsf(in.x) > 0.5f;
    float L = 2.0f * c.ring, y = c.p.y + 0.3f;
    glm::vec3 a = c.p + in * 1.5f;
    float len = L - 3.0f;
    if (kind == 2) {
        for (float s = 0.0f; s + 0.9f <= len; s += 1.5f)
            bo::box(a + in * (s + 0.45f) + glm::vec3(0, y - c.p.y - 0.15f, 0), fp(ax, 0.9f, 0.45f, 0.3f), m);
    } else {
        bo::box(a + in * (len * 0.5f) + glm::vec3(0, y - c.p.y - 0.15f, 0), fp(ax, len, kind == 1 ? 0.6f : 0.9f, 0.3f), kind == 1 ? NEON : m);
        if (kind == 3)
            for (float k : { 0.3f, 0.6f }) killBox(a + in * (len * k) + glm::vec3(0, y - c.p.y + 0.25f, 0), fp(ax, 0.35f, 1.3f, 0.5f));
    }
    c.p = c.p + in * L;
    c.p.y = y;
    c.dir = (c.dir + 2) & 3;
}
// 흰 격자 트러스: 붙어서 W 를 누르면 기어오른다. 꼭대기가 다음 디딤
static void truss(Cur& c, float h) {
    glm::vec3 q = stepOn(c, 2.2f);
    glm::vec3 lo(q.x - 0.6f, c.p.y - 0.6f, q.z - 0.6f), hi(q.x + 0.6f, c.p.y + h, q.z + 0.6f);
    bo::span(lo, hi, TRUSS);
    trusses.push_back({ lo, hi });
    c.p = glm::vec3(q.x, hi.y, q.z);
}
// 하얀 네온 가로대 n 개 (좁은 막대를 하나씩 건너뜀)
static void rungs(Cur& c, int n) {
    for (int i = 0; i < n; ++i) {
        bool ax = axX(c);
        glm::vec3 q = stepOn(c, 1.7f);
        q.y = c.p.y + 0.35f;
        bo::box(q - glm::vec3(0, 0.15f, 0), fp(ax, 0.35f, 2.4f, 0.3f), NEON);
        c.p = q;
    }
}
// 네온 십자가 박힌 판
static void crossPlates(Cur& c, int n, const Material& m) {
    for (int i = 0; i < n; ++i) {
        glm::vec3 q = stepOn(c, 3.9f);
        q.y = c.p.y + 0.75f;
        bo::box(q - glm::vec3(0, 0.25f, 0), glm::vec3(3.0f, 0.5f, 3.0f), m);
        bo::box(q + glm::vec3(0, 0.02f, 0), glm::vec3(2.6f, 0.06f, 0.45f), NEON, false);
        bo::box(q + glm::vec3(0, 0.02f, 0), glm::vec3(0.45f, 0.06f, 2.6f), NEON, false);
        c.p = q;
    }
}
// 왁뿌 소품 n 개 (부서짐). move 1 이면 하나 걸러 위아래
static void props(Cur& c, int n, void (*fn)(int, glm::vec3, bool), int move = 0) {
    for (int i = 0; i < n; ++i) {
        bool ax = axX(c);
        glm::vec3 q = stepOn(c, 3.4f);
        q.y = c.p.y + 0.8f;
        bool mv = move && i % 2 == 1;
        beginProp(true, mv ? 1 : 0, glm::vec3(0, 1.0f, 0), 1.6f, i * 1.3f);
        fn(i, q, ax);
        endProp();
        c.p = q;
    }
}
// 왁스 공(말랑한 둥근 덩어리) n 개
static void balls(Cur& c, int n, glm::vec3 col) {
    for (int i = 0; i < n; ++i) {
        glm::vec3 q = stepOn(c, 3.0f);
        q.y = c.p.y + 0.7f;
        beginProp();
        bo::box(q - glm::vec3(0, 0.9f, 0), glm::vec3(1.8f), Material{ col * (0.9f + 0.1f * (i % 2)), 0.35f, 0.0f, 0.0f, 13 });
        endProp();
        c.p = q;
    }
}
// 바닥 미로 판 (그려진 미로: 낮은 장식 벽)
static void maze(Cur& c, const Material& floor, glm::vec3 lineCol, unsigned seed) {
    glm::vec3 q = stepOn(c, 4.3f);
    q.y = c.p.y + 0.4f;
    bo::box(q - glm::vec3(0, 0.25f, 0), glm::vec3(5.0f, 0.5f, 5.0f), floor);
    std::mt19937 r(seed);
    Material lm{ lineCol, 0.2f, 24.0f, 0.0f, 8 };
    for (int i = 0; i < 9; ++i) {
        float u = (int)(r() % 5) - 2.0f, v = (int)(r() % 4) - 1.5f, L = 1.0f + (r() % 3);
        glm::vec3 s = r() % 2 ? glm::vec3(L, 0.12f, 0.2f) : glm::vec3(0.2f, 0.12f, L);
        bo::box(q + glm::vec3(u, 0.06f, v), s, lm, false);
    }
    c.p = q;
}
// 체크포인트: 스터드 판 + 검은 별 젤리 타일
static void checkpoint(Cur& c, Model* tile, glm::vec3 col) {
    glm::vec3 q = stepOn(c, 3.4f);
    q.y = c.p.y + 0.5f;
    bo::box(q - glm::vec3(0, 0.3f, 0), glm::vec3(3.4f, 0.6f, 3.4f), stud(col));
    addModel(tile, TRS(q, glm::vec3(1.0f, 0.5f, 1.0f)), modelMaterial(glm::mix(col, glm::vec3(1.0f), 0.35f)), true);
    checkpoints.push_back(q);
    c.p = q;
}
// 회오리: 가운데 사탕 기둥을 반지름 4.2m 로 도는 발판 n 개가 한 칸씩 오른다 (위에 서면 같이 돈다). 나가는 판은 마지막 다음 칸 자리
static void tornado(Cur& c, int n) {
    const float TR = 4.2f, DA = 0.6f;
    float a0 = atan2f(c.p.z, c.p.x), y = c.p.y;
    for (int i = 0; i < n; ++i) {
        float ph = a0 + i * DA;
        beginProp(true, 2, { TR, 0.0f, 0.0f }, 0.45f, ph, 1.6f);
        bo::box({ TR * cosf(ph), y + 0.7f * (i + 1) - 0.25f, TR * sinf(ph) }, { 2.0f, 0.5f, 2.0f }, candy(rainbow(i / (float)n), 1.0f));
        endProp();
    }
    float top = y + 0.7f * (n + 1);
    bo::span({ -0.5f, y - 4.0f, -0.5f }, { 0.5f, top + 1.0f, 0.5f }, candy({ 0.95f, 0.2f, 0.3f }, 1.0f));
    float ae = a0 + DA * n;
    glm::vec3 e(6.6f * cosf(ae), top, 6.6f * sinf(ae));
    bo::box(e - glm::vec3(0, 0.2f, 0), glm::vec3(2.6f, 0.4f, 2.6f), stud({ 1.0f, 0.8f, 0.95f }));
    c.p = e;
    c.dir = ccwDirAt(e);
}

// 벽 한 면 조각 (면 0 +x 1 -x 2 +z 3 -z, 안쪽 면 w, 두께 1). u 는 면 위 가로 좌표
static void wallRect(int f, float w, float u0, float u1, float y0, float y1, const Material& m) {
    if (u1 - u0 < 0.01f || y1 - y0 < 0.01f) return;
    glm::vec3 a, b;
    switch (f) {
    case 0: a = { w, y0, u0 }; b = { w + 1.0f, y1, u1 }; break;
    case 1: a = { -w - 1.0f, y0, u0 }; b = { -w, y1, u1 }; break;
    case 2: a = { u0, y0, w }; b = { u1, y1, w + 1.0f }; break;
    default: a = { u0, y0, -w - 1.0f }; b = { u1, y1, -w }; break;
    }
    bo::span(a, b, m);
}
static Material wallMat(glm::vec3 c) { return Material{ c, 0.2f, 24.0f, 0.0f, 19 }; }

// 포털 6곳 (+x -x +y -y +z -z): 옆 넷은 전투장 안 높이 7m, 위는 결승 방 위 (build 가 채움), 아래는 바닥 가운데
static glm::vec3 PORTALS[6] = { { 20.0f, 7.0f, 0.0f }, { -20.0f, 7.0f, 0.0f }, { 0.0f, 170.0f, 40.0f },
                                { 0.0f, 0.0f, 0.0f }, { 0.0f, 7.0f, 20.0f }, { 0.0f, 7.0f, -20.0f } };

static void build() {
    bo::shell({ 0.9f, 0.7f, 0.78f }, { 0.95f, 0.50f, 0.52f });   // 바닥은 셰이더가 체크 격자로 (무늬 1)
    groupN = 0;
    groupStart = -1;
    roomT = 0.0f;
    killZones.clear();
    checkpoints.clear();
    trusses.clear();
    cpIdx = 0;
    Model* tile = loadModel("assets/rooms/25/", "startile");

    // 구간 색 (원작 순서): 빨강 → 회색·흰 → 연두 → 베이지 → 보라 → 청록 → 검정
    const glm::vec3 COL[7] = { { 0.92f, 0.50f, 0.50f }, { 0.78f, 0.79f, 0.82f }, { 0.62f, 0.85f, 0.64f }, { 0.86f, 0.80f, 0.60f },
                               { 0.66f, 0.52f, 0.90f }, { 0.22f, 0.78f, 0.76f }, { 0.22f, 0.23f, 0.27f } };
    const glm::vec3 LIGHTC[7] = { { 1.0f, 0.75f, 0.75f }, { 1.0f, 1.0f, 1.0f }, { 0.75f, 1.0f, 0.75f }, { 1.0f, 0.95f, 0.7f },
                                  { 0.9f, 0.7f, 1.0f }, { 0.6f, 1.0f, 1.0f }, { 0.7f, 0.75f, 1.0f } };
    auto S = [&](int k, float lift = 1.0f) { return stud(glm::mix(COL[k], glm::vec3(1.0f), 0.25f) * lift); };
    float secY[8];

    // 0 빨강 (전투장): 별 판 → +x 벽 따라 분홍 계단 → +z 벽 → 안쪽으로 보 → 천장 구멍 속 트러스로 통에 들어감
    secY[0] = 0.0f;
    Cur c{ { 26.0f, 0.0f, -24.0f }, 0, 26.0f };
    checkpoint(c, tile, COL[0]);
    plates(c, 14, S(0), 0.55f, 2.2f);
    plates(c, 8, S(0, 0.95f), 0.55f, 2.2f);
    {
        glm::vec3 in = DIRS[2];
        bo::box(c.p + in * 7.6f + glm::vec3(0, 0.15f, 0), glm::vec3(0.9f, 0.3f, 12.0f), S(0));
        c.p += in * 13.6f;
        c.p.y += 0.3f;
        c.dir = 2;
        c.ring = 100.0f;
        truss(c, 22.0f - c.p.y);
        c.ring = RING;
        c.dir = 1;
    }
    plates(c, 5, S(0), 0.75f);
    ledges(c, 6, S(0, 0.9f));
    beam(c, 0, S(0));
    plates(c, 3, S(0));
    truss(c, 6.0f);

    // 1 회색·흰: 네온 보, 키캡 길, 네온 가로대, 점선 보, 벽 돌기, 트러스
    secY[1] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[1]);
    beam(c, 1, S(1));
    props(c, 4, propKeyboard);           // 키캡 길
    rungs(c, 8);
    beam(c, 2, S(1, 1.1f));
    ledges(c, 5, S(1));
    truss(c, 5.0f);

    // 2 연두: 무지개 장난감 왁뿌 소품, 킬 바 보, 옆으로 움직이는 판, 트러스
    secY[2] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[2]);
    props(c, 6, propRainbowToy, 1);
    beam(c, 3, S(2));
    plates(c, 4, S(2), 0.75f, 2.0f, 2);
    truss(c, 6.0f);

    // 3 베이지: 버터, 미로 판, 키캡, 벽 돌기, 트러스
    secY[3] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[3]);
    props(c, 6, propButter);
    maze(c, S(3, 1.1f), COL[3] * 0.6f, 33u);
    props(c, 5, propKeyboard);
    ledges(c, 4, S(3));
    truss(c, 5.0f);

    // 4 보라: 네온 십자 판, 왁스 공, 회오리, 점선 보, 트러스
    secY[4] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[4]);
    crossPlates(c, 3, S(4));
    balls(c, 3, { 0.78f, 0.68f, 1.0f });
    tornado(c, 10);
    beam(c, 2, S(4, 1.1f));
    truss(c, 5.0f);

    // 5 청록: 트러스 이어 타기, 작은 판, 네온 가로대, 벽 돌기, 네온 보, 키캡 길
    secY[5] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[5]);
    truss(c, 5.0f);
    plates(c, 2, S(5), 0.5f, 1.4f);
    truss(c, 5.0f);
    rungs(c, 8);
    ledges(c, 6, S(5));
    beam(c, 1, S(5));
    props(c, 4, propKeyboard);           // 키캡 길

    // 6 검정: 점선 보, 벽 돌기, 트러스, 킬 바 보, 트러스, 옆으로 움직이는 작은 판
    secY[6] = c.p.y - 1.0f;
    checkpoint(c, tile, COL[6]);
    beam(c, 2, S(6, 1.6f));
    ledges(c, 6, S(6, 1.4f));
    truss(c, 6.0f);
    beam(c, 3, S(6, 1.4f));
    truss(c, 6.0f);
    plates(c, 4, S(6, 1.5f), 0.75f, 1.6f, 2);
    const float TOWER_TOP = c.p.y + 2.0f;
    truss(c, 4.5f);                      // 마지막 트러스 꼭대기는 통 벽보다 높다
    secY[7] = TOWER_TOP;

    // 구름 위: 통 밖으로 파스텔 판 길 → 결승 방 (흰 소파·벚꽃 나무), 위에 +y 고리
    {
        glm::vec3 o = wallNormalAt(c.p);
        glm::vec3 side(o.z, 0, -o.x);
        float d0 = glm::dot(c.p, o);
        glm::vec3 base = c.p - o * d0;          // 통 가운데 축 위 같은 높이
        float y = c.p.y;
        const glm::vec3 PAST[6] = { { 1, 1, 1 }, { 1.0f, 0.75f, 0.8f }, { 0.85f, 0.75f, 1.0f }, { 0.75f, 0.95f, 0.8f }, { 1.0f, 0.95f, 0.7f }, { 1, 1, 1 } };
        for (int i = 0; i < 6; ++i) {
            y += 0.3f;
            bo::box(base + o * (d0 + 3.6f + i * 3.8f) + side * (i % 2 ? 0.8f : -0.8f) + glm::vec3(0, y - 0.25f, 0) - glm::vec3(0, c.p.y, 0), glm::vec3(2.8f, 0.5f, 2.8f), stud(PAST[i]));
        }
        float rd = d0 + 3.6f + 6 * 3.8f + 7.0f;          // 방 가운데까지
        glm::vec3 rc = base - glm::vec3(0, c.p.y, 0) + o * rd + glm::vec3(0, y + 0.3f, 0);
        const Material FLOOR = stud({ 0.88f, 0.92f, 0.98f }), WALLC = stud({ 0.8f, 0.86f, 0.95f });
        bo::box(rc - glm::vec3(0, 0.3f, 0), glm::vec3(14.0f, 0.6f, 14.0f), FLOOR);
        checkpoints.push_back(rc);
        bo::box(rc + o * 7.2f + glm::vec3(0, 1.5f, 0), fp(fabsf(side.x) > 0.5f, 14.0f, 0.5f, 3.0f), WALLC);
        bo::box(rc + side * 7.2f + glm::vec3(0, 1.5f, 0), fp(fabsf(o.x) > 0.5f, 14.0f, 0.5f, 3.0f), WALLC);
        bo::box(rc - side * 7.2f + glm::vec3(0, 1.5f, 0), fp(fabsf(o.x) > 0.5f, 14.0f, 0.5f, 3.0f), WALLC);
        // 소파 둘 (마주 봄) + 탁자
        const Material SOFA = candy({ 0.96f, 0.96f, 0.98f }), PILLOW = candy({ 0.85f, 0.85f, 0.9f });
        for (float s : { -1.0f, 1.0f }) {
            glm::vec3 sc = rc + side * (s * 3.2f) + o * 2.0f;
            bool sx = fabsf(side.x) > 0.5f;     // 소파 길이 방향 = o
            bo::box(sc + glm::vec3(0, 0.35f, 0), sx ? glm::vec3(1.4f, 0.7f, 3.4f) : glm::vec3(3.4f, 0.7f, 1.4f), SOFA);
            bo::box(sc + side * (s * 0.6f) + glm::vec3(0, 1.0f, 0), sx ? glm::vec3(0.3f, 1.0f, 3.4f) : glm::vec3(3.4f, 1.0f, 0.3f), SOFA);
            bo::box(sc + side * (s * 0.3f) + glm::vec3(0, 0.9f, 0), sx ? glm::vec3(0.4f, 0.5f, 1.2f) : glm::vec3(1.2f, 0.5f, 0.4f), PILLOW);
        }
        bo::box(rc + o * 2.0f + glm::vec3(0, 0.35f, 0), glm::vec3(1.6f, 0.7f, 1.6f), candy({ 0.9f, 0.92f, 0.96f }));
        // 벚꽃 나무 (구석)
        glm::vec3 tc = rc + o * 5.0f + side * 5.0f;
        bo::box(tc + glm::vec3(0, 1.8f, 0), glm::vec3(0.5f, 3.6f, 0.5f), candy({ 0.45f, 0.32f, 0.28f }));
        const Material BLOSSOM = candy({ 1.0f, 0.72f, 0.82f });
        bo::box(tc + glm::vec3(0, 4.2f, 0), glm::vec3(3.0f, 1.6f, 3.0f), BLOSSOM, false);
        bo::box(tc + glm::vec3(0.6f, 5.2f, -0.4f), glm::vec3(2.0f, 1.2f, 2.0f), BLOSSOM, false);
        bo::light(rc + glm::vec3(0, 4.0f, 0), { 1.4f, 1.3f, 1.4f }, 16.0f);
        PORTALS[2] = rc + glm::vec3(0, 7.0f, 0);
    }

    // 전투장 벽 (네 면 가운데 문) + 천장판(가운데 구멍)
    const Material AWM = wallMat(COL[0]);
    for (int f = 0; f < 4; ++f) {
        const float E = AW + 1.0f;
        wallRect(f, AW, -E, -7.0f, 0.0f, AH + 1.0f, AWM);
        wallRect(f, AW, 7.0f, E, 0.0f, AH + 1.0f, AWM);
        wallRect(f, AW, -7.0f, 7.0f, 10.0f, AH + 1.0f, AWM);
    }
    const Material CEIL = wallMat(COL[0] * 0.9f);
    bo::span({ SW, AH, -AW - 1.0f }, { AW + 1.0f, AH + 1.0f, AW + 1.0f }, CEIL);
    bo::span({ -AW - 1.0f, AH, -AW - 1.0f }, { -SW, AH + 1.0f, AW + 1.0f }, CEIL);
    bo::span({ -SW, AH, SW }, { SW, AH + 1.0f, AW + 1.0f }, CEIL);
    bo::span({ -SW, AH, -AW - 1.0f }, { SW, AH + 1.0f, -SW }, CEIL);
    for (float sx : { -1.0f, 1.0f })
        for (float sz : { -1.0f, 1.0f }) bo::light({ sx * 20.0f, 12.0f, sz * 20.0f }, { 1.3f, 1.0f, 1.0f }, 26.0f);

    // 통 벽: 구간마다 색
    for (int k = 0; k < 7; ++k) {
        float y0 = k == 0 ? AH : secY[k], y1 = secY[k + 1];
        if (y1 <= y0) continue;
        const Material m = wallMat(COL[k]);
        for (int f = 0; f < 4; ++f) wallRect(f, SW, -SW - 1.0f, SW + 1.0f, y0, y1, m);
        bo::light({ 5.0f, (y0 + y1) * 0.5f, 5.0f }, LIGHTC[k], 18.0f);
        bo::light({ -5.0f, y0 * 0.25f + y1 * 0.75f, -5.0f }, LIGHTC[k], 18.0f);
    }

    // 전투장 엄폐물 (바닥 가운데 |x|,|z| < 8 은 비움): 큰 루빅 큐브·키캡·버터 덩어리 (안 부서짐)
    bo::box({ 15.0f, 1.6f, 14.0f }, { 3.2f, 3.2f, 3.2f }, Material{ glm::vec3(0.3f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -16.0f, 1.6f, -13.0f }, { 3.2f, 3.2f, 3.2f }, Material{ glm::vec3(0.4f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -14.0f, 1.0f, 15.0f }, { 3.0f, 2.0f, 3.0f }, keycap({ 0.6f, 0.8f, 1.0f }, 10));
    bo::box({ 16.0f, 1.0f, -15.0f }, { 3.0f, 2.0f, 3.0f }, keycap({ 1.0f, 0.75f, 0.85f }, 9));
    bo::box({ 0.0f, 0.9f, 18.0f }, { 7.0f, 1.8f, 2.4f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 2.0f, 0.0f, 13 });
    bo::box({ 0.0f, 0.9f, -18.0f }, { 7.0f, 1.8f, 2.4f }, Material{ { 0.97f, 0.96f, 0.92f }, 0.35f, 2.0f, 0.0f, 13 });
    bo::box({ 18.0f, 0.9f, 0.0f }, { 2.4f, 1.8f, 7.0f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 2.0f, 0.0f, 13 });
    bo::box({ -18.0f, 0.9f, 0.0f }, { 2.4f, 1.8f, 7.0f }, Material{ { 0.97f, 0.96f, 0.92f }, 0.35f, 2.0f, 0.0f, 13 });

    // 전투장 바닥에 납작 소품을 빽빽이 (높이 0.5 이하라 그냥 걸어 올라감): 팝잇·키캡·버터·사탕·파스텔 왁스 판. 밟으면 소리 + 금 + 부서짐
    {
        std::vector<std::pair<glm::vec3, glm::vec3>> taken;
        for (const Box& b : localBoxes) if (b.bmin().y < 2.5f && b.bmax().y > 0.05f) taken.push_back({ b.bmin(), b.bmax() });
        int j = 0;
        std::mt19937 floorRng(2525u);
        for (float x = -27.5f; x <= 27.6f; x += 4.0f)
            for (float z = -27.5f; z <= 27.6f; z += 4.0f) {
                if (fabsf(x) < 9.0f && fabsf(z) < 9.0f) continue;                 // 가운데 시작 구멍
                bool hit = false;
                for (auto& t : taken)
                    if (x + 2.2f > t.first.x && x - 2.2f < t.second.x && z + 2.2f > t.first.z && z - 2.2f < t.second.z) { hit = true; break; }
                if (hit) continue;
                unsigned hsh = floorRng();   // 칸마다 고르게 섞기 (좌표 해시는 버터로 쏠렸다)
                int k = (int)(hsh % 6); if (k == 5) k = 1;   // 키캡이 둘 몫
                float h = 0.3f + 0.05f * (float)(hsh / 5 % 4);
                glm::vec3 col = rainbow((float)((hsh / 20) % 12) / 12.0f);
                glm::vec3 c{ x, h * 0.5f, z }, sz{ 3.6f, h, 3.6f };
                beginProp(true, 0, glm::vec3(0.0f), 0.0f, 0.0f, 1.6f);
                if (k == 0) bo::box(c, sz, Material{ glm::vec3(1.0f), 0.5f, 60.0f, 0.0f, 18 });          // 팝잇
                else if (k == 1) {                                                                       // 키캡 넷
                    for (int q = 0; q < 4; ++q)
                        bo::box(c + glm::vec3((q & 1) ? 0.9f : -0.9f, 0, (q & 2) ? 0.9f : -0.9f), { 1.7f, h, 1.7f }, keycap(rainbow((j * 4 + q) / 13.0f), LETTERS[(j * 4 + q) % 13]));
                }
                else if (k == 2) {                                                                       // 버터 둘
                    for (int q = 0; q < 2; ++q)
                        butter(c + glm::vec3(q ? 0.9f : -0.9f, 0, 0), { 1.7f, h, 3.6f }, q ? glm::vec3(0.98f, 0.93f, 0.72f) : glm::vec3(0.97f, 0.96f, 0.92f));
                }
                else if (k == 3) bo::box(c, sz, candy(col, 1.0f));                                        // 사탕 판
                else {                                                                                   // 파스텔 왁스 판 (딸기·민트·라벤더·초코·복숭아)
                    static const glm::vec3 WAXC[] = { { 0.98f, 0.72f, 0.8f }, { 0.68f, 0.93f, 0.82f }, { 0.8f, 0.74f, 0.96f }, { 0.55f, 0.38f, 0.3f }, { 1.0f, 0.8f, 0.62f } };
                    bo::box(c, sz, Material{ WAXC[(hsh / 7) % 5], 0.35f, 0.0f, 0.0f, 13 });
                }
                endProp();
                ++j;
            }
    }

    // 탑 밖 바닥: 큰 소품 몇 개 (문 밖으로 보이는 이정표)
    bo::box({ 58.0f, 6.0f, 58.0f }, { 12.0f, 12.0f, 12.0f }, Material{ glm::vec3(0.2f), 0.5f, 80.0f, 0.0f, 17 });
    bo::box({ -58.0f, 0.4f, -58.0f }, { 14.0f, 0.8f, 14.0f }, Material{ glm::vec3(1.0f), 0.5f, 60.0f, 0.0f, 18 });
    bo::box({ -58.0f, 9.0f, 58.0f }, { 8.0f, 18.0f, 8.0f }, candy({ 0.85f, 0.08f, 0.1f }, 2.0f));
    bo::box({ 58.0f, 2.0f, -50.0f }, { 22.0f, 4.0f, 7.0f }, Material{ { 0.98f, 0.93f, 0.72f }, 0.35f, 2.0f, 0.0f, 13 });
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
