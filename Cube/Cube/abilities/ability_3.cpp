// 능력 3: 표창, 용검, 튕겨내기, 질풍참
#include "../cube.h"

namespace {

constexpr float BLADE_TIME = 6.0f;
constexpr float DEFLECT_TIME = 2.0f;
constexpr float BURST_INTERVAL = 0.09f;
constexpr float SHURIKEN_SPEED = 65.0f;
constexpr float SHURIKEN_LIFE = 1.2f;
constexpr float SHURIKEN_DAMAGE = 0.5f;
constexpr float SHURIKEN_DRAW_DISTANCE = 1.2f;
constexpr float SLASH_RANGE = 3.8f;
constexpr float SLASH_ANIMATION = 0.24f;
constexpr float THROW_ANIMATION = 0.16f;
constexpr float PARRY_ANIMATION = 0.18f;
constexpr float DASH_RANGE = 14.0f;
constexpr float DASH_SPEED = 55.0f;
constexpr float DASH_SLASH_ANIMATION = 0.28f;

const Material steel{ glm::vec3(0.56f, 0.63f, 0.64f), 0.7f, 48.0f, 0.0f, PAT_BRUSHED };
const Material glow{ glm::vec3(0.3f, 1.0f, 0.35f), 0.15f, 16.0f, 1.1f, PAT_PLAIN };
const glm::vec3 throwAnchor(0.29f, -0.24f, -0.72f);
const glm::vec3 guardGrip(0.25f, -0.31f, -0.62f);

struct Shuriken {
    glm::vec3 pos, dir;
    float life = SHURIKEN_LIFE;
};

std::vector<Shuriken> shuriken;
glm::vec3 burstDir{}, dashDir{}, dashOrigin{};
int burstLeft = 0;
float burstWait = 0.0f, bladeTime = 0.0f, deflectTime = 0.0f;
float slashTime = 0.0f, throwTime = 0.0f, parryTime = 0.0f;
float dashLeft = 0.0f, dashSlashTime = 0.0f;
bool jumpWasDown = false, wasGrounded = false, airJumpAvailable = false;

glm::vec3 flatForward() {
    return { sinf(player.yaw), 0.0f, -cosf(player.yaw) };
}

glm::vec3 fromView(glm::vec3 local) {
    const glm::vec3 forward = forwardDir();
    const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 up = glm::cross(right, forward);
    return eyePosition() + local.x * right + local.y * up - local.z * forward;
}

glm::mat4 guardPose() {
    const float parry = parryTime / PARRY_ANIMATION;
    glm::mat4 pose = glm::translate(glm::mat4(1.0f), guardGrip + glm::vec3(0.0f, 0.0f, -0.13f * parry));
    pose = glm::rotate(pose, 0.96f - 0.35f * parry, glm::vec3(0, 0, 1));
    return glm::rotate(pose, -0.42f, glm::vec3(1, 0, 0));
}

glm::vec3 clearRelease(glm::vec3 point) {
    const glm::vec3 eye = eyePosition();
    float wallTime;
    if (!segmentBlocked(eye, point, &wallTime)) return point;
    return glm::mix(eye, point, std::max(0.0f, wallTime - 0.03f));
}

void throwShuriken(glm::vec3 dir) {
    throwTime = THROW_ANIMATION;
    const glm::vec3 origin = clearRelease(fromView(throwAnchor));
    const glm::vec3 aim = eyePosition() + dir * 25.0f;
    shuriken.push_back({ origin, glm::normalize(aim - origin) });
}

void slash() {
    slashTime = SLASH_ANIMATION;
    const glm::vec3 forward = flatForward();
    const glm::vec3 eye = eyePosition();
    spawnSparks(eye + forward * 1.2f, glow.color, 8, 4.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 delta = enemy.pos - player.pos;
        const glm::vec3 flat(delta.x, 0.0f, delta.z);
        const float distance = glm::length(flat);
        if (distance > SLASH_RANGE + ENEMY_R || fabsf(delta.y) > 2.0f) continue;
        if (distance > 0.1f && glm::dot(flat, forward) < distance * 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0.0f, ENEMY_H * 0.5f, 0.0f);
        if (segmentBlocked(eye, target)) continue;
        spawnSparks(target, glow.color, 5, 3.0f);
        damageEnemy(enemy, 1.0f, forward);
    }
}

void primary() {
    if (deflectTime > 0.0f) return;
    if (bladeTime > 0.0f) {
        slash();
        return;
    }
    if (burstLeft != 0) return; // 한 번 시작한 세 발을 순서대로 끝낸다
    burstDir = forwardDir();
    throwShuriken(burstDir);
    burstLeft = 2;
    burstWait = BURST_INTERVAL;
}

void secondary() {
    if (deflectTime > 0.0f || bladeTime > 0.0f) return;
    const glm::vec3 forward = forwardDir();
    const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0.0f, 1.0f, 0.0f));
    constexpr float spread = 0.14f;
    throwShuriken(glm::normalize(forward - right * spread));
    throwShuriken(forward);
    throwShuriken(glm::normalize(forward + right * spread));
}

void activateBlade() {
    bladeTime = BLADE_TIME;
    burstLeft = 0;
}

void startDeflect() {
    deflectTime = DEFLECT_TIME;
    burstLeft = 0;
}

bool reflect(glm::vec3 incoming, Bullet* bullet) {
    if (deflectTime <= 0.0f || !bullet || glm::dot(-incoming, forwardDir()) <= 0.3f) return false;
    const glm::vec3 forward = forwardDir();
    const glm::vec3 bladeContact = glm::vec3(guardPose() * glm::vec4(0, 0.30f, 0, 1));
    parryTime = PARRY_ANIMATION;
    bullet->fromPlayer = true;
    bullet->pos = clearRelease(fromView(bladeContact));
    bullet->vel = glm::normalize(eyePosition() + forward * 25.0f - bullet->pos) * 45.0f;
    bullet->life = 3.0f;
    spawnSparks(bullet->pos, glow.color, 8, 3.0f);
    return true;
}

void startDash() {
    if (dashLeft > 0.0f) return;
    dashDir = forwardDir();
    dashOrigin = player.pos;
    dashLeft = DASH_RANGE;
    dashSlashTime = DASH_SLASH_ANIMATION;
    grap.active = false;
    player.vel = glm::vec3(0.0f);
}

void updateDash(float dt) {
    if (dashLeft <= 0.0f || dt <= 0.0f) return;
    player.vel = glm::vec3(0.0f);
    const glm::vec3 start = player.pos;
    const float distance = std::min(dashLeft, DASH_SPEED * dt);
    const glm::vec3 travel = dashDir * distance;
    const float limit = ROOM_HALF - PLAYER_R;
    float stop = 1.0f;
    const glm::vec3 roomMin(-limit, 0.0f, -limit);
    const glm::vec3 roomMax(limit, ROOM_HALF * 2.0f - PLAYER_H - 0.05f, limit);
    for (int axis = 0; axis < 3; ++axis) {
        if (travel[axis] > 0.0f)
            stop = std::min(stop, (roomMax[axis] - start[axis]) / travel[axis]);
        else if (travel[axis] < 0.0f)
            stop = std::min(stop, (roomMin[axis] - start[axis]) / travel[axis]);
    }

    // 플레이어 발 위치를 기준으로 몸 전체가 닿는 지점을 찾는다.
    const glm::vec3 target = start + travel;
    const glm::vec3 radius(PLAYER_R, 0.0f, PLAYER_R);
    for (const auto& box : boxes) {
        if (!box.solid) continue;
        glm::vec3 mn = box.bmin() - radius;
        glm::vec3 mx = box.bmax() + radius;
        mn.y -= PLAYER_H - 0.001f;
        mx.y -= 0.001f; // 이미 서 있는 발판 위를 수평으로 지나갈 수 있다.
        float hit;
        if (segAABB(start, target, mn, mx, hit)) {
            // 접촉면에서 거꾸로 움직일 때는 그 구조물에서 벗어날 수 있다.
            if (hit == 0.0f && start.y >= mx.y - 0.002f && travel.y >= 0.0f) continue;
            stop = std::min(stop, std::max(0.0f, hit - 0.002f / distance));
        }
    }

    const bool blocked = stop < 1.0f;
    const glm::vec3 end = start + travel * std::max(0.0f, stop);
    if (glm::distance(start, end) > 0.001f) {
        const glm::vec3 height(0.0f, PLAYER_H * 0.5f, 0.0f);
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(start + height, end + height, enemy.pos, ENEMY_R + PLAYER_R, ENEMY_H)) continue;
            // 이미 지난 구간에 걸린 적은 같은 돌진에서 다시 때리지 않는다.
            if (dashLeft < DASH_RANGE &&
                segHitsCylinder(dashOrigin + height, start + height, enemy.pos, ENEMY_R + PLAYER_R, ENEMY_H)) continue;
            if (!segmentBlocked(end + height, enemy.pos + glm::vec3(0.0f, ENEMY_H * 0.5f, 0.0f)))
                damageEnemy(enemy, 1.0f, dashDir);
        }
        spawnSparks(start + height, glow.color, 3, 1.5f);
        player.pos = end;
        if (end.y > start.y) player.onGround = false;
    }
    dashLeft = blocked ? 0.0f : dashLeft - distance;
}

void updateShuriken(float dt) {
    for (auto& shot : shuriken) {
        const float step = SHURIKEN_SPEED * std::min(dt, shot.life);
        glm::vec3 end = shot.pos + shot.dir * step;
        float wallTime;
        const bool wall = segmentBlocked(shot.pos, end, &wallTime);
        if (wall) end = glm::mix(shot.pos, end, wallTime);

        Enemy* nearest = nullptr;
        float nearestDistance = step + ENEMY_R;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(shot.pos, end, enemy.pos, ENEMY_R, ENEMY_H)) continue;
            const float along = glm::dot(enemy.pos + glm::vec3(0.0f, ENEMY_H * 0.5f, 0.0f) - shot.pos, shot.dir);
            if (along < nearestDistance) {
                nearest = &enemy;
                nearestDistance = along;
            }
        }
        if (nearest) {
            damageEnemy(*nearest, SHURIKEN_DAMAGE, shot.dir);
            shot.life = 0.0f;
        } else if (wall) {
            spawnSparks(end, glow.color, 4, 2.0f);
            shot.life = 0.0f;
        } else {
            shot.pos = end;
            shot.life -= dt;
        }
    }
    shuriken.erase(std::remove_if(shuriken.begin(), shuriken.end(),
        [](const Shuriken& shot) { return shot.life <= 0.0f; }), shuriken.end());
}

void reset() {
    shuriken.clear();
    burstLeft = 0;
    burstWait = bladeTime = deflectTime = slashTime = throwTime = parryTime = dashLeft = 0.0f;
    dashSlashTime = 0.0f;
    jumpWasDown = gWindow && glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    wasGrounded = player.onGround;
    airJumpAvailable = false;
}

void updateDoubleJump() {
    const bool jumpDown = glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    if (player.onGround) {
        airJumpAvailable = false;
    } else if (wasGrounded) {
        // 기본 이동에서 지상 점프가 이미 처리된 프레임이다.
        airJumpAvailable = jumpDown && player.vel.y > 0.0f && dashLeft <= 0.0f;
    } else if (jumpDown && !jumpWasDown && airJumpAvailable && dashLeft <= 0.0f) {
        player.vel.y = stats.jump;
        airJumpAvailable = false;
    }
    jumpWasDown = jumpDown;
}

void tick(float dt) {
    if (player.dead) {
        reset();
        return;
    }
    bladeTime = std::max(0.0f, bladeTime - dt);
    deflectTime = std::max(0.0f, deflectTime - dt);
    slashTime = std::max(0.0f, slashTime - dt);
    throwTime = std::max(0.0f, throwTime - dt);
    parryTime = std::max(0.0f, parryTime - dt);
    dashSlashTime = std::max(0.0f, dashSlashTime - dt);
    updateDoubleJump();
    updateDash(dt);
    wasGrounded = player.onGround;
    updateShuriken(dt);
    burstWait -= dt;
    while (burstLeft > 0 && burstWait <= 0.0f) {
        throwShuriken(burstDir);
        --burstLeft;
        burstWait += BURST_INTERVAL;
    }
}

void drawStar(const glm::mat4& model) {
    struct StarMeshes { Mesh body, bevel, inlays; };
    // 첫 렌더 시점에는 OpenGL 컨텍스트가 이미 준비돼 있다.
    static const StarMeshes meshes = [] {
        std::vector<float> body, bevel, inlays;
        constexpr int segments = 32;
        constexpr float outer = 0.083f, inner = 0.042f, halfThickness = 0.015f;
        const auto ringPoint = [](float radius, int segment, float z) {
            const float angle = 2.0f * PI * segment / segments;
            return glm::vec3(radius * cosf(angle), radius * sinf(angle), z);
        };
        for (int i = 0; i < segments; ++i) {
            const int j = i + 1;
            const auto a = ringPoint(outer, i, halfThickness);
            const auto b = ringPoint(outer, j, halfThickness);
            const auto c = ringPoint(inner, j, halfThickness);
            const auto d = ringPoint(inner, i, halfThickness);
            const glm::vec3 depth(0.0f, 0.0f, 2.0f * halfThickness);
            pushQuad(bevel, a, b, c, d);
            pushQuad(bevel, d - depth, c - depth, b - depth, a - depth);
            pushQuad(body, a - depth, b - depth, b, a);
            pushQuad(body, d, c, c - depth, d - depth);
        }

        const glm::vec2 outline[] = {
            {0.043f, 0.056f}, {0.073f, 0.111f}, {0.053f, 0.183f},
            {0.017f, 0.235f}, {-0.038f, 0.165f}, {-0.050f, 0.075f},
        };
        const glm::vec2 center(0.011f, 0.123f);
        constexpr int corners = sizeof(outline) / sizeof(outline[0]);
        for (int arm = 0; arm < 3; ++arm) {
            const float angle = arm * 2.0f * PI / 3.0f;
            const float x = cosf(angle), y = sinf(angle);
            const auto point = [x, y](glm::vec2 p, float z) {
                return glm::vec3(x * p.x - y * p.y, y * p.x + x * p.y, z);
            };
            for (int i = 0; i < corners; ++i) {
                const int j = (i + 1) % corners;
                const auto a = outline[i], b = outline[j];
                const auto ai = glm::mix(center, a, 0.72f), bi = glm::mix(center, b, 0.72f);
                pushTri(body, point(center, 0.021f), point(ai, 0.021f), point(bi, 0.021f));
                pushTri(body, point(center, -0.021f), point(bi, -0.021f), point(ai, -0.021f));
                pushQuad(bevel, point(a, 0.004f), point(b, 0.004f), point(bi, 0.021f), point(ai, 0.021f));
                pushQuad(bevel, point(ai, -0.021f), point(bi, -0.021f), point(b, -0.004f), point(a, -0.004f));
                pushQuad(body, point(a, -0.004f), point(b, -0.004f), point(b, 0.004f), point(a, 0.004f));
            }
            // 두 개의 짧은 발광 홈으로 회전 중에도 날의 방향이 드러난다.
            for (const float offset : {0.0f, 0.025f}) {
                const glm::vec2 a(-0.006f, 0.106f + offset), b(0.021f, 0.113f + offset);
                const glm::vec2 c(0.016f, 0.122f + offset), d(-0.011f, 0.115f + offset);
                pushQuad(inlays, point(a, 0.022f), point(b, 0.022f), point(c, 0.022f), point(d, 0.022f));
                pushQuad(inlays, point(d, -0.022f), point(c, -0.022f), point(b, -0.022f), point(a, -0.022f));
            }
        }
        return StarMeshes{uploadMesh(body), uploadMesh(bevel), uploadMesh(inlays)};
    }();

    const Material body{ glm::vec3(0.23f, 0.29f, 0.3f), 0.55f, 38.0f, 0.0f, PAT_BRUSHED };
    drawMesh(meshes.body, model, body);
    drawMesh(meshes.bevel, model, steel);
    drawMesh(meshes.inlays, model, glow);
}

void drawWorld() {
    const glm::vec3 eye = eyePosition();
    for (const auto& shot : shuriken) {
        if (!shadowPass && glm::distance(eye, shot.pos) < SHURIKEN_DRAW_DISTANCE) continue;
        const glm::mat4 model = glm::translate(glm::mat4(1.0f), shot.pos) * orientTo(shot.dir);
        drawStar(glm::rotate(model, shot.life * 36.0f, glm::vec3(0, 0, 1)));
    }
}

void drawDragonBlade(const glm::mat4& model) {
    struct BladeMeshes { Mesh spine, edge; };
    static const BladeMeshes meshes = [] {
        struct Section { float y, spine, edge; };
        constexpr Section sections[] = {
            {0.12f, -0.040f, 0.035f}, {0.32f, -0.045f, 0.032f},
            {0.53f, -0.062f, 0.013f}, {0.72f, -0.091f, -0.022f},
            {0.87f, -0.127f, -0.069f}, {0.96f, -0.164f, -0.123f},
        };
        const auto point = [](Section s, float across, float z) {
            return glm::vec3(glm::mix(s.spine, s.edge, across), s.y, z);
        };
        std::vector<float> spine, edge;
        constexpr float thickness = 0.015f;
        constexpr float bevel = 0.74f;
        for (int i = 0; i < 5; ++i) {
            const auto a = sections[i], b = sections[i + 1];
            pushQuad(spine, point(a, 0, thickness), point(a, bevel, thickness),
                     point(b, bevel, thickness), point(b, 0, thickness));
            pushQuad(spine, point(b, 0, -thickness), point(b, bevel, -thickness),
                     point(a, bevel, -thickness), point(a, 0, -thickness));
            pushQuad(spine, point(a, 0, -thickness), point(a, 0, thickness),
                     point(b, 0, thickness), point(b, 0, -thickness));
            pushQuad(edge, point(a, bevel, thickness), point(a, 1, 0),
                     point(b, 1, 0), point(b, bevel, thickness));
            pushQuad(edge, point(b, bevel, -thickness), point(b, 1, 0),
                     point(a, 1, 0), point(a, bevel, -thickness));
        }
        const auto root = sections[0], last = sections[5];
        const glm::vec3 tip(-0.205f, 1.04f, 0.0f);
        pushTri(spine, point(root, 0, -thickness), point(root, 1, 0), point(root, 0, thickness));
        pushTri(spine, point(last, 0, thickness), point(last, bevel, thickness), tip);
        pushTri(spine, point(last, bevel, -thickness), point(last, 0, -thickness), tip);
        pushTri(spine, point(last, 0, -thickness), point(last, 0, thickness), tip);
        pushTri(edge, point(last, bevel, thickness), point(last, 1, 0), tip);
        pushTri(edge, point(last, 1, 0), point(last, bevel, -thickness), tip);
        return BladeMeshes{uploadMesh(spine), uploadMesh(edge)};
    }();
    const Material darkAlloy{ glm::vec3(0.16f, 0.20f, 0.23f), 0.64f, 52.0f, 0.0f, PAT_BRUSHED };
    drawMesh(meshes.spine, model, darkAlloy);
    drawMesh(meshes.edge, model, glow);
    drawMesh(cubeMesh, model * TRS({0, -0.025f, 0}, {0.074f, 0.25f, 0.069f}), M_DARK);
    drawMesh(cubeMesh, model * TRS({0, 0.112f, 0}, {0.15f, 0.042f, 0.097f}), steel);
    for (const float y : {-0.11f, -0.06f, -0.01f, 0.04f}) {
        glm::mat4 wrap = glm::translate(model, glm::vec3(0, y, 0));
        wrap = glm::rotate(wrap, 0.24f, glm::vec3(0, 0, 1));
        drawMesh(cubeMesh, wrap * TRS({}, {0.078f, 0.018f, 0.074f}), darkAlloy);
    }
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 handView = glm::translate(invView, glm::vec3(bx, -by, 0.0f));
    const auto grip = [](const glm::mat4& model, float side) {
        drawMesh(cubeMesh, model * TRS({0.0f, -0.025f, 0.045f}, {0.105f, 0.13f, 0.095f}), M_DARK);
        drawMesh(cubeMesh, model * TRS({0.0f, -0.07f, 0.10f}, {0.13f, 0.11f, 0.14f}), steel);
        drawMesh(cubeMesh, model * TRS({side * 0.032f, 0.018f, 0.015f}, {0.038f, 0.063f, 0.055f}), M_DARK);
    };
    const auto sword = [&](const glm::mat4& model, float side, const Material& blade) {
        drawMesh(cubeMesh, model * TRS({}, {0.075f, 0.18f, 0.07f}), M_DARK);
        grip(model, side);
        drawMesh(cubeMesh, model * TRS({0, 0.11f, 0}, {0.18f, 0.035f, 0.08f}), steel);
        drawMesh(cubeMesh, model * TRS({0, 0.38f, 0}, {0.065f, 0.52f, 0.035f}), blade);
    };

    if (dashSlashTime > 0.0f) {
        const float phase = 1.0f - dashSlashTime / DASH_SLASH_ANIMATION;
        const float cut = glm::smoothstep(0.10f, 0.72f, phase);
        const float lift = glm::smoothstep(0.0f, 0.10f, phase) *
            (1.0f - glm::smoothstep(0.72f, 1.0f, phase));
        const glm::vec3 hand(glm::mix(-0.57f, 0.30f, cut), -0.67f + 0.39f * lift, -0.69f);
        const glm::vec3 elbow(-0.54f, -0.60f, -0.33f);
        const glm::vec3 forearm = hand - elbow;
        const glm::mat4 sleeve = glm::translate(handView, (hand + elbow) * 0.5f) *
            orientTo(glm::normalize(forearm)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.14f, 0.12f, glm::length(forearm)));
        drawMesh(cubeMesh, sleeve, M_DARK);
        glm::mat4 dashHand = glm::translate(handView, hand);
        dashHand = glm::rotate(dashHand, glm::mix(-0.55f, 0.42f, cut), glm::vec3(0, 1, 0));
        dashHand = glm::rotate(dashHand, -PI * 0.5f, glm::vec3(0, 0, 1));
        sword(glm::scale(dashHand, glm::vec3(0.83f)), -1.0f, steel);

        const float trailEnd = glm::smoothstep(0.10f, 0.66f, phase);
        const float trailStart = glm::smoothstep(0.32f, 0.85f, phase);
        if (trailEnd - trailStart > 0.02f) {
            static const Mesh ribbon = [] {
                std::vector<float> vertices;
                constexpr int segments = 16;
                const auto edge = [](float u, float side) {
                    const float thickness = 0.025f * sinf(PI * u);
                    return glm::vec3(u, side * thickness, 0.0f);
                };
                for (int i = 0; i < segments; ++i) {
                    const float a = (float)i / segments, b = (float)(i + 1) / segments;
                    if (i == 0) pushTri(vertices, edge(a, 0), edge(b, -1), edge(b, 1));
                    else if (i == segments - 1) pushTri(vertices, edge(a, -1), edge(b, 0), edge(a, 1));
                    else pushQuad(vertices, edge(a, -1), edge(b, -1), edge(b, 1), edge(a, 1));
                }
                return uploadMesh(vertices);
            }();
            constexpr float width = 1.64f;
            const glm::mat4 trail = glm::translate(invView,
                glm::vec3(-0.76f + width * trailStart, -0.19f, -1.07f)) *
                glm::rotate(glm::mat4(1.0f), -0.035f, glm::vec3(0, 0, 1)) *
                glm::scale(glm::mat4(1.0f), glm::vec3(width * (trailEnd - trailStart), 1.0f, 1.0f));
            drawMesh(ribbon, trail, glow);
        }
    }

    if (bladeTime <= 0.0f && deflectTime <= 0.0f) {
        const float extension = throwTime / THROW_ANIMATION;
        const glm::vec3 rest(0.23f, -0.32f, -0.61f);
        const glm::vec3 hand = glm::mix(rest, throwAnchor, extension);
        const glm::vec3 elbow(0.58f, -0.51f, -0.37f);
        const glm::vec3 forearm = hand - elbow;
        const glm::mat4 sleeve = glm::translate(handView, (hand + elbow) * 0.5f) *
            orientTo(glm::normalize(forearm)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.15f, 0.13f, glm::length(forearm)));
        drawMesh(cubeMesh, sleeve, M_DARK);
        drawMesh(cubeMesh, sleeve * TRS({0, 0.39f, 0.11f}, {0.83f, 0.32f, 0.60f}), steel);

        glm::mat4 model = glm::translate(handView, hand);
        model = glm::rotate(model, 0.27f - 0.4f * extension, glm::vec3(0, 1, 0));
        model = glm::rotate(model, 0.93f - 0.55f * extension, glm::vec3(0, 0, 1));
        drawMesh(cubeMesh, model * TRS({0.0f, -0.008f, 0.035f}, {0.125f, 0.113f, 0.076f}), M_DARK);
        drawMesh(cubeMesh, model * TRS({0.0f, -0.026f, 0.074f}, {0.100f, 0.068f, 0.018f}), steel);

        const glm::vec3 stack(0.008f, 0.100f, -0.008f);
        if (extension < 0.72f) {
            for (int i = 2; i >= 0; --i) {
                const float gap = (float)i;
                glm::mat4 held = glm::translate(model, stack + glm::vec3(-0.021f * gap, 0.019f * gap, -0.016f * gap));
                held = glm::rotate(held, -0.28f * gap, glm::vec3(0, 0, 1));
                drawStar(glm::scale(held, glm::vec3(0.48f)));
            }
        }

        const float curl = 1.0f - extension;
        const auto fingerSegment = [&](glm::vec3 start, glm::vec3 end, float width, const Material& material) {
            const glm::vec3 delta = end - start;
            const glm::mat4 piece = glm::translate(model, (start + end) * 0.5f) *
                orientTo(glm::normalize(delta));
            drawMesh(cubeMesh, glm::scale(piece, glm::vec3(width, width, glm::length(delta) + 0.01f)), material);
        };
        for (int i = 0; i < 4; ++i) {
            const float x = ((float)i - 1.5f) * 0.029f;
            const float reach = i == 0 ? 0.073f : 0.062f - 0.008f * i;
            const glm::vec3 base(x, 0.032f, 0.043f);
            const glm::vec3 knuckle(x, base.y + reach * 0.76f, 0.052f);
            const glm::vec3 tip = glm::mix(glm::vec3(x, base.y + reach + 0.036f, 0.052f),
                glm::vec3(x * 0.82f + 0.011f, base.y + reach, 0.008f), curl);
            fingerSegment(base, knuckle, 0.024f, M_DARK);
            fingerSegment(knuckle, tip, 0.021f, steel);
        }
        const glm::vec3 thumbJoint(0.064f, 0.061f, 0.045f);
        const glm::vec3 thumbTip = glm::mix(glm::vec3(0.082f, 0.088f, 0.033f),
            stack + glm::vec3(0.014f, -0.010f, 0.019f), curl);
        fingerSegment({0.056f, 0.017f, 0.039f}, thumbJoint, 0.034f, M_DARK);
        fingerSegment(thumbJoint, thumbTip, 0.028f, steel);
        return;
    }

    const float swing = slashTime > 0.0f ? sinf(PI * slashTime / SLASH_ANIMATION) : 0.0f;
    glm::mat4 model;
    if (deflectTime > 0.0f) {
        model = handView * guardPose();
    } else {
        model = glm::translate(handView, glm::vec3(0.31f - 0.13f * swing, -0.29f, -0.57f - 0.25f * swing));
        model = glm::rotate(model, -0.42f - swing * 1.25f, glm::vec3(0, 0, 1));
        model = glm::rotate(model, -0.45f, glm::vec3(1, 0, 0));
    }
    if (bladeTime > 0.0f) {
        drawDragonBlade(model);
        grip(model, 1.0f);
    } else {
        sword(model, 1.0f, steel);
    }
}

void drawHud(Batch2D& batch, int width, int height) {
    const float scale = height / 360.0f;
    const auto status = [&](const char* label, float time, int row) {
        std::string text = label;
        if (time > 0.0f) text += " " + std::to_string((int)ceilf(time));
        drawText(batch, width - textWidth(text, scale) - 12.0f * scale, row * scale, scale, text,
            time > 0.0f ? glm::vec4(glow.color, 1.0f) : glm::vec4(0.9f));
    };
    status("[Q] BLADE", bladeTime, 16);
    status("[E] DEFLECT", deflectTime, 30);
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 3;
    ability.name = "GENJI";
    ability.help = "LMB BURST   RMB FAN   Q DRAGONBLADE\nE DEFLECT   SHIFT DASH   Z REVERT";
    ability.ready = false;
    ability.lmb = primary;
    ability.rmb = secondary;
    ability.q = activateBlade;
    ability.e = startDeflect;
    ability.shift = startDash;
    ability.onHit = reflect;
    ability.update = tick;
    ability.equip = reset;
    ability.unequip = reset;
    ability.enterRoom = reset;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
