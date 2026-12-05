#include "cube.h"
#include <array>
#include <iostream>

namespace {
constexpr int CAPACITY = 5;
constexpr float CLOAK_TIME = 4.0f, FUSE = 3.0f, PIN_HOLD = 0.5f, HEAL_TIME = 2.0f;
constexpr float BLAST = 6.0f, BURST_TIME = 1.12f, FLASH_TIME = 0.12f;
constexpr float ZOOM_IN = 0.30f, ZOOM_OUT = 0.24f;
constexpr glm::vec3 blastColor(1.0f, 0.46f, 0.12f);
// 1인칭 모델: Meshy 이미지→3D (tools/bake_model.py 로 한 변 1 에 맞춤), 소리: Unity AI (tools/pubg_sounds.py). ABILITIES.md "능력 11"
const char* DIR = "assets/characters/pubg/";
constexpr float ARM_SIZE = 0.42f, ARM_THICK = 2.3f;   // 배그 팔처럼 굵게 (길이는 그대로, 둘레만)

enum class Throwable { None, Held, Armed, Thrown };
Throwable grenade = Throwable::None;
glm::vec3 grenadePos{}, grenadeVel{}, healStart{}, burstPos{};
// 배그식 사격 이펙트: 빛나는 불티 대신 빛 없는 연기·흙먼지·피 안개 덩어리와 작은 파편
struct Puff { glm::vec3 pos, vel, color; float t, life, size, grow, gravity, alpha, seed; };   // alpha 0 = 불투명 파편
std::vector<Puff> puffs;
void addPuffs(glm::vec3 at, glm::vec3 color, int n, float speed, float size, float grow, float life, float gravity, glm::vec3 bias = {}, float alpha = 0.0f) {
    for (int i = 0; i < n; ++i) {
        const glm::vec3 r(rand() / (float)RAND_MAX - 0.5f, rand() / (float)RAND_MAX - 0.5f, rand() / (float)RAND_MAX - 0.5f);
        const float k = 0.6f + 0.8f * rand() / (float)RAND_MAX;
        puffs.push_back({at, (r * 2.0f * speed + bias) * k, color, 0.0f, life * k, size * k, grow, gravity, alpha, rand() / (float)RAND_MAX * 100.0f});
    }
}
float pinT = 0, fuse = 0, healT = 0, hitAt = 0, reloadT = 0, boltT = 0, burstT = 0;
float cloakUntil = 0, cloakReady = 0, healReady = 0, grenadeReady = 0;
float zoom = 0.0f, flashT = 0.0f;
int ammo = CAPACITY;
bool aim = false, pinHeld = false;

bool hidden() { return globalTime < cloakUntil; }
float aimBlend() { return glm::smoothstep(0.0f, 1.0f, zoom); }
float fovOverride() {
    return zoom > 0.0f ? glm::mix(gfx.fov, 28.0f, aimBlend()) : 0.0f;
}
bool canUnequip() { return grenade != Throwable::Armed && grenade != Throwable::Thrown; }
bool usingKit() { return healT > 0.0f; }
bool holdingGrenade() { return grenade == Throwable::Held || grenade == Throwable::Armed; }

void aimRifle() { if (!holdingGrenade() && !usingKit()) aim = true; }

void cloak() {
    if (globalTime < cloakReady) return;
    cloakUntil = globalTime + CLOAK_TIME;
    cloakReady = globalTime + 15.0f;
    playSound("pubg/cloak", 0.8f);
    for (auto& enemy : enemies) { enemy.aimT = 0.0f; enemy.atkT = 0.0f; }
}

void arm() {
    grenade = Throwable::Armed;
    fuse = FUSE;
    pinHeld = false;
    playSound("pubg/pin", 0.8f);
}

void grenadeKey() {
    if (usingKit()) healT = 0.0f;
    if (grenade == Throwable::None && globalTime >= grenadeReady) {
        grenade = Throwable::Held;
        aim = false;
        reloadT = 0.0f;
    } else if (grenade == Throwable::Held) {
        pinHeld = true;
        pinT = 0.0f;
    }
}

void throwGrenade() {
    if (grenade == Throwable::Held) arm();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 dir = forwardDir();
    float wall;
    grenadePos = segmentBlocked(eye, eye + dir * 0.45f, &wall) ? eye : eye + dir * 0.45f;
    grenadeVel = dir * 15.0f + glm::vec3(0, 3.5f, 0);
    grenade = Throwable::Thrown;
}

void reload() {
    if (ammo == CAPACITY || holdingGrenade() || usingKit() || boltT > 0 || reloadT > 0) return;
    reloadT = 1.75f;
    playSound("pubg/reload", 0.8f);
}

void primary() {
    if (usingKit()) healT = 0.0f;
    if (holdingGrenade()) { throwGrenade(); return; }
    if (boltT > 0.0f || reloadT > 0.0f) return;
    if (ammo == 0) { reload(); return; }
    --ammo;
    boltT = 0.86f;
    flashT = FLASH_TIME;
    playSound("pubg/shot", 1.0f, 0.96f + 0.08f * (rand() / (float)RAND_MAX));
    const glm::vec3 eye = eyePosition();
    const glm::vec3 right(cosf(player.yaw), 0, sinf(player.yaw));
    // 총구 불티 (엉덩이 사격 때 총구 자리, 조준 중엔 화면 가운데 아래)
    const glm::vec3 muzzle = eye + forwardDir() * 1.0f + right * 0.24f * (1.0f - aimBlend()) - glm::vec3(0, 0.14f, 0) * (1.0f - aimBlend());
    // 총구 연기: 스타크타워 연기처럼 반투명 뭉게구름 (처음엔 짙고 작게 → 천천히 오르며 크게 퍼지고 옅어진다)
    addPuffs(muzzle + forwardDir() * 0.3f, {0.78f, 0.78f, 0.76f}, 8, 0.3f, 0.12f, 4.0f, 2.2f, 0.3f, forwardDir() * 1.6f + glm::vec3(0, 0.2f, 0), 0.55f);
    addPuffs(muzzle + forwardDir() * 0.08f, {0.70f, 0.70f, 0.68f}, 4, 0.12f, 0.07f, 3.0f, 1.2f, 0.25f, forwardDir() * 0.5f, 0.6f);
    const float sway = aim ? 0.0f : sinf(globalTime * 31.0f) * 0.018f;
    const glm::vec3 dir = glm::normalize(forwardDir() + right * sway);
    glm::vec3 end = eye + dir * 130.0f;
    float wall;
    if (segmentBlocked(eye, end, &wall)) end = glm::mix(eye, end, wall);
    Enemy* target = nullptr;
    float fraction = 1.0f;
    for (auto& enemy : enemies) {
        const float scale = enemyScale(enemy);
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(eye, glm::mix(eye, end, fraction), enemy.pos, ENEMY_R * scale, ENEMY_H * scale)) continue;
        float low = 0.0f, high = fraction;
        for (int i = 0; i < 10; ++i) {
            const float mid = (low + high) * 0.5f;
            if (segHitsCylinder(eye, glm::mix(eye, end, mid), enemy.pos, ENEMY_R * scale, ENEMY_H * scale)) high = mid;
            else low = mid;
        }
        target = &enemy;
        fraction = high;
    }
    if (target) damageEnemy(*target, 1.35f, dir);
    const glm::vec3 hit = glm::mix(eye, end, fraction);
    if (target) {
        // 배그처럼 맞으면 붉은 피 안개가 확 퍼졌다 사라진다
        addPuffs(hit - dir * 0.1f, {0.60f, 0.05f, 0.04f}, 8, 0.8f, 0.14f, 2.5f, 0.5f, -1.0f, -dir * 0.6f, 0.9f);
        addPuffs(hit, {0.35f, 0.01f, 0.01f}, 8, 2.2f, 0.035f, 0.0f, 0.45f, -9.0f, -dir * 1.5f);
    } else {
        // 벽·바닥: 흙먼지 덩어리 + 튀는 파편 + 짧은 불티 몇 개
        addPuffs(hit - dir * 0.05f, {0.66f, 0.61f, 0.52f}, 8, 0.6f, 0.18f, 3.0f, 1.3f, -0.3f, -dir * 0.9f + glm::vec3(0, 0.4f, 0), 0.8f);
        addPuffs(hit, {0.20f, 0.19f, 0.17f}, 9, 2.6f, 0.03f, 0.0f, 0.7f, -9.0f, -dir * 2.0f + glm::vec3(0, 1.5f, 0));
        spawnSparks(hit, {1.0f, 0.75f, 0.4f}, 4, 2.5f);
    }
}

void startHeal() {
    if (usingKit() || holdingGrenade() || globalTime < healReady || player.hp >= stats.maxHp) return;
    aim = false;
    reloadT = 0.0f;
    healStart = player.pos;
    hitAt = player.hurtT;
    healT = HEAL_TIME;
    playSound("pubg/heal", 0.8f);
}

void release(AbilityKey key) {
    if (key == AK_RMB) aim = false;
    if (key == AK_E) pinHeld = false;
    if (key == AK_SHIFT) healT = 0.0f;
}

void detonate(glm::vec3 pos) {
    grenadeReady = globalTime + 9.0f;
    grenade = Throwable::None;
    burstPos = pos;
    burstT = BURST_TIME;
    playSoundAt("pubg/explode", pos, 1.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, 0.7f, 0), delta = center - pos;
        const float dist = glm::length(delta);
        if (dist <= BLAST && !segmentBlocked(pos, center))
            damageEnemy(enemy, glm::mix(2.1f, 0.85f, dist / BLAST), dist > 0.01f ? delta / dist : glm::vec3(0, 1, 0));
    }
    if (glm::distance(pos, eyePosition()) <= BLAST && !segmentBlocked(pos, eyePosition())) hurtPlayer();
    spawnSparks(pos, blastColor, 110, 14.0f);
    spawnSparks(pos, {1.0f, 0.81f, 0.36f}, 48, 10.0f);
}

void tick(float dt) {
    zoom = aim ? std::min(1.0f, zoom + dt / ZOOM_IN) : std::max(0.0f, zoom - dt / ZOOM_OUT);
    flashT = std::max(0.0f, flashT - dt);
    for (auto& p : puffs) { p.t += dt; p.vel *= std::exp(-2.5f * dt * (p.gravity < -2.0f ? 0.2f : 1.0f)); p.vel.y += p.gravity * dt; p.pos += p.vel * dt; }
    std::erase_if(puffs, [](const Puff& p) { return p.t >= p.life; });
    if (boltT > 0.0f) {
        if (boltT > 0.62f && boltT - dt <= 0.62f) playSound("pubg/bolt", 0.7f);
        boltT = std::max(0.0f, boltT - dt);
    }
    if (reloadT > 0.0f && (reloadT -= dt) <= 0.0f) ammo = CAPACITY;
    burstT = std::max(0.0f, burstT - dt);
    if (usingKit()) {
        if (!abilityHeld(AK_SHIFT) || glm::distance(healStart, player.pos) > 0.15f || player.hurtT > hitAt) healT = 0.0f;
        else if ((healT -= dt) <= 0.0f) {
            player.hp = std::min(stats.maxHp, player.hp + 1);
            healReady = globalTime + 12.0f;
        }
        hitAt = player.hurtT;
    }
    if (pinHeld && grenade == Throwable::Held && (pinT += dt) >= PIN_HOLD) { arm(); return; }
    if (grenade == Throwable::Thrown) {
        const float motionDt = std::min(dt, fuse);
        grenadeVel.y -= 14.0f * motionDt;
        const glm::vec3 goal = grenadePos + grenadeVel * motionDt;
        float wall;
        if (segmentBlocked(grenadePos, goal, &wall)) {
            grenadePos = glm::mix(grenadePos, goal, std::max(0.0f, wall - 0.015f));
            grenadeVel *= -0.28f;
        } else grenadePos = goal;
        const float ground = groundHeightAt(grenadePos, 0.15f);
        if (grenadePos.y < ground + 0.14f) {
            grenadePos.y = ground + 0.14f;
            grenadeVel.y = std::max(0.0f, -grenadeVel.y * 0.25f);
            grenadeVel.x *= 0.7f;
            grenadeVel.z *= 0.7f;
        }
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.rusher || enemy.drone ||
                glm::distance(grenadePos, enemy.pos + glm::vec3(0, 0.65f, 0)) > BLAST) continue;
            enemy.avoidFrom = grenadePos;
            enemy.avoidUntil = globalTime + 0.35f;
        }
    }
    if (grenade == Throwable::Armed || grenade == Throwable::Thrown) {
        fuse -= dt;
        if (fuse <= 0.0f) detonate(grenade == Throwable::Armed ? eyePosition() : grenadePos);
    }
}

void clearActive() {
    grenade = Throwable::None;
    aim = pinHeld = false;
    cloakUntil = pinT = fuse = healT = boltT = reloadT = burstT = zoom = flashT = 0.0f;
    puffs.clear();
}

void reset() {
    clearActive();
    ammo = CAPACITY;
    cloakReady = healReady = grenadeReady = 0.0f;
}

const Mesh& roundedMesh() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int rows = 9, sides = 16;
        const auto point = [](int row, int segment) {
            const float pitch = PI * row / rows, angle = 2.0f * PI * segment / sides;
            return glm::vec3(sinf(pitch) * cosf(angle), cosf(pitch), sinf(pitch) * sinf(angle)) * 0.5f;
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

// 반지름 0.5 원판 (XY 면, +Z 를 본다). 조준경 렌즈를 매끈한 원으로 뚫는 데 쓴다
const Mesh& discMesh() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int sides = 96;
        for (int i = 0; i < sides; ++i) {
            const float a = 2.0f * PI * i / sides, b = 2.0f * PI * (i + 1) / sides;
            for (glm::vec3 p : {glm::vec3(0), glm::vec3(cosf(a), sinf(a), 0) * 0.5f, glm::vec3(cosf(b), sinf(b), 0) * 0.5f})
                pushVert(vertices, p, {0, 0, 1});
        }
        return uploadMesh(vertices);
    }();
    return mesh;
}

void rounded(const glm::mat4& pose, glm::vec3 pos, glm::vec3 scale, const Material& material) {
    drawMesh(roundedMesh(), pose * TRS(pos, scale), material);
}

void roundedLink(const glm::mat4& pose, glm::vec3 from, glm::vec3 to, float width, const Material& material) {
    const glm::vec3 delta = to - from;
    const float length = glm::length(delta);
    if (length <= 0.001f) return;
    const glm::mat4 link = glm::translate(pose, (from + to) * 0.5f) * orientTo(delta / length);
    rounded(link, {}, {width, width, length + width * 0.48f}, material);
}

// 길리 잎: 진격거 거목숲(room_21.frag leaf)과 같은 잎 모양 — 끝이 뾰족한 타원(폭 0.42L(1-t^2)^0.75(1-0.25t)), 가운데 잎맥이 살짝 접힌다.
// 소매 둘레(반지름 0.5 원통, z -0.5~0.4)에 잎을 붙여 바깥·뒤로 뻗고 끝이 아래로 처진다. 색(짙은 초록·초록·노란 연두)별로 메쉬 셋
const std::array<Mesh, 3>& ghillieLeaves() {
    static const auto meshes = [] {
        std::array<std::vector<float>, 3> vertices;
        for (int i = 0; i < 120; ++i) {
            const float angle = i * 2.39996f, r1 = glm::fract(i * 0.618034f), r2 = glm::fract(i * 0.75488f);
            const glm::vec3 radial(cosf(angle), sinf(angle), 0);
            const glm::vec3 base = radial * 0.47f + glm::vec3(0, 0, glm::mix(-0.5f, 0.4f, r2));
            // 잎 방향: 바깥 + 뒤(+z, 어깨 쪽) + 아래로 처짐, 잎마다 조금씩 비튼다
            const glm::vec3 along = glm::normalize(radial * 0.9f + glm::vec3(0, -0.55f - 0.3f * r1, 0.35f + 0.3f * (r1 - 0.5f)));
            const glm::vec3 across = glm::normalize(glm::cross(along, radial) + radial * (r2 - 0.5f) * 0.6f);
            const glm::vec3 normal = glm::normalize(glm::cross(across, along));
            const float L = 0.18f + 0.14f * r1;   // 잎 길이의 절반
            auto& data = vertices[(i * 7) % 3];
            constexpr int SEG = 8;
            for (int k = 0; k < SEG; ++k) {
                const auto edge = [&](float t, float side) {
                    const float w = 0.42f * L * std::pow(std::max(1.0f - t * t, 0.0f), 0.75f) * (1.0f - 0.25f * t);
                    const float droop = -0.25f * L * (t + 1.0f) * (t + 1.0f) * 0.25f;   // 끝으로 갈수록 아래로 휜다
                    return base + along * L * (t + 1.0f) + across * w * side + normal * (0.08f * w * (1.0f - std::abs(side)) ) + glm::vec3(0, droop, 0);
                };
                const float t0 = -1.0f + 2.0f * k / SEG, t1 = -1.0f + 2.0f * (k + 1) / SEG;
                for (float side : {-1.0f, 1.0f}) {
                    const glm::vec3 m0 = edge(t0, 0.0f), m1 = edge(t1, 0.0f), e0 = edge(t0, side), e1 = edge(t1, side);
                    for (auto q : {m0, e0, e1, m0, e1, m1}) pushVert(data, q, normal);
                    for (auto q : {m0, e1, e0, m0, m1, e1}) pushVert(data, q, -normal);
                }
            }
        }
        return std::array<Mesh, 3>{uploadMesh(vertices[0]), uploadMesh(vertices[1]), uploadMesh(vertices[2])};
    }();
    return meshes;
}

Model* part(const char* name) { return loadModel(DIR, name, true); }

// 장갑 낀 팔 (오른팔 모델, side -1 이면 좌우 뒤집어 왼팔). 주먹 가운데가 held, 팔뚝은 elbow 쪽으로
void drawArm(const glm::mat4& view, glm::vec3 elbow, glm::vec3 held, float side, float roll = 0.0f) {
    const glm::mat4 arm = glm::translate(view, held) * orientTo(held - elbow)
        * glm::rotate(glm::mat4(1), roll * side, {0, 0, 1});
    // 굽힌 모델: 주먹 -X (x = -0.42), 소매 끝 +X → 주먹이 원점, 소매가 -Z
    // 모델 팔은 0.4m 라 짧다: 같은 팔을 0.6 만큼 뒤에 하나 더 그려 소매를 화면 밖까지 잇는다 (뒤 주먹은 앞 소매 속에 묻힌다)
    for (int k = 0; k < 2; ++k)
        drawModel(part("arm"), arm * glm::scale(glm::mat4(1), glm::vec3(side, 1.0f, 1.0f) * ARM_SIZE * glm::vec3(glm::vec2(ARM_THICK * (1.0f - 0.12f * k)), 1.0f))
            * glm::translate(glm::mat4(1), {0, 0, -0.42f - 0.6f * k}) * glm::rotate(glm::mat4(1), PI * 0.5f, {0, 1, 0}),
            modelMaterial(glm::vec3(1.35f)));   // 어두운 방에서도 소매·장갑이 보이게
    if (!hidden()) return;
    // 길리 슈트 소매: 진격거 숲 잎(짙은 초록·초록·노란 연두)을 팔 앞뒤 세 군데에 겹겹이 붙이고, 잎 끝이 흔들린다
    const Material fiber[3] = {
        {{0.09f, 0.20f, 0.06f}, 0.15f, 18.0f, 0.04f, PAT_PLAIN},
        {{0.19f, 0.34f, 0.09f}, 0.15f, 18.0f, 0.04f, PAT_PLAIN},
        {{0.38f, 0.50f, 0.13f}, 0.15f, 18.0f, 0.04f, PAT_PLAIN}
    };
    for (int ring = 0; ring < 3; ++ring) {
        const float along = -0.50f - 0.45f * ring, fat = 1.18f + 0.08f * ring;
        const glm::mat4 sleeve = glm::rotate(arm * TRS({0, 0, along * ARM_SIZE},
            glm::vec3(0.40f * ARM_THICK / 1.3f * fat, 0.38f * ARM_THICK / 1.3f * fat, 0.85f) * ARM_SIZE),
            1.3f * ring + sinf(globalTime * 5.0f + held.x * 6.0f + ring) * 0.11f, {0, 0, 1});
        for (int i = 0; i < 3; ++i) drawMesh(ghillieLeaves()[(i + ring) % 3], sleeve, fiber[i]);
    }
}

// 세열 수류탄: 높이 1 모델을 size 높이로, 가운데가 원점
void drawGrenade(const glm::mat4& pose, float size) {
    drawModel(part("grenade"), pose * glm::scale(glm::mat4(1), glm::vec3(size)), modelMaterial());
}

void drawMuzzleFlash(const glm::mat4& pose, glm::vec3 origin) {
    // 배그 섬광: 두세 프레임만 번쩍이는 하얀 심 + 앞으로 뻗는 불길 + 네 갈래 별 가지
    if (flashT <= FLASH_TIME * 0.45f) return;
    const float f = (flashT - FLASH_TIME * 0.45f) / (FLASH_TIME * 0.55f);
    const float spin = globalTime * 37.0f;
    const Material core{{1.0f, 0.95f, 0.8f}, 0.0f, 8.0f, 9.0f * f, PAT_PLAIN};
    const Material flame{{1.0f, 0.62f, 0.22f}, 0.0f, 8.0f, 5.0f * f, PAT_PLAIN};
    rounded(pose, origin + glm::vec3(0, 0, -0.03f), glm::vec3(0.07f) * (0.6f + 0.4f * f), core);
    roundedLink(pose, origin, origin + glm::vec3(0, 0, -0.22f - 0.1f * f), 0.055f * f, flame);
    for (int i = 0; i < 4; ++i) {
        const float a = PI * 0.5f * i + spin;
        roundedLink(pose, origin + glm::vec3(0, 0, -0.05f), origin + glm::vec3(cosf(a) * 0.16f, sinf(a) * 0.16f, -0.08f) * f, 0.018f, flame);
    }
}


void drawHand(const glm::mat4& invView, float bx, float by) {
    const float ads = aimBlend();
    // 걸을 때 흔들림은 조준할수록 없앤다: 조준경이 화면 한가운데에 딱 고정되게
    const glm::mat4 view = glm::translate(invView, glm::vec3(bx * 0.7f, by * 0.7f, 0) * (1.0f - ads));
    if (usingKit()) {
        // 구급상자를 두 손으로 앞에 들고, 쓰는 동안 조금씩 흔든다
        const float k = 1.0f - healT / HEAL_TIME;
        const glm::vec3 kit(0.10f, -0.21f + 0.015f * sinf(k * 18.0f), -0.58f);
        drawModel(part("medkit"), glm::rotate(glm::translate(view, kit), 0.25f, {0, 1, 0})
            * glm::scale(glm::mat4(1), glm::vec3(0.24f)), modelMaterial());
        drawArm(view, {0.58f, -0.66f, -0.24f}, kit + glm::vec3(0.21f, 0.0f, -0.02f), 1.0f, 1.4f);
        drawArm(view, {-0.48f, -0.66f, -0.24f}, kit + glm::vec3(-0.21f, 0.0f, 0.02f), -1.0f, 1.4f);
        return;
    }
    if (holdingGrenade()) {
        // 오른 주먹이 수류탄 아랫부분을 감싸 쥔다 (수류탄은 주먹 바로 위·앞에). 왼손은 평소 화면 왼쪽 아래, 핀을 뽑을 때만 고리로 올라온다
        const glm::vec3 fist(0.22f, -0.31f, -0.60f), center = fist + glm::vec3(-0.005f, 0.06f, -0.035f);
        drawGrenade(glm::rotate(glm::translate(view, center), -0.12f, {0, 0, 1}), 0.14f);
        drawArm(view, {0.44f, -0.74f, -0.30f}, fist, 1.0f, 0.3f);
        const float pull = pinHeld ? glm::clamp(pinT / PIN_HOLD, 0.0f, 1.0f) : 0.0f;
        drawArm(view, glm::mix(glm::vec3(-0.46f, -0.86f, -0.30f), glm::vec3(-0.30f, -0.70f, -0.32f), pull),
            glm::mix(glm::vec3(-0.24f, -0.44f, -0.58f), center + glm::vec3(-0.07f, 0.06f, 0.01f), pull), -1.0f, 0.4f);
        return;
    }
    // 배그 1인칭처럼: 총을 시선과 거의 평행하게 낮게 들어 총구가 화면 가운데 조금 아래, 개머리 쪽은 화면 오른쪽 아래 끝
    const float reloadK = reloadT > 0 ? sinf(PI * reloadT / 1.75f) : 0.0f;
    const float kick = 0.07f * glm::smoothstep(0.62f, 0.86f, boltT);
    const float boltMove = boltT > 0.0f ? sinf(PI * boltT / 0.86f) : 0.0f;
    const float hip = 1.0f - ads;
    // 조준: 조준경 축(총 기준 x -0.0113, y 0.167)이 눈높이로, 접안렌즈 끝(z 0.104)이 눈앞 0.153 에 오게.
    // 그러면 소총 모델의 접안렌즈 테가 화면을 둘러싸고, 렌즈(반지름 0.0275)가 화면 높이의 약 36% 반지름이 된다 (조준 FOV 28도)
    const glm::vec3 shift(-0.0737f * ads, 0.083f * ads - 0.06f * reloadK, kick + 0.303f * ads);
    // 노리쇠 때 총을 앞·아래로 조금 내밀어, 손잡이를 당기는 오른손이 카메라에 너무 붙지 않게
    const glm::vec3 boltPush = glm::vec3(0.0f, -0.04f, -0.12f) * boltMove * hip;
    // 노리쇠를 당길 때·재장전할 때 총을 오른쪽으로 눕힌다 (재장전은 탄창 구멍이 보이게 더 많이)
    const glm::mat4 local = glm::translate(glm::mat4(1), glm::vec3(0.085f, -0.25f, -0.56f) + shift + boltPush)
        * glm::rotate(glm::mat4(1), 0.035f * hip, {0, 1, 0})
        * glm::rotate(glm::mat4(1), 0.03f * hip - 0.06f * kick / 0.07f, {1, 0, 0})
        * glm::rotate(glm::mat4(1), -(0.22f * boltMove + 0.55f * reloadK) * hip, {0, 0, 1});
    const glm::mat4 rifle = view * local;
    const auto onRifle = [&](glm::vec3 p) { return glm::vec3(local * glm::vec4(p, 1.0f)); };
    if (ads > 0.8f) {
        // 렌즈 뚫기: 접안렌즈 유리 자리에 깊이만 쓰는 원판을 먼저 그려, 그 뒤의 조준경 속·총이 가려지고 (확대된) 세상이 보이게 한다
        // 렌즈 중심은 접안부 원의 중심(조준경 축). 모델 접안부 속 벽이 한쪽만 보여 휘어 보이므로, 렌즈 둘레를 검은 테로 덮어 동심원으로 만든다
        const glm::mat4 lens = rifle * glm::translate(glm::mat4(1), {-0.0113f, 0.167f, 0.107f});
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawMesh(discMesh(), lens * TRS({0, 0, 0.002f}, {0.042f, 0.042f, 1.0f}), Material{{0, 0, 0}, 0.0f, 8.0f, 0.0f, PAT_PLAIN});
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        drawMesh(discMesh(), lens * TRS({}, {0.060f, 0.060f, 1.0f}), Material{{0.012f, 0.013f, 0.015f}, 0.2f, 20.0f, 0.0f, PAT_PLAIN});   // 렌즈 테 (가운데는 위 원판에 가려 뚫린다)
        // 배그 8배율처럼 렌즈 끝까지 닿는 가는 십자선 (렌즈 면 바로 앞)
        const Material wire{{0.01f, 0.01f, 0.01f}, 0.0f, 8.0f, 0.0f, PAT_PLAIN};
        rounded(lens, {0, 0, 0.003f}, {0.042f, 0.0003f, 0.0002f}, wire);
        rounded(lens, {0, 0, 0.003f}, {0.0003f, 0.042f, 0.0002f}, wire);
    }
    // Kar98k 모델: 길이 1 (총구 -X). 1.35 배로 키워 총구를 z -0.85, 높이·폭은 1.2 배 더 굵게, 조준경 축(모델 y 0.087)을 y 0.167 에
    drawModel(part("rifle"), rifle * glm::translate(glm::mat4(1), {0, 0.167f - 0.087f * 1.35f * 1.2f, -0.17f})
        * glm::rotate(glm::mat4(1), -PI * 0.5f, {0, 1, 0}) * glm::scale(glm::mat4(1), glm::vec3(1.35f, 1.35f * 1.2f, 1.35f * 1.2f)), modelMaterial(glm::vec3(1.2f)));   // 허브 조명이 어두워 나무색이 살게 조금 밝게
    // 오른손: 개머리 목을 쥐고, 노리쇠를 당길 때는 오른쪽 위 노리쇠 손잡이로 올라가 뒤로 당긴다
    const glm::vec3 grip = glm::mix(glm::vec3(0.0f, -0.07f, 0.04f), glm::vec3(0.06f, 0.04f, 0.0f), glm::min(1.0f, boltMove * 1.6f))
        + glm::vec3(0, 0, 0.03f * boltMove);
    drawArm(view, {0.50f, -0.80f, -0.26f}, onRifle(grip), 1.0f, 0.6f);
    // 왼손: 총열 아래 나무 덮개를 받친다
    drawArm(view, {-0.30f, -0.66f, -0.52f}, onRifle({0.0f, -0.05f, -0.58f}), -1.0f, 0.5f);
    drawMuzzleFlash(rifle, {0, 0.07f, -0.86f});
}

void drawWorld() {
    if (shadowPass) return;
    for (const auto& p : puffs) {
        if (p.alpha > 0.0f) continue;   // 연기·먼지·피 안개는 drawEffects (반투명 패스)
        const float k = p.t / p.life;
        const float size = p.size * (1.0f + p.grow * k) * (1.0f - k * k);   // 커지다 끝에서 줄어들며 사라진다
        rounded(glm::mat4(1), p.pos, glm::vec3(size), Material{p.color * (1.0f - 0.3f * k), 0.0f, 8.0f, 0.6f * (1.0f - k), PAT_PLAIN});
    }
    if (grenade == Throwable::Thrown)
        drawGrenade(glm::rotate(glm::translate(glm::mat4(1), grenadePos), fuse * 5.0f, {1, 0, 0}), 0.22f);
    if (burstT <= 0.0f) return;
    const float t = 1.0f - burstT / BURST_TIME;
    const glm::mat4 origin = glm::translate(glm::mat4(1), burstPos);
    const float hot = 1.0f - glm::smoothstep(0.03f, 0.44f, t);
    if (hot > 0.0f) {
        const Material core{{1.0f, 0.62f, 0.25f}, 0.0f, 8.0f, 3.8f * hot, PAT_PLAIN};
        const float size = (0.7f + glm::smoothstep(0.0f, 0.19f, t) * 4.7f) * hot;
        rounded(origin, {0, size * 0.27f, 0}, {size, size * 0.90f, size}, core);
        for (int i = 0; i < 11; ++i) {
            const float a = i * 2.39996f;
            const glm::vec3 tip(cosf(a) * size * 0.68f, size * (0.3f + 0.4f * glm::fract(i * 0.62f)),
                sinf(a) * size * 0.68f);
            roundedLink(origin, {0, 0, 0}, tip, std::max(0.02f, size * 0.17f), core);
        }
    }
    const float dust = glm::smoothstep(0.0f, 0.18f, t) * (1.0f - glm::smoothstep(0.52f, 1.0f, t));
    if (dust > 0.0f) {
        const Material smoke{{0.22f, 0.18f, 0.14f}, 0.02f, 11.0f, 0.0f, PAT_PLAIN};
        for (int i = 0; i < 13; ++i) {
            const float a = i * 2.39996f;
            const float r = t * (2.1f + glm::fract(i * 0.618f) * 4.2f);
            const float size = (0.42f + 2.4f * t) * dust;
            rounded(origin, {cosf(a) * r, t * (0.9f + i * 0.21f), sinf(a) * r},
                {size, size * 0.8f, size}, smoke);
        }
    }
    const float surge = 1.0f - glm::smoothstep(0.10f, 0.68f, t);
    if (surge > 0.0f) {
        const Material wave{blastColor, 0.0f, 8.0f, 2.0f * surge, PAT_PLAIN};
        const float radius = 0.35f + 8.2f * glm::smoothstep(0.0f, 0.69f, t);
        for (int i = 0; i < 32; ++i) {
            const auto point = [&](int j) {
                const float angle = PI * 2.0f * j / 32.0f;
                return glm::vec3(cosf(angle) * radius, 0.14f, sinf(angle) * radius);
            };
            roundedLink(origin, point(i), point(i + 1), 0.20f * surge, wave);
        }
    }
}

// 반투명 패스: 연기·먼지·피 안개를 실제 연기 플립북(오버워치에서 뽑은 8x4 칸, 트레이서 smoke.jpg 를 복사)으로 그린다.
// 텍스처 밝기를 알파로 써서 덮는다 (트레이서 drawEffects 와 같은 방식). 카메라를 보는 사각형을 먼 것부터
const char* const SMOKE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat4 uMVP;
uniform vec4 uUv;
out vec2 vUv;
void main() {
    vUv = (aPos * vec2(0.5, -0.5) + 0.5) * uUv.xy + uUv.zw;
    gl_Position = uMVP * vec4(aPos, 0.0, 1.0);
}
)";
const char* const SMOKE_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uColor;
layout(location = 0) out vec4 oColor;
void main() {
    vec3 t = texture(uTex, vUv).rgb;
    float lum = max(t.r, max(t.g, t.b));
    oColor = vec4(uColor.rgb * (0.75 + 0.5 * lum), lum * uColor.a);   // 짙은 속은 조금 밝게, 가장자리는 옅게
}
)";
constexpr int SMOKE_UNIT = 13;   // 장면 셰이더가 쓰지 않는 텍스처 유닛
struct SmokeGpu { bool tried = false; GLuint prog = 0, vao = 0, tex = 0; GLint mvp = -1, uv = -1, color = -1, sampler = -1; } smokeGpu;

bool smokeReady() {
    if (smokeGpu.tried) return smokeGpu.prog != 0;
    smokeGpu.tried = true;
    const auto compile = [](GLenum type, const char* src) {
        const GLuint sh = glCreateShader(type);
        glShaderSource(sh, 1, &src, nullptr);
        glCompileShader(sh);
        GLint ok = 0;
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[1024]; glGetShaderInfoLog(sh, sizeof(log), nullptr, log); std::cerr << "[pubg] 연기 셰이더 실패: " << log << "\n"; }
        return sh;
    };
    const GLuint vs = compile(GL_VERTEX_SHADER, SMOKE_VS), fs = compile(GL_FRAGMENT_SHADER, SMOKE_FS);
    smokeGpu.prog = glCreateProgram();
    glAttachShader(smokeGpu.prog, vs);
    glAttachShader(smokeGpu.prog, fs);
    glLinkProgram(smokeGpu.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(smokeGpu.prog, GL_LINK_STATUS, &linked);
    smokeGpu.tex = loadTexture2D(std::string(DIR) + "smoke.jpg", true);
    if (!linked || !smokeGpu.tex) { glDeleteProgram(smokeGpu.prog); smokeGpu.prog = 0; return false; }
    smokeGpu.mvp = glGetUniformLocation(smokeGpu.prog, "uMVP");
    smokeGpu.uv = glGetUniformLocation(smokeGpu.prog, "uUv");
    smokeGpu.color = glGetUniformLocation(smokeGpu.prog, "uColor");
    smokeGpu.sampler = glGetUniformLocation(smokeGpu.prog, "uTex");
    const float quad[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    GLuint vbo = 0;
    glGenVertexArrays(1, &smokeGpu.vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(smokeGpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return true;
}

void drawEffects() {
    std::vector<const Puff*> soft;
    for (const auto& p : puffs) if (p.alpha > 0.0f) soft.push_back(&p);
    if (soft.empty() || !smokeReady()) return;
    const glm::vec3 eye = eyePosition();
    std::sort(soft.begin(), soft.end(), [&](const Puff* a, const Puff* b) { return glm::distance(a->pos, eye) > glm::distance(b->pos, eye); });
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(smokeGpu.prog);
    glUniform1i(smokeGpu.sampler, SMOKE_UNIT);
    glActiveTexture(GL_TEXTURE0 + SMOKE_UNIT);
    glBindTexture(GL_TEXTURE_2D, smokeGpu.tex);
    glBindVertexArray(smokeGpu.vao);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const Puff* p : soft) {
        const float k = p->t / p->life;
        const float size = p->size * (1.0f + p->grow * std::sqrt(k));                        // 처음 빨리, 갈수록 천천히 퍼진다
        const float a = p->alpha * (1.0f - k) * std::min(1.0f, p->t * 20.0f);              // 갈수록 옅어진다
        const int frame = std::min(31, static_cast<int>((k * 0.8f + glm::fract(p->seed * 0.13f) * 0.2f) * 32.0f));
        const glm::vec4 uv(1.0f / 8, 1.0f / 4, (frame % 8) / 8.0f, (frame / 8) / 4.0f);
        const glm::vec3 fwd = glm::normalize(p->pos - eye);
        const glm::vec3 side = glm::normalize(glm::cross(fwd, std::abs(fwd.y) > 0.98f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
        const glm::vec3 up = glm::cross(side, fwd);
        const float roll = p->seed + k * (glm::fract(p->seed) - 0.5f) * 1.5f;              // 천천히 돌며 퍼진다
        const glm::vec3 x = (cosf(roll) * side + sinf(roll) * up) * size, y = (-sinf(roll) * side + cosf(roll) * up) * size;
        const glm::mat4 mvp = sceneVP * glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(-fwd, 0), glm::vec4(p->pos, 1));
        glUniformMatrix4fv(smokeGpu.mvp, 1, GL_FALSE, glm::value_ptr(mvp));
        glUniform4fv(smokeGpu.uv, 1, glm::value_ptr(uv));
        glUniform4f(smokeGpu.color, p->color.r, p->color.g, p->color.b, a);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);   // render.cpp 가 넘겨준 상태로
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
}

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 480.0f, x = w * 0.5f, y = h * 0.5f;
    const float scopeFade = glm::smoothstep(0.75f, 1.0f, zoom);   // 총의 조준경이 눈앞까지 올라온 뒤 확대 화면으로
    if (hidden() && scopeFade < 1.0f) {
        // 길리 은신 화면: 아래와 옆 가장자리에 흔들리는 풀잎 다발, 옅은 녹색 기운. 켜질 때·꺼질 때 0.3초 동안 번진다
        const float now = static_cast<float>(globalTime);
        const float fade = std::min({1.0f, (cloakUntil - now) * 3.0f, (now - cloakUntil + CLOAK_TIME) * 3.0f}) * (1.0f - scopeFade);
        // 가장자리로 갈수록 짙어지는 녹갈색 그늘 (띠를 겹쳐 그라데이션)
        for (int i = 0; i < 10; ++i) {
            const float band = (i + 1) * 0.022f, al = 0.045f * fade;
            const glm::vec4 c(0.07f, 0.10f, 0.03f, al);
            b.rect(0, 0, static_cast<float>(w), h * band, c);
            b.rect(0, h * (1.0f - band), static_cast<float>(w), h * band, c);
            b.rect(0, 0, w * band * 0.6f, static_cast<float>(h), c);
            b.rect(w * (1.0f - band * 0.6f), 0, w * band * 0.6f, static_cast<float>(h), c);
        }
        // 잎 하나 (진격거 숲 잎 모양): 짙은 테두리 잎 위에 조금 작은 본색 잎, 가운데 잎맥
        const auto leaf = [&](glm::vec2 base, glm::vec2 dir, float L, glm::vec3 col, float alpha) {
            const glm::vec2 d = glm::normalize(dir), side(-d.y, d.x);
            const auto shape = [&](float scale, glm::vec3 c) {
                constexpr int SEG = 10;
                for (int k = 0; k < SEG; ++k) {
                    const float t0 = -1.0f + 2.0f * k / SEG, t1 = -1.0f + 2.0f * (k + 1) / SEG;
                    const auto wid = [&](float t) { return 0.42f * L * std::pow(std::max(1.0f - t * t, 0.0f), 0.75f) * (1.0f - 0.25f * t) * scale; };
                    const glm::vec2 m0 = base + d * L * (t0 + 1.0f), m1 = base + d * L * (t1 + 1.0f);
                    const glm::vec4 cc(c * (0.85f + 0.25f * (t1 + 1.0f) * 0.5f), alpha);   // 끝으로 갈수록 조금 밝게
                    b.tri(m0 - side * wid(t0), m0 + side * wid(t0), m1 + side * wid(t1), cc);
                    b.tri(m0 - side * wid(t0), m1 + side * wid(t1), m1 - side * wid(t1), cc);
                }
            };
            shape(1.0f, col * 0.55f);
            shape(0.78f, col);
            const glm::vec2 r0 = base + d * L * 0.1f, r1 = base + d * L * 1.8f;
            const float rib = std::max(0.8f, L * 0.025f);
            b.tri(r0 - side * rib, r0 + side * rib, r1, glm::vec4(col * 0.6f, alpha));
        };
        const glm::vec3 tone[5] = {{0.09f, 0.20f, 0.06f}, {0.15f, 0.29f, 0.07f}, {0.22f, 0.37f, 0.09f}, {0.36f, 0.48f, 0.12f}, {0.30f, 0.33f, 0.12f}};
        // 두건: 화면 위 가장자리에서 늘어진 잎 (뒤 줄은 크고 어둡게, 앞 줄은 작고 밝게). 양쪽 모서리 쪽이 더 깊게 내려온다
        for (int layer = 0; layer < 2; ++layer)
            for (int i = 0; i < 46; ++i) {
                const float u = (i + 0.5f * layer + 0.4f * glm::fract(i * 0.618f)) / 46.0f;
                const float r = glm::fract(i * 0.7549f + layer * 0.31f);
                const float edge = std::pow(std::abs(u - 0.5f) * 2.0f, 1.6f);
                const float L = h * (0.035f + 0.03f * r) * (layer ? 0.8f : 1.0f) * fade;
                const float drop = h * (0.01f + 0.16f * edge + 0.03f * r) * fade;
                const float sway = sinf(now * 1.7f + i * 0.9f + layer) * 0.15f;
                const glm::vec2 base(w * u, h + 6.0f - drop);
                leaf(base, {sway + (u - 0.5f) * 0.9f + (r - 0.5f) * 0.8f, -1.0f}, L, tone[(i + layer * 2) % 5] * (layer ? 1.1f : 0.8f), 0.97f * fade);
                if (edge > 0.15f) leaf(base + glm::vec2(0, drop * 0.5f), {(r - 0.5f) * 1.6f, -1.0f}, L * 0.9f, tone[(i * 3) % 5] * 0.85f, 0.97f * fade);
            }
        // 양옆·아래 모서리: 안쪽 위로 뻗은 잎 다발
        for (int i = 0; i < 80; ++i) {
            const float t = glm::fract(i * 0.618034f), r = glm::fract(i * 0.754878f);
            glm::vec2 base, in;
            if (t < 0.5f) { base = {w * (t < 0.25f ? t / 0.25f * 0.26f : 1.0f - (t - 0.25f) / 0.25f * 0.26f), -6.0f}; in = {0, 1}; }
            else if (t < 0.75f) { base = {-6.0f, h * 0.65f * (t - 0.5f) / 0.25f}; in = {1, 0.25f}; }
            else { base = {w + 6.0f, h * 0.65f * (t - 0.75f) / 0.25f}; in = {-1, 0.25f}; }
            const glm::vec2 side(in.y, -in.x);
            const float corner = 1.0f - std::min(base.x / w, 1.0f - base.x / w) * 2.0f;
            const float L = h * (0.035f + 0.04f * r) * (0.7f + 0.6f * corner) * fade;
            const float sway = sinf(now * 2.1f + i * 1.7f) * 0.12f + (r - 0.5f) * 1.1f;
            leaf(base, in + side * sway, L, tone[i % 5], 0.97f * fade);
        }
    }
    const glm::vec4 white(0.88f, 0.92f, 0.84f, 1.0f);
    drawText(b, 18 * ui, 20 * ui, ui, "KAR98K  " + std::to_string(ammo) + " / 5", white);
    if (hidden()) drawTextCentered(b, x, y + 38 * ui, ui, "GHILLIE ACTIVE", white);
    if (pinHeld && grenade == Throwable::Held)
        b.rect(x - 22 * ui, y - 28 * ui, 44 * ui * glm::clamp(pinT / PIN_HOLD, 0.0f, 1.0f), 3 * ui, white);
    if (grenade == Throwable::Armed || grenade == Throwable::Thrown)
        drawTextCentered(b, x, y - 40 * ui, ui, "GRENADE " + std::to_string(static_cast<int>(ceilf(fuse))), white);
    if (usingKit())
        b.rect(x - 27 * ui, y - 28 * ui, 54 * ui * (1.0f - healT / HEAL_TIME), 3 * ui, white);
}

AbilityDef definition() {
    AbilityDef d{};
    d.id = 11;
    d.name = "BATTLEGROUNDS";
    d.help = "LMB KAR98K  HOLD RMB SCOPE  R RELOAD\nQ GHILLIE  E GRENADE  HOLD SHIFT FIRST AID";
    d.lmb = primary;
    d.rmb = aimRifle;
    d.q = cloak;
    d.e = grenadeKey;
    d.shift = startHeal;
    d.release = release;
    d.reload = reload;
    d.cameraFovOverride = fovOverride;
    d.hidesFromEnemies = hidden;
    d.canUnequip = canUnequip;
    d.update = tick;
    d.unequip = clearActive;
    d.enterRoom = clearActive;
    d.reset = reset;
    d.drawHand = drawHand;
    d.drawWorld = drawWorld;
    d.drawEffects = drawEffects;
    d.drawHud = drawHud;
    return d;
}
}

REGISTER_ABILITY(definition());
