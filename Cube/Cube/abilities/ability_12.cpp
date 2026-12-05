// 능력 12: 토벌봉, 합동 토벌, 풀 뽑기 회복과 폴짝 회피
// 에셋 (ABILITIES.md "능력 12 치이카와"): assets/characters/chiikawa/ 토벌봉·풀 (Meshy), assets/sounds/chiikawa/ (ElevenLabs SFX V3)
#include "ability_shapes.h"
#include "cooldown_hud.h"
#include "../special_augments.h"
#include <array>

namespace {
using namespace abilityShapes;

constexpr float ShoveReach = 14.0f;
constexpr float JabHeightPadding = 0.75f, ShoveHeightTolerance = 3.0f;
constexpr float HuntLead = 1.35f;
constexpr float AssistDuration = 8.0f;
constexpr float AssistReach = 1.65f;
constexpr std::array<float, 2> ArrivalDelay{0.22f, 0.48f};
constexpr float HealDuration = 3.0f;
const Material pink{{0.94f, 0.37f, 0.57f}, 0.35f, 27, 0.11f, PAT_PLAIN};
const Material trim{{0.36f, 0.13f, 0.24f}, 0.26f, 22, 0, PAT_PLAIN};
const Material cream{{1.0f, 0.93f, 0.86f}, 0.20f, 21, 0.12f, PAT_PLAIN};
const Material ivory{{1.0f, 0.98f, 0.94f}, 0.18f, 21, 0.16f, PAT_PLAIN};
const Material blue{{0.27f, 0.63f, 0.85f}, 0.25f, 25, 0.14f, PAT_PLAIN};
const Material amber{{0.99f, 0.76f, 0.39f}, 0.23f, 19, 0.13f, PAT_PLAIN};
const Material leaf{{0.30f, 0.78f, 0.36f}, 0.14f, 18, 0.16f, PAT_PLAIN};
const Material skin{{1.0f, 0.97f, 0.93f}, 0.16f, 20, 0.18f, PAT_PLAIN};   // 치이카와 손: 따뜻한 흰색
const Material usagiFur{{1.0f, 0.92f, 0.70f}, 0.18f, 20, 0.14f, PAT_PLAIN};   // usagi 모델 털색 (봉을 쥔 손)
const Material blush{{1.0f, 0.74f, 0.78f}, 0.16f, 20, 0.14f, PAT_PLAIN};
Model* asset(const char* name) { return loadModel("assets/characters/chiikawa/", name, true); }

struct HuntLane { glm::vec3 start{}, end{}; };
struct Companion {
    glm::vec3 feet{}, facing{};
    float attackWait = 0, attackPose = 0, gait = 0;
    int swings = 0;
};
std::array<HuntLane, 3> lanes{};
std::array<Companion, 2> companions{};
float jabReady = 0, shoveReady = 0, huntReady = 0, healReady = 0, hopReady = 0;
float jabPose = 0, shovePose = 0, huntAge = -1, harvest = 0, heal = 0, healPulse = 0;

void jab() {
    if (jabReady > 0 || harvest > 0) return;
    jabReady = 0.34f;
    jabPose = 0.22f;
    playSound("chiikawa/jab", 0.8f);
    const glm::vec3 origin = eyePosition(), aim = forwardDir();
    const glm::vec3 end = clippedEnd(origin, origin + aim * 3.0f);
    Enemy* target = nullptr;
    float best = 3.4f;
    for (auto& enemy : enemies) {
        if (!visibleEnemy(enemy, origin) ||
            !segHitsCylinder(origin, end, enemy.pos - glm::vec3(0, JabHeightPadding, 0),
                             ENEMY_R + 0.22f, ENEMY_H + 2.0f * JabHeightPadding)) continue;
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
    playSound("chiikawa/shove", 0.9f);
    const glm::vec3 aim = flatForward(), right = glm::cross(aim, glm::vec3(0, 1, 0));
    const glm::vec3 castDir = forwardDir(), castUp = glm::cross(right, castDir);
    const glm::vec3 origin = player.pos + glm::vec3(0, 1.0f, 0);
    for (float side : {-1.6f, 0.0f, 1.6f}) {
        const glm::vec3 end = clippedEnd(origin, origin + castDir * ShoveReach + right * side);
        for (float along : {0.24f, 0.48f, 0.72f, 0.96f})
            spawnSparks(glm::mix(origin, end, along), pink.color, 4, 2.1f);
    }
    for (auto& enemy : enemies) {
        const glm::vec3 center = enemyCenter(enemy), offset = center - origin;
        const float depth = glm::dot(offset, castDir);
        if (!visibleEnemy(enemy, origin) || depth < 0 || depth > ShoveReach ||
            fabsf(glm::dot(offset, right)) > 2.1f || fabsf(glm::dot(offset, castUp)) > ShoveHeightTolerance) continue;
        const glm::vec3 push = glm::normalize(aim + right * (glm::dot(offset, right) * 0.16f));
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, 0.35f, push);
        if (lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + push * specialPush(3.6f)) - center;
        spawnSparks(center, pink.color, 8, 3.1f);
    }
}

void hunt() {
    if (huntReady > 0) return;
    huntReady = specialCooldown(12.0f);
    huntAge = 0;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const glm::vec3 origin = player.pos + forward * 0.65f + glm::vec3(0, 0.95f, 0);
    for (int i = 0; i < 3; ++i) {
        const float side = float(i - 1);
        const glm::vec3 from = clippedEnd(origin, origin + side * right * 4.3f);
        lanes[i] = {from, clippedEnd(from, origin + forward * 12.0f + side * right * 0.65f)};
    }
    spawnSparks(origin, pink.color, 12, 3.0f);
    playSound("chiikawa/call", 0.8f);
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

void startAssist() {
    for (int i = 0; i < (int)companions.size(); ++i) {
        const auto& lane = lanes[i * 2];
        Companion& ally = companions[i];
        ally = {};
        ally.feet = lane.end - glm::vec3(0, 0.95f, 0);
        const float floor = groundHeightAt(ally.feet, 0.24f);
        if (fabsf(ally.feet.y - floor) < 1.5f) ally.feet.y = floor;
        const glm::vec3 path = lane.end - lane.start;
        ally.facing = glm::length(path) > 0.01f ? glm::normalize(path) : flatForward();
        ally.attackWait = 0.28f + i * 0.12f;
    }
}

const Enemy* fightNearby(Companion& ally, float dt, const Material& color, const Enemy* reserved = nullptr) {
    ally.attackWait = std::max(0.0f, ally.attackWait - dt);
    ally.attackPose = std::max(0.0f, ally.attackPose - dt);
    const glm::vec3 origin = ally.feet + glm::vec3(0, 0.85f, 0);
    Enemy* target = nullptr;
    float nearest = 15.0f, fallbackDistance = 15.0f;
    Enemy* fallback = nullptr;
    for (auto& enemy : enemies) {
        const glm::vec3 delta = enemyCenter(enemy) - origin;
        const float dist = glm::length(glm::vec2(delta.x, delta.z));
        if (fabsf(delta.y) > 1.35f || dist >= 15.0f || !visibleEnemy(enemy, origin)) continue;
        if (&enemy == reserved) { fallback = &enemy; fallbackDistance = dist; continue; }
        if (dist < nearest) {
            nearest = dist;
            target = &enemy;
        }
    }
    if (!target) { target = fallback; nearest = fallbackDistance; }
    if (!target) return nullptr;
    const glm::vec3 delta = target->pos - ally.feet;
    if (nearest > 0.01f) ally.facing = glm::normalize(glm::vec3(delta.x, 0, delta.z));
    if (nearest > AssistReach) {
        const float step = std::min(nearest - AssistReach + 0.02f, dt * 5.0f);
        const glm::vec3 next = clippedEnd(origin, origin + ally.facing * (step + 0.23f));
        const float travel = glm::clamp(glm::distance(origin, next) - 0.23f, 0.0f, step);
        glm::vec3 feet = ally.feet + ally.facing * travel;
        const float floor = groundHeightAt(feet, 0.24f);
        if (fabsf(feet.y - floor) <= 0.70f) {
            feet.y = floor;
            ally.feet = feet;
            ally.gait += travel * 8.0f;
        }
        return target;
    }
    if (ally.attackWait > 0) return target;
    ally.attackWait = 0.82f;
    ally.attackPose = 0.32f;
    playSoundAt("chiikawa/ally_hit", enemyCenter(*target), 0.7f);
    if (ally.swings++ % 2 == 0) playSoundAt(&color == &blue ? "chiikawa/hachi" : "chiikawa/ura", origin, 0.8f);   // 목소리는 두 번에 한 번
    spawnSparks(enemyCenter(*target), color.color, 8, 2.6f);
    damageEnemy(*target, 0.58f, ally.facing);
    return target;
}

void tickHunt(float dt) {
    if (huntAge < 0) return;
    const float prev = huntAge;
    huntAge += dt;
    for (int i = 0; i < (int)ArrivalDelay.size(); ++i) {
        if (prev < ArrivalDelay[i] && huntAge >= ArrivalDelay[i]) {
            spawnSparks(lanes[i * 2].start, i == 0 ? blue.color : amber.color, 12, 2.0f);
            playSoundAt("chiikawa/arrive", lanes[i * 2].start, 0.8f);
            playSoundAt(i == 0 ? "chiikawa/hachi" : "chiikawa/yaha", lanes[i * 2].start, 0.8f);
        }
    }
    if (huntAge < HuntLead) return;
    if (prev < HuntLead) {
        huntHit();
        startAssist();
    }
    if (huntAge >= HuntLead + specialDuration(AssistDuration)) {
        huntAge = -1;
        return;
    }
    const float assistDt = huntAge - std::max(HuntLead, prev);
    const Enemy* firstTarget = fightNearby(companions[0], assistDt, blue);
    fightNearby(companions[1], assistDt, amber, firstTarget);
}

void startHarvest() {
    if (healReady > 0 || !player.onGround || player.hp >= stats.maxHp) return;
    healReady = specialCooldown(12.0f);
    harvest = 0.55f;
    playSound("chiikawa/pluck", 0.9f);
}

void hop() {
    if (hopReady > 0 || !player.onGround) return;
    const glm::vec3 forward = flatForward(), right = glm::cross(forward, glm::vec3(0, 1, 0));
    const auto key = [](int code) { return glfwGetKey(gWindow, code) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 wish = forward * (key(GLFW_KEY_W) - key(GLFW_KEY_S)) + right * (key(GLFW_KEY_D) - key(GLFW_KEY_A));
    const glm::vec3 direction = glm::length(wish) > 0.01f ? glm::normalize(wish) : -forward;
    player.vel = direction * specialTravel(9.0f) + glm::vec3(0, 4.9f, 0);
    player.onGround = false;
    hopReady = specialCooldown(2.1f);
    playSound("chiikawa/hop", 0.8f);
    spawnSparks(player.pos + glm::vec3(0, 0.12f, 0), cream.color, 12, 2.2f);
}

void clearRoom() {
    jabPose = shovePose = harvest = heal = healPulse = 0;
    huntAge = -1;
}
void reset() {
    clearRoom();
    jabReady = shoveReady = huntReady = healReady = hopReady = 0;
}

void tick(float dt) {
    for (float* timer : {&jabReady, &shoveReady, &huntReady, &healReady, &hopReady, &jabPose, &shovePose})
        *timer = std::max(0.0f, *timer - dt);
    tickHunt(dt);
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
        if (heal <= 0) playSound("chiikawa/heal", 0.7f);
        if (heal <= 0) player.hp = std::max(player.hp, std::min(stats.maxHp, player.hp + 1));
    }
}

void tooth(const glm::mat4& model, glm::vec3 root, glm::vec3 tip) {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int sides = 10;
        const auto rim = [](int i, float radius, float z) {
            const float angle = 2.0f * PI * i / sides;
            return glm::vec3(cosf(angle) * radius, sinf(angle) * radius, z);
        };
        const glm::vec3 end(0, 0, 1);
        for (int i = 0; i < sides; ++i) {
            const auto a = rim(i, 0.40f, 0.0f), b = rim(i + 1, 0.40f, 0.0f);
            const auto c = rim(i, 0.23f, 0.70f), d = rim(i + 1, 0.23f, 0.70f);
            pushQuad(vertices, a, b, d, c);
            const glm::vec3 normal = glm::normalize(glm::cross(d - c, end - c));
            for (glm::vec3 point : {c, d, end}) pushVert(vertices, point, normal);
        }
        return uploadMesh(vertices);
    }();
    const glm::vec3 axis = tip - root;
    drawMesh(mesh, glm::translate(model, root) * orientTo(axis) *
        glm::scale(glm::mat4(1), {0.065f, 0.065f, glm::length(axis)}), ivory);
}

void pole(const glm::mat4& model, const Material& color) {
    rod(model, {-0.50f, 0, 0}, {0.43f, 0, 0}, 0.064f, color);
    rod(model, {-0.51f, 0, 0}, {-0.33f, 0, 0}, 0.066f, ivory);
    oval(model, {-0.51f, 0, 0}, glm::vec3(0.066f), ivory);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 inner(0.48f, side * 0.095f, 0), outer(0.58f, side * 0.15f, 0);
        const glm::vec3 tip(0.73f, side * 0.169f, 0), hook(0.77f, side * 0.194f, 0);
        rod(model, {0.40f, 0, 0}, inner, 0.074f, color);
        rod(model, inner, outer, 0.074f, color);
        rod(model, outer, tip, 0.068f, color);
        rod(model, tip, hook, 0.057f, color);
        for (glm::vec3 joint : {inner, outer, tip, hook})
            oval(model, joint, glm::vec3(joint == hook ? 0.057f : 0.073f), color);
        for (float t : {0.08f, 0.36f, 0.64f, 0.91f}) {
            const glm::vec3 root = glm::mix(outer, tip, t);
            for (float edge : {-1.0f, 1.0f}) {
                const glm::vec3 direction(0.015f, side * edge * 0.068f, 0.004f);
                tooth(model, root + direction * 0.35f, root + direction);
            }
        }
    }
}

// 원작처럼 손가락 없는 동그란 손: 짧고 통통한 팔 끝에 둥근 주먹, 안쪽에 엄지 혹 하나, 손바닥에 옅은 분홍
void palm(const glm::mat4& model, glm::vec3 grip, glm::vec3 arm) {
    const glm::vec3 delta = grip - arm;
    const glm::mat4 sleeve = glm::translate(model, glm::mix(arm, grip, 0.40f)) * orientTo(delta);
    oval(sleeve, glm::vec3(0), {0.17f, 0.15f, glm::length(delta) + 0.10f}, skin);
    const glm::mat4 fist = glm::translate(model, grip) * orientTo(delta);
    oval(fist, glm::vec3(0), {0.16f, 0.15f, 0.15f}, skin);
    oval(fist, {0, 0.06f, 0.015f}, {0.07f, 0.06f, 0.075f}, skin);          // orientTo 의 y 는 위쪽: 엄지 혹은 위, 분홍 바닥은 아래
    oval(fist, {0, -0.055f, 0.0f}, {0.08f, 0.04f, 0.08f}, blush);
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const float thrust = sinf(PI * jabPose / 0.22f), push = sinf(PI * shovePose / 0.36f);
    if (harvest > 0) {
        const float pull = sinf(PI * harvest / 0.55f);
        const glm::vec3 center(bx, -0.44f + by + pull * 0.19f, -0.57f);
        for (float side : {-1.0f, 1.0f})
            palm(invView, center + glm::vec3(side * 0.07f, 0, 0), glm::vec3(side * 0.39f, -0.65f, -0.27f));
        // 풀 한 포기 (Meshy): 흙덩이가 두 손 사이, 잎이 위로. 뽑을수록 살짝 흔들린다
        drawModel(asset("grass"), glm::translate(invView, center + glm::vec3(0, 0.11f, -0.02f)) *
            glm::rotate(glm::mat4(1), pull * 0.25f, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1), glm::vec3(0.30f)), modelMaterial());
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
    // 토벌봉 (Meshy): 메쉬는 +Z 끝이 흰 손잡이, -Z 끝이 갈래, 갈래는 X 로 벌어진다 → 코드 공간(손잡이 -X, 갈래 +X, 갈래는 Y)
    static const glm::mat4 poleFit = glm::translate(glm::mat4(1), {0.13f, 0, 0}) *
        glm::mat4(glm::vec4(0, 1, 0, 0), glm::vec4(0, 0, -1, 0), glm::vec4(-1, 0, 0, 0), glm::vec4(0, 0, 0, 1)) *
        glm::scale(glm::mat4(1), glm::vec3(1.28f));
    if (Model* m = asset("pole")) drawModel(m, model * poleFit, modelMaterial(glm::vec3(1.35f)));   // Meshy 색이 1인칭 조명에서 탁해 밝힌다
    else pole(model, pink);
    for (float side : {-1.0f, 1.0f}) {
        const glm::vec3 arm(invView * glm::vec4(side * 0.43f, -0.57f, -0.46f, 1));
        const glm::vec3 holding(model * glm::vec4(0.24f * side, -0.015f, 0.016f, 1));
        palm(glm::mat4(1), holding, arm);
    }
}

void drawWorld() {
    if (huntAge < 0) return;
    for (int i = 0; i < (int)companions.size(); ++i) {
        if (huntAge < ArrivalDelay[i]) continue;
        const auto& lane = lanes[i * 2];
        const Companion& ally = companions[i];
        const glm::vec3 path = lane.end - lane.start;
        const float progress = glm::smoothstep(ArrivalDelay[i], HuntLead, huntAge);
        const bool arriving = huntAge < HuntLead;
        const float attack = arriving ? glm::smoothstep(0.55f, 1.0f, progress) : sinf(PI * ally.attackPose / 0.32f);
        const float scale = glm::smoothstep(ArrivalDelay[i], ArrivalDelay[i] + 0.30f, huntAge) *
            (1.0f - glm::smoothstep(HuntLead + specialDuration(AssistDuration) - 0.24f, HuntLead + specialDuration(AssistDuration), huntAge));
        const glm::vec3 feet = arriving ? glm::mix(lane.start, lane.end, progress) - glm::vec3(0, 0.95f, 0) : ally.feet;
        const glm::vec3 heading = arriving ? path : ally.facing;
        const float gait = arriving ? progress * 22.0f : ally.gait;
        const glm::mat4 body = glm::translate(glm::mat4(1), feet + glm::vec3(0, (0.80f + 0.07f * fabsf(sinf(gait))) * scale, 0)) *
            glm::rotate(glm::mat4(1), atan2f(heading.x, heading.z), glm::vec3(0, 1, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(std::max(0.01f, scale)));
        const Material& color = i == 0 ? blue : amber;
        const Material& coat = i == 0 ? cream : usagiFur;
        // 하치와레·우사기: 사용자가 준 원작 피규어 사진으로 만든 전신 (Meshy, 머리·귀·얼굴·팔다리가 한 덩어리, 얼굴 +Z, 키 1).
        // 발이 -0.80 에 닿고 머리 폭이 같아지게: 하치와레 1.15 배, 우사기(귀가 길어 머리가 작다) 1.45 배
        Model* shell = asset(i == 0 ? "hachi" : "usagi");
        const float fit = i == 0 ? 1.15f : 1.45f;
        if (shell) drawModel(shell, glm::translate(body, {0, -0.80f + 0.5f * fit, 0}) * glm::scale(glm::mat4(1), glm::vec3(fit)), modelMaterial());
        else {
            oval(body, {0, -0.32f, 0}, {0.78f, 0.65f, 0.54f}, coat);
            oval(body, {0, 0.04f, 0}, {0.85f, 0.72f, 0.63f}, coat);
            if (i == 0) oval(body, {0, 0.23f, 0}, {0.73f, 0.33f, 0.62f}, blue);
        }
        const bool wholeModel = shell != nullptr;
        for (float side : {-1.0f, 1.0f}) {
            if (!wholeModel) {
                oval(body, {side * 0.24f, i == 0 ? 0.35f : 0.51f, 0}, {0.20f, i == 0 ? 0.25f : 0.52f, 0.17f}, color);
                oval(body, {side * 0.25f, -0.68f, side * sinf(gait) * 0.11f}, {0.19f, 0.20f, 0.27f}, coat);
            }
            if (!shell) oval(body, {side * 0.15f, 0.06f, 0.30f}, {0.07f, 0.096f, 0.045f}, trim);
            oval(body, {side * 0.29f, -0.26f, 0.41f + attack * 0.33f}, {0.15f, 0.16f, 0.19f}, coat);   // 봉을 쥔 손
        }
        const glm::mat4 weapon = glm::translate(body, {0, -0.25f, 0.41f + attack * 0.33f}) *
            glm::rotate(glm::mat4(1), -attack * 0.84f, glm::vec3(0, 1, 0));
        pole(weapon, color);
    }
}

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 420.0f;
    drawCooldownRow(b, w, ui, 30, "[RMB] SHOVE", shoveReady);
    drawCooldownRow(b, w, ui, 44, "[Q] GROUP HUNT", huntReady);
    drawCooldownRow(b, w, ui, 58, "[E] HARVEST", healReady);
    drawCooldownRow(b, w, ui, 72, "[SHIFT] HOP", hopReady, player.onGround ? " READY" : " LAND FIRST");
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
    const bool solidFloor = faceSolid[3];
    faceSolid[3] = true;
    player = Player{};
    player.onGround = true;
    player.hp = stats.maxHp;
    debugGiveItem(11);
    check(std::find(std::begin(invSlots), std::end(invSlots), 11) != std::end(invSlots), "eight-slot debug grant");
    equipItem(11);
    testFrame("shot_ability_12_hand.ppm");
    testTarget({0, 0, -2.0f}, 2.0f);
    testTarget({1.6f, 0, -2.7f}, 2.0f);
    testTarget({0, 0, -13.8f}, 2.0f);
    testTarget({0, 0, -14.2f}, 2.0f);
    testTarget({-1.8f, 0, -10.0f}, 2.0f);
    boxes.push_back({{-1.55f, 1.0f, -8.5f}, {0.9f, 2.0f, 1.0f}, M_CRATE, true});
    abilityKey(AK_LMB, true);
    check(enemies[0].hp < 2.0f && enemies[1].hp == 2.0f, "quick jab");
    abilityKey(AK_RMB, true);
    check(enemies[0].pos.z < -4.0f && enemies[1].pos.z < -4.5f && enemies[2].pos.z < -15.0f &&
        enemies[3].hp == 2.0f && enemies[4].hp == 2.0f, "fourteen meter shove stops at walls and range limit");
    enemies.clear();
    boxes.clear();
    abilityUpdate(2.61f);
    testTarget({0, 2.0f, -2.0f});
    testTarget({0, 2.3f, -6.0f});
    abilityKey(AK_LMB, true);
    abilityKey(AK_RMB, true);
    check(enemies[0].hp < 9.0f && enemies[1].hp < 10.0f, "jab and shove hit enemies above the player in range");
    enemies.clear();
    boxes.clear();
    testTarget({-2.8f, 0, -4.5f}); testTarget({0, 0, -7.0f}); testTarget({2.8f, 0, -4.5f});
    testTarget({0, 4, -5.0f});
    abilityKey(AK_Q, true);
    abilityUpdate(0.34f);
    const bool staged = huntAge >= ArrivalDelay[0] && huntAge < ArrivalDelay[1] && enemies[1].hp == 10.0f;
    abilityUpdate(0.68f);
    testFrame("shot_ability_12_hunt.ppm");
    abilityUpdate(0.34f);
    check(staged && enemies[0].hp < 10 && fabsf(enemies[1].hp - 8.15f) < 0.001f && enemies[2].hp < 10 &&
        enemies[3].hp == 10, "three converging lanes and one hit per enemy");
    enemies.clear();
    const glm::vec3 leftStart = companions[0].feet, rightStart = companions[1].feet;
    testTarget(leftStart + glm::vec3(-3.0f, 0, 0));
    testTarget(rightStart + glm::vec3(3.0f, 0, 0));
    for (int i = 0; i < 15; ++i) abilityUpdate(0.1f);
    check(companions[0].feet.x < leftStart.x - 1.0f && companions[1].feet.x > rightStart.x + 1.0f &&
        enemies[0].hp < 9.4f && enemies[1].hp < 9.4f, "both companions chase and strike more than once");
    testFrame("shot_ability_12_assist.ppm");
    abilityUpdate(HuntLead + specialDuration(AssistDuration) - huntAge - 0.08f);
    const bool stillHere = huntAge >= HuntLead;
    abilityUpdate(0.09f);
    const float remainingHp = enemies[0].hp;
    abilityUpdate(0.85f);
    check(stillHere && huntAge < 0.0f && enemies[0].hp == remainingHp, "companions leave after eight seconds of combat");
    player.hp = stats.maxHp - 1;
    abilityKey(AK_E, true);
    abilityUpdate(0.8f);
    const bool pending = player.hp == stats.maxHp - 1 && heal > 0;
    abilityUpdate(2.8f);
    check(pending && player.hp == stats.maxHp, "harvest regenerates one health");
    abilityKey(AK_SHIFT, true);
    check(player.vel.z > 8.0f && player.vel.y > 0 && !player.onGround, "default backward hop");
    revertTransform();
    faceSolid[3] = solidFloor;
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
