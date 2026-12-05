// 능력 5: 공기포, 빅라이트, 통과형 문, 타임보자기, 헬리콥터
#include "../cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

#include <array>

namespace {

constexpr float AIR_INTERVAL = 0.22f;
constexpr float AIR_SPEED = 112.0f;
constexpr float LIGHT_RANGE = 28.0f;
constexpr float LIGHT_TIME = 4.0f;
constexpr float LIGHT_COOLDOWN = 8.0f;
constexpr float CLOTH_RADIUS = 5.0f;
constexpr float CLOTH_TIME = 3.0f;
constexpr float CLOTH_COOLDOWN = 12.0f;
constexpr float FLIGHT_TIME = 4.0f;
constexpr float DOOR_HOLD = 0.6f;
constexpr float DOOR_WIDTH = 0.86f;   // 반폭
constexpr float DOOR_HEIGHT = 1.22f;  // 반높이
constexpr float DOOR_DEPTH = 0.16f;

const Material sleeve{ glm::vec3(0.08f, 0.53f, 0.79f), 0.30f, 24.0f, 0.0f, PAT_PLAIN };
const Material white{ glm::vec3(0.87f, 0.91f, 0.94f), 0.20f, 22.0f, 0.0f, PAT_PLAIN };
const Material casing{ glm::vec3(0.26f, 0.30f, 0.43f), 0.55f, 38.0f, 0.0f, PAT_BRUSHED };
const Material pink{ glm::vec3(0.84f, 0.26f, 0.51f), 0.34f, 26.0f, 0.03f, PAT_PLAIN };
const Material trim{ glm::vec3(1.0f, 0.66f, 0.28f), 0.42f, 30.0f, 0.10f, PAT_PLAIN };
const Material red{ glm::vec3(0.65f, 0.095f, 0.18f), 0.25f, 24.0f, 0.0f, PAT_PLAIN };
const Material energy{ glm::vec3(0.35f, 0.88f, 1.0f), 0.14f, 16.0f, 1.0f, PAT_PLAIN };

struct Door {
    glm::vec3 center{}, normal{}, up{}, right{};
    bool installed = false;
};

struct Surface {
    glm::vec3 pos{}, normal{};
    bool hit = false;
};

struct AirShot {
    glm::vec3 pos, dir;
    float remaining;
    float damage = 0.75f;
};

std::array<Door, 2> doors;
std::vector<AirShot> shots;
AbilityKey equipped = AK_COUNT;
float airReadyAt = 0.0f, lightReadyAt = 0.0f, clothReadyAt = 0.0f;
float airKick = 0.0f, lightFlash = 0.0f, clothTime = 0.0f, flightTime = 0.0f;
glm::vec3 lightStart{}, lightEnd{}, clothCenter{}, previousCenter{};
glm::mat3 orientation{1.0f};
float qHold = 0.0f, portalLock = 0.0f;
bool qPending = false, flightAvailable = true;

glm::vec3 horizontalForward() {
    return {sinf(player.yaw), 0.0f, -cosf(player.yaw)};
}

glm::vec3 bodyCenter() {
    return player.pos + glm::vec3(0, PLAYER_H * 0.5f, 0);
}

glm::vec3 fromView(glm::vec3 point) {
    const glm::vec3 forward = forwardDir();
    const glm::vec3 right = glm::cross(horizontalForward(), glm::vec3(0, 1, 0));
    return eyePosition() + point.x * right + point.y * glm::cross(right, forward) - point.z * forward;
}

Surface aimSurface(float range) {
    const glm::vec3 origin = eyePosition(), dir = forwardDir(), end = origin + dir * range;
    Surface surface;
    float best = 2.0f;
    const auto plane = [&](int axis, float coordinate, float normal) {
        if (dir[axis] * normal >= -1e-5f) return;
        const float t = (coordinate - origin[axis]) / (dir[axis] * range);
        if (t < 0.0f || t > 1.0f || t >= best) return;
        glm::vec3 inward(0.0f);
        inward[axis] = normal;
        surface = {glm::mix(origin, end, t), inward, true};
        best = t;
    };
    plane(1, 0.0f, 1.0f);
    plane(1, 2.0f * ROOM_HALF, -1.0f);
    for (int axis : {0, 2}) {
        plane(axis, -ROOM_HALF, 1.0f);
        plane(axis, ROOM_HALF, -1.0f);
    }
    for (const auto& box : boxes) {
        if (!box.solid) continue;
        float t;
        if (!segAABB(origin, end, box.bmin(), box.bmax(), t) || t >= best) continue;
        const glm::vec3 contact = glm::mix(origin, end, t);
        glm::vec3 normal(0.0f);
        float nearest = 1e8f;
        for (int axis = 0; axis < 3; ++axis) {
            if (fabsf(dir[axis]) < 1e-6f) continue;
            const float face = dir[axis] > 0.0f ? box.bmin()[axis] : box.bmax()[axis];
            const float gap = fabsf(face - contact[axis]);
            if (gap >= nearest) continue;
            nearest = gap;
            normal = glm::vec3(0.0f);
            normal[axis] = dir[axis] > 0.0f ? -1.0f : 1.0f;
        }
        best = t;
        surface = {contact, normal, true};
    }
    return surface;
}

glm::vec3 exitFeet(const Door& door) {
    const float offset = fabsf(door.normal.y) > 0.5f ? PLAYER_H * 0.5f + 0.22f : PLAYER_R + 0.27f;
    return door.center + door.normal * offset - glm::vec3(0, PLAYER_H * 0.5f, 0);
}

bool roomHasSpace(glm::vec3 feet) {
    const float edge = ROOM_HALF - PLAYER_R;
    if (fabsf(feet.x) > edge || fabsf(feet.z) > edge || feet.y < -0.001f ||
        feet.y + PLAYER_H > 2.0f * ROOM_HALF) return false;
    const glm::vec3 mn = feet - glm::vec3(PLAYER_R, 0, PLAYER_R);
    const glm::vec3 mx = feet + glm::vec3(PLAYER_R, PLAYER_H, PLAYER_R);
    for (const auto& box : boxes) {
        if (box.solid && glm::all(glm::lessThan(mn, box.bmax() - glm::vec3(0.003f))) &&
            glm::all(glm::greaterThan(mx, box.bmin() + glm::vec3(0.003f)))) return false;
    }
    return true;
}

void placeDoor() {
    auto slot = std::find_if(doors.begin(), doors.end(), [](const Door& door) { return !door.installed; });
    if (slot == doors.end()) return;
    const Surface surface = aimSurface(32.0f);
    if (!surface.hit) return;

    Door door;
    if (surface.normal.y > 0.5f) {
        door.normal = -horizontalForward();
        door.up = glm::vec3(0, 1, 0);
        door.center = surface.pos + door.up * (DOOR_HEIGHT + 0.055f);
    } else if (fabsf(surface.normal.y) < 0.5f) {
        door.normal = surface.normal;
        door.center = surface.pos + door.normal * DOOR_DEPTH;
        door.up = glm::vec3(0, 1, 0);
        const glm::vec3 front = door.center + door.normal * (PLAYER_R + 0.3f);
        const float ground = groundHeightAt(front, PLAYER_R);
        if (door.center.y - ground < DOOR_HEIGHT + 1.1f)
            door.center.y = ground + DOOR_HEIGHT + 0.04f;
    } else {
        door.normal = surface.normal;
        door.center = surface.pos + door.normal * DOOR_DEPTH;
        door.up = horizontalForward();
    }
    door.right = glm::normalize(glm::cross(door.up, door.normal));
    if (!roomHasSpace(exitFeet(door))) return;
    for (const auto& installed : doors) {
        if (installed.installed && glm::distance(installed.center, door.center) < 2.0f) return;
    }
    door.installed = true;
    *slot = door;
    previousCenter = bodyCenter();
    spawnSparks(door.center, pink.color, 12, 2.0f);
}

Door* aimedDoor() {
    const glm::vec3 eye = eyePosition(), forward = forwardDir();
    float best = 32.0f;
    Door* target = nullptr;
    for (auto& door : doors) {
        if (!door.installed) continue;
        const float denom = glm::dot(forward, door.normal);
        if (fabsf(denom) < 0.001f) continue;
        const float range = glm::dot(door.center - eye, door.normal) / denom;
        if (range <= 0.0f || range >= best) continue;
        const glm::vec3 offset = eye + forward * range - door.center;
        if (fabsf(glm::dot(offset, door.right)) > DOOR_WIDTH + 0.1f ||
            fabsf(glm::dot(offset, door.up)) > DOOR_HEIGHT + 0.1f ||
            segmentBlocked(eye, eye + forward * std::max(0.0f, range - 0.04f))) continue;
        best = range;
        target = &door;
    }
    return target;
}

bool enters(const Door& door, glm::vec3 center) {
    const glm::vec3 offset = center - door.center;
    const float depth = glm::dot(offset, door.normal);
    const float depthLimit = fabsf(door.normal.y) > 0.5f ? 1.04f : 0.54f;
    const float apertureHeight = fabsf(door.normal.y) > 0.5f ? DOOR_HEIGHT - 0.16f : DOOR_HEIGHT - 0.66f;
    return depth >= -0.04f && depth <= depthLimit &&
           fabsf(glm::dot(offset, door.right)) <= DOOR_WIDTH - 0.12f &&
           fabsf(glm::dot(offset, door.up)) <= apertureHeight;
}

void tickDoors(float dt) {
    const glm::vec3 current = bodyCenter();
    portalLock = std::max(0.0f, portalLock - dt);
    if (portalLock <= 0.0f && doors[0].installed && doors[1].installed) {
        for (size_t i = 0; i < doors.size(); ++i) {
            if (enters(doors[i], previousCenter) || !enters(doors[i], current)) continue;
            const Door& other = doors[1 - i];
            const glm::vec3 feet = exitFeet(other);
            if (!roomHasSpace(feet)) continue;
            releaseGrapple();
            slideT = 0.0f;
            player.pos = feet;
            player.vel = other.normal * 1.8f;
            player.onGround = false;
            if (fabsf(other.normal.y) < 0.5f)
                player.yaw = atan2f(other.normal.x, -other.normal.z);
            portalLock = 0.45f;
            spawnSparks(doors[i].center, pink.color, 15, 2.8f);
            spawnSparks(other.center, energy.color, 15, 2.8f);
            break;
        }
    }
    previousCenter = bodyCenter();
}

Enemy* firstEnemy(glm::vec3 start, glm::vec3 end, float padding) {
    Enemy* target = nullptr;
    float best = 1e8f;
    const glm::vec3 span = end - start;
    for (auto& enemy : enemies) {
        const float scale = enemyScale(enemy);
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(start, end, enemy.pos, ENEMY_R * scale + padding, ENEMY_H * scale)) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * scale * 0.5f, 0);
        const float depth = glm::dot(center - start, span);
        if (depth >= best) continue;
        best = depth;
        target = &enemy;
    }
    return target;
}

void fireAir() {
    if (globalTime < airReadyAt) return;
    airReadyAt = globalTime + AIR_INTERVAL;
    airKick = 0.17f;
    const glm::vec3 eye = eyePosition(), forward = forwardDir();
    glm::vec3 muzzle = fromView({0.28f, -0.24f, -0.78f});
    float wallTime;
    if (segmentBlocked(eye, muzzle, &wallTime)) muzzle = glm::mix(eye, muzzle, std::max(0.0f, wallTime - 0.03f));
    const glm::vec3 aim = eye + forward * 24.0f;
    const glm::vec3 direction = glm::normalize(aim - muzzle);
    shots.push_back({muzzle, direction, 30.0f});
    if (hasSpecialAugment(SpecialAugment::TwinShot))
        shots.push_back({muzzle, twinShotDirection(direction), 30.0f, 0.375f});
    spawnSparks(muzzle, energy.color, 10, 2.0f);
}

void tickAir(float dt) {
    for (auto& shot : shots) {
        const float distance = std::min(shot.remaining, AIR_SPEED * dt);
        if (distance <= 0.0f) continue;
        glm::vec3 end = shot.pos + shot.dir * distance;
        float wallTime;
        const bool wall = segmentBlocked(shot.pos, end, &wallTime);
        if (wall) end = glm::mix(shot.pos, end, wallTime);
        if (Enemy* enemy = firstEnemy(shot.pos, end, 0.15f)) {
            const glm::vec3 center = enemy->pos + glm::vec3(0, ENEMY_H * 0.48f, 0);
            damageEnemy(*enemy, shot.damage, shot.dir);
            if (enemy->alive) {
                const glm::vec2 horizontal(shot.dir.x, shot.dir.z);
                const float len = glm::length(horizontal);
                if (len > 0.001f) {
                    const glm::vec3 delta(specialPush(2.0f) * horizontal.x / len, 0, specialPush(2.0f) * horizontal.y / len);
                    const float edge = ROOM_HALF - ENEMY_R;
                    const glm::vec3 destination = glm::clamp(enemy->pos + delta,
                        glm::vec3(-edge, enemy->pos.y, -edge), glm::vec3(edge, enemy->pos.y, edge));
                    const glm::vec3 travel = destination - enemy->pos;
                    float stop;
                    if (segmentBlocked(center, center + travel, &stop))
                        enemy->pos += travel * std::max(0.0f, stop - 0.20f);
                    else enemy->pos = destination;
                }
            }
            spawnSparks(center, energy.color, 15, 3.4f);
            shot.remaining = 0.0f;
        } else if (wall) {
            spawnSparks(end, energy.color, 8, 2.0f);
            shot.remaining = 0.0f;
        } else {
            shot.pos = end;
            shot.remaining -= distance;
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
        [](const AirShot& shot) { return shot.remaining <= 0.0f; }), shots.end());
}

void useLight() {
    if (globalTime < lightReadyAt) return;
    const glm::vec3 eye = eyePosition();
    glm::vec3 far = eye + forwardDir() * LIGHT_RANGE;
    float wallTime;
    if (segmentBlocked(eye, far, &wallTime)) far = glm::mix(eye, far, wallTime);
    lightStart = fromView({0.28f, -0.19f, -0.74f});
    lightEnd = far;
    lightFlash = 0.17f;
    if (Enemy* enemy = firstEnemy(eye, far, 0.05f)) {
        enemy->enlargedUntil = globalTime + LIGHT_TIME;
        lightReadyAt = globalTime + specialCooldown(LIGHT_COOLDOWN);
        lightEnd = enemy->pos + glm::vec3(0, ENEMY_H * 0.7f, 0);
        spawnSparks(lightEnd, trim.color, 22, 3.1f);
    }
}

void unfoldCloth() {
    if (globalTime < clothReadyAt) return;
    const Surface surface = aimSurface(23.0f);
    const glm::vec3 eye = eyePosition(), forward = forwardDir();
    const glm::vec3 end = surface.hit ? surface.pos : eye + forward * 23.0f;
    if (const Enemy* enemy = firstEnemy(eye, end, 0.18f))
        clothCenter = enemy->pos + glm::vec3(0, ENEMY_H * enemyScale(*enemy) * 0.5f, 0);
    else
        clothCenter = surface.hit ? surface.pos + surface.normal * 0.09f : eye + forward * 9.0f;
    clothTime = specialDuration(CLOTH_TIME);
    clothReadyAt = globalTime + specialCooldown(CLOTH_COOLDOWN);
    spawnSparks(clothCenter, pink.color, 18, 2.7f);
}

float timeAt(glm::vec3 pos) {
    return clothTime > 0.0f && glm::distance(pos, clothCenter) <= CLOTH_RADIUS ? 0.0f : 1.0f;
}

void startFlight() {
    if (!flightAvailable || flightTime > 0.0f) return;
    flightAvailable = false;
    flightTime = FLIGHT_TIME;
    slideT = 0.0f;
    releaseGrapple();
    player.onGround = false;
    player.vel.y = 6.4f;
}

void tickFlight(float dt) {
    if (flightTime <= 0.0f) {
        if (player.onGround) flightAvailable = true;
        return;
    }
    flightTime = std::max(0.0f, flightTime - dt);
    if (flightTime <= 0.0f) {
        player.vel.y = std::min(0.0f, player.vel.y);
        return;
    }
    const glm::vec3 forward = horizontalForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const auto key = [](int code) { return glfwGetKey(gWindow, code) == GLFW_PRESS ? 1.0f : 0.0f; };
    glm::vec3 wish = forward * (key(GLFW_KEY_W) - key(GLFW_KEY_S)) + right * (key(GLFW_KEY_D) - key(GLFW_KEY_A));
    if (glm::length(wish) > 0.01f) wish = glm::normalize(wish) * specialTravel(7.0f);
    player.vel.x = wish.x;
    player.vel.z = wish.z;
    const glm::vec3 head = player.pos + glm::vec3(0, PLAYER_H - 0.04f, 0);
    player.vel.y = segmentBlocked(head, head + glm::vec3(0, 0.12f + 6.4f * dt, 0)) ? 0.0f : 6.4f;
}

bool select(AbilityKey key) {
    if (equipped == key) return true;
    equipped = key;
    qPending = false;
    return false;
}

void leftClick() {
    if (!abilityHeld(AK_RMB) && (select(AK_LMB) || flightTime > 0.0f)) fireAir();
}

void rightClick() {
    if (!abilityHeld(AK_LMB) && (select(AK_RMB) || flightTime > 0.0f)) useLight();
}

void pressQ() {
    if (!select(AK_Q)) return;
    qPending = true;
    qHold = 0.0f;
}

void pressE() {
    if (select(AK_E) || flightTime > 0.0f) unfoldCloth();
}

void pressShift() {
    if (select(AK_SHIFT)) startFlight();
}

void release(AbilityKey key) {
    if (key == AK_Q && qPending) {
        qPending = false;
        if (qHold < specialPrep(DOOR_HOLD)) placeDoor();
    }
}

void clearRoom() {
    doors = {};
    shots.clear();
    clothTime = airKick = lightFlash = 0.0f;
    if (flightTime > 0.0f) player.vel.y = std::min(0.0f, player.vel.y);
    flightTime = portalLock = 0.0f;
    flightAvailable = true;
    qPending = false;
    orientation = worldOrient;
    previousCenter = bodyCenter();
}

void equip() {
    clearRoom();
    equipped = AK_COUNT;
}

void reset() {
    equip();
    airReadyAt = lightReadyAt = clothReadyAt = 0.0f;
}

void tick(float dt) {
    if (orientation != worldOrient) {
        const glm::mat3 change = worldOrient * glm::transpose(orientation);
        for (auto& door : doors) {
            if (!door.installed) continue;
            door.center = ROOM_C + change * (door.center - ROOM_C);
            door.normal = change * door.normal;
            door.right = change * door.right;
            door.up = change * door.up;
        }
        clothCenter = ROOM_C + change * (clothCenter - ROOM_C);
        shots.clear();
        lightFlash = 0.0f;
        portalLock = 0.45f;
        orientation = worldOrient;
        previousCenter = bodyCenter();
    }
    if (qPending && abilityHeld(AK_Q)) {
        qHold += dt;
        if (qHold >= specialPrep(DOOR_HOLD)) {
            qPending = false;
            if (Door* target = aimedDoor()) *target = Door{};
        }
    }
    airKick = std::max(0.0f, airKick - dt);
    lightFlash = std::max(0.0f, lightFlash - dt);
    clothTime = std::max(0.0f, clothTime - dt);
    tickFlight(dt);
    tickDoors(dt);
    if (equipped == AK_LMB && abilityHeld(AK_LMB) && !abilityHeld(AK_RMB)) fireAir();
    tickAir(dt);
}

void part(const glm::mat4& model, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(cubeMesh, model * TRS(pos, size), material);
}

void line(glm::vec3 start, glm::vec3 end, float width, const Material& material) {
    const glm::vec3 axis = end - start;
    const float length = glm::length(axis);
    if (length <= 0.001f) return;
    const glm::mat4 pose = glm::translate(glm::mat4(1.0f), (start + end) * 0.5f) *
        orientTo(axis) * glm::scale(glm::mat4(1.0f), glm::vec3(width, width, length));
    drawMesh(cubeMesh, pose, material);
}

const Mesh& roundMesh() {
    static const Mesh mesh = [] {
        std::vector<float> verts;
        constexpr int radial = 24, stacks = 12;
        const auto point = [](int y, int side) {
            const float lat = PI * (float)y / stacks, lon = 2.0f * PI * side / radial;
            return glm::vec3(sinf(lat) * cosf(lon), cosf(lat), sinf(lat) * sinf(lon)) * 0.5f;
        };
        const auto triangle = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            for (const glm::vec3 p : {a, b, c}) pushVert(verts, p, glm::normalize(p));
        };
        for (int y = 0; y < stacks; ++y) {
            for (int i = 0; i < radial; ++i) {
                const auto a = point(y, i), b = point(y, i + 1);
                const auto c = point(y + 1, i + 1), d = point(y + 1, i);
                if (y != 0) triangle(a, b, c);
                if (y != stacks - 1) triangle(a, c, d);
            }
        }
        return uploadMesh(verts);
    }();
    return mesh;
}

const Mesh& sleeveMesh() {
    static const Mesh mesh = [] {
        std::vector<float> verts;
        constexpr int rings = 12, sides = 24;
        const glm::vec3 wrist(0.018f, -0.019f, 0.024f);
        const glm::vec3 bend(0.16f, -0.105f, 0.147f);
        const glm::vec3 elbow(0.425f, -0.32f, 0.33f);
        const auto point = [&](int ring, int side) {
            const float t = (float)ring / rings;
            const glm::vec3 center = glm::mix(glm::mix(wrist, bend, t), glm::mix(bend, elbow, t), t);
            const glm::vec3 axis = glm::normalize(glm::mix(bend - wrist, elbow - bend, t));
            const glm::vec3 u = glm::normalize(glm::cross(axis, glm::vec3(0, 1, 0)));
            const glm::vec3 v = glm::cross(axis, u);
            const float angle = 2.0f * PI * side / sides;
            const glm::vec3 normal = u * cosf(angle) + v * sinf(angle);
            const float radius = glm::mix(0.071f, 0.139f, t);
            pushVert(verts, center + normal * radius, normal);
        };
        for (int ring = 0; ring < rings; ++ring) {
            for (int side = 0; side < sides; ++side) {
                point(ring, side);
                point(ring, side + 1);
                point(ring + 1, side + 1);
                point(ring, side);
                point(ring + 1, side + 1);
                point(ring + 1, side);
            }
        }
        return uploadMesh(verts);
    }();
    return mesh;
}

const Mesh& ringMesh() {
    static const Mesh mesh = [] {
        std::vector<float> verts;
        constexpr int radial = 32;
        const auto point = [](int side, float radius, float z) {
            const float angle = 2.0f * PI * side / radial;
            return glm::vec3(cosf(angle) * radius, sinf(angle) * radius, z);
        };
        for (int i = 0; i < radial; ++i) {
            const int j = i + 1;
            const auto a = point(i, 0.5f, 0.5f), b = point(j, 0.5f, 0.5f);
            const auto c = point(j, 0.36f, 0.5f), d = point(i, 0.36f, 0.5f);
            const glm::vec3 depth(0, 0, 1);
            pushQuad(verts, a, b, c, d);
            pushQuad(verts, d - depth, c - depth, b - depth, a - depth);
            pushQuad(verts, a - depth, b - depth, b, a);
            pushQuad(verts, d, c, c - depth, d - depth);
        }
        return uploadMesh(verts);
    }();
    return mesh;
}

void doorModel(const glm::mat4& model, bool open) {
    part(model, {-0.90f, 0, 0}, {0.15f, 2.54f, 0.21f}, pink);
    part(model, {0.90f, 0, 0}, {0.15f, 2.54f, 0.21f}, pink);
    part(model, {0, 1.27f, 0}, {2.06f, 0.13f, 0.25f}, pink);
    part(model, {0, -1.22f, 0}, {2.01f, 0.11f, 0.27f}, pink);
    if (open) {
        part(model, {-0.80f, 0, 0.10f}, {0.035f, 2.24f, 0.035f}, energy);
        part(model, {0.80f, 0, 0.10f}, {0.035f, 2.24f, 0.035f}, energy);
    }
    glm::mat4 panel = glm::translate(model, glm::vec3(-0.80f, 0, 0));
    panel = glm::rotate(panel, open ? -PI * 0.56f : 0.0f, glm::vec3(0, 1, 0));
    part(panel, {0.80f, 0, 0}, {1.59f, 2.35f, 0.09f}, pink);
    part(panel, {0.80f, 0.25f, 0.054f}, {1.12f, 1.60f, 0.023f}, casing);
    part(panel, {0.80f, 0.25f, 0.067f}, {1.04f, 1.49f, 0.014f}, pink);
    drawMesh(roundMesh(), panel * TRS({1.40f, -0.13f, 0.075f}, glm::vec3(0.13f)), trim);
}

void clothModel(const glm::mat4& model) {
    part(model, {}, {1.0f, 0.028f, 1.0f}, red);
    part(model, {}, {0.92f, 0.034f, 0.92f}, pink);
    for (const glm::vec2 p : {glm::vec2(0), glm::vec2(-0.26f, -0.25f), glm::vec2(0.26f, 0.25f)}) {
        drawMesh(roundMesh(), model * TRS({p.x, 0.023f, p.y}, {0.22f, 0.025f, 0.22f}), white);
        part(model, {p.x, 0.039f, p.y - 0.025f}, {0.017f, 0.008f, 0.065f}, casing);
        part(model, {p.x + 0.025f, 0.039f, p.y}, {0.065f, 0.008f, 0.017f}, casing);
    }
}

void rotor(const glm::mat4& model, float angle) {
    part(model, {0, 0.14f, 0}, {0.045f, 0.24f, 0.045f}, trim);
    drawMesh(roundMesh(), model * TRS({0, 0.028f, 0}, {0.16f, 0.071f, 0.16f}), trim);
    const glm::mat4 head = glm::rotate(glm::translate(model, glm::vec3(0, 0.27f, 0)), angle, glm::vec3(0, 1, 0));
    part(head, {}, {0.60f, 0.035f, 0.085f}, trim);
    drawMesh(roundMesh(), head * TRS({}, {0.093f, 0.068f, 0.093f}), casing);
}

void drawWorld() {
    const bool open = doors[0].installed && doors[1].installed;
    for (const auto& door : doors) {
        if (!door.installed) continue;
        const glm::mat4 pose(glm::vec4(door.right, 0), glm::vec4(door.up, 0),
            glm::vec4(door.normal, 0), glm::vec4(door.center, 1));
        doorModel(pose, open);
    }
    if (shadowPass) return;
    for (const auto& shot : shots) {
        const glm::mat4 pose = glm::translate(glm::mat4(1.0f), shot.pos) * orientTo(shot.dir);
        drawMesh(ringMesh(), glm::scale(pose, glm::vec3(0.47f, 0.47f, 0.045f)), energy);
    }
    if (lightFlash > 0.0f) line(lightStart, lightEnd, 0.024f + 0.14f * lightFlash, trim);
    if (clothTime > 0.0f) {
        const float openCloth = std::max(0.04f, glm::smoothstep(0.0f, 0.32f, specialDuration(CLOTH_TIME) - clothTime));
        const glm::mat4 center = glm::translate(glm::mat4(1.0f), clothCenter);
        const float radius = CLOTH_RADIUS * openCloth;
        for (const glm::vec3 normal : {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)}) {
            const glm::mat4 frame = center * orientTo(normal);
            for (float latitude : {-0.60f, 0.0f, 0.60f}) {
                const float diameter = 2.0f * radius * sqrtf(1.0f - latitude * latitude);
                const glm::mat4 rim = frame * glm::translate(glm::mat4(1.0f), {0, 0, latitude * radius});
                drawMesh(ringMesh(), glm::scale(rim, glm::vec3(diameter, diameter, 0.035f)), pink);
            }
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const glm::mat4 arm = glm::translate(view, glm::vec3(0.28f + bx, -0.28f - by, -0.60f + 0.35f * airKick));
    drawMesh(sleeveMesh(), arm, sleeve);
    drawMesh(roundMesh(), arm * TRS({-0.014f, 0.013f, -0.014f}, glm::vec3(0.191f, 0.186f, 0.183f)), white);
    switch (equipped) {
    case AK_LMB:
        drawMesh(ringMesh(), arm * TRS({0, 0, -0.105f}, {0.25f, 0.25f, 0.30f}), casing);
        drawMesh(ringMesh(), arm * TRS({0, 0, -0.25f}, {0.269f, 0.269f, 0.046f}), M_DARK);
        part(arm, {-0.045f, 0.11f, -0.105f}, {0.024f, 0.022f, 0.22f}, energy);
        break;
    case AK_RMB:
        part(arm, {0, 0.033f, -0.105f}, {0.135f, 0.13f, 0.26f}, red);
        part(arm, {0, 0.047f, -0.253f}, {0.21f, 0.185f, 0.077f}, trim);
        part(arm, {0, 0.048f, -0.295f}, {0.167f, 0.148f, 0.018f}, white);
        for (float x : {-0.051f, 0.0f, 0.051f}) part(arm, {x, 0.05f, -0.306f}, {0.009f, 0.13f, 0.009f}, casing);
        break;
    case AK_Q: {
        const glm::mat4 model = glm::translate(arm, glm::vec3(0, 0.11f, -0.072f)) *
            glm::rotate(glm::mat4(1.0f), 0.38f, glm::vec3(0, 1, 0)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.132f));
        doorModel(model, false);
        break;
    }
    case AK_E:
        clothModel(arm * TRS({0, 0.034f, -0.099f}, {0.24f, 0.24f, 0.26f}));
        break;
    case AK_SHIFT:
        if (flightTime <= 0.0f) rotor(arm, 0.16f);
        break;
    default:
        break;
    }
    if (flightTime > 0.0f)
        rotor(glm::translate(view, glm::vec3(0, 0.20f, -0.69f)), globalTime * 47.0f);
}

void drawHud(Batch2D& batch, int width, int height) {
    const float scale = height / 360.0f;
    const auto print = [&](const std::string& value, int row) {
        drawText(batch, width - textWidth(value, scale) - 12.0f * scale, row * scale, scale, value, glm::vec4(0.92f));
    };
    static const char* labels[] = {"AIR CANNON", "BIG LIGHT", "ANYWHERE DOOR", "TIME CLOTH", "BAMBOO ROTOR", "SELECT A GADGET"};
    print(labels[equipped], 16);
    if (equipped == AK_Q) {
        const int installed = int(doors[0].installed) + int(doors[1].installed);
        print("DOORS " + std::to_string(installed) + "/2  HOLD Q DELETE", 30);
    }
    if (flightTime > 0.0f) print("FLIGHT " + std::to_string((int)ceilf(flightTime)), 44);
    else print(flightAvailable ? "[SHIFT] ROTOR READY" : "[SHIFT] LAND TO RECHARGE", 44);
    print(cooldownLabel("[RMB] BIG LIGHT", lightReadyAt - globalTime), 72);
    print(cooldownLabel("[E] TIME CLOTH", clothReadyAt - globalTime), 86);
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 5;
    ability.name = "DORAEMON";
    ability.help = "FIRST PRESS EQUIP   PRESS AGAIN TO USE\nLMB AIR   RMB BIG LIGHT   Q DOOR   E CLOTH   SHIFT FLY";
    ability.lmb = leftClick;
    ability.rmb = rightClick;
    ability.q = pressQ;
    ability.e = pressE;
    ability.shift = pressShift;
    ability.release = release;
    ability.update = tick;
    ability.equip = equip;
    ability.unequip = equip;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    ability.enemyTimeAt = timeAt;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
