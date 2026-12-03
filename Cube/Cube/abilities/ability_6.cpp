// 능력 6: 바람 검격, 장막, 공중 연속 베기, 회오리, 대상 돌진 (야스오. 검·효과는 원작 에셋, ABILITIES.md 능력 6 절)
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

// 잠깐 떴다 사라지는 원작 파티클 (가산 혼합, drawEffects 에서 그린다)
enum FxKind { FX_SLASH, FX_HIT, FX_THRUST, FX_BLAST, FX_AFTERIMAGE, FX_STREAK, FX_DASH_FLASH, FX_RING, FX_R_HIT };
struct Fx {
    FxKind kind;
    glm::vec3 a{}, b{};     // 위치 (줄기·잔상은 a → b)
    float life = 0.2f, size = 1.0f, roll = 0.0f, age = 0.0f;
};
std::vector<Fx> fxList;

void addFx(FxKind kind, glm::vec3 a, glm::vec3 b, float life, float size) {
    if (fxList.size() < 96) fxList.push_back({kind, a, b, life, size, frand(0.0f, 2.0f * PI)});
}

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
    addFx(FX_SLASH, player.pos + glm::vec3(0, 1.05f, 0), forward, SLASH_TIME, 1.0f);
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
        addFx(FX_HIT, impact, impact, 0.22f, 1.5f);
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
        addFx(FX_BLAST, storm.pos + storm.dir * 1.2f, storm.pos, 0.30f, 2.6f);
        return;
    }

    const glm::vec3 start = eyePosition(), dir = forwardDir();
    glm::vec3 end = start + dir * 5.2f;
    float stop;
    if (segmentBlocked(start, end, &stop)) end = glm::mix(start, end, stop);
    addFx(FX_THRUST, start - glm::vec3(0, 0.22f, 0) + dir * 0.4f, end, 0.20f, 0.9f);
    bool hit = false;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(start, end, enemy.pos, ENEMY_R + 0.11f, ENEMY_H)) continue;
        damageEnemy(enemy, 0.65f, dir);
        spawnSparks(enemy.pos + glm::vec3(0, ENEMY_H * 0.6f, 0), wind.color, 8, 3.0f);
        addFx(FX_HIT, enemy.pos + glm::vec3(0, ENEMY_H * 0.6f, 0), end, 0.22f, 1.5f);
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
        addFx(FX_BLAST, enemy.pos + glm::vec3(0, 0.9f, 0), storm.pos, 0.30f, 2.2f);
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
    addFx(FX_AFTERIMAGE, from, forward, 0.40f, 1.0f);
    addFx(FX_STREAK, dashStart, dashEnd, 0.28f, 1.3f);
    addFx(FX_DASH_FLASH, dashEnd, dashEnd, 0.25f, 2.2f);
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
    addFx(FX_RING, finishCenter, finishCenter, 0.65f, 6.0f);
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
            addFx(FX_R_HIT, impact, impact, 0.20f, finishCuts == 3 ? 3.2f : 2.0f);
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
    fxList.clear();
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
    for (Fx& fx : fxList) fx.age += dt;
    fxList.erase(std::remove_if(fxList.begin(), fxList.end(), [](const Fx& fx) { return fx.age >= fx.life; }), fxList.end());
}

// ---------------------------------------------------------------------------
// 그리기: 손에 든 검 = 원작 모델 (loadModel), 기술 효과 = 원작 파티클 텍스처·메쉬를 가산 혼합으로
// 에셋은 tools/yasuo_bake.py 가 만든다 (assets/characters/yasuo/). 어느 기술에 무엇을 쓰는지는 ABILITIES.md 능력 6 절
// ---------------------------------------------------------------------------
const char* const ASSET_DIR = "assets/characters/yasuo/";
constexpr float SWORD_SCALE = 0.50f;        // 원본 1.74 m → 손 공간 0.87
constexpr int FX_UNIT = 9;                  // 장면 셰이더가 쓰지 않는 텍스처 유닛 (0 그림자, 1 알베도, 4~6 모델)
const glm::vec3 WIND_TINT(0.55f, 0.90f, 1.0f);
const glm::vec3 WHITE_TINT(1.0f);

struct FxMesh { GLuint vao = 0; GLsizei count = 0; };
enum FxTex {
    T_TRAIL, T_HIT, T_QSWORD, T_TORNADO, T_TORNADO_FOG, T_BLAST, T_WALL, T_WALL_MULT, T_WALL_CRACK,
    T_AFTERIMAGE, T_DASH_WHITE, T_DASH_FLASH, T_R_WIND, T_R_RING, T_R_HIT, T_COUNT
};
const char* const TEX_FILES[T_COUNT] = {
    "Yasuo_Basic_attack_trail", "Yasuo_base_Q_wind_hit_flash", "Yasuo_Q_sword", "Yasuo_base_Q_tonado_wind_cas",
    "Yasuo_base_E_tonado", "Yasuo_Q_tornado_blast", "Yasuo_W_windwall_main_02", "Yasuo_w_wind_wall_mult",
    "Yasuo_base_W_windwall_groud_crack_alpha", "Yasuo_base_E_dash_afterimage", "Yasuo_base_E_dash_white",
    "Yasuo_E_dash_flash", "Yasuo_base_r_wind_blast", "Yasuo_Base_R_land_exp_ring", "Yasuo_base_R_hit_flash_tar_2",
};
const bool TEX_REPEAT[T_COUNT] = {     // 흘러가는(UV 를 미는) 텍스처만 반복
    true, false, false, true, true, false, true, true, false, false, false, false, true, false, false,
};
enum FxModel { M_WALL, M_WALL_BACK, M_TORNADO, M_SLASH_ARC, M_R_WIND, M_AFTERIMAGE, M_COUNT };
const char* const MESH_FILES[M_COUNT] = {
    "yasuo_w_windwall_mesh", "yasuo_w_windwall_behind_mesh", "yasuo_base_e_big_tonado_shape",
    "Yasuo_basic_attack_mesh_01", "Yasuo_base_R_sword_wind2", "yasuo_base_e_dash_afterimage",
};

const char* const FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 10) in vec2 aUv;
uniform mat4 uMVP;
uniform vec4 uUv;       // xy 배율, zw 밀기
out vec2 vUv;
void main() {
    vUv = aUv * uUv.xy + uUv.zw;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";
const char* const FX_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec3 uTint;
uniform float uMaskOnly;    // 1 이면 알파만 모양으로 쓰고 색은 uTint (원작이 회색 텍스처에 입자 색을 곱하는 경우)
layout(location = 0) out vec4 oColor;
void main() {
    vec4 t = texture(uTex, vUv);
    oColor = vec4(mix(t.rgb, vec3(1.0), uMaskOnly) * t.a * uTint, 0.0);
}
)";

struct FxGpu {
    bool tried = false;
    GLuint prog = 0;
    GLint mvp = -1, uv = -1, tex = -1, tint = -1, mask = -1;
    GLuint textures[T_COUNT] = {};
    FxMesh meshes[M_COUNT], quad;
};
FxGpu gpu;
Model* swordModel = nullptr;
bool swordTried = false;

GLuint compileStage(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "[yasuo] 효과 셰이더 컴파일 실패: " << log << "\n";
    }
    return shader;
}

FxMesh uploadFx(const std::vector<float>& vertices, const std::vector<uint32_t>& indices) {
    FxMesh mesh;
    GLuint vbo = 0, ebo = 0;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);       // 위치3 법선3 UV2 (.mesh 와 같음)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(10);
    glBindVertexArray(0);
    mesh.count = (GLsizei)indices.size();
    return mesh;
}

// tools/yasuo_bake.py 의 .mesh ('CUBM', 정점 수, 인덱스 수, 정점 8 float, 인덱스 u32)
FxMesh loadFxMesh(const std::string& name) {
    for (const char* base : {"", "Cube/"}) {
        std::ifstream file(std::string(base) + ASSET_DIR + "vfx/" + name + ".mesh", std::ios::binary);
        char magic[4] = {};
        uint32_t vertexCount = 0, indexCount = 0;
        if (!file.read(magic, 4) || std::string(magic, 4) != "CUBM") continue;
        file.read((char*)&vertexCount, 4);
        file.read((char*)&indexCount, 4);
        if (!file || vertexCount == 0 || vertexCount > 200000 || indexCount == 0 || indexCount > 600000) break;
        std::vector<float> vertices((size_t)vertexCount * 8);
        std::vector<uint32_t> indices(indexCount);
        file.read((char*)vertices.data(), vertices.size() * sizeof(float));
        file.read((char*)indices.data(), indices.size() * sizeof(uint32_t));
        if (!file) break;
        for (uint32_t i : indices) if (i >= vertexCount) return {};
        return uploadFx(vertices, indices);
    }
    std::cerr << "[yasuo] 효과 메쉬를 읽지 못함: " << name << "\n";
    return {};
}

void loadFx() {
    if (gpu.tried) return;
    gpu.tried = true;
    const GLuint vs = compileStage(GL_VERTEX_SHADER, FX_VS), fs = compileStage(GL_FRAGMENT_SHADER, FX_FS);
    gpu.prog = glCreateProgram();
    glAttachShader(gpu.prog, vs);
    glAttachShader(gpu.prog, fs);
    glLinkProgram(gpu.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(gpu.prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cerr << "[yasuo] 효과 셰이더 링크 실패\n";
        glDeleteProgram(gpu.prog);
        gpu.prog = 0;
        return;
    }
    gpu.mvp = glGetUniformLocation(gpu.prog, "uMVP");
    gpu.uv = glGetUniformLocation(gpu.prog, "uUv");
    gpu.tex = glGetUniformLocation(gpu.prog, "uTex");
    gpu.tint = glGetUniformLocation(gpu.prog, "uTint");
    gpu.mask = glGetUniformLocation(gpu.prog, "uMaskOnly");
    for (int i = 0; i < T_COUNT; ++i)
        gpu.textures[i] = loadTexture2D(std::string(ASSET_DIR) + "vfx/" + TEX_FILES[i] + ".png", !TEX_REPEAT[i]);
    for (int i = 0; i < M_COUNT; ++i) gpu.meshes[i] = loadFxMesh(MESH_FILES[i]);
    // 빌보드·줄기용 사각형: x, y -0.5~0.5, UV (0,0) 이 왼쪽 위
    gpu.quad = uploadFx({
        -0.5f, -0.5f, 0, 0, 0, 1, 0, 1,   0.5f, -0.5f, 0, 0, 0, 1, 1, 1,
         0.5f,  0.5f, 0, 0, 0, 1, 1, 0,  -0.5f,  0.5f, 0, 0, 0, 1, 0, 0,
    }, {0, 1, 2, 0, 2, 3});
}

// 효과 하나: 메쉬 + 텍스처 + 색(밝기 포함). uv = (배율 x, y, 밀기 x, y)
void fx(const FxMesh& mesh, FxTex texture, const glm::mat4& model, glm::vec3 tint, bool maskOnly = false,
    glm::vec4 uv = glm::vec4(1, 1, 0, 0)) {
    if (!mesh.vao || !gpu.textures[texture]) return;
    const glm::mat4 mvp = sceneVP * model;
    glUniformMatrix4fv(gpu.mvp, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform4fv(gpu.uv, 1, glm::value_ptr(uv));
    glUniform3fv(gpu.tint, 1, glm::value_ptr(tint));
    glUniform1f(gpu.mask, maskOnly ? 1.0f : 0.0f);
    glBindTexture(GL_TEXTURE_2D, gpu.textures[texture]);
    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.count, GL_UNSIGNED_INT, nullptr);
}

glm::mat4 basis(glm::vec3 center, glm::vec3 x, glm::vec3 y, glm::vec3 z) {
    return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(center, 1));
}

// 카메라를 보는 사각형 (roll 만큼 화면에서 돌림)
void billboard(FxTex texture, glm::vec3 center, float size, float roll, glm::vec3 tint, bool maskOnly = false) {
    const glm::vec3 forward = forwardDir();
    const glm::vec3 side = glm::normalize(glm::cross(forward, fabsf(forward.y) > 0.98f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
    const glm::vec3 up = glm::cross(side, forward);
    const glm::vec3 x = (cosf(roll) * side + sinf(roll) * up) * size, y = (-sinf(roll) * side + cosf(roll) * up) * size;
    fx(gpu.quad, texture, basis(center, x, y, -forward), tint, maskOnly);
}

// a → b 줄기: 텍스처 u 가 줄기 방향, 넓은 면이 카메라 쪽 (축 고정 빌보드)
void beam(FxTex texture, glm::vec3 a, glm::vec3 b, float width, glm::vec3 tint, bool maskOnly = false,
    glm::vec4 uv = glm::vec4(1, 1, 0, 0)) {
    const glm::vec3 path = b - a;
    if (glm::dot(path, path) < 1e-6f) return;
    const glm::vec3 mid = (a + b) * 0.5f;
    glm::vec3 side = glm::cross(path, eyePosition() - mid);
    if (glm::dot(side, side) < 1e-8f) return;
    side = glm::normalize(side) * width;
    fx(gpu.quad, texture, basis(mid, path, side, glm::normalize(glm::cross(path, side))), tint, maskOnly, uv);
}

// 땅에 눕힌 사각형 (위에서 보는 고리·금)
void decal(FxTex texture, glm::vec3 center, glm::vec3 along, float length, float width, glm::vec3 tint, bool maskOnly = false) {
    const glm::vec3 x = glm::normalize(along), z = glm::cross(x, glm::vec3(0, 1, 0));
    fx(gpu.quad, texture, basis(center, x * length, z * width, glm::vec3(0, 1, 0)), tint, maskOnly);
}

void drawWindWall() {
    if (wall.time <= 0.0f) return;
    const float rise = std::min(1.0f, (WALL_TIME - wall.time) / 0.18f);     // 솟아오르기
    const float fade = std::min(1.0f, wall.time / 0.35f) * rise;
    const glm::vec3 out = -wall.normal;      // 시전자 반대쪽 (원작 메쉬 +z)
    const float width = WALL_HALF_WIDTH / 0.38f;   // 원작 메쉬 반폭 0.38
    const glm::mat4 front = basis(wall.base, wall.right * width, glm::vec3(0, WALL_HEIGHT / 1.33f * rise, 0), out * width * 0.6f);
    const glm::mat4 back = basis(wall.base, wall.right * width, glm::vec3(0, WALL_HEIGHT / 1.99f * rise, 0), out * width * 0.6f);
    const float flow = globalTime * 0.55f;
    fx(gpu.meshes[M_WALL], T_WALL, front, WIND_TINT * 1.6f * fade, false, {1, 1, flow, 0});
    fx(gpu.meshes[M_WALL], T_WALL_MULT, front, WIND_TINT * 0.7f * fade, false, {1, 1, -flow * 0.7f, flow * 0.3f});
    fx(gpu.meshes[M_WALL_BACK], T_WALL, back, WIND_TINT * 0.8f * fade, false, {1, 1, -flow * 1.3f, 0});
    decal(T_WALL_CRACK, wall.base + glm::vec3(0, 0.03f, 0), wall.right, WALL_HALF_WIDTH * 2.3f, 1.2f, WIND_TINT * 1.4f * fade, true);
}

void drawStorm() {
    if (storm.distance <= 0.0f) return;
    // 원작 회오리 고리(지름 1.3 m, 높이 0.46 m)를 깔때기로 쌓는다
    constexpr int rings = 6;
    for (int i = 0; i < rings; ++i) {
        const float u = i / (float)(rings - 1);
        const float radius = (0.55f + 1.25f * u) / 0.65f;
        const float spin = globalTime * (9.0f - 2.0f * u) + i * 1.3f;
        const glm::vec3 center = storm.pos + glm::vec3(0, -1.0f + 3.1f * u, 0);
        const glm::mat4 ring = glm::translate(glm::mat4(1.0f), center) *
            glm::rotate(glm::mat4(1.0f), spin, glm::vec3(0, 1, 0)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(radius, 1.6f, radius));
        fx(gpu.meshes[M_TORNADO], T_TORNADO, ring, WIND_TINT * 1.5f, false, {2, 1, globalTime * 1.6f, 0});
        if (i < 3) {
            const glm::mat4 core = ring * glm::scale(glm::mat4(1.0f), glm::vec3(0.6f, 1.2f, 0.6f));
            fx(gpu.meshes[M_TORNADO], T_TORNADO_FOG, core, WHITE_TINT * 0.6f, false, {1, 1, -globalTime * 2.2f, 0});
        }
    }
    billboard(T_BLAST, storm.pos + glm::vec3(0, 0.4f, 0), 2.4f + 0.3f * sinf(globalTime * 30.0f), globalTime * 6.0f, WIND_TINT * 0.9f);
}

void drawFinisher() {
    if (finishTime <= 0.0f) return;
    const float phase = 1.0f - finishTime / FINISH_TIME;
    for (int i = 0; i < 3; ++i) {
        const float angle = phase * 8.0f + i * PI / 3.0f;
        const glm::vec3 dir = glm::normalize(glm::vec3(cosf(angle), 0.26f * sinf(angle * 1.8f), sinf(angle)));
        // 원작 검풍 메쉬: -z 로 2.78 m, 폭 ±0.24. 가운데가 finishCenter 에 오게
        const glm::vec3 side = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0)));
        const glm::vec3 up = glm::cross(side, dir);
        const float scale = 4.7f / 2.78f;
        const glm::mat4 model = basis(finishCenter + dir * 2.35f, side * scale * 2.0f, up * scale * 2.0f, dir * scale);
        fx(gpu.meshes[M_R_WIND], T_R_WIND, model, (i == 1 ? WHITE_TINT : WIND_TINT) * (2.0f - phase),
            false, {1, 1, 0, -phase * 2.0f});
    }
}

void drawFxList() {
    for (const Fx& e : fxList) {
        const float k = e.age / e.life, fade = 1.0f - k;
        switch (e.kind) {
        case FX_SLASH: {
            // 원작 평타 호: 평평한 반달 (+x 로 0.63, z ±0.7). +x 를 앞, z 를 옆으로 놓고 비스듬히 눕힌다
            const glm::vec3 forward = e.b, side = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
            const glm::mat4 tilt = glm::rotate(glm::mat4(1.0f), -0.45f, forward);
            const glm::vec3 up = glm::vec3(tilt * glm::vec4(0, 1, 0, 0)), across = glm::vec3(tilt * glm::vec4(side, 0));
            const float scale = 4.2f;
            fx(gpu.meshes[M_SLASH_ARC], T_TRAIL, basis(e.a, forward * scale, up * scale, across * scale),
                WIND_TINT * 2.2f * fade, true, {1, 1, 0.55f - 1.1f * k, 0});
            break;
        }
        case FX_HIT:
            billboard(T_HIT, e.a, e.size * (0.6f + 0.6f * k), e.roll, WHITE_TINT * 1.8f * fade);
            break;
        case FX_THRUST: {
            const glm::vec3 tip = glm::mix(e.a, e.b, std::min(1.0f, k * 3.0f + 0.35f));
            beam(T_QSWORD, e.a, tip, e.size * (1.0f - 0.5f * k), WIND_TINT * 2.4f * fade);
            break;
        }
        case FX_BLAST:
            billboard(T_BLAST, e.a, e.size * (0.5f + k), e.roll, WIND_TINT * 1.6f * fade);
            break;
        case FX_AFTERIMAGE: {
            // 원작 돌진 잔상 (서 있는 몸 모양, 바닥 원점)
            const glm::vec3 forward = e.b, side = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
            const glm::mat4 model = basis(e.a, side, glm::vec3(0, 1, 0), forward);
            fx(gpu.meshes[M_AFTERIMAGE], T_AFTERIMAGE, model, WIND_TINT * 1.3f * fade);
            break;
        }
        case FX_STREAK:
            beam(T_DASH_WHITE, e.a, e.b, e.size * fade, WIND_TINT * 1.8f * fade);
            break;
        case FX_DASH_FLASH:
            billboard(T_DASH_FLASH, e.a, e.size * (0.7f + 0.5f * k), e.roll, WIND_TINT * 1.6f * fade);
            break;
        case FX_RING:
            decal(T_R_RING, e.a, glm::vec3(cosf(e.roll), 0, sinf(e.roll)), e.size * (0.4f + 0.6f * k),
                e.size * (0.4f + 0.6f * k), WIND_TINT * 1.6f * fade);
            break;
        case FX_R_HIT:
            billboard(T_R_HIT, e.a, e.size * (0.7f + 0.5f * k), e.roll, WHITE_TINT * 2.0f * fade);
            break;
        }
    }
}

// 반투명 패스 (render.cpp drawTransparent): 블렌딩 켜짐, 깊이 쓰기 꺼짐, 법선 버퍼 막힘
void drawEffects() {
    const bool any = wall.time > 0.0f || storm.distance > 0.0f || finishTime > 0.0f || !fxList.empty();
    if (!any) return;
    loadFx();
    if (!gpu.prog) return;
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(gpu.prog);
    glUniform1i(gpu.tex, FX_UNIT);
    glActiveTexture(GL_TEXTURE0 + FX_UNIT);
    drawWindWall();
    drawStorm();
    drawFinisher();
    drawFxList();
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(previous);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    if (cull) glEnable(GL_CULL_FACE);
}

void piece(const glm::mat4& pose, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(cubeMesh, pose * TRS(pos, size), material);
}

// 원작 검을 못 읽었을 때만 쓰는 대용 칼날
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

    // 주먹과 소매 (원작 손은 뼈대가 없어 쓰지 않는다)
    piece(grip, {0, -0.02f, 0.025f}, {0.11f, 0.13f, 0.10f}, cord);
    piece(grip, {0.064f, -0.115f, 0.14f}, {0.15f, 0.15f, 0.23f}, cord);

    if (!swordTried) {
        swordTried = true;
        swordModel = loadModel(ASSET_DIR, "yasuo_sword", true);
    }
    const bool charged = stacks == 2 || finishTime > 0.0f;
    if (!swordModel) {
        drawMesh(swordBlade(), grip, charged ? bladeEdge : bladeSteel);
        return;
    }
    // 원작 검: 손잡이 가운데 원점, 날 끝 +Y, 날 폭 +Z → 폭이 손 공간 x 로 오게 돌린다
    const glm::mat4 sword = glm::scale(glm::rotate(grip, -PI * 0.5f, glm::vec3(0, 1, 0)), glm::vec3(SWORD_SCALE));
    drawModel(swordModel, sword, modelMaterial());
    if (!charged) return;

    // 회오리 준비·공중 베기 중: 칼날에 원작 검기 (가산)
    loadFx();
    if (!gpu.prog) return;
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(gpu.prog);
    glUniform1i(gpu.tex, FX_UNIT);
    glActiveTexture(GL_TEXTURE0 + FX_UNIT);
    const glm::vec3 guard(sword * glm::vec4(0, 0.10f, 0, 1)), tip(sword * glm::vec4(0, 1.72f, 0, 1));
    const float pulse = 1.6f + 0.5f * sinf(globalTime * 14.0f);
    beam(T_QSWORD, guard, tip, 0.16f, WIND_TINT * pulse);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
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
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    ability.drawEffects = drawEffects;
    ability.enemyBulletBarrier = intercept;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
