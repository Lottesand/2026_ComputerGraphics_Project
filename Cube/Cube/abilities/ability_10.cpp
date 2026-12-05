#include "cube.h"
#include "../special_augments.h"

namespace {
constexpr float CHARGE_TIME = 0.32f;
constexpr float FLIGHT_TIME = 6.0f;
constexpr float STAG_SPEED = 32.0f;
constexpr float STAG_WAVE_RADIUS = 4.0f;
constexpr float STAG_WAVE_TIME = 0.46f;
constexpr float PRECISION_TRACE_TIME = 0.26f;
constexpr float STAG_DURATION = 3.6f;
constexpr float STAG_FADE_TIME = 0.65f;
constexpr float GUARD_TIME = 7.0f;
constexpr float GUARD_RADIUS = 15.0f;
constexpr float PRECISION_RANGE = 105.0f;

const Material oak{{0.30f, 0.126f, 0.067f}, 0.22f, 32.0f, 0.0f, PAT_BRUSHED};
const Material bark{{0.15f, 0.077f, 0.05f}, 0.10f, 20.0f, 0.0f, PAT_BRUSHED};
const Material sleeve{{0.065f, 0.075f, 0.099f}, 0.15f, 20.0f, 0.0f, PAT_PLAIN};
const Material skin{{0.66f, 0.40f, 0.28f}, 0.20f, 24.0f, 0.0f, PAT_PLAIN};
const Material red{{1.0f, 0.22f, 0.095f}, 0.0f, 8.0f, 2.3f, PAT_PLAIN};
const Material silver{{0.71f, 0.90f, 1.0f}, 0.10f, 16.0f, 2.1f, PAT_PLAIN};
const Material blue{{0.20f, 0.58f, 1.0f}, 0.0f, 8.0f, 1.1f, PAT_PLAIN};

struct Bolt {
    glm::vec3 pos, direction;
    float remaining;
    float damage = 0.6f;
};
std::vector<Bolt> bolts;
struct StagWave { glm::vec3 center; float time; };
std::vector<StagWave> stagWaves;
bool charging = false, stagBlocked = true;
unsigned stagSerial = 0;
float charge = 0.0f, kick = 0.0f;
float flight = 0.0f, descent = 0.0f, guard = 0.0f;
float trace = 0.0f, stagTime = 0.0f, stagTravel = 0.0f, stagDuration = STAG_DURATION;
float shotReady = 0.0f, precisionReady = 0.0f, stagReady = 0.0f, guardReady = 0.0f, flightReady = 0.0f;
glm::vec3 traceStart{}, traceEnd{}, stagStart{}, stagDir{};

glm::vec3 muzzle() {
    const glm::vec3 right(cosf(player.yaw), 0, sinf(player.yaw));
    return eyePosition() + right * 0.23f - glm::vec3(0, 0.18f, 0) + forwardDir() * 0.46f;
}

glm::vec3 clipToWall(glm::vec3 from, glm::vec3 to) {
    float t;
    return segmentBlocked(from, to, &t) ? glm::mix(from, to, t) : to;
}

Enemy* firstHit(glm::vec3 from, glm::vec3 to) {
    Enemy* result = nullptr;
    float nearest = 1.0f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(from, glm::mix(from, to, nearest), enemy.pos, ENEMY_R + 0.07f, ENEMY_H)) continue;
        float low = 0.0f, high = nearest;
        for (int i = 0; i < 10; ++i) {
            const float mid = (low + high) * 0.5f;
            if (segHitsCylinder(from, glm::mix(from, to, mid), enemy.pos, ENEMY_R + 0.07f, ENEMY_H)) high = mid;
            else low = mid;
        }
        nearest = high;
        result = &enemy;
    }
    return result;
}

void stupefy() {
    if (charging || globalTime < shotReady) return;
    shotReady = globalTime + 0.23f;
    kick = 0.15f;
    const glm::vec3 eye = eyePosition(), direction = forwardDir();
    const glm::vec3 start = clipToWall(eye, muzzle());
    const glm::vec3 aim = clipToWall(eye, eye + direction * 55.0f);
    const glm::vec3 travel = aim - start;
    if (glm::dot(travel, direction) > 0.01f) {
        const glm::vec3 shot = glm::normalize(travel);
        bolts.push_back({start, shot, 55.0f});
        if (hasSpecialAugment(SpecialAugment::TwinShot))
            bolts.push_back({start, twinShotDirection(shot), 55.0f, 0.3f});
    }
}

void beginPrecision() {
    if (globalTime < precisionReady || charging) return;
    charging = true;
    charge = 0.0f;
}

void releaseSpell(AbilityKey key) {
    if (key != AK_RMB || !charging) return;
    charging = false;
    if (charge < specialPrep(CHARGE_TIME)) return;
    precisionReady = globalTime + specialCooldown(2.3f);
    kick = 0.25f;
    const glm::vec3 eye = eyePosition(), dir = forwardDir();
    traceStart = clipToWall(eye, muzzle());
    traceEnd = clipToWall(traceStart, clipToWall(eye, eye + dir * PRECISION_RANGE));
    if (glm::dot(traceEnd - traceStart, dir) > 0.01f) {
        if (Enemy* enemy = firstHit(traceStart, traceEnd)) {
            traceEnd = enemy->pos + glm::vec3(0, ENEMY_H * 0.53f, 0);
            enemy->aimT = 0.0f;
            enemy->shootCd = std::max(enemy->shootCd, 1.4f);
            damageEnemy(*enemy, 1.6f, dir);
        }
    } else traceEnd = traceStart;
    trace = PRECISION_TRACE_TIME;
    spawnSparks(traceStart, {1.0f, 0.41f, 0.13f}, 22, 5.2f);
    spawnSparks(traceEnd, red.color, 26, 5.5f);
}

void patronus() {
    if (globalTime < stagReady || charging) return;
    stagReady = globalTime + specialCooldown(12.0f);
    kick = 0.25f;
    stagDir = forwardDir();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 spawn = clipToWall(eye, eye + stagDir * 1.4f);
    stagStart = spawn;
    stagBlocked = glm::distance(eye, spawn) < 1.399f;
    stagTravel = 0.0f;
    stagDuration = specialDuration(STAG_DURATION);
    stagTime = stagBlocked ? stagDuration : 0.0f;
    ++stagSerial;
    spawnSparks(stagStart, silver.color, 16, 3.1f);
}

void protego() {
    if (guard > 0.0f || globalTime < guardReady) return;
    guardReady = globalTime + specialCooldown(6.0f);
    guard = GUARD_TIME;
}

float shieldIntersection(glm::vec3 from, glm::vec3 to) {
    if (guard <= 0.0f) return -1.0f;
    const glm::vec3 center = player.pos + glm::vec3(0, 0.9f, 0);
    const glm::vec3 delta = to - from, offset = from - center;
    const float length2 = glm::dot(delta, delta);
    if (length2 < 1e-8f) return -1.0f;
    const float approach = glm::dot(offset, delta);
    if (approach >= 0.0f) return -1.0f;
    const float c = glm::dot(offset, offset) - GUARD_RADIUS * GUARD_RADIUS;
    const float discriminant = approach * approach - length2 * c;
    if (discriminant < 0.0f) return -1.0f;
    const float t = c <= 0.0f ? 0.0f : (-approach - sqrtf(discriminant)) / length2;
    if (t < 0.0f || t > 1.0f) return -1.0f;
    float wall;
    if (segmentBlocked(from, to, &wall) && wall <= t) return -1.0f;
    spawnSparks(glm::mix(from, to, t), blue.color, 12, 3.3f);
    return t;
}

void advanceStag(float dt) {
    const float previous = stagTime;
    stagTime = std::min(stagDuration + STAG_FADE_TIME, stagTime + dt);
    if (stagBlocked || stagTime <= previous) return;
    const glm::vec3 from = stagStart + stagDir * stagTravel;
    const float step = (stagTime - previous) * STAG_SPEED;
    constexpr float headClearance = 1.15f;
    float wall;
    const glm::vec3 probe = from + stagDir * (step + headClearance);
    stagBlocked = segmentBlocked(from, probe, &wall);
    const float travel = stagBlocked ? std::max(0.0f, wall * (step + headClearance) - headClearance) : step;
    if (stagBlocked) {
        // Start the fade at contact and count only the part of this frame after that contact.
        const float contactTime = previous + travel / STAG_SPEED;
        stagTime = std::min(stagDuration + STAG_FADE_TIME,
            std::max(stagDuration, contactTime) + std::max(0.0f, stagTime - contactTime));
    }
    stagTravel += travel;
    // During the timed fade the stag continues moving visually after its attack window.
    const float damageTravel = std::min(travel, std::max(0.0f, stagDuration - previous) * STAG_SPEED);
    if (damageTravel <= 0.0f) return;
    const glm::vec3 end = from + stagDir * damageTravel;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.patronusHit == stagSerial ||
            !segHitsCylinder(from, end, enemy.pos, ENEMY_R + 1.1f, ENEMY_H) ||
            segmentBlocked(from, enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0))) continue;
        enemy.patronusHit = stagSerial;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        stagWaves.push_back({center, STAG_WAVE_TIME});
        damageEnemy(enemy, 2.3f, stagDir);
        for (auto& nearby : enemies) {
            if (&nearby == &enemy || !nearby.alive || nearby.spawnT < 0.5f) continue;
            const glm::vec3 point = nearby.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
            const glm::vec3 delta = point - center;
            const float distance = glm::length(delta);
            if (distance <= specialRadius(STAG_WAVE_RADIUS) && !segmentBlocked(center, point))
                damageEnemy(nearby, 1.0f, distance > 0.001f ? delta / distance : stagDir);
        }
    }
}


void endFlight() {
    flight = 0.0f;
    descent = 0.85f;
    flightReady = globalTime + specialCooldown(5.0f);
}

void toggleFlight() {
    if (flight > 0.0f) { endFlight(); return; }
    if (globalTime < flightReady) return;
    releaseGrapple();
    flight = FLIGHT_TIME;
    descent = 0.0f;
    player.onGround = false;
    player.vel.y = 4.0f;
}

void applyFlight(float dt, glm::vec3 wish, glm::vec3& velocity) {
    if (flight <= 0.0f) {
        if (descent > 0.0f) velocity.y = std::max(velocity.y, -4.0f);
        return;
    }
    const float vertical = static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS) -
        static_cast<float>(glfwGetKey(gWindow, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS);
    const float speed = specialTravel(charging ? 9.0f : 19.0f);
    glm::vec3 target = glm::length(wish) > 0.01f ? glm::normalize(wish) * speed : glm::vec3(0);
    target.y = vertical * 9.0f;
    velocity = glm::mix(velocity, target, std::min(1.0f, 9.0f * dt));
}

void update(float dt) {
    if (charging) charge = std::min(specialPrep(CHARGE_TIME), charge + dt);
    guard = std::max(0.0f, guard - dt);
    kick = std::max(0.0f, kick - dt);
    trace = std::max(0.0f, trace - dt);
    descent = std::max(0.0f, descent - dt);
    for (auto& wave : stagWaves) wave.time -= dt;
    std::erase_if(stagWaves, [](const StagWave& wave) { return wave.time <= 0.0f; });
    advanceStag(dt);
    if (flight > 0.0f) {
        if (flight <= dt) endFlight();
        else flight -= dt;
    }
    for (auto& bolt : bolts) {
        if (bolt.remaining <= 0.0f) continue;
        const float distance = std::min(78.0f * dt, bolt.remaining);
        if (distance <= 0.0f) continue;
        const glm::vec3 intended = bolt.pos + bolt.direction * distance;
        const glm::vec3 end = clipToWall(bolt.pos, intended);
        if (Enemy* enemy = firstHit(bolt.pos, end)) {
            spawnSparks(enemy->pos + glm::vec3(0, ENEMY_H * 0.5f, 0), red.color, 8, 2.8f);
            damageEnemy(*enemy, bolt.damage, bolt.direction);
            bolt.remaining = 0.0f;
        } else {
            bolt.pos = end;
            bolt.remaining = glm::distance(end, intended) > 0.001f ? 0.0f : bolt.remaining - distance;
        }
    }
    std::erase_if(bolts, [](const Bolt& bolt) { return bolt.remaining <= 0.0f; });
}

void clearActive() {
    if (flight > 0.0f) endFlight();
    charging = false;
    charge = kick = guard = trace = descent = stagTravel = 0.0f;
    stagTime = stagDuration + STAG_FADE_TIME;
    stagBlocked = true;
    bolts.clear();
    stagWaves.clear();
}

void reset() {
    clearActive();
    shotReady = precisionReady = stagReady = guardReady = flightReady = 0.0f;
}

const Mesh& roundMesh() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int rows = 10, sides = 16;
        const auto point = [](int r, int i) {
            const float y = PI * r / rows, a = 2.0f * PI * i / sides;
            return glm::vec3(sinf(y) * cosf(a), cosf(y), sinf(y) * sinf(a)) * 0.5f;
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

void bead(const glm::mat4& pose, glm::vec3 p, glm::vec3 size, const Material& material) {
    drawMesh(roundMesh(), pose * TRS(p, size), material);
}

void stroke(const glm::mat4& pose, glm::vec3 a, glm::vec3 b, float width, const Material& material) {
    const glm::vec3 delta = b - a;
    const float length = glm::length(delta);
    if (length < 0.001f) return;
    drawMesh(roundMesh(), pose * glm::translate(glm::mat4(1), (a + b) * 0.5f) * orientTo(delta / length)
        * glm::scale(glm::mat4(1), {width, width, length + width * 0.4f}), material);
}

void drawGrip(const glm::mat4& view, glm::vec3 elbow, glm::vec3 hand, glm::vec3 axis, float side) {
    const glm::vec3 along = glm::normalize(axis);
    const glm::vec3 forearm = elbow - hand;
    const glm::vec3 back = glm::normalize(forearm - glm::dot(forearm, along) * along);
    const glm::vec3 across = glm::cross(back, along);
    const glm::vec3 wrist = hand + back * 0.060f - along * 0.035f;
    stroke(view, elbow, wrist, 0.18f, sleeve);

    const glm::mat4 pose = view * glm::mat4(glm::vec4(across, 0), glm::vec4(back, 0),
        glm::vec4(along, 0), glm::vec4(hand, 1));
    bead(pose, {0, 0.060f, -0.015f}, {0.128f, 0.078f, 0.163f}, skin);
    for (int i = 0; i < 4; ++i) {
        const float z = -0.058f + i * 0.033f;
        const glm::vec3 knuckle(side * 0.046f, 0.051f, z);
        const glm::vec3 bend(side * 0.063f, 0.005f, z);
        const glm::vec3 tip(side * 0.024f, -0.035f, z + 0.004f);
        stroke(pose, knuckle, bend, 0.044f, skin);
        stroke(pose, bend, tip, 0.038f, skin);
    }
    stroke(pose, {-side * 0.048f, 0.052f, 0.042f}, {-side * 0.056f, -0.012f, 0.066f}, 0.048f, skin);
    stroke(pose, {-side * 0.056f, -0.012f, 0.066f}, {-side * 0.012f, -0.039f, 0.075f}, 0.044f, skin);
}


void drawSpellFlame(const glm::mat4& pose, glm::vec3 origin, glm::vec3 direction,
    float length, float spread, float strength) {
    if (length <= 0.001f || strength <= 0.001f) return;
    const glm::mat4 axis = pose * glm::translate(glm::mat4(1), origin) * orientTo(direction);
    Material core{{1.0f, 0.76f, 0.28f}, 0.0f, 8.0f, 2.8f * strength, PAT_PLAIN};
    Material ember = red;
    ember.emissive *= strength;
    stroke(axis, {0, 0, 0}, {0, 0, length}, spread * 0.38f * strength, core);
    constexpr int tongues = 11;
    for (int i = 0; i < tongues; ++i) {
        const float phase = glm::fract(globalTime * (2.3f + i * 0.065f) + i * 0.618f);
        const float angle = i * 2.4f + phase * 3.1f;
        const float width = spread * (0.22f + phase * 0.78f);
        const float z = phase * length;
        const glm::vec3 bend(cosf(angle) * width, sinf(angle) * width, z);
        const glm::vec3 tail = bend + glm::vec3(cosf(angle + 0.55f) * width * 0.45f,
            sinf(angle + 0.55f) * width * 0.45f, std::min(length - z, length * 0.19f));
        stroke(axis, {0, 0, z * 0.78f}, bend, spread * 0.25f * strength, ember);
        stroke(axis, bend, tail, spread * 0.13f * strength, i % 3 == 0 ? core : ember);
    }
}


void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 view = glm::translate(invView, {bx * 0.55f, by * 0.55f, 0});
    if (flight > 0.0f) {
        const glm::vec3 near(0.02f, -0.79f, -0.69f), tip(-0.04f, -0.17f, -1.13f);
        stroke(view, near, tip, 0.088f, oak);
        stroke(view, near + glm::vec3(0.024f, 0, 0), tip + glm::vec3(0.016f, -0.04f, 0.04f), 0.014f, bark);
        drawGrip(view, {-0.42f, -0.54f, -0.36f}, glm::mix(near, tip, 0.62f), tip - near, -1.0f);
    }
    const float aim = charging ? glm::smoothstep(0.0f, specialPrep(CHARGE_TIME), charge) : 0.0f;
    const glm::vec3 grip = glm::mix(glm::vec3(0.32f, -0.28f, -0.57f), glm::vec3(0.23f, -0.20f, -0.67f), aim);
    const glm::vec3 dir = glm::normalize(glm::mix(glm::vec3(-0.38f, 0.35f, -0.84f),
        glm::vec3(-0.25f, 0.22f, -1.0f), aim) + glm::vec3(0, kick * 0.65f + (guard > 0.0f ? 0.19f * glm::smoothstep(0.0f, 0.35f, guard) : 0.0f), 0));
    const glm::vec3 tip = grip + dir * 0.61f;
    stroke(view, grip - dir * 0.125f, grip + dir * 0.105f, 0.058f, bark);
    for (int i = 0; i < 5; ++i) {
        const float t = i / 5.0f;
        stroke(view, glm::mix(grip + dir * 0.07f, tip, t), glm::mix(grip + dir * 0.07f, tip, t + 0.2f),
            glm::mix(0.035f, 0.009f, t), oak);
    }
    for (int i = 0; i < 4; ++i) {
        const glm::vec3 offset(cosf(i * 1.57f) * 0.022f, sinf(i * 1.57f) * 0.022f, 0);
        stroke(view, grip - dir * 0.105f + offset, grip + dir * 0.07f - offset * 0.5f, 0.013f, oak);
    }
    drawGrip(view, {0.54f, -0.49f, -0.36f}, grip, dir, 1.0f);
    if (charging || trace > 0.0f) {
        const float flame = charging ? 0.38f + aim * 0.62f : trace / PRECISION_TRACE_TIME;
        drawSpellFlame(view, tip, dir, 0.09f + flame * 0.23f, 0.085f, flame);
    } else if (kick > 0.0f) {
        bead(view, tip, glm::vec3(0.037f), red);
    }
}

void drawStag(glm::vec3 pos, bool running, float fade) {
    const glm::mat4 pose = glm::translate(glm::mat4(1), pos) * orientTo(stagDir) * glm::scale(glm::mat4(1), glm::vec3(fade));
    const float gait = running ? stagTime * 24.0f : 0.0f;
    bead(pose, {0, 0.05f, 0}, {0.66f, 0.77f, 1.58f}, silver);
    stroke(pose, {0, 0.08f, 0.41f}, {0, 0.69f, 0.77f}, 0.37f, silver);
    bead(pose, {0, 0.74f, 0.89f}, {0.35f, 0.35f, 0.5f}, silver);
    bead(pose, {0, 0.65f, 1.10f}, {0.25f, 0.21f, 0.36f}, silver);
    stroke(pose, {0, 0.17f, -0.61f}, {0, 0.28f, -0.98f}, 0.13f, silver);
    for (const float side : {-1.0f, 1.0f}) {
        stroke(pose, {side * 0.12f, 0.80f, 0.83f}, {side * 0.34f, 0.96f, 0.72f}, 0.14f, silver);
        const glm::vec3 root(side * 0.095f, 0.85f, 0.94f), fork(side * 0.39f, 1.31f, 0.71f);
        stroke(pose, root, fork, 0.082f, silver);
        stroke(pose, fork, {side * 0.64f, 1.67f, 0.60f}, 0.056f, silver);
        for (int i = 0; i < 3; ++i) {
            const float t = i / 2.0f;
            const glm::vec3 start = glm::mix(root, fork, 0.45f + 0.55f * t);
            stroke(pose, start, start + glm::vec3(side * (0.16f + t * 0.06f), 0.20f, 0.18f - t * 0.28f), 0.042f, silver);
        }
        for (const float z : {-0.50f, 0.46f}) {
            const float stride = sinf(gait + (z < 0 ? PI : 0) + (side < 0 ? PI * 0.65f : 0));
            const glm::vec3 hip(side * 0.23f, -0.16f, z);
            const glm::vec3 knee = hip + glm::vec3(0, -0.35f, stride * 0.28f);
            const glm::vec3 hoof = knee + glm::vec3(0, -0.39f + std::max(0.0f, stride) * 0.19f, stride * 0.24f);
            stroke(pose, hip, knee, 0.15f, silver);
            stroke(pose, knee, hoof, 0.088f, silver);
        }
    }
    Material mist = blue;
    mist.emissive = 0.5f;
    for (int i = 1; i <= 12; ++i) {
        const float trail = i * 0.31f;
        bead(pose, {sinf(gait * 0.3f + i) * 0.29f, -0.28f + cosf(gait * 0.2f + i) * 0.18f, -0.74f - trail},
            {0.13f, 0.12f, 0.41f}, mist);
    }
}

void drawWorld() {
    if (shadowPass) return;
    const glm::mat4 world(1);
    for (const auto& bolt : bolts)
        stroke(world, bolt.pos - bolt.direction * 0.54f, bolt.pos, 0.07f, red);
    if (trace > 0.0f) {
        const glm::vec3 delta = traceEnd - traceStart;
        const float length = glm::length(delta);
        if (length > 0.001f)
            drawSpellFlame(world, traceStart, delta / length, length, 0.21f, trace / PRECISION_TRACE_TIME);
    }
    for (const auto& wave : stagWaves) {
        const float fade = wave.time / STAG_WAVE_TIME;
        const float radius = glm::mix(0.25f, specialRadius(STAG_WAVE_RADIUS), 1.0f - fade);
        Material crest = silver;
        crest.emissive *= fade;
        constexpr int segments = 26;
        const auto point = [&](int i) {
            const float angle = 2.0f * PI * i / segments;
            return wave.center + glm::vec3(cosf(angle) * radius, -0.25f, sinf(angle) * radius);
        };
        for (int i = 0; i < segments; ++i)
            stroke(world, point(i), point(i + 1), 0.19f * fade, crest);
    }
    if (stagTime < stagDuration + STAG_FADE_TIME) {
        const float fade = glm::smoothstep(0.0f, STAG_FADE_TIME, stagDuration + STAG_FADE_TIME - stagTime);
        const float bob = stagBlocked ? 0.0f : sinf(stagTime * 24.0f) * 0.12f;
        drawStag(stagStart + stagDir * stagTravel + glm::vec3(0, bob, 0), !stagBlocked, fade);
    }
    if (guard > 0.0f) {
        const float growth = glm::mix(0.66f, 1.0f, glm::smoothstep(0.0f, 0.16f, GUARD_TIME - guard));
        const float fade = glm::smoothstep(0.0f, 0.17f, guard);
        const glm::vec3 center = player.pos + glm::vec3(0, 0.90f, 0);
        const glm::mat4 shell = glm::translate(world, center);
        // Alternating thin strands flow over the same spherical surface as projectile interception.
        constexpr int bands = 20, segments = 32;
        for (int band = 0; band < bands; ++band) {
            const float phase = (band % 2 == 0 ? 1.0f : -1.0f) * globalTime * 1.4f + band * 2.39996f;
            const auto point = [&](int i) {
                const float t = static_cast<float>(i) / segments;
                const float a = phase + t * (band % 2 == 0 ? 5.6f : -5.6f);
                const float h = glm::mix(-1.42f, 1.42f, t);
                const float r = GUARD_RADIUS * growth * (1.0f + 0.006f * sinf(a * 6.0f));
                return glm::vec3(cosf(a) * cosf(h), sinf(h), sinf(a) * cosf(h)) * r;
            };
            Material filament = band % 4 == 0 ? silver : blue;
            filament.emissive *= 0.58f * fade;
            for (int i = 0; i < segments; ++i)
                stroke(shell, point(i), point(i + 1), (band % 4 == 0 ? 0.085f : 0.048f) * fade, filament);
        }
    }

}

void drawHud(Batch2D& b, int w, int h) {
    const float s = h / 480.0f;
    const auto status = [&](const char* label, float time, int row, bool active) {
        std::string text(label);
        if (time > 0.0f) text += " " + std::to_string(static_cast<int>(ceilf(time)));
        drawText(b, w - textWidth(text, s) - 12 * s, row * s, s, text,
            active ? glm::vec4(silver.color, 1.0f) : glm::vec4(0.83f, 0.88f, 0.94f, 1.0f));
    };
    status("[Q] PATRONUS", stagReady - globalTime, 16, false);
    status("[E] PROTEGO", guard > 0.0f ? guard : guardReady - globalTime, 30, guard > 0.0f);
    status("[SHIFT] BROOM", flight > 0.0f ? flight : flightReady - globalTime, 44, flight > 0.0f);
    if (charging) status(charge >= specialPrep(CHARGE_TIME) ? "RELEASE TO CAST" : "CHARGING", 0.0f, 58, true);
}

AbilityDef definition() {
    AbilityDef d{};
    d.id = 10;
    d.name = "HARRY POTTER";
    d.help = "LMB STUPEFY  HOLD RMB PRECISION  Q PATRONUS\nE PROTEGO  SHIFT BROOM  SPACE / CTRL HEIGHT";
    d.lmb = stupefy;
    d.rmb = beginPrecision;
    d.q = patronus;
    d.e = protego;
    d.shift = toggleFlight;
    d.release = releaseSpell;
    d.update = update;
    d.flightVelocity = applyFlight;
    d.enemyBulletBarrier = shieldIntersection;
    d.equip = clearActive;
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
