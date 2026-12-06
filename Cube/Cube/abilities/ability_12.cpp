// 능력 12: 토벌봉, 합동 토벌, 풀 뽑기 회복과 폴짝 회피
// 에셋 (ABILITIES.md "능력 12 치이카와"): assets/characters/chiikawa/ 토벌봉·풀 (Meshy), assets/sounds/chiikawa/ (ElevenLabs SFX V3)
#include "ability_shapes.h"
#include "cooldown_hud.h"
#include <array>

namespace {
using namespace abilityShapes;

constexpr float ShoveReach = 14.0f;
constexpr float JabHeightPadding = 0.75f, ShoveHeightTolerance = 3.0f;
constexpr float HuntLead = 1.35f;
constexpr float AssistDuration = 8.0f;
constexpr float AssistReach = 1.65f;
constexpr std::array<float, 2> ArrivalDelay{0.22f, 0.48f};
constexpr float HealDuration = 3.0f;
const Material pink{{0.94f, 0.37f, 0.57f}, 0.35f, 27, 0.11f, PAT_PLAIN};
const Material trim{{0.36f, 0.13f, 0.24f}, 0.26f, 22, 0, PAT_PLAIN};
const Material cream{{1.0f, 0.93f, 0.86f}, 0.20f, 21, 0.12f, PAT_PLAIN};
const Material ivory{{1.0f, 0.98f, 0.94f}, 0.18f, 21, 0.16f, PAT_PLAIN};
const Material blue{{0.27f, 0.63f, 0.85f}, 0.25f, 25, 0.14f, PAT_PLAIN};
const Material amber{{0.99f, 0.76f, 0.39f}, 0.23f, 19, 0.13f, PAT_PLAIN};
const Material leaf{{0.30f, 0.78f, 0.36f}, 0.14f, 18, 0.16f, PAT_PLAIN};
const Material skin{{1.0f, 0.97f, 0.93f}, 0.16f, 20, 0.18f, PAT_PLAIN};   // 치이카와 손: 따뜻한 흰색
const Material usagiFur{{1.0f, 0.92f, 0.70f}, 0.18f, 20, 0.14f, PAT_PLAIN};   // usagi 모델 털색 (봉을 쥔 손)
const Material blush{{1.0f, 0.74f, 0.78f}, 0.16f, 20, 0.14f, PAT_PLAIN};
Model* asset(const char* name) { return loadModel("assets/characters/chiikawa/", name, true); }

struct HuntLane { glm::vec3 start{}, end{}; };
struct Companion {
    glm::vec3 feet{}, facing{};
    float attackWait = 0, attackPose = 0, gait = 0;
    int swings = 0;
};
std::array<HuntLane, 3> lanes{};
std::array<Companion, 2> companions{};
float jabReady = 0, shoveReady = 0, huntReady = 0, healReady = 0, hopReady = 0;
float jabPose = 0, shovePose = 0, huntAge = -1, harvest = 0, heal = 0, healPulse = 0;
float hitStop = 0, kick = 0;            // 맞힌 순간 적 시간 멈춤(초), 화면 튐 세기
bool hopping = false;                   // 폴짝 뒤 착지 먼지를 한 번 낸다

// =====================================================================================
// 이펙트: 만화풍 파티클 (텍스처 없이 셰이더가 모양을 그린다)
//   덮는 반투명(외곽선 있는 스티커): 별, 하트, 뭉게구름     가산(빛): 둥근 빛, 반짝 십자, 고리, 휘두른 호
// =====================================================================================
enum FxKind { F_GLOW, F_STAR, F_HEART, F_TWINKLE, F_RING, F_PUFF, F_ARC };
struct Particle { glm::vec3 pos, vel, normal; glm::vec4 color; float age, life, size, grow, drag, gravity, angle, spin; int kind; };
std::vector<Particle> particles;
const glm::vec3 starYellow{1.0f, 0.86f, 0.32f}, puffCream{1.0f, 0.97f, 0.90f}, soil{0.62f, 0.45f, 0.30f}, heartPink{1.0f, 0.52f, 0.66f};
float rnd(float a = 0, float b = 1) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
glm::vec3 randomDir() {
    const glm::vec3 d(rnd(-1, 1), rnd(-1, 1), rnd(-1, 1));
    return glm::length(d) > 0.01f ? glm::normalize(d) : glm::vec3(0, 1, 0);
}
void emit(int kind, glm::vec3 pos, glm::vec3 vel, float life, float size, glm::vec4 color,
    float grow = 0, float drag = 0, float gravity = 0, glm::vec3 normal = glm::vec3(0)) {
    if (particles.size() >= 600) return;
    particles.push_back({pos, vel, normal, color, 0, life, size, grow, drag, gravity, rnd(0, 6.28f), rnd(-4, 4), kind});
}
// 통통 튀어 나가는 별 (원작 때리는 장면의 별)
void stars(glm::vec3 at, int count, float speed, glm::vec3 color = starYellow) {
    for (int i = 0; i < count; ++i)
        emit(F_STAR, at, (randomDir() + glm::vec3(0, 0.7f, 0)) * speed * rnd(0.5f, 1.0f), rnd(0.45f, 0.7f), rnd(0.14f, 0.22f),
            glm::vec4(color, 1), 0, 2.5f, 7.0f);
}
void puffs(glm::vec3 at, int count, float spread, glm::vec3 vel, float size, glm::vec3 color = puffCream, float life = 0.55f) {
    for (int i = 0; i < count; ++i)
        emit(F_PUFF, at + randomDir() * spread, vel + randomDir() * (0.6f + glm::length(vel) * 0.25f), life * rnd(0.8f, 1.2f),
            size * rnd(0.75f, 1.2f), glm::vec4(color, 1), 0.8f, 4.0f, -0.6f);
}
void twinkles(glm::vec3 at, int count, float spread, glm::vec3 color, float rise = 0.8f) {
    for (int i = 0; i < count; ++i)
        emit(F_TWINKLE, at + randomDir() * spread, glm::vec3(0, rise, 0) + randomDir() * 0.4f, rnd(0.35f, 0.6f), rnd(0.10f, 0.20f),
            glm::vec4(color * 2.0f, 1), 0, 1.0f);
}
void ring(glm::vec3 at, glm::vec3 normal, float size, float life, glm::vec3 color) {
    emit(F_RING, at, glm::vec3(0), life, size, glm::vec4(color * 1.8f, 1), 0, 0, 0, normal);
}
// 때린 자리: 번쩍 + 고리 + 별 + 반짝
void bonk(glm::vec3 at, glm::vec3 color, float power) {
    emit(F_GLOW, at, glm::vec3(0), 0.12f, 0.38f * power, glm::vec4(color * 1.5f, 0.8f));
    ring(at, glm::vec3(0), 0.9f * power, 0.22f, color);
    stars(at, (int)(5 * power), 3.2f * power);
    twinkles(at, (int)(3 * power), 0.25f, glm::vec3(1.0f, 0.95f, 0.85f), 0.4f);
    puffs(at, 2, 0.15f, glm::vec3(0), 0.22f * power, puffCream, 0.3f);
}
void tickParticles(float dt) {
    for (Particle& p : particles) {
        p.age += dt;
        p.vel *= expf(-p.drag * dt);
        p.vel.y -= p.gravity * dt;
        p.pos += p.vel * dt;
        p.angle += p.spin * dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.age >= p.life; }), particles.end());
}

void jab() {
    if (jabReady > 0 || harvest > 0) return;
    jabReady = 0.34f;
    jabPose = 0.22f;
    playSound("chiikawa/jab", 0.8f);
    const glm::vec3 origin = eyePosition(), aim = forwardDir();
    const glm::vec3 end = clippedEnd(origin, origin + aim * 3.0f);
    Enemy* target = nullptr;
    float best = 3.4f;
    for (auto& enemy : enemies) {
        if (!visibleEnemy(enemy, origin) ||
            !segHitsCylinder(origin, end, enemy.pos - glm::vec3(0, JabHeightPadding, 0),
                             ENEMY_R + 0.22f, ENEMY_H + 2.0f * JabHeightPadding)) continue;
        const float distance = glm::distance(origin, enemyCenter(enemy));
        if (distance < best) { target = &enemy; best = distance; }
    }
    if (target) {
        bonk(enemyCenter(*target) - aim * 0.4f, pink.color, 1.0f);
        hitStop = 0.05f;
        kick = std::max(kick, 0.012f);
        damageEnemy(*target, 0.72f, aim);
    } else twinkles(end - aim * 0.3f, 2, 0.05f, glm::vec3(1.0f, 0.85f, 0.9f), 0.2f);
}

void shove() {
    if (shoveReady > 0 || harvest > 0) return;
    shoveReady = 2.6f;
    shovePose = 0.36f;
    playSound("chiikawa/shove", 0.9f);
    const glm::vec3 aim = flatForward(), right = glm::cross(aim, glm::vec3(0, 1, 0));
    const glm::vec3 castDir = forwardDir(), castUp = glm::cross(right, castDir);
    const glm::vec3 origin = player.pos + glm::vec3(0, 1.0f, 0);
    for (float side : {-1.6f, 0.0f, 1.6f}) {
        const glm::vec3 end = clippedEnd(origin, origin + castDir * ShoveReach + right * side);
        // 앞으로 밀려 나가는 뭉게구름 물결: 처음엔 빠르다가 감긴다 (끝까지 가는 것처럼 보이게 거리에 맞춰 속도)
        const float reach = glm::distance(origin, end);
        for (int k = 0; k < 4; ++k)
            puffs(origin + aim * (0.9f + k * 0.35f) + right * side * 0.2f, 1, 0.12f, glm::normalize(end - origin) * reach * rnd(2.2f, 3.4f), 0.45f, puffCream, 0.5f);
        stars(origin + aim * 1.2f + right * side * 0.3f, 1, 4.0f, pink.color * 1.1f);
    }
    ring(origin + aim * 1.1f, aim, 1.4f, 0.25f, pink.color);
    for (auto& enemy : enemies) {
        const glm::vec3 center = enemyCenter(enemy), offset = center - origin;
        const float depth = glm::dot(offset, castDir);
        if (!visibleEnemy(enemy, origin) || depth < 0 || depth > ShoveReach ||
            fabsf(glm::dot(offset, right)) > 2.1f || fabsf(glm::dot(offset, castUp)) > ShoveHeightTolerance) continue;
        const glm::vec3 push = glm::normalize(aim + right * (glm::dot(offset, right) * 0.16f));
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, 0.35f, push);
        if (lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + push * 3.6f) - center;
        bonk(center, pink.color, 1.2f);
        hitStop = 0.07f;
        kick = std::max(kick, 0.02f);
    }
}

void hunt() {
    if (huntReady > 0) return;
    huntReady = 12.0f;
    huntAge = 0;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const glm::vec3 origin = player.pos + forward * 0.65f + glm::vec3(0, 0.95f, 0);
    for (int i = 0; i < 3; ++i) {
        const float side = float(i - 1);
        const glm::vec3 from = clippedEnd(origin, origin + side * right * 4.3f);
        lanes[i] = {from, clippedEnd(from, origin + forward * 12.0f + side * right * 0.65f)};
    }
    // 기합: 몸에서 분홍 고리가 퍼지고 반짝이가 튄다
    ring(origin + forward * 0.6f, glm::vec3(0), 2.4f, 0.35f, pink.color);
    ring(player.pos + glm::vec3(0, 0.05f, 0), glm::vec3(0, 1, 0), 3.2f, 0.45f, pink.color);
    twinkles(origin + forward * 0.8f, 8, 0.9f, pink.color, 1.4f);
    stars(origin + forward * 0.9f, 4, 3.0f);
    kick = std::max(kick, 0.01f);
    playSound("chiikawa/call", 0.8f);
}

void huntHit() {
    for (auto& enemy : enemies) {
        for (const HuntLane& lane : lanes) {
            const glm::vec3 path = lane.end - lane.start;
            if (glm::dot(path, path) < 0.01f || !visibleEnemy(enemy, lane.start) ||
                !segHitsCylinder(lane.start, lane.end, enemy.pos, ENEMY_R + 1.6f, ENEMY_H + 0.15f)) continue;
            damageEnemy(enemy, 1.85f, glm::normalize(path));
            bonk(enemyCenter(enemy), pink.color, 1.6f);
            break;
        }
    }
}

void startAssist() {
    for (int i = 0; i < (int)companions.size(); ++i) {
        const auto& lane = lanes[i * 2];
        Companion& ally = companions[i];
        ally = {};
        ally.feet = lane.end - glm::vec3(0, 0.95f, 0);
        const float floor = groundHeightAt(ally.feet, 0.24f);
        if (fabsf(ally.feet.y - floor) < 1.5f) ally.feet.y = floor;
        const glm::vec3 path = lane.end - lane.start;
        ally.facing = glm::length(path) > 0.01f ? glm::normalize(path) : flatForward();
        ally.attackWait = 0.28f + i * 0.12f;
    }
}

const Enemy* fightNearby(Companion& ally, float dt, const Material& color, const Enemy* reserved = nullptr) {
    ally.attackWait = std::max(0.0f, ally.attackWait - dt);
    ally.attackPose = std::max(0.0f, ally.attackPose - dt);
    const glm::vec3 origin = ally.feet + glm::vec3(0, 0.85f, 0);
    Enemy* target = nullptr;
    float nearest = 15.0f, fallbackDistance = 15.0f;
    Enemy* fallback = nullptr;
    for (auto& enemy : enemies) {
        const glm::vec3 delta = enemyCenter(enemy) - origin;
        const float dist = glm::length(glm::vec2(delta.x, delta.z));
        if (fabsf(delta.y) > 1.35f || dist >= 15.0f || !visibleEnemy(enemy, origin)) continue;
        if (&enemy == reserved) { fallback = &enemy; fallbackDistance = dist; continue; }
        if (dist < nearest) {
            nearest = dist;
            target = &enemy;
        }
    }
    if (!target) { target = fallback; nearest = fallbackDistance; }
    if (!target) return nullptr;
    const glm::vec3 delta = target->pos - ally.feet;
    if (nearest > 0.01f) ally.facing = glm::normalize(glm::vec3(delta.x, 0, delta.z));
    if (nearest > AssistReach) {
        const float step = std::min(nearest - AssistReach + 0.02f, dt * 5.0f);
        const glm::vec3 next = clippedEnd(origin, origin + ally.facing * (step + 0.23f));
        const float travel = glm::clamp(glm::distance(origin, next) - 0.23f, 0.0f, step);
        glm::vec3 feet = ally.feet + ally.facing * travel;
        const float floor = groundHeightAt(feet, 0.24f);
        if (fabsf(feet.y - floor) <= 0.70f) {
            feet.y = floor;
            ally.feet = feet;
            ally.gait += travel * 8.0f;
        }
        return target;
    }
    if (ally.attackWait > 0) return target;
    ally.attackWait = 0.82f;
    ally.attackPose = 0.32f;
    playSoundAt("chiikawa/ally_hit", enemyCenter(*target), 0.7f);
    if (ally.swings++ % 2 == 0) playSoundAt(&color == &blue ? "chiikawa/hachi" : "chiikawa/ura", origin, 0.8f);   // 목소리는 두 번에 한 번
    // 머리 위로 크게 휘두른 호, 맞은 자리에 별
    const glm::vec3 side = glm::cross(ally.facing, glm::vec3(0, 1, 0));
    emit(F_ARC, origin + ally.facing * 0.45f + glm::vec3(0, 0.1f, 0), glm::vec3(0), 0.20f, 1.05f, glm::vec4(color.color * 1.6f + 0.4f, 1), 0, 0, 0, side);
    bonk(enemyCenter(*target) - ally.facing * 0.35f, color.color, 1.0f);
    damageEnemy(*target, 0.58f, ally.facing);
    return target;
}

void tickHunt(float dt) {
    if (huntAge < 0) return;
    const float prev = huntAge;
    huntAge += dt;
    for (int i = 0; i < (int)ArrivalDelay.size(); ++i) {
        if (prev < ArrivalDelay[i] && huntAge >= ArrivalDelay[i]) {
            // 펑! 하고 나타난다
            const glm::vec3 pop = lanes[i * 2].start;
            puffs(pop, 7, 0.35f, glm::vec3(0, 0.4f, 0), 0.55f);
            ring(pop, glm::vec3(0), 1.3f, 0.25f, i == 0 ? blue.color : amber.color);
            twinkles(pop, 4, 0.6f, i == 0 ? blue.color : amber.color);
            playSoundAt("chiikawa/arrive", lanes[i * 2].start, 0.8f);
            playSoundAt(i == 0 ? "chiikawa/hachi" : "chiikawa/yaha", lanes[i * 2].start, 0.8f);
        }
    }
    if (huntAge < HuntLead) return;
    if (prev < HuntLead) {
        huntHit();
        startAssist();
        for (const HuntLane& lane : lanes) puffs(lane.end - glm::vec3(0, 0.85f, 0), 4, 0.3f, glm::vec3(0, 0.3f, 0), 0.4f);   // 착지 먼지
        hitStop = 0.08f;
        kick = std::max(kick, 0.022f);
    }
    if (huntAge >= HuntLead + AssistDuration) {
        for (const Companion& ally : companions) {
            puffs(ally.feet + glm::vec3(0, 0.6f, 0), 7, 0.35f, glm::vec3(0, 0.5f, 0), 0.55f);
            twinkles(ally.feet + glm::vec3(0, 0.8f, 0), 4, 0.5f, starYellow);
        }
        huntAge = -1;
        return;
    }
    const float assistDt = huntAge - std::max(HuntLead, prev);
    const Enemy* firstTarget = fightNearby(companions[0], assistDt, blue);
    fightNearby(companions[1], assistDt, amber, firstTarget);
}

void startHarvest() {
    if (healReady > 0 || !player.onGround || player.hp >= stats.maxHp) return;
    healReady = 12.0f;
    harvest = 0.55f;
    puffs(player.pos + flatForward() * 0.6f + glm::vec3(0, 0.1f, 0), 5, 0.2f, glm::vec3(0, 1.2f, 0), 0.28f, soil, 0.45f);
    playSound("chiikawa/pluck", 0.9f);
}

void hop() {
    if (hopReady > 0 || !player.onGround) return;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const auto key = [](int code) { return glfwGetKey(gWindow, code) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 wish = forward * (key(GLFW_KEY_W) - key(GLFW_KEY_S)) + right * (key(GLFW_KEY_D) - key(GLFW_KEY_A));
    const glm::vec3 direction = glm::length(wish) > 0.01f ? glm::normalize(wish) : -forward;
    player.vel = direction * 9.0f + glm::vec3(0, 4.9f, 0);
    player.onGround = false;
    hopReady = 2.1f;
    playSound("chiikawa/hop", 0.8f);
    for (int k = 0; k < 8; ++k) {         // 발밑에서 둥글게 퍼지는 먼지
        const float a = k * 0.785f;
        puffs(player.pos + glm::vec3(0, 0.15f, 0), 1, 0.05f, glm::vec3(cosf(a), 0.15f, sinf(a)) * 3.2f, 0.32f, puffCream, 0.4f);
    }
    stars(player.pos + glm::vec3(0, 0.3f, 0), 3, 2.0f);
    hopping = true;
}

void clearRoom() {
    jabPose = shovePose = harvest = heal = healPulse = hitStop = kick = 0;
    huntAge = -1;
    hopping = false;
    particles.clear();
}
void reset() {
    clearRoom();
    jabReady = shoveReady = huntReady = healReady = hopReady = 0;
}

void tick(float dt) {
    // 죽음·맞음·처치 목소리 (tools/mc_death_hit_sounds.py). 대사끼리 겹치지 않게 맞음 1.5초, 처치 3초 쉼
    static bool wasDeadSnd = false;
    static int lastKillsSnd = -1;
    static float lastHurtSnd = 0.0f, voiceReady = 0.0f;
    if (player.dead && !wasDeadSnd) playSound("chiikawa/death");
    else if (!player.dead && globalTime >= voiceReady) {
        if (player.hurtT > lastHurtSnd + 0.5f) { playSound("chiikawa/vo_hurt", 1.0f); voiceReady = globalTime + 1.5f; }
        else if (lastKillsSnd >= 0 && ::kills > lastKillsSnd && frand(0.0f, 1.0f) < 0.4f) { playSound("chiikawa/vo_kill", 1.0f); voiceReady = globalTime + 3.0f; }
    }
    wasDeadSnd = player.dead;
    lastHurtSnd = player.hurtT;
    lastKillsSnd = ::kills;
    tickParticles(dt);
    hitStop = std::max(0.0f, hitStop - dt);
    kick *= expf(-dt * 14.0f);
    if (hopping && player.onGround) {       // 폴짝 착지
        hopping = false;
        puffs(player.pos + glm::vec3(0, 0.12f, 0), 6, 0.4f, glm::vec3(0, 0.3f, 0), 0.32f, puffCream, 0.4f);
    }
    for (float* timer : {&jabReady, &shoveReady, &huntReady, &healReady, &hopReady, &jabPose, &shovePose})
        *timer = std::max(0.0f, *timer - dt);
    tickHunt(dt);
    if (harvest > 0) {
        const float elapsed = std::min(dt, harvest);
        harvest -= elapsed;
        if (harvest <= 0) {
            heal = HealDuration;
            ring(player.pos + glm::vec3(0, 0.05f, 0), glm::vec3(0, 1, 0), 2.2f, 0.5f, leaf.color);
            twinkles(player.pos + glm::vec3(0, 0.8f, 0), 8, 0.7f, leaf.color, 1.2f);
        }
        dt -= elapsed;
    }
    if (heal > 0) {
        heal -= dt;
        healPulse -= dt;
        if (healPulse <= 0) {
            healPulse = 0.26f;
            // 몸 둘레에서 하트와 초록 반짝이가 피어 오른다
            const float a = rnd(0, 6.28f);
            const glm::vec3 around = player.pos + glm::vec3(cosf(a) * 0.7f, rnd(0.2f, 0.9f), sinf(a) * 0.7f);
            emit(F_HEART, around, glm::vec3(0, 1.1f, 0), 0.9f, rnd(0.10f, 0.15f), glm::vec4(heartPink, 1), 0, 0.5f);
            twinkles(around, 1, 0.2f, leaf.color, 1.0f);
        }
        if (heal <= 0) {
            playSound("chiikawa/heal", 0.7f);
            ring(player.pos + glm::vec3(0, 0.6f, 0), glm::vec3(0, 1, 0), 1.8f, 0.4f, leaf.color);
            for (int k = 0; k < 5; ++k)
                emit(F_HEART, player.pos + glm::vec3(0, 0.9f, 0), (randomDir() + glm::vec3(0, 1.5f, 0)) * 1.4f, 0.8f, 0.16f, glm::vec4(heartPink, 1), 0, 2.0f, 1.0f);
        }
        if (heal <= 0) player.hp = std::max(player.hp, std::min(stats.maxHp, player.hp + 1));
    }
}

void tooth(const glm::mat4& model, glm::vec3 root, glm::vec3 tip) {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int sides = 10;
        const auto rim = [](int i, float radius, float z) {
            const float angle = 2.0f * PI * i / sides;
            return glm::vec3(cosf(angle) * radius, sinf(angle) * radius, z);
        };
        const glm::vec3 end(0, 0, 1);
        for (int i = 0; i < sides; ++i) {
            const auto a = rim(i, 0.40f, 0.0f), b = rim(i + 1, 0.40f, 0.0f);
            const auto c = rim(i, 0.23f, 0.70f), d = rim(i + 1, 0.23f, 0.70f);
            pushQuad(vertices, a, b, d, c);
            const glm::vec3 normal = glm::normalize(glm::cross(d - c, end - c));
            for (glm::vec3 point : {c, d, end}) pushVert(vertices, point, normal);
        }
        return uploadMesh(vertices);
    }();
    const glm::vec3 axis = tip - root;
    drawMesh(mesh, glm::translate(model, root) * orientTo(axis) *
        glm::scale(glm::mat4(1), {0.065f, 0.065f, glm::length(axis)}), ivory);
}

void pole(const glm::mat4& model, const Material& color) {
    rod(model, {-0.50f, 0, 0}, {0.43f, 0, 0}, 0.064f, color);
    rod(model, {-0.51f, 0, 0}, {-0.33f, 0, 0}, 0.066f, ivory);
    oval(model, {-0.51f, 0, 0}, glm::vec3(0.066f), ivory);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 inner(0.48f, side * 0.095f, 0), outer(0.58f, side * 0.15f, 0);
        const glm::vec3 tip(0.73f, side * 0.169f, 0), hook(0.77f, side * 0.194f, 0);
        rod(model, {0.40f, 0, 0}, inner, 0.074f, color);
        rod(model, inner, outer, 0.074f, color);
        rod(model, outer, tip, 0.068f, color);
        rod(model, tip, hook, 0.057f, color);
        for (glm::vec3 joint : {inner, outer, tip, hook})
            oval(model, joint, glm::vec3(joint == hook ? 0.057f : 0.073f), color);
        for (float t : {0.08f, 0.36f, 0.64f, 0.91f}) {
            const glm::vec3 root = glm::mix(outer, tip, t);
            for (float edge : {-1.0f, 1.0f}) {
                const glm::vec3 direction(0.015f, side * edge * 0.068f, 0.004f);
                tooth(model, root + direction * 0.35f, root + direction);
            }
        }
    }
}

// 원작처럼 손가락 없는 동그란 손: 짧고 통통한 팔 끝에 둥근 주먹, 안쪽에 엄지 혹 하나, 손바닥에 옅은 분홍
void palm(const glm::mat4& model, glm::vec3 grip, glm::vec3 arm) {
    const glm::vec3 delta = grip - arm;
    const glm::mat4 sleeve = glm::translate(model, glm::mix(arm, grip, 0.40f)) * orientTo(delta);
    oval(sleeve, glm::vec3(0), {0.17f, 0.15f, glm::length(delta) + 0.10f}, skin);
    const glm::mat4 fist = glm::translate(model, grip) * orientTo(delta);
    oval(fist, glm::vec3(0), {0.16f, 0.15f, 0.15f}, skin);
    oval(fist, {0, 0.06f, 0.015f}, {0.07f, 0.06f, 0.075f}, skin);          // orientTo 의 y 는 위쪽: 엄지 혹은 위, 분홍 바닥은 아래
    oval(fist, {0, -0.055f, 0.0f}, {0.08f, 0.04f, 0.08f}, blush);
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const float thrust = sinf(PI * jabPose / 0.22f), push = sinf(PI * shovePose / 0.36f);
    if (harvest > 0) {
        const float pull = sinf(PI * harvest / 0.55f);
        const glm::vec3 center(bx, -0.44f + by + pull * 0.19f, -0.57f);
        for (float side : {-1.0f, 1.0f})
            palm(invView, center + glm::vec3(side * 0.07f, 0, 0), glm::vec3(side * 0.39f, -0.65f, -0.27f));
        // 풀 한 포기 (Meshy): 흙덩이가 두 손 사이, 잎이 위로. 뽑을수록 살짝 흔들린다
        drawModel(asset("grass"), glm::translate(invView, center + glm::vec3(0, 0.11f, -0.02f)) *
            glm::rotate(glm::mat4(1), pull * 0.25f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1), glm::vec3(0.30f)), modelMaterial());
        return;
    }
    if (heal > HealDuration - 0.38f) {
        const glm::vec3 pouch(bx + 0.25f, by - 0.40f, -0.66f);
        palm(invView, pouch + glm::vec3(0.11f, -0.06f, 0), {0.48f, -0.55f, -0.36f});
        oval(invView, pouch, {0.24f, 0.23f, 0.18f}, amber);
        oval(invView, pouch + glm::vec3(0, 0.10f, 0), {0.14f, 0.05f, 0.10f}, trim);
        return;
    }
    const glm::mat4 model = glm::translate(invView, {bx + 0.10f, by - 0.38f + push * 0.08f,
        -0.84f - thrust * 0.34f - push * 0.22f}) * glm::rotate(glm::mat4(1),
        0.40f + thrust * 1.04f - push * 0.38f, glm::vec3(0, 1, 0));
    // 토벌봉 (Meshy): 메쉬는 +Z 끝이 흰 손잡이, -Z 끝이 갈래, 갈래는 X 로 벌어진다 → 코드 공간(손잡이 -X, 갈래 +X, 갈래는 Y)
    static const glm::mat4 poleFit = glm::translate(glm::mat4(1), {0.13f, 0, 0}) *
        glm::mat4(glm::vec4(0, 1, 0, 0), glm::vec4(0, 0, -1, 0), glm::vec4(-1, 0, 0, 0), glm::vec4(0, 0, 0, 1)) *
        glm::scale(glm::mat4(1), glm::vec3(1.28f));
    if (Model* m = asset("pole")) drawModel(m, model * poleFit, modelMaterial(glm::vec3(1.35f)));   // Meshy 색이 1인칭 조명에서 탁해 밝힌다
    else pole(model, pink);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 arm(invView * glm::vec4(side * 0.43f, -0.57f, -0.46f, 1));
        const glm::vec3 holding(model * glm::vec4(0.24f * side, -0.015f, 0.016f, 1));
        palm(glm::mat4(1), holding, arm);
    }
}

void drawWorld() {
    if (huntAge < 0) return;
    for (int i = 0; i < (int)companions.size(); ++i) {
        if (huntAge < ArrivalDelay[i]) continue;
        const auto& lane = lanes[i * 2];
        const Companion& ally = companions[i];
        const glm::vec3 path = lane.end - lane.start;
        const float progress = glm::smoothstep(ArrivalDelay[i], HuntLead, huntAge);
        const bool arriving = huntAge < HuntLead;
        // 휘두르기: 0~0.3 봉을 머리 위로 들며 뒤로 젖히고, 그 뒤 앞으로 숙이며 내려친다
        const float swing = arriving ? (progress > 0.8f ? (progress - 0.8f) / 0.2f : 0.0f) : 1.0f - ally.attackPose / 0.32f;
        const bool swinging = arriving ? progress > 0.8f : ally.attackPose > 0;
        const float windup = swinging ? (swing < 0.3f ? swing / 0.3f : 1.0f - glm::smoothstep(0.3f, 0.55f, swing)) : 0.0f;
        const float strike = swinging && swing >= 0.3f ? sinf(PI * glm::clamp((swing - 0.3f) / 0.7f, 0.0f, 1.0f)) : 0.0f;
        const float attack = strike;
        // 등장은 통 튀어 오르듯 커지고(뒤로 넘치는 이징), 퇴장은 쪼그라든다
        const float grow = glm::clamp((huntAge - ArrivalDelay[i]) / 0.30f, 0.0f, 1.0f) - 1.0f;
        const float scale = (1.0f + 2.7f * grow * grow * grow + 1.7f * grow * grow) *
            (1.0f - glm::smoothstep(HuntLead + AssistDuration - 0.24f, HuntLead + AssistDuration, huntAge));
        // 길을 따라 세 번 폴짝폴짝 뛰어 온다
        const float hopPhase = arriving ? fmodf(progress * 3.0f, 1.0f) : 0.0f;
        const float air = arriving ? sinf(PI * hopPhase) : fabsf(sinf(ally.gait));
        const glm::vec3 feet = arriving ? glm::mix(lane.start, lane.end, progress) - glm::vec3(0, 0.95f - 0.9f * air, 0) : ally.feet;
        const glm::vec3 heading = arriving ? path : ally.facing;
        const float gait = arriving ? progress * 22.0f : ally.gait;
        // 말랑한 몸: 떠 있으면 길쭉, 땅에 닿으면 납작 (부피는 그대로). 내려칠 때도 납작
        const float stretch = 1.0f + (arriving ? 0.16f : 0.07f) * (air * 2.0f - 1.0f) - 0.10f * strike + 0.05f * windup;
        const glm::vec3 squash(1.0f / sqrtf(stretch), stretch, 1.0f / sqrtf(stretch));
        const float lean = -0.22f * windup + 0.32f * strike;
        const glm::mat4 body = glm::translate(glm::mat4(1), feet + glm::vec3(0, (0.80f + (arriving ? 0.0f : 0.12f * air)) * scale, 0)) *
            glm::rotate(glm::mat4(1), atan2f(heading.x, heading.z), glm::vec3(0, 1, 0)) *
            glm::translate(glm::mat4(1), {0, -0.80f * scale, 0}) * glm::rotate(glm::mat4(1), lean, glm::vec3(1, 0, 0)) *
            glm::scale(glm::mat4(1), squash * std::max(0.01f, scale)) * glm::translate(glm::mat4(1), {0, 0.80f, 0});
        const Material& color = i == 0 ? blue : amber;
        const Material& coat = i == 0 ? cream : usagiFur;
        // 하치와레·우사기: 사용자가 준 원작 피규어 사진으로 만든 전신 (Meshy, 머리·귀·얼굴·팔다리가 한 덩어리, 얼굴 +Z, 키 1).
        // 발이 -0.80 에 닿고 머리 폭이 같아지게: 하치와레 1.15 배, 우사기(귀가 길어 머리가 작다) 1.45 배
        Model* shell = asset(i == 0 ? "hachi" : "usagi");
        const float fit = i == 0 ? 1.15f : 1.45f;
        if (shell) drawModel(shell, glm::translate(body, {0, -0.80f + 0.5f * fit, 0}) * glm::scale(glm::mat4(1), glm::vec3(fit)), modelMaterial());
        else {
            oval(body, {0, -0.32f, 0}, {0.78f, 0.65f, 0.54f}, coat);
            oval(body, {0, 0.04f, 0}, {0.85f, 0.72f, 0.63f}, coat);
            if (i == 0) oval(body, {0, 0.23f, 0}, {0.73f, 0.33f, 0.62f}, blue);
        }
        const bool wholeModel = shell != nullptr;
        for (float side : {-1.0f, 1.0f}) {
            if (!wholeModel) {
                oval(body, {side * 0.24f, i == 0 ? 0.35f : 0.51f, 0}, {0.20f, i == 0 ? 0.25f : 0.52f, 0.17f}, color);
                oval(body, {side * 0.25f, -0.68f, side * sinf(gait) * 0.11f}, {0.19f, 0.20f, 0.27f}, coat);
            }
            if (!shell) oval(body, {side * 0.15f, 0.06f, 0.30f}, {0.07f, 0.096f, 0.045f}, trim);
            oval(body, {side * 0.29f, -0.26f + windup * 0.45f, 0.41f + attack * 0.33f}, {0.15f, 0.16f, 0.19f}, coat);   // 봉을 쥔 손
        }
        const glm::mat4 weapon = glm::translate(body, {0, -0.25f + windup * 0.45f, 0.41f + attack * 0.33f}) *
            glm::rotate(glm::mat4(1), -attack * 0.84f, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1), windup * 1.1f, glm::vec3(0, 0, 1));
        pole(weapon, color);
    }
}

// 모양 번호 = FxKind. 스티커(별·하트·구름)는 진한 외곽선 + 흰 하이라이트, 빛은 흰 심 + 번짐 (HDR 이라 블룸이 받는다)
const char* FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
layout(location = 3) in float aMode;
uniform mat4 uVP;
out vec2 vUv; out vec4 vColor; flat out int vMode;
void main() { vUv = aUv; vColor = aColor; vMode = int(aMode + 0.5); gl_Position = uVP * vec4(aPos, 1.0); }
)";
const char* FX_FS = R"(#version 330 core
in vec2 vUv; in vec4 vColor; flat in int vMode;
out vec4 frag;
float fill(float d) { return clamp(0.5 - d / max(fwidth(d), 1e-4), 0.0, 1.0); }      // d < 0 이 안쪽
float dot2(vec2 v) { return dot(v, v); }
float heart(vec2 p) {          // iq 하트 거리
    p.x = abs(p.x);
    if (p.y + p.x > 1.0) return sqrt(dot2(p - vec2(0.25, 0.75))) - sqrt(2.0) / 4.0;
    return sqrt(min(dot2(p - vec2(0.0, 1.0)), dot2(p - 0.5 * max(p.x + p.y, 0.0)))) * sign(p.x - p.y);
}
void main() {
    vec2 c = vUv * 2.0 - 1.0;
    float r = length(c);
    vec3 hot = vec3(1.0, 0.97, 0.92) * max(1.0, max(vColor.r, max(vColor.g, vColor.b)));
    if (vMode == 0) {                                   // 둥근 빛
        float core = exp(-r * r * 12.0), halo = exp(-r * r * 3.0) * 0.5;
        frag = vec4(mix(vColor.rgb, hot, core), vColor.a * min(1.0, core + halo));
    } else if (vMode == 3) {                            // 반짝 십자
        float s = exp(-abs(c.x) * 22.0) * exp(-abs(c.y) * 2.6) + exp(-abs(c.y) * 22.0) * exp(-abs(c.x) * 2.6);
        float core = exp(-r * r * 25.0);
        frag = vec4(mix(vColor.rgb, hot, core), vColor.a * min(1.0, s * smoothstep(1.0, 0.5, r) + core));
    } else if (vMode == 4) {                            // 고리
        frag = vec4(mix(vColor.rgb, hot, 0.25), vColor.a * exp(-pow((r - 0.85) * 11.0, 2.0)));
    } else if (vMode == 6) {                            // 휘두른 호: 위쪽 반원 띠, 앞(+x)이 가장 진하다
        float t = atan(c.y, c.x) / 3.14159;             // 0 앞 → 1 뒤
        float band = smoothstep(0.55, 0.72, r) * smoothstep(1.0, 0.86, r) * step(0.0, c.y);
        float edge = exp(-pow((r - 0.88) * 14.0, 2.0));
        frag = vec4(mix(vColor.rgb, hot, edge), vColor.a * band * pow(1.0 - t, 1.3));
    } else {                                            // 스티커: 1 별, 2 하트, 5 뭉게구름
        float d;
        if (vMode == 1) {
            float a = atan(c.x, c.y);
            d = r - mix(0.46, 0.95, pow(0.5 + 0.5 * cos(5.0 * a), 1.7));
        } else if (vMode == 2) {
            d = heart(vec2(c.x * 0.62, (c.y + 0.95) * 0.56)) / 0.56;
        } else {
            d = min(min(length(c - vec2(-0.38, -0.18)) - 0.46, length(c - vec2(0.38, -0.18)) - 0.46),
                min(length(c - vec2(0.0, 0.22)) - 0.56, length(c - vec2(0.0, -0.32)) - 0.48));
        }
        float body = fill(d), inner = fill(d + 0.13);
        float shine = exp(-dot2(c - vec2(-0.28, 0.32)) * 30.0);
        vec3 col = mix(vColor.rgb * 0.42, vColor.rgb * (0.92 + 0.12 * c.y), inner);
        col = mix(col, vec3(1.0), shine * inner * 0.75);
        frag = vec4(col, vColor.a * body);
    }
}
)";
struct FxVert { glm::vec3 pos; glm::vec2 uv; glm::vec4 color; float mode; };
std::vector<FxVert> glowVerts, stickerVerts;
struct FxGpu { bool tried = false; GLuint prog = 0, vao = 0, vbo = 0; GLint vp = -1; } fxGpu;

bool fxReady() {
    if (fxGpu.tried) return fxGpu.prog != 0;
    fxGpu.tried = true;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, FX_VS, "chiikawa fx vs");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, FX_FS, "chiikawa fx fs");
    const GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { std::cerr << "[chiikawa] 이펙트 셰이더 링크 실패\n"; glDeleteProgram(prog); return false; }
    fxGpu.prog = prog;
    fxGpu.vp = glGetUniformLocation(prog, "uVP");
    glGenVertexArrays(1, &fxGpu.vao);
    glGenBuffers(1, &fxGpu.vbo);
    glBindVertexArray(fxGpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, fxGpu.vbo);
    const GLsizei stride = sizeof(FxVert);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, pos));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, uv));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, color));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, mode));
    for (GLuint i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
    glBindVertexArray(0);
    return true;
}

void quad(std::vector<FxVert>& out, glm::vec3 c, glm::vec3 ax, glm::vec3 ay, glm::vec4 color, int mode) {
    const FxVert a{c - ax - ay, {0, 0}, color, (float)mode}, b{c + ax - ay, {1, 0}, color, (float)mode},
        d{c + ax + ay, {1, 1}, color, (float)mode}, e{c - ax + ay, {0, 1}, color, (float)mode};
    out.insert(out.end(), {a, b, d, a, d, e});
}

void buildEffects() {
    glowVerts.clear();
    stickerVerts.clear();
    const glm::vec3 eye = eyePosition();
    const glm::mat4 cam = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
    const glm::vec3 camRight(cam[0]), camUp(cam[1]);
    for (const Particle& p : particles) {
        const float t = p.age / p.life;
        const float fade = 1.0f - glm::smoothstep(0.65f, 1.0f, t);
        if (p.kind == F_RING) {             // 고리는 빠르게 퍼지며 옅어진다. normal 이 0 이면 화면을 본다
            const float radius = p.size * (0.2f + 0.8f * (1.0f - powf(1.0f - t, 3.0f)));
            glm::vec3 x = camRight, y = camUp;
            if (glm::length(p.normal) > 0.01f) {
                const glm::vec3 n = glm::normalize(p.normal);
                x = glm::normalize(glm::cross(n, fabsf(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
                y = glm::cross(n, x);
            }
            quad(glowVerts, p.pos, x * radius, y * radius, glm::vec4(glm::vec3(p.color), p.color.a * powf(1.0f - t, 1.5f)), F_RING);
        } else if (p.kind == F_ARC) {       // 몸 옆 세로면: x 앞, y 위
            const glm::vec3 fwd = glm::cross(glm::vec3(0, 1, 0), p.normal);
            quad(glowVerts, p.pos, fwd * p.size, glm::vec3(0, 1, 0) * p.size, glm::vec4(glm::vec3(p.color), (1.0f - t) * (1.0f - t)), F_ARC);
        } else {
            // 스티커는 톡 커졌다가 끝에 쏙 줄어든다, 빛은 서서히 부푼다
            const bool sticker = p.kind == F_STAR || p.kind == F_HEART || p.kind == F_PUFF;
            const float pop = sticker ? std::min(1.0f, t * 7.0f) * (1.0f - glm::smoothstep(0.6f, 1.0f, t) * (p.kind == F_PUFF ? 0.4f : 1.0f))
                                      : 1.0f;
            const float size = p.size * pop * (1.0f + p.grow * t);
            const float spin = p.kind == F_HEART ? 0.25f * sinf(p.angle) : p.angle;     // 하트는 살랑살랑만
            const glm::vec3 x = (camRight * cosf(spin) + camUp * sinf(spin)) * size, y = (camUp * cosf(spin) - camRight * sinf(spin)) * size;
            quad(sticker ? stickerVerts : glowVerts, p.pos, x, y, glm::vec4(glm::vec3(p.color), p.color.a * (sticker && p.kind != F_PUFF ? 1.0f : fade)), p.kind);
        }
    }
}

void drawFx(const std::vector<FxVert>& verts) {
    if (verts.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, fxGpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(FxVert), verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
}

void drawEffects() {
    if (shadowPass || particles.empty() || !fxReady()) return;
    buildEffects();
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(fxGpu.prog);
    glUniformMatrix4fv(fxGpu.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
    glBindVertexArray(fxGpu.vao);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawFx(stickerVerts);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);          // render.cpp 가 넘겨준 가산 상태로 끝낸다
    drawFx(glowVerts);
    glBindVertexArray(0);
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
}

float enemyTime(glm::vec3) { return hitStop > 0 ? 0.1f : 1.0f; }
float cameraPitch() { return kick * sinf((float)globalTime * 90.0f); }

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 420.0f;
    drawCooldownRow(b, w, ui, 30, "[RMB] SHOVE", shoveReady);
    drawCooldownRow(b, w, ui, 44, "[Q] GROUP HUNT", huntReady);
    drawCooldownRow(b, w, ui, 58, "[E] HARVEST", healReady);
    drawCooldownRow(b, w, ui, 72, "[SHIFT] HOP", hopReady, player.onGround ? " READY" : " LAND FIRST");
    if (heal <= 0) return;
    const float left = w * 0.5f - 56, y = h * 0.35f;
    b.rect(left, y, 112, 4, glm::vec4(0.12f, 0.23f, 0.13f, 0.75f));
    b.rect(left, y, 112 * (1.0f - heal / HealDuration), 4, glm::vec4(0.46f, 0.95f, 0.51f, 0.90f));
}

void test() {
    const auto check = [](bool ok, const char* name) {
        std::cout << "[test] chiikawa " << name << (ok ? " ok\n" : " FAIL\n");
    };
    reset();
    boxes.clear(); enemies.clear(); bullets.clear();
    const bool solidFloor = faceSolid[3];
    faceSolid[3] = true;
    player = Player{};
    player.onGround = true;
    player.hp = stats.maxHp;
    debugGiveItem(11);
    check(std::find(std::begin(invSlots), std::end(invSlots), 11) != std::end(invSlots), "eight-slot debug grant");
    equipItem(11);
    testFrame("shot_ability_12_hand.ppm");
    testTarget({0, 0, -2.0f}, 2.0f);
    testTarget({1.6f, 0, -2.7f}, 2.0f);
    testTarget({0, 0, -13.8f}, 2.0f);
    testTarget({0, 0, -14.2f}, 2.0f);
    testTarget({-1.8f, 0, -10.0f}, 2.0f);
    boxes.push_back({{-1.55f, 1.0f, -8.5f}, {0.9f, 2.0f, 1.0f}, M_CRATE, true});
    abilityKey(AK_LMB, true);
    check(enemies[0].hp < 2.0f && enemies[1].hp == 2.0f, "quick jab");
    abilityKey(AK_RMB, true);
    check(enemies[0].pos.z < -4.0f && enemies[1].pos.z < -4.5f && enemies[2].pos.z < -15.0f &&
        enemies[3].hp == 2.0f && enemies[4].hp == 2.0f, "fourteen meter shove stops at walls and range limit");
    enemies.clear();
    boxes.clear();
    abilityUpdate(2.61f);
    testTarget({0, 2.0f, -2.0f});
    testTarget({0, 2.3f, -6.0f});
    abilityKey(AK_LMB, true);
    abilityKey(AK_RMB, true);
    check(enemies[0].hp < 9.0f && enemies[1].hp < 10.0f, "jab and shove hit enemies above the player in range");
    enemies.clear();
    boxes.clear();
    testTarget({-2.8f, 0, -4.5f}); testTarget({0, 0, -7.0f}); testTarget({2.8f, 0, -4.5f});
    testTarget({0, 4, -5.0f});
    abilityKey(AK_Q, true);
    abilityUpdate(0.34f);
    const bool staged = huntAge >= ArrivalDelay[0] && huntAge < ArrivalDelay[1] && enemies[1].hp == 10.0f;
    abilityUpdate(0.68f);
    testFrame("shot_ability_12_hunt.ppm");
    abilityUpdate(0.34f);
    check(staged && enemies[0].hp < 10 && fabsf(enemies[1].hp - 8.15f) < 0.001f && enemies[2].hp < 10 &&
        enemies[3].hp == 10, "three converging lanes and one hit per enemy");
    enemies.clear();
    const glm::vec3 leftStart = companions[0].feet, rightStart = companions[1].feet;
    testTarget(leftStart + glm::vec3(-3.0f, 0, 0));
    testTarget(rightStart + glm::vec3(3.0f, 0, 0));
    for (int i = 0; i < 15; ++i) abilityUpdate(0.1f);
    check(companions[0].feet.x < leftStart.x - 1.0f && companions[1].feet.x > rightStart.x + 1.0f &&
        enemies[0].hp < 9.4f && enemies[1].hp < 9.4f, "both companions chase and strike more than once");
    testFrame("shot_ability_12_assist.ppm");
    abilityUpdate(HuntLead + AssistDuration - huntAge - 0.08f);
    const bool stillHere = huntAge >= HuntLead;
    abilityUpdate(0.09f);
    const float remainingHp = enemies[0].hp;
    abilityUpdate(0.85f);
    check(stillHere && huntAge < 0.0f && enemies[0].hp == remainingHp, "companions leave after eight seconds of combat");
    player.hp = stats.maxHp - 1;
    abilityKey(AK_E, true);
    abilityUpdate(0.8f);
    const bool pending = player.hp == stats.maxHp - 1 && heal > 0;
    abilityUpdate(2.8f);
    check(pending && player.hp == stats.maxHp, "harvest regenerates one health");
    abilityKey(AK_SHIFT, true);
    check(player.vel.z > 8.0f && player.vel.y > 0 && !player.onGround, "default backward hop");
    revertTransform();
    faceSolid[3] = solidFloor;
}

} // namespace

REGISTER_ABILITY([] {
    AbilityDef d;
    d.id = 12;
    d.name = "CHIIKAWA";
    d.help = "LMB JAB  RMB SHOVE  Q GROUP HUNT\nE HARVEST  SHIFT HOP";
    d.ready = true;
    d.lmb = jab; d.rmb = shove; d.q = hunt; d.e = startHarvest; d.shift = hop;
    d.equip = [] { playSound("chiikawa/vo_equip"); };      // "なになに?"
    d.update = tick; d.reset = reset; d.unequip = clearRoom; d.enterRoom = clearRoom;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.drawEffects = drawEffects; d.test = test;
    d.enemyTimeAt = enemyTime; d.cameraPitchOffset = cameraPitch;
    return d;
}());
