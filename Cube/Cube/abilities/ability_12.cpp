// 능력 12: 토벌봉, 합동 토벌, 풀 뽑기 회복과 폴짝 회피
#include "ability_shapes.h"
#include <array>

namespace {
using namespace abilityShapes;

constexpr float HuntDuration = 0.48f;
constexpr float HealDuration = 3.0f;
const Material pink{{0.94f, 0.37f, 0.57f}, 0.35f, 27, 0.11f, PAT_PLAIN};
const Material trim{{0.36f, 0.13f, 0.24f}, 0.26f, 22, 0, PAT_PLAIN};
const Material cream{{1.0f, 0.93f, 0.86f}, 0.20f, 21, 0.12f, PAT_PLAIN};
const Material blue{{0.27f, 0.63f, 0.85f}, 0.25f, 25, 0.14f, PAT_PLAIN};
const Material amber{{0.99f, 0.76f, 0.39f}, 0.23f, 19, 0.13f, PAT_PLAIN};
const Material leaf{{0.30f, 0.78f, 0.36f}, 0.14f, 18, 0.16f, PAT_PLAIN};

struct HuntLane { glm::vec3 start{}, end{}; };
std::array<HuntLane, 3> lanes{};
float jabReady = 0, shoveReady = 0, huntReady = 0, healReady = 0, hopReady = 0;
float jabPose = 0, shovePose = 0, huntTime = 0, harvest = 0, heal = 0, healPulse = 0;

void jab() {
    if (jabReady > 0 || harvest > 0) return;
    jabReady = 0.34f;
    jabPose = 0.22f;
    const glm::vec3 origin = eyePosition(), aim = forwardDir();
    const glm::vec3 end = clippedEnd(origin, origin + aim * 3.0f);
    Enemy* target = nullptr;
    float best = 3.4f;
    for (auto& enemy : enemies) {
        if (!visibleEnemy(enemy, origin) ||
            !segHitsCylinder(origin, end, enemy.pos, ENEMY_R + 0.22f, ENEMY_H + 0.15f)) continue;
        const float distance = glm::distance(origin, enemyCenter(enemy));
        if (distance < best) { target = &enemy; best = distance; }
    }
    if (target) {
        spawnSparks(enemyCenter(*target), pink.color, 8, 2.8f);
        damageEnemy(*target, 0.72f, aim);
    }
}

void shove() {
    if (shoveReady > 0 || harvest > 0) return;
    shoveReady = 2.6f;
    shovePose = 0.36f;
    const glm::vec3 aim = flatForward(), right = glm::cross(aim, glm::vec3(0, 1, 0));
    const glm::vec3 origin = player.pos + glm::vec3(0, 1.0f, 0);
    for (auto& enemy : enemies) {
        const glm::vec3 center = enemyCenter(enemy), offset = center - origin;
        const float depth = glm::dot(offset, aim);
        if (!visibleEnemy(enemy, origin) || depth < 0 || depth > 4.4f ||
            fabsf(glm::dot(offset, right)) > 2.1f || fabsf(offset.y) > 1.45f) continue;
        const glm::vec3 push = glm::normalize(aim + right * (glm::dot(offset, right) * 0.16f));
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, 0.35f, push);
        if (lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + push * 2.4f) - center;
        spawnSparks(center, pink.color, 8, 3.1f);
    }
}

void hunt() {
    if (huntReady > 0) return;
    huntReady = 12.0f;
    huntTime = HuntDuration;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const glm::vec3 origin = player.pos + forward * 0.65f + glm::vec3(0, 0.95f, 0);
    for (int i = 0; i < 3; ++i) {
        const float side = float(i - 1);
        const glm::vec3 from = clippedEnd(origin, origin + side * right * 4.3f);
        lanes[i] = {from, clippedEnd(from, origin + forward * 12.0f + side * right * 0.65f)};
        spawnSparks(from, i == 0 ? blue.color : i == 2 ? amber.color : pink.color, 12, 3.0f);
    }
}

void huntHit() {
    for (auto& enemy : enemies) {
        for (const HuntLane& lane : lanes) {
            const glm::vec3 path = lane.end - lane.start;
            if (glm::dot(path, path) < 0.01f || !visibleEnemy(enemy, lane.start) ||
                !segHitsCylinder(lane.start, lane.end, enemy.pos, ENEMY_R + 1.6f, ENEMY_H + 0.15f)) continue;
            damageEnemy(enemy, 1.85f, glm::normalize(path));
            spawnSparks(enemyCenter(enemy), pink.color, 14, 4.0f);
            break;
        }
    }
}

void startHarvest() {
    if (healReady > 0 || !player.onGround || player.hp >= stats.maxHp) return;
    healReady = 12.0f;
    harvest = 0.55f;
}

void hop() {
    if (hopReady > 0 || !player.onGround) return;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const auto key = [](int code) { return glfwGetKey(gWindow, code) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 wish = forward * (key(GLFW_KEY_W) - key(GLFW_KEY_S)) + right * (key(GLFW_KEY_D) - key(GLFW_KEY_A));
    const glm::vec3 direction = glm::length(wish) > 0.01f ? glm::normalize(wish) : -forward;
    player.vel = direction * 9.0f + glm::vec3(0, 4.9f, 0);
    player.onGround = false;
    hopReady = 3.0f;
    spawnSparks(player.pos + glm::vec3(0, 0.12f, 0), cream.color, 12, 2.2f);
}

void clearRoom() { jabPose = shovePose = huntTime = harvest = heal = healPulse = 0; }
void reset() {
    clearRoom();
    jabReady = shoveReady = huntReady = healReady = hopReady = 0;
}

void tick(float dt) {
    for (float* timer : {&jabReady, &shoveReady, &huntReady, &healReady, &hopReady, &jabPose, &shovePose})
        *timer = std::max(0.0f, *timer - dt);
    if (huntTime > 0) {
        huntTime -= dt;
        if (huntTime <= 0) huntHit();
    }
    if (harvest > 0) {
        const float elapsed = std::min(dt, harvest);
        harvest -= elapsed;
        if (harvest <= 0) {
            heal = HealDuration;
            spawnSparks(player.pos + glm::vec3(0, 0.6f, 0), leaf.color, 15, 2.4f);
        }
        dt -= elapsed;
    }
    if (heal > 0) {
        heal -= dt;
        healPulse -= dt;
        if (healPulse <= 0) {
            healPulse = 0.26f;
            spawnSparks(player.pos + glm::vec3(0, 0.5f, 0), leaf.color, 4, 1.0f);
        }
        if (heal <= 0) player.hp = std::max(player.hp, std::min(stats.maxHp, player.hp + 1));
    }
}

void pole(const glm::mat4& model, const Material& color) {
    rod(model, {-0.46f, 0, 0}, {0.41f, 0, 0}, 0.064f, trim);
    rod(model, {-0.44f, 0, 0}, {0.42f, 0, 0}, 0.051f, color);
    rod(model, {-0.34f, 0, 0}, {-0.17f, 0, 0}, 0.060f, cream);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 inner(0.49f, side * 0.085f, 0), outer(0.59f, side * 0.133f, 0);
        const glm::vec3 tip(0.71f, side * 0.14f, 0);
        rod(model, {0.40f, 0, 0}, inner, 0.057f, color);
        rod(model, inner, outer, 0.057f, color);
        rod(model, outer, tip, 0.047f, color);
        oval(model, inner, glm::vec3(0.054f), color);
        oval(model, outer, glm::vec3(0.052f), color);
        oval(model, tip, glm::vec3(0.043f), color);
    }
}

void palm(const glm::mat4& model, glm::vec3 grip, glm::vec3 arm) {
    const glm::vec3 delta = grip - arm;
    const glm::mat4 sleeve = glm::translate(model, glm::mix(arm, grip, 0.44f)) * orientTo(delta);
    oval(sleeve, glm::vec3(0), {0.19f, 0.16f, glm::length(delta) + 0.08f}, cream);
    oval(model, grip, {0.14f, 0.15f, 0.15f}, cream);
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const float thrust = sinf(PI * jabPose / 0.22f), push = sinf(PI * shovePose / 0.36f);
    if (harvest > 0) {
        const float pull = sinf(PI * harvest / 0.55f);
        const glm::vec3 center(bx, -0.44f + by + pull * 0.19f, -0.57f);
        for (float side : {-1.0f, 1.0f})
            palm(invView, center + glm::vec3(side * 0.07f, 0, 0), glm::vec3(side * 0.39f, -0.65f, -0.27f));
        for (int i = -2; i <= 2; ++i)
            rod(invView, center, center + glm::vec3(0.043f * i, 0.22f - 0.026f * abs(i), -0.03f), 0.023f, leaf);
        return;
    }
    if (heal > HealDuration - 0.38f) {
        const glm::vec3 pouch(bx + 0.25f, by - 0.40f, -0.66f);
        palm(invView, pouch + glm::vec3(0.11f, -0.06f, 0), {0.48f, -0.55f, -0.36f});
        oval(invView, pouch, {0.24f, 0.23f, 0.18f}, amber);
        oval(invView, pouch + glm::vec3(0, 0.10f, 0), {0.14f, 0.05f, 0.10f}, trim);
        return;
    }
    const glm::mat4 model = glm::translate(invView, {bx + 0.10f, by - 0.38f + push * 0.08f,
        -0.84f - thrust * 0.34f - push * 0.22f}) * glm::rotate(glm::mat4(1),
        0.40f + thrust * 1.04f - push * 0.38f, glm::vec3(0, 1, 0));
    pole(model, pink);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 arm(invView * glm::vec4(side * 0.43f, -0.57f, -0.46f, 1));
        const glm::vec3 holding(model * glm::vec4(0.24f * side, -0.015f, 0.016f, 1));
        palm(glm::mat4(1), holding, arm);
    }
}

void drawWorld() {
    if (huntTime <= 0) return;
    const float progress = 1.0f - huntTime / HuntDuration;
    for (int i : {0, 2}) {
        const auto& lane = lanes[i];
        const glm::vec3 path = lane.end - lane.start;
        if (glm::length(path) < 0.01f) continue;
        const glm::vec3 p = glm::mix(lane.start, lane.end, progress);
        const glm::mat4 body = glm::translate(glm::mat4(1), p + glm::vec3(0, sinf(progress * PI * 3) * 0.10f, 0)) *
            glm::rotate(glm::mat4(1), atan2f(path.x, path.z), glm::vec3(0, 1, 0));
        const Material& color = i == 0 ? blue : amber;
        oval(body, {0, -0.32f, 0}, {0.71f, 0.67f, 0.50f}, i == 0 ? cream : color);
        oval(body, {0, 0.05f, 0}, {0.78f, 0.71f, 0.58f}, i == 0 ? cream : color);
        for (float side : {-1.0f, 1.0f}) {
            oval(body, {side * 0.24f, i == 0 ? 0.35f : 0.51f, 0},
                {0.20f, i == 0 ? 0.25f : 0.52f, 0.17f}, color);
            oval(body, {side * 0.15f, 0.08f, 0.27f}, {0.07f, 0.096f, 0.045f}, trim);
        }
        pole(glm::translate(body, {0, -0.23f, 0.38f}), color);
    }
}

void drawHud(Batch2D& b, int w, int h) {
    if (heal <= 0) return;
    const float left = w * 0.5f - 56, y = h * 0.35f;
    b.rect(left, y, 112, 4, glm::vec4(0.12f, 0.23f, 0.13f, 0.75f));
    b.rect(left, y, 112 * (1.0f - heal / HealDuration), 4, glm::vec4(0.46f, 0.95f, 0.51f, 0.90f));
}

void test() {
    const auto check = [](bool ok, const char* name) {
        std::cout << "[test] chiikawa " << name << (ok ? " ok\n" : " FAIL\n");
    };
    reset();
    boxes.clear(); enemies.clear(); bullets.clear();
    player = Player{};
    player.onGround = true;
    player.hp = stats.maxHp;
    debugGiveItem(11);
    check(std::find(std::begin(invSlots), std::end(invSlots), 11) != std::end(invSlots), "eight-slot debug grant");
    equipItem(11);
    testFrame("shot_ability_12_hand.ppm");
    testTarget({0, 0, -2.0f}, 2.0f);
    testTarget({1.6f, 0, -2.7f}, 2.0f);
    abilityKey(AK_LMB, true);
    check(enemies[0].hp < 2.0f && enemies[1].hp == 2.0f, "quick jab");
    abilityKey(AK_RMB, true);
    check(enemies[0].pos.z < -4.0f && enemies[1].pos.z < -4.5f, "shove multiple enemies");
    enemies.clear();
    testTarget({-2.8f, 0, -4.5f}); testTarget({0, 0, -7.0f}); testTarget({2.8f, 0, -4.5f});
    testTarget({0, 4, -5.0f});
    abilityKey(AK_Q, true);
    abilityUpdate(0.35f);
    testFrame("shot_ability_12_hunt.ppm");
    abilityUpdate(0.14f);
    check(enemies[0].hp < 10 && fabsf(enemies[1].hp - 8.15f) < 0.001f && enemies[2].hp < 10 &&
        enemies[3].hp == 10, "three converging lanes and one hit per enemy");
    player.hp = stats.maxHp - 1;
    abilityKey(AK_E, true);
    abilityUpdate(0.8f);
    const bool pending = player.hp == stats.maxHp - 1 && heal > 0;
    abilityUpdate(2.8f);
    check(pending && player.hp == stats.maxHp, "harvest regenerates one health");
    abilityKey(AK_SHIFT, true);
    check(player.vel.z > 8.0f && player.vel.y > 0 && !player.onGround, "default backward hop");
    revertTransform();
}

} // namespace

REGISTER_ABILITY([] {
    AbilityDef d;
    d.id = 12;
    d.name = "CHIIKAWA";
    d.help = "LMB JAB  RMB SHOVE  Q GROUP HUNT\nE HARVEST  SHIFT HOP";
    d.ready = true;
    d.lmb = jab; d.rmb = shove; d.q = hunt; d.e = startHarvest; d.shift = hop;
    d.update = tick; d.reset = reset; d.unequip = clearRoom; d.enterRoom = clearRoom;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.test = test;
    return d;
}());
