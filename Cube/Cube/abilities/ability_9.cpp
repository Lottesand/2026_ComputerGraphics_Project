#include "cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

namespace {
constexpr float ROLL_DURATION = 0.96f;
constexpr float BUMP_DURATION = 0.858f;
constexpr float PEACE_DURATION = 2.0f;
constexpr float FINGER_RANGE = 10.0f;
constexpr float WAVE_RADIUS = 12.0f;
constexpr float WAVE_DURATION = 1.05f;
constexpr float COMBO_WINDOW = 0.65f;

const Material darkFur{{0.055f, 0.049f, 0.045f}, 0.06f, 16.0f, 0.0f, PAT_PLAIN};
const Material lightFur{{0.88f, 0.85f, 0.76f}, 0.10f, 16.0f, 0.0f, PAT_PLAIN};
const Material gold{{1.0f, 0.65f, 0.18f}, 0.25f, 32.0f, 1.1f, PAT_PLAIN};

enum class Rush { None, Bump, Roll };
Rush rush = Rush::None;
glm::vec2 rushDir{};
glm::vec3 previousPos{}, waveCenter{};
unsigned rushSerial = 0;
float rushT = 0.0f, peaceT = 0.0f, punchT = 0.0f, waveT = 0.0f;
float punchReady = 0.0f, bumpReady = 0.0f, fingerReady = 0.0f, peaceReady = 0.0f, rollReady = 0.0f;
int combo = 0;
bool rollGuard = false;

glm::vec2 flatForward() { return {sinf(player.yaw), -cosf(player.yaw)}; }

glm::vec3 center(const Enemy& e) {
    return e.pos + glm::vec3(0.0f, (e.drone ? DRONE_Y : ENEMY_H * 0.5f), 0.0f);
}

void hit(Enemy& e, float damage, glm::vec3 dir, float push) {
    damageEnemy(e, damage, dir);
    if (!e.alive || e.drone || push <= 0.0f) return;
    const glm::vec3 end = e.pos + dir * specialPush(push);
    const glm::vec3 offset(0.0f, ENEMY_H * 0.5f, 0.0f);
    const float ground = groundHeightAt(end, ENEMY_R * 0.7f);
    if (std::abs(ground - e.pos.y) < 0.5f && spotIsFree(end, ENEMY_R) &&
        !segmentBlocked(e.pos + offset, end + offset)) {
        e.pos.x = end.x;
        e.pos.z = end.z;
    }
}

void punch() {
    if (rush != Rush::None || globalTime < punchReady) return;
    combo = globalTime - punchReady < COMBO_WINDOW ? combo % 3 + 1 : 1;
    punchT = 0.22f;
    punchReady = globalTime + (combo == 3 ? 0.38f : 0.25f);
    const glm::vec3 start = eyePosition(), direction = forwardDir();
    const bool finisher = combo == 3;
    Enemy* closest = nullptr;
    float nearest = 1e8f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = center(enemy), delta = target - start;
        const float distance = glm::length(delta);
        if (distance > 3.0f || glm::dot(delta, direction) < distance * 0.65f ||
            segmentBlocked(start, target)) continue;
        if (finisher) {
            const glm::vec2 f = flatForward();
            hit(enemy, 0.9f, {f.x, 0.0f, f.y}, 1.5f);
        } else if (distance < nearest) {
            nearest = distance;
            closest = &enemy;
        }
    }
    if (closest) damageEnemy(*closest, 0.55f, direction);
}

void beginRush(Rush type, float time) {
    rush = type;
    rushT = time;
    previousPos = player.pos;
    rushDir = flatForward();
    ++rushSerial;
    releaseGrapple();
}

void bellyBump() {
    if (rush != Rush::None || !player.onGround || globalTime < bumpReady) return;
    bumpReady = globalTime + specialCooldown(2.0f);
    beginRush(Rush::Bump, BUMP_DURATION);
}

void fingerHold() {
    if (rush != Rush::None || globalTime < fingerReady) return;
    const glm::vec3 origin = eyePosition(), direction = forwardDir();
    Enemy* target = nullptr;
    float nearest = FINGER_RANGE;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 point = center(enemy), offset = point - origin;
        const float distance = glm::length(offset);
        if (distance >= nearest || glm::dot(offset, direction) < 0.83f * distance ||
            segmentBlocked(origin, point)) continue;
        nearest = distance;
        target = &enemy;
    }
    if (!target) return;
    fingerReady = globalTime + specialCooldown(12.0f);
    waveCenter = center(*target);
    waveT = WAVE_DURATION;
    damageEnemy(*target, 4.0f, direction);
    for (auto& enemy : enemies) {
        if (&enemy == target || !enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 point = center(enemy), offset = point - waveCenter;
        const float distance = glm::length(offset);
        if (distance > specialRadius(WAVE_RADIUS) || segmentBlocked(waveCenter, point)) continue;
        const glm::vec2 horizontal(offset.x, offset.z);
        const glm::vec2 shove = glm::length(horizontal) > 0.001f ? glm::normalize(horizontal) : flatForward();
        hit(enemy, 1.5f, {shove.x, 0.0f, shove.y}, 2.5f);
    }
    spawnSparks(waveCenter, gold.color, 40, 8.0f);
}

void innerPeace() {
    if (rush != Rush::None || globalTime < peaceReady) return;
    peaceReady = globalTime + specialCooldown(8.0f);
    peaceT = PEACE_DURATION;
    spawnSparks(player.pos + glm::vec3(0, 0.8f, 0), gold.color, 12, 1.6f);
}

void roll() {
    if (rush != Rush::None || !player.onGround || globalTime < rollReady) return;
    rollReady = globalTime + specialCooldown(4.0f);
    beginRush(Rush::Roll, ROLL_DURATION);
    rollGuard = true;
    const glm::vec2 forward = flatForward(), right(-forward.y, forward.x);
    glm::vec2 wish(0.0f);
    if (glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS) wish += forward;
    if (glfwGetKey(gWindow, GLFW_KEY_S) == GLFW_PRESS) wish -= forward;
    if (glfwGetKey(gWindow, GLFW_KEY_D) == GLFW_PRESS) wish += right;
    if (glfwGetKey(gWindow, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
    if (glm::length(wish) > 0.01f) rushDir = glm::normalize(wish);
}

glm::vec2 groundVelocity(float dt, glm::vec2, glm::vec2 adjusted) {
    if (rush == Rush::None || dt <= 0.0f) return adjusted;
    const float speed = specialTravel(rush == Rush::Roll ? 18.0625f : 9.0f);
    return rushDir * speed * std::min(1.0f, rushT / dt);
}

void stopRush() {
    rush = Rush::None;
    rollGuard = false;
    rushT = 0.0f;
}

void tick(float dt) {
    punchT = std::max(0.0f, punchT - dt);
    peaceT = std::max(0.0f, peaceT - dt);
    waveT = std::max(0.0f, waveT - dt);
    if (rush == Rush::None) return;
    const glm::vec3 from = previousPos, to = player.pos;
    previousPos = to;
    const glm::vec3 body(0.0f, 0.65f, 0.0f);
    const glm::vec3 direction(rushDir.x, 0.0f, rushDir.y);
    if (glm::distance(from, to) < 2.0f + specialTravel(18.0625f) * dt) {
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                enemy.poRushHit == rushSerial ||
                !segHitsCylinder(from + body, to + body + direction * 0.7f, enemy.pos, ENEMY_R + 0.65f, ENEMY_H) ||
                segmentBlocked(to + body, center(enemy))) continue;
            enemy.poRushHit = rushSerial;
            glm::vec3 shoveDir = direction;
            if (rush == Rush::Roll) {
                shoveDir = {-direction.z, 0.0f, direction.x};
                if (glm::dot(enemy.pos - to, shoveDir) < 0.0f) shoveDir = -shoveDir;
            }
            const bool rolling = rush == Rush::Roll;
            hit(enemy, rolling ? 0.5f : 0.875f, shoveDir, rolling ? 1.7f : 2.72f);
            playSoundAt(rush == Rush::Roll ? "po/hit" : "po/bump", enemy.pos, 0.8f, 0.9f);
        }
    }
    rushT -= dt;
    if (rushT <= 0.0f || !player.onGround) {
        player.vel.x *= 0.4f;
        player.vel.z *= 0.4f;
        stopRush();
    }
}

bool blockEnvironmentTick() {
    if (!rollGuard) return false;
    rollGuard = false;
    spawnSparks(player.pos + glm::vec3(0, 0.8f, 0), gold.color, 14, 3.2f);
    return true;
}

void clearActive() {
    stopRush();
    peaceT = waveT = 0.0f;
    punchT = 0.0f;
    combo = 0;
}

void reset() {
    clearActive();
    punchReady = bumpReady = fingerReady = peaceReady = rollReady = 0.0f;
}

const Mesh& ballMesh() {
    static const Mesh mesh = [] {
        std::vector<float> v;
        constexpr int rings = 10, sides = 20;
        const auto point = [](int ring, int side) {
            const float t = PI * ring / rings, a = 2.0f * PI * side / sides;
            return glm::vec3(sinf(t) * cosf(a), cosf(t), sinf(t) * sinf(a)) * 0.5f;
        };
        const auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            for (const auto p : {a, b, c}) pushVert(v, p, glm::normalize(p));
        };
        for (int r = 0; r < rings; ++r)
            for (int s = 0; s < sides; ++s) {
                const auto a = point(r, s), b = point(r, s + 1), c = point(r + 1, s + 1), d = point(r + 1, s);
                if (r != 0) tri(a, b, c);
                if (r != rings - 1) tri(a, c, d);
            }
        return uploadMesh(v);
    }();
    return mesh;
}

void drawPaw(const glm::mat4& pose, float side, float peace) {
    Material fur = darkFur;
    fur.color = glm::mix(darkFur.color, glm::vec3(0.23f, 0.16f, 0.065f), peace * 0.46f);
    fur.emissive = peace * 0.16f;
    const Material pad{{0.28f, 0.19f, 0.14f}, 0.05f, 12.0f, peace * 0.09f, PAT_PLAIN};
    const Mesh& mesh = ballMesh();
    drawMesh(mesh, pose * TRS({0, 0, 0}, {0.25f, 0.28f, 0.115f}), fur);
    drawMesh(mesh, pose * TRS({0, -0.025f, 0.052f}, {0.157f, 0.125f, 0.029f}), pad);
    for (int digit = 0; digit < 4; ++digit) {
        const float x = (digit - 1.5f) * 0.058f;
        const float y = 0.125f + (digit == 1 || digit == 2 ? 0.017f : 0.0f);
        drawMesh(mesh, pose * TRS({x, y, 0}, {0.076f, 0.133f, 0.098f}), fur);
        drawMesh(mesh, pose * TRS({x, y + 0.012f, 0.043f}, {0.044f, 0.057f, 0.018f}), pad);
    }
    drawMesh(mesh, pose * TRS({-side * 0.12f, 0.026f, 0.0f}, {0.085f, 0.117f, 0.105f}), fur);
}

void drawHand(const glm::mat4& invView, float bobX, float bobY) {
    const float prayer = glm::smoothstep(0.0f, 0.18f, PEACE_DURATION - peaceT) *
        glm::smoothstep(0.0f, 0.18f, peaceT);
    const float swing = punchT / 0.22f;
    const float rollPhase = rush == Rush::Roll ? (ROLL_DURATION - rushT) * 17.0f : 0.0f;
    const float bump = rush == Rush::Bump ? sinf(PI * rushT / BUMP_DURATION) : 0.0f;
    const glm::mat4 view = invView * TRS({bobX * (1.0f - prayer), bobY * (1.0f - prayer), 0}, {1, 1, 1});
    for (int hand = 0; hand < 2; ++hand) {
        const float side = hand == 0 ? -1.0f : 1.0f;
        const float reach = combo == 3 || hand == combo - 1 ? 0.33f * sinf(PI * swing) : 0.0f;
        const glm::vec3 rest(side * (rush == Rush::Roll ? 0.24f : 0.39f),
            -0.36f + 0.035f * sinf(rollPhase + hand * PI), -0.76f - reach - bump * 0.2f);
        const glm::vec3 paw = glm::mix(rest, glm::vec3(side * 0.062f, -0.25f, -0.78f), prayer);
        const auto elbow = glm::vec3(side * 0.55f, -0.55f, -0.42f);
        const auto wrist = paw + glm::mix(glm::vec3(0, -0.08f, 0.08f), glm::vec3(0, -0.11f, 0), prayer);
        const glm::vec3 arm = wrist - elbow;
        Material armFur = darkFur;
        armFur.color = glm::mix(darkFur.color, lightFur.color * glm::vec3(0.43f, 0.32f, 0.16f), prayer * 0.5f);
        armFur.emissive = 0.13f * prayer;
        drawMesh(ballMesh(), view * glm::translate(glm::mat4(1), (elbow + wrist) * 0.5f)
            * orientTo(glm::normalize(arm)) * glm::scale(glm::mat4(1), {0.25f, 0.24f, glm::length(arm) + 0.13f}), armFur);
        glm::mat4 pose = glm::translate(view, paw);
        pose = glm::rotate(pose, -side * glm::mix(0.32f, PI * 0.5f, prayer), {0, 1, 0});
        pose = glm::rotate(pose, glm::mix(-0.66f, 0.0f, prayer), {1, 0, 0});
        drawPaw(pose, side, prayer);
        if (waveT > WAVE_DURATION - 0.24f && hand == 1 && prayer < 0.1f)
            drawMesh(ballMesh(), pose * TRS({0, 0.22f, 0}, glm::vec3(0.075f)), gold);
    }
}

void energyStroke(glm::vec3 a, glm::vec3 b, float thickness, const Material& material) {
    const glm::vec3 delta = b - a;
    const float length = glm::length(delta);
    if (length < 0.001f) return;
    drawMesh(ballMesh(), glm::translate(glm::mat4(1), (a + b) * 0.5f)
        * orientTo(delta / length) * glm::scale(glm::mat4(1), {thickness, thickness, length + thickness}), material);
}

void drawDragon(float progress, const Material& fire) {
    const float angle = progress * 4.8f;
    const glm::vec3 rise(0, 1, 0);
    const auto coil = [&](float t) {
        const float a = angle - t * 5.3f;
        const float radius = 0.75f + 1.35f * sinf(t * PI);
        return waveCenter + glm::vec3(cosf(a) * radius, 0.2f + progress * 2.2f + (1.0f - t) * 2.6f,
            sinf(a) * radius);
    };
    constexpr int segments = 26;
    for (int i = 0; i < segments; ++i) {
        const float t = static_cast<float>(i) / segments;
        const glm::vec3 from = coil(t), to = coil(static_cast<float>(i + 1) / segments);
        energyStroke(from, to, 0.31f * (1.0f - t) + 0.055f, fire);
        if (i % 3 == 0) energyStroke(from, from + rise * (0.34f * (1.0f - t)), 0.085f, fire);
    }
    const glm::vec3 head = coil(0.0f);
    const glm::vec3 f = glm::normalize(glm::vec3(-sinf(angle), 0.12f, cosf(angle)));
    const glm::vec3 side = glm::normalize(glm::cross(f, rise));
    energyStroke(head - f * 0.27f, head + f * 0.34f, 0.51f, fire);
    energyStroke(head + f * 0.14f, head + f * 0.66f - rise * 0.09f, 0.27f, fire);
    energyStroke(head - rise * 0.17f, head + f * 0.60f - rise * 0.26f, 0.115f, fire);
    for (float sign : {-1.0f, 1.0f}) {
        const glm::vec3 cheek = head + sign * side * 0.18f;
        const glm::vec3 horn = cheek - f * 0.28f + rise * 0.52f;
        energyStroke(cheek, horn, 0.12f, fire);
        energyStroke(horn, horn - f * 0.30f + rise * 0.19f, 0.075f, fire);
        const glm::vec3 whisker = cheek + f * 0.58f;
        const glm::vec3 bend = whisker + sign * side * 0.45f - rise * 0.16f;
        energyStroke(whisker, bend, 0.075f, fire);
        energyStroke(bend, bend + sign * side * 0.37f - f * 0.23f + rise * 0.10f, 0.05f, fire);
    }
}

void drawWorld() {
    if (shadowPass) return;
    if (peaceT > 0.0f && peaceT < PEACE_DURATION) {
        const float strength = glm::smoothstep(0.0f, 0.22f, peaceT) *
            glm::smoothstep(0.0f, 0.22f, PEACE_DURATION - peaceT);
        const Material aura{{0.74f, 0.54f, 0.22f}, 0.0f, 8.0f, strength * 0.28f, PAT_PLAIN};
        for (int i = 0; i < 12; ++i) {
            const float a = i * 2.39996f + globalTime * 1.25f;
            const float phase = glm::fract(0.37f * globalTime + i / 12.0f);
            const float size = strength * (0.045f + 0.065f * sinf(PI * phase));
            const glm::vec3 offset(cosf(a) * 0.67f, 0.12f + phase * 1.4f, sinf(a) * 0.67f);
            drawMesh(ballMesh(), TRS(player.pos + offset, {size, size * 2.2f, size}), aura);
        }
    }
    if (waveT <= 0.0f) return;
    const float progress = 1.0f - waveT / WAVE_DURATION;
    Material fire = gold;
    fire.emissive = 2.1f * (1.0f - progress);
    const float radius = glm::mix(0.20f, specialRadius(WAVE_RADIUS), glm::smoothstep(0.0f, 0.84f, progress));
    constexpr int segments = 40;
    // Draw full great circles in several planes so the expanding shell reads as a sphere.
    for (int ring = 0; ring < 4; ++ring) {
        const float spin = ring * PI / 3.0f + progress * 0.55f;
        const glm::vec3 u(cosf(spin), 0.0f, sinf(spin));
        const glm::vec3 v = ring == 0 ? glm::vec3(-u.z, 0.0f, u.x) : glm::vec3(0, 1, 0);
        const auto point = [&](int i) {
            const float theta = 2.0f * PI * i / segments;
            return waveCenter + radius * (u * cosf(theta) + v * sinf(theta));
        };
        const float width = (ring == 0 ? 0.21f : 0.14f) * (1.0f - progress * 0.7f);
        for (int i = 0; i < segments; ++i) {
            const glm::vec3 from = point(i), to = point(i + 1);
            energyStroke(from, to, width, fire);
        }
    }
    drawDragon(progress, fire);
}


void drawHud(Batch2D& b, int w, int h) {
    const float scale = h / 420.0f;
    const auto status = [&](const char* label, float available, bool active, int row) {
        const std::string title = active ? std::string(label) + " ACTIVE / CD" : label;
        const std::string text = cooldownLabel(title, available - globalTime);
        drawText(b, w - textWidth(text, scale) - 12 * scale, row * scale, scale, text,
            active ? glm::vec4(gold.color, 1.0f) : glm::vec4(1.0f));
    };
    status("[Q] SKADOOSH", fingerReady, waveT > 0.0f, 16);
    status("[E] INVULNERABLE", peaceReady, peaceT > 0.0f, 30);
    status("[SHIFT] ROLL", rollReady, rush == Rush::Roll, 44);
    status("[RMB] BUMP", bumpReady, rush == Rush::Bump, 72);
}

AbilityDef definition() {
    AbilityDef ability{};
    ability.id = 9;
    ability.name = "PO";
    ability.help = "LMB KUNG FU   RMB BELLY BUMP   Q SKADOOSH\nE INNER PEACE   SHIFT PANDA ROLL";
    ability.lmb = punch;
    ability.rmb = bellyBump;
    ability.q = fingerHold;
    ability.e = innerPeace;
    ability.shift = roll;
    ability.update = tick;
    ability.groundVelocity = groundVelocity;
    ability.damageImmune = [] { return peaceT > 0.0f; };
    ability.onEnvironmentTick = blockEnvironmentTick;
    ability.equip = clearActive;
    ability.unequip = clearActive;
    ability.enterRoom = clearActive;
    ability.reset = reset;
    ability.drawHand = drawHand;
    ability.drawWorld = drawWorld;
    ability.drawHud = drawHud;
    return ability;
}
}

REGISTER_ABILITY(definition());
