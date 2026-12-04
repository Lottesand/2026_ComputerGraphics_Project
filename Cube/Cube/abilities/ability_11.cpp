#include "cube.h"
#include <array>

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
    if (zoom < 0.99f) spawnSparks(eye + forwardDir() * 1.0f + right * 0.24f * (1.0f - aimBlend()) - glm::vec3(0, 0.14f, 0), {1.0f, 0.72f, 0.3f}, 6, 1.4f);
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
    spawnSparks(glm::mix(eye, end, fraction), blastColor, 7, 2.3f);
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

const std::array<Mesh, 3>& ghillieFibers() {
    static const auto meshes = [] {
        std::array<std::vector<float>, 3> vertices;
        for (int i = 0; i < 138; ++i) {
            const float angle = i * 2.39996f;
            const glm::vec3 radial(cosf(angle), sinf(angle), 0), tangent(-radial.y, radial.x, 0);
            const float spread = glm::fract(i * 0.618034f);
            const float z = glm::mix(-0.48f, 0.34f, glm::fract(i * 0.75488f));
            const glm::vec3 base = radial * 0.48f + glm::vec3(0, 0, z);
            const glm::vec3 middle = base + radial * (0.12f + spread * 0.13f)
                + glm::vec3(0, -0.06f, -0.06f - spread * 0.06f);
            const glm::vec3 tip = middle + radial * (0.03f + spread * 0.1f)
                + tangent * (spread - 0.5f) * 0.22f + glm::vec3(0, -0.15f, -0.04f);
            const glm::vec3 width = tangent * (0.009f + spread * 0.032f);
            const auto ribbon = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
                auto& data = vertices[i % 3];
                for (auto p : {a, b, c}) pushVert(data, p, radial);
                for (auto p : {a, c, b}) pushVert(data, p, -radial);
            };
            ribbon(base - width, base + width, middle + width);
            ribbon(base - width, middle + width, middle - width);
            ribbon(middle - width, middle + width, tip);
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
    const Material fiber[3] = {
        {{0.28f, 0.32f, 0.18f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN},
        {{0.39f, 0.41f, 0.25f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN},
        {{0.45f, 0.41f, 0.28f}, 0.02f, 10.0f, 0.0f, PAT_PLAIN}
    };
    const glm::mat4 sleeve = glm::rotate(arm * TRS({0, 0, -0.55f * ARM_SIZE}, glm::vec3(0.40f * ARM_THICK / 1.3f, 0.38f * ARM_THICK / 1.3f, 0.75f) * ARM_SIZE),
        sinf(globalTime * 5.0f + held.x * 6.0f) * 0.11f, {0, 0, 1});
    for (int i = 0; i < 3; ++i) drawMesh(ghillieFibers()[i], sleeve, fiber[i]);
}

// 세열 수류탄: 높이 1 모델을 size 높이로, 가운데가 원점
void drawGrenade(const glm::mat4& pose, float size) {
    drawModel(part("grenade"), pose * glm::scale(glm::mat4(1), glm::vec3(size)), modelMaterial());
}

void drawMuzzleFlash(const glm::mat4& pose, glm::vec3 origin) {
    if (flashT <= 0.0f) return;
    const float f = flashT / FLASH_TIME;
    const Material hot{{1.0f, 0.8f, 0.29f}, 0.0f, 8.0f, 4.6f * f, PAT_PLAIN};
    const Material flame{blastColor, 0.0f, 8.0f, 3.3f * f, PAT_PLAIN};
    rounded(pose, origin + glm::vec3(0, 0, -0.065f), {0.15f * f, 0.12f * f, 0.26f * f}, hot);
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * PI * i / 6.0f + globalTime * 9.0f;
        const glm::vec3 offset(cosf(a) * 0.19f, sinf(a) * 0.14f, -0.19f);
        roundedLink(pose, origin, origin + offset * f, 0.036f * f, flame);
    }
}


void drawHand(const glm::mat4& invView, float bx, float by) {
    if (zoom >= 0.99f) return;
    const float ads = aimBlend();
    const glm::mat4 view = glm::translate(invView, {bx * 0.7f, by * 0.7f, 0});
    if (usingKit()) {
        // 구급상자를 두 손으로 앞에 들고, 쓰는 동안 조금씩 흔든다
        const float k = 1.0f - healT / HEAL_TIME;
        const glm::vec3 kit(0.10f, -0.21f + 0.015f * sinf(k * 18.0f), -0.58f);
        drawModel(part("medkit"), glm::rotate(glm::translate(view, kit), 0.25f, {0, 1, 0})
            * glm::scale(glm::mat4(1), glm::vec3(0.24f)), modelMaterial());
        drawArm(view, {0.48f, -0.62f, -0.22f}, kit + glm::vec3(0.15f, -0.05f, -0.02f), 1.0f, 1.4f);
        drawArm(view, {-0.36f, -0.62f, -0.22f}, kit + glm::vec3(-0.15f, -0.05f, 0.02f), -1.0f, 1.4f);
        return;
    }
    if (holdingGrenade()) {
        const glm::vec3 center(0.265f, -0.28f, -0.72f);
        drawGrenade(glm::rotate(glm::translate(view, center), -0.18f, {0, 0, 1}), 0.2f);
        drawArm(view, {0.56f, -0.58f, -0.37f}, center + glm::vec3(0.035f, -0.075f, 0.03f), 1.0f, 0.3f);
        const float pull = pinHeld ? glm::clamp(pinT / PIN_HOLD, 0.0f, 1.0f) : 0.0f;
        drawArm(view, {-0.48f, -0.58f, -0.37f},
            glm::mix(glm::vec3(-0.05f, -0.30f, -0.70f), center + glm::vec3(-0.09f, 0.05f, 0.01f), pull), -1.0f);
        return;
    }
    // 배그 1인칭처럼: 총을 시선과 거의 평행하게 낮게 들어 총구가 화면 가운데 조금 아래, 개머리 쪽은 화면 오른쪽 아래 끝
    const float reloadK = reloadT > 0 ? sinf(PI * reloadT / 1.75f) : 0.0f;
    const float kick = 0.07f * glm::smoothstep(0.62f, 0.86f, boltT);
    const float boltMove = boltT > 0.0f ? sinf(PI * boltT / 0.86f) : 0.0f;
    const float hip = 1.0f - ads;
    // 조준: 조준경 축(총 기준 x -0.0095, y 0.167)이 눈높이로, 접안렌즈(z 0.114)가 눈앞 0.22 에 오게
    const glm::vec3 shift(-0.0755f * ads, 0.083f * ads - 0.06f * reloadK, kick + 0.226f * ads);
    // 노리쇠 때 총을 앞·아래로 조금 내밀어, 손잡이를 당기는 오른손이 카메라에 너무 붙지 않게
    const glm::vec3 boltPush = glm::vec3(0.0f, -0.04f, -0.12f) * boltMove * hip;
    // 노리쇠를 당길 때·재장전할 때 총을 오른쪽으로 눕힌다 (재장전은 탄창 구멍이 보이게 더 많이)
    const glm::mat4 local = glm::translate(glm::mat4(1), glm::vec3(0.085f, -0.25f, -0.56f) + shift + boltPush)
        * glm::rotate(glm::mat4(1), 0.035f * hip, {0, 1, 0})
        * glm::rotate(glm::mat4(1), 0.03f * hip - 0.06f * kick / 0.07f, {1, 0, 0})
        * glm::rotate(glm::mat4(1), -(0.22f * boltMove + 0.55f * reloadK) * hip, {0, 0, 1});
    const glm::mat4 rifle = view * local;
    const auto onRifle = [&](glm::vec3 p) { return glm::vec3(local * glm::vec4(p, 1.0f)); };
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

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 480.0f, x = w * 0.5f, y = h * 0.5f;
    const float scopeFade = glm::smoothstep(0.75f, 1.0f, zoom);   // 총의 조준경이 눈앞까지 올라온 뒤 확대 화면으로
    if (scopeFade > 0.0f) {
        const glm::vec2 center(x, y);
        const float r = h * 0.35f;
        const auto ring = [&](float inner, float outer, glm::vec4 color, float highlight) {
            constexpr int segments = 80;
            for (int i = 0; i < segments; ++i) {
                const float a = PI * 2 * i / segments, c = PI * 2 * (i + 1) / segments;
                const glm::vec2 p(cosf(a), sinf(a)), q(cosf(c), sinf(c));
                const glm::vec4 shade = glm::vec4(glm::vec3(color) + highlight * std::max(0.0f, p.y), color.a * scopeFade);
                b.tri(center + p * inner, center + p * outer, center + q * outer, shade);
                b.tri(center + p * inner, center + q * outer, center + q * inner, shade);
            }
        };
        ring(r * 1.32f, static_cast<float>(w + h), {0.025f, 0.027f, 0.03f, 0.73f}, 0.0f);
        ring(r * 1.20f, r * 1.32f, {0.10f, 0.11f, 0.115f, 1.0f}, 0.055f);
        ring(r * 1.07f, r * 1.20f, {0.15f, 0.16f, 0.17f, 1.0f}, 0.075f);
        ring(r, r * 1.07f, {0.027f, 0.031f, 0.033f, 1.0f}, 0.02f);
        ring(r * 0.97f, r, {0.065f, 0.079f, 0.080f, 0.66f}, 0.0f);
        const glm::vec4 reticle(0.065f, 0.069f, 0.069f, 0.94f * scopeFade);
        const float thickness = std::max(1.0f, 1.1f * ui);
        b.rect(x - r * 0.79f, y - thickness * 0.5f, r * 1.58f, thickness, reticle);
        b.rect(x - thickness * 0.5f, y - r * 0.79f, thickness, r * 1.58f, reticle);
        for (int i = 1; i <= 4; ++i) {
            const float mark = y - r * (0.15f + 0.12f * i);
            const float half = r * (0.025f + 0.009f * i);
            b.rect(x - half, mark, 2 * half, thickness, reticle);
        }
    }

    if (flashT > 0.0f && scopeFade > 0.0f) {
        const float f = flashT / FLASH_TIME;
        const glm::vec2 core(x, y - h * 0.10f);
        const glm::vec4 flame(1.0f, 0.61f, 0.21f, 0.73f * f * scopeFade);
        for (int i = 0; i < 9; ++i) {
            const float a = PI * 2.0f * i / 9.0f + globalTime * 8.0f;
            const glm::vec2 radial(cosf(a), sinf(a)), side(-radial.y, radial.x);
            const float length = h * (0.065f + 0.032f * (i % 3)) * f;
            b.tri(core - side * length * 0.23f, core + radial * length, core + side * length * 0.23f, flame);
        }
    }
    if (hidden() && scopeFade < 1.0f) {
        // 길리 은신 화면: 아래와 옆 가장자리에 흔들리는 풀잎 다발, 옅은 녹색 기운. 켜질 때·꺼질 때 0.3초 동안 번진다
        const float now = static_cast<float>(globalTime);
        const float fade = std::min({1.0f, (cloakUntil - now) * 3.0f, (now - cloakUntil + CLOAK_TIME) * 3.0f}) * (1.0f - scopeFade);
        b.rect(0, 0, static_cast<float>(w), static_cast<float>(h), {0.10f, 0.17f, 0.05f, 0.10f * fade});
        const glm::vec3 shade[3] = {{0.16f, 0.21f, 0.08f}, {0.27f, 0.31f, 0.14f}, {0.36f, 0.33f, 0.18f}};
        for (int i = 0; i < 120; ++i) {
            const float t = glm::fract(i * 0.618034f), r = glm::fract(i * 0.754878f);
            // 둘레를 아래 60%, 양옆 아래쪽 20%씩으로 나눈다
            glm::vec2 base, in;
            if (t < 0.6f) { base = {w * t / 0.6f, 0.0f}; in = {0, 1}; }
            else if (t < 0.8f) { base = {0.0f, h * 0.55f * (t - 0.6f) / 0.2f}; in = {1, 0}; }
            else { base = {static_cast<float>(w), h * 0.55f * (t - 0.8f) / 0.2f}; in = {-1, 0}; }
            const glm::vec2 side(in.y, -in.x);
            const float corner = 1.0f - std::min(base.x / w, 1.0f - base.x / w) * 2.0f;
            const float len = h * (0.05f + 0.11f * r) * (0.7f + 0.8f * corner) * fade;
            const float sway = sinf(now * 2.3f + i * 1.7f) * 0.18f + (r - 0.5f) * 0.7f;
            const glm::vec2 tip = base + (in + side * sway) * len;
            const float half = h * (0.006f + 0.008f * r);
            b.tri(base - side * half, base + side * half, tip, glm::vec4(shade[i % 3], 0.92f * fade));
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
    d.drawHud = drawHud;
    return d;
}
}

REGISTER_ABILITY(definition());
