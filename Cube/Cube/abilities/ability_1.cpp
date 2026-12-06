// 능력 1: 캡틴 아메리카
// 좌클 방패/주먹 번갈아 근접, 우클 가드(정면 반사, 6번 막으면 깨짐), E 방패 던지기/회수, Q 튕기기, Shift 달리기 + 착지 슬라이드
#include "ability_1.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

CapState cap;
const int GUARD_MAX = 6;            // 이만큼 막으면 가드가 깨진다
const float Q_DETECT_RANGE = 25.0f, E_COOLDOWN = 1.0f, Q_COOLDOWN = 8.0f;
const float SHIELD_SPEED = 42.0f, THROW_RANGE = 48.0f;
const int RICO_BOUNCES = 12;
static float guardBlend = 0.0f;         // 1인칭 그림: 0 평소 ↔ 1 가드 자세 (부드럽게)
static float hitSndCd = 0.0f;           // 날아가는 방패가 한 적을 여러 프레임 긁어도 맞는 소리는 한 번

// 원작 소리 (마블 라이벌즈, tools/captain_sounds.py → sound_convert.py captain). 맞은 자리엔 섬광도
static void capFxHit(glm::vec3 at);
static void capFxUpdate();
static void shieldHitSound(glm::vec3 at, float vol = 1.0f) {
    if (hitSndCd > 0.0f) return;
    hitSndCd = 0.08f;
    capFxHit(at);
    playSoundAt("captain/shield_hit", at, vol, 0.95f + 0.1f * frand(0.0f, 1.0f));
}

static glm::vec3 flatForward() { return glm::vec3(sinf(player.yaw), 0.0f, -cosf(player.yaw)); }

static void guardHit() {
    cap.guardHits++;
    cap.guardRegen = 0.0f;
    if (cap.guardHits >= GUARD_MAX) {
        cap.guarding = false;
        cap.guardLock = 3.0f;
        cap.guardHits = 0;
        bannerText = "GUARD BROKEN";
        bannerT = 1.5f;
    }
}

// 가드 중이고 정면 쪽에서 오면 막는다. 총알이면 바라보는 방향으로 되쏘아 보낸다 (적도 맞힌다)
static bool capOnHit(glm::vec3 incoming, Bullet* b) {
    if (!cap.guarding || glm::dot(-glm::normalize(incoming), forwardDir()) <= 0.3f) return false;
    guardHit();
    playSound("captain/block", 1.0f, 0.95f + 0.1f * frand(0.0f, 1.0f));
    if (b) {
        b->fromPlayer = true;
        b->vel = forwardDir() * 45.0f;
        b->pos = eyePosition() + forwardDir() * 0.8f;
        b->life = 3.0f;
        spawnSparks(b->pos, glm::vec3(0.8f, 0.9f, 1.0f), 8, 3.0f);
    }
    return true;
}

// 좌클릭: 방패를 들고 있으면 오른손 방패 ↔ 왼손 주먹 번갈아, 방패가 없으면 약한 맨손 좌우 번갈아
void capMelee() {
    if (!curAbility() || cap.meleeCd > 0.0f || cap.guarding) return;
    bool held = cap.shield == SH_HELD;
    cap.meleeSide = 1 - cap.meleeSide;     // 맨손이면 왼손 ↔ 오른손 주먹
    cap.meleeT = 0.22f;
    cap.meleeCd = held ? 0.3f : 0.38f;
    float range = held ? 2.9f : 2.2f, dmg = held ? 1.0f : 0.5f;
    playSound(held && cap.meleeSide == 0 ? "captain/punch_b" : "captain/punch", 0.9f, 0.95f + 0.1f * frand(0.0f, 1.0f));
    bool hit = false;
    glm::vec3 fH = flatForward();
    for (auto& e : enemies) {
        if (!e.alive || e.spawnT < 0.5f) continue;
        glm::vec3 to = e.pos - player.pos;
        float dy = to.y;
        to.y = 0.0f;
        float d = glm::length(to);
        if (d > range + ENEMY_R || fabsf(dy) > 2.0f) continue;
        if (d > 0.3f && glm::dot(to / d, fH) < 0.35f) continue;
        spawnSparks(e.pos + glm::vec3(0, 1.2f, 0), held ? glm::vec3(0.9f, 0.9f, 1.0f) : glm::vec3(1.0f, 0.7f, 0.4f), 6, 3.0f);
        damageEnemy(e, dmg, fH);
        if (held && cap.meleeSide == 0) capFxHit(e.pos + glm::vec3(0, 1.2f, 0));   // 방패치기만 섬광 (주먹은 불꽃만)
        if (e.alive) e.pos += fH * specialPush(0.8f);    // 살아남으면 밀려난다
        hit = true;
    }
    if (hit) playSound("captain/punch_hit", 1.0f, 0.95f + 0.1f * frand(0.0f, 1.0f));
}

// 선분이 처음 닿는 벽/구조물과 그 면의 법선 (바닥 평면 포함)
static bool castWall(glm::vec3 p0, glm::vec3 p1, float& tHit, glm::vec3& nHit) {
    float best = 2.0f;
    for (const auto& b : boxes) {
        if (!b.solid) continue;
        float t;
        if (!segAABB(p0, p1, b.bmin(), b.bmax(), t) || t >= best) continue;
        best = t;
        glm::vec3 hp = p0 + (p1 - p0) * t, mn = b.bmin(), mx = b.bmax();
        float dmin = 1e9f;
        for (int a = 0; a < 3; ++a) {
            if (hp[a] - mn[a] < dmin) { dmin = hp[a] - mn[a]; nHit = glm::vec3(0.0f); nHit[a] = -1.0f; }
            if (mx[a] - hp[a] < dmin) { dmin = mx[a] - hp[a]; nHit = glm::vec3(0.0f); nHit[a] = 1.0f; }
        }
    }
    if (p1.y < 0.0f && p0.y >= 0.0f) {
        float t = p0.y / (p0.y - p1.y);
        if (t < best) { best = t; nHit = glm::vec3(0, 1, 0); }
    }
    tHit = best;
    return best <= 1.0f;
}

// 방패가 지나가는 선분에 걸린 적은 모두 피해 (관통)
static int shieldSweep(glm::vec3 p0, glm::vec3 p1) {
    int n = 0;
    glm::vec3 d = p1 - p0;
    if (glm::length(d) < 1e-5f) return 0;
    for (auto& e : enemies)
        if (e.alive && e.spawnT >= 0.5f && segHitsCylinder(p0, p1, e.pos, ENEMY_R + 0.4f, ENEMY_H)) {
            damageEnemy(e, 1.0f, glm::normalize(d));
            shieldHitSound(e.pos + glm::vec3(0, 1.0f, 0));
            ++n;
        }
    return n;
}

// 방패가 다음에 쫓을 적: 지금 자리에서 보이는 가장 가까운 적
static bool shieldTarget(glm::vec3 p, glm::vec3& dir) {
    float best = Q_DETECT_RANGE;
    bool found = false;
    for (const auto& e : enemies) {
        if (!e.alive || e.spawnT < 0.5f) continue;
        glm::vec3 c = e.pos + glm::vec3(0, 1.0f, 0);
        float L = glm::length(c - p);
        if (L < 0.5f || L >= best || segmentBlocked(p, c)) continue;
        best = L;
        dir = (c - p) / L;
        found = true;
    }
    return found;
}

// E: 방패를 던진다 / 이미 나가 있으면 날아온 길을 거슬러 돌아오게
static void capKeyE() {
    if (cap.shield == SH_HELD) {
        if (cap.eCd > 0.0f) return;
        glm::vec3 fwd = forwardDir();
        cap.shield = SH_OUT;
        cap.sPos = cap.sStart = eyePosition() + fwd * 0.9f;
        cap.sDir = fwd;
        cap.sTravel = 0.0f;
        cap.guarding = false;
        playSound("captain/throw");
        if (frand(0.0f, 1.0f) < 0.35f) playSound("captain/vo_throw", 0.9f);
    } else if (cap.shield == SH_OUT || cap.shield == SH_WAIT) {
        cap.shield = SH_BACK;
        cap.retToStart = true;
    }
}

// Q: 지형과 적 사이를 직선으로 튕겨 다닌다. 방향은 부딪힐 때만 바뀌고, 그때 보이는 적을 향한다
static void capKeyQ() {
    if (cap.shield != SH_HELD || cap.qCd > 0.0f) return;
    glm::vec3 fwd = forwardDir();
    cap.sPos = eyePosition() + fwd * 0.9f;
    cap.sDir = fwd;
    cap.shield = shieldTarget(cap.sPos, cap.sDir) ? SH_RICO : SH_HOME;
    cap.bounces = 0;
    cap.sTime = 0.0f;
    cap.guarding = false;
    playSound("captain/rico");
    playSound("captain/vo_rico", 0.9f);
}

static void updateShield(float dt) {
    if (cap.shield == SH_HELD) return;
    cap.spin += dt * 20.0f;
    cap.sTime += dt;
    float step = SHIELD_SPEED * dt;
    glm::vec3 eye = eyePosition();
    switch (cap.shield) {
    case SH_OUT: {
        glm::vec3 p1 = cap.sPos + cap.sDir * step;
        float t;
        glm::vec3 n;
        if (castWall(cap.sPos, p1, t, n)) {
            p1 = cap.sPos + (p1 - cap.sPos) * t - cap.sDir * 0.3f;   // 벽에 꽂혀 기다린다
            cap.shield = SH_WAIT;
            shieldHitSound(p1, 0.7f);
        }
        shieldSweep(cap.sPos, p1);
        cap.sTravel += glm::length(p1 - cap.sPos);
        cap.sPos = p1;
        if (cap.sTravel >= THROW_RANGE) cap.shield = SH_WAIT;
        break;
    }
    case SH_BACK: {
        // 던진 자리까지 같은 직선을 거슬러 온 뒤 플레이어 손으로
        glm::vec3 target = cap.retToStart ? cap.sStart : eye;
        glm::vec3 d = target - cap.sPos;
        float L = glm::length(d);
        glm::vec3 p1 = L <= step ? target : cap.sPos + d / L * step;
        shieldSweep(cap.sPos, p1);
        cap.sPos = p1;
        if (cap.retToStart && L <= step) cap.retToStart = false;
        if (!cap.retToStart && glm::length(eye - cap.sPos) < 1.2f) { cap.shield = SH_HELD; cap.eCd = E_COOLDOWN; playSound("captain/catch"); }
        break;
    }
    case SH_RICO: {
        glm::vec3 p1 = cap.sPos + cap.sDir * step;
        // 이번 걸음에 걸린 가장 가까운 적 → 맞히고 그 자리에서 다음 적으로 방향을 튼다
        Enemy* hitE = nullptr;
        float hitAlong = 1e9f;
        for (auto& e : enemies)
            if (e.alive && e.spawnT >= 0.5f && segHitsCylinder(cap.sPos, p1, e.pos, ENEMY_R + 0.4f, ENEMY_H)) {
                float along = glm::dot(e.pos + glm::vec3(0, 1.0f, 0) - cap.sPos, cap.sDir);
                if (along < hitAlong) { hitAlong = along; hitE = &e; }
            }
        float t;
        glm::vec3 n;
        bool wall = castWall(cap.sPos, p1, t, n);
        if (hitE && (!wall || hitAlong <= t * step)) {
            cap.sPos += cap.sDir * glm::clamp(hitAlong, 0.0f, step);
            damageEnemy(*hitE, 1.0f, cap.sDir);
            hitSndCd = 0.0f;
            shieldHitSound(cap.sPos);
            ++cap.bounces;
            glm::vec3 d;
            if (shieldTarget(cap.sPos, d)) cap.sDir = d;
            else cap.shield = SH_HOME;
        } else if (wall) {
            cap.sPos = cap.sPos + (p1 - cap.sPos) * t + n * 0.15f;
            shieldHitSound(cap.sPos, 0.6f);
            ++cap.bounces;
            glm::vec3 d;
            if (shieldTarget(cap.sPos, d)) cap.sDir = d;
            else cap.shield = SH_HOME;
        } else {
            if (shieldTarget(cap.sPos, cap.sDir)) cap.sPos = p1;
            else cap.shield = SH_HOME;
        }
        if (cap.bounces >= RICO_BOUNCES || cap.sTime > 7.0f) cap.shield = SH_HOME;
        break;
    }
    case SH_HOME: {
        glm::vec3 d = eye - cap.sPos;
        float L = glm::length(d);
        if (L < 1.2f) { cap.shield = SH_HELD; cap.qCd = specialCooldown(Q_COOLDOWN); playSound("captain/catch"); break; }
        glm::vec3 p1 = cap.sPos + d / L * std::min(step, L);
        shieldSweep(cap.sPos, p1);
        cap.sPos = p1;
        break;
    }
    default: break;
    }
}

// 매 프레임: 타이머, 가드(우클 누르는 동안), 좌클 누르고 있으면 연속 근접, 날아간 방패
// 맞음·죽음 신음 (원작 breath). 게임 공용 상태를 본다: hurtPlayer 가 hurtT 를 1 로 올리고, 죽으면 player.dead
static bool capWasDead = false;
static float capLastHurtT = 0.0f, capKillReady = 0.0f;
static int capLastKills = -1;
static void capVoice() {
    if (player.dead && !capWasDead) playSound("captain/death");
    else if (!player.dead && player.hurtT > capLastHurtT + 0.5f) playSound("captain/hurt", 1.0f, frand(0.95f, 1.05f));
    else if (!player.dead && capLastKills >= 0 && ::kills > capLastKills && globalTime >= capKillReady && frand(0.0f, 1.0f) < 0.4f) {
        playSound("captain/vo_kill", 0.9f);     // 원작 일반 처치 대사 (ko_normal)
        capKillReady = globalTime + 3.0f;
    }
    capWasDead = player.dead;
    capLastHurtT = player.hurtT;
    capLastKills = ::kills;
}

static void capUpdate(float dt) {
    capVoice();
    cap.meleeT = std::max(0.0f, cap.meleeT - dt);
    cap.meleeCd -= dt;
    cap.eCd = std::max(0.0f, cap.eCd - dt);
    cap.qCd = std::max(0.0f, cap.qCd - dt);
    cap.guardLock -= dt;
    hitSndCd -= dt;
    const bool wasGuarding = cap.guarding;
    bool canGuard = cap.shield == SH_HELD && cap.guardLock <= 0.0f && cap.meleeT <= 0.0f;
    if (abilityHeld(AK_RMB) && canGuard) {
        cap.guarding = true;
    } else {
        cap.guarding = false;
        cap.guardRegen += dt;
        if (cap.guardRegen > 1.5f && cap.guardHits > 0) { cap.guardHits--; cap.guardRegen = 0.0f; }
    }
    if (cap.guarding != wasGuarding) playSound(cap.guarding ? "captain/guard_up" : "captain/guard_down", 0.8f);
    static float lastSlide = 0.0f;
    if (slideT > 0.0f && lastSlide <= 0.0f) playSound("captain/slide", 0.8f);   // Shift 착지 슬라이드 시작
    lastSlide = slideT;
    if (abilityHeld(AK_LMB)) capMelee();
    updateShield(dt);
    capFxUpdate();
    guardBlend = glm::clamp(guardBlend + (cap.guarding ? dt : -dt) * 7.0f, 0.0f, 1.0f);
}

static void capFxClear();
static void capReset() { cap = CapState{}; capFxClear(); }
static void capEquip() { capReset(); playSound("captain/vo_equip"); }
static void capEnterRoom() { cap.shield = SH_HELD; cap.guarding = false; }   // 나가 있던 방패는 손으로
static float capMoveMul() { return cap.guarding ? 0.5f : 1.0f; }
static void capRmb() {}                 // 가드는 capUpdate 에서 누르고 있는 동안. 여기선 우클릭(웹스윙)만 가져간다

// ---- 원작 모델 (마블 라이벌즈, tools/captain_bake.py) ----
// 팔 메쉬는 팔 공간(팔꿈치 원점, 팔 -Z, 손바닥 -Y, 미터), 텍스처는 arm_tex 한 묶음을 빌려 쓴다. 방패는 앞면 +Z, 반지름 1
static const char* CAP_DIR = "assets/characters/captain/";
static Model* capPart(const char* name) { return loadModel(CAP_DIR, name, true); }

static void drawShield(const glm::mat4& M) {
    if (Model* m = capPart("shield")) drawModel(m, M, modelMaterial());
    else drawCapShield(M);
}

static void drawArm(const char* name, const glm::mat4& M) {
    Model *m = capPart(name), *t = capPart("arm_tex");
    if (!m || !t) return;
    Model c = *m;                       // 메쉬는 이 팔, 텍스처는 arm_tex
    for (int i = 0; i < 3; ++i) c.tex[i] = t->tex[i];
    drawModel(&c, M, modelMaterial());
}

// 카메라 공간 팔 행렬: 손목 자리에 손이 오게. 좌우(yaw) → 위아래(pitch) → 팔 축 비틀기(roll), 원작 크기의 0.8 배
// yaw + 는 손끝이 왼쪽(-X), pitch + 는 위, roll + 는 손바닥(-Y)이 오른쪽(+X). 팔꿈치(잘린 끝)는 화면 아래 밖에 두어야 한다
static const float ARM_SCALE = 0.8f, ARM_WRIST = 0.28f;     // 원작 팔꿈치 → 손목 28cm (rig.txt)
static glm::mat4 capArm(glm::vec3 wrist, float yaw, float pitch, float roll) {
    glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
    R = glm::rotate(R, pitch, glm::vec3(1, 0, 0));
    R = glm::rotate(R, roll, glm::vec3(0, 0, 1));
    glm::vec3 elbow = wrist - glm::vec3(R * glm::vec4(0, 0, -ARM_WRIST * ARM_SCALE, 0));
    return glm::translate(glm::mat4(1.0f), elbow) * R * glm::scale(glm::mat4(1.0f), glm::vec3(ARM_SCALE));
}

// ---- 이펙트: 원작 텍스처(마블 라이벌즈 NS_102261 방패 던지기)를 우리 셰이더로 ----
// fx_trail.png  T_Trail_6_616_M: 세로 한 줄이 띠 단면 (가운데 흰 심, 양옆 회색 띠, 바깥 0)
// fx_hit.png    T_Flash_17_202_FP_D: 2×2 만화풍 섬광 (맞힘·튕김 자리에 0.2초 동안 4프레임)
struct CapFx {
    bool tried = false;
    GLuint prog = 0, vao = 0, vbo = 0, trailTex = 0, hitTex = 0;
    GLint vp = -1, tex = -1, mode = -1, gain = -1;
    std::vector<glm::vec4> trail;       // 방패가 지난 자리 (xyz, 시각) 앞이 최신
    std::vector<glm::vec4> hits;        // 섬광 (xyz, 시작 시각)
} capFx;
static const float TRAIL_LIFE = 0.4f, HIT_LIFE = 0.2f;

static const char* const CAP_FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aUVA;     // u, v, 세기
uniform mat4 uVP;
out vec3 vUVA;
void main() { vUVA = aUVA; gl_Position = uVP * vec4(aPos, 1.0); }
)";
static const char* const CAP_FX_FS = R"(#version 330 core
in vec3 vUVA;
uniform sampler2D uTex;
uniform int uMode;
uniform float uGain;
layout(location = 0) out vec4 frag;
void main() {
    if (uMode != 1) {   // 띠(0): v -1..1 단면 / 빛 덩어리(2): 가운데에서 거리 → 원작 트레일 단면, 파란 비브라늄 빛에 흰 심
        float r = uMode == 0 ? vUVA.y : min(length(vUVA.xy), 1.0);
        float k = texture(uTex, vec2(0.5, 0.5 + 0.5 * r)).r * vUVA.z * uGain;
        frag = vec4(mix(vec3(0.35, 0.6, 1.0), vec3(1.0), k * k) * k, k);
    } else {            // 섬광: 원작 색 그대로 (알파로 가림)
        vec4 c = texture(uTex, vUVA.xy);
        frag = vec4(c.rgb * c.a * vUVA.z, c.a * vUVA.z);
    }
}
)";

static bool capFxReady() {
    if (capFx.tried) return capFx.prog != 0;
    capFx.tried = true;
    GLuint vs = compileShader(GL_VERTEX_SHADER, CAP_FX_VS, "captain_fx.vert"), fs = compileShader(GL_FRAGMENT_SHADER, CAP_FX_FS, "captain_fx.frag");
    capFx.trailTex = loadTexture2D(std::string(CAP_DIR) + "fx_trail.png", true);
    capFx.hitTex = loadTexture2D(std::string(CAP_DIR) + "fx_hit.png", true);
    if (!vs || !fs || !capFx.trailTex || !capFx.hitTex) return false;
    capFx.prog = glCreateProgram();
    glAttachShader(capFx.prog, vs);
    glAttachShader(capFx.prog, fs);
    glLinkProgram(capFx.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(capFx.prog, GL_LINK_STATUS, &ok);
    if (!ok) { glDeleteProgram(capFx.prog); capFx.prog = 0; return false; }
    capFx.vp = glGetUniformLocation(capFx.prog, "uVP");
    capFx.tex = glGetUniformLocation(capFx.prog, "uTex");
    capFx.mode = glGetUniformLocation(capFx.prog, "uMode");
    capFx.gain = glGetUniformLocation(capFx.prog, "uGain");
    glGenVertexArrays(1, &capFx.vao);
    glGenBuffers(1, &capFx.vbo);
    glBindVertexArray(capFx.vao);
    glBindBuffer(GL_ARRAY_BUFFER, capFx.vbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return true;
}

static void capFxHit(glm::vec3 at) { capFx.hits.push_back(glm::vec4(at, globalTime)); }
static void capFxClear() { capFx.trail.clear(); capFx.hits.clear(); }

static void capFxUpdate() {
    if (cap.shield != SH_HELD) capFx.trail.insert(capFx.trail.begin(), glm::vec4(cap.sPos, globalTime));
    while (!capFx.trail.empty() && globalTime - capFx.trail.back().w > TRAIL_LIFE) capFx.trail.pop_back();
    capFx.hits.erase(std::remove_if(capFx.hits.begin(), capFx.hits.end(), [](const glm::vec4& h) { return globalTime - h.w > HIT_LIFE; }), capFx.hits.end());
}

// 반투명 패스 (가산 섞기·깊이 쓰기 꺼짐은 render.cpp 가 켜 둔다)
static void capDrawEffects() {
    if ((capFx.trail.size() < 2 && capFx.hits.empty()) || !capFxReady()) return;
    const glm::vec3 eye = eyePosition();
    std::vector<float> v;
    auto put = [&](glm::vec3 p, float a, float b, float c) { v.insert(v.end(), { p.x, p.y, p.z, a, b, c }); };
    auto quad = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 s0, glm::vec3 s1, glm::vec4 uv, float k0, float k1) {
        put(p0 - s0, uv.x, uv.y, k0); put(p1 - s1, uv.z, uv.y, k1); put(p1 + s1, uv.z, uv.w, k1);
        put(p0 - s0, uv.x, uv.y, k0); put(p1 + s1, uv.z, uv.w, k1); put(p0 + s0, uv.x, uv.w, k0);
    };
    // 띠: 지난 자리를 이어 카메라를 보는 띠 (머리 쪽 굵고 밝게)
    for (size_t i = 0; i + 1 < capFx.trail.size(); ++i) {
        glm::vec3 a(capFx.trail[i]), b(capFx.trail[i + 1]);
        glm::vec3 d = b - a;
        if (glm::length(d) < 1e-4f) continue;
        float ka = 1.0f - (globalTime - capFx.trail[i].w) / TRAIL_LIFE, kb = 1.0f - (globalTime - capFx.trail[i + 1].w) / TRAIL_LIFE;
        glm::vec3 dn = glm::normalize(d), side = glm::cross(dn, glm::normalize(eye - a));
        if (glm::length(side) < 0.3f) side = glm::cross(dn, std::fabs(dn.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));   // 시선 방향으로 날면 띠가 선이 되니 눕힌다
        side = glm::normalize(side);
        quad(a, b, side * 0.45f * ka, side * 0.45f * kb, glm::vec4(0, -1, 0, 1), std::max(ka, 0.0f), std::max(kb, 0.0f));
    }
    const GLsizei nTrail = (GLsizei)(v.size() / 6);
    // 빛 덩어리: 시선 방향으로 날면 띠가 선으로 줄어드니, 지난 자리마다 카메라를 보는 둥근 빛을 겹친다
    for (size_t i = 0; i + 1 < capFx.trail.size(); ++i) {
        const glm::vec4& t = capFx.trail[i];
        if (glm::distance(glm::vec3(t), glm::vec3(capFx.trail[i + 1])) < 0.05f) continue;    // 멈춘 방패(벽에 박힘)엔 안 쌓는다
        glm::vec3 p(t), f = glm::normalize(eye - p), r = glm::normalize(glm::cross(std::fabs(f.y) < 0.95f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), f)), u = glm::cross(f, r);
        float k = 1.0f - (globalTime - t.w) / TRAIL_LIFE, sz = 0.22f * k;
        if (k <= 0.0f) continue;
        put(p - r * sz - u * sz, -1, -1, k); put(p + r * sz - u * sz, 1, -1, k); put(p + r * sz + u * sz, 1, 1, k);
        put(p - r * sz - u * sz, -1, -1, k); put(p + r * sz + u * sz, 1, 1, k); put(p - r * sz + u * sz, -1, 1, k);
    }
    const GLsizei nPuff = (GLsizei)(v.size() / 6) - nTrail;
    // 섬광: 카메라를 보는 판, 4프레임
    for (const auto& h : capFx.hits) {
        glm::vec3 p(h), f = glm::normalize(eye - p), r = glm::normalize(glm::cross(glm::vec3(0, 1, 0), f)), u = glm::cross(f, r);
        float age = (globalTime - h.w) / HIT_LIFE;
        int fr = std::min(3, (int)(age * 4.0f));
        glm::vec2 o(0.5f * (fr % 2), 0.5f * (fr / 2));
        float sz = 0.45f + 0.3f * age;     // 반폭 (미터)
        p += f * 0.4f;      // 맞은 몸에 안 묻히게 카메라 쪽으로
        put(p - r * sz - u * sz, o.x, o.y + 0.5f, 1); put(p + r * sz - u * sz, o.x + 0.5f, o.y + 0.5f, 1); put(p + r * sz + u * sz, o.x + 0.5f, o.y, 1);
        put(p - r * sz - u * sz, o.x, o.y + 0.5f, 1); put(p + r * sz + u * sz, o.x + 0.5f, o.y, 1); put(p - r * sz + u * sz, o.x, o.y, 1);
    }
    GLint prev = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prev);
    glUseProgram(capFx.prog);
    glUniformMatrix4fv(capFx.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
    glUniform1i(capFx.tex, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(capFx.vao);
    glBindBuffer(GL_ARRAY_BUFFER, capFx.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);      // 띠는 진행 방향 따라 감김이 뒤집힌다
    glBlendFunc(GL_ONE, GL_ONE);
    glUniform1i(capFx.mode, 0);
    glBindTexture(GL_TEXTURE_2D, capFx.trailTex);
    if (nTrail) {       // 가려진 부분(맞은 적 몸 뒤 등)도 옅게 비치게 깊이 검사 없이 한 번, 그 위에 제대로 한 번
        glDisable(GL_DEPTH_TEST);
        glUniform1f(capFx.gain, 0.4f);
        glDrawArrays(GL_TRIANGLES, 0, nTrail);
        glUniform1i(capFx.mode, 2);
        glDrawArrays(GL_TRIANGLES, nTrail, nPuff);
        glEnable(GL_DEPTH_TEST);
        glUniform1f(capFx.gain, 1.0f);
        glUniform1i(capFx.mode, 0);
        glDrawArrays(GL_TRIANGLES, 0, nTrail);
        glUniform1i(capFx.mode, 2);
        glDrawArrays(GL_TRIANGLES, nTrail, nPuff);
    }
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUniform1i(capFx.mode, 1);
    glBindTexture(GL_TEXTURE_2D, capFx.hitTex);
    const GLsizei nAll = (GLsizei)(v.size() / 6), nFx = nTrail + nPuff;
    if (nAll > nFx) glDrawArrays(GL_TRIANGLES, nFx, nAll - nFx);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);   // render.cpp 가 넘겨준 상태로
    if (cull) glEnable(GL_CULL_FACE);
    glBindVertexArray(0);
    glUseProgram(prev);
}

// 던진 방패: 원반처럼 눕혀서 돈다
static void capDrawWorld() {
    if (cap.shield == SH_HELD) return;
    drawShield(glm::translate(glm::mat4(1.0f), cap.sPos) * orientTo(glm::vec3(0, 1, 0)) *
               glm::rotate(glm::mat4(1.0f), cap.spin, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.75f)));
}

// 1인칭: 오른팔에 방패(아래팔 바깥에 끼움) + 왼손 주먹. 근접은 번갈아 앞으로 내지르고, 가드는 오른팔을 가로로 세워 방패로 앞을 막는다
static void capDrawHand(const glm::mat4& invView, float bx, float by) {
    // 주먹: 앞 30% 에 확 튀어 나가고(감속), 나머지 동안 천천히 돌아온다
    float p = cap.meleeT > 0.0f ? 1.0f - cap.meleeT / 0.22f : 0.0f, q = 1.0f - p / 0.3f;
    float punch = p <= 0.0f ? 0.0f : p < 0.3f ? 1.0f - q * q : 1.0f - glm::smoothstep(0.3f, 1.0f, p);
    bool held = cap.shield == SH_HELD;
    glm::vec3 bob(bx, -by, 0.0f);
    // 왼손 주먹 (방패가 없으면 오른손도 주먹)
    // 조준점 바로 아래로 쭉 (위팔까지 구워서 뻗어도 잘린 끝은 화면 아래 밖), 뻗으며 손등이 위로. 반대 팔(pull)은 살짝 당긴다
    auto fist = [&](float side, float lp, float pull, const char* name) {
        glm::vec3 w = glm::mix(glm::vec3(side * 0.19f, -0.17f, -0.44f), glm::vec3(side * 0.04f, -0.08f, -0.62f), lp) + glm::vec3(0.0f, -0.03f, 0.06f) * pull;
        drawArm(name, invView * capArm(w + bob, side * (0.3f - 0.25f * lp), 0.6f - 0.15f * lp, -side * (0.9f - 0.7f * lp)));
    };
    const float pl = cap.meleeSide == 1 ? punch : 0.0f, pr = cap.meleeSide == 0 ? punch : 0.0f;
    fist(-1.0f, pl, pr, "arm_l_fist");
    if (!held) { fist(1.0f, pr, pl, "arm_r_fist"); return; }
    // 오른팔 + 방패: 평소 ↔ 가드를 섞는다. 방패치기는 앞으로 밀어낸다
    float sp = cap.meleeSide == 0 ? punch : 0.0f, g = glm::smoothstep(0.0f, 1.0f, guardBlend);
    glm::vec3 w = glm::mix(glm::mix(glm::vec3(0.2f, -0.2f, -0.46f), glm::vec3(0.1f, -0.16f, -0.55f), sp), glm::vec3(0.0f, -0.27f, -0.5f), g) + bob;
    glm::mat4 A = invView * capArm(w, glm::mix(0.3f + 0.2f * sp, 1.15f, g), glm::mix(0.55f + 0.25f * sp, 0.6f, g), glm::mix(-1.1f, -PI * 0.5f, g));
    drawArm("arm_r_grip", A);
    // 방패: 아래팔 등(+Y) 쪽에 앞면이 바깥을 보게
    drawShield(A * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.09f, -0.17f)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0)) *
               glm::scale(glm::mat4(1.0f), glm::vec3(0.36f)));
}

// HUD: 가드 내구도 칸, E/Q 쿨타임, 방패 상태
static void capDrawHud(Batch2D& b, int w, int h) {
    float ui = h / 720.0f, cx = w * 0.5f;
    glm::vec4 blue(0.35f, 0.6f, 1.0f, 1.0f), red(1.0f, 0.3f, 0.25f, 1.0f), white(1, 1, 1, 0.9f);
    float sw = 34.0f * ui, sh = 8.0f * ui, gap = 5.0f * ui, total = GUARD_MAX * sw + (GUARD_MAX - 1) * gap, by = 34.0f * ui;
    bool broken = cap.guardLock > 0.0f;
    for (int i = 0; i < GUARD_MAX; ++i)
        b.rect(cx - total * 0.5f + i * (sw + gap), by, sw, sh, broken ? glm::vec4(0.3f, 0.1f, 0.1f, 0.7f)
                                                               : (i < GUARD_MAX - cap.guardHits ? (cap.guarding ? white : blue) : glm::vec4(0, 0, 0, 0.45f)));
    std::string gl = broken ? cooldownLabel("[RMB] GUARD BROKEN", cap.guardLock) : (cap.shield != SH_HELD ? "NO SHIELD - BARE FISTS" : (cap.guarding ? "GUARDING - REFLECT" : "GUARD [RMB]"));
    drawTextCentered(b, cx, by + sh + 6 * ui, 1.6f * ui, gl, broken ? red : blue);
    std::string es = cap.shield == SH_OUT || cap.shield == SH_WAIT ? "[E] RECALL" : (cap.shield == SH_BACK ? "[E] RETURNING" :
                     (cap.eCd > 0.0f ? cooldownLabel("[E] THROW", cap.eCd) : "[E] THROW"));
    std::string qs = cap.shield == SH_RICO || cap.shield == SH_HOME ? "[Q] BOUNCING" : (cap.qCd > 0.0f ? cooldownLabel("[Q] RICOCHET", cap.qCd) : "[Q] RICOCHET");
    bool eReady = cap.shield == SH_HELD && cap.eCd <= 0.0f, qReady = cap.shield == SH_HELD && cap.qCd <= 0.0f;
    drawText(b, w - textWidth(es, 2.0f * ui) - 24 * ui, 60 * ui, 2.0f * ui, es, eReady ? blue : white);
    drawText(b, w - textWidth(qs, 2.0f * ui) - 24 * ui, 32 * ui, 2.0f * ui, qs, qReady ? blue : white);
}

static AbilityDef def() {
    AbilityDef d;
    d.id = 1;
    d.name = "CAPTAIN AMERICA";
    d.help = "LMB SHIELD / FIST   HOLD RMB GUARD + REFLECT   E THROW / RECALL\nQ RICOCHET   SHIFT SPRINT + LANDING SLIDE   Z REVERT";
    d.ready = true;
    d.lmb = capMelee;
    d.rmb = capRmb;
    d.q = capKeyQ;
    d.e = capKeyE;
    d.sprintSlide = true;
    d.update = capUpdate;
    d.equip = capEquip;
    d.unequip = capReset;
    d.enterRoom = capEnterRoom;
    d.reset = capReset;
    d.onHit = capOnHit;
    d.moveMul = capMoveMul;
    d.jumpMul = [] { return slideT > 0.0f ? 1.30f : 1.0f; };
    d.groundVelocity = [](float, glm::vec2, glm::vec2 velocity) {
        return slideT > 0.0f && glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS ? velocity * 1.25f : velocity;
    };
    d.drawWorld = capDrawWorld;
    d.drawEffects = capDrawEffects;
    d.drawHand = capDrawHand;
    d.drawHud = capDrawHud;
    return d;
}
REGISTER_ABILITY(def());
