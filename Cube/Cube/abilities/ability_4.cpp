// 능력 4: 다이아 검, 설치형 TNT, 철 골렘, 황금사과, 활
#include "../cube.h"
#include "../special_augments.h"

#include <array>

namespace {

constexpr int TNT_STOCK = 10;
constexpr int TNT_LIMIT = 3;
constexpr float BLOCK = 0.95f;
constexpr float PLACE_RANGE = 7.0f;
constexpr float ARM_HOLD = 0.5f;
constexpr float FUSE = 3.0f;
constexpr float BLAST_RADIUS = 6.0f;
constexpr float APPLE_TIME = 1.5f;
constexpr float APPLE_COOLDOWN = 12.0f;
constexpr float BOW_CHARGE = 1.0f;
constexpr float GOLEM_TIME = 8.0f;
constexpr float GOLEM_COOLDOWN = 20.0f;
const Material gem{ glm::vec3(0.12f, 0.86f, 0.79f), 0.5f, 24.0f, 0.12f, PAT_PLAIN };
const Material red{ glm::vec3(0.73f, 0.10f, 0.07f), 0.22f, 12.0f, 0.0f, PAT_TILE };
const Material paper{ glm::vec3(0.87f, 0.82f, 0.62f), 0.1f, 8.0f, 0.0f, PAT_PLAIN };
const Material iron{ glm::vec3(0.68f, 0.70f, 0.62f), 0.32f, 14.0f, 0.0f, PAT_PLAIN };
const Material amber{ glm::vec3(1.0f, 0.62f, 0.10f), 0.46f, 32.0f, 0.32f, PAT_PLAIN };

// 원작 소리 (assets/sounds/steve, tools/sound_convert.py). 음높이 흔들기는 원작 공식: (rand - rand) * k + 1
float jitter(float k) { return 1.0f + (frand(0.0f, 1.0f) - frand(0.0f, 1.0f)) * k; }

struct Tnt {
    glm::vec3 center{};
    float fuse = -1.0f;
    bool placed = false;
};

// 원작 폭발: 씨앗(explosion_emitter)이 8 틱 동안 틱마다 퍼프(explosion) 6개를 흩뿌린다
struct Blast {
    glm::vec3 center;
    float age = 0.0f;
    int spawned = 0;
};

struct Puff {
    glm::vec3 pos;
    float age, life, half, gray;
};

struct Arrow {
    glm::vec3 pos, vel;
    float damage, remaining;
};

struct Surface {
    glm::vec3 point, normal;
    const Box* box = nullptr;
};

std::array<Tnt, TNT_LIMIT> charges;
std::vector<Blast> blasts;
std::vector<Puff> puffs;
std::vector<Arrow> arrows;
int stock = TNT_STOCK;
float appleChew = 0.0f, lastHealth = -1.0f;
float rightHold = 0.0f, appleHold = 0.0f, bowHold = 0.0f, slashT = 0.0f;
float appleReadyAt = 0.0f, golemReadyAt = 0.0f;
bool holdingRight = false, holdingApple = false, holdingBow = false, roomWasCleared = false;
glm::mat3 orientation{1.0f};

float golemTime = 0.0f, golemSwing = 0.0f, golemWait = 0.0f, golemYaw = 0.0f;
int golemHp = 0;
void hitGolem();
AbilityDecoy golem{ glm::vec3(0.0f), 0.65f, 2.65f, hitGolem };

glm::vec3 flatForward() {
    return {sinf(player.yaw), 0.0f, -cosf(player.yaw)};
}

bool aimSurface(Surface& surface, float range = PLACE_RANGE) {
    const glm::vec3 eye = eyePosition(), end = eye + forwardDir() * range;
    float closest = 2.0f;
    if (end.y <= 0.0f && eye.y > 0.0f) {
        closest = eye.y / (eye.y - end.y);
        surface = {glm::mix(eye, end, closest), glm::vec3(0, 1, 0)};
    }
    for (const auto& box : boxes) {
        if (!box.solid) continue;
        float hit;
        if (!segAABB(eye, end, box.bmin(), box.bmax(), hit) || hit >= closest) continue;
        closest = hit;
        surface = {glm::mix(eye, end, hit), glm::vec3(0.0f), &box};
        float distance = 100.0f;
        for (int axis = 0; axis < 3; ++axis) {
            const bool lower = end[axis] > eye[axis];
            if (fabsf(end[axis] - eye[axis]) < 1e-6f) continue;
            const float face = lower ? box.bmin()[axis] : box.bmax()[axis];
            const float gap = fabsf(surface.point[axis] - face);
            if (gap >= distance) continue;
            distance = gap;
            surface.normal = glm::vec3(0.0f);
            surface.normal[axis] = lower ? -1.0f : 1.0f;
        }
    }
    return closest <= 1.0f;
}

bool overlaps(glm::vec3 aMin, glm::vec3 aMax, glm::vec3 bMin, glm::vec3 bMax) {
    return glm::all(glm::lessThan(aMin, bMax - glm::vec3(0.002f))) &&
           glm::all(glm::greaterThan(aMax, bMin + glm::vec3(0.002f)));
}

Tnt* chargeAt(const Box* box) {
    if (!box || !box->owner) return nullptr;
    for (auto& charge : charges)
        if (charge.placed && box->owner == &charge) return &charge;
    return nullptr;
}

void removeCharge(Tnt& charge) {
    boxes.erase(std::remove_if(boxes.begin(), boxes.end(),
        [&](const Box& box) { return box.owner == &charge; }), boxes.end());
    charge = Tnt{};
}

bool positionFree(glm::vec3 center) {
    const glm::vec3 half(BLOCK * 0.5f);
    const glm::vec3 mn = center - half, mx = center + half;
    if (mn.y < -0.001f || mx.y > 2.0f * ROOM_HALF ||
        fabsf(center.x) + half.x > ROOM_HALF - 0.02f ||
        fabsf(center.z) + half.z > ROOM_HALF - 0.02f) return false;
    if (overlaps(mn, mx, player.pos - glm::vec3(PLAYER_R, 0, PLAYER_R),
        player.pos + glm::vec3(PLAYER_R, PLAYER_H, PLAYER_R))) return false;
    for (const auto& box : boxes)
        if (box.solid && overlaps(mn, mx, box.bmin(), box.bmax())) return false;
    for (const auto& enemy : enemies)
        if (enemy.alive && overlaps(mn, mx, enemy.pos - glm::vec3(ENEMY_R, 0, ENEMY_R),
            enemy.pos + glm::vec3(ENEMY_R, ENEMY_H, ENEMY_R))) return false;
    return true;
}

void placeCharge() {
    if (stock <= 0 || holdingApple) return;
    auto slot = std::find_if(charges.begin(), charges.end(), [](const Tnt& charge) { return !charge.placed; });
    if (slot == charges.end()) return;

    Surface surface{};
    if (!aimSurface(surface)) return;
    const float half = BLOCK * 0.5f;
    glm::vec3 center = surface.point + surface.normal * half;
    if (const Tnt* support = chargeAt(surface.box)) {
        center = support->center + surface.normal * BLOCK;
    } else if (surface.normal.y > 0.5f) {
        // 점프 중 발 바로 밑을 보는 경우 발판의 중심도 발밑에 둔다.
        const glm::vec2 delta(center.x - player.pos.x, center.z - player.pos.z);
        if (glm::length(delta) < 0.55f) {
            center.x = player.pos.x;
            center.z = player.pos.z;
            if (surface.box &&
                (center.x < surface.box->bmin().x || center.x > surface.box->bmax().x ||
                 center.z < surface.box->bmin().z || center.z > surface.box->bmax().z)) return;
        }
    } else if (surface.box && fabsf(surface.normal.y) < 0.5f) {
        center.y = std::max(surface.box->bmin().y + half, center.y);
    }
    if (!positionFree(center)) return;
    *slot = {center, -1.0f, true};
    Box collider{center, glm::vec3(BLOCK), red, true};
    collider.hidden = true;
    collider.owner = &*slot;
    boxes.push_back(collider);
    --stock;
    playSoundAt("steve/place", center, 1.0f, 0.8f);     // TNT 블록 소리 = 풀 (놓기: 볼륨 (1+1)/2, 음높이 0.8)
}

void applyBlast(glm::vec3 center) {
    blasts.push_back({center});
    playSoundAt("steve/explode", center, 1.0f, jitter(0.2f) * 0.7f, 180.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const glm::vec3 delta = target - center;
        const float range = glm::length(delta);
        if (range > specialRadius(BLAST_RADIUS) || segmentBlocked(center, target)) continue;
        const glm::vec3 dir = range > 0.001f ? delta / range : glm::vec3(0, 1, 0);
        damageEnemy(enemy, range <= 1.65f ? 1.2f : 0.5f, dir);
        if (enemy.alive) enemy.vy = std::max(enemy.vy, 3.5f * (1.0f - range / specialRadius(BLAST_RADIUS)));
    }
    const glm::vec3 playerCenter = player.pos + glm::vec3(0, PLAYER_H * 0.5f, 0);
    if (glm::distance(center, playerCenter) < 1.55f && !segmentBlocked(center, playerCenter))
        hurtPlayer();
}

void explode(Tnt& charge) {
    std::array<glm::vec3, TNT_LIMIT> centers;
    centers[0] = charge.center;
    size_t count = 1;
    removeCharge(charge);
    for (size_t i = 0; i < count; ++i) {
        for (auto& neighbor : charges) {
            if (!neighbor.placed || glm::distance(neighbor.center, centers[i]) > specialRadius(BLAST_RADIUS)) continue;
            centers[count++] = neighbor.center;
            removeCharge(neighbor);
        }
    }
    // 연쇄로 터지는 블록은 먼저 모두 치워 서로의 폭발을 가리지 않게 한다.
    for (size_t i = 0; i < count; ++i) applyBlast(centers[i]);
}

void rightClick() {
    if (holdingApple) return;
    rightHold = 0.0f;
    holdingRight = true;
}

const AbilityDecoy* enemyDecoy() {
    return golemTime > 0.0f && golemHp > 0 ? &golem : nullptr;
}

void hitGolem() {
    if (!enemyDecoy()) return;
    --golemHp;
    playSoundAt(golemHp > 0 ? "steve/golem_hurt" : "steve/golem_death", golem.pos + glm::vec3(0, 1.4f, 0), 1.0f, jitter(0.2f));
    spawnSparks(golem.pos + glm::vec3(0, 1.4f, 0), iron.color, 6, 2.0f);
}

void summon() {
    if (holdingApple || globalTime < golemReadyAt || enemyDecoy()) return;
    Surface surface{};
    glm::vec3 candidate = player.pos + flatForward() * 3.0f;
    if (aimSurface(surface, 10.0f) && surface.normal.y > 0.5f &&
        glm::distance(surface.point, player.pos) > 1.8f) candidate = surface.point;
    const float limit = ROOM_HALF - golem.radius - 0.1f;
    candidate.x = glm::clamp(candidate.x, -limit, limit);
    candidate.z = glm::clamp(candidate.z, -limit, limit);
    candidate.y = groundHeightAt(candidate + glm::vec3(0, 0.2f, 0), golem.radius * 0.7f);
    if (glm::distance(candidate, player.pos) < 1.1f ||
        candidate.y + golem.height >= 2.0f * ROOM_HALF) return;
    const glm::vec3 mn = candidate - glm::vec3(golem.radius, 0, golem.radius);
    const glm::vec3 mx = candidate + glm::vec3(golem.radius, golem.height, golem.radius);
    for (const auto& box : boxes)
        if (box.solid && overlaps(mn, mx, box.bmin(), box.bmax())) return;

    golem.pos = candidate;
    golemYaw = player.yaw;
    golemTime = specialDuration(GOLEM_TIME);
    golemHp = 6;
    golemWait = golemSwing = 0.0f;
    golemReadyAt = globalTime + specialCooldown(GOLEM_COOLDOWN);
    playSoundAt("steve/golem_summon", candidate + glm::vec3(0, 1.4f, 0));
    playSoundAt("steve/golem_step", candidate);
    spawnSparks(candidate + glm::vec3(0, 0.4f, 0), iron.color, 24, 4.0f);
}

void tickGolem(float dt) {
    if (!enemyDecoy()) return;
    golemTime = std::max(0.0f, golemTime - dt);
    if (golemTime <= 0.0f) playSoundAt("steve/golem_death", golem.pos + glm::vec3(0, 1.4f, 0), 1.0f, jitter(0.2f));
    golemSwing = std::max(0.0f, golemSwing - dt);
    golemWait = std::max(0.0f, golemWait - dt);
    if (!enemyDecoy() || golemWait > 0.0f) return;
    Enemy* target = nullptr;
    float closest = 2.65f;
    const glm::vec3 eye = golem.pos + glm::vec3(0, 1.4f, 0);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const float distance = glm::distance(eye, center);
        if (distance >= closest || segmentBlocked(eye, center)) continue;
        closest = distance;
        target = &enemy;
    }
    if (!target) return;
    const glm::vec3 dir = target->pos - golem.pos;
    golemYaw = atan2f(dir.x, -dir.z);
    golemWait = 0.95f;
    golemSwing = 0.30f;
    damageEnemy(*target, 0.7f, glm::normalize(dir + glm::vec3(0, 1.0f, 0)));
    playSoundAt("steve/golem_attack", golem.pos + glm::vec3(0, 1.4f, 0));
    playSoundAt("steve/golem_step", golem.pos, 0.6f, jitter(0.1f));
    if (target->alive) target->vy = 6.0f;
}

void swingSword() {
    if (holdingApple || holdingBow || slashT > 0.0f) return;
    slashT = 0.30f;
    const glm::vec3 forward = flatForward();
    int hits = 0;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 delta = enemy.pos - player.pos;
        const glm::vec3 horizontal(delta.x, 0, delta.z);
        const float distance = glm::length(horizontal);
        if (distance > 3.15f || fabsf(delta.y) > 1.6f ||
            (distance > 0.05f && glm::dot(horizontal, forward) < 0.55f * distance)) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        if (segmentBlocked(eyePosition(), target)) continue;
        spawnSparks(target, gem.color, 5, 2.5f);
        damageEnemy(enemy, 1.0f, forward);
        ++hits;
        if (enemy.alive && !segmentBlocked(target, target + forward * specialPush(0.45f)))
            enemy.pos += forward * specialPush(0.45f);
    }
    // 원작: 빗맞음 weak, 맞힘 strong, 여럿 sweep, 떨어지며 치면 crit
    const bool falling = !player.onGround && player.vel.y < 0.0f;
    playSound(hits == 0 ? "steve/weak" : (falling ? "steve/crit" : (hits > 1 ? "steve/sweep" : "steve/strong")));
}

void startApple() {
    if (globalTime < appleReadyAt || holdingBow ||
        (player.hp >= stats.maxHp && player.bonusHp > 0)) return;
    holdingApple = true;
    appleHold = 0.0f;
    appleChew = 7.0f * 0.05f;
    holdingRight = false;
}

void startBow() {
    if (holdingApple) return;
    holdingBow = true;
    bowHold = 0.0f;
}

void release(AbilityKey key) {
    if (key == AK_RMB && holdingRight) {
        holdingRight = false;
        if (rightHold < ARM_HOLD) placeCharge();
    } else if (key == AK_E) {
        holdingApple = false;
    } else if (key == AK_SHIFT && holdingBow) {
        holdingBow = false;
        const float power = std::clamp(bowHold / specialPrep(BOW_CHARGE), 0.0f, 1.0f);
        const glm::vec3 eye = eyePosition(), dir = forwardDir();
        playSound("steve/bow", 1.0f, 1.0f / (frand(0.0f, 1.0f) * 0.4f + 1.2f) + power * 0.5f);
        const float speed = glm::mix(26.0f, 68.0f, power);
        const float damage = glm::mix(0.45f, 1.6f, power), life = glm::mix(1.05f, 2.0f, power);
        arrows.push_back({eye, dir * speed, damage, life});
        if (hasSpecialAugment(SpecialAugment::TwinShot))
            arrows.push_back({eye, twinShotDirection(dir) * speed, damage * 0.5f, life});
    }
}

void tickArrows(float dt) {
    for (auto& arrow : arrows) {
        glm::vec3 end = arrow.pos + arrow.vel * std::min(arrow.remaining, dt);
        const glm::vec3 direction = glm::normalize(arrow.vel);
        float wallTime;
        const bool wall = segmentBlocked(arrow.pos, end, &wallTime);
        if (wall) end = glm::mix(arrow.pos, end, wallTime);
        Enemy* nearest = nullptr;
        float depth = 1e8f;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(arrow.pos, end, enemy.pos, ENEMY_R, ENEMY_H)) continue;
            const float distance = glm::dot(enemy.pos - arrow.pos, direction);
            if (distance >= depth) continue;
            depth = distance;
            nearest = &enemy;
        }
        if (nearest) {
            damageEnemy(*nearest, arrow.damage, direction);
            playSoundAt("steve/bowhit", end, 1.0f, 1.2f / (frand(0.0f, 1.0f) * 0.2f + 0.9f));
            arrow.remaining = 0.0f;
        } else if (wall) {
            spawnSparks(end, paper.color, 4, 2.0f);
            playSoundAt("steve/bowhit", end, 1.0f, 1.2f / (frand(0.0f, 1.0f) * 0.2f + 0.9f));
            arrow.remaining = 0.0f;
        } else {
            arrow.pos = end;
            arrow.vel.y -= 7.0f * dt;
            arrow.remaining -= dt;
        }
    }
    arrows.erase(std::remove_if(arrows.begin(), arrows.end(),
        [](const Arrow& arrow) { return arrow.remaining <= 0.0f; }), arrows.end());
}

void clearRoom() {
    for (auto& charge : charges) if (charge.placed) removeCharge(charge);
    blasts.clear();
    puffs.clear();
    arrows.clear();
    golemTime = golemSwing = golemWait = 0.0f;
    golemHp = 0;
    holdingRight = holdingApple = holdingBow = false;
    rightHold = appleHold = bowHold = slashT = 0.0f;
    orientation = worldOrient;
    lastHealth = -1.0f;
    roomWasCleared = roomCleared[currentCell];
}

void unequip() {
    clearRoom();
    player.bonusHp = 0;
}

void reset() {
    unequip();
    stock = TNT_STOCK;
    appleReadyAt = golemReadyAt = 0.0f;
}

void tickBlasts(float dt) {
    constexpr float TICK = 0.05f;     // 원작 1 틱
    for (auto& blast : blasts) {
        blast.age += dt;
        for (; blast.spawned < 8 && blast.age >= blast.spawned * TICK; ++blast.spawned) {
            const float progress = blast.spawned / 8.0f;
            for (int i = 0; i < 6; ++i) {
                const glm::vec3 spread(frand(0, 1) - frand(0, 1), frand(0, 1) - frand(0, 1), frand(0, 1) - frand(0, 1));
                const float life = (6 + (int)frand(0.0f, 3.999f)) * TICK;
                puffs.push_back({blast.center + spread * 4.0f, 0.0f, life, 2.0f * (1.0f - progress * 0.5f), frand(0.4f, 1.0f)});
            }
        }
    }
    blasts.erase(std::remove_if(blasts.begin(), blasts.end(),
        [](const Blast& blast) { return blast.spawned >= 8; }), blasts.end());
    for (auto& puff : puffs) puff.age += dt;
    puffs.erase(std::remove_if(puffs.begin(), puffs.end(),
        [](const Puff& puff) { return puff.age >= puff.life; }), puffs.end());
}

void tick(float dt) {
    const float health = (float)(player.hp + player.bonusHp);     // 맞으면 원작 피격 소리 (hurtPlayer 는 소리를 안 낸다)
    if (lastHealth >= 0.0f && health < lastHealth && !player.dead) playSound("steve/hurt", 1.0f, jitter(0.2f));
    lastHealth = health;
    if (orientation != worldOrient) clearRoom();
    if (!roomWasCleared && roomCleared[currentCell]) stock = std::min(TNT_STOCK, stock + 1);
    roomWasCleared = roomCleared[currentCell];
    slashT = std::max(0.0f, slashT - dt);
    tickBlasts(dt);
    for (auto& charge : charges) {
        if (!charge.placed || charge.fuse < 0.0f) continue;
        charge.fuse -= dt;
        if (charge.fuse <= 0.0f) explode(charge);
    }
    if (holdingRight && abilityHeld(AK_RMB)) {
        rightHold += dt;
        if (rightHold >= ARM_HOLD) {
            holdingRight = false;
            Surface surface{};
            if (aimSurface(surface))
                if (Tnt* charge = chargeAt(surface.box); charge && charge->fuse < 0.0f)
                {
                    charge->fuse = FUSE;
                    playSoundAt("steve/fuse", charge->center);
                }
        }
    }
    if (holdingApple && abilityHeld(AK_E)) {
        appleHold += dt;
        // 원작: 먹기 7 틱째부터 4 틱마다 씹는 소리 (볼륨 0.5 또는 1, 음높이 ±0.2)
        for (; appleHold >= appleChew && appleHold < specialPrep(APPLE_TIME); appleChew += 4.0f * 0.05f)
            playSound("steve/eat", frand(0.0f, 1.0f) < 0.5f ? 0.5f : 1.0f, jitter(0.2f));
        if (appleHold >= specialPrep(APPLE_TIME)) {
            holdingApple = false;
            if (player.hp < stats.maxHp) ++player.hp;
            else player.bonusHp = 1;
            appleReadyAt = globalTime + specialCooldown(APPLE_COOLDOWN);
            playSound("steve/burp", 0.5f, frand(0.9f, 1.0f));
            spawnSparks(eyePosition() + forwardDir() * 0.55f, amber.color, 14, 2.3f);
        }
    }
    if (holdingBow && abilityHeld(AK_SHIFT)) bowHold = std::min(specialPrep(BOW_CHARGE), bowHold + dt);
    tickGolem(dt);
    tickArrows(dt);
}

// 원작 모델 (tools/bake_mc_obj.py → assets/characters/steve, ABILITIES.md). 단위 1 블록 = 1 m, 앞 = -Z
enum McModel { MC_SWORD, MC_BOW0, MC_BOW1, MC_BOW2, MC_ARROW, MC_APPLE, MC_TNT, MC_ARM,
    MC_GOLEM_BODY, MC_GOLEM_HEAD, MC_GOLEM_ARM0, MC_GOLEM_ARM1, MC_GOLEM_LEG0, MC_GOLEM_LEG1,
    MC_EXPLOSION, MC_COUNT = MC_EXPLOSION + 16 };
constexpr const char* MC_NAMES[MC_COUNT] = { "diamond_sword", "bow_pulling_0", "bow_pulling_1", "bow_pulling_2",
    "arrow", "golden_apple", "tnt", "steve_arm",
    "golem_body", "golem_head", "golem_arm0", "golem_arm1", "golem_leg0", "golem_leg1",
    "explosion_0", "explosion_1", "explosion_2", "explosion_3", "explosion_4", "explosion_5", "explosion_6", "explosion_7",
    "explosion_8", "explosion_9", "explosion_10", "explosion_11", "explosion_12", "explosion_13", "explosion_14", "explosion_15" };
// 골렘 뼈 피벗 (iron_golem_bones.json). 각 부위 메쉬의 원점이 이 점이다
const glm::vec3 GOLEM_TORSO(0.0f, 1.9375f, 0.0f), GOLEM_NECK(0.0f, 1.9375f, -0.125f);
const glm::vec3 GOLEM_HIP0(0.25f, 0.8125f, 0.0f), GOLEM_HIP1(-0.3125f, 0.8125f, 0.0f);

const Model* mc(int id) {
    static std::array<Model*, MC_COUNT> models{};
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        GLint bound = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
        for (int i = 0; i < MC_COUNT; ++i) {
            models[i] = loadModel("assets/characters/steve/", MC_NAMES[i], true);
            if (!models[i]) continue;
            // 16px 원작 텍스처를 픽셀 그대로 (model.cpp 기본은 선형 필터)
            glBindTexture(GL_TEXTURE_2D, models[i]->tex[0]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
    }
    return models[id];
}

void drawMc(int id, const glm::mat4& pose, const Material& material = modelMaterial()) {
    drawModel(mc(id), pose, material);
}

glm::mat4 rotated(glm::mat4 m, float x, float y, float z) {
    if (y != 0.0f) m = glm::rotate(m, y, glm::vec3(0, 1, 0));
    if (x != 0.0f) m = glm::rotate(m, x, glm::vec3(1, 0, 0));
    if (z != 0.0f) m = glm::rotate(m, z, glm::vec3(0, 0, 1));
    return m;
}

// 아이템 스프라이트 (XY 평면, 한 변 1 m, 가운데 원점)를 grip 점(스프라이트 좌표)이 pose 원점에 오게
void drawItem(McModel id, const glm::mat4& pose, float size, glm::vec2 grip) {
    drawMc(id, glm::scale(pose, glm::vec3(size)) * glm::translate(glm::mat4(1.0f), glm::vec3(-grip, 0.0f)));
}

void drawTnt(const glm::mat4& pose, float fuse) {
    Material face = modelMaterial();
    glm::mat4 m = pose;
    if (fuse >= 0.0f) {
        // 원작 TntRenderer: 5 틱마다 흰색 덮개(75%)를 켰다 끄고, 마지막 10 틱 동안 30% 까지 부푼다
        const float ticks = fuse * 20.0f;
        if (((int)ticks / 5) % 2 == 0) {
            face.color = glm::vec3(0.25f);
            face.emissive = 3.0f;
        }
        float swell = glm::clamp(1.0f - (ticks + 1.0f) / 10.0f, 0.0f, 1.0f);
        swell *= swell;
        swell *= swell;
        m = glm::scale(pose, glm::vec3(1.0f + swell * 0.3f));
    }
    drawMc(MC_TNT, m, face);
}

void drawBlasts() {
    // 원작 explosion 스프라이트 16장: 나이에 따라 한 장씩, 카메라를 보는 빌보드. 밝기는 퍼프마다 회색 0.4~1
    const glm::vec3 eye = eyePosition();
    for (const auto& puff : puffs) {
        const int frame = std::min(15, (int)(puff.age / puff.life * 16.0f));
        Material mat = modelMaterial(glm::vec3(puff.gray));
        mat.emissive = 0.35f;
        const glm::mat4 pose = glm::translate(glm::mat4(1.0f), puff.pos) * orientTo(eye - puff.pos);
        drawMc(MC_EXPLOSION + frame, glm::scale(pose, glm::vec3(2.0f * puff.half)), mat);
    }
}

void drawGolem() {
    const glm::mat4 pose = glm::rotate(glm::translate(glm::mat4(1.0f), golem.pos), -golemYaw, glm::vec3(0, 1, 0));
    // 공격: 두 팔을 앞으로 치켜들었다 내리친다. 평소에는 팔이 조금 흔들린다
    const float strike = 1.9f * sinf(PI * golemSwing / 0.30f);
    drawMc(MC_GOLEM_BODY, glm::translate(pose, GOLEM_TORSO));
    drawMc(MC_GOLEM_HEAD, glm::translate(pose, GOLEM_NECK));
    for (int side = 0; side < 2; ++side) {
        const float sway = 0.07f * sinf(2.2f * globalTime + side * PI);
        drawMc(side ? MC_GOLEM_ARM1 : MC_GOLEM_ARM0,
            glm::rotate(glm::translate(pose, GOLEM_TORSO), strike + sway, glm::vec3(1, 0, 0)));
    }
    drawMc(MC_GOLEM_LEG0, glm::translate(pose, GOLEM_HIP0));
    drawMc(MC_GOLEM_LEG1, glm::translate(pose, GOLEM_HIP1));
}

void drawWorld() {
    for (const auto& charge : charges)
        if (charge.placed) drawTnt(TRS(charge.center, glm::vec3(BLOCK)), charge.fuse);
    if (enemyDecoy()) drawGolem();
    if (shadowPass) return;
    drawBlasts();
    for (const auto& arrow : arrows) {
        // 화살 스프라이트 (촉이 오른쪽 위)를 날아가는 방향으로 눕히고, 원작처럼 90도 엇갈린 두 장
        glm::mat4 pose = glm::translate(glm::mat4(1.0f), arrow.pos) * orientTo(glm::normalize(arrow.vel));
        pose = glm::translate(pose, glm::vec3(0, 0, -0.22f));
        for (float roll : {0.0f, PI * 0.5f})
            drawItem(MC_ARROW, rotated(glm::rotate(pose, roll, glm::vec3(0, 0, 1)), 0.0f, -PI * 0.5f, -PI * 0.25f),
                0.55f, glm::vec2(0.0f));
    }
}

// 원작 1인칭 (ItemInHandRenderer, 모델 JSON display.firstperson_righthand). 길이 단위는 블록 = m, 각도는 도
glm::mat4 turnDeg(glm::mat4 m, float deg, glm::vec3 axis) { return glm::rotate(m, glm::radians(deg), axis); }
const glm::vec3 AX(1, 0, 0), AY(0, 1, 0), AZ(0, 0, 1);

glm::mat4 itemArm(const glm::mat4& m) { return glm::translate(m, glm::vec3(0.56f, -0.52f, -0.72f)); }

// item/generated · item/handheld · item/bow: rotation [0,-90,25], translation [1.13,3.2,1.13]/16, scale 0.68
glm::mat4 heldItem(const glm::mat4& m) {
    glm::mat4 r = glm::translate(m, glm::vec3(1.13f, 3.2f, 1.13f) / 16.0f);
    r = turnDeg(turnDeg(r, -90.0f, AY), 25.0f, AZ);
    return glm::scale(r, glm::vec3(0.68f));
}

// block/block: rotation [0,45,0], scale 0.4
glm::mat4 heldBlock(const glm::mat4& m) { return glm::scale(turnDeg(m, 45.0f, AY), glm::vec3(0.4f)); }

// 빈손 팔(renderPlayerArm)의 방향: Y45 · Z120 · X200 · Y-135, 자바 모델 → 베드락 메쉬 Z180
glm::mat4 armTurn() {
    glm::mat4 r = turnDeg(glm::mat4(1.0f), 45.0f, AY);
    r = turnDeg(turnDeg(turnDeg(r, 120.0f, AZ), 200.0f, AX), -135.0f, AY);
    return turnDeg(r, 180.0f, AZ);
}

void drawHand(const glm::mat4& view, float bx, float by) {
    glm::mat4 m = glm::translate(view, glm::vec3(bx, -by, 0.0f));
    int id = MC_SWORD;
    glm::vec2 grip(-0.34f, -0.34f);         // 주먹이 오는 점 (스프라이트 좌표, 가운데 원점, 한 변 1)
    bool block = false;
    if (holdingApple) {
        // applyEatTransform (먹는 시간 32 틱)
        const float f = (1.0f - appleHold / specialPrep(APPLE_TIME)) * 32.0f, f1 = f / 32.0f;
        if (f1 < 0.8f) m = glm::translate(m, glm::vec3(0.0f, fabsf(cosf(f / 4.0f * PI) * 0.1f), 0.0f));
        const float f3 = 1.0f - powf(f1, 27.0f);
        m = glm::translate(m, glm::vec3(f3 * 0.6f, f3 * -0.5f, 0.0f));
        m = turnDeg(turnDeg(turnDeg(m, f3 * 90.0f, AY), f3 * 10.0f, AX), f3 * 30.0f, AZ);
        m = itemArm(m);
        id = MC_APPLE;
        grip = glm::vec2(0.0f, -0.32f);
    } else if (holdingBow) {
        // 활 당기기: 당김 단계 pull 0 / 0.65 / 0.9 (20 틱 = 1)
        m = itemArm(m);
        m = glm::translate(m, glm::vec3(-0.2785682f, 0.18344387f, 0.15731531f));
        m = turnDeg(turnDeg(turnDeg(m, -13.935f, AX), 35.3f, AY), -9.785f, AZ);
        const float ticks = bowHold * 20.0f, pull = ticks / 20.0f;
        const float draw = std::min(1.0f, (pull * pull + pull * 2.0f) / 3.0f);
        if (draw > 0.1f) m = glm::translate(m, glm::vec3(0.0f, sinf((ticks - 0.1f) * 1.3f) * (draw - 0.1f) * 0.004f, 0.0f));
        m = glm::translate(m, glm::vec3(0.0f, 0.0f, draw * 0.04f));
        m = glm::scale(m, glm::vec3(1.0f, 1.0f, 1.0f + draw * 0.2f));
        m = turnDeg(m, -45.0f, AY);
        id = pull < 0.65f ? MC_BOW0 : (pull < 0.9f ? MC_BOW1 : MC_BOW2);
        grip = glm::vec2(-0.28f, 0.28f);    // 활 몸 모서리 (화살촉 쪽)
    } else {
        // 휘두르기 (6 틱): 앞쪽 이동 + applyItemArmAttackTransform
        const float swing = slashT > 0.0f ? 1.0f - slashT / 0.30f : 0.0f, root = sqrtf(swing);
        m = glm::translate(m, glm::vec3(-0.4f * sinf(root * PI), 0.2f * sinf(root * 2.0f * PI), -0.2f * sinf(swing * PI)));
        m = itemArm(m);
        const float f = sinf(swing * swing * PI), f1 = sinf(root * PI);
        m = turnDeg(m, 45.0f + f * -20.0f, AY);
        m = turnDeg(turnDeg(m, f1 * -20.0f, AZ), f1 * -80.0f, AX);
        m = turnDeg(m, -45.0f, AY);
        if (holdingRight) {
            block = true;
            grip = glm::vec2(0.0f, -0.5f);
        }
    }
    const glm::mat4 item = block ? heldBlock(m) : heldItem(m);
    if (block) drawTnt(item, -1.0f);
    else drawMc(id, item);
    // 스티브 오른팔 (steve.png, 원작 크기): 빈손 팔 방향 그대로, 주먹 끝이 아이템 grip 에 온다
    const glm::vec3 fistLocal(0.0625f, -0.56f, 0.0f);   // 팔 메쉬 원점(어깨 피벗)에서 주먹까지
    const glm::vec3 fist = glm::vec3(item * glm::vec4(grip, 0.0f, 1.0f));
    const glm::mat4 arm = glm::translate(glm::mat4(1.0f), fist) * glm::mat4(glm::mat3(view)) * armTurn();
    drawMc(MC_ARM, glm::translate(arm, -fistLocal));
}

void hud(Batch2D& batch, int width, int height) {
    const float scale = height / 360.0f;
    const auto text = [&](const std::string& line, int row) {
        drawText(batch, width - textWidth(line, scale) - 12.0f * scale, row * scale, scale, line,
            glm::vec4(0.95f));
    };
    const int active = (int)std::count_if(charges.begin(), charges.end(), [](const Tnt& t) { return t.placed; });
    text("TNT " + std::to_string(stock) + "/10   " + std::to_string(active) + "/3 PLACED", 16);
    const int wait = (int)ceilf(std::max(0.0f, appleReadyAt - globalTime));
    text(wait > 0 ? "[E] " + std::to_string(wait) : "[E] GOLDEN APPLE", 30);
    if (holdingApple) text("EATING " + std::to_string(int(100.0f * appleHold / specialPrep(APPLE_TIME))) + "%", 44);
    else if (holdingBow) text("BOW " + std::to_string(int(100.0f * bowHold / specialPrep(BOW_CHARGE))) + "%", 44);
    else {
        Surface surface{};
        if (aimSurface(surface)) {
            if (const Tnt* charge = chargeAt(surface.box))
                text(charge->fuse >= 0.0f ? "TNT ARMED " + std::to_string((int)ceilf(charge->fuse)) :
                    "TAP PLACE   HOLD ARM", 44);
        }
    }
    const int summonWait = (int)ceilf(std::max(0.0f, golemReadyAt - globalTime));
    text(enemyDecoy() ? "[Q] GOLEM HP " + std::to_string(golemHp) :
        (summonWait > 0 ? "[Q] " + std::to_string(summonWait) : "[Q] GOLEM"), 58);
}

AbilityDef definition() {
    AbilityDef d;
    d.id = 4;
    d.name = "STEVE";
    d.help = "LMB SWORD   RMB PLACE / HOLD ARM\nQ GOLEM   HOLD E APPLE   HOLD SHIFT BOW";
    d.lmb = swingSword;
    d.rmb = rightClick;
    d.q = summon;
    d.e = startApple;
    d.shift = startBow;
    d.release = release;
    d.update = tick;
    d.equip = clearRoom;
    d.unequip = unequip;
    d.enterRoom = clearRoom;
    d.reset = reset;
    d.drawWorld = drawWorld;
    d.drawHand = drawHand;
    d.drawHud = hud;
    d.enemyDecoy = enemyDecoy;
    return d;
}

REGISTER_ABILITY(definition());

} // namespace
