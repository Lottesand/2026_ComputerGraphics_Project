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
    shaftMat = modelMaterial({1.0f, 0.72f, 0.66f});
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
constexpr float GiantLength = 23.0f, GiantDiameter = 1.75f, ShockRadius = 4.3f;
constexpr float RaiseEnd = 0.38f, FallStart = 0.58f, ImpactTime = 1.04f, SlamEnd = 1.48f;
constexpr float BlowTime = 0.31f, CloneAppear = 0.70f;
const Material bronze{{0.56f, 0.36f, 0.16f}, 0.59f, 47, 0.022f, PAT_BRUSHED};
const Material edge{{0.86f, 0.60f, 0.26f}, 0.64f, 51, 0.07f, PAT_PLAIN};
const Material armor{{0.24f, 0.27f, 0.27f}, 0.41f, 41, 0, PAT_BRUSHED};
const Material cord{{0.44f, 0.12f, 0.11f}, 0.28f, 21, 0.03f, PAT_PLAIN};
const Material fur{{0.40f, 0.28f, 0.20f}, 0.20f, 20, 0, PAT_NOISE};
const Material skin{{0.68f, 0.47f, 0.35f}, 0.25f, 26, 0.018f, PAT_PLAIN};
const Material mist{{0.95f, 0.98f, 1.0f}, 0.24f, 24, 0.29f, PAT_PLAIN};
const Material goldGlow{{1.0f, 0.68f, 0.23f}, 0.30f, 20, 0.8f, PAT_PLAIN};
const Material breathGlow{{0.81f, 0.68f, 1.0f}, 0.19f, 20, 0.56f, PAT_PLAIN};

float meleeReady = 0, thrustReady = 0, slamReady = 0, cloneReady = 0, cloudReady = 0;
float meleePose = 0, thrustPose = 0, slamAge = -1, splitAge = -1, cloneTime = 0, cloudTime = 0;
float charge = 0, trailWait = 0;
bool charging = false;
glm::vec3 thrustStart{}, thrustEnd{}, thrustGrip{}, slamBase{}, slamForward{}, cloneAim{}, cloudDir{};
float cloneAttack = 0;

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

glm::vec3 hitLine(glm::vec3 start, glm::vec3 end, float damage, float padding) {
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
        spawnSparks(center, edge.color, 8, 4.0f);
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
    copyStrike(point, reach, true);
    spawnSparks(thrustEnd, goldGlow.color, 12, 4.8f);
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
    const glm::vec3 spot = clippedEnd(start, start + slamForward * 4.0f + sideOf(slamForward) * 0.62f);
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
    for (int i = 0; i <= bursts; ++i)
        spawnSparks(glm::mix(pose.start, pose.end, float(i) / bursts), goldGlow.color, 10, 7.0f);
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
    for (float side : {-1.0f, 1.0f}) spawnSparks(cloneFeet(side) + glm::vec3(0, 0.8f, 0), goldGlow.color, 23, 4.3f);
}

void ride() {
    if (cloudReady > 0) return;
    cloudReady = 7.0f;
    cloudTime = CloudTime;
    playSound("wukong/cloud", 0.9f);
    cloudDir = flatForward();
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
}

void reset() { clearRoom(); meleeReady = thrustReady = slamReady = cloneReady = cloudReady = 0; }

void tick(float dt) {
    for (float* timer : {&meleeReady, &thrustReady, &slamReady, &cloneReady, &cloudReady,
        &meleePose, &thrustPose, &cloneTime, &cloneAttack}) *timer = std::max(0.0f, *timer - dt);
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
            spawnSparks(player.pos - cloudDir * 0.65f, mist.color, 7, 0.9f);
            spawnSparks(player.pos - cloudDir * 0.4f - glm::vec3(0, 0.2f, 0), goldGlow.color, 2, 1.4f);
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
    const float cap = std::min(CapLength * diameter, length * 0.45f);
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

void cloud(const glm::mat4& model) {
    oval(model, {0, 0, 0}, {1.92f, 0.46f, 1.65f}, mist);
    int puff = 0;
    for (glm::vec3 p : {glm::vec3(-0.58f, -0.06f, -0.29f), {0.61f, 0.02f, -0.22f},
            {-0.34f, 0.12f, 0.23f}, {0.36f, 0.06f, 0.29f}, {0.02f, 0.10f, 0.46f}}) {
        const float breathe = 1.0f + 0.10f * sinf(globalTime * 5.0f + 1.7f * puff++);   // 뭉게뭉게 부풀었다 줄었다
        oval(model, p + glm::vec3(0, 0.03f * breathe, 0), glm::vec3(0.70f, 0.48f, 0.67f) * breathe, mist);
    }
    for (int i = 0; i < 5; ++i) {
        const float t = i / 5.0f;
        const float scale = 1.0f - t;
        oval(model, {0.16f * t, -0.05f - 0.15f * t, -0.66f - 1.58f * t},
            {0.71f * scale, 0.32f * scale, 0.71f - 0.26f * t}, mist);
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
    if (cloudTime > 0) {
        const glm::mat4 model = glm::translate(glm::mat4(1), player.pos - glm::vec3(0, 0.16f, 0)) *
            glm::rotate(glm::mat4(1), atan2f(cloudDir.x, cloudDir.z), glm::vec3(0, 1, 0));
        cloud(model);
    }
    if (cloneTime <= 0) return;
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 feet = cloneFeet(side), forward = flatForward();
        const glm::mat4 model = glm::translate(glm::mat4(1), feet) *
            glm::rotate(glm::mat4(1), atan2f(forward.x, forward.z), glm::vec3(0, 1, 0));
        oval(model, {0, 0.98f, 0}, {0.68f, 0.70f, 0.41f}, armor);
        oval(model, {0, 1.50f, 0}, {0.42f, 0.50f, 0.39f}, fur);
        oval(model, {0, 1.48f, 0.18f}, {0.26f, 0.27f, 0.17f}, skin);
        rod(model, {-0.26f, 0.72f, 0.06f}, {0.27f, 0.72f, 0.06f}, 0.12f, cord);
        for (float limb : {-1.0f, 1.0f}) {
            rod(model, {limb * 0.16f, 0.77f, 0}, {limb * 0.18f, 0.24f, 0.04f}, 0.19f, armor);
            arm(model, {limb * 0.33f, 1.11f, 0}, {limb * 0.31f, 0.98f, 0.38f}, limb > 0);
            oval(model, {limb * 0.35f, 1.22f, 0}, {0.27f, 0.20f, 0.37f}, bronze);
            oval(model, {limb * 0.08f, 1.52f, 0.257f}, {0.045f, 0.035f, 0.032f}, goldGlow);
        }
        if (cloneAttack > 0) {
            const glm::vec3 start = feet + forward * 0.38f + glm::vec3(0, 1.0f, 0);
            const glm::vec3 end = clippedEnd(start, glm::mix(start, cloneAim, 0.60f + cloneAttack));
            staff(glm::mat4(1), start, end, StaffDiameter);
        } else {
            staff(model, {-0.72f, 0.87f, 0.38f}, {0.70f, 1.15f, 0.38f}, StaffDiameter);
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
        arm(view, rightElbow, right, false);
        arm(view, leftElbow, left, true);
        if (thrustPose <= 0) {
            const glm::vec3 axis = glm::normalize(left - right);
            staff(view, right - axis * 0.33f, left + axis * (0.54f + reach * 1.04f), StaffDiameter);
        }
    }
    if (cloudTime > 0) {
        const glm::mat4 model = glm::translate(view, {0, -0.90f, -1.30f}) * glm::scale(glm::mat4(1), glm::vec3(0.44f));
        cloud(model);
    }
}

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
    check(part("arm") && part("staff_cap") && part("staff_shaft"), "meshy arm and staff models load");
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
    testTarget({0.62f, 0, -7}); testTarget({0.62f, 0, -22}); testTarget({3.5f, 0, -10});
    testTarget({6.0f, 0, -10}); testTarget({0, 0, 3});
    abilityKey(AK_Q, true);
    abilityUpdate(0.48f);
    const StaffPose raised = giantPose(slamAge);
    testFrame("shot_ability_13_raise.ppm");
    abilityUpdate(0.42f);
    const StaffPose falling = giantPose(slamAge);
    const bool windup = enemies[0].hp == 10 && enemies[1].hp == 10;
    testFrame("shot_ability_13_fall.ppm");
    check(raised.end.y - raised.start.y > 22.0f && raised.diameter >= 1.7f && raised.tilt < 0.02f &&
        falling.tilt > 0.60f && falling.tilt < 1.45f, "giant staff grows upright before tipping forward");
    abilityUpdate(0.16f);
    check(windup && enemies[0].hp < 7 && enemies[1].hp < 7 && fabsf(enemies[2].hp - 9.15f) < 0.001f &&
        enemies[3].hp == 10 && enemies[4].hp == 10, "slam damages the path and nearby shockwave only on impact");
    testFrame("shot_ability_13_slam.ppm");
    reset();
    boxes.push_back({{0, 1.5f, -12}, {9.0f, 3.0f, 0.6f}, M_CRATE, true});
    enemies.clear();
    testTarget({0.62f, 0, -8}); testTarget({0.62f, 0, -13.0f});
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
    abilityKey(AK_SHIFT, true);
    const glm::vec3 lift = motion(0.016f, glm::vec3(0));
    player.pitch = -0.31f;
    testFrame("shot_ability_13_cloud.ppm");
    player.pitch = 0;
    abilityUpdate(0.60f);
    const glm::vec3 cruise = motion(0.016f, glm::vec3(0));
    abilityUpdate(1.10f);
    check(lift.y > 4 && cruise.z < -12 && cruise.y == 0 && motion(0.016f, glm::vec3(0, -2, 0)).y == -2,
        "cloud lifts cruises and returns to normal physics");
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
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.test = test;
    return d;
}());
