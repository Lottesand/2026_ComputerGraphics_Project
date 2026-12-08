// 게임 로직: 플레이어, 적, 총알, 웹스윙, 포털, 방 이동
#include "cube.h"

// ===================================================================
// 게임 로직
// ===================================================================
glm::vec3 forwardDir() {
    return glm::vec3(sinf(player.yaw) * cosf(player.pitch), sinf(player.pitch), -cosf(player.yaw) * cosf(player.pitch));
}

static float currentBodyScale() {
    const AbilityDef* ability = curAbility();
    return ability && ability->bodyScale ? ability->bodyScale() : 1.0f;
}

glm::vec3 eyePosition() {
    float bob = player.onGround ? sinf(player.bobPhase * 2.0f) * 0.035f : 0.0f;
    glm::vec3 e = player.pos + glm::vec3(0, EYE_H - player.landDip + bob - (slideT > 0.0f ? 0.55f : 0.0f), 0);   // 슬라이드 중엔 눈이 낮다
    e.y += EYE_H * (currentBodyScale() - 1.0f);
    if (player.dead) e.y = player.pos.y + std::max(0.4f, EYE_H - player.deadT * 1.2f);
    return e;
}

void spawnSparks(glm::vec3 p, glm::vec3 color, int n, float speed) {
    for (int i = 0; i < n; ++i)
        sparks.push_back({ p, glm::vec3(frand(-1, 1), frand(0, 1.5f), frand(-1, 1)) * speed, color, frand(0.2f, 0.5f) });
}

// k: 1 돌격병 2 사수 3 투척병 4 저격수 5 방패병 6 드론 7 자폭병 8 파랑 자폭 드론. 색: 근거리 파랑(rusher), 원거리 빨강
static void setEnemyKind(Enemy& e, int k) {
    e.rusher = k == 1 || k == 5 || k == 7 || k == 8;
    e.drone = k == 6 || k == 8;
    e.kind = k == 3 ? EK_THROWER : k == 4 ? EK_SNIPER : k == 5 ? EK_SHIELD : k == 7 ? EK_BOMBER : EK_BASIC;
    e.var = (uint8_t)std::min(2.0f, frand(0.0f, 3.0f));
    e.hp = 1.0f;
}

void spawnWave() {
    ++wave;
    waveBannerT = 2.5f;
    int count = 6 + 6 * wave;
    // 발 딛고 설 자리 위로 키만큼 비어 있는지
    auto clearAbove = [](glm::vec3 p, float r, float h) {
        for (int i : nearBoxes(p - glm::vec3(r, 0, r), p + glm::vec3(r, h, r))) {
            const Box& b = boxes[i];
            if (b.solid && b.bmax().y > p.y + 0.1f && b.bmin().y < p.y + h && circleOverlapsBoxXZ(p, r, b)) return false;
        }
        return true;
    };
    auto insideSolid = [](glm::vec3 p, float r) {
        for (int i : nearBoxes(p - r, p + r)) {
            const Box& b = boxes[i];
            if (b.solid && glm::all(glm::greaterThan(p + r, b.bmin())) && glm::all(glm::lessThan(p - r, b.bmax()))) return true;
        }
        return false;
    };
    const glm::mat4 toRoom = glm::inverse(roomToWorld());
    auto inPlay = [&](glm::vec3 p) {        // 방이 정한 상자 안 (playMin/Max, 방 좌표)
        glm::vec3 r(toRoom * glm::vec4(p, 1.0f));
        return glm::all(glm::greaterThanEqual(r, playMin)) && glm::all(glm::lessThanEqual(r, playMax));
    };
    const float R = 23.0f * ROOM_FILL - 3.0f;     // 큰 방에서도 예전 전투 범위 안에 나온다
    // 어떤 적이 나올지는 지금까지 얻은 능력이 정한다 (enemyunlock.cpp). 번호는 debugSpawnEnemy 와 같다
    const std::vector<int> kinds = waveEnemyKinds(wave, count);
    const int mutantAt = frand(0.0f, 1.0f) < mutantChance() ? (int)frand(0.0f, (float)kinds.size() - 0.01f) : -1;
    // 나타나는 자리는 플레이어 시야 안 (앞쪽 약 ±45도, 눈에서 가려지지 않는 곳). 못 찾으면 예전처럼 둘레 아무 데나
    const glm::vec3 eye = eyePosition();
    glm::vec3 fwd = forwardDir();
    fwd.y = 0.0f;
    fwd = glm::length(fwd) > 0.01f ? glm::normalize(fwd) : glm::vec3(0, 0, -1);
    const float yaw0 = atan2f(fwd.z, fwd.x);
    auto seen = [&](glm::vec3 p) {
        glm::vec3 d = p - eye;
        return glm::dot(glm::normalize(d), fwd) > 0.55f && !segmentBlocked(eye, p);
    };
    auto aroundView = [&](bool view, float rmin, float rmax) {
        float a = view ? yaw0 + frand(-0.8f, 0.8f) : frand(0.0f, 2.0f * PI), r = frand(rmin, rmax);
        return glm::vec3(cosf(a) * r, 0.0f, sinf(a) * r);
    };
    for (int i = 0; i < (int)kinds.size(); ++i) {
        const int k = kinds[i];
        bool drone = k == 6 || k == 8;
        glm::vec3 spot(0.0f);
        bool found = false;
        // 사람형: 지금 중력 기준으로 위를 향한 면에만 (방이 돌면 건물 옆면·지붕이 바닥이 된다). 아래로 광선을 쏴서 맞는 윗면
        // 저격수는 후보 중 가장 높은 자리를 고른다
        for (int attempt = 0; attempt < 100 && (!found || k == 4) && !drone; ++attempt) {
            const bool view = attempt < 70;
            glm::vec3 p = view ? player.pos + aroundView(true, 12.0f, std::max(14.0f, R)) : glm::vec3(frand(-R, R), 0.0f, frand(-R, R));
            p.y = player.pos.y + 12.0f + (k == 4 ? 30.0f : 0.0f);
            float g = groundHeightAt(p, 0.7f);
            if (g < VOID_Y * 0.5f || g < player.pos.y - 30.0f) continue;
            p.y = g;
            if (!inPlay(p) || (found && p.y <= spot.y) || glm::length(p - player.pos) <= 12.0f || !clearAbove(p, 0.7f, ENEMY_H + 0.25f)) continue;
            if (view && !seen(p + glm::vec3(0, 1.2f, 0))) continue;
            if (found && attempt >= 70) break;      // 저격수: 시야 안에서 하나라도 찾았으면 그걸로
            spot = p;
            found = true;
        }
        // 시야·둘레에 디딜 곳이 없으면 플레이어 가까이 디딜 곳에. 사람형을 드론으로 바꾸지 않는다 (드론은 해금돼야 나온다)
        for (int attempt = 0; attempt < 40 && !found && !drone; ++attempt) {
            glm::vec3 p = player.pos + aroundView(false, 6.0f, 12.0f);
            p.y = player.pos.y + 6.0f;
            float g = groundHeightAt(p, 0.7f);
            if (g < VOID_Y * 0.5f || std::abs(g - player.pos.y) > 8.0f) continue;
            p.y = g;
            if (inPlay(p) && clearAbove(p, 0.7f, ENEMY_H + 0.25f)) { spot = p; found = true; }
        }
        if (!found && !drone) continue;
        // 드론: 플레이어 앞 공중, 구조물 안이 아닌 곳
        for (int attempt = 0; attempt < 100 && !found; ++attempt) {
            const bool view = attempt < 70;
            glm::vec3 p = player.pos + aroundView(view, 14.0f, 26.0f) + glm::vec3(0, frand(4.0f, 10.0f), 0);
            p = glm::clamp(p, ROOM_C - roomHalf() + 2.0f, ROOM_C + roomHalf() - glm::vec3(2.0f, 3.0f, 2.0f));
            spot = p - glm::vec3(0, DRONE_Y, 0);
            found = inPlay(p) && !insideSolid(p, 0.9f) && (!view || seen(p));
        }
        if (!found) continue;
        Enemy e{};
        e.pos = spot;
        e.shootCd = frand(2.5f, 5.0f);
        e.spawnT = -frand(0.0f, 1.2f);     // 한꺼번에 나타나지 않고 조금씩 엇갈려 모인다
        e.strafe = frand(0, 1) < 0.5f ? -1.0f : 1.0f;
        e.alive = true;
        setEnemyKind(e, k);
        e.elite = enemyEliteRoll(k);
        if (i == mutantAt) { e.mutant = true; e.hp = MUTANT_HP; }
        enemies.push_back(e);
        if (e.elite && k == 6)      // 강화 드론: 셋이 편대로
            for (float s : { -2.5f, 2.5f }) {
                Enemy w = e;
                w.pos += glm::vec3(-fwd.z, 0, fwd.x) * s + glm::vec3(0, 1.0f, 0);
                w.spawnT -= 0.2f;
                if (!insideSolid(w.pos + glm::vec3(0, DRONE_Y, 0), 0.9f)) enemies.push_back(w);
            }
    }
}

void resetGame() {
    enemies.clear(); bullets.clear(); shards.clear(); sparks.clear();
    player = Player{};
    player.pos = glm::vec3(0, 0, 4);
    for (int attempt = 0; attempt < 60 && !spotIsFree(player.pos, 0.6f); ++attempt)
        player.pos = glm::vec3(frand(-18, 18), 0, frand(-18, 18));
    player.hp = stats.maxHp;
    player.onGround = true;
    wave = 0; kills = 0;
    waveTimer = 1.0f;
    timeScale = 1.0f;
    focusEnergy = 1.0f;
}
Grapple grap;
bool grappleWasDown = false, testGrapple = false, grappleAimOK = false;

glm::mat4 carWorld(int k, int i) {
    return roomToWorld() * trackFrame(tracks[k], carS(tracks[k], i), CAR_H * 0.5f + 0.1f);
}

// 시선 광선이 처음 닿는 곳: 달리는 객차(회전된 상자) 또는 고정 구조물
bool castGrapple(glm::vec3 o, glm::vec3 d, Grapple& out) {
    float best = 2.0f, tw;
    glm::vec3 p1 = o + d * stats.grappleRange;
    if (segmentBlocked(o, p1, &tw) && tw <= 1.0f) {
        best = tw;
        out = Grapple{};
        out.active = true;
        out.anchor = o + (p1 - o) * tw;
    }
    for (int k = 0; k < (int)tracks.size(); ++k)
        for (int i = 0; i < tracks[k].cars; ++i) {
            if (!carVisible(tracks[k], carS(tracks[k], i))) continue;
            // 광선을 객차의 단위 상자 좌표계로 옮기면(역행렬) 축 정렬 상자 검사를 그대로 쓸 수 있다
            glm::mat4 inv = glm::inverse(carWorld(k, i) * glm::scale(glm::mat4(1.0f), glm::vec3(CAR_LEN, CAR_H, CAR_W)));
            glm::vec3 a = glm::vec3(inv * glm::vec4(o, 1.0f)), b = glm::vec3(inv * glm::vec4(p1, 1.0f));
            float t;
            if (segAABB(a, b, glm::vec3(-0.5f), glm::vec3(0.5f), t) && t < best) {
                best = t;
                out = Grapple{};
                out.active = out.onTrain = true;
                out.track = k;
                out.car = i;
                out.anchor = o + (p1 - o) * t;
                // 맞은 점을 객차 좌표계로 저장 → 객차가 달려도 줄은 그 점에 붙어 따라간다
                out.carLocal = glm::vec3(glm::inverse(carWorld(k, i)) * glm::vec4(out.anchor, 1.0f));
            }
        }
    return best <= 1.0f;
}

void releaseGrapple() { grap = Grapple{}; }

// 시선이 열린 포털(면 가운데)에 닿는지. 방이 커서 줄 사거리와 상관없이 방 끝까지 본다
const float PORTAL_ZIP_SPEED = 75.0f;
static bool castPortal(glm::vec3 o, glm::vec3 d, glm::vec3& hit, float& dist, glm::vec3* face = nullptr) {
    if (!portalsOn() || !roomCleared[currentCell]) return false;
    bool found = false;
    dist = 1e9f;
    for (const auto& D : FACE_DIRS) {
        float den = glm::dot(d, D);
        if (fabsf(den) < 1e-3f || (den < 0.0f && !portalCustom())) continue;     // 떠 있는 고리는 양쪽에서 걸 수 있다
        glm::vec3 P = portalWorldPos(D) - D * (portalCustom() ? 0.0f : 0.05f);
        float t = glm::dot(P - o, D) / den;
        if (t < 0.0f || t >= dist) continue;
        glm::vec3 p = o + d * t, rel = p - P;
        glm::vec3 lat = glm::abs(rel - D * glm::dot(rel, D));
        if (std::max({ lat.x, lat.y, lat.z }) > 4.2f || portalTarget(D) < 0) continue;
        if (segmentBlocked(o, p - d * 1.0f)) continue;
        hit = p;
        dist = t;
        found = true;
        if (face) *face = D;
    }
    return found;
}

bool portalAim() { return portalAimCell() >= 0; }

// 포털로 넘어간다: 색은 떠나는 방 기준이라 travelTo 전에 정한다
static void portalTravel(int target, glm::vec3 D) {
    tunnelColor = portalColor(D);
    tunnelT = 1.0f;
    travelTo(target, D);
}

int portalAimCell() {
    glm::vec3 h, D;
    float t;
    return castPortal(eyePosition(), forwardDir(), h, t, &D) ? portalTarget(D) : -1;
}

// 줄을 끊고 바라보는 방향으로 대쉬 (지금 그 방향 속도가 더 빠르면 유지)
void ropeDash() {
    glm::vec3 fwd = forwardDir();
    releaseGrapple();
    player.vel = fwd * std::max(stats.dash, glm::dot(player.vel, fwd));
    player.onGround = false;
}

void tryGrapple() {
    Grapple g;
    bool hit = castGrapple(eyePosition(), forwardDir(), g);
    glm::vec3 ph;
    float pd;
    if (castPortal(eyePosition(), forwardDir(), ph, pd) && (!hit || pd <= glm::length(g.anchor - eyePosition()) + 1.0f)) {
        grap = Grapple{};
        grap.active = grap.portal = true;
        grap.anchor = ph;
        player.onGround = false;
        playSound("base/web_shoot", 0.7f, frand(0.95f, 1.05f));
        return;
    }
    if (!hit) return;
    g.len = std::max(2.5f, glm::length(player.pos + glm::vec3(0, 1.5f, 0) - g.anchor));
    if (g.onTrain) {
        glm::mat4 C = carWorld(g.track, g.car);
        g.side = glm::dot(glm::vec3(C[2]), player.pos - glm::vec3(C[3])) >= 0.0f ? 1.0f : -1.0f;
        g.lastS = carS(tracks[g.track], g.car);
    }
    grap = g;
    player.onGround = false;
    playSound("base/web_shoot", 0.7f, frand(0.95f, 1.05f));
}

// ===================================================================
// 방 이동: 포털과 기차
// ===================================================================
// 열린 방 하늘 이어붙이기
const float VOID_WRAP_MAX_SPEED = 32.0f;   // 하늘로 넘어가 반대편에서 나올 때 이 속도로 자른다
const int VOID_WRAP_LIMIT = 3;              // 땅을 안 밟고 이만큼 넘어가면 마지막 땅으로 되돌린다
int voidWraps = 0;
glm::vec3 lastSafePos(0, 0, 4);

// 디딜 수 있는 자리: p 근처부터 고리 모양으로 넓혀 가며 아래로 광선을 쏴 맞는 윗면.
// 먼저 p 높이(+20m)에서, 없으면 방 꼭대기에서 쏜다 (지붕보다 그 높이 근처 땅을 먼저 고르게)
// 발이 feet 에 있을 때 몸(반지름 PLAYER_R, 키 PLAYER_H)이 충돌 상자와 겹치는지
static bool spotBlocked(glm::vec3 feet) {
    glm::vec3 lo = feet + glm::vec3(-PLAYER_R, 0.1f, -PLAYER_R), hi = feet + glm::vec3(PLAYER_R, PLAYER_H, PLAYER_R);
    for (int i : nearBoxes(lo, hi)) {
        const Box& b = boxes[i];
        if (b.solid && glm::all(glm::lessThan(lo, b.bmax())) && glm::all(glm::greaterThan(hi, b.bmin()))) return true;
    }
    return false;
}

static glm::vec3 findSafeSpot(glm::vec3 near) {
    const glm::vec3 RH = roomHalf();
    for (float top : { std::min(near.y + 20.0f, ROOM_C.y + RH.y - 3.0f), ROOM_C.y + RH.y - 3.0f })
        for (int ring = 0; ring < 14; ++ring)
            for (int k = 0; k < 8; ++k) {
                float a = k * PI * 0.25f + ring * 0.37f, rad = ring * 6.0f;
                glm::vec3 p(glm::clamp(near.x + cosf(a) * rad, -RH.x + 2.0f, RH.x - 2.0f), top,
                            glm::clamp(near.z + sinf(a) * rad, -RH.z + 2.0f, RH.z - 2.0f));
                float g = groundHeightAt(p, 0.6f);
                if (g > VOID_Y * 0.5f && !spotBlocked(glm::vec3(p.x, g + 0.05f, p.z))) return glm::vec3(p.x, g, p.z);   // 머리 위가 막힌 틈은 건너뛴다
            }
    return glm::vec3(0, 0, 4);
}
bool landedHere = false;        // 이 방에 온 뒤 땅을 밟았는지 (열린 방에서 하늘로 나가 다른 방으로 넘어가는 건 그 뒤에만)

bool portalArmed = true;        // 도착 직후 같은 포털로 되돌아가지 않도록, 포털 밖으로 한 번 나가야 다시 켜진다
float bannerT = 0.0f;
std::string bannerText;

bool portalsOn() { return currentCell != HUB_CELL; }

// 방 이름 하나: 들어갈 때 배너와 포털 조준 글자가 같이 쓴다 (RoomDef.name)
std::string roomTitle(int cell) {
    if (cell == HUB_CELL) return "HUB";
    const RoomDef* d = findRoom(cell);
    return d && *d->name ? d->name : "ROOM";
}

bool portalCustom() {
    const RoomDef* d = findRoom(currentCell);
    return d && d->portals;
}

// 월드 방향 D 의 포털 가운데. 방이 돌아가 있으면 그 방향에 온 방 면(방 좌표)의 자리를 돌려 쓴다
static int localFace(glm::vec3 D) {
    glm::vec3 L = glm::transpose(worldOrient) * D;     // 방 좌표의 면 방향
    int f = 0;
    for (int k = 0; k < 6; ++k)
        if (glm::dot(L, FACE_DIRS[k]) > 0.5f) f = k;
    return f;
}

glm::vec3 portalWorldPos(glm::vec3 D) {
    const RoomDef* d = findRoom(currentCell);
    if (!d || !d->portals) return ROOM_C + D * roomHalf();      // 넓힌 방은 넓힌 경계에
    return ROOM_C + worldOrient * (d->portals[localFace(D)] - ROOM_C);
}

// 포털이 놓인 방 면의 색 = 그 벽 색 = 큐브 화면(Tab)의 이 칸 스티커 색
glm::vec3 portalColor(glm::vec3 D) { return FACE_COLORS[localFace(D)]; }

// 지금 방에서 월드 방향 D(축 방향)의 벽 너머에 붙어 있는 칸. 큐브를 돌리면 결과가 바뀐다
int portalTarget(glm::vec3 D) {
    glm::ivec3 p = cubies[currentCell].pos + glm::ivec3(glm::round(D));
    if (std::abs(p.x) > 1 || std::abs(p.y) > 1 || std::abs(p.z) > 1) return -1;
    return cubieAt(p);
}

// D 방향으로 나가서 칸 id 로 들어간다. 큐브 방향과 월드 방향이 같으므로 반대쪽(-D) 벽 근처에서 나타난다
int roomBgm = 0;     // 지금 방 BGM 반복 소리 번호 (보스전 동안 hub_boss.cpp 가 줄인다)

// 방 BGM: assets/sounds/bgm/room_NN.wav (tools/bgm_to_wav.py). 같은 방이면 이어서, 없으면 조용히 넘어간다
static void playRoomBgm(int id) {
    static int roomBgmCell = -1;
    if (id == roomBgmCell && roomBgm) return;
    if (roomBgm) stopSound(roomBgm);
    char n[32];
    snprintf(n, sizeof n, "bgm/room_%02d", id);
    roomBgm = loopSound(n, 0.35f);
    roomBgmCell = id;
}

void travelTo(int id, glm::vec3 D, bool viaTrain) {
    releaseGrapple();
    resetBoss(false);
    currentCell = id;
    worldOrient = roomOrient(id);
    buildLocalWorld(id);
    rebuildWorld();
    enemies.clear(); bullets.clear(); shards.clear(); sparks.clear();
    wave = 0;
    waveTimer = 1.5f;
    const glm::vec3 RH = roomHalf();
    const float H = RH.y;
    if (portalCustom()) {
        // 포털 자리를 따로 정한 방 (닫힌 동굴 등): 어떻게 들어오든(포털·열차·큐브 화면) 고리 앞에 선다.
        // 벽 가운데나 방 바닥은 그 방의 바깥 벽 너머일 수 있다. 방향이 없으면 -x 쪽 고리 앞
        glm::vec3 from = glm::length(D) > 0.5f ? D : glm::vec3(1, 0, 0);
        glm::vec3 P = portalWorldPos(-from);
        D = from;
        if (fabsf(D.y) > 0.5f) {
            player.pos = P + glm::vec3(0, D.y > 0.0f ? 1.5f : -4.0f, 0);
            player.vel = glm::vec3(0, D.y > 0.0f ? 9.0f : 0.0f, 0);
        } else {
            glm::vec3 h = glm::normalize(glm::vec3(D.x, 0, D.z));
            player.pos = P + h * 3.0f - glm::vec3(0, 0.9f, 0);
            player.vel = h * 7.0f + glm::vec3(0, 3.0f, 0);
            player.yaw = atan2f(h.x, -h.z);
        }
    } else if (glm::length(D) < 0.5f) {
        player.pos = glm::vec3(0, 0, 4);
        player.vel = glm::vec3(0.0f);
    } else if (fabsf(D.y) > 0.5f) {
        // 천장으로 나가면 위 방의 바닥에서, 바닥으로 나가면 아래 방의 천장에서 나타난다
        player.pos = D.y > 0.0f ? glm::vec3(0, ROOM_C.y - H + 0.2f, 7.0f) : glm::vec3(0, ROOM_C.y + H - 4.0f, 7.0f);
        player.vel = glm::vec3(0, D.y > 0.0f ? 9.0f : 0.0f, 0);
    } else {
        glm::vec3 h = glm::normalize(glm::vec3(D.x, 0, D.z));
        float y = glm::clamp(player.pos.y, ROOM_C.y - H + 0.5f, ROOM_C.y + H - 4.0f);
        const float Hd = glm::dot(glm::abs(h), RH);
        player.pos = -h * (Hd - 3.5f) + glm::vec3(0, y, 0);
        player.vel = h * 7.0f + glm::vec3(0, 3.0f, 0);
        player.yaw = atan2f(h.x, -h.z);
        if (viaTrain) {
            // 기차 구멍으로 들어왔으면 뒤쪽 벽에 같은 구멍이 열려 있고, 그 기세로 튀어나온다
            player.vel = h * 15.0f + glm::vec3(0, 4.0f, 0);
            glm::vec3 n(0.0f);
            int axis = fabsf(h.x) > fabsf(h.z) ? 0 : 2;
            n[axis] = h[axis] > 0.0f ? 1.0f : -1.0f;      // 방 안쪽 방향
            arrivalHolePos = player.pos + glm::vec3(0, 1.0f, 0);
            arrivalHolePos[axis] = -n[axis] * (RH[axis] - 0.05f);
            arrivalHoleNormal = n;
            arrivalHoleColor = styleTint(styleForCell(id));
            arrivalHoleT = 1.0f;
        }
    }
    player.onGround = false;
    portalArmed = false;
    voidWraps = 0;
    landedHere = false;
    // 열린 방에 왔는데 발밑이 허공이거나 몸이 지형 속에 끼면 (바닥 없는 섬·다리 방의 벽 가운데, 가져온 맵 한가운데로 바로 들어온 경우)
    // 가까운 땅 위에 세운다. 방 한가운데로 바로 들어왔으면(D = 0) 방 가운데 높이에서부터 찾는다 (바닥 y 0 은 가져온 맵의 지하 속일 수 있다)
    if (roomOpen && (glm::length(D) < 0.5f || spotBlocked(player.pos) ||
                     groundHeightAt(player.pos + glm::vec3(0, 0.5f, 0), PLAYER_R) < VOID_Y * 0.5f)) {   // 허브 열차로 와도
        glm::vec3 from = glm::length(D) < 0.5f ? glm::vec3(0.0f, ROOM_C.y, 4.0f) : player.pos;
        player.pos = findSafeSpot(from) + glm::vec3(0, 0.05f, 0);
        player.vel = glm::vec3(0.0f);
    }
    lastSafePos = findSafeSpot(player.pos);
    onEnterRoomTransform();
    onEnterRoomItems();
    playRoomBgm(id);
    bannerText =id == HUB_CELL ? std::string("HUB") : "ROOM " + std::to_string(id) + " - " + roomTitle(id);
    bannerT = 2.5f;
    if (id != HUB_CELL) {       // 지난 방 이후 얻은 능력만큼 이 방부터 새 적이 나온다
        const std::string news = refreshEnemyUnlocks();
        if (!news.empty()) { bannerText += "   NEW ENEMY: " + news; bannerT = 4.0f; }
        if (hubBeacon) bannerText += "   - GO TO THE HUB";
    }
}

static float assembleIn = -1.0f;    // 마지막 방을 깨고 조립 연출이 시작되기까지

void restartRun() {
    resetBoss(true);
    resetTransform();
    resetEnemyUnlocks();
    resetItems();
    scrambleCube(scrambleTurns);     // 섞인 큐브로 시작한다. 26방을 다 깨면 조립 연출로 맞춰진다
    assembling = hubBeacon = false;
    assembleIn = -1.0f;
    for (bool& c : roomCleared) c = false;
    roomCleared[HUB_CELL] = true;
    currentCell = HUB_CELL;
    worldOrient = glm::mat3(1.0f);
    buildLocalWorld(currentCell);
    rebuildWorld();
    resetGame();
    playRoomBgm(HUB_CELL);      // 새 판은 travelTo 없이 허브에서 시작한다
    releaseGrapple();
    portalArmed = true;
    giveStartingAbility();
    bannerText = "CAPTAIN AMERICA READY [C] - RMB ON A TRAIN TO TRAVEL";
    bannerT = 4.0f;
}

void respawnInRoom() {
    if (!player.dead) return;
    const bool boss = bossFighting();
    player = Player{};
    player.hp = stats.maxHp;
    player.hurtT = 1.0f;
    timeScale = focusEnergy = 1.0f;
    focusActive = false;
    resetAbilityState();
    if (boss) debugStartBoss();     // 보스전에서 죽으면 허브를 새로 짓고 보스전을 처음부터
    else travelTo(currentCell, glm::vec3(0.0f));
    lastSafePos = findSafeSpot(player.pos);
    player.pos = lastSafePos + glm::vec3(0, 0.05f, 0);
    player.vel = glm::vec3(0.0f);
    grappleWasDown = false;
    waveBannerT = 0.0f;
    bannerText = "RESPAWNED - ROOM " + std::to_string(currentCell);
}

void updatePortals() {
    if (!portalsOn() || player.dead) return;
    // 열린 포털: 둘레의 면 색 입자가 가운데로 빨려 든다. 수명이 끝날 때 딱 가운데에 닿도록 중력만큼 위로 더 던진다
    if (roomCleared[currentCell])
        for (const auto& D : FACE_DIRS) {
            if (portalTarget(D) < 0 || frand(0, 1) > 0.6f) continue;
            int n = fabsf(D.x) > 0.5f ? 0 : (fabsf(D.y) > 0.5f ? 1 : 2);
            glm::vec3 ea(0.0f), eb(0.0f);
            ea[(n + 1) % 3] = 1.0f;
            eb[(n + 2) % 3] = 1.0f;
            float th = frand(0.0f, 6.2832f), life = frand(0.6f, 1.1f);
            glm::vec3 radial = ea * cosf(th) + eb * sinf(th), P = portalWorldPos(D);
            glm::vec3 from = P + radial * frand(6.5f, 11.0f) - D * frand(0.5f, 4.0f);
            sparks.push_back({ from, (P - from) / life + glm::vec3(0, 4.9f * life, 0),
                               glm::mix(portalColor(D), glm::vec3(1.0f), frand(0.0f, 0.5f)), life });
        }
    bool custom = portalCustom();
    bool inside = false;
    for (const auto& D : FACE_DIRS) {
        // 벽 포털: 면 1.6m 안쪽부터. 떠 있는 고리: 고리 면을 앞뒤 1.2m 안에서 지나갈 때
        glm::vec3 p = player.pos + glm::vec3(0, 0.9f, 0) - portalWorldPos(D);
        float along = glm::dot(p, D);
        glm::vec3 lat = glm::abs(p - D * along);
        if ((custom ? fabsf(along) > 1.2f : along < -1.6f) || std::max({ lat.x, lat.y, lat.z }) > 4.2f) continue;
        inside = true;
        int target = portalTarget(D);
        if (portalArmed && roomCleared[currentCell] && target >= 0) { portalTravel(target, D); return; }
    }
    if (!inside) portalArmed = true;
}

float fadeT = 0.0f;
glm::vec3 fadeColor(1.0f);
float tunnelT = 0.0f;
glm::vec3 tunnelColor(1.0f);
float arrivalHoleT = 0.0f;
glm::vec3 arrivalHolePos(0.0f), arrivalHoleNormal(0, 0, 1), arrivalHoleColor(1.0f);

// 기차에 줄로 매달려 간다: 줄이 걸린 점은 객차와 함께 움직이고, 플레이어는 중력 + 줄 길이 제약으로 진자처럼 끌려간다.
// 객차가 출구 벽의 구멍으로 들어가면 플레이어도 끌려 들어가 선로가 향하는 칸으로 넘어간다
void updateTrainRide(float dt) {
    const Track& t = tracks[grap.track];
    float s = carS(t, grap.car);
    if (s < grap.lastS - 5.0f) { releaseGrapple(); return; }    // 한 바퀴 돌아 처음으로 되돌아감 → 놓침
    grap.lastS = s;
    glm::mat4 C = carWorld(grap.track, grap.car);
    grap.anchor = glm::vec3(C * glm::vec4(grap.carLocal, 1.0f));
    // 줄을 감아 객차 쪽으로 올라붙되 매달린 거리는 남긴다. 낮은 선로에서는 발이 바닥에 끌리지 않게 줄을 더 짧게
    float target = glm::clamp(grap.anchor.y - 1.5f - 0.4f, 1.2f, RIDE_ROPE);
    grap.len = std::max(target, grap.len - 14.0f * dt);

    // 위치 기반 적분: 이전 위치와의 차이를 속도로 쓰면 움직이는 고정점에 매달려도 안정적이다
    glm::vec3 prev = player.pos;
    player.vel.y -= 18.0f * dt;
    player.vel *= 1.0f - 0.2f * dt;
    player.pos += player.vel * dt;
    glm::vec3 d = player.pos + glm::vec3(0, 1.5f, 0) - grap.anchor;
    float L = glm::length(d);
    if (L > grap.len) player.pos -= d / L * (L - grap.len);
    if (player.pos.y < 0.0f) player.pos.y = 0.0f;
    player.vel = (player.pos - prev) / std::max(dt, 1e-4f);
    player.onGround = false;

    // 출구 벽(구멍)에 닿으면 넘어간다. 그 전에는 방 밖으로 나가지 않게
    glm::vec3 local = glm::transpose(worldOrient) * (player.pos + glm::vec3(0, 1.0f, 0) - ROOM_C);
    glm::vec3 n = trackWallNormal(t, true);
    if (s > t.sMax - CAR_LEN && glm::dot(local, n) > ROOM_HALF - 1.5f) {
        int dest = trackDestination(t);
        if (dest >= 0) {
            fadeColor = styleTint(styleForCell(dest));
            fadeT = 1.0f;
            travelTo(dest, worldOrient * glm::round(t.dir), true);
            return;
        }
        releaseGrapple();
    }
    player.pos.x = glm::clamp(player.pos.x, -roomHalf().x + PLAYER_R, roomHalf().x - PLAYER_R);
    player.pos.z = glm::clamp(player.pos.z, -roomHalf().z + PLAYER_R, roomHalf().z - PLAYER_R);
}

float snipeCharge(const Enemy& e) { return e.elite ? SNIPE_CHARGE * 0.6f : SNIPE_CHARGE; }

float enemyScale(const Enemy& e) {
    if (e.kind == EK_MIRROR) return bossProxyScale(e);
    return (e.enlargedUntil > globalTime ? 1.5f : 1.0f) * (e.mutant ? 1.5f : 1.0f);
}

static float enemyTimeAt(glm::vec3 pos) {
    const AbilityDef* ability = curAbility();
    return ability && ability->enemyTimeAt ? ability->enemyTimeAt(pos) : 1.0f;
}

// ===================================================================
// 적 동작: 관절 각도(Pose)를 상태에서 곡선으로 뽑아 15조각 행렬로 만든다. 상태(atkT, shootCd, kick, hitT, 속도)만 보고
// 매번 새로 계산하므로 따로 저장하는 애니메이션 상태가 없다
// ===================================================================
namespace {
struct Pose {
    float bob = 0, lean = 0, side = 0, twist = 0, chestP = 0, headP = 0;
    float shP[2]{}, shR[2]{}, elb[2]{}, hip[2]{}, hipR[2]{}, knee[2]{};
    float prop = 0;     // 방패를 앞으로 미는 거리
};
float ease(float t) { t = glm::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
// 1 → 0 으로 줄어드는 값에 용수철: 처음 꽉 찼다가 반대로 조금 넘어갔다(오버슈트) 돌아온다
float spring(float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * cosf((1.0f - x) * PI * 1.5f); }
float lerpTo(float a, float b, float w) { return a + (b - a) * w; }
}

static Pose enemyPose(const Enemy& e) {
    Pose P;
    const float t = globalTime + e.strafe * 1.7f;
    // 이동: 속도로 걷기 ↔ 달리기를 섞는다. 달리기는 앞으로 크게 기울고 팔을 크게 흔든다
    const float sp = e.animSp;
    const float walk = glm::clamp(sp / 1.5f, 0.0f, 1.0f), run = glm::clamp((sp - 2.5f) / 3.0f, 0.0f, 1.0f);
    const float ph = e.walkT * 7.0f;
    const float legA = (0.42f + 0.55f * run) * walk;
    P.lean = 0.1f * walk + 0.38f * run;
    P.bob = (fabsf(sinf(ph)) - 0.6f) * (0.05f + 0.07f * run) * walk - 0.03f * run;
    P.twist = sinf(ph) * (0.18f + 0.15f * run) * walk;
    P.headP = -P.lean * 0.7f;
    P.chestP = sinf(t * 2.1f) * 0.03f * (1.0f - walk);     // 서 있을 때 숨쉬기
    for (int i = 0; i < 2; ++i) {
        float q = ph + i * PI;
        P.hip[i] = -sinf(q) * legA - P.lean * 0.8f;
        P.knee[i] = 0.12f + (0.45f + 1.15f * run) * walk * std::max(0.0f, cosf(q));
        P.shP[i] = sinf(q) * (0.45f + 0.85f * run) * walk + 0.05f;
        P.shR[i] = 0.1f + 0.04f * sinf(t * 2.1f);
        P.elb[i] = -0.2f - (0.25f + 1.2f * run) * walk;
    }
    const float aimPitch = [&] {      // 원거리형이 겨누는 높이 (플레이어 가슴)
        glm::vec3 d = player.pos + glm::vec3(0, 1.3f, 0) - (e.pos + glm::vec3(0, 1.5f, 0));
        return atan2f(d.y, std::max(0.5f, glm::length(glm::vec2(d.x, d.z))));
    }();
    const float k = spring(e.kick);

    if (e.kind == EK_BOMBER) {
        // 팔을 뒤로 젖히고 몸을 확 숙여 달린다. 불이 붙으면(퓨즈) 웅크리고 팔을 벌려 떤다
        for (int i = 0; i < 2; ++i) { P.shP[i] = 1.25f + 0.25f * sinf(ph * 2.0f + i); P.shR[i] = 0.35f; P.elb[i] = -0.25f; }
        P.lean += 0.25f * walk;
        if (e.atkT > 0.0f) {
            float f = ease(1.0f - e.atkT / BOMBER_FUSE), sh = sinf(globalTime * 70.0f) * 0.06f;
            for (int i = 0; i < 2; ++i) { P.shP[i] = lerpTo(P.shP[i], -0.6f, f); P.shR[i] = lerpTo(P.shR[i], 1.5f, f); P.elb[i] = lerpTo(P.elb[i], -0.9f, f); P.knee[i] = lerpTo(P.knee[i], 1.2f, f); P.hip[i] = lerpTo(P.hip[i], -0.9f, f); }
            P.lean = lerpTo(P.lean, 0.35f, f) + sh;
            P.side += sh;
            P.bob -= 0.22f * f;
            P.headP = lerpTo(P.headP, -0.6f, f);
        }
    } else if (e.rusher && e.kind == EK_SHIELD) {
        // 방패를 왼팔로 앞에 들고 다가온다. 밀치기: 몸을 뒤로 당겼다가(예비) 양팔로 확 민다
        P.shP[0] = -1.15f; P.shR[0] = -0.25f; P.elb[0] = -1.25f;
        P.shP[1] = lerpTo(P.shP[1], -0.5f, 0.5f); P.elb[1] = -0.9f;
        P.lean = P.lean * 0.6f + 0.12f;
        float wind = e.atkT > 0.0f ? ease(1.0f - e.atkT / 0.45f) : 0.0f;
        float u = 1.0f - e.atkCd, push = e.atkT <= 0.0f && e.atkCd > 0.0f ? spring(1.0f - u / 0.6f) * ease(u / 0.11f) : 0.0f;
        P.lean += -0.35f * wind + 0.6f * push;
        P.prop = -0.12f * wind + 0.5f * push;
        for (int i = 0; i < 2; ++i) {
            P.elb[i] = lerpTo(P.elb[i], -1.9f, wind);
            P.shP[i] = lerpTo(P.shP[i], -1.5f, push);
            P.elb[i] = lerpTo(P.elb[i], -0.15f, push);
        }
        P.hip[0] -= 0.55f * push + 0.2f * wind; P.knee[1] += 0.5f * wind; P.knee[0] += 0.4f * push;
    } else if (e.rusher) {
        // 돌격병: 머리 위로 크게 치켜든 뒤(예비) 앞으로 내리찍고, 지나쳤다가(오버슈트) 돌아온다
        float u = 1.0f - e.atkCd;
        float strike = e.atkT <= 0.0f && e.atkCd > 0.0f ? spring(1.0f - u / 0.55f) * ease(u / 0.11f) : 0.0f;
        float wind = e.atkT > 0.0f ? ease(1.0f - e.atkT / 0.4f) : (e.atkCd > 0.0f ? 1.0f - ease(u / 0.11f) : 0.0f);
        P.shP[1] = lerpTo(P.shP[1], -2.9f, wind); P.elb[1] = lerpTo(P.elb[1], -1.7f, wind);
        P.shP[0] = lerpTo(P.shP[0], -1.0f, wind); P.elb[0] = lerpTo(P.elb[0], -0.4f, wind);
        P.twist += 0.45f * wind; P.lean -= 0.25f * wind; P.headP -= 0.2f * wind;
        P.shP[1] = lerpTo(P.shP[1], -0.35f, strike); P.elb[1] = lerpTo(P.elb[1], -0.1f, strike);
        P.shP[0] = lerpTo(P.shP[0], 0.7f, strike);
        P.twist -= 0.55f * strike; P.lean += 0.5f * strike;
        P.hip[0] -= 0.6f * strike; P.knee[0] += 0.4f * strike; P.knee[1] += 0.35f * strike; P.bob -= 0.12f * strike;
    } else if (e.kind == EK_THROWER) {
        // 투척병: 팔을 등 뒤로 크게 젖히고(예비, 던지기 0.6초 전부터) 앞으로 채찍처럼 뿌린다
        float wind = e.shootCd < 0.6f ? ease(1.0f - e.shootCd / 0.6f) : 0.0f;
        P.shP[1] = lerpTo(P.shP[1], 2.5f, wind); P.elb[1] = lerpTo(P.elb[1], -1.6f, wind); P.shR[1] += 0.3f * wind;
        P.shP[0] = lerpTo(P.shP[0], -1.4f + aimPitch * -0.5f, wind); P.elb[0] = lerpTo(P.elb[0], -0.15f, wind);
        P.twist += 0.65f * wind; P.lean -= 0.28f * wind;
        P.hip[0] -= 0.45f * wind; P.knee[1] += 0.45f * wind;
        P.shP[1] = lerpTo(P.shP[1], -1.7f, k); P.elb[1] = lerpTo(P.elb[1], -0.1f, k);
        P.twist -= 0.7f * k; P.lean += 0.45f * k; P.hip[0] -= 0.4f * k; P.knee[0] += 0.4f * k;
    } else if (e.kind == EK_SNIPER) {
        // 저격수: 웅크려 앉아 긴 총을 어깨에 대고 겨눈다. 쏘면 크게 튕긴다
        float a = ease(std::max(e.aimT, e.atkT > 0.0f ? 1.0f : 0.0f));
        P.shP[1] = lerpTo(P.shP[1], -1.45f - aimPitch, a); P.elb[1] = lerpTo(P.elb[1], -0.35f, a); P.shR[1] = lerpTo(P.shR[1], -0.25f, a);
        P.shP[0] = lerpTo(P.shP[0], -1.35f - aimPitch, a); P.elb[0] = lerpTo(P.elb[0], -0.25f, a); P.shR[0] = lerpTo(P.shR[0], -0.6f, a);
        P.twist += 0.35f * a; P.headP = lerpTo(P.headP, 0.2f - aimPitch, a);
        for (int i = 0; i < 2; ++i) { P.hip[i] = lerpTo(P.hip[i], -0.45f - 0.4f * i, a); P.knee[i] = lerpTo(P.knee[i], 0.9f + 0.6f * i, a); }
        P.bob -= 0.22f * a;
        P.shP[1] -= 0.7f * k; P.shP[0] -= 0.6f * k; P.lean -= 0.35f * k; P.headP -= 0.3f * k;
    } else {
        // 사수: 권총을 한 팔로 쭉 뻗어 겨누고 다른 손으로 받친다. 쏘면 팔이 위로 튀었다 내려온다
        float a = ease(e.aimT);
        P.shP[1] = lerpTo(P.shP[1], -1.5f - aimPitch, a); P.elb[1] = lerpTo(P.elb[1], -0.05f, a); P.shR[1] = lerpTo(P.shR[1], -0.12f, a);
        P.shP[0] = lerpTo(P.shP[0], -1.1f - aimPitch, a * 0.7f); P.elb[0] = lerpTo(P.elb[0], -1.0f, a * 0.7f); P.shR[0] = lerpTo(P.shR[0], -0.5f, a * 0.7f);
        P.twist += 0.3f * a; P.headP -= aimPitch * a * 0.6f;
        P.shP[1] -= 0.75f * k; P.elb[1] -= 0.35f * k; P.lean -= 0.15f * k; P.headP -= 0.15f * k;
    }
    // 맞고 살아남으면 맞은 방향으로 젖혀졌다 용수철처럼 돌아온다
    if (e.hitT > 0.0f) {
        float h = spring(e.hitT);
        glm::vec3 f(sinf(e.yaw), 0, cosf(e.yaw)), r(cosf(e.yaw), 0, -sinf(e.yaw));
        float dz = glm::dot(e.hitDir, f), dx = glm::dot(e.hitDir, r);
        P.lean += dz * 0.7f * h; P.side -= dx * 0.5f * h; P.headP += dz * 0.6f * h; P.twist += dx * 0.4f * h;
        for (int i = 0; i < 2; ++i) { P.shR[i] += 0.7f * h; P.shP[i] -= 0.5f * h; P.knee[i] += 0.3f * h; }
    }
    // 공중에 뜨거나 떨어질 때(밀려서 떨어지기, 띄워짐): 팔다리를 허우적대며 뒤로 넘어간다
    float air = ease(e.animAir);
    if (air > 0.0f) {
        float w = sinf(globalTime * 13.0f + e.strafe);
        P.lean = lerpTo(P.lean, -0.45f, air);
        for (int i = 0; i < 2; ++i) {
            float s = i == 0 ? 1.0f : -1.0f;
            P.shP[i] = lerpTo(P.shP[i], -2.2f + 0.6f * w * s, air); P.shR[i] = lerpTo(P.shR[i], 1.2f, air); P.elb[i] = lerpTo(P.elb[i], -0.8f, air);
            P.hip[i] = lerpTo(P.hip[i], -0.8f + 0.5f * w * s, air); P.knee[i] = lerpTo(P.knee[i], 1.1f, air);
        }
    }
    // 솟아오르는 중: 웅크린 채 나와서 일어선다
    return P;
}

EnemyRig enemyRig(const Enemy& e) {
    EnemyRig r;
    r.root = glm::translate(glm::mat4(1.0f), e.pos);
    r.root = glm::rotate(r.root, e.yaw, glm::vec3(0, 1, 0));
    r.root = glm::scale(r.root, glm::vec3(enemyScale(e) * ENEMY_SIZE));
    const Pose P = enemyPose(e);
    const glm::vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
    glm::mat4 pel = glm::rotate(glm::rotate(glm::translate(r.root, glm::vec3(0, 1.08f + P.bob, 0)), P.lean, X), P.side, Z);
    glm::mat4 chest = glm::rotate(glm::rotate(pel, P.twist, Y), P.chestP, X);
    r.part[EP_PELVIS] = pel;
    r.part[EP_CHEST] = chest;
    r.part[EP_HEAD] = glm::rotate(glm::translate(chest, glm::vec3(0, 0.58f, 0)), P.headP, X);
    for (int i = 0; i < 2; ++i) {
        float s = i == 0 ? -1.0f : 1.0f;
        glm::mat4 ua = glm::rotate(glm::rotate(glm::translate(chest, glm::vec3(0.25f * s, 0.45f, 0)), P.shP[i], X), P.shR[i] * s, Z);
        glm::mat4 fa = glm::rotate(glm::translate(ua, glm::vec3(0, -0.36f, 0)), P.elb[i], X);
        r.part[EP_UARM + i] = ua;
        r.part[EP_FARM + i] = fa;
        r.part[EP_HAND + i] = glm::rotate(glm::translate(fa, glm::vec3(0, -0.33f, 0)), -0.15f, X);
        glm::mat4 th = glm::rotate(glm::rotate(glm::translate(pel, glm::vec3(0.1f * s, -0.1f, 0)), P.hip[i], X), (0.04f + P.hipR[i]) * s, Z);
        glm::mat4 sh = glm::rotate(glm::translate(th, glm::vec3(0, -0.47f, 0)), P.knee[i], X);
        r.part[EP_THIGH + i] = th;
        r.part[EP_SHIN + i] = sh;
        r.part[EP_FOOT + i] = glm::rotate(glm::translate(sh, glm::vec3(0, -0.46f, 0)), -(P.hip[i] + P.knee[i] + P.lean) * 0.6f, X);
    }
    // 손에 든 것: 방패는 가슴 앞, 나머지는 오른손 (손의 -Y = 손가락 끝 방향)
    r.prop = e.kind == EK_SHIELD ? glm::translate(chest, glm::vec3(-0.04f, 0.2f, 0.3f + P.prop))
                                 : glm::translate(r.part[EP_HAND + 1], glm::vec3(0, -0.09f, 0.0f));
    return r;
}

glm::vec3 enemyMuzzle(const Enemy& e) {
    EnemyRig r = enemyRig(e);
    return glm::vec3(r.prop * glm::vec4(0, e.kind == EK_SNIPER ? -0.95f : -0.22f, 0.04f, 1));
}

// 적 소리는 모든 종류가 유리 깨짐 하나 (assets/sounds/enemy/glassN, tools/glass_sounds.py): 죽음은 그대로, 자폭은 낮게, 맞음·막음은 작고 높게
// 많이 맞고 많이 죽어도 시끄럽지 않게: 직전 소리와 gap 초 넘게 떨어지고, window 초 안에 N 개까지만 낸다
template <int N>
static void enemySound(float (&recent)[N], float gap, float window, const Enemy& e, float volume, float pitch) {
    int oldest = 0;
    float newest = -1e9f;
    for (int i = 0; i < N; ++i) {
        if (recent[i] < recent[oldest]) oldest = i;
        newest = std::max(newest, recent[i]);
    }
    if (globalTime - newest < gap || globalTime - recent[oldest] < window) return;
    recent[oldest] = globalTime;
    playSoundAt("enemy/glass", e.pos + glm::vec3(0, 1.2f, 0), volume, pitch * frand(0.92f, 1.08f));
}
static float hitSoundT[3] = { -1e9f, -1e9f, -1e9f }, deathSoundT[4] = { -1e9f, -1e9f, -1e9f, -1e9f };

// 죽으면 15조각이 각각 그 자리에서 쪼개져 날아간다: 조각마다 파편 몇 개를 그 조각의 상자 안에 뿌리고 맞은 방향 + 몸 바깥으로
void killEnemy(Enemy& e, glm::vec3 hitDir) {
    e.alive = false;
    if (e.kind == EK_MIRROR) return;    // 보스 거울: 죽지 않고 거울 1 피해로 바뀐다 (updateBoss 가 읽고 되살린다)
    ++kills;
    onEnemyKilledItems(e.pos);
    const glm::vec3 skin = e.rusher ? M_RUSHER.color : M_ENEMY.color, glow = e.rusher ? M_RUSHER_VISOR.color : M_VISOR.color;
    const float blast = e.kind == EK_BOMBER && e.atkT > 0.0f ? 2.2f : 1.0f;     // 자폭은 더 세게 흩어진다
    enemySound(deathSoundT, 0.03f, 0.3f, e, 1.0f, blast > 1.0f ? 0.7f : 1.0f);
    auto push = [&](glm::vec3 p, glm::vec3 out, float size, bool isGlow) {
        Shard s;
        s.pos = p;
        s.vel = (hitDir * frand(2.0f, 7.0f) + out * frand(1.0f, 3.5f) + glm::vec3(frand(-1.5f, 1.5f), frand(0.5f, 4.0f), frand(-1.5f, 1.5f))) * blast;
        s.axis = glm::normalize(glm::vec3(frand(-1, 1), frand(-1, 1), frand(-1, 1)) + glm::vec3(0.001f));
        s.angle = frand(0, 6.28f);
        s.angVel = frand(3, 14);
        s.size = size;
        s.life = frand(6, 9);
        s.glow = isGlow;
        s.color = isGlow ? glow : skin * (frand(0, 1) < 0.5f ? 1.0f : 0.45f);
        shards.push_back(s);
    };
    if (e.drone) {
        glm::vec3 c = e.pos + glm::vec3(0, DRONE_Y + 2.0f * (1.0f - glm::clamp(e.spawnT, 0.0f, 1.0f)), 0);
        for (int i = 0; i < 40; ++i) {
            glm::vec3 o(frand(-0.4f, 0.4f), frand(-0.35f, 0.35f), frand(-0.4f, 0.4f));
            push(c + o, glm::normalize(o + glm::vec3(0.001f)), frand(0.08f, 0.24f), i < 5);
        }
    } else {
        EnemyRig r = enemyRig(e);
        const glm::vec3 center = glm::vec3(r.part[EP_CHEST][3]);
        for (int p = 0; p < EP_COUNT; ++p) {
            const glm::vec3 h = ENEMY_PART_H[p];
            const int n = p <= EP_HEAD ? 6 : 3;     // 몸통·머리는 크니까 더 많이
            for (int i = 0; i < n; ++i) {
                glm::vec3 local = ENEMY_PART_C[p] + glm::vec3(frand(-1, 1), frand(-1, 1), frand(-1, 1)) * h;
                glm::vec3 w = glm::vec3(r.part[p] * glm::vec4(local, 1));
                glm::vec3 out = w - center;
                push(w, glm::length(out) > 0.01f ? glm::normalize(out) : glm::vec3(0, 1, 0),
                     std::max(h.x, h.z) * frand(1.2f, 2.2f), p == EP_HEAD && i == 0);
            }
        }
    }
    if (shards.size() > 900) shards.erase(shards.begin(), shards.begin() + (shards.size() - 900));
}

bool shieldBlocks(const Enemy& e, glm::vec3 hitDir) {
    // 공격이 방패병의 정면(앞 120도)으로 들어오면 막힌다. 옆·뒤에서는 맞는다
    return e.kind == EK_SHIELD && e.alive && glm::dot(glm::normalize(glm::vec3(hitDir.x, 0, hitDir.z) + glm::vec3(0.0001f)),
                                                      glm::vec3(sinf(e.yaw), 0, cosf(e.yaw))) < (e.elite ? -0.2f : -0.5f);   // 강화형은 큰 방패라 더 넓게 막는다
}

void damageEnemy(Enemy& e, float dmg, glm::vec3 hitDir) {
    if (!e.alive) return;
    if (shieldBlocks(e, hitDir)) {
        e.hitT = 0.5f; e.hitDir = hitDir;
        enemySound(hitSoundT, 0.07f, 0.4f, e, 0.4f, 1.7f);
        spawnSparks(glm::vec3(enemyRig(e).prop[3]), glm::vec3(0.7f, 0.85f, 1.0f), 6, 3.0f);
        return;
    }
    e.hp -= dmg;
    if (e.hp <= 0.0f) killEnemy(e, hitDir);
    else { e.hitT = 1.0f; e.hitDir = hitDir; enemySound(hitSoundT, 0.07f, 0.4f, e, 0.35f, 1.4f); }
}

bool godMode = false;

static void applyPlayerDamage(bool environmental) {
    if (godMode) return;
    if (player.dead || player.hurtT > 0.5f) return;    // 맞은 직후 약 0.3초 무적 (여럿에게 한꺼번에 맞아 즉사하지 않게)
    const AbilityDef* ability = curAbility();
    if (ability && ability->damageImmune && ability->damageImmune()) return;
    if (environmental && ability && ability->onEnvironmentTick && ability->onEnvironmentTick()) return;
    if (player.bonusHp > 0) --player.bonusHp;
    else --player.hp;
    player.hurtT = 1.0f;
    if (player.hp <= 0) {
        player.hp = 0;
        player.dead = true;
        player.deadT = 0.0f;
    }
}

void hurtPlayer() { applyPlayerDamage(false); }
void hurtPlayerFromEnvironment() { applyPlayerDamage(true); }

void firePlayer() {
    glm::vec3 eye = eyePosition(), fwd = forwardDir();
    const glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
    glm::vec3 up = glm::cross(right, fwd);
    glm::vec3 muzzle = eye + right * 0.2f - up * 0.16f + fwd * 0.7f;
    float tWall;
    glm::vec3 far = eye + fwd * 80.0f;
    segmentBlocked(eye, far, &tWall);
    glm::vec3 aim = eye + fwd * (80.0f * std::min(tWall, 1.0f));
    const glm::vec3 direction = glm::normalize(aim - muzzle);
    bullets.push_back({muzzle, direction * stats.bulletSpeed, true, true, 3.0f});
    player.fireCd = stats.fireInterval;
    player.recoil = 1.0f;
    playSound("base/shot", 0.55f, frand(0.95f, 1.05f));
    player.muzzleT = 0.05f;
}

// 플레이어와 상자: 발밑(계단 높이 안)은 바닥이 받고, 몸에 걸치면 옆으로 민다.
// 머리 위 판에 아래에서 박혔으면(박힌 깊이가 옆으로 빠질 거리보다 얕으면) 아래로 민다 → 큰 판 끝으로 순간이동하지 않는다
const float MOVE_STEP = 0.3f;   // 한 번에 움직이는 최대 거리 (가장 얇은 벽 0.5m 보다 작게)
static void collidePlayer(float R, float height) {
    for (int i : nearBoxes(player.pos - glm::vec3(R + 0.5f, 0, R + 0.5f), player.pos + glm::vec3(R + 0.5f, height, R + 0.5f))) {
        const Box& b = boxes[i];
        if (!b.solid) continue;
        glm::vec3 mn = b.bmin(), mx = b.bmax();
        if (!(mx.y > player.pos.y + STEP_H && mn.y < player.pos.y + height) || !circleOverlapsBoxXZ(player.pos, R, b)) continue;
        float down = player.pos.y + height - mn.y;
        float side = std::min(std::min(player.pos.x + R - mn.x, mx.x - (player.pos.x - R)), std::min(player.pos.z + R - mn.z, mx.z - (player.pos.z - R)));
        if (mn.y > player.pos.y + height * 0.5f && down < side) {
            player.pos.y -= down;
            player.vel.y = std::min(player.vel.y, 0.0f);
        } else {
            pushOutCircle(player.pos, R, b);
        }
    }
}

void updatePlayer(float dt) {
    player.hurtT = std::max(0.0f, player.hurtT - dt * 1.5f);
    player.landDip = std::max(0.0f, player.landDip - dt * 1.2f);
    player.recoil = std::max(0.0f, player.recoil - dt * 7.0f);
    player.fireCd -= dt;
    player.muzzleT -= dt;
    if (player.dead) { player.deadT += dt; return; }

    // 1인칭 스윙 연출: 빠를수록 시야각이 넓어지고, 줄에 매달리면 줄 쪽으로 화면이 기운다
    {
        float spd = glm::length(player.vel);
        glm::vec3 rightH(cosf(player.yaw), 0, sinf(player.yaw));
        float roll = 0.0f;
        if (grap.active && !grap.onTrain) {
            glm::vec3 toA = grap.anchor - eyePosition();
            toA.y = 0.0f;
            if (glm::length(toA) > 0.5f) roll = glm::dot(glm::normalize(toA), rightH) * 0.22f * std::min(1.0f, spd / 15.0f);
        }
        float fovAdd = player.onGround ? 0.0f : glm::clamp((spd - 8.0f) * 0.7f, 0.0f, 18.0f);
        float k = std::min(1.0f, 5.0f * dt);
        player.camRoll += (roll - player.camRoll) * k;
        player.camFov += (fovAdd - player.camFov) * k;
    }

    glm::vec3 f(sinf(player.yaw), 0, -cosf(player.yaw)), r(cosf(player.yaw), 0, sinf(player.yaw));
    glm::vec3 wish(0.0f);
    if (glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS) wish += f;
    if (glfwGetKey(gWindow, GLFW_KEY_S) == GLFW_PRESS) wish -= f;
    if (glfwGetKey(gWindow, GLFW_KEY_D) == GLFW_PRESS) wish += r;
    if (glfwGetKey(gWindow, GLFW_KEY_A) == GLFW_PRESS) wish -= r;
    // 변신 중엔 Shift 도 달리기 (기본 상태의 Shift 는 불릿타임)
    bool shiftKey = glfwGetKey(gWindow, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    const AbilityDef* ab = curAbility();
    const float bodyScale = currentBodyScale();
    const float bodyRadius = PLAYER_R * bodyScale, bodyHeight = PLAYER_H * bodyScale;
    bool sprintSlide = ab && ab->sprintSlide;
    bool sprint = glfwGetKey(gWindow, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || (sprintSlide && shiftKey);
    float speed = (sprint ? 8.5f * stats.sprintMul : 5.5f) * stats.moveMul;
    if (ab && ab->moveMul) speed *= ab->moveMul();
    if (glm::length(wish) > 0.01f) wish = glm::normalize(wish) * speed;

    // 우클릭을 누르는 순간 줄을 쏘고, 떼면 놓는다
    bool hold = !wheelOpen && (glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS || testGrapple) && !abilityOwns(AK_RMB);   // 능력이 우클릭을 가져가면 웹스윙 없음
    if (hold && !grappleWasDown) tryGrapple();
    if (!hold && grap.active) {
        // 스윙 중에 놓으면 진행 방향 + 위로 살짝 튕겨 나간다 (다음 줄을 걸 시간을 번다)
        if (!grap.onTrain && !grap.portal && glm::length(player.vel) > 8.0f)
            player.vel += (glm::normalize(player.vel) * 3.0f + glm::vec3(0, 5.0f, 0)) * stats.releasePop;
        playSound("base/web_release", 0.5f, frand(0.95f, 1.05f));
        releaseGrapple();
    }
    grappleWasDown = hold;
    // 줄에 매달린 상태에서 Space를 누르는 순간 대쉬
    static bool spaceWasDown = false;
    bool space = glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    if (space && !spaceWasDown && grap.active) ropeDash();
    spaceWasDown = space;
    if (grap.active && grap.onTrain) {
        updateTrainRide(dt);
        return;
    }
    if (grap.active && grap.portal) {
        // 포털로 끌려간다: 중력 없이 곧게. 포털 안에 들어가면 updatePortals 가 다음 방으로 보낸다
        glm::vec3 to = grap.anchor - (player.pos + glm::vec3(0, 0.9f, 0));
        float L = glm::length(to);
        if (L < 1.0f) { releaseGrapple(); return; }     // 바닥·천장 포털은 몸 중심이 이보다 가까이 못 간다
        player.vel = to / L * PORTAL_ZIP_SPEED;
        player.pos += to / L * std::min(L, PORTAL_ZIP_SPEED * dt);
        const glm::vec3 RH = roomHalf();
        player.pos.x = glm::clamp(player.pos.x, -RH.x + PLAYER_R, RH.x - PLAYER_R);
        player.pos.z = glm::clamp(player.pos.z, -RH.z + PLAYER_R, RH.z - PLAYER_R);
        player.pos.y = glm::clamp(player.pos.y, ROOM_C.y - RH.y, ROOM_C.y + RH.y - PLAYER_H - 0.05f);
        player.onGround = false;
        return;
    }

    glm::vec2 hv(player.vel.x, player.vel.z), target(wish.x, wish.z);
    if (player.onGround && slideT > 0.0f) {
        // 슬라이드: 조작은 안 듣고 미끄러지며 점점 느려진다
        slideT -= dt;
        hv = glm::vec2(slideVel.x, slideVel.z);
        slideVel *= std::max(0.0f, 1.0f - 1.6f * dt);
    } else if (player.onGround) {
        hv += (target - hv) * std::min(1.0f, 14.0f * dt);
    } else if (glm::length(target) > 0.01f) {
        // 공중에서는 원하는 방향으로만 가속하고 속도를 깎지 않는다 → 스윙 관성이 유지된다
        glm::vec2 wd = glm::normalize(target);
        float add = speed - glm::dot(hv, wd);
        if (add > 0.0f) hv += wd * std::min(add, 12.0f * dt);
    }
    if (player.onGround && ab && ab->groundVelocity) hv = ab->groundVelocity(dt, target, hv);
    player.vel.x = hv.x;
    player.vel.z = hv.y;
    if (player.onGround && glm::length(hv) > 0.5f) player.bobPhase += dt * glm::length(hv) * 1.5f;

    if (player.onGround && glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS) {
        player.vel.y = stats.jump * (ab && ab->jumpMul ? ab->jumpMul() : 1.0f);
        player.onGround = false;
        slideT = 0.0f;      // 슬라이드 중 점프 = 캔슬 (미끄러지던 속도는 그대로 갖고 뜬다)
    }
    player.vel.y = std::max(player.vel.y - 18.0f * dt, -30.0f);
    if (ab && ab->flightVelocity) ab->flightVelocity(dt, wish, player.vel);
    if (ab && ab->motionVelocity) player.vel = ab->motionVelocity(dt, player.vel);

    // 잘게 나눠 움직인다 (빠른 스윙에도 얇은 벽·바닥을 건너뛰지 않게): 조각마다 벽 밀어내기, 내려가는 중이면 바닥 착지
    {
        glm::vec3 move = player.vel * dt;
        int steps = std::max(1, (int)ceilf(glm::length(move) / MOVE_STEP));
        for (int k = 0; k < steps; ++k) {
            player.pos += move / (float)steps;
            collidePlayer(bodyRadius, bodyHeight);
            if (move.y < 0.0f) {
                float g = groundHeightAt(player.pos, PLAYER_R * 0.7f);
                if (player.pos.y < g) { player.pos.y = g; move.y = 0.0f; player.vel.y = std::max(player.vel.y, 0.0f); }
            }
        }
    }
    if (grap.active) {
        // 줄 제약: 손과 고정점 거리가 줄 길이를 넘지 못한다. 줄 길이는 건 순간 그대로, 진자처럼 흔들린다
        glm::vec3 d = player.pos + glm::vec3(0, 1.5f, 0) - grap.anchor;
        float L = glm::length(d);
        if (L > grap.len) {
            glm::vec3 n = d / L;
            player.pos -= n * (L - grap.len);
            float vr = glm::dot(player.vel, n);
            if (vr > 0.0f) player.vel -= n * vr;
            // 줄이 팽팽할 때: 중력을 더 걸어 묵직하게 떨어지고, 아래쪽 호에서 진행 방향으로 가속해 스윙이 죽지 않는다
            player.vel.y -= 10.0f * dt;
            glm::vec3 vt = player.vel - n * glm::dot(player.vel, n);
            float vtl = glm::length(vt);
            if (vtl > 1.0f && vtl < stats.swingMax) player.vel += vt / vtl * (stats.pump * std::max(0.0f, -n.y) * dt);
            // WASD 조종: 줄 방향 성분을 뺀 흔들림 방향으로만 힘을 준다 (줄을 당기거나 늘이지 않고 궤도만 바꿈)
            if (glm::length(wish) > 0.01f) {
                glm::vec3 wd = glm::normalize(wish);
                glm::vec3 wt = wd - n * glm::dot(wd, n);
                // 최고 속도를 넘으면 더 빨라지는 쪽으로는 안 밀고, 방향 트는 힘만 남긴다
                if (glm::length(player.vel) < stats.swingMax || glm::dot(player.vel, wt) < 0.0f) player.vel += wt * (stats.steer * dt);
                else player.vel += (wt - glm::normalize(player.vel) * glm::dot(wt, glm::normalize(player.vel))) * (stats.steer * dt);
            }
        }
        // 호 아래쪽에서 바닥에 닿기 직전일 때만 줄을 조금씩 짧게 해 발이 바닥 위로 지나가게 한다.
        // 한 번에 줄이면 먼 타점에 걸었을 때 앞으로 순간이동하므로 초당 12 까지만
        float ground = groundHeightAt(player.pos, bodyRadius * 0.7f);
        float maxLen = grap.anchor.y - 1.5f - ground - 0.8f;
        glm::vec3 da = player.pos + glm::vec3(0, 1.5f, 0) - grap.anchor;
        bool nearBottom = da.y < -0.7f * glm::length(da) && player.pos.y - ground < 2.0f;
        if (nearBottom && maxLen > 2.5f && grap.len > maxLen) grap.len = std::max(maxLen, grap.len - 12.0f * dt);
    }
    collidePlayer(bodyRadius, bodyHeight);       // 줄에 당겨진 뒤 한 번 더
    // 방 경계: 막힌 면은 막고, 열린 방의 하늘 쪽은 반대편에서 다시 떨어진다
    int outFace = -1;
    if (wrapInRoom(player.pos, player.vel, bodyRadius, bodyHeight, &outFace)) {
        // 방을 깬 뒤라면, 하늘로 나간 그 면 너머 방으로 간다 (열린 방은 면 전체가 포털. 바닥으로 떨어지면 아래 방)
        if (outFace >= 0 && portalsOn() && roomCleared[currentCell] && landedHere) {
            int target = portalTarget(FACE_DIRS[outFace]);
            if (target >= 0) { portalTravel(target, FACE_DIRS[outFace]); return; }
        }
        releaseGrapple();       // 줄 고정점이 방 반대편이 되므로 놓는다
        float sp = glm::length(player.vel);
        if (sp > VOID_WRAP_MAX_SPEED) player.vel *= VOID_WRAP_MAX_SPEED / sp;
        fadeT = 0.35f;
        fadeColor = glm::vec3(0.75f, 0.85f, 1.0f);
        if (++voidWraps >= VOID_WRAP_LIMIT) {
            // 줄을 못 걸고 계속 떨어지면 마지막으로 서 있던 곳으로 돌아오고 한 칸 다친다
            // 마지막 땅이 이 방 것이 아니면(방을 옮긴 직후) 가까운 디딜 곳을 찾는다
            if (groundHeightAt(lastSafePos + glm::vec3(0, 0.3f, 0), PLAYER_R) < lastSafePos.y - 0.5f) lastSafePos = findSafeSpot(lastSafePos);
            player.pos = lastSafePos;
            player.vel = glm::vec3(0.0f);
            voidWraps = 0;
            hurtPlayer();
            fadeT = 1.0f;
            bannerText = "LOST IN THE VOID";
            bannerT = 1.5f;
        }
    }

    float ground = groundHeightAt(player.pos, bodyRadius * 0.7f);
    bool wasGround = player.onGround;
    if (player.pos.y <= ground + 0.001f || (!grap.active && wasGround && player.vel.y <= 0.0f && player.pos.y - ground < 0.25f)) {
        if (!wasGround && player.vel.y < -6.0f) player.landDip = 0.18f;
        player.pos.y = ground;
        player.vel.y = 0.0f;
        player.onGround = true;
        landedHere = true;
        voidWraps = 0;
        lastSafePos = player.pos;
        // 변신 중 Shift 를 누른 채 착지하면 그 기세로 슬라이드
        float hs = glm::length(glm::vec2(player.vel.x, player.vel.z));
        if (!wasGround && sprintSlide && shiftKey && hs > 3.0f) {
            slideT = 0.6f;
            slideVel = glm::vec3(player.vel.x, 0, player.vel.z) / hs * std::max(hs * 1.15f, 11.0f);
        }
    } else {
        player.onGround = false;
    }

    if (abilityOwns(AK_LMB)) return;    // 능력이 좌클릭을 가져가면 사격 없음
    bool fire = !wheelOpen && glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    if (fire && player.fireCd <= 0.0f) firePlayer();
}

static const AbilityDecoy* currentDecoy() {
    const AbilityDef* ability = curAbility();
    return ability && ability->enemyDecoy ? ability->enemyDecoy() : nullptr;
}

// 공 r 이 상자에 박혔으면 가장 얕은 쪽으로 밀어낸다 (드론)
static void pushOutSphere(glm::vec3& c, float r, const Box& b) {
    glm::vec3 mn = b.bmin(), mx = b.bmax();
    glm::vec3 d = c - glm::clamp(c, mn, mx);
    float L = glm::length(d);
    if (L > 1e-4f) { if (L < r) c += d / L * (r - L); return; }
    int ax = 0;
    float best = 1e9f, sgn = 1.0f;
    for (int k = 0; k < 3; ++k) {
        if (c[k] - mn[k] < best) { best = c[k] - mn[k]; ax = k; sgn = -1.0f; }
        if (mx[k] - c[k] < best) { best = mx[k] - c[k]; ax = k; sgn = 1.0f; }
    }
    c[ax] = sgn > 0.0f ? mx[ax] + r : mn[ax] - r;
}

// 드론: 중력 없이 떠다닌다. 파랑 = 다가와 자폭, 빨강 = 위쪽에서 맴돌며 쏜다
static void updateDrone(Enemy& e, float dt, int& enemyBullets) {
    const float moveDt = dt * (e.enlargedUntil > globalTime ? 0.40f : 1.0f);
    e.walkT += moveDt;
    glm::vec3 c = e.pos + glm::vec3(0, DRONE_Y, 0);
    const AbilityDecoy* decoy = currentDecoy();
    const glm::vec3 playerHead = eyePosition();
    const glm::vec3 head = decoy ? decoy->pos + glm::vec3(0, decoy->height * 0.65f, 0) :
        player.pos + glm::vec3(0, 1.45f, 0);
    glm::vec3 to = head - c;
    float d = glm::length(to);
    glm::vec3 dir = d > 0.01f ? to / d : glm::vec3(0, 0, 1);
    e.yaw = atan2f(dir.x, dir.z);
    if (e.rusher) {
        if (e.atkT > 0.0f) {
            // 불이 깜박이는 동안(DRONE_FUSE) 조금씩 따라붙다가 터진다. 그 사이 쏴서 떨어뜨리거나 멀어지면 산다
            e.atkT -= dt;
            c += dir * std::min(d, 3.0f * moveDt);
            if (e.atkT <= 0.0f) {
                if (decoy && glm::distance(head, c) < DRONE_BLAST_R) decoy->hit();
                if (!player.dead && glm::distance(playerHead, c) < DRONE_BLAST_R && !abilityBlocksHit(dir, nullptr)) hurtPlayer();
                spawnSparks(c, M_RUSHER_VISOR.color, 26, 9.0f);
                spawnSparks(c, glm::vec3(1.0f, 0.75f, 0.35f), 14, 6.0f);
                e.pos = c - glm::vec3(0, DRONE_Y, 0);
                killEnemy(e, -dir);
                return;
            }
        } else if (!player.dead) {
            glm::vec3 side = glm::cross(dir, glm::vec3(0, 1, 0));
            if (glm::length(side) > 0.01f) side = glm::normalize(side);
            c += (dir * DRONE_SPEED * (e.elite ? 1.4f : 1.0f) + side * (sinf(e.walkT * 5.0f + e.strafe * 2.0f) * 2.5f)) * moveDt;   // 조금 흔들며 곧장
            if (d < 2.4f) e.atkT = DRONE_FUSE;
        }
    } else {
        glm::vec3 flat(to.x, 0.0f, to.z);
        float fl = glm::length(flat);
        glm::vec3 fd = fl > 0.01f ? flat / fl : glm::vec3(0, 0, 1);
        glm::vec3 want = head - fd * 14.0f + glm::vec3(-fd.z, 0, fd.x) * (e.strafe * 6.0f) + glm::vec3(0, 5.0f + sinf(e.walkT * 0.9f + e.strafe) * 1.5f, 0);
        glm::vec3 m = want - c;
        float ml = glm::length(m);
        if (ml > 0.2f) c += m / ml * std::min(ml, 5.0f * moveDt);
        if (frand(0, 1) < dt * 0.3f) e.strafe = -e.strafe;
        glm::vec3 muzzle = c + dir * 0.6f;
        bool see = !segmentBlocked(muzzle, head);
        e.aimT = glm::clamp(e.aimT + (see ? dt * 2.0f : -dt), 0.0f, 1.0f);
        e.shootCd -= dt;
        if (e.shootCd <= 0.0f && see && !player.dead && e.aimT > 0.8f && enemyBullets < ENEMY_BULLET_CAP) {
            ++enemyBullets;
            glm::vec3 aim = (decoy ? head : player.pos + glm::vec3(0, 1.25f, 0)) +
                glm::vec3(frand(-0.4f, 0.4f), frand(-0.3f, 0.3f), frand(-0.4f, 0.4f));
            bullets.push_back({ muzzle, glm::normalize(aim - muzzle) * 15.0f, false, true, 6.0f });
            e.shootCd = frand(2.0f, 4.0f);
            spawnSparks(muzzle, glm::vec3(1.0f, 0.55f, 0.15f), 4, 1.5f);
        }
    }
    for (int i : nearBoxes(c - 0.6f, c + 0.6f))
        if (boxes[i].solid) pushOutSphere(c, 0.55f, boxes[i]);
    c = glm::clamp(c, ROOM_C - roomHalf() + 1.0f, ROOM_C + roomHalf() - 1.0f);
    e.pos = c - glm::vec3(0, DRONE_Y, 0);
}

void updateEnemies(float dt) {
    const AbilityDef* ability = curAbility();
    const bool hidden = ability && ability->hidesFromEnemies && ability->hidesFromEnemies();
    int enemyBullets = 0;
    for (const auto& b : bullets) enemyBullets += b.alive && !b.fromPlayer;
    std::vector<glm::vec3> before(enemies.size());
    for (size_t i = 0; i < enemies.size(); ++i) before[i] = enemies[i].pos;
    for (auto& e : enemies) {
        if (!e.alive || e.kind == EK_MIRROR) continue;     // 보스 거울은 updateBoss 가 옮긴다
        const float worldDt = dt;
        const float dt = worldDt * enemyTimeAt(e.pos + glm::vec3(0, ENEMY_H * 0.5f, 0));
        if (dt <= 0.0f) continue;
        const float moveDt = dt * (e.enlargedUntil > globalTime ? 0.40f : 1.0f);
        e.kick = std::max(0.0f, e.kick - dt * 2.2f);
        e.hitT = std::max(0.0f, e.hitT - dt * 2.5f);
        if (e.spawnT < 1.0f) {      // 조각이 모여 몸이 되는 중. 다 모이면 번쩍
            e.spawnT += dt * 0.8f;
            if (e.spawnT >= 1.0f) spawnSparks(e.pos + glm::vec3(0, e.drone ? DRONE_Y : ENEMY_H * 0.6f, 0), (e.rusher ? M_RUSHER_VISOR : M_VISOR).color, 14, 3.5f);
            continue;
        }
        if (e.frozenUntil > globalTime) continue;
        if (e.drone) {
            if (!hidden) updateDrone(e, dt, enemyBullets);
            continue;
        }

        // 방이 회전하면 적도 새 바닥으로 떨어진다
        e.vy = std::max(e.vy - 18.0f * dt, -30.0f);
        e.pos.y += e.vy * dt;
        float eg = groundHeightAt(e.pos, ENEMY_R * 0.7f);
        if (e.pos.y <= eg) { e.pos.y = eg; e.vy = 0.0f; }
        // 열린 방에서 하늘로 떨어지면 부서진다 (처치로 친다 → 밀어 떨어뜨려도 된다)
        const glm::vec3 RH = roomHalf();
        if (e.pos.y < ROOM_C.y - RH.y - 4.0f || e.pos.y > ROOM_C.y + RH.y + 4.0f || fabsf(e.pos.x) > RH.x + 4.0f || fabsf(e.pos.z) > RH.z + 4.0f) {
            killEnemy(e, glm::vec3(0, -1, 0));
            continue;
        }

        if (e.avoidUntil > globalTime) {
            const glm::vec2 away(e.pos.x - e.avoidFrom.x, e.pos.z - e.avoidFrom.z);
            if (glm::length(away) > 0.01f) {
                const glm::vec2 direction = glm::normalize(away);
                const glm::vec3 next = e.pos + glm::vec3(direction.x, 0, direction.y) * (5.5f * moveDt);
                const glm::vec3 mid(0, ENEMY_H * 0.5f, 0);
                if (!segmentBlocked(e.pos + mid, next + mid)) e.pos = next;
            }
            e.aimT = 0.0f;
            continue;
        }
        if (hidden) continue;
        const AbilityDecoy* decoy = currentDecoy();
        const glm::vec3 target = decoy ? decoy->pos : player.pos;
        const float targetHeight = decoy ? decoy->height : PLAYER_H;
        glm::vec3 toP = target - e.pos;
        toP.y = 0;
        float dist = glm::length(toP);
        glm::vec3 dir = dist > 0.01f ? toP / dist : glm::vec3(0, 0, 1);
        e.yaw = atan2f(dir.x, dir.z);

        // 원거리형 걸음: 사수는 쏘기 직전에 멈춰 서고, 투척병은 더 멀리서, 저격수는 높은 자리에서 움직이지 않는다
        const float nearD = e.kind == EK_THROWER ? 8.0f : 6.0f, farD = e.kind == EK_THROWER ? 15.0f : 11.0f;
        const bool planted = e.kind == EK_SNIPER || (e.kind == EK_BASIC && e.shootCd < 0.9f && e.aimT > 0.5f) ||
                             (e.kind == EK_THROWER && e.shootCd < 0.6f);
        glm::vec3 move(0.0f);
        if (dist > farD) move = dir;
        else if (dist < nearD) move = -dir;
        else move = glm::vec3(-dir.z, 0, dir.x) * e.strafe * 0.7f;
        if (frand(0, 1) < dt * 0.4f) e.strafe = -e.strafe;
        if (glm::length(move) > 0.01f && !player.dead && !e.rusher && !planted) {
            e.pos += glm::normalize(move) * 2.3f * moveDt;
            e.walkT += moveDt;
        }
        for (int i : nearBoxes(e.pos - glm::vec3(1, 0, 1), e.pos + glm::vec3(1, ENEMY_H, 1))) {
            const Box& b = boxes[i];
            if (b.solid && b.bmax().y > e.pos.y + STEP_H && b.bmin().y < e.pos.y + ENEMY_H) pushOutCircle(e.pos, ENEMY_R, b);
        }

        if (e.rusher) {
            // 근접형: 곧장 달려와서, 가까우면 예비 동작(돌격병 0.4초 치켜들기, 방패병 0.45초 당기기) 뒤 친다. 그 사이 피하면 빗나간다
            // 자폭병: 붙으면 빛나며 BOMBER_FUSE 뒤 터진다 (그 사이 쏘면 그냥 부서진다)
            const bool shield = e.kind == EK_SHIELD, bomber = e.kind == EK_BOMBER;
            const float speed = (shield ? 3.2f : bomber ? 6.6f : 5.2f) * (e.elite ? 1.25f : 1.0f), reach = shield ? 1.9f : bomber ? 2.2f : 1.5f;
            float vdist = fabsf(target.y - e.pos.y);
            if (e.atkT > 0.0f) {
                e.atkT -= dt;
                if (bomber) e.pos += dir * std::min(dist * 0.5f, 2.0f) * dt;
                if (e.atkT <= 0.0f && bomber) {
                    glm::vec3 c = e.pos + glm::vec3(0, 1.2f, 0);
                    const float blastR = BOMBER_BLAST_R * (e.elite ? 1.5f : 1.0f);    // 강화 자폭병: 더 크게 터진다
                    const glm::vec3 head = decoy ? target + glm::vec3(0, targetHeight * 0.65f, 0) : eyePosition();
                    if (decoy && glm::distance(head, c) < blastR) decoy->hit();
                    if (!player.dead && glm::distance(eyePosition(), c) < blastR && !abilityBlocksHit(dir, nullptr)) hurtPlayer();
                    spawnSparks(c, M_RUSHER_VISOR.color, 30, 10.0f);
                    spawnSparks(c, glm::vec3(1.0f, 0.75f, 0.35f), 16, 6.0f);
                    e.atkT = 0.001f;        // killEnemy 가 자폭으로 알고 더 세게 흩뿌린다
                    killEnemy(e, -dir);
                    continue;
                }
                if (e.atkT <= 0.0f) {
                    e.atkT = 0.0f;
                    e.atkCd = 1.0f;
                    if (!player.dead && dist < reach + 0.5f && vdist < 1.6f) {
                        if (decoy) {
                            const glm::vec3 height(0, 1.0f, 0);
                            if (!segmentBlocked(e.pos + height, target + height)) decoy->hit();
                        } else if (!abilityBlocksHit(dir, nullptr)) {
                            hurtPlayer();
                            if (shield) player.vel += dir * 11.0f + glm::vec3(0, 4.0f, 0);    // 방패로 밀쳐 날린다
                        }
                    }
                    spawnSparks(e.pos + dir * 0.8f + glm::vec3(0, 1.0f, 0), glm::vec3(1.0f, 0.5f, 0.1f), 8, 3.0f);
                }
            } else if (!player.dead) {
                e.atkCd -= dt;
                if (dist < reach && vdist < 1.6f && e.atkCd <= 0.0f) e.atkT = bomber ? BOMBER_FUSE : shield ? 0.45f : 0.4f;
                else if (dist > 1.1f) {
                    e.pos += dir * speed * moveDt;
                    e.walkT += moveDt * speed / 3.25f;
                }
            }
            for (int i : nearBoxes(e.pos - glm::vec3(1, 0, 1), e.pos + glm::vec3(1, ENEMY_H, 1))) {
                const Box& b = boxes[i];
                if (b.solid && b.bmax().y > e.pos.y + STEP_H && b.bmin().y < e.pos.y + ENEMY_H) pushOutCircle(e.pos, ENEMY_R, b);
            }
            continue;
        }

        glm::vec3 muzzle = enemyMuzzle(e);
        const glm::vec3 aimAt = target + glm::vec3(0, decoy ? targetHeight * 0.65f : 1.25f, 0);
        bool see = !segmentBlocked(muzzle, target + glm::vec3(0, decoy ? targetHeight * 0.70f : 1.45f, 0));
        e.aimT = glm::clamp(e.aimT + (see ? dt * 2.0f : -dt), 0.0f, 1.0f);
        if (e.kind == EK_SNIPER) {
            // 레이저 조준선을 SNIPE_CHARGE 초 비춘 뒤 정확히 한 발. 시야가 끊기면 충전이 빠진다
            e.atkT = see && !player.dead ? e.atkT + dt : e.atkT > 0.0f ? std::max(0.0f, e.atkT - dt * 2.0f) : std::min(0.0f, e.atkT + dt);
            if (e.atkT >= snipeCharge(e) && enemyBullets < ENEMY_BULLET_CAP) {
                ++enemyBullets;
                bullets.push_back({ muzzle, glm::normalize(aimAt - muzzle) * 48.0f, false, true, 3.0f });
                e.atkT = -1.5f;     // 다음 조준까지 쉰다
                e.kick = 1.0f;
                spawnSparks(muzzle, glm::vec3(1.0f, 0.2f, 0.1f), 10, 3.0f);
            }
            continue;
        }
        e.shootCd -= dt;
        if (e.shootCd <= 0.0f && see && !player.dead && e.aimT > 0.8f && enemyBullets < ENEMY_BULLET_CAP) {
            ++enemyBullets;
            if (e.kind == EK_THROWER) {
                // 포물선: 거리에 맞춰 날아가는 시간을 정하고, 그 시간에 떨어질 만큼 위로 더 던진다
                const float g = 14.0f;
                glm::vec3 d = aimAt - muzzle;
                float T = glm::clamp(glm::length(glm::vec2(d.x, d.z)) / 13.0f, 0.35f, 1.6f);
                Bullet b{ muzzle, d / T + glm::vec3(0, 0.5f * g * T, 0), false, true, 5.0f };
                b.grav = g;
                b.look = 1 + e.var;
                bullets.push_back(b);
                if (e.elite) {      // 강화 투척병: 옆으로 벌려 하나 더
                    b.vel += glm::normalize(glm::vec3(-d.z, 0, d.x) + glm::vec3(0.0001f)) * 2.5f;
                    bullets.push_back(b);
                    ++enemyBullets;
                }
                e.shootCd = frand(2.4f, 3.8f);
            } else {
                const int shots = e.elite ? 3 : 1;     // 강화 사수: 3점사 (뒤 발일수록 더 흩어진다)
                for (int s = 0; s < shots; ++s)
                    bullets.push_back({ muzzle, glm::normalize(aimAt + glm::vec3(frand(-0.4f, 0.4f), frand(-0.3f, 0.3f), frand(-0.4f, 0.4f)) * (1.0f + s) - muzzle) * 15.0f, false, true, 6.0f });
                enemyBullets += shots - 1;
                e.shootCd = frand(2.5f, 5.0f);
                spawnSparks(muzzle, glm::vec3(1.0f, 0.25f, 0.15f), 4, 1.5f);
            }
            e.kick = 1.0f;
        }
    }

    for (size_t i = 0; i < enemies.size(); ++i)
        for (size_t j = i + 1; j < enemies.size(); ++j) {
            Enemy& a = enemies[i];
            Enemy& b = enemies[j];
            if (!a.alive || !b.alive) continue;
            glm::vec3 d = b.pos - a.pos;
            d.y = 0;
            float len = glm::length(d);
            if (len > 0.001f && len < ENEMY_R * 2.2f) {
                glm::vec3 push = d / len * (ENEMY_R * 2.2f - len) * 0.5f;
                const glm::vec3 centerOffset(0, ENEMY_H * 0.5f, 0);
                const bool holdA = enemyTimeAt(a.pos + centerOffset) <= 0.0f;
                const bool holdB = enemyTimeAt(b.pos + centerOffset) <= 0.0f;
                if (!holdA) a.pos -= push * (holdB ? 2.0f : 1.0f);
                if (!holdB) b.pos += push * (holdA ? 2.0f : 1.0f);
            }
        }
    const float animW = 1.0f - expf(-dt * 7.0f);
    for (size_t i = 0; i < before.size(); ++i) {
        Enemy& e = enemies[i];
        e.vel = dt > 1e-5f ? (e.pos - before[i]) / dt : glm::vec3(0.0f);
        e.animSp = lerpTo(e.animSp, glm::length(glm::vec2(e.vel.x, e.vel.z)), animW);
        e.animAir = lerpTo(e.animAir, glm::clamp((fabsf(e.vy) - 1.0f) / 6.0f, 0.0f, 1.0f), animW);
    }
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return !e.alive; }), enemies.end());
}

void updateBullets(float dt) {
    for (auto& b : bullets) {
        if (!b.alive) continue;
        const float bulletDt = b.fromPlayer ? dt : dt * enemyTimeAt(b.pos);
        if (bulletDt <= 0.0f) continue;
        b.life -= bulletDt;
        b.vel.y -= b.grav * bulletDt;
        glm::vec3 p0 = b.pos, p1 = b.pos + b.vel * bulletDt;

        float tWall;
        bool wall = segmentBlocked(p0, p1, &tWall);
        if (!b.fromPlayer) {
            const AbilityDef* ability = curAbility();
            if (ability && ability->enemyBulletBarrier) {
                const float barrier = ability->enemyBulletBarrier(p0, p1);
                if (barrier >= 0.0f && barrier <= 1.0f && barrier < tWall) {
                    tWall = barrier;
                    wall = true;
                }
            }
        }
        float tHitT = wall ? tWall : 1.0f;
        glm::vec3 dir = glm::normalize(b.vel);

        if (b.fromPlayer) {
            for (auto& e : enemies) {
                if (!e.alive || e.spawnT < 0.5f) continue;
                glm::vec3 end = p0 + (p1 - p0) * tHitT;
                const float scale = enemyScale(e);
                if (segHitsCylinder(p0, end, e.pos, ENEMY_R * scale, ENEMY_H * scale)) {
                    if (shieldBlocks(e, dir)) {     // 방패 정면: 튕겨 나간다
                        b.alive = false;
                        e.hitT = 0.5f; e.hitDir = dir;
                        spawnSparks(glm::vec3(enemyRig(e).prop[3]), glm::vec3(0.7f, 0.85f, 1.0f), 6, 3.0f);
                        break;
                    }
                    damageEnemy(e, 1.0f, dir);      // 돌연변이는 몇 발 버틴다
                    if (b.pierce > 0) --b.pierce;   // 관통: 이 적을 지나 계속 날아간다
                    else b.alive = false;
                    break;
                }
            }
        } else if (!player.dead) {
            glm::vec3 end = p0 + (p1 - p0) * tHitT;
            const bool hitsPlayer = segHitsCylinder(p0, end, player.pos, PLAYER_R, PLAYER_H);
            if (const AbilityDecoy* decoy = currentDecoy(); decoy &&
                segHitsCylinder(p0, end, decoy->pos, decoy->radius, decoy->height)) {
                const glm::vec3 decoyCenter = decoy->pos + glm::vec3(0, decoy->height * 0.5f, 0);
                const glm::vec3 playerCenter = player.pos + glm::vec3(0, PLAYER_H * 0.5f, 0);
                if (!hitsPlayer || glm::dot(decoyCenter - playerCenter, dir) <= 0.0f) {
                    decoy->hit();
                    b.alive = false;
                    continue;
                }
            }
            if (hitsPlayer) {
                if (abilityBlocksHit(dir, &b)) {
                    // 능력이 막았다. 되쏘지 않았으면(아직 적 총알이면) 사라진다
                    if (!b.fromPlayer) b.alive = false;
                    continue;
                }
                hurtPlayer();
                b.alive = false;
            }
        }
        if (b.alive && wall) {
            b.alive = false;
            if (b.look == 3) {      // 수류탄: 닿은 자리에서 터진다
                glm::vec3 c = p0 + (p1 - p0) * tWall;
                spawnSparks(c, glm::vec3(1.0f, 0.3f, 0.1f), 24, 8.0f);
                if (!player.dead && glm::distance(player.pos + glm::vec3(0, 1.0f, 0), c) < 2.6f && !abilityBlocksHit(dir, nullptr)) hurtPlayer();
            }
            spawnSparks(p0 + (p1 - p0) * tWall - dir * 0.05f, b.fromPlayer ? glm::vec3(0.7f, 0.95f, 1.0f) : glm::vec3(1.0f, 0.5f, 0.15f), 6, 3.0f);
        }
        b.pos = p1;
        if (b.life <= 0.0f) b.alive = false;
    }
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return !b.alive; }), bullets.end());
}

void updateDebris(float dt) {
    for (auto& s : shards) {
        s.life -= dt;
        s.vel.y -= 9.8f * dt;
        s.pos += s.vel * dt;
        s.angle += s.angVel * dt;
        float floorY = s.size * 0.35f;
        if (faceSolid[3] && s.pos.y < floorY) {    // 열린 방에서 아래가 하늘이면 바닥에 안 튕긴다
            s.pos.y = floorY;
            s.vel.y *= -0.3f;
            s.vel.x *= 0.7f;
            s.vel.z *= 0.7f;
            s.angVel *= 0.6f;
        }
    }
    shards.erase(std::remove_if(shards.begin(), shards.end(), [](const Shard& s) { return s.life <= 0.0f; }), shards.end());
    for (auto& s : sparks) {
        s.life -= dt;
        s.vel.y -= 9.8f * dt;
        s.pos += s.vel * dt;
    }
    sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s) { return s.life <= 0.0f; }), sparks.end());
}

// 방 26개를 다 깼으면 2.5초 뒤 조립 연출
static void checkAllCleared() {
    int cleared = 0;
    for (int c = 0; c < 27; ++c) cleared += c != HUB_CELL && roomCleared[c];
    if (cleared < 26 || hubBeacon || assembling || assembleIn > 0.0f) return;
    assembleIn = 2.5f;
    bannerText = "ALL ROOMS CLEAR - THE CUBE ASSEMBLES";
    bannerT = 2.5f;
}

static void completeRoom() {
    roomCleared[currentCell] = true;
    bannerText = "ROOM CLEAR - PORTALS OPEN";
    bannerT = 3.0f;
    recordAbilityRoomClear();
    checkAllCleared();
}

void debugClearRoom() {
    if (currentCell == HUB_CELL || player.dead || roomCleared[currentCell]) return;
    enemies.clear();
    bullets.clear();
    wave = ROOM_WAVES;
    completeRoom();
}

// 디버그 (Shift+6): 모든 방을 깬 것으로 → 조립 연출. 지금 전투 방이면 그 방도 클리어
void debugClearAllRooms() {
    if (player.dead) return;
    for (int c = 0; c < 27; ++c) if (c != currentCell) roomCleared[c] = true;
    if (!roomCleared[currentCell]) debugClearRoom();
    checkAllCleared();
}

void update(float realDt) {
    globalTime += realDt;
    fadeT = std::max(0.0f, fadeT - realDt * 1.4f);
    tunnelT = std::max(0.0f, tunnelT - realDt / 0.4f);
    arrivalHoleT = std::max(0.0f, arrivalHoleT - realDt * 0.7f);
    if (cubeView) { updateCubeView(realDt); return; }
    if (assembleIn > 0.0f && !player.dead && (assembleIn -= realDt) <= 0.0f) startAssembly();
    if (rotAnimActive) {
        rotAnimT += realDt / 1.1f;
        if (rotAnimT >= 1.0f) rotAnimActive = false;
        return;
    }
    helpT -= realDt;
    waveBannerT -= realDt;
    bannerT -= realDt;

    // 집중 모드: 세계 시간은 크게 느려지고, 플레이어는 덜 느려짐
    focusActive = !player.dead && !abilityOwns(AK_SHIFT) && focusEnergy > 0.02f &&
                  glfwGetKey(gWindow, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    if (focusActive) focusEnergy = std::max(0.0f, focusEnergy - realDt * stats.focusDrain);
    else focusEnergy = std::min(1.0f, focusEnergy + realDt * stats.focusRegen);
    float targetScale = player.dead ? 0.08f : (focusActive ? 0.1f : 1.0f);
    timeScale += (targetScale - timeScale) * std::min(1.0f, realDt * 8.0f);

    float worldDt = realDt * timeScale;
    float playerDt = realDt * (0.45f + 0.55f * timeScale);

    trainTime += worldDt;
    updatePlayer(playerDt);
    abilityUpdate(playerDt);
    updateArrow(worldDt);
    if (const RoomDef* rd = findRoom(currentCell)) if (rd->update) rd->update(worldDt);
    updateWheel();
    encounterBannerT -= realDt;
    updatePortals();
    updateEnemies(worldDt);
    updateBullets(worldDt);
    updateDebris(worldDt);
    updateBoss(worldDt);

    // 정해진 웨이브를 다 막으면 방 클리어 → 이 방의 포털이 열린다
    if (!roomCleared[currentCell] && !player.dead) {
        if (wave >= ROOM_WAVES && enemies.empty()) {
            completeRoom();
        } else if (wave < ROOM_WAVES && (int)enemies.size() <= WAVE_NEXT_AT && (wave > 0 || player.onGround)) {    // 첫 웨이브는 플랫폼에 발을 디딘 뒤에
            waveTimer -= realDt;
            if (waveTimer <= 0.0f) {
                spawnWave();
                waveTimer = 1.5f;
            }
        }
    }
    Grapple probe;
    grappleAimOK = !grap.active && !player.dead && !abilityOwns(AK_RMB) && (castGrapple(eyePosition(), forwardDir(), probe) || portalAim());
}

// 디버그: 앞 7m 에 종류 k 의 적을 하나 바로 세운다 (Ctrl+1~7)
void debugSpawnEnemy(int k) {
    glm::vec3 f = forwardDir();
    f.y = 0.0f;
    f = glm::length(f) > 0.01f ? glm::normalize(f) : glm::vec3(0, 0, -1);
    Enemy e{};
    setEnemyKind(e, k);
    e.pos = player.pos + f * 7.0f;
    if (e.drone) e.pos.y += 2.5f;
    else if (float g = groundHeightAt(e.pos + glm::vec3(0, 3.0f, 0), 0.7f); g > VOID_Y * 0.5f) e.pos.y = g;
    e.yaw = atan2f(-f.x, -f.z);
    e.shootCd = 2.0f;
    e.spawnT = 0.6f;
    e.strafe = frand(0, 1) < 0.5f ? -1.0f : 1.0f;
    e.alive = true;
    enemies.push_back(e);
}
