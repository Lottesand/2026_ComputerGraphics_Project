#include "cube.h"
#include <map>

namespace {
constexpr float CHARGE_TIME = 0.32f;
constexpr float FLIGHT_TIME = 6.0f;
constexpr float STAG_SPEED = 32.0f;
constexpr float STAG_WAVE_RADIUS = 4.0f;
constexpr float STAG_WAVE_TIME = 0.46f;
constexpr float PRECISION_TRACE_TIME = 0.26f;
constexpr float STAG_DURATION = 3.6f;
constexpr float STAG_FADE_TIME = 0.65f;
constexpr float STAG_SCALE = 5.0f;       // 수사슴 모델 길이 (m)
constexpr float GUARD_TIME = 7.0f;
constexpr float GUARD_RADIUS = 15.0f;
constexpr float PRECISION_RANGE = 105.0f;

const Material oak{{0.52f, 0.32f, 0.17f}, 0.30f, 32.0f, 0.0f, PAT_BRUSHED};    // 호랑가시나무 지팡이 (모델은 색 없이 모양만)
const Material gold{{0.95f, 0.72f, 0.30f}, 0.9f, 64.0f, 0.35f, PAT_BRUSHED};     // 빗자루 앞 꼭지·띠
const Material red{{1.0f, 0.22f, 0.095f}, 0.0f, 8.0f, 2.3f, PAT_PLAIN};
const Material silver{{0.71f, 0.90f, 1.0f}, 0.10f, 16.0f, 2.1f, PAT_PLAIN};
const Material blue{{0.20f, 0.58f, 1.0f}, 0.0f, 8.0f, 1.1f, PAT_PLAIN};

struct Bolt {
    glm::vec3 pos, direction;
    float remaining;
};
std::vector<Bolt> bolts;
struct StagWave { glm::vec3 center; float time; };
std::vector<StagWave> stagWaves;
bool charging = false, stagBlocked = true;
unsigned stagSerial = 0;
float charge = 0.0f, kick = 0.0f;
float flight = 0.0f, descent = 0.0f, guard = 0.0f;
float trace = 0.0f, stagTime = 0.0f, stagTravel = 0.0f;
float shotReady = 0.0f, precisionReady = 0.0f, stagReady = 0.0f, guardReady = 0.0f, flightReady = 0.0f;
glm::vec3 traceStart{}, traceEnd{}, stagStart{}, stagDir{};
struct ShieldHit { glm::vec3 pos; float life; };
constexpr float SHIELD_HIT_TIME = 0.55f;
std::vector<ShieldHit> shieldHits;      // 방패 물결 (최근 4개)
int windLoop = 0;                       // 비행 바람 소리
float voiceReady = 0.0f;                // 좌클릭 외침 간격
float broomBank = 0.0f, lastYaw = 0.0f;  // 비행 중 돌면 빗자루가 그쪽으로 기운다
float protegoCast = 0.0f;               // 지팡이 앞 마법진이 펼쳐지는 남은 시간
glm::vec3 protegoCastPos{}, protegoCastDir{0, 0, -1};
constexpr float PROTEGO_CAST_TIME = 0.5f;
// 이펙트 떡칠: 자기 입자(불씨·불똥·빛 알갱이)와 폭발(빛 구·충격 껍질·바닥 고리). 모두 FX 셰이더로 가산
struct Mote { glm::vec3 pos, vel, color; float life, maxLife, size, drag, gravity; bool streak; };
std::vector<Mote> motes;
struct Blast { glm::vec3 pos, color, edge; float r0, r1, life, maxLife; int mode; };   // mode 3 바닥 고리, 4 빛 구, 5 충격 껍질
std::vector<Blast> blasts;
struct Glow { glm::vec3 pos, color; float range, life, maxLife; };   // 잠깐 켜지는 방 빛
std::vector<Glow> glows;

glm::vec3 randomDir() {
    const float z = frand(-1.0f, 1.0f), a = frand(0.0f, 2.0f * PI), r = sqrtf(1.0f - z * z);
    return {r * cosf(a), z, r * sinf(a)};
}
void emit(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float life, float size, bool streak, float drag = 2.5f, float gravity = 0.0f) {
    if (motes.size() < 2500) motes.push_back({pos, vel, color, life, life, size, drag, gravity, streak});
}
void burst(glm::vec3 pos, glm::vec3 color, int n, float speed, float size, float life, bool streak, float gravity = 6.0f) {
    for (int i = 0; i < n; ++i)
        emit(pos, randomDir() * speed * frand(0.35f, 1.0f), color, life * frand(0.6f, 1.0f), size * frand(0.6f, 1.2f), streak, 3.0f, gravity);
}
void blast(int mode, glm::vec3 pos, glm::vec3 color, glm::vec3 edge, float r0, float r1, float life) { blasts.push_back({pos, color, edge, r0, r1, life, life, mode}); }
void glow(glm::vec3 pos, glm::vec3 color, float range, float life) { glows.push_back({pos, color, range, life, life}); }
// 맞은 자리 폭발 한 벌: 번쩍 + 충격 껍질 + 불똥 + 빛
void explode(glm::vec3 pos, glm::vec3 color, glm::vec3 core, float scale, int sparks) {
    blast(4, pos, core, color, 0.1f * scale, 0.55f * scale, 0.08f);
    if (scale > 1.0f) blast(5, pos, color, core, 0.2f * scale, 1.0f * scale, 0.18f);
    burst(pos, core, sparks * 2, 14.0f * sqrtf(scale), 0.012f, 0.7f, true, 9.0f);   // 하얗게 튀어 빨갛게 식으며 떨어지는 잔불똥
    burst(pos, color, sparks / 3, 3.0f * sqrtf(scale), 0.04f, 0.45f, false, 1.0f);
    glow(pos, color * 1.8f, 6.0f * scale, 0.18f);
}
// 적을 쓰러뜨렸을 때: 충격 껍질 + 바닥 고리 + 하늘로 솟는 빛 줄기 + 피어오르는 빛 알갱이 + 잔불똥 소나기
void killBurst(glm::vec3 pos, glm::vec3 color, glm::vec3 core) {
    const glm::vec3 feet(pos.x, pos.y - ENEMY_H * 0.5f + 0.05f, pos.z);
    blast(4, pos, core, color, 0.2f, 1.1f, 0.12f);
    blast(5, pos, color, core, 0.3f, 1.7f, 0.28f);
    blast(3, feet, color, core, 0.3f, 4.5f, 0.55f);
    burst(pos, core, 70, 16.0f, 0.014f, 0.8f, true, 9.0f);
    for (int i = 0; i < 14; ++i)   // 위로 곧게 치솟는 가는 빛 줄기
        emit(feet + glm::vec3(frand(-0.35f, 0.35f), 0.0f, frand(-0.35f, 0.35f)), glm::vec3(frand(-0.6f, 0.6f), frand(18.0f, 30.0f), frand(-0.6f, 0.6f)),
             glm::mix(color, core, frand(0.0f, 1.0f)), frand(0.35f, 0.6f), 0.02f, true, 1.5f, 0.0f);
    for (int i = 0; i < 28; ++i)   // 몸에서 천천히 피어올라 사라지는 빛 알갱이
        emit(pos + glm::vec3(frand(-0.4f, 0.4f), frand(-0.8f, 0.8f), frand(-0.4f, 0.4f)), glm::vec3(frand(-0.8f, 0.8f), frand(1.5f, 5.0f), frand(-0.8f, 0.8f)),
             glm::mix(color, core, frand(0.2f, 1.0f)), frand(0.8f, 1.5f), frand(0.04f, 0.08f), false, 1.0f, -1.5f);
    glow(pos, color * 3.0f, 11.0f, 0.4f);
    playSoundAt("harry/hit", pos, 1.1f, 0.65f);
}
// damageEnemy 를 부르고, 이 한 방에 쓰러졌으면 처치 폭발
void hurt(Enemy& enemy, float damage, glm::vec3 dir, glm::vec3 color, glm::vec3 core) {
    const bool wasAlive = enemy.alive;
    damageEnemy(enemy, damage, dir);
    if (wasAlive && !enemy.alive) killBurst(enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0), color, core);
}
const glm::vec3 FIRE_COLOR{1.0f, 0.32f, 0.07f}, FIRE_CORE{1.0f, 0.82f, 0.5f};
const glm::vec3 CURSE_COLOR{0.18f, 1.0f, 0.35f}, CURSE_CORE{0.8f, 1.0f, 0.8f};       // 충전 발사: 초록 저주
const glm::vec3 SILVER_COLOR{0.5f, 0.75f, 1.0f}, SILVER_CORE{0.92f, 0.98f, 1.0f};
// 1인칭 오른팔: 팔뚝이 지팡이 축에서 오른쪽 아래로 꺾이는 양, 주먹 손등을 위로 돌리는 각 (--viewshot 10 으로 맞춤)
const glm::vec3 ARM_BEND(0.0f);   // 모델 주먹은 막대를 팔뚝과 나란히 쥔다: 꺾으면 지팡이가 주먹 옆으로 샌다
constexpr float HAND_ROLL = 1.32f;   // 클수록 보는 쪽에서 반시계

glm::vec3 muzzle() {
    const glm::vec3 right(cosf(player.yaw), 0, sinf(player.yaw));
    return eyePosition() + right * 0.23f - glm::vec3(0, 0.18f, 0) + forwardDir() * 0.46f;
}

glm::vec3 clipToWall(glm::vec3 from, glm::vec3 to) {
    float t;
    return segmentBlocked(from, to, &t) ? glm::mix(from, to, t) : to;
}

Enemy* firstHit(glm::vec3 from, glm::vec3 to) {
    Enemy* result = nullptr;
    float nearest = 1.0f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(from, glm::mix(from, to, nearest), enemy.pos, ENEMY_R + 0.07f, ENEMY_H)) continue;
        float low = 0.0f, high = nearest;
        for (int i = 0; i < 10; ++i) {
            const float mid = (low + high) * 0.5f;
            if (segHitsCylinder(from, glm::mix(from, to, mid), enemy.pos, ENEMY_R + 0.07f, ENEMY_H)) high = mid;
            else low = mid;
        }
        nearest = high;
        result = &enemy;
    }
    return result;
}

void stupefy() {
    if (charging || globalTime < shotReady) return;
    shotReady = globalTime + 0.23f;
    kick = 0.15f;
    const glm::vec3 eye = eyePosition(), direction = forwardDir();
    const glm::vec3 start = clipToWall(eye, muzzle());
    const glm::vec3 aim = clipToWall(eye, eye + direction * 55.0f);
    const glm::vec3 travel = aim - start;
    if (glm::dot(travel, direction) > 0.01f)
        bolts.push_back({start, glm::normalize(travel), 55.0f});
    playSound("harry/cast", 0.5f, 1.15f + 0.1f * frand(0.0f, 1.0f));
    if (globalTime >= voiceReady) { playSound("harry/voice_stupefy", 1.5f); voiceReady = globalTime + 2.5f; }
    blast(4, start, {1.0f, 0.8f, 0.45f}, {1.0f, 0.3f, 0.08f}, 0.08f, 0.3f, 0.07f);   // 총구 번쩍
    for (int i = 0; i < 10; ++i) emit(start, (direction + randomDir() * 0.45f) * frand(4.0f, 10.0f), {1.0f, 0.5f, 0.15f}, 0.3f, 0.012f, true, 3.0f, 6.0f);
    glow(start, glm::vec3(1.0f, 0.45f, 0.15f) * 4.0f, 6.0f, 0.12f);
}

void beginPrecision() {
    if (globalTime < precisionReady || charging) return;
    charging = true;
    charge = 0.0f;
    playSound("harry/charge", 0.7f);
}

void releaseSpell(AbilityKey key) {
    if (key != AK_RMB || !charging) return;
    charging = false;
    if (charge < CHARGE_TIME) return;
    precisionReady = globalTime + 2.3f;
    kick = 0.25f;
    playSound("harry/cast", 1.0f);
    playSound("harry/voice_stupefy", 1.6f);   // 외침 (두 녹음 중 무작위)
    voiceReady = globalTime + 2.5f;
    const glm::vec3 eye = eyePosition(), dir = forwardDir();
    traceStart = clipToWall(eye, muzzle());
    traceEnd = clipToWall(traceStart, clipToWall(eye, eye + dir * PRECISION_RANGE));
    if (glm::dot(traceEnd - traceStart, dir) > 0.01f) {
        if (Enemy* enemy = firstHit(traceStart, traceEnd)) {
            traceEnd = enemy->pos + glm::vec3(0, ENEMY_H * 0.53f, 0);
            enemy->aimT = 0.0f;
            enemy->shootCd = std::max(enemy->shootCd, 1.4f);
            hurt(*enemy, 1.6f, dir, CURSE_COLOR, CURSE_CORE);
            playSoundAt("harry/hit", traceEnd, 1.2f, 0.85f);
        }
    } else traceEnd = traceStart;
    trace = PRECISION_TRACE_TIME;
    explode(traceStart, CURSE_COLOR, CURSE_CORE, 0.6f, 16);
    explode(traceEnd, CURSE_COLOR, CURSE_CORE, 1.6f, 46);
    blast(3, traceEnd - glm::vec3(0, traceEnd.y - player.pos.y - 0.05f, 0), CURSE_COLOR, CURSE_CORE, 0.3f, 6.0f, 0.45f);
    // 궤적이 불씨로 부서진다
    const glm::vec3 beam = traceEnd - traceStart;
    const float beamLength = glm::length(beam);
    if (beamLength > 0.01f) {
        const glm::vec3 axis = beam / beamLength;
        const glm::vec3 side = glm::normalize(glm::cross(axis, std::fabs(axis.y) > 0.95f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0))), up = glm::cross(side, axis);
        for (float d = 0.0f; d < beamLength; d += 0.12f) {   // 궤적을 감고 도는 두 가닥 나선이 흩어진다
            for (int strand = 0; strand < 2; ++strand) {
                const float a = d * 2.2f + strand * PI;
                const glm::vec3 radial = side * cosf(a) + up * sinf(a);
                emit(traceStart + axis * d + radial * 0.16f, radial * frand(0.4f, 1.2f) + glm::cross(axis, radial) * 1.5f,
                     glm::mix(CURSE_COLOR, CURSE_CORE, frand(0.0f, 0.6f)), frand(0.35f, 0.7f), 0.03f, false, 2.0f, -0.4f);
            }
        }
    }
}

void patronus() {
    if (globalTime < stagReady || charging) return;
    stagReady = globalTime + 12.0f;
    kick = 0.25f;
    stagDir = forwardDir();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 spawn = clipToWall(eye, eye + stagDir * 1.4f);
    stagStart = spawn;
    stagBlocked = glm::distance(eye, spawn) < 1.399f;
    stagTravel = 0.0f;
    stagTime = stagBlocked ? STAG_DURATION : 0.0f;
    ++stagSerial;
    blast(4, stagStart + stagDir * 1.5f, {0.9f, 0.97f, 1.0f}, {0.4f, 0.65f, 1.0f}, 0.3f, 1.4f, 0.25f);
    {
        const glm::vec3 body = stagStart + stagDir * 2.0f - glm::vec3(0, 0.2f, 0);
        for (int i = 0; i < 75; ++i) {   // 둘레 공기에서 은빛이 빨려 들어 몸이 된다
            const glm::vec3 from = body + randomDir() * frand(3.0f, 6.5f);
            const float t = frand(0.25f, 0.4f);
            emit(from, (body - from) / t, glm::mix(SILVER_COLOR, SILVER_CORE, frand(0.0f, 1.0f)), t, 0.013f, true, 0.0f, 0.0f);
        }
        const glm::vec3 ground = glm::vec3(body.x, player.pos.y + 0.05f, body.z);
        for (int i = 0; i < 24; ++i)   // 발밑에서 위로 솟는 빛 줄기
            emit(ground + glm::vec3(frand(-1.2f, 1.2f), 0.0f, frand(-1.2f, 1.2f)), glm::vec3(0, frand(14.0f, 26.0f), 0), SILVER_CORE, frand(0.3f, 0.5f), 0.02f, true, 1.0f, 0.0f);
        blast(3, ground, SILVER_COLOR, SILVER_CORE, 0.5f, 5.5f, 0.6f);
    }
    burst(stagStart + stagDir * 2.5f, {0.75f, 0.9f, 1.0f}, 30, 7.0f, 0.05f, 1.1f, false, -1.5f);
    burst(stagStart + stagDir * 2.5f, {0.9f, 0.97f, 1.0f}, 40, 14.0f, 0.012f, 0.6f, true, 3.0f);
    glow(stagStart, glm::vec3(0.6f, 0.8f, 1.0f) * 2.0f, 16.0f, 0.4f);
    stagWaves.push_back({player.pos + glm::vec3(stagDir.x, 0, stagDir.z) * 1.4f + glm::vec3(0, ENEMY_H * 0.5f, 0), STAG_WAVE_TIME});   // 불러낼 때 발밑 고리
    playSound("harry/patronus", 1.0f);
    playSound("harry/voice_patronum", 1.6f);
    voiceReady = globalTime + 2.5f;
}

void protego() {
    if (guard > 0.0f || globalTime < guardReady) return;
    guardReady = globalTime + 6.0f;
    guard = GUARD_TIME;
    playSound("harry/protego", 1.0f);
    playSound("harry/voice_protego", 1.6f);
    voiceReady = globalTime + 2.5f;
    const glm::vec3 center = player.pos + glm::vec3(0, 0.9f, 0);
    blast(3, player.pos + glm::vec3(0, 0.05f, 0), {0.3f, 0.6f, 1.0f}, {0.85f, 0.95f, 1.0f}, 1.0f, GUARD_RADIUS * 2.0f, 0.5f);
    blast(4, center + forwardDir() * 2.0f, {0.8f, 0.92f, 1.0f}, {0.25f, 0.5f, 1.0f}, 0.2f, 1.0f, 0.15f);
    protegoCast = PROTEGO_CAST_TIME;
    protegoCastDir = forwardDir();
    protegoCastPos = eyePosition() + protegoCastDir * 1.6f;
    for (int i = 0; i < 45; ++i) {   // 바닥을 따라 밖으로 쓸려 나가는 빛 알갱이
        const float a = frand(0.0f, 2.0f * PI);
        emit(player.pos + glm::vec3(cosf(a) * 2.5f, frand(0.1f, 1.2f), sinf(a) * 2.5f), glm::vec3(cosf(a), frand(0.0f, 0.3f), sinf(a)) * frand(12.0f, 30.0f),
             glm::mix(glm::vec3(0.3f, 0.6f, 1.0f), glm::vec3(0.85f, 0.95f, 1.0f), frand(0.0f, 1.0f)), frand(0.4f, 0.8f), frand(0.015f, 0.03f), true, 2.5f);
    }
    glow(center, glm::vec3(0.35f, 0.6f, 1.0f) * 2.2f, 20.0f, 0.4f);
}

float shieldIntersection(glm::vec3 from, glm::vec3 to) {
    if (guard <= 0.0f) return -1.0f;
    const glm::vec3 center = player.pos + glm::vec3(0, 0.9f, 0);
    const glm::vec3 delta = to - from, offset = from - center;
    const float length2 = glm::dot(delta, delta);
    if (length2 < 1e-8f) return -1.0f;
    const float approach = glm::dot(offset, delta);
    if (approach >= 0.0f) return -1.0f;
    const float c = glm::dot(offset, offset) - GUARD_RADIUS * GUARD_RADIUS;
    const float discriminant = approach * approach - length2 * c;
    if (discriminant < 0.0f) return -1.0f;
    const float t = c <= 0.0f ? 0.0f : (-approach - sqrtf(discriminant)) / length2;
    if (t < 0.0f || t > 1.0f) return -1.0f;
    float wall;
    if (segmentBlocked(from, to, &wall) && wall <= t) return -1.0f;
    const glm::vec3 hit = glm::mix(from, to, t);
    blast(5, hit, {0.3f, 0.6f, 1.0f}, {0.9f, 0.97f, 1.0f}, 0.1f, 0.7f, 0.18f);
    burst(hit, {0.6f, 0.85f, 1.0f}, 22, 11.0f, 0.012f, 0.45f, true, 6.0f);
    glow(hit, glm::vec3(0.4f, 0.7f, 1.0f) * 4.0f, 6.0f, 0.15f);
    playSoundAt("harry/block", hit, 0.8f, 0.9f + 0.2f * frand(0.0f, 1.0f));
    if (shieldHits.size() >= 4) shieldHits.erase(shieldHits.begin());
    shieldHits.push_back({hit, SHIELD_HIT_TIME});
    return t;
}

void advanceStag(float dt) {
    const float previous = stagTime;
    stagTime = std::min(STAG_DURATION + STAG_FADE_TIME, stagTime + dt);
    if (stagBlocked || stagTime <= previous) return;
    const glm::vec3 from = stagStart + stagDir * stagTravel;
    const float step = (stagTime - previous) * STAG_SPEED;
    constexpr float headClearance = 1.15f;
    float wall;
    const glm::vec3 probe = from + stagDir * (step + headClearance);
    stagBlocked = segmentBlocked(from, probe, &wall);
    const float travel = stagBlocked ? std::max(0.0f, wall * (step + headClearance) - headClearance) : step;
    if (stagBlocked) {
        // Start the fade at contact and count only the part of this frame after that contact.
        const float contactTime = previous + travel / STAG_SPEED;
        stagTime = std::min(STAG_DURATION + STAG_FADE_TIME,
            std::max(STAG_DURATION, contactTime) + std::max(0.0f, stagTime - contactTime));
    }
    stagTravel += travel;
    // During the timed fade the stag continues moving visually after its attack window.
    const float damageTravel = std::min(travel, std::max(0.0f, STAG_DURATION - previous) * STAG_SPEED);
    if (damageTravel <= 0.0f) return;
    const glm::vec3 end = from + stagDir * damageTravel;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.patronusHit == stagSerial ||
            !segHitsCylinder(from, end, enemy.pos, ENEMY_R + 1.7f, ENEMY_H) ||
            segmentBlocked(from, enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0))) continue;
        enemy.patronusHit = stagSerial;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        stagWaves.push_back({center, STAG_WAVE_TIME});
        explode(center, {0.5f, 0.75f, 1.0f}, {0.92f, 0.98f, 1.0f}, 0.9f, 20);
        hurt(enemy, 2.3f, stagDir, SILVER_COLOR, SILVER_CORE);
        for (auto& nearby : enemies) {
            if (&nearby == &enemy || !nearby.alive || nearby.spawnT < 0.5f) continue;
            const glm::vec3 point = nearby.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
            const glm::vec3 delta = point - center;
            const float distance = glm::length(delta);
            if (distance <= STAG_WAVE_RADIUS && !segmentBlocked(center, point))
                hurt(nearby, 1.0f, distance > 0.001f ? delta / distance : stagDir, SILVER_COLOR, SILVER_CORE);
        }
    }
}


void endFlight() {
    if (windLoop) stopSound(windLoop);
    windLoop = 0;
    flight = 0.0f;
    descent = 0.85f;
    flightReady = globalTime + 5.0f;
}

void toggleFlight() {
    if (flight > 0.0f) { endFlight(); return; }
    if (globalTime < flightReady) return;
    releaseGrapple();
    flight = FLIGHT_TIME;
    descent = 0.0f;
    player.onGround = false;
    player.vel.y = 4.0f;
    playSound("harry/broom", 1.0f);   // 박차고 오르는 휙
    blast(3, player.pos + glm::vec3(0, 0.05f, 0), {1.0f, 0.75f, 0.35f}, {1.0f, 0.95f, 0.8f}, 0.3f, 7.0f, 0.45f);
    for (int i = 0; i < 50; ++i) {
        const float a = frand(0.0f, 2.0f * PI);
        emit(player.pos + glm::vec3(cosf(a) * 2.5f, 0.05f, sinf(a) * 2.5f), glm::vec3(cosf(a) * frand(6.0f, 14.0f), frand(0.0f, 1.5f), sinf(a) * frand(6.0f, 14.0f)),
             glm::mix(glm::vec3(1.0f, 0.7f, 0.3f), glm::vec3(1.0f, 0.95f, 0.8f), frand(0.0f, 1.0f)), frand(0.4f, 0.8f), frand(0.015f, 0.03f), true, 2.5f, 4.0f);
    }
    windLoop = loopSound("harry/wind", 0.3f);
}

void applyFlight(float dt, glm::vec3 wish, glm::vec3& velocity) {
    if (flight <= 0.0f) {
        if (descent > 0.0f) velocity.y = std::max(velocity.y, -4.0f);
        return;
    }
    const float vertical = static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS) -
        static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS);
    const float speed = charging ? 9.0f : 19.0f;
    glm::vec3 target = glm::length(wish) > 0.01f ? glm::normalize(wish) * speed : glm::vec3(0);
    target.y = vertical * 9.0f;
    velocity = glm::mix(velocity, target, std::min(1.0f, 9.0f * dt));
}

void update(float dt) {
    if (charging) charge = std::min(CHARGE_TIME, charge + dt);
    guard = std::max(0.0f, guard - dt);
    kick = std::max(0.0f, kick - dt);
    trace = std::max(0.0f, trace - dt);
    descent = std::max(0.0f, descent - dt);
    for (auto& wave : stagWaves) wave.time -= dt;
    for (auto& hit : shieldHits) hit.life -= dt;
    std::erase_if(shieldHits, [](const ShieldHit& hit) { return hit.life <= 0.0f; });
    for (auto& m : motes) {
        m.vel *= expf(-m.drag * dt);
        m.vel.y -= m.gravity * dt;
        m.pos += m.vel * dt;
        m.life -= dt;
    }
    std::erase_if(motes, [](const Mote& m) { return m.life <= 0.0f; });
    protegoCast = std::max(0.0f, protegoCast - dt);
    for (auto& b : blasts) b.life -= dt;
    std::erase_if(blasts, [](const Blast& b) { return b.life <= 0.0f; });
    for (auto& g : glows) { g.life -= dt; fxLights.push_back({g.pos, g.color * std::max(0.0f, g.life / g.maxLife), g.range}); }
    std::erase_if(glows, [](const Glow& g) { return g.life <= 0.0f; });
    const auto chance = [dt](float perSecond, auto&& f) { for (float n = perSecond * dt + frand(0.0f, 1.0f); n >= 1.0f; n -= 1.0f) f(); };
    // 달리는 패트로누스: 몸에서 피어올라 뒤로 흩어지는 은빛 알갱이 + 몸을 비추는 빛
    if (stagTime < STAG_DURATION + STAG_FADE_TIME) {
        const glm::vec3 body = stagStart + stagDir * stagTravel + glm::vec3(0, 0.3f, 0);
        if (stagTime < STAG_DURATION)
            chance(320.0f, [&] {
                emit(body + glm::vec3(frand(-0.9f, 0.9f), frand(-1.2f, 1.8f), frand(-0.9f, 0.9f)) - stagDir * frand(0.0f, 2.0f),
                     -stagDir * frand(1.0f, 5.0f) + glm::vec3(frand(-0.8f, 0.8f), frand(0.3f, 2.0f), frand(-0.8f, 0.8f)),
                     glm::mix(glm::vec3(0.45f, 0.7f, 1.0f), glm::vec3(0.92f, 0.98f, 1.0f), frand(0.0f, 1.0f)), frand(0.5f, 1.1f), frand(0.05f, 0.13f), false, 1.2f, -0.8f);
            });
        if (stagTime < STAG_DURATION && !stagBlocked)   // 발굽이 땅을 칠 때 튀는 은빛 불똥
            chance(60.0f, [&] {
                const glm::vec3 hoof = body + glm::vec3(frand(-0.7f, 0.7f), -1.85f, frand(-0.7f, 0.7f));
                emit(hoof, glm::vec3(frand(-3.0f, 3.0f), frand(2.0f, 6.0f), frand(-3.0f, 3.0f)) - stagDir * 4.0f, SILVER_CORE, frand(0.3f, 0.55f), 0.012f, true, 2.0f, 9.0f);
            });
        fxLights.push_back({body, glm::vec3(0.55f, 0.78f, 1.0f) * 2.2f * glm::smoothstep(0.0f, STAG_FADE_TIME, STAG_DURATION + STAG_FADE_TIME - stagTime), 16.0f});
    }
    // 날아가는 주문: 뒤로 흩날리는 불씨 + 빛
    for (const auto& bolt : bolts) {
        chance(90.0f, [&] {
            emit(bolt.pos - bolt.direction * frand(0.0f, 1.0f) + randomDir() * 0.08f, randomDir() * frand(0.3f, 1.5f) + glm::vec3(0, 0.6f, 0),
                 glm::mix(glm::vec3(1.0f, 0.3f, 0.06f), glm::vec3(1.0f, 0.75f, 0.35f), frand(0.0f, 1.0f)), frand(0.25f, 0.5f), frand(0.04f, 0.08f), false, 2.0f, -0.5f);
        });
        fxLights.push_back({bolt.pos, glm::vec3(1.0f, 0.4f, 0.12f) * 3.5f, 7.0f});
    }
    if (charging) fxLights.push_back({muzzle(), CURSE_COLOR * (0.5f + 1.5f * charge / CHARGE_TIME), 4.5f});
    if (trace > 0.0f) fxLights.push_back({traceEnd, CURSE_COLOR * 3.0f * trace / PRECISION_TRACE_TIME, 9.0f});
    if (guard > 0.0f) fxLights.push_back({player.pos + glm::vec3(0, 1.5f, 0), glm::vec3(0.3f, 0.55f, 1.0f) * 1.6f * glm::smoothstep(0.0f, 0.17f, guard), 18.0f});
    // 비행: 눈앞에서 뒤로 스쳐 가는 바람 줄 (속도감)
    if (flight > 0.0f) {
        const glm::vec3 eye = eyePosition(), forward = forwardDir();
        const glm::vec3 side = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0))), up = glm::cross(side, forward);
        chance(70.0f, [&] {
            const float a = frand(0.0f, 2.0f * PI), r = frand(1.6f, 4.5f);
            emit(eye + forward * frand(8.0f, 16.0f) + (side * cosf(a) + up * sinf(a)) * r, player.vel - forward * 55.0f,
                 glm::vec3(0.75f, 0.85f, 1.0f) * 0.55f, 0.28f, 0.012f, true, 0.0f);
        });
    }
    std::erase_if(stagWaves, [](const StagWave& wave) { return wave.time <= 0.0f; });
    const float stagBefore = stagTime, guardBefore = guard + dt;
    advanceStag(dt);
    if (stagBefore < STAG_DURATION && stagTime >= STAG_DURATION) {   // 수사슴이 은빛 알갱이로 흩어진다
        const glm::vec3 flat = glm::length(glm::vec2(stagDir.x, stagDir.z)) > 0.05f ? glm::normalize(glm::vec3(stagDir.x, 0, stagDir.z)) : glm::vec3(0, 0, 1);
        const glm::vec3 side = glm::cross(flat, glm::vec3(0, 1, 0));
        const glm::vec3 feet = stagStart + stagDir * stagTravel - glm::vec3(0, 1.6f, 0);
        for (int i = 0; i < 260; ++i) {
            const glm::vec3 p = feet + flat * frand(-0.5f, 0.5f) * STAG_SCALE + side * frand(-0.12f, 0.12f) * STAG_SCALE + glm::vec3(0, frand(0.2f, 0.9f) * STAG_SCALE, 0);
            emit(p, flat * frand(1.0f, 5.0f) + glm::vec3(frand(-1.0f, 1.0f), frand(0.5f, 3.5f), frand(-1.0f, 1.0f)),
                 glm::mix(SILVER_COLOR, SILVER_CORE, frand(0.0f, 1.0f)), frand(0.8f, 1.7f), frand(0.035f, 0.08f), false, 1.2f, -1.2f);
        }
        glow(feet + glm::vec3(0, 2.0f, 0), SILVER_COLOR * 3.0f, 14.0f, 0.5f);
    }
    if (guardBefore > 0.35f && guard <= 0.35f && guard > 0.0f) {   // 방패가 육각 조각으로 깨져 떨어진다
        const glm::vec3 center = player.pos + glm::vec3(0, 0.9f, 0);
        for (int i = 0; i < 220; ++i) {
            glm::vec3 n = randomDir();
            n.y = fabsf(n.y) * 0.9f - 0.1f;
            emit(center + glm::normalize(n) * GUARD_RADIUS, glm::normalize(n) * frand(0.5f, 3.0f), glm::mix(glm::vec3(0.3f, 0.6f, 1.0f), glm::vec3(0.85f, 0.95f, 1.0f), frand(0.0f, 1.0f)),
                 frand(0.6f, 1.2f), frand(0.05f, 0.11f), false, 0.8f, 7.0f);
        }
        playSound("harry/block", 0.9f, 0.6f);
    }
    if (dt > 0.0f) {
        float turn = player.yaw - lastYaw;
        turn = atan2f(sinf(turn), cosf(turn));
        broomBank = glm::mix(broomBank, glm::clamp(-turn / dt * 0.12f, -0.4f, 0.4f), std::min(1.0f, 6.0f * dt));
    }
    lastYaw = player.yaw;
    if (flight > 0.0f) {
        if (flight <= dt) endFlight();
        else flight -= dt;
    }
    for (auto& bolt : bolts) {
        if (bolt.remaining <= 0.0f) continue;
        const float distance = std::min(78.0f * dt, bolt.remaining);
        if (distance <= 0.0f) continue;
        const glm::vec3 intended = bolt.pos + bolt.direction * distance;
        const glm::vec3 end = clipToWall(bolt.pos, intended);
        {   // 지나온 길에 꼬불거리는 붉은 리본 (작은 빛 알갱이를 촘촘히)
            const glm::vec3 side = glm::normalize(glm::cross(bolt.direction, glm::vec3(0, 1, 0)) + glm::vec3(1e-4f)), up = glm::cross(side, bolt.direction);
            const float travelled = glm::distance(bolt.pos, end), base = 55.0f - bolt.remaining;
            for (float d = 0.0f; d < travelled; d += 0.12f) {
                const float k = base + d;
                emit(bolt.pos + bolt.direction * d + (side * sinf(k * 2.3f) + up * cosf(k * 1.7f)) * 0.07f, randomDir() * 0.3f,
                     {0.85f, 0.16f, 0.05f}, 0.32f, 0.045f, false, 3.0f, -0.3f);
            }
        }
        if (Enemy* enemy = firstHit(bolt.pos, end)) {
            explode(enemy->pos + glm::vec3(0, ENEMY_H * 0.5f, 0), {1.0f, 0.35f, 0.08f}, {1.0f, 0.82f, 0.5f}, 0.7f, 16);
            playSoundAt("harry/hit", enemy->pos + glm::vec3(0, ENEMY_H * 0.5f, 0), 0.9f, 1.1f);
            hurt(*enemy, 0.6f, bolt.direction, FIRE_COLOR, FIRE_CORE);
            bolt.remaining = 0.0f;
        } else {
            if (glm::distance(end, intended) > 0.001f) explode(end, {1.0f, 0.35f, 0.08f}, {1.0f, 0.8f, 0.45f}, 0.45f, 10);   // 벽에 맞음
            bolt.pos = end;
            bolt.remaining = glm::distance(end, intended) > 0.001f ? 0.0f : bolt.remaining - distance;
        }
    }
    std::erase_if(bolts, [](const Bolt& bolt) { return bolt.remaining <= 0.0f; });
}

void clearActive() {
    if (flight > 0.0f) endFlight();
    charging = false;
    charge = kick = guard = trace = descent = stagTravel = 0.0f;
    stagTime = STAG_DURATION + STAG_FADE_TIME;
    stagBlocked = true;
    bolts.clear();
    stagWaves.clear();
    shieldHits.clear();
    motes.clear();
    protegoCast = 0.0f;
    blasts.clear();
    glows.clear();
}

void reset() {
    clearActive();
    shotReady = precisionReady = stagReady = guardReady = flightReady = voiceReady = 0.0f;
}

// =====================================================================================
// 에셋 (tools/harry_meshy_gen.py → tools/harry_bake.py, ABILITIES.md "능력 10 해리 포터"): assets/characters/harry/
// =====================================================================================
const char* DIR = "assets/characters/harry/";
constexpr float ARM_SCALE = 0.55f;      // 팔 모델 1 = 원본 높이. 주먹에서 소매 끝까지 약 0.42m
Model* part(const char* name) { return loadModel(DIR, name, true); }

const Mesh& sphereMesh(int rows, int sides) {
    static std::map<int, Mesh> cache;
    auto found = cache.find(rows * 1000 + sides);
    if (found != cache.end()) return found->second;
    std::vector<float> vertices;
    const auto point = [&](int r, int i) {
        const float y = PI * r / rows, a = 2.0f * PI * i / sides;
        return glm::vec3(sinf(y) * cosf(a), cosf(y), sinf(y) * sinf(a)) * 0.5f;
    };
    const auto face = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        for (auto p : {a, b, c}) pushVert(vertices, p, glm::normalize(p));
    };
    for (int r = 0; r < rows; ++r)
        for (int i = 0; i < sides; ++i) {
            const auto a = point(r, i), b = point(r, i + 1), c = point(r + 1, i + 1), d = point(r + 1, i);
            if (r != 0) face(a, b, c);
            if (r != rows - 1) face(a, c, d);
        }
    return cache[rows * 1000 + sides] = uploadMesh(vertices);
}
const Mesh& roundMesh() { return sphereMesh(10, 16); }

// 바닥 원판 (XZ 평면, 반지름 0.5, 위 법선): 충격파 고리 셰이더용
const Mesh& discMesh() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int sides = 96;
        for (int i = 0; i < sides; ++i) {
            const float a = 2.0f * PI * i / sides, b = 2.0f * PI * (i + 1) / sides;
            for (glm::vec3 p : {glm::vec3(0), glm::vec3(cosf(b), 0, sinf(b)) * 0.5f, glm::vec3(cosf(a), 0, sinf(a)) * 0.5f})
                pushVert(vertices, p, {0, 1, 0});
        }
        return uploadMesh(vertices);
    }();
    return mesh;
}

void bead(const glm::mat4& pose, glm::vec3 p, glm::vec3 size, const Material& material) {
    drawMesh(roundMesh(), pose * TRS(p, size), material);
}

void stroke(const glm::mat4& pose, glm::vec3 a, glm::vec3 b, float width, const Material& material) {
    const glm::vec3 delta = b - a;
    const float length = glm::length(delta);
    if (length < 0.001f) return;
    drawMesh(roundMesh(), pose * glm::translate(glm::mat4(1), (a + b) * 0.5f) * orientTo(delta / length)
        * glm::scale(glm::mat4(1), {width, width, length + width * 0.4f}), material);
}

// =====================================================================================
// 자기 셰이더 (가산 블렌딩): 0 패트로누스 은빛 유령, 1 프로테고 방패 막, 2 주문 불꽃
// =====================================================================================
const char* FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel, uVP;
out vec3 vWorld, vNormal, vLocal;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vWorld = w.xyz;
    vNormal = mat3(uModel) * aNormal;
    vLocal = aPos;
    gl_Position = uVP * w;
}
)";
const char* FX_FS = R"(#version 330 core
in vec3 vWorld, vNormal, vLocal;
uniform int uMode;
uniform vec3 uEye, uColor, uEdge, uCenter;
uniform float uTime, uAlpha, uPulse, uSweep;   // uSweep: 패트로누스 녹아 사라짐 0→1, 프로테고 아래에서 위로 펼쳐짐 0→1
uniform vec4 uHits[4];      // 방패 맞은 자리 xyz, w = 남은 세기 1 → 0
layout(location = 0) out vec4 frag;
float hash(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float noise(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float hexDist(vec2 p) { p = abs(p); return max(dot(p, normalize(vec2(1.0, 1.732))), p.x); }
void main() {
    vec3 N = normalize(vNormal), V = normalize(uEye - vWorld);
    float facing = abs(dot(N, V)), rim = 1.0 - facing;
    if (uMode == 0) {
        // 패트로누스: 가장자리가 밝은 반투명 은빛, 몸을 타고 앞→뒤로 흐르는 빛 띠
        float flow = noise(vLocal * 9.0 + vec3(0.0, -uTime * 1.5, -uTime * 3.0));
        float band = smoothstep(0.6, 1.0, sin(vLocal.z * 26.0 + uTime * 10.0 + flow * 4.0) * 0.5 + 0.5);
        vec3 c = mix(uColor, uEdge, rim) * (0.3 + 2.6 * pow(rim, 2.0) + 0.8 * band + 0.35 * flow);
        if (uSweep > 0.0) {   // 노이즈로 구멍이 번지며 녹고, 녹는 가장자리는 하얗게 탄다
            float cut = noise(vLocal * 14.0 + vec3(0.0, uTime * 0.7, 0.0)) * 0.75 + noise(vLocal * 38.0) * 0.25 - uSweep;
            if (cut < 0.0) discard;
            c += uEdge * exp(-cut * 22.0) * 2.2;
        }
        frag = vec4(c, uAlpha * (0.45 + 0.55 * rim));
    } else if (uMode == 1) {
        // 프로테고: 프레넬 테두리 + 구 위 육각 비늘 + 맞은 자리에서 퍼지는 물결
        vec3 d = normalize(vWorld - uCenter);
        vec2 s = vec2(atan(d.z, d.x) * 6.0, asin(clamp(d.y, -1.0, 1.0)) * 7.0);
        vec2 r = vec2(1.0, 1.732), h = r * 0.5;
        vec2 a = mod(s, r) - h, b = mod(s - h, r) - h;
        vec2 g = dot(a, a) < dot(b, b) ? a : b;
        float cell = smoothstep(0.40, 0.49, hexDist(g));
        vec2 id = s - g;   // 칸 하나의 가운데 (칸마다 다른 난수)
        float shimmer = noise(d * 5.0 + vec3(uTime * 0.8));
        float inner = smoothstep(0.15, 0.49, hexDist(g)) * 0.25;   // 칸 안은 가장자리로 갈수록 옅게 차오름
        float blink = step(0.94, hash(vec3(id, floor(uTime * 6.0))));   // 여기저기 칸이 번쩍
        float arc = exp(-pow((noise(d * 6.0 + vec3(uTime * 1.3)) - 0.5) * 45.0, 2.0)) * (0.4 + 0.6 * noise(d * 22.0 - vec3(uTime * 5.0)));   // 표면을 기어가는 번개 줄
        float h01 = d.y * 0.5 + 0.5, front = uSweep * 1.3 - 0.12;
        float shown = smoothstep(front + 0.03, front - 0.06, h01 + hash(vec3(id, 1.0)) * 0.08);   // 바닥부터 칸이 하나씩 켜진다
        float sweepLine = exp(-pow((h01 - front) * 16.0, 2.0)) * (0.35 + 0.65 * cell);
        float ripple = 0.0;
        for (int i = 0; i < 4; ++i) {
            if (uHits[i].w <= 0.0) continue;
            float dist = distance(vWorld, uHits[i].xyz), age = 1.0 - uHits[i].w;
            ripple += (exp(-pow((dist - age * 8.0) * 1.3, 2.0)) + exp(-dist * 0.9) * 0.7) * uHits[i].w;
        }
        float glow = 0.04 + 1.1 * pow(rim, 3.0) + cell * (0.3 + 0.5 * shimmer) + inner * (0.5 + shimmer) + blink * (0.7 * cell + 0.2)
                   + arc * 0.9 + ripple * 1.8 + uPulse * (0.5 + cell);
        glow = glow * shown + sweepLine * 2.6;
        frag = vec4(mix(uColor, uEdge, clamp(ripple + rim * 0.4, 0.0, 1.0)) * glow, uAlpha);
    } else if (uMode == 4) {
        // 빛 알갱이·불똥·번쩍: 가운데 흰 심지, 가장자리로 부드럽게 사라짐
        float core = pow(facing, 3.0);
        frag = vec4(mix(uEdge, uColor, core) * (0.5 + 2.5 * core), uAlpha * pow(facing, 1.5));
    } else if (uMode == 5) {
        // 충격 껍질: 가장자리만 밝은 구, 노이즈로 갈라진 테
        float n = noise(normalize(vLocal) * 7.0 + vec3(uTime * 3.0));
        float g = pow(rim, 4.0) * (0.5 + 1.2 * n);
        frag = vec4(mix(uColor, uEdge, pow(rim, 4.0)) * g * 2.2, uAlpha * clamp(g, 0.0, 1.0));
    } else if (uMode == 6) {
        // 마법진: 바깥 두 테 + 눈금 + 룬 띠 + 육망성 + 안쪽 원 (원판 반지름 0.5 → p 길이 1)
        vec2 p = vLocal.xz * 2.0;
        float r = length(p), ang = atan(p.y, p.x), TAU = 6.2831853;
        float line = exp(-pow((r - 0.97) * 90.0, 2.0)) + exp(-pow((r - 0.88) * 140.0, 2.0)) * 0.8
                   + exp(-pow((r - 0.58) * 140.0, 2.0)) * 0.8 + exp(-pow((r - 0.22) * 120.0, 2.0)) * 0.7;
        float tick = step(r, 0.97) * step(0.88, r) * step(fract(ang / TAU * 60.0), 0.12);
        float band = step(0.63, r) * step(r, 0.83);
        float glyph = band * step(0.55, hash(vec3(floor(ang / TAU * 32.0), floor((r - 0.63) * 18.0), 3.0)))
                    * step(0.15, fract(ang / TAU * 32.0)) * step(fract((r - 0.63) * 18.0), 0.7);   // 칸마다 켜지고 꺼진 획 = 룬
        float star = 0.0;
        for (int k = 0; k < 6; ++k) {
            float t = float(k) * TAU / 6.0 + TAU / 12.0;
            star += exp(-pow((dot(p, vec2(cos(t), sin(t))) - 0.29) * 90.0, 2.0));
        }
        star *= step(r, 0.58);
        float lit = line + tick * 0.9 + glyph * 0.8 + star * 0.9;
        float glint = pow(noise(vec3(ang * 6.0, uTime * 4.0, r * 3.0)), 4.0) * 3.0;
        frag = vec4(mix(uColor, uEdge, clamp(lit, 0.0, 1.0)) * lit * (1.6 + glint) + uColor * 0.05 * step(r, 1.0), uAlpha * step(r, 1.0));
    } else if (uMode == 3) {
        // 충격파 고리: 바닥 원판(반지름 0.5) 위 얇은 바깥 테 + 가는 안쪽 테 + 옅은 채움, 테를 따라 반짝임
        float r = length(vLocal.xz) * 2.0, ang = atan(vLocal.z, vLocal.x);
        float edge = exp(-pow((r - 0.965) * 45.0, 2.0));
        float inner = 0.45 * exp(-pow((r - 0.82) * 90.0, 2.0));
        float fill = smoothstep(0.3, 0.95, r) * (1.0 - smoothstep(0.95, 1.0, r)) * 0.10;
        float glint = pow(noise(vec3(ang * 10.0, uTime * 5.0, 0.0)), 5.0) * 4.0 * edge;
        frag = vec4(mix(uColor, uEdge, edge) * (edge * 2.4 + inner + fill + glint), uAlpha);
    } else {
        // 주문 불꽃: 축(+Z)을 따라 흐르는 두 겹 노이즈, 가운데 흰노랑 → 테두리 빨강
        float t = vLocal.z + 0.5;
        float n = noise(vec3(vLocal.xy * 6.0, t * 5.0 - uTime * 14.0)) * 0.6 + noise(vec3(vLocal.xy * 13.0, t * 11.0 - uTime * 23.0)) * 0.4;
        float core = pow(facing, 1.5) * (0.6 + 0.8 * n);
        vec3 c = mix(uEdge, uColor, smoothstep(0.35, 0.95, core)) * (0.45 + 1.7 * core);
        float tongue = 1.0 - smoothstep(0.35, 1.0, t) * (0.5 + 0.8 * n);   // 앞쪽은 노이즈로 갈라져 혀처럼 끝난다
        frag = vec4(c, uAlpha * smoothstep(0.05, 0.35, core + n * 0.25) * clamp(tongue, 0.0, 1.0));
    }
}
)";

struct Fx {
    bool tried = false;
    GLuint prog = 0;
    GLint model = -1, vp = -1, mode = -1, eye = -1, color = -1, edge = -1, center = -1, time = -1, alpha = -1, hits = -1, pulse = -1, sweep = -1;
} fx;

GLuint compileStage(GLenum type, const char* src) {
    const GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::cerr << "[harry] 셰이더 컴파일 실패: " << log << "\n";
    }
    return s;
}

bool fxReady() {
    if (fx.tried) return fx.prog != 0;
    fx.tried = true;
    const GLuint vs = compileStage(GL_VERTEX_SHADER, FX_VS), fs = compileStage(GL_FRAGMENT_SHADER, FX_FS);
    fx.prog = glCreateProgram();
    glAttachShader(fx.prog, vs);
    glAttachShader(fx.prog, fs);
    glLinkProgram(fx.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(fx.prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cerr << "[harry] 셰이더 링크 실패\n";
        glDeleteProgram(fx.prog);
        fx.prog = 0;
        return false;
    }
    const auto loc = [](const char* n) { return glGetUniformLocation(fx.prog, n); };
    fx.model = loc("uModel"); fx.vp = loc("uVP"); fx.mode = loc("uMode"); fx.eye = loc("uEye");
    fx.color = loc("uColor"); fx.edge = loc("uEdge"); fx.center = loc("uCenter");
    fx.time = loc("uTime"); fx.alpha = loc("uAlpha"); fx.hits = loc("uHits"); fx.pulse = loc("uPulse"); fx.sweep = loc("uSweep");
    return true;
}

// 자기 셰이더로 그리는 동안. hand = 1인칭 패스 (블렌딩을 직접 켜고 끈다; 반투명 패스는 이미 가산 블렌딩)
struct FxScope {
    GLint previous = 0;
    bool hand;
    FxScope(glm::vec3 eye, bool hand) : hand(hand) {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        glUseProgram(fx.prog);
        glUniformMatrix4fv(fx.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
        glUniform3fv(fx.eye, 1, glm::value_ptr(eye));
        glUniform1f(fx.time, globalTime);
        glUniform1f(fx.sweep, 0.0f);
        if (hand) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        }
    }
    ~FxScope() {
        if (hand) {
            glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
        glBindVertexArray(0);
        glUseProgram(previous);
    }
};

void fxLook(int mode, glm::vec3 color, glm::vec3 edge, float alpha) {
    glUniform1i(fx.mode, mode);
    glUniform3fv(fx.color, 1, glm::value_ptr(color));
    glUniform3fv(fx.edge, 1, glm::value_ptr(edge));
    glUniform1f(fx.alpha, alpha);
}

void fxDraw(const Mesh& mesh, const glm::mat4& model) {
    if (!mesh.vao) return;
    glUniformMatrix4fv(fx.model, 1, GL_FALSE, glm::value_ptr(model));
    glBindVertexArray(mesh.vao);
    if (mesh.ebo) glDrawElements(GL_TRIANGLES, mesh.count, mesh.idxType, nullptr);
    else glDrawArrays(GL_TRIANGLES, 0, mesh.count);
}

// 불꽃 한 줄기: from 에서 dir 로 length. 바깥 빨간 겹 + 안쪽 흰노랑 심지
struct FlameColors { glm::vec3 outer, outerEdge, inner, innerEdge; };
const FlameColors FIRE{{1.0f, 0.55f, 0.18f}, {0.95f, 0.13f, 0.04f}, {1.0f, 0.85f, 0.5f}, {1.0f, 0.45f, 0.12f}};
const FlameColors CURSE{{0.45f, 1.0f, 0.5f}, {0.04f, 0.7f, 0.18f}, {0.88f, 1.0f, 0.88f}, {0.3f, 1.0f, 0.42f}};
void spellFlame(glm::vec3 from, glm::vec3 dir, float length, float width, float strength, const FlameColors& c = FIRE) {
    if (length <= 0.001f || strength <= 0.001f) return;
    const glm::mat4 axis = glm::translate(glm::mat4(1), from + dir * length * 0.5f) * orientTo(dir);
    fxLook(2, c.outer, c.outerEdge, 0.6f * strength);
    fxDraw(sphereMesh(12, 20), axis * glm::scale(glm::mat4(1), {width, width, length}));
    fxLook(2, c.inner, c.innerEdge, 0.85f * strength);
    fxDraw(sphereMesh(12, 20), axis * glm::scale(glm::mat4(1), {width * 0.4f, width * 0.4f, length * 0.7f}) * glm::translate(glm::mat4(1), {0, 0, -0.2f}));
}

// 충전 중 지팡이 끝을 나선으로 돌며 앞으로 흘러가는 작은 불씨 (불꽃 셰이더)
void chargeEmbers(glm::vec3 tip, glm::vec3 dir, float strength) {
    const glm::mat4 axis = glm::translate(glm::mat4(1), tip) * orientTo(dir);
    fxLook(2, CURSE.inner, CURSE.outerEdge, strength);
    for (int i = 0; i < 7; ++i) {
        const float life = glm::fract(globalTime * 1.7f + i / 7.0f), angle = i * 2.4f + globalTime * 9.0f;
        const float radius = 0.012f + 0.03f * life;
        const glm::vec3 p(cosf(angle) * radius, sinf(angle) * radius, -0.03f + life * 0.13f);
        fxDraw(sphereMesh(6, 8), axis * glm::translate(glm::mat4(1), p) * glm::scale(glm::mat4(1), glm::vec3(0.011f * (1.0f - life))));
    }
}

// 팔 모델(arm_r): 주먹 자리 원점, 쥔 막대 축 -Z, 소매 +Z. side -1 = 왼손 (X 로 뒤집기)
glm::mat4 armPose(glm::vec3 grip, glm::vec3 reach, float roll, float side) {
    return glm::translate(glm::mat4(1), grip) * orientTo(-glm::normalize(reach))
        * glm::rotate(glm::mat4(1), roll, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1), glm::vec3(side, 1, 1) * ARM_SCALE);
}

// 지팡이 모델: 손잡이 끝 원점, 끝 -Z, 길이 1
glm::mat4 wandPose(glm::vec3 butt, glm::vec3 dir, float length) {
    return glm::translate(glm::mat4(1), butt) * orientTo(-dir) * glm::scale(glm::mat4(1), glm::vec3(length * 1.5f, length * 1.5f, length));
}

constexpr float WAND_LENGTH = 0.40f, WAND_BACK = 0.05f;    // 주먹 뒤로 나온 손잡이 길이

void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 view = glm::translate(invView, {bx * 0.55f, by * 0.55f, 0});
    const Material robe = modelMaterial();
    if (flight > 0.0f) {
        // 빗자루: 다리 사이에서 앞아래로 비스듬히 뻗는다 (곧장 지평선으로 가면 화면 가운데 세운 막대처럼 보인다). 솔은 몸 뒤
        const glm::mat4 ride = view * glm::translate(glm::mat4(1), {0, -0.7f, 0}) * glm::rotate(glm::mat4(1), broomBank, glm::vec3(0, 0, 1))
            * glm::translate(glm::mat4(1), {0, 0.7f + 0.012f * sinf(globalTime * 2.3f), 0});   // 돌 때 기울고, 천천히 출렁
        const glm::vec3 rear(-0.42f, -0.62f, 0.35f), front(-0.2f, -0.42f, -1.75f), along = glm::normalize(front - rear);
        drawModel(part("broom"), ride * glm::translate(glm::mat4(1), front) * orientTo(-along)
            * glm::scale(glm::mat4(1), glm::vec3(3.2f, 3.2f, 4.6f)), modelMaterial(glm::vec3(1.35f, 1.05f, 0.95f)));
        bead(ride, front + along * 0.025f, glm::vec3(0.075f, 0.075f, 0.1f), gold);   // 앞 꼭지
        for (float d : {0.06f, 0.11f, 0.85f})   // 금 띠
            stroke(ride, front - along * d, front - along * (d + 0.025f), 0.075f, gold);
        drawModel(part("arm_r"), ride * armPose(front - along * 0.85f, along, -HAND_ROLL, -1.0f), robe);   // 왼손: 쥔 막대 축을 자루에 맞춘다
    }
    const float aim = charging ? glm::smoothstep(0.0f, CHARGE_TIME, charge) : 0.0f;
    const glm::vec3 grip = glm::mix(glm::vec3(0.25f, -0.21f, -0.50f), glm::vec3(0.23f, -0.18f, -0.55f), aim);
        const glm::vec3 dir = glm::normalize(glm::mix(glm::vec3(-0.10f, 0.80f, -0.60f), glm::vec3(-0.12f, 0.20f, -0.97f), aim)
        + glm::vec3(0, kick * 0.65f + (guard > 0.0f ? 0.19f * glm::smoothstep(0.0f, 0.35f, guard) : 0.0f), 0));
    const glm::vec3 reach = glm::normalize(dir + ARM_BEND);
    drawModel(part("arm_r"), view * armPose(grip, reach, HAND_ROLL, 1.0f), robe);
    drawModel(part("wand"), view * wandPose(grip - dir * WAND_BACK, dir, WAND_LENGTH), oak);
    if (!fxReady()) return;
    const glm::vec3 tip = glm::vec3(view * glm::vec4(grip + dir * (WAND_LENGTH - WAND_BACK), 1.0f));
    const glm::vec3 worldDir = glm::normalize(glm::mat3(view) * dir);
    FxScope scope(glm::vec3(invView[3]), true);
    if (flight > 0.0f) {
        const glm::mat4 ride = view * glm::translate(glm::mat4(1), {0, -0.7f, 0}) * glm::rotate(glm::mat4(1), broomBank, glm::vec3(0, 0, 1))
            * glm::translate(glm::mat4(1), {0, 0.7f + 0.012f * sinf(globalTime * 2.3f), 0});
        const glm::vec3 rear(-0.42f, -0.62f, 0.35f), front(-0.2f, -0.42f, -1.75f), along = glm::normalize(front - rear);
        const glm::vec3 side = glm::normalize(glm::cross(along, glm::vec3(0, 1, 0))), up = glm::cross(side, along);
        fxLook(4, {1.0f, 0.95f, 0.75f}, {1.0f, 0.6f, 0.2f}, 0.8f + 0.2f * sinf(globalTime * 9.0f));
        fxDraw(sphereMesh(10, 16), ride * glm::translate(glm::mat4(1), front + along * 0.06f) * glm::scale(glm::mat4(1), glm::vec3(0.09f)));
        fxLook(4, {1.0f, 0.9f, 0.6f}, {1.0f, 0.55f, 0.15f}, 0.9f);
        for (int i = 0; i < 26; ++i) {   // 꼭지에서 생겨 자루를 감고 돌며 뒤로 흘러간다
            const float life = glm::fract(globalTime * 1.4f + i / 26.0f), a = i * 2.4f + globalTime * 5.0f, r = 0.05f + 0.12f * life;
            const glm::vec3 p = glm::mix(front, rear, life) + (side * cosf(a) + up * sinf(a)) * r;
            fxDraw(sphereMesh(6, 8), ride * glm::translate(glm::mat4(1), p) * glm::scale(glm::mat4(1), glm::vec3(0.012f * (1.0f - life) + 0.004f)));
        }
    }
    if (charging || trace > 0.0f) {
        const float flame = charging ? 0.38f + aim * 0.62f : trace / PRECISION_TRACE_TIME;
        const float flicker = 1.0f + 0.12f * sinf(globalTime * 37.0f);
        spellFlame(tip - worldDir * 0.015f, worldDir, (0.06f + flame * 0.16f) * flicker, 0.035f + flame * 0.03f, flame, CURSE);
        if (charging) {
            chargeEmbers(tip, worldDir, 0.4f + aim * 0.6f);
            const glm::mat4 axis = glm::translate(glm::mat4(1), tip) * orientTo(worldDir);
            fxLook(4, CURSE_CORE, CURSE_COLOR, 0.5f + 0.5f * aim);
            for (int i = 0; i < 14; ++i) {   // 둘레에서 나선을 그리며 끝으로 빨려 드는 불씨
                const float life = glm::fract(globalTime * 2.3f + i / 14.0f), angle = i * 2.7f + globalTime * 6.0f;
                const float radius = 0.16f * (1.0f - life) * (1.0f - life);
                fxDraw(sphereMesh(6, 8), axis * glm::translate(glm::mat4(1), glm::vec3(cosf(angle) * radius, sinf(angle) * radius, 0.06f * (1.0f - life)))
                    * glm::scale(glm::mat4(1), glm::vec3(0.006f + 0.008f * life)));
            }
            const float pulse = 1.0f + 0.25f * sinf(globalTime * 30.0f);
            fxLook(4, CURSE_CORE, CURSE_COLOR, 0.9f);
            fxDraw(sphereMesh(10, 16), glm::translate(glm::mat4(1), tip) * glm::scale(glm::mat4(1), glm::vec3((0.025f + 0.05f * aim) * pulse)));
            // 지팡이 끝을 둘러싸고 서로 반대로 도는 마법진 두 겹 (원판이 지팡이 축에 수직)
            const glm::mat4 face = glm::translate(glm::mat4(1), tip + worldDir * 0.03f) * orientTo(worldDir) * glm::rotate(glm::mat4(1), 0.5f * PI, glm::vec3(1, 0, 0));
            const float open = glm::smoothstep(0.0f, 1.0f, aim);
            fxLook(6, CURSE_COLOR, CURSE_CORE, 0.85f * open);
            fxDraw(discMesh(), face * glm::rotate(glm::mat4(1), globalTime * 3.0f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(0.24f * open, 1, 0.24f * open)));
            fxLook(3, CURSE_COLOR, CURSE_CORE, 0.6f * open);
            fxDraw(discMesh(), glm::translate(face, {0, 0.025f, 0}) * glm::rotate(glm::mat4(1), -globalTime * 4.5f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(0.12f * open, 1, 0.12f * open)));
        }
    } else if (kick > 0.0f) {
        spellFlame(tip - worldDir * 0.015f, worldDir, 0.1f, 0.045f, kick / 0.15f);
    }
}

// 반투명 패스: 주문 불꽃·궤적, 패트로누스, 방패 (자기 셰이더, 가산)
void drawEffects() {
    if (!fxReady()) return;
    FxScope scope(eyePosition(), false);
    for (const auto& bolt : bolts) {
        spellFlame(bolt.pos - bolt.direction * 0.9f, bolt.direction, 0.9f, 0.11f, 1.0f);       // 가늘고 밝은 머리
        spellFlame(bolt.pos - bolt.direction * 3.4f, bolt.direction, 2.6f, 0.03f, 0.6f);      // 실처럼 늘어지는 꼬리
    }
    // 패트로누스 충격파: 바닥의 얇은 빛 고리 + 조금 늦게 퍼지는 허리 높이 고리
    for (const auto& wave : stagWaves) {
        const float fade = wave.time / STAG_WAVE_TIME, grow = 1.0f - fade * fade * fade;
        const float radius = glm::mix(0.3f, STAG_WAVE_RADIUS, grow);
        const glm::vec3 ground = wave.center - glm::vec3(0, ENEMY_H * 0.5f - 0.06f, 0);
        fxLook(3, {0.45f, 0.7f, 1.0f}, {0.92f, 0.98f, 1.0f}, fade * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), ground) * glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f, 1, radius * 2.0f)));
        fxLook(3, {0.45f, 0.7f, 1.0f}, {0.92f, 0.98f, 1.0f}, 0.5f * fade * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), wave.center) * glm::scale(glm::mat4(1), glm::vec3(radius * 1.3f, 1, radius * 1.3f)));
    }
    if (trace > 0.0f) {
        const glm::vec3 delta = traceEnd - traceStart;
        const float length = glm::length(delta);
        if (length > 0.001f) {
            spellFlame(traceStart, delta / length, length, 0.13f, trace / PRECISION_TRACE_TIME, CURSE);
            spellFlame(traceStart, delta / length, length, 0.36f, 0.3f * trace / PRECISION_TRACE_TIME, CURSE);   // 옅은 바깥 기운
        }
    }
    if (stagTime < STAG_DURATION + STAG_FADE_TIME) {
        const Model* stag = part("stag");
        const float fade = 0.55f + 0.45f * glm::smoothstep(0.0f, STAG_FADE_TIME, STAG_DURATION + STAG_FADE_TIME - stagTime);
        const float dissolve = std::max(1.0f - glm::smoothstep(0.0f, 0.4f, stagTime), glm::smoothstep(STAG_DURATION, STAG_DURATION + STAG_FADE_TIME * 0.8f, stagTime));
        glUniform1f(fx.sweep, std::max(dissolve, 0.001f));
        const float gait = stagBlocked ? 0.0f : stagTime * 24.0f;
        const glm::vec3 flat(stagDir.x, 0.0f, stagDir.z);
        const glm::vec3 heading = glm::length(flat) > 0.05f ? glm::normalize(flat) : glm::vec3(0, 0, 1);
        const auto poseAt = [&](float travel, float phase) {   // 뛰어오를 때 몸이 솟고 앞뒤로 출렁인다
            const glm::vec3 pos = stagStart + stagDir * travel + glm::vec3(0, fabsf(sinf(phase)) * 0.35f - 1.6f, 0);
            return glm::translate(glm::mat4(1), pos) * orientTo(heading) * glm::rotate(glm::mat4(1), sinf(phase) * 0.12f, glm::vec3(1, 0, 0))
                * glm::scale(glm::mat4(1), glm::vec3(STAG_SCALE));
        };
        if (stag) {
            if (!stagBlocked)   // 뒤로 늘어지는 잔상 세 겹
                for (int k = 3; k >= 1; --k) {
                    fxLook(0, SILVER_COLOR, SILVER_CORE, 0.16f * fade / k);
                    fxDraw(stag->mesh, poseAt(stagTravel - k * 1.3f, gait - k * 0.5f));
                }
            const glm::mat4 pose = poseAt(stagTravel, gait);
            fxLook(0, {0.55f, 0.75f, 1.0f}, SILVER_CORE, 0.85f * fade);
            fxDraw(stag->mesh, pose);
            fxLook(0, {0.4f, 0.6f, 1.0f}, {0.8f, 0.92f, 1.0f}, 0.22f * fade);   // 둘레 옅은 빛무리
            fxDraw(stag->mesh, pose * glm::translate(glm::scale(glm::mat4(1), glm::vec3(1.06f)), {0, -0.02f, 0}));
        }
        glUniform1f(fx.sweep, 0.0f);
    }
    for (const auto& b : blasts) {
        const float t = 1.0f - b.life / b.maxLife, grow = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        const float radius = glm::mix(b.r0, b.r1, grow), fade = (1.0f - t) * (1.0f - t);
        const float inside = glm::smoothstep(0.7f, 1.3f, glm::distance(eyePosition(), b.pos) / std::max(radius, 0.01f));   // 눈이 빛 구 안이면 화면을 덮지 않게
        fxLook(b.mode, b.color, b.edge, (b.mode == 5 ? fade * 0.6f : fade) * (b.mode == 3 ? 1.0f : inside));
        if (b.mode == 3) fxDraw(discMesh(), glm::translate(glm::mat4(1), b.pos) * glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f, 1, radius * 2.0f)));
        else fxDraw(sphereMesh(16, 24), glm::translate(glm::mat4(1), b.pos) * glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f)));
    }
    for (const auto& m : motes) {
        const float t = m.life / m.maxLife;
        const float near = glm::smoothstep(0.6f, 2.2f, glm::distance(eyePosition(), m.pos));   // 눈앞 알갱이는 큰 얼룩이 되니 흐리게
        fxLook(4, glm::mix(m.color, glm::vec3(1.0f, 0.97f, 0.9f), t * t), m.color * (0.5f + 0.5f * t), std::min(1.0f, t * 2.0f) * near);   // 막 튈 땐 흰빛, 식으며 제 색
        const float speed = glm::length(m.vel), size = m.size * (m.streak ? 1.0f : 0.5f + 0.5f * t);
        glm::mat4 model = glm::translate(glm::mat4(1), m.pos);
        if (m.streak && speed > 0.5f) model = model * orientTo(m.vel / speed) * glm::scale(glm::mat4(1), glm::vec3(size, size, size + speed * 0.045f));
        else model = model * glm::scale(glm::mat4(1), glm::vec3(size));
        fxDraw(sphereMesh(6, 8), model);
    }
    if (guard > 0.0f) {
        const float growth = glm::mix(0.66f, 1.0f, glm::smoothstep(0.0f, 0.16f, GUARD_TIME - guard));
        const float fade = glm::smoothstep(0.0f, 0.17f, guard);
        const glm::vec3 center = player.pos + glm::vec3(0, 0.90f, 0);
        glm::vec4 hits[4] = {};
        for (size_t i = 0; i < shieldHits.size() && i < 4; ++i)
            hits[i] = glm::vec4(shieldHits[i].pos, shieldHits[i].life / SHIELD_HIT_TIME);
        glUniform4fv(fx.hits, 4, glm::value_ptr(hits[0]));
        glUniform3fv(fx.center, 1, glm::value_ptr(center));
        glUniform1f(fx.pulse, expf(-(GUARD_TIME - guard) * 5.0f));   // 펼쳐지는 순간 번쩍
        glUniform1f(fx.sweep, glm::smoothstep(0.0f, 0.5f, GUARD_TIME - guard));
        fxLook(1, {0.25f, 0.55f, 1.0f}, {0.85f, 0.95f, 1.0f}, 0.9f * fade);
        fxDraw(sphereMesh(48, 96), glm::translate(glm::mat4(1), center) * glm::scale(glm::mat4(1), glm::vec3(GUARD_RADIUS * 2.0f * growth)));
        glUniform1f(fx.sweep, 0.0f);
        // 바닥: 방패 둘레 빛 테 + 발밑에서 도는 작은 문양 고리 두 겹
        const glm::vec3 floor = player.pos + glm::vec3(0, 0.04f, 0);
        fxLook(3, {0.25f, 0.55f, 1.0f}, {0.85f, 0.95f, 1.0f}, 0.7f * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), floor) * glm::scale(glm::mat4(1), glm::vec3(GUARD_RADIUS * 2.0f * growth, 1, GUARD_RADIUS * 2.0f * growth)));
        fxLook(6, {0.25f, 0.55f, 1.0f}, {0.85f, 0.95f, 1.0f}, 0.55f * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), floor) * glm::rotate(glm::mat4(1), globalTime * 0.8f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(4.5f, 1, 4.5f)));
        fxLook(3, {0.25f, 0.55f, 1.0f}, {0.85f, 0.95f, 1.0f}, 0.5f * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), floor) * glm::rotate(glm::mat4(1), -globalTime * 1.3f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(3.2f, 1, 3.2f)));
    }
    if (protegoCast > 0.0f) {   // 시전: 지팡이 앞에 마법진이 확 펼쳐졌다 사라진다
        const float t = 1.0f - protegoCast / PROTEGO_CAST_TIME, open = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t), fade = (1.0f - t) * (1.0f - t);
        const glm::mat4 face = glm::translate(glm::mat4(1), protegoCastPos) * orientTo(protegoCastDir) * glm::rotate(glm::mat4(1), 0.5f * PI, glm::vec3(1, 0, 0));
        fxLook(6, {0.3f, 0.6f, 1.0f}, {0.9f, 0.97f, 1.0f}, fade);
        fxDraw(discMesh(), face * glm::rotate(glm::mat4(1), t * 3.0f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(0.4f + 3.2f * open, 1, 0.4f + 3.2f * open)));
        fxLook(3, {0.3f, 0.6f, 1.0f}, {0.9f, 0.97f, 1.0f}, 0.7f * fade);
        fxDraw(discMesh(), glm::translate(face, {0, 0.05f, 0}) * glm::rotate(glm::mat4(1), -t * 4.0f, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1), glm::vec3(0.3f + 2.0f * open, 1, 0.3f + 2.0f * open)));
    }
}

void drawHud(Batch2D& b, int w, int h) {
    const float s = h / 480.0f;
    const auto status = [&](const char* label, float time, int row, bool active) {
        std::string text(label);
        if (time > 0.0f) text += " " + std::to_string(static_cast<int>(ceilf(time)));
        drawText(b, w - textWidth(text, s) - 12 * s, row * s, s, text,
            active ? glm::vec4(silver.color, 1.0f) : glm::vec4(0.83f, 0.88f, 0.94f, 1.0f));
    };
    status("[Q] PATRONUS", stagReady - globalTime, 16, false);
    status("[E] PROTEGO", guard > 0.0f ? guard : guardReady - globalTime, 30, guard > 0.0f);
    status("[SHIFT] BROOM", flight > 0.0f ? flight : flightReady - globalTime, 44, flight > 0.0f);
    if (charging) status(charge >= CHARGE_TIME ? "RELEASE TO CAST" : "CHARGING", 0.0f, 58, true);
}

AbilityDef definition() {
    AbilityDef d{};
    d.id = 10;
    d.name = "HARRY POTTER";
    d.help = "LMB STUPEFY  HOLD RMB PRECISION  Q PATRONUS\nE PROTEGO  SHIFT BROOM  SPACE / CTRL HEIGHT";
    d.lmb = stupefy;
    d.rmb = beginPrecision;
    d.q = patronus;
    d.e = protego;
    d.shift = toggleFlight;
    d.release = releaseSpell;
    d.update = update;
    d.flightVelocity = applyFlight;
    d.enemyBulletBarrier = shieldIntersection;
    d.equip = clearActive;
    d.unequip = clearActive;
    d.enterRoom = clearActive;
    d.reset = reset;
    d.drawHand = drawHand;
    d.drawEffects = drawEffects;
    d.drawHud = drawHud;
    return d;
}
}
REGISTER_ABILITY(definition());
