// 능력 2: 쌍권총, 수평 점멸, 부착형 펄스폭탄, 시간 역행
#include "../cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

#include <deque>
#include <map>

namespace {

constexpr int MAGAZINE = 40;
constexpr float VOLLEY_INTERVAL = 0.065f;
constexpr float RELOAD_TIME = 1.0f;
constexpr float BLINK_COOLDOWN = 1.0f;
constexpr float BLINK_DISTANCE = 8.0f;
constexpr float RECALL_AGE = 3.0f;
constexpr float RECALL_COOLDOWN = 12.0f;
constexpr float RECALL_TIME = 1.25f;     // 원작 시간 역행 길이
constexpr float BLINK_FX = 0.3f;         // 점멸 화면 연출 길이
constexpr float THROW_MOTION = 0.34f;
constexpr float BOMB_FUSE = 1.0f;
constexpr float BLAST_RADIUS = 9.0f;
constexpr float BLAST_ANIMATION = 0.42f;    // 충격파 고리가 반경까지 퍼지는 시간
constexpr float BLAST_FX_TIME = 1.3f;       // 원작 폭발 이펙트(연기 꼬리까지) 길이
constexpr float BLINK_STREAK = 0.35f;       // 점멸 잔상 길이
constexpr int TRAIL_POINTS = 14;            // 날아가는 폭탄 뒤 리본 점 수
constexpr float BOMB_MODEL_SCALE = 2.5f;

const Material shell{ glm::vec3(0.72f, 0.71f, 0.64f), 0.5f, 45.0f, 0.0f, PAT_BRUSHED };
const Material pulse{ glm::vec3(0.19f, 0.83f, 1.0f), 0.25f, 35.0f, 1.2f, PAT_PLAIN };
const Material amber{ glm::vec3(1.0f, 0.5f, 0.10f), 0.4f, 28.0f, 0.75f, PAT_PLAIN };

// 1인칭 손·펄스 쌍권총: 원작 대기 자세로 굳힌 모델 (tools/ow_viewmodel_bake.py, ABILITIES.md "캐릭터 에셋").
// 카메라 기준 좌표(앞 -Z)로 구워져 있어 invView 에 바로 곱한다. 화면 왼쪽 l, 오른쪽 r
const char* const HAND_DIR = "assets/characters/tracer/";
enum HandPart { ARM, GUN, GUN_GLOW, LENS, TRIM, TRIM_GLOW, HAND_PARTS };
const char* const HAND_PART_NAME[HAND_PARTS] = { "arm", "gun", "gun_glow", "lens", "trim", "trim_glow" };
// 굽기가 찍은 기준점 (오른쪽, 왼쪽은 x 부호만 반대): 총구 끝, 손목 (반동·재장전 회전축)
const glm::vec3 MUZZLE(0.1508f, -0.0640f, -0.6439f);
const glm::vec3 WRIST(0.2000f, -0.1408f, -0.3234f);
// 펄스 폭탄: 원작 투사체 모델 0000000160BB (같은 폴더 tracer_bomb_body, 발광 부분 _body_glow). 평평한 축이 +Y, 발광 면이 +Y 쪽
constexpr float BOMB_REAL_SCALE = 1.6f;      // 원작 크기(지름 0.34m)는 우리 방에서 잘 안 보여 키운다
constexpr float BOMB_HALF_THICK = 0.06f;

struct Snapshot {
    float time;
    glm::vec3 pos, vel;
    float yaw, pitch;
    int hp, ammo;
    bool onGround;
    float shotWait, reloadWait;
};

enum class BombState { Flying, Surface, Enemy };
struct Bomb {
    glm::vec3 pos, vel;
    glm::vec3 normal{0.0f, 1.0f, 0.0f}, enemyOffset{};
    float fuse = BOMB_FUSE;
    BombState state = BombState::Flying;
    float enemySpawnT = 0.0f;
    bool enemyRusher = false;
    std::deque<glm::vec3> trail;    // 날아가는 동안 지나온 자리 (원작 리본 0171)
};

struct Blast {
    glm::vec3 pos;
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    uint32_t seed = 0;
    float age = 0.0f;
};

struct Streak {             // 점멸 잔상: 떠난 자리 → 도착한 자리
    glm::vec3 from, to;
    float age = 0.0f;
};
std::vector<Streak> streaks;

std::deque<Snapshot> history;
std::vector<Bomb> bombs;
std::vector<Blast> blasts;
glm::mat3 historyOrientation{1.0f};
int ammo = MAGAZINE;
float shotWait = 0.0f, reloadWait = 0.0f;
float blinkReadyAt = 0.0f, recallReadyAt = 0.0f, bombReadyAt = 0.0f;
float kick[2]{}, throwMotion = 0.0f, recallMotion = 0.0f;
bool recalling = false;
float recallT = 0.0f, blinkFx = 0.0f;
std::vector<Snapshot> recallPath;

// 소리 (assets/sounds/tracer/, tools/sound_convert.py 가 만든다). 이름 뒤 숫자 변형은 audio.cpp 가 무작위로 고른다.
// 보이스는 한 번에 한 대사: 말하는 동안(VOICE_LOCK) 다음 대사는 버린다. 죽을 때만 끊고 들어간다.
constexpr float VOICE_LOCK = 2.6f;
// 크기: 변환된 WAV 는 최고점만 맞춰져 있어 소리마다 실제 크기가 다르다. 대사(300ms 최대 RMS 약 -17dB)를 기준으로
// 한 번 나는 효과음은 약 6dB 아래, 연사 세 겹은 겹당 약 -30dB 로 맞춘 값. 대사 중에는 효과음을 VOICE_DUCK 만큼 줄인다.
constexpr float VOICE_VOLUME = 1.0f;
constexpr float VOICE_DUCK = 0.6f;
constexpr float VOL_FIRE = 0.18f, VOL_FIRE_HI = 0.30f, VOL_FIRE_LO = 0.065f;   // 중음 몸통 -15dB, 고음 -21dB, 저음 -8dB 원본
constexpr float VOL_RELOAD = 0.4f, VOL_BLINK = 0.5f, VOL_THROW = 0.48f, VOL_RECALL = 0.7f;
constexpr float VOL_FUSE = 0.2f, VOL_BOOM = 0.4f;
float voiceFreeAt = 0.0f, painReadyAt = 0.0f;
int lastKills = 0, lastHp = 0;
bool wasDead = false;
std::deque<float> killTimes;

bool say(const char* line, float chance = 1.0f, bool force = false) {
    if ((!force && globalTime < voiceFreeAt) || frand(0.0f, 1.0f) > chance) return false;
    playSound(std::string("tracer/") + line, VOICE_VOLUME);
    voiceFreeAt = globalTime + VOICE_LOCK;
    return true;
}

float duck() { return globalTime < voiceFreeAt ? VOICE_DUCK : 1.0f; }

void sfx(const char* name, float volume, float pitchSpread = 0.04f) {
    playSound(std::string("tracer/") + name, volume * duck(), 1.0f + frand(-pitchSpread, pitchSpread));
}

int totalHp() { return player.hp + player.bonusHp; }

glm::vec3 flatForward() {
    return {sinf(player.yaw), 0.0f, -cosf(player.yaw)};
}

glm::vec3 fromView(glm::vec3 point) {
    const glm::vec3 forward = forwardDir();
    const glm::vec3 right = glm::cross(flatForward(), glm::vec3(0.0f, 1.0f, 0.0f));
    return eyePosition() + right * point.x + glm::cross(right, forward) * point.y - forward * point.z;
}

glm::vec3 safeRelease(glm::vec3 point) {
    const glm::vec3 eye = eyePosition();
    float wallTime;
    if (segmentBlocked(eye, point, &wallTime))
        return glm::mix(eye, point, std::max(0.0f, wallTime - 0.01f));
    return point;
}

Enemy* firstEnemy(glm::vec3 start, glm::vec3 end, float& hit, float minSpawn = 0.5f) {
    Enemy* target = nullptr;
    const glm::vec3 travel = end - start;
    const float lengthSquared = glm::dot(travel, travel);
    hit = 1.0f;
    if (lengthSquared <= 1e-8f) return nullptr;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < minSpawn ||
            !segHitsCylinder(start, end, enemy.pos, ENEMY_R, ENEMY_H)) continue;
        float near = 0.0f, far = 1.0f;
        for (int step = 0; step < 10; ++step) {
            const float middle = (near + far) * 0.5f;
            if (segHitsCylinder(start, start + travel * middle, enemy.pos, ENEMY_R, ENEMY_H))
                far = middle;
            else
                near = middle;
        }
        if (!target || far < hit) {
            hit = far;
            target = &enemy;
        }
    }
    return target;
}

void firePistol(float side, glm::vec3 eye, glm::vec3 forward, glm::vec3 end) {
    const glm::vec3 muzzle = safeRelease(fromView({side * MUZZLE.x, MUZZLE.y, MUZZLE.z}));
    float wallTime;
    const glm::vec3 aimOffset = end - muzzle;
    if (glm::dot(aimOffset, forward) <= 0.0f) return;

    const glm::vec3 shotDir = glm::normalize(aimOffset);
    if (segmentBlocked(muzzle, end, &wallTime)) end = glm::mix(muzzle, end, wallTime);
    float hit;
    if (Enemy* enemy = firstEnemy(muzzle, end, hit)) {
        const glm::vec3 impact = glm::mix(muzzle, end, hit);
        const float damage = glm::mix(0.25f, 0.10f, glm::smoothstep(8.0f, 30.0f, glm::distance(eye, impact)));
        spawnSparks(impact, pulse.color, 3, 2.5f);
        damageEnemy(*enemy, damage, shotDir);
    } else if (wallTime <= 1.0f) {
        spawnSparks(end - shotDir * 0.03f, pulse.color, 2, 1.2f);
    }
}

void fire() {
    if (shotWait > 0.0f || reloadWait > 0.0f || ammo < 2) return;
    ammo -= 2;
    shotWait = VOLLEY_INTERVAL;
    if (ammo == 0) {
        reloadWait = RELOAD_TIME;
        sfx("reload_a", VOL_RELOAD);
    }
    kick[0] = kick[1] = 0.095f;
    sfx("fire", VOL_FIRE, 0.06f);         // 한 발 = 원작처럼 세 겹
    sfx("fire_hi", VOL_FIRE_HI, 0.06f);
    sfx("fire_lo", VOL_FIRE_LO, 0.04f);

    const glm::vec3 eye = eyePosition(), forward = forwardDir();
    const glm::vec3 far = eye + forward * 40.0f;
    float wallTime;
    segmentBlocked(eye, far, &wallTime);
    const glm::vec3 aim = glm::mix(eye, far, std::min(wallTime, 1.0f));
    firePistol(-1.0f, eye, forward, aim);
    firePistol(1.0f, eye, forward, aim);
}

void blink() {
    if (recalling || globalTime < blinkReadyAt) return;
    const auto down = [](int movementKey, int arrowKey) {
        return glfwGetKey(gWindow, movementKey) == GLFW_PRESS || glfwGetKey(gWindow, arrowKey) == GLFW_PRESS;
    };
    const int ahead = int(down(GLFW_KEY_W, GLFW_KEY_UP)) - int(down(GLFW_KEY_S, GLFW_KEY_DOWN));
    const int across = int(down(GLFW_KEY_D, GLFW_KEY_RIGHT)) - int(down(GLFW_KEY_A, GLFW_KEY_LEFT));
    const glm::vec3 forward = flatForward();
    const glm::vec3 right = glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 direction = ahead || across
        ? glm::normalize(forward * (float)ahead + right * (float)across) : forward;
    const glm::vec3 start = player.pos, travel = direction * specialTravel(BLINK_DISTANCE);
    const glm::vec3 end = start + travel;
    const float limit = ROOM_HALF - PLAYER_R;
    float stop = 1.0f;
    for (const int axis : {0, 2}) {
        if (travel[axis] > 0.0f) stop = std::min(stop, (limit - start[axis]) / travel[axis]);
        if (travel[axis] < 0.0f) stop = std::min(stop, (-limit - start[axis]) / travel[axis]);
    }
    for (const auto& box : boxes) {
        if (!box.solid || box.bmax().y <= start.y + 0.001f || box.bmin().y >= start.y + PLAYER_H) continue;
        const glm::vec3 margin(PLAYER_R - 0.001f, 0.0f, PLAYER_R - 0.001f);
        glm::vec3 mn = box.bmin() - margin, mx = box.bmax() + margin;
        mn.y = start.y - 1.0f;
        mx.y = start.y + 1.0f;
        float hit;
        if (segAABB(start, end, mn, mx, hit)) stop = std::min(stop, std::max(0.0f, hit - 0.002f));
    }
    if (stop <= 0.001f) return;
    blinkReadyAt = globalTime + BLINK_COOLDOWN;
    releaseGrapple();
    slideT = 0.0f;
    player.pos = start + travel * stop;
    streaks.push_back({start, player.pos});
    blinkFx = BLINK_FX;
    player.camFov += 16.0f;      // 시야가 순간 넓어졌다가 game.cpp 가 원래대로 되돌린다
    sfx("blink", VOL_BLINK);
    say("vo_blink", 0.35f);
    const glm::vec3 height(0.0f, 1.0f, 0.0f);
    for (int i = 0; i < 5; ++i)
        spawnSparks(glm::mix(start, player.pos, i / 4.0f) + height, pulse.color, 4, 2.0f);
}

void throwBomb() {
    if (recalling || globalTime < bombReadyAt) return;
    bombReadyAt = globalTime + specialCooldown(8.0f);
    throwMotion = THROW_MOTION;
    const glm::vec3 forward = forwardDir();
    const glm::vec3 toss = forward * 10.0f + glm::vec3(0.0f, 0.85f, 0.0f);
    bombs.push_back({safeRelease(fromView({0.18f, -0.19f, -0.65f})), toss});
    sfx("throw", VOL_THROW);
    say("ult", 1.0f, true);      // 궁극기 대사는 다른 대사를 끊고 들어간다
}

glm::vec3 surfaceNormal(glm::vec3 contact, glm::vec3 travel) {
    if (contact.y <= 0.001f && travel.y < 0.0f) return {0.0f, 1.0f, 0.0f};
    glm::vec3 normal = -glm::normalize(travel);
    float closest = 0.01f;
    for (const auto& box : boxes) {
        if (!box.solid) continue;
        const auto mn = box.bmin(), mx = box.bmax();
        if (glm::any(glm::lessThan(contact, mn - glm::vec3(0.01f))) ||
            glm::any(glm::greaterThan(contact, mx + glm::vec3(0.01f)))) continue;
        for (int axis = 0; axis < 3; ++axis) {
            const float face = travel[axis] > 0.0f ? mn[axis] : mx[axis];
            const float delta = fabsf(contact[axis] - face);
            if (fabsf(travel[axis]) > 1e-5f && delta <= closest) {
                closest = delta;
                normal = glm::vec3(0.0f);
                normal[axis] = travel[axis] > 0.0f ? -1.0f : 1.0f;
            }
        }
    }
    return normal;
}

void blowUp(const Bomb& bomb) {
    const int killsBefore = kills;
    playSoundAt("tracer/boom", bomb.pos, VOL_BOOM, 1.0f, 180.0f);
    blasts.push_back({bomb.pos, bomb.normal, (uint32_t)(globalTime * 1000.0f) * 2654435761u});
    spawnSparks(bomb.pos, pulse.color, 42, 10.0f);
    spawnSparks(bomb.pos, amber.color, 22, 7.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0.0f, ENEMY_H * 0.5f, 0.0f);
        const glm::vec3 delta = target - bomb.pos;
        const float distance = glm::length(delta);
        if (distance > specialRadius(BLAST_RADIUS) || segmentBlocked(bomb.pos, target)) continue;
        damageEnemy(enemy, 2.0f, distance > 1e-4f ? delta / distance : bomb.normal);
    }
    if (kills > killsBefore && say("vo_bombkill", 1.0f, true)) lastKills = kills;   // 폭탄 처치는 일반 처치 대사 대신
}

void updateBombs(float dt) {
    for (auto& bomb : bombs) {
        if (bomb.state == BombState::Flying) {
            const glm::vec3 travel = bomb.vel * dt;
            if (glm::dot(travel, travel) < 1e-8f) {
                bomb.vel.y -= 18.0f * dt;
                continue;
            }
            const glm::vec3 target = bomb.pos + travel;
            float wallTime;
            const bool wall = segmentBlocked(bomb.pos, target, &wallTime);
            const glm::vec3 end = glm::mix(bomb.pos, target, std::min(wallTime, 1.0f));
            float hit;
            if (Enemy* enemy = firstEnemy(bomb.pos, end, hit, 1.0f)) {
                bomb.normal = -glm::normalize(travel);
                bomb.pos = glm::mix(bomb.pos, end, hit);
                bomb.enemyOffset = bomb.pos - enemy->pos;
                // 완전히 등장한 적은 spawnT가 고정된다. 벡터 주소나 인덱스는 삭제 후 유지되지 않는다.
                bomb.enemySpawnT = enemy->spawnT;
                bomb.enemyRusher = enemy->rusher;
                bomb.state = BombState::Enemy;
                playSoundAt("tracer/bomb_fuse", bomb.pos, VOL_FUSE * duck());
                say("vo_stuck", 0.8f);
            } else if (wall) {
                bomb.normal = surfaceNormal(end, travel);
                bomb.pos = end + bomb.normal * 0.025f;
                bomb.state = BombState::Surface;
                playSoundAt("tracer/bomb_fuse", bomb.pos, VOL_FUSE * duck());
            } else {
                bomb.trail.push_front(bomb.pos);
                if (bomb.trail.size() > TRAIL_POINTS) bomb.trail.pop_back();
                bomb.pos = end;
                bomb.vel.y -= 18.0f * dt;
            }
            continue;
        }
        if (bomb.state == BombState::Enemy) {
            const Enemy* attached = nullptr;
            float closest = 4.0f;
            for (const auto& enemy : enemies) {
                if (!enemy.alive || enemy.rusher != bomb.enemyRusher || enemy.spawnT != bomb.enemySpawnT) continue;
                const float distance = glm::distance(enemy.pos + bomb.enemyOffset, bomb.pos);
                if (distance >= closest) continue;
                closest = distance;
                attached = &enemy;
            }
            if (attached) bomb.pos = attached->pos + bomb.enemyOffset;
            else bomb.state = BombState::Surface;
        }
        bomb.fuse -= dt;
        if (bomb.fuse <= 0.0f) blowUp(bomb);
    }
    bombs.erase(std::remove_if(bombs.begin(), bombs.end(),
        [](const Bomb& bomb) { return bomb.fuse <= 0.0f; }), bombs.end());
}

void clearHistory() {
    history.clear();
    historyOrientation = worldOrient;
}

void remember() {
    if (historyOrientation != worldOrient) {
        clearHistory();
        bombs.clear();
        blasts.clear();
    }
    history.push_back({globalTime, player.pos, player.vel, player.yaw, player.pitch, player.hp, ammo,
        player.onGround, shotWait, reloadWait});
    const float target = globalTime - RECALL_AGE;
    while (history.size() >= 2 && history[1].time <= target) history.pop_front();
}

// 시간 역행 (원작처럼): 누르면 RECALL_TIME 동안 지난 경로를 거꾸로 되짚어 가고(무적), 끝에 그때의 체력·탄약으로 돌아간다.
// 기록이 3초가 안 돼도 있는 만큼 되감는다
bool historyUsable() {
    return history.size() >= 2 && historyOrientation == worldOrient && globalTime - history.front().time >= 0.25f;
}

void recall() {
    if (recalling || globalTime < recallReadyAt || !historyUsable()) return;
    recallPath.assign(history.begin(), history.end());
    recalling = true;
    recallT = 0.0f;
    recallReadyAt = globalTime + specialCooldown(RECALL_COOLDOWN);
    spawnSparks(player.pos + glm::vec3(0, 1, 0), pulse.color, 15, 4.0f);
    releaseGrapple();
    slideT = 0.0f;
    sfx("recall", VOL_RECALL, 0.0f);
    say("vo_recall", 0.7f, true);
}

void finishRecall(const Snapshot& past) {
    player.pos = past.pos;
    player.vel = past.vel;
    player.hp = std::min(stats.maxHp, std::max(player.hp, past.hp));
    player.onGround = past.onGround;
    player.landDip = 0.0f;
    player.hurtT = 0.0f;
    ammo = past.ammo;
    reloadWait = past.reloadWait;
    shotWait = past.shotWait;
    recallReadyAt = globalTime + specialCooldown(RECALL_COOLDOWN);
    recallMotion = 0.30f;
    spawnSparks(player.pos + glm::vec3(0, 1, 0), pulse.color, 20, 4.0f);
    clearHistory();
}

void rewind(float dt) {
    if (historyOrientation != worldOrient) { recalling = false; return; }     // 방이 돌면 기록 좌표가 안 맞는다
    recallT += dt;
    const float u = std::min(1.0f, recallT / RECALL_TIME);
    const float at = (1.0f - u * u * (3.0f - 2.0f * u)) * (recallPath.size() - 1);   // 끝 → 처음, 양 끝은 천천히
    const size_t i = std::min((size_t)at, recallPath.size() - 2);
    player.pos = glm::mix(recallPath[i].pos, recallPath[i + 1].pos, at - (float)i);
    player.vel = glm::vec3(0.0f);
    player.camFov = -10.0f * sinf(PI * u);       // 되감는 동안 시야가 조였다가 풀린다
    if (u < 1.0f) return;
    recalling = false;
    finishRecall(recallPath.front());
}

void clearRoom() {
    clearHistory();
    bombs.clear();
    blasts.clear();
    streaks.clear();
    kick[0] = kick[1] = throwMotion = recallMotion = blinkFx = 0.0f;
    recalling = false;
}

// 처치·피격·죽음 대사. 체력은 역행으로 늘 수 있어 줄어들 때만 본다
void voiceEvents() {
    if (player.dead) {
        if (!wasDead) say("vo_death", 1.0f, true);
        wasDead = true;
        lastHp = totalHp();
        lastKills = kills;
        return;
    }
    wasDead = false;
    if (kills < lastKills) lastKills = kills;     // 새 판에서 처치 수가 0 으로 돌아감
    if (kills > lastKills) {
        for (int i = lastKills; i < kills; ++i) killTimes.push_back(globalTime);
        while (!killTimes.empty() && killTimes.front() < globalTime - 4.0f) killTimes.pop_front();
        if (killTimes.size() >= 3) {
            if (say("vo_multi")) killTimes.clear();
        } else {
            say("vo_kill", 0.4f);
        }
    }
    lastKills = kills;
    const int hp = totalHp();
    if (hp < lastHp && !recalling && globalTime >= painReadyAt && say("vo_pain", 0.6f))
        painReadyAt = globalTime + 4.0f;
    lastHp = hp;
}

void equip() {
    clearRoom();
    lastKills = kills;
    lastHp = totalHp();
    wasDead = player.dead;
    killTimes.clear();
    voiceFreeAt = 0.0f;
    for (const char* name : {"fire", "fire_hi", "fire_lo", "reload_a", "reload_b", "reload_c", "blink", "recall", "throw", "bomb_fuse", "boom"})
        preloadSound(std::string("tracer/") + name);
    say("vo_hello");
}

void reset() {
    clearRoom();
    lastKills = kills;
    lastHp = totalHp();
    killTimes.clear();
    ammo = MAGAZINE;
    shotWait = reloadWait = blinkReadyAt = recallReadyAt = bombReadyAt = 0.0f;
}

void tick(float dt) {
    shotWait = std::max(0.0f, shotWait - dt);
    if (reloadWait > 0.0f) {
        const float before = reloadWait;
        reloadWait = std::max(0.0f, reloadWait - dt);
        // 재장전 소리 세 토막: 탄창 빼기(fire 에서), 넣기, 장전 손잡이
        const auto crossed = [&](float left) { return before > left && reloadWait <= left; };
        if (crossed(RELOAD_TIME * 0.6f)) sfx("reload_b", VOL_RELOAD);
        if (crossed(RELOAD_TIME * 0.25f)) sfx("reload_c", VOL_RELOAD);
        if (reloadWait <= 0.0f) ammo = MAGAZINE;
    }
    for (float& timer : kick) timer = std::max(0.0f, timer - dt);
    throwMotion = std::max(0.0f, throwMotion - dt);
    recallMotion = std::max(0.0f, recallMotion - dt);
    blinkFx = std::max(0.0f, blinkFx - dt);
    if (recalling) {
        rewind(dt);
    } else {
        if (abilityHeld(AK_LMB)) fire();
        remember();
    }
    for (auto& blast : blasts) blast.age += dt;
    blasts.erase(std::remove_if(blasts.begin(), blasts.end(),
        [](const Blast& blast) { return blast.age >= BLAST_FX_TIME; }), blasts.end());
    for (auto& streak : streaks) streak.age += dt;
    streaks.erase(std::remove_if(streaks.begin(), streaks.end(),
        [](const Streak& streak) { return streak.age >= BLINK_STREAK; }), streaks.end());
    updateBombs(dt);
    voiceEvents();
}

// 폭탄 모델 둘 (몸통, 발광). 없으면 nullptr → 상자 모양
const Model* bombModel(bool glow) {
    static const Model* parts[2] = { loadModel(HAND_DIR, "tracer_bomb_body", true), loadModel(HAND_DIR, "tracer_bomb_body_glow", true) };
    return parts[glow ? 1 : 0] && parts[0] ? parts[glow ? 1 : 0] : nullptr;
}

// 원작 폭탄: model 은 +Y 가 붙은 면 바깥. charge 0~1 (터지기 직전 깜박임은 상자 모양과 같은 식)
void drawRealBomb(const glm::mat4& model, float charge) {
    const float phase = charge * (1.0f + 4.0f * charge);
    const float flicker = 0.5f + 0.5f * cosf(2.0f * PI * phase);
    const float buildup = charge * charge;
    Material glow = modelMaterial(glm::mix(pulse.color, glm::vec3(0.85f, 0.97f, 1.0f), buildup * flicker));
    glow.emissive = 1.0f + buildup * (0.7f + 5.0f * flicker);
    drawModel(bombModel(false), model, modelMaterial());
    drawModel(bombModel(true), model, glow);
}

void drawBomb(const glm::mat4& model, float charge) {
    static const Mesh housing = [] {
        std::vector<float> vertices;
        constexpr int sides = 6;
        const auto point = [](int side, float z) {
            const float angle = PI / 6.0f + side * 2.0f * PI / sides;
            return glm::vec3(0.145f * cosf(angle), 0.122f * sinf(angle), z);
        };
        for (int i = 0; i < sides; ++i) {
            const int j = i + 1;
            pushTri(vertices, {0, 0, 0.040f}, point(i, 0.040f), point(j, 0.040f));
            pushTri(vertices, {0, 0, -0.040f}, point(j, -0.040f), point(i, -0.040f));
            pushQuad(vertices, point(i, -0.040f), point(j, -0.040f), point(j, 0.040f), point(i, 0.040f));
        }
        return uploadMesh(vertices);
    }();
    const float phase = charge * (1.0f + 4.0f * charge);
    const float flicker = 0.5f + 0.5f * cosf(2.0f * PI * phase);
    const float buildup = charge * charge;
    Material core = pulse;
    core.color = glm::mix(pulse.color, glm::vec3(0.85f, 0.97f, 1.0f), buildup * flicker);
    core.emissive += buildup * (0.7f + 5.0f * flicker);
    Material locks = amber;
    locks.emissive += buildup * (0.4f + 2.0f * flicker);
    drawMesh(housing, model, M_DARK);
    drawMesh(cubeMesh, model * TRS({0, 0, 0.047f}, {0.14f, 0.14f, 0.025f}), shell);
    drawMesh(cubeMesh, model * TRS({0, 0, 0.063f}, {0.089f, 0.088f, 0.014f}), core);
    for (int i = 0; i < 3; ++i) {
        const glm::mat4 arm = glm::rotate(model, i * 2.0f * PI / 3.0f, glm::vec3(0, 0, 1));
        drawMesh(cubeMesh, arm * TRS({0.0f, 0.084f, 0.057f}, {0.035f, 0.051f, 0.027f}), locks);
    }
}

// ---- 원작 이펙트 (tools/ow_fx_bake.py → assets/characters/tracer/fx/) ------------------------------------
// 펄스 폭탄 이펙트 .00D 를 DataTool 의 TankLib 로 읽어 고른 텍스처·메쉬 (근거: ABILITIES.md "트레이서 이펙트").
// 원본은 입자 시스템이지만 입자 값(수명·크기 곡선)은 DataTool 이 풀지 못해, 층 구성·텍스처·메쉬만 원작이고 움직임은 여기서 정한다.
// 텍스처는 RGB 가 모양 → 가산 혼합. 연기만 밝기를 알파로 써서 덮는다.
const char* const FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
uniform mat4 uMVP;
uniform vec4 uUv;          // xy 배율, zw 이동 (플립북 칸·띠 흐르기)
out vec2 vUv;
void main() {
    vUv = aUv * uUv.xy + uUv.zw;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";
const char* const FX_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uColor;
uniform float uLumAlpha;   // 1 = 밝기를 알파로 (연기)
layout(location = 0) out vec4 oColor;
void main() {
    vec3 t = texture(uTex, vUv).rgb;
    float lum = max(t.r, max(t.g, t.b));
    oColor = uLumAlpha > 0.5 ? vec4(uColor.rgb, lum * uColor.a) : vec4(t * uColor.rgb, uColor.a);
}
)";
constexpr int FX_UNIT = 12;      // 장면 셰이더가 쓰지 않는 텍스처 유닛 (겐지·야스오와 겹치지 않게)

struct FxMesh { GLuint vao = 0; GLsizei count = 0; };
enum FxTex { TX_GLOW, TX_CONE, TX_ARCS, TX_SMOKE, TX_PLASMA, TX_BAND, TX_FLARE, TX_WHITE, TX_COUNT };
struct FxGpu {
    bool tried = false;
    GLuint prog = 0;
    GLint mvp = -1, uv = -1, tex = -1, color = -1, lumAlpha = -1;
    GLuint texture[TX_COUNT]{};
    FxMesh quad, ring, sphere;
};
FxGpu fxGpu;

FxMesh fxUpload(const std::vector<float>& vertices, const std::vector<uint32_t>& indices) {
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
    const GLsizei stride = 8 * sizeof(float);       // .mesh 와 같은 위치3 법선3 UV2
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    mesh.count = (GLsizei)indices.size();
    return mesh;
}

FxMesh fxLoadMesh(const std::string& name) {
    std::ifstream file(std::string(HAND_DIR) + "fx/" + name + ".mesh", std::ios::binary);
    char magic[4] = {};
    uint32_t vertexCount = 0, indexCount = 0;
    if (!file.read(magic, 4) || std::string(magic, 4) != "CUBM") return {};
    file.read((char*)&vertexCount, 4);
    file.read((char*)&indexCount, 4);
    if (!file || vertexCount == 0 || vertexCount > 100000 || indexCount == 0 || indexCount > 300000) return {};
    std::vector<float> vertices((size_t)vertexCount * 8);
    std::vector<uint32_t> indices(indexCount);
    file.read((char*)vertices.data(), vertices.size() * sizeof(float));
    file.read((char*)indices.data(), indices.size() * sizeof(uint32_t));
    if (!file) return {};
    for (uint32_t i : indices) if (i >= vertexCount) return {};
    return fxUpload(vertices, indices);
}

GLuint fxCompile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "[tracer] 이펙트 셰이더 컴파일 실패: " << log << "\n";
    }
    return shader;
}

bool fxReady() {
    if (fxGpu.tried) return fxGpu.prog != 0;
    fxGpu.tried = true;
    const GLuint vs = fxCompile(GL_VERTEX_SHADER, FX_VS), fs = fxCompile(GL_FRAGMENT_SHADER, FX_FS);
    fxGpu.prog = glCreateProgram();
    glAttachShader(fxGpu.prog, vs);
    glAttachShader(fxGpu.prog, fs);
    glLinkProgram(fxGpu.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(fxGpu.prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cerr << "[tracer] 이펙트 셰이더 링크 실패\n";
        glDeleteProgram(fxGpu.prog);
        fxGpu.prog = 0;
        return false;
    }
    fxGpu.mvp = glGetUniformLocation(fxGpu.prog, "uMVP");
    fxGpu.uv = glGetUniformLocation(fxGpu.prog, "uUv");
    fxGpu.tex = glGetUniformLocation(fxGpu.prog, "uTex");
    fxGpu.color = glGetUniformLocation(fxGpu.prog, "uColor");
    fxGpu.lumAlpha = glGetUniformLocation(fxGpu.prog, "uLumAlpha");
    const char* names[TX_WHITE] = { "glow", "cone", "arcs", "smoke", "plasma", "band", "flare" };
    for (int i = 0; i < TX_WHITE; ++i)
        fxGpu.texture[i] = loadTexture2D(std::string(HAND_DIR) + "fx/" + names[i] + ".jpg", i != TX_BAND);
    fxGpu.texture[TX_WHITE] = uploadTexture2D(std::vector<uint8_t>(4 * 4 * 4, 255), 4, 4, true, false);
    // 사각형: -1~1, UV (0,0) 왼쪽 위
    fxGpu.quad = fxUpload({ -1, -1, 0, 0, 0, 1, 0, 1,   1, -1, 0, 0, 0, 1, 1, 1,
                             1,  1, 0, 0, 0, 1, 1, 0,  -1,  1, 0, 0, 0, 1, 0, 0 }, {0, 1, 2, 0, 2, 3});
    fxGpu.ring = fxLoadMesh("ring");
    fxGpu.sphere = fxLoadMesh("sphere");
    return true;
}

// 한 장 그리기. cell = 플립북 (가로 칸, 세로 칸, 프레임), additive=false 면 연기처럼 밝기를 알파로 덮는다
void fxDraw(const FxMesh& mesh, const glm::mat4& model, FxTex tex, glm::vec4 color, glm::vec4 uv = {1, 1, 0, 0}, bool additive = true) {
    if (!mesh.vao || color.a <= 0.003f) return;
    const glm::mat4 mvp = sceneVP * model;
    glUniformMatrix4fv(fxGpu.mvp, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform4fv(fxGpu.uv, 1, glm::value_ptr(uv));
    glUniform4fv(fxGpu.color, 1, glm::value_ptr(color));
    glUniform1f(fxGpu.lumAlpha, additive ? 0.0f : 1.0f);
    glBindTexture(GL_TEXTURE_2D, fxGpu.texture[tex]);
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.count, GL_UNSIGNED_INT, nullptr);
}

glm::vec4 flipCell(int cols, int rows, float progress) {
    const int count = cols * rows;
    const int frame = std::min(count - 1, std::max(0, (int)(progress * count)));
    return {1.0f / cols, 1.0f / rows, (float)(frame % cols) / cols, (float)(frame / cols) / rows};
}

// 카메라를 보는 사각형 (반지름 size, 화면 안 회전 roll)
void fxBillboard(glm::vec3 center, float size, float roll, FxTex tex, glm::vec4 color, glm::vec4 uv = {1, 1, 0, 0}, bool additive = true) {
    const glm::vec3 forward = glm::normalize(center - eyePosition());
    const glm::vec3 side = glm::normalize(glm::cross(forward, fabsf(forward.y) > 0.98f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
    const glm::vec3 up = glm::cross(side, forward);
    const glm::vec3 x = (cosf(roll) * side + sinf(roll) * up) * size;
    const glm::vec3 y = (-sinf(roll) * side + cosf(roll) * up) * size;
    fxDraw(fxGpu.quad, glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(-forward, 0), glm::vec4(center, 1)), tex, color, uv, additive);
}

// 축을 따라 늘인 사각형 (빛 기둥·줄기): from → to, 폭 width, 축을 중심으로 카메라 쪽으로 돈다
void fxBeam(glm::vec3 from, glm::vec3 to, float width, FxTex tex, glm::vec4 color) {
    const glm::vec3 axis = to - from;
    const float length = glm::length(axis);
    if (length < 1e-4f) return;
    const glm::vec3 dir = axis / length, mid = (from + to) * 0.5f;
    glm::vec3 side = glm::cross(dir, mid - eyePosition());
    if (glm::dot(side, side) < 1e-8f) return;
    side = glm::normalize(side) * width;
    // 사각형 y(-1~1) = 축, UV v=0 이 위(to 쪽)
    fxDraw(fxGpu.quad, glm::mat4(glm::vec4(side, 0), glm::vec4(axis * 0.5f, 0), glm::vec4(glm::cross(side, dir), 0), glm::vec4(mid, 1)), tex, color);
}

float fxRand(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return (state >> 8) * (1.0f / 16777216.0f);
}

// 원작 폭발 0153: 섬광 구(DBF) + 충격파 고리 두 겹(D8EE/D8F1 + 띠 F7D8) + 빛(210FD) + 빛 기둥(20995) + 전기(1D113 8칸)
// + 파란 불꽃(2097E 32칸) + 연기(2097D 32칸) + 섬광 줄기(183A7)
void drawBlastFx(const Blast& blast) {
    const float t = blast.age;
    const glm::vec3 n = blast.normal, c = blast.pos + n * 0.3f;
    const glm::vec3 blue = pulse.color, hot(0.80f, 0.95f, 1.0f);
    const glm::mat4 orient = orientTo(n) * glm::rotate(glm::mat4(1.0f), 0.5f * PI, glm::vec3(1, 0, 0));   // 메쉬 +Y → n
    uint32_t rng = blast.seed | 1u;
    // 가까이서 터지면 화면을 하얗게 덮지 않게: 층마다 세기를 눈과의 거리로 줄인다 (2m 에서 약 0.35배)
    const float near = glm::smoothstep(1.5f, 9.0f, glm::distance(c, eyePosition()));
    const float dim = 0.3f + 0.7f * near;

    const float flash = glm::clamp(t / 0.12f, 0.0f, 1.0f);
    fxDraw(fxGpu.sphere, glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), glm::vec3(1.2f + 5.0f * flash)),
        TX_WHITE, glm::vec4(hot, 0.35f * (1.0f - flash) * (1.0f - flash)));
    fxBillboard(c, (3.0f + 2.5f * glm::clamp(t / 0.3f, 0.0f, 1.0f)) * (0.5f + 0.5f * near), 0.0f, TX_GLOW,
        glm::vec4(glm::mix(hot, blue, glm::clamp(t / 0.3f, 0.0f, 1.0f)), (0.4f + 0.5f * near) * std::max(0.0f, 1.0f - t / 0.4f)));

    for (int k = 0; k < 2; ++k) {          // 고리 두 겹: 빠르고 납작한 것, 느리고 두꺼운 것
        const float life = k == 0 ? BLAST_ANIMATION : BLAST_ANIMATION * 1.7f;
        const float u = glm::clamp(t / life, 0.0f, 1.0f);
        const float radius = specialRadius(BLAST_RADIUS) * (k == 0 ? 1.0f : 0.7f) * (1.0f - (1.0f - u) * (1.0f - u));
        const float height = (k == 0 ? 1.4f : 2.6f) * (1.0f - 0.6f * u);
        const glm::mat4 model = glm::translate(glm::mat4(1.0f), blast.pos + n * 0.1f) * orient *
            glm::scale(glm::mat4(1.0f), glm::vec3(2.0f * std::max(0.1f, radius), height, 2.0f * std::max(0.1f, radius)));
        fxDraw(fxGpu.ring, model, TX_BAND, glm::vec4(glm::mix(hot, blue, u), dim * (1.0f - u) * (k == 0 ? 0.9f : 0.5f)),
            {3.0f, 1.0f, t * (k == 0 ? 1.5f : -1.0f), 0.0f});
    }

    const float beam = glm::clamp(t / 0.35f, 0.0f, 1.0f);
    fxBeam(blast.pos, blast.pos + n * (3.0f + 6.0f * beam), 1.3f * (1.0f - 0.5f * beam), TX_CONE, glm::vec4(hot, dim * 0.8f * (1.0f - beam)));

    for (int i = 0; i < 4; ++i) {          // 섬광 줄기
        const glm::vec3 dir = glm::normalize(glm::vec3(fxRand(rng) - 0.5f, fxRand(rng) - 0.5f, fxRand(rng) - 0.5f) + n * 0.6f);
        const float u = glm::clamp(t / 0.25f, 0.0f, 1.0f);
        fxBeam(c, c + dir * (2.0f + 5.0f * u), 0.3f, TX_FLARE, glm::vec4(hot, dim * 0.8f * (1.0f - u)));
    }
    for (int i = 0; i < 3; ++i) {          // 전기 줄기 8칸 (0.4초)
        const glm::vec3 at = c + glm::vec3(fxRand(rng) - 0.5f, fxRand(rng) - 0.5f, fxRand(rng) - 0.5f) * 2.0f;
        const float u = t / 0.4f;
        if (u < 1.0f) fxBillboard(at, 2.2f + 1.5f * fxRand(rng), fxRand(rng) * 6.28f, TX_ARCS, glm::vec4(hot * 1.2f, dim * 0.9f), flipCell(4, 2, u));
    }
    for (int i = 0; i < 6; ++i) {          // 파란 불꽃 32칸 (0.75초)
        const glm::vec3 drift = glm::vec3(fxRand(rng) - 0.5f, fxRand(rng) * 0.4f, fxRand(rng) - 0.5f) * 3.0f + n * 1.2f;
        const float u = (t - 0.03f * i) / 0.75f;
        if (u > 0.0f && u < 1.0f)
            fxBillboard(c + drift * u, 2.4f + 2.6f * u, fxRand(rng) * 6.28f, TX_PLASMA, glm::vec4(glm::vec3(1.2f), dim * dim * 0.8f * (1.0f - u * u)), flipCell(8, 4, u));
    }
    for (int i = 0; i < 5; ++i) {          // 연기 32칸 (1.3초): 밝기를 알파로, 어두운 남색
        const glm::vec3 drift = glm::vec3(fxRand(rng) - 0.5f, 0.0f, fxRand(rng) - 0.5f) * 4.0f + n * (1.5f + fxRand(rng));
        const float u = (t - 0.12f) / (BLAST_FX_TIME - 0.12f);
        if (u > 0.0f && u < 1.0f)
            fxBillboard(c + drift * u, 2.8f + 3.5f * u, fxRand(rng) * 6.28f, TX_SMOKE,
                glm::vec4(0.16f, 0.20f, 0.28f, 0.75f * sinf(PI * u)), flipCell(8, 4, u), false);
    }
}

// 원작 붙은 폭탄 016E: 빛(210FD)·빛 기둥(20995)·섬광(183A7) + 깜빡이는 고리 (고리 메쉬는 폭발 0153 것)
void drawFuseFx(const Bomb& bomb) {
    const float charge = glm::clamp(1.0f - bomb.fuse / BOMB_FUSE, 0.0f, 1.0f);
    const float phase = charge * (1.0f + 4.0f * charge);       // drawRealBomb 깜박임과 같은 박자
    const float beep = phase - floorf(phase);
    const float flicker = 0.5f + 0.5f * cosf(2.0f * PI * phase);
    const glm::vec3 n = bomb.normal, c = bomb.pos + n * 0.18f;
    const glm::vec3 color = glm::mix(pulse.color, glm::vec3(0.85f, 0.97f, 1.0f), charge * flicker);
    fxBillboard(c, 0.7f + 1.4f * charge, 0.0f, TX_GLOW, glm::vec4(color * 1.6f, 0.35f + 0.65f * flicker));
    fxBeam(bomb.pos, bomb.pos + n * (0.8f + 1.6f * charge), 0.35f + 0.3f * charge, TX_CONE, glm::vec4(color * 1.4f, 0.25f + 0.6f * flicker));
    const glm::mat4 orient = orientTo(n) * glm::rotate(glm::mat4(1.0f), 0.5f * PI, glm::vec3(1, 0, 0));
    const float radius = 0.35f + 1.4f * beep;
    fxDraw(fxGpu.ring, glm::translate(glm::mat4(1.0f), bomb.pos + n * 0.05f) * orient *
        glm::scale(glm::mat4(1.0f), glm::vec3(2.0f * radius, 0.25f, 2.0f * radius)),
        TX_BAND, glm::vec4(color * 1.5f, (1.0f - beep) * (0.5f + 0.5f * charge)), {3.0f, 1.0f, globalTime, 0.0f});
}

// 원작 리본 0171 (폭탄 자식 엔티티 0164): 날아온 길에 흰 띠, 뒤로 갈수록 옅고 가늘게
void drawTrailFx(const Bomb& bomb) {
    glm::vec3 prev = bomb.pos;
    for (size_t i = 0; i < bomb.trail.size(); ++i) {
        const float u = (i + 1.0f) / (TRAIL_POINTS + 1.0f);
        fxBeam(prev, bomb.trail[i], 0.07f * (1.0f - u), TX_WHITE, glm::vec4(glm::mix(glm::vec3(1.0f), pulse.color, u) * 1.4f, 0.8f * (1.0f - u)));
        prev = bomb.trail[i];
    }
}

// 점멸 잔상 (원작 이펙트를 못 찾아 코드로): 떠난 자리에서 도착 자리까지 파란 빛 줄기 + 몸 높이 빛 몇 개
void drawStreakFx(const Streak& streak) {
    const float u = streak.age / BLINK_STREAK, fade = (1.0f - u) * (1.0f - u);
    const glm::vec3 chest(0.0f, 1.1f, 0.0f);
    fxBeam(streak.from + chest, streak.to + chest, 0.55f * (1.0f - 0.5f * u), TX_FLARE, glm::vec4(pulse.color * 1.5f, fade));
    for (int i = 0; i < 4; ++i)
        fxBillboard(glm::mix(streak.from, streak.to, i / 4.0f) + chest, 0.9f, 0.0f, TX_GLOW, glm::vec4(pulse.color * 1.3f, fade * (0.3f + 0.15f * i)));
}

// 역행 궤적 (코드): 되돌아갈 남은 길을 파란 빛 점으로
void drawRewindFx() {
    if (!recalling || recallPath.size() < 2) return;
    const float u = std::min(1.0f, recallT / RECALL_TIME);
    const float at = (1.0f - u * u * (3.0f - 2.0f * u)) * (recallPath.size() - 1);
    const glm::vec3 chest(0.0f, 1.0f, 0.0f);
    const int step = std::max(1, (int)recallPath.size() / 24);
    const glm::vec3 eye = eyePosition();
    for (int i = 0; i + step < (int)at; i += step) {
        const float k = i / std::max(1.0f, at);
        if (glm::distance(recallPath[i].pos + chest, eye) < 2.0f) continue;     // 눈앞 점은 화면을 가린다
        fxBeam(recallPath[i].pos + chest, recallPath[i + step].pos + chest, 0.08f, TX_WHITE, glm::vec4(pulse.color * 1.3f, 0.25f + 0.45f * k));
        fxBillboard(recallPath[i].pos + chest, 0.35f, 0.0f, TX_GLOW, glm::vec4(pulse.color * 1.4f, 0.5f * k));
    }
}

// 반투명 패스 (render.cpp): 블렌딩 켜짐, 깊이 쓰기 꺼짐
void drawEffects() {
    if (blasts.empty() && bombs.empty() && streaks.empty() && !recalling) return;
    if (!fxReady()) return;
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(fxGpu.prog);
    glUniform1i(fxGpu.tex, FX_UNIT);
    glActiveTexture(GL_TEXTURE0 + FX_UNIT);
    for (const auto& bomb : bombs) {
        if (bomb.state == BombState::Flying) drawTrailFx(bomb);
        else drawFuseFx(bomb);
    }
    for (const auto& streak : streaks) drawStreakFx(streak);
    drawRewindFx();
    for (const auto& blast : blasts) drawBlastFx(blast);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);      // render.cpp 가 넘겨준 상태로
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
}

void drawWorld() {
    for (const auto& bomb : bombs) {
        const glm::vec3 axis = bomb.state == BombState::Flying ? -glm::normalize(bomb.vel) : bomb.normal;
        const float charge = bomb.state == BombState::Flying ? 0.0f :
            glm::clamp(1.0f - bomb.fuse / BOMB_FUSE, 0.0f, 1.0f);
        const float modelScale = BOMB_MODEL_SCALE * (1.0f + 0.13f * glm::smoothstep(0.72f, 1.0f, charge));
        const glm::vec3 modelOffset = bomb.state == BombState::Flying ? glm::vec3(0.0f) :
            bomb.normal * (0.04f * (modelScale - 1.0f));
        if (bombModel(false)) {
            const float grow = BOMB_REAL_SCALE * (1.0f + 0.13f * glm::smoothstep(0.72f, 1.0f, charge));
            const glm::vec3 lift = bomb.state == BombState::Flying ? glm::vec3(0.0f) : bomb.normal * (BOMB_HALF_THICK * grow);
            glm::mat4 model = glm::translate(glm::mat4(1.0f), bomb.pos + lift) * orientTo(axis);
            model = glm::rotate(model, 0.5f * PI, glm::vec3(1, 0, 0));       // 모델 +Y → axis
            if (bomb.state == BombState::Flying) model = glm::rotate(model, globalTime * 14.0f, glm::vec3(0, 1, 0));
            drawRealBomb(glm::scale(model, glm::vec3(grow)), charge);
            continue;
        }
        const glm::mat4 model = glm::translate(glm::mat4(1.0f), bomb.pos + modelOffset) * orientTo(axis);
        drawBomb(glm::scale(model, glm::vec3(modelScale)), charge);
    }
    if (shadowPass || blasts.empty() || fxGpu.prog) return;     // 원작 이펙트를 못 읽었을 때만 아래 코드 충격파

    static const Mesh shockwave = [] {
        std::vector<float> vertices;
        constexpr int segments = 48;
        const auto point = [](int i, float radius) {
            const float angle = 2.0f * PI * i / segments;
            return glm::vec3(cosf(angle) * radius, 0.0f, sinf(angle) * radius);
        };
        for (int i = 0; i < segments; ++i) {
            const auto a = point(i, 1.0f), b = point(i + 1, 1.0f);
            const auto c = point(i + 1, 0.935f), d = point(i, 0.935f);
            pushQuad(vertices, d, c, b, a);
            pushQuad(vertices, a, b, c, d);
        }
        return uploadMesh(vertices);
    }();
    for (const auto& blast : blasts) {
        const float progress = std::min(1.0f, blast.age / BLAST_ANIMATION);
        const float radius = specialRadius(BLAST_RADIUS) * (1.0f - (1.0f - progress) * (1.0f - progress));
        Material ring = pulse;
        ring.color *= 1.0f - 0.75f * progress;
        ring.emissive = 2.8f * (1.0f - progress);
        drawMesh(shockwave, TRS(blast.pos + glm::vec3(0, 0.04f, 0),
            {std::max(0.05f, radius), 1.0f, std::max(0.05f, radius)}), ring);
        if (progress < 0.35f) {
            const float size = 0.24f + progress * 2.0f;
            drawMesh(cubeMesh, TRS(blast.pos, glm::vec3(size)), ring);
        }
    }
}

void drawPistol(const glm::mat4& model, float flash) {
    struct PistolMeshes { Mesh housing, socket, ring; };
    static const PistolMeshes meshes = [] {
        std::vector<float> housing, socket, ring;
        const glm::vec2 outline[] = { // 옆면의 높이와 앞뒤 위치
            {-0.025f, -0.28f}, {0.050f, -0.28f}, {0.084f, -0.218f},
            {0.075f, 0.117f}, {0.039f, 0.164f}, {-0.030f, 0.139f},
        };
        constexpr int corners = sizeof(outline) / sizeof(outline[0]);
        const auto point = [](float x, glm::vec2 yz) { return glm::vec3(x, yz.x, yz.y); };
        for (int i = 0; i < corners; ++i) {
            const auto a = outline[i], b = outline[(i + 1) % corners];
            if (i > 0 && i < corners - 1) {
                pushTri(housing, point(0.061f, outline[0]), point(0.061f, a), point(0.061f, b));
                pushTri(housing, point(-0.061f, outline[0]), point(-0.061f, b), point(-0.061f, a));
            }
            pushQuad(housing, point(-0.061f, a), point(-0.061f, b), point(0.061f, b), point(0.061f, a));
        }
        constexpr int sides = 24;
        const auto disc = [](float r, int i) {
            const float angle = 2.0f * PI * i / sides;
            return glm::vec3(0.0f, r * cosf(angle), r * sinf(angle));
        };
        for (int i = 0; i < sides; ++i) {
            pushTri(socket, glm::vec3(0.0f), disc(0.057f, i), disc(0.057f, i + 1));
            pushQuad(ring, disc(0.047f, i), disc(0.047f, i + 1),
                     disc(0.035f, i + 1), disc(0.035f, i));
        }
        return PistolMeshes{uploadMesh(housing), uploadMesh(socket), uploadMesh(ring)};
    }();
    drawMesh(meshes.housing, model, shell);
    drawMesh(cubeMesh, model * TRS({0, -0.045f, -0.097f}, {0.112f, 0.060f, 0.26f}), M_DARK);
    drawMesh(cubeMesh, model * TRS({0, 0.013f, -0.300f}, {0.080f, 0.072f, 0.061f}), M_DARK);
    drawMesh(cubeMesh, model * TRS({0, 0.013f, -0.331f}, {0.056f, 0.049f, 0.021f}), shell);
    drawMesh(cubeMesh, model * TRS({0, 0.013f, -0.343f}, {0.032f, 0.028f, 0.008f}), M_DARK);

    const auto rail = [&](glm::vec3 a, glm::vec3 b, float thickness) {
        const glm::vec3 direction = b - a;
        const glm::mat4 part = glm::translate(model, (a + b) * 0.5f) * orientTo(glm::normalize(direction));
        drawMesh(cubeMesh, glm::scale(part, {0.090f, thickness, glm::length(direction) + 0.014f}), M_DARK);
    };
    const glm::vec3 front(0, -0.046f, -0.020f), heel(0, -0.178f, 0.067f),
        tail(0, -0.168f, 0.178f), rear(0, -0.026f, 0.130f);
    rail(front, heel, 0.033f);
    rail(heel, tail, 0.037f);
    rail(tail, rear, 0.045f);
    drawMesh(cubeMesh, model * TRS({0, -0.105f, 0.166f}, {0.104f, 0.084f, 0.060f}), M_DARK);

    for (const float side : {-1.0f, 1.0f}) {
        glm::mat4 core = glm::translate(model, glm::vec3(side * 0.065f, -0.007f, -0.091f));
        if (side < 0.0f) core = glm::rotate(core, PI, glm::vec3(0, 1, 0));
        drawMesh(meshes.socket, core, M_DARK);
        drawMesh(meshes.ring, glm::translate(core, glm::vec3(0.003f, 0, 0)), pulse);
        drawMesh(cubeMesh, model * TRS({side * 0.062f, 0.054f, -0.193f}, {0.007f, 0.009f, 0.091f}), pulse);
        for (int vent = 0; vent < 3; ++vent) {
            glm::mat4 slot = glm::translate(model, glm::vec3(side * 0.062f, 0.044f, -0.008f + 0.022f * vent));
            slot = glm::rotate(slot, 0.39f, glm::vec3(1, 0, 0));
            drawMesh(cubeMesh, slot * TRS({}, {0.007f, 0.031f, 0.006f}), M_DARK);
        }
        drawMesh(cubeMesh, model * TRS({side * 0.063f, 0.014f, 0.114f}, {0.008f, 0.025f, 0.035f}), amber);
    }
    if (flash > 0.055f)
        drawMesh(cubeMesh, model * TRS({0, 0.013f, -0.409f}, {0.052f, 0.052f, 0.12f}), pulse);
}

// 처음 그릴 때 한 번 읽는다 (pinned: 방을 옮겨도 내리지 않는다). 하나라도 없으면 상자 모양으로 그린다
bool handModels(const Model* (&parts)[2][HAND_PARTS]) {
    static const Model* loaded[2][HAND_PARTS] = {};
    static int state = 0;   // 0 아직, 1 다 읽음, 2 실패
    if (state == 0) {
        state = 1;
        for (int side = 0; side < 2; ++side)
            for (int part = 0; part < HAND_PARTS; ++part) {
                const std::string name = std::string("tracer_") + (side ? "r_" : "l_") + HAND_PART_NAME[part];
                loaded[side][part] = loadModel(HAND_DIR, name, true);
                if (!loaded[side][part]) state = 2;
            }
    }
    std::copy(&loaded[0][0], &loaded[0][0] + 2 * HAND_PARTS, &parts[0][0]);
    return state == 1;
}

// 원작 모델 손 하나: 손목을 축으로 반동(총구가 들림)·재장전(총구를 내리고 안쪽으로 눕힘)·던지기(오른손을 앞으로)
void drawModelHand(const glm::mat4& invView, const Model* const (&part)[HAND_PARTS], int gun, float bx, float by) {
    const float side = gun == 0 ? -1.0f : 1.0f;
    const glm::vec3 wrist(side * WRIST.x, WRIST.y, WRIST.z), muzzle(side * MUZZLE.x, MUZZLE.y, MUZZLE.z);
    const float reload = reloadWait > 0.0f ? sinf(PI * reloadWait / RELOAD_TIME) : 0.0f;
    const float rewind = recallMotion > 0.0f ? sinf(PI * recallMotion / 0.30f) : 0.0f;
    const float recoil = kick[gun] / 0.095f;     // 쏜 순간 1 → 0
    glm::vec3 offset(bx, -by - 0.12f * reload - 0.08f * rewind, 0.045f * recoil);
    float pitch = 0.22f * recoil - 0.85f * reload - 0.25f * rewind;
    float roll = side * 0.9f * reload;
    if (gun == 1 && throwMotion > 0.0f) {
        const float reach = sinf((1.0f - throwMotion / THROW_MOTION) * PI);
        offset += glm::vec3(-0.07f, 0.10f, -0.18f) * reach;
        pitch -= 0.55f * reach;
        roll += 0.35f * reach;
    }
    glm::mat4 hand = glm::translate(invView, offset + wrist);
    hand = glm::rotate(hand, pitch, glm::vec3(1, 0, 0));
    hand = glm::rotate(hand, roll, glm::vec3(0, 0, 1));
    hand = glm::translate(hand, -wrist);

    const Material skin = modelMaterial();
    Material glow = modelMaterial(pulse.color);
    glow.emissive = 0.9f + 2.5f * recoil * recoil;     // 쏠 때 청록 띠가 번쩍
    for (int p : { ARM, GUN, LENS, TRIM }) drawModel(part[p], hand, skin);
    for (int p : { GUN_GLOW, TRIM_GLOW }) drawModel(part[p], hand, glow);
    if (gun == 1 && throwMotion > 0.5f * THROW_MOTION && bombModel(false)) {     // 던지기 전반: 손등 위에 폭탄
        glm::mat4 held = glm::translate(hand, wrist + glm::vec3(-0.035f, 0.075f, -0.05f));
        held = glm::rotate(held, 0.4f * PI, glm::vec3(1, 0, 0));
        drawRealBomb(glm::scale(held, glm::vec3(0.45f)), 0.0f);
    }
    if (kick[gun] > 0.055f) {        // 총구 불꽃: 짧은 청록 섬광 두 겹
        Material flash = pulse;
        flash.emissive = 4.0f;
        const glm::mat4 tip = glm::translate(hand, muzzle + glm::vec3(0.0f, 0.0f, -0.035f));
        drawMesh(cubeMesh, glm::rotate(tip, frand(0.0f, PI), glm::vec3(0, 0, 1)) * TRS({}, {0.075f, 0.018f, 0.06f}), flash);
        drawMesh(cubeMesh, tip * TRS({}, glm::vec3(0.03f)), flash);
    }
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const Model* parts[2][HAND_PARTS];
    if (handModels(parts)) {
        for (int gun = 0; gun < 2; ++gun) drawModelHand(invView, parts[gun], gun, bx, by);
        return;
    }
    const float reloadDip = reloadWait > 0.0f ? 0.25f * sinf(PI * reloadWait / RELOAD_TIME) : 0.0f;
    const float rewindDip = recallMotion > 0.0f ? 0.10f * sinf(PI * recallMotion / 0.30f) : 0.0f;
    for (int gun = 0; gun < 2; ++gun) {
        const float side = gun == 0 ? -1.0f : 1.0f;
        if (gun == 1 && throwMotion > 0.0f) {
            const float phase = 1.0f - throwMotion / THROW_MOTION;
            const float reach = sinf(phase * PI);
            glm::mat4 hand = glm::translate(invView, glm::vec3(0.27f - 0.09f * reach + bx,
                -0.34f + 0.23f * reach - by, -0.46f - 0.28f * reach));
            hand = glm::rotate(hand, -0.52f + 0.77f * reach, glm::vec3(0, 0, 1));
            drawMesh(cubeMesh, hand * TRS({0, -0.075f, 0.10f}, {0.095f, 0.17f, 0.155f}), M_DARK);
            for (int finger = 0; finger < 4; ++finger)
                drawMesh(cubeMesh, hand * TRS({(finger - 1.5f) * 0.024f, 0.040f, -0.018f},
                    {0.019f, 0.079f, 0.029f}), shell);
            continue;
        }
        glm::mat4 model = glm::translate(invView, glm::vec3(side * 0.25f + bx, -0.26f - by - reloadDip - rewindDip,
            -0.64f + kick[gun] * 0.58f));
        model = glm::rotate(model, side * 0.14f, glm::vec3(0, 1, 0));
        model = glm::rotate(model, kick[gun] * 1.5f - reloadDip, glm::vec3(1, 0, 0));
        drawPistol(model, kick[gun]);
    }
}

void drawScreenFx(Batch2D& batch, int width, int height);

void drawHud(Batch2D& batch, int width, int height) {
    drawScreenFx(batch, width, height);
    const float scale = height / 360.0f;
    const auto print = [&](const std::string& text, int y, const glm::vec4& color) {
        drawText(batch, width - textWidth(text, scale) - 12.0f * scale, y * scale, scale, text, color);
    };
    const float blinkWait = std::max(0.0f, blinkReadyAt - globalTime);
    const float recallWait = std::max(0.0f, recallReadyAt - globalTime);
    print(reloadWait > 0.0f ? "RELOADING" : "AMMO " + std::to_string(ammo) + "/40", 16, glm::vec4(pulse.color, 1));
    print(cooldownLabel("[RMB/SHIFT] BLINK", blinkWait), 30, glm::vec4(0.9f));
    print(recalling ? "[E] REWINDING" : recallWait > 0.0f ? cooldownLabel("[E] RECALL", recallWait) :
        (historyUsable() ? "[E] RECALL" : "[E] RECORDING"), 44, glm::vec4(0.9f));
    const float bombWait = bombReadyAt - globalTime;
    print(cooldownLabel("[Q] PULSE BOMB", bombWait), 58, glm::vec4(0.9f));
}

// 되감는 동안은 맞지 않는다
bool shielded(glm::vec3, Bullet*) { return recalling; }

// 화면 연출 (원작은 화면 셰이더라 뽑을 에셋이 없다 → 코드). 월드 쪽 잔상·궤적은 drawEffects.
// 점멸: 짧은 청록 번쩍임 + 가장자리에서 가운데로 몰리는 빛 줄기 + 시야 넓힘(blink)
// 역행: 파란 색조 + 가장자리 어둡게 + 위로 흐르는 되감기 띠(가로로 어긋남) + 거꾸로 도는 시계 바늘
void drawScreenFx(Batch2D& batch, int width, int height) {
    const float w = (float)width, h = (float)height;
    const glm::vec2 mid(w * 0.5f, h * 0.5f);
    const auto edges = [&](float thick, glm::vec4 c) {
        for (int i = 0; i < 4; ++i) {
            const float k = thick * (1.0f - i / 4.0f);
            glm::vec4 band = c;
            band.a *= 0.35f;
            batch.rect(0, 0, w, k * h, band);
            batch.rect(0, h - k * h, w, k * h, band);
            batch.rect(0, 0, k * w, h, band);
            batch.rect(w - k * w, 0, k * w, h, band);
        }
    };
    if (blinkFx > 0.0f) {
        const float f = blinkFx / BLINK_FX;            // 1 → 0
        batch.rect(0, 0, w, h, glm::vec4(pulse.color, 0.16f * f * f));
        edges(0.08f * f, glm::vec4(pulse.color, f));
        uint32_t rng = 0x9E3779B9u ^ (uint32_t)(blinkReadyAt * 997.0f);
        const float reach = 0.35f + 0.45f * (1.0f - f);   // 줄기가 가운데 쪽으로 빨려 들어간다
        for (int i = 0; i < 28; ++i) {
            const float angle = fxRand(rng) * 2.0f * PI;
            const glm::vec2 dir(cosf(angle), sinf(angle));
            const float outer = glm::length(glm::vec2(w, h)) * 0.55f;
            const float inner = outer * (1.0f - reach * (0.6f + 0.4f * fxRand(rng)));
            const glm::vec2 across(-dir.y, dir.x);
            const float thick = (1.5f + 3.5f * fxRand(rng)) * h / 720.0f;
            const glm::vec4 c(glm::mix(pulse.color, glm::vec3(1.0f), 0.4f * fxRand(rng)), 0.55f * f);
            batch.tri(mid + dir * outer + across * thick, mid + dir * outer - across * thick, mid + dir * inner, c);
        }
    }
    if (recalling) {
        const float u = std::min(1.0f, recallT / RECALL_TIME);
        const float a = sinf(PI * std::min(1.0f, u * 1.4f));
        batch.rect(0, 0, w, h, glm::vec4(0.10f, 0.35f, 0.85f, 0.26f * a));
        edges(0.16f, glm::vec4(0.02f, 0.06f, 0.20f, a));
        for (int i = 0; i < 7; ++i) {                  // 되감기 띠: 위로 흐르며 옆으로 어긋난 밝은 줄
            const float y = fmodf(i / 7.0f + recallT * 1.7f, 1.0f);
            const float yy = h * (1.0f - y);
            const float shift = w * 0.03f * sinf(recallT * 23.0f + i * 1.7f);
            const float bandH = h * (0.008f + 0.012f * (i % 3));
            batch.rect(shift, yy, w, bandH, glm::vec4(0.55f, 0.80f, 1.0f, 0.10f * a));
            batch.rect(shift - w * 0.02f, yy + bandH, w, bandH * 0.5f, glm::vec4(0.05f, 0.10f, 0.30f, 0.12f * a));
        }
        const float radius = h * 0.11f;                // 시계: 눈금 12개 + 거꾸로 도는 바늘 (화면 가운데, 옅게)
        for (int i = 0; i < 12; ++i) {
            const float t = i * PI / 6.0f;
            const glm::vec2 p = mid + glm::vec2(sinf(t), -cosf(t)) * radius;
            const float s2 = h * (i % 3 == 0 ? 0.006f : 0.0035f);
            batch.rect(p.x - s2, p.y - s2, 2 * s2, 2 * s2, glm::vec4(0.7f, 0.9f, 1.0f, 0.35f * a));
        }
        const float hand = -u * 2.0f * PI * 1.5f;      // 1.5 바퀴 거꾸로
        const glm::vec2 dir(sinf(hand), -cosf(hand)), across(-dir.y, dir.x);
        batch.tri(mid + across * (h * 0.004f), mid - across * (h * 0.004f), mid + dir * radius * 0.92f, glm::vec4(0.8f, 0.95f, 1.0f, 0.45f * a));
    }
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 2;
    ability.name = "TRACER";
    ability.help = "HOLD LMB PISTOLS   RMB / SHIFT BLINK\nQ PULSE BOMB   E RECALL   Z REVERT";
    ability.lmb = fire;
    ability.rmb = blink;
    ability.shift = blink;
    ability.q = throwBomb;
    ability.e = recall;
    ability.update = tick;
    ability.equip = equip;
    ability.unequip = clearRoom;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawEffects = drawEffects;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    ability.onHit = shielded;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace
