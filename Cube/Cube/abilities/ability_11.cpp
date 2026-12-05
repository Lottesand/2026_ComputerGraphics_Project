#include "cube.h"
#include "../special_augments.h"
#include <array>

namespace {
constexpr int CAPACITY = 5;
constexpr float CLOAK_TIME = 4.0f, FUSE = 3.0f, PIN_HOLD = 0.5f, HEAL_TIME = 2.0f;
constexpr float BLAST = 6.0f, BURST_TIME = 1.12f, FLASH_TIME = 0.12f;
constexpr float ZOOM_IN = 0.30f, ZOOM_OUT = 0.24f;
constexpr glm::vec3 blastColor(1.0f, 0.46f, 0.12f);
const Material wood{{0.24f, 0.105f, 0.045f}, 0.2f, 24.0f, 0.0f, PAT_BRUSHED};
const Material metal{{0.10f, 0.12f, 0.14f}, 0.35f, 33.0f, 0.0f, PAT_BRUSHED};
const Material skin{{0.74f, 0.48f, 0.34f}, 0.17f, 22.0f, 0.0f, PAT_PLAIN};
const Material fabric{{0.26f, 0.27f, 0.21f}, 0.04f, 11.0f, 0.0f, PAT_PLAIN};
const Material med{{0.78f, 0.78f, 0.70f}, 0.03f, 8.0f, 0.0f, PAT_PLAIN};
const Material crossColor{{0.66f, 0.08f, 0.055f}, 0.04f, 8.0f, 0.0f, PAT_PLAIN};

enum class Throwable { None, Held, Armed, Thrown };
Throwable grenade = Throwable::None;
glm::vec3 grenadePos{}, grenadeVel{}, healStart{}, burstPos{};
float pinT = 0, fuse = 0, healT = 0, hitAt = 0, reloadT = 0, boltT = 0, burstT = 0;
float cloakUntil = 0, cloakReady = 0, healReady = 0, grenadeReady = 0;
float zoom = 0.0f, flashT = 0.0f;
int ammo = CAPACITY;
bool aim = false, pinHeld = false;

bool hidden() { return globalTime < cloakUntil; }
float aimBlend() { return glm::smoothstep(0.0f, 1.0f, zoom); }
float fovOverride() {
    return zoom > 0.0f ? glm::mix(gfx.fov, 28.0f, aimBlend()) : 0.0f;
}
bool canUnequip() { return grenade != Throwable::Armed && grenade != Throwable::Thrown; }
bool usingKit() { return healT > 0.0f; }
bool holdingGrenade() { return grenade == Throwable::Held || grenade == Throwable::Armed; }

void aimRifle() { if (!holdingGrenade() && !usingKit()) aim = true; }

void cloak() {
    if (globalTime < cloakReady) return;
    cloakUntil = globalTime + CLOAK_TIME;
    cloakReady = globalTime + specialCooldown(15.0f);
    for (auto& enemy : enemies) { enemy.aimT = 0.0f; enemy.atkT = 0.0f; }
}

void arm() {
    grenade = Throwable::Armed;
    fuse = FUSE;
    pinHeld = false;
}

void grenadeKey() {
    if (usingKit()) healT = 0.0f;
    if (grenade == Throwable::None && globalTime >= grenadeReady) {
        grenade = Throwable::Held;
        aim = false;
        reloadT = 0.0f;
    } else if (grenade == Throwable::Held) {
        pinHeld = true;
        pinT = 0.0f;
    }
}

void throwGrenade() {
    if (grenade == Throwable::Held) arm();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 dir = forwardDir();
    float wall;
    grenadePos = segmentBlocked(eye, eye + dir * 0.45f, &wall) ? eye : eye + dir * 0.45f;
    grenadeVel = dir * 15.0f + glm::vec3(0, 3.5f, 0);
    grenade = Throwable::Thrown;
}

void reload() {
    if (ammo == CAPACITY || holdingGrenade() || usingKit() || boltT > 0 || reloadT > 0) return;
    reloadT = 1.75f;
}

void primary() {
    if (usingKit()) healT = 0.0f;
    if (holdingGrenade()) { throwGrenade(); return; }
    if (boltT > 0.0f || reloadT > 0.0f) return;
    if (ammo == 0) { reload(); return; }
    --ammo;
    boltT = 0.86f;
    flashT = FLASH_TIME;
    const glm::vec3 eye = eyePosition();
    const glm::vec3 right(cosf(player.yaw), 0, sinf(player.yaw));
    const float sway = aim ? 0.0f : sinf(globalTime * 31.0f) * 0.018f;
    const glm::vec3 dir = glm::normalize(forwardDir() + right * sway);
    glm::vec3 end = eye + dir * 130.0f;
    float wall;
    if (segmentBlocked(eye, end, &wall)) end = glm::mix(eye, end, wall);
    Enemy* target = nullptr;
    float fraction = 1.0f;
    for (auto& enemy : enemies) {
        const float scale = enemyScale(enemy);
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(eye, glm::mix(eye, end, fraction), enemy.pos, ENEMY_R * scale, ENEMY_H * scale)) continue;
        float low = 0.0f, high = fraction;
        for (int i = 0; i < 10; ++i) {
            const float mid = (low + high) * 0.5f;
            if (segHitsCylinder(eye, glm::mix(eye, end, mid), enemy.pos, ENEMY_R * scale, ENEMY_H * scale)) high = mid;
            else low = mid;
        }
        target = &enemy;
        fraction = high;
    }
    if (target) damageEnemy(*target, 1.35f, dir);
    spawnSparks(glm::mix(eye, end, fraction), blastColor, 7, 2.3f);
}

void startHeal() {
    if (usingKit() || holdingGrenade() || globalTime < healReady || player.hp >= stats.maxHp) return;
    aim = false;
    reloadT = 0.0f;
    healStart = player.pos;
    hitAt = player.hurtT;
    healT = specialPrep(HEAL_TIME);
}

void release(AbilityKey key) {
    if (key == AK_RMB) aim = false;
    if (key == AK_E) pinHeld = false;
    if (key == AK_SHIFT) healT = 0.0f;
}

void detonate(glm::vec3 pos) {
    grenadeReady = globalTime + specialCooldown(9.0f);
    grenade = Throwable::None;
    burstPos = pos;
    burstT = BURST_TIME;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, 0.7f, 0), delta = center - pos;
        const float dist = glm::length(delta);
        if (dist <= specialRadius(BLAST) && !segmentBlocked(pos, center))
            damageEnemy(enemy, glm::mix(2.1f, 0.85f, dist / specialRadius(BLAST)), dist > 0.01f ? delta / dist : glm::vec3(0, 1, 0));
    }
    if (glm::distance(pos, eyePosition()) <= specialRadius(BLAST) && !segmentBlocked(pos, eyePosition())) hurtPlayer();
    spawnSparks(pos, blastColor, 110, 14.0f);
    spawnSparks(pos, {1.0f, 0.81f, 0.36f}, 48, 10.0f);
}

void tick(float dt) {
    zoom = aim ? std::min(1.0f, zoom + dt / ZOOM_IN) : std::max(0.0f, zoom - dt / ZOOM_OUT);
    flashT = std::max(0.0f, flashT - dt);
    if (boltT > 0.0f) boltT = std::max(0.0f, boltT - dt);
    if (reloadT > 0.0f && (reloadT -= dt) <= 0.0f) ammo = CAPACITY;
    burstT = std::max(0.0f, burstT - dt);
    if (usingKit()) {
        if (!abilityHeld(AK_SHIFT) || glm::distance(healStart, player.pos) > 0.15f || player.hurtT > hitAt) healT = 0.0f;
        else if ((healT -= dt) <= 0.0f) {
            player.hp = std::min(stats.maxHp, player.hp + 1);
            healReady = globalTime + specialCooldown(12.0f);
        }
        hitAt = player.hurtT;
    }
    if (pinHeld && grenade == Throwable::Held && (pinT += dt) >= specialPrep(PIN_HOLD)) { arm(); return; }
    if (grenade == Throwable::Thrown) {
        const float motionDt = std::min(dt, fuse);
        grenadeVel.y -= 14.0f * motionDt;
        const glm::vec3 goal = grenadePos + grenadeVel * motionDt;
        float wall;
        if (segmentBlocked(grenadePos, goal, &wall)) {
            grenadePos = glm::mix(grenadePos, goal, std::max(0.0f, wall - 0.015f));
            grenadeVel *= -0.28f;
        } else grenadePos = goal;
        const float ground = groundHeightAt(grenadePos, 0.15f);
        if (grenadePos.y < ground + 0.14f) {
            grenadePos.y = ground + 0.14f;
            grenadeVel.y = std::max(0.0f, -grenadeVel.y * 0.25f);
            grenadeVel.x *= 0.7f;
            grenadeVel.z *= 0.7f;
        }
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.rusher || enemy.drone ||
                glm::distance(grenadePos, enemy.pos + glm::vec3(0, 0.65f, 0)) > specialRadius(BLAST)) continue;
            enemy.avoidFrom = grenadePos;
            enemy.avoidUntil = globalTime + 0.35f;
        }
    }
    if (grenade == Throwable::Armed || grenade == Throwable::Thrown) {
        fuse -= dt;
        if (fuse <= 0.0f) detonate(grenade == Throwable::Armed ? eyePosition() : grenadePos);
    }
}

void clearActive() {
    grenade = Throwable::None;
    aim = pinHeld = false;
    cloakUntil = pinT = fuse = healT = boltT = reloadT = burstT = zoom = flashT = 0.0f;
}

void reset() {
    clearActive();
    ammo = CAPACITY;
    cloakReady = healReady = grenadeReady = 0.0f;
}

const Mesh& rifleTube() {
    static const Mesh mesh = [] {
        std::vector<float> data;
        constexpr int sides = 16;
        for (int i = 0; i < sides; ++i) {
            const float a = 2.0f * PI * i / sides, b = 2.0f * PI * (i + 1) / sides;
            const glm::vec3 n0(cosf(a), sinf(a), 0), n1(cosf(b), sinf(b), 0);
            const glm::vec3 p0 = n0 * 0.5f - glm::vec3(0, 0, 0.5f);
            const glm::vec3 p1 = n1 * 0.5f - glm::vec3(0, 0, 0.5f);
            const glm::vec3 p2 = p1 + glm::vec3(0, 0, 1), p3 = p0 + glm::vec3(0, 0, 1);
            pushVert(data, p0, n0); pushVert(data, p1, n1); pushVert(data, p2, n1);
            pushVert(data, p0, n0); pushVert(data, p2, n1); pushVert(data, p3, n0);
            const glm::vec3 back(0, 0, -1), front(0, 0, 1);
            pushVert(data, back * 0.5f, back); pushVert(data, p1, back); pushVert(data, p0, back);
            pushVert(data, front * 0.5f, front); pushVert(data, p3, front); pushVert(data, p2, front);
        }
        return uploadMesh(data);
    }();
    return mesh;
}

const Mesh& roundedMesh() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int rows = 9, sides = 16;
        const auto point = [](int row, int segment) {
            const float pitch = PI * row / rows, angle = 2.0f * PI * segment / sides;
            return glm::vec3(sinf(pitch) * cosf(angle), cosf(pitch), sinf(pitch) * sinf(angle)) * 0.5f;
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
        return uploadMesh(vertices);
    }();
    return mesh;
}

void rounded(const glm::mat4& pose, glm::vec3 pos, glm::vec3 scale, const Material& material) {
    drawMesh(roundedMesh(), pose * TRS(pos, scale), material);
}

void roundedLink(const glm::mat4& pose, glm::vec3 from, glm::vec3 to, float width, const Material& material) {
    const glm::vec3 delta = to - from;
    const float length = glm::length(delta);
    if (length <= 0.001f) return;
    const glm::mat4 link = glm::translate(pose, (from + to) * 0.5f) * orientTo(delta / length);
    rounded(link, {}, {width, width, length + width * 0.48f}, material);
}

const std::array<Mesh, 3>& ghillieFibers() {
    static const auto meshes = [] {
        std::array<std::vector<float>, 3> vertices;
        for (int i = 0; i < 138; ++i) {
            const float angle = i * 2.39996f;
            const glm::vec3 radial(cosf(angle), sinf(angle), 0), tangent(-radial.y, radial.x, 0);
            const float spread = glm::fract(i * 0.618034f);
            const float z = glm::mix(-0.48f, 0.34f, glm::fract(i * 0.75488f));
            const glm::vec3 base = radial * 0.48f + glm::vec3(0, 0, z);
            const glm::vec3 middle = base + radial * (0.12f + spread * 0.13f)
                + glm::vec3(0, -0.06f, -0.06f - spread * 0.06f);
            const glm::vec3 tip = middle + radial * (0.03f + spread * 0.1f)
                + tangent * (spread - 0.5f) * 0.22f + glm::vec3(0, -0.15f, -0.04f);
            const glm::vec3 width = tangent * (0.009f + spread * 0.032f);
            const auto ribbon = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
                auto& data = vertices[i % 3];
                for (auto p : {a, b, c}) pushVert(data, p, radial);
                for (auto p : {a, c, b}) pushVert(data, p, -radial);
            };
            ribbon(base - width, base + width, middle + width);
            ribbon(base - width, middle + width, middle - width);
            ribbon(middle - width, middle + width, tip);
        }
        return std::array<Mesh, 3>{uploadMesh(vertices[0]), uploadMesh(vertices[1]), uploadMesh(vertices[2])};
    }();
    return meshes;
}

void drawSleeve(const glm::mat4& view, glm::vec3 elbow, glm::vec3 wrist, float width) {
    const glm::vec3 direction = wrist - elbow;
    const glm::mat4 pose = glm::translate(view, (elbow + wrist) * 0.5f) * orientTo(glm::normalize(direction));
    const auto shell = pose * TRS({}, {width, width * 0.88f, glm::length(direction) + 0.08f});
    drawMesh(roundedMesh(), shell, fabric);
    if (!hidden()) return;
    const Material fiber[3] = {
        {{0.28f, 0.32f, 0.18f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN},
        {{0.39f, 0.41f, 0.25f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN},
        {{0.45f, 0.41f, 0.28f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN}
    };
    const auto sway = glm::rotate(shell, sinf(globalTime * 5.0f + wrist.x * 6.0f) * 0.11f, {0, 0, 1});
    for (int i = 0; i < 3; ++i) drawMesh(ghillieFibers()[i], sway, fiber[i]);
}

void drawGrip(const glm::mat4& view, glm::vec3 elbow, glm::vec3 wrist,
    glm::vec3 held, float side, bool reaching = false) {
    drawSleeve(view, elbow, wrist, 0.145f);
    const glm::vec3 delta = held - wrist;
    const glm::vec3 along = glm::normalize(delta);
    const glm::mat4 hand = glm::translate(view, held) * orientTo(along);
    roundedLink(view, wrist, held, 0.077f, skin);
    rounded(hand, {0, -0.029f, -0.019f}, {0.107f, 0.072f, 0.117f}, skin);
    for (int i = 0; i < 4; ++i) {
        const float x = side * (-0.036f + i * 0.024f);
        const glm::vec3 knuckle(x, -0.022f, 0.025f);
        const glm::vec3 bend(x, reaching ? -0.021f : 0.020f, reaching ? 0.086f : 0.051f);
        const glm::vec3 tip(x, reaching ? -0.040f : 0.040f, reaching ? 0.104f : 0.012f);
        roundedLink(hand, knuckle, bend, 0.025f, skin);
        roundedLink(hand, bend, tip, 0.021f, skin);
    }
    roundedLink(hand, {-side * 0.042f, -0.038f, -0.015f}, {-side * 0.069f, 0.014f, 0.026f}, 0.034f, skin);
}

void drawGrenade(const glm::mat4& pose, bool withPin) {
    const Material shell{{0.23f, 0.26f, 0.115f}, 0.23f, 23.0f, 0.0f, PAT_BRUSHED};
    const Material band{{0.54f, 0.44f, 0.16f}, 0.09f, 19.0f, 0.0f, PAT_PLAIN};
    rounded(pose, {}, {0.144f, 0.14f, 0.137f}, shell);
    drawMesh(rifleTube(), pose * glm::rotate(TRS({}, {1, 1, 1}), PI * 0.5f, {1, 0, 0})
        * glm::scale(glm::mat4(1), {0.143f, 0.137f, 0.017f}), band);
    drawPart(pose * TRS({0, 0.074f, 0}, {0.057f, 0.037f, 0.052f}), metal);
    drawPart(glm::rotate(glm::translate(pose, {0.057f, 0.022f, 0}), -0.26f, {0, 0, 1})
        * glm::scale(glm::mat4(1), {0.015f, 0.134f, 0.035f}), metal);
    if (!withPin) return;
    for (int i = 0; i < 12; ++i) {
        const auto ringPoint = [](int j) {
            const float a = PI * 2.0f * j / 12.0f;
            return glm::vec3(-0.055f + 0.023f * cosf(a), 0.061f + 0.023f * sinf(a), 0.035f);
        };
        roundedLink(pose, ringPoint(i), ringPoint(i + 1), 0.006f, metal);
    }
}

void drawMuzzleFlash(const glm::mat4& pose, glm::vec3 origin) {
    if (flashT <= 0.0f) return;
    const float f = flashT / FLASH_TIME;
    const Material hot{{1.0f, 0.8f, 0.29f}, 0.0f, 8.0f, 4.6f * f, PAT_PLAIN};
    const Material flame{blastColor, 0.0f, 8.0f, 3.3f * f, PAT_PLAIN};
    rounded(pose, origin + glm::vec3(0, 0, -0.065f), {0.15f * f, 0.12f * f, 0.26f * f}, hot);
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * PI * i / 6.0f + globalTime * 9.0f;
        const glm::vec3 offset(cosf(a) * 0.19f, sinf(a) * 0.14f, -0.19f);
        roundedLink(pose, origin, origin + offset * f, 0.036f * f, flame);
    }
}


void drawHand(const glm::mat4& invView, float bx, float by) {
    if (zoom >= 0.99f) return;
    const float ads = aimBlend();
    const glm::mat4 view = glm::translate(invView, {bx * 0.7f, by * 0.7f, 0});
    const auto part = [&](glm::vec3 pos, glm::vec3 size, const Material& material) {
        drawPart(view * TRS(pos, size), material);
    };
    if (usingKit()) {
        drawGrip(view, {0.50f, -0.56f, -0.37f}, {0.33f, -0.38f, -0.55f}, {0.27f, -0.28f, -0.62f}, 1.0f);
        drawGrip(view, {-0.39f, -0.57f, -0.41f}, {0.01f, -0.38f, -0.56f}, {0.09f, -0.29f, -0.65f}, -1.0f);
        part({0.19f, -0.23f, -0.65f}, {0.23f, 0.16f, 0.13f}, med);
        part({0.19f, -0.23f, -0.58f}, {0.03f, 0.11f, 0.01f}, crossColor);
        part({0.19f, -0.23f, -0.58f}, {0.12f, 0.03f, 0.01f}, crossColor);
        return;
    }
    if (holdingGrenade()) {
        const glm::vec3 center(0.265f, -0.28f, -0.72f);
        drawGrip(view, {0.56f, -0.58f, -0.37f}, {0.35f, -0.39f, -0.61f},
            center + glm::vec3(0.035f, -0.033f, 0.009f), 1.0f);
        const float pull = pinHeld ? glm::clamp(pinT / specialPrep(PIN_HOLD), 0.0f, 1.0f) : 0.0f;
        drawGrip(view, {-0.48f, -0.58f, -0.37f}, {-0.18f, -0.35f, -0.58f},
            glm::mix(glm::vec3(-0.05f, -0.28f, -0.70f), center + glm::vec3(-0.12f, 0.05f, 0.01f), pull),
            -1.0f, true);
        const glm::mat4 prop = glm::rotate(glm::translate(view, center), -0.18f, {0, 0, 1});
        drawGrenade(prop, grenade == Throwable::Held);
        return;
    }
    const float lift = reloadT > 0 ? -0.13f * sinf(PI * reloadT / 1.75f) : 0.0f;
    const float kick = 0.09f * glm::smoothstep(0.62f, 0.86f, boltT);
    const glm::vec3 shift(-0.30f * ads, 0.205f * ads + lift, kick);
    const auto rifle = glm::translate(view, glm::vec3(0.30f, -0.37f, -0.70f) + shift)
        * glm::rotate(glm::mat4(1), -0.095f * (1.0f - ads), {0, 1, 0});
    const auto shape = [&](glm::vec3 pos, glm::vec3 size, const Material& material, bool round) {
        drawMesh(round ? rifleTube() : cubeMesh, rifle * TRS(pos, size), material);
    };
    const Material lens{{0.052f, 0.079f, 0.082f}, 0.52f, 50.0f, 0.0f, PAT_PLAIN};
    shape({0, -0.025f, 0.16f}, {0.117f, 0.155f, 0.42f}, wood, false);
    shape({0, 0.018f, -0.29f}, {0.096f, 0.087f, 0.53f}, wood, false);
    shape({0, 0.060f, -0.46f}, {0.041f, 0.041f, 0.63f}, metal, true);
    shape({0, 0.078f, 0.094f}, {0.095f, 0.073f, 0.23f}, metal, false);
    for (float z : {-0.048f, 0.13f})
        shape({0, 0.123f, z}, {0.067f, 0.079f, 0.038f}, metal, false);
    shape({0, 0.166f, 0.045f}, {0.069f, 0.069f, 0.34f}, metal, true);
    shape({0, 0.166f, 0.213f}, {0.104f, 0.104f, 0.073f}, metal, true);
    shape({0, 0.166f, 0.251f}, {0.085f, 0.085f, 0.005f}, lens, true);
    shape({0, 0.166f, -0.146f}, {0.086f, 0.086f, 0.067f}, metal, true);
    shape({0, 0.215f, 0.04f}, {0.054f, 0.038f, 0.054f}, metal, false);
    const float boltMove = boltT > 0.0f ? 0.11f * sinf(PI * boltT / 0.86f) : 0.0f;
    shape({0.054f, 0.066f + boltMove * 0.28f, 0.091f + boltMove}, {0.081f, 0.035f, 0.037f}, metal, false);
    drawGrip(view, {0.56f, -0.63f, -0.34f}, glm::vec3(0.40f, -0.47f, -0.48f) + shift,
        glm::vec3(0.334f, -0.399f, -0.53f + boltMove) + shift, 1.0f);
    drawGrip(view, {-0.23f, -0.67f, -0.43f}, glm::vec3(0.13f, -0.50f, -0.86f) + shift,
        glm::vec3(0.249f, -0.388f, -0.94f) + shift, -1.0f);
    drawMuzzleFlash(rifle, {0, 0.060f, -0.78f});
}


void drawWorld() {
    if (shadowPass) return;
    if (grenade == Throwable::Thrown)
        drawGrenade(glm::rotate(glm::translate(glm::mat4(1), grenadePos), fuse * 5.0f, {1, 0, 0}), false);
    if (burstT <= 0.0f) return;
    const float t = 1.0f - burstT / BURST_TIME;
    const glm::mat4 origin = glm::translate(glm::mat4(1), burstPos);
    const float hot = 1.0f - glm::smoothstep(0.03f, 0.44f, t);
    if (hot > 0.0f) {
        const Material core{{1.0f, 0.62f, 0.25f}, 0.0f, 8.0f, 3.8f * hot, PAT_PLAIN};
        const float size = (0.7f + glm::smoothstep(0.0f, 0.19f, t) * 4.7f) * hot;
        rounded(origin, {0, size * 0.27f, 0}, {size, size * 0.90f, size}, core);
        for (int i = 0; i < 11; ++i) {
            const float a = i * 2.39996f;
            const glm::vec3 tip(cosf(a) * size * 0.68f, size * (0.3f + 0.4f * glm::fract(i * 0.62f)),
                sinf(a) * size * 0.68f);
            roundedLink(origin, {0, 0, 0}, tip, std::max(0.02f, size * 0.17f), core);
        }
    }
    const float dust = glm::smoothstep(0.0f, 0.18f, t) * (1.0f - glm::smoothstep(0.52f, 1.0f, t));
    if (dust > 0.0f) {
        const Material smoke{{0.22f, 0.18f, 0.14f}, 0.02f, 11.0f, 0.0f, PAT_PLAIN};
        for (int i = 0; i < 13; ++i) {
            const float a = i * 2.39996f;
            const float r = t * (2.1f + glm::fract(i * 0.618f) * 4.2f);
            const float size = (0.42f + 2.4f * t) * dust;
            rounded(origin, {cosf(a) * r, t * (0.9f + i * 0.21f), sinf(a) * r},
                {size, size * 0.8f, size}, smoke);
        }
    }
    const float surge = 1.0f - glm::smoothstep(0.10f, 0.68f, t);
    if (surge > 0.0f) {
        const Material wave{blastColor, 0.0f, 8.0f, 2.0f * surge, PAT_PLAIN};
        const float radius = 0.35f + 8.2f * glm::smoothstep(0.0f, 0.69f, t);
        for (int i = 0; i < 32; ++i) {
            const auto point = [&](int j) {
                const float angle = PI * 2.0f * j / 32.0f;
                return glm::vec3(cosf(angle) * radius, 0.14f, sinf(angle) * radius);
            };
            roundedLink(origin, point(i), point(i + 1), 0.20f * surge, wave);
        }
    }
}

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 480.0f, x = w * 0.5f, y = h * 0.5f;
    const float scopeFade = glm::smoothstep(0.20f, 0.95f, zoom);
    if (scopeFade > 0.0f) {
        const glm::vec2 center(x, y);
        const float r = h * 0.35f;
        const auto ring = [&](float inner, float outer, glm::vec4 color, float highlight) {
            constexpr int segments = 80;
            for (int i = 0; i < segments; ++i) {
                const float a = PI * 2 * i / segments, c = PI * 2 * (i + 1) / segments;
                const glm::vec2 p(cosf(a), sinf(a)), q(cosf(c), sinf(c));
                const glm::vec4 shade = glm::vec4(glm::vec3(color) + highlight * std::max(0.0f, p.y), color.a * scopeFade);
                b.tri(center + p * inner, center + p * outer, center + q * outer, shade);
                b.tri(center + p * inner, center + q * outer, center + q * inner, shade);
            }
        };
        ring(r * 1.32f, static_cast<float>(w + h), {0.025f, 0.027f, 0.03f, 0.73f}, 0.0f);
        ring(r * 1.20f, r * 1.32f, {0.10f, 0.11f, 0.115f, 1.0f}, 0.055f);
        ring(r * 1.07f, r * 1.20f, {0.15f, 0.16f, 0.17f, 1.0f}, 0.075f);
        ring(r, r * 1.07f, {0.027f, 0.031f, 0.033f, 1.0f}, 0.02f);
        ring(r * 0.97f, r, {0.065f, 0.079f, 0.080f, 0.66f}, 0.0f);
        const glm::vec4 reticle(0.065f, 0.069f, 0.069f, 0.94f * scopeFade);
        const float thickness = std::max(1.0f, 1.1f * ui);
        b.rect(x - r * 0.79f, y - thickness * 0.5f, r * 1.58f, thickness, reticle);
        b.rect(x - thickness * 0.5f, y - r * 0.79f, thickness, r * 1.58f, reticle);
        for (int i = 1; i <= 4; ++i) {
            const float mark = y - r * (0.15f + 0.12f * i);
            const float half = r * (0.025f + 0.009f * i);
            b.rect(x - half, mark, 2 * half, thickness, reticle);
        }
    }

    if (flashT > 0.0f && scopeFade > 0.0f) {
        const float f = flashT / FLASH_TIME;
        const glm::vec2 core(x, y - h * 0.10f);
        const glm::vec4 flame(1.0f, 0.61f, 0.21f, 0.73f * f * scopeFade);
        for (int i = 0; i < 9; ++i) {
            const float a = PI * 2.0f * i / 9.0f + globalTime * 8.0f;
            const glm::vec2 radial(cosf(a), sinf(a)), side(-radial.y, radial.x);
            const float length = h * (0.065f + 0.032f * (i % 3)) * f;
            b.tri(core - side * length * 0.23f, core + radial * length, core + side * length * 0.23f, flame);
        }
    }
    const glm::vec4 white(0.88f, 0.92f, 0.84f, 1.0f);
    drawText(b, 18 * ui, 20 * ui, ui, "KAR98K  " + std::to_string(ammo) + " / 5", white);
    if (hidden()) drawTextCentered(b, x, y + 38 * ui, ui, "GHILLIE ACTIVE", white);
    if (pinHeld && grenade == Throwable::Held)
        b.rect(x - 22 * ui, y - 28 * ui, 44 * ui * glm::clamp(pinT / specialPrep(PIN_HOLD), 0.0f, 1.0f), 3 * ui, white);
    if (grenade == Throwable::Armed || grenade == Throwable::Thrown)
        drawTextCentered(b, x, y - 40 * ui, ui, "GRENADE " + std::to_string(static_cast<int>(ceilf(fuse))), white);
    if (usingKit())
        b.rect(x - 27 * ui, y - 28 * ui, 54 * ui * (1.0f - healT / specialPrep(HEAL_TIME)), 3 * ui, white);
}

AbilityDef definition() {
    AbilityDef d{};
    d.id = 11;
    d.name = "BATTLEGROUNDS";
    d.help = "LMB KAR98K  HOLD RMB SCOPE  R RELOAD\nQ GHILLIE  E GRENADE  HOLD SHIFT FIRST AID";
    d.lmb = primary;
    d.rmb = aimRifle;
    d.q = cloak;
    d.e = grenadeKey;
    d.shift = startHeal;
    d.release = release;
    d.reload = reload;
    d.cameraFovOverride = fovOverride;
    d.hidesFromEnemies = hidden;
    d.canUnequip = canUnequip;
    d.update = tick;
    d.unequip = clearActive;
    d.enterRoom = clearActive;
    d.reset = reset;
    d.drawHand = drawHand;
    d.drawWorld = drawWorld;
    d.drawHud = drawHud;
    return d;
}
}

REGISTER_ABILITY(definition());
