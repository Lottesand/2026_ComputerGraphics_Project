// 능력 9 포 (쿵푸팬더). 에셋 (ABILITIES.md "능력 9 포"): 주먹 팔 assets/characters/po/fist (Meshy 이미지→3D, 하나를 좌우 뒤집어 쓴다),
// 소리 assets/sounds/po/ (Unity AI ElevenLabs SFX, tools/po_sounds.py). 용 기운은 모델 없이 발광 셰이더 (GLOW_*)
#include "cube.h"

namespace {
constexpr float ROLL_DURATION = 0.60f;
constexpr float BUMP_DURATION = 0.22f;
constexpr float PEACE_DURATION = 2.0f;
constexpr float FINGER_RANGE = 10.0f;
constexpr float WAVE_RADIUS = 12.0f;
constexpr float WAVE_DURATION = 1.05f;
constexpr float COMBO_WINDOW = 0.65f;

const Material gold{{1.0f, 0.65f, 0.18f}, 0.25f, 32.0f, 1.1f, PAT_PLAIN};

enum class Rush { None, Bump, Roll };
Rush rush = Rush::None;
glm::vec2 rushDir{};
glm::vec3 previousPos{}, waveCenter{};
unsigned rushSerial = 0;
float rushT = 0.0f, peaceT = 0.0f, punchT = 0.0f, waveT = 0.0f;
float punchReady = 0.0f, bumpReady = 0.0f, fingerReady = 0.0f, peaceReady = 0.0f, rollReady = 0.0f;
int combo = 0;
bool rollGuard = false;

glm::vec2 flatForward() { return {sinf(player.yaw), -cosf(player.yaw)}; }

glm::vec3 center(const Enemy& e) {
    return e.pos + glm::vec3(0.0f, (e.drone ? DRONE_Y : ENEMY_H * 0.5f), 0.0f);
}

void hit(Enemy& e, float damage, glm::vec3 dir, float push) {
    damageEnemy(e, damage, dir);
    if (!e.alive || e.drone || push <= 0.0f) return;
    const glm::vec3 end = e.pos + dir * push;
    const glm::vec3 offset(0.0f, ENEMY_H * 0.5f, 0.0f);
    const float ground = groundHeightAt(end, ENEMY_R * 0.7f);
    if (std::abs(ground - e.pos.y) < 0.5f && spotIsFree(end, ENEMY_R) &&
        !segmentBlocked(e.pos + offset, end + offset)) {
        e.pos.x = end.x;
        e.pos.z = end.z;
    }
}

void punch() {
    if (rush != Rush::None || globalTime < punchReady) return;
    combo = globalTime - punchReady < COMBO_WINDOW ? combo % 3 + 1 : 1;
    punchT = 0.22f;
    punchReady = globalTime + (combo == 3 ? 0.38f : 0.25f);
    const glm::vec3 start = eyePosition(), direction = forwardDir();
    const bool finisher = combo == 3;
    Enemy* closest = nullptr;
    float nearest = 1e8f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = center(enemy), delta = target - start;
        const float distance = glm::length(delta);
        if (distance > 3.0f || glm::dot(delta, direction) < distance * 0.65f ||
            segmentBlocked(start, target)) continue;
        if (finisher) {
            const glm::vec2 f = flatForward();
            hit(enemy, 0.9f, {f.x, 0.0f, f.y}, 1.5f);
        } else if (distance < nearest) {
            nearest = distance;
            closest = &enemy;
        }
    }
    if (closest) damageEnemy(*closest, 0.55f, direction);
    playSound("po/swing", 0.7f, finisher ? 0.85f : 0.95f + 0.1f * frand(0.0f, 1.0f));
    if (closest || finisher) playSound("po/hit", finisher ? 1.0f : 0.75f, finisher ? 0.8f : 1.0f);
}

void beginRush(Rush type, float time) {
    rush = type;
    rushT = time;
    previousPos = player.pos;
    rushDir = flatForward();
    ++rushSerial;
    releaseGrapple();
}

void bellyBump() {
    if (rush != Rush::None || !player.onGround || globalTime < bumpReady) return;
    bumpReady = globalTime + 2.0f;
    beginRush(Rush::Bump, BUMP_DURATION);
    playSound("po/bump");
}

void fingerHold() {
    if (rush != Rush::None || globalTime < fingerReady) return;
    const glm::vec3 origin = eyePosition(), direction = forwardDir();
    Enemy* target = nullptr;
    float nearest = FINGER_RANGE;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 point = center(enemy), offset = point - origin;
        const float distance = glm::length(offset);
        if (distance >= nearest || glm::dot(offset, direction) < 0.83f * distance ||
            segmentBlocked(origin, point)) continue;
        nearest = distance;
        target = &enemy;
    }
    if (!target) return;
    fingerReady = globalTime + 12.0f;
    waveCenter = center(*target);
    waveT = WAVE_DURATION;
    damageEnemy(*target, 4.0f, direction);
    for (auto& enemy : enemies) {
        if (&enemy == target || !enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 point = center(enemy), offset = point - waveCenter;
        const float distance = glm::length(offset);
        if (distance > WAVE_RADIUS || segmentBlocked(waveCenter, point)) continue;
        const glm::vec2 horizontal(offset.x, offset.z);
        const glm::vec2 shove = glm::length(horizontal) > 0.001f ? glm::normalize(horizontal) : flatForward();
        hit(enemy, 1.5f, {shove.x, 0.0f, shove.y}, 2.5f);
    }
    spawnSparks(waveCenter, gold.color, 40, 8.0f);
    playSound("po/finger");
    playSoundAt("po/gong", waveCenter, 1.0f, 0.9f);
}

void innerPeace() {
    if (rush != Rush::None || globalTime < peaceReady) return;
    peaceReady = globalTime + 8.0f;
    peaceT = PEACE_DURATION;
    spawnSparks(player.pos + glm::vec3(0, 0.8f, 0), gold.color, 12, 1.6f);
    playSound("po/gong", 0.45f, 1.25f);
}

void roll() {
    if (rush != Rush::None || !player.onGround || globalTime < rollReady) return;
    rollReady = globalTime + 4.0f;
    beginRush(Rush::Roll, ROLL_DURATION);
    rollGuard = true;
    const glm::vec2 forward = flatForward(), right(-forward.y, forward.x);
    glm::vec2 wish(0.0f);
    if (glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS) wish += forward;
    if (glfwGetKey(gWindow, GLFW_KEY_S) == GLFW_PRESS) wish -= forward;
    if (glfwGetKey(gWindow, GLFW_KEY_D) == GLFW_PRESS) wish += right;
    if (glfwGetKey(gWindow, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
    if (glm::length(wish) > 0.01f) rushDir = glm::normalize(wish);
    playSound("po/roll", 0.8f);
}

glm::vec2 groundVelocity(float dt, glm::vec2, glm::vec2 adjusted) {
    if (rush == Rush::None || dt <= 0.0f) return adjusted;
    const float speed = rush == Rush::Roll ? 17.0f : 9.0f;
    return rushDir * speed * std::min(1.0f, rushT / dt);
}

void stopRush() {
    rush = Rush::None;
    rollGuard = false;
    rushT = 0.0f;
}

void tick(float dt) {
    punchT = std::max(0.0f, punchT - dt);
    peaceT = std::max(0.0f, peaceT - dt);
    waveT = std::max(0.0f, waveT - dt);
    if (rush == Rush::None) return;
    const glm::vec3 from = previousPos, to = player.pos;
    previousPos = to;
    const glm::vec3 body(0.0f, 0.65f, 0.0f);
    const glm::vec3 direction(rushDir.x, 0.0f, rushDir.y);
    if (glm::distance(from, to) < 2.0f + 17.0f * dt) {
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                enemy.poRushHit == rushSerial ||
                !segHitsCylinder(from + body, to + body + direction * 0.7f, enemy.pos, ENEMY_R + 0.65f, ENEMY_H) ||
                segmentBlocked(to + body, center(enemy))) continue;
            enemy.poRushHit = rushSerial;
            glm::vec3 shoveDir = direction;
            if (rush == Rush::Roll) {
                shoveDir = {-direction.z, 0.0f, direction.x};
                if (glm::dot(enemy.pos - to, shoveDir) < 0.0f) shoveDir = -shoveDir;
            }
            hit(enemy, rush == Rush::Roll ? 0.5f : 0.7f, shoveDir, 1.7f);
            playSoundAt(rush == Rush::Roll ? "po/hit" : "po/bump", enemy.pos, 0.8f, 0.9f);
        }
    }
    rushT -= dt;
    if (rushT <= 0.0f || !player.onGround) {
        player.vel.x *= 0.4f;
        player.vel.z *= 0.4f;
        stopRush();
    }
}

bool blockEnvironmentTick() {
    if (!rollGuard) return false;
    rollGuard = false;
    spawnSparks(player.pos + glm::vec3(0, 0.8f, 0), gold.color, 14, 3.2f);
    return true;
}

void clearActive() {
    stopRush();
    peaceT = waveT = 0.0f;
    punchT = 0.0f;
    combo = 0;
}

void equip() {
    for (const char* name : {"po/swing", "po/hit", "po/bump", "po/gong", "po/finger", "po/roll"}) preloadSound(name);
    clearActive();
}

void reset() {
    clearActive();
    punchReady = bumpReady = fingerReady = peaceReady = rollReady = 0.0f;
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

const Model* fistModel() {
    static const Model* model = loadModel("assets/characters/po/", "fist", true);
    return model;
}

// 털 껍질 (shell fur): 같은 모델을 법선 방향으로 조금씩 부풀려 FUR_SHELLS 겹 더 그리고, 겹마다 UV 칸 속 가닥 자리만 남긴다.
// 텍스처가 어두운 곳(털)에만 나고 붕대엔 안 난다. 겹이 높을수록 가닥이 가늘고 밝아지며, 가장자리에 영화 같은 윤기
constexpr int FUR_SHELLS = 10;
const char* const FUR_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 10) in vec2 aUV;
uniform mat4 uVP, uModel;
uniform float uLen, uLevel;
out vec3 vN, vW;
out vec2 vUV;
void main() {
    vec3 n = normalize(aNormal);
    vec4 w = uModel * vec4(aPos + n * uLen * uLevel, 1.0);
    vW = w.xyz;
    vN = mat3(transpose(inverse(uModel))) * n;
    vUV = aUV;
    gl_Position = uVP * w;
}
)";
const char* const FUR_FS = R"(#version 330 core
in vec3 vN, vW;
in vec2 vUV;
layout(location = 0) out vec4 frag;
uniform sampler2D uTex;
uniform vec3 uEye, uTint;
uniform float uLevel;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void main() {
    vec3 t = texture(uTex, vUV).rgb;
    float fur = 1.0 - smoothstep(0.30, 0.45, max(t.r, max(t.g, t.b)));
    vec3 c = pow(t, vec3(2.2));                              // 텍스처는 sRGB, 장면은 선형
    c = mix(c, vec3(dot(c, vec3(0.3, 0.59, 0.11))), 0.75) * uTint;   // 갈색기를 빼 영화 포의 검회색 털로
    vec2 cell = vUV * 700.0;
    vec2 id = floor(cell);
    float h = hash(id);
    float r = length(fract(cell) - 0.5 - (vec2(hash(id + 3.1), hash(id + 7.7)) - 0.5) * 0.3);
    if (fur < 0.5 || h < uLevel * 0.85 || r > 0.55 * (1.0 - uLevel)) discard;
    vec3 n = normalize(vN), v = normalize(uEye - vW);
    vec3 l = normalize(vec3(0.35, 1.0, 0.25));
    float wrap = max(0.15 + 0.85 * dot(n, l), 0.12);
    float ao = mix(0.45, 1.0, uLevel);                       // 털 뿌리는 어둡고 끝은 밝다
    float rim = pow(1.0 - abs(dot(n, v)), 2.5) * uLevel;
    vec3 col = c * wrap * ao * 2.4 + rim * vec3(0.13, 0.13, 0.15) * (0.4 + 0.6 * wrap);
    frag = vec4(col, 1.0);
}
)";
struct Fur { GLuint prog = 0; GLint vp = -1, model = -1, len = -1, level = -1, tex = -1, eye = -1, tint = -1; bool tried = false; } fur;

GLuint linkProgram(const char* vsSrc, const char* fsSrc, const char* name) {
    const GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc, name);
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, name);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { glDeleteProgram(prog); prog = 0; }
    return prog;
}

bool furReady() {
    if (fur.tried) return fur.prog != 0;
    fur.tried = true;
    fur.prog = linkProgram(FUR_VS, FUR_FS, "po_fur");
    if (!fur.prog) return false;
    fur.vp = glGetUniformLocation(fur.prog, "uVP");
    fur.model = glGetUniformLocation(fur.prog, "uModel");
    fur.len = glGetUniformLocation(fur.prog, "uLen");
    fur.level = glGetUniformLocation(fur.prog, "uLevel");
    fur.tex = glGetUniformLocation(fur.prog, "uTex");
    fur.eye = glGetUniformLocation(fur.prog, "uEye");
    fur.tint = glGetUniformLocation(fur.prog, "uTint");
    return true;
}

// 바탕(drawModel) 위에 털 겹들. 모델 공간 길이 len (주먹 팔은 S 0.58 이라 0.03 ≈ 1.7 cm)
void drawFurShells(const Model* m, const glm::mat4& model, glm::vec3 tint, float len) {
    if (!m || shadowPass || !furReady()) return;
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    glUseProgram(fur.prog);
    glUniformMatrix4fv(fur.vp, 1, GL_FALSE, &sceneVP[0][0]);
    glUniformMatrix4fv(fur.model, 1, GL_FALSE, &model[0][0]);
    glUniform1f(fur.len, len);
    const glm::vec3 eye = eyePosition();
    glUniform3f(fur.eye, eye.x, eye.y, eye.z);
    glUniform3f(fur.tint, tint.r, tint.g, tint.b);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m->tex[0]);
    glUniform1i(fur.tex, 0);
    glBindVertexArray(m->mesh.vao);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);    // 두 번째 출력(법선 버퍼)은 바탕 모델 것 그대로
    for (int i = 1; i <= FUR_SHELLS; ++i) {
        glUniform1f(fur.level, (float)i / FUR_SHELLS);
        if (m->mesh.ebo) glDrawElements(GL_TRIANGLES, m->mesh.count, GL_UNSIGNED_INT, nullptr);
        else glDrawArrays(GL_TRIANGLES, 0, m->mesh.count);
    }
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(0);
    glUseProgram(previous);
}

// 구운 주먹 팔(bake_model 그대로, 미터, 길이 0.96): +X 가 팔꿈치 → 주먹, 말아 쥔 손가락 쪽 +Z. 붕대 x 0.07~0.30, 주먹 가운데 x 0.38.
// fist(카메라 공간)에 주먹 가운데를 두고, 팔은 팔꿈치 → 주먹 방향, 손가락 쪽은 palm 방향. mirror 면 Y 를 뒤집어 반대 손
glm::mat4 armPose(const glm::mat4& view, glm::vec3 fist, glm::vec3 elbow, glm::vec3 palm, bool mirror) {
    constexpr float S = 0.58f;
    const glm::vec3 x = glm::normalize(fist - elbow);
    const glm::vec3 z = glm::normalize(palm - x * glm::dot(palm, x));
    const glm::mat4 basis(glm::vec4(x, 0), glm::vec4(glm::cross(z, x), 0), glm::vec4(z, 0), glm::vec4(fist, 1));
    return view * basis * glm::scale(glm::mat4(1), {S, mirror ? -S : S, S}) * glm::translate(glm::mat4(1), {-0.38f, 0.0f, 0.0f});
}

void drawHand(const glm::mat4& invView, float bobX, float bobY) {
    const float prayer = glm::smoothstep(0.0f, 0.18f, PEACE_DURATION - peaceT) *
        glm::smoothstep(0.0f, 0.18f, peaceT);
    const float swing = punchT / 0.22f;
    const float rolling = rush == Rush::Roll ? 1.0f : 0.0f;
    const float rollPhase = rolling * (ROLL_DURATION - rushT) * 17.0f;
    const float bump = rush == Rush::Bump ? sinf(PI * rushT / BUMP_DURATION) : 0.0f;
    const glm::mat4 view = invView * TRS({bobX * (1.0f - prayer), bobY * (1.0f - prayer), 0}, {1, 1, 1});
    // 털이 까맣게 뭉개지지 않게 조금 밝히고 윤기. 내면의 평화 동안은 금빛
    const Material furMat{glm::mix(glm::vec3(1.0f), glm::vec3(1.35f, 1.15f, 0.75f), prayer * 0.5f), 0.45f, 20.0f, prayer * 0.08f, PAT_MODEL};
    for (int hand = 0; hand < 2; ++hand) {
        const float side = hand == 0 ? -1.0f : 1.0f;
        const float punch = combo == 3 || hand == combo - 1 ? sinf(PI * swing) : 0.0f;
        // 쿵푸 자세: 주먹을 얼굴 아래 앞으로 들고, 치면 가운데로 곧게 뻗는다
        glm::vec3 fist(side * (0.25f - 0.15f * punch), -0.19f + 0.02f * punch, -0.62f - 0.30f * punch - bump * 0.15f);
        fist = glm::mix(fist, glm::vec3(side * 0.20f, -0.40f + 0.035f * sinf(rollPhase + hand * PI), -0.50f), rolling);
        fist = glm::mix(fist, glm::vec3(side * 0.075f, -0.22f, -0.58f), prayer);
        const glm::vec3 elbow(side * (0.56f - 0.2f * punch), -0.74f + 0.2f * punch, -0.30f - 0.3f * punch);
        // 손가락 쪽: 평소 안쪽·뒤 (말아 쥔 손가락이 보인다), 칠 때 아래 (손등·주먹), 합장 때 서로 마주 본다
        glm::vec3 palm = glm::normalize(glm::mix(glm::vec3(-side * 0.7f, 0.1f, 1.0f), glm::vec3(-side * 0.6f, -1.0f, 0.0f), punch));
        palm = glm::normalize(glm::mix(palm, glm::vec3(-side, 0.0f, 0.0f), prayer));
        const glm::mat4 pose = armPose(view, fist, elbow, palm, hand == 1);
        drawModel(fistModel(), pose, furMat);
        drawFurShells(fistModel(), pose, furMat.color, 0.03f);
        if (waveT > WAVE_DURATION - 0.24f && hand == 1 && prayer < 0.1f)
            drawMesh(ballMesh(), glm::translate(view, fist + glm::vec3(0, 0.08f, -0.06f)) * TRS({}, glm::vec3(0.075f)), gold);
    }
}

// 용 기운 발광: 공 메쉬를 늘인 획을 더하기 섞기로 두 번 (넓고 옅은 겉빛 + 가늘고 흰 속빛). 정면일수록 진하고 가장자리로 사라져
// 딱딱한 공 테두리 대신 빛 덩어리로 보이고, HDR 값이라 블룸이 번진다
const char* const GLOW_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uVP, uModel;
out vec3 vN, vW;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vW = w.xyz;
    vN = mat3(transpose(inverse(uModel))) * aNormal;
    gl_Position = uVP * w;
}
)";
const char* const GLOW_FS = R"(#version 330 core
in vec3 vN, vW;
out vec4 frag;
uniform vec3 uEye, uColor;
uniform vec2 uP;   // x 세기, y 흰 속빛 비율
void main() {
    float f = abs(dot(normalize(vN), normalize(uEye - vW)));
    float a = pow(f, 2.2) * uP.x;
    vec3 col = mix(uColor, vec3(1.0, 0.97, 0.85), pow(f, 6.0) * uP.y);
    frag = vec4(col * a, a);
}
)";
struct Glow { GLuint prog = 0; GLint vp = -1, model = -1, eye = -1, color = -1, p = -1; bool tried = false; } glow;

bool glowReady() {
    if (glow.tried) return glow.prog != 0;
    glow.tried = true;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, GLOW_VS, "po_glow.vert");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, GLOW_FS, "po_glow.frag");
    if (!vs || !fs) return false;
    glow.prog = glCreateProgram();
    glAttachShader(glow.prog, vs);
    glAttachShader(glow.prog, fs);
    glLinkProgram(glow.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(glow.prog, GL_LINK_STATUS, &linked);
    if (!linked) { glDeleteProgram(glow.prog); glow.prog = 0; return false; }
    glow.vp = glGetUniformLocation(glow.prog, "uVP");
    glow.model = glGetUniformLocation(glow.prog, "uModel");
    glow.eye = glGetUniformLocation(glow.prog, "uEye");
    glow.color = glGetUniformLocation(glow.prog, "uColor");
    glow.p = glGetUniformLocation(glow.prog, "uP");
    return true;
}

// 더하기 섞기·깊이 쓰기 끔 (ability_3 FxScope 와 같은 방식), 끝나면 되돌린다
struct GlowScope {
    GLint program = 0, src = GL_ONE, dst = GL_ZERO;
    GLboolean blend = GL_FALSE, cull = GL_FALSE, depthWrite = GL_TRUE;
    GlowScope() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        blend = glIsEnabled(GL_BLEND);
        cull = glIsEnabled(GL_CULL_FACE);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
        glGetIntegerv(GL_BLEND_SRC_RGB, &src);
        glGetIntegerv(GL_BLEND_DST_RGB, &dst);
        glUseProgram(glow.prog);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glUniformMatrix4fv(glow.vp, 1, GL_FALSE, &sceneVP[0][0]);
        const glm::vec3 eye = eyePosition();
        glUniform3f(glow.eye, eye.x, eye.y, eye.z);
        glBindVertexArray(ballMesh().vao);
    }
    ~GlowScope() {
        glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(depthWrite);
        if (cull) glEnable(GL_CULL_FACE);
        glBlendFunc(src, dst);
        if (!blend) glDisable(GL_BLEND);
        glBindVertexArray(0);
        glUseProgram(program);
    }
};

// 획 하나: strength 는 1 근처 (0 이면 안 보임). 겉빛 2.6 배 굵기 + 속빛
void energyStroke(glm::vec3 a, glm::vec3 b, float thickness, float strength) {
    const glm::vec3 delta = b - a;
    const float length = glm::length(delta);
    if (length < 0.001f || strength <= 0.0f) return;
    const glm::mat4 base = glm::translate(glm::mat4(1), (a + b) * 0.5f) * orientTo(delta / length);
    const glm::vec3 color = gold.color * glm::vec3(1.0f, 0.8f, 0.45f);
    glUniform3f(glow.color, color.r, color.g, color.b);
    for (int layer = 0; layer < 2; ++layer) {
        const float t = thickness * (layer == 0 ? 2.6f : 1.0f);
        const glm::mat4 model = base * glm::scale(glm::mat4(1), {t, t, length + t});
        glUniformMatrix4fv(glow.model, 1, GL_FALSE, &model[0][0]);
        glUniform2f(glow.p, strength * (layer == 0 ? 0.05f : 0.32f), layer == 0 ? 0.0f : 0.8f);
        glDrawArrays(GL_TRIANGLES, 0, ballMesh().count);
    }
}

void drawDragon(float progress, float fire) {
    const float angle = progress * 4.8f;
    const glm::vec3 rise(0, 1, 0);
    const auto coil = [&](float t) {
        const float a = angle - t * 5.3f;
        const float radius = 0.75f + 1.35f * sinf(t * PI);
        return waveCenter + glm::vec3(cosf(a) * radius, 0.2f + progress * 2.2f + (1.0f - t) * 2.6f,
            sinf(a) * radius);
    };
    constexpr int segments = 26;
    for (int i = 0; i < segments; ++i) {
        const float t = static_cast<float>(i) / segments;
        const glm::vec3 from = coil(t), to = coil(static_cast<float>(i + 1) / segments);
        // 비늘처럼 머리에서 꼬리로 흐르는 밝기 물결
        energyStroke(from, to, 0.31f * (1.0f - t) + 0.055f, fire * (0.7f + 0.3f * sinf(t * 22.0f - globalTime * 16.0f)));
        if (i % 3 == 0) energyStroke(from, from + rise * (0.34f * (1.0f - t)), 0.085f, fire);
    }
    const glm::vec3 head = coil(0.0f);
    const glm::vec3 f = glm::normalize(glm::vec3(-sinf(angle), 0.12f, cosf(angle)));
    const glm::vec3 side = glm::normalize(glm::cross(f, rise));
    energyStroke(head - f * 0.27f, head + f * 0.34f, 0.51f, fire);
    energyStroke(head + f * 0.14f, head + f * 0.66f - rise * 0.09f, 0.27f, fire);
    energyStroke(head - rise * 0.17f, head + f * 0.60f - rise * 0.26f, 0.115f, fire);
    for (float sign : {-1.0f, 1.0f}) {
        const glm::vec3 cheek = head + sign * side * 0.18f;
        const glm::vec3 horn = cheek - f * 0.28f + rise * 0.52f;
        energyStroke(cheek, horn, 0.12f, fire);
        energyStroke(horn, horn - f * 0.30f + rise * 0.19f, 0.075f, fire);
        const glm::vec3 whisker = cheek + f * 0.58f;
        const glm::vec3 bend = whisker + sign * side * 0.45f - rise * 0.16f;
        energyStroke(whisker, bend, 0.075f, fire);
        energyStroke(bend, bend + sign * side * 0.37f - f * 0.23f + rise * 0.10f, 0.05f, fire);
    }
}

void drawWorld() {
    if (shadowPass) return;
    if (peaceT > 0.0f && peaceT < PEACE_DURATION) {
        const float strength = glm::smoothstep(0.0f, 0.22f, peaceT) *
            glm::smoothstep(0.0f, 0.22f, PEACE_DURATION - peaceT);
        const Material aura{{0.74f, 0.54f, 0.22f}, 0.0f, 8.0f, strength * 0.28f, PAT_PLAIN};
        for (int i = 0; i < 12; ++i) {
            const float a = i * 2.39996f + globalTime * 1.25f;
            const float phase = glm::fract(0.37f * globalTime + i / 12.0f);
            const float size = strength * (0.045f + 0.065f * sinf(PI * phase));
            const glm::vec3 offset(cosf(a) * 0.67f, 0.12f + phase * 1.4f, sinf(a) * 0.67f);
            drawMesh(ballMesh(), TRS(player.pos + offset, {size, size * 2.2f, size}), aura);
        }
    }
}

// 반투명 패스 (블렌딩 켜짐·깊이 쓰기 꺼짐): 황금 용 기운
void drawEffects() {
    if (waveT <= 0.0f) return;
    const float progress = 1.0f - waveT / WAVE_DURATION;
    if (!glowReady()) return;
    const GlowScope scope;
    const float fire = glm::smoothstep(0.0f, 0.08f, progress) * (1.0f - progress * progress) * 1.6f;
    const float radius = glm::mix(0.20f, WAVE_RADIUS, glm::smoothstep(0.0f, 0.84f, progress));
    constexpr int segments = 40;
    // Draw full great circles in several planes so the expanding shell reads as a sphere.
    for (int ring = 0; ring < 4; ++ring) {
        const float spin = ring * PI / 3.0f + progress * 0.55f;
        const glm::vec3 u(cosf(spin), 0.0f, sinf(spin));
        const glm::vec3 v = ring == 0 ? glm::vec3(-u.z, 0.0f, u.x) : glm::vec3(0, 1, 0);
        const auto point = [&](int i) {
            const float theta = 2.0f * PI * i / segments;
            return waveCenter + radius * (u * cosf(theta) + v * sinf(theta));
        };
        const float width = (ring == 0 ? 0.21f : 0.14f) * (1.0f - progress * 0.7f);
        for (int i = 0; i < segments; ++i) {
            const glm::vec3 from = point(i), to = point(i + 1);
            energyStroke(from, to, width, fire);
        }
    }
    drawDragon(progress, fire);
}


void drawHud(Batch2D& b, int w, int h) {
    const float scale = h / 420.0f;
    const auto status = [&](const char* label, float available, bool active, int row) {
        std::string text(label);
        if (active) text += " ACTIVE";
        else if (available > globalTime) text += " " + std::to_string((int)ceilf(available - globalTime));
        drawText(b, w - textWidth(text, scale) - 12 * scale, row * scale, scale, text,
            active ? glm::vec4(gold.color, 1.0f) : glm::vec4(1.0f));
    };
    status("[Q] SKADOOSH", fingerReady, waveT > 0.0f, 16);
    status("[E] INVULNERABLE", peaceReady, peaceT > 0.0f, 30);
    status("[SHIFT] ROLL", rollReady, rollGuard, 44);
}

AbilityDef definition() {
    AbilityDef ability{};
    ability.id = 9;
    ability.name = "PO";
    ability.help = "LMB KUNG FU   RMB BELLY BUMP   Q SKADOOSH\nE INNER PEACE   SHIFT PANDA ROLL";
    ability.lmb = punch;
    ability.rmb = bellyBump;
    ability.q = fingerHold;
    ability.e = innerPeace;
    ability.shift = roll;
    ability.update = tick;
    ability.groundVelocity = groundVelocity;
    ability.damageImmune = [] { return peaceT > 0.0f; };
    ability.onEnvironmentTick = blockEnvironmentTick;
    ability.equip = equip;
    ability.unequip = clearActive;
    ability.enterRoom = clearActive;
    ability.reset = reset;
    ability.drawHand = drawHand;
    ability.drawWorld = drawWorld;
    ability.drawEffects = drawEffects;
    ability.drawHud = drawHud;
    return ability;
}
}

REGISTER_ABILITY(definition());
