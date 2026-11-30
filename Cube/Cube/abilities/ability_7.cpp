// 능력 7: 파이어볼, 엉덩이 찍기, 거대화 버섯, 슈퍼 스타, 멀리뛰기
#include "../cube.h"

namespace {

constexpr float MEGA_SCALE = 2.30f;
constexpr float MEGA_TIME = 8.0f;
constexpr float MEGA_BITE_TIME = 0.22f;
constexpr float MEGA_GROW_TIME = 0.64f;
constexpr float MEGA_SHRINK_TIME = 0.65f;
constexpr float STAR_TIME = 4.0f;
constexpr float POUND_FALL_SPEED = 24.0f;
constexpr float POUND_RADIUS = 6.0f;
constexpr float MEGA_POUND_RADIUS = 12.0f;
constexpr float LAND_EFFECT_TIME = 0.46f;
constexpr float BOUNCE_SPEED = 8.6f;

const Material red{glm::vec3(0.80f, 0.10f, 0.08f), 0.30f, 25.0f, 0.0f, PAT_PLAIN};
const Material glove{glm::vec3(0.90f, 0.89f, 0.83f), 0.22f, 23.0f, 0.0f, PAT_PLAIN};
const Material ember{glm::vec3(1.0f, 0.42f, 0.06f), 0.24f, 19.0f, 1.8f, PAT_PLAIN};
const Material gold{glm::vec3(1.0f, 0.83f, 0.20f), 0.35f, 24.0f, 0.9f, PAT_PLAIN};

enum class Pound { None, Roll, Drop };
struct Fireball { glm::vec3 pos, vel; float life; int bounces; };
struct Impact { glm::vec3 center; float radius; float age = 0.0f; };

std::vector<Fireball> fireballs;
std::vector<Impact> impacts;
Pound pound = Pound::None;
glm::vec3 previousFeet{};
glm::mat3 orientation{1.0f};
float flipDuration = 0.0f, flipElapsed = 0.0f;
float megaTime = 0.0f, starTime = 0.0f, throwPose = 0.0f, powerPose = 0.0f;
float megaBite = 0.0f, growth = 0.0f;
float megaReadyAt = 0.0f, starReadyAt = 0.0f, fireReadyAt = 0.0f, jumpReadyAt = 0.0f;
float contactReadyAt = 0.0f;
float sparkleWait = 0.0f;

float growthAmount(float progress) { return glm::smoothstep(0.0f, MEGA_GROW_TIME, progress); }
float megaAmount() {
    return growthAmount(growth) * glm::smoothstep(0.0f, MEGA_SHRINK_TIME, megaTime);
}
float bodyScale() { return glm::mix(1.0f, MEGA_SCALE, megaAmount()); }
float jumpMul() { return 1.37f; }
float moveMul() { return starTime > 0.0f ? 1.90f : 1.0f; }

glm::vec3 flatForward() { return {sinf(player.yaw), 0.0f, -cosf(player.yaw)}; }

glm::vec3 moveWish() {
    const auto pressed = [](int key) { return glfwGetKey(gWindow, key) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 forward = flatForward();
    const glm::vec3 right = glm::cross(forward, glm::vec3(0, 1, 0));
    const glm::vec3 wish = forward * (pressed(GLFW_KEY_W) - pressed(GLFW_KEY_S)) +
        right * (pressed(GLFW_KEY_D) - pressed(GLFW_KEY_A));
    return glm::length(wish) > 0.01f ? glm::normalize(wish) : forward;
}

void fire() {
    if (globalTime < fireReadyAt || pound != Pound::None) return;
    fireReadyAt = globalTime + 0.40f;
    throwPose = 0.19f;
    const glm::vec3 eye = eyePosition(), aim = forwardDir();
    const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0, 1, 0));
    glm::vec3 pos = eye + aim * 0.55f + right * 0.23f - glm::vec3(0, 0.19f, 0);
    float stop;
    if (segmentBlocked(eye, pos, &stop)) pos = glm::mix(eye, pos, std::max(0.0f, stop - 0.03f));
    fireballs.push_back({pos, glm::normalize(eye + aim * 22.0f - pos) * 19.0f, 2.5f, 2});
    spawnSparks(pos, ember.color, 8, 2.5f);
}

void tickFire(float dt) {
    for (auto& shot : fireballs) {
        const glm::vec3 start = shot.pos;
        const glm::vec3 next = start + shot.vel * dt;
        shot.vel.y -= 15.0f * dt;
        float stop;
        const bool blocked = segmentBlocked(start, next, &stop);
        const glm::vec3 end = glm::mix(start, next, std::min(1.0f, stop));
        Enemy* target = nullptr;
        float nearest = 1e8f;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(start, end, enemy.pos, ENEMY_R + 0.11f, ENEMY_H)) continue;
            const float depth = glm::dot(enemy.pos - start, end - start);
            if (depth >= nearest) continue;
            target = &enemy;
            nearest = depth;
        }
        if (target) {
            damageEnemy(*target, 0.6f, glm::normalize(shot.vel));
            spawnSparks(target->pos + glm::vec3(0, 0.9f, 0), ember.color, 12, 4.0f);
            shot.life = 0.0f;
            continue;
        }
        shot.pos = end;
        shot.life -= dt;
        if (!blocked) continue;
        spawnSparks(end, ember.color, 9, 3.0f);
        const float ground = groundHeightAt(end + glm::vec3(0, 0.03f, 0), 0.04f);
        if (shot.bounces > 0 && shot.vel.y < 0.0f && fabsf(end.y - ground) < 0.05f) {
            --shot.bounces;
            shot.pos.y = ground + 0.05f;
            shot.vel.y = 4.5f;
        } else {
            shot.life = 0.0f;
        }
    }
    fireballs.erase(std::remove_if(fireballs.begin(), fireballs.end(),
        [](const Fireball& shot) { return shot.life <= 0.0f; }), fireballs.end());
}

void impact(Enemy* landedOn) {
    const bool mega = bodyScale() > 1.01f;
    const float radius = mega ? MEGA_POUND_RADIUS : POUND_RADIUS;
    const glm::vec3 center = player.pos + glm::vec3(0, 0.12f, 0);
    impacts.push_back({center, radius});
    spawnSparks(center, mega ? gold.color : glove.color, mega ? 54 : 25, mega ? 12.0f : 7.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, 0.65f, 0);
        const glm::vec3 delta = target - center;
        const float distance = glm::length(delta);
        if (&enemy != landedOn && (distance > radius || segmentBlocked(center, target))) continue;
        const float damage = &enemy == landedOn ? (mega ? 2.5f : 1.5f) : (mega ? 1.0f : 0.5f);
        damageEnemy(enemy, damage, distance > 0.01f ? delta / distance : flatForward());
    }
    player.landDip = mega ? 0.27f : 0.14f;
    if (mega) player.camRoll = 0.025f;
    pound = Pound::None;
}

void startPound() {
    if (player.onGround || pound != Pound::None) return;
    const float ground = groundHeightAt(player.pos, PLAYER_R * bodyScale() * 0.7f);
    const float height = std::max(0.0f, player.pos.y - ground);
    flipDuration = std::min(0.30f, height * 0.30f);
    flipElapsed = 0.0f;
    pound = flipDuration < 0.09f ? Pound::Drop : Pound::Roll;
    releaseGrapple();
    slideT = 0.0f;
    player.vel = glm::vec3(0, pound == Pound::Roll ? glm::clamp(player.vel.y, -0.6f, 1.5f) : -POUND_FALL_SPEED, 0);
    previousFeet = player.pos;
}

float cameraPitchOffset() {
    if (pound != Pound::Roll || flipDuration <= 0.0f) return 0.0f;
    const float progress = glm::clamp(flipElapsed / flipDuration, 0.0f, 1.0f);
    return -0.20f * sinf(PI * progress);
}

glm::vec3 starColor(float offset) {
    const float phase = globalTime * 7.0f + offset;
    return glm::vec3(0.63f) + 0.36f * glm::vec3(
        cosf(phase), cosf(phase + 2.0f * PI / 3.0f), cosf(phase - 2.0f * PI / 3.0f));
}

Enemy* stompTarget() {
    if (player.pos.y >= previousFeet.y - 0.001f) return nullptr;
    Enemy* target = nullptr;
    float topHit = -1e8f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const float top = enemy.pos.y + ENEMY_H;
        if (top <= topHit || previousFeet.y < top - 0.07f || player.pos.y > top + 0.04f) continue;
        const float t = glm::clamp((previousFeet.y - top) / (previousFeet.y - player.pos.y), 0.0f, 1.0f);
        const glm::vec3 crossing = glm::mix(previousFeet, player.pos, t);
        const float radius = PLAYER_R * bodyScale() + ENEMY_R;
        if (glm::length(glm::vec2(crossing.x - enemy.pos.x, crossing.z - enemy.pos.z)) > radius) continue;
        if (segmentBlocked(crossing + glm::vec3(0, 0.08f, 0), enemy.pos + glm::vec3(0, ENEMY_H - 0.1f, 0))) continue;
        target = &enemy;
        topHit = top;
    }
    return target;
}

void tickPoundAndStomp(float dt) {
    if (pound != Pound::Roll) {
        if (Enemy* target = stompTarget()) {
            player.pos.y = target->pos.y + ENEMY_H + 0.03f;
            if (pound == Pound::Drop) impact(target);
            else {
                damageEnemy(*target, 1.0f, glm::vec3(0, -1, 0));
                spawnSparks(player.pos, gold.color, 12, 5.0f);
            }
            player.vel.y = BOUNCE_SPEED;
            player.onGround = false;
            return;
        }
    }
    if (pound == Pound::None) return;
    if (player.onGround) {
        impact(nullptr);
        return;
    }
    if (pound == Pound::Roll) {
        flipElapsed += dt;
        if (flipElapsed >= flipDuration) pound = Pound::Drop;
    }
    player.vel.x = player.vel.z = 0.0f;
    player.vel.y = pound == Pound::Drop ? -POUND_FALL_SPEED : glm::clamp(player.vel.y, -0.6f, 1.5f);
}

bool canGrow(float scale) {
    const float radius = PLAYER_R * scale;
    const glm::vec3 feet = player.pos;
    const float edge = ROOM_HALF - radius;
    if (fabsf(feet.x) > edge || fabsf(feet.z) > edge || feet.y + PLAYER_H * scale >= 2.0f * ROOM_HALF)
        return false;
    const glm::vec3 mn = feet - glm::vec3(radius, 0, radius);
    const glm::vec3 mx = feet + glm::vec3(radius, PLAYER_H * scale, radius);
    for (const auto& box : boxes) {
        if (box.solid && glm::all(glm::lessThan(mn, box.bmax() - glm::vec3(0.004f))) &&
            glm::all(glm::greaterThan(mx, box.bmin() + glm::vec3(0.004f)))) return false;
    }
    return true;
}

void startMega() {
    if (globalTime < megaReadyAt || !canGrow(MEGA_SCALE)) return;
    megaTime = MEGA_TIME;
    megaBite = MEGA_BITE_TIME;
    growth = 0.0f;
    megaReadyAt = globalTime + 18.0f;
}

void startStar() {
    if (globalTime < starReadyAt) return;
    starTime = STAR_TIME;
    starReadyAt = globalTime + 20.0f;
    powerPose = 0.36f;
    spawnSparks(eyePosition(), gold.color, 25, 5.0f);
}

bool blocksDamage(glm::vec3, Bullet*) { return starTime > 0.0f; }

void longJump() {
    if (!player.onGround || globalTime < jumpReadyAt || pound != Pound::None || grap.active) return;
    jumpReadyAt = globalTime + 0.65f;
    slideT = 0.0f;
    player.onGround = false;
    player.vel = moveWish() * 13.0f + glm::vec3(0, 5.6f, 0);
    spawnSparks(player.pos + glm::vec3(0, 0.1f, 0), glove.color, 10, 2.5f);
}

void tickContact() {
    if ((bodyScale() <= 1.01f && starTime <= 0.0f) || globalTime < contactReadyAt) return;
    bool hit = false;
    const glm::vec3 center = player.pos + glm::vec3(0, PLAYER_H * bodyScale() * 0.5f, 0);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const glm::vec3 offset = target - center;
        const glm::vec3 flat(offset.x, 0, offset.z);
        const float distance = glm::length(flat);
        if (distance > PLAYER_R * bodyScale() + ENEMY_R + 0.18f ||
            fabsf(offset.y) > (PLAYER_H * bodyScale() + ENEMY_H) * 0.5f || segmentBlocked(center, target)) continue;
        const glm::vec3 direction = distance > 0.01f ? flat / distance : flatForward();
        damageEnemy(enemy, starTime > 0.0f ? 1.2f : 0.8f, direction);
        if (enemy.alive) {
            const glm::vec3 knock = direction * 0.8f;
            if (!segmentBlocked(target, target + knock)) enemy.pos += knock;
            enemy.vy = std::max(enemy.vy, 3.5f);
        }
        hit = true;
    }
    if (hit) contactReadyAt = globalTime + 0.32f;
}

void clearRoom() {
    fireballs.clear();
    impacts.clear();
    pound = Pound::None;
    megaTime = starTime = throwPose = powerPose = 0.0f;
    megaBite = growth = 0.0f;
    sparkleWait = 0.0f;
    orientation = worldOrient;
    previousFeet = player.pos;
}

void reset() {
    clearRoom();
    megaReadyAt = starReadyAt = fireReadyAt = jumpReadyAt = contactReadyAt = 0.0f;
}

void tick(float dt) {
    if (orientation != worldOrient) clearRoom();
    megaTime = std::max(0.0f, megaTime - dt);
    if (megaTime > 0.0f && growth < MEGA_GROW_TIME) {
        const float chewing = megaBite;
        megaBite = std::max(0.0f, megaBite - dt);
        if (chewing > 0.0f && megaBite <= 0.0f)
            spawnSparks(eyePosition(), gold.color, 22, 3.6f);
        const float next = std::min(MEGA_GROW_TIME, growth + std::max(0.0f, dt - chewing));
        if (next > growth && canGrow(glm::mix(1.0f, MEGA_SCALE, growthAmount(next)))) growth = next;
    }
    starTime = std::max(0.0f, starTime - dt);
    throwPose = std::max(0.0f, throwPose - dt);
    powerPose = std::max(0.0f, powerPose - dt);
    if (starTime > 0.0f) {
        sparkleWait -= dt;
        if (sparkleWait <= 0.0f) {
            sparkleWait = 0.055f;
            spawnSparks(player.pos + glm::vec3(0, 0.65f * bodyScale(), 0) - flatForward() * 0.46f,
                starColor(0.0f), 3, 2.1f);
        }
    }
    for (auto& effect : impacts) effect.age += dt;
    impacts.erase(std::remove_if(impacts.begin(), impacts.end(),
        [](const Impact& effect) { return effect.age >= LAND_EFFECT_TIME; }), impacts.end());
    tickPoundAndStomp(dt);
    previousFeet = player.pos;
    tickFire(dt);
    tickContact();
}

void part(const glm::mat4& pose, glm::vec3 pos, glm::vec3 scale, const Material& material) {
    drawMesh(cubeMesh, pose * TRS(pos, scale), material);
}

const Mesh& ballMesh() {
    static const Mesh mesh = [] {
        std::vector<float> v;
        constexpr int rings = 10, sides = 20;
        const auto point = [](int ring, int side) {
            const float t = PI * ring / rings, a = 2.0f * PI * side / sides;
            return glm::vec3(sinf(t) * cosf(a), cosf(t), sinf(t) * sinf(a)) * 0.5f;
        };
        const auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            for (const auto p : {a, b, c}) pushVert(v, p, glm::normalize(p));
        };
        for (int r = 0; r < rings; ++r)
            for (int s = 0; s < sides; ++s) {
                const auto a = point(r, s), b = point(r, s + 1), c = point(r + 1, s + 1), d = point(r + 1, s);
                if (r != 0) tri(a, b, c);
                if (r != rings - 1) tri(a, c, d);
            }
        return uploadMesh(v);
    }();
    return mesh;
}

const Mesh& starMesh() {
    static const Mesh mesh = [] {
        std::vector<float> v;
        const auto point = [](int i, float z) {
            const float angle = PI * 0.5f + PI * i / 5.0f;
            const float r = i % 2 == 0 ? 0.145f : 0.068f;
            return glm::vec3(cosf(angle) * r, sinf(angle) * r, z);
        };
        for (int i = 0; i < 10; ++i) {
            const int j = i + 1;
            pushTri(v, {0, 0, 0.033f}, point(i, 0.021f), point(j, 0.021f));
            pushTri(v, {0, 0, -0.033f}, point(j, -0.021f), point(i, -0.021f));
            pushQuad(v, point(i, -0.021f), point(j, -0.021f), point(j, 0.021f), point(i, 0.021f));
        }
        return uploadMesh(v);
    }();
    return mesh;
}

void drawWorld() {
    if (shadowPass) return;
    for (const auto& shot : fireballs) {
        drawMesh(ballMesh(), TRS(shot.pos, {0.35f, 0.35f, 0.35f}), ember);
        drawMesh(ballMesh(), TRS(shot.pos - glm::normalize(shot.vel) * 0.24f, {0.19f, 0.19f, 0.19f}), gold);
    }
    for (const auto& effect : impacts) {
        const float t = effect.age / LAND_EFFECT_TIME;
        const float radius = effect.radius * (1.0f - (1.0f - t) * (1.0f - t));
        Material wave = gold;
        wave.emissive *= 1.0f - t;
        wave.color *= 1.0f - 0.65f * t;
        for (int i = 0; i < 20; ++i) {
            const float a = 2.0f * PI * i / 20.0f;
            const glm::vec3 p = effect.center + glm::vec3(sinf(a) * radius, 0, cosf(a) * radius);
            drawMesh(cubeMesh, TRS(p, {0.17f + 0.62f * t, 0.05f + 0.04f * (1.0f - t), 0.17f + 0.62f * t}), wave);
        }
    }
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const float grown = megaAmount();
    const float scale = glm::mix(1.0f, 1.52f, grown);
    const float bite = megaBite > 0.0f ? 1.0f - megaBite / MEGA_BITE_TIME : 0.0f;
    const float punch = throwPose > 0.0f ? sinf(PI * throwPose / 0.19f) : 0.0f;
    const float tuck = pound == Pound::Roll && flipDuration > 0.0f
        ? sinf(PI * glm::clamp(flipElapsed / flipDuration, 0.0f, 1.0f)) : 0.0f;
    const float tucked = pound == Pound::None ? 0.0f : 0.06f + 0.12f * tuck;
    for (const float side : {-1.0f, 1.0f}) {
        const float reach = side > 0.0f ? punch : 0.0f;
        const float handWidth = glm::mix(0.31f, 0.39f, grown);
        const float eat = side > 0.0f ? bite : 0.0f;
        glm::mat4 pose = glm::translate(view, glm::vec3(side * (handWidth - 0.09f * reach - 0.06f * tuck - 0.13f * eat) + bx,
            -0.30f - by + 0.055f * reach - tucked + 0.12f * eat, -0.61f - 0.21f * reach + 0.17f * eat));
        pose = glm::rotate(pose, side * tuck * 0.55f, glm::vec3(0, 0, 1));
        pose = glm::scale(pose, glm::vec3(scale));
        Material skin = glove, arm = red;
        if (starTime > 0.0f) {
            skin.color = starColor(side * 1.55f);
            skin.emissive = 1.12f;
            arm.color = starColor(side * 1.55f + 1.65f);
            arm.emissive = 0.70f;
        }
        drawMesh(ballMesh(), pose * TRS({side * 0.058f, -0.085f, 0.105f}, {0.14f, 0.15f, 0.24f}), arm);
        drawMesh(ballMesh(), pose * TRS({}, {0.18f, 0.15f, 0.18f}), skin);
        drawMesh(ballMesh(), pose * TRS({-side * 0.066f, 0.034f, -0.025f}, {0.062f, 0.078f, 0.07f}), skin);
    }
    if (starTime > 0.0f) {
        for (int i = 0; i < 5; ++i) {
            const float phase = globalTime * (2.2f + 0.18f * i) + i * 1.94f;
            const float side = i % 2 == 0 ? -1.0f : 1.0f;
            const float shine = 0.13f + 0.22f * (0.5f + 0.5f * sinf(phase * 2.0f));
            Material glint = gold;
            glint.color = starColor(i * 1.6f);
            const glm::mat4 pose = glm::translate(view, glm::vec3(side * (0.41f + 0.10f * cosf(phase)),
                -0.15f + 0.15f * sinf(phase), -0.87f));
            drawMesh(starMesh(), glm::scale(pose, glm::vec3(shine)), glint);
        }
    }
    if (megaBite > 0.0f) {
        const glm::mat4 prop = glm::translate(view, glm::vec3(0.24f - 0.20f * bite, -0.17f + 0.11f * bite, -0.69f + 0.30f * bite));
        drawMesh(ballMesh(), prop * TRS({0, -0.019f, 0}, {0.15f, 0.13f, 0.14f}), glove);
        drawMesh(ballMesh(), prop * TRS({0, 0.054f, 0}, {0.23f, 0.124f, 0.21f}), red);
        for (float x : {-0.055f, 0.055f})
            part(prop, {x, 0.069f, 0.086f}, {0.054f, 0.040f, 0.022f}, gold);
    } else if (powerPose > 0.0f) {
        glm::mat4 prop = glm::translate(view, glm::vec3(0.23f, -0.16f, -0.69f));
        prop = glm::rotate(prop, globalTime * 5.0f, glm::vec3(0, 1, 0));
        drawMesh(starMesh(), prop, gold);
    }
}

void drawHud(Batch2D& batch, int w, int h) {
    const float scale = h / 360.0f;
    const auto label = [&](const std::string& text, int y) {
        drawText(batch, w - textWidth(text, scale) - 12.0f * scale, y * scale, scale, text, glm::vec4(0.95f));
    };
    const int q = (int)ceilf(megaTime > 0.0f ? megaTime : std::max(0.0f, megaReadyAt - globalTime));
    const int e = (int)ceilf(starTime > 0.0f ? starTime : std::max(0.0f, starReadyAt - globalTime));
    label(q > 0 ? "[Q] MEGA " + std::to_string(q) : "[Q] MEGA READY", 16);
    label(e > 0 ? "[E] STAR " + std::to_string(e) : "[E] STAR READY", 30);
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 7;
    ability.name = "MARIO";
    ability.help = "LMB FIREBALL   RMB AIR POUND   SHIFT LONG JUMP\nQ MEGA MUSHROOM   E SUPER STAR";
    ability.lmb = fire;
    ability.rmb = startPound;
    ability.q = startMega;
    ability.e = startStar;
    ability.shift = longJump;
    ability.onHit = blocksDamage;
    ability.moveMul = moveMul;
    ability.bodyScale = bodyScale;
    ability.jumpMul = jumpMul;
    ability.cameraPitchOffset = cameraPitchOffset;
    ability.update = tick;
    ability.equip = clearRoom;
    ability.unequip = clearRoom;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
