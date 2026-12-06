// 능력 8 프로존 (인크레더블)
//   좌클 꾹: 조준점을 따라 공중·바닥·벽에 얼음 길을 그린다 (물 게이지를 쓴다). 수평에서 벽까지 이어지면 벽도 탄다
//   얼음 길 위: 붙어서 길을 따라 미끄러진다 (오르내림·벽 그대로). Shift 면 더 빠르게. Space 로 튀어 나간다
//   Shift: 달리기 (얼음 위에선 스케이트 질주)   우클: 얼음 파편 (두 번 맞으면 얼고, 언 적은 산산조각)
//   Q: 급속 냉동 (앞 원뿔 적·총알을 얼리고 바닥에 얼음 가시)   E: 물 마시기 (게이지 회복)
#include "ability_8.h"
#include "cooldown_hud.h"
#include "../special_augments.h"

namespace {

constexpr float WATER_MAX = 100.0f;
constexpr float WATER_PER_M = 1.0f;         // 얼음 길 1 m 에 드는 물
constexpr float SEG = 0.55f;                // 마디 간격
constexpr float REACH = 9.0f;               // 조준점 최대 거리 (허공이면 여기에 그린다)
constexpr float HALF_W = 1.25f;             // 얼음 길 반폭
constexpr float THICK = 0.75f;              // 새 마디 두께 (윗면에서 뒤쪽으로)
constexpr float PILE_THICK = 2.8f, PILE_HALF_W = 2.1f;   // 한자리에 꾹 누르고 있으면 여기까지 두꺼워진다
constexpr float PILE_WATER = 7.0f;          // 쌓는 동안 초당 물
constexpr float ICE_LIFE = 18.0f, MELT = 1.6f;
constexpr int MAX_NODES = 700;
constexpr float ICE_WALK = 9.0f, ICE_RUN = 24.0f, RUN_MUL = 8.5f / 5.5f;
constexpr float DRINK_TIME = 1.2f, DRINK_COOLDOWN = 5.0f;
constexpr float SHARD_COOLDOWN = 0.42f;
constexpr float FLASH_COOLDOWN = 13.0f;

const Material ice{glm::vec3(0.40f, 0.72f, 0.92f), 0.9f, 90.0f, 0.18f, PAT_CRYSTAL};
const Material iceDeep{glm::vec3(0.16f, 0.48f, 0.78f), 0.8f, 70.0f, 0.12f, PAT_CRYSTAL};
const Material frostGlow{glm::vec3(0.42f, 0.88f, 1.0f), 0.27f, 30.0f, 1.05f, PAT_PLAIN};

// 얼음 길: 획 = 마디 줄. 마디는 윗면 가운데(p), 진행 방향(t), 폭 방향(side), 윗면 법선(n = side × t)
struct Node { glm::vec3 p, t, side, n; float born; float thick = THICK, halfW = HALF_W; };
struct Stroke { std::vector<Node> nodes; };
struct ShardShot { glm::vec3 pos, dir; float remaining; float damageScale = 1.0f; float born = 0.0f; };
struct Chunk { glm::vec3 pos, vel, axis; float size, life, spin; };
struct Spike { glm::vec3 pos, dir; float size, born; bool puffed = false; };
struct Puff { glm::vec3 pos, vel; float born, life, size, seed; };   // 차가운 김 한 덩이
struct FrostWave { glm::vec3 origin{}, dir{}; float age = 0.0f; bool active = false; };
struct Contact { bool ok = false; glm::vec3 s, t, side, n; float lat = 0, h = 0, halfW = HALF_W; };

std::vector<Stroke> strokes;
std::vector<ShardShot> shots;
std::vector<Chunk> chunks;
std::vector<Spike> spikes;
std::vector<Puff> puffs;
FrostWave wave;
glm::mat3 orientation{1.0f};
glm::vec3 brush{};
bool drawing = false, brushSet = false, dryWarned = false;
float waterLevel = WATER_MAX, drinkT = 0.0f, drinkReady = 0.0f;
float shardReady = 0.0f, flashReady = 0.0f, shardPose = 0.0f, drawPose = 0.0f, flashPose = 0.0f;   // flashPose: Q 두 손 내밀기 남은 초
// 얼음 타기
bool riding = false, spaceWas = false;
float rideSpeed = 0.0f, rideSide = 0.0f, rideDir = 1.0f, detachUntil = 0.0f, skateSpark = 0.0f;
// 소리 (assets/sounds/frozone, 만든 방법은 ABILITIES.md 프로존 소리)
int sprayLoop = 0, skateLoop = 0;
float formWait = 0.0f, wallWait = 0.0f, freezeWait = 0.0f, voiceReady = 0.0f, lastHurtT = 0.0f;
int lastKills = 0;
bool wasDead = false, thirsty = false;

glm::vec3 flatForward() { return {sinf(player.yaw), 0.0f, -cosf(player.yaw)}; }
glm::vec3 flatRight() { return {cosf(player.yaw), 0.0f, sinf(player.yaw)}; }
float hash1(float x) { return glm::fract(sinf(x * 12.9898f) * 43758.5453f); }
float rnd() { return (float)rand() / (float)RAND_MAX; }

// 1인칭 손 자세 (카메라 공간): 오른손(side 1)은 좌클로 그릴 때 앞으로 뻗어 손바닥을 펴고,
// 왼손은 파편 던질 때 내지르고 물 마실 때 입으로
struct HandPose { glm::vec3 palm, elbow, face; float push; };
constexpr float FLASH_POSE = 0.75f;
float flashQ() {
    if (flashPose <= 0.0f) return 0.0f;
    const float t = FLASH_POSE - flashPose;
    return std::min(1.0f, t / 0.08f) * std::min(1.0f, flashPose / 0.3f);
}
HandPose handPose(float side) {
    const float push = side > 0.0f ? drawPose : std::min(1.0f, shardPose * 7.0f);
    HandPose h{glm::vec3(side * (0.30f - 0.12f * push), -0.24f + 0.12f * push, -0.52f - 0.22f * push),
               glm::vec3(side * (0.50f - 0.10f * push), -0.66f + 0.20f * push, -0.18f - 0.12f * push),
               glm::normalize(glm::mix(glm::vec3(-side * 0.8f, -0.3f, -0.6f), glm::vec3(-side * 0.15f, 0.05f, -1.0f), push)), push};
    const float drinkUp = drinkT > 0.0f ? std::min(1.0f, std::min(specialPrep(DRINK_TIME) - drinkT, drinkT) * 5.0f) : 0.0f;
    // Q: 두 손을 앞으로 확 내밀어 손바닥을 펼친다 (0.08초에 뻗고 끝에서 천천히 거둔다)
    const float q = flashQ();
    if (q > 0.0f) {
        h.palm = glm::mix(h.palm, glm::vec3(side * 0.2f, -0.12f, -0.74f), q);
        h.elbow = glm::mix(h.elbow, glm::vec3(side * 0.36f, -0.42f, -0.34f), q);
        h.face = glm::normalize(glm::mix(h.face, glm::vec3(side * 0.12f, 0.08f, -1.0f), q));
        h.push = std::max(h.push, q);
    }
    if (side < 0.0f && drinkUp > 0.0f) {
        h.palm = glm::mix(h.palm, glm::vec3(-0.07f, -0.17f, -0.36f), drinkUp);
        h.elbow = glm::mix(h.elbow, glm::vec3(-0.30f, -0.55f, -0.22f), drinkUp);
        h.face = glm::normalize(glm::mix(h.face, glm::vec3(1.0f, 0.0f, 0.2f), drinkUp));
    }
    return h;
}
// 카메라 공간 → 세계 (sceneVP 의 첫 두 행 = 화면 오른쪽·위)
struct CamBasis { glm::vec3 right, up, back; };
CamBasis camBasis() {
    const glm::vec3 right = glm::normalize(glm::vec3(sceneVP[0][0], sceneVP[1][0], sceneVP[2][0]));
    const glm::vec3 up = glm::normalize(glm::vec3(sceneVP[0][1], sceneVP[1][1], sceneVP[2][1]));
    return {right, up, glm::cross(right, up)};
}
glm::vec3 camToWorld(const CamBasis& b, glm::vec3 c) { return eyePosition() + b.right * c.x + b.up * c.y + b.back * c.z; }
glm::vec3 camDirToWorld(const CamBasis& b, glm::vec3 c) { return b.right * c.x + b.up * c.y + b.back * c.z; }
// 손바닥 앞 (냉기가 나오는 자리), 세계 좌표
glm::vec3 palmWorld(float side, glm::vec3* face = nullptr) {
    const HandPose h = handPose(side);
    const CamBasis b = camBasis();
    if (face) *face = glm::normalize(camDirToWorld(b, h.face));
    return camToWorld(b, h.palm + h.face * 0.02f);
}

glm::vec3 muzzle(float side) {
    const glm::vec3 dir = forwardDir(), right = flatRight();
    const glm::vec3 eye = eyePosition();
    const glm::vec3 hand = eye + dir * 0.50f + right * (0.25f * side) - glm::cross(right, dir) * 0.22f;
    float stop;
    if (segmentBlocked(eye, hand, &stop)) return glm::mix(eye, hand, std::max(0.0f, stop - 0.025f));
    return hand;
}

void freeze(Enemy& enemy, float seconds);

// 반복 소리: on 이면 없을 때 켜고 볼륨만 맞추고, 아니면 끈다
void loopSet(int& id, const char* name, bool on, float volume, float pitch = 1.0f) {
    if (!on) { if (id) stopSound(id); id = 0; return; }
    if (!id) id = loopSound(name, volume, pitch);
    else setSoundVolume(id, volume, pitch);
}
// 대사는 한 번에 하나: 말하는 동안(2.6초, 가장 긴 줄 길이) 새 대사는 건너뛴다. force 는 끊고 들어간다
void speak(const char* name, float chance = 1.0f, bool force = false) {
    if ((!force && globalTime < voiceReady) || rnd() > chance) return;
    voiceReady = globalTime + 2.6f;
    playSound(name, 1.5f);
}

// 차가운 김: 얼음이 생기는 자리에서 하얗게 피어 바닥으로 깔린다 (언리얼 얼음 마법의 cold vapor)
void puff(glm::vec3 p, glm::vec3 vel, float size, float life = 1.3f) {
    if (puffs.size() >= 260) puffs.erase(puffs.begin());
    puffs.push_back({p, vel, globalTime, life, size, hash1(globalTime * 3.7f + p.x * 1.31f + p.z * 0.71f + (float)puffs.size())});
}
void puffBurst(glm::vec3 p, int n, float speed, float size) {
    for (int i = 0; i < n; ++i) {
        const float a = hash1(globalTime * 5.1f + i * 1.93f) * 2.0f * PI, u = hash1(i * 7.3f + globalTime * 1.7f);
        const glm::vec3 out(cosf(a), 0.0f, sinf(a));
        puff(p + out * (0.25f * size) + glm::vec3(0, u * 0.3f, 0), out * speed * (0.5f + u) + glm::vec3(0, 0.6f * u, 0), size * (0.7f + 0.6f * u));
    }
}

// 얼음 기운: 아주 작은 빛 알갱이 수백 개 (손에서 뿜는 냉기, 얼음탄 꼬리, Q 분사). 막대 대신 이걸로 흐름을 보인다
struct Mote { glm::vec3 pos, vel; float born, life, size, twinkle; };
std::vector<Mote> motes;
void mote(glm::vec3 p, glm::vec3 vel, float size, float life) {
    if (motes.size() < 1600) motes.push_back({p, vel, globalTime, life, size, rnd()});
}
glm::vec3 randUnit() {
    const glm::vec3 r(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f);
    return glm::length(r) > 1e-3f ? glm::normalize(r) : glm::vec3(0, 1, 0);
}
// p 에서 dir 쪽으로 퍼지는 알갱이 n 개 (spread = 옆으로 퍼지는 속도)
void moteBurst(glm::vec3 p, glm::vec3 dir, int n, float speed, float spread, float life) {
    for (int i = 0; i < n; ++i)
        mote(p + randUnit() * 0.05f, dir * (speed * (0.5f + 0.7f * rnd())) + randUnit() * (spread * rnd()),
             0.012f + 0.03f * rnd(), life * (0.6f + 0.6f * rnd()));
}

// ---------------------------------------------------------------- 얼음 길
float nodeAge(const Node& node) { return globalTime - node.born; }
float melt(const Node& node) { return glm::clamp((specialDuration(ICE_LIFE) - nodeAge(node)) / MELT, 0.0f, 1.0f); }
float widthOf(const Node& node) { return node.halfW * melt(node); }
// 새 마디는 0.12초 만에 솟아오르고, 녹을 땐 얇아진다
float thickOf(const Node& node) { return node.thick * (0.4f + 0.6f * melt(node)) * std::min(1.0f, nodeAge(node) / 0.12f + 0.15f); }

int totalNodes() {
    int count = 0;
    for (const auto& stroke : strokes) count += (int)stroke.nodes.size();
    return count;
}

glm::vec3 aimPoint() {
    const glm::vec3 eye = eyePosition(), dir = forwardDir();
    float hit;
    if (segmentBlocked(eye, eye + dir * REACH, &hit)) return eye + dir * std::max(0.6f, REACH * hit - 0.35f);
    return eye + dir * REACH;
}

void addNode(Stroke& stroke, glm::vec3 p) {
    Node node{p, flatForward(), flatRight(), {0, 1, 0}, globalTime};
    if (!stroke.nodes.empty()) {
        Node& prev = stroke.nodes.back();
        node.t = glm::normalize(p - prev.p);
        if (stroke.nodes.size() == 1) {
            // 첫 마디: 폭은 수평으로 눕히고, 윗면이 그리는 사람 쪽을 보게
            glm::vec3 side = glm::cross(node.t, glm::vec3(0, 1, 0));
            side = glm::length(side) < 0.25f ? flatRight() : glm::normalize(side);
            glm::vec3 n = glm::cross(side, node.t);
            if (glm::dot(n, eyePosition() - p) < 0.0f) side = -side;
            prev.t = node.t;
            prev.side = side;
            prev.n = glm::cross(side, node.t);
        }
        // 폭 방향은 앞 마디 것을 새 진행 방향에 수직으로 옮겨 온다 → 바닥에서 벽으로 휘면 윗면이 자연스럽게 돌아선다
        glm::vec3 side = prev.side - node.t * glm::dot(prev.side, node.t);
        node.side = glm::length(side) < 0.05f ? prev.side : glm::normalize(side);
        node.n = glm::cross(node.side, node.t);
    }
    stroke.nodes.push_back(node);
}

void startDraw() {
    if (drinkT > 0.0f) return;
    drawing = true;
    brushSet = false;
    dryWarned = false;
    strokes.push_back({});
}

void stopDraw() {
    drawing = false;
    if (!strokes.empty() && strokes.back().nodes.size() < 2) strokes.pop_back();
}

void tickDraw(float dt) {
    if (!drawing || strokes.empty()) return;
    if (drinkT > 0.0f || !abilityHeld(AK_LMB)) { stopDraw(); return; }
    const glm::vec3 target = aimPoint();
    Stroke& stroke = strokes.back();
    if (!brushSet) {
        brush = target;
        brushSet = true;
        if (waterLevel >= SEG * WATER_PER_M) addNode(stroke, brush);
        return;
    }
    // 조준점이 갑자기 튀어도(가까운 벽 → 허공) 길이 끊기지 않게 붓은 초당 45 m 까지만 따라간다
    glm::vec3 move = (target - brush) * std::min(1.0f, 28.0f * dt);
    const float most = 70.0f * dt;
    if (glm::length(move) > most) move = glm::normalize(move) * most;
    brush += move;
    if (stroke.nodes.empty()) {
        if (waterLevel >= SEG * WATER_PER_M) addNode(stroke, brush);
        return;
    }
    while (glm::distance(brush, stroke.nodes.back().p) >= SEG) {
        if (waterLevel < SEG * WATER_PER_M) {
            if (!dryWarned) { bannerText = "OUT OF WATER  E TO DRINK"; bannerT = 1.4f; dryWarned = true; playSound("frozone/empty", 0.8f); }
            break;
        }
        const glm::vec3 last = stroke.nodes.back().p;
        addNode(stroke, last + glm::normalize(brush - last) * SEG);
        waterLevel -= SEG * WATER_PER_M;
        if (stroke.nodes.size() % 3 == 0) spawnSparks(stroke.nodes.back().p, frostGlow.color, 3, 2.2f);
        if (stroke.nodes.size() % 2 == 0) puff(stroke.nodes.back().p, stroke.nodes.back().n * 0.5f, 0.75f, 1.1f);
        if (formWait <= 0.0f) { playSoundAt("frozone/form", stroke.nodes.back().p, 0.5f, 0.9f + 0.25f * rnd()); formWait = 0.24f; }
    }
    // 냉기 줄기 가까이(손 → 붓) 있는 적은 서리가 쌓여 0.5초면 언다
    const glm::vec3 hand = muzzle(1.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f || enemy.frozenUntil > globalTime) continue;
        const glm::vec3 center = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const glm::vec3 span = brush - hand;
        const float u = glm::clamp(glm::dot(center - hand, span) / std::max(1e-4f, glm::dot(span, span)), 0.0f, 1.0f);
        const float beam = glm::distance(center, hand + span * u);
        if (beam > 1.4f && glm::distance(center, brush) > 2.2f) continue;
        if (globalTime - enemy.frostTouchedAt > 1.0f) enemy.frost = 0.0f;
        enemy.frostTouchedAt = globalTime;
        enemy.frost += 2.0f * dt;
        if (enemy.frost >= 1.0f) freeze(enemy, 3.0f);
        else if (fmodf(globalTime, 0.1f) < dt) spawnSparks(center, frostGlow.color, 2, 2.0f);
    }
    // 붓을 거의 멈추고 누르고 있으면 그 근처 얼음이 뒤쪽으로 두꺼워지고 넓어진다 (방벽 쌓기)
    if (glm::length(move) < 3.0f * dt && waterLevel > 0.0f) {
        bool grew = false;
        for (auto& node : stroke.nodes) {
            const float near = glm::distance(node.p, brush);
            if (near > 2.4f || melt(node) < 1.0f) continue;
            const float k = 1.0f - near / 2.4f;
            const float thick = std::min(PILE_THICK, node.thick + 5.0f * k * dt);
            const float half = std::min(PILE_HALF_W, node.halfW + 1.8f * k * dt);
            grew = grew || thick > node.thick || half > node.halfW;
            node.thick = thick;
            node.halfW = half;
        }
        if (grew) {
            waterLevel = std::max(0.0f, waterLevel - PILE_WATER * dt);
            if (fmodf(globalTime, 0.08f) < dt) { spawnSparks(brush, frostGlow.color, 4, 3.0f); puffBurst(brush, 1, 1.2f, 0.9f); }
            if (wallWait <= 0.0f) { playSoundAt("frozone/wall", brush, 0.75f, 0.9f + 0.15f * rnd()); wallWait = 0.8f; }
        }
    }
}

void tickIce() {
    for (auto& stroke : strokes)
        while (!stroke.nodes.empty() && nodeAge(stroke.nodes.front()) > specialDuration(ICE_LIFE)) stroke.nodes.erase(stroke.nodes.begin());
    // 너무 많으면 오래된 마디부터
    int extra = totalNodes() - MAX_NODES;
    for (auto& stroke : strokes) {
        while (extra > 0 && !stroke.nodes.empty()) { stroke.nodes.erase(stroke.nodes.begin()); --extra; }
    }
    const bool keepLast = drawing;
    for (size_t i = 0; i < strokes.size();) {
        const bool current = keepLast && i + 1 == strokes.size();
        if (!current && strokes[i].nodes.size() < 2) strokes.erase(strokes.begin() + i);
        else ++i;
    }
}

// 발을 얼음 윗면에 둘 때 몸 자리 (바닥 = 발, 벽 = 몸 반지름만큼 떨어져, 천장 = 매달림)
glm::vec3 bodyOffset(glm::vec3 n) {
    return n * (PLAYER_R * (1.0f - fabsf(n.y))) + glm::vec3(0, PLAYER_H * std::min(n.y, 0.0f), 0);
}

Contact findIce(glm::vec3 pos, float above) {
    Contact best;
    float bestScore = 1e9f;
    for (const auto& stroke : strokes) {
        for (size_t i = 0; i + 1 < stroke.nodes.size(); ++i) {
            const Node& a = stroke.nodes[i];
            const Node& b = stroke.nodes[i + 1];
            const glm::vec3 span = b.p - a.p;
            const float length2 = glm::dot(span, span);
            if (length2 < 1e-6f) continue;
            const glm::vec3 nMid = glm::normalize(a.n + b.n);
            const glm::vec3 q = pos - bodyOffset(nMid);
            const float u = glm::dot(q - a.p, span) / length2;
            if (u < -0.05f || u > 1.05f) continue;
            const float uc = glm::clamp(u, 0.0f, 1.0f);
            Contact c;
            c.s = glm::mix(a.p, b.p, uc);
            c.n = glm::normalize(glm::mix(a.n, b.n, uc));
            c.side = glm::normalize(glm::mix(a.side, b.side, uc));
            c.t = glm::normalize(span);
            c.halfW = std::min(widthOf(a), widthOf(b));
            c.lat = glm::dot(q - c.s, c.side);
            c.h = glm::dot(q - c.s, c.n);
            if (fabsf(c.lat) > c.halfW + 0.2f || c.h < -0.55f || c.h > above) continue;
            const float score = fabsf(c.h) + 0.2f * std::max(0.0f, fabsf(c.lat) - c.halfW);
            if (score < bestScore) { bestScore = score; best = c; best.ok = true; }
        }
    }
    return best;
}

// 얼음 길 위에서는 중력 대신 길을 따라 움직인다 (game.cpp 가 중력을 건 뒤 부른다)
void iceVelocity(float dt, glm::vec3 wish, glm::vec3& velocity) {
    const bool space = glfwGetKey(gWindow, GLFW_KEY_SPACE) == GLFW_PRESS;
    const bool jumpPressed = space && !spaceWas;
    spaceWas = space;
    if (globalTime < detachUntil) { riding = false; return; }
    const Contact c = findIce(player.pos, riding ? 1.0f : 0.6f);
    if (!c.ok) { riding = false; return; }       // 길 끝·옆으로 나가면 그 속도 그대로 날아간다
    if (!riding) {
        // 길에서 멀어지는 중이면 붙지 않는다 (점프로 떠난 직후 등)
        if (glm::dot(velocity, c.n) > 3.0f || (c.h > 0.3f && glm::dot(velocity, c.n) > -0.5f)) return;
        riding = true;
        const float look = glm::dot(forwardDir(), c.t);
        if (fabsf(look) > 0.3f) rideDir = look > 0.0f ? 1.0f : -1.0f;
        else if (fabsf(c.t.y) > 0.3f) rideDir = c.t.y > 0.0f ? 1.0f : -1.0f;      // 벽은 위로
        else rideDir = glm::dot(velocity, c.t) >= 0.0f ? 1.0f : -1.0f;
        rideSpeed = glm::dot(velocity, c.t * rideDir);
        rideSide = 0.0f;
    }
    // 보는 쪽이 길과 분명히 반대가 되면 W 의 뜻도 뒤집는다
    const float look = glm::dot(forwardDir(), c.t * rideDir);
    if (look < -0.45f) { rideDir = -rideDir; rideSpeed = -rideSpeed; }
    float inForward = 0.0f, inRight = 0.0f;
    if (glm::length(wish) > 0.01f) {
        const glm::vec3 w = glm::normalize(wish);
        inForward = glm::dot(w, flatForward());
        inRight = glm::dot(w, flatRight());
    }
    const float top = specialTravel(abilityHeld(AK_SHIFT) ? ICE_RUN : ICE_WALK);
    if (fabsf(inForward) > 0.1f) rideSpeed += (inForward * top - rideSpeed) * std::min(1.0f, 2.6f * dt);
    else rideSpeed *= expf(-0.7f * dt);        // 얼음이라 손 떼도 미끄러진다
    const glm::vec3 sideDir = c.side * (glm::dot(c.side, flatRight()) >= 0.0f ? 1.0f : -1.0f);
    rideSide += (inRight * 5.0f - rideSide) * std::min(1.0f, 8.0f * dt);
    velocity = c.t * (rideDir * rideSpeed) + sideDir * rideSide - c.n * ((c.h - 0.03f) * 14.0f);
    if (jumpPressed) {
        velocity += c.n * 8.5f + glm::vec3(0, 3.5f, 0);
        riding = false;
        detachUntil = globalTime + 0.4f;
        spawnSparks(player.pos, frostGlow.color, 12, 4.0f);
    }
}

// 적은 얼음 벽을 지나가지 못한다: 몸(세 높이)이 판 안에 들어가면 가까운 면 쪽으로 수평으로 밀어낸다.
// 바닥처럼 누운 부분(|n.y| > 0.7)은 밟고 넘어가도 되게 둔다
void pushEnemies() {
    for (auto& enemy : enemies) {
        if (!enemy.alive) continue;
        for (const auto& stroke : strokes) {
            for (size_t i = 0; i + 1 < stroke.nodes.size(); ++i) {
                const Node& a = stroke.nodes[i];
                const Node& b = stroke.nodes[i + 1];
                const glm::vec3 n = glm::normalize(a.n + b.n);
                if (fabsf(n.y) > 0.7f) continue;
                const glm::vec3 span = b.p - a.p;
                const float length2 = glm::dot(span, span);
                const float w = std::min(widthOf(a), widthOf(b)), thick = std::min(thickOf(a), thickOf(b));
                if (length2 < 1e-6f || w < 0.05f) continue;
                for (const float y : {0.3f, 0.95f, 1.6f}) {
                    const glm::vec3 c = enemy.pos + glm::vec3(0, y, 0);
                    const float u = glm::clamp(glm::dot(c - a.p, span) / length2, -0.05f, 1.05f);
                    if (u <= -0.05f || u >= 1.05f) continue;       // 마디 이음매에서 빠지지 않게 조금 겹친다
                    const glm::vec3 s = glm::mix(a.p, b.p, u);
                    const glm::vec3 side = glm::normalize(glm::mix(a.side, b.side, u));
                    const float depth = glm::dot(c - s, n);
                    if (fabsf(glm::dot(c - s, side)) > w + ENEMY_R || depth > ENEMY_R || depth < -thick - ENEMY_R) continue;
                    const float push = depth > -thick * 0.5f ? ENEMY_R - depth : -thick - ENEMY_R - depth;
                    glm::vec3 flat(n.x, 0.0f, n.z);
                    flat /= std::max(1e-4f, glm::length(flat));
                    enemy.pos += flat * (push / std::max(0.3f, glm::length(glm::vec3(n.x, 0, n.z))));
                    break;
                }
            }
        }
    }
}

// 적 총알은 얼음 길(벽)에 막힌다
float iceBarrier(glm::vec3 start, glm::vec3 end) {
    float best = 2.0f;
    const glm::vec3 span = end - start;
    for (const auto& stroke : strokes) {
        for (size_t i = 0; i + 1 < stroke.nodes.size(); ++i) {
            const Node& a = stroke.nodes[i];
            const Node& b = stroke.nodes[i + 1];
            const glm::vec3 n = glm::normalize(a.n + b.n);
            const float denom = glm::dot(span, n);
            if (fabsf(denom) < 1e-5f) continue;
            const glm::vec3 plane = (a.p + b.p) * 0.5f - n * ((thickOf(a) + thickOf(b)) * 0.25f);
            const float at = glm::dot(plane - start, n) / denom;
            if (at < 0.0f || at > 1.0f || at >= best) continue;
            const glm::vec3 x = start + span * at;
            const glm::vec3 along = b.p - a.p;
            const float u = glm::dot(x - a.p, along) / std::max(1e-6f, glm::dot(along, along));
            if (u < 0.0f || u > 1.0f) continue;
            const glm::vec3 side = glm::normalize(glm::mix(a.side, b.side, u));
            if (fabsf(glm::dot(x - glm::mix(a.p, b.p, u), side)) > std::max(widthOf(a), widthOf(b))) continue;
            best = at;
        }
    }
    return best <= 1.0f ? best : -1.0f;
}

// ---------------------------------------------------------------- 전투
void freeze(Enemy& enemy, float seconds) {
    enemy.frost = 0.0f;
    enemy.frozenUntil = std::max(enemy.frozenUntil, globalTime + seconds);
    spawnSparks(enemy.pos + glm::vec3(0, 0.9f, 0), frostGlow.color, 18, 4.4f);
    puffBurst(enemy.pos + glm::vec3(0, 0.5f, 0), 2, 1.4f, 0.9f);
    if (freezeWait <= 0.0f) { playSoundAt("frozone/freeze", enemy.pos, 0.9f, 0.95f + 0.1f * rnd()); freezeWait = 0.12f; }
    speak("frozone/vo_freeze", 0.3f);
}

void shatter(Enemy& enemy, glm::vec3 dir, float damageScale) {
    const glm::vec3 center = enemy.pos + glm::vec3(0, 1.0f, 0);
    for (int i = 0; i < 14; ++i) {
        const float a = hash1(globalTime * 7.0f + i) * 2.0f * PI, up = hash1(i * 3.1f + globalTime);
        const glm::vec3 out(cosf(a), 0.4f + up, sinf(a));
        chunks.push_back({center + out * 0.3f, out * (3.0f + 4.0f * up) + dir * 3.0f,
            glm::normalize(glm::vec3(hash1(i + 0.3f), hash1(i + 1.7f), hash1(i + 2.9f)) + 0.1f),
            0.12f + 0.2f * hash1(i * 5.7f), 1.6f, 6.0f + 6.0f * up});
    }
    spawnSparks(center, frostGlow.color, 30, 6.5f);
    puffBurst(center, 10, 2.6f, 1.1f);
    playSoundAt("frozone/shatter", center, 1.0f, 0.9f + 0.2f * rnd());
    enemy.frozenUntil = 0.0f;
    damageEnemy(enemy, 1.25f * damageScale, dir);
}

void fireShard() {
    if (globalTime < shardReady) return;
    shardReady = globalTime + SHARD_COOLDOWN;
    shardPose = 0.19f;
    playSound("frozone/shard", 0.75f, 0.92f + 0.16f * rnd());
    // 던지는 왼손에서 냉기가 확 터진다
    glm::vec3 face;
    const glm::vec3 palm = palmWorld(-1.0f, &face);
    puff(palm + face * 0.2f, face * 2.5f, 0.12f, 0.35f);
    moteBurst(palm, face, 30, 9.0f, 2.5f, 0.35f);
    const glm::vec3 start = muzzle(-1.0f);
    const glm::vec3 dir = glm::normalize(eyePosition() + forwardDir() * 26.0f - start);
    shots.push_back({start, dir, 40.0f, 1.0f, globalTime});
    if (hasSpecialAugment(SpecialAugment::TwinShot))
        shots.push_back({start, twinShotDirection(dir), 40.0f, 0.5f, globalTime});
}

float shotGrow(const ShardShot& shot) { return std::min(1.0f, 0.35f + (globalTime - shot.born) / 0.08f); }

void tickShots(float dt) {
    static float trailAcc = 0.0f;
    trailAcc += 260.0f * dt;
    const int trail = (int)trailAcc;
    trailAcc -= trail;
    for (auto& shot : shots) {
        // 꼬리: 지나간 자리에 얼음 알갱이가 흩어지며 남는다
        for (int i = 0; i < trail; ++i)
            mote(shot.pos - shot.dir * (0.3f + 0.9f * rnd()) + randUnit() * (0.06f + 0.06f * rnd()),
                 shot.dir * (3.0f * rnd()) + randUnit() * 1.0f, 0.012f + 0.025f * rnd(), 0.25f + 0.3f * rnd());
        const float step = std::min(shot.remaining, 64.0f * dt);
        if (step <= 0.0f) continue;
        glm::vec3 end = shot.pos + shot.dir * step;
        float t;
        const bool wall = segmentBlocked(shot.pos, end, &t);
        if (wall) end = glm::mix(shot.pos, end, t);
        Enemy* target = nullptr;
        float nearest = 1e8f;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(shot.pos, end, enemy.pos, ENEMY_R + 0.10f, ENEMY_H)) continue;
            const float depth = glm::dot(enemy.pos - shot.pos, shot.dir);
            if (depth >= nearest) continue;
            target = &enemy;
            nearest = depth;
        }
        if (target) {
            if (target->frozenUntil > globalTime) shatter(*target, shot.dir, shot.damageScale);
            else {
                if (globalTime - target->frostTouchedAt > 3.0f) target->frost = 0.0f;
                target->frostTouchedAt = globalTime;
                target->frost += 0.5f;
                damageEnemy(*target, 0.2f * shot.damageScale, shot.dir);
                if (target->alive && target->frost >= 0.99f) freeze(*target, 3.0f);
                spawnSparks(target->pos + glm::vec3(0, 1.0f, 0), frostGlow.color, 9, 3.0f);
            }
            shot.remaining = 0.0f;
        } else if (wall) {
            spawnSparks(end, frostGlow.color, 10, 3.5f);
            puffBurst(end, 2, 1.0f, 0.5f);
            playSoundAt("frozone/shatter", end, 0.35f, 1.45f);
            shot.remaining = 0.0f;
        } else {
            shot.pos = end;
            shot.remaining -= step;
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
        [](const ShardShot& shot) { return shot.remaining <= 0.0f; }), shots.end());
}

void flashFreeze() {
    if (globalTime < flashReady) return;
    flashReady = globalTime + specialCooldown(FLASH_COOLDOWN);
    wave = {eyePosition(), forwardDir(), 0.0f, true};
    flashPose = FLASH_POSE;
    playSound("frozone/wave");
    speak("frozone/vo_q", 1.0f, true);
    const auto inCone = [&](glm::vec3 pos) {
        const glm::vec3 offset = pos - wave.origin;
        const float distance = glm::length(offset);
        return distance <= specialRadius(18.0f) && glm::dot(offset, wave.dir) >= distance * 0.64f &&
            !segmentBlocked(wave.origin, pos);
    };
    for (auto& enemy : enemies) {
        if (enemy.alive && enemy.spawnT >= 0.5f && inCone(enemy.pos + glm::vec3(0, 1, 0)))
            freeze(enemy, 3.3f);
    }
    for (auto& bullet : bullets) {
        if (!bullet.alive || bullet.fromPlayer || !inCone(bullet.pos)) continue;
        bullet.alive = false;
        spawnSparks(bullet.pos, frostGlow.color, 6, 2.5f);
    }
    // 바닥을 따라 퍼지는 얼음 가시: 원뿔 안 바닥 자리에 거리 순서대로 솟는다
    const glm::vec3 flat = glm::normalize(glm::vec3(wave.dir.x, 0, wave.dir.z) + glm::vec3(0, 1e-4f, 0));
    for (int i = 0; i < 26; ++i) {
        const float distance = 2.0f + 15.0f * hash1(i * 1.37f + globalTime);
        const float angle = (hash1(i * 2.11f + globalTime * 0.5f) - 0.5f) * 1.6f;
        const glm::vec3 dir(flat.x * cosf(angle) - flat.z * sinf(angle), 0, flat.x * sinf(angle) + flat.z * cosf(angle));
        glm::vec3 at = player.pos + dir * distance;
        if (segmentBlocked(player.pos + glm::vec3(0, 0.5f, 0), at + glm::vec3(0, 0.5f, 0))) continue;
        const float floor = groundHeightAt(at + glm::vec3(0, 1.0f, 0), 0.2f);
        if (fabsf(floor - player.pos.y) > 3.0f) continue;
        at.y = floor;
        const glm::vec3 tilt = glm::normalize(glm::vec3(0, 1, 0) + dir * 0.35f +
            glm::vec3(hash1(i + 9.1f) - 0.5f, 0, hash1(i + 4.3f) - 0.5f) * 0.5f);
        spikes.push_back({at, tilt, 0.6f + 0.9f * hash1(i * 3.3f), globalTime + distance / 18.0f * 0.52f});
    }
    spawnSparks(wave.origin + wave.dir * 4.0f, frostGlow.color, 10, 4.4f);     // 눈앞에 두면 크게 번져 화면을 가린다
    // 두 손바닥에서 하얀 냉기가 앞으로 소용돌이치며 터진다
    {
        const CamBasis b = camBasis();
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec3 palm = camToWorld(b, glm::vec3(side * 0.2f, -0.12f, -0.76f));
            moteBurst(palm + wave.dir * 0.15f, wave.dir, 110, 22.0f, 5.0f, 0.55f);
        }
    }
    for (int i = 0; i < 3; ++i) {
        const float side = hash1(i * 4.1f + globalTime) - 0.5f;
        puff(wave.origin + wave.dir * (5.0f + i * 4.0f) - glm::vec3(0, 1.1f, 0), wave.dir * (6.0f - i) + flatRight() * side * 4.0f, 0.8f + 0.2f * i, 1.1f);
    }
}

void drink() {
    if (drinkT > 0.0f || globalTime < drinkReady) return;
    stopDraw();
    drinkT = specialPrep(DRINK_TIME);
    thirsty = waterLevel < WATER_MAX * 0.3f;
    playSound("frozone/drink", 0.9f);
}

void tickDrink(float dt) {
    if (drinkT <= 0.0f) return;
    drinkT -= dt;
    if (drinkT < specialPrep(DRINK_TIME) - 0.3f) waterLevel = std::min(WATER_MAX, waterLevel + WATER_MAX / (specialPrep(DRINK_TIME) - 0.3f) * dt);
    if (drinkT <= 0.0f) {
        drinkT = 0.0f;
        waterLevel = WATER_MAX;
        drinkReady = globalTime + specialCooldown(DRINK_COOLDOWN);
        if (thirsty) speak("frozone/vo_drink");      // 바닥까지 썼다가 마셨을 때만
    }
}

void tickChunks(float dt) {
    for (auto& chunk : chunks) {
        chunk.life -= dt;
        chunk.vel.y -= 18.0f * dt;
        chunk.pos += chunk.vel * dt;
        const float floor = groundHeightAt(chunk.pos + glm::vec3(0, 0.3f, 0), 0.05f);
        if (chunk.pos.y < floor + chunk.size * 0.5f) {
            chunk.pos.y = floor + chunk.size * 0.5f;
            chunk.vel.y = fabsf(chunk.vel.y) * 0.3f;
            chunk.vel.x *= 0.6f;
            chunk.vel.z *= 0.6f;
            chunk.spin *= 0.6f;
        }
    }
    chunks.erase(std::remove_if(chunks.begin(), chunks.end(), [](const Chunk& c) { return c.life <= 0.0f; }), chunks.end());
    for (auto& s : spikes)
        if (!s.puffed && globalTime >= s.born) {
            s.puffed = true;
            if (hash1(s.size * 31.7f) < 0.3f) puffBurst(s.pos, 1, 1.3f, 0.6f + 0.3f * s.size);     // 가시 세 개 중 하나만 김
            moteBurst(s.pos + glm::vec3(0, 0.2f, 0), glm::vec3(0, 1, 0), 8, 2.5f, 2.0f, 0.6f);
        }
    for (auto& m : motes) {
        m.vel *= expf(-0.6f * dt);
        m.pos += m.vel * dt;
    }
    motes.erase(std::remove_if(motes.begin(), motes.end(), [](const Mote& m) { return globalTime - m.born > m.life; }), motes.end());
    for (auto& p : puffs) {
        p.vel *= expf(-1.6f * dt);
        p.vel.y -= 0.35f * dt;          // 찬 김은 천천히 가라앉는다
        p.pos += p.vel * dt;
    }
    puffs.erase(std::remove_if(puffs.begin(), puffs.end(), [](const Puff& p) { return globalTime - p.born > p.life; }), puffs.end());
    spikes.erase(std::remove_if(spikes.begin(), spikes.end(),
        [](const Spike& s) { return globalTime - s.born > 2.6f; }), spikes.end());
}

// 손에서 나는 입자: 뿜는 동안 손바닥에서 나선으로 감겨 나가는 김과 얼음 가루, 쉴 때도 찬 김이 조금씩 흘러내린다
float handFxWait = 0.0f, idleWispWait = 0.0f;
void tickHandFx(float dt) {
    handFxWait -= dt;
    idleWispWait -= dt;
    // 냉기 줄기 = 손바닥에서 붓 자리로 쏟아지는 작은 얼음 알갱이 (나선으로 감기고, 일부는 굵은 서리 가루로 옆으로 흩어진다)
    static float streamAcc = 0.0f;
    if (drawing && brushSet && drawPose > 0.3f) {
        const glm::vec3 at = palmWorld(1.0f);
        const float len = glm::distance(at, brush);
        if (len > 0.3f) {
            const glm::vec3 dir = (brush - at) / len;
            glm::vec3 side = glm::cross(dir, glm::vec3(0, 1, 0));
            side = glm::length(side) < 0.1f ? glm::vec3(1, 0, 0) : glm::normalize(side);
            const glm::vec3 up = glm::cross(side, dir);
            streamAcc += 520.0f * dt;
            for (; streamAcc >= 1.0f; streamAcc -= 1.0f) {
                const float a = globalTime * 14.0f + rnd() * 2.2f;
                const glm::vec3 spin = side * cosf(a) + up * sinf(a);
                const bool dust = rnd() < 0.18f;
                const float speed = dust ? 4.0f + 3.0f * rnd() : 15.0f + 7.0f * rnd();
                const glm::vec3 vel = dir * speed + spin * (dust ? 2.6f : 1.1f) + glm::cross(dir, spin) * 2.0f + randUnit() * 0.4f;
                const float life = dust ? 0.45f + 0.35f * rnd() : std::min(0.75f, len / (speed * 0.85f)) * (0.85f + 0.25f * rnd());
                mote(at + spin * (0.02f + 0.05f * rnd()) + dir * 0.04f, vel, dust ? 0.03f + 0.03f * rnd() : 0.01f + 0.018f * rnd(), life);
            }
        }
    } else streamAcc = 0.0f;
    if (drawing && brushSet && drawPose > 0.3f && handFxWait <= 0.0f) {
        handFxWait = 0.08f;
        const glm::vec3 at = palmWorld(1.0f);
        spawnSparks(glm::mix(at, brush, 0.2f + 0.7f * rnd()), glm::vec3(0.8f, 0.95f, 1.0f), 1, 0.8f);
    }
    if (idleWispWait <= 0.0f) {
        idleWispWait = 0.35f;
        for (const float side : {-1.0f, 1.0f}) {
            if (side < 0.0f && drinkT > 0.0f) continue;
            puff(palmWorld(side), glm::vec3((rnd() - 0.5f) * 0.2f, -0.25f, (rnd() - 0.5f) * 0.2f), 0.07f, 0.9f);
        }
    }
}

void noop() {}

void release(AbilityKey key) {
    if (key == AK_LMB) stopDraw();
}

float runMul() { return abilityHeld(AK_SHIFT) && !riding ? RUN_MUL : 1.0f; }

void clearRoom() {
    strokes.clear();
    shots.clear();
    chunks.clear();
    spikes.clear();
    puffs.clear();
    motes.clear();
    wave = FrostWave{};
    drawing = riding = false;
    shardPose = drawPose = drinkT = flashPose = 0.0f;
    orientation = worldOrient;
    loopSet(sprayLoop, "", false, 0.0f);
    loopSet(skateLoop, "", false, 0.0f);
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    lastKills = kills;
}

void equip() {
    clearRoom();
    speak("frozone/vo_equip", 1.0f, true);
}

// 반복 소리(냉기 줄기·얼음 타기)와 맞음·죽음 (hurtPlayer 가 hurtT 를 1 로 올리고, 죽으면 player.dead)
void tickSound(float dt) {
    formWait -= dt;
    wallWait -= dt;
    freezeWait -= dt;
    const bool spraying = drawing && brushSet && drinkT <= 0.0f && waterLevel >= SEG * WATER_PER_M;
    loopSet(sprayLoop, "frozone/spray", spraying, 0.5f);
    const float speed = glm::clamp(fabsf(rideSpeed) / ICE_RUN, 0.0f, 1.0f);
    loopSet(skateLoop, "frozone/skate", riding && !player.dead, 0.15f + 0.65f * speed, 0.85f + 0.3f * speed);
    if (player.dead && !wasDead) playSound("frozone/death");
    else if (!player.dead && player.hurtT > lastHurtT + 0.5f) playSound("frozone/hurt", 0.9f, 0.95f + 0.1f * rnd());
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    if (kills > lastKills) speak("frozone/vo_kill", 0.35f);     // 새 판에서 0 으로 돌아가면 그냥 따라간다
    lastKills = kills;
}

void reset() {
    clearRoom();
    shardReady = flashReady = drinkReady = 0.0f;
    waterLevel = WATER_MAX;
}

void tick(float dt) {
    if (orientation != worldOrient) clearRoom();
    tickDraw(dt);
    tickIce();
    tickDrink(dt);
    shardPose = std::max(0.0f, shardPose - dt);
    flashPose = std::max(0.0f, flashPose - dt);
    drawPose += ((drawing ? 1.0f : 0.0f) - drawPose) * std::min(1.0f, 12.0f * dt);
    if (wave.active) {
        wave.age += dt;
        if (wave.age >= 0.52f) wave.active = false;
    }
    if (riding) {
        skateSpark -= dt;
        if (skateSpark <= 0.0f && glm::length(player.vel) > 6.0f) {
            skateSpark = 0.05f;
            spawnSparks(player.pos, glm::vec3(0.85f, 0.95f, 1.0f), 2, 2.0f);
            puff(player.pos + glm::vec3(0, 0.15f, 0), -player.vel * 0.08f, 0.55f, 0.8f);
        }
    }
    tickShots(dt);
    tickChunks(dt);
    pushEnemies();
    tickSound(dt);
    tickHandFx(dt);
}

// ---------------------------------------------------------------- 그리기
const char* FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aData;
uniform mat4 uModel, uVP;
uniform vec2 uTaper;
out vec3 vPos, vNormal, vObj, vData;
void main() {
    vObj = aPos;
    vData = aData;
    vec3 p = vec3(aPos.xy * mix(uTaper.x, uTaper.y, clamp(aPos.z, 0.0, 1.0)), aPos.z);
    vec4 w = uModel * vec4(p, 1.0);
    vPos = w.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    gl_Position = uVP * w;
}
)";
const char* FX_FS = R"(#version 330 core
in vec3 vPos, vNormal, vObj, vData;
uniform vec3 uEye, uColor;
uniform float uTime, uFade, uFresh;
uniform mat4 uVP;
uniform sampler2D uScene;      // 불투명 장면 복사본 (굴절용)
uniform vec2 uScreen;
uniform int uMode;
out vec4 frag;
float hash(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float noise(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm(vec3 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { s += a * noise(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
    return s;
}
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEye - vPos);
    float facing = abs(dot(N, V));
    float fres = pow(1.0 - facing, 2.5);
    if (uMode == 0) {
        // 얼음 겉: 가장자리 빛 + 안을 흐르는 서리 결 + 반짝임
        float n = fbm(vPos * 0.8 + vec3(0.0, uTime * 0.12, uTime * 0.05));
        float vein = smoothstep(0.46, 0.5, n) - smoothstep(0.5, 0.54, n);
        float spark = step(0.992, hash(floor(vPos * 10.0) + floor(uTime * 4.0)));
        vec3 col = uColor * (fres * 0.85 + vein * 0.55 + 0.04) + vec3(1.0) * spark * 1.4;
        frag = vec4(col * 0.6, uFade);
    } else if (uMode == 1) {
        // 냉기 줄기·원뿔: 축을 따라 흘러가는 안개, 가운데가 짙고 테두리는 녹는다
        float z = clamp(vObj.z, 0.0, 1.0);
        float flow = fbm(vec3(vObj.xy * 2.2, vObj.z * 5.0 - uTime * 6.0));
        float ends = smoothstep(0.0, 0.08, z) * (1.0 - smoothstep(0.82, 1.0, z));
        // uFresh = 관 길이(m) 이면 축을 감고 도는 나선 띠를 더한다 (손에서 뿜는 냉기가 소용돌이치며 나간다)
        float ang = atan(vObj.y, vObj.x);
        float swirl = uFresh > 0.0 ? pow(0.5 + 0.5 * sin(ang * 2.0 - z * uFresh * 3.2 + uTime * 16.0), 3.0) : 0.0;
        float a = pow(facing, 1.6) * smoothstep(0.25, 0.75, flow + swirl * 0.3) * ends;
        vec3 col = mix(uColor, vec3(1.0), clamp(flow * 0.6 + swirl * 0.45, 0.0, 1.0));
        frag = vec4(col * 0.55, a * uFade);
    } else if (uMode == 2) {
        // 빛나는 결정 (파편 등)
        frag = vec4(uColor * (0.5 + fres * 1.5) * 0.7, uFade);
    } else if (uMode == 3) {
        // 단단한 얼음 (언리얼 얼음 재질처럼): 뒤 장면을 굴절해 비추고(색수차), 두께만큼 푸르게 흡수,
        // 안쪽 균열·기포 층을 시차로 겹쳐 깊이감, 겉엔 서리 얼룩, 날카로운 반사광과 반짝임, 가장자리 빛
        float settled = vData.r, meltK = vData.g;
        float fresh = clamp(1.0 - settled + uFresh, 0.0, 1.0);
        vec4 a = uVP * vec4(vPos, 1.0), b = uVP * vec4(vPos + N * 0.3, 1.0);
        vec2 dir = b.xy / b.w - a.xy / a.w;
        dir *= min(1.0, 0.09 / max(length(dir), 1e-4));
        vec2 wob = vec2(fbm(vPos * 2.1 + 3.1), fbm(vPos * 2.1 + 8.7)) - 0.5;
        vec2 off = -dir * (0.55 + 0.6 * (1.0 - facing)) + wob * 0.035;
        vec2 uv = gl_FragCoord.xy / uScreen;
        vec3 refr = vec3(texture(uScene, uv + off).r, texture(uScene, uv + off * 1.07).g, texture(uScene, uv + off * 1.14).b);
        float thick = 0.35 + 0.65 * (1.0 - facing);
        vec3 body = refr * mix(vec3(0.62, 0.9, 1.0), vec3(0.1, 0.42, 0.7), thick) + vec3(0.02, 0.09, 0.16) * thick;
        vec3 inner = vec3(0.0);
        for (int i = 1; i <= 3; ++i) {
            vec3 q = vPos - V * (0.16 * float(i));
            float c = fbm(q * 1.4 + float(i) * 7.3);
            float crack = 1.0 - smoothstep(0.0, 0.03, abs(c - 0.5));
            float bubble = step(0.988, hash(floor(q * 16.0)));
            inner += (vec3(0.7, 0.93, 1.0) * crack * 0.55 + vec3(0.9) * bubble * 0.35) / float(i);
        }
        float frost = (smoothstep(0.55, 0.8, fbm(vPos * 3.3)) * 0.3 + fresh * 0.8) * (0.4 + 0.6 * meltK);
        vec3 L = normalize(vec3(0.35, 0.85, 0.4));
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 140.0) * 3.0;
        float F = 0.04 + 0.96 * pow(1.0 - facing, 5.0);
        vec3 sky = mix(vec3(0.5, 0.66, 0.82), vec3(0.95, 0.98, 1.0), N.y * 0.5 + 0.5);
        vec3 col = mix(body + inner, sky, F * 0.55);
        col = mix(col, vec3(0.9, 0.97, 1.0) * (0.65 + 0.45 * max(dot(N, L), 0.0)), clamp(frost, 0.0, 0.7));
        col += vec3(0.4, 0.85, 1.0) * pow(1.0 - facing, 3.0) * 0.55 + spec;
        float g = hash(floor(vPos * 11.0));
        col += vec3(1.0) * step(0.982, g) * pow(0.5 + 0.5 * sin(uTime * 5.0 + g * 60.0), 10.0) * 3.5;
        frag = vec4(col, 1.0);
    } else if (uMode == 4) {
        // 차가운 김 한 덩이 (카메라를 보는 판)
        float r = length(vObj.xy);
        float n = fbm(vec3(vObj.xy * 1.7 + uFresh * 17.0, uTime * 0.45 + uFresh * 5.0));
        float a = (1.0 - smoothstep(0.25, 1.0, r)) * smoothstep(0.3, 0.75, n + 0.3 * (1.0 - r));
        frag = vec4(mix(uColor, vec3(1.0), n * 0.6) * 0.32, a * uFade);
    } else if (uMode == 7) {
        // 얼음 알갱이: 하얀 점 + 푸른 번짐 (vData = 판 안 좌표 xy, 세기)
        float r = length(vData.xy);
        float core = exp(-r * r * 14.0), halo = exp(-r * r * 3.5) * 0.3;
        float a = (core + halo) * (1.0 - smoothstep(0.8, 1.0, r)) * vData.z;
        frag = vec4(mix(uColor, vec3(1.0), core * 0.75) * a * uFade, 1.0);
    } else if (uMode == 6) {
        // 손바닥 냉기 빛: 하얀 속 + 푸른 번짐 + 천천히 도는 여섯 가닥 서리 별, 김처럼 일렁인다
        vec2 q = vObj.xy;
        float r = length(q), ang = atan(q.y, q.x) + uTime * 0.8 + uFresh * 6.0;
        float core = exp(-r * r * 10.0);
        float halo = exp(-r * 3.4) * 0.45;
        float rays = pow(abs(cos(ang * 3.0)), 40.0) * (1.0 - smoothstep(0.1, 0.9, r)) * 0.55;
        float wisp = fbm(vec3(q * 2.5, uTime * 1.3 + uFresh * 7.0));
        float a = (core * 1.3 + halo + rays) * (0.65 + 0.7 * wisp) * (1.0 - smoothstep(0.7, 1.0, r));
        frag = vec4(mix(uColor, vec3(1.0), core * 0.8) * a * uFade, 1.0);
    } else {
        // 바닥 서리: 가운데서 결정 가지를 뻗으며 번지고, 가장자리는 노이즈로 녹아든다 (uFade = 번진 정도)
        vec2 q = vObj.xy;
        float r = length(q), ang = atan(q.y, q.x);
        float n = fbm(vec3(q * 3.0, uFresh * 9.0));
        float edge = r + (n - 0.5) * 0.4;
        float mask = 1.0 - smoothstep(uFade - 0.12, uFade, edge);
        float branch = pow(abs(cos(ang * 3.0 + n * 4.0)), 24.0) * (1.0 - r);
        float cells = smoothstep(0.47, 0.53, fbm(vec3(q * 8.0, uFresh * 4.0)));
        float crack = 1.0 - smoothstep(0.0, 0.035, abs(fbm(vec3(q * 4.5, uFresh * 3.0 + 1.0)) - 0.5));
        float rim = smoothstep(uFade - 0.25, uFade - 0.06, edge) * mask;
        float a = mask * (0.12 + 0.25 * cells + 0.55 * crack + 0.7 * branch) + rim * 0.7;
        frag = vec4(mix(uColor, vec3(1.0), 0.5) * a, 1.0);
    }
}
)";

struct FxGpu {
    bool tried = false;
    GLuint prog = 0, copyTex = 0, copyFbo = 0;
    int w = 0, h = 0;
    Mesh tube, card;
    GLint model, vp, taper, eye, color, time, fade, mode, fresh, scene, screen;
} fx;
constexpr int SCENE_UNIT = 12;
Mesh ribbon;
bool ribbonReady = false;
float ribbonBuiltAt = -1.0f;

bool fxReady() {
    if (fx.tried) return fx.prog != 0;
    fx.tried = true;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, FX_VS, "frozone fx vs");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, FX_FS, "frozone fx fs");
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { std::cerr << "[frozone] fx shader link failed\n"; glDeleteProgram(prog); return false; }
    fx.prog = prog;
    const auto loc = [](const char* n) { return glGetUniformLocation(fx.prog, n); };
    fx.model = loc("uModel"); fx.vp = loc("uVP"); fx.taper = loc("uTaper"); fx.eye = loc("uEye");
    fx.color = loc("uColor"); fx.time = loc("uTime"); fx.fade = loc("uFade"); fx.mode = loc("uMode");
    fx.fresh = loc("uFresh"); fx.scene = loc("uScene"); fx.screen = loc("uScreen");
    // 판: xy -1~1, 법선 +z (김·바닥 서리)
    std::vector<float> c;
    const glm::vec3 z(0, 0, 1);
    pushVert(c, {-1, -1, 0}, z); pushVert(c, {1, -1, 0}, z); pushVert(c, {1, 1, 0}, z);
    pushVert(c, {-1, -1, 0}, z); pushVert(c, {1, 1, 0}, z); pushVert(c, {-1, 1, 0}, z);
    fx.card = uploadMesh(c);
    // 관: z 0~1, 반지름 1 (셰이더가 uTaper 로 양 끝 반지름을 준다)
    std::vector<float> v;
    constexpr int rings = 12, sides = 18;
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            const float z0 = (float)i / rings, z1 = (float)(i + 1) / rings;
            const float a0 = 2.0f * PI * j / sides, a1 = 2.0f * PI * (j + 1) / sides;
            const glm::vec3 n0(cosf(a0), sinf(a0), 0), n1(cosf(a1), sinf(a1), 0);
            const glm::vec3 p00 = n0 + glm::vec3(0, 0, z0), p01 = n1 + glm::vec3(0, 0, z0);
            const glm::vec3 p10 = n0 + glm::vec3(0, 0, z1), p11 = n1 + glm::vec3(0, 0, z1);
            pushVert(v, glm::vec3(p00.x, p00.y, z0), n0); pushVert(v, glm::vec3(p01.x, p01.y, z0), n1); pushVert(v, glm::vec3(p11.x, p11.y, z1), n1);
            pushVert(v, glm::vec3(p00.x, p00.y, z0), n0); pushVert(v, glm::vec3(p11.x, p11.y, z1), n1); pushVert(v, glm::vec3(p10.x, p10.y, z1), n0);
        }
    fx.tube = uploadMesh(v);
    return true;
}

glm::vec3 vertData{1.0f};      // 꼭짓점 색 자리에 싣는 값: (굳은 정도 0 갓 생김~1, 녹은 정도, -)
void tri(std::vector<float>& v, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 na, glm::vec3 nb, glm::vec3 nc) {
    for (const auto& [p, n] : {std::pair{a, na}, std::pair{b, nb}, std::pair{c, nc}})
        v.insert(v.end(), {p.x, p.y, p.z, n.x, n.y, n.z, vertData.x, vertData.y, vertData.z});
}
void quad(std::vector<float>& v, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 na, glm::vec3 nb) {
    // a-b 가 앞 마디, d-c 가 뒤 마디 (na: 앞 법선, nb: 뒤 법선)
    tri(v, a, b, c, na, na, nb);
    tri(v, a, c, d, na, nb, nb);
}

// 얼음 길 판을 한 덩어리 메쉬로 (매 프레임 다시 올린다: 녹는 중엔 폭·두께가 줄어든다)
void buildRibbon() {
    if (ribbonBuiltAt == globalTime && ribbonReady) return;
    ribbonBuiltAt = globalTime;
    std::vector<float> v;
    for (const auto& stroke : strokes) {
        const auto& nodes = stroke.nodes;
        if (nodes.size() < 2) continue;
        const auto corners = [&](size_t i, glm::vec3* out) {
            const Node& n = nodes[i];
            const float ends = (i == 0 || i + 1 == nodes.size()) ? 0.75f : 1.0f;
            const float w = widthOf(n) * ends * (0.93f + 0.07f * sinf(i * 2.3f));
            const float d = thickOf(n) * (0.85f + 0.3f * hash1(n.born * 11.0f + i));      // 아랫면은 울퉁불퉁
            out[0] = n.p + n.side * w;
            out[1] = n.p - n.side * w;
            out[2] = n.p - n.side * (w * 0.8f) - n.n * d;
            out[3] = n.p + n.side * (w * 0.8f) - n.n * d;
        };
        glm::vec3 a[4], b[4];
        corners(0, a);
        for (size_t i = 0; i + 1 < nodes.size(); ++i) {
            corners(i + 1, b);
            const Node& na = nodes[i];
            const Node& nb = nodes[i + 1];
            vertData = {std::min(1.0f, nodeAge(nb) / 0.7f), melt(nb), 1.0f};
            quad(v, a[0], a[1], b[1], b[0], na.n, nb.n);                         // 윗면
            quad(v, a[2], a[3], b[3], b[2], -na.n, -nb.n);                       // 아랫면
            const glm::vec3 sa = glm::normalize(na.side - na.n * 0.3f), sb = glm::normalize(nb.side - nb.n * 0.3f);
            quad(v, a[3], a[0], b[0], b[3], sa, sb);                             // 옆면 둘
            quad(v, a[1], a[2], b[2], b[1], -sa, -sb);
            std::copy(b, b + 4, a);
        }
        // 양 끝 막기
        for (int end = 0; end < 2; ++end) {
            const size_t i = end == 0 ? 0 : nodes.size() - 1;
            glm::vec3 c[4];
            corners(i, c);
            const glm::vec3 n = nodes[i].t * (end == 0 ? -1.0f : 1.0f);
            vertData = {std::min(1.0f, nodeAge(nodes[i]) / 0.7f), melt(nodes[i]), 1.0f};
            tri(v, c[0], c[1], c[2], n, n, n);
            tri(v, c[0], c[2], c[3], n, n, n);
        }
    }
    vertData = glm::vec3(1.0f);
    if (v.empty()) v.assign(9, 0.0f);
    if (!ribbonReady) { ribbon = uploadMesh(v); ribbonReady = true; }
    else {
        glBindBuffer(GL_ARRAY_BUFFER, ribbon.vbo);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        ribbon.count = (GLsizei)(v.size() / 9);
    }
}

// 얼음 길 가장자리에 솟은 결정 (마디 두 개마다 양쪽)
template <class F> void forEachEdgeCrystal(F&& draw) {
    for (const auto& stroke : strokes) {
        for (size_t i = 1; i + 1 < stroke.nodes.size(); i += 2) {
            const Node& n = stroke.nodes[i];
            const float m = melt(n);
            if (m <= 0.05f) continue;
            for (const float side : {-1.0f, 1.0f}) {
                const float r = hash1(n.born * 37.0f + side + i);
                if (r < 0.35f) continue;
                const glm::vec3 base = n.p + n.side * (side * widthOf(n) * 0.88f) - n.n * (thickOf(n) * 0.3f);
                const glm::vec3 dir = glm::normalize(n.side * side * 0.75f + n.n * 0.6f - n.t * (r - 0.6f));
                const float size = (0.3f + 0.55f * r) * m * (0.8f + 0.35f * n.thick);
                draw(glm::translate(glm::mat4(1.0f), base) * orientTo(dir) *
                    glm::scale(glm::mat4(1.0f), glm::vec3(size * 0.45f, size * 0.45f, size * 1.4f)));
            }
        }
    }
}

// 얼어 붙은 적을 감싸는 결정 덩어리
template <class F> void forEachFrozenCrystal(F&& draw) {
    int k = 0;
    for (const auto& enemy : enemies) {
        ++k;
        if (!enemy.alive || enemy.frozenUntil <= globalTime) continue;
        const float left = enemy.frozenUntil - globalTime;
        const float grow = std::min(1.0f, (3.3f - std::min(3.3f, left)) * 8.0f + 0.25f) * std::min(1.0f, left * 3.0f + 0.3f);
        for (int i = 0; i < 9; ++i) {
            const float r = hash1(k * 13.1f + i * 1.7f), a = (i / 9.0f) * 2.0f * PI + r;
            const float height = 0.2f + 1.5f * hash1(k * 3.7f + i);
            const glm::vec3 base = enemy.pos + glm::vec3(cosf(a) * 0.42f, height, sinf(a) * 0.42f);
            const glm::vec3 dir = glm::normalize(glm::vec3(cosf(a), 0.8f + r, sinf(a)));
            const float size = (0.45f + 0.5f * r) * grow;
            draw(glm::translate(glm::mat4(1.0f), base) * orientTo(dir) *
                glm::scale(glm::mat4(1.0f), glm::vec3(size * 0.6f, size * 0.6f, size * 1.6f)), true);
        }
        // 몸통을 덮는 반투명 껍질 자리 (불투명 패스에선 바닥 서리 판만)
        draw(TRS(enemy.pos + glm::vec3(0, 0.05f, 0), {1.5f * grow, 0.1f, 1.5f * grow}), false);
    }
}

float spikeGrow(const Spike& s) {
    const float age = globalTime - s.born;
    if (age < 0.0f) return 0.0f;
    const float t = std::min(1.0f, age * 6.0f);
    return (t + 0.25f * sinf(t * PI)) * std::min(1.0f, (2.6f - age) * 2.5f);
}

// 육각 기둥 + 뾰족한 끝 결정 (tetraMesh 처럼 z -0.5~0.5, 반지름 0.5). 면마다 평평한 법선이라 깎은 얼음처럼 빛난다
const Mesh& crystalMesh() {
    static Mesh mesh;
    static bool built = false;
    if (built) return mesh;
    built = true;
    std::vector<float> v;
    constexpr int SIDES = 6;
    glm::vec3 ring[SIDES], top[SIDES];
    for (int i = 0; i < SIDES; ++i) {
        const float a = 2.0f * PI * i / SIDES, r = 0.5f * (0.82f + 0.18f * hash1(i * 3.7f + 1.0f));
        ring[i] = {cosf(a) * r, sinf(a) * r, -0.5f};
        top[i] = {cosf(a) * r * 0.92f, sinf(a) * r * 0.92f, 0.15f + 0.08f * hash1(i * 1.3f)};
    }
    const glm::vec3 tip(0.04f, -0.03f, 0.5f), bottom(0, 0, -0.5f);
    for (int i = 0; i < SIDES; ++i) {
        const int j = (i + 1) % SIDES;
        pushTri(v, ring[i], ring[j], top[j]);
        pushTri(v, ring[i], top[j], top[i]);
        pushTri(v, top[i], top[j], tip);
        pushTri(v, bottom, ring[j], ring[i]);
    }
    mesh = uploadMesh(v);
    return mesh;
}

// 두꺼운 고드름 (z -0.5 뭉툭한 밑동 ~ +0.5 날카로운 끝, 반지름 0.5). 마디마다 울퉁불퉁 부풀었다 줄며 끝으로 가늘어진다
const Mesh& icicleMesh() {
    static Mesh mesh;
    static bool built = false;
    if (built) return mesh;
    built = true;
    std::vector<float> v;
    constexpr int SIDES = 7, RINGS = 6;
    const float zs[RINGS] = {-0.5f, -0.38f, -0.18f, 0.02f, 0.2f, 0.36f};
    const float rs[RINGS] = {0.42f, 0.5f, 0.43f, 0.34f, 0.22f, 0.12f};
    glm::vec3 ring[RINGS][SIDES];
    for (int k = 0; k < RINGS; ++k)
        for (int i = 0; i < SIDES; ++i) {
            const float a = 2.0f * PI * (i + 0.35f * k) / SIDES;
            const float r = rs[k] * (0.82f + 0.3f * hash1(k * 7.1f + i * 2.3f));
            ring[k][i] = {cosf(a) * r, sinf(a) * r, zs[k]};
        }
    const glm::vec3 tip(0.02f, -0.01f, 0.5f), bottom(0.0f, 0.0f, -0.56f);
    for (int i = 0; i < SIDES; ++i) {
        const int j = (i + 1) % SIDES;
        for (int k = 0; k + 1 < RINGS; ++k) {
            pushTri(v, ring[k][i], ring[k][j], ring[k + 1][j]);
            pushTri(v, ring[k][i], ring[k + 1][j], ring[k + 1][i]);
        }
        pushTri(v, ring[RINGS - 1][i], ring[RINGS - 1][j], tip);
        pushTri(v, bottom, ring[0][j], ring[0][i]);
    }
    mesh = uploadMesh(v);
    return mesh;
}
glm::mat4 icicleMatrix(glm::vec3 pos, glm::vec3 dir, float grow = 1.0f) {
    // 날아가며 축을 따라 천천히 돈다
    return glm::translate(glm::mat4(1.0f), pos) * orientTo(dir) * glm::rotate(glm::mat4(1.0f), globalTime * 6.0f, glm::vec3(0, 0, 1)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.2f, 0.2f, 1.3f) * grow);
}

// 가시 하나 = 큰 가시 + 밑동 둘레 작은 가시 둘 (조금 늦게 솟는다)
template <class F> void forEachSpike(F&& draw) {
    int k = 0;
    for (const auto& s : spikes) {
        ++k;
        for (int j = 0; j < 3; ++j) {
            Spike part = s;
            float size = s.size;
            glm::vec3 dir = s.dir;
            if (j > 0) {
                const float a = hash1(k * 5.3f + j) * 2.0f * PI;
                const glm::vec3 out(cosf(a), 0.0f, sinf(a));
                part.pos += out * (0.35f * s.size);
                part.born += 0.06f * j;
                dir = glm::normalize(s.dir + out * 0.7f);
                size *= 0.45f + 0.15f * j;
            }
            const float g = spikeGrow(part);
            if (g > 0.01f) draw(glm::translate(glm::mat4(1.0f), part.pos) * orientTo(dir) *
                glm::scale(glm::mat4(1.0f), glm::vec3(0.5f, 0.5f, 2.2f) * size * g));
        }
    }
}

glm::mat4 chunkMatrix(const Chunk& c) {
    return glm::translate(glm::mat4(1.0f), c.pos) * glm::rotate(glm::mat4(1.0f), c.spin * (1.6f - c.life), c.axis) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.8f, 0.8f, 1.7f) * c.size * std::min(1.0f, c.life * 2.0f));
}

// 얼음은 반투명 패스에서 굴절 셰이더로 그린다. 여기(불투명 패스)는 그림자만 드리운다
void drawWorld() {
    if (!shadowPass) return;
    buildRibbon();
    drawMesh(ribbon, glm::mat4(1.0f), ice);
    forEachEdgeCrystal([](const glm::mat4& m) { drawMesh(crystalMesh(), m, ice); });
    forEachFrozenCrystal([](const glm::mat4& m, bool crystal) { if (crystal) drawMesh(crystalMesh(), m, ice); });
    forEachSpike([](const glm::mat4& m) { drawMesh(crystalMesh(), m, iceDeep); });
    for (const auto& c : chunks) drawMesh(tetraMesh, chunkMatrix(c), ice);
}

struct FxPass {
    GLint previous = 0;
    FxPass() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        glUseProgram(fx.prog);
        glUniformMatrix4fv(fx.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
        glUniform3fv(fx.eye, 1, glm::value_ptr(eyePosition()));
        glUniform1f(fx.time, globalTime);
        glEnable(GL_POLYGON_OFFSET_FILL);       // 얼음 판 위에 같은 면을 겹쳐 그려도 깊이에 지지 않게
        glPolygonOffset(-1.0f, -2.0f);
    }
    void draw(const Mesh& mesh, const glm::mat4& m, int mode, glm::vec3 color, float fade, glm::vec2 taper = {1, 1}, float fresh = 0.0f) const {
        glUniformMatrix4fv(fx.model, 1, GL_FALSE, glm::value_ptr(m));
        glUniform1f(fx.fresh, fresh);
        glUniform1i(fx.mode, mode);
        glUniform3fv(fx.color, 1, glm::value_ptr(color));
        glUniform1f(fx.fade, fade);
        glUniform2fv(fx.taper, 1, glm::value_ptr(taper));
        glBindVertexArray(mesh.vao);
        glDrawArrays(GL_TRIANGLES, 0, mesh.count);
    }
    ~FxPass() {
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindVertexArray(0);
        glUseProgram(previous);
    }
};

glm::mat4 tubeBetween(glm::vec3 a, glm::vec3 b) {
    const glm::vec3 span = b - a;
    return glm::translate(glm::mat4(1.0f), a) * orientTo(span) * glm::scale(glm::mat4(1.0f), glm::vec3(1, 1, glm::length(span)));
}

// 불투명 장면을 복사해 둔다: 얼음이 그 뒤를 굴절해 비춘다
void copyScene() {
    GLint fbo = 0, view[4];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, view);
    const int w = std::max(1, view[2]), h = std::max(1, view[3]);
    if (w != fx.w || h != fx.h) {
        if (!fx.copyTex) { glGenTextures(1, &fx.copyTex); glGenFramebuffers(1, &fx.copyFbo); }
        glBindTexture(GL_TEXTURE_2D, fx.copyTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, fx.copyFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fx.copyTex, 0);
        fx.w = w;
        fx.h = h;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    if (fbo) glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fx.copyFbo);
    glBlitFramebuffer(view[0], view[1], view[0] + w, view[1] + h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glActiveTexture(GL_TEXTURE0 + SCENE_UNIT);
    glBindTexture(GL_TEXTURE_2D, fx.copyTex);
    glActiveTexture(GL_TEXTURE0);
}

void drawEffects() {
    if (!fxReady()) return;
    buildRibbon();
    copyScene();
    const FxPass pass;
    const glm::vec3 cyan(0.45f, 0.85f, 1.0f);
    const glm::mat4 I(1.0f);

    // 1) 단단한 얼음: 블렌딩 없이 깊이를 쓰며 굴절 재질로
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glUniform1i(fx.scene, SCENE_UNIT);
    glUniform2f(fx.screen, (float)fx.w, (float)fx.h);
    if (ribbonReady && ribbon.count > 3) pass.draw(ribbon, I, 3, cyan, 1.0f);
    forEachEdgeCrystal([&](const glm::mat4& m) { pass.draw(crystalMesh(), m, 3, cyan, 1.0f); });
    forEachFrozenCrystal([&](const glm::mat4& m, bool crystal) { if (crystal) pass.draw(crystalMesh(), m, 3, cyan, 1.0f); });
    forEachSpike([&](const glm::mat4& m) { pass.draw(crystalMesh(), m, 3, cyan, 1.0f); });
    for (const auto& c : chunks) pass.draw(tetraMesh, chunkMatrix(c), 3, cyan, 1.0f, {1, 1}, 0.2f);
    for (const auto& shot : shots) pass.draw(icicleMesh(), icicleMatrix(shot.pos, shot.dir, shotGrow(shot)), 3, cyan, 1.0f, {1, 1}, 0.25f);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);

    // 2) 바닥 서리: 얼린 적과 가시 밑동에서 번진다
    const auto frostDecal = [&](glm::vec3 at, float radius, float spread, float alpha, float seed) {
        pass.draw(fx.card, glm::translate(I, at + glm::vec3(0, 0.04f, 0)) * glm::rotate(I, -PI * 0.5f, glm::vec3(1, 0, 0)) *
            glm::scale(I, glm::vec3(radius, radius, 1.0f)), 5, cyan * (0.55f * alpha), glm::clamp(spread, 0.0f, 1.05f), {1, 1}, seed);
    };
    int k = 0;
    for (const auto& enemy : enemies) {
        ++k;
        if (!enemy.alive || enemy.frozenUntil <= globalTime) continue;
        const float left = enemy.frozenUntil - globalTime;
        frostDecal(enemy.pos, 1.9f, (3.4f - left) * 3.0f, std::min(1.0f, left * 2.0f), k * 0.37f);
    }
    k = 0;
    for (const auto& s : spikes) {
        const float age = globalTime - s.born;
        ++k;
        if (age > 0.0f) frostDecal(s.pos, 1.4f * s.size + 0.4f, age * 4.0f, std::min(1.0f, (2.6f - age) * 1.5f), k * 0.61f);
    }
    // 3) 얼린 적을 감싼 얼음 껍질 빛
    for (const auto& enemy : enemies)
        if (enemy.alive && enemy.frozenUntil > globalTime)
            pass.draw(fx.tube, glm::translate(I, enemy.pos) * glm::rotate(I, -PI * 0.5f, glm::vec3(1, 0, 0)) *
                glm::scale(I, glm::vec3(0.62f, 0.62f, 2.0f)), 0, cyan, 0.9f, {1.0f, 0.75f});
    // 4) 손에서 붓 자리로 뿜는 냉기 줄기
    // 손바닥 냉기 빛 (손 모델에 가려 손가락 둘레로 번져 보인다)
    {
        const CamBasis b = camBasis();
        for (const float side : {-1.0f, 1.0f}) {
            const float push = handPose(side).push;
            const float idle = 0.1f + 0.04f * sinf(globalTime * 3.1f + side);        // 쉬고 있어도 손에 냉기가 살짝 감돈다
            const float glow = std::max(idle, push);
            if (side < 0.0f && drinkT > 0.0f) continue;
            const glm::vec3 at = palmWorld(side);
            const float size = 0.07f + 0.05f * push + 0.08f * flashQ();
            const glm::mat4 m(glm::vec4(b.right * size, 0), glm::vec4(b.up * size, 0), glm::vec4(b.back, 0), glm::vec4(at, 1));
            pass.draw(fx.card, m, 6, cyan, glow * (0.7f + 0.4f * flashQ()), {1, 1}, side * 0.3f);
        }
    }
    // Q 두 손에서 뻗는 냉기 원뿔: 손바닥에서 좁게 나와 앞으로 넓게 퍼지며 나선으로 감긴다
    if (const float q = flashQ(); q > 0.0f) {
        const glm::vec3 fwd = forwardDir();
        const float reach = 2.0f + 9.0f * std::min(1.0f, (FLASH_POSE - flashPose) / 0.35f);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec3 from = palmWorld(side);
            const glm::mat4 m = tubeBetween(from, from + fwd * reach);
            pass.draw(fx.tube, m, 1, cyan, q, {0.06f, 1.6f}, reach);
            pass.draw(fx.tube, m, 1, glm::vec3(0.9f, 0.98f, 1.0f), 1.2f * q, {0.04f, 0.6f}, reach * 2.0f);
        }
    }
    if (wave.active) {
        const float age = wave.age / 0.52f;
        const float length = specialRadius(18.0f) * age + 0.5f;
        pass.draw(fx.tube, glm::translate(I, wave.origin) * orientTo(wave.dir) *
            glm::scale(I, glm::vec3(1, 1, length)), 1, cyan, 1.0f - age * 0.8f, {0.2f, length * 0.78f});
    }
    for (const auto& shot : shots) {
        pass.draw(icicleMesh(), icicleMatrix(shot.pos, shot.dir, 1.2f * shotGrow(shot)), 2, cyan, 0.12f);      // 둘레 냉기 빛
    }
    // 얼음 알갱이: 한 메쉬로 모아 한 번에 (꼭짓점 색 자리에 판 안 좌표와 세기)
    if (!motes.empty()) {
        const CamBasis b = camBasis();
        std::vector<float> v;
        v.reserve(motes.size() * 54);
        for (const auto& m : motes) {
            const float age = globalTime - m.born, t = age / m.life;
            const float alpha = std::min(1.0f, age * 25.0f) * powf(1.0f - t, 1.3f) * (0.6f + 0.4f * sinf(globalTime * 30.0f + m.twinkle * 60.0f));
            const glm::vec3 r = b.right * m.size, u = b.up * m.size;
            const glm::vec3 c[4] = {m.pos - r - u, m.pos + r - u, m.pos + r + u, m.pos - r + u};
            const float uv[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (const int k : {0, 1, 2, 0, 2, 3})
                v.insert(v.end(), {c[k].x, c[k].y, c[k].z, b.back.x, b.back.y, b.back.z, uv[k][0], uv[k][1], alpha});
        }
        static Mesh moteMesh;
        static bool moteReady = false;
        if (!moteReady) { moteMesh = uploadMesh(v); moteReady = true; }
        else {
            glBindBuffer(GL_ARRAY_BUFFER, moteMesh.vbo);
            glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_DYNAMIC_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            moteMesh.count = (GLsizei)(v.size() / 9);
        }
        pass.draw(moteMesh, I, 7, glm::vec3(0.55f, 0.88f, 1.0f), 1.0f);
    }
    // 5) 차가운 김: 카메라를 보는 판 (VP 의 첫 두 행 = 화면 오른쪽·위 방향)
    const glm::vec3 right = glm::normalize(glm::vec3(sceneVP[0][0], sceneVP[1][0], sceneVP[2][0]));
    const glm::vec3 up = glm::normalize(glm::vec3(sceneVP[0][1], sceneVP[1][1], sceneVP[2][1]));
    const glm::vec3 back = glm::cross(right, up);
    for (const auto& p : puffs) {
        const float age = globalTime - p.born, life = age / p.life;
        const float size = p.size * (0.6f + 0.9f * life);
        const glm::mat4 m(glm::vec4(right * size, 0), glm::vec4(up * size, 0), glm::vec4(back, 0), glm::vec4(p.pos, 1));
        pass.draw(fx.card, m, 4, glm::vec3(0.7f, 0.9f, 1.0f), std::min(1.0f, age * 6.0f) * powf(1.0f - life, 1.5f) * 0.55f, {1, 1}, p.seed);
    }
}

// 구운 팔 (assets/characters/frozone/arm, Meshy): 길이 1, -X 가 손(손바닥 가운데 x -0.33), +X 가 팔꿈치, 손가락은 XY 로 펼침, 손바닥 법선 ±Z
const Model* armModel() {
    static const Model* model = loadModel("assets/characters/frozone/", "arm", true);
    return model;
}

const Model* cupModel() {
    static const Model* model = loadModel("assets/characters/frozone/", "cup", true);
    return model;
}

// palm(카메라 공간)에 손 가운데, 손끝은 팔꿈치 반대쪽, 손바닥은 face 쪽을 본다.
// 모델: +X 가 손끝(-X 가 파란 소매), 손바닥이 -Y. mirror 면 Z 를 뒤집어 왼손
glm::mat4 armPose(const glm::mat4& view, glm::vec3 palm, glm::vec3 elbow, glm::vec3 face, bool mirror) {
    constexpr float S = 0.62f;
    const glm::vec3 x = glm::normalize(palm - elbow);
    const glm::vec3 y = -glm::normalize(face - x * glm::dot(face, x));
    const glm::mat4 basis(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(glm::cross(x, y), 0), glm::vec4(palm, 1));
    return view * basis * glm::scale(glm::mat4(1), {S, S, mirror ? -S : S}) * glm::translate(glm::mat4(1), {-0.33f, 0.0f, 0.0f});
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const glm::mat4 view = invView * TRS({bx, by, 0}, {1, 1, 1});
    const float drinkUp = drinkT > 0.0f ? std::min(1.0f, std::min(specialPrep(DRINK_TIME) - drinkT, drinkT) * 5.0f) : 0.0f;
    const Material skin{glm::vec3(1.0f), 0.5f, 40.0f, 0.0f, PAT_MODEL};
    for (const float side : {-1.0f, 1.0f}) {
        const HandPose h = handPose(side);
        // 냉기를 쓰는 손은 장갑에 서리가 앉아 푸르스름해진다
        Material glove = skin;
        glove.color = glm::mix(glm::vec3(1.0f), glm::vec3(0.82f, 0.94f, 1.12f), h.push * 0.8f);
        const glm::mat4 pose = armPose(view, h.palm, h.elbow, h.face, side < 0.0f);
        if (const Model* model = armModel()) drawModel(model, pose, glove);
        if (side < 0.0f && drinkUp > 0.0f) {
            // 종이컵: 손바닥 앞에 세워 들고, 마실수록 입 쪽으로 기울인다
            const glm::mat4 cup = glm::translate(view, h.palm + h.face * 0.045f + glm::vec3(0.0f, 0.02f, 0.0f)) *
                glm::rotate(glm::mat4(1.0f), 0.7f * drinkUp, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.1f));
            if (const Model* model = cupModel()) drawModel(model, cup, skin);
        }
    }
}

void drawHud(Batch2D& batch, int width, int height) {
    const float scale = height / 360.0f;
    const auto label = [&](const std::string& text, int y) {
        drawText(batch, width - textWidth(text, scale) - 12.0f * scale, y * scale, scale, text,
            glm::vec4(0.74f, 0.9f, 1.0f, 1.0f));
    };
    const int q = (int)ceilf(std::max(0.0f, flashReady - globalTime));
    const int e = (int)ceilf(std::max(0.0f, drinkReady - globalTime));
    label(q > 0 ? "[Q] FREEZE " + std::to_string(q) : "[Q] FREEZE READY", 16);
    label(drinkT > 0.0f ? "[E] DRINKING" : e > 0 ? "[E] DRINK " + std::to_string(e) : "[E] DRINK READY", 30);
    if (riding) label(abilityHeld(AK_SHIFT) ? "ICE SKATE  SPACE LEAP" : "ON ICE", 44);
    label(cooldownLabel("[RMB] SHARD", shardReady - globalTime), 58);
    // 물 게이지 (화면 아래 가운데, 불릿타임 게이지 자리)
    const float w = 150.0f * scale, h = 6.0f * scale;
    const float x = width * 0.5f - w * 0.5f, y = 26.0f * scale;
    const float fill = waterLevel / WATER_MAX;
    const bool low = fill < 0.2f && fmodf(globalTime, 0.5f) < 0.25f;
    batch.rect(x - scale, y - scale, w + 2 * scale, h + 2 * scale, glm::vec4(0.02f, 0.05f, 0.1f, 0.7f));
    batch.rect(x, y, w * fill, h, low ? glm::vec4(1.0f, 0.45f, 0.4f, 0.95f) : glm::vec4(0.35f, 0.75f, 1.0f, 0.95f));
    drawTextCentered(batch, width * 0.5f, y + h + 4.0f * scale, scale, "WATER", glm::vec4(0.74f, 0.9f, 1.0f, 0.9f));
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 8;
    ability.name = "FROZONE";
    ability.help = "HOLD LMB DRAW ICE   RMB SHARD   Q FLASH FREEZE\nE DRINK WATER   SHIFT RUN - FASTER ON ICE   SPACE LEAP";
    ability.lmb = startDraw;
    ability.rmb = fireShard;
    ability.q = flashFreeze;
    ability.e = drink;
    ability.shift = noop;
    ability.release = release;
    ability.moveMul = runMul;
    ability.flightVelocity = iceVelocity;
    ability.enemyBulletBarrier = iceBarrier;
    ability.update = tick;
    ability.equip = equip;
    ability.unequip = clearRoom;
    ability.enterRoom = clearRoom;
    ability.reset = reset;
    ability.drawWorld = drawWorld;
    ability.drawEffects = drawEffects;
    ability.drawHand = drawHand;
    ability.drawHud = drawHud;
    return ability;
}

REGISTER_ABILITY(definition());

} // namespace

int frozoneIceNodes() { return totalNodes(); }
float frozoneWater() { return waterLevel; }
bool frozoneRiding() { return riding; }
glm::vec3 frozoneIcePoint(int node, glm::vec3* normal, glm::vec3* tangent) {
    if (strokes.empty() || node < 0 || node >= (int)strokes.back().nodes.size()) return glm::vec3(0.0f);
    const Node& n = strokes.back().nodes[node];
    if (normal) *normal = n.n;
    if (tangent) *tangent = n.t;
    return n.p;
}
