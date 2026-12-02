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
const Material wood{ glm::vec3(0.33f, 0.17f, 0.09f), 0.15f, 10.0f, 0.0f, PAT_PLAIN };
const Material leaves{ glm::vec3(0.24f, 0.36f, 0.13f), 0.12f, 10.0f, 0.0f, PAT_PLAIN };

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

void drawDiamondSword(const glm::mat4& pose) {
    constexpr size_t colors = 5;
    static const auto meshes = [] {
        // 한 칸씩 두께를 준 독자적인 픽셀 실루엣. 인접 칸 사이에는 옆면을 만들지 않는다.
        static constexpr const char* pixels[] = {     // static: 안쪽 람다(empty)가 캡처 없이 읽게 (MSVC C2326)
            "....1....",
            "...131...",
            "..12321..",
            "..12321..",
            "..12321..",
            "..12321..",
            "..12321..",
            "..12321..",
            "..12321..",
            ".1133211.",
            "122322221",
            ".1122211.",
            "...151...",
            "...144...",
            "...151...",
            "..11211..",
            "...111...",
        };
        constexpr int rows = sizeof(pixels) / sizeof(pixels[0]);
        constexpr int cols = 9;
        constexpr float pixel = 0.052f;
        constexpr float depth = 0.026f;
        std::array<std::vector<float>, colors> vertices;
        const auto empty = [&](int row, int col) {
            return row < 0 || row >= rows || col < 0 || col >= cols || pixels[row][col] == '.';
        };
        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < cols; ++col) {
                if (empty(row, col)) continue;
                const float x = (col - 4.5f) * pixel, y = (13.0f - row) * pixel;
                const glm::vec3 a(x, y, depth), b(x + pixel, y, depth);
                const glm::vec3 c(x + pixel, y + pixel, depth), d(x, y + pixel, depth);
                const glm::vec3 offset(0, 0, 2.0f * depth);
                auto& face = vertices[pixels[row][col] - '1'];
                pushQuad(face, a, b, c, d);
                pushQuad(face, d - offset, c - offset, b - offset, a - offset);
                auto& side = vertices[0];
                if (empty(row + 1, col)) pushQuad(side, a - offset, b - offset, b, a);
                if (empty(row, col + 1)) pushQuad(side, b - offset, c - offset, c, b);
                if (empty(row - 1, col)) pushQuad(side, c - offset, d - offset, d, c);
                if (empty(row, col - 1)) pushQuad(side, d - offset, a - offset, a, d);
            }
        }
        std::array<Mesh, colors> result{};
        for (size_t i = 0; i < result.size(); ++i) result[i] = uploadMesh(vertices[i]);
        return result;
    }();
    const std::array<Material, colors> palette = {{
        {glm::vec3(0.042f, 0.22f, 0.21f), 0.3f, 18.0f, 0.0f, PAT_PLAIN},
        {glm::vec3(0.10f, 0.57f, 0.54f), 0.38f, 24.0f, 0.04f, PAT_PLAIN},
        {glm::vec3(0.36f, 0.88f, 0.76f), 0.4f, 28.0f, 0.11f, PAT_PLAIN},
        wood,
        {glm::vec3(0.60f, 0.39f, 0.22f), 0.16f, 13.0f, 0.0f, PAT_PLAIN},
    }};
    for (size_t i = 0; i < meshes.size(); ++i) drawMesh(meshes[i], pose, palette[i]);
}

void cubeTnt(const glm::mat4& pose, float fuse) {
    Material face = red;
    if (fuse >= 0.0f) {
        const float urgency = 1.0f - fuse / FUSE;
        const float flash = 0.5f + 0.5f * cosf(2.0f * PI * (2.0f * urgency + 7.0f * urgency * urgency));
        face.color = glm::mix(red.color, glm::vec3(1.0f, 0.84f, 0.64f), flash * 0.75f);
        face.emissive = 0.8f * flash;
    }
    static const Mesh label = [] {
        constexpr const char* rows[] = {"###.#.#.###", ".#..###..#.", ".#..###..#.", ".#..#.#..#.", ".#..#.#..#."};
        std::vector<float> vertices;
        constexpr float pixel = 0.044f;
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 11; ++col) {
                if (rows[row][col] != '#') continue;
                const float x = (col - 5.5f) * pixel, y = (1.5f - row) * pixel;
                pushQuad(vertices, {x, y, 0.502f}, {x + pixel, y, 0.502f},
                    {x + pixel, y + pixel, 0.502f}, {x, y + pixel, 0.502f});
            }
        }
        return uploadMesh(vertices);
    }();
    piece(pose, {}, glm::vec3(0.98f), face);
    Material rib = face;
    rib.color *= 0.60f;
    Material inset = face;
    inset.color *= 1.35f;
    for (int side = 0; side < 4; ++side) {
        const glm::mat4 panel = glm::rotate(pose, side * PI * 0.5f, glm::vec3(0, 1, 0));
        piece(panel, {0, 0, 0.494f}, {0.98f, 0.29f, 0.012f}, paper);
        drawMesh(label, panel, M_DARK);
        for (float x : {-0.36f, -0.12f, 0.12f, 0.36f}) {
            for (float y : {-0.33f, 0.33f})
                piece(panel, {x, y, 0.493f}, {0.075f, 0.29f, 0.009f}, x < 0.0f ? rib : inset);
        }
        piece(panel, {-0.39f, 0, 0.503f}, {0.044f, 0.10f, 0.009f}, amber);
    }
    piece(pose, {}, {0.67f, 1.0f, 0.67f}, rib);
    piece(pose, {0, 0.502f, 0}, {0.39f, 0.012f, 0.39f}, M_DARK);
    for (float side : {-1.0f, 1.0f}) {
        piece(pose, {side * 0.26f, 0.507f, 0}, {0.077f, 0.020f, 0.21f}, iron);
        piece(pose, {0, 0.507f, side * 0.26f}, {0.21f, 0.020f, 0.077f}, iron);
    }
    piece(pose, {0.04f, 0.532f, 0}, {0.19f, 0.045f, 0.065f}, fuse >= 0.0f ? amber : wood);
}

void pixelVine(const glm::mat4& pose, glm::vec3 start, float scale) {
    const glm::vec2 trail[] = {{0, 0}, {1, -1}, {1, -2}, {0, -3}, {-1, -3}, {-1, -4}};
    for (size_t i = 0; i < sizeof(trail) / sizeof(trail[0]); ++i) {
        const glm::vec2 tile = trail[i] * scale;
        piece(pose, start + glm::vec3(tile.x, tile.y, 0), {scale, scale, 0.018f}, i % 3 == 0 ? amber : leaves);
    }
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

void drawWorld() {
    for (const auto& charge : charges)
        if (charge.placed) cubeTnt(TRS(charge.center, glm::vec3(BLOCK)), charge.fuse);
    if (enemyDecoy()) {
        glm::mat4 pose = glm::translate(glm::mat4(1.0f), golem.pos);
        pose = glm::rotate(pose, -golemYaw, glm::vec3(0, 1, 0));
        piece(pose, {0, 1.62f, 0}, {0.95f, 0.94f, 0.65f}, iron);
        piece(pose, {0, 1.82f, -0.27f}, {1.04f, 0.52f, 0.21f}, paper);
        piece(pose, {0, 1.33f, -0.33f}, {0.80f, 0.16f, 0.052f}, M_DARK);
        piece(pose, {0, 2.35f, 0}, {0.54f, 0.55f, 0.52f}, iron);
        piece(pose, {0, 2.27f, -0.28f}, {0.11f, 0.21f, 0.12f}, iron);
        piece(pose, {0, 2.48f, -0.270f}, {0.47f, 0.064f, 0.048f}, M_DARK);
        pixelVine(pose, {-0.31f, 1.89f, -0.388f}, 0.074f);
        pixelVine(pose, {0.23f, 0.77f, -0.205f}, 0.051f);
        for (float side : {-1.0f, 1.0f}) {
            piece(pose, {side * 0.23f, 0.58f, 0}, {0.32f, 1.17f, 0.39f}, iron);
            piece(pose, {side * 0.14f, 2.42f, -0.272f}, {0.077f, 0.046f, 0.029f}, amber);
            piece(pose, {side * 0.23f, 0.125f, -0.055f}, {0.34f, 0.20f, 0.53f}, M_DARK);
            glm::mat4 arm = glm::translate(pose, glm::vec3(side * 0.59f, 1.97f, 0));
            arm = glm::rotate(arm, -1.65f * sinf(PI * golemSwing / 0.30f), glm::vec3(1, 0, 0));
            piece(arm, {0, -0.49f, 0}, {0.24f, 1.06f, 0.37f}, iron);
            piece(arm, {0, -0.18f, 0}, {0.29f, 0.29f, 0.43f}, paper);
            piece(arm, {0, -0.91f, 0}, {0.26f, 0.22f, 0.39f}, M_DARK);
            if (side > 0.0f) pixelVine(arm, {0, -0.32f, -0.193f}, 0.055f);
        }
    }
    if (shadowPass) return;
    drawBlasts();
    for (const auto& arrow : arrows) {
        const glm::mat4 pose = glm::translate(glm::mat4(1.0f), arrow.pos) * orientTo(glm::normalize(arrow.vel));
        piece(pose, {0, 0, -0.25f}, {0.032f, 0.032f, 0.52f}, wood);
        piece(pose, {0, 0, 0.02f}, {0.055f, 0.065f, 0.10f}, iron);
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
    piece(hand, {0, -0.04f, 0.06f}, {0.13f, 0.15f, 0.10f}, paper);
    piece(hand, {0.06f, -0.13f, 0.19f}, {0.16f, 0.13f, 0.24f}, gem);
    if (holdingApple) {
        const Material violet{glm::vec3(0.66f, 0.20f, 0.64f), 0.3f, 20.0f, 0.29f, PAT_PLAIN};
        const Material goldLight{glm::vec3(1.0f, 0.84f, 0.34f), 0.45f, 22.0f, 0.26f, PAT_PLAIN};
        piece(hand, {0, 0.139f, -0.065f}, {0.224f, 0.128f, 0.134f}, violet);
        piece(hand, {0, 0.123f, -0.065f}, {0.174f, 0.183f, 0.145f}, amber);
        piece(hand, {-0.041f, 0.185f, -0.065f}, {0.095f, 0.075f, 0.153f}, amber);
        piece(hand, {0.052f, 0.17f, -0.065f}, {0.076f, 0.089f, 0.145f}, amber);
        piece(hand, {-0.046f, 0.170f, 0.013f}, {0.064f, 0.055f, 0.016f}, goldLight);
        piece(hand, {0.030f, 0.095f, 0.011f}, {0.054f, 0.025f, 0.019f}, violet);
        piece(hand, {0.009f, 0.229f, -0.056f}, {0.035f, 0.059f, 0.040f}, wood);
        piece(hand, {0.049f, 0.254f, -0.061f}, {0.062f, 0.028f, 0.053f}, leaves);
    } else if (holdingBow) {
        const float pull = bowHold / BOW_CHARGE;
        const auto limb = [&](glm::vec3 a, glm::vec3 b, float thickness, const Material& material) {
            const glm::vec3 span = b - a;
            const glm::mat4 segment = glm::translate(hand, (a + b) * 0.5f) * orientTo(glm::normalize(span));
            piece(segment, {}, {thickness, thickness, glm::length(span) + 0.019f}, material);
        };
        piece(hand, {0, 0.13f, -0.11f}, {0.067f, 0.115f, 0.065f}, M_DARK);
        for (float side : {-1.0f, 1.0f}) {
            const glm::vec3 base(0, 0.13f + side * 0.055f, -0.11f);
            const glm::vec3 elbow(0, 0.13f + side * 0.19f, -0.097f + 0.043f * pull);
            const glm::vec3 tip(0, 0.13f + side * (0.265f - 0.025f * pull), 0.039f + 0.045f * pull);
            const glm::vec3 nock(0, 0.13f, 0.042f + 0.24f * pull);
            limb(base, elbow, 0.059f, wood);
            limb(elbow, tip, 0.047f, wood);
            piece(hand, tip, {0.052f, 0.048f, 0.057f}, amber);
            limb(tip, nock, 0.010f, paper);
        }
        piece(hand, {0, 0.13f, -0.116f + 0.24f * pull}, {0.018f, 0.018f, 0.32f}, wood);
        piece(hand, {0, 0.13f, -0.296f + 0.24f * pull}, {0.041f, 0.044f, 0.047f}, iron);
    } else if (holdingRight) {
        cubeTnt(glm::translate(hand, glm::vec3(0, 0.13f, -0.06f)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.19f)), -1.0f);
    } else {
        glm::mat4 sword = glm::translate(hand, glm::vec3(-0.015f, -0.034f, -0.02f));
        sword = glm::rotate(sword, 0.12f, glm::vec3(0, 0, 1));
        sword = glm::rotate(sword, -0.33f, glm::vec3(1, 0, 0));
        sword = glm::rotate(sword, 0.52f, glm::vec3(0, 1, 0));
        drawDiamondSword(sword);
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
