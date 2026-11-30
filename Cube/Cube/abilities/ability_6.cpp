// 능력 6: 바람 검격, 장막, 공중 연속 베기, 회오리, 대상 돌진
#include "../cube.h"

namespace {

constexpr float SLASH_TIME = 0.28f;
constexpr float THRUST_COOLDOWN = 0.68f;
constexpr float STACK_TIME = 5.0f;
constexpr float WALL_TIME = 3.0f;
constexpr float WALL_COOLDOWN = 9.0f;
constexpr float WALL_HALF_WIDTH = 3.4f;
constexpr float WALL_HEIGHT = 3.5f;
constexpr float FINISH_TIME = 0.36f;
constexpr float FINISH_COOLDOWN = 12.0f;
constexpr float DASH_MOTION = 0.22f;
constexpr float DASH_TARGET_COOLDOWN = 4.0f;

const Material bladeSteel{ glm::vec3(0.58f, 0.72f, 0.79f), 0.86f, 58.0f, 0.0f, PAT_BRUSHED };
const Material bladeEdge{ glm::vec3(0.82f, 0.94f, 1.0f), 0.46f, 35.0f, 0.10f, PAT_PLAIN };
const Material cord{ glm::vec3(0.09f, 0.21f, 0.32f), 0.25f, 24.0f, 0.0f, PAT_PLAIN };
const Material bronze{ glm::vec3(0.66f, 0.44f, 0.18f), 0.55f, 38.0f, 0.0f, PAT_BRUSHED };
const Material wind{ glm::vec3(0.48f, 0.86f, 1.0f), 0.20f, 20.0f, 1.20f, PAT_PLAIN };

struct WindWall {
    glm::vec3 base{}, normal{}, right{};
    float time = 0.0f;
};
struct Whirlwind {
    glm::vec3 pos{}, dir{};
    float distance = 0.0f;
};

WindWall wall;
Whirlwind storm;
glm::vec3 finishCenter{}, dashStart{}, dashEnd{};
float slashTime = 0.0f, thrustTime = 0.0f, finishTime = 0.0f, dashTime = 0.0f;
float thrustReadyAt = 0.0f, wallReadyAt = 0.0f, finishReadyAt = 0.0f, dashReadyAt = 0.0f;
float stackExpires = 0.0f;
int stacks = 0, finishCuts = 0;

glm::vec3 flatForward() {
    return {sinf(player.yaw), 0.0f, -cosf(player.yaw)};
}

bool airborne(const Enemy& enemy) {
    if (enemy.windLiftUntil > globalTime) return true;
    const float floor = groundHeightAt(enemy.pos, ENEMY_R * 0.7f);
    return enemy.pos.y - floor > 0.32f && (enemy.vy > 0.4f || enemy.vy < -0.4f);
}

Enemy* aimEnemy(float range, bool onlyAirborne) {
    const glm::vec3 eye = eyePosition(), direction = forwardDir();
    Enemy* selected = nullptr;
    float best = 2.0f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || (onlyAirborne && !airborne(enemy))) continue;
        const glm::vec3 aim = enemy.pos + glm::vec3(0, ENEMY_H * 0.52f, 0);
        const glm::vec3 offset = aim - eye;
        const float distance = glm::length(offset);
        if (distance < 0.05f || distance > range) continue;
        const float alignment = glm::dot(offset / distance, direction);
        if (alignment < 0.92f || segmentBlocked(eye, aim)) continue;
        const float score = (1.0f - alignment) + (distance / range) * 0.08f;
        if (score >= best) continue;
        best = score;
        selected = &enemy;
    }
    return selected;
}

glm::vec3 slideTo(glm::vec3 target) {
    const float border = ROOM_HALF - PLAYER_R;
    const glm::vec3 start = player.pos;
    target = glm::clamp(target, glm::vec3(-border, 0, -border),
        glm::vec3(border, ROOM_HALF * 2.0f - PLAYER_H - 0.05f, border));
    const glm::vec3 path = target - start;
    const glm::vec3 radius(PLAYER_R - 0.003f, 0, PLAYER_R - 0.003f);
    float stop = 1.0f;
    for (const auto& box : boxes) {
        if (!box.solid) continue;
        glm::vec3 mn = box.bmin() - radius, mx = box.bmax() + radius;
        mn.y -= PLAYER_H - 0.002f;
        mx.y -= 0.002f;
        float hit;
        if (!segAABB(start, target, mn, mx, hit)) continue;
        if (hit == 0.0f && start.y >= mx.y - 0.002f && path.y >= 0.0f) continue;
        stop = std::min(stop, std::max(0.0f, hit - 0.012f));
    }
    return start + path * stop;
}

void movePlayer(glm::vec3 position, glm::vec3 velocity) {
    releaseGrapple();
    slideT = 0.0f;
    player.pos = position;
    player.vel = velocity;
    player.onGround = false;
}

void slash() {
    if (slashTime > 0.0f || finishTime > 0.0f) return;
    slashTime = SLASH_TIME;
    const glm::vec3 forward = flatForward(), eye = eyePosition();
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 delta = enemy.pos - player.pos;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float dist = glm::length(flat);
        if (dist > 2.95f || fabsf(delta.y) > 1.55f || glm::dot(flat, forward) < 0.62f * dist) continue;
        const glm::vec3 impact = enemy.pos + glm::vec3(0, ENEMY_H * 0.55f, 0);
        if (segmentBlocked(eye, impact)) continue;
        damageEnemy(enemy, 0.8f, forward);
        spawnSparks(impact, wind.color, 7, 3.0f);
    }
}

void castThrust() {
    if (globalTime < thrustReadyAt || finishTime > 0.0f) return;
    thrustReadyAt = globalTime + THRUST_COOLDOWN;
    thrustTime = 0.23f;
    if (globalTime >= stackExpires) stacks = 0;
    if (stacks >= 2) {
        stacks = 0;
        storm = {eyePosition(), flatForward(), 24.0f};
        spawnSparks(storm.pos + storm.dir * 0.8f, wind.color, 12, 4.0f);
        return;
    }

    const glm::vec3 start = eyePosition(), dir = forwardDir();
    glm::vec3 end = start + dir * 5.2f;
    float stop;
    if (segmentBlocked(start, end, &stop)) end = glm::mix(start, end, stop);
    bool hit = false;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(start, end, enemy.pos, ENEMY_R + 0.11f, ENEMY_H)) continue;
        damageEnemy(enemy, 0.65f, dir);
        spawnSparks(enemy.pos + glm::vec3(0, ENEMY_H * 0.6f, 0), wind.color, 8, 3.0f);
        hit = true;
    }
    if (hit) {
        ++stacks;
        stackExpires = globalTime + STACK_TIME;
    }
}

void tickStorm(float dt) {
    if (storm.distance <= 0.0f) return;
    const float step = std::min(storm.distance, 31.0f * dt);
    if (step <= 0.0f) return;
    glm::vec3 end = storm.pos + storm.dir * step;
    float stop;
    const bool blocked = segmentBlocked(storm.pos, end, &stop);
    if (blocked) end = glm::mix(storm.pos, end, stop);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.windLiftUntil > globalTime ||
            !segHitsCylinder(storm.pos, end, enemy.pos - glm::vec3(0, 0.7f, 0), ENEMY_R + 1.0f, ENEMY_H + 1.4f)) continue;
        enemy.windLiftUntil = globalTime + 1.0f;
        enemy.vy = std::max(enemy.vy, 8.8f);
        // 띄우기 전에 일반 적을 처치해 연계가 끊기지 않도록 한다.
        damageEnemy(enemy, std::min(0.2f, std::max(0.0f, enemy.hp - 0.1f)), storm.dir);
        spawnSparks(enemy.pos + glm::vec3(0, 0.9f, 0), wind.color, 15, 5.8f);
    }
    storm.pos = end;
    storm.distance = blocked ? 0.0f : storm.distance - step;
}

void castWall() {
    if (globalTime < wallReadyAt || finishTime > 0.0f) return;
    const glm::vec3 forward = flatForward();
    const glm::vec3 start = player.pos + glm::vec3(0, 0.8f, 0);
    const glm::vec3 end = start + forward * 2.8f;
    float hit;
    if (segmentBlocked(start, end, &hit) && hit < 0.36f) return;
    const glm::vec3 pad = glm::mix(start, end, std::min(hit, 1.0f));
    wall = {pad - glm::vec3(0, 0.82f, 0), -forward,
        glm::cross(forward, glm::vec3(0, 1, 0)), WALL_TIME};
    wallReadyAt = globalTime + WALL_COOLDOWN;
    spawnSparks(wall.base + glm::vec3(0, 1, 0), wind.color, 20, 3.5f);
}

float intercept(glm::vec3 start, glm::vec3 end) {
    if (wall.time <= 0.0f) return 2.0f;
    const glm::vec3 delta = end - start;
    const float denom = glm::dot(delta, wall.normal);
    if (fabsf(denom) < 1e-5f) return 2.0f;
    const float t = glm::dot(wall.base - start, wall.normal) / denom;
    if (t < 0.0f || t > 1.0f) return 2.0f;
    const glm::vec3 offset = start + delta * t - wall.base;
    return offset.y >= 0.0f && offset.y <= WALL_HEIGHT &&
        fabsf(glm::dot(offset, wall.right)) <= WALL_HALF_WIDTH ? t : 2.0f;
}

void dash() {
    if (globalTime < dashReadyAt || finishTime > 0.0f) return;
    Enemy* enemy = aimEnemy(12.0f, false);
    if (!enemy || enemy->windDashUntil > globalTime) return;
    const glm::vec3 horizontal(enemy->pos.x - player.pos.x, 0, enemy->pos.z - player.pos.z);
    if (glm::dot(horizontal, horizontal) < 0.01f) return;
    const glm::vec3 forward = glm::normalize(horizontal);
    const glm::vec3 desired = enemy->pos + forward * 1.55f;
    const glm::vec3 end = slideTo(desired);
    if (glm::distance(end, enemy->pos) > 2.0f || glm::dot(end - enemy->pos, forward) < 0.10f) return;
    dashReadyAt = globalTime + 0.24f;
    enemy->windDashUntil = globalTime + DASH_TARGET_COOLDOWN;
    dashStart = player.pos + glm::vec3(0, 0.85f, 0);
    dashEnd = end + glm::vec3(0, 0.85f, 0);
    dashTime = DASH_MOTION;
    const glm::vec3 from = player.pos;
    movePlayer(end, forward * 2.5f);
    damageEnemy(*enemy, 0.45f, forward);
    for (int i = 0; i < 5; ++i)
        spawnSparks(glm::mix(from, end, i * 0.25f) + glm::vec3(0, 0.85f, 0), wind.color, 5, 2.8f);
}

void finish() {
    if (globalTime < finishReadyAt || finishTime > 0.0f) return;
    const Enemy* enemy = aimEnemy(23.0f, true);
    if (!enemy) return;
    const glm::vec3 end = slideTo(enemy->pos - flatForward() * 1.25f + glm::vec3(0, 0.28f, 0));
    if (glm::distance(end, enemy->pos) > 2.1f) return;
    finishReadyAt = globalTime + FINISH_COOLDOWN;
    finishTime = FINISH_TIME;
    finishCenter = enemy->pos + glm::vec3(0, ENEMY_H * 0.48f, 0);
    finishCuts = 0;
    movePlayer(end, glm::vec3(0));
    spawnSparks(finishCenter, wind.color, 19, 5.5f);
}

void tickFinish(float dt) {
    if (finishTime <= 0.0f) return;
    finishTime = std::max(0.0f, finishTime - dt);
    player.vel.y = 0.0f;
    const float age = FINISH_TIME - finishTime;
    while (finishCuts < 3 && age + 0.0001f >= finishCuts * 0.10f) {
        const float damage = finishCuts == 2 ? 1.65f : 0.65f;
        ++finishCuts;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f || !airborne(enemy)) continue;
            const glm::vec3 impact = enemy.pos + glm::vec3(0, ENEMY_H * 0.48f, 0);
            const glm::vec3 offset = impact - finishCenter;
            const float length = glm::length(offset);
            if (length > 3.7f || segmentBlocked(eyePosition(), impact)) continue;
            damageEnemy(enemy, damage, length > 0.001f ? offset / length : flatForward());
            spawnSparks(impact, wind.color, 12, 4.8f);
        }
        spawnSparks(finishCenter, finishCuts == 3 ? bladeEdge.color : wind.color, 13, 6.0f);
    }
}

void clearRoom() {
    wall = WindWall{};
    storm = Whirlwind{};
    slashTime = thrustTime = finishTime = dashTime = 0.0f;
    stackExpires = 0.0f;
    stacks = finishCuts = 0;
}

void reset() {
    clearRoom();
    thrustReadyAt = wallReadyAt = finishReadyAt = dashReadyAt = 0.0f;
}

void tick(float dt) {
    wall.time = std::max(0.0f, wall.time - dt);
    slashTime = std::max(0.0f, slashTime - dt);
    thrustTime = std::max(0.0f, thrustTime - dt);
    dashTime = std::max(0.0f, dashTime - dt);
    if (globalTime >= stackExpires) stacks = 0;
    tickStorm(dt);
    tickFinish(dt);
}

void piece(const glm::mat4& pose, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(cubeMesh, pose * TRS(pos, size), material);
}

void ribbon(glm::vec3 start, glm::vec3 end, float width, const Material& material) {
    const glm::vec3 path = end - start;
    const float length = glm::length(path);
    if (length < 0.001f) return;
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), (start + end) * 0.5f) *
        orientTo(path) * glm::scale(glm::mat4(1.0f), glm::vec3(width, width * 0.35f, length));
    drawMesh(cubeMesh, model, material);
}

const Mesh& swordBlade() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        const glm::vec2 spine[] = {{-0.047f, 0.085f}, {-0.053f, 0.50f}, {-0.075f, 0.76f}};
        const glm::vec2 sharp[] = {{0.034f, 0.085f}, {0.025f, 0.50f}, {-0.011f, 0.76f}};
        const auto p = [](glm::vec2 xy, float z) { return glm::vec3(xy, z); };
        const glm::vec3 tip(-0.108f, 0.91f, 0);
        for (int i = 0; i < 2; ++i) {
            const int j = i + 1;
            pushQuad(vertices, p(spine[i], 0.016f), p(sharp[i], 0), p(sharp[j], 0), p(spine[j], 0.016f));
            pushQuad(vertices, p(spine[j], -0.016f), p(sharp[j], 0), p(sharp[i], 0), p(spine[i], -0.016f));
            pushQuad(vertices, p(spine[i], -0.016f), p(spine[i], 0.016f), p(spine[j], 0.016f), p(spine[j], -0.016f));
        }
        pushTri(vertices, p(spine[2], 0.016f), p(sharp[2], 0), tip);
        pushTri(vertices, p(sharp[2], 0), p(spine[2], -0.016f), tip);
        pushTri(vertices, p(spine[2], -0.016f), p(spine[2], 0.016f), tip);
        pushTri(vertices, p(spine[0], -0.016f), p(sharp[0], 0), p(spine[0], 0.016f));
        return uploadMesh(vertices);
    }();
    return mesh;
}

void drawWindWall() {
    if (wall.time <= 0.0f) return;
    const float fade = std::min(1.0f, wall.time / 0.35f);
    Material stream = wind;
    stream.emissive *= fade;
    stream.color *= 0.40f + 0.60f * fade;
    for (int strip = 0; strip < 12; ++strip) {
        const float x = (strip / 11.0f * 2.0f - 1.0f) * WALL_HALF_WIDTH;
        const glm::vec3 base = wall.base + wall.right * x;
        for (int step = 0; step < 5; ++step) {
            const auto point = [&](int i) {
                const float y = WALL_HEIGHT * i / 5.0f;
                const float arc = sinf(2.0f * y + strip * 0.52f + globalTime * 11.0f) * 0.17f;
                return base + glm::vec3(0, y, 0) + wall.normal * arc;
            };
            ribbon(point(step), point(step + 1), step == 0 ? 0.105f : 0.055f, stream);
        }
    }
    ribbon(wall.base - wall.right * WALL_HALF_WIDTH, wall.base + wall.right * WALL_HALF_WIDTH, 0.072f, wind);
}

void drawStorm() {
    if (storm.distance <= 0.0f) return;
    constexpr int segments = 18;
    const auto spiral = [](int i) {
        const float u = i / (float)segments;
        const float spin = 5.0f * PI * u + globalTime * 22.0f;
        const float radius = 0.37f + 0.95f * u;
        return storm.pos + glm::vec3(cosf(spin) * radius, -1.0f + 3.25f * u, sinf(spin) * radius);
    };
    for (int i = 0; i < segments; ++i) ribbon(spiral(i), spiral(i + 1), 0.15f, wind);
}

void drawWorld() {
    if (shadowPass) return;
    drawWindWall();
    drawStorm();
    if (dashTime > 0.0f) {
        const float progress = 1.0f - dashTime / DASH_MOTION;
        ribbon(glm::mix(dashStart, dashEnd, progress), dashEnd, 0.13f * (1.0f - progress), wind);
    }
    if (finishTime > 0.0f) {
        const float phase = 1.0f - finishTime / FINISH_TIME;
        for (int i = 0; i < 3; ++i) {
            const float angle = phase * 8.0f + i * PI / 3.0f;
            const glm::vec3 direction(cosf(angle), 0.26f * sinf(angle * 1.8f), sinf(angle));
            ribbon(finishCenter - direction * 2.35f, finishCenter + direction * 2.35f,
                0.12f * (1.0f - phase) + 0.045f, i == 1 ? bladeEdge : wind);
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const float slashProgress = 1.0f - slashTime / SLASH_TIME;
    const float sweep = slashTime > 0.0f ? sinf(PI * slashProgress) : 0.0f;
    const float thrust = thrustTime > 0.0f ? sinf(PI * thrustTime / 0.23f) : 0.0f;
    const float finisher = finishTime > 0.0f ? sinf(3.0f * PI * finishTime / FINISH_TIME) : 0.0f;
    const float dashSwing = dashTime > 0.0f ? sinf(PI * dashTime / DASH_MOTION) : 0.0f;
    glm::mat4 grip = glm::translate(view, glm::vec3(0.34f + bx - 0.33f * sweep - 0.11f * thrust,
        -0.31f - by - 0.04f * dashSwing, -0.66f - 0.29f * thrust - 0.1f * dashSwing));
    grip = glm::rotate(grip, 0.12f + 1.35f * sweep + 0.86f * finisher + 0.49f * dashSwing, glm::vec3(0, 0, 1));
    grip = glm::rotate(grip, -0.43f - 0.96f * thrust, glm::vec3(1, 0, 0));
    grip = glm::rotate(grip, 0.27f, glm::vec3(0, 1, 0));

    piece(grip, {0, -0.045f, 0.025f}, {0.11f, 0.13f, 0.10f}, cord);
    piece(grip, {0.064f, -0.115f, 0.14f}, {0.15f, 0.15f, 0.23f}, cord);
    piece(grip, {0, -0.045f, 0}, {0.06f, 0.23f, 0.062f}, M_DARK);
    piece(grip, {0, 0.082f, 0}, {0.20f, 0.038f, 0.09f}, bronze);
    for (float y : {-0.130f, -0.079f, -0.028f, 0.023f}) {
        glm::mat4 wrap = glm::rotate(glm::translate(grip, glm::vec3(0, y, 0)), 0.36f, glm::vec3(0, 0, 1));
        piece(wrap, {}, {0.067f, 0.019f, 0.071f}, cord);
    }
    drawMesh(swordBlade(), grip, stacks == 2 || finishTime > 0.0f ? bladeEdge : bladeSteel);
}

void drawHud(Batch2D& b, int width, int height) {
    const float scale = height / 360.0f;
    const auto print = [&](const std::string& text, int row) {
        drawText(b, width - textWidth(text, scale) - 12.0f * scale, row * scale, scale, text, glm::vec4(0.93f));
    };
    print(stacks == 2 ? "[E] WHIRLWIND READY" : "[E] THRUST " + std::to_string(stacks) + "/2", 16);
    const int wallWait = (int)ceilf(std::max(0.0f, wallReadyAt - globalTime));
    print(wallWait > 0 ? "[RMB] WALL " + std::to_string(wallWait) : "[RMB] WIND WALL", 30);
    const int finishWait = (int)ceilf(std::max(0.0f, finishReadyAt - globalTime));
    print(finishWait > 0 ? "[Q] " + std::to_string(finishWait) :
        (aimEnemy(23.0f, true) ? "[Q] FINISH READY" : "[Q] AIM AT AIRBORNE ENEMY"), 44);
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 6;
    ability.name = "YASUO";
    ability.help = "LMB SWORD   RMB WALL   E THRUST / WHIRLWIND\nQ AIR FINISHER   SHIFT TARGET DASH";
    ability.lmb = slash;
    ability.rmb = castWall;
    ability.q = finish;
    ability.e = castThrust;
    ability.shift = dash;
    ability.update = tick;
    ability.equip = clearRoom;
    ability.unequip = clearRoom;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    ability.enemyBulletBarrier = intercept;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
