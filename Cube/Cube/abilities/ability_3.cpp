// 능력 3: 표창, 용검, 튕겨내기, 질풍참
#include "../cube.h"
#include <cstring>
#include <iterator>

namespace {

constexpr float BLADE_TIME = 6.0f;
constexpr float DEFLECT_TIME = 2.0f;
constexpr float BURST_INTERVAL = 0.09f;
constexpr float SHURIKEN_SPEED = 65.0f;
constexpr float SHURIKEN_LIFE = 1.2f;
constexpr float SHURIKEN_DAMAGE = 0.5f;
constexpr float SHURIKEN_DRAW_DISTANCE = 1.2f;
constexpr float SLASH_RANGE = 3.8f;
constexpr float PARRY_ANIMATION = 0.18f;
constexpr float DASH_RANGE = 14.0f;
constexpr float DASH_SPEED = 55.0f;
constexpr float DASH_SLASH_ANIMATION = 0.28f;
// 던지기 손짓: 원작 클립의 손목 튕김이 3cm 라 화면에서 안 보여서, 그 위에 손을 앞으로 내던지는 변환을 더한다 (원작에 없는 우리 것)
constexpr float THROW_RISE = 0.035f;     // 손이 앞으로 튀어 나가는 시간
constexpr float THROW_FALL = 0.16f;      // 제자리로 돌아오는 시간 (연사 중에는 다시 튀어 나가 앞에 머문다)
constexpr float THROW_KICK_FORWARD = 0.10f, THROW_KICK_UP = 0.025f, THROW_KICK_IN = 0.035f;   // 미터 (앞, 위, 화면 가운데 쪽)
constexpr float THROW_KICK_PITCH = 0.0f, THROW_KICK_ROLL = 0.12f;   // 라디안, 손(수리검) 둘레로. 크게 꺾으면 카메라 뒤 위팔이 화면에 들어온다
constexpr float VIEW_SCALE = 1.15f;      // 1인칭 손을 화면에서 이만큼 크게 (x, y 만 늘림 = 손만 좁은 화각으로 그리는 것과 같다)
constexpr float CLIP_FADE = 0.12f;       // 1인칭 클립을 바꿀 때 뼈 행렬을 섞는 시간
constexpr float THROW_FADE = 0.03f;      // 연사 중 던지기 클립을 처음부터 다시 틀 때 섞는 시간 (발 간격 0.09초보다 짧게)
constexpr float DRAW_LOCK = 0.55f;
// 벽 타기 (원작 겐지 패시브): 공중에서 벽을 보고 W 를 누르고 있으면 위로 오른다. 땅에 닿으면 다시 탈 수 있다
constexpr float CLIMB_SPEED = 7.0f;      // 미터/초
constexpr float CLIMB_TIME = 1.6f;       // 한 번에 오를 수 있는 시간
constexpr float CLIMB_REACH = 0.35f;     // 몸 둘레에서 이만큼 앞에 벽이 있으면 붙는다
constexpr float CLIMB_TOP_POP = 4.5f;    // 벽 꼭대기를 넘을 때 위로 튀는 속도 (앞으로는 그 절반)
constexpr float CLIMB_STEP = 0.17f;      // 손 짚는 소리 간격 (벽 타기 클립에서 손이 벽을 짚는 간격)       // 용검을 뽑는 동안 이 시간까지는 베기를 받지 않는다 (칼이 아직 어깨 뒤)

const Material glow{ glm::vec3(0.3f, 1.0f, 0.35f), 0.15f, 16.0f, 1.1f, PAT_PLAIN };
// 모델의 발광 부위 (_e 마스크가 색 텍스처): 마스크 × 초록 + 초록 발광
const Material glowSkin{ glm::vec3(0.35f, 1.0f, 0.45f), 0.1f, 8.0f, 1.0f, PAT_MODEL };
const glm::vec3 VIEW_OFFSET(0.0f, 0.02f, 0.0f);         // 1인칭 손 전체를 옮겨 맞출 때 (조금 올림)
const glm::vec3 throwAnchor(-0.12f, -0.15f, -0.46f);    // 손에 든 수리검 가운데 (idle 클립, bake_genji.py 가 찍어 준다)
const glm::vec3 deflectContact(-0.11f, -0.26f, -0.58f); // 가로로 든 와키자시 가운데 (deflect 클립)

// 1인칭 손 클립 (순서 = tools/bake_genji.py 의 CLIPS)
enum Clip { CLIP_IDLE, CLIP_THROW, CLIP_FAN, CLIP_DEFLECT_IN, CLIP_DEFLECT, CLIP_DEFLECT_OUT,
            CLIP_ULT_DRAW, CLIP_ULT_IDLE, CLIP_SWING_A, CLIP_SWING_B, CLIP_DASH, CLIP_DASH_BLADE, CLIP_ULT_END,
            CLIP_CLIMB_IN, CLIP_CLIMB, CLIP_CLIMB_OUT, CLIP_CLIMB_OUT_BLADE, CLIP_JUMP2, CLIP_COUNT };
struct Bone { glm::vec4 row[3]; };      // 바인드 정점 → 카메라 공간 (3×4, 행 우선)
Clip clipNow = CLIP_IDLE;
float clipTime = 0.0f, fadeTime = 1.0f, fadeLength = CLIP_FADE;
float throwKick = 0.0f, throwRise = 0.0f;   // 던지기 손짓 세기 0~1, 튀어 나가는 남은 시간
std::vector<Bone> palette, fadeFrom;     // 지금 그린 뼈 행렬, 클립을 바꾸기 직전 뼈 행렬
bool nextSwingB = false;
void playClip(Clip clip, float fade = CLIP_FADE);
void playSwing();
void advanceAnimation(float dt);

// ---- 소리 (assets/sounds/genji, tools/sound_convert.py 의 genji 줄. 대사는 오버워치 한국어판) ----
// 대사는 한 번에 하나만: 말하는 중이면 새 대사는 버리고, 궁극기 외침만 끝날 때까지 기다렸다가 한다.
float voiceUntil = 0.0f;                 // 이 시각(globalTime)까지 말하는 중
const char* pendingVoice = nullptr;      // 기다리는 궁극기 외침
float pendingLength = 0.0f, pendingUntil = 0.0f;
float lastHurtT = 0.0f;
bool wasDead = false;

void say(const char* name, float length, float chance = 1.0f) {
    if (globalTime < voiceUntil || frand(0.0f, 1.0f) > chance) return;
    playSound(name);
    voiceUntil = globalTime + length;
}

void sayWhenFree(const char* name, float length) {
    if (globalTime >= voiceUntil) {
        say(name, length);
        return;
    }
    pendingVoice = name;
    pendingLength = length;
    pendingUntil = voiceUntil + 1.5f;    // 너무 늦어지면 버린다
}

void updateVoice() {
    if (pendingVoice && globalTime >= voiceUntil) {
        if (globalTime < pendingUntil) say(pendingVoice, pendingLength);
        pendingVoice = nullptr;
    }
    // 맞음·죽음은 게임 공용 상태를 본다 (hurtPlayer 가 hurtT 를 1 로 올린다)
    if (player.dead && !wasDead) {
        pendingVoice = nullptr;
        voiceUntil = 0.0f;
        say("genji/death", 1.8f);
    } else if (!player.dead && player.hurtT > lastHurtT + 0.5f) {
        say("genji/pain", 0.6f, 0.4f);
    }
    wasDead = player.dead;
    lastHurtT = player.hurtT;
}

// 적을 때리고, 그 한 방에 쓰러졌으면 처치 대사 (가끔)
void hit(Enemy& enemy, float damage, glm::vec3 dir) {
    const bool wasAlive = enemy.alive;
    damageEnemy(enemy, damage, dir);
    if (wasAlive && !enemy.alive) say("genji/kill", 2.0f, 0.35f);
}

struct Shuriken {
    glm::vec3 pos, dir;
    float life = SHURIKEN_LIFE;
};

std::vector<Shuriken> shuriken;
glm::vec3 burstDir{}, dashDir{}, dashOrigin{};
int burstLeft = 0;
float burstWait = 0.0f, bladeTime = 0.0f, deflectTime = 0.0f;
int deflectLoop = 0;                    // 튕겨내기 유지 소리 번호 (loopSound, 0 = 꺼짐)
float parryTime = 0.0f;
float dashLeft = 0.0f, dashSlashTime = 0.0f;
bool jumpWasDown = false, wasGrounded = false, airJumpAvailable = false;
bool climbing = false;
float climbLeft = CLIMB_TIME, climbStep = 0.0f;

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

// 한 발 던질 때마다 원작 던지기 클립을 처음부터 다시 틀고, 손을 짧게 앞으로 민다
void throwMotion(Clip clip, const char* sound) {
    playClip(clip, THROW_FADE);
    throwRise = THROW_RISE;
    playSound(sound);
}

void throwShuriken(glm::vec3 dir) {
    const glm::vec3 origin = clearRelease(fromView(throwAnchor * glm::vec3(VIEW_SCALE, VIEW_SCALE, 1.0f)));
    const glm::vec3 aim = eyePosition() + dir * 25.0f;
    shuriken.push_back({ origin, glm::normalize(aim - origin) });
}

void slash() {
    playSwing();
    if (bladeTime > 0.0f) say("genji/sword", 1.5f, 0.3f);   // (칼싸움하는 소리)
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
        hit(enemy, 1.0f, forward);
    }
}

void primary() {
    if (deflectTime > 0.0f) return;
    if (bladeTime > 0.0f) {
        if (clipNow == CLIP_ULT_DRAW && clipTime < DRAW_LOCK) return;
        slash();
        return;
    }
    if (burstLeft != 0) return; // 한 번 시작한 세 발을 순서대로 끝낸다
    burstDir = forwardDir();
    throwMotion(CLIP_THROW, "genji/throw");
    throwShuriken(burstDir);
    burstLeft = 2;
    burstWait = BURST_INTERVAL;
}

void secondary() {
    if (deflectTime > 0.0f || bladeTime > 0.0f) return;
    const glm::vec3 forward = forwardDir();
    const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0.0f, 1.0f, 0.0f));
    constexpr float spread = 0.14f;
    throwMotion(CLIP_FAN, "genji/throw");    // 부채꼴 효과(17E5)는 같은 소리 묶음
    throwShuriken(glm::normalize(forward - right * spread));
    throwShuriken(forward);
    throwShuriken(glm::normalize(forward + right * spread));
}

void activateBlade() {
    bladeTime = BLADE_TIME;
    burstLeft = 0;
    playClip(CLIP_ULT_DRAW);
    playSound("genji/draw");            // 칼 금속 울림 (효과 5417, ABILITIES.md 겐지 소리 표)
    // 궁극기 외침은 칼을 뽑는 순간 바로 (하던 대사를 끊는다): 龍神の剣をくらえ！(용신의 검을 받아라!)
    pendingVoice = nullptr;
    voiceUntil = 0.0f;
    say("genji/ult", 2.4f);
}

void startDeflect() {
    deflectTime = DEFLECT_TIME;
    burstLeft = 0;
    playClip(CLIP_DEFLECT_IN);
    playSound("genji/deflect");         // 와키자시를 꺼내 드는 소리 (3인칭 튕겨내기 계열 클립의 2D98)
    // 칼을 세운 동안 도는 "쓰이이잉": 원작 Effects 0511 의 2.00초 고른 울림 (튕겨내기 시간과 같은 길이). 끝나면 tick 이 멈춘다
    if (deflectLoop) stopSound(deflectLoop);
    deflectLoop = loopSound("genji/deflect_loop", 0.6f);
}

void stopDeflectLoop() {
    if (deflectLoop) stopSound(deflectLoop);
    deflectLoop = 0;
}

bool reflect(glm::vec3 incoming, Bullet* bullet) {
    if (deflectTime <= 0.0f || glm::dot(-incoming, forwardDir()) <= 0.3f) return false;
    if (!bullet) {                       // 근접·폭발: 되쏠 것이 없으니 막기만 한다
        parryTime = PARRY_ANIMATION;
        playSound("genji/deflect_hit");
        return true;
    }
    const glm::vec3 forward = forwardDir();
    parryTime = PARRY_ANIMATION;
    bullet->fromPlayer = true;
    bullet->pos = clearRelease(fromView(deflectContact * glm::vec3(VIEW_SCALE, VIEW_SCALE, 1.0f)));
    bullet->vel = glm::normalize(eyePosition() + forward * 25.0f - bullet->pos) * 45.0f;
    bullet->life = 3.0f;
    spawnSparks(bullet->pos, glow.color, 8, 3.0f);
    playSound("genji/deflect_hit");     // 원작 튕겨내기 맞음 클립(24A2 등)에 붙은 쇳소리
    return true;
}

void startDash() {
    if (dashLeft > 0.0f) return;
    dashDir = forwardDir();
    dashOrigin = player.pos;
    dashLeft = DASH_RANGE;
    dashSlashTime = DASH_SLASH_ANIMATION;
    playClip(bladeTime > 0.0f ? CLIP_DASH_BLADE : CLIP_DASH);
    // 원작 3인칭 질풍참 클립(350F)에 붙은 두 소리를 돌진 시작에 같이 튼다:
    // dash = 0.12초에 정점인 칼 울림 "슉" (돌진 0.25초 안에 끝남), dash_slash = 0.04초·0.34초 베는 소리 (도착 직후 두 번째 베기)
    playSound("genji/dash");
    playSound("genji/dash_slash", 0.8f);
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
                hit(enemy, 1.0f, dashDir);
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
            hit(*nearest, SHURIKEN_DAMAGE, shot.dir);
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
    burstWait = bladeTime = deflectTime = parryTime = dashLeft = 0.0f;
    dashSlashTime = 0.0f;
    stopDeflectLoop();
    jumpWasDown = gWindow && glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    wasGrounded = player.onGround;
    airJumpAvailable = false;
    climbing = false;
    climbLeft = CLIMB_TIME;
    climbStep = 0.0f;
    clipNow = CLIP_IDLE;
    clipTime = 0.0f;
    fadeTime = 1.0f;
    throwKick = throwRise = 0.0f;
    palette.clear();
    fadeFrom.clear();
    nextSwingB = false;
}

void updateDoubleJump() {
    const bool jumpDown = glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    if (player.onGround) {
        airJumpAvailable = false;
    } else if (wasGrounded) {
        // 기본 이동에서 지상 점프가 이미 처리된 프레임이다.
        airJumpAvailable = jumpDown && player.vel.y > 0.0f && dashLeft <= 0.0f;
    } else if (jumpDown && !jumpWasDown && airJumpAvailable && dashLeft <= 0.0f && !climbing) {
        player.vel.y = stats.jump;
        airJumpAvailable = false;
        // 원작 2단 점프 클립(3B75: 대기 자세에서 손이 확 내려갔다 0.9초에 돌아옴)과 점프 소리 16D2. 용검·튕겨내기 중에는 손을 그대로 둔다
        if (bladeTime <= 0.0f && deflectTime <= 0.0f) playClip(CLIP_JUMP2);
        playSound("genji/jump");
        say("genji/jump_voice", 0.6f, 0.3f);     // (신음) HeroVoice/Jumping
    }
    jumpWasDown = jumpDown;
}

// 앞(수평)에 붙을 벽이 있나: 가슴 높이에서 몸 둘레 + CLIMB_REACH 까지 막히거나 방 경계에 닿으면
bool wallAhead() {
    const glm::vec3 chest = player.pos + glm::vec3(0.0f, PLAYER_H * 0.5f, 0.0f);
    const glm::vec3 probe = chest + flatForward() * (PLAYER_R + CLIMB_REACH);
    const glm::vec3 RH = roomHalf();
    if (fabsf(probe.x) > RH.x || fabsf(probe.z) > RH.z) return true;
    return segmentBlocked(chest, probe);
}

void updateWallClimb(float dt) {
    if (player.onGround) climbLeft = CLIMB_TIME;
    const bool forward = glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS;
    const bool canClimb = !player.onGround && forward && dashLeft <= 0.0f && climbLeft > 0.0f;
    const bool wall = canClimb && wallAhead();
    if (climbing && canClimb && !wall) {
        // 벽 꼭대기를 넘었다: 위·앞으로 살짝 튀어 올라선다
        player.vel = flatForward() * (CLIMB_TOP_POP * 0.5f) + glm::vec3(0.0f, CLIMB_TOP_POP, 0.0f);
    }
    climbing = wall;
    if (!climbing) return;
    climbLeft -= dt;
    player.vel = glm::vec3(0.0f, CLIMB_SPEED, 0.0f);
    airJumpAvailable = false;
    climbStep -= dt;
    if (climbStep <= 0.0f) {
        playSound("genji/climb");      // 원작 벽 타기 클립(33F1)에 붙은 손 짚는 소리 16DC
        climbStep += CLIMB_STEP;
    }
}

void tick(float dt) {
    updateVoice();
    if (player.dead) {
        reset();
        return;
    }
    bladeTime = std::max(0.0f, bladeTime - dt);
    deflectTime = std::max(0.0f, deflectTime - dt);
    if (deflectTime <= 0.0f) stopDeflectLoop();
    parryTime = std::max(0.0f, parryTime - dt);
    if (throwRise > 0.0f) {
        throwRise -= dt;
        throwKick = std::min(1.0f, throwKick + dt / THROW_RISE);
    } else {
        throwKick = std::max(0.0f, throwKick - dt / THROW_FALL);
    }
    dashSlashTime = std::max(0.0f, dashSlashTime - dt);
    updateDoubleJump();
    updateWallClimb(dt);
    updateDash(dt);
    wasGrounded = player.onGround;
    updateShuriken(dt);
    burstWait -= dt;
    while (burstLeft > 0 && burstWait <= 0.0f) {
        throwMotion(CLIP_THROW, "genji/throw");
        throwShuriken(burstDir);
        --burstLeft;
        burstWait += BURST_INTERVAL;
    }
    advanceAnimation(dt);
}

// ---- 그리기: tools/bake_genji.py 가 굽은 겐지 모델 (assets/characters/genji, 만드는 법은 ABILITIES.md) ----
// 1인칭 손은 원작 뼈대 클립을 그대로 튼다: 엔진에 스키닝이 없어 여기서 CPU 로 정점을 섞어 매 프레임 올린다.
// 클립 사이는 뼈 행렬을 CLIP_FADE 초 동안 섞어 끊김 없이 넘어간다.

const char* const ASSET_DIR = "assets/characters/genji/";
enum Part { PART_ARMS, PART_BLADE, PART_TRIM, PART_WAKI, PART_STAR, PART_COUNT };
const char* const PART_NAMES[PART_COUNT] = { "arms", "blade", "trim", "waki", "star" };
const char* const CLIP_NAMES[CLIP_COUNT] = { "idle", "throw", "fan", "deflect_in", "deflect", "deflect_out",
    "ult_draw", "ult_idle", "swing_a", "swing_b", "dash", "dash_blade", "ult_end",
    "climb_in", "climb", "climb_out", "climb_out_b", "jump2" };
constexpr bool CLIP_LOOPS[CLIP_COUNT] = { true, false, false, false, true, false, false, true, false, false, false, false, false,
    false, true, false, false, false };

struct ClipData { float fps = 30.0f; int frames = 0; std::vector<Bone> bones; };   // frames × boneCount

struct SkinPart {                       // 부위 하나 (몸 또는 발광): 바인드 정점 + 뼈 가중치, 텍스처는 <부위> 모델에서 빌린다
    std::vector<float> bind, posed;     // 위치3 법선3 UV2
    std::vector<uint16_t> joints;       // 정점마다 4개
    std::vector<uint8_t> weights;       // 정점마다 4개, 합 255
    Model look;
    bool ok = false;
};

struct Piece { Model look; bool ok = false; };

struct GenjiAssets {
    SkinPart part[PART_COUNT][2];       // [부위][0 몸, 1 발광]
    ClipData clip[CLIP_COUNT];
    int boneCount = 0;
    bool animOk = false;
    Piece shot[2];
};

bool readAsset(const std::string& name, std::vector<char>& data) {
    for (const char* base : { "", "Cube/" }) {
        std::ifstream file(std::string(base) + ASSET_DIR + name, std::ios::binary);
        if (!file.is_open()) continue;
        data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }
    std::cerr << "[genji] 읽지 못함: " << ASSET_DIR << name << "\n";
    return false;
}

template <typename T> bool take(const std::vector<char>& data, size_t& at, T* out, size_t count) {
    const size_t bytes = sizeof(T) * count;
    if (at + bytes > data.size()) return false;
    memcpy(out, data.data() + at, bytes);
    at += bytes;
    return true;
}

// 정점 버퍼는 매 프레임 바꾸고 인덱스는 그대로 (model.cpp 와 같은 정점 배치: 0 위치, 1 법선, 10 UV)
Mesh uploadSkinMesh(const std::vector<float>& vertices, const std::vector<uint32_t>& indices, GLenum usage) {
    Mesh mesh;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), usage);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    for (const int attribute : { 0, 1, 10 }) glEnableVertexAttribArray(attribute);
    glBindVertexArray(0);
    mesh.count = (GLsizei)indices.size();
    return mesh;
}

// 'CUBK' (skin_<부위>.bin) 또는 'CUBM' (.mesh) 를 읽는다
bool readGeometry(const std::string& name, const char* magic, std::vector<float>& vertices,
                  std::vector<uint32_t>& indices, SkinPart* skin) {
    std::vector<char> data;
    if (!readAsset(name, data)) return false;
    size_t at = 4;
    uint32_t vertexCount = 0, indexCount = 0;
    if (data.size() < 12 || memcmp(data.data(), magic, 4) != 0 || !take(data, at, &vertexCount, 1) ||
        !take(data, at, &indexCount, 1) || vertexCount == 0 || indexCount == 0) return false;
    vertices.resize((size_t)vertexCount * 8);
    indices.resize(indexCount);
    if (!take(data, at, vertices.data(), vertices.size())) return false;
    if (skin) {
        skin->joints.resize((size_t)vertexCount * 4);
        skin->weights.resize((size_t)vertexCount * 4);
        if (!take(data, at, skin->joints.data(), skin->joints.size()) ||
            !take(data, at, skin->weights.data(), skin->weights.size())) return false;
    }
    return take(data, at, indices.data(), indices.size()) &&
        std::all_of(indices.begin(), indices.end(), [&](uint32_t i) { return i < vertexCount; });
}

void loadSkinPart(SkinPart& part, const std::string& name, bool lit) {
    // 텍스처 묶음은 방을 옮겨도 내리지 않는다 (pinned)
    const Model* textures = loadModel(ASSET_DIR, name + (lit ? "_glow" : ""), true);
    std::vector<uint32_t> indices;
    if (!textures || !readGeometry("skin_" + name + (lit ? "_glow" : "") + ".bin", "CUBK", part.bind, indices, &part)) return;
    part.posed = part.bind;
    part.look = *textures;
    part.look.mesh = uploadSkinMesh(part.posed, indices, GL_DYNAMIC_DRAW);
    part.ok = true;
}

bool loadClips(GenjiAssets& a) {
    std::vector<char> data;
    if (!readAsset("genji_anim.bin", data) || data.size() < 12 || memcmp(data.data(), "CUBA", 4) != 0) return false;
    size_t at = 4;
    uint32_t bones = 0, clips = 0;
    if (!take(data, at, &bones, 1) || !take(data, at, &clips, 1) || clips != CLIP_COUNT) return false;
    a.boneCount = (int)bones;
    for (int c = 0; c < CLIP_COUNT; ++c) {
        char name[16];
        uint32_t frames = 0;
        ClipData& clip = a.clip[c];
        if (!take(data, at, name, 16) || !take(data, at, &clip.fps, 1) || !take(data, at, &frames, 1) || frames == 0) return false;
        if (strncmp(name, CLIP_NAMES[c], 16) != 0) return false;   // 굽기 순서와 enum Clip 이 어긋남
        clip.frames = (int)frames;
        clip.bones.resize((size_t)frames * bones);
        if (!take(data, at, clip.bones.data(), clip.bones.size())) return false;
    }
    return at == data.size();
}

Piece loadPiece(const std::string& textures, const std::string& meshName) {
    Piece piece;
    const Model* look = loadModel(ASSET_DIR, textures, true);
    std::vector<float> vertices;
    std::vector<uint32_t> indices;
    if (!look || !readGeometry(meshName + ".mesh", "CUBM", vertices, indices, nullptr)) return piece;
    piece.look = *look;
    piece.look.mesh = uploadSkinMesh(vertices, indices, GL_STATIC_DRAW);
    piece.ok = true;
    return piece;
}

// 첫 그리기 때 한 번 (그때는 OpenGL 컨텍스트가 준비돼 있다)
GenjiAssets& assets() {
    static GenjiAssets loaded = [] {
        GenjiAssets a;
        for (int part = 0; part < PART_COUNT; ++part) {
            loadSkinPart(a.part[part][0], PART_NAMES[part], false);
            if (part != PART_TRIM) loadSkinPart(a.part[part][1], PART_NAMES[part], true);
        }
        a.animOk = loadClips(a);
        if (!a.animOk) std::cerr << "[genji] genji_anim.bin 이 굽기 결과와 맞지 않음 (tools/bake_genji.py)\n";
        a.shot[0] = loadPiece("star", "shot_star");
        a.shot[1] = loadPiece("star_glow", "shot_star_glow");
        return a;
    }();
    return loaded;
}

void playClip(Clip clip, float fade) {
    fadeFrom = palette;
    fadeLength = fade;
    fadeTime = palette.empty() ? fade : 0.0f;
    clipNow = clip;
    clipTime = 0.0f;
}

void playSwing() {
    playClip(nextSwingB ? CLIP_SWING_B : CLIP_SWING_A);
    playSound(nextSwingB ? "genji/swing_b" : "genji/swing_a");   // 원작 베기 클립 1257/125A 에 붙은 소리
    nextSwingB = !nextSwingB;
}

float clipLength(Clip clip) {
    const ClipData& data = assets().clip[clip];
    return data.frames > 1 ? (data.frames - 1) / data.fps : 0.0f;
}

// 게임 상태에 맞는 쉬는 클립 (한 번 도는 클립이 끝나거나 상태가 바뀌면 여기로)
Clip restingClip() {
    if (climbing) return CLIP_CLIMB;
    if (deflectTime > 0.0f) return CLIP_DEFLECT;
    if (bladeTime > 0.0f) return CLIP_ULT_IDLE;
    return CLIP_IDLE;
}

void advanceAnimation(float dt) {
    clipTime += dt;
    fadeTime += dt;
    const Clip rest = restingClip();
    const bool deflecting = clipNow == CLIP_DEFLECT_IN || clipNow == CLIP_DEFLECT;
    const bool holdingBlade = clipNow == CLIP_ULT_DRAW || clipNow == CLIP_ULT_IDLE || clipNow == CLIP_SWING_A ||
                              clipNow == CLIP_SWING_B || clipNow == CLIP_DASH_BLADE;
    const bool onWall = clipNow == CLIP_CLIMB_IN || clipNow == CLIP_CLIMB;
    if (climbing && !onWall) {               // 벽에 붙는 순간 바로 벽 타기 시작 클립
        playClip(CLIP_CLIMB_IN);
        return;
    }
    if (!climbing && onWall) {               // 벽에서 떨어지면 바로 내려놓는 클립
        playClip(bladeTime > 0.0f ? CLIP_CLIMB_OUT_BLADE : CLIP_CLIMB_OUT);
        return;
    }
    if (CLIP_LOOPS[clipNow] ? clipNow == rest : clipTime < clipLength(clipNow)) return;
    if (deflecting && rest == CLIP_IDLE) {
        playClip(CLIP_DEFLECT_OUT);
        playSound("genji/sheathe");      // 원작 튕겨내기 끝 클립(3555)에 붙은 칼 넣는 소리
    } else if (holdingBlade && rest == CLIP_IDLE) {
        playClip(CLIP_ULT_END);          // 용검이 끝나면 어깨 뒤로 넣는다 (원작 클립에 소리가 없어 튕겨내기 끝 소리를 같이 쓴다)
        playSound("genji/sheathe");
    } else {
        playClip(rest);
    }
}

// 그 클립에서 손에 든 무기 (원작은 상태마다 무기 표시를 켜고 끈다)
bool partVisible(int part) {
    switch (part) {
    case PART_ARMS: return true;
    case PART_STAR: return clipNow == CLIP_IDLE || clipNow == CLIP_THROW || clipNow == CLIP_FAN ||
                           clipNow == CLIP_CLIMB_OUT || clipNow == CLIP_JUMP2;
    case PART_WAKI: return clipNow == CLIP_DEFLECT_IN || clipNow == CLIP_DEFLECT || clipNow == CLIP_DEFLECT_OUT ||
                           clipNow == CLIP_DASH;
    default:        return clipNow == CLIP_ULT_DRAW || clipNow == CLIP_ULT_IDLE || clipNow == CLIP_SWING_A ||
                           clipNow == CLIP_SWING_B || clipNow == CLIP_DASH_BLADE || clipNow == CLIP_ULT_END ||
                           clipNow == CLIP_CLIMB_OUT_BLADE;
    }
}

Bone mixBone(const Bone& a, const Bone& b, float t) {
    Bone out;
    for (int r = 0; r < 3; ++r) out.row[r] = glm::mix(a.row[r], b.row[r], t);
    return out;
}

void samplePalette() {
    const GenjiAssets& a = assets();
    const ClipData& clip = a.clip[clipNow];
    const float length = clipLength(clipNow);
    float t = clipTime;
    if (CLIP_LOOPS[clipNow] && length > 0.0f) t = fmodf(t, length);
    const float frame = glm::clamp(t * clip.fps, 0.0f, (float)(clip.frames - 1));
    const int f0 = (int)frame, f1 = std::min(f0 + 1, clip.frames - 1);
    const float u = frame - (float)f0;
    palette.resize(a.boneCount);
    const float fade = glm::smoothstep(0.0f, fadeLength, fadeTime);
    const bool fading = fade < 1.0f && fadeFrom.size() == palette.size();
    for (int b = 0; b < a.boneCount; ++b) {
        Bone bone = mixBone(clip.bones[(size_t)f0 * a.boneCount + b], clip.bones[(size_t)f1 * a.boneCount + b], u);
        palette[b] = fading ? mixBone(fadeFrom[b], bone, fade) : bone;
    }
}

void skin(SkinPart& part) {
    const size_t count = part.bind.size() / 8;
    for (size_t v = 0; v < count; ++v) {
        const float* in = &part.bind[v * 8];
        Bone m{};
        for (int k = 0; k < 4; ++k) {
            const float w = part.weights[v * 4 + k] * (1.0f / 255.0f);
            if (w <= 0.0f) continue;
            const Bone& b = palette[part.joints[v * 4 + k]];
            for (int r = 0; r < 3; ++r) m.row[r] += b.row[r] * w;
        }
        const glm::vec4 p(in[0], in[1], in[2], 1.0f), n(in[3], in[4], in[5], 0.0f);
        glm::vec3 normal(glm::dot(m.row[0], n), glm::dot(m.row[1], n), glm::dot(m.row[2], n));
        normal /= std::max(glm::length(normal), 1e-6f);
        float* out = &part.posed[v * 8];
        out[0] = glm::dot(m.row[0], p);
        out[1] = glm::dot(m.row[1], p);
        out[2] = glm::dot(m.row[2], p);
        out[3] = normal.x;
        out[4] = normal.y;
        out[5] = normal.z;
    }
    glBindBuffer(GL_ARRAY_BUFFER, part.look.mesh.vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, part.posed.size() * sizeof(float), part.posed.data());
}

void drawPiece(const Model& look, const glm::mat4& model, bool lit) {
    if (lit && shadowPass) return;    // 발광 부위는 그림자를 만들지 않는다
    drawModel(&look, model, lit ? glowSkin : modelMaterial());
}

void drawWorld() {
    const GenjiAssets& a = assets();
    const glm::vec3 eye = eyePosition();
    for (const auto& shot : shuriken) {
        if (!shadowPass && glm::distance(eye, shot.pos) < SHURIKEN_DRAW_DISTANCE) continue;
        // 수리검 판은 날아가는 방향을 마주 본다 (판 법선 = z = 방향) 그래서 뒤에서 보는 눈에 원반으로 보인다. 그 축으로 돈다
        glm::mat4 model = glm::translate(glm::mat4(1.0f), shot.pos) * orientTo(shot.dir);
        model = glm::rotate(model, shot.life * 36.0f, glm::vec3(0, 0, 1));
        for (int lit = 0; lit < 2; ++lit)
            if (a.shot[lit].ok) drawPiece(a.shot[lit].look, model, lit == 1);
    }
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    GenjiAssets& a = assets();
    if (!a.animOk) return;
    glm::mat4 handView = glm::translate(invView, glm::vec3(bx, -by, 0.0f) + VIEW_OFFSET) *
                         glm::scale(glm::mat4(1.0f), glm::vec3(VIEW_SCALE, VIEW_SCALE, 1.0f));
    // 튕겨낼 때 칼을 앞으로 짧게 민다 (원작 클립에 튕김 반응이 따로 없어 변환으로)
    if (parryTime > 0.0f) handView = glm::translate(handView, glm::vec3(0.0f, 0.0f, -0.06f * sinf(PI * parryTime / PARRY_ANIMATION)));
    // 던질 때 손을 앞으로 내던지고 수리검 둘레로 손목을 꺾는다 (원작 손목 튕김 클립 위에 더하는 변환)
    if (throwKick > 0.0f) {
        const float k = glm::smoothstep(0.0f, 1.0f, throwKick);
        const glm::vec3 pivot = throwAnchor;       // 손에 든 수리검 둘레로 손목을 꺾는다
        handView = glm::translate(handView, glm::vec3(THROW_KICK_IN * k, THROW_KICK_UP * k, -THROW_KICK_FORWARD * k));
        handView = glm::translate(handView, pivot);
        handView = glm::rotate(handView, -THROW_KICK_PITCH * k, glm::vec3(1, 0, 0));
        handView = glm::rotate(handView, THROW_KICK_ROLL * k, glm::vec3(0, 0, 1));
        handView = glm::translate(handView, -pivot);
    }
    samplePalette();
    for (int part = 0; part < PART_COUNT; ++part) {
        if (!partVisible(part)) continue;
        for (int lit = 0; lit < 2; ++lit) {
            SkinPart& piece = a.part[part][lit];
            if (!piece.ok) continue;
            skin(piece);
            drawPiece(piece.look, handView, lit == 1);
        }
    }

    // 질풍참 궤적 (이 능력의 기존 연출. 원작 이펙트는 원본에 없다: ABILITIES.md)
    if (dashSlashTime > 0.0f) {
        const float phase = 1.0f - dashSlashTime / DASH_SLASH_ANIMATION;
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
                    const float a0 = (float)i / segments, a1 = (float)(i + 1) / segments;
                    if (i == 0) pushTri(vertices, edge(a0, 0), edge(a1, -1), edge(a1, 1));
                    else if (i == segments - 1) pushTri(vertices, edge(a0, -1), edge(a1, 0), edge(a0, 1));
                    else pushQuad(vertices, edge(a0, -1), edge(a1, -1), edge(a1, 1), edge(a0, 1));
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
    ability.equip = [] {
        reset();
        wasDead = player.dead;
        lastHurtT = player.hurtT;
        for (const char* name : { "genji/ult", "genji/draw", "genji/dash", "genji/sheathe", "genji/throw",
                                 "genji/swing_a", "genji/swing_b", "genji/deflect_hit", "genji/deflect",
                                 "genji/deflect_loop", "genji/dash_slash", "genji/jump", "genji/jump_voice", "genji/climb" }) preloadSound(name);
        say("genji/equip", 1.4f);       // 겐지가 함께한다.
    };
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
