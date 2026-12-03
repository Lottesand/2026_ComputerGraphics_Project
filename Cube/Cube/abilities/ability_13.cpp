// 능력 13: 여의봉, 분신과 근두운
#include "ability_shapes.h"

namespace {
using namespace abilityShapes;

constexpr float ChargeTime = 0.70f, ShortReach = 4.0f, LongReach = 15.0f;
constexpr float ThrustCooldown = 2.0f, StrikeTime = 0.70f, SwingHitTime = 0.32f;
constexpr float GiantReach = 17.5f, GiantArc = 1.16f, CloudTime = 1.65f;
const Material shaft{{0.19f, 0.16f, 0.14f}, 0.57f, 38, 0, PAT_BRUSHED};
const Material bronze{{0.56f, 0.36f, 0.16f}, 0.59f, 47, 0.022f, PAT_BRUSHED};
const Material edge{{0.86f, 0.60f, 0.26f}, 0.64f, 51, 0.07f, PAT_PLAIN};
const Material armor{{0.24f, 0.27f, 0.27f}, 0.41f, 41, 0, PAT_BRUSHED};
const Material cord{{0.44f, 0.12f, 0.11f}, 0.28f, 21, 0.03f, PAT_PLAIN};
const Material fur{{0.40f, 0.28f, 0.20f}, 0.20f, 20, 0, PAT_NOISE};
const Material skin{{0.68f, 0.47f, 0.35f}, 0.25f, 26, 0.018f, PAT_PLAIN};
const Material mist{{0.95f, 0.98f, 1.0f}, 0.24f, 24, 0.29f, PAT_PLAIN};
const Material goldGlow{{1.0f, 0.68f, 0.23f}, 0.30f, 20, 0.8f, PAT_PLAIN};

float meleeReady = 0, thrustReady = 0, swingReady = 0, cloneReady = 0, cloudReady = 0;
float meleePose = 0, thrustPose = 0, swingTime = 0, cloneTime = 0, cloudTime = 0;
float charge = 0, trailWait = 0;
bool charging = false;
glm::vec3 thrustStart{}, thrustEnd{}, thrustGrip{}, swingOrigin{}, swingForward{}, cloneAim{}, cloudDir{};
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

bool busy() { return charging || swingTime > 0; }

void melee() {
    if (busy() || meleeReady > 0) return;
    meleeReady = 0.33f;
    meleePose = 0.28f;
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
}

glm::vec3 axe(float angle) { return swingForward * cosf(angle) + sideOf(swingForward) * sinf(angle); }

void giantSwing() {
    if (swingReady > 0) return;
    charging = false;
    thrustPose = 0;
    swingReady = 11.0f;
    swingTime = StrikeTime;
    swingForward = flatForward();
    swingOrigin = player.pos + glm::vec3(0, 1.10f, 0);
    spawnSparks(swingOrigin + swingForward * 1.0f, goldGlow.color, 20, 4.4f);
}

void giantHit() {
    for (auto& enemy : enemies) {
        if (!visibleEnemy(enemy, swingOrigin)) continue;
        const glm::vec3 center = enemyCenter(enemy), delta = center - swingOrigin;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float distance = glm::length(flat);
        if (distance > GiantReach + 2.5f || fabsf(delta.y) > 2.2f || glm::dot(flat, swingForward) <
            cosf(GiantArc) * distance) continue;
        const glm::vec3 dir = distance > 0.01f ? flat / distance : swingForward;
        const bool direct = distance <= GiantReach && fabsf(delta.y) <= 1.4f;
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, direct ? 3.35f : 0.85f, dir);
        if (!direct && lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + dir * 2.1f) - center;
        spawnSparks(center, goldGlow.color, direct ? 16 : 8, 5.0f);
    }
    for (int i = 0; i <= 12; ++i) {
        const glm::vec3 end = clippedEnd(swingOrigin, swingOrigin + axe(glm::mix(-GiantArc, GiantArc, i / 12.0f)) * GiantReach);
        spawnSparks(end, goldGlow.color, 5, 5.6f);
    }
}

void split() {
    if (cloneReady > 0) return;
    cloneReady = 11.0f;
    cloneTime = 4.5f;
    for (float side : {-1.0f, 1.0f}) spawnSparks(cloneFeet(side) + glm::vec3(0, 0.8f, 0), goldGlow.color, 23, 4.3f);
}

void ride() {
    if (cloudReady > 0) return;
    cloudReady = 7.0f;
    cloudTime = CloudTime;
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
    meleePose = thrustPose = swingTime = cloneTime = cloudTime = cloneAttack = charge = trailWait = 0;
    charging = false;
}

void reset() { clearRoom(); meleeReady = thrustReady = swingReady = cloneReady = cloudReady = 0; }

void tick(float dt) {
    for (float* timer : {&meleeReady, &thrustReady, &swingReady, &cloneReady, &cloudReady,
        &meleePose, &thrustPose, &cloneTime, &cloneAttack}) *timer = std::max(0.0f, *timer - dt);
    if (charging && abilityHeld(AK_RMB)) charge = std::min(ChargeTime, charge + dt);
    if (swingTime > 0) {
        swingOrigin = player.pos + glm::vec3(0, 1.10f, 0);
        const float previous = swingTime;
        swingTime = std::max(0.0f, swingTime - dt);
        if (previous > SwingHitTime && swingTime <= SwingHitTime) giantHit();
    }
    if (cloudTime > 0) {
        cloudTime = std::max(0.0f, cloudTime - dt);
        trailWait -= dt;
        if (trailWait <= 0) {
            trailWait = 0.065f;
            spawnSparks(player.pos - cloudDir * 0.65f, mist.color, 7, 0.9f);
        }
    }
    if (abilityHeld(AK_LMB)) melee();
}

void staff(const glm::mat4& model, glm::vec3 a, glm::vec3 b, float diameter) {
    const glm::vec3 axis = b - a;
    const float length = glm::length(axis);
    if (length < 0.03f) return;
    const glm::vec3 direction = axis / length;
    rod(model, a, b, diameter, shaft);
    const float collar = std::min(length * 0.26f, diameter * 2.4f);
    for (int side : {-1, 1}) {
        const glm::vec3 tip = side < 0 ? a : b;
        const glm::vec3 inward = -float(side) * direction;
        rod(model, tip - inward * diameter * 0.035f, tip + inward * collar, diameter * 1.20f, bronze);
        for (float ratio : {0.12f, 0.42f, 0.88f}) {
            const glm::vec3 center = tip + inward * (collar * ratio);
            rod(model, center, center + inward * (collar * 0.10f), diameter * 1.36f, edge);
        }
    }
}

void gauntlet(const glm::mat4& model, glm::vec3 elbow, glm::vec3 grip) {
    rod(model, elbow, grip, 0.16f, fur);
    rod(model, elbow, glm::mix(elbow, grip, 0.75f), 0.20f, armor);
    for (float t : {0.29f, 0.48f, 0.70f}) {
        rod(model, glm::mix(elbow, grip, t), glm::mix(elbow, grip, t + 0.07f), 0.215f, t == 0.48f ? cord : bronze);
    }
    oval(model, grip, {0.13f, 0.16f, 0.14f}, skin);
    oval(model, grip + glm::vec3(0.043f, 0.032f, -0.018f), {0.067f, 0.090f, 0.076f}, skin);
}

void cloud(const glm::mat4& model) {
    oval(model, {0, 0, 0}, {1.92f, 0.46f, 1.65f}, mist);
    for (glm::vec3 p : {glm::vec3(-0.58f, -0.06f, -0.29f), {0.61f, 0.02f, -0.22f},
            {-0.34f, 0.12f, 0.23f}, {0.36f, 0.06f, 0.29f}, {0.02f, 0.10f, 0.46f}})
        oval(model, p, {0.70f, 0.48f, 0.67f}, mist);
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
        staff(glm::mat4(1), thrustGrip, glm::mix(thrustGrip, end, std::max(stretch, 0.09f)), 0.105f);
    }
    if (swingTime > 0) {
        const float age = StrikeTime - swingTime;
        const float growth = glm::smoothstep(0.0f, 0.17f, age) * glm::smoothstep(0.0f, 0.09f, swingTime);
        const float arc = glm::mix(GiantArc, -GiantArc, glm::smoothstep(0.18f, 0.59f, age));
        const glm::vec3 heading = axe(arc);
        const glm::vec3 a = swingOrigin + heading * glm::mix(0.50f, 1.40f, growth) +
            sideOf(swingForward) * (0.32f * growth) - glm::vec3(0, 0.06f, 0);
        const float rise = glm::mix(1.34f, -0.32f, glm::smoothstep(0.18f, 0.59f, age)) * growth;
        const glm::vec3 b = clippedEnd(a, swingOrigin + heading * glm::mix(1.65f, GiantReach, growth) +
            glm::vec3(0, rise, 0));
        staff(glm::mat4(1), a, b, glm::mix(0.105f, 0.86f, growth));
        if (!shadowPass && age > 0.25f && age < 0.64f) {
            for (int i = 0; i < 7; ++i) {
                const float from = std::min(GiantArc, arc + i * 0.064f);
                const float to = std::min(GiantArc, from + 0.064f);
                const glm::vec3 tail = clippedEnd(swingOrigin, swingOrigin + axe(to) * (GiantReach + 0.18f));
                const glm::vec3 head = clippedEnd(swingOrigin, swingOrigin + axe(from) * (GiantReach + 0.18f));
                rod(glm::mat4(1), head, tail, 0.07f * (1.0f - i / 8.0f), goldGlow);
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
            gauntlet(model, {limb * 0.33f, 1.11f, 0}, {limb * 0.31f, 0.98f, 0.38f});
            oval(model, {limb * 0.35f, 1.22f, 0}, {0.27f, 0.20f, 0.37f}, bronze);
            oval(model, {limb * 0.08f, 1.52f, 0.257f}, {0.045f, 0.035f, 0.032f}, goldGlow);
        }
        if (cloneAttack > 0) {
            const glm::vec3 start = feet + forward * 0.38f + glm::vec3(0, 1.0f, 0);
            const glm::vec3 end = clippedEnd(start, glm::mix(start, cloneAim, 0.60f + cloneAttack));
            staff(glm::mat4(1), start, end, 0.10f);
        } else {
            staff(model, {-0.72f, 0.87f, 0.38f}, {0.70f, 1.15f, 0.38f}, 0.10f);
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const float melee = sinf(PI * meleePose / 0.28f), reach = charging ? charge / ChargeTime : 0.0f;
    const float sweep = swingTime > 0 ? glm::mix(0.38f, -0.39f, glm::smoothstep(0.18f, 0.59f, StrikeTime - swingTime)) : 0.0f;
    const glm::vec3 right(bx + 0.28f + sweep, by - 0.33f, -0.58f - melee * 0.19f);
    const glm::vec3 left(bx - 0.08f + sweep, by - 0.30f, -0.78f - reach * 0.14f);
    gauntlet(view, {0.49f, -0.66f, -0.27f}, right);
    gauntlet(view, {-0.44f, -0.65f, -0.30f}, left);
    if (swingTime <= 0 && thrustPose <= 0) {
        const glm::vec3 tip = left + glm::vec3(glm::mix(-0.46f + melee * 0.52f, 0.025f, reach),
            glm::mix(0.37f, 0.06f, reach), -0.25f - reach * 0.84f);
        staff(view, right + (right - left) * 0.82f, tip, 0.105f);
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
    testTarget({-5, 0, -6}); testTarget({5, 0, -6}); testTarget({0, 0, 3}); testTarget({0, 0, -16});
    abilityKey(AK_Q, true);
    abilityUpdate(0.2f);
    const bool windup = enemies[0].hp == 10;
    abilityUpdate(0.23f);
    check(windup && enemies[0].hp < 7 && enemies[1].hp < 7 && enemies[2].hp == 10 && enemies[3].hp < 7,
        "giant swing hits both sides and reaches farther than thrust after windup");
    testFrame("shot_ability_13_sweep.ppm");
    abilityUpdate(0.3f);
    enemies.clear();
    testTarget({0, 0, -2.5f});
    abilityKey(AK_E, true);
    abilityKey(AK_LMB, true);
    check(cloneTime > 0 && enemies[0].hp < 8.8f, "two clones focus a close enemy");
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
    d.help = "LMB STAFF  HOLD RMB EXTEND  Q GIANT SWEEP\nE CLONES  SHIFT CLOUD";
    d.ready = true;
    d.lmb = melee; d.rmb = beginThrust; d.release = release; d.q = giantSwing; d.e = split; d.shift = ride;
    d.update = tick; d.reset = reset; d.unequip = clearRoom; d.enterRoom = clearRoom; d.motionVelocity = motion;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.test = test;
    return d;
}());
