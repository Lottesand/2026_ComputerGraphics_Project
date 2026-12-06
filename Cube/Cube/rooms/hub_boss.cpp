// 허브 최종 보스 "거울 관리자 (Mirror Warden)". 기획은 저장소 루트 BOSS.md
// 허브(칸 13)에서만 돈다. 보스 몸과 거울은 월드 좌표(중력 아래 = -y, 바닥 y = 0)에 두어 허브가 돌아도 늘 같은 자리에 있다.
// 거울 한 장마다 대리 적(Enemy, kind EK_MIRROR)을 enemies 에 하나 두어 총알·능력이 별도 코드 없이 거울을 맞힌다.
#include "cube.h"

namespace {

enum BossType { BT_SWARM = 0, BT_SNIPER, BT_AIR, BT_PARKOUR, BT_TICK, BT_RAID, BT_COUNT };
// 유형 → 허브 면(방 좌표 FACE_DIRS 번호). 색은 FACE_COLORS[면]: 빨강 물량, 파랑 스나, 흰색 공중, 초록 파쿠르, 주황 틱뎀, 노랑 레이드(원래 바닥)
const int TYPE_FACE[BT_COUNT] = { 0, 5, 2, 4, 1, 3 };
const char* const TYPE_NAME[BT_COUNT] = { "SWARM", "SNIPER", "AIR", "PARKOUR", "TICK", "RAID" };
const int RING_COUNT[BT_COUNT] = { 8, 6, 8, 4, 8, 0 };
const float RING_HP[BT_COUNT] = { 14.0f, 10.0f, 12.0f, 12.0f, 12.0f, 0.0f };
const float PILLAR_HP = 150.0f;
const float PROXY_HP = 1000.0f;        // 대리 적 HP. 줄어든 만큼이 거울 피해
const float MAX_HIT = 8.0f;            // 한 거울이 한 프레임에 받는 최대 피해 (한 방 능력이 한 장을 바로 지우지 않게)
const float KILL_DMG = 1.0f;           // killEnemy 로 바로 죽이는 공격(기본 총알 등) = 거울 1 피해
const uint8_t PILLAR_VAR = 255;
const glm::vec3 BC(0.0f, 80.0f, 0.0f); // 기둥 가운데 (월드). 아래 가시 끝 y 25, 위 끝 y 135 (허브 높이 180 의 60%)
const float PILLAR_H = 110.0f, PILLAR_W = 9.0f;
const glm::vec3 TRAIN_FLASH(0.2f, 1.0f, 0.95f);
const float IN_LEN = 45.0f, OUT_LEN = 140.0f;
const int TRAIN_CARS = 4;

struct Mirror {
    int ring = 0, slot = 0;
    float hp = 0.0f, maxHp = 1.0f, hitT = 0.0f, warnT = 0.0f;
    bool alive = true, proxied = false;
    glm::vec3 c{ 0.0f }, n{ 0, 0, 1 };
    float w = 3.0f, h = 6.0f;
};
struct Train {
    int stage = 0;                  // 0 예고, 1 달림, 2 끝
    float t = 0.0f, s = 0.0f, speed = 40.0f;
    int a = -1, b = -1;             // 들어갈·나올 거울 번호 (-1 이면 기둥)
    glm::vec3 aPos{ 0.0f }, bPos{ 0.0f }, inDir{ 1, 0, 0 }, outDir{ 1, 0, 0 };
    bool primary = true, aimed = false, hit = false;
};
struct Homer { glm::vec3 pos, vel; float life; int id = 0; };
struct Faller {                     // 깨져 떨어져 나간 거울: 돌며 떨어지다 바닥에서 박살
    Mirror m;
    glm::vec3 vel{ 0.0f }, axis{ 1, 0, 0 };
    float ang = 0.0f, angVel = 0.0f, life = 0.0f;
};
struct Stone { glm::vec3 c; bool fake; float bornT = 0.0f; };       // bornT: 빛 열차가 지나가며 이 판을 내려놓는 시각 (페이즈 시간)

enum Stage { ST_OFF, ST_INTRO, ST_FIGHT, ST_BREAK, ST_DYING, ST_DEAD };

struct Boss {
    Stage stage = ST_OFF;
    bool done = false;
    glm::vec3 endPos{ 0.0f }, endLook{ 0.0f };      // 엔딩 동안 붙잡아 두는 자리와 처음 보던 곳
    float clearTime = 0.0f;
    int order[BT_COUNT] = { 0, 1, 2, 3, 4, 5 };
    int phase = 0;
    float stageT = 0.0f, phaseT = 0.0f, t = 0.0f;
    float pillarHp = PILLAR_HP, pillarHit = 0.0f;
    bool pillarProxied = false;
    float trainCd = 6.0f, attackCd = 2.0f, spawnCd = 3.0f, cloneCd = 4.0f;
    int sniper = -2;                // 조준 중인 거울 (-1 기둥, -2 없음)
    float sniperT = 0.0f;
    glm::vec3 sniperFrom{ 0.0f }, sniperAim{ 0.0f };
    float floorT = 0.0f, floorTick = 0.0f;
    bool floorHot = false;
    int tracksGone = 0;          // 등장 연출에서 깨뜨린 허브 열차 수
    std::vector<Mirror> mirrors;
    std::vector<Train> trains;
    std::vector<Homer> homers;
    std::vector<Stone> stones;
    std::vector<glm::vec3> platforms;
    std::vector<Faller> fallers;
    int sniperBounce = -1;          // 저격선이 한 번 꺾이는 거울 (-1 이면 곧장)
    // 공중: 바닥 8 조각 (0 멀쩡, 1 금 감, 2 무너짐)
    int zone[8] = {};
    float zoneT[8] = {}, zoneCd = 1.5f;
    // 틱뎀: 조각 떼의 가운데와 돌진
    glm::vec3 flockC{ 0.0f, 20.0f, 0.0f };
    float diveT = 0.0f, diveCd = 5.0f;
    int homerId = 0;
    // 레이드: 아래 가시 토막을 팔처럼 들어 내려찍는다
    float slamT = -1.0f, slamCd = 6.0f;
    glm::vec3 slamAt{ 0.0f };
    // 레이드 기둥 토막 (0 아래, 1 가운데, 2 위): 체력이 줄면 위·아래 토막이 떨어져 나가 바닥에서 깨진다
    bool segFall[3] = { false, false, false }, segGone[3] = { false, false, false };
    glm::vec3 segOff[3] = {}, segVel[3] = {};
    float segAng[3] = { 0.0f, 0.0f, 0.0f };
};
Boss B;
int lastCell = -1;
float runClock = 0.0f;          // 이번 판 플레이 시간 (엔딩 자막의 CLEAR TIME)

// 엔딩 (처치 뒤 ST_DEAD 의 stageT): 2초부터 여섯 포탈이 차례로 켜져 빛줄기가 가운데로 뻗고,
// 모인 빛에서 작은 큐브가 조립되며 번쩍, 그 뒤 위아래 검은 띠와 자막. END_FREE 에 조작이 풀린다
const float END_BEAM0 = 2.0f, END_BEAM_GAP = 0.6f, END_CORE0 = 5.8f, END_CORE_T = 1.4f, END_TEXT0 = 8.0f, END_FREE = 17.0f;
const int BOX_TAG = 0;          // 보스가 boxes 에 넣은 상자의 owner

int curType() { return B.order[std::min(B.phase, BT_COUNT - 1)]; }
glm::vec3 typeColor(int ty) { return FACE_COLORS[TYPE_FACE[ty]]; }
int typeOfColor(glm::vec3 c) {
    for (int t = 0; t < BT_COUNT; ++t) if (glm::length(typeColor(t) - c) < 0.02f) return t;
    return -1;
}
glm::vec3 chestPos() { return player.pos + glm::vec3(0, 1.1f, 0); }
bool fighting() { return B.stage == ST_FIGHT; }

// 큐브 여섯 면이 각각 한 색인지 (DESIGN.md 1절: 겉면 색만 본다)
bool cubeSolved() {
    for (int f = 0; f < 6; ++f) {
        const glm::vec3 d = FACE_DIRS[f];
        int want = -1;
        for (const Cubie& c : cubies) {
            if (glm::dot(glm::vec3(c.pos), d) < 0.5f) continue;
            const glm::vec3 local = glm::transpose(c.orient) * d;
            int lf = 0;
            for (int k = 0; k < 6; ++k)
                if (glm::dot(local, FACE_DIRS[k]) > 0.5f) lf = k;
            if (want < 0) want = lf;
            else if (want != lf) return false;
        }
    }
    return true;
}

// 허브 방향 O 에서 방 좌표 면 face 가 바닥(월드 -y)이 되는 새 방향
glm::mat3 faceDown(const glm::mat3& O, int face) {
    const glm::vec3 v = O * FACE_DIRS[face], down(0, -1, 0);
    if (glm::length(v - down) < 0.1f) return O;
    const glm::mat3 cands[] = { quarterTurn(0, 1), quarterTurn(0, 3), quarterTurn(2, 1), quarterTurn(2, 3), quarterTurn(0, 2) };
    for (const glm::mat3& R : cands)
        if (glm::length(R * v - down) < 0.1f) return R * O;
    return O;
}

void rotateHubTo(int face) {
    cubies[HUB_CELL].orient = faceDown(cubies[HUB_CELL].orient, face);
    applyCubeToWorld();     // 바뀌었으면 1.1초 회전 연출 (그동안 update 가 멈춘다)
}

// ---------------- 거울 배치 ----------------
float pillarR(float t) { return t < 0.7f ? 0.085f * powf(t / 0.7f, 0.9f) : 0.085f * powf((1.0f - t) / 0.3f, 0.6f); }   // t 0 아래 끝 .. 1 위 끝 (단위 높이)
float pillarRadiusAt(float y) { return pillarR(glm::clamp((y - BC.y) / PILLAR_H + 0.5f, 0.0f, 1.0f)) * PILLAR_H; }
void ringPose(int ring, int slot, bool active, glm::vec3& c, glm::vec3& n, float& w, float& h) {
    const int count = std::max(RING_COUNT[ring], 1);
    const float base = slot * 2.0f * PI / count, tt = B.t;
    float a, r, y;
    if (!active) {      // 뒤에서 작게·흐리게: 고리마다 높이를 달리 해 기둥을 감싼다
        const float dir = ring % 2 ? 1.0f : -1.0f;
        a = base + tt * 0.45f * dir + ring;
        y = BC.y - 30.0f + ring * 13.0f;                                        // 고리 다섯 개가 기둥 몸통을 층층이 감싼다
        r = pillarRadiusAt(y) + 6.0f + ring * 1.5f;
        w = 5.0f; h = 9.0f;
    } else {
        w = 6.0f; h = 11.0f;
        switch (ring) {
        case BT_SWARM:   a = base + 0.3f; r = 34.0f; w = 9.0f; h = 16.0f; y = h * 0.5f - 0.6f; break;     // 바닥에 꽂힌 큰 거울 (안에서 분신이 걸어 나온다)
        case BT_SNIPER:  a = base + tt * 0.05f; r = 60.0f; y = 20.0f + 22.0f * (slot % 3); break;
        case BT_AIR:     a = base + tt * 0.10f; r = 36.0f; y = 28.0f + 14.0f * (slot % 2); break;
        case BT_PARKOUR: a = base + tt * 0.25f; r = 7.0f;  y = 37.0f; w = 3.0f; h = 6.0f; break;     // 아래 가시 끝을 둘러싼다
        default:         a = base + tt * 0.18f; r = 30.0f; y = 16.0f + 14.0f * (slot % 2); break;
        }
    }
    n = glm::vec3(cosf(a), 0.0f, sinf(a));
    c = glm::vec3(BC.x, y, BC.z) + n * r;
}

void layoutMirrors() {
    const float k = glm::smoothstep(0.0f, 1.5f, B.phaseT);    // 지금 고리는 1.5초에 걸쳐 앞으로 나온다
    for (Mirror& m : B.mirrors) {
        const bool active = m.ring == curType() && (B.stage == ST_FIGHT || B.stage == ST_BREAK);
        glm::vec3 c0, n0, c1, n1;
        float w0, h0, w1, h1;
        ringPose(m.ring, m.slot, false, c0, n0, w0, h0);
        if (!active) { m.c = c0; m.n = n0; m.w = w0; m.h = h0; continue; }
        ringPose(m.ring, m.slot, true, c1, n1, w1, h1);
        c0 = glm::vec3(c1.x, -h1, c1.z); n0 = n1; w0 = w1; h0 = h1;     // 새 고리는 바닥을 뚫고 솟아오른다
        m.c = glm::mix(c0, c1, k);
        m.n = glm::normalize(glm::mix(n0, n1, k) + glm::vec3(0.0001f));
        m.w = glm::mix(w0, w1, k);
        m.h = glm::mix(h0, h1, k);
    }
}

int pickMirror(int ring) {
    std::vector<int> c;
    for (int i = 0; i < (int)B.mirrors.size(); ++i)
        if (B.mirrors[i].alive && (ring < 0 || B.mirrors[i].ring == ring)) c.push_back(i);
    return c.empty() ? -1 : c[(size_t)frand(0.0f, (float)c.size() - 0.001f)];
}

int minionCount() {
    int n = 0;
    for (const Enemy& e : enemies) n += e.alive && e.kind != EK_MIRROR;
    return n;
}

// ---------------- 피해와 깨짐 ----------------
// 소리: main 의 일레븐랩스 유리 깨짐 하나(enemy/glass)를 크기·높낮이만 바꿔 쓴다. 보스는 커서 멀리까지 들리게
void sfx(glm::vec3 p, float volume, float pitch) { playSoundAt("enemy/glass", p, volume, pitch * frand(0.92f, 1.08f), 260.0f); }
void glassBurst(glm::vec3 c, glm::vec3 n, glm::vec3 tint, int count, glm::vec3 half, float speed) {
    for (int i = 0; i < count; ++i) {
        const bool glow = i % 5 == 0;
        Shard s;
        s.pos = c + glm::vec3(frand(-1, 1), frand(-1, 1), frand(-1, 1)) * half;
        s.vel = n * frand(1.0f, 5.0f) * speed + glm::vec3(frand(-3, 3), frand(-1, 4), frand(-3, 3));
        s.axis = glm::normalize(glm::vec3(frand(-1, 1), frand(-1, 1), frand(-1, 1)) + glm::vec3(0.001f));
        s.angle = frand(0, 6.28f);
        s.angVel = frand(3, 12);
        s.size = frand(0.25f, 0.7f);
        s.life = frand(5, 8);
        s.glow = glow;
        s.color = glow ? tint : glm::vec3(0.72f, 0.78f, 0.88f) * frand(0.6f, 1.0f);
        shards.push_back(s);
    }
    if (shards.size() > 900) shards.erase(shards.begin(), shards.begin() + (shards.size() - 900));
}

void shatterMirror(Mirror& m) {
    m.alive = false;
    glassBurst(m.c, m.n, typeColor(m.ring), 25, glm::vec3(m.w * 0.5f, m.h * 0.5f, m.w * 0.5f), 1.0f);   // 금 간 자리에서 조금 튀고
    spawnSparks(m.c, typeColor(m.ring), 20, 6.0f);
    sfx(m.c, 1.0f, 0.85f);
    if (m.ring == BT_SWARM)         // 물량: 꽂힌 거울이 깨지면 거기서 나온 분신(둘레 18m)이 전부 유리로 부서진다
        for (Enemy& e : enemies) {
            if (!e.alive || e.kind == EK_MIRROR) continue;
            const glm::vec3 d = e.pos - m.c;
            if (d.x * d.x + d.z * d.z > 18.0f * 18.0f) continue;
            glassBurst(e.pos + glm::vec3(0, 1.0f, 0), glm::normalize(glm::vec3(d.x, 0.5f, d.z) + glm::vec3(0.001f)), typeColor(BT_SWARM), 10, glm::vec3(0.4f, 0.9f, 0.4f), 1.0f);
            killEnemy(e, glm::normalize(glm::vec3(d.x, 0, d.z) + glm::vec3(0.001f)));
        }
    Faller f;                                                   // 판은 떨어져 나가 돌며 떨어진다
    f.m = m;
    f.m.hp = 0.0f;
    f.vel = m.n * 7.0f + glm::vec3(0, 4.0f, 0);
    f.axis = glm::normalize(glm::vec3(frand(-1, 1), frand(-0.3f, 0.3f), frand(-1, 1)) + glm::vec3(0.001f));
    f.angVel = frand(1.5f, 3.5f);
    B.fallers.push_back(f);
}

void updateFallers(float dt) {
    for (Faller& f : B.fallers) {
        f.life += dt;
        f.vel.y -= 22.0f * dt;
        f.m.c += f.vel * dt;
        f.ang += f.angVel * dt;
        if (f.m.c.y < f.m.h * 0.3f || f.life > 8.0f) {          // 바닥에 닿으면 박살
            glassBurst(glm::vec3(f.m.c.x, 0.5f, f.m.c.z), glm::vec3(0, 1, 0), typeColor(f.m.ring), 70, glm::vec3(f.m.w * 0.5f, 0.3f, f.m.w * 0.5f), 1.6f);
            spawnSparks(glm::vec3(f.m.c.x, 0.5f, f.m.c.z), typeColor(f.m.ring), 30, 9.0f);
            sfx(f.m.c, 1.2f, 0.6f);
            f.life = -1.0f;
        }
    }
    B.fallers.erase(std::remove_if(B.fallers.begin(), B.fallers.end(), [](const Faller& f) { return f.life < 0.0f; }), B.fallers.end());
}

// 레이드: 기둥 토막 k 를 떼어 떨어뜨린다
const float SEG_MID_Y[3] = { -0.35f, -0.025f, 0.325f }, SEG_LOW_Y[3] = { -0.5f, -0.2f, 0.15f };     // 토막 가운데·아래 끝 (단위 높이)
void dropSegment(int k) {
    if (B.segFall[k]) return;
    B.segFall[k] = true;
    B.segVel[k] = glm::vec3(frand(-3, 3), k == 2 ? 6.0f : -2.0f, frand(-3, 3));
    const glm::vec3 c = BC + glm::vec3(0, SEG_MID_Y[k] * PILLAR_H, 0);
    glassBurst(c, glm::vec3(0, k == 2 ? 1.0f : -1.0f, 0), typeColor(BT_RAID), 80, glm::vec3(8.0f, 4.0f, 8.0f), 2.0f);
    spawnSparks(c, glm::vec3(1.0f, 0.95f, 0.7f), 40, 12.0f);
    sfx(c, 1.6f, 0.45f);
    bannerText = k == 2 ? "THE CROWN FALLS" : "THE SPIKE BREAKS";
    bannerT = 2.0f;
}

void updateSegments(float dt) {
    for (int k = 0; k < 3; ++k) {
        if (!B.segFall[k] || B.segGone[k]) continue;
        B.segVel[k].y -= 20.0f * dt;
        B.segOff[k] += B.segVel[k] * dt;
        B.segAng[k] += dt * (k == 2 ? 0.7f : -0.5f);
        const glm::vec3 c = BC + B.segOff[k] + glm::vec3(0, SEG_MID_Y[k] * PILLAR_H, 0);
        if (BC.y + B.segOff[k].y + SEG_LOW_Y[k] * PILLAR_H < 0.0f) {      // 바닥에 꽂히며 산산조각
            B.segGone[k] = true;
            glassBurst(glm::vec3(c.x, 1.0f, c.z), glm::vec3(0, 1, 0), glm::vec3(0.8f, 0.85f, 1.0f), 200, glm::vec3(12.0f, 2.0f, 12.0f), 3.0f);
            spawnSparks(glm::vec3(c.x, 1.0f, c.z), glm::vec3(1.0f, 0.85f, 0.5f), 60, 16.0f);
            sfx(c, 2.0f, 0.35f);
        }
    }
}

void hurtMirror(Mirror& m, float dmg, bool gated) {
    if (!m.alive || dmg <= 0.0f) return;
    if (gated) {
        const float d = glm::distance(chestPos(), m.c);
        if (m.ring == BT_PARKOUR && d > 12.0f) {     // 꼭대기 거울은 가까이 올라가야 깨진다
            spawnSparks(m.c + m.n * 0.3f, glm::vec3(0.5f, 0.7f, 1.0f), 4, 2.0f);
            return;
        }
        if (m.ring == BT_SWARM && d < 7.0f) dmg *= 2.0f;    // 물량전: 근접·광역 보너스
    }
    m.hp -= std::min(dmg, MAX_HIT);
    m.hitT = 0.15f;
    static float lastHit = -1.0f;       // 맞음 표시: 테 색 불꽃 + 작고 높은 유리 소리 (연사에 묻히지 않게 0.06초 간격)
    if (globalTime - lastHit > 0.06f) { lastHit = globalTime; sfx(m.c, 0.4f, 1.8f); spawnSparks(m.c + m.n * 0.5f, typeColor(m.ring), 5, 4.0f); }
    if (m.hp <= 0.0f) shatterMirror(m);
}

void hurtPillar(float dmg) {
    if (B.pillarHp <= 0.0f) return;
    B.pillarHp -= std::min(dmg, MAX_HIT);
    B.pillarHit = 0.15f;
    if (B.pillarHp < PILLAR_HP * 2.0f / 3.0f) dropSegment(2);
    if (B.pillarHp < PILLAR_HP / 3.0f) dropSegment(0);
    if (B.pillarHp <= 0.0f) {
        B.pillarHp = 0.0f;
        B.stage = ST_DYING;
        B.stageT = 0.0f;
        bannerText = "THE WARDEN CRACKS";
        bannerT = 2.0f;
    }
}

// 대리 적이 받은 피해: HP 가 줄어든 만큼 + killEnemy 로 죽었거나(alive false) 지워졌으면(nullptr) 1
float proxyTaken(const Enemy* e) {
    if (!e) return KILL_DMG;
    return (PROXY_HP - e->hp) + (e->alive ? 0.0f : KILL_DMG);
}

void setProxy(Enemy& e, uint8_t var, glm::vec3 center) {
    e.kind = EK_MIRROR;
    e.var = var;
    e.alive = true;
    e.hp = PROXY_HP;
    e.rusher = e.drone = false;
    e.spawnT = 1.0f;
    e.shootCd = e.atkCd = 1.0e9f;
    e.frozenUntil = e.windLiftUntil = e.windDashUntil = e.enlargedUntil = 0.0f;
    e.vel = glm::vec3(0.0f);
    e.pos = center - glm::vec3(0, ENEMY_H * bossProxyScale(e) * 0.5f, 0);
}

void syncProxies() {
    const size_t n = B.mirrors.size();
    std::vector<Enemy*> px(n, nullptr);
    Enemy* pillar = nullptr;
    for (Enemy& e : enemies) {
        if (e.kind != EK_MIRROR) continue;
        if (e.var == PILLAR_VAR) pillar = &e;
        else if ((size_t)e.var < n) px[e.var] = &e;
    }
    for (size_t i = 0; i < n; ++i)
        if (B.mirrors[i].proxied) hurtMirror(B.mirrors[i], proxyTaken(px[i]), true);
    if (B.pillarProxied) hurtPillar(proxyTaken(pillar));

    // 이번 프레임 맞을 수 있는 것만 대리 적을 둔다. 필요 없어진 것은 죽여 두면 다음 updateEnemies 가 지운다
    std::vector<size_t> add;
    for (size_t i = 0; i < n; ++i) {
        Mirror& m = B.mirrors[i];
        const bool want = fighting() && m.alive && m.ring == curType() && B.phaseT > 1.0f;
        if (want) { if (px[i]) setProxy(*px[i], (uint8_t)i, m.c); else add.push_back(i); }
        else if (px[i]) px[i]->alive = false;
        m.proxied = want;
    }
    const bool wantPillar = fighting() && curType() == BT_RAID && B.phaseT > 1.0f && B.pillarHp > 0.0f;
    if (wantPillar && pillar) setProxy(*pillar, PILLAR_VAR, BC);
    else if (pillar) pillar->alive = false;
    B.pillarProxied = wantPillar;
    // push_back 은 위 포인터를 무효로 만들므로 맨 끝에
    for (size_t i : add) { enemies.push_back(Enemy{}); setProxy(enemies.back(), (uint8_t)i, B.mirrors[i].c); }
    if (wantPillar && !pillar) { enemies.push_back(Enemy{}); setProxy(enemies.back(), PILLAR_VAR, BC); }
}

float irisOpen() { return glm::smoothstep(-0.2f, 0.6f, sinf(B.phaseT * 2.0f * PI / 8.0f)); }   // 8초 주기, 0 닫힘 .. 1 열림

// ---------------- 보스 상자 (스나이퍼 장애물, 공중 발판, 파쿠르 징검다리) ----------------
void syncBoxes() {
    std::vector<Box> want;
    const Material obs{ glm::vec3(0.03f, 0.03f, 0.04f), 1.3f, 120.0f, 0.0f, PAT_PLAIN };
    const Material plat{ glm::vec3(0.5f, 0.56f, 0.66f), 1.1f, 110.0f, 0.12f, PAT_PLAIN };
    if (B.stage == ST_FIGHT || B.stage == ST_BREAK) {
        if (curType() == BT_SNIPER)     // 조리개: 기둥 8개가 고르게 서 시야를 막다가, 열리면 둘씩 짝지어 큰 틈이 생긴다
            for (int j = 0; j < 8; ++j) {
                const float a = j * PI * 0.25f + B.t * 0.05f + (j % 2 ? -1.0f : 1.0f) * irisOpen() * 0.3f;
                want.push_back(Box{ glm::vec3(cosf(a) * 46.0f, 30.0f, sinf(a) * 46.0f), glm::vec3(9.0f, 60.0f, 9.0f), obs, true });
            }
        for (const glm::vec3& p : B.platforms) want.push_back(Box{ p, glm::vec3(3.0f, 0.5f, 3.0f), plat, true });
        for (const Stone& s : B.stones)
            if (!s.fake && B.phaseT >= s.bornT) want.push_back(Box{ s.c, glm::vec3(3.2f, 0.35f, 3.2f), plat, true });
    }
    std::vector<int> mine;
    for (int i = 0; i < (int)boxes.size(); ++i)
        if (boxes[i].owner == &BOX_TAG) mine.push_back(i);
    for (Box& b : want) { b.owner = &BOX_TAG; b.moving = true; }     // moving: 충돌 격자에 넣지 않고 늘 검사
    if (mine.size() == want.size()) {       // 같은 수면 그 자리에서 옮긴다 (번호가 안 바뀌어 충돌 격자를 다시 만들지 않는다)
        for (size_t k = 0; k < mine.size(); ++k) boxes[mine[k]] = want[k];
        return;
    }
    boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const Box& b) { return b.owner == &BOX_TAG; }), boxes.end());
    boxes.insert(boxes.end(), want.begin(), want.end());    // 상자 수가 바뀌어 다음 nearBoxes 가 격자를 다시 만든다
}

// ---------------- 공격 ----------------
void spawnMinion(glm::vec3 p, int k) {     // k: 1 돌격병, 2 사수, 4 저격수
    Enemy e{};
    e.rusher = k == 1;
    e.kind = k == 4 ? EK_SNIPER : EK_BASIC;
    e.hp = 1.0f;
    e.alive = true;
    e.spawnT = 0.6f;
    e.shootCd = frand(1.5f, 3.0f);
    e.strafe = frand(0, 1) < 0.5f ? -1.0f : 1.0f;
    e.pos = p;
    if (float g = groundHeightAt(p + glm::vec3(0, 0.5f, 0), 0.7f); g > VOID_Y * 0.5f) e.pos.y = g;
    else e.pos.y = 0.0f;
    glm::vec3 d = player.pos - e.pos;
    e.yaw = atan2f(-d.x, -d.z);
    enemies.push_back(e);
}

void fireBullet(glm::vec3 from, float speed) {
    const glm::vec3 d = glm::normalize(chestPos() - from + glm::vec3(0.0001f));
    bullets.push_back(Bullet{ from, d * speed, false, true, 5.0f });
}

void swarmTick(float dt, glm::vec3 pillarSrc, bool fromPillar) {
    B.spawnCd -= dt;
    if (B.spawnCd <= 0.0f) {
        B.spawnCd = 3.0f;
        if (fromPillar) {
            if (minionCount() < 20)
                for (int k = 0; k < 2; ++k) spawnMinion(pillarSrc + glm::vec3(frand(-6, 6), 0, frand(-6, 6)), 1);
        } else
            for (int k = 0; k < 2; ++k)
                if (int i = pickMirror(BT_SWARM); i >= 0 && B.mirrors[i].warnT <= 0.0f) B.mirrors[i].warnT = 0.6f;
    }
    for (Mirror& m : B.mirrors) {
        if (m.warnT <= 0.0f) continue;
        m.warnT -= dt;
        if (m.warnT <= 0.0f && m.alive && minionCount() < 20)
            for (int k = 0; k < 3; ++k) spawnMinion(glm::vec3(m.c.x, 0.0f, m.c.z) + m.n * 3.0f + glm::vec3(frand(-2, 2), 0, frand(-2, 2)), 1);
    }
}

void sniperTick(float dt, bool fromPillar) {
    if (B.sniper == -2) {
        B.attackCd -= dt;
        if (B.attackCd > 0.0f) return;
        const int i = fromPillar ? -1 : pickMirror(BT_SNIPER);
        if (!fromPillar && i < 0) return;
        B.sniper = i;
        B.sniperT = SNIPE_CHARGE;
        B.sniperBounce = -1;
        if (!fromPillar && frand(0, 1) < 0.6f)       // 다른 거울에 한 번 반사돼 꺾여 온다
            if (int j = pickMirror(BT_SNIPER); j >= 0 && j != i) B.sniperBounce = j;
    }
    if (B.sniper >= 0 && !B.mirrors[B.sniper].alive) { B.sniper = -2; B.attackCd = 0.8f; return; }
    if (B.sniperBounce >= 0 && !B.mirrors[B.sniperBounce].alive) B.sniperBounce = -1;
    B.sniperFrom = B.sniper >= 0 ? B.mirrors[B.sniper].c + B.mirrors[B.sniper].n * 0.4f : glm::vec3(BC.x, 45.0f, BC.z + pillarRadiusAt(45.0f) + 1.0f);
    if (B.sniperBounce >= 0) B.sniperFrom = B.mirrors[B.sniperBounce].c + B.mirrors[B.sniperBounce].n * 0.4f;     // 맞히는 선은 반사 거울에서
    B.sniperT -= dt;
    if (B.sniperT > 0.4f) B.sniperAim = player.pos + glm::vec3(0, 1.25f, 0);     // 가슴 (눈이면 선이 카메라를 덮는다). 마지막 0.4초는 고정 (피할 틈)
    if (B.sniperT > 0.0f) return;
    const glm::vec3 d = glm::normalize(B.sniperAim - B.sniperFrom + glm::vec3(0.0001f));
    float tWall = 1.0f;
    const glm::vec3 end = B.sniperFrom + d * 160.0f;
    const bool blocked = segmentBlocked(B.sniperFrom + d * 1.5f, end, &tWall);
    const glm::vec3 hitP = B.sniperFrom + d * 1.5f + (end - B.sniperFrom - d * 1.5f) * (blocked ? tWall : 1.0f);
    if (!player.dead && segHitsCylinder(B.sniperFrom + d * 1.5f, hitP, player.pos, PLAYER_R + 0.15f, PLAYER_H) && !abilityBlocksHit(d, nullptr))
        hurtPlayer();
    spawnSparks(hitP, glm::vec3(0.4f, 0.7f, 1.0f), 10, 4.0f);
    B.sniper = -2;
    B.attackCd = fromPillar ? 1.5f : 0.8f;
}

int zoneOf(glm::vec3 p) { return ((int)floorf((atan2f(p.z, p.x) + PI) / (2.0f * PI) * 8.0f) % 8 + 8) % 8; }

// 공중: 바닥이 거울로 변해 조각조각 무너진다. 금 간 조각(1.3초 예고) → 무너짐(3.5초, 서 있으면 피해) → 복구
void zoneTick(float dt) {
    B.zoneCd -= dt;
    if (B.zoneCd <= 0.0f) {
        B.zoneCd = 2.2f;
        for (int k = 0, tries = 0; k < 2 && tries < 20; ++tries) {
            const int z = (int)frand(0, 7.99f);
            if (B.zone[z] == 0) { B.zone[z] = 1; B.zoneT[z] = 1.3f; ++k; }
        }
    }
    for (int z = 0; z < 8; ++z) {
        if (B.zone[z] == 0) continue;
        B.zoneT[z] -= dt;
        if (B.zoneT[z] > 0.0f) continue;
        if (B.zone[z] == 1) {
            B.zone[z] = 2; B.zoneT[z] = 3.5f;
            { const float a = (z + 0.5f) * 2.0f * PI / 8.0f - PI; sfx(glm::vec3(cosf(a) * 40.0f, 0.5f, sinf(a) * 40.0f), 1.0f, 0.7f); }
            for (int k = 0; k < 6; ++k) {
                const float a = (z + frand(0.1f, 0.9f)) * 2.0f * PI / 8.0f - PI, r = frand(10.0f, 80.0f);
                glassBurst(glm::vec3(cosf(a) * r, 0.3f, sinf(a) * r), glm::vec3(0, 1, 0), typeColor(BT_AIR), 12, glm::vec3(4.0f, 0.2f, 4.0f), 1.5f);
            }
        } else B.zone[z] = 0;
    }
    const bool onBroken = player.onGround && player.pos.y < 2.0f && !player.dead && B.zone[zoneOf(player.pos)] == 2;
    B.floorHot = player.pos.y < 2.0f && B.zone[zoneOf(player.pos)] != 0;
    B.floorT = onBroken ? 2.0f : 0.0f;
    if (!onBroken) { B.floorTick = 0.0f; return; }
    B.floorTick -= dt;
    if (B.floorTick <= 0.0f) { hurtPlayerFromEnvironment(); B.floorTick = 0.9f; }
}

void floorTick(float dt) {
    B.floorHot = true;
    if (player.onGround && player.pos.y < 2.0f && !player.dead) B.floorT += dt;
    else B.floorT = std::max(0.0f, B.floorT - dt * 2.0f);
    if (B.floorT < 2.0f) { B.floorTick = 0.0f; return; }
    B.floorTick -= dt;
    if (B.floorTick <= 0.0f) { hurtPlayerFromEnvironment(); B.floorTick = 0.9f; }
}

void homerTick(float dt, float rate, glm::vec3 pillarSrc, bool fromPillar) {
    B.attackCd -= dt;
    while (B.attackCd <= 0.0f) {
        B.attackCd += 1.0f / rate;
        if (B.homers.size() >= 90) continue;
        glm::vec3 p = pillarSrc, out(frand(-1, 1), 0, frand(-1, 1));
        if (!fromPillar) {
            const int i = pickMirror(BT_TICK);
            if (i < 0) break;
            p = B.mirrors[i].c;
            out = B.mirrors[i].n;
        }
        B.homers.push_back({ p + out * 1.0f, out * 9.0f + glm::vec3(0, 4.0f, 0), fromPillar ? 5.0f : 12.0f, B.homerId++ });
    }
}

void updateHomers(float dt) {
    const glm::vec3 chest = chestPos();
    // 틱뎀: 조각이 물고기 떼처럼 가운데를 휘돌며 따라오다가 5초마다 1.5초 동안 한꺼번에 덮친다
    const bool flock = fighting() && curType() == BT_TICK;
    if (flock) {
        B.flockC += glm::normalize(chest + glm::vec3(0, 6.0f, 0) - B.flockC + glm::vec3(0.0001f)) * std::min(9.0f * dt, glm::distance(chest, B.flockC));
        B.diveCd -= dt;
        if (B.diveCd <= 0.0f) { B.diveCd = 5.0f; B.diveT = 1.5f; }
        B.diveT -= dt;
    }
    for (Homer& h : B.homers) {
        h.life -= dt;
        glm::vec3 goal = chest;
        float turn = 2.0f;
        if (flock && B.diveT <= 0.0f) {
            const float a = B.t * 1.6f + h.id * 2.39996f, r = 7.0f + 3.0f * sinf(h.id * 1.3f);
            goal = B.flockC + glm::vec3(cosf(a) * r, 3.0f * sinf(B.t * 2.0f + h.id), sinf(a) * r);
            turn = 5.0f;
        }
        const glm::vec3 want = glm::normalize(goal - h.pos + glm::vec3(0.0001f));
        glm::vec3 v = glm::normalize(h.vel + glm::vec3(0.0001f));
        const float ang = acosf(glm::clamp(glm::dot(v, want), -1.0f, 1.0f));
        if (ang > 1e-4f) v = glm::normalize(glm::mix(v, want, std::min(1.0f, turn * dt / ang)) + glm::vec3(0.0001f));
        h.vel = v * 23.0f;
        h.pos += h.vel * dt;
        if (!player.dead && glm::distance(h.pos, chest) < 0.9f) {
            if (!abilityBlocksHit(v, nullptr)) hurtPlayer();
            spawnSparks(h.pos, glm::vec3(1.0f, 0.5f, 0.1f), 6, 3.0f);
            h.life = 0.0f;
        }
    }
    B.homers.erase(std::remove_if(B.homers.begin(), B.homers.end(), [](const Homer& h) { return h.life <= 0.0f; }), B.homers.end());
}

// ---------------- 열차 기믹 ----------------
glm::vec3 pillarPoint() {
    const float a = frand(0, 2.0f * PI);
    const float y = BC.y + frand(-30.0f, 20.0f);
    return glm::vec3(BC.x + cosf(a) * pillarRadiusAt(y), y, BC.z + sinf(a) * pillarRadiusAt(y));
}

void launchTrains() {
    const int ty = curType();
    const int pairs = ty == BT_RAID ? 2 : 1;
    const int exits = ty == BT_RAID ? 2 : 1 + B.phase / 2;
    const float speed = 40.0f + 5.0f * std::min(B.phase, 4);
    std::vector<int> used;
    for (int p = 0; p < pairs; ++p) {
        Train base;
        base.speed = speed;
        base.a = pickMirror(-1);
        base.aPos = base.a >= 0 ? B.mirrors[base.a].c : pillarPoint();
        const float ia = frand(0, 2.0f * PI);
        base.inDir = glm::vec3(cosf(ia), 0, sinf(ia));
        const int each = pairs == 1 ? exits : 1;
        for (int k = 0; k < each; ++k) {
            Train T = base;
            T.primary = k == 0;
            T.b = -1;
            for (int tries = 0; tries < 8; ++tries) {       // 지금 고리에서 아직 안 쓴 거울
                const int i = pickMirror(ty);
                if (i >= 0 && i != T.a && std::find(used.begin(), used.end(), i) == used.end()) { T.b = i; break; }
            }
            if (T.b >= 0) used.push_back(T.b);
            T.bPos = T.b >= 0 ? B.mirrors[T.b].c : pillarPoint();
            B.trains.push_back(T);
        }
    }
}

bool carPose(const Train& T, int i, glm::vec3& p, glm::vec3& d) {
    if (T.stage != 1) return false;
    float u = T.s - CAR_LEN * 0.5f - i * (CAR_LEN + CAR_GAP);
    if (u < 0.0f) return false;
    if (u < IN_LEN) {
        if (!T.primary) return false;
        d = -T.inDir;
        p = T.aPos + T.inDir * IN_LEN + d * u;
        return true;
    }
    u -= IN_LEN;
    if (!T.aimed || u > OUT_LEN) return false;
    d = T.outDir;
    p = T.bPos + d * u;
    return true;
}

glm::mat4 carMat(glm::vec3 p, glm::vec3 d) {
    const glm::vec3 ref = fabsf(d.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    const glm::vec3 z = glm::normalize(glm::cross(d, ref)), y = glm::cross(z, d);
    return glm::mat4(glm::vec4(d, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(p, 1));
}

void updateTrains(float dt) {
    for (Train& T : B.trains) {
        T.t += dt;
        if (T.stage == 0) {
            if (T.a >= 0) T.aPos = B.mirrors[T.a].c;
            if (T.t >= 1.4f) T.stage = 1;
        }
        if (T.stage != 1) continue;
        T.s += T.speed * dt;
        if (!T.aimed) {
            if (T.b >= 0) T.bPos = B.mirrors[T.b].c;
            if (T.s >= IN_LEN) {    // 머리가 거울 A 에 닿은 순간 거울 B 에서 튀어나온다. B 는 깨지며 4 피해
                T.aimed = true;
                glm::vec3 d = chestPos() - T.bPos;
                d = glm::normalize(d + glm::vec3(0.0001f));
                d.y = std::max(d.y, -0.6f);
                T.outDir = glm::normalize(d);
                if (T.b >= 0) {
                    Mirror& m = B.mirrors[T.b];
                    if (m.alive && m.ring == curType()) hurtMirror(m, 4.0f, false);
                }
                glassBurst(T.bPos, T.outDir, glm::vec3(0.8f, 0.9f, 1.0f), 45, glm::vec3(2.0f), 2.5f);   // 열차 머리가 유리를 밀어내며 박살 낸다
                spawnSparks(T.bPos, TRAIN_FLASH, 25, 10.0f);
                sfx(T.bPos, 1.1f, 0.7f);
            }
        }
        for (int i = 0; i < TRAIN_CARS && !T.hit && !player.dead; ++i) {
            glm::vec3 p, d;
            if (!carPose(T, i, p, d)) continue;
            const glm::mat4 C = carMat(p, d);
            const glm::vec3 q = chestPos() - p;
            if (fabsf(glm::dot(q, d)) < CAR_LEN * 0.5f + 0.4f && fabsf(glm::dot(q, glm::vec3(C[1]))) < CAR_H * 0.5f + 0.9f &&
                fabsf(glm::dot(q, glm::vec3(C[2]))) < CAR_W * 0.5f + 0.4f) {
                T.hit = true;
                if (!abilityBlocksHit(d, nullptr)) {
                    hurtPlayer();
                    player.vel += d * 18.0f + glm::vec3(0, 6.0f, 0);
                    player.onGround = false;
                }
            }
        }
        if (T.s - (TRAIN_CARS - 0.5f) * (CAR_LEN + CAR_GAP) > IN_LEN + OUT_LEN) T.stage = 2;
    }
    B.trains.erase(std::remove_if(B.trains.begin(), B.trains.end(), [](const Train& T) { return T.stage == 2; }), B.trains.end());
}

bool trainWarns(int mirror) {
    for (const Train& T : B.trains)
        if ((T.stage == 0 || !T.aimed) && (T.a == mirror || T.b == mirror)) return true;
    return false;
}

// ---------------- 허브 정리: 등장하며 허브 열차를 하나씩 깨뜨리고 불을 끈다 ----------------
void retireTrack() {
    if (tracks.empty()) return;
    const int k = (int)tracks.size() - 1;
    for (int i = 0; i < tracks[k].cars; ++i) {
        if (!carVisible(tracks[k], carS(tracks[k], i))) continue;
        const glm::vec3 p(carWorld(k, i)[3]);
        glassBurst(p, glm::normalize(BC - p + glm::vec3(0.0001f)), glm::vec3(1.0f, 0.75f, 0.45f), 22, glm::vec3(3.0f, 1.5f, 3.0f), 1.2f);
        if (i == 0) sfx(p, 0.8f, 0.6f);
        spawnSparks(p, glm::vec3(1.0f, 0.8f, 0.5f), 12, 7.0f);
    }
    tracks.pop_back();      // 선로(들보)는 남고 열차와 벽 구멍만 사라진다
    for (LightSrc& L : localLights) L.col *= 0.9f;      // 열차 하나마다 역 불이 한 단계씩 꺼진다 (10편성이면 약 35%)
    ++B.tracksGone;
}

void clearHubTrains() {
    if (grap.onTrain) releaseGrapple();
    while (!tracks.empty()) retireTrack();
}

// ---------------- 페이즈 ----------------
void beginPhase() {
    B.stage = ST_FIGHT;
    B.phaseT = 0.0f;
    const int ty = curType();
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.kind != EK_MIRROR; }), enemies.end());
    B.homers.clear();
    B.trains.clear();
    B.stones.clear();
    B.platforms.clear();
    B.trainCd = 5.0f; B.attackCd = 2.0f; B.spawnCd = 2.0f; B.cloneCd = 2.0f;
    B.sniper = -2;
    B.floorT = 0.0f;
    if (ty == BT_AIR || ty == BT_RAID)      // 공중 발판 12장 (레이드에서도 바닥이 달아오를 때 쓴다)
        for (int k = 0; k < 12; ++k) {
            const float a = k * 2.4f + frand(-0.3f, 0.3f), r = 14.0f + (k % 4) * 7.0f;
            B.platforms.push_back(glm::vec3(cosf(a) * r, 6.0f + k * 2.0f, sinf(a) * r));
        }
    if (ty == BT_TICK) {        // 쉬던 고리 하나를 폭발시켜 조각 폭풍으로
        B.flockC = BC + glm::vec3(0, -30.0f, 0);
        B.diveCd = 5.0f;
        const glm::vec3 c = BC + glm::vec3(0, -20.0f, 0);
        glassBurst(c, glm::vec3(0, 1, 0), typeColor(BT_TICK), 120, glm::vec3(20.0f, 6.0f, 20.0f), 2.0f);
        spawnSparks(c, typeColor(BT_TICK), 60, 18.0f);
        sfx(c, 1.6f, 0.5f);
        for (int k = 0; k < 60; ++k) {
            const glm::vec3 out = glm::normalize(glm::vec3(frand(-1, 1), frand(-0.5f, 0.5f), frand(-1, 1)) + glm::vec3(0.001f));
            B.homers.push_back({ c + out * 6.0f, out * 25.0f, 12.0f, B.homerId++ });
        }
    }
    if (ty == BT_PARKOUR)       // 나선 징검다리 20장 + 4단마다 바깥으로 "비친 가짜" 한 장
        for (int i = 0; i < 20; ++i) {
            const float a = i * 0.32f, y = 3.0f + i * 1.6f;
            B.stones.push_back({ glm::vec3(cosf(a) * 12.0f, y, sinf(a) * 12.0f), false, 0.8f + i * 0.35f });
            if (i % 4 == 2) B.stones.push_back({ glm::vec3(cosf(a + 0.3f) * 17.0f, y + 0.8f, sinf(a + 0.3f) * 17.0f), true, 0.8f + i * 0.35f });
        }
    bannerText = "MIRROR " + std::to_string(B.phase + 1) + "/6 - " + TYPE_NAME[ty];
    bannerT = 2.5f;
}

void nextPhase() {
    ++B.phase;
    rotateHubTo(TYPE_FACE[curType()]);
    beginPhase();
}

void startBossFight() {
    B = Boss{};
    B.stage = ST_INTRO;
    if (grap.onTrain) releaseGrapple();
    std::mt19937 orderRng{ std::random_device{}() };    // 게임 rng 는 고정 시드라 켤 때마다 순서가 같다 → 판마다 새로
    std::shuffle(B.order, B.order + 5, orderRng);       // 앞 5면은 무작위, 레이드는 늘 마지막
    B.order[5] = BT_RAID;
    for (int ty = 0; ty < BT_RAID; ++ty)
        for (int s = 0; s < RING_COUNT[ty]; ++s) {
            Mirror m;
            m.ring = ty;
            m.slot = s;
            m.hp = m.maxHp = RING_HP[ty];
            B.mirrors.push_back(m);
        }
    bannerText = "MIRROR WARDEN";
    bannerT = 3.0f;
}

void jumpToPhase(int p) {
    p = glm::clamp(p, 0, BT_COUNT - 1);
    for (int k = 0; k < p; ++k)
        for (Mirror& m : B.mirrors) if (m.ring == B.order[k]) m.alive = false;
    clearHubTrains();
    B.phase = p;
    rotateHubTo(TYPE_FACE[curType()]);
    beginPhase();
}

float ringFrac() {
    if (curType() == BT_RAID) return B.pillarHp / PILLAR_HP;
    float hp = 0.0f, mx = 0.0f;
    for (const Mirror& m : B.mirrors)
        if (m.ring == curType()) { hp += std::max(0.0f, m.alive ? m.hp : 0.0f); mx += m.maxHp; }
    return mx > 0.0f ? hp / mx : 0.0f;
}

void slamTick(float dt);

// ---------------- 레이드: 거울 분신 (플레이어를 기둥 건너편에 비추고, 누른 기술을 0.7초 뒤 따라 쓴다) ----------------
const uint8_t TWIN_VAR = 200;           // 기본형 적 중 var 200 = 분신 (기본형 사수는 var 를 안 쓴다)
const float TWIN_DELAY = 0.7f;
struct Echo { float t; int k; };        // k: 0 좌클릭, 1 우클릭, 2 Q, 3 E, 4 SHIFT
static std::vector<Echo> twinEchoes;
static float twinRespawn = 0.0f, twinFireCd = 0.0f, twinDash = 0.0f;
static bool twinPrev[5] = {};

Enemy* findTwin() {
    for (Enemy& e : enemies) if (e.alive && e.kind == EK_BASIC && e.var == TWIN_VAR) return &e;
    return nullptr;
}
glm::vec3 twinSpot() {                  // 기둥 축에 대해 플레이어를 점대칭, 바닥 위
    glm::vec2 d(player.pos.x - BC.x, player.pos.z - BC.z);
    const float r = glm::clamp(glm::length(d), 15.0f, 60.0f);
    d = glm::length(d) > 0.01f ? glm::normalize(d) : glm::vec2(1, 0);
    return glm::vec3(BC.x - d.x * r, 0.0f, BC.z - d.y * r);
}
void twinShoot(glm::vec3 from, float yawOff, float speed) {
    glm::vec3 d = glm::normalize(chestPos() - from + glm::vec3(0.0001f));
    const float c = cosf(yawOff), sn = sinf(yawOff);
    d = glm::vec3(d.x * c - d.z * sn, d.y, d.x * sn + d.z * c);
    bullets.push_back(Bullet{ from, d * speed, false, true, 5.0f });
}
void twinTick(float dt, bool on) {
    Enemy* tw = findTwin();
    if (!on) {
        if (tw) tw->alive = false;
        twinEchoes.clear();
        twinRespawn = 0.0f;
        return;
    }
    if (!tw) {
        twinRespawn -= dt;
        if (twinRespawn > 0.0f) return;
        twinRespawn = 8.0f;                         // 깨면 8초 뒤 다시 비친다
        spawnMinion(twinSpot(), 2);
        tw = &enemies.back();
        tw->var = TWIN_VAR;
        tw->elite = true;
        tw->hp = 3.0f;
        tw->shootCd = 1e9f;                         // 스스로는 안 쏜다. 플레이어가 쓴 것만 따라 쓴다
        glassBurst(tw->pos + glm::vec3(0, 1.0f, 0), glm::vec3(0, 1, 0), typeColor(BT_RAID), 30, glm::vec3(0.5f, 1.0f, 0.5f), 1.2f);
        bannerText = "THE MIRROR COPIES YOU";
        bannerT = 2.0f;
    }
    tw->shootCd = 1e9f;
    twinDash = std::max(0.0f, twinDash - dt * 3.0f);
    const glm::vec3 spot = twinSpot();
    glm::vec3 toP = player.pos - spot; toP.y = 0.0f;
    const glm::vec3 fwd = glm::length(toP) > 0.01f ? glm::normalize(toP) : glm::vec3(1, 0, 0);
    tw->pos = spot + fwd * twinDash * 10.0f;        // SHIFT 를 따라 쓰면 잠깐 플레이어 쪽으로 미끄러진다
    if (float g = groundHeightAt(tw->pos + glm::vec3(0, 0.5f, 0), 0.7f); g > VOID_Y * 0.5f) tw->pos.y = g;
    tw->yaw = atan2f(-toP.x, -toP.z);
    tw->vel = glm::vec3(0.0f);

    if (gWindow && !player.dead && !cubeView && !settingsOpen && !titleOpen) {      // 플레이어가 누른 순간을 적어 둔다
        const bool now[5] = {
            glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS,
            glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS,
            glfwGetKey(gWindow, GLFW_KEY_Q) == GLFW_PRESS,
            glfwGetKey(gWindow, GLFW_KEY_E) == GLFW_PRESS,
            glfwGetKey(gWindow, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS };
        twinFireCd -= dt;
        for (int k = 0; k < 5; ++k) {
            const bool edge = now[k] && !twinPrev[k];
            if (edge || (k == 0 && now[0] && twinFireCd <= 0.0f)) {
                twinEchoes.push_back({ TWIN_DELAY, k });
                if (k == 0) twinFireCd = 0.4f;      // 꾹 누른 연사는 0.4초에 한 발만 따라 한다
            }
            twinPrev[k] = now[k];
        }
    }
    const glm::vec3 gun = tw->pos + glm::vec3(0, 1.3f, 0);
    for (Echo& ec : twinEchoes) {
        ec.t -= dt;
        if (ec.t > 0.0f) continue;
        switch (ec.k) {
        case 0: twinShoot(gun, 0.0f, 34.0f); break;
        case 1: for (int i = -1; i <= 1; ++i) twinShoot(gun, i * 0.12f, 30.0f); break;
        case 2:
            for (int i = -3; i <= 3; ++i) twinShoot(gun, i * 0.1f, 26.0f);
            bannerText = "MIRROR COPIES YOUR Q"; bannerT = 1.2f;
            break;
        case 3:
            twinDash = 1.0f;
            for (int i = 0; i < 3; ++i) twinShoot(gun, frand(-0.08f, 0.08f), 30.0f);
            bannerText = "MIRROR COPIES YOUR E"; bannerT = 1.2f;
            break;
        default: twinDash = 1.0f; break;
        }
        glassBurst(gun, fwd, typeColor(BT_RAID), 8, glm::vec3(0.3f), 1.0f);
        sfx(gun, 0.5f, 1.6f);
    }
    twinEchoes.erase(std::remove_if(twinEchoes.begin(), twinEchoes.end(), [](const Echo& e) { return e.t <= 0.0f; }), twinEchoes.end());
}

void fightTick(float dt) {
    const int ty = curType();
    B.floorHot = false;
    B.trainCd -= dt;
    if (B.trainCd <= 0.0f && B.phaseT > 3.0f) {
        launchTrains();
        B.trainCd = ty == BT_RAID ? 8.0f : 13.0f - B.phase;
    }
    switch (ty) {
    case BT_SWARM: swarmTick(dt, BC, false); break;
    case BT_SNIPER: sniperTick(dt, false); break;
    case BT_AIR:
        zoneTick(dt);
        B.attackCd -= dt;
        if (B.attackCd <= 0.0f) {
            B.attackCd = 2.2f;
            if (int i = pickMirror(BT_AIR); i >= 0) fireBullet(B.mirrors[i].c + B.mirrors[i].n, 26.0f);
        }
        break;
    case BT_PARKOUR: break;     // 열차만 (발판에서 떨어뜨린다)
    case BT_TICK: homerTick(dt, 6.0f, BC, false); break;
    case BT_RAID: {
        B.cloneCd -= dt;
        if (B.cloneCd <= 0.0f) {    // 분신: 남은 조각이 플레이어를 비춰 만든 적 3마리
            B.cloneCd = 12.0f;
            static const int KINDS[3] = { 2, 1, 4 };
            for (int k = 0; k < 3 && minionCount() < 6; ++k) {
                const float a = frand(0, 2.0f * PI), r = frand(25.0f, 50.0f);
                spawnMinion(glm::vec3(cosf(a) * r, 0.0f, sinf(a) * r), KINDS[k]);
            }
        }
        slamTick(dt);
        const glm::vec3 base(BC.x, 0.0f, BC.z);
        switch ((int)(B.phaseT / 9.0f) % 4) {   // 9초마다 앞 패턴 하나를 가볍게
        case 0: swarmTick(dt, base, true); break;
        case 1: sniperTick(dt, true); break;
        case 2: floorTick(dt); break;
        default: homerTick(dt, 3.0f, glm::vec3(BC.x, 40.0f, BC.z), true); break;
        }
        break;
    }
    }
    twinTick(dt, ty == BT_RAID && B.phaseT > 2.0f);
    bool ringDone = ty == BT_RAID ? false : true;
    if (ty != BT_RAID)
        for (const Mirror& m : B.mirrors) if (m.ring == ty && m.alive) ringDone = false;
    if (ringDone && B.stage == ST_FIGHT) {
        B.stage = ST_BREAK;
        B.stageT = 0.0f;
        bannerText = "MIRROR BROKEN - THE HUB TURNS";
        bannerT = 2.0f;
        glassBurst(BC, glm::vec3(0, 1, 0), typeColor(ty), 80, glm::vec3(20.0f, 30.0f, 20.0f), 0.8f);
        playSound("enemy/glass", 1.0f, 0.5f);    // 고리의 남은 테
    }
}

// 레이드: 기둥이 갈라져 아래 가시 토막을 팔처럼 들고, 플레이어 위로 옮겨 1.2초 예고 뒤 내려찍는다 (반경 10m)
const float SLAM_MOVE = 1.6f, SLAM_DROP = 0.35f, SLAM_BACK = 1.6f, SLAM_R = 10.0f;
void slamTick(float dt) {
    const int k = 0;
    if (B.segFall[k]) { B.slamT = -1.0f; return; }
    if (B.slamT < 0.0f) {
        B.slamCd -= dt;
        B.segOff[k] *= std::max(0.0f, 1.0f - dt * 2.0f);
        if (B.slamCd > 0.0f) return;
        B.slamT = 0.0f;
        B.slamCd = 7.0f;
    }
    const float t0 = B.slamT;
    B.slamT += dt;
    const float tipY = BC.y + SEG_LOW_Y[k] * PILLAR_H;          // 토막 아래 끝 높이 (오프셋 없을 때)
    if (B.slamT < SLAM_MOVE) {                                   // 플레이어 위 30m 로 옮기며 겨눈다 (마지막 0.4초는 고정)
        if (B.slamT < SLAM_MOVE - 0.4f) B.slamAt = glm::vec3(player.pos.x, 0.0f, player.pos.z);
        const float u = glm::smoothstep(0.0f, SLAM_MOVE, B.slamT);
        B.segOff[k] = glm::mix(glm::vec3(0.0f), glm::vec3(B.slamAt.x - BC.x, 30.0f - tipY, B.slamAt.z - BC.z), u);
    } else if (B.slamT < SLAM_MOVE + SLAM_DROP) {                // 내려찍기
        const float u = (B.slamT - SLAM_MOVE) / SLAM_DROP;
        B.segOff[k] = glm::vec3(B.slamAt.x - BC.x, glm::mix(30.0f, 0.0f, u * u) - tipY, B.slamAt.z - BC.z);
    } else {
        if (t0 < SLAM_MOVE + SLAM_DROP) {                        // 닿은 순간
            glassBurst(B.slamAt + glm::vec3(0, 0.5f, 0), glm::vec3(0, 1, 0), typeColor(BT_RAID), 90, glm::vec3(SLAM_R * 0.6f, 0.5f, SLAM_R * 0.6f), 2.2f);
            spawnSparks(B.slamAt + glm::vec3(0, 0.5f, 0), glm::vec3(1.0f, 0.9f, 0.5f), 50, 16.0f);
            sfx(B.slamAt, 1.8f, 0.4f);
            const glm::vec3 d = player.pos - B.slamAt;
            if (!player.dead && d.x * d.x + d.z * d.z < SLAM_R * SLAM_R && player.pos.y < 8.0f) {
                hurtPlayer();
                player.vel += glm::normalize(glm::vec3(d.x, 0, d.z) + glm::vec3(0.001f)) * 16.0f + glm::vec3(0, 9.0f, 0);
                player.onGround = false;
            }
        }
        const float u = glm::smoothstep(0.0f, SLAM_BACK, B.slamT - SLAM_MOVE - SLAM_DROP);
        B.segOff[k] = glm::mix(glm::vec3(B.slamAt.x - BC.x, -tipY, B.slamAt.z - BC.z), glm::vec3(0.0f), u);
        if (u >= 1.0f) B.slamT = -1.0f;
    }
}

void finishBoss() {
    B.stage = ST_DEAD;
    B.stageT = 0.0f;
    B.done = true;
    hubBeacon = false;      // 허브로 부르는 빛을 끈다
    glassBurst(BC, glm::vec3(0, 1, 0), typeColor(BT_RAID), 120, glm::vec3(PILLAR_W, PILLAR_H * 0.5f, PILLAR_W), 2.0f);
    spawnSparks(BC, glm::vec3(1.0f, 0.95f, 0.7f), 60, 12.0f);
    playSound("enemy/glass", 1.0f, 0.3f);
    playSound("enemy/glass", 0.8f, 0.55f);
    for (int k = 0; k < 3; ++k) if (!B.segGone[k]) glassBurst(BC + glm::vec3(0, SEG_MID_Y[k] * PILLAR_H, 0), glm::vec3(0, 1, 0), glm::vec3(0.9f, 0.92f, 1.0f), 120, glm::vec3(10.0f, 15.0f, 10.0f), 2.5f);
    B.fallers.clear();
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.kind != EK_MIRROR; }), enemies.end());
    B.homers.clear();
    B.trains.clear();
    B.platforms.clear();
    fadeColor = glm::vec3(1.0f);
    fadeT = 1.0f;
    B.endPos = player.pos;
    B.endLook = eyePosition() + forwardDir() * 60.0f;
    B.clearTime = runClock;
    bannerText = "MIRROR WARDEN SHATTERED";
    bannerT = 4.0f;
}

// ---------------- 그리기 ----------------
void drawBar(const glm::mat4& M, glm::vec3 c, glm::vec3 s, const Material& m) { drawMesh(cubeMesh, M * TRS(c, s), m); }

// Meshy 파츠 (assets/boss, 길이 1 로 구움)
enum BossPart { BP_CORE, BP_MIRROR, BP_SHARD_A, BP_SHARD_B, BP_COUNT };
const char* PART_NAME[BP_COUNT] = { "core", "mirror", "shard_a", "shard_b" };
const Model* part(int i) {
    static const Model* m[BP_COUNT];
    static bool tried = false;
    if (!tried) { tried = true; for (int k = 0; k < BP_COUNT; ++k) m[k] = loadModel("assets/boss/", PART_NAME[k], true); }
    return m[i];
}

// 기둥 몸체 (컨셉 그림 그대로): 위 1/3 이 가장 넓고 아래로 긴 가시인 방추. 겉에 각진 검은 유리 판이 겹겹이 붙고
// 판 테두리마다 가는 빛 선 (대부분 금빛 흰색, 일부 면 색), 앞뒤 가운데로 흰 빛 틈. 단위 크기(높이 1), 아래·가운데·위 3토막
const int SEG = 3, LINE_GROUPS = 8;     // 선 묶음: 0 금빛, 1~6 면 종류 색, 7 가운데 흰 틈
const float SEG_CUT[2] = { -0.2f, 0.15f };
const int TONES = 3;                    // 판 밝기 3단계: 거울처럼 주변을 비추는 판이 섞여 유리로 보이게
struct PillarMesh { Mesh body[SEG][TONES]; Mesh line[SEG][LINE_GROUPS]; bool built = false; } PM;
int segOf(float y) { return y < SEG_CUT[0] ? 0 : y < SEG_CUT[1] ? 1 : 2; }

void buildPillar() {
    PM.built = true;
    std::mt19937 rng(1234);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    std::vector<float> body[SEG][TONES], line[SEG][LINE_GROUPS];
    int tone = 0;
    auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        glm::vec3 n = glm::cross(b - a, c - a);
        if (glm::length(n) < 1e-9f) return;
        const glm::vec3 m = (a + b + c) / 3.0f;
        if (glm::dot(n, glm::vec3(m.x, 0, m.z)) < 0.0f) std::swap(b, c);     // 바깥을 보게
        pushTri(body[segOf(m.y)][tone], a, b, c);
    };
    auto edge = [&](glm::vec3 a, glm::vec3 b, glm::vec3 n, int g, float w) {
        const glm::vec3 side = glm::normalize(glm::cross(b - a, n)) * w;
        a += n * 0.001f; b += n * 0.001f;
        auto& d = line[segOf((a.y + b.y) * 0.5f)][g];
        pushQuad(d, a - side, b - side, b + side, a + side);
        pushQuad(d, a + side, b + side, b - side, a - side);
    };
    auto group = [&]() { return U(0, 1) < 0.8f ? 0 : 1 + (int)U(0, 5.99f); };
    auto surf = [&](float t, float ang) { const float r = pillarR(std::clamp(t, 0.0f, 1.0f)); return glm::vec3(cosf(ang) * r, t - 0.5f, sinf(ang) * r); };
    // 바탕: 줄마다 반 칸씩 엇갈린 고리 → 세로로 긴 마름모 면. 꼭짓점을 흔들어 면마다 기울기가 달라 빛을 따로 받는다
    const int L = 11, N = 7;
    glm::vec3 P[L + 1][N];
    for (int i = 0; i <= L; ++i)
        for (int j = 0; j < N; ++j) {
            const float t = (float)i / L, jit = (i == 0 || i == L) ? 0.0f : 1.0f;
            P[i][j] = surf(t + U(-0.015f, 0.015f) * jit, (j + 0.5f * (i % 2) + U(-0.15f, 0.15f) * jit) * 2.0f * PI / N) * glm::vec3(1.0f + U(-0.2f, 0.15f) * jit, 1, 1.0f + U(-0.2f, 0.15f) * jit);
        }
    for (int i = 0; i < L; ++i)
        for (int j = 0; j < N; ++j) {
            // 아래 줄 j, j+1 과 위 줄 사이 삼각형 두 개 (엇갈림 방향은 줄 홀짝으로)
            const int o = i % 2;
            const glm::vec3 a = P[i][j], b = P[i][(j + 1) % N], c = P[i + 1][(j + o) % N], d = P[i + 1][(j + 1 + o) % N];
            const glm::vec3 n = glm::normalize(glm::vec3(a.x + b.x + c.x, 0, a.z + b.z + c.z) + glm::vec3(1e-5f, 0, 0));
            tone = U(0, 1) < 0.6f ? 0 : U(0, 1) < 0.75f ? 1 : 2;
            tri(a, b, c);
            tone = U(0, 1) < 0.6f ? 0 : U(0, 1) < 0.75f ? 1 : 2;
            tri(b, d, c);
            if (U(0, 1) < 0.75f) edge(a, c, n, group(), 0.0011f);     // 비스듬한 선만 그려 마름모 그물
            if (U(0, 1) < 0.75f) edge(b, c, n, group(), 0.0011f);
            if (U(0, 1) < 0.2f) edge(a, b, n, group(), 0.0010f);
        }
    // 삐죽 나온 칼날 판 (겉선을 들쭉날쭉하게): 바탕 면 위에 비스듬히 선 좁은 마름모
    for (int k = 0; k < 40; ++k) {
        const float t = U(0.1f, 0.92f), ang = U(0, 2.0f * PI), r = pillarR(t);
        const float h = U(0.06f, 0.13f), w = U(0.25f, 0.45f);
        const glm::vec3 n(cosf(ang), 0, sinf(ang));
        const bool up = U(0, 1) < 0.5f;
        const glm::vec3 top = surf(t + h * 0.5f, ang) + n * (up ? r * U(0.25f, 0.5f) : 0.002f);
        const glm::vec3 bot = surf(t - h * 0.5f, ang) + n * (up ? 0.002f : r * U(0.25f, 0.5f));
        const glm::vec3 lft = surf(t, ang - w * 0.5f) + n * 0.002f, rgt = surf(t, ang + w * 0.5f) + n * 0.002f;
        const glm::vec3 ridge = (top + bot + lft + rgt) * 0.25f + n * r * 0.15f;
        tone = (int)U(0, 2.99f);
        tri(top, lft, ridge); tri(lft, bot, ridge); tri(bot, rgt, ridge); tri(rgt, top, ridge);
        const int g = group();
        edge(top, lft, n, g, 0.0011f); edge(top, rgt, n, g, 0.0011f); edge(bot, lft, n, g, 0.0011f); edge(bot, rgt, n, g, 0.0011f);
    }
    for (int side = 0; side < 2; ++side)        // 앞뒤 가운데 흰 빛 틈
        for (int i = 1; i < L - 1; ++i) {
            const float t0 = (float)i / L, t1 = (float)(i + 1) / L;
            const glm::vec3 n(side ? -1.0f : 1.0f, 0, 0);
            edge(n * (pillarR(t0) * 1.08f + 0.003f) + glm::vec3(0, t0 - 0.5f, 0), n * (pillarR(t1) * 1.08f + 0.003f) + glm::vec3(0, t1 - 0.5f, 0), n, 7, 0.0026f);
        }
    for (int k = 0; k < SEG; ++k) {
        for (int t = 0; t < TONES; ++t) PM.body[k][t] = uploadMesh(body[k][t]);
        for (int g = 0; g < LINE_GROUPS; ++g) PM.line[k][g] = uploadMesh(line[k][g]);
    }
}

void drawMirror(const Mirror& m, int index, const glm::mat4& spin = glm::mat4(1.0f)) {
    const bool active = m.ring == curType() && (B.stage == ST_FIGHT || B.stage == ST_BREAK);
    const glm::vec3 x = glm::normalize(glm::cross(glm::vec3(0, 1, 0), m.n));
    const glm::mat4 M = glm::translate(glm::mat4(1.0f), m.c) * spin * glm::mat4(glm::vec4(x, 0), glm::vec4(0, 1, 0, 0), glm::vec4(m.n, 0), glm::vec4(0, 0, 0, 1));
    glm::vec3 col = typeColor(m.ring);
    float glow = active ? 4.5f : 0.5f;     // 지금 기믹 거울: 테두리를 굵고 진하게
    const float et = active ? 0.24f : 0.06f;
    const float k = m.hp / m.maxHp;
    const int crack = k < 1.0f / 3.0f ? 2 : k < 2.0f / 3.0f ? 1 : 0;
    if (crack == 1 && active) glow *= 0.6f + 0.4f * sinf(globalTime * 12.0f);
    if (m.warnT > 0.0f) { col = glm::vec3(1.0f, 0.2f, 0.1f); glow = 4.0f; }
    if (trainWarns(index) && fmodf(globalTime * 8.0f, 1.0f) < 0.5f) { col = TRAIN_FLASH; glow = 5.0f; }
    const Material glass{ glm::vec3(0.6f, 0.66f, 0.76f) * (crack == 2 ? 1.4f : 1.0f), 1.8f, 200.0f, 0.12f + m.hitT * 8.0f, PAT_PLAIN };   // 거울: 밝고 번들거리게
    const Material frame{ glm::vec3(0.02f, 0.02f, 0.025f), 0.9f, 80.0f, 0.0f, PAT_PLAIN };
    const Material edge{ col, 0.0f, 1.0f, glow, PAT_PLAIN };
    const float t = 0.22f, hw = m.w * 0.5f, hh = m.h * 0.5f;
    const Model* pane = part(BP_MIRROR);
    if (pane) drawModel(pane, M * glm::scale(glm::mat4(1.0f), glm::vec3(m.w + t * 2.0f, (m.h + t * 2.0f) / 0.55f, 6.0f)),
                        Material{ glass.color * 1.6f, 1.3f, 128.0f, glass.emissive, PAT_MODEL });
    else drawBar(M, glm::vec3(0), glm::vec3(m.w, m.h, 0.1f), glass);
    for (int s = -1; s <= 1; s += 2) {
        if (!pane) {
            drawBar(M, glm::vec3(0, s * (hh + t * 0.5f), 0), glm::vec3(m.w + t * 2.0f, t, 0.3f), frame);
            drawBar(M, glm::vec3(s * (hw + t * 0.5f), 0, 0), glm::vec3(t, m.h, 0.3f), frame);
        }
        if (shadowPass) continue;
        drawBar(M, glm::vec3(0, s * (hh + t * 0.5f), 0.17f), glm::vec3(m.w + t * 2.0f + et, et, 0.03f), edge);
        drawBar(M, glm::vec3(s * (hw + t * 0.5f), 0, 0.17f), glm::vec3(et, m.h + t * 2.0f, 0.03f), edge);
    }
    if (shadowPass || crack == 0) return;
    const Material line{ glm::vec3(0.9f, 0.95f, 1.0f), 0.0f, 1.0f, 2.0f, PAT_PLAIN };
    const float diag = sqrtf(m.w * m.w + m.h * m.h);
    drawMesh(cubeMesh, M * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, 0.07f)) * glm::rotate(glm::mat4(1.0f), 1.1f, glm::vec3(0, 0, 1)) *
                       glm::scale(glm::mat4(1.0f), glm::vec3(diag * 0.8f, 0.05f, 0.02f)), line);
    if (crack == 2)
        drawMesh(cubeMesh, M * glm::translate(glm::mat4(1.0f), glm::vec3(0.2f, -0.4f, 0.07f)) * glm::rotate(glm::mat4(1.0f), -0.8f, glm::vec3(0, 0, 1)) *
                           glm::scale(glm::mat4(1.0f), glm::vec3(diag * 0.6f, 0.05f, 0.02f)), line);
}

void drawPillar() {
    float yOff = 0.0f, shake = 0.0f;
    if (B.stage == ST_INTRO) yOff = -90.0f * (1.0f - glm::smoothstep(0.0f, 2.5f, B.stageT));     // 바닥 밑에서 솟아오른다
    if (B.stage == ST_DYING) shake = 1.0f * B.stageT;
    const glm::vec3 col = typeColor(curType());
    const bool raid = curType() == BT_RAID && B.stage != ST_INTRO;
    float glow = (raid ? 4.5f : 2.5f) * (0.8f + 0.2f * sinf(globalTime * 3.0f)) + B.pillarHit * 10.0f;
    if (B.stage == ST_DYING) glow += B.stageT * 6.0f;
    for (const Train& T : B.trains)
        if ((T.a < 0 || T.b < 0) && (T.stage == 0 || !T.aimed) && fmodf(globalTime * 8.0f, 1.0f) < 0.5f) glow = 6.0f;
    const Material slit{ B.stage == ST_DYING ? glm::vec3(1.0f) : col, 0.0f, 1.0f, glow, PAT_PLAIN };
    if (!PM.built) buildPillar();
    // 세 토막이 따로 흔들리며 벌어진 틈으로 가운데 빛 결정이 보인다
    const glm::vec3 c(BC.x + frand(-shake, shake), BC.y + yOff, BC.z + frand(-shake, shake));
    const glm::mat4 R = glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), B.t * 0.15f, glm::vec3(0, 1, 0));
    const Material glass[TONES] = { { glm::vec3(0.05f, 0.055f, 0.07f), 2.2f, 220.0f, 0.7f, PAT_PLAIN },
                                    { glm::vec3(0.1f, 0.11f, 0.14f), 2.0f, 160.0f, 0.55f, PAT_PLAIN },
                                    { glm::vec3(0.2f, 0.22f, 0.27f), 1.8f, 120.0f, 0.6f, PAT_PLAIN } };
    for (int k = 0; k < SEG; ++k) {
        if (B.segGone[k]) continue;
        const float gap = (k - 1) * (2.0f + 1.0f * sinf(globalTime * 1.7f + k));
        const glm::vec3 cy(0, SEG_MID_Y[k] * PILLAR_H, 0);
        const glm::mat4 fall = glm::translate(glm::mat4(1.0f), B.segOff[k] + cy) * glm::rotate(glm::mat4(1.0f), B.segAng[k], glm::normalize(glm::vec3(1, 0, 0.4f))) * glm::translate(glm::mat4(1.0f), -cy);
        const glm::mat4 Mk = R * glm::translate(glm::mat4(1.0f), glm::vec3(0, gap, 0)) * fall * glm::rotate(glm::mat4(1.0f), 0.06f * sinf(globalTime * 0.9f + k * 2.0f), glm::vec3(0, 1, 0)) *
                             glm::scale(glm::mat4(1.0f), glm::vec3(PILLAR_H));
        for (int t = 0; t < TONES; ++t) drawMesh(PM.body[k][t], Mk, glass[t]);
        if (shadowPass) continue;
        for (int g = 0; g < LINE_GROUPS; ++g) {
            const bool cur = g >= 1 && g <= 6 && g - 1 == curType();
            const glm::vec3 lc = g == 0 ? glm::vec3(1.0f, 0.72f, 0.38f) : g == 7 ? slit.color * 0.3f + glm::vec3(0.7f) : typeColor(g - 1);
            const float hurt = curType() == BT_RAID ? 1.0f - B.pillarHp / PILLAR_HP : 0.0f;      // 레이드에서 깎일수록 금(선)이 밝아진다
            const float e = (g == 0 ? 0.55f + hurt * 2.5f : g == 7 ? 1.5f + glow * 0.3f : cur ? glow * 0.6f : 0.8f) * (B.segFall[k] ? 2.0f : 1.0f);
            drawMesh(PM.line[k][g], Mk, Material{ lc, 0.0f, 1.0f, e, PAT_PLAIN });
        }
    }
    if (part(BP_CORE) && !B.segGone[1])
        drawModel(part(BP_CORE), R * glm::scale(glm::mat4(1.0f), glm::vec3(PILLAR_H * 0.4f, PILLAR_H * 0.85f, PILLAR_H * 0.4f)), Material{ slit.color, 0.0f, 1.0f, glow * 0.35f, PAT_MODEL });
    // 떠도는 흑요석 파편
    for (int i = 0; i < 18 && part(BP_SHARD_A) && part(BP_SHARD_B); ++i) {
        const float a = i * 2.39996f + B.t * (0.12f + 0.03f * (i % 3)), y = -PILLAR_H * 0.4f + PILLAR_H * 0.8f * ((i * 5) % 12) / 11.0f;
        const float r = pillarRadiusAt(c.y + y) + 8.0f + 10.0f * ((i * 7) % 5) / 4.0f;
        const glm::vec3 p = c + glm::vec3(cosf(a) * r, y + 3.0f * sinf(globalTime * 0.7f + i), sinf(a) * r);
        const glm::mat4 Ms = glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), globalTime * 0.6f + i, glm::normalize(glm::vec3(1, i % 4, 2)));
        drawModel(part(i % 2 ? BP_SHARD_B : BP_SHARD_A), Ms * glm::scale(glm::mat4(1.0f), glm::vec3(6.0f + 3.0f * (i % 3))), Material{ glm::vec3(1.0f), 1.5f, 150.0f, 0.0f, PAT_MODEL });
    }
}

void drawTrainsBoss() {
    const Material body{ glm::vec3(0.62f, 0.64f, 0.68f), 0.9f, 72.0f, 0.0f, 0, TEX_METAL, 7.0f };
    const Material win{ glm::vec3(1.0f, 0.8f, 0.52f), 0.0f, 1.0f, 1.1f, 0 };
    for (const Train& T : B.trains)
        for (int i = 0; i < TRAIN_CARS; ++i) {
            glm::vec3 p, d;
            if (!carPose(T, i, p, d)) continue;
            const glm::mat4 C = carMat(p, d);
            if (trainModelOn()) { drawTrainCar(C, i == 0, i == TRAIN_CARS - 1); continue; }
            drawPart(C * glm::scale(glm::mat4(1.0f), glm::vec3(CAR_LEN, CAR_H, CAR_W)), body);
            drawPart(C * TRS({ 0, 0.35f, 0 }, { CAR_LEN * 0.9f, 0.75f, CAR_W + 0.04f }), win);
        }
}

void bossSelfTest() {
    bool ok = true;
    auto check = [&](bool c, const char* what) { if (!c) { ok = false; std::cout << "[boss] FAIL " << what << "\n"; } };
    Cubie saved[27];
    std::copy(cubies, cubies + 27, saved);
    const std::vector<glm::ivec3> undo = solveMoves();      // 돌린 기록도 되살려야 조립 연출이 맞게 돈다
    initCube();
    check(cubeSolved(), "fresh cube solved");
    turnSlice(0, 1, 1);
    check(!cubeSolved(), "turned cube not solved");
    turnSlice(0, 1, 3);
    check(cubeSolved(), "turned back solved");
    turnSlice(1, 0, 1);         // 가운데 층: 면 가운데 칸 4개가 옆 면으로 옮겨 가므로 안 맞는다
    check(!cubeSolved(), "middle slice not solved");
    scrambleCube(20);
    check(!cubeSolved() && cubies[HUB_CELL].orient == glm::mat3(1.0f), "scrambled cube, hub untouched");
    bool upright = true, moved = false;
    for (int i = 0; i < 27; ++i) {
        upright = upright && roomOrient(i) * glm::vec3(0, 1, 0) == glm::vec3(0, 1, 0);
        moved = moved || cubies[i].orient * glm::vec3(0, 1, 0) != glm::vec3(0, 1, 0);
    }
    check(upright && moved, "scrambled on all axes, yet every room starts floor-down");
    for (const glm::ivec3& m : solveMoves()) turnSlice(m.x, m.y, m.z);
    check(cubeSolved(), "solve moves undo the scramble");
    initCube();
    for (auto it = undo.rbegin(); it != undo.rend(); ++it) turnSlice(it->x, it->y, -it->z);
    bool same = true;
    for (int i = 0; i < 27; ++i) same = same && cubies[i].pos == saved[i].pos && cubies[i].orient == saved[i].orient;
    check(same, "cube state restored from its moves");
    std::copy(saved, saved + 27, cubies);
    for (const glm::mat3& O : { glm::mat3(1.0f), quarterTurn(0, 1) * quarterTurn(1, 1) })
        for (int f = 0; f < 6; ++f)
            check(glm::length(faceDown(O, f) * FACE_DIRS[f] - glm::vec3(0, -1, 0)) < 0.1f, "faceDown puts face on floor");
    Enemy e{};
    e.alive = true;
    e.hp = PROXY_HP - 3.0f;
    check(fabsf(proxyTaken(&e) - 3.0f) < 1e-4f, "proxy damage");
    e.alive = false;
    check(fabsf(proxyTaken(&e) - 4.0f) < 1e-4f, "proxy kill adds 1");
    check(fabsf(proxyTaken(nullptr) - KILL_DMG) < 1e-4f, "missing proxy = kill");
    for (int k = 0; k < BP_COUNT; ++k) check(part(k) != nullptr, PART_NAME[k]);
    check(pillarRadiusAt(BC.y + PILLAR_H * 0.2f) > 8.0f && pillarRadiusAt(BC.y - PILLAR_H * 0.5f) < 0.5f, "pillar profile (wide top third, spike tip)");
    {   // 분신은 기둥 축 건너편에 선다
        const glm::vec3 keep = player.pos;
        player.pos = glm::vec3(BC.x + 30.0f, 0.0f, BC.z);
        check(glm::length(twinSpot() - glm::vec3(BC.x - 30.0f, 0.0f, BC.z)) < 1e-3f, "raid twin mirrors the player across the pillar");
        player.pos = keep;
    }
    for (int k = 0; k < 2; ++k) check(fabsf(SEG_CUT[k] - SEG_LOW_Y[k + 1]) < 1e-4f, "segment cut matches fall split");
    for (int t = 0; t < BT_COUNT; ++t) check(typeOfColor(typeColor(t)) == t, "portal color maps back to its type");
    for (int z = 0; z < 8; ++z) {      // 바닥 조각 번호 = 그리는 조각 (각 a0 = z/8 바퀴 - PI)
        const float a = (z + 0.5f) * 2.0f * PI / 8.0f - PI;
        check(zoneOf(glm::vec3(cosf(a) * 30.0f, 0, sinf(a) * 30.0f)) == z, "floor zone index");
    }
    debugStartBoss();           // 보스전 중에 죽고 R: 보스전이 처음부터 다시
    B.stage = ST_FIGHT;
    player.dead = true;
    respawnInRoom();
    check(bossFighting() && B.stage == ST_INTRO && !player.dead, "death in boss fight restarts the boss");
    resetBoss(false);
    std::cout << "[boss] self-test " << (ok ? "ok" : "FAIL") << "\n";
}

} // namespace

// ===================================================================
// 공용 (cube.h)
// ===================================================================
float bossProxyScale(const Enemy& e) {
    if (e.var == PILLAR_VAR) return 50.0f / ENEMY_H;      // 기둥 가운데 50m
    if ((size_t)e.var < B.mirrors.size()) {
        const Mirror& m = B.mirrors[e.var];
        if (m.ring == BT_SNIPER) return 2.0f;              // 스나이퍼 거울: 가운데 작은 원만
        return m.h * 0.75f / ENEMY_H;
    }
    return 3.0f;
}

float bossGloom() {
    const float MAX_GLOOM = 0.6f;     // 다 어두워져도 허브 빛의 절반쯤은 남긴다 (render.cpp 가 0.8 을 곱한다: 52% 밝기). 거울·적이 보이게
    switch (B.stage) {
    case ST_OFF: return 0.0f;
    case ST_INTRO: return MAX_GLOOM * std::min(1.0f, B.stageT / 2.2f);       // 열차가 깨지며 불이 꺼져 간다
    case ST_DEAD: return MAX_GLOOM * std::max(0.0f, 1.0f - B.stageT / 3.0f);  // 처치 뒤 빛이 돌아온다
    default: return MAX_GLOOM;
    }
}

void resetBoss(bool newRun) {
    const bool done = B.done;     // 처치 기록은 판이 끝날 때까지 남긴다 (허브에 다시 와도 보스가 또 나오지 않게)
    B = Boss{};
    B.done = done && !newRun;
    if (newRun) runClock = 0.0f;
    boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const Box& b) { return b.owner == &BOX_TAG; }), boxes.end());
}

bool bossFighting() { return currentCell == HUB_CELL && B.stage >= ST_INTRO && B.stage <= ST_DYING; }

void debugStartBoss() {
    travelTo(HUB_CELL, glm::vec3(0.0f));     // 허브에 있어도 새로 지어 열차·조명을 처음 상태로
    lastCell = HUB_CELL;
    startBossFight();
}

void debugBossSkip() {
    if (B.stage == ST_INTRO) { B.stageT = 100.0f; return; }
    if (!fighting()) return;
    if (curType() == BT_RAID) { B.pillarHp = std::min(B.pillarHp, 0.5f); hurtPillar(1.0f); return; }
    for (Mirror& m : B.mirrors)
        if (m.ring == curType() && m.alive) shatterMirror(m);
}

// 보스전 BGM (assets/sounds/bgm/boss.wav): 등장부터 쓰러질 때까지, 허브 BGM 과 엇갈려 1.5초에 걸쳐 바뀐다
void updateBossMusic(float dt) {
    static int bgm = 0;
    static float vol = 0.0f;
    const float FULL = 0.45f;
    const bool want = currentCell == HUB_CELL && B.stage >= ST_INTRO && B.stage <= ST_DYING;
    if (!want && !bgm) return;
    if (want && !bgm) bgm = loopSound("bgm/boss", 0.0f);
    vol = glm::clamp(vol + (want ? dt : -dt) * FULL / 1.5f, 0.0f, FULL);
    setSoundVolume(bgm, vol);
    setSoundVolume(roomBgm, 0.35f * (1.0f - vol / FULL));
    if (!want && vol <= 0.0f) { stopSound(bgm); bgm = 0; }
}

void updateBoss(float dt) {
    updateBossMusic(dt);
    if (!B.done) runClock += dt;
    if (currentCell != HUB_CELL) { lastCell = currentCell; return; }
    if (lastCell != HUB_CELL && lastCell >= 0 && B.stage == ST_OFF && !B.done) {
        if (hubBeacon && cubeSolved()) startBossFight();     // 방을 다 깨고 큐브가 조립된 뒤, 허브에 들어오는 순간 한 번
    }
    lastCell = currentCell;
    if (B.stage == ST_OFF) return;

    B.t += dt;
    B.stageT += dt;
    B.phaseT += dt;
    B.pillarHit = std::max(0.0f, B.pillarHit - dt);
    for (Mirror& m : B.mirrors) m.hitT = std::max(0.0f, m.hitT - dt);
    layoutMirrors();

    switch (B.stage) {
    case ST_INTRO:
        if (!tracks.empty() && B.stageT > 0.3f + B.tracksGone * 0.2f) retireTrack();
        if (B.stageT > 2.5f) { clearHubTrains(); B.phase = 0; rotateHubTo(TYPE_FACE[curType()]); beginPhase(); }
        break;
    case ST_FIGHT: fightTick(dt); break;
    case ST_BREAK:          // 고리가 무너지는 0.8초 동안 세상이 느려진다 → 허브가 돌고 새 고리가 바닥에서 솟는다
        if (B.stageT < 0.8f) timeScale = std::min(timeScale, 0.25f);
        if (B.stageT > 0.8f) nextPhase();
        break;
    case ST_DYING:
        if (frand(0, 1) < 0.7f) spawnSparks(BC + glm::vec3(frand(-6, 6), frand(-40, 30), frand(-6, 6)), glm::vec3(1.0f, 0.9f, 0.6f), 5, 9.0f);
        if (B.stageT > 1.8f) finishBoss();
        break;
    case ST_DEAD:
        if (B.stageT < 1.2f) timeScale = std::min(timeScale, 0.3f);      // 처치 순간 1.2초 느리게
        for (int i = 0; i < 6; ++i)         // 포탈이 켜질 때마다 한 음씩 높아지는 유리 소리
            if (const float at = END_BEAM0 + i * END_BEAM_GAP; B.stageT >= at && B.stageT - dt < at) playSound("enemy/glass", 0.55f, 1.3f + i * 0.15f);
        if (const float at = END_CORE0 + END_CORE_T; B.stageT >= at && B.stageT - dt < at) {      // 작은 큐브가 맞물리는 순간
            playSound("enemy/glass", 1.0f, 0.45f);
            spawnSparks(BC, glm::vec3(1.0f, 0.85f, 0.5f), 90, 16.0f);
            fadeColor = glm::vec3(1.0f, 0.92f, 0.75f);
            fadeT = 0.55f;
        }
        if (B.stageT > END_BEAM0 && B.stageT < END_FREE) {
            // 엔딩 동안 카메라는 선로·기둥에 안 가리게 가운데 높이로 떠올라 큐브를 보고, 끝나기 전 제자리로 내려온다
            glm::vec3 side = B.endPos - BC;
            side.y = 0.0f;
            side = glm::length(side) > 1.0f ? glm::normalize(side) : glm::vec3(0, 0, 1);
            const glm::vec3 vantage = BC + side * 58.0f - glm::vec3(0, EYE_H + 4.0f, 0);
            const float up = glm::smoothstep(END_BEAM0, END_BEAM0 + 2.5f, B.stageT), down = glm::smoothstep(END_FREE - 2.0f, END_FREE, B.stageT);
            player.pos = glm::mix(glm::mix(B.endPos, vantage, up), B.endPos, down);
            player.vel = glm::vec3(0.0f);
            aimAt(glm::mix(glm::mix(B.endLook, BC, up), B.endLook, down));
        }
        break;
    default: break;
    }
    updateTrains(dt);
    updateHomers(dt);
    updateFallers(dt);
    updateSegments(dt);
    syncProxies();
    syncBoxes();
    if (B.stage != ST_DEAD) {
        const glm::vec3 col = typeColor(curType());
        for (int k = 0; k < 3; ++k)     // 기둥을 따라 면 색 빛 세 개 (어두운 허브에서 몸체가 묻히지 않게)
            fxLights.push_back({ BC + glm::vec3(0, (k - 1) * 35.0f, 0) + glm::vec3(cosf(B.t * 0.3f + k * 2.1f), 0, sinf(B.t * 0.3f + k * 2.1f)) * 22.0f, col * 4.0f, 70.0f });
        fxLights.push_back({ glm::vec3(0, 3.0f, 0), col * (B.floorHot && B.floorT > 1.0f ? 4.0f : 1.5f), 50.0f });
    }
}

// 바닥에 눕힌 빛 막대 (a→b, 폭 w)
void floorBar(glm::vec3 a, glm::vec3 b, float w, const Material& m) {
    const glm::vec3 d = b - a;
    if (glm::length(d) < 0.01f) return;
    drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), (a + b) * 0.5f) * orientTo(d) * glm::scale(glm::mat4(1.0f), glm::vec3(w, 0.04f, glm::length(d))), m);
}

// 면 패턴 연출: 공중 바닥 금·무너짐, 파쿠르 빛 열차, 레이드 내려찍기 예고
void drawPatternFx() {
    if (!fighting()) return;
    const int ty = curType();
    if (ty == BT_AIR)
        for (int z = 0; z < 8; ++z) {
            if (B.zone[z] == 0) continue;
            const bool warn = B.zone[z] == 1;
            if (warn && fmodf(globalTime * 6.0f, 1.0f) < 0.35f) continue;
            const Material m{ warn ? glm::vec3(1.0f) : typeColor(BT_AIR) * glm::vec3(0.6f, 0.8f, 1.0f), 0.0f, 1.0f, warn ? 2.5f : 4.0f, PAT_PLAIN };
            const float a0 = z * 2.0f * PI / 8.0f - PI, da = 2.0f * PI / 8.0f;
            std::mt19937 r(z * 31 + 7);     // 조각마다 같은 금 무늬
            auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(r); };
            for (int k = 0; k < (warn ? 7 : 14); ++k) {     // 바깥으로 갈라지는 금
                const float a = a0 + U(0.05f, 0.95f) * da, r0 = U(4.0f, 40.0f), r1 = r0 + U(15.0f, 45.0f);
                floorBar(glm::vec3(cosf(a) * r0, 0.05f, sinf(a) * r0), glm::vec3(cosf(a + U(-0.08f, 0.08f)) * r1, 0.05f, sinf(a + U(-0.08f, 0.08f)) * r1), warn ? 0.12f : 0.25f, m);
            }
            for (float rr = 15.0f; rr < 90.0f; rr += warn ? 25.0f : 12.0f)      // 둘레 금
                floorBar(glm::vec3(cosf(a0) * rr, 0.05f, sinf(a0) * rr), glm::vec3(cosf(a0 + da) * rr, 0.05f, sinf(a0 + da) * rr), warn ? 0.1f : 0.2f, m);
        }
    if (ty == BT_PARKOUR) {         // 빛 열차가 나선을 그리며 지나가고 지나간 자리에 판이 멈춘다
        const Material head{ TRAIN_FLASH, 0.0f, 1.0f, 8.0f, PAT_PLAIN };
        for (size_t i = 0; i + 1 < B.stones.size(); ++i) {
            const Stone& s = B.stones[i];
            if (s.fake) continue;
            size_t j = i + 1;
            while (j < B.stones.size() && B.stones[j].fake) ++j;
            if (j >= B.stones.size()) break;
            const float u = (B.phaseT - s.bornT) / (B.stones[j].bornT - s.bornT);
            if (u < 0.0f || u >= 1.0f) continue;
            const glm::vec3 p = glm::mix(s.c, B.stones[j].c, u), d = B.stones[j].c - s.c;
            drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), p) * orientTo(d) * glm::scale(glm::mat4(1.0f), glm::vec3(1.2f, 1.2f, 6.0f)), head);
            fxLights.push_back({ p, TRAIN_FLASH * 4.0f, 18.0f });
        }
    }
    if (ty == BT_RAID && B.slamT >= 0.0f && B.slamT < SLAM_MOVE + SLAM_DROP) {     // 내려찍을 자리: 빨간 원
        const Material m{ glm::vec3(1.0f, 0.15f, 0.1f), 0.0f, 1.0f, B.slamT > SLAM_MOVE - 0.4f ? 6.0f : 2.5f, PAT_PLAIN };
        for (int k = 0; k < 24; ++k) {
            const float a0 = k * 2.0f * PI / 24.0f, a1 = (k + 1) * 2.0f * PI / 24.0f;
            floorBar(B.slamAt + glm::vec3(cosf(a0), 0.06f, sinf(a0)) * SLAM_R, B.slamAt + glm::vec3(cosf(a1), 0.06f, sinf(a1)) * SLAM_R, 0.3f, m);
        }
    }
}

// 허브 여섯 면 포탈: 면 색 소용돌이를 띄우고 같은 색 거울 고리와 빛줄기로 잇는다.
// 지금 면은 크게 맥동하고 굵은 빛줄기, 쉬는 면은 작게, 이미 깬 면은 꺼진다
bool typeBeaten(int t) {
    for (int k = 0; k < B.phase && k < BT_COUNT; ++k) if (B.order[k] == t) return true;
    return B.stage == ST_DEAD;
}
glm::vec3 ringCenter(int t) {
    if (t == BT_RAID) return BC;
    glm::vec3 sum(0.0f);
    int n = 0;
    for (const Mirror& m : B.mirrors) if (m.ring == t && m.alive) { sum += m.c; ++n; }
    return n ? sum / (float)n : BC;
}
void drawPortals() {
    if (B.stage == ST_OFF || B.stage == ST_DEAD) return;
    for (const glm::vec3& D : FACE_DIRS) {
        const int t = typeOfColor(portalColor(D));
        if (t < 0 || typeBeaten(t)) continue;
        const glm::vec3 col = typeColor(t), pos = portalWorldPos(D) - D * 3.0f;
        const bool cur = t == curType() && B.stage != ST_INTRO;
        const float pulse = 0.5f + 0.5f * sinf(globalTime * 4.0f);
        const glm::vec3 to = ringCenter(t), d = to - pos;
        const float L = glm::length(d), w = cur ? 0.5f + 0.4f * pulse : 0.15f;
        if (L > 1.0f)
            drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), pos + d * 0.5f) * orientTo(d) * glm::scale(glm::mat4(1.0f), glm::vec3(w, w, L)),
                     Material{ col, 0.0f, 1.0f, cur ? 3.0f + 3.0f * pulse : 1.2f, PAT_PLAIN });
        if (cur) fxLights.push_back({ pos - D * 6.0f, col * (3.0f + 3.0f * pulse), 45.0f });
    }
}

// 엔딩 그리기: 여섯 포탈 빛줄기가 가운데로 뻗고, 그 끝에서 3x3x3 작은 큐브가 흩어졌다 맞물리며 돈다
void drawEnding() {
    const float t = B.stageT;
    for (int i = 0; i < 6; ++i) {
        const float k = t - (END_BEAM0 + i * END_BEAM_GAP);
        if (k < 0.0f) continue;
        const glm::vec3 D = FACE_DIRS[i], col = portalColor(D), pos = portalWorldPos(D) - D * 3.0f;
        const float grow = glm::clamp(k / 0.5f, 0.0f, 1.0f), pulse = 0.5f + 0.5f * sinf(globalTime * 6.0f + i);
        const glm::vec3 d = (BC - pos) * grow;
        const float L = glm::length(d), w = (0.3f + 0.9f * grow) * (0.8f + 0.4f * pulse);
        if (L > 0.5f)
            drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), pos + d * 0.5f) * orientTo(d) * glm::scale(glm::mat4(1.0f), glm::vec3(w, w, L)),
                     Material{ col, 0.0f, 1.0f, 4.0f + 3.0f * pulse, PAT_PLAIN });
        fxLights.push_back({ pos - D * 6.0f, col * 5.0f, 60.0f });
    }
    const float c = t - END_CORE0;
    if (c <= 0.0f) return;
    const bool locked = c > END_CORE_T;
    const float spread = 1.0f + 2.0f * (1.0f - glm::smoothstep(0.0f, END_CORE_T, c)), s = 6.0f;
    const float size = s * 0.9f * std::min(1.0f, c / 0.5f), glow = locked ? 2.0f + 1.5f * sinf(globalTime * 3.0f) : 3.5f;
    const glm::mat4 R = glm::translate(glm::mat4(1.0f), BC) * glm::rotate(glm::mat4(1.0f), globalTime * 0.6f, glm::normalize(glm::vec3(0.4f, 1.0f, 0.2f)));
    for (int z = -1; z <= 1; ++z)
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                const glm::vec3 p((float)x, (float)y, (float)z);
                glm::vec3 col(1.0f, 0.95f, 0.85f);       // 가운데 칸(허브)은 흰빛, 나머지는 바깥쪽 면 색
                float best = 0.5f;
                for (int f = 0; f < 6; ++f) if (glm::dot(FACE_DIRS[f], p) > best) { best = glm::dot(FACE_DIRS[f], p); col = FACE_COLORS[f]; }
                drawMesh(cubeMesh, R * TRS(p * s * spread, glm::vec3(size)), Material{ col, 0.0f, 1.0f, glow, PAT_PLAIN });
            }
    fxLights.push_back({ BC, glm::vec3(1.0f, 0.9f, 0.7f) * (locked ? 8.0f : 4.0f), 90.0f });
}

// 엔딩 자막 (HUD 맨 위): 위아래 검은 띠, 어둡게 깔고 한 줄씩. 조작이 풀린 뒤에도 새 판 안내는 남는다
void drawBossEnding(Batch2D& b, int w, int h) {
    if (B.stage != ST_DEAD || currentCell != HUB_CELL) return;
    const float t = B.stageT, ui = h / 720.0f, cx = w * 0.5f;
    const float out = 1.0f - glm::smoothstep(END_FREE, END_FREE + 2.0f, t);
    const float bar = 70.0f * ui * glm::smoothstep(END_BEAM0, END_BEAM0 + 1.0f, t) * out;
    b.rect(0, 0, (float)w, bar, glm::vec4(0, 0, 0, 1));
    b.rect(0, h - bar, (float)w, bar, glm::vec4(0, 0, 0, 1));
    b.rect(0, 0, (float)w, (float)h, glm::vec4(0, 0, 0, 0.7f * glm::smoothstep(END_TEXT0, END_TEXT0 + 1.5f, t) * out));
    auto line = [&](float at, float y, float s, const std::string& str, glm::vec4 col) {
        col.a *= glm::smoothstep(at, at + 0.8f, t) * out;
        if (col.a > 0.0f) drawTextCentered(b, cx, y, s * ui, str, col);
    };
    int rooms = 0, abil = 0;
    for (int c = 0; c < 27; ++c) rooms += c != HUB_CELL && roomCleared[c];
    for (int i = 0; i < ITEM_COUNT; ++i) abil += abilityObtained(i);
    const int sec = (int)B.clearTime;
    char tm[32];
    snprintf(tm, sizeof tm, "%d:%02d", sec / 60, sec % 60);
    const glm::vec4 gold(1.0f, 0.82f, 0.4f, 1.0f), white(1.0f, 1.0f, 1.0f, 0.95f), dim(0.8f, 0.85f, 0.95f, 0.85f);
    line(END_TEXT0, h * 0.64f, 5.0f, "THE CUBE IS WHOLE", gold);
    line(END_TEXT0 + 1.5f, h * 0.55f, 2.2f, "MIRROR WARDEN DEFEATED", white);
    line(END_TEXT0 + 2.5f, h * 0.47f, 1.8f, std::string("CLEAR TIME   ") + tm, dim);
    line(END_TEXT0 + 3.0f, h * 0.43f, 1.8f, "ROOMS   " + std::to_string(rooms) + "/26", dim);
    line(END_TEXT0 + 3.5f, h * 0.39f, 1.8f, "ABILITIES   " + std::to_string(abil) + "/" + std::to_string(ITEM_COUNT), dim);
    line(END_TEXT0 + 5.0f, h * 0.28f, 2.6f, "THANK YOU FOR PLAYING", glm::vec4(0.45f, 0.92f, 1.0f, 1.0f));
    if (t > END_TEXT0 + 6.5f)
        drawTextCentered(b, cx, 96.0f * ui, 1.8f * ui, "[SHIFT+R] NEW RUN", glm::vec4(1, 1, 1, 0.55f + 0.4f * sinf(globalTime * 4.0f)));
}

static bool shotPillarOnly = false;     // --bossshot -1: 기둥만 가까이서 본다

void drawBoss() {
    if (B.stage == ST_OFF || currentCell != HUB_CELL) return;
    if (B.stage != ST_DEAD) drawPillar();
    if (shotPillarOnly) return;
    for (const Faller& f : B.fallers) drawMirror(f.m, -99, glm::rotate(glm::mat4(1.0f), f.ang, f.axis));
    for (int i = 0; i < (int)B.mirrors.size(); ++i)
        if (B.mirrors[i].alive && B.stage != ST_DEAD) drawMirror(B.mirrors[i], i);
    drawTrainsBoss();
    const Material plat{ glm::vec3(0.5f, 0.56f, 0.66f), 1.1f, 110.0f, 0.12f + 0.15f * (sinf(globalTime * 9.0f) > 0.7f), PAT_PLAIN };
    for (const Stone& s : B.stones)      // 가짜 징검다리: 상자가 없어 밟으면 빠진다. 아주 약하게 일렁인다
        if (s.fake && B.phaseT >= s.bornT) drawMesh(cubeMesh, TRS(s.c, glm::vec3(3.2f, 0.35f, 3.2f)), plat);
    if (shadowPass) return;
    drawPatternFx();
    drawPortals();
    if (B.stage == ST_DEAD) drawEnding();
    if (B.sniper != -2 && !player.dead) {   // 저격 조준선: 빨간 저격수(render.cpp)와 같은 방식, 색만 파랑. 벽·장애물에 막히면 거기까지
        glm::vec3 to = B.sniperAim;
        float tHit = 1.0f;
        if (segmentBlocked(B.sniperFrom, to, &tHit)) to = B.sniperFrom + (to - B.sniperFrom) * tHit;
        const glm::vec3 d = to - B.sniperFrom;
        const float L = glm::length(d), c = 1.0f - B.sniperT / SNIPE_CHARGE;
        const bool blink = c > 0.8f && fmodf(globalTime * 14.0f, 1.0f) < 0.5f;
        const Material laser{ glm::vec3(0.1f, 0.35f, 1.0f), 0.0f, 1.0f, blink ? 9.0f : 1.5f + 4.0f * c, 0 };
        const float th = 0.012f + 0.02f * c;
        if (L > 0.05f) drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), B.sniperFrom + d * 0.5f) * orientTo(d) * glm::scale(glm::mat4(1.0f), glm::vec3(th, th, L)), laser);
        if (B.sniperBounce >= 0 && B.sniper >= 0) {    // 저격 거울 → 반사 거울 구간 (거울 사이라 조금 굵게)
            const glm::vec3 a = B.mirrors[B.sniper].c + B.mirrors[B.sniper].n * 0.4f, e = B.sniperFrom - a;
            if (glm::length(e) > 0.05f)
                drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), a + e * 0.5f) * orientTo(e) * glm::scale(glm::mat4(1.0f), glm::vec3(th * 4.0f, th * 4.0f, glm::length(e))), laser);
        }
    }
    const Material shardM{ glm::vec3(1.0f, 0.55f, 0.15f), 0.0f, 1.0f, 3.0f, PAT_PLAIN };
    for (const Homer& h : B.homers)
        drawMesh(tetraMesh, glm::translate(glm::mat4(1.0f), h.pos) * orientTo(h.vel) * glm::scale(glm::mat4(1.0f), glm::vec3(0.35f, 0.35f, 0.8f)), shardM);
}

void drawBossHud(Batch2D& b, int w, int h) {
    if (B.stage == ST_OFF || B.stage == ST_DEAD || currentCell != HUB_CELL) return;
    const float ui = h / 720.0f, cx = w * 0.5f;
    const float bw = 620.0f * ui, gap = 6.0f * ui, segW = (bw - gap * 5.0f) / 6.0f, bh = 14.0f * ui, y = h - 84.0f * ui, bx = cx - bw * 0.5f;
    drawTextCentered(b, cx, y + bh + 8.0f * ui, 2.0f * ui, "MIRROR WARDEN", glm::vec4(0.9f, 0.92f, 1.0f, 0.95f));
    const bool intro = B.stage == ST_INTRO;
    for (int k = 0; k < BT_COUNT; ++k) {
        const glm::vec3 col = typeColor(B.order[k]);
        const float fill = intro || k > B.phase ? 1.0f : k < B.phase ? 0.0f : ringFrac();
        const float x = bx + k * (segW + gap);
        b.rect(x - 2 * ui, y - 2 * ui, segW + 4 * ui, bh + 4 * ui, glm::vec4(0, 0, 0, 0.55f));
        b.rect(x, y, segW * fill, bh, glm::vec4(col, k == B.phase && !intro ? 0.95f : 0.6f));
    }
    if (!intro) {
        std::string label = TYPE_NAME[curType()];
        if (curType() != BT_RAID) {     // 남은 거울 수
            int alive = 0;
            for (const Mirror& m : B.mirrors) alive += m.ring == curType() && m.alive;
            label += "  " + std::to_string(alive) + "/" + std::to_string(RING_COUNT[curType()]);
        }
        drawTextCentered(b, cx, y - 20.0f * ui, 1.6f * ui, label, glm::vec4(typeColor(curType()), 1.0f));
    }
    if (B.floorHot && B.floorT > 0.05f) {   // 바닥에 서 있던 시간 (2초가 차면 피해)
        const float gw = 160.0f * ui, gx = cx - gw * 0.5f, gy = h * 0.3f;
        b.rect(gx - 2 * ui, gy - 2 * ui, gw + 4 * ui, 10 * ui, glm::vec4(0, 0, 0, 0.5f));
        b.rect(gx, gy, gw * std::min(1.0f, B.floorT / 2.0f), 6 * ui, glm::vec4(1.0f, 1.0f, 1.0f, B.floorT >= 2.0f ? 0.6f + 0.4f * sinf(globalTime * 14.0f) : 0.8f));
        drawTextCentered(b, cx, gy + 12 * ui, 1.4f * ui, curType() == BT_AIR ? "THE FLOOR SHATTERS - GET UP" : "FLOOR IS BURNING - GET UP", glm::vec4(1, 1, 1, 0.85f));
    }
}

// --bossshot [페이즈 0~5] [폴더]: 자체 검사 → 보스 시작 → 그 페이즈로 건너뛰고 스크린샷 3장
// type 0~5: 그 면 패턴 (0 물량 1 스나 2 공중 3 파쿠르 4 틱뎀 5 레이드), -1: 기둥만 멀리서, -2: 레이드에서 위 토막이 떨어지는 장면
// --bossshot -3: 방 22 에서 Shift+6(모든 방 클리어)으로 조립 연출 → 허브 포털 → 허브에 들어가 보스 시작까지
static bool assemblyShotStep(int w, int h, const std::string& dir) {
    static double t0 = -1.0;
    static int saved = 0;
    const double now = glfwGetTime();
    if (t0 < 0.0) {
        t0 = now;
        godMode = true;
        bossSelfTest();
        travelTo(22, glm::vec3(0.0f));
        debugClearAllRooms();       // Shift+6 과 같다
    }
    helpT = 0.0f;
    const double times[5] = { 3.4, 6.5, 11.5, 15.5, 19.5 };
    if (!cubeView && now - t0 > 13.0) {
        if (currentCell != HUB_CELL) {
            for (const glm::vec3& D : FACE_DIRS)
                if (portalTarget(D) == HUB_CELL) { player.pos = ROOM_C - D * 30.0f - glm::vec3(0, ROOM_HALF - 1.0f, 0); player.pos.y = 1.0f; aimAt(portalWorldPos(D)); }
            if (now - t0 > 16.5) travelTo(HUB_CELL, glm::vec3(0.0f));
        }
    }
    if (saved < 5 && now - t0 > times[saved]) {
        const std::string path = dir + "/asmshot_" + std::to_string(saved) + ".ppm";
        saveScreenshot(w, h, path);
        std::cout << "[asmshot] " << path << " cubeView " << cubeView << " beacon " << hubBeacon << " solved " << cubeSolved()
                  << " cell " << currentCell << " boss " << (B.stage != ST_OFF) << "\n";
        ++saved;
    }
    return saved < 5 && now - t0 < 30.0;
}

// --bossshot -4: 보스를 바로 처치해 엔딩 (빛줄기 → 작은 큐브 조립 → 자막 → 조작 풀림)
static bool endingShotStep(int w, int h, const std::string& dir) {
    static double t0 = -1.0;
    static int saved = 0;
    const double now = glfwGetTime();
    if (t0 < 0.0) {
        t0 = now;
        godMode = true;
        bossSelfTest();
        debugStartBoss();
        player.pos = glm::vec3(0.0f, 1.0f, 55.0f);
        aimAt(BC);
        finishBoss();
    }
    helpT = 0.0f;
    const float times[5] = { 4.0f, 6.6f, 7.6f, 14.5f, 19.5f };     // 보스 stageT 기준
    if (saved < 5 && B.stage == ST_DEAD && B.stageT > times[saved]) {
        const std::string path = dir + "/endshot_" + std::to_string(saved) + ".ppm";
        saveScreenshot(w, h, path);
        std::cout << "[endshot] " << path << " t " << B.stageT << " clear " << B.clearTime << "\n";
        ++saved;
    }
    return saved < 5 && now - t0 < 40.0;
}

bool bossShotStep(int w, int h, int type, const std::string& dir) {
    if (type == -3) return assemblyShotStep(w, h, dir);
    if (type == -4) return endingShotStep(w, h, dir);
    static double t0 = -1.0;
    static int saved = 0;
    static bool broke = false;
    const double now = glfwGetTime();
    const bool far = type < 0;
    const int ty = type == -2 ? BT_RAID : std::max(type, 0);
    if (t0 < 0.0) {
        t0 = now;
        godMode = true;
        bossSelfTest();
        debugStartBoss();
        const int at = ty == BT_RAID ? BT_COUNT - 1 : 0;
        for (int k = 0; k < BT_COUNT; ++k) if (B.order[k] == ty) std::swap(B.order[k], B.order[at]);
        jumpToPhase(at);
        shotPillarOnly = type == -1;
        if (type >= 0) { B.phaseT = 3.1f; B.slamCd = 0.5f; B.zoneCd = 0.0f; B.trainCd = 99.0f; }
    }
    helpT = 0.0f;
    const glm::vec3 stand = far ? glm::vec3(30.0f, 2.0f, 50.0f) : ty == BT_AIR ? glm::vec3(0.0f, 25.0f, 60.0f) : glm::vec3(0.0f, 1.0f, 45.0f);
    if (!rotAnimActive && now - t0 < 2.9) { player.pos = stand; player.vel = glm::vec3(0.0f); }
    if (!rotAnimActive && B.stage != ST_OFF && now - t0 > 2.95 && !broke) {
        broke = true;
        if (type == -2) dropSegment(2);
        else if (ty == BT_SWARM)        // 꽂힌 거울 하나를 깨서 나온 분신이 함께 부서지는 장면
            if (int i = pickMirror(BT_SWARM); i >= 0) shatterMirror(B.mirrors[i]);
    }
    if (!rotAnimActive && B.stage != ST_OFF) {
        const int i = pickMirror(curType());
        glm::vec3 look = i >= 0 ? B.mirrors[i].c : BC;
        if (far) look = BC;
        else if (!B.fallers.empty()) look = B.fallers.back().m.c;
        else if (ty == BT_AIR) look = glm::vec3(0.0f, 0.0f, 10.0f);
        else if (ty == BT_PARKOUR) look = glm::vec3(0.0f, 18.0f, 0.0f);
        else if (ty == BT_TICK) look = B.flockC;
        else if (ty == BT_RAID) look = B.slamT >= 0.0f ? B.slamAt + glm::vec3(0, 12.0f, 0) : BC;
        aimAt(look);
    }
    if (!rotAnimActive && now - t0 > 3.0 + saved * 0.6 && saved < 3) {
        const std::string path = dir + "/bossshot_" + std::to_string(type) + "_" + std::to_string(saved) + ".ppm";
        saveScreenshot(w, h, path);
        std::cout << "[bossshot] " << path << "\n";
        ++saved;
    }
    return saved < 3 && now - t0 < 20.0;
}
