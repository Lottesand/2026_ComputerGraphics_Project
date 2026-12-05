// 능력 8: 냉기 분사, 얼음 파편, 급속 냉동, 얼음 경사로와 활주
#include "../cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

namespace {

constexpr float SPRAY_INTERVAL = 0.16f;
constexpr float SHARD_COOLDOWN = 0.42f;
constexpr float FLASH_COOLDOWN = 13.0f;
constexpr float RAMP_COOLDOWN = 10.0f;
constexpr float RAMP_TIME = 7.0f;
constexpr float GLIDE_SPEED = 15.5f;
constexpr float STEP_RISE = 0.25f;
constexpr float STEP_LENGTH = 0.78f;

const Material suit{glm::vec3(0.08f, 0.27f, 0.47f), 0.48f, 35.0f, 0.0f, PAT_PLAIN};
const Material pale{glm::vec3(0.76f, 0.87f, 0.92f), 0.31f, 30.0f, 0.06f, PAT_PLAIN};
const Material ice{glm::vec3(0.18f, 0.55f, 0.80f), 0.61f, 63.0f, 0.16f, PAT_CRYSTAL};
const Material frostGlow{glm::vec3(0.42f, 0.88f, 1.0f), 0.27f, 30.0f, 1.05f, PAT_PLAIN};

struct ShardShot { glm::vec3 pos, dir; float remaining; float damageScale = 1.0f; };
struct Trail { glm::vec3 pos; float time; };
struct FrostWave { glm::vec3 origin{}, dir{}; float age = 0.0f; bool active = false; };

std::vector<ShardShot> shots;
std::vector<Trail> trail;
FrostWave wave;
glm::mat3 orientation{1.0f};
glm::vec2 drift{};
glm::vec3 sprayEnd{}, rampEnd{};
float sprayReady = 0.0f, shardReady = 0.0f, flashReady = 0.0f, rampReady = 0.0f;
float sprayPose = 0.0f, shardPose = 0.0f, rampTime = 0.0f, trailWait = 0.0f;
bool sliding = false, coasting = false;

glm::vec3 flatForward() { return {sinf(player.yaw), 0.0f, -cosf(player.yaw)}; }

glm::vec3 muzzle(float side) {
    const glm::vec3 dir = forwardDir(), right = glm::cross(flatForward(), glm::vec3(0, 1, 0));
    const glm::vec3 eye = eyePosition();
    const glm::vec3 hand = eye + dir * 0.50f + right * (0.25f * side) - glm::cross(right, dir) * 0.22f;
    float stop;
    if (segmentBlocked(eye, hand, &stop)) return glm::mix(eye, hand, std::max(0.0f, stop - 0.025f));
    return hand;
}

void freeze(Enemy& enemy, float seconds) {
    enemy.frost = 0.0f;
    enemy.frozenUntil = std::max(enemy.frozenUntil, globalTime + seconds);
    spawnSparks(enemy.pos + glm::vec3(0, 0.9f, 0), frostGlow.color, 18, 4.4f);
}

void spray() {
    if (globalTime < sprayReady) return;
    sprayReady = globalTime + SPRAY_INTERVAL;
    sprayPose = 0.18f;
    const glm::vec3 start = eyePosition(), dir = forwardDir();
    sprayEnd = start + dir * 8.5f;
    float hit;
    if (segmentBlocked(start, sprayEnd, &hit)) sprayEnd = glm::mix(start, sprayEnd, hit);
    spawnSparks(muzzle(1.0f), frostGlow.color, 5, 2.6f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.57f, 0);
        const glm::vec3 delta = center - start;
        const float distance = glm::length(delta);
        if (distance > 8.5f || glm::dot(delta, dir) < distance * 0.94f || segmentBlocked(start, center)) continue;
        if (enemy.frozenUntil <= globalTime) {
            if (globalTime - enemy.frostTouchedAt > 1.15f) enemy.frost = 0.0f;
            enemy.frostTouchedAt = globalTime;
            enemy.frost += 0.25f;
            if (enemy.frost >= 1.0f) freeze(enemy, 2.25f);
        }
        damageEnemy(enemy, 0.075f, dir);
        spawnSparks(center, frostGlow.color, 4, 2.3f);
    }
}

void fireShard() {
    if (globalTime < shardReady) return;
    shardReady = globalTime + SHARD_COOLDOWN;
    shardPose = 0.19f;
    const glm::vec3 start = muzzle(-1.0f);
    const glm::vec3 dir = glm::normalize(eyePosition() + forwardDir() * 26.0f - start);
    shots.push_back({start, dir, 34.0f});
    if (hasSpecialAugment(SpecialAugment::TwinShot))
        shots.push_back({start, twinShotDirection(dir), 34.0f, 0.5f});
}

void tickShots(float dt) {
    for (auto& shot : shots) {
        const float step = std::min(shot.remaining, 64.0f * dt);
        if (step <= 0.0f) continue;
        glm::vec3 end = shot.pos + shot.dir * step;
        float t;
        const bool wall = segmentBlocked(shot.pos, end, &t);
        if (wall) end = glm::mix(shot.pos, end, t);
        Enemy* target = nullptr;
        float nearest = 1e8f;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(shot.pos, end, enemy.pos, ENEMY_R + 0.10f, ENEMY_H)) continue;
            const float depth = glm::dot(enemy.pos - shot.pos, shot.dir);
            if (depth >= nearest) continue;
            target = &enemy;
            nearest = depth;
        }
        if (target) {
            const bool frozen = target->frozenUntil > globalTime;
            if (frozen) target->frozenUntil = 0.0f;
            damageEnemy(*target, (frozen ? 1.25f : 0.5f) * shot.damageScale, shot.dir);
            spawnSparks(target->pos + glm::vec3(0, 1.0f, 0), frostGlow.color, frozen ? 26 : 9, frozen ? 6.0f : 3.0f);
            shot.remaining = 0.0f;
        } else if (wall) {
            spawnSparks(end, frostGlow.color, 10, 3.5f);
            shot.remaining = 0.0f;
        } else {
            shot.pos = end;
            shot.remaining -= step;
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
        [](const ShardShot& shot) { return shot.remaining <= 0.0f; }), shots.end());
}

void flashFreeze() {
    if (globalTime < flashReady) return;
    flashReady = globalTime + specialCooldown(FLASH_COOLDOWN);
    wave = {eyePosition(), forwardDir(), 0.0f, true};
    const auto inCone = [&](glm::vec3 pos) {
        const glm::vec3 offset = pos - wave.origin;
        const float distance = glm::length(offset);
        return distance <= specialRadius(18.0f) && glm::dot(offset, wave.dir) >= distance * 0.64f &&
            !segmentBlocked(wave.origin, pos);
    };
    for (auto& enemy : enemies) {
        if (enemy.alive && enemy.spawnT >= 0.5f && inCone(enemy.pos + glm::vec3(0, 1, 0)))
            freeze(enemy, 3.3f);
    }
    for (auto& bullet : bullets) {
        if (!bullet.alive || bullet.fromPlayer || !inCone(bullet.pos)) continue;
        bullet.alive = false;
        spawnSparks(bullet.pos, frostGlow.color, 6, 2.5f);
    }
    spawnSparks(wave.origin + wave.dir * 0.7f, frostGlow.color, 24, 4.4f);
}

void clearRamp() {
    boxes.erase(std::remove_if(boxes.begin(), boxes.end(),
        [](const Box& box) { return box.owner == &rampTime; }), boxes.end());
    rampTime = 0.0f;
}

bool overlapping(glm::vec3 mn, glm::vec3 mx, const Box& box) {
    return glm::all(glm::lessThan(mn, box.bmax() - glm::vec3(0.003f))) &&
        glm::all(glm::greaterThan(mx, box.bmin() + glm::vec3(0.003f)));
}

void createRamp() {
    if (globalTime < rampReady || rampTime > 0.0f) return;
    const glm::vec3 eye = eyePosition(), aim = forwardDir(), ahead = flatForward();
    const glm::vec3 axis = fabsf(ahead.x) >= fabsf(ahead.z)
        ? glm::vec3(ahead.x < 0 ? -1.0f : 1.0f, 0, 0)
        : glm::vec3(0, 0, ahead.z < 0 ? -1.0f : 1.0f);
    glm::vec3 start = player.pos + axis * 1.44f;
    float hit;
    if (segmentBlocked(eye, eye + aim * 7.0f, &hit)) {
        const glm::vec3 aimed = eye + aim * (7.0f * hit);
        const float aheadDistance = glm::dot(aimed - player.pos, axis);
        const float floor = groundHeightAt(aimed + glm::vec3(0, 0.06f, 0), 0.12f);
        if (aheadDistance >= 1.1f && fabsf(aimed.y - floor) < 0.12f) start = aimed;
    }
    const float floor = groundHeightAt(start + glm::vec3(0, 0.12f, 0), PLAYER_R * 0.8f);
    if (fabsf(floor - player.pos.y) > 1.6f) return;
    const bool alongX = fabsf(axis.x) > 0.5f;
    std::vector<Box> steps;
    for (int i = 0; i < 11; ++i) {
        const float height = STEP_RISE * (i + 1);
        const glm::vec3 center = glm::vec3(start.x, floor + height * 0.5f, start.z) + axis * (STEP_LENGTH * i);
        const glm::vec3 size(alongX ? STEP_LENGTH : 2.45f, height, alongX ? 2.45f : STEP_LENGTH);
        const glm::vec3 mn = center - size * 0.5f, mx = center + size * 0.5f;
        const glm::vec3 head = mx + glm::vec3(0, PLAYER_H + 0.15f, 0);
        if (std::max(fabsf(center.x) + size.x * 0.5f, fabsf(center.z) + size.z * 0.5f) >= ROOM_HALF - 0.2f ||
            head.y >= 2.0f * ROOM_HALF) break;
        const bool blocked = std::any_of(boxes.begin(), boxes.end(), [&](const Box& box) {
            return box.solid && overlapping(mn, head, box);
        });
        if (blocked) break;
        Box step{center, size, ice, true};
        step.owner = &rampTime;
        steps.push_back(step);
    }
    if (steps.size() < 3) return;
    const auto& last = steps.back();
    rampEnd = last.center + glm::vec3(0, last.size.y * 0.5f + 0.035f, 0) + axis * (STEP_LENGTH * 0.36f);
    boxes.insert(boxes.end(), steps.begin(), steps.end());
    rampTime = specialDuration(RAMP_TIME);
    rampReady = globalTime + specialCooldown(RAMP_COOLDOWN);
    spawnSparks(start + glm::vec3(0, 0.3f, 0), frostGlow.color, 28, 5.0f);
}

void startGlide() {
    if (!player.onGround || grap.active) return;
    const glm::vec3 forward = flatForward();
    if (!coasting) drift = glm::vec2(player.vel.x, player.vel.z);
    if (glm::length(drift) < 2.0f) drift = glm::vec2(forward.x, forward.z) * 4.0f;
    sliding = coasting = true;
    slideT = 0.0f;
}

void release(AbilityKey key) {
    if (key == AK_SHIFT) sliding = false;
}

glm::vec2 groundVelocity(float dt, glm::vec2 wish, glm::vec2 adjusted) {
    if (!coasting) return adjusted;
    if (sliding) {
        const glm::vec3 forward = flatForward();
        const glm::vec2 direction = glm::length(wish) > 0.01f ? glm::normalize(wish) : glm::vec2(forward.x, forward.z);
        drift = glm::mix(drift, direction * specialTravel(GLIDE_SPEED), std::min(1.0f, 4.8f * dt));
        return drift;
    }
    drift = glm::mix(drift, adjusted, std::min(1.0f, 3.6f * dt));
    if (glm::length(drift - adjusted) < 1.0f) {
        coasting = false;
        return adjusted;
    }
    return drift;
}

void clearRoom() {
    clearRamp();
    shots.clear();
    trail.clear();
    wave = FrostWave{};
    sprayPose = shardPose = trailWait = 0.0f;
    sliding = coasting = false;
    orientation = worldOrient;
}

void reset() {
    clearRoom();
    sprayReady = shardReady = flashReady = rampReady = 0.0f;
}

void tick(float dt) {
    if (orientation != worldOrient) clearRoom();
    if (abilityHeld(AK_LMB)) spray();
    sprayPose = std::max(0.0f, sprayPose - dt);
    shardPose = std::max(0.0f, shardPose - dt);
    if (rampTime > 0.0f) {
        rampTime -= dt;
        if (rampTime <= 0.0f) clearRamp();
    }
    if (wave.active) {
        wave.age += dt;
        if (wave.age >= 0.52f) wave.active = false;
    }
    for (auto& mark : trail) mark.time -= dt;
    trail.erase(std::remove_if(trail.begin(), trail.end(),
        [](const Trail& mark) { return mark.time <= 0.0f; }), trail.end());
    if (!player.onGround) sliding = coasting = false;
    if (sliding && player.onGround) {
        trailWait -= dt;
        if (trailWait <= 0.0f) {
            trailWait = 0.055f;
            trail.push_back({player.pos + glm::vec3(0, 0.025f, 0), 1.15f});
        }
    }
    tickShots(dt);
}

void piece(const glm::mat4& pose, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(cubeMesh, pose * TRS(pos, size), material);
}

void ray(glm::vec3 start, glm::vec3 end, float width, const Material& material) {
    const glm::vec3 span = end - start;
    const float length = glm::length(span);
    if (length <= 0.001f) return;
    const glm::mat4 pose = glm::translate(glm::mat4(1.0f), (start + end) * 0.5f) *
        orientTo(span) * glm::scale(glm::mat4(1.0f), glm::vec3(width, width, length));
    drawMesh(cubeMesh, pose, material);
}

void drawWorld() {
    if (shadowPass) return;
    for (const auto& mark : trail) {
        const float fade = mark.time / 1.15f;
        Material tile = ice;
        tile.emissive += fade * 0.20f;
        const float size = 0.43f + fade * 0.37f;
        drawMesh(cubeMesh, TRS(mark.pos, {size, 0.028f, size}), tile);
    }
    if (rampTime > 0.0f)
        drawMesh(cubeMesh, TRS(rampEnd, {0.086f, 0.041f, 0.086f}), frostGlow);
    for (const auto& enemy : enemies) {
        if (!enemy.alive || enemy.frozenUntil <= globalTime) continue;
        const glm::mat4 pose = glm::translate(glm::mat4(1.0f), enemy.pos);
        for (const float side : {-1.0f, 1.0f}) {
            glm::mat4 crystal = glm::translate(pose, glm::vec3(side * 0.36f, 0.68f, side * 0.18f));
            crystal = glm::rotate(crystal, side * 0.24f, glm::vec3(0, 0, 1));
            drawMesh(tetraMesh, glm::scale(crystal, glm::vec3(0.48f, 1.27f, 0.52f)), ice);
        }
        piece(pose, {0, 0.085f, 0}, {0.97f, 0.12f, 0.97f}, frostGlow);
    }
    for (const auto& shot : shots)
        drawMesh(tetraMesh, glm::translate(glm::mat4(1.0f), shot.pos) * orientTo(shot.dir) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.19f, 0.19f, 0.68f)), frostGlow);
    if (sprayPose > 0.0f) {
        const glm::vec3 toward = eyePosition();
        if (glm::distance(toward, sprayEnd) > 0.25f) {
            const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0, 1, 0));
            for (int i = 0; i < 5; ++i) {
                const float side = (float)i / 4.0f - 0.5f;
                const glm::vec3 end = sprayEnd + right * side * 1.15f + glm::vec3(0, 0.12f * sinf(globalTime * 24 + i), 0);
                ray(muzzle(1.0f) + glm::vec3(0, 0.02f * i, 0), end, 0.018f, frostGlow);
            }
        }
    }
    if (wave.active) {
        const float age = wave.age / 0.52f;
        const float distance = specialRadius(18.0f) * age;
        const glm::vec3 turn(0, 1, 0);
        const auto point = [&](float at) {
            const glm::vec3 dir = glm::vec3(glm::rotate(glm::mat4(1.0f), at * 0.87f, turn) * glm::vec4(wave.dir, 0));
            return wave.origin + dir * distance + glm::vec3(0, -0.32f + 0.31f * cosf(at * PI), 0);
        };
        Material color = frostGlow;
        color.emissive *= 1.0f - age * 0.7f;
        for (int i = 0; i < 16; ++i) {
            const float a = i / 8.0f - 1.0f, b = (i + 1) / 8.0f - 1.0f;
            ray(point(a), point(b), 0.09f + 0.11f * (1.0f - age), color);
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    for (float side : {-1.0f, 1.0f}) {
        const float push = side > 0.0f ? std::min(1.0f, sprayPose * 9.0f) : std::min(1.0f, shardPose * 7.0f);
        glm::mat4 pose = glm::translate(view, glm::vec3(side * (0.32f - push * 0.07f) + bx,
            -0.30f - by + 0.06f * push, -0.59f - push * 0.19f));
        pose = glm::rotate(pose, side * 0.20f, glm::vec3(0, 0, 1));
        piece(pose, {0, -0.08f, 0.13f}, {0.15f, 0.13f, 0.24f}, suit);
        piece(pose, {0, -0.022f, 0.045f}, {0.15f, 0.105f, 0.12f}, pale);
        piece(pose, {0, 0.015f, -0.028f}, {0.137f, 0.08f, 0.112f}, suit);
        for (int digit = 0; digit < 4; ++digit)
            piece(pose, {(digit - 1.5f) * 0.032f, 0.023f, -0.073f - push * 0.043f},
                {0.024f, 0.045f, 0.086f}, pale);
        if (push > 0.01f) drawMesh(tetraMesh, pose * TRS({0, 0.018f, -0.16f},
            glm::vec3(0.11f + 0.04f * push)), frostGlow);
    }
}

void drawHud(Batch2D& batch, int width, int height) {
    const float scale = height / 360.0f;
    const auto label = [&](const std::string& text, int y) {
        drawText(batch, width - textWidth(text, scale) - 12.0f * scale, y * scale, scale, text,
            glm::vec4(0.74f, 0.9f, 1.0f, 1.0f));
    };
    const int q = (int)ceilf(std::max(0.0f, flashReady - globalTime));
    const int e = (int)ceilf(std::max(0.0f, rampReady - globalTime));
    label(q > 0 ? "[Q] FREEZE " + std::to_string(q) : "[Q] FREEZE READY", 16);
    label(e > 0 ? "[E] RAMP " + std::to_string(e) : "[E] RAMP READY", 30);
    if (sliding) label("ICE GLIDE", 44);
    label(cooldownLabel("[RMB] SHARD", shardReady - globalTime), 72);
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 8;
    ability.name = "FROZONE";
    ability.help = "HOLD LMB FROST   RMB SHARD   Q FLASH FREEZE\nE ICE RAMP   HOLD SHIFT GLIDE   SPACE JUMP";
    ability.lmb = spray;
    ability.rmb = fireShard;
    ability.q = flashFreeze;
    ability.e = createRamp;
    ability.shift = startGlide;
    ability.release = release;
    ability.groundVelocity = groundVelocity;
    ability.update = tick;
    ability.equip = clearRoom;
    ability.unequip = clearRoom;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
