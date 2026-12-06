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
const Material blueCloth{ glm::vec3(0.10f, 0.32f, 0.80f), 0.25f, 24.0f, 0.0f, PAT_PLAIN };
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

// 이펙트 조각: 0 공기 고리(포구·벽), 1 맞은 자리 공기 껍질, 2 빅라이트 반짝임, 3 문 섬광, 4 시계 문양(타임보자기)
struct Fx {
    int kind;
    glm::vec3 pos, dir;
    float age, life, size;
};

std::array<Door, 2> doors;
std::vector<AirShot> shots;
std::vector<Fx> fx;
int copterLoop = 0;

// Meshy 로 만든 손·도구 (ABILITIES.md 능력 5). 없으면 예전 코드 도형
Model* asset(const char* name) { return loadModel("assets/characters/doraemon/", name, true); }

void addFx(int kind, glm::vec3 pos, glm::vec3 dir, float life, float size) {
    fx.push_back({kind, pos, dir, 0.0f, life, size});
}
AbilityKey equipped = AK_COUNT;
// 더빙 대사·웃음·기합 (ABILITIES.md 능력 5 소리 표). 한 번에 하나: 말하는 동안(1.9초) 새 대사는 건너뛴다. force 는 끊고 들어간다
float voiceFree = 0.0f, painReady = 0.0f, lastHurtT = 0.0f;
int lastKills = 0;
bool wasDead = false;
void say(const char* line, float chance = 1.0f, bool force = false) {
    if ((!force && globalTime < voiceFree) || rand() / (float)RAND_MAX > chance) return;
    voiceFree = globalTime + 1.9f;
    playSound(std::string("doraemon/") + line, 1.2f);
}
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
    addFx(3, door.center, door.normal, 0.5f, 1.0f);
    playSoundAt("doraemon/door", door.center, 0.8f);
    say("vo_shout", 0.5f);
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
            addFx(3, doors[i].center, doors[i].normal, 0.45f, 1.0f);
            addFx(3, other.center, other.normal, 0.45f, 1.0f);
            playSound("doraemon/warp", 0.8f);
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
    addFx(0, muzzle, direction, 0.28f, 0.42f);
    addFx(0, muzzle + direction * 0.25f, direction, 0.22f, 0.30f);
    playSound("doraemon/air", 0.55f, 0.94f + 0.12f * (rand() / (float)RAND_MAX));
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
            spawnSparks(center, energy.color, 8, 3.4f);
            addFx(1, center, shot.dir, 0.35f, 1.0f);
            addFx(0, center, shot.dir, 0.3f, 0.9f);
            playSoundAt("doraemon/air_hit", center, 0.7f);
            shot.remaining = 0.0f;
        } else if (wall) {
            addFx(0, end, shot.dir, 0.3f, 0.8f);
            addFx(1, end, shot.dir, 0.25f, 0.6f);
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
        lightFlash = 0.45f;
        spawnSparks(lightEnd, trim.color, 22, 3.1f);
        for (int i = 0; i < 10; ++i)
            addFx(2, lightEnd, glm::sphericalRand(1.0f), 0.6f + 0.05f * i, 0.5f + 0.05f * i);
        playSound("doraemon/light", 0.8f);
        say("vo_shout", 0.6f);
    } else playSound("doraemon/light", 0.45f, 1.2f);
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
    playSoundAt("doraemon/cloth", clothCenter, 0.9f);
    say("vo_stop", 1.0f, true);       // "그만!" 하고 시간을 멈춘다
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
    say("vo_laugh1", 0.6f);
}

void tickFlight(float dt) {
    if (flightTime > 0.0f && !copterLoop) copterLoop = loopSound("doraemon/copter", 0.35f);
    if (flightTime <= 0.0f && copterLoop) {
        stopSound(copterLoop);
        copterLoop = 0;
    }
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
    playSound("doraemon/pocket", 0.6f);   // 주머니에서 도구 꺼내기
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
    fx.clear();
    if (copterLoop) stopSound(copterLoop);
    copterLoop = 0;
    clothTime = airKick = lightFlash = 0.0f;
    if (flightTime > 0.0f) player.vel.y = std::min(0.0f, player.vel.y);
    flightTime = portalLock = 0.0f;
    flightAvailable = true;
    qPending = false;
    orientation = worldOrient;
    previousCenter = bodyCenter();
}

void unequip() {
    clearRoom();
    equipped = AK_COUNT;
}

void equip() {
    unequip();
    lastKills = kills;
    lastHurtT = player.hurtT;
    wasDead = player.dead;
    say("vo_equip", 1.0f, true);
}

// 처치하면 웃음·"됐어!", 맞으면 "응?"(4초에 한 번), 죽으면 "엄마!" (hurtPlayer 가 hurtT 를 1 로 올리고, 죽으면 player.dead)
void voiceEvents() {
    if (player.dead && !wasDead) say("vo_death", 1.0f, true);
    else if (!player.dead && player.hurtT > lastHurtT + 0.5f && globalTime >= painReady) {
        say("vo_hurt", 0.6f);
        painReady = globalTime + 4.0f;
    }
    if (kills > lastKills) say("vo_laugh", 0.4f);       // 새 판에서 0 으로 돌아가면 그냥 따라간다
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    lastKills = kills;
}

void reset() {
    unequip();
    airReadyAt = lightReadyAt = clothReadyAt = 0.0f;
}

void tick(float dt) {
    voiceEvents();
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
        fx.clear();
        lightFlash = 0.0f;
        portalLock = 0.45f;
        orientation = worldOrient;
        previousCenter = bodyCenter();
    }
    if (qPending && abilityHeld(AK_Q)) {
        qHold += dt;
        if (qHold >= specialPrep(DOOR_HOLD)) {
            qPending = false;
            if (Door* target = aimedDoor()) {
                addFx(3, target->center, target->normal, 0.4f, 1.0f);
                playSoundAt("doraemon/door", target->center, 0.6f, 0.7f);
                *target = Door{};
            }
        }
    }
    for (auto& f : fx) f.age += dt;
    fx.erase(std::remove_if(fx.begin(), fx.end(), [](const Fx& f) { return f.age >= f.life; }), fx.end());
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

// 타임보자기: 한쪽 빨강, 반대쪽 파랑, 흰 시계 무늬 (원작 그대로)
void clothModel(const glm::mat4& model) {
    part(model, {0, -0.012f, 0}, {1.0f, 0.022f, 1.0f}, blueCloth);
    part(model, {}, {0.98f, 0.028f, 0.98f}, red);
    for (const glm::vec2 p : {glm::vec2(0), glm::vec2(-0.26f, -0.25f), glm::vec2(0.26f, 0.25f), glm::vec2(-0.26f, 0.25f), glm::vec2(0.26f, -0.25f)}) {
        drawMesh(roundMesh(), model * TRS({p.x, 0.023f, p.y}, {0.2f, 0.025f, 0.2f}), white);
        part(model, {p.x, 0.039f, p.y - 0.025f}, {0.017f, 0.008f, 0.065f}, casing);
        part(model, {p.x + 0.025f, 0.039f, p.y}, {0.065f, 0.008f, 0.017f}, casing);
    }
}

void rotor(const glm::mat4& model, float angle) {
    if (Model* m = asset("copter")) {   // 모델 높이 1 (y 위), 바닥 접시가 y -0.47
        drawModel(m, glm::rotate(model, angle, glm::vec3(0, 1, 0)) * TRS({0, 0.15f, 0}, glm::vec3(0.32f)), modelMaterial(glm::vec3(1.2f)));
        return;
    }
    part(model, {0, 0.14f, 0}, {0.045f, 0.24f, 0.045f}, trim);
    drawMesh(roundMesh(), model * TRS({0, 0.028f, 0}, {0.16f, 0.071f, 0.16f}), trim);
    const glm::mat4 head = glm::rotate(glm::translate(model, glm::vec3(0, 0.27f, 0)), angle, glm::vec3(0, 1, 0));
    part(head, {}, {0.60f, 0.035f, 0.085f}, trim);
    drawMesh(roundMesh(), head * TRS({}, {0.093f, 0.068f, 0.093f}), casing);
}

// 어디로든 문 모델: 높이 1, 폭 0.64, 깊이 0.63(받침). 문틀 크기(폭 1.8, 높이 2.54)에 맞추고 받침은 얇게
void meshDoor(const glm::mat4& pose, float scale) {
    if (Model* m = asset("door")) drawModel(m, pose * glm::scale(glm::mat4(1), glm::vec3(2.8f, 2.54f, 0.9f) * scale), modelMaterial(glm::vec3(1.1f)));
    else doorModel(pose * glm::scale(glm::mat4(1), glm::vec3(scale)), false);
}

void drawWorld() {
    for (const auto& door : doors) {
        if (!door.installed) continue;
        const glm::mat4 pose(glm::vec4(door.right, 0), glm::vec4(door.up, 0),
            glm::vec4(door.normal, 0), glm::vec4(door.center, 1));
        meshDoor(pose, 1.0f);
    }
}

// ---- 이펙트 (반투명 패스, 더하기 섞기). 모양은 모두 셰이더가 지역 좌표로 그린다 ----
const char* const FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uVP, uModel;
out vec3 vL, vN, vW;
void main() {
    vL = aPos;
    vec4 w = uModel * vec4(aPos, 1.0);
    vW = w.xyz;
    vN = mat3(transpose(inverse(uModel))) * aNormal;
    gl_Position = uVP * w;
}
)";
// 0 공기 고리 (판): 퍼지며 일렁이는 투명한 충격파 테두리 + 속 아지랑이
// 1 공기 껍질 (공): 가장자리만 밝은 부푼 공기 방울
// 2 빛줄기 (공을 늘인 획): 정면일수록 진한 노란 빛
// 3 시계 (판): 테두리 + 눈금 12개 + 거꾸로 도는 바늘 둘
// 4 시간 소용돌이 (공): 빨강·파랑 나선이 거꾸로 감기고 시계 눈금 띠가 돈다
// 5 문 너머 (판): 분홍·하늘 소용돌이 구멍
const char* const FX_FS = R"(#version 330 core
in vec3 vL, vN, vW;
out vec4 frag;
uniform int uMode;
uniform vec3 uEye, uColor;
uniform float uT, uTime, uA;
const float PI = 3.14159265;
float h(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h(i), h(i + vec2(1, 0)), f.x), mix(h(i + vec2(0, 1)), h(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    float fres = abs(dot(normalize(vN), normalize(uEye - vW)));
    vec2 p = vL.xy * 2.0;
    float r = length(p), ang = atan(p.y, p.x);
    vec3 col = uColor;
    float a = 0.0;
    if (uMode == 0) {
        float wob = 0.06 * (n2(vec2(ang * 3.0, uTime * 6.0)) - 0.5);
        float edge = mix(0.35, 0.95, sqrt(uT)) + wob;
        a = exp(-pow((r - edge) / 0.07, 2.0)) * 1.1;
        a += 0.25 * smoothstep(edge, 0.0, r) * n2(p * 5.0 + uTime * 3.0);
        a *= 1.0 - uT;
        col = mix(uColor, vec3(1.0), exp(-pow((r - edge) / 0.025, 2.0)));
    } else if (uMode == 1) {
        a = pow(1.0 - fres, 2.5) * (1.0 - uT) * 1.6;
    } else if (uMode == 2) {
        a = pow(fres, 2.0);
        col = mix(uColor, vec3(1.0, 1.0, 0.9), pow(fres, 6.0));
    } else if (uMode == 3) {
        float ring = smoothstep(0.06, 0.0, abs(r - 0.88)) + 0.6 * smoothstep(0.03, 0.0, abs(r - 0.74));
        float tick = mod(ang + PI / 12.0, PI / 6.0) - PI / 12.0;
        float ticks = smoothstep(0.05, 0.0, abs(tick) * r) * step(0.62, r) * step(r, 0.8);
        float hand1 = uTime * -5.0, hand2 = uTime * -0.6;
        vec2 d1 = vec2(cos(hand1), sin(hand1)), d2 = vec2(cos(hand2), sin(hand2));
        float l1 = dot(p, d1), l2 = dot(p, d2);
        float hands = smoothstep(0.035, 0.0, abs(dot(p, vec2(-d1.y, d1.x)))) * step(0.0, l1) * step(l1, 0.7)
                    + smoothstep(0.05, 0.0, abs(dot(p, vec2(-d2.y, d2.x)))) * step(0.0, l2) * step(l2, 0.45);
        a = ring + ticks + hands + smoothstep(0.08, 0.0, r);
        a += 0.12 * smoothstep(0.95, 0.5, r);
        col = mix(uColor, vec3(1.0, 0.95, 0.8), clamp(hands + ticks, 0.0, 1.0));
    } else if (uMode == 4) {
        vec3 d = normalize(vL);
        float lon = atan(d.z, d.x), lat = d.y;
        float sw = sin(lon * 3.0 + lat * 9.0 + uTime * 5.0);
        float band = smoothstep(0.6, 1.0, sw);
        float tickBand = step(abs(lat - sin(uTime * 0.7) * 0.4), 0.05) * step(0.85, fract(lon * 24.0 / (2.0 * PI) - uTime * 0.8));
        col = mix(vec3(0.85, 0.1, 0.18), vec3(0.15, 0.45, 1.0), 0.5 + 0.5 * sin(lon * 3.0 + lat * 9.0 + uTime * 5.0 + 1.6));
        a = (band * 0.45 + pow(1.0 - fres, 3.0) * 0.9) + tickBand * 1.2;
        col = mix(col, vec3(1.0, 0.95, 0.85), tickBand);
    } else {
        vec2 q = vL.xy * vec2(2.0, 2.0);
        float rr = length(q);
        float sw = sin(atan(q.y, q.x) * 4.0 + rr * 10.0 - uTime * 7.0);
        col = mix(vec3(1.0, 0.45, 0.75), vec3(0.4, 0.85, 1.0), 0.5 + 0.5 * sw);
        a = (0.35 + 0.35 * sw) * smoothstep(1.0, 0.6, max(abs(q.x), abs(q.y))) + 0.5 * smoothstep(0.5, 0.0, rr);
    }
    a = clamp(a, 0.0, 3.0) * uA;
    frag = vec4(col * a, a);
}
)";
struct FxGl { GLuint prog = 0; GLint vp = -1, model = -1, mode = -1, eye = -1, color = -1, t = -1, time = -1, a = -1; bool tried = false; } fxGl;

bool fxReady() {
    if (fxGl.tried) return fxGl.prog != 0;
    fxGl.tried = true;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, FX_VS, "doraemon_fx.vert");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, FX_FS, "doraemon_fx.frag");
    if (!vs || !fs) return false;
    fxGl.prog = glCreateProgram();
    glAttachShader(fxGl.prog, vs);
    glAttachShader(fxGl.prog, fs);
    glLinkProgram(fxGl.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(fxGl.prog, GL_LINK_STATUS, &linked);
    if (!linked) { glDeleteProgram(fxGl.prog); fxGl.prog = 0; return false; }
    for (auto [loc, name] : {std::pair{&fxGl.vp, "uVP"}, {&fxGl.model, "uModel"}, {&fxGl.mode, "uMode"}, {&fxGl.eye, "uEye"},
                             {&fxGl.color, "uColor"}, {&fxGl.t, "uT"}, {&fxGl.time, "uTime"}, {&fxGl.a, "uA"}})
        *loc = glGetUniformLocation(fxGl.prog, name);
    return true;
}

const Mesh& discMesh() {   // 양면 판 (-0.5..0.5, z 0)
    static const Mesh mesh = [] {
        std::vector<float> verts;
        const glm::vec3 a(-0.5f, -0.5f, 0), b(0.5f, -0.5f, 0), c(0.5f, 0.5f, 0), d(-0.5f, 0.5f, 0);
        pushQuad(verts, a, b, c, d);
        pushQuad(verts, d, c, b, a);
        return uploadMesh(verts);
    }();
    return mesh;
}

void fxDraw(const Mesh& mesh, const glm::mat4& model, int mode, glm::vec3 color, float t, float alpha) {
    glUniformMatrix4fv(fxGl.model, 1, GL_FALSE, &model[0][0]);
    glUniform1i(fxGl.mode, mode);
    glUniform3f(fxGl.color, color.r, color.g, color.b);
    glUniform1f(fxGl.t, t);
    glUniform1f(fxGl.a, alpha);
    glBindVertexArray(mesh.vao);
    glDrawArrays(GL_TRIANGLES, 0, mesh.count);
}

glm::mat4 facing(glm::vec3 pos, glm::vec3 dir, float size) {
    return glm::translate(glm::mat4(1), pos) * orientTo(dir) * glm::scale(glm::mat4(1), glm::vec3(size));
}

void drawEffects() {
    if (!fxReady()) return;
    GLint program = 0, src = GL_ONE, dst = GL_ZERO;
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    const GLboolean blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
    GLboolean depthWrite = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    glUseProgram(fxGl.prog);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glUniformMatrix4fv(fxGl.vp, 1, GL_FALSE, &sceneVP[0][0]);
    const glm::vec3 eye = eyePosition(), air(0.55f, 0.85f, 1.0f);
    glUniform3f(fxGl.eye, eye.x, eye.y, eye.z);
    glUniform1f(fxGl.time, globalTime);

    // 공기포 탄: 앞 큰 고리 + 뒤로 작아지는 고리 셋 (꼬리), 각각 일렁인다
    for (const auto& shot : shots) {
        const float travelled = 30.0f - shot.remaining;
        for (int i = 0; i < 4; ++i) {
            const float back = i * 0.55f;
            if (back > travelled) break;
            const float size = (0.95f - 0.17f * i) * std::min(1.0f, 0.5f + travelled * 0.12f);
            fxDraw(discMesh(), facing(shot.pos - shot.dir * back, shot.dir, size), 0, air, 0.55f + 0.1f * i, 0.9f - 0.2f * i);
        }
        fxDraw(roundMesh(), facing(shot.pos, shot.dir, 0.5f) * glm::scale(glm::mat4(1), {1, 1, 1.8f}), 1, air, 0.3f, 0.5f);
    }
    for (const auto& f : fx) {
        const float k = f.age / f.life;
        switch (f.kind) {
        case 0: fxDraw(discMesh(), facing(f.pos, f.dir, f.size * (0.6f + 1.8f * sqrtf(k))), 0, air, k, 1.0f); break;
        case 1: fxDraw(roundMesh(), facing(f.pos, f.dir, f.size * (0.4f + 1.6f * sqrtf(k))), 1, air, k, 1.0f); break;
        case 2: {
            const glm::vec3 p = f.pos + f.dir * (1.6f * sqrtf(k));
            fxDraw(discMesh(), facing(p, eye - p, 0.25f * f.size * (1.0f - k)), 3, glm::vec3(1.0f, 0.8f, 0.25f), 0, 1.4f * (1.0f - k));
            break;
        }
        case 3: fxDraw(discMesh(), facing(f.pos + f.dir * 0.1f, f.dir, 2.6f * (0.6f + 0.8f * k)), 5, pink.color, k, 1.5f * (1.0f - k)); break;
        default: break;
        }
    }
    // 빅라이트: 손 → 대상 노란 빛기둥 (안쪽 흰 속빛)
    if (lightFlash > 0.0f) {
        const glm::vec3 delta = lightEnd - lightStart;
        const float length = glm::length(delta), s = std::min(1.0f, lightFlash / 0.17f);
        if (length > 0.01f) {
            const glm::mat4 base = glm::translate(glm::mat4(1), (lightStart + lightEnd) * 0.5f) * orientTo(delta / length);
            fxDraw(roundMesh(), base * glm::scale(glm::mat4(1), {0.55f * s, 0.55f * s, length}), 2, glm::vec3(1.0f, 0.75f, 0.2f), 0, 0.8f * s);
            fxDraw(roundMesh(), base * glm::scale(glm::mat4(1), {0.16f * s, 0.16f * s, length}), 2, glm::vec3(1.0f, 0.95f, 0.6f), 0, 1.6f * s);
        }
    }
    // 열린 문 두 개: 문 안쪽에 소용돌이 구멍
    if (doors[0].installed && doors[1].installed) {
        for (const auto& door : doors) {
            const glm::mat4 pose(glm::vec4(door.right, 0), glm::vec4(door.up, 0), glm::vec4(door.normal, 0), glm::vec4(door.center, 1));
            fxDraw(discMesh(), pose * glm::translate(glm::mat4(1), {0, -0.05f, 0.2f}) * glm::scale(glm::mat4(1), {1.4f, 2.2f, 1}), 5, pink.color, 0, 0.55f);
        }
    }
    // 타임보자기: 감싼 자리에 빨강·파랑 시간 소용돌이 공 + 둘레를 거꾸로 도는 시계 셋
    if (clothTime > 0.0f) {
        const float total = specialDuration(CLOTH_TIME);
        const float open = std::max(0.04f, glm::smoothstep(0.0f, 0.32f, total - clothTime));
        const float fade = std::min(1.0f, clothTime / 0.4f), radius = CLOTH_RADIUS * open;
        fxDraw(roundMesh(), glm::translate(glm::mat4(1), clothCenter) * glm::scale(glm::mat4(1), glm::vec3(2.0f * radius)), 4, red.color, 0, 0.7f * fade);
        for (int i = 0; i < 3; ++i) {
            const float a = -globalTime * 0.9f + i * 2.0944f;
            const glm::vec3 p = clothCenter + glm::vec3(cosf(a), 0.25f * sinf(globalTime + i), sinf(a)) * radius * 0.7f;
            fxDraw(discMesh(), facing(p, eye - p, 1.3f * open), 3, glm::vec3(1.0f, 0.75f, 0.3f), 0, 1.2f * fade);
        }
        for (const auto& enemy : enemies) {   // 멈춘 적 머리 위 작은 시계
            if (!enemy.alive || timeAt(enemy.pos) > 0.5f) continue;
            const glm::vec3 p = enemy.pos + glm::vec3(0, ENEMY_H * enemyScale(enemy) + 0.45f, 0);
            fxDraw(discMesh(), facing(p, eye - p, 0.6f), 3, glm::vec3(0.5f, 0.8f, 1.0f), 0, 1.3f * fade);
        }
    }

    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(depthWrite);
    if (cull) glEnable(GL_CULL_FACE);
    glBlendFunc(src, dst);
    if (!blend) glDisable(GL_BLEND);
    glBindVertexArray(0);
    glUseProgram(program);
}

// 1인칭 손: Meshy 팔 모델은 손(흰 공)이 -X, 어깨가 +X. 손 중심이 모델 x -0.33
glm::mat4 armFrame(const glm::mat4& view, glm::vec3 hand, glm::vec3 elbow) {
    const glm::vec3 x = glm::normalize(elbow - hand);   // 모델 +X = 손 → 어깨
    const glm::vec3 z = glm::normalize(glm::cross(x, glm::vec3(0, 1, 0)));
    const glm::vec3 y = glm::cross(z, x);
    return glm::translate(view, hand) * glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(0, 0, 0, 1));
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const glm::vec3 hand(0.27f + bx, -0.27f - by, -0.58f + 0.35f * airKick);
    const glm::vec3 elbow = hand + glm::vec3(0.30f, -0.26f, 0.36f);
    Model* arm = asset("arm");
    if (!arm) {   // 모델이 없으면 예전 도형 손
        const glm::mat4 old = glm::translate(view, hand);
        drawMesh(sleeveMesh(), old, sleeve);
        drawMesh(roundMesh(), old * TRS({-0.014f, 0.013f, -0.014f}, glm::vec3(0.191f, 0.186f, 0.183f)), white);
    }
    constexpr float S = 0.5f;   // 팔 모델 1 = 0.5 m
    const glm::mat4 frame = armFrame(view, hand, elbow);
    if (arm) drawModel(arm, frame * glm::scale(glm::mat4(1), glm::vec3(S)) * glm::translate(glm::mat4(1), {0.33f, 0, 0}), modelMaterial(glm::vec3(1.15f)));
    const glm::mat4 palm = glm::translate(view, hand);
    switch (equipped) {
    case AK_LMB:   // 공기포: 팔뚝에 끼운 원통, 포구(-X)가 손 앞
        if (Model* m = asset("cannon"))
            drawModel(m, frame * glm::translate(glm::mat4(1), {0.05f, 0, 0}) * glm::scale(glm::mat4(1), glm::vec3(0.46f)), modelMaterial(glm::vec3(1.1f)));
        else {
            drawMesh(ringMesh(), palm * TRS({0, 0, -0.105f}, {0.25f, 0.25f, 0.30f}), casing);
            drawMesh(ringMesh(), palm * TRS({0, 0, -0.25f}, {0.269f, 0.269f, 0.046f}), M_DARK);
        }
        break;
    case AK_RMB:   // 빅라이트: 손잡이(-Y)를 쥐고 렌즈(-X)가 앞
        if (Model* m = asset("light"))
            drawModel(m, palm * glm::rotate(glm::mat4(1), -PI * 0.5f, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1), -0.12f, glm::vec3(0, 0, 1)) *
                glm::scale(glm::mat4(1), glm::vec3(0.22f)) * glm::translate(glm::mat4(1), {-0.1f, 0.45f, 0}), modelMaterial(glm::vec3(1.1f)));
        else {
            part(palm, {0, 0.033f, -0.105f}, {0.135f, 0.13f, 0.26f}, red);
            part(palm, {0, 0.047f, -0.253f}, {0.21f, 0.185f, 0.077f}, trim);
        }
        break;
    case AK_Q:
        meshDoor(glm::translate(palm, glm::vec3(-0.04f, 0.2f, -0.08f)) * glm::rotate(glm::mat4(1.0f), 0.38f, glm::vec3(0, 1, 0)), 0.13f);
        break;
    case AK_E:
        clothModel(palm * TRS({0, 0.06f, -0.06f}, {0.26f, 0.26f, 0.28f}) * glm::rotate(glm::mat4(1), 0.25f, glm::vec3(1, 0, 0)));
        break;
    case AK_SHIFT:
        if (flightTime <= 0.0f) rotor(glm::translate(palm, {0, 0.07f, 0}), 0.16f);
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
    ability.unequip = unequip;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawEffects = drawEffects;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    ability.enemyTimeAt = timeAt;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
