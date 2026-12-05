// 능력 13: 여의봉, 분신과 근두운
// 팔·여의봉 모델은 Meshy 로 만들어 tools/wukong_bake.py 로 구웠다. 소리는 Unity AI(ElevenLabs SFX). 근두운은 모델 없이 도형과 파티클
#include "ability_shapes.h"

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
constexpr float ThrustCooldown = 2.0f, StaffDiameter = 0.052f, CloudTime = 1.65f;
constexpr float GiantLength = 23.0f, GiantDiameter = 1.2f, ShockRadius = 4.3f;   // 거대 봉 지름은 눈높이(1.6 m)보다 낮아야 누운 봉의 길이가 보인다
constexpr float RaiseEnd = 0.38f, FallStart = 0.58f, ImpactTime = 1.04f, SlamEnd = 1.48f;
constexpr float SlamSide = 1.4f;      // 봉이 떨어지는 줄을 옆으로 비켜야 누운 봉이 시선과 겹치지 않고 길게 보인다
constexpr float HitStarTime = 0.16f;
constexpr float BlowTime = 0.31f, CloneAppear = 0.70f, TrailLife = 0.9f;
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
glm::vec3 thrustStart{}, thrustEnd{}, thrustHit{}, thrustGrip{}, slamBase{}, slamForward{}, cloneAim{}, cloudDir{};
float cloneAttack = 0;

// 연기 뭉치: 근두운 셰이더 공 하나씩. 분신 등장·퇴장, 근두운 출발·꼬리·흩어짐, Q 착지 먼지에 쓴다
struct Poof { glm::vec3 pos, drift; float age, life, size, seed; bool gold; };
std::vector<Poof> poofs;
std::vector<glm::vec4> hitStars;       // 맞은 자리 별빛: xyz 위치, w 남은 시간
std::vector<glm::vec4> cloudTrail;     // 근두운 금빛 꼬리: xyz 위치, w 찍힌 시각
void poof(glm::vec3 at, float spread, float size, float life, int count, glm::vec3 drift = glm::vec3(0), bool gold = false) {
    for (int i = 0; i < count && poofs.size() < 220; ++i) {
        const glm::vec3 r(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f);
        poofs.push_back({at + r * 2.0f * spread, drift + glm::vec3(r.x, 0.3f + 0.5f * rnd(), r.z) * 2.6f * spread,
            0, life * (0.75f + 0.5f * rnd()), size * (0.7f + 0.6f * rnd()), rnd() * 40.0f, gold});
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
        spawnSparks(center - dir * 0.3f, goldGlow.color, 8, 6.0f);
        poof(center - dir * 0.4f, 0.18f, 0.42f, 0.35f, 3, -dir * 1.5f, true);
        hitStars.push_back(glm::vec4(center - dir * 0.45f, HitStarTime));
    }
    return nearest;
}

void copyStrike(glm::vec3 point, float reach, bool thrust) {
    if (cloneTime <= 0) return;
    cloneAim = point;
    cloneAttack = thrust ? 0.32f : 0.25f;
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 start = cloneFeet(side) + glm::vec3(0, 1.30f, 0);
        const glm::vec3 delta = point - start;
        const float distance = glm::length(delta);
        if (distance < 0.001f) continue;
        const glm::vec3 end = start + delta / distance * std::min(distance + 0.32f, reach + 0.4f);
        hitLine(start, end, thrust ? 0.46f : 0.27f, thrust ? 0.24f : 0.37f);
        spawnSparks(start, goldGlow.color, 6, 3.0f);
    }
}

bool busy() { return charging || slamAge >= 0 || splitAge >= 0; }

void melee() {
    if (busy() || meleeReady > 0) return;
    meleeReady = 0.33f;
    meleePose = 0.28f;
    playSound("wukong/swing", 0.8f, 0.92f + 0.16f * rnd());
    const glm::vec3 start = eyePosition() - glm::vec3(0, 0.17f, 0);
    const glm::vec3 target = hitLine(start, start + forwardDir() * 3.25f, 0.81f, 0.56f);
    if (lastHits) playSound("wukong/hit", 0.9f, 0.95f + 0.1f * rnd());
    copyStrike(target, 3.25f, false);
}

void beginThrust() {
    if (busy() || thrustReady > 0) return;
    charge = 0;
    charging = true;
}

float thrustReach() { return glm::mix(ShortReach, LongReach, charge / ChargeTime); }

void release(AbilityKey key) {
    if (key != AK_RMB || !charging) return;
    const float reach = thrustReach();
    charging = false;
    thrustReady = ThrustCooldown;
    thrustPose = 0.26f;
    thrustStart = eyePosition() - glm::vec3(0, 0.10f, 0);
    thrustEnd = clippedEnd(thrustStart, thrustStart + forwardDir() * reach);
    thrustGrip = clippedEnd(thrustStart, thrustStart + sideOf(flatForward()) * 0.22f +
        forwardDir() * 0.62f - glm::vec3(0, 0.28f, 0));
    const glm::vec3 point = hitLine(thrustStart, thrustEnd, glm::mix(0.85f, 1.37f, charge / ChargeTime), 0.26f);
    thrustHit = lastHits ? point : thrustEnd;
    if (lastHits) playSound("wukong/hit", 1.0f, 0.85f);
    copyStrike(point, reach, true);
    spawnSparks(thrustHit, goldGlow.color, 14, 6.0f);
    poof(thrustHit, 0.25f, 0.6f, 0.45f, 5, -forwardDir() * 1.5f, true);
    const glm::vec3 side = sideOf(flatForward());      // 봉이 뚫고 간 길을 따라 금빛 구름이 양옆으로 갈라진다
    for (float d = 1.6f; d < glm::distance(thrustStart, thrustHit) - 0.5f; d += 1.7f)
        poof(thrustStart + forwardDir() * d, 0.08f, 0.32f, 0.4f, 2, side * (rnd() < 0.5f ? -2.0f : 2.0f), true);
    playSound("wukong/extend", 0.9f, glm::mix(1.15f, 0.9f, charge / ChargeTime));
}

struct StaffPose { glm::vec3 start, end; float diameter, tilt; };

StaffPose giantPose(float age) {
    const float growth = glm::smoothstep(0.0f, RaiseEnd, age);
    const float shrink = 1.0f - glm::smoothstep(ImpactTime + 0.18f, SlamEnd, age);
    const float size = growth * shrink;
    const float falling = glm::clamp((age - FallStart) / (ImpactTime - FallStart), 0.0f, 1.0f);
    const float tilt = 0.50f * (1.0f - growth) + PI * 0.50f * powf(falling, 1.65f);
    const float diameter = glm::mix(StaffDiameter, GiantDiameter, size);
    const glm::vec3 start = slamBase + glm::vec3(0, diameter * 0.52f, 0);
    const glm::vec3 axis = slamForward * sinf(tilt) + glm::vec3(0, std::max(0.0f, cosf(tilt)), 0);
    const glm::vec3 end = clippedEnd(start, start + axis * glm::mix(1.6f, GiantLength, size));
    return {start, end, diameter, tilt};
}

void giantSlam() {
    if (slamReady > 0 || splitAge >= 0) return;
    charging = false;
    thrustPose = 0;
    slamReady = 11.0f;
    slamAge = 0;
    playSound("wukong/extend", 0.8f, 0.6f);      // 봉이 하늘로 커지는 소리 (늘어나는 소리를 낮게)
    slamForward = flatForward();
    const glm::vec3 start = player.pos + glm::vec3(0, 1.0f, 0);
    const glm::vec3 spot = clippedEnd(start, start + slamForward * 4.0f + sideOf(slamForward) * SlamSide);
    slamBase = spot - glm::vec3(0, 1.0f, 0);
    const float ground = groundHeightAt(slamBase, 0.18f);
    if (fabsf(ground - slamBase.y) < 4.0f) slamBase.y = ground;
    spawnSparks(slamBase + glm::vec3(0, 0.16f, 0), goldGlow.color, 20, 3.3f);
}

void giantHit() {
    const StaffPose pose = giantPose(ImpactTime);
    playSound("wukong/slam");
    const float reach = glm::distance(pose.start, pose.end);
    if (reach < 0.1f) return;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemyCenter(enemy);
        const float along = glm::clamp(glm::dot(center - pose.start, slamForward), 0.0f, reach);
        const glm::vec3 nearest = pose.start + slamForward * along;
        const glm::vec3 delta = center - nearest;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float distance = glm::length(flat);
        if (distance > ShockRadius || fabsf(delta.y) > 2.2f || segmentBlocked(nearest, center)) continue;
        const glm::vec3 dir = distance > 0.01f ? flat / distance : slamForward;
        const bool direct = distance <= pose.diameter * 0.5f + ENEMY_R && fabsf(delta.y) <= 1.40f;
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, direct ? 3.35f : 0.85f, dir);
        if (!direct && lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + dir * 2.1f) - center;
        spawnSparks(center, goldGlow.color, direct ? 16 : 8, 5.0f);
    }
    const int bursts = std::max(1, (int)ceilf(reach / 1.8f));
    for (int i = 0; i <= bursts; ++i) {
        const glm::vec3 at = glm::mix(pose.start, pose.end, float(i) / bursts);
        spawnSparks(at, goldGlow.color, 10, 7.0f);
        poof(at - glm::vec3(0, 0.3f, 0), 0.7f, 1.3f, 0.9f, 2, sideOf(slamForward) * (rnd() < 0.5f ? -1.5f : 1.5f));
    }
}

void split() {
    if (cloneReady > 0 || slamAge >= 0) return;
    cloneReady = 11.0f;
    splitAge = 0;
    charging = false;
    thrustPose = 0;
}

void spawnClones() {
    cloneTime = 4.5f;
    playSound("wukong/clone");
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 feet = cloneFeet(side);
        spawnSparks(feet + glm::vec3(0, 0.8f, 0), goldGlow.color, 23, 4.3f);
        spawnSparks(feet + glm::vec3(0, 0.2f, 0), edge.color, 14, 6.5f);
        poof(feet + glm::vec3(0, 0.9f, 0), 0.5f, 1.05f, 0.7f, 7);
        poof(feet + glm::vec3(0, 0.15f, 0), 0.9f, 0.8f, 0.6f, 6, glm::vec3(0, -0.4f, 0));      // 발밑으로 퍼지는 연기
    }
}

void vanishClones() {
    playSound("wukong/vanish", 0.8f);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 feet = cloneFeet(side);
        poof(feet + glm::vec3(0, 0.9f, 0), 0.45f, 1.0f, 0.55f, 7);
        spawnSparks(feet + glm::vec3(0, 1.0f, 0), goldGlow.color, 12, 2.6f);
    }
}

void ride() {
    if (cloudReady > 0) return;
    cloudReady = 7.0f;
    cloudTime = CloudTime;
    playSound("wukong/cloud", 0.9f);
    cloudDir = flatForward();
    poof(player.pos - glm::vec3(0, 0.6f, 0), 0.6f, 0.8f, 0.5f, 6, glm::vec3(0, -0.6f, 0), true);
    spawnSparks(player.pos - cloudDir * 0.9f - glm::vec3(0, 0.5f, 0), goldGlow.color, 10, 4.0f);     // 눈앞에서 터지면 화면을 덮는다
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
    return glm::vec3(cloudDir.x * 13.5f * fade, lift + rise * 4.5f, cloudDir.z * 13.5f * fade);
}

void clearRoom() {
    meleePose = thrustPose = cloneTime = cloudTime = cloneAttack = charge = trailWait = 0;
    slamAge = splitAge = -1;
    charging = false;
    poofs.clear();
    cloudTrail.clear();
    hitStars.clear();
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
    for (glm::vec4& star : hitStars) star.w -= dt;
    hitStars.erase(std::remove_if(hitStars.begin(), hitStars.end(), [](const glm::vec4& q) { return q.w <= 0; }), hitStars.end());
    cloudTrail.erase(std::remove_if(cloudTrail.begin(), cloudTrail.end(),
        [](const glm::vec4& q) { return (float)globalTime - q.w > TrailLife; }), cloudTrail.end());
    for (Poof& p : poofs) { p.age += dt; p.pos += p.drift * dt; p.drift *= expf(-2.5f * dt); }
    poofs.erase(std::remove_if(poofs.begin(), poofs.end(), [](const Poof& p) { return p.age >= p.life; }), poofs.end());
    const bool hadClones = cloneTime > 0;
    for (float* timer : {&meleeReady, &thrustReady, &slamReady, &cloneReady, &cloudReady,
        &meleePose, &thrustPose, &cloneTime, &cloneAttack}) *timer = std::max(0.0f, *timer - dt);
    if (hadClones && cloneTime <= 0) vanishClones();
    if (charging && abilityHeld(AK_RMB)) charge = std::min(ChargeTime, charge + dt);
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
            trailWait = 0.03f;
            cloudTrail.push_back(glm::vec4(player.pos - cloudDir * 1.6f - glm::vec3(0, 0.2f, 0), (float)globalTime));
        }
        if (cloudTime <= 0) {           // 다 타면 구름이 흩어진다
            playSound("wukong/land", 0.85f);
            poof(player.pos - glm::vec3(0, 0.3f, 0), 0.6f, 0.7f, 0.5f, 6, glm::vec3(0), true);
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
uniform float uTime, uSeed, uStyle;
out vec3 vPos, vNormal, vObj;
void main() {
    vObj = aPos * 2.0 + vec3(uSeed, uSeed * 1.7, uSeed * 0.6);
    float bump = fbm(vObj * 1.4 + vec3(0.0, uTime * 0.9, uTime * 0.5));
    float amp = uStyle > 0.5 ? 0.16 : 0.42;                 // 금빛 구름은 덜 울퉁불퉁하게
    vec4 w = uModel * vec4(aPos * (1.0 - amp / 3.0 + amp * bump), 1.0);
    vPos = w.xyz;
    vNormal = normalize(uNormalMat * aNormal);
    gl_Position = uVP * w;
}
)";
const char* CLOUD_FS = R"(
in vec3 vPos, vNormal, vObj;
uniform vec3 uEye;
uniform float uTime, uFade, uStyle;
out vec4 frag;
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEye - vPos);
    float facing = abs(dot(N, V));
    float n = fbm(vObj * 1.7 + vec3(uTime * 0.35, -uTime * 0.6, uTime * 0.2));
    if (uStyle > 0.5) {      // 근두운: 서유기 그림 같은 노란 상서구름. 3단 만화 음영 + 짙은 주황 테두리
        float light = N.y * 0.6 + 0.35 + 0.3 * (n - 0.5);
        vec3 c = light > 0.55 ? vec3(1.0, 0.80, 0.30) : light > 0.12 ? vec3(0.98, 0.56, 0.14) : vec3(0.78, 0.30, 0.08);
        if (uStyle > 1.5) c = light > 0.4 ? vec3(0.98, 0.50, 0.12) : vec3(0.76, 0.26, 0.06);    // 말림은 한 톤 짙게
        c = mix(vec3(0.55, 0.18, 0.06), c, smoothstep(0.16, 0.30, facing));
        frag = vec4(c * 0.48, uFade);
        return;
    }
    float sun = clamp(N.y * 0.7 + 0.45, 0.0, 1.0);                       // 위는 밝고 아래는 보랏빛 그늘
    vec3 body = mix(vec3(0.58, 0.54, 0.66), vec3(1.0, 0.97, 0.90), sun) * (0.45 + 0.95 * n);
    vec3 gold = vec3(1.0, 0.66, 0.22);
    float rim = pow(1.0 - facing, 3.0);
    float vein = smoothstep(0.58, 0.70, n) * (1.0 - smoothstep(0.70, 0.82, n));    // 흐르는 금빛 결
    vec3 col = (body + gold * (rim * 1.1 + vein * 0.6)) * 0.52;     // 장면 노출이 높아 조명 없는 색을 낮춘다 (안 그러면 하얗게 날아간다)
    float alpha = smoothstep(0.08, 0.5, facing * (0.45 + 1.1 * n));       // 가장자리는 노이즈로 녹는다
    alpha = max(alpha, rim * 0.55 * n);
    frag = vec4(col, alpha * uFade);
}
)";

struct CloudGpu { bool tried = false; GLuint prog = 0; Mesh ball; GLint model, vp, normalMat, time, seed, eye, fade, style; } cloudGpu;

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
    cloudGpu.time = loc("uTime"); cloudGpu.seed = loc("uSeed"); cloudGpu.eye = loc("uEye"); cloudGpu.fade = loc("uFade"); cloudGpu.style = loc("uStyle");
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

// 근두운이 나타나고 사라지는 정도 (0~1)
float cloudFade() {
    return cloudTime <= 0 ? 0.0f :
        glm::smoothstep(0.0f, 0.28f, cloudTime) * glm::smoothstep(CloudTime, CloudTime - 0.15f, cloudTime);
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
    // style 0 연기 (반투명), 1 금빛 구름 몸통, 2 금빛 말림. 금빛은 거의 불투명이라 깊이를 써서 공끼리 앞뒤가 맞게
    void ball(const glm::mat4& m, float seed, float fade, int style = 0) const {
        glUniform1f(cloudGpu.style, (float)style);
        glDepthMask(style > 0 ? GL_TRUE : GL_FALSE);
        const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(m)));
        glUniformMatrix4fv(cloudGpu.model, 1, GL_FALSE, glm::value_ptr(m));
        glUniformMatrix3fv(cloudGpu.normalMat, 1, GL_FALSE, glm::value_ptr(normalMat));
        glUniform1f(cloudGpu.seed, seed);
        glUniform1f(cloudGpu.fade, fade);
        glDrawArrays(GL_TRIANGLES, 0, cloudGpu.ball.count);
    }
    ~CloudPass() {
        glBindVertexArray(0);
        glDepthMask(GL_FALSE);                              // 반투명 패스는 깊이 쓰기 꺼짐
        glUseProgram(previous);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);                  // render.cpp 가 넘겨준 상태로
        if (!cull) glDisable(GL_CULL_FACE);
    }
};

// 구름 한 덩이 = 공 11개 (가운데 몸통, 위 뭉치 5, 뒤로 가늘어지는 꼬리 5). 모델 +Z 가 나는 방향
void cloud(const CloudPass& pass, const glm::mat4& model, float fade) {
    // 소용돌이 말림: 작은 공을 나선으로 줄 세운다 (s = +1 앞으로 말림, -1 뒤로)
    const auto curl = [&](glm::vec3 c, float r0, float s, float seed) {
        constexpr int Beads = 18;
        for (int k = 0; k < Beads; ++k) {
            const float u = float(k) / (Beads - 1), angle = u * 2.1f * PI, r = r0 * (1.0f - 0.8f * u);
            const glm::vec3 p = c + glm::vec3(0, r * sinf(angle), s * r * cosf(angle));
            pass.ball(model * glm::translate(glm::mat4(1), p) * glm::scale(glm::mat4(1), glm::vec3(0.16f - 0.08f * u)), seed + k, fade, 2);
        }
    };
    curl({-0.62f, 0.10f, 0.70f}, 0.26f, 1.0f, 50.0f);
    curl({0.62f, 0.10f, 0.70f}, 0.26f, 1.0f, 70.0f);
    curl({0.20f, 0.12f, -2.05f}, 0.30f, -1.0f, 90.0f);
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
        pass.ball(model * glm::translate(glm::mat4(1), puff.pos) * glm::scale(glm::mat4(1), puff.size), seed += 3.1f, fade, 1);
}

// 가산 패스(장면 셰이더) 위에 금빛 막대로 그리는 것들: 근두운 속도선, 분신이 나타날 때 빛기둥
// LMB 베기 자국이 지나는 곡선 (카메라 공간). u 0 = 오른쪽 위, 1 = 왼쪽 아래
glm::vec3 slashAt(float u) {
    const float a = glm::mix(0.95f, -1.15f, u);
    return glm::vec3(sinf(a) * 1.25f, 0.05f + cosf(a) * 0.35f - 0.45f, -1.55f + 0.25f * fabsf(sinf(a)));
}

// RMB 모을 때 봉 끝 (카메라 공간, drawHand 와 같은 식에서 화면 흔들림 bob 만 뺐다)
glm::vec3 chargeTip() {
    const float ratio = charge / ChargeTime;
    const glm::vec3 right(0.34f, -0.43f, -0.62f), left(glm::mix(-0.16f, 0.17f, ratio), glm::mix(-0.20f, -0.31f, ratio), -1.0f - 0.13f * ratio);
    return left + glm::normalize(left - right) * (0.54f + ratio * 1.04f);
}

void glowLines() {
    const glm::vec3 eye = eyePosition();
    const glm::mat4 invView = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
    const auto cam = [&](glm::vec3 p) { return glm::vec3(invView * glm::vec4(p, 1)); };
    // LMB 베기 자국 가운데의 밝은 심 (몸통은 toonStrokes 의 금빛 구슬)
    if (meleePose > 0) {
        const float progress = 1.0f - meleePose / 0.28f;
        const float head = glm::smoothstep(0.0f, 0.55f, progress), tail = glm::smoothstep(0.2f, 1.0f, progress);
        for (int i = 0; i < 14; ++i) {
            const float u0 = glm::mix(tail, head, i / 14.0f), u1 = glm::mix(tail, head, (i + 1) / 14.0f);
            Material core = goldGlow;
            core.color = glm::vec3(1.0f, 0.95f, 0.75f) * 2.2f * (1.0f - progress);
            rod(glm::mat4(1), cam(slashAt(u0)), cam(slashAt(u1)), 0.012f + 0.02f * sinf(PI * (i + 0.5f) / 14.0f), core);
        }
    }
    // 다 모은 봉 끝: 빛나는 심이 두근거린다
    if (charging && charge >= ChargeTime) {
        Material core = goldGlow;
        core.color = glm::vec3(1.0f, 0.92f, 0.6f) * (2.0f + 1.5f * sinf((float)globalTime * 30.0f));
        const glm::vec3 tip = chargeTip();
        rod(glm::mat4(1), cam(tip - glm::vec3(0, 0, 0.02f)), cam(tip + glm::vec3(0, 0, 0.02f)), 0.16f, core);
    }
    // 찌른 직후: 봉이 지나간 길의 밝은 줄
    if (thrustPose > 0) {
        const float t = 1.0f - thrustPose / 0.26f;
        Material beam = goldGlow;
        beam.color = glm::vec3(1.0f, 0.9f, 0.6f) * 2.0f * (1.0f - t);
        rod(glm::mat4(1), thrustGrip, thrustHit, 0.06f * (1.0f - t) + 0.01f, beam);
    }
    // 맞은 자리 별빛: 카메라를 보는 짧은 빛살 8개가 확 퍼졌다 줄어든다
    const glm::vec3 camRight(invView[0]), camUp(invView[1]);
    for (const glm::vec4& star : hitStars) {
        const float t = 1.0f - star.w / HitStarTime, length = 0.25f + 0.55f * sinf(PI * std::min(1.0f, t * 1.4f));
        Material ray = goldGlow;
        ray.color = glm::vec3(1.0f, 0.88f, 0.5f) * 2.4f * (1.0f - t);
        for (int k = 0; k < 8; ++k) {
            const float a = k * PI / 4 + 0.3f, reach = k % 2 ? 0.6f : 1.0f;
            const glm::vec3 d = camRight * cosf(a) + camUp * sinf(a);
            rod(glm::mat4(1), glm::vec3(star) + d * 0.08f, glm::vec3(star) + d * length * reach, 0.05f * (1.0f - t), ray);
        }
    }
    // 근두운 금빛 꼬리: 지나간 자리를 이어 가늘어지며 사라지는 띠 (가운데 굵은 금, 양옆 가는 줄)
    for (size_t i = 1; i < cloudTrail.size(); ++i) {
        const glm::vec3 a = glm::vec3(cloudTrail[i - 1]), b = glm::vec3(cloudTrail[i]);
        if (glm::distance(a, b) > 3.0f) continue;          // 방을 옮기거나 순간이동한 틈은 잇지 않는다
        const float life = 1.0f - ((float)globalTime - cloudTrail[i].w) / TrailLife;
        if (life <= 0) continue;
        const glm::vec3 side = glm::length(glm::vec2(b.x - a.x, b.z - a.z)) > 0.01f ? sideOf(glm::normalize(glm::vec3(b.x - a.x, 0, b.z - a.z))) : glm::vec3(1, 0, 0);
        Material core = goldGlow, edgeLine = goldGlow;
        core.color *= 1.6f * life;
        edgeLine.color = glm::vec3(1.0f, 0.86f, 0.5f) * 1.2f * life;
        rod(glm::mat4(1), a, b, 0.17f * life, core);
        for (float s : {-1.0f, 1.0f}) rod(glm::mat4(1), a + side * s * 0.6f, b + side * s * 0.6f, 0.05f * life, edgeLine);
    }
    const float cloneAge = 4.5f - cloneTime;
    if (cloneTime > 0 && cloneAge < 0.4f) {
        const float t = cloneAge / 0.4f;
        Material pillar = goldGlow;
        pillar.color *= 1.0f - t;
        for (float side : {-1.0f, 1.0f}) {
            const glm::vec3 feet = cloneFeet(side);
            rod(glm::mat4(1), feet, feet + glm::vec3(0, 1.0f + 5.0f * t, 0), 0.45f * (1.0f - t) + 0.05f, pillar);
        }
    }
}

// 근두운과 같은 만화풍 금빛 구슬로 그리는 LMB·RMB 효과 (테두리가 있어 밝은 방에서도 보인다)
void toonStrokes(const CloudPass& pass) {
    const glm::vec3 eye = eyePosition();
    const glm::mat4 invView = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
    const auto bead = [&](glm::vec3 viewPos, float size, float seed, int style) {
        pass.ball(invView * glm::translate(glm::mat4(1), viewPos) * glm::scale(glm::mat4(1), glm::vec3(size)), seed, 1.0f, style);
    };
    // LMB: 초승달 모양 베기 자국. 앞머리가 휘두르는 봉 끝을 따라가고, 꼬리부터 가늘어지며 사라진다
    if (meleePose > 0) {
        const float progress = 1.0f - meleePose / 0.28f;
        const float head = glm::smoothstep(0.0f, 0.55f, progress), tail = glm::smoothstep(0.2f, 1.0f, progress);
        constexpr int Beads = 40;
        for (int i = 0; i < Beads; ++i) {
            const float k = (i + 0.5f) / Beads, u = glm::mix(tail, head, k);
            const float width = sinf(PI * powf(k, 0.7f)) * (1.0f - 0.5f * progress);      // 앞쪽이 두툼한 초승달
            if (width < 0.05f) continue;
            bead(slashAt(u), 0.04f + 0.17f * width, 200.0f + i, 1);
        }
    }
    // RMB 모으는 중: 금빛 구름 말림 세 갈래가 봉 끝으로 감겨 들어간다
    if (charging) {
        const float ratio = charge / ChargeTime;
        const glm::vec3 tip = chargeTip();
        for (int arm = 0; arm < 3; ++arm)
            for (int k = 0; k < 9; ++k) {
                const float u = k / 9.0f;
                const float a = arm * 2.0f * PI / 3 + u * 2.4f + (float)globalTime * (5.0f + 9.0f * ratio);
                const float r = (0.07f + 0.30f * (1.0f - 0.65f * ratio)) * (1.0f - 0.8f * u);
                bead(tip + glm::vec3(cosf(a) * r, sinf(a) * r, 0.03f * u), (0.04f + 0.05f * ratio) * (1.0f - 0.6f * u), 300.0f + arm * 9 + k, 2);
            }
        bead(tip, 0.04f + 0.10f * ratio, 330.0f, 1);
    }
    // RMB 놓은 직후: 맞은 자리에서 금빛 구슬 고리가 퍼진다 (봉 방향에 수직)
    if (thrustPose > 0) {
        const float t = 1.0f - thrustPose / 0.26f;
        const glm::vec3 dir = glm::normalize(thrustEnd - thrustStart);
        const glm::vec3 x = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0))), y = glm::cross(x, dir);
        const float radius = 0.3f + 1.2f * glm::smoothstep(0.0f, 1.0f, t);
        const float size = std::min(0.45f, 0.3f * radius) * powf(1.0f - t, 0.3f);       // 구슬 간격(반지름의 0.16배)보다 굵게 → 끊기지 않는 고리
        if (size > 0.02f)
            for (int i = 0; i < 40; ++i) {
                const float a = i * 2.0f * PI / 40;
                pass.ball(glm::translate(glm::mat4(1), thrustHit + (x * cosf(a) + y * sinf(a)) * radius) *
                    glm::scale(glm::mat4(1), glm::vec3(size)), 400.0f + i, 1.0f, i % 2 ? 1 : 2);
            }
    }
}

void drawEffects() {
    if (shadowPass) return;
    glowLines();
    const bool flying = cloudTime > 0;
    if ((!flying && poofs.empty() && meleePose <= 0 && !charging && thrustPose <= 0) || !cloudShaderReady()) return;
    const CloudPass pass;
    if (flying) {       // 거의 불투명한 금빛 구름이 깊이를 먼저 쓰고, 반투명 연기는 그 뒤에
        const float fade = cloudFade();
        cloud(pass, glm::translate(glm::mat4(1), player.pos - glm::vec3(0, 0.16f, 0)) *
            glm::rotate(glm::mat4(1), atan2f(cloudDir.x, cloudDir.z), glm::vec3(0, 1, 0)), fade);
        // 1인칭: 화면 아래에 구름 앞머리와 말림이 보이게 (꼬리는 카메라 뒤로)
        const glm::vec3 eye = eyePosition();
        const glm::mat4 invView = glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
        cloud(pass, invView * glm::translate(glm::mat4(1), {0, -1.20f, -0.75f}) * glm::rotate(glm::mat4(1), PI, glm::vec3(0, 1, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(1.3f, 0.7f, 1.0f)), fade);
    }
    toonStrokes(pass);
    for (const Poof& p : poofs) {
        const float t = p.age / p.life;
        const float size = p.size * (0.45f + 0.55f * (1.0f - (1.0f - t) * (1.0f - t)));
        pass.ball(glm::translate(glm::mat4(1), p.pos) * glm::scale(glm::mat4(1), glm::vec3(size)), p.seed,
            glm::smoothstep(0.0f, 0.06f, p.age) * (1.0f - glm::smoothstep(0.35f, 1.0f, t)) * 0.85f *
            glm::mix(0.25f, 1.0f, glm::smoothstep(1.2f, 3.0f, glm::distance(eyePosition(), p.pos))), p.gold ? 1 : 0);   // 눈앞 연기는 화면을 덮지 않게 옅게
    }
}

void drawWorld() {
    if (thrustPose > 0) {
        const float stretch = glm::smoothstep(0.0f, 0.13f, thrustPose) *
            glm::smoothstep(0.0f, 0.055f, 0.26f - thrustPose);
        const glm::vec3 end = clippedEnd(thrustGrip, thrustEnd);
        staff(glm::mat4(1), thrustGrip, glm::mix(thrustGrip, end, std::max(stretch, 0.09f)), StaffDiameter);
    }
    if (slamAge >= 0) {
        const StaffPose pose = giantPose(slamAge);
        staff(glm::mat4(1), pose.start, pose.end, pose.diameter);
        if (!shadowPass && slamAge >= ImpactTime) {
            const StaffPose impact = giantPose(ImpactTime);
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
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 feet = cloneFeet(side), forward = flatForward();
        const glm::mat4 model = glm::translate(glm::mat4(1), feet) *
            glm::rotate(glm::mat4(1), atan2f(forward.x, forward.z), glm::vec3(0, 1, 0));
        // Meshy 전신 (발바닥 0, 깃털 끝까지 키 1) → 깃털 빼고 약 1.8 m. 나타날 때 0.2초 동안 커진다
        // 칠 때: 적 쪽으로 몸을 돌리고, 앞으로 내딛으며 상체를 숙인다 (리깅이 없어 몸 전체를 기울인다)
        const float pop = glm::mix(0.6f, 1.0f, glm::smoothstep(4.5f, 4.3f, cloneTime)) *
            glm::mix(0.35f, 1.0f, glm::smoothstep(0.0f, 0.2f, cloneTime));          // 사라질 때 연기 속으로 줄어든다
        const float strike = cloneAttack > 0 ? sinf(PI * glm::clamp(cloneAttack / 0.32f, 0.0f, 1.0f)) : 0.0f;
        const glm::vec3 toAim = cloneAim - feet;
        const float turn = strike > 0 && glm::length(glm::vec2(toAim.x, toAim.z)) > 0.1f ?
            atan2f(toAim.x, toAim.z) - atan2f(forward.x, forward.z) : 0.0f;
        const glm::mat4 body = glm::translate(model, glm::vec3(0, 0, 0.35f * strike)) *
            glm::rotate(glm::mat4(1), glm::mix(0.0f, atan2f(sinf(turn), cosf(turn)), strike), glm::vec3(0, 1, 0)) *
            glm::rotate(glm::mat4(1), 0.22f * strike, glm::vec3(1, 0, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(CloneHeight * pop));
        drawModel(part("body"), body, cloneMat);
        if (cloneAttack > 0) {
            const glm::vec3 start = feet + forward * 0.38f + glm::vec3(0, 1.0f, 0);
            const glm::vec3 end = clippedEnd(start, glm::mix(start, cloneAim, 0.60f + cloneAttack));
            staff(glm::mat4(1), start, end, StaffDiameter);
        } else {
            staff(model, {-0.78f, 0.86f, 0.30f}, {0.80f, 1.02f, 0.30f}, StaffDiameter);    // 두 주먹 앞으로 가로질러 든다
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const float melee = sinf(PI * meleePose / 0.28f), reach = charging ? charge / ChargeTime : 0.0f;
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
        // 근두운: 오른손은 봉을 옆구리에 끼고 앞을 겨누고, 왼손은 나는 쪽으로 쭉 뻗는다 (치거나 모으는 중이면 전투 자세)
        const float ride = meleePose > 0 || thrustPose > 0 || charging ? 0.0f : cloudFade();
        const glm::vec3 shoulder = bob + glm::vec3(0.40f, -0.36f, -0.56f), brow = bob + glm::vec3(-0.24f, -0.10f, -1.02f);
        arm(view, rightElbow, glm::mix(right, shoulder, ride), false);
        arm(view, leftElbow, glm::mix(left, brow, ride), true);
        if (thrustPose <= 0) {
            const glm::vec3 axis = glm::normalize(left - right);
            const glm::vec3 a = right - axis * 0.33f, b = left + axis * (0.54f + reach * 1.04f);
            staff(view, glm::mix(a, shoulder + glm::vec3(0.06f, -0.06f, 0.0f), ride),
                glm::mix(b, shoulder + glm::vec3(-0.22f, 0.10f, -1.70f), ride), StaffDiameter);
        }
    }
}

// 근두운: 시야각을 넓혀 속도감 (탈 때 확 넓어지고 내릴 때 돌아온다)
float fovOverride() { return cloudTime > 0 ? gfx.fov + 14.0f * cloudFade() : 0.0f; }

void drawHud(Batch2D& b, int w, int h) {
    if (!charging && cloudTime <= 0) return;
    const float ratio = charging ? charge / ChargeTime : cloudTime / CloudTime;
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
    const StaffPose raised = giantPose(slamAge);
    testFrame("shot_ability_13_raise.ppm");
    abilityUpdate(0.42f);
    const StaffPose falling = giantPose(slamAge);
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
    check(giantPose(ImpactTime).end.z > -12.0f && enemies[0].hp < 7 && enemies[1].hp == 10,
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
    abilityKey(AK_LMB, true);
    check(blewHair && splitAge < 0 && cloneTime > 4.4f && enemies[0].hp < 8.8f, "two clones appear after the hair blow and focus a close enemy");
    testFrame("shot_ability_13_clones.ppm");
    const size_t cloneSmoke = poofs.size();
    abilityKey(AK_SHIFT, true);
    const glm::vec3 lift = motion(0.016f, glm::vec3(0));
    player.pitch = -0.31f;
    testFrame("shot_ability_13_cloud.ppm");
    player.pitch = 0;
    abilityUpdate(0.60f);
    const glm::vec3 cruise = motion(0.016f, glm::vec3(0));
    const bool trail = !cloudTrail.empty();
    abilityUpdate(1.10f);
    check(lift.y > 4 && cruise.z < -12 && cruise.y == 0 && motion(0.016f, glm::vec3(0, -2, 0)).y == -2,
        "cloud lifts cruises and returns to normal physics");
    check(cloneSmoke >= 20 && trail, "clone smoke and golden cloud trail spawn");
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
    d.update = tick; d.reset = reset; d.unequip = clearRoom; d.enterRoom = clearRoom; d.motionVelocity = motion; d.cameraFovOverride = fovOverride;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.drawEffects = drawEffects; d.test = test;
    return d;
}());
