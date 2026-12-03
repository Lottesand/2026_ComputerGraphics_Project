// 능력 4: 다이아 검, 설치형 TNT, 철 골렘, 황금사과, 활
#include "../cube.h"

#include <array>

namespace {

constexpr int TNT_STOCK = 10;
constexpr int TNT_LIMIT = 3;
constexpr float BLOCK = 0.95f;
constexpr float PLACE_RANGE = 7.0f;
constexpr float ARM_HOLD = 0.5f;
constexpr float FUSE = 3.0f;
constexpr float BLAST_RADIUS = 6.0f;
constexpr float BLAST_ANIMATION = 0.55f;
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

struct Tnt {
    glm::vec3 center{};
    float fuse = -1.0f;
    bool placed = false;
};

struct Blast {
    glm::vec3 center;
    float age = 0.0f;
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
std::vector<Arrow> arrows;
int stock = TNT_STOCK;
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
}

void applyBlast(glm::vec3 center) {
    blasts.push_back({center});
    spawnSparks(center, amber.color, 56, 13.0f);
    spawnSparks(center, red.color, 38, 9.0f);
    spawnSparks(center, paper.color, 18, 7.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const glm::vec3 delta = target - center;
        const float range = glm::length(delta);
        if (range > BLAST_RADIUS || segmentBlocked(center, target)) continue;
        const glm::vec3 dir = range > 0.001f ? delta / range : glm::vec3(0, 1, 0);
        damageEnemy(enemy, range <= 1.65f ? 1.2f : 0.5f, dir);
        if (enemy.alive) enemy.vy = std::max(enemy.vy, 3.5f * (1.0f - range / BLAST_RADIUS));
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
            if (!neighbor.placed || glm::distance(neighbor.center, centers[i]) > BLAST_RADIUS) continue;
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
    golemTime = GOLEM_TIME;
    golemHp = 6;
    golemWait = golemSwing = 0.0f;
    golemReadyAt = globalTime + GOLEM_COOLDOWN;
    spawnSparks(candidate + glm::vec3(0, 0.4f, 0), iron.color, 24, 4.0f);
}

void tickGolem(float dt) {
    if (!enemyDecoy()) return;
    golemTime = std::max(0.0f, golemTime - dt);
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
    if (target->alive) target->vy = 6.0f;
}

void swingSword() {
    if (holdingApple || holdingBow || slashT > 0.0f) return;
    slashT = 0.30f;
    const glm::vec3 forward = flatForward();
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
        if (enemy.alive && !segmentBlocked(target, target + forward * 0.45f))
            enemy.pos += forward * 0.45f;
    }
}

void startApple() {
    if (globalTime < appleReadyAt || holdingBow ||
        (player.hp >= stats.maxHp && player.bonusHp > 0)) return;
    holdingApple = true;
    appleHold = 0.0f;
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
        const float power = std::clamp(bowHold / BOW_CHARGE, 0.0f, 1.0f);
        const glm::vec3 eye = eyePosition(), dir = forwardDir();
        arrows.push_back({eye, dir * glm::mix(26.0f, 68.0f, power),
            glm::mix(0.45f, 1.6f, power), glm::mix(1.05f, 2.0f, power)});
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
            arrow.remaining = 0.0f;
        } else if (wall) {
            spawnSparks(end, paper.color, 4, 2.0f);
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
    arrows.clear();
    golemTime = golemSwing = golemWait = 0.0f;
    golemHp = 0;
    holdingRight = holdingApple = holdingBow = false;
    rightHold = appleHold = bowHold = slashT = 0.0f;
    orientation = worldOrient;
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

void tick(float dt) {
    if (orientation != worldOrient) clearRoom();
    if (!roomWasCleared && roomCleared[currentCell]) stock = std::min(TNT_STOCK, stock + 1);
    roomWasCleared = roomCleared[currentCell];
    slashT = std::max(0.0f, slashT - dt);
    for (auto& blast : blasts) blast.age += dt;
    blasts.erase(std::remove_if(blasts.begin(), blasts.end(),
        [](const Blast& blast) { return blast.age >= BLAST_ANIMATION; }), blasts.end());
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
                    charge->fuse = FUSE;
        }
    }
    if (holdingApple && abilityHeld(AK_E)) {
        appleHold += dt;
        if (appleHold >= APPLE_TIME) {
            holdingApple = false;
            if (player.hp < stats.maxHp) ++player.hp;
            else player.bonusHp = 1;
            appleReadyAt = globalTime + APPLE_COOLDOWN;
            spawnSparks(eyePosition() + forwardDir() * 0.55f, amber.color, 14, 2.3f);
        }
    }
    if (holdingBow && abilityHeld(AK_SHIFT)) bowHold = std::min(BOW_CHARGE, bowHold + dt);
    tickGolem(dt);
    tickArrows(dt);
}

void piece(const glm::mat4& pose, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(cubeMesh, pose * TRS(pos, size), material);
}

// 원작 모델 (tools/bake_mc_obj.py → assets/characters/steve, ABILITIES.md). 단위 1 블록 = 1 m, 앞 = -Z
enum McModel { MC_SWORD, MC_BOW0, MC_BOW1, MC_BOW2, MC_ARROW, MC_APPLE, MC_TNT, MC_ARM,
    MC_GOLEM_BODY, MC_GOLEM_HEAD, MC_GOLEM_ARM0, MC_GOLEM_ARM1, MC_GOLEM_LEG0, MC_GOLEM_LEG1, MC_COUNT };
constexpr const char* MC_NAMES[MC_COUNT] = { "diamond_sword", "bow_pulling_0", "bow_pulling_1", "bow_pulling_2",
    "arrow", "golden_apple", "tnt", "steve_arm",
    "golem_body", "golem_head", "golem_arm0", "golem_arm1", "golem_leg0", "golem_leg1" };
// 골렘 뼈 피벗 (iron_golem_bones.json). 각 부위 메쉬의 원점이 이 점이다
const glm::vec3 GOLEM_TORSO(0.0f, 1.9375f, 0.0f), GOLEM_NECK(0.0f, 1.9375f, -0.125f);
const glm::vec3 GOLEM_HIP0(0.25f, 0.8125f, 0.0f), GOLEM_HIP1(-0.3125f, 0.8125f, 0.0f);

const Model* mc(McModel id) {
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

void drawMc(McModel id, const glm::mat4& pose, const Material& material = modelMaterial()) {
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
    if (fuse >= 0.0f) {     // 원작처럼 터질 때가 다가오면 하얗게 깜박인다
        const float urgency = 1.0f - fuse / FUSE;
        const float flash = 0.5f + 0.5f * cosf(2.0f * PI * (2.0f * urgency + 7.0f * urgency * urgency));
        face.color = glm::vec3(1.0f + 1.4f * flash);
        face.emissive = 0.55f * flash;
    }
    drawMc(MC_TNT, pose, face);
}

void drawBlasts() {
    if (blasts.empty()) return;
    static const Mesh wave = [] {
        std::vector<float> vertices;
        for (int i = 0; i < 8; ++i) {
            const float a = PI * (0.25f * i + 0.125f), b = a + PI * 0.25f;
            const glm::vec3 p(cosf(a), 0, sinf(a)), q(cosf(b), 0, sinf(b));
            pushQuad(vertices, p * 0.91f, q * 0.91f, q, p);
            pushQuad(vertices, p, q, q * 0.91f, p * 0.91f);
        }
        return uploadMesh(vertices);
    }();
    for (const auto& blast : blasts) {
        const float fade = blast.age / BLAST_ANIMATION;
        const float size = std::max(0.15f, BLAST_RADIUS * (1.0f - (1.0f - fade) * (1.0f - fade)));
        Material fire = amber;
        fire.color *= 1.0f - 0.78f * fade;
        fire.emissive = (1.0f - fade) * 3.0f;
        drawMesh(wave, TRS(blast.center, {size, 1.0f, size}), fire);
        const float inner = size * 0.74f;
        drawMesh(wave, TRS(blast.center + glm::vec3(0, 0.27f, 0), {inner, 1.0f, inner}), fire);
        if (fade < 0.35f) {
            const float flash = 0.55f + 2.8f * fade;
            piece(glm::mat4(1.0f), blast.center, {flash, flash * 1.4f, flash}, fire);
        }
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

void drawHand(const glm::mat4& view, float bx, float by) {
    glm::vec3 grip(0.32f + bx, -0.32f - by, -0.66f);
    const bool swordHeld = !holdingApple && !holdingBow && !holdingRight;
    float swordSweep = 0.0f;
    if (swordHeld && slashT > 0.0f) {
        const float phase = 1.0f - slashT / 0.30f;
        swordSweep = glm::smoothstep(0.0f, 0.44f, phase) *
            (1.0f - glm::smoothstep(0.55f, 1.0f, phase));
        grip += glm::vec3(-0.42f, 0.025f, -0.12f) * swordSweep;
    }
    if (holdingApple) {
        const float bite = fabsf(sinf(appleHold * 16.0f));
        grip += glm::vec3(-0.09f, bite * 0.11f, bite * 0.07f);
    }
    if (holdingBow) grip.x -= 0.20f;
    glm::mat4 hand = glm::translate(view, grip);
    if (swordHeld)
        hand = glm::rotate(hand, 1.48f * swordSweep, glm::vec3(0, 0, 1));
    // 스티브 오른팔 (steve.png): 어깨는 화면 오른쪽 아래 밖, 주먹 끝이 grip 에 온다
    {
        constexpr float ARM_SCALE = 0.55f;
        const glm::mat4 turn = rotated(glm::mat4(1.0f), 2.15f, 0.30f, 0.0f);
        const glm::vec3 fist(0.0625f, -0.56f, 0.0f);      // 팔 메쉬 원점(어깨 피벗)에서 주먹까지
        const glm::vec3 shift = glm::vec3(turn * glm::vec4(fist * ARM_SCALE, 0.0f));
        drawMc(MC_ARM, glm::translate(hand, -shift) * turn * glm::scale(glm::mat4(1.0f), glm::vec3(ARM_SCALE)));
    }
    if (holdingApple) {
        drawItem(MC_APPLE, rotated(glm::translate(hand, glm::vec3(-0.03f, 0.12f, -0.05f)), 0.0f, 0.35f, 0.0f),
            0.30f, glm::vec2(0.0f, -0.2f));
    } else if (holdingBow) {
        // 원작 당김 단계 (0 / 0.65 / 0.9). 스프라이트의 화살 대각선(오른쪽 위)을 화면 가운데 쪽 앞으로
        const float pull = bowHold / BOW_CHARGE;
        const McModel stage = pull < 0.65f ? MC_BOW0 : (pull < 0.9f ? MC_BOW1 : MC_BOW2);
        drawItem(stage, rotated(glm::translate(hand, glm::vec3(0.0f, 0.10f, -0.10f)), 0.0f, PI * 0.5f + 0.35f, -PI * 0.25f),
            0.62f, glm::vec2(-0.12f, -0.12f));
    } else if (holdingRight) {
        drawTnt(rotated(glm::translate(hand, glm::vec3(0, 0.12f, -0.06f)), 0.0f, 0.75f, 0.0f) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.20f)), -1.0f);
    } else {
        // 다이아몬드 검: 손잡이(스프라이트 왼쪽 아래)를 쥐고 칼끝이 위·앞·안쪽으로
        drawItem(MC_SWORD, rotated(glm::translate(hand, glm::vec3(-0.01f, 0.0f, -0.02f)), -0.15f, 2.05f, 0.0f),
            0.62f, glm::vec2(-0.34f, -0.34f));
    }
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
    if (holdingApple) text("EATING " + std::to_string(int(100.0f * appleHold / APPLE_TIME)) + "%", 44);
    else if (holdingBow) text("BOW " + std::to_string(int(100.0f * bowHold / BOW_CHARGE)) + "%", 44);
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
