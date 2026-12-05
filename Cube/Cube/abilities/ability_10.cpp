#include "cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"
#include <deque>
#include <map>

namespace {
constexpr float CHARGE_TIME = 0.32f;
constexpr float FLIGHT_TIME = 6.0f;
constexpr float STAG_SPEED = 32.0f;
constexpr float STAG_WAVE_RADIUS = 4.0f;
constexpr float STAG_WAVE_TIME = 0.46f;
constexpr float PRECISION_SPEED = 48.0f;
constexpr float PRECISION_LAUNCH_TIME = 0.045f;
constexpr float STAG_SEARCH_RADIUS = 24.0f;
constexpr float STAG_DURATION = 3.6f;
constexpr float STAG_FADE_TIME = 0.65f;
constexpr float GUARD_TIME = 7.0f;
constexpr float GUARD_RADIUS = 15.0f;
constexpr float PRECISION_RANGE = 105.0f;

const Material oak{{0.52f, 0.32f, 0.17f}, 0.30f, 32.0f, 0.0f, PAT_BRUSHED};    // 호랑가시나무 지팡이 (모델은 색 없이 모양만)
const Material red{{1.0f, 0.22f, 0.095f}, 0.0f, 8.0f, 2.3f, PAT_PLAIN};
const Material silver{{0.71f, 0.90f, 1.0f}, 0.10f, 16.0f, 2.1f, PAT_PLAIN};
const Material blue{{0.20f, 0.58f, 1.0f}, 0.0f, 8.0f, 1.1f, PAT_PLAIN};

struct Bolt {
    glm::vec3 pos, direction;
    float remaining;
    bool charged = false;
    float age = 0.0f;
    std::deque<glm::vec3> trail{};
    float damageScale = 1.0f;
};
std::vector<Bolt> bolts;
struct StagWave { glm::vec3 center; float time; };
std::vector<StagWave> stagWaves;
bool charging = false, stagBlocked = true;
unsigned stagSerial = 0;
float charge = 0.0f, kick = 0.0f;
float flight = 0.0f, descent = 0.0f, guard = 0.0f;
float stagTime = 0.0f, stagDuration = STAG_DURATION;
float shotReady = 0.0f, precisionReady = 0.0f, stagReady = 0.0f, guardReady = 0.0f, flightReady = 0.0f;
glm::vec3 stagDir{}, stagPosition{}, stagLaunchDir{};
struct ShieldHit { glm::vec3 pos; float life; };
constexpr float SHIELD_HIT_TIME = 0.55f;
std::vector<ShieldHit> shieldHits;      // 방패 물결 (최근 4개)
int windLoop = 0;                       // 비행 바람 소리
// 1인칭 오른팔: 팔뚝이 지팡이 축에서 오른쪽 아래로 꺾이는 양, 주먹 손등을 위로 돌리는 각 (--viewshot 10 으로 맞춤)
const glm::vec3 ARM_BEND(0.0f);   // 모델 주먹은 막대를 팔뚝과 나란히 쥔다: 꺾으면 지팡이가 주먹 옆으로 샌다
constexpr float HAND_ROLL = 1.32f;   // 클수록 보는 쪽에서 반시계

constexpr float WAND_LENGTH = 0.40f, WAND_BACK = 0.05f;

struct WandHand {
    glm::vec3 grip, direction;
    glm::vec3 tip() const { return grip + direction * (WAND_LENGTH - WAND_BACK); }
};

WandHand wandHand(float aim) {
    const glm::vec3 grip = glm::mix(glm::vec3(0.25f, -0.21f, -0.50f), glm::vec3(0.23f, -0.18f, -0.55f), aim);
    const float lift = kick * 0.65f + (guard > 0.0f ? 0.19f * glm::smoothstep(0.0f, 0.35f, guard) : 0.0f);
    const glm::vec3 direction = glm::normalize(glm::mix(glm::vec3(-0.10f, 0.80f, -0.60f),
        glm::vec3(-0.12f, 0.20f, -0.97f), aim) + glm::vec3(0, lift, 0));
    return {grip, direction};
}

glm::vec3 wandShotOrigin(glm::vec3 eye, glm::vec3 forward) {
    const glm::vec3 right(cosf(player.yaw), 0, sinf(player.yaw));
    const glm::vec3 up = glm::vec3(0, cosf(player.camRoll), 0) + right * sinf(player.camRoll);
    glm::vec3 offset = wandHand(0.0f).tip();
    if (player.onGround)
        offset += glm::vec3(cosf(player.bobPhase), fabsf(sinf(player.bobPhase)), 0) * (0.012f * 0.55f);
    glm::vec3 worldOffset = glm::mat3(glm::inverse(glm::lookAt(eye, eye + forward, up))) * offset;
    if (rotAnimActive) {
        const float t = glm::smoothstep(0.0f, 1.0f, glm::clamp(rotAnimT, 0.0f, 1.0f));
        worldOffset = glm::conjugate(glm::slerp(rotAnimFrom, glm::quat(1, 0, 0, 0), t)) * worldOffset;
    }
    return eye + worldOffset;
}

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

const Enemy* spellTarget(glm::vec3 from, glm::vec3 direction, float range) {
    const Enemy* target = nullptr;
    float best = 0.60f;
    for (const auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.53f, 0);
        const glm::vec3 delta = center - from;
        const float distance = glm::length(delta);
        if (distance < 0.01f || distance > range) continue;
        const float alignment = glm::dot(delta / distance, direction);
        if (alignment > best && !segmentBlocked(from, center)) {
            best = alignment;
            target = &enemy;
        }
    }
    return target;
}

const Enemy* stagTarget(glm::vec3 from) {
    const Enemy* target = nullptr;
    float nearest = STAG_SEARCH_RADIUS;
    for (const auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.patronusHit == stagSerial) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.53f, 0);
        const glm::vec3 delta = center - from;
        const float distance = glm::length(delta);
        if (distance < 0.01f || distance >= nearest ||
            glm::dot(delta, stagLaunchDir) < 0.0f || segmentBlocked(from, center)) continue;
        nearest = distance;
        target = &enemy;
    }
    return target;
}

void stupefy() {
    if (charging || globalTime < shotReady) return;
    shotReady = globalTime + 0.23f;
    kick = 0.15f;
    const glm::vec3 eye = eyePosition(), direction = forwardDir();
    const glm::vec3 start = clipToWall(eye, wandShotOrigin(eye, direction));
    const glm::vec3 aim = clipToWall(eye, eye + direction * 55.0f);
    const glm::vec3 travel = aim - start;
    if (glm::dot(travel, direction) > 0.01f) {
        const glm::vec3 shot = glm::normalize(travel);
        bolts.push_back({start, shot, 55.0f});
        if (hasSpecialAugment(SpecialAugment::TwinShot))
            bolts.push_back({start, twinShotDirection(shot), 55.0f, false, 0.0f, {}, 0.5f});
    }
    playSound("harry/cast", 0.45f, 1.25f + 0.1f * frand(0.0f, 1.0f));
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
    if (charge < specialPrep(CHARGE_TIME)) return;
    precisionReady = globalTime + specialCooldown(2.3f);
    kick = 0.25f;
    playSound("harry/cast", 0.95f);
    playSound("harry/voice_stupefy", 0.85f);   // 외침 (두 녹음 중 무작위)
    const glm::vec3 eye = eyePosition(), dir = forwardDir();
    const glm::vec3 start = clipToWall(eye, muzzle());
    const glm::vec3 direction = glm::normalize(eye + dir * PRECISION_RANGE - start);
    bolts.push_back({start, direction, PRECISION_RANGE, true});
    if (hasSpecialAugment(SpecialAugment::TwinShot))
        bolts.push_back({start, twinShotDirection(direction), PRECISION_RANGE, true, 0.0f, {}, 0.5f});
    spawnSparks(start, {1.0f, 0.41f, 0.13f}, 22, 5.2f);
}

void patronus() {
    if (globalTime < stagReady || charging) return;
    stagReady = globalTime + specialCooldown(12.0f);
    kick = 0.25f;
    stagLaunchDir = stagDir = forwardDir();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 spawn = clipToWall(eye, eye + stagDir * 1.4f);
    stagPosition = spawn;
    stagBlocked = glm::distance(eye, spawn) < 1.399f;
    stagDuration = specialDuration(STAG_DURATION);
    stagTime = stagBlocked ? stagDuration : 0.0f;
    ++stagSerial;
    spawnSparks(stagPosition, silver.color, 16, 3.1f);
    stagWaves.push_back({player.pos + glm::vec3(stagDir.x, 0, stagDir.z) * 1.4f + glm::vec3(0, ENEMY_H * 0.5f, 0), STAG_WAVE_TIME});   // 불러낼 때 발밑 고리
    playSound("harry/patronus", 0.9f);
    playSound("harry/voice_patronum", 0.9f);
}

void protego() {
    if (guard > 0.0f || globalTime < guardReady) return;
    guardReady = globalTime + specialCooldown(6.0f);
    guard = GUARD_TIME;
    playSound("harry/protego", 0.9f);
    playSound("harry/voice_protego", 0.85f);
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
    spawnSparks(hit, blue.color, 12, 3.3f);
    playSoundAt("harry/block", hit, 0.8f, 0.9f + 0.2f * frand(0.0f, 1.0f));
    if (shieldHits.size() >= 4) shieldHits.erase(shieldHits.begin());
    shieldHits.push_back({hit, SHIELD_HIT_TIME});
    return t;
}

void advanceStag(float dt) {
    const float previous = stagTime;
    stagTime = std::min(stagDuration + STAG_FADE_TIME, stagTime + dt);
    if (stagBlocked || stagTime <= previous) return;
    const glm::vec3 from = stagPosition;
    if (previous < stagDuration) {
        glm::vec3 desired = stagLaunchDir;
        if (const Enemy* target = stagTarget(from)) {
            const glm::vec3 delta = target->pos + glm::vec3(0, ENEMY_H * 0.53f, 0) - from;
            desired = glm::normalize(delta);
        }
        stagDir = glm::normalize(glm::mix(stagDir, desired, std::min(1.0f, dt * 10.0f)));
    }
    const float step = (stagTime - previous) * STAG_SPEED;
    constexpr float headClearance = 1.15f;
    float wall;
    const glm::vec3 probe = from + stagDir * (step + headClearance);
    stagBlocked = segmentBlocked(from, probe, &wall);
    const float travel = stagBlocked ? std::max(0.0f, wall * (step + headClearance) - headClearance) : step;
    if (stagBlocked) {
        // Start the fade at contact and count only the part of this frame after that contact.
        const float contactTime = previous + travel / STAG_SPEED;
        stagTime = std::min(stagDuration + STAG_FADE_TIME,
            std::max(stagDuration, contactTime) + std::max(0.0f, stagTime - contactTime));
    }
    stagPosition += stagDir * travel;
    // During the timed fade the stag continues moving visually after its attack window.
    const float damageTravel = std::min(travel, std::max(0.0f, stagDuration - previous) * STAG_SPEED);
    if (damageTravel <= 0.0f) return;
    const glm::vec3 end = from + stagDir * damageTravel;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.patronusHit == stagSerial ||
            !segHitsCylinder(from, end, enemy.pos, ENEMY_R + 1.1f, ENEMY_H) ||
            segmentBlocked(from, enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0))) continue;
        enemy.patronusHit = stagSerial;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        stagWaves.push_back({center, STAG_WAVE_TIME});
        damageEnemy(enemy, 2.3f, stagDir);
        for (auto& nearby : enemies) {
            if (&nearby == &enemy || !nearby.alive || nearby.spawnT < 0.5f) continue;
            const glm::vec3 point = nearby.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
            const glm::vec3 delta = point - center;
            const float distance = glm::length(delta);
            if (distance <= specialRadius(STAG_WAVE_RADIUS) && !segmentBlocked(center, point))
                damageEnemy(nearby, 1.0f, distance > 0.001f ? delta / distance : stagDir);
        }
    }
}


void endFlight() {
    if (windLoop) stopSound(windLoop);
    windLoop = 0;
    flight = 0.0f;
    descent = 0.85f;
    flightReady = globalTime + specialCooldown(5.0f);
}

void toggleFlight() {
    if (flight > 0.0f) { endFlight(); return; }
    if (globalTime < flightReady) return;
    releaseGrapple();
    flight = FLIGHT_TIME;
    descent = 0.0f;
    player.onGround = false;
    player.vel.y = 4.0f;
    playSound("harry/broom", 0.8f);   // 박차고 오르는 휙
    windLoop = loopSound("harry/wind", 0.45f);
}

void applyFlight(float dt, glm::vec3 wish, glm::vec3& velocity) {
    if (flight <= 0.0f) {
        if (descent > 0.0f) velocity.y = std::max(velocity.y, -4.0f);
        return;
    }
    const float vertical = static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS) -
        static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS);
    const float speed = specialTravel(charging ? 9.0f : 19.0f);
    glm::vec3 target = glm::length(wish) > 0.01f ? glm::normalize(wish) * speed : glm::vec3(0);
    target.y = vertical * 9.0f;
    velocity = glm::mix(velocity, target, std::min(1.0f, 9.0f * dt));
}

void update(float dt) {
    if (charging) charge = std::min(specialPrep(CHARGE_TIME), charge + dt);
    guard = std::max(0.0f, guard - dt);
    kick = std::max(0.0f, kick - dt);
    descent = std::max(0.0f, descent - dt);
    for (auto& wave : stagWaves) wave.time -= dt;
    for (auto& hit : shieldHits) hit.life -= dt;
    std::erase_if(shieldHits, [](const ShieldHit& hit) { return hit.life <= 0.0f; });
    // 달리는 패트로누스 뒤로 은빛 가루
    if (!stagBlocked && stagTime < stagDuration && frand(0.0f, 1.0f) < dt * 40.0f)
        spawnSparks(stagPosition + glm::vec3(frand(-0.4f, 0.4f), frand(-0.6f, 0.6f), 0), silver.color, 2, 1.2f);
    std::erase_if(stagWaves, [](const StagWave& wave) { return wave.time <= 0.0f; });
    for (float remaining = dt; remaining > 0.0f && stagTime < stagDuration + STAG_FADE_TIME;) {
        const float step = std::min(remaining, 1.0f / 60.0f);
        advanceStag(step);
        remaining -= step;
    }
    if (flight > 0.0f) {
        if (flight <= dt) endFlight();
        else flight -= dt;
    }
    for (auto& bolt : bolts) {
        for (float remaining = dt; remaining > 0.0f && bolt.remaining > 0.0f;) {
            const float step = bolt.charged ? std::min(remaining, 1.0f / 90.0f) : remaining;
            remaining -= step;
            bolt.age += step;
            if (bolt.charged) {
                if (bolt.age >= PRECISION_LAUNCH_TIME) {
                    if (const Enemy* target = spellTarget(bolt.pos, bolt.direction, bolt.remaining)) {
                        const glm::vec3 delta = target->pos + glm::vec3(0, ENEMY_H * 0.53f, 0) - bolt.pos;
                        bolt.direction = glm::normalize(glm::mix(bolt.direction, glm::normalize(delta), step * 7.0f));
                    }
                }
                if (bolt.trail.empty() || glm::distance(bolt.trail.back(), bolt.pos) >= 0.45f) {
                    bolt.trail.push_back(bolt.pos);
                    if (bolt.trail.size() > 16) bolt.trail.pop_front();
                }
            }
            const float distance = std::min((bolt.charged ? PRECISION_SPEED : 78.0f) * step, bolt.remaining);
            const glm::vec3 intended = bolt.pos + bolt.direction * distance;
            const glm::vec3 end = clipToWall(bolt.pos, intended);
            if (Enemy* enemy = firstHit(bolt.pos, end)) {
                const glm::vec3 center = enemy->pos + glm::vec3(0, ENEMY_H * 0.53f, 0);
                spawnSparks(center, red.color, bolt.charged ? 26 : 8, bolt.charged ? 5.5f : 2.8f);
                playSoundAt("harry/hit", center, bolt.charged ? 0.9f : 0.6f, bolt.charged ? 0.85f : 1.1f);
                if (bolt.charged) {
                    enemy->aimT = 0.0f;
                    enemy->shootCd = std::max(enemy->shootCd, 1.4f);
                }
                damageEnemy(*enemy, (bolt.charged ? 1.6f : 0.6f) * bolt.damageScale, bolt.direction);
                bolt.remaining = 0.0f;
            } else {
                bolt.pos = end;
                bolt.remaining = glm::distance(end, intended) > 0.001f ? 0.0f : bolt.remaining - distance;
            }
        }
    }
    std::erase_if(bolts, [](const Bolt& bolt) { return bolt.remaining <= 0.0f; });
}

void clearActive() {
    if (flight > 0.0f) endFlight();
    charging = false;
    charge = kick = guard = descent = 0.0f;
    stagTime = stagDuration + STAG_FADE_TIME;
    stagBlocked = true;
    bolts.clear();
    stagWaves.clear();
    shieldHits.clear();
}

void reset() {
    clearActive();
    shotReady = precisionReady = stagReady = guardReady = flightReady = 0.0f;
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
uniform float uTime, uAlpha, uPulse;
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
        frag = vec4(c, uAlpha * (0.45 + 0.55 * rim));
    } else if (uMode == 1) {
        // 프로테고: 프레넬 테두리 + 구 위 육각 비늘 + 맞은 자리에서 퍼지는 물결
        vec3 d = normalize(vWorld - uCenter);
        vec2 s = vec2(atan(d.z, d.x) * 6.0, asin(clamp(d.y, -1.0, 1.0)) * 7.0);
        vec2 r = vec2(1.0, 1.732), h = r * 0.5;
        vec2 a = mod(s, r) - h, b = mod(s - h, r) - h;
        vec2 g = dot(a, a) < dot(b, b) ? a : b;
        float cell = smoothstep(0.40, 0.49, hexDist(g));
        float shimmer = noise(d * 5.0 + vec3(uTime * 0.8));
        float ripple = 0.0;
        for (int i = 0; i < 4; ++i) {
            if (uHits[i].w <= 0.0) continue;
            float dist = distance(vWorld, uHits[i].xyz), age = 1.0 - uHits[i].w;
            ripple += (exp(-pow((dist - age * 8.0) * 1.3, 2.0)) + exp(-dist * 0.9) * 0.7) * uHits[i].w;
        }
        float glow = 0.06 + 1.0 * pow(rim, 3.0) + cell * (0.22 + 0.4 * shimmer) + ripple * 1.8 + uPulse * (0.5 + cell);
        frag = vec4(mix(uColor, uEdge, clamp(ripple + rim * 0.4, 0.0, 1.0)) * glow, uAlpha);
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
    GLint model = -1, vp = -1, mode = -1, eye = -1, color = -1, edge = -1, center = -1, time = -1, alpha = -1, hits = -1, pulse = -1;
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
    fx.time = loc("uTime"); fx.alpha = loc("uAlpha"); fx.hits = loc("uHits"); fx.pulse = loc("uPulse");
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
void spellFlame(glm::vec3 from, glm::vec3 dir, float length, float width, float strength) {
    if (length <= 0.001f || strength <= 0.001f) return;
    const glm::mat4 axis = glm::translate(glm::mat4(1), from + dir * length * 0.5f) * orientTo(dir);
    fxLook(2, {1.0f, 0.55f, 0.18f}, {0.95f, 0.13f, 0.04f}, 0.6f * strength);
    fxDraw(sphereMesh(12, 20), axis * glm::scale(glm::mat4(1), {width, width, length}));
    fxLook(2, {1.0f, 0.85f, 0.5f}, {1.0f, 0.45f, 0.12f}, 0.85f * strength);
    fxDraw(sphereMesh(12, 20), axis * glm::scale(glm::mat4(1), {width * 0.4f, width * 0.4f, length * 0.7f}) * glm::translate(glm::mat4(1), {0, 0, -0.2f}));
}

// 충전 중 지팡이 끝을 나선으로 돌며 앞으로 흘러가는 작은 불씨 (불꽃 셰이더)
void chargeEmbers(glm::vec3 tip, glm::vec3 dir, float strength) {
    const glm::mat4 axis = glm::translate(glm::mat4(1), tip) * orientTo(dir);
    fxLook(2, {1.0f, 0.9f, 0.6f}, {1.0f, 0.4f, 0.1f}, strength);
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

void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 view = glm::translate(invView, {bx * 0.55f, by * 0.55f, 0});
    const Material robe = modelMaterial();
    if (flight > 0.0f) {
        // 빗자루: 자루 앞 끝이 화면 아래 가운데, 솔은 몸 뒤. 왼손이 자루를 쥔다
        const glm::vec3 rear(0.0f, -0.60f, 0.0f), front(0.0f, -0.30f, -4.2f);
        drawModel(part("broom"), view * glm::translate(glm::mat4(1), front) * orientTo(glm::normalize(rear - front))
            * glm::scale(glm::mat4(1), glm::vec3(2.0f, 2.0f, 6.4f)), modelMaterial(glm::vec3(2.4f, 2.1f, 1.8f)));   // 자루를 앞으로 길게, 원본 마호가니가 어두워 밝힘
        drawModel(part("arm_r"), view * armPose(glm::mix(rear, front, 0.27f), glm::normalize(front - rear) + glm::vec3(0.55f, 0.1f, 0.25f), HAND_ROLL, -1.0f), robe);
    }
    const float aim = charging ? glm::smoothstep(0.0f, specialPrep(CHARGE_TIME), charge) : 0.0f;
    const WandHand hand = wandHand(aim);
    const glm::vec3 grip = hand.grip, dir = hand.direction;
    const glm::vec3 reach = glm::normalize(dir + ARM_BEND);
    drawModel(part("arm_r"), view * armPose(grip, reach, HAND_ROLL, 1.0f), robe);
    drawModel(part("wand"), view * wandPose(grip - dir * WAND_BACK, dir, WAND_LENGTH), oak);
    if (!fxReady()) return;
    const glm::vec3 tip = glm::vec3(view * glm::vec4(hand.tip(), 1.0f));
    const glm::vec3 worldDir = glm::normalize(glm::mat3(view) * dir);
    FxScope scope(glm::vec3(invView[3]), true);
    if (charging) {
        const float flame = 0.38f + aim * 0.62f;
        const float flicker = 1.0f + 0.12f * sinf(globalTime * 37.0f);
        spellFlame(tip - worldDir * 0.015f, worldDir, (0.06f + flame * 0.16f) * flicker, 0.035f + flame * 0.03f, flame);
        chargeEmbers(tip, worldDir, 0.4f + aim * 0.6f);
    } else if (kick > 0.0f) {
        spellFlame(tip - worldDir * 0.015f, worldDir, 0.1f, 0.045f, kick / 0.15f);
    }
}

// 반투명 패스: 주문 불꽃·궤적, 패트로누스, 방패 (자기 셰이더, 가산)
void drawEffects() {
    if (!fxReady()) return;
    FxScope scope(eyePosition(), false);
    for (const auto& bolt : bolts) {
        const float head = bolt.charged ? 0.7f : std::min(0.7f, bolt.age * 78.0f);
        spellFlame(bolt.pos - bolt.direction * head, bolt.direction, head, bolt.charged ? 0.36f : 0.24f, 1.0f);
        if (!bolt.charged) {
            const float tailStart = std::min(3.2f, bolt.age * 78.0f);
            spellFlame(bolt.pos - bolt.direction * tailStart, bolt.direction, tailStart - 0.5f, 0.07f, 0.55f);
            continue;
        }
        for (size_t i = 0; i < bolt.trail.size(); ++i) {
            const glm::vec3 next = i + 1 < bolt.trail.size() ? bolt.trail[i + 1] : bolt.pos;
            const glm::vec3 delta = next - bolt.trail[i];
            const float length = glm::length(delta);
            const float strength = float(i + 1) / float(bolt.trail.size());
            if (length > 0.001f)
                spellFlame(bolt.trail[i], delta / length, length, 0.20f * strength, strength);
        }
    }
    // 패트로누스 충격파: 바닥의 얇은 빛 고리 + 조금 늦게 퍼지는 허리 높이 고리
    for (const auto& wave : stagWaves) {
        const float fade = wave.time / STAG_WAVE_TIME, grow = 1.0f - fade * fade * fade;
        const float radius = glm::mix(0.3f, specialRadius(STAG_WAVE_RADIUS), grow);
        const glm::vec3 ground = wave.center - glm::vec3(0, ENEMY_H * 0.5f - 0.06f, 0);
        fxLook(3, {0.45f, 0.7f, 1.0f}, {0.92f, 0.98f, 1.0f}, fade * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), ground) * glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f, 1, radius * 2.0f)));
        fxLook(3, {0.45f, 0.7f, 1.0f}, {0.92f, 0.98f, 1.0f}, 0.5f * fade * fade);
        fxDraw(discMesh(), glm::translate(glm::mat4(1), wave.center) * glm::scale(glm::mat4(1), glm::vec3(radius * 1.3f, 1, radius * 1.3f)));
    }
    if (stagTime < stagDuration + STAG_FADE_TIME) {
        const Model* stag = part("stag");
        const float fade = glm::smoothstep(0.0f, STAG_FADE_TIME, stagDuration + STAG_FADE_TIME - stagTime);
        const float gait = stagBlocked ? 0.0f : stagTime * 24.0f;
        const glm::vec3 flat(stagDir.x, 0.0f, stagDir.z);
        const glm::vec3 heading = glm::length(flat) > 0.05f ? glm::normalize(flat) : glm::vec3(0, 0, 1);
        const glm::vec3 pos = stagPosition + glm::vec3(0, sinf(gait) * 0.12f - 0.95f, 0);
        const glm::mat4 pose = glm::translate(glm::mat4(1), pos) * orientTo(heading)
            * glm::rotate(glm::mat4(1), sinf(gait) * 0.09f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1), glm::vec3(2.5f * (0.6f + 0.4f * fade)));
        if (stag) {
            fxLook(0, {0.55f, 0.75f, 1.0f}, {0.92f, 0.98f, 1.0f}, 0.85f * fade);
            fxDraw(stag->mesh, pose);
            fxLook(0, {0.4f, 0.6f, 1.0f}, {0.8f, 0.92f, 1.0f}, 0.22f * fade);   // 둘레 옅은 빛무리
            fxDraw(stag->mesh, pose * glm::translate(glm::scale(glm::mat4(1), glm::vec3(1.06f)), {0, -0.02f, 0}));
        }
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
        fxLook(1, {0.25f, 0.55f, 1.0f}, {0.85f, 0.95f, 1.0f}, 0.9f * fade);
        fxDraw(sphereMesh(32, 64), glm::translate(glm::mat4(1), center) * glm::scale(glm::mat4(1), glm::vec3(GUARD_RADIUS * 2.0f * growth)));
    }
}

void drawHud(Batch2D& b, int w, int h) {
    const float s = h / 480.0f;
    const auto status = [&](const char* label, float time, int row, bool active) {
        const std::string text = cooldownLabel(label, time, active ? "" : " READY");
        drawText(b, w - textWidth(text, s) - 12 * s, row * s, s, text,
            active ? glm::vec4(silver.color, 1.0f) : glm::vec4(0.83f, 0.88f, 0.94f, 1.0f));
    };
    status("[Q] PATRONUS", stagReady - globalTime, 16, false);
    status(guard > 0.0f ? "[E] PROTEGO ACTIVE / CD" : "[E] PROTEGO", guardReady - globalTime, 30, guard > 0.0f);
    status(flight > 0.0f ? "[SHIFT] BROOM ACTIVE / CD" : "[SHIFT] BROOM", flightReady - globalTime, 44, flight > 0.0f);
    if (charging) status(charge >= specialPrep(CHARGE_TIME) ? "[RMB] RELEASE TO CAST" : "[RMB] CHARGING", 0.0f, 58, true);
    else status("[RMB] CHARGED SPELL", precisionReady - globalTime, 58, false);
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
