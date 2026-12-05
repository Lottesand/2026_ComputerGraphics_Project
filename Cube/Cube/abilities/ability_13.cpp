// 능력 13: 여의봉, 분신과 근두운
// 팔·여의봉 모델은 Meshy 로 만들어 tools/wukong_bake.py 로 구웠다. 소리는 Unity AI(ElevenLabs SFX). 근두운은 모델 없이 도형과 파티클
#include "ability_shapes.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

namespace {
using namespace abilityShapes;

const char* DIR = "assets/characters/wukong/";
constexpr float CapLength = 4.444f;     // 금테 한쪽 길이 (지름 배수), tools/wukong_bake.py 가 찍는 값
Model* part(const char* name) { return loadModel(DIR, name, true); }
// 장면 셰이더의 반사광이 흰색이라 Meshy 금색이 은색처럼 바랜다. 색조를 곱해 금·붉은 옻칠을 살린다
const Material armMat = modelMaterial({1.0f, 0.86f, 0.62f}), capMat = modelMaterial({1.0f, 0.76f, 0.38f}),
    shaftMat = modelMaterial({1.0f, 0.72f, 0.66f}), cloneMat = modelMaterial({1.0f, 0.90f, 0.72f});
constexpr float CloneHeight = 2.25f;
float rnd() { return (float)rand() / (float)RAND_MAX; }

// from 에서 dir 방향을 모델 +Z 로 삼는 행렬 (모델 +Y 는 되도록 위)
glm::mat4 frame(const glm::mat4& model, glm::vec3 from, glm::vec3 dir, glm::vec3 scale) {
    const glm::vec3 hint = fabsf(dir.y) > 0.95f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::vec3 x = glm::normalize(glm::cross(hint, dir)), y = glm::cross(dir, x);
    return model * glm::mat4(glm::vec4(x * scale.x, 0), glm::vec4(y * scale.y, 0), glm::vec4(dir * scale.z, 0), glm::vec4(from, 1));
}

// 갑옷 팔 모델: 팔꿈치 원점, 주먹 가운데가 -Z 로 1. 왼팔은 X 를 뒤집는다 (면 방향도 같이)
void arm(const glm::mat4& model, glm::vec3 elbow, glm::vec3 grip, bool left) {
    const glm::vec3 d = grip - elbow;
    const float length = glm::length(d);
    if (length < 0.01f) return;
    if (left) glFrontFace(GL_CW);
    drawModel(part("arm"), frame(model, elbow, -d / length, glm::vec3(left ? -length : length, length, length)), armMat);
    if (left) glFrontFace(GL_CCW);
}

constexpr float ChargeTime = 0.70f, ShortReach = 4.0f, LongReach = 15.0f;
constexpr float ThrustCooldown = 2.0f, StaffDiameter = 0.052f, CloudTime = 2.475f;
constexpr float GiantLength = 23.0f, GiantDiameter = 1.2f, ShockRadius = 4.3f;   // 거대 봉 지름은 눈높이(1.6 m)보다 낮아야 누운 봉의 길이가 보인다
constexpr float RaiseEnd = 0.38f, FallStart = 0.58f, ImpactTime = 1.04f, SlamEnd = 1.48f;
constexpr float SlamSide = 1.4f;      // 봉이 떨어지는 줄을 옆으로 비켜야 누운 봉이 시선과 겹치지 않고 길게 보인다
constexpr float BlowTime = 0.31f, CloneAppear = 0.70f;
const Material bronze{{0.56f, 0.36f, 0.16f}, 0.59f, 47, 0.022f, PAT_BRUSHED};
const Material edge{{0.86f, 0.60f, 0.26f}, 0.64f, 51, 0.07f, PAT_PLAIN};
const Material mist{{0.95f, 0.98f, 1.0f}, 0.24f, 24, 0.29f, PAT_PLAIN};
const Material goldGlow{{1.0f, 0.68f, 0.23f}, 0.30f, 20, 0.8f, PAT_PLAIN};
const Material breathGlow{{0.81f, 0.68f, 1.0f}, 0.19f, 20, 0.56f, PAT_PLAIN};

float meleeReady = 0, thrustReady = 0, slamReady = 0, cloneReady = 0, cloudReady = 0;
float meleePose = 0, thrustPose = 0, slamAge = -1, splitAge = -1, cloneTime = 0, cloudTime = 0;
float charge = 0, trailWait = 0;
bool charging = false;
bool wasDead = false;
float lastHurtT = 0;
glm::vec3 thrustStart{}, thrustEnd{}, thrustHit{}, thrustGrip{}, slamBase{}, slamForward{}, cloudDir{};
struct Clone { glm::vec3 feet{}, facing{}, aim{}; float attack = 0, wait = 0; bool extending = false; };
Clone clones[2];
struct CloneSlam { glm::vec3 base, forward; };
std::vector<CloneSlam> cloneSlams;

// 연기 뭉치: 근두운 셰이더 공 하나씩. 분신 등장·퇴장, 근두운 출발·꼬리·흩어짐, Q 착지 먼지에 쓴다
struct Poof { glm::vec3 pos, drift; float age, life, size, seed; };
std::vector<Poof> poofs;
void poof(glm::vec3 at, float spread, float size, float life, int count, glm::vec3 drift = glm::vec3(0)) {
    for (int i = 0; i < count && poofs.size() < 220; ++i) {
        const glm::vec3 r(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f);
        poofs.push_back({at + r * 2.0f * spread, drift + glm::vec3(r.x, 0.3f + 0.5f * rnd(), r.z) * 2.6f * spread,
            0, life * (0.75f + 0.5f * rnd()), size * (0.7f + 0.6f * rnd()), rnd() * 40.0f});
    }
}

glm::vec3 sideOf(glm::vec3 forward) { return glm::cross(forward, glm::vec3(0, 1, 0)); }
glm::vec3 cloneOffset(float side) { return sideOf(flatForward()) * (side * 1.33f) + flatForward() * 2.1f; }
glm::vec3 cloneFeet(float side) { return clippedEnd(player.pos + glm::vec3(0, 1.0f, 0),
    player.pos + glm::vec3(0, 1.0f, 0) + cloneOffset(side)) - glm::vec3(0, 1.0f, 0); }

bool inLine(Enemy& enemy, glm::vec3 start, glm::vec3 end, float padding) {
    if (!visibleEnemy(enemy, start)) return false;
    const glm::vec3 path = end - start;
    const float len2 = glm::dot(path, path);
    if (len2 < 0.0001f) return false;
    const glm::vec3 center = enemyCenter(enemy);
    const float t = glm::clamp(glm::dot(center - start, path) / len2, 0.0f, 1.0f);
    const glm::vec3 delta = start + path * t - center;
    const float scale = enemy.enlargedUntil > globalTime ? 1.6f : 1.0f;
    return glm::length(glm::vec2(delta.x, delta.z)) < ENEMY_R * scale + padding &&
        fabsf(delta.y) < (enemy.drone ? 0.56f : ENEMY_H * 0.48f * scale) + padding;
}

int lastHits = 0;      // 마지막 hitLine 이 맞힌 적 수 (맞는 소리를 한 번만 내려고)
glm::vec3 hitLine(glm::vec3 start, glm::vec3 end, float damage, float padding) {
    lastHits = 0;
    end = clippedEnd(start, end);
    const glm::vec3 path = end - start;
    if (glm::length(path) < 0.001f) return end;
    const glm::vec3 dir = glm::normalize(path);
    glm::vec3 nearest = end;
    float best = glm::distance(start, end) + 0.1f;
    for (auto& enemy : enemies) {
        if (!inLine(enemy, start, end, padding)) continue;
        const glm::vec3 center = enemyCenter(enemy);
        const float depth = glm::dot(center - start, dir);
        if (depth < best) { best = depth; nearest = center; }
        damageEnemy(enemy, damage, dir);
        ++lastHits;
        spawnSparks(center, edge.color, 8, 4.0f);
        spawnSparks(center - dir * 0.3f, goldGlow.color, 6, 6.0f);
        poof(center - dir * 0.35f, 0.12f, 0.35f, 0.3f, 2, -dir * 1.2f);
    }
    return nearest;
}

void fightWithClones(float dt) {
    for (Clone& clone : clones) {
        clone.wait = std::max(0.0f, clone.wait - dt);
        clone.attack = std::max(0.0f, clone.attack - dt);
        if (clone.attack > 0.0f || charging) continue;
        const glm::vec3 from = clone.feet + glm::vec3(0, 1.05f, 0);
        Enemy* target = nullptr;
        float nearest = 24.0f;
        for (auto& enemy : enemies) {
            const float distance = glm::distance(from, enemyCenter(enemy));
            if (distance < nearest && visibleEnemy(enemy, from)) {
                nearest = distance;
                target = &enemy;
            }
        }
        if (!target) continue;
        clone.aim = enemyCenter(*target);
        const glm::vec3 offset = clone.aim - from;
        const glm::vec3 flat(offset.x, 0, offset.z);
        const float distance = glm::length(flat);
        if (distance > 0.01f) clone.facing = flat / distance;
        if (distance > 1.7f) {
            const float step = std::min(distance - 1.7f, dt * 7.0f);
            const float clearance = 0.24f;
            const glm::vec3 end = clippedEnd(from, from + clone.facing * (step + clearance));
            glm::vec3 feet = clone.feet + clone.facing * glm::clamp(glm::distance(from, end) - clearance, 0.0f, step);
            const float floor = groundHeightAt(feet, clearance);
            if (fabsf(feet.y - floor) < 0.65f) {
                feet.y = floor;
                clone.feet = feet;
            }
        } else if (clone.wait <= 0.0f && fabsf(offset.y) < 1.5f) {
            clone.wait = 0.68f;
            clone.attack = 0.29f;
            clone.extending = false;
            hitLine(from, clone.aim + clone.facing * 0.25f, 0.46f, 0.32f);
        }
    }
}

void mirrorStrike(glm::vec3 direction, float reach, float damage, float padding, bool extending) {
    if (cloneTime <= 0.0f) return;
    for (Clone& clone : clones) {
        const glm::vec3 start = clone.feet + glm::vec3(0, 1.05f, 0);
        clone.facing = flatForward();
        clone.aim = clippedEnd(start, start + direction * reach);
        clone.attack = extending ? 0.32f : 0.28f;
        clone.wait = std::max(clone.wait, clone.attack);
        clone.extending = extending;
        hitLine(start, clone.aim, damage, padding);
    }
}

bool busy() { return charging || slamAge >= 0 || splitAge >= 0; }

void melee() {
    if (busy() || meleeReady > 0) return;
    meleeReady = 0.33f;
    meleePose = 0.28f;
    playSound("wukong/swing", 0.8f, 0.92f + 0.16f * rnd());
    const glm::vec3 start = eyePosition() - glm::vec3(0, 0.17f, 0);
    hitLine(start, start + forwardDir() * 3.25f, 0.81f, 0.56f);
    if (lastHits) playSound("wukong/hit", 0.9f, 0.95f + 0.1f * rnd());
    mirrorStrike(forwardDir(), 3.25f, 0.27f, 0.37f, false);
}

void beginThrust() {
    if (busy() || thrustReady > 0) return;
    charge = 0;
    charging = true;
}

float thrustReach() { return glm::mix(ShortReach, LongReach, charge / specialPrep(ChargeTime)); }

void release(AbilityKey key) {
    if (key != AK_RMB || !charging) return;
    const float reach = thrustReach();
    charging = false;
    thrustReady = specialCooldown(ThrustCooldown);
    thrustPose = 0.26f;
    thrustStart = eyePosition() - glm::vec3(0, 0.10f, 0);
    thrustEnd = clippedEnd(thrustStart, thrustStart + forwardDir() * reach);
    thrustGrip = clippedEnd(thrustStart, thrustStart + sideOf(flatForward()) * 0.22f +
        forwardDir() * 0.62f - glm::vec3(0, 0.28f, 0));
    const glm::vec3 point = hitLine(thrustStart, thrustEnd, glm::mix(0.85f, 1.37f, charge / specialPrep(ChargeTime)), 0.26f);
    thrustHit = lastHits ? point : thrustEnd;
    if (lastHits) playSound("wukong/hit", 1.0f, 0.85f);
    mirrorStrike(forwardDir(), reach, glm::mix(0.32f, 0.46f, charge / specialPrep(ChargeTime)), 0.24f, true);
    spawnSparks(thrustEnd, goldGlow.color, 12, 4.8f);
    spawnSparks(thrustEnd, edge.color, 10, 8.0f);
    poof(thrustEnd, 0.15f, 0.45f, 0.4f, 3, -forwardDir() * 1.5f);
    playSound("wukong/extend", 0.9f, glm::mix(1.15f, 0.9f, charge / specialPrep(ChargeTime)));
}

struct StaffPose { glm::vec3 start, end; float diameter, tilt; };

StaffPose giantPose(float age, glm::vec3 base, glm::vec3 forward) {
    const float growth = glm::smoothstep(0.0f, RaiseEnd, age);
    const float shrink = 1.0f - glm::smoothstep(ImpactTime + 0.18f, SlamEnd, age);
    const float size = growth * shrink;
    const float falling = glm::clamp((age - FallStart) / (ImpactTime - FallStart), 0.0f, 1.0f);
    const float tilt = 0.50f * (1.0f - growth) + PI * 0.50f * powf(falling, 1.65f);
    const float diameter = glm::mix(StaffDiameter, GiantDiameter, size);
    const glm::vec3 start = base + glm::vec3(0, diameter * 0.52f, 0);
    const glm::vec3 axis = forward * sinf(tilt) + glm::vec3(0, std::max(0.0f, cosf(tilt)), 0);
    const glm::vec3 end = clippedEnd(start, start + axis * glm::mix(1.6f, GiantLength, size));
    return {start, end, diameter, tilt};
}

void giantSlam() {
    if (slamReady > 0 || splitAge >= 0) return;
    charging = false;
    thrustPose = 0;
    slamReady = specialCooldown(11.0f);
    slamAge = 0;
    playSound("wukong/extend", 0.8f, 0.6f);      // 봉이 하늘로 커지는 소리 (늘어나는 소리를 낮게)
    slamForward = flatForward();
    cloneSlams.clear();
    if (cloneTime > 0.0f) {
        for (const Clone& clone : clones) cloneSlams.push_back({clone.feet, clone.facing});
    }
    const glm::vec3 start = player.pos + glm::vec3(0, 1.0f, 0);
    const glm::vec3 spot = clippedEnd(start, start + slamForward * 4.0f + sideOf(slamForward) * SlamSide);
    slamBase = spot - glm::vec3(0, 1.0f, 0);
    const float ground = groundHeightAt(slamBase, 0.18f);
    if (fabsf(ground - slamBase.y) < 4.0f) slamBase.y = ground;
    spawnSparks(slamBase + glm::vec3(0, 0.16f, 0), goldGlow.color, 20, 3.3f);
}

void applyGiantHit(const StaffPose& pose, glm::vec3 forward, float damageScale) {
    const float reach = glm::distance(pose.start, pose.end);
    if (reach < 0.1f) return;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemyCenter(enemy);
        const float along = glm::clamp(glm::dot(center - pose.start, forward), 0.0f, reach);
        const glm::vec3 nearest = pose.start + forward * along;
        const glm::vec3 delta = center - nearest;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float distance = glm::length(flat);
        if (distance > specialRadius(ShockRadius) || fabsf(delta.y) > 2.2f || segmentBlocked(nearest, center)) continue;
        const glm::vec3 dir = distance > 0.01f ? flat / distance : forward;
        const bool direct = distance <= pose.diameter * 0.5f + ENEMY_R && fabsf(delta.y) <= 1.40f;
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, (direct ? 3.35f : 0.85f) * damageScale, dir);
        if (!direct && lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + dir * specialPush(2.1f)) - center;
        spawnSparks(center, goldGlow.color, direct ? 16 : 8, 5.0f);
    }
    const int bursts = std::max(1, (int)ceilf(reach / 1.8f));
    for (int i = 0; i <= bursts; ++i) {
        const glm::vec3 at = glm::mix(pose.start, pose.end, float(i) / bursts);
        spawnSparks(at, goldGlow.color, 10, 7.0f);
        poof(at - glm::vec3(0, 0.3f, 0), 0.7f, 1.3f, 0.9f, 2, sideOf(forward) * (rnd() < 0.5f ? -1.5f : 1.5f));
    }
}

void giantHit() {
    playSound("wukong/slam");
    applyGiantHit(giantPose(ImpactTime, slamBase, slamForward), slamForward, 1.0f);
    for (const CloneSlam& clone : cloneSlams)
        applyGiantHit(giantPose(ImpactTime, clone.base, clone.forward), clone.forward, 0.45f);
}

void split() {
    if (cloneReady > 0 || slamAge >= 0) return;
    cloneReady = specialCooldown(11.0f);
    splitAge = 0;
    charging = false;
    thrustPose = 0;
}

void spawnClones() {
    cloneTime = specialDuration(4.5f);
    playSound("wukong/clone");
    clones[0] = {cloneFeet(-1.0f), flatForward()};
    clones[1] = {cloneFeet(1.0f), flatForward()};
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet;
        spawnSparks(feet + glm::vec3(0, 0.8f, 0), goldGlow.color, 23, 4.3f);
        spawnSparks(feet + glm::vec3(0, 0.2f, 0), edge.color, 14, 6.5f);
        poof(feet + glm::vec3(0, 0.9f, 0), 0.5f, 1.05f, 0.7f, 7);
        poof(feet + glm::vec3(0, 0.15f, 0), 0.9f, 0.8f, 0.6f, 6, glm::vec3(0, -0.4f, 0));      // 발밑으로 퍼지는 연기
    }
}

void vanishClones() {
    playSound("wukong/vanish", 0.8f);
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet;
        poof(feet + glm::vec3(0, 0.9f, 0), 0.45f, 1.0f, 0.55f, 7);
        spawnSparks(feet + glm::vec3(0, 1.0f, 0), goldGlow.color, 12, 2.6f);
    }
}

void ride() {
    if (cloudReady > 0) return;
    cloudReady = specialCooldown(7.0f);
    cloudTime = CloudTime;
    playSound("wukong/cloud", 0.9f);
    cloudDir = flatForward();
    poof(player.pos - glm::vec3(0, 0.55f, 0), 0.7f, 0.95f, 0.7f, 10, glm::vec3(0, -0.6f, 0));
    spawnSparks(player.pos - cloudDir * 0.9f - glm::vec3(0, 0.5f, 0), goldGlow.color, 12, 5.0f);     // 눈앞에서 터지면 화면을 덮는다
    trailWait = 0;
    slideT = 0;
}

glm::vec3 motion(float dt, glm::vec3 velocity) {
    if (cloudTime <= 0) return velocity;
    const auto pressed = [](int key) { return glfwGetKey(gWindow, key) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 aim = flatForward();
    const glm::vec3 wish = aim * (pressed(GLFW_KEY_W) - pressed(GLFW_KEY_S)) +
        sideOf(aim) * (pressed(GLFW_KEY_D) - pressed(GLFW_KEY_A));
    const glm::vec3 target = glm::length(wish) > 0.01f ? glm::normalize(wish) : aim;
    const glm::vec3 mix = glm::mix(cloudDir, target, std::min(1.0f, dt * 7.0f));
    cloudDir = glm::length(mix) > 0.01f ? glm::normalize(mix) : target;
    const float lift = cloudTime > CloudTime - 0.32f ? 5.4f : 0.0f;
    const float rise = pressed(GLFW_KEY_SPACE) - pressed(GLFW_KEY_LEFT_CONTROL);
    const float fade = glm::smoothstep(0.0f, 0.28f, cloudTime);
    return glm::vec3(cloudDir.x * specialTravel(17.55f) * fade, lift + rise * 4.5f, cloudDir.z * specialTravel(17.55f) * fade);
}

void clearRoom() {
    cloneSlams.clear();
    meleePose = thrustPose = cloneTime = cloudTime = charge = trailWait = 0;
    slamAge = splitAge = -1;
    charging = false;
    poofs.clear();
    wasDead = player.dead;
    lastHurtT = player.hurtT;
}

void reset() { clearRoom(); meleeReady = thrustReady = slamReady = cloneReady = cloudReady = 0; }

// 맞음·죽음 소리: 공용 상태를 본다 (hurtPlayer 가 hurtT 를 1 로 올리고, 죽으면 player.dead)
void voice() {
    if (player.dead && !wasDead) playSound("wukong/death");
    else if (!player.dead && player.hurtT > lastHurtT + 0.5f) playSound("wukong/hurt", 0.9f, 0.95f + 0.1f * rnd());
    wasDead = player.dead;
    lastHurtT = player.hurtT;
}

void tick(float dt) {
    voice();
    for (Poof& p : poofs) { p.age += dt; p.pos += p.drift * dt; p.drift *= expf(-2.5f * dt); }
    poofs.erase(std::remove_if(poofs.begin(), poofs.end(), [](const Poof& p) { return p.age >= p.life; }), poofs.end());
    const bool hadClones = cloneTime > 0;
    for (float* timer : {&meleeReady, &thrustReady, &slamReady, &cloneReady, &cloudReady,
        &meleePose, &thrustPose, &cloneTime}) *timer = std::max(0.0f, *timer - dt);
    if (hadClones && cloneTime <= 0) vanishClones();
    if (cloneTime > 0 && (slamAge < 0.0f || cloneSlams.empty())) fightWithClones(dt);
    if (charging && abilityHeld(AK_RMB)) charge = std::min(specialPrep(ChargeTime), charge + dt);
    if (slamAge >= 0) {
        const float prev = slamAge;
        slamAge += dt;
        if (prev < ImpactTime && slamAge >= ImpactTime) giantHit();
        if (slamAge >= SlamEnd) slamAge = -1;
    }
    if (splitAge >= 0) {
        const float prev = splitAge;
        splitAge += dt;
        if (prev < BlowTime && splitAge >= BlowTime) {
            const glm::vec3 eye = eyePosition(), forward = forwardDir();
            spawnSparks(eye + forward * 0.65f - glm::vec3(0, 0.12f, 0), breathGlow.color, 10, 1.6f);
            poof(eye + forward * 0.75f - glm::vec3(0, 0.18f, 0), 0.06f, 0.16f, 0.4f, 3, forward * 1.6f);    // 입김
            playSound("wukong/blow", 0.85f);
        }
        if (splitAge > BlowTime) {      // 날아가는 털을 따라 금가루
            const float blowing = glm::smoothstep(BlowTime, CloneAppear, splitAge);
            for (float side : {-1.0f, 1.0f})
                spawnSparks(glm::mix(eyePosition() + forwardDir() * 0.7f, cloneFeet(side) + glm::vec3(0, 1.0f, 0), blowing),
                    goldGlow.color, 1, 0.8f);
        }
        if (splitAge >= CloneAppear) {
            spawnClones();
            splitAge = -1;
        }
    }
    if (cloudTime > 0) {
        cloudTime = std::max(0.0f, cloudTime - dt);
        trailWait -= dt;
        if (trailWait <= 0) {
            trailWait = 0.065f;
            spawnSparks(player.pos - cloudDir * 0.65f, mist.color, 5, 0.9f);
            spawnSparks(player.pos - cloudDir * 0.4f - glm::vec3(0, 0.2f, 0), goldGlow.color, 3, 1.4f);
            poof(player.pos - cloudDir * 1.0f - glm::vec3(0, 0.25f, 0), 0.2f, 0.55f, 0.55f, 1);     // 구름 꼬리
        }
        if (cloudTime <= 0) {           // 다 타면 구름이 흩어진다
            playSound("wukong/land", 0.85f);
            poof(player.pos - glm::vec3(0, 0.3f, 0), 0.6f, 0.9f, 0.6f, 8);
            spawnSparks(player.pos - glm::vec3(0, 0.2f, 0), goldGlow.color, 10, 2.5f);
        }
    }
    if (abilityHeld(AK_LMB)) melee();
}

// 여의봉 모델: 양끝 금테(staff_cap)는 지름에 맞춰 그대로 키우고, 붉은 몸통(staff_shaft)만 길이로 늘인다
void staff(const glm::mat4& model, glm::vec3 a, glm::vec3 b, float diameter) {
    const glm::vec3 axis = b - a;
    const float length = glm::length(axis);
    if (length < 0.03f) return;
    const glm::vec3 dir = axis / length;
    // 금테는 손에 든 봉 크기 그대로, 거대 봉에서는 길이의 8 % 로 납작하게 (안 그러면 봉 대부분이 금으로 보인다)
    const float cap = std::min(CapLength * diameter, std::max(CapLength * StaffDiameter, length * 0.08f));
    drawModel(part("staff_cap"), frame(model, a, dir, glm::vec3(diameter, diameter, cap / CapLength)), capMat);
    drawModel(part("staff_cap"), frame(model, b, -dir, glm::vec3(diameter, diameter, cap / CapLength)), capMat);
    drawModel(part("staff_shaft"), frame(model, a + dir * cap, dir, glm::vec3(diameter, diameter, length - 2 * cap)), shaftMat);
}

void hairTuft(const glm::mat4& model, glm::vec3 root, float scale) {
    for (int i = -2; i <= 2; ++i) {
        const float spread = float(i);
        const glm::vec3 middle = root + glm::vec3(spread * 0.017f, 0.041f, -0.018f) * scale;
        const glm::vec3 tip = root + glm::vec3(spread * 0.029f + 0.012f, 0.073f - fabsf(spread) * 0.006f, -0.037f) * scale;
        rod(model, root, middle, 0.009f * scale, edge);
        rod(model, middle, tip, 0.006f * scale, bronze);
    }
}

void drawBlow(const glm::mat4& view, glm::vec3 leftElbow, glm::vec3 rightGrip, float bx, float by) {
    const float lift = glm::smoothstep(0.02f, 0.26f, splitAge);
    const float blowing = glm::smoothstep(BlowTime, CloneAppear, splitAge);
    const glm::vec3 palm = glm::vec3(bx, by, 0) + glm::mix(glm::vec3(-0.32f, -0.44f, -0.48f),
        glm::vec3(-0.17f, -0.245f, -0.59f), lift);
    arm(view, leftElbow, palm, true);
    const glm::vec3 pinch = palm + glm::vec3(0.03f, 0.045f, -0.03f);      // 주먹 위로 털을 쥐고 있다
    arm(view, {0.48f, -0.65f, -0.26f}, rightGrip, false);
    staff(view, rightGrip + glm::vec3(0.13f, -0.24f, 0.26f), rightGrip + glm::vec3(0.43f, 0.09f, -0.76f), StaffDiameter);
    if (splitAge < BlowTime) {
        hairTuft(view, pinch + glm::vec3(0, 0.034f, -0.012f), 1.05f);
        return;
    }
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 path = pinch + glm::vec3(side * 0.66f * blowing, blowing * 0.16f, -1.72f * blowing);
        hairTuft(view, path, 1.15f + blowing * 0.44f);
        for (int i = 0; i < 4; ++i) {
            const float t = (i + 1) / 5.0f;
            const glm::vec3 start = glm::mix(pinch, path, t - 0.07f) + glm::vec3(0, 0.025f * i, 0);
            const glm::vec3 end = glm::mix(pinch, path, t + 0.06f) + glm::vec3(0, 0.027f * i, 0);
            rod(view, start, end, 0.008f * (1.0f - 0.52f * blowing), breathGlow);
        }
    }
}

// =====================================================================================
// 근두운: 모델 없이 공 여러 개를 자기 셰이더로 그린다 (반투명 패스)
//   정점: 노이즈로 겉면을 부풀려 뭉게구름 모양, 시간에 따라 꿈틀거린다
//   조각: fbm 결이 흐르는 흰 몸통 + 위쪽 햇빛 + 금빛 테두리와 결, 가장자리는 노이즈로 녹아 투명해진다
// =====================================================================================
const char* CLOUD_NOISE = R"(
float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm(vec3 p) {
    float sum = 0.0, amp = 0.5;
    for (int i = 0; i < 4; ++i) { sum += amp * noise(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); amp *= 0.5; }
    return sum;
}
)";
const char* CLOUD_VS = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel, uVP;
uniform mat3 uNormalMat;
uniform float uTime, uSeed;
out vec3 vPos, vNormal, vObj;
void main() {
    vObj = aPos * 2.0 + vec3(uSeed, uSeed * 1.7, uSeed * 0.6);
    float bump = fbm(vObj * 1.4 + vec3(0.0, uTime * 0.9, uTime * 0.5));
    vec4 w = uModel * vec4(aPos * (0.86 + 0.42 * bump), 1.0);
    vPos = w.xyz;
    vNormal = normalize(uNormalMat * aNormal);
    gl_Position = uVP * w;
}
)";
const char* CLOUD_FS = R"(
in vec3 vPos, vNormal, vObj;
uniform vec3 uEye;
uniform float uTime, uFade;
out vec4 frag;
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEye - vPos);
    float facing = abs(dot(N, V));
    float n = fbm(vObj * 1.7 + vec3(uTime * 0.35, -uTime * 0.6, uTime * 0.2));
    float sun = clamp(N.y * 0.7 + 0.45, 0.0, 1.0);                       // 위는 밝고 아래는 보랏빛 그늘
    vec3 body = mix(vec3(0.36, 0.36, 0.52), vec3(0.86, 0.84, 0.80), sun) * (0.45 + 0.95 * n);
    vec3 gold = vec3(1.0, 0.66, 0.22);
    float rim = pow(1.0 - facing, 3.0);
    float vein = smoothstep(0.58, 0.70, n) * (1.0 - smoothstep(0.70, 0.82, n));    // 흐르는 금빛 결
    vec3 col = (body + gold * (rim * 0.9 + vein * 0.45)) * 0.45;     // 장면 노출이 높아 조명 없는 색을 낮춘다 (안 그러면 하얗게 날아간다)
    float alpha = smoothstep(0.08, 0.5, facing * (0.45 + 1.1 * n));       // 가장자리는 노이즈로 녹는다
    alpha = max(alpha, rim * 0.55 * n);
    frag = vec4(col, alpha * uFade);
}
)";

struct CloudGpu { bool tried = false; GLuint prog = 0; Mesh ball; GLint model, vp, normalMat, time, seed, eye, fade; } cloudGpu;

bool cloudShaderReady() {
    if (cloudGpu.tried) return cloudGpu.prog != 0;
    cloudGpu.tried = true;
    const std::string head = std::string("#version 330 core\n") + CLOUD_NOISE;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, head + CLOUD_VS, "wukong cloud vs");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, head + CLOUD_FS, "wukong cloud fs");
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { std::cerr << "[wukong] 근두운 셰이더 링크 실패\n"; glDeleteProgram(prog); return false; }
    cloudGpu.prog = prog;
    const auto loc = [](const char* n) { return glGetUniformLocation(cloudGpu.prog, n); };
    cloudGpu.model = loc("uModel"); cloudGpu.vp = loc("uVP"); cloudGpu.normalMat = loc("uNormalMat");
    cloudGpu.time = loc("uTime"); cloudGpu.seed = loc("uSeed"); cloudGpu.eye = loc("uEye"); cloudGpu.fade = loc("uFade");
    // 구름 겉면을 노이즈로 부풀리므로 abilityShapes::sphere() 보다 촘촘한 공 (반지름 0.5)
    std::vector<float> vertices;
    constexpr int rings = 18, sides = 28;
    const auto at = [](int ring, int side) {
        const float lat = PI * ring / rings, lon = 2.0f * PI * side / sides;
        return glm::vec3(sinf(lat) * cosf(lon), cosf(lat), sinf(lat) * sinf(lon));
    };
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            const glm::vec3 a = at(i, j), b = at(i, j + 1), c = at(i + 1, j + 1), d = at(i + 1, j);
            for (glm::vec3 q : {a, b, c, a, c, d}) pushVert(vertices, q * 0.5f, q);
        }
    cloudGpu.ball = uploadMesh(vertices);
    return true;
}

// 근두운 셰이더 그리기 상태: 앞면만(공 안쪽 면이 겹쳐 두꺼워 보이지 않게), 가산이 아니라 덮는 반투명
struct CloudPass {
    GLint previous = 0;
    GLboolean cull = GL_FALSE;
    CloudPass() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        cull = glIsEnabled(GL_CULL_FACE);
        glEnable(GL_CULL_FACE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(cloudGpu.prog);
        glUniformMatrix4fv(cloudGpu.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
        glUniform3fv(cloudGpu.eye, 1, glm::value_ptr(eyePosition()));
        glUniform1f(cloudGpu.time, globalTime);
        glBindVertexArray(cloudGpu.ball.vao);
    }
    void ball(const glm::mat4& m, float seed, float fade) const {
        const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(m)));
        glUniformMatrix4fv(cloudGpu.model, 1, GL_FALSE, glm::value_ptr(m));
        glUniformMatrix3fv(cloudGpu.normalMat, 1, GL_FALSE, glm::value_ptr(normalMat));
        glUniform1f(cloudGpu.seed, seed);
        glUniform1f(cloudGpu.fade, fade);
        glDrawArrays(GL_TRIANGLES, 0, cloudGpu.ball.count);
    }
    ~CloudPass() {
        glBindVertexArray(0);
        glUseProgram(previous);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);                  // render.cpp 가 넘겨준 상태로
        if (!cull) glDisable(GL_CULL_FACE);
    }
};

// 구름 한 덩이 = 공 11개 (가운데 몸통, 위 뭉치 5, 뒤로 가늘어지는 꼬리 5). 모델 +Z 가 나는 방향
void cloud(const CloudPass& pass, const glm::mat4& model, float fade) {
    struct Puff { glm::vec3 pos, size; };
    std::vector<Puff> puffs{{{0, 0, 0}, {1.92f, 0.50f, 1.65f}}};
    for (glm::vec3 q : {glm::vec3(-0.58f, -0.06f, -0.29f), {0.61f, 0.02f, -0.22f},
            {-0.34f, 0.12f, 0.23f}, {0.36f, 0.06f, 0.29f}, {0.02f, 0.10f, 0.46f}})
        puffs.push_back({q, {0.74f, 0.52f, 0.70f}});
    for (int i = 0; i < 5; ++i) {
        const float t = i / 5.0f, scale = 1.0f - t;
        puffs.push_back({{0.16f * t + 0.05f * sinf(globalTime * 6.0f + i), -0.05f - 0.15f * t, -0.66f - 1.58f * t},
            {0.71f * scale, 0.32f * scale, 0.71f - 0.26f * t}});
    }
    float seed = 0;
    for (const Puff& puff : puffs)
        pass.ball(model * glm::translate(glm::mat4(1), puff.pos) * glm::scale(glm::mat4(1), puff.size), seed += 3.1f, fade);
}

// 가산 패스(장면 셰이더) 위에 금빛 막대로 그리는 것들: 근두운 속도선, 분신이 나타날 때 빛기둥
void glowLines() {
    const glm::vec3 eye = eyePosition();
    const glm::mat4 invView = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
    const auto cam = [&](glm::vec3 p) { return glm::vec3(invView * glm::vec4(p, 1)); };
    // LMB: 오른쪽 위에서 왼쪽 아래로 쓸고 지나가는 금빛 호. 봉 끝을 따라가며 꼬리가 옅어진다
    if (meleePose > 0) {
        const float progress = 1.0f - meleePose / 0.28f;
        const auto arcAt = [](float u) {
            const float a = glm::mix(0.95f, -1.15f, u);
            return glm::vec3(sinf(a) * 1.25f, 0.05f + cosf(a) * 0.35f - 0.45f, -1.55f + 0.25f * fabsf(sinf(a)));
        };
        const float head = glm::smoothstep(0.0f, 0.7f, progress), tail = glm::smoothstep(0.15f, 1.0f, progress);
        constexpr int Steps = 12;
        for (int i = 0; i < Steps; ++i) {
            const float u0 = glm::mix(tail, head, float(i) / Steps), u1 = glm::mix(tail, head, float(i + 1) / Steps);
            Material arc = goldGlow;
            arc.color *= (float(i + 1) / Steps) * 3.0f * (1.0f - glm::smoothstep(0.7f, 1.0f, progress));
            rod(glm::mat4(1), cam(arcAt(u0)), cam(arcAt(u1)), 0.02f + 0.05f * float(i) / Steps, arc);
        }
    }
    // RMB 모으는 중: 봉 끝에 금빛 고리가 돌며 모이고, 다 모이면 깜빡인다
    if (charging) {
        const float ratio = charge / specialPrep(ChargeTime), full = ratio >= 1.0f ? 0.5f + 0.5f * sinf((float)globalTime * 30.0f) : 0.0f;
        // drawHand 의 봉 끝과 같은 식 (화면 흔들림 bob 은 뺀다)
        const glm::vec3 right(0.34f, -0.43f, -0.62f), left(glm::mix(-0.16f, 0.17f, ratio), glm::mix(-0.20f, -0.31f, ratio), -1.0f - 0.13f * ratio);
        const glm::vec3 tip = left + glm::normalize(left - right) * (0.54f + ratio * 1.04f);
        for (int i = 0; i < 8; ++i) {
            const float a = i * PI / 4 + (float)globalTime * (4.0f + 6.0f * ratio);
            const float r = glm::mix(0.32f, 0.09f, ratio);
            Material spark = goldGlow;
            spark.color *= 0.8f + 1.6f * ratio + 1.5f * full;
            const glm::vec3 p(cosf(a) * r, sinf(a) * r, 0);
            rod(glm::mat4(1), cam(tip + p), cam(tip + p * 0.5f + glm::vec3(0, 0, 0.1f)), 0.012f + 0.012f * ratio, spark);
        }
    }
    // RMB 놓은 뒤: 봉이 지나간 자리에 금빛 줄, 끝에 퍼지는 충격 고리
    if (thrustPose > 0) {
        const float t = 1.0f - thrustPose / 0.26f;
        Material beam = goldGlow;
        beam.color *= 2.2f * (1.0f - t);
        rod(glm::mat4(1), thrustGrip, clippedEnd(thrustGrip, thrustEnd), 0.05f * (1.0f - t) + 0.01f, beam);
        const glm::vec3 dir = glm::normalize(thrustEnd - thrustStart);
        const glm::vec3 x = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0))), y = glm::cross(x, dir);
        const float radius = 0.25f + 1.8f * t;
        for (int i = 0; i < 16; ++i) {
            const float a0 = i * PI / 8, a1 = (i + 1) * PI / 8;
            rod(glm::mat4(1), thrustHit + (x * cosf(a0) + y * sinf(a0)) * radius,
                thrustHit + (x * cosf(a1) + y * sinf(a1)) * radius, 0.07f * (1.0f - t) + 0.01f, beam);
        }
    }
    if (cloudTime > 0) {
        const float fade = glm::smoothstep(0.0f, 0.3f, cloudTime) * glm::smoothstep(CloudTime, CloudTime - 0.15f, cloudTime);
        for (int i = 0; i < 22; ++i) {
            const float angle = i * 2.39996f, radius = 0.75f + 0.55f * glm::fract(i * 0.618f);
            const float phase = glm::fract((float)globalTime * 2.4f + i * 0.37f);
            const float z = glm::mix(-7.0f, -0.6f, phase);
            const glm::vec2 ring(cosf(angle) * radius * 1.5f, sinf(angle) * radius);
            Material line = i % 3 ? mist : goldGlow;
            line.color *= fade * sinf(PI * phase) * (i % 3 ? 1.0f : 1.4f);
            rod(glm::mat4(1), glm::vec3(invView * glm::vec4(ring, z, 1)), glm::vec3(invView * glm::vec4(ring * 1.08f, z + 1.6f, 1)),
                0.017f, line);
        }
    }
    const float cloneAge = specialDuration(4.5f) - cloneTime;
    if (cloneTime > 0 && cloneAge < 0.4f) {
        const float t = cloneAge / 0.4f;
        Material pillar = goldGlow;
        pillar.color *= 1.0f - t;
        for (const Clone& clone : clones) {
            const glm::vec3 feet = clone.feet;
            rod(glm::mat4(1), feet, feet + glm::vec3(0, 1.0f + 5.0f * t, 0), 0.45f * (1.0f - t) + 0.05f, pillar);
        }
    }
}

void drawEffects() {
    if (shadowPass) return;
    glowLines();
    const bool flying = cloudTime > 0;
    if ((!flying && poofs.empty()) || !cloudShaderReady()) return;
    const CloudPass pass;
    for (const Poof& p : poofs) {
        const float t = p.age / p.life;
        const float size = p.size * (0.45f + 0.55f * (1.0f - (1.0f - t) * (1.0f - t)));
        pass.ball(glm::translate(glm::mat4(1), p.pos) * glm::scale(glm::mat4(1), glm::vec3(size)), p.seed,
            glm::smoothstep(0.0f, 0.06f, p.age) * (1.0f - glm::smoothstep(0.35f, 1.0f, t)) * 0.85f *
            glm::mix(0.25f, 1.0f, glm::smoothstep(1.2f, 3.0f, glm::distance(eyePosition(), p.pos))));   // 눈앞 연기는 화면을 덮지 않게 옅게
    }
    if (!flying) return;
    const float fade = glm::smoothstep(0.0f, 0.28f, cloudTime) * glm::smoothstep(CloudTime, CloudTime - 0.12f, cloudTime);
    cloud(pass, glm::translate(glm::mat4(1), player.pos - glm::vec3(0, 0.16f, 0)) *
        glm::rotate(glm::mat4(1), atan2f(cloudDir.x, cloudDir.z), glm::vec3(0, 1, 0)), fade);
    // 1인칭: 발밑을 안 내려다봐도 보이게 화면 아래에 작은 구름 (카메라 공간 → 월드)
    const glm::vec3 eye = eyePosition();
    const glm::mat4 invView = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
    cloud(pass, invView * glm::translate(glm::mat4(1), {0, -0.90f, -1.30f}) * glm::scale(glm::mat4(1), glm::vec3(0.44f)), fade);
}

void drawWorld() {
    if (thrustPose > 0) {
        const float stretch = glm::smoothstep(0.0f, 0.13f, thrustPose) *
            glm::smoothstep(0.0f, 0.055f, 0.26f - thrustPose);
        const glm::vec3 end = clippedEnd(thrustGrip, thrustEnd);
        staff(glm::mat4(1), thrustGrip, glm::mix(thrustGrip, end, std::max(stretch, 0.09f)), StaffDiameter);
    }
    if (slamAge >= 0) {
        const StaffPose pose = giantPose(slamAge, slamBase, slamForward);
        staff(glm::mat4(1), pose.start, pose.end, pose.diameter);
        for (const CloneSlam& clone : cloneSlams) {
            const StaffPose copy = giantPose(slamAge, clone.base, clone.forward);
            staff(glm::mat4(1), copy.start, copy.end, copy.diameter);
        }
        if (!shadowPass && slamAge >= ImpactTime) {
            const StaffPose impact = giantPose(ImpactTime, slamBase, slamForward);
            const float spread = glm::smoothstep(ImpactTime, SlamEnd, slamAge);
            const glm::vec3 across = sideOf(slamForward) * (0.62f + ShockRadius * spread);
            const int breaks = std::max(1, (int)ceilf(glm::distance(impact.start, impact.end) / 1.8f));
            for (int i = 0; i < breaks; ++i) {
                const glm::vec3 center = glm::mix(impact.start, impact.end, float(i) / breaks) - glm::vec3(0, 0.65f, 0);
                for (float side : {-1.0f, 1.0f}) {
                    const glm::vec3 start = clippedEnd(center, center + across * side);
                    if (glm::distance(center, start) < glm::length(across) - 0.03f) continue;
                    const glm::vec3 end = clippedEnd(start, start + slamForward * 1.5f);
                    rod(glm::mat4(1), start, end, 0.16f * (1.0f - spread), goldGlow);
                }
            }
        }
    }
    if (cloneTime <= 0) return;
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet, forward = clone.facing;
        const glm::mat4 model = glm::translate(glm::mat4(1), feet) *
            glm::rotate(glm::mat4(1), atan2f(forward.x, forward.z), glm::vec3(0, 1, 0));
        // Meshy 전신 (발바닥 0, 깃털 끝까지 키 1) → 깃털 빼고 약 1.8 m. 나타날 때 0.2초 동안 커진다
        // 칠 때: 적 쪽으로 몸을 돌리고, 앞으로 내딛으며 상체를 숙인다 (리깅이 없어 몸 전체를 기울인다)
        const float pop = glm::mix(0.6f, 1.0f, glm::smoothstep(specialDuration(4.5f), specialDuration(4.5f) - 0.2f, cloneTime)) *
            glm::mix(0.35f, 1.0f, glm::smoothstep(0.0f, 0.2f, cloneTime));          // 사라질 때 연기 속으로 줄어든다
        const float strike = clone.attack > 0 ? sinf(PI * glm::clamp(clone.attack / 0.32f, 0.0f, 1.0f)) : 0.0f;
        const glm::vec3 toAim = clone.aim - feet;
        const float turn = strike > 0 && glm::length(glm::vec2(toAim.x, toAim.z)) > 0.1f ?
            atan2f(toAim.x, toAim.z) - atan2f(forward.x, forward.z) : 0.0f;
        const glm::mat4 body = glm::translate(model, glm::vec3(0, 0, 0.35f * strike)) *
            glm::rotate(glm::mat4(1), glm::mix(0.0f, atan2f(sinf(turn), cosf(turn)), strike), glm::vec3(0, 1, 0)) *
            glm::rotate(glm::mat4(1), 0.22f * strike, glm::vec3(1, 0, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(CloneHeight * pop));
        drawModel(part("body"), body, cloneMat);
        if (clone.attack > 0) {
            const glm::vec3 start = feet + forward * 0.38f + glm::vec3(0, 1.0f, 0);
            const float reachBlend = clone.extending ? glm::smoothstep(0.0f, 0.14f, clone.attack) : 0.60f + clone.attack;
            const glm::vec3 end = clippedEnd(start, glm::mix(start, clone.aim, reachBlend));
            staff(glm::mat4(1), start, end, StaffDiameter);
        } else {
            staff(model, {-0.78f, 0.86f, 0.30f}, {0.80f, 1.02f, 0.30f}, StaffDiameter);    // 두 주먹 앞으로 가로질러 든다
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const float melee = sinf(PI * meleePose / 0.28f), reach = charging ? charge / specialPrep(ChargeTime) : 0.0f;
    const glm::vec3 bob(bx, by, 0), rightElbow(0.49f, -0.67f, -0.28f), leftElbow(-0.46f, -0.64f, -0.29f);
    if (splitAge >= 0) {
        drawBlow(view, leftElbow, bob + glm::vec3(0.33f, -0.52f, -0.63f), bx, by);
    } else if (slamAge >= 0) {
        const float lift = glm::smoothstep(0.0f, RaiseEnd, slamAge);
        const float drop = glm::smoothstep(FallStart, ImpactTime, slamAge);
        const float recover = glm::smoothstep(ImpactTime + 0.07f, SlamEnd, slamAge);
        for (float side : {-1.0f, 1.0f}) {
            const glm::vec3 grip(side * (0.30f + lift * 0.10f), -0.40f + lift * 0.40f - drop * 0.48f,
                -0.64f - drop * 0.27f);
            arm(view, side < 0 ? leftElbow : rightElbow,
                bob + glm::mix(grip, glm::vec3(side * 0.31f, -0.46f, -0.69f), recover), side < 0);
        }
    } else {
        const float extension = thrustPose > 0 ? 1.0f : reach;
        const glm::vec3 right = bob + glm::vec3(0.34f - 0.13f * melee, -0.43f + 0.11f * melee, -0.62f - 0.17f * melee);
        const glm::vec3 left = bob + glm::vec3(glm::mix(-0.16f + 0.25f * melee, 0.17f, extension),
            glm::mix(-0.20f, -0.31f, extension), -1.00f - 0.13f * extension);
        arm(view, rightElbow, right, false);
        arm(view, leftElbow, left, true);
        if (thrustPose <= 0) {
            const glm::vec3 axis = glm::normalize(left - right);
            staff(view, right - axis * 0.33f, left + axis * (0.54f + reach * 1.04f), StaffDiameter);
        }
    }
}

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 420.0f;
    drawCooldownRow(b, w, ui, 30, "[RMB] EXTEND", thrustReady, charging ? " CHARGING" : " READY");
    drawCooldownRow(b, w, ui, 44, "[Q] GIANT SLAM", slamReady);
    drawCooldownRow(b, w, ui, 58, "[E] CLONES", cloneReady);
    drawCooldownRow(b, w, ui, 72, cloudTime > 0.0f ? "[SHIFT] CLOUD ACTIVE / CD" : "[SHIFT] CLOUD", cloudReady);
    if (!charging && cloudTime <= 0) return;
    const float ratio = charging ? charge / specialPrep(ChargeTime) : cloudTime / CloudTime;
    const float left = w * 0.5f - 54, y = h * 0.37f;
    b.rect(left, y, 108, 4, glm::vec4(0.17f, 0.14f, 0.12f, 0.80f));
    b.rect(left, y, 108 * ratio, 4, glm::vec4(charging ? edge.color : mist.color, 0.92f));
}

void test() {
    const auto check = [](bool ok, const char* name) {
        std::cout << "[test] wukong " << name << (ok ? " ok\n" : " FAIL\n");
    };
    reset();
    boxes.clear(); enemies.clear(); bullets.clear();
    player = Player{};
    player.onGround = true;
    player.hp = stats.maxHp;
    debugGiveItem(12);
    check(std::find(std::begin(invSlots), std::end(invSlots), 12) != std::end(invSlots), "eight-slot debug grant");
    equipItem(12);
    check(part("arm") && part("staff_cap") && part("staff_shaft") && part("body"), "meshy arm and staff models load");
    check(cloudShaderReady(), "cloud shader compiles and links");
    testFrame("shot_ability_13_hand.ppm");
    testTarget({0, 0, -3}); testTarget({0, 0, -9}); testTarget({0, 0, -14}); testTarget({0, 0, -17});
    abilityKey(AK_RMB, true);
    abilityKey(AK_RMB, false);
    const bool tap = enemies[0].hp < 10 && enemies[1].hp == 10 && fabsf(thrustReady - 2) < 0.001f;
    abilityUpdate(1.99f);
    abilityKey(AK_RMB, true);
    check(tap && !charging, "four meter tap and cooldown from release");
    abilityUpdate(0.02f);
    abilityKey(AK_RMB, true);
    abilityTestHold[AK_RMB] = true;
    abilityUpdate(1.2f);
    abilityTestHold[AK_RMB] = false;
    abilityKey(AK_RMB, false);
    check(enemies[1].hp < 10 && enemies[2].hp < 10 && enemies[3].hp == 10 &&
        fabsf(glm::distance(thrustStart, thrustEnd) - 15) < 0.01f, "held thrust caps at fifteen meters and pierces");
    abilityUpdate(0.055f);
    testFrame("shot_ability_13_thrust.ppm");
    enemies.clear();
    testTarget({SlamSide, 0, -7}); testTarget({SlamSide, 0, -22}); testTarget({3.5f, 0, -10});
    testTarget({6.0f, 0, -10}); testTarget({0, 0, 3});
    abilityKey(AK_Q, true);
    abilityUpdate(0.48f);
    const StaffPose raised = giantPose(slamAge, slamBase, slamForward);
    testFrame("shot_ability_13_raise.ppm");
    abilityUpdate(0.42f);
    const StaffPose falling = giantPose(slamAge, slamBase, slamForward);
    const bool windup = enemies[0].hp == 10 && enemies[1].hp == 10;
    testFrame("shot_ability_13_fall.ppm");
    check(raised.end.y - raised.start.y > 22.0f && raised.diameter >= 1.15f && raised.tilt < 0.02f &&
        falling.tilt > 0.60f && falling.tilt < 1.45f, "giant staff grows upright before tipping forward");
    abilityUpdate(0.16f);
    check(windup && enemies[0].hp < 7 && enemies[1].hp < 7 && fabsf(enemies[2].hp - 9.15f) < 0.001f &&
        enemies[3].hp == 10 && enemies[4].hp == 10, "slam damages the path and nearby shockwave only on impact");
    testFrame("shot_ability_13_slam.ppm");
    reset();
    boxes.push_back({{0, 1.5f, -12}, {9.0f, 3.0f, 0.6f}, M_CRATE, true});
    enemies.clear();
    testTarget({SlamSide, 0, -8}); testTarget({SlamSide, 0, -13.0f});
    abilityKey(AK_Q, true);
    abilityUpdate(ImpactTime + 0.01f);
    check(giantPose(ImpactTime, slamBase, slamForward).end.z > -12.0f && enemies[0].hp < 7 && enemies[1].hp == 10,
        "solid walls stop the landing and damage");
    abilityUpdate(0.50f);
    boxes.clear();
    enemies.clear();
    testTarget({0, 0, -2.5f});
    abilityKey(AK_E, true);
    abilityUpdate(0.48f);
    const bool blewHair = splitAge > BlowTime && cloneTime == 0;
    testFrame("shot_ability_13_blow.ppm");
    abilityUpdate(0.24f);
    const size_t cloneSmoke = poofs.size();
    const glm::vec3 firstClone = clones[0].feet;
    const bool spawned = blewHair && splitAge < 0 && cloneTime > 4.4f;
    for (int i = 0; i < 8; ++i) abilityUpdate(0.10f);
    check(spawned && enemies[0].hp < 10.0f, "two clones appear and attack without player input");
    player.pos.x += 10.0f;
    check(glm::distance(clones[0].feet, firstClone) < 4.0f, "active clones do not follow the player");
    player.pos.x -= 10.0f;
    testFrame("shot_ability_13_clones.ppm");
    enemies.clear();
    player.pos.x += 10.0f;
    for (const Clone& clone : clones) testTarget(clone.feet + glm::vec3(0, 0, -2.0f));
    abilityKey(AK_LMB, true);
    check(clones[0].attack > 0.0f && clones[1].attack > 0.0f && enemies[0].hp < 10.0f && enemies[1].hp < 10.0f,
        "both clones copy melee from their own positions");
    enemies.clear();
    for (const Clone& clone : clones) testTarget(clone.feet + glm::vec3(0, 0, -10.0f));
    abilityKey(AK_RMB, true);
    abilityTestHold[AK_RMB] = true;
    abilityUpdate(ChargeTime);
    abilityTestHold[AK_RMB] = false;
    const bool waitsForRelease = enemies[0].hp == 10.0f && enemies[1].hp == 10.0f;
    abilityKey(AK_RMB, false);
    check(waitsForRelease && clones[0].extending && clones[1].extending && enemies[0].hp < 10.0f && enemies[1].hp < 10.0f,
        "both clones copy charged thrust on release");
    player.pos.x -= 10.0f;
    abilityKey(AK_SHIFT, true);
    const glm::vec3 lift = motion(0.016f, glm::vec3(0));
    player.pitch = -0.31f;
    testFrame("shot_ability_13_cloud.ppm");
    player.pitch = 0;
    for (int i = 0; i < 6; ++i) abilityUpdate(0.10f);
    const glm::vec3 cruise = motion(0.016f, glm::vec3(0));
    const bool trail = poofs.size() > 3;
    abilityUpdate(CloudTime - 0.59f);
    check(lift.y > 4 && cruise.z < -12 && cruise.y == 0 && motion(0.016f, glm::vec3(0, -2, 0)).y == -2,
        "cloud lifts cruises and returns to normal physics");
    check(cloneSmoke >= 20 && trail, "clone smoke and cloud trail puffs spawn");
    slamReady = 0.0f;
    abilityKey(AK_Q, true);
    check(cloneSlams.size() == 2, "both active clones copy the giant slam");
    abilityUpdate(3.0f);
    check(cloneTime == 0 && !poofs.empty(), "clones vanish in a puff");
    revertTransform();
}

} // namespace

REGISTER_ABILITY([] {
    AbilityDef d;
    d.id = 13;
    d.name = "SUN WUKONG";
    d.help = "LMB STAFF  HOLD RMB EXTEND  Q GIANT SLAM\nE CLONES  SHIFT CLOUD";
    d.ready = true;
    d.lmb = melee; d.rmb = beginThrust; d.release = release; d.q = giantSlam; d.e = split; d.shift = ride;
    d.update = tick; d.reset = reset; d.unequip = clearRoom; d.enterRoom = clearRoom; d.motionVelocity = motion;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.drawEffects = drawEffects; d.test = test;
    return d;
}());
