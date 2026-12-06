// 능력 9 포 (쿵푸팬더). 에셋 (ABILITIES.md "능력 9 포"): 주먹 팔 assets/characters/po/fist (Meshy 이미지→3D, 하나를 좌우 뒤집어 쓴다),
// 소리 assets/sounds/po/ (Unity AI ElevenLabs SFX, tools/po_sounds.py). 용 기운은 모델 없이 발광 셰이더 (GLOW_*)
#include "cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

namespace {
constexpr float ROLL_DURATION = 0.96f;
constexpr float BUMP_DURATION = 0.858f;
constexpr float PUNCH_TIME = 0.24f;    // 주먹 한 번 (뻗기 28% → 거두기)
constexpr float STRIKE_DELAY = 0.06f;  // 누르고 주먹이 다 뻗는 순간에 맞힌다 (소리·섬광이 동작과 맞게)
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
// 맞은 자리 섬광 (주먹·3타·배치기). 나이는 tick 에서, 그리기는 drawEffects
enum class BurstKind { Punch, Finisher, Bump };
struct Burst { glm::vec3 pos, dir; float age; BurstKind kind; };
std::vector<Burst> bursts;
constexpr float BURST_TIME = 0.32f;
float bumpWaveT = 0.0f;            // 배치기 앞 공기 충격파 (남은 시간)
glm::vec3 bumpOrigin{}, bumpDir{};
constexpr float BUMP_WAVE_TIME = 0.42f;
bool rollGuard = false;

glm::vec2 flatForward() { return {sinf(player.yaw), -cosf(player.yaw)}; }

glm::vec3 center(const Enemy& e) {
    return e.pos + glm::vec3(0.0f, (e.drone ? DRONE_Y : ENEMY_H * 0.5f), 0.0f);
}

void hit(Enemy& e, float damage, glm::vec3 dir, float push) {
    damageEnemy(e, damage, dir);
    if (!e.alive || e.drone || push <= 0.0f) return;
    const glm::vec3 end = e.pos + dir * specialPush(push);
    const glm::vec3 offset(0.0f, ENEMY_H * 0.5f, 0.0f);
    const float ground = groundHeightAt(end, ENEMY_R * 0.7f);
    if (std::abs(ground - e.pos.y) < 0.5f && spotIsFree(end, ENEMY_R) &&
        !segmentBlocked(e.pos + offset, end + offset)) {
        e.pos.x = end.x;
        e.pos.z = end.z;
    }
}

float strikeAt = -1.0f;   // 주먹이 닿을 시각 (tick 에서 판정)
float shakeT = 0.0f, shakeSize = 0.0f;   // 맞힌 순간 화면 떨림

// 평타 타격 입자 (언리얼 나이아가라처럼 층을 쌓는다): 0 뜨거운 불티 (속도 방향으로 늘인 획, 중력),
// 1 먹 연기 (보통 섞기, 부풀며 옅어짐), 2 흙먼지 (누런 연기, 땅에 깔림), 3 돌 부스러기 (보통 섞기, 늘인 획, 중력). 그리기는 drawEffects
struct Fx { glm::vec3 pos, vel; float age, life, size; int kind; };
std::vector<Fx> fx;
// 맞힌 자리 순간 빛 (점광원, 방의 localLights 에 잠깐 넣었다 뺀다)
struct Flash { glm::vec3 pos; float t; };
std::vector<Flash> flashes;
LightSrc flashLight(const Flash& f) {
    const float k = f.t / 0.14f;
    return {glm::vec3(glm::inverse(roomToWorld()) * glm::vec4(f.pos, 1.0f)), glm::vec3(1.0f, 0.7f, 0.35f) * 7.0f * k * k, 7.0f};
}
void removeFlashLights() {
    for (const auto& f : flashes) {
        const LightSrc l = flashLight(f);
        localLights.erase(std::remove_if(localLights.begin(), localLights.end(), [&](const LightSrc& o) {
            return o.pos == l.pos && o.col == l.col && o.range == l.range; }), localLights.end());
    }
}

// 발밑 흙먼지 고리: 바닥을 따라 바깥으로 퍼지는 먼지 + 튀어 오르는 돌 부스러기. dir 쪽으로 더 많이 (0 이면 사방)
void dustBurst(glm::vec3 at, glm::vec3 dir, int puffs, int debris, float speed) {
    for (int i = 0; i < puffs; ++i) {
        const float a = frand(0.0f, 2.0f * PI);
        const glm::vec3 d = glm::normalize(glm::vec3(cosf(a), 0, sinf(a)) + dir * 0.8f + glm::vec3(0, 0.001f, 0));
        fx.push_back({at + d * 0.3f + glm::vec3(0, 0.12f, 0), d * speed * frand(0.6f, 1.2f) + glm::vec3(0, frand(0.2f, 0.8f), 0),
                      0.0f, frand(0.5f, 0.9f), frand(0.25f, 0.45f), 2});
    }
    for (int i = 0; i < debris; ++i) {
        const float a = frand(0.0f, 2.0f * PI);
        const glm::vec3 d = glm::normalize(glm::vec3(cosf(a), frand(1.2f, 2.5f), sinf(a)) + dir);
        fx.push_back({at + glm::vec3(0, 0.05f, 0), d * frand(3.0f, 7.0f), 0.0f, frand(0.35f, 0.6f), frand(0.8f, 1.4f), 3});
    }
}

void impactFx(glm::vec3 at, glm::vec3 dir, bool big) {
    const glm::vec3 toEye = glm::normalize(eyePosition() - at);
    for (int i = 0; i < (big ? 26 : 14); ++i) {    // 불티: 맞은 면에서 튕겨 나오듯 (주먹 방향 + 카메라 쪽 + 사방)
        glm::vec3 d = glm::normalize(dir * 0.8f + toEye * 0.5f + glm::vec3(frand(-1, 1), frand(-0.6f, 1.2f), frand(-1, 1)));
        fx.push_back({at, d * frand(5.0f, big ? 15.0f : 11.0f), 0.0f, frand(0.18f, 0.42f), frand(0.8f, 1.3f), 0});
    }
    for (int i = 0; i < (big ? 6 : 4); ++i)          // 먹 연기
        fx.push_back({at + glm::vec3(frand(-0.15f, 0.15f), frand(-0.1f, 0.15f), frand(-0.15f, 0.15f)) + toEye * 0.3f,
                      glm::vec3(frand(-0.6f, 0.6f), frand(0.3f, 0.9f), frand(-0.6f, 0.6f)) + dir * 0.8f, 0.0f, frand(0.45f, 0.75f),
                      big ? 0.55f : 0.35f, 1});
    flashes.push_back({at + toEye * 0.4f, 0.14f});
}

void punch() {
    if (rush != Rush::None || globalTime < punchReady) return;
    combo = globalTime - punchReady < COMBO_WINDOW ? combo % 3 + 1 : 1;
    punchT = PUNCH_TIME;
    punchReady = globalTime + (combo == 3 ? 0.40f : 0.26f);
    strikeAt = globalTime + STRIKE_DELAY;
    playSound("po/whoosh", 0.8f, combo == 3 ? 0.8f : frand(0.95f, 1.12f));
}

// 주먹이 다 뻗은 순간: 가까운 적 하나 (3타는 앞 부채꼴 전부)
void strike() {
    const glm::vec3 start = eyePosition(), direction = forwardDir();
    const bool finisher = combo == 3;
    Enemy* closest = nullptr;
    float nearest = 1e8f;
    bool any = false;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = center(enemy), delta = target - start;
        const float distance = glm::length(delta);
        if (distance > 3.2f || glm::dot(delta, direction) < distance * 0.65f ||
            segmentBlocked(start, target)) continue;
        if (finisher) {
            const glm::vec2 f = flatForward();
            hit(enemy, 0.9f, {f.x, 0.0f, f.y}, 1.8f);
            bursts.push_back({target, direction, 0.0f, BurstKind::Finisher});
            impactFx(target, direction, true);
            any = true;
        } else if (distance < nearest) {
            nearest = distance;
            closest = &enemy;
        }
    }
    if (closest) {
        damageEnemy(*closest, 0.55f, direction);
        bursts.push_back({center(*closest), direction, 0.0f, BurstKind::Punch});
        impactFx(center(*closest), direction, false);
        any = true;
    }
    // 3타는 허공에 쳐도 앞으로 기공 파동
    if (finisher) {
        bursts.push_back({start + direction * 1.4f - glm::vec3(0, 0.15f, 0), direction, 0.0f, BurstKind::Finisher});
        playSound("po/hit", 0.8f, 0.75f);
    }
    if (any) {
        shakeT = 0.12f;
        shakeSize = finisher ? 0.022f : 0.012f;
    }
    if (any) playSound("po/smack", finisher ? 1.0f : 0.8f, finisher ? 0.8f : frand(0.95f, 1.1f));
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
    bumpReady = globalTime + specialCooldown(2.0f);
    beginRush(Rush::Bump, BUMP_DURATION);
    playSound("po/bounce", 0.9f);
    playSound("po/whoosh", 0.6f, 0.7f);
    bumpWaveT = BUMP_WAVE_TIME;
    bumpOrigin = player.pos;
    bumpDir = glm::vec3(rushDir.x, 0.0f, rushDir.y);
    dustBurst(player.pos, bumpDir * 0.6f, 14, 10, 4.5f);
    flashes.push_back({player.pos + glm::vec3(0, 0.8f, 0) + bumpDir * 0.9f, 0.14f});
    shakeT = 0.12f;
    shakeSize = 0.016f;
}

// 포 한국어 더빙 대사 (tools/po_sounds.py 의 DUB). 앞 대사가 끝나기 전엔 겹쳐 틀지 않는다
float voiceUntil = 0.0f;
void say(const char* name, float length, float volume = 1.0f) {
    if (globalTime < voiceUntil) return;
    voiceUntil = globalTime + length;
    playSound(name, volume);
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
    fingerReady = globalTime + specialCooldown(12.0f);
    waveCenter = center(*target);
    waveT = WAVE_DURATION;
    damageEnemy(*target, 4.0f, direction);
    for (auto& enemy : enemies) {
        if (&enemy == target || !enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 point = center(enemy), offset = point - waveCenter;
        const float distance = glm::length(offset);
        if (distance > specialRadius(WAVE_RADIUS) || segmentBlocked(waveCenter, point)) continue;
        const glm::vec2 horizontal(offset.x, offset.z);
        const glm::vec2 shove = glm::length(horizontal) > 0.001f ? glm::normalize(horizontal) : flatForward();
        hit(enemy, 1.5f, {shove.x, 0.0f, shove.y}, 2.5f);
    }
    spawnSparks(waveCenter, gold.color, 40, 8.0f);
    playSound("po/finger");
    say("po/v_fat", 2.4f);
    playSoundAt("po/q_impact", waveCenter, 1.0f);
    playSoundAt("po/boom", waveCenter, 0.6f, 0.8f);
    playSoundAt("po/q_coil", waveCenter, 0.9f);
}

void innerPeace() {
    if (rush != Rush::None || globalTime < peaceReady) return;
    peaceReady = globalTime + specialCooldown(8.0f);
    peaceT = PEACE_DURATION;
    spawnSparks(player.pos + glm::vec3(0, 0.8f, 0), gold.color, 12, 1.6f);
    playSound("po/gong", 0.45f, 1.25f);
    say("po/v_peace", 3.1f);
}

void roll() {
    if (rush != Rush::None || !player.onGround || globalTime < rollReady) return;
    rollReady = globalTime + specialCooldown(4.0f);
    beginRush(Rush::Roll, ROLL_DURATION);
    rollGuard = true;
    const glm::vec2 forward = flatForward(), right(-forward.y, forward.x);
    glm::vec2 wish(0.0f);
    if (glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS) wish += forward;
    if (glfwGetKey(gWindow, GLFW_KEY_S) == GLFW_PRESS) wish -= forward;
    if (glfwGetKey(gWindow, GLFW_KEY_D) == GLFW_PRESS) wish += right;
    if (glfwGetKey(gWindow, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
    if (glm::length(wish) > 0.01f) rushDir = glm::normalize(wish);
    dustBurst(player.pos, -glm::vec3(rushDir.x, 0, rushDir.y) * 0.7f, 8, 5, 3.0f);
    playSound("po/tumble", 0.9f);
    playSound("po/whoosh", 0.5f, 0.6f);
}

glm::vec2 groundVelocity(float dt, glm::vec2, glm::vec2 adjusted) {
    if (rush == Rush::None || dt <= 0.0f) return adjusted;
    const float speed = specialTravel(rush == Rush::Roll ? 18.0625f : 9.0f);
    return rushDir * speed * std::min(1.0f, rushT / dt);
}

// 황금 용이 지나는 나선 경로 (t 0 머리 → 1 꼬리). 그리기·이펙트·소리가 같이 쓴다
glm::vec3 dragonCoil(float t, float progress) {
    // 과녁이 가까우면 똬리를 줄인다 (안 그러면 용이 플레이어까지 감아 화면을 덮는다)
    const float room = glm::clamp((glm::distance(eyePosition(), waveCenter) - 0.6f) / 2.6f, 0.4f, 1.0f);
    const float a = progress * 4.2f - t * 6.6f;
    const float radius = room * (1.1f + 1.3f * sinf(t * PI)) + 0.12f * sinf(t * 17.0f + globalTime * 5.0f);
    return waveCenter + glm::vec3(cosf(a) * radius, -0.6f + progress * 0.9f + room * (1.0f - t) * 2.2f + 0.18f * sinf(t * 11.0f + globalTime * 3.0f),
        sinf(a) * radius);
}

// 용이 있는 동안 매 프레임: 몸을 따라 금가루, 0.3 쯤 포효하며 입에서 불꽃, 끝무렵 몸 전체가 금가루로 흩어진다
void dragonTick(float before) {
    if (waveT <= 0.0f) return;
    const float progress = 1.0f - waveT / WAVE_DURATION, reveal = glm::smoothstep(0.0f, 0.3f, progress);
    const glm::vec3 ember(1.0f, 0.45f, 0.08f);
    for (int k = 0; k < 2; ++k) spawnSparks(dragonCoil(frand(0.0f, reveal), progress), gold.color, 1, 1.4f);
    if (progress > 0.7f)
        for (int k = 0; k < 4; ++k) spawnSparks(dragonCoil(frand(0.0f, 1.0f), progress), gold.color, 1, 2.2f);
    if (before < 0.75f && progress >= 0.75f) {
        playSoundAt("po/q_finale", waveCenter, 1.0f);
        playSoundAt("po/gong", waveCenter, 0.55f, 0.9f);
    }
    if (before < 0.3f && progress >= 0.3f) {
        const glm::vec3 head = dragonCoil(0.0f, progress);
        const glm::vec3 jaw = glm::normalize(head - dragonCoil(0.02f, progress));
        playSoundAt("po/roar", head, 1.0f, 1.0f);
        for (int k = 0; k < 6; ++k) spawnSparks(head + jaw * (0.3f + 0.25f * k), k % 2 ? ember : gold.color, 6, 3.5f);
    }
}

void stopRush() {
    rush = Rush::None;
    rollGuard = false;
    rushT = 0.0f;
}

// 맞음·죽음 소리: 게임 공용 상태를 본다 (hurtPlayer 가 hurtT 를 1 로 올린다, 능력 3 과 같은 방식)
bool wasDead = false;
float lastHurtT = 0.0f, killReady = 0.0f;
int lastKills = -1;
void painVoice() {
    if (player.dead && !wasDead) { voiceUntil = 0.0f; say("po/death", 1.85f); }
    else if (!player.dead && player.hurtT > lastHurtT + 0.5f) say(frand(0.0f, 1.0f) < 0.5f ? "po/hurt" : "po/hurt2", 0.9f);
    else if (!player.dead && lastKills >= 0 && ::kills > lastKills && globalTime >= killReady && frand(0.0f, 1.0f) < 0.4f) {
        // 처치 대사: 더빙 타이렁 마무리 장면 "너 뭐 좀 아는구나" / "배우긴? 혼자 독학했어?" / "뿅!"
        static const struct { const char* name; float len; } lines[] = {{"po/v_kill1", 1.4f}, {"po/v_kill2", 2.5f}, {"po/v_kill3", 0.7f}};
        const auto& l = lines[std::min(2, (int)frand(0.0f, 3.0f))];
        say(l.name, l.len);
        killReady = globalTime + 3.0f;
    }
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    lastKills = ::kills;
}

void tick(float dt) {
    painVoice();
    if (strikeAt >= 0.0f && globalTime >= strikeAt) {
        strikeAt = -1.0f;
        strike();
    }
    punchT = std::max(0.0f, punchT - dt);
    shakeT = std::max(0.0f, shakeT - dt);
    for (auto& p : fx) {
        p.age += dt;
        p.pos += p.vel * dt;
        if (p.kind == 0 || p.kind == 3) p.vel += glm::vec3(0, -14.0f, 0) * dt, p.vel *= 1.0f - 2.5f * dt;
        else p.vel *= 1.0f - 3.0f * dt;
    }
    fx.erase(std::remove_if(fx.begin(), fx.end(), [](const Fx& p) { return p.age > p.life; }), fx.end());
    removeFlashLights();
    for (auto& f : flashes) f.t -= dt;
    flashes.erase(std::remove_if(flashes.begin(), flashes.end(), [](const Flash& f) { return f.t <= 0.0f; }), flashes.end());
    for (const auto& f : flashes) localLights.push_back(flashLight(f));
    peaceT = std::max(0.0f, peaceT - dt);
    const float before = waveT > 0.0f ? 1.0f - waveT / WAVE_DURATION : 1.0f;
    waveT = std::max(0.0f, waveT - dt);
    dragonTick(before);
    for (auto& b : bursts) b.age += dt;
    bursts.erase(std::remove_if(bursts.begin(), bursts.end(), [](const Burst& b) { return b.age > BURST_TIME; }), bursts.end());
    bumpWaveT = std::max(0.0f, bumpWaveT - dt);
    // 배치기·구르기: 발밑 흙먼지
    if (rush != Rush::None && player.onGround && frand(0.0f, 1.0f) < 60.0f * dt) {
        const glm::vec3 back = -glm::vec3(rushDir.x, 0, rushDir.y);
        fx.push_back({player.pos + back * 0.4f + glm::vec3(frand(-0.35f, 0.35f), 0.15f, frand(-0.35f, 0.35f)),
                      back * frand(0.5f, 1.5f) + glm::vec3(frand(-0.5f, 0.5f), frand(0.3f, 0.9f), frand(-0.5f, 0.5f)),
                      0.0f, frand(0.5f, 0.8f), rush == Rush::Roll ? 0.3f : 0.22f, 2});
        if (frand(0.0f, 1.0f) < 0.3f)
            fx.push_back({player.pos + glm::vec3(0, 0.05f, 0), glm::normalize(back + glm::vec3(frand(-0.6f, 0.6f), frand(1.0f, 2.0f), frand(-0.6f, 0.6f))) * frand(2.0f, 4.0f),
                          0.0f, 0.4f, 0.8f, 3});
    }
    // 내면의 평화: 몸 둘레에서 떠오르는 금빛 티끌
    if (peaceT > 0.0f && frand(0.0f, 1.0f) < 0.5f) {
        const float a = frand(0.0f, 2.0f * PI);
        spawnSparks(player.pos + glm::vec3(cosf(a) * 0.9f, 0.1f, sinf(a) * 0.9f), gold.color, 1, 0.6f);
    }
    if (rush == Rush::None) return;
    const glm::vec3 from = previousPos, to = player.pos;
    previousPos = to;
    const glm::vec3 body(0.0f, 0.65f, 0.0f);
    const glm::vec3 direction(rushDir.x, 0.0f, rushDir.y);
    if (glm::distance(from, to) < 2.0f + specialTravel(18.0625f) * dt) {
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
            hit(enemy, rush == Rush::Roll ? 0.5f : 0.875f, shoveDir, rush == Rush::Roll ? 1.7f : 2.72f);
            playSoundAt("po/smack", enemy.pos, 0.9f, rush == Rush::Roll ? 1.05f : 0.75f);
            if (rush == Rush::Bump) playSoundAt("po/bump", enemy.pos, 0.8f, 0.9f);
            bursts.push_back({center(enemy), shoveDir, 0.0f, rush == Rush::Roll ? BurstKind::Punch : BurstKind::Bump});
            impactFx(center(enemy), shoveDir, rush == Rush::Bump);
            shakeT = 0.12f;
            shakeSize = rush == Rush::Bump ? 0.022f : 0.012f;
        }
    }
    rushT -= dt;
    if (rushT <= 0.0f || !player.onGround) {
        if (rush == Rush::Roll && player.onGround) dustBurst(player.pos, glm::vec3(rushDir.x, 0, rushDir.y) * 0.5f, 8, 3, 2.5f);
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
    peaceT = waveT = bumpWaveT = 0.0f;
    punchT = 0.0f;
    strikeAt = -1.0f;
    bursts.clear();
    removeFlashLights();
    flashes.clear();
    fx.clear();
    combo = 0;
}

void equip() {
    for (const char* name : {"po/swing", "po/hit", "po/bump", "po/gong", "po/finger", "po/roll", "po/roar", "po/swirl", "po/boom", "po/hurt", "po/hurt2", "po/death",
                             "po/v_dragon", "po/v_fat", "po/v_peace",
                             "po/q_impact", "po/q_coil", "po/q_finale", "po/whoosh", "po/smack", "po/bounce", "po/tumble"})
        preloadSound(name);
    voiceUntil = 0.0f;
    say("po/v_dragon", 2.6f);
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

// 주먹 뻗기 곡선 (0 자세 → 1 다 뻗음): 앞 28% 에 확 뻗고 나머지에 천천히 거둔다
float punchExtend() {
    if (punchT <= 0.0f) return 0.0f;
    const float s = 1.0f - punchT / PUNCH_TIME;
    if (s < 0.28f) { const float t = s / 0.28f; return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
    return 1.0f - glm::smoothstep(0.28f, 1.0f, s);
}
// 배치기 곡선: 처음 30% 에 배를 내밀고 나머지에 돌아온다
float bumpCurve() {
    if (rush != Rush::Bump) return 0.0f;
    const float s = 1.0f - rushT / BUMP_DURATION;
    return s < 0.3f ? glm::smoothstep(0.0f, 0.3f, s) : 1.0f - glm::smoothstep(0.3f, 1.0f, s);
}
// 구르기 진행 0..1
float rollProgress() { return rush == Rush::Roll ? 1.0f - rushT / ROLL_DURATION : 0.0f; }

// 화면 연출: 배치기는 앞으로 쏠림, 주먹은 살짝 반동 + 맞히면 떨림 (구르기는 화면을 돌리지 않는다)
float cameraPitchOffset() {
    // 맞힌 순간 화면이 짧게 떨린다 (shakeT 0.12 → 0)
    const float shake = shakeT > 0.0f ? shakeSize * (shakeT / 0.12f) * sinf(shakeT * 110.0f) : 0.0f;
    return -0.10f * bumpCurve() + 0.02f * punchExtend() + shake;
}
// 시야각 펀치: 주먹은 살짝 당겨 들어가고 (3타는 더), 배치기는 확 넓어진다
float cameraFov() {
    const float kick = -(combo == 3 ? 7.0f : 3.5f) * punchExtend() + 16.0f * bumpCurve() + 8.0f * sinf(PI * rollProgress());
    return fabsf(kick) < 0.01f ? 0.0f : gfx.fov + player.camFov + kick;
}

void drawHand(const glm::mat4& invView, float bobX, float bobY) {
    const float prayer = glm::smoothstep(0.0f, 0.18f, PEACE_DURATION - peaceT) *
        glm::smoothstep(0.0f, 0.18f, peaceT);
    const float ext = punchExtend();
    const float rolling = rush == Rush::Roll ? glm::smoothstep(0.0f, 0.12f, rollProgress()) * (1.0f - glm::smoothstep(0.85f, 1.0f, rollProgress())) : 0.0f;
    const float bump = bumpCurve();
    const glm::mat4 view = invView * TRS({bobX * (1.0f - prayer), bobY * (1.0f - prayer), 0}, {1, 1, 1});
    // 털이 까맣게 뭉개지지 않게 조금 밝히고 윤기. 내면의 평화 동안은 금빛
    const Material furMat{glm::mix(glm::vec3(1.0f), glm::vec3(1.35f, 1.15f, 0.75f), prayer * 0.5f), 0.45f, 20.0f, prayer * 0.08f, PAT_MODEL};
    for (int hand = 0; hand < 2; ++hand) {
        const float side = hand == 0 ? -1.0f : 1.0f;
        const bool striking = combo == 3 || hand == combo - 1;
        const float punch = striking ? ext : 0.0f;
        const float chamber = striking ? 0.0f : ext;     // 안 치는 손은 허리로 당긴다
        // 쿵푸 자세: 주먹을 얼굴 아래 앞으로 들고, 치면 화면 가운데로 곧게 깊이 뻗는다 (3타는 두 주먹이 나란히)
        const glm::vec3 guard(side * 0.25f, -0.19f, -0.62f);
        const glm::vec3 jab(side * (combo == 3 ? 0.09f : 0.04f), -0.10f, -1.05f);
        glm::vec3 fist = glm::mix(guard, jab, punch) + glm::vec3(side * 0.04f, -0.07f, 0.14f) * chamber;
        glm::vec3 elbow = glm::mix(glm::vec3(side * 0.56f, -0.74f, -0.30f), glm::vec3(side * 0.30f, -0.36f, -0.62f), punch);
        // 배치기: 두 팔을 양옆 뒤로 활짝 젖힌다 (배를 내미는 자세)
        fist = glm::mix(fist, glm::vec3(side * 0.62f, -0.50f, -0.30f), bump);
        elbow = glm::mix(elbow, glm::vec3(side * 0.70f, -0.75f, 0.05f), bump);
        // 구르기: 두 주먹을 가슴 앞에 웅크려 붙인다
        fist = glm::mix(fist, glm::vec3(side * 0.13f, -0.28f, -0.40f), rolling);
        elbow = glm::mix(elbow, glm::vec3(side * 0.42f, -0.55f, -0.18f), rolling);
        fist = glm::mix(fist, glm::vec3(side * 0.075f, -0.22f, -0.58f), prayer);
        // 손가락 쪽: 평소 안쪽·뒤 (말아 쥔 손가락이 보인다), 칠 때 아래 (손등·주먹), 합장 때 서로 마주 본다
        glm::vec3 palm = glm::normalize(glm::mix(glm::vec3(-side * 0.7f, 0.1f, 1.0f), glm::vec3(-side * 0.6f, -1.0f, 0.0f), punch));
        palm = glm::normalize(glm::mix(palm, glm::vec3(-side * 0.2f, -0.3f, -1.0f), bump));
        palm = glm::normalize(glm::mix(palm, glm::vec3(-side * 0.5f, 0.0f, 1.0f), rolling));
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
const glm::vec3 GOLD_GLOW = glm::vec3(1.0f, 0.65f, 0.18f) * glm::vec3(1.0f, 0.8f, 0.45f);
const glm::vec3 AIR_GLOW(0.85f, 0.82f, 0.7f);      // 공기 충격파: 흰빛에 가까운 옅은 금

void energyStroke(glm::vec3 a, glm::vec3 b, float thickness, float strength, glm::vec3 color = GOLD_GLOW) {
    const glm::vec3 delta = b - a;
    const float length = glm::length(delta);
    if (length < 0.001f || strength <= 0.0f) return;
    const glm::mat4 base = glm::translate(glm::mat4(1), (a + b) * 0.5f) * orientTo(delta / length);
    glUniform3f(glow.color, color.r, color.g, color.b);
    for (int layer = 0; layer < 2; ++layer) {
        const float t = thickness * (layer == 0 ? 2.6f : 1.0f);
        const glm::mat4 model = base * glm::scale(glm::mat4(1), {t, t, length + t});
        glUniformMatrix4fv(glow.model, 1, GL_FALSE, &model[0][0]);
        glUniform2f(glow.p, strength * (layer == 0 ? 0.05f : 0.32f), layer == 0 ? 0.0f : 0.8f);
        glDrawArrays(GL_TRIANGLES, 0, ballMesh().count);
    }
}

// 황금 용 (Unity AI 로 만든 몸을 곧게 편 동양 용 모델, assets/characters/po/dragon. ABILITIES.md "능력 9 포").
// 모델은 +X 머리, +Y 등, 몸 축 길이 1. 정점 셰이더가 x 를 나선 경로의 매개변수로 바꿔 과녁을 감아 오르게 구부린다:
// 경로 점 DRAGON_PATH 개 (위치 P, 머리 쪽 T, 등 U) 를 CPU 에서 계산해 넘기고, 정점은 P + 옆·등 방향으로 단면만큼 띄운다
constexpr int DRAGON_PATH = 48;
const char* const DRAGON_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 10) in vec2 aUV;
uniform mat4 uVP;
uniform vec3 uP[48], uT[48], uU[48];
uniform float uCross;
out vec3 vN, vW;
out vec2 vUV;
out float vS;
void main() {
    float s = clamp(0.5 - aPos.x, 0.0, 1.0) * 47.0;          // 0 머리 → 47 꼬리
    int i = min(int(s), 46);
    float f = s - float(i);
    vec3 P = mix(uP[i], uP[i + 1], f);
    vec3 T = normalize(mix(uT[i], uT[i + 1], f));
    vec3 U = normalize(mix(uU[i], uU[i + 1], f));
    vec3 S = cross(T, U);
    // 머리 쪽 끝(경로 밖으로 나간 x)은 머리 방향으로 곧게 잇는다
    float over = max(aPos.x - 0.5, 0.0) + min(0.5 + aPos.x, 0.0);
    vec3 w = P + T * over * uCross + (U * aPos.y + S * aPos.z) * uCross;
    vW = w;
    vN = normalize(T * aNormal.x + U * aNormal.y + S * aNormal.z);
    vUV = aUV;
    vS = s / 47.0;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
const char* const DRAGON_FS = R"(#version 330 core
in vec3 vN, vW;
in vec2 vUV;
in float vS;
layout(location = 0) out vec4 frag;
uniform sampler2D uTex;
uniform vec3 uEye;
uniform float uTime, uReveal, uFade, uPass;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void main() {
    // 머리부터 나타나고(uReveal), 끝날 때 꼬리부터 금가루처럼 흩어진다 (uFade)
    float grain = hash(floor(vUV * 256.0));
    if (vS > uReveal || vS * 0.7 + grain * 0.3 > uFade) discard;
    vec3 n = normalize(vN), v = normalize(uEye - vW);
    float facing = abs(dot(n, v));
    float rim = pow(1.0 - facing, 2.5);
    float flow = pow(0.5 + 0.5 * sin(vS * 55.0 - uTime * 14.0), 6.0);   // 머리 → 꼬리로 흐르는 기운 띠
    if (uPass > 0.5) {
        // 겉빛: 조금 부풀린 껍질, 가장자리만 금빛으로 번진다 (더하기)
        float a = rim * (0.55 + 0.45 * flow);
        frag = vec4(vec3(1.0, 0.62, 0.16) * a * 0.5, 0.0);
        return;
    }
    vec3 gold = texture(uTex, vUV).rgb;
    gold = pow(gold, vec3(2.2)) * vec3(1.15, 0.95, 0.6);
    vec3 l = normalize(vec3(0.3, 1.0, 0.2));
    float spec = pow(max(dot(reflect(-l, n), v), 0.0), 24.0);
    vec3 col = gold * (0.25 + 0.8 * max(dot(n, l), 0.0)) + gold * 0.35         // 스스로 조금 빛나는 금
             + vec3(1.0, 0.85, 0.5) * spec * 0.8
             + vec3(1.0, 0.6, 0.2) * rim * 0.6
             + vec3(1.0, 0.8, 0.4) * flow * 0.25;
    frag = vec4(col, 1.0);
}
)";
struct DragonGl { GLuint prog = 0; GLint vp, p, t, u, cross, tex, eye, time, reveal, fade, pass; bool tried = false; } dragonGl;

const Model* dragonModel() {
    static const Model* model = loadModel("assets/characters/po/", "dragon", true);
    return model;
}

bool dragonReady() {
    if (dragonGl.tried) return dragonGl.prog != 0 && dragonModel();
    dragonGl.tried = true;
    dragonGl.prog = linkProgram(DRAGON_VS, DRAGON_FS, "po_dragon");
    if (!dragonGl.prog) return false;
    const auto u = [](const char* name) { return glGetUniformLocation(dragonGl.prog, name); };
    dragonGl.vp = u("uVP"); dragonGl.p = u("uP"); dragonGl.t = u("uT"); dragonGl.u = u("uU");
    dragonGl.cross = u("uCross"); dragonGl.tex = u("uTex"); dragonGl.eye = u("uEye"); dragonGl.time = u("uTime");
    dragonGl.reveal = u("uReveal"); dragonGl.fade = u("uFade"); dragonGl.pass = u("uPass");
    return dragonModel() != nullptr;
}

// 반투명 패스 안에서 부른다 (GlowScope 가 블렌딩·깊이 상태를 끝에 되돌린다)
void drawDragon(float progress) {
    if (!dragonReady()) return;
    const Model* m = dragonModel();
    const auto coil = [&](float t) { return dragonCoil(t, progress); };
    glm::vec3 P[DRAGON_PATH], T[DRAGON_PATH], U[DRAGON_PATH];
    float length = 0.0f;
    for (int i = 0; i < DRAGON_PATH; ++i) {
        const float t = (float)i / (DRAGON_PATH - 1);
        P[i] = coil(t);
        T[i] = glm::normalize(coil(t - 0.01f) - coil(t + 0.01f));
        const glm::vec3 side = glm::normalize(glm::cross(T[i], glm::vec3(0, 1, 0)));
        U[i] = glm::cross(side, T[i]);
        if (i) length += glm::distance(P[i], P[i - 1]);
    }
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    glUseProgram(dragonGl.prog);
    glUniformMatrix4fv(dragonGl.vp, 1, GL_FALSE, &sceneVP[0][0]);
    glUniform3fv(dragonGl.p, DRAGON_PATH, &P[0].x);
    glUniform3fv(dragonGl.t, DRAGON_PATH, &T[0].x);
    glUniform3fv(dragonGl.u, DRAGON_PATH, &U[0].x);
    glUniform1f(dragonGl.cross, length * 0.75f);   // 단면은 길이에 비례 (모델 비율보다 조금 가늘게: 머리·갈기가 커서)
    const glm::vec3 eye = eyePosition();
    glUniform3f(dragonGl.eye, eye.x, eye.y, eye.z);
    glUniform1f(dragonGl.time, globalTime);
    glUniform1f(dragonGl.reveal, glm::smoothstep(0.0f, 0.3f, progress) * 1.05f);
    glUniform1f(dragonGl.fade, 1.0f - glm::smoothstep(0.7f, 1.0f, progress));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m->tex[0]);
    glUniform1i(dragonGl.tex, 0);
    glBindVertexArray(m->mesh.vao);
    const auto draw = [&] {
        if (m->mesh.ebo) glDrawElements(GL_TRIANGLES, m->mesh.count, GL_UNSIGNED_INT, nullptr);
        else glDrawArrays(GL_TRIANGLES, 0, m->mesh.count);
    };
    // 1) 단단한 금 몸 (깊이 씀, 섞지 않음)  2) 가장자리 금빛 겉빛 (더하기)
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glUniform1f(dragonGl.pass, 0.0f);
    draw();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glUniform1f(dragonGl.pass, 1.0f);
    draw();
    glBindVertexArray(ballMesh().vao);
    glUseProgram(previous);
}

// 원 하나를 획으로 (중심 c, 평면 u·v, 반지름 r). from·to 는 0..1 로 일부만 (호)
void glowArc(glm::vec3 c, glm::vec3 u, glm::vec3 v, float r, float width, float strength, glm::vec3 color,
             float from = 0.0f, float to = 1.0f, int segments = 32) {
    for (int i = 0; i < segments; ++i) {
        const float a0 = 2.0f * PI * glm::mix(from, to, (float)i / segments), a1 = 2.0f * PI * glm::mix(from, to, (float)(i + 1) / segments);
        energyStroke(c + r * (u * cosf(a0) + v * sinf(a0)), c + r * (u * cosf(a1) + v * sinf(a1)), width, strength, color);
    }
}

// 맞은 자리: 가운데 섬광 + 카메라를 향한 충격파 고리 + 방사형 빛줄기. 3타는 크고 금빛, 배치기는 납작하고 넓다
void drawBurst(const Burst& b) {
    const float k = b.age / BURST_TIME, out = 1.0f - (1.0f - k) * (1.0f - k), fade = (1.0f - k) * (1.0f - k);
    const glm::vec3 view = glm::normalize(eyePosition() - b.pos);
    const glm::vec3 u = glm::normalize(glm::cross(view, glm::vec3(0, 1, 0))), v = glm::cross(u, view);
    const bool big = b.kind == BurstKind::Finisher;
    const float size = big ? 2.2f : b.kind == BurstKind::Bump ? 1.6f : 1.1f;
    const glm::vec3 color = big ? GOLD_GLOW * 1.3f : AIR_GLOW;
    energyStroke(b.pos - v * 0.01f, b.pos + v * 0.01f, size * (0.3f + 0.4f * out), 3.0f * fade, color);
    glowArc(b.pos, u, v, size * out, 0.12f * (1.0f - k) + 0.025f, 2.2f * fade, color);
    // 메아리 고리: 조금 늦게 더 크게
    const float echo = glm::clamp(k * 1.4f - 0.2f, 0.0f, 1.0f);
    if (echo > 0.0f) glowArc(b.pos, u, v, size * 1.5f * echo, 0.05f * (1.0f - echo) + 0.01f, 1.2f * (1.0f - echo), color);
    if (big) {
        glowArc(b.pos + b.dir * 0.3f * out, u, v, size * 0.6f * out, 0.06f, 1.3f * fade, GOLD_GLOW);
        // 3타: 발밑까지 내려찍는 바닥 충격파
        const float floorY = groundHeightAt(b.pos, 0.3f);
        if (floorY > VOID_Y + 1.0f && b.pos.y - floorY < 3.0f)
            glowArc(glm::vec3(b.pos.x, floorY + 0.05f, b.pos.z), glm::vec3(1, 0, 0), glm::vec3(0, 0, 1), 0.4f + 2.6f * out, 0.08f * fade + 0.02f, 1.6f * fade, GOLD_GLOW, 0.0f, 1.0f, 40);
    }
    for (int i = 0; i < (big ? 12 : 8); ++i) {
        const float a = i * 2.39996f + (float)b.kind;
        const glm::vec3 d = u * cosf(a) + v * sinf(a);
        const float len = size * (0.5f + 0.4f * sinf(i * 7.3f));
        energyStroke(b.pos + d * len * (0.3f + out * 0.8f), b.pos + d * len * (0.6f + out * 1.6f), 0.04f, 2.0f * fade, color);
    }
}

// 붓 획 하나: a → b 로 굵기가 가늘어지는 세 마디 (수묵 붓끝)
void brushStroke(glm::vec3 a, glm::vec3 b, float width, float alpha, glm::vec3 color) {
    for (int i = 0; i < 3; ++i) {
        const glm::vec3 p0 = glm::mix(a, b, i / 3.0f), p1 = glm::mix(a, b, (i + 1) / 3.0f);
        const float w = width * (1.0f - i * 0.3f);
        const glm::mat4 model = glm::translate(glm::mat4(1), (p0 + p1) * 0.5f) * orientTo(glm::normalize(p1 - p0)) *
            glm::scale(glm::mat4(1), {w, w, glm::length(p1 - p0) + w});
        glUniform3f(glow.color, color.r, color.g, color.b);
        glUniformMatrix4fv(glow.model, 1, GL_FALSE, &model[0][0]);
        glUniform2f(glow.p, alpha, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, ballMesh().count);
    }
}

// 평타 맞은 자리: 수묵 먹물이 튀는 타격 (보통 섞기로 검게). 붓 획이 주먹 방향 쪽으로 쏠려 확 뻗었다가 옅어지고,
// 먹 방울이 흩날린다. 3타는 크게 + 붓으로 그린 원(엔소)이 한 바퀴 그려진다
void drawInkBurst(const Burst& b) {
    const float k = b.age / BURST_TIME, grow = 1.0f - (1.0f - std::min(1.0f, k * 4.0f)) * (1.0f - std::min(1.0f, k * 4.0f));
    const float alpha = 1.6f * (1.0f - glm::smoothstep(0.35f, 1.0f, k));   // 1 을 넘겨 가운데를 꽉 찬 먹색으로
    glm::vec3 view = glm::normalize(eyePosition() - b.pos);
    const glm::vec3 at = b.pos + view * std::min(0.6f, glm::distance(eyePosition(), b.pos) * 0.4f);   // 적 몸 앞 (몸에 가려지지 않게)
    const glm::vec3 u = glm::normalize(glm::cross(view, glm::vec3(0, 1, 0))), v = glm::cross(u, view);
    const bool big = b.kind == BurstKind::Finisher;
    const float size = big ? 1.5f : 0.9f;
    const glm::vec3 ink(0.025f, 0.02f, 0.03f);
    // 주먹 방향을 화면 평면에 눕힌 쪽 (먹이 그쪽으로 더 길게 튄다)
    glm::vec3 push = b.dir - view * glm::dot(b.dir, view);
    push = glm::length(push) > 0.05f ? glm::normalize(push) : v;
    const int count = big ? 11 : 7;
    for (int i = 0; i < count; ++i) {
        const float a = i * 2.39996f + b.pos.x * 3.1f;
        const glm::vec3 d = glm::normalize(u * cosf(a) + v * sinf(a) + push * 0.6f);
        const float len = size * (0.45f + 0.55f * glm::fract(sinf(i * 12.9898f + b.pos.z) * 43758.5f)) * (0.4f + 0.6f * grow);
        const float delay = i * 0.012f / BURST_TIME;    // 획이 한꺼번에가 아니라 차례로 튄다
        if (k < delay) continue;
        brushStroke(at + d * size * 0.12f, at + d * (size * 0.12f + len * std::min(1.0f, (k - delay) * 5.0f)), size * 0.16f * (1.0f - 0.5f * k), alpha, ink);
        // 획 끝에서 떨어져 나간 먹 방울
        const glm::vec3 drop = at + d * (size * 0.2f + len * (1.1f + 0.9f * k)) - glm::vec3(0, 0.4f * k * k, 0);
        brushStroke(drop, drop + d * 0.01f, size * 0.07f, alpha, ink);
    }
    if (big) {   // 엔소: 붓 원을 0.1 초 동안 한 바퀴 (끝은 비워 둔다)
        const float sweep = std::min(1.0f, k * 3.0f) * 0.88f;
        const int n = (int)(sweep * 28.0f);
        for (int i = 0; i < n; ++i) {
            const float a0 = 2.0f * PI * i / 32.0f + 1.2f, a1 = 2.0f * PI * (i + 1) / 32.0f + 1.2f;
            const float r = size * 1.25f, w = size * (0.13f - 0.08f * i / 28.0f);
            brushStroke(at + r * (u * cosf(a0) + v * sinf(a0)), at + r * (u * cosf(a1) + v * sinf(a1)), w, alpha, ink);
        }
    }
}

// 평타 금빛 속: 먹 위에 작은 금빛 섬광과 가는 빛살 넷 (더하기 섞기)
void drawInkCore(const Burst& b) {
    const float k = b.age / BURST_TIME, fade = (1.0f - k) * (1.0f - k);
    const glm::vec3 view = glm::normalize(eyePosition() - b.pos);
    const glm::vec3 u = glm::normalize(glm::cross(view, glm::vec3(0, 1, 0))), v = glm::cross(u, view);
    const float size = b.kind == BurstKind::Finisher ? 1.3f : 0.75f;
    const glm::vec3 at = b.pos + view * std::min(0.65f, glm::distance(eyePosition(), b.pos) * 0.42f);
    const float pop = std::max(0.0f, 1.0f - k * 3.5f);    // 처음 0.09 초 하얗게 터지는 속
    energyStroke(at - v * 0.01f, at + v * 0.01f, size * 0.35f * (1.0f - 0.5f * k), 2.6f * fade);
    energyStroke(at - v * 0.01f, at + v * 0.01f, size * 0.18f, 4.0f * pop, glm::vec3(1.0f, 0.95f, 0.85f));
    // 렌즈 가로 줄빛 (아나모픽 플레어)
    energyStroke(at - u * size * (0.6f + 1.4f * (1.0f - pop)), at + u * size * (0.6f + 1.4f * (1.0f - pop)), 0.012f, 2.2f * pop, glm::vec3(1.0f, 0.8f, 0.5f));
    // 날카로운 충격파 고리 하나: 0.15 초에 확 퍼지며 가늘어진다
    const float ring = std::min(1.0f, k * 2.2f);
    if (ring < 1.0f) glowArc(at, u, v, size * (0.2f + 0.9f * (1.0f - (1.0f - ring) * (1.0f - ring))), 0.025f * (1.0f - ring) + 0.004f, 1.3f * (1.0f - ring), glm::vec3(1.0f, 0.9f, 0.75f), 0.0f, 1.0f, 40);
    for (int i = 0; i < 4; ++i) {
        const float a = PI * 0.25f + i * PI * 0.5f;
        const glm::vec3 d = u * cosf(a) + v * sinf(a);
        energyStroke(at + d * size * 0.1f, at + d * size * (0.5f + 0.6f * k), 0.025f, 2.0f * fade);
    }
}

// 배치기: 배 앞으로 퍼지는 반원 공기 충격파 세 겹 (높이 다르게)
void drawBumpWave() {
    if (bumpWaveT <= 0.0f) return;
    const float k = 1.0f - bumpWaveT / BUMP_WAVE_TIME, out = 1.0f - (1.0f - k) * (1.0f - k), fade = (1.0f - k);
    const glm::vec3 side = glm::normalize(glm::cross(bumpDir, glm::vec3(0, 1, 0)));
    // 앞으로 밀려 나가는 공기 벽: 가는 호 세 겹이 차례로 (뒤 겹일수록 늦고 옅게)
    for (int layer = 0; layer < 3; ++layer) {
        const float t = glm::clamp(k * 1.5f - layer * 0.15f, 0.0f, 1.0f), o = 1.0f - (1.0f - t) * (1.0f - t);
        if (t <= 0.0f || t >= 1.0f) continue;
        const glm::vec3 c = bumpOrigin + glm::vec3(0, 0.75f, 0) + bumpDir * (0.3f + 1.6f * o);
        glowArc(c, side, bumpDir, 0.6f + 3.0f * o, 0.035f * (1.0f - t) + 0.006f, 1.8f * (1.0f - t) * (1.0f - layer * 0.25f), AIR_GLOW, -0.16f, 0.16f, 20);
    }
    // 배 앞 세로 충격파 고리 (0.15 초에 확) + 하얀 속
    const float ring = std::min(1.0f, k * 2.5f);
    if (ring < 1.0f) {
        glowArc(bumpOrigin + glm::vec3(0, 0.8f, 0) + bumpDir * (0.7f + 1.2f * ring), side, glm::vec3(0, 1, 0), 0.3f + 1.3f * (1.0f - (1.0f - ring) * (1.0f - ring)),
                0.03f * (1.0f - ring) + 0.005f, 2.0f * (1.0f - ring), glm::vec3(1.0f, 0.9f, 0.75f), 0.0f, 1.0f, 36);
        const glm::vec3 core = bumpOrigin + glm::vec3(0, 0.8f, 0) + bumpDir * 0.8f;
        energyStroke(core - side * 0.01f, core + side * 0.01f, 0.35f, 3.0f * std::max(0.0f, 1.0f - k * 4.0f), glm::vec3(1.0f, 0.95f, 0.85f));
    }
    // 바닥을 쓸고 퍼지는 가는 충격파 고리
    glowArc(bumpOrigin + glm::vec3(0, 0.04f, 0), side, bumpDir, 0.4f + 3.2f * out, 0.025f * fade + 0.004f, 1.2f * fade, glm::vec3(1.0f, 0.85f, 0.6f), 0.0f, 1.0f, 48);
}

// 내면의 평화: 발밑 금빛 연꽃(여덟 꽃잎·두 겹 원, 천천히 돈다) + 몸을 휘감아 오르는 빛줄기 여섯
void drawPeace() {
    if (peaceT <= 0.0f || peaceT >= PEACE_DURATION) return;
    const float strength = glm::smoothstep(0.0f, 0.25f, peaceT) * glm::smoothstep(0.0f, 0.25f, PEACE_DURATION - peaceT);
    const glm::vec3 c = player.pos + glm::vec3(0, 0.05f, 0), x(1, 0, 0), z(0, 0, 1), up(0, 1, 0);
    const float spin = globalTime * 0.6f;
    glowArc(c, x, z, 2.5f, 0.05f, 1.1f * strength, GOLD_GLOW, 0.0f, 1.0f, 48);
    glowArc(c, x, z, 1.2f, 0.04f, 0.9f * strength, GOLD_GLOW, 0.0f, 1.0f, 32);
    for (int petal = 0; petal < 8; ++petal) {
        const float a = spin + petal * PI / 4.0f;
        const glm::vec3 d(cosf(a), 0, sinf(a)), n(-sinf(a), 0, cosf(a));
        glm::vec3 prevL = c + d * 1.2f, prevR = prevL;
        for (int i = 1; i <= 6; ++i) {
            const float t = i / 6.0f, w = 0.45f * sinf(PI * t);
            const glm::vec3 base = c + d * (1.2f + 1.25f * t);
            energyStroke(prevL, base + n * w, 0.04f, 1.0f * strength);
            energyStroke(prevR, base - n * w, 0.04f, 1.0f * strength);
            prevL = base + n * w;
            prevR = base - n * w;
        }
    }
    // 발밑에서 바깥으로 번지는 기운 파동 (0.5초마다)
    for (int pulse = 0; pulse < 2; ++pulse) {
        const float t = glm::fract(globalTime * 2.0f + pulse * 0.5f);
        glowArc(c + up * 0.02f, x, z, 0.6f + 2.6f * t, 0.05f * (1.0f - t) + 0.01f, 1.2f * strength * (1.0f - t), GOLD_GLOW, 0.0f, 1.0f, 40);
    }
    // 몸을 둘러 솟는 빛기둥 (세로 획 열둘, 위로 갈수록 옅게)
    for (int i = 0; i < 12; ++i) {
        const float a = -spin * 1.5f + i * PI / 6.0f, flicker = 0.6f + 0.4f * sinf(globalTime * 7.0f + i * 1.7f);
        const glm::vec3 base = player.pos + glm::vec3(cosf(a) * 1.15f, 0.05f, sinf(a) * 1.15f);
        energyStroke(base, base + up * 1.0f, 0.03f, 0.9f * strength * flicker);
        energyStroke(base + up * 1.0f, base + up * 2.2f, 0.02f, 0.4f * strength * flicker);
    }
    // 머리 위 후광 고리
    glowArc(player.pos + up * 2.15f, x, z, 0.45f + 0.05f * sinf(globalTime * 3.0f), 0.04f, 1.3f * strength, GOLD_GLOW, 0.0f, 1.0f, 24);
    for (int ribbon = 0; ribbon < 8; ++ribbon) {
        const float phase = glm::fract(globalTime * 0.55f + ribbon / 8.0f);
        glm::vec3 prev{};
        for (int i = 0; i <= 8; ++i) {
            const float h = phase * 1.9f - i * 0.06f;
            if (h < 0.0f) break;
            const float a = ribbon * PI / 4.0f + globalTime * 1.6f + h * 2.4f;
            const glm::vec3 p = player.pos + glm::vec3(cosf(a) * 1.4f, h, sinf(a) * 1.4f);
            if (i) energyStroke(prev, p, 0.045f * (1.0f - i / 9.0f), 1.5f * strength * sinf(PI * phase) * (1.0f - i / 9.0f));
            prev = p;
        }
    }
}

// 구르기: 몸을 앞으로 감싸 도는 바람 고리 셋
void drawRollWind() {
    if (rush != Rush::Roll) return;
    const float k = 1.0f - rushT / ROLL_DURATION, fade = sinf(PI * k);
    const glm::vec3 dir(rushDir.x, 0, rushDir.y), side = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0)));
    const glm::vec3 c = player.pos + glm::vec3(0, 0.75f, 0);
    // 몸을 감아 도는 바람 칼날 셋: 머리는 굵고 꼬리로 가늘어진다
    for (int ring = 0; ring < 3; ++ring) {
        const float start = k * 3.2f + ring / 3.0f;
        for (int i = 0; i < 12; ++i) {
            const float t = i / 12.0f, a0 = 2.0f * PI * (start - 0.38f * t), a1 = 2.0f * PI * (start - 0.38f * (t + 1.0f / 12.0f));
            const glm::vec3 o = c + side * ((float)ring - 1.0f) * 0.3f;
            energyStroke(o + 1.0f * (dir * cosf(a0) + glm::vec3(0, sinf(a0), 0)), o + 1.0f * (dir * cosf(a1) + glm::vec3(0, sinf(a1), 0)),
                         0.035f * (1.0f - t) + 0.004f, 1.8f * fade * (1.0f - t), ring == 1 ? GOLD_GLOW : AIR_GLOW);
        }
    }
    // 뒤로 길게 끌리는 바람 줄 (속도선)
    for (int i = 0; i < 10; ++i) {
        const float sideOff = sinf(i * 2.7f) * 0.9f, height = 0.15f + 1.3f * glm::fract(i * 0.618f);
        const float slide = glm::fract(k * 2.5f + i * 0.13f);
        const glm::vec3 p = player.pos + side * sideOff + glm::vec3(0, height, 0) - dir * (0.4f + 2.0f * slide);
        energyStroke(p, p - dir * (0.8f + 0.6f * fade), 0.012f, 1.4f * fade * (1.0f - slide), AIR_GLOW);
    }
}

// 반투명 패스 (블렌딩 켜짐·깊이 쓰기 꺼짐): 황금 용 기운
void drawEffects() {
    if (!glowReady()) return;
    const GlowScope scope;
    // 평타: 먼저 먹물 (보통 섞기, 미리 곱한 알파), 그 위에 금빛 (더하기)
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (const auto& p : fx) {
        if (p.kind != 1) continue;
        const float k = p.age / p.life, r = p.size * (0.5f + 1.2f * sqrtf(k));
        brushStroke(p.pos, p.pos + glm::vec3(0, 0.001f, 0), r * 1.3f, 0.8f * (1.0f - k) * (1.0f - k), glm::vec3(0.06f, 0.055f, 0.06f));
    }
    for (const auto& p : fx) {     // 흙먼지 (부풀며 옅어짐) · 돌 부스러기 (늘인 획)
        const float k = p.age / p.life;
        if (p.kind == 2)
            brushStroke(p.pos, p.pos + glm::vec3(0, 0.001f, 0), p.size * (0.6f + 1.4f * sqrtf(k)), 0.5f * (1.0f - k) * (1.0f - k), glm::vec3(0.36f, 0.31f, 0.24f));
        else if (p.kind == 3)
            brushStroke(p.pos, p.pos - p.vel * 0.02f, 0.018f * p.size, 1.4f * (1.0f - k * k), glm::vec3(0.16f, 0.12f, 0.09f));
    }
    for (const auto& b : bursts) if (b.kind != BurstKind::Bump) drawInkBurst(b);
    glBlendFunc(GL_ONE, GL_ONE);
    for (const auto& p : fx) {     // 불티: 흰 금 → 주황으로 식으며, 빠를수록 길게
        if (p.kind != 0) continue;
        const float k = p.age / p.life;
        const glm::vec3 hot = glm::mix(glm::vec3(1.0f, 0.9f, 0.6f), glm::vec3(1.0f, 0.38f, 0.06f), k);
        energyStroke(p.pos, p.pos - p.vel * 0.028f, 0.011f * p.size, 2.6f * (1.0f - k), hot);
    }
    for (const auto& b : bursts) {
        if (b.kind == BurstKind::Bump) drawBurst(b);
        else drawInkCore(b);
    }
    drawBumpWave();
    drawPeace();
    drawRollWind();
    if (waveT <= 0.0f) return;
    const float progress = 1.0f - waveT / WAVE_DURATION;
    const float fire = glm::smoothstep(0.0f, 0.08f, progress) * (1.0f - progress * progress) * 1.6f;
    // 시작 섬광: 과녁에서 터지는 금빛 공, 0.15 안에 부풀며 사라진다
    if (progress < 0.15f) {
        const float k = progress / 0.15f;
        const glm::vec3 up(0, 1, 0);
        energyStroke(waveCenter - up * 0.01f, waveCenter + up * 0.01f, 0.4f + 2.6f * k, 3.0f * (1.0f - k) * (1.0f - k));
    }
    // 바닥 충격파: 발밑에서 납작한 고리가 빠르게 퍼진다
    const float floorY = groundHeightAt(waveCenter, 0.3f);
    if (progress < 0.45f && floorY > VOID_Y + 1.0f) {   // 발밑이 뚫렸으면 (VOID_Y) 충격파 없음
        const float k = progress / 0.45f;
        const float r = 0.5f + 7.5f * (1.0f - (1.0f - k) * (1.0f - k));
        const glm::vec3 ground(waveCenter.x, floorY + 0.06f, waveCenter.z);
        for (int i = 0; i < 48; ++i) {
            const float a0 = 2.0f * PI * i / 48, a1 = 2.0f * PI * (i + 1) / 48;
            energyStroke(ground + r * glm::vec3(cosf(a0), 0, sinf(a0)), ground + r * glm::vec3(cosf(a1), 0, sinf(a1)),
                0.25f * (1.0f - k) + 0.05f, 1.6f * (1.0f - k));
        }
    }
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
            energyStroke(from, to, width, fire * 0.55f);
        }
    }
    drawDragon(progress);
}


void drawHud(Batch2D& b, int w, int h) {
    const float scale = h / 420.0f;
    const auto status = [&](const char* label, float available, bool active, int row) {
        const std::string title = active ? std::string(label) + " ACTIVE / CD" : label;
        const std::string text = cooldownLabel(title, available - globalTime);
        drawText(b, w - textWidth(text, scale) - 12 * scale, row * scale, scale, text,
            active ? glm::vec4(gold.color, 1.0f) : glm::vec4(1.0f));
    };
    status("[Q] SKADOOSH", fingerReady, waveT > 0.0f, 16);
    status("[E] INVULNERABLE", peaceReady, peaceT > 0.0f, 30);
    status("[SHIFT] ROLL", rollReady, rush == Rush::Roll, 44);
    status("[RMB] BUMP", bumpReady, rush == Rush::Bump, 72);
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
    ability.cameraPitchOffset = cameraPitchOffset;
    ability.cameraFovOverride = cameraFov;
    ability.drawEffects = drawEffects;
    ability.drawHud = drawHud;
    return ability;
}
}

REGISTER_ABILITY(definition());
