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

const Material glow{ glm::vec3(0.3f, 1.0f, 0.35f), 0.15f, 16.0f, 1.1f, PAT_PLAIN };
// 모델의 발광 부위 (_e 마스크가 색 텍스처): 마스크 × 초록 + 초록 발광
const Material glowSkin{ glm::vec3(0.35f, 1.0f, 0.45f), 0.1f, 8.0f, 1.0f, PAT_MODEL };
const glm::vec3 VIEW_OFFSET(0.0f, 0.0f, 0.0f);          // 1인칭 손 전체를 옮겨 맞출 때
const glm::vec3 throwAnchor(-0.12f, -0.15f, -0.46f);    // 손에 든 수리검 자리 (idle 자세)
const glm::vec3 deflectContact(-0.10f, -0.30f, -0.64f); // 가로로 든 칼 가운데 (deflect 자세)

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
    parryTime = PARRY_ANIMATION;
    bullet->fromPlayer = true;
    bullet->pos = clearRelease(fromView(deflectContact));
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

// ---- 그리기: tools/bake_genji.py 가 굽은 겐지 모델 (assets/characters/genji, 만드는 법은 ABILITIES.md) ----
// 엔진에 뼈대 애니메이션이 없어 원작 1인칭 클립에서 굳힌 자세 몇 개를 바꿔 가며 그리고, 움직임은 변환으로 붙인다.

const char* const ASSET_DIR = "assets/characters/genji/";
enum Part { PART_ARMS, PART_BLADE, PART_STAR, PART_COUNT };
enum Pose { POSE_IDLE, POSE_DEFLECT, POSE_ULT, POSE_SWING_A, POSE_SWING_B, POSE_COUNT };
const char* const PART_NAMES[PART_COUNT] = { "arms", "blade", "star" };
const char* const POSE_NAMES[POSE_COUNT] = { "idle", "deflect", "ult", "swing_a", "swing_b" };

struct Piece { Model look; bool ok = false; };   // 텍스처는 <부위> 모델에서 빌리고 메쉬만 자세마다
struct GenjiModels {
    Piece pose[POSE_COUNT][PART_COUNT][2];     // [자세][부위][0 몸, 1 발광]
    Piece shot[2];
};

// .mesh ('CUBM', 정점 수, 인덱스 수, 정점(위치3 법선3 UV2), 인덱스 u32) 를 model.cpp 와 같은 정점 배치로 올린다
Mesh readMesh(const std::string& name) {
    Mesh mesh;
    std::ifstream file;
    for (const char* base : { "", "Cube/" }) {
        file.open(std::string(base) + ASSET_DIR + name + ".mesh", std::ios::binary);
        if (file.is_open()) break;
    }
    char magic[4] = {};
    uint32_t vertexCount = 0, indexCount = 0;
    if (!file.read(magic, 4) || std::string(magic, 4) != "CUBM" || !file.read((char*)&vertexCount, 4) ||
        !file.read((char*)&indexCount, 4) || vertexCount == 0 || indexCount == 0) return mesh;
    std::vector<float> vertices((size_t)vertexCount * 8);
    std::vector<uint32_t> indices(indexCount);
    file.read((char*)vertices.data(), vertices.size() * sizeof(float));
    file.read((char*)indices.data(), indices.size() * sizeof(uint32_t));
    if (!file || std::any_of(indices.begin(), indices.end(), [&](uint32_t i) { return i >= vertexCount; })) return mesh;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    for (const int attribute : { 0, 1, 10 }) glEnableVertexAttribArray(attribute);
    glBindVertexArray(0);
    mesh.count = (GLsizei)indexCount;
    return mesh;
}

Piece makePiece(const std::string& part, bool lit, const std::string& meshName) {
    Piece piece;
    // 텍스처 묶음은 방을 옮겨도 내리지 않는다 (pinned)
    const Model* textures = loadModel(ASSET_DIR, part + (lit ? "_glow" : ""), true);
    if (!textures) return piece;
    piece.look = *textures;
    piece.look.mesh = readMesh(meshName + (lit ? "_glow" : ""));
    piece.ok = piece.look.mesh.vao != 0;
    return piece;
}

// 첫 그리기 때 한 번 (그때는 OpenGL 컨텍스트가 준비돼 있다)
const GenjiModels& models() {
    static const GenjiModels loaded = [] {
        GenjiModels m;
        for (int pose = 0; pose < POSE_COUNT; ++pose)
            for (int part = 0; part < PART_COUNT; ++part) {
                // 자세마다 실린 부위만 파일이 있다 (수리검 대기에만 손의 수리검, 칼 자세에만 칼)
                const bool used = part == PART_ARMS || (part == PART_STAR) == (pose == POSE_IDLE);
                if (!used) continue;
                for (int lit = 0; lit < 2; ++lit)
                    m.pose[pose][part][lit] = makePiece(PART_NAMES[part], lit == 1,
                        std::string(POSE_NAMES[pose]) + "_" + PART_NAMES[part]);
            }
        for (int lit = 0; lit < 2; ++lit) m.shot[lit] = makePiece("star", lit == 1, "shot_star");
        return m;
    }();
    return loaded;
}

void drawPiece(const Piece& piece, const glm::mat4& model, bool lit) {
    if (!piece.ok || (lit && shadowPass)) return;    // 발광 부위는 그림자를 만들지 않는다
    drawModel(&piece.look, model, lit ? glowSkin : modelMaterial());
}

void drawPose(Pose pose, const glm::mat4& model) {
    for (int part = 0; part < PART_COUNT; ++part)
        for (int lit = 0; lit < 2; ++lit)
            drawPiece(models().pose[pose][part][lit], model, lit == 1);
}

void drawWorld() {
    const glm::vec3 eye = eyePosition();
    for (const auto& shot : shuriken) {
        if (!shadowPass && glm::distance(eye, shot.pos) < SHURIKEN_DRAW_DISTANCE) continue;
        // 수리검 판은 날아가는 방향을 품고 눕는다 (얇은 축 = y). 판 수직 축으로 돈다
        glm::mat4 model = glm::translate(glm::mat4(1.0f), shot.pos) * orientTo(shot.dir);
        model = glm::rotate(model, shot.life * 36.0f, glm::vec3(0, 1, 0));
        for (int lit = 0; lit < 2; ++lit) drawPiece(models().shot[lit], model, lit == 1);
    }
}

// 베기 한 번: 앞 1/3 은 왼쪽 위에서 든 칼, 가운데는 내려 긋는 칼, 끝은 대기 자세. 자세 사이는 회전으로 잇는다
glm::mat4 swingPose(const glm::mat4& view, float phase, Pose& pose) {
    pose = phase < 0.3f ? POSE_SWING_A : (phase < 0.7f ? POSE_SWING_B : POSE_ULT);
    const float settle = 1.0f - glm::smoothstep(0.7f, 1.0f, phase);
    glm::mat4 model = glm::translate(view, glm::vec3(0.0f, 0.0f, -0.08f * sinf(PI * phase)));
    return glm::rotate(model, 0.18f * (0.5f - phase) * settle, glm::vec3(0, 1, 0));
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 handView = glm::translate(invView, glm::vec3(bx, -by, 0.0f) + VIEW_OFFSET);

    if (dashSlashTime > 0.0f) {
        const float phase = 1.0f - dashSlashTime / DASH_SLASH_ANIMATION;
        Pose pose;
        const glm::mat4 model = swingPose(handView, phase, pose);
        drawPose(pose, model);

        // 질풍참 궤적: 화면을 가로지르는 초록 띠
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
        return;
    }

    if (deflectTime > 0.0f) {
        // 튕겨낼 때 칼을 앞으로 짧게 민다
        const float parry = sinf(PI * parryTime / PARRY_ANIMATION);
        drawPose(POSE_DEFLECT, glm::translate(handView, glm::vec3(0.0f, 0.02f * parry, -0.10f * parry)));
        return;
    }

    if (bladeTime > 0.0f) {
        if (slashTime > 0.0f) {
            Pose pose;
            const glm::mat4 model = swingPose(handView, 1.0f - slashTime / SLASH_ANIMATION, pose);
            drawPose(pose, model);
        } else {
            drawPose(POSE_ULT, handView);
        }
        return;
    }

    // 수리검: 던질 때 손을 앞으로 내밀고 손목을 아래로 꺾는다
    const float flick = sinf(PI * throwTime / THROW_ANIMATION);
    glm::mat4 model = glm::translate(handView, glm::vec3(0.02f * flick, 0.015f * flick, -0.07f * flick));
    model = glm::rotate(model, -0.12f * flick, glm::vec3(1, 0, 0));
    drawPose(POSE_IDLE, model);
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
