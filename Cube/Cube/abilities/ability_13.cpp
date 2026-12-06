// 능력 13: 여의봉, 분신과 근두운 (검은신화 오공 느낌)
// 팔·여의봉·분신 모델은 Meshy 로 만들어 tools/wukong_bake.py 로 구웠다. 소리는 Unity AI(ElevenLabs SFX).
// 이펙트는 모두 카메라를 보는 사각형(잔상 띠·섬광·충격 고리·불똥 줄·연기)을 자체 셰이더 하나로 그린다
#include "ability_shapes.h"
#include "cooldown_hud.h"

namespace {
using namespace abilityShapes;

const char* DIR = "assets/characters/wukong/";
constexpr float CapLength = 4.444f;     // 금테 한쪽 길이 (지름 배수), tools/wukong_bake.py 가 찍는 값
Model* part(const char* name) { return loadModel(DIR, name, true); }
// 장면 셰이더의 반사광이 흰색이라 Meshy 금색이 은색처럼 바랜다. 색조를 곱해 금·붉은 옻칠을 살린다
const Material armMat = modelMaterial({1.0f, 0.86f, 0.62f}), capMat = modelMaterial({1.0f, 0.76f, 0.38f}),
    shaftMat = modelMaterial({1.0f, 0.72f, 0.66f}), cloneMat = modelMaterial({1.0f, 0.90f, 0.72f});
constexpr float CloneHeight = 2.25f;
float rnd() { return (float)rand() / (float)RAND_MAX; }
float rnd(float a, float b) { return a + (b - a) * rnd(); }

constexpr float ChargeTime = 0.70f, ShortReach = 4.0f, LongReach = 15.0f;
constexpr float ThrustCooldown = 2.0f, StaffDiameter = 0.052f, CloudTime = 2.475f, CloudLength = 3.6f;
// 거대 봉은 손에 쥔 채 커진다. 눈 바로 앞이라 너무 굵으면 화면을 다 가린다
constexpr float GiantLength = 23.0f, GiantDiameter = 0.55f, ShockRadius = 4.3f;
constexpr float RaiseEnd = 0.38f, FallStart = 0.58f, ImpactTime = 1.04f, SlamEnd = 1.48f;
constexpr float SlamSide = 0.75f;     // 내리찍는 손(봉 축)이 오른쪽으로 비켜 있어야 누운 봉이 시선과 겹치지 않고 길게 보인다
constexpr float BlowTime = 0.31f, CloneAppear = 0.70f, TrailLife = 0.9f, CloneLife = 4.5f;
const Material bronze{{0.56f, 0.36f, 0.16f}, 0.59f, 47, 0.022f, PAT_BRUSHED};
const Material edge{{0.86f, 0.60f, 0.26f}, 0.64f, 51, 0.07f, PAT_PLAIN};
const Material mist{{0.95f, 0.98f, 1.0f}, 0.24f, 24, 0.29f, PAT_PLAIN};
const Material goldGlow{{1.0f, 0.68f, 0.23f}, 0.30f, 20, 0.8f, PAT_PLAIN};
// 이펙트 색 (가산은 밝기까지, 연기는 장면 노출에 맞춰 낮게)
const glm::vec3 gold{1.0f, 0.62f, 0.18f}, ember{1.0f, 0.45f, 0.12f};
const glm::vec3 dustColor{0.40f, 0.35f, 0.29f}, cloudColor{0.92f, 0.88f, 0.80f}, stone{0.34f, 0.30f, 0.26f};

// 상태
float meleeReady = 0, thrustReady = 0, slamReady = 0, cloneReady = 0, cloudReady = 0;
float thrustPose = 0, slamAge = -1, splitAge = -1, cloneTime = 0, cloudTime = 0;
float charge = 0, trailWait = 0, puffWait = 0;
float hitStop = 0, kick = 0, spin = 0;    // spin: RMB 모을 때 봉이 돈 각도            // 맞힌 순간 멈춤(초), 화면 튐 세기
bool charging = false;
bool wasDead = false;
float lastHurtT = 0, voiceFree = 0;
int lastKills = 0;
std::vector<float> killTimes;      // 4초 안 처치 시각 (연속 처치면 웃음)

// 대사는 한 번에 하나: 말하는 동안(2.4초, 가장 긴 줄 길이) 새 대사는 건너뛴다. force 는 끊고 들어간다
void say(const char* line, float chance = 1.0f, bool force = false) {
    if ((!force && globalTime < voiceFree) || (float)rand() / (float)RAND_MAX > chance) return;
    voiceFree = globalTime + 2.4f;
    playSound(std::string("wukong/") + line, 1.3f);
}
glm::vec3 thrustStart{}, thrustEnd{}, thrustHit{}, thrustGrip{}, slamForward{}, cloudDir{};
float slamFloor = 0, cloudBank = 0;      // cloudBank: 근두운이 도는 쪽으로 기운 각도
std::vector<glm::vec4> cloudTrail;      // 근두운 금빛 꼬리: xyz 위치, w 찍힌 시각
// 분신 뼈대 동작: tools/wukong_bake.py clone() 이 Meshy 리깅 + 공격 동작 4개와 달리기를 굽는다 (clone.mesh, clone_anim.bin).
// 엔진에 스키닝이 없어 겐지(능력 3)처럼 CPU 로 정점을 섞어 매번 올린다
enum CloneClip { CC_IDLE, CC_SMASH, CC_SLASH, CC_THRUST, CC_RUN, CC_COUNT };
const char* const CloneClipNames[CC_COUNT] = {"Combat_Stance", "Attack", "Left_Slash", "Thrust_Slash", "Running"};
constexpr int CloneHand = 15;                                   // 오른손 뼈 (굽기가 찍는 번호)
const glm::vec3 CloneStaffDir{-0.112f, 0.857f, 0.503f};          // 오른손 뼈 공간의 봉 방향: 대기 자세에서 앞·위를 겨눈다
constexpr float CloneStrikeSpeed = 1.35f, CloneFade = 0.12f;
struct CloneRig {
    struct Clip { float fps = 30, hitT = 0; int frames = 0; std::vector<glm::vec4> rows; };     // 프레임 × 뼈 × 3 행
    bool ok = false;
    int bones = 0;
    std::vector<float> bind, posed;
    std::vector<uint16_t> joints;
    std::vector<uint8_t> weights;
    std::vector<glm::vec3> bindPos;
    Clip clip[CC_COUNT];
    // 분신마다 따로 둔 정점 버퍼 (색인·텍스처는 공유). 그림자·본 패스가 같은 자세를 다시 스키닝하지 않게 마지막 자세를 기억한다
    struct Skin { Model model; int clip = -1, from = -1; float clipT = 0, fromT = 0, fadeT = 0, offset = 0; glm::vec3 a{}, b{}; } skin[2];
};
bool readBytes(const std::string& name, std::vector<char>& data) {
    for (const char* base : {"", "Cube/"}) {
        std::ifstream file(std::string(base) + DIR + name, std::ios::binary);
        if (!file.is_open()) continue;
        data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }
    return false;
}

CloneRig& cloneRig() {
    static CloneRig rig = [] {
        CloneRig r;
        std::vector<char> mesh, anim;
        if (!part("clone") || !readBytes("clone.mesh", mesh) || !readBytes("clone_anim.bin", anim)) return r;
        size_t at = 4;
        auto take = [&](const std::vector<char>& d, void* out, size_t bytes) {
            if (at + bytes > d.size()) return false;
            memcpy(out, d.data() + at, bytes);
            at += bytes;
            return true;
        };
        uint32_t nv = 0, ni = 0, bones = 0, clips = 0, nv2 = 0;
        if (!take(mesh, &nv, 4) || !take(mesh, &ni, 4)) return r;
        r.bind.resize((size_t)nv * 8);
        if (!take(mesh, r.bind.data(), r.bind.size() * 4)) return r;
        at = 4;
        if (memcmp(anim.data(), "CUBA", 4) != 0 || !take(anim, &bones, 4) || !take(anim, &clips, 4) || !take(anim, &nv2, 4) ||
            nv2 != nv || clips != CC_COUNT || bones <= CloneHand) return r;
        r.bones = (int)bones;
        r.joints.resize((size_t)nv * 4);
        r.weights.resize((size_t)nv * 4);
        r.bindPos.resize(bones);
        if (!take(anim, r.joints.data(), r.joints.size() * 2) || !take(anim, r.weights.data(), r.weights.size()) ||
            !take(anim, r.bindPos.data(), bones * 12)) return r;
        for (auto& c : r.clip) {
            char name[16];
            uint32_t frames = 0;
            if (!take(anim, name, 16) || !take(anim, &c.fps, 4) || !take(anim, &frames, 4) || !take(anim, &c.hitT, 4) || !frames) return r;
            if (strncmp(name, CloneClipNames[&c - r.clip], 16) != 0) return r;      // 굽기 순서와 enum 이 어긋남
            c.frames = (int)frames;
            c.rows.resize((size_t)frames * bones * 3);
            if (!take(anim, c.rows.data(), c.rows.size() * 16)) return r;
        }
        for (uint16_t j : r.joints) if (j >= bones) return r;
        r.posed = r.bind;
        r.ok = at == anim.size();
        for (CloneRig::Skin& k : r.skin) {
            k.model = *part("clone");
            glGenVertexArrays(1, &k.model.mesh.vao);
            glGenBuffers(1, &k.model.mesh.vbo);
            glBindVertexArray(k.model.mesh.vao);
            glBindBuffer(GL_ARRAY_BUFFER, k.model.mesh.vbo);
            glBufferData(GL_ARRAY_BUFFER, r.bind.size() * sizeof(float), r.bind.data(), GL_DYNAMIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, part("clone")->mesh.ebo);
            const GLsizei stride = 8 * sizeof(float);       // model.cpp 의 .mesh 정점 배치와 같다
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
            glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
            for (int a : { 0, 1, 10 }) glEnableVertexAttribArray(a);
            glBindVertexArray(0);
        }
        return r;
    }();
    return rig;
}

float cloneClipLength(int clip) {
    const CloneRig::Clip& c = cloneRig().clip[clip];
    return c.frames > 1 ? (c.frames - 1) / c.fps : 0.0f;
}


// 분신: 각자 가까운 적에게 걸어가 치고, 플레이어의 LMB·RMB·Q 를 제자리에서 따라 한다
struct Clone {
    glm::vec3 feet{}, facing{}, aim{};
    float attack = 0, wait = 0;
    bool extending = false;
    int clip = CC_IDLE, from = CC_IDLE, swings = 0;      // 뼈대 동작: 지금 클립, 섞여 나가는 클립, 스스로 친 횟수
    float clipT = 0, fromT = 0, fadeT = 1, speed = 1;
    bool running = false;
};
Clone clones[2];
struct CloneSlam { glm::vec3 base, forward; };
std::vector<CloneSlam> cloneSlams;
enum SwingKind { SWEEP, RISE, SMASH };
int combo = 0;        // LMB 몇 번째 타 (Swings 번호)

void playCloneClip(Clone& c, int clip, float t, float speed = CloneStrikeSpeed) {
    if (!cloneRig().ok) return;
    c.from = c.clip;
    c.fromT = c.clipT;
    c.fadeT = 0;
    c.clip = clip;
    c.clipT = t;
    c.speed = speed;
}

// 분신이 스스로 치거나 따라 칠 때: 맞는 순간 조금 앞부터 틀어 봉이 닿는 때와 피해가 맞물리게
void strikeClip(Clone& c, int clip) { playCloneClip(c, clip, std::max(0.0f, cloneRig().clip[clip].hitT - 0.18f)); }

// 공격 클립이 끝나거나 걷기·서기가 바뀌면 쉬는 클립으로
void advanceClone(Clone& c, float dt) {
    c.fadeT += dt;
    c.fromT += dt;
    const bool resting = c.clip == CC_IDLE || c.clip == CC_RUN;
    c.clipT += resting ? dt : dt * c.speed;
    const int rest = c.running ? CC_RUN : CC_IDLE;
    if (resting ? c.clip != rest : c.clipT >= cloneClipLength(c.clip)) playCloneClip(c, rest, 0, 1.0f);
}

// 클립 clip 의 t 초 뼈 행렬 (대기·달리기는 반복)
void samplePose(int clip, float t, std::vector<glm::vec4>& out) {
    const CloneRig& r = cloneRig();
    const CloneRig::Clip& c = r.clip[clip];
    const float length = cloneClipLength(clip);
    if ((clip == CC_IDLE || clip == CC_RUN) && length > 0) t = fmodf(t, length);
    const float frame = glm::clamp(t * c.fps, 0.0f, (float)(c.frames - 1));
    const int f0 = (int)frame, f1 = std::min(f0 + 1, c.frames - 1);
    out.resize((size_t)r.bones * 3);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = glm::mix(c.rows[(size_t)f0 * r.bones * 3 + i], c.rows[(size_t)f1 * r.bones * 3 + i], frame - f0);
}

// 분신 하나의 자세를 그 분신 정점 버퍼에 올리고 (자세가 그대로면 건너뛴다) 오른손 봉 양끝(모델 공간)이 담긴 칸을 돌려준다
const CloneRig::Skin& skinClone(const Clone& c, int slot, float offset) {
    CloneRig& r = cloneRig();
    CloneRig::Skin& k = r.skin[slot];
    if (k.clip == c.clip && k.from == c.from && k.clipT == c.clipT && k.fromT == c.fromT && k.fadeT == c.fadeT && k.offset == offset) return k;
    k.clip = c.clip; k.from = c.from; k.clipT = c.clipT; k.fromT = c.fromT; k.fadeT = c.fadeT; k.offset = offset;
    static std::vector<glm::vec4> pose, from;
    samplePose(c.clip, c.clipT + (c.clip == CC_IDLE ? offset : 0.0f), pose);
    const float fade = glm::smoothstep(0.0f, CloneFade, c.fadeT);
    if (fade < 1) {
        samplePose(c.from, c.fromT + (c.from == CC_IDLE ? offset : 0.0f), from);
        for (size_t i = 0; i < pose.size(); ++i) pose[i] = glm::mix(from[i], pose[i], fade);
    }
    const size_t count = r.bind.size() / 8;
    for (size_t v = 0; v < count; ++v) {
        glm::vec4 m[3]{};
        for (int k = 0; k < 4; ++k) {
            const float w = r.weights[v * 4 + k] * (1.0f / 255.0f);
            if (w <= 0) continue;
            const glm::vec4* b = &pose[(size_t)r.joints[v * 4 + k] * 3];
            for (int row = 0; row < 3; ++row) m[row] += b[row] * w;
        }
        const float* in = &r.bind[v * 8];
        float* out = &r.posed[v * 8];
        const glm::vec4 p(in[0], in[1], in[2], 1), n(in[3], in[4], in[5], 0);
        const glm::vec3 normal = glm::normalize(glm::vec3(glm::dot(m[0], n), glm::dot(m[1], n), glm::dot(m[2], n)) + 1e-9f);
        for (int row = 0; row < 3; ++row) out[row] = glm::dot(m[row], p);
        out[3] = normal.x; out[4] = normal.y; out[5] = normal.z;
    }
    glBindBuffer(GL_ARRAY_BUFFER, k.model.mesh.vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, r.posed.size() * sizeof(float), r.posed.data());
    const glm::vec4* hand = &pose[CloneHand * 3];
    const glm::vec4 bp(r.bindPos[CloneHand], 1), sd(CloneStaffDir, 0);
    const glm::vec3 grip(glm::dot(hand[0], bp), glm::dot(hand[1], bp), glm::dot(hand[2], bp));
    const glm::vec3 dir = glm::normalize(glm::vec3(glm::dot(hand[0], sd), glm::dot(hand[1], sd), glm::dot(hand[2], sd)));
    k.a = grip - dir * 0.35f;
    k.b = grip + dir * 0.75f;
    return k;
}

glm::vec3 sideOf(glm::vec3 forward) { return glm::cross(forward, glm::vec3(0, 1, 0)); }
glm::vec3 cloneOffset(float side) { return sideOf(flatForward()) * (side * 1.33f) + flatForward() * 2.1f; }
glm::vec3 cloneFeet(float side) { return clippedEnd(player.pos + glm::vec3(0, 1.0f, 0),
    player.pos + glm::vec3(0, 1.0f, 0) + cloneOffset(side)) - glm::vec3(0, 1.0f, 0); }

glm::mat4 camMatrix() {
    const glm::vec3 eye = eyePosition();
    return glm::inverse(glm::lookAt(eye, eye + forwardDir(), glm::vec3(0, 1, 0)));
}
glm::vec3 camToWorld(glm::vec3 p) { return glm::vec3(camMatrix() * glm::vec4(p, 1)); }

// RMB 모으기: 오른손이 봉 가운데를 쥐고 화면 오른쪽에서 바람개비처럼 돌린다 (카메라 공간)
glm::vec3 twirlCenter() { return {0.30f, -0.26f, -0.80f}; }
glm::vec3 twirlDir(float angle) { return glm::normalize(glm::vec3(cosf(angle), sinf(angle) * 0.85f, sinf(angle) * 0.45f)); }

// =====================================================================================
// 파티클: 연기(덮는 반투명), 불똥 줄·섬광·고리(가산)
// =====================================================================================
enum Kind { P_SMOKE, P_EMBER, P_FLASH, P_RING, P_PILLAR };
struct Particle { glm::vec3 pos, vel, normal; glm::vec4 color; float age, life, size, grow, drag, gravity, seed; int kind; };
std::vector<Particle> particles;

void emit(int kind, glm::vec3 pos, glm::vec3 vel, float life, float size, glm::vec4 color,
    float grow = 0, float drag = 0, float gravity = 0, glm::vec3 normal = glm::vec3(0)) {
    if (particles.size() >= 700) return;
    particles.push_back({pos, vel, normal, color, 0, life, size, grow, drag, gravity, rnd(), kind});
}
glm::vec3 randomDir() {
    const glm::vec3 d(rnd(-1, 1), rnd(-1, 1), rnd(-1, 1));
    return glm::length(d) > 0.01f ? glm::normalize(d) : glm::vec3(0, 1, 0);
}
void flash(glm::vec3 at, float size, float life, glm::vec3 color, float alpha = 1.0f) {
    emit(P_FLASH, at, glm::vec3(0), life, size, glm::vec4(color, alpha));
}
void ring(glm::vec3 at, glm::vec3 normal, float size, float life, glm::vec3 color, float alpha = 1.0f) {
    emit(P_RING, at, glm::vec3(0), life, size, glm::vec4(color, alpha), 0, 0, 0, normal);
}
// 빛기둥: 땅에서 하늘로 솟았다가 가늘어지며 꺼진다 (size 높이, grow 굵기)
void pillar(glm::vec3 at, float height, float width, float life, glm::vec3 color) {
    emit(P_PILLAR, at, glm::vec3(0), life, height, glm::vec4(color, 1), width);
}
// 불똥: bias 쪽으로 쏠려 튀고 중력에 떨어진다
void embers(glm::vec3 at, int count, float speed, glm::vec3 bias = glm::vec3(0), glm::vec3 color = ember) {
    for (int i = 0; i < count; ++i)
        emit(P_EMBER, at, (randomDir() + bias) * speed * rnd(0.4f, 1.0f) + glm::vec3(0, speed * 0.25f, 0),
            rnd(0.3f, 0.65f), rnd(0.03f, 0.06f), glm::vec4(color * 2.2f, 1), 0, 1.5f, 9.0f);
}
void dust(glm::vec3 at, int count, float spread, glm::vec3 vel, float size, float life, glm::vec3 color = dustColor, float alpha = 0.7f) {
    for (int i = 0; i < count; ++i)
        emit(P_SMOKE, at + randomDir() * spread, vel + randomDir() * glm::length(vel) * 0.3f + glm::vec3(0, 0.4f, 0),
            life * rnd(0.75f, 1.25f), size * rnd(0.7f, 1.3f), glm::vec4(color * rnd(0.85f, 1.1f), alpha), 1.4f, 2.2f, -0.3f);
}

// 돌 부스러기: 엔진 파편(shards)을 빌려 쓴다
void rocks(glm::vec3 at, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        Shard s;
        s.pos = at + glm::vec3(rnd(-0.3f, 0.3f), 0.1f, rnd(-0.3f, 0.3f));
        s.vel = glm::vec3(rnd(-1, 1), 0.8f + rnd(), rnd(-1, 1)) * speed;
        s.axis = randomDir();
        s.angle = rnd() * 6.28f;
        s.angVel = rnd(4, 14);
        s.size = rnd(0.08f, 0.28f);
        s.life = rnd(1.2f, 2.2f);
        s.glow = false;
        s.color = stone * rnd(0.7f, 1.2f);
        shards.push_back(s);
    }
}

// =====================================================================================
// 이펙트 셰이더: 사각형 하나하나가 모양(mode)을 가진다
//   0 잔상 띠 (uv.x 0 방금 → 1 오래됨, uv.y 0 안쪽 → 1 봉 끝이 가장 밝다)
//   1 둥근 빛 (가운데 흰 심 + 번짐)   2 가시 충격 고리   3 혜성 줄 (uv.x 1 이 머리)
//   4.xx 만화 구름 터짐 플립북 (덮는 반투명, 소수부 = 나이 0~1)   5.xx 뾰족 섬광 플립북 (소수부 = 나이)
//   6 상서구름 (근두운 몸통)
// 모양 텍스처는 마블 라이벌즈 VFX 를 구운 fx_atlas.png (tools/wukong_fx_bake.py)
// =====================================================================================
const char* FX_VS = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
layout(location = 3) in float aMode;
uniform mat4 uVP;
out vec2 vUv;
out vec4 vColor;
out float vMode;
void main() { vUv = aUv; vColor = aColor; vMode = aMode; gl_Position = uVP * vec4(aPos, 1.0); }
)";
const char* FX_FS = R"(
in vec2 vUv;
in vec4 vColor;
in float vMode;
uniform float uTime;
uniform sampler2D uAtlas;
out vec4 frag;
// 아틀라스 칸 (픽셀, 위가 0): 칸 안 uv (v 1 이 위) → 텍스처 좌표
vec2 cell(vec2 uv, vec4 box) { uv = clamp(uv, 0.002, 0.998); return (box.xy + vec2(uv.x, 1.0 - uv.y) * box.zw) / 2048.0; }
vec2 frame(vec2 uv, vec4 box, int cols, int rows, float age) {
    int f = min(int(age * float(cols * rows)), cols * rows - 1);
    vec2 size = box.zw / vec2(cols, rows);
    return cell(uv, vec4(box.xy + vec2(f % cols, f / cols) * size, size));
}
void main() {
    vec2 c = vUv * 2.0 - 1.0;
    float r = length(c);
    float mode = floor(vMode + 0.0005), sub = vMode - mode;
    vec3 white = vec3(1.0, 0.95, 0.84) * max(1.0, max(vColor.r, max(vColor.g, vColor.b)));      // 밝게 준 색은 심도 그만큼 밝게 (HDR → 번짐)
    // 칸 하나를 한 번만 읽는다 (갈래마다 읽으면 밉맵 미분이 흔들린다)
    vec2 at = vec2(0.0);
    if (mode < 0.5) at = cell(vec2(vUv.x * 0.7 + fract(uTime * 0.9) * 0.3, vUv.y * 0.8 + 0.1), vec4(0, 1024, 1024, 256));
    else if (mode < 2.5 && mode > 1.5) at = cell(vUv, vec4(1024, 512, 512, 512));
    else if (mode < 3.5 && mode > 2.5) at = cell(vec2(1.0 - vUv.x, vUv.y), vec4(1536, 512, 512, 128));
    else if (mode < 4.5 && mode > 3.5) at = frame(vUv, vec4(0, 0, 1024, 1024), 4, 4, sub);
    else if (mode < 5.5 && mode > 4.5) at = frame(vUv, vec4(1024, 0, 1024, 512), 4, 2, sub);
    else if (mode > 5.5) at = cell(vUv, vec4(0, 1280, 1024, 256));
    vec4 tex = texture(uAtlas, at);
    if (mode < 0.5) {               // 봉 잔상: 물결 기운 띠 + 끝쪽 흰 심
        float fresh = pow(clamp(1.0 - vUv.x, 0.0, 1.0), 1.3);
        float edge = smoothstep(0.55, 0.95, vUv.y);
        vec3 col = mix(vColor.rgb, white, edge * fresh);
        frag = vec4(col, vColor.a * fresh * (tex.a * 1.3 + edge * 0.5) * (1.0 - smoothstep(0.92, 1.0, vUv.y)));
    } else if (mode < 1.5) {        // 둥근 빛 (모으기 구슬, 근두운 아래 금빛)
        float core = exp(-r * r * 10.0);
        float halo = exp(-r * r * 2.8) * 0.35;
        frag = vec4(mix(vColor.rgb, white, core), vColor.a * min(1.0, core * 1.2 + halo));
    } else if (mode < 2.5) {        // 가시 고리
        frag = vec4(mix(vColor.rgb, white, tex.a * tex.a * 0.5), vColor.a * tex.a);
    } else if (mode < 3.5) {        // 혜성 줄
        frag = vec4(mix(vColor.rgb, white, tex.a * vUv.x * 0.7), vColor.a * tex.a);
    } else if (mode < 4.5) {        // 만화 구름 터짐 (덮는 반투명, 음영은 텍스처 회색)
        frag = vec4(vColor.rgb * mix(0.6, 1.1, tex.r), vColor.a * tex.a);
    } else if (mode < 5.5) {        // 뾰족 섬광
        frag = vec4(mix(vColor.rgb, white, 0.6), vColor.a * tex.a);
    } else {                        // 상서구름 (색 그대로에 물들임)
        frag = vec4(tex.rgb * vColor.rgb, vColor.a * tex.a);
    }
}
)";

struct FxVert { glm::vec3 pos; glm::vec2 uv; glm::vec4 color; float mode; };
std::vector<FxVert> glowVerts, smokeVerts;      // 가산 / 덮는 반투명
struct FxGpu { bool tried = false; GLuint prog = 0, vao = 0, vbo = 0, atlas = 0; GLint vp = -1, time = -1, atlasAt = -1; } fxGpu;

bool fxReady() {
    if (fxGpu.tried) return fxGpu.prog != 0;
    fxGpu.tried = true;
    const GLuint vs = compileShader(GL_VERTEX_SHADER, std::string("#version 330 core\n") + FX_VS, "wukong fx vs");
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, std::string("#version 330 core\n") + FX_FS, "wukong fx fs");
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { std::cerr << "[wukong] 이펙트 셰이더 링크 실패\n"; glDeleteProgram(prog); return false; }
    fxGpu.prog = prog;
    fxGpu.vp = glGetUniformLocation(prog, "uVP");
    fxGpu.time = glGetUniformLocation(prog, "uTime");
    fxGpu.atlasAt = glGetUniformLocation(prog, "uAtlas");
    fxGpu.atlas = loadTexture2D(std::string(DIR) + "fx_atlas.png", true);
    glGenVertexArrays(1, &fxGpu.vao);
    glGenBuffers(1, &fxGpu.vbo);
    glBindVertexArray(fxGpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, fxGpu.vbo);
    const GLsizei stride = sizeof(FxVert);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, pos));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, uv));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, color));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(FxVert, mode));
    for (GLuint i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
    glBindVertexArray(0);
    return true;
}

// 구름 터짐 플립북: 0번 칸은 반짝임이라 1번부터 나이에 맞춰 넘긴다
float puffMode(float age) { return 4.0f + (1.0f + std::clamp(age, 0.0f, 1.0f) * 14.99f) / 16.0f; }
// 근두운 몸통처럼 머무는 구름: 다 부푼 1~3번 칸 중 하나
float puffStill(int k) { return 4.0f + (1.0f + k % 3 + 0.5f) / 16.0f; }

// 네 모서리 a(0,0) b(1,0) c(1,1) d(0,1)
void quad4(std::vector<FxVert>& out, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
    glm::vec2 ua, glm::vec2 ub, glm::vec2 uc, glm::vec2 ud, glm::vec4 color, float mode) {
    out.push_back({a, ua, color, mode}); out.push_back({b, ub, color, mode}); out.push_back({c, uc, color, mode});
    out.push_back({a, ua, color, mode}); out.push_back({c, uc, color, mode}); out.push_back({d, ud, color, mode});
}
void quad(std::vector<FxVert>& out, glm::vec3 center, glm::vec3 ax, glm::vec3 ay, glm::vec4 color, float mode) {
    quad4(out, center - ax - ay, center + ax - ay, center + ax + ay, center - ax + ay, {0, 0}, {1, 0}, {1, 1}, {0, 1}, color, mode);
}
// 잔상 띠: inner[i]~outer[i] 가 한 시점의 봉 (i 0 이 방금). alpha 는 띠 전체 세기
void ribbon(const std::vector<glm::vec3>& inner, const std::vector<glm::vec3>& outer, glm::vec3 color, float alpha) {
    const size_t n = std::min(inner.size(), outer.size());
    if (n < 2 || alpha <= 0.002f) return;
    for (size_t i = 0; i + 1 < n; ++i) {
        const float u0 = float(i) / (n - 1), u1 = float(i + 1) / (n - 1);
        quad4(glowVerts, inner[i], inner[i + 1], outer[i + 1], outer[i], {u0, 0}, {u1, 0}, {u1, 1}, {u0, 1}, glm::vec4(color, alpha), 0);
    }
}

// =====================================================================================
// 판정
// =====================================================================================
bool inLine(Enemy& enemy, glm::vec3 start, glm::vec3 end, float padding) {
    if (!visibleEnemy(enemy, start)) return false;
    const glm::vec3 path = end - start;
    const float len2 = glm::dot(path, path);
    if (len2 < 0.0001f) return false;
    const glm::vec3 center = enemyCenter(enemy);
    const float t = glm::clamp(glm::dot(center - start, path) / len2, 0.0f, 1.0f);
    const glm::vec3 delta = start + path * t - center;
    const float scale = enemy.enlargedUntil > globalTime ? 1.6f : 1.0f;
    return glm::length(glm::vec2(delta.x, delta.z)) < ENEMY_R * scale + padding &&
        fabsf(delta.y) < (enemy.drone ? 0.56f : ENEMY_H * 0.48f * scale) + padding;
}

// 맞은 자리 효과: 금빛 섬광, 불똥이 맞은 방향으로 튀고, 먼지가 조금
void impactFx(glm::vec3 at, glm::vec3 dir, float power) {
    flash(at, 1.4f * power, 0.2f, gold * 1.8f);
    flash(at, 0.5f * power, 0.1f, glm::vec3(1.0f, 0.9f, 0.7f) * 2.0f);
    ring(at, dir, 1.3f * power, 0.22f, gold * 1.8f, 0.9f);
    embers(at, (int)(18 * power), 9.0f * power, dir * 0.9f);
    dust(at, 3, 0.2f, dir * 1.5f, 0.6f * power, 0.7f);
}

int lastHits = 0;      // 마지막 판정이 맞힌 적 수 (맞는 소리를 한 번만 내려고)
glm::vec3 hitLine(glm::vec3 start, glm::vec3 end, float damage, float padding) {
    lastHits = 0;
    end = clippedEnd(start, end);
    const glm::vec3 path = end - start;
    if (glm::length(path) < 0.001f) return end;
    const glm::vec3 dir = glm::normalize(path);
    glm::vec3 nearest = end;
    float best = glm::distance(start, end) + 0.1f;
    for (auto& enemy : enemies) {
        if (!inLine(enemy, start, end, padding)) continue;
        const glm::vec3 center = enemyCenter(enemy);
        const float depth = glm::dot(center - start, dir);
        if (depth < best) { best = depth; nearest = center; }
        damageEnemy(enemy, damage, dir);
        ++lastHits;
        impactFx(center - dir * 0.35f, -dir, 0.8f);
    }
    return nearest;
}

void fightWithClones(float dt) {
    for (Clone& clone : clones) {
        clone.wait = std::max(0.0f, clone.wait - dt);
        clone.attack = std::max(0.0f, clone.attack - dt);
        clone.running = false;
        if (clone.attack > 0.0f || charging) continue;
        const glm::vec3 from = clone.feet + glm::vec3(0, 1.05f, 0);
        Enemy* target = nullptr;
        float nearest = 24.0f;
        for (auto& enemy : enemies) {
            const float distance = glm::distance(from, enemyCenter(enemy));
            if (distance < nearest && visibleEnemy(enemy, from)) {
                nearest = distance;
                target = &enemy;
            }
        }
        if (!target) continue;
        clone.aim = enemyCenter(*target);
        const glm::vec3 offset = clone.aim - from;
        const glm::vec3 flat(offset.x, 0, offset.z);
        const float distance = glm::length(flat);
        if (distance > 0.01f) clone.facing = flat / distance;
        if (distance > 1.7f) {
            const float step = std::min(distance - 1.7f, dt * 7.0f);
            const float clearance = 0.24f;
            const glm::vec3 end = clippedEnd(from, from + clone.facing * (step + clearance));
            glm::vec3 feet = clone.feet + clone.facing * glm::clamp(glm::distance(from, end) - clearance, 0.0f, step);
            const float floor = groundHeightAt(feet, clearance);
            if (fabsf(feet.y - floor) < 0.65f) {
                feet.y = floor;
                clone.running = glm::distance(feet, clone.feet) > 0.001f;
                clone.feet = feet;
            }
        } else if (clone.wait <= 0.0f && fabsf(offset.y) < 1.5f) {
            clone.wait = 0.68f;
            clone.attack = 0.29f;
            clone.extending = false;
            static const int SelfClips[3] = {CC_SLASH, CC_SMASH, CC_THRUST};
            strikeClip(clone, SelfClips[clone.swings++ % 3]);
            hitLine(from, clone.aim + clone.facing * 0.25f, 0.46f, 0.32f);
        }
    }
}

void mirrorStrike(glm::vec3 direction, float reach, float damage, float padding, bool extending) {
    if (cloneTime <= 0.0f) return;
    for (Clone& clone : clones) {
        const glm::vec3 start = clone.feet + glm::vec3(0, 1.05f, 0);
        clone.facing = flatForward();
        clone.aim = clippedEnd(start, start + direction * reach);
        clone.attack = extending ? 0.32f : 0.28f;
        clone.wait = std::max(clone.wait, clone.attack);
        clone.extending = extending;
        strikeClip(clone, extending ? CC_THRUST : combo == SMASH ? CC_SMASH : CC_SLASH);
        hitLine(start, clone.aim, damage, padding);
    }
}

// =====================================================================================
// 1인칭 봉 자세: 두 손 가운데(hand, 카메라 공간)와 봉 방향(yaw 오른쪽 +, pitch 위 +)
// =====================================================================================
struct Pose { glm::vec3 hand; float yaw, pitch; };
const Pose IdlePose{{0.09f, -0.33f, -0.80f}, -0.92f, 0.34f};
glm::vec3 poseDir(const Pose& p) { return {sinf(p.yaw) * cosf(p.pitch), sinf(p.pitch), -cosf(p.yaw) * cosf(p.pitch)}; }
Pose mixPose(const Pose& a, const Pose& b, float t) { return {glm::mix(a.hand, b.hand, t), glm::mix(a.yaw, b.yaw, t), glm::mix(a.pitch, b.pitch, t)}; }

// LMB 3단: 오른쪽 → 왼쪽 가로 베기, 왼쪽 아래 → 오른쪽 위 올려치기, 머리 위에서 내려찍기
// t: 키 시각 (0 대기 → 1 뒤로 젖힘 → 2 맞는 순간 → 3 끝까지 휘두름 → 4 대기로 돌아옴)
struct Swing { float t[5]; Pose key[5]; float hitT, nextT, damage, reach, arc; SwingKind kind; };
const Swing Swings[3] = {
    {{0, 0.08f, 0.16f, 0.24f, 0.42f},
     {IdlePose, {{0.32f, -0.30f, -0.48f}, 1.30f, 0.06f}, {{0.02f, -0.30f, -0.64f}, 0.0f, 0.02f},
      {{-0.28f, -0.37f, -0.52f}, -1.40f, -0.08f}, IdlePose}, 0.14f, 0.26f, 0.80f, 3.4f, 1.0f, SWEEP},
    {{0, 0.08f, 0.16f, 0.25f, 0.44f},
     {IdlePose, {{-0.26f, -0.48f, -0.50f}, -1.20f, -0.40f}, {{0.04f, -0.30f, -0.64f}, 0.10f, 0.14f},
      {{0.30f, -0.22f, -0.64f}, 1.25f, 0.55f}, IdlePose}, 0.14f, 0.27f, 0.80f, 3.4f, 1.0f, RISE},
    {{0, 0.14f, 0.23f, 0.32f, 0.60f},
     {IdlePose, {{0.18f, -0.24f, -0.70f}, 0.05f, 1.25f}, {{0.04f, -0.40f, -0.68f}, 0.0f, -0.30f},
      {{0.04f, -0.50f, -0.60f}, 0.0f, -0.58f}, IdlePose}, 0.21f, 0.42f, 1.70f, 3.8f, 0.55f, SMASH},
};
float swingT = -1, comboWindow = 0;
bool swingHit = false;

Pose swingPose(const Swing& s, float t) {
    int i = 0;
    while (i < 3 && t > s.t[i + 1]) ++i;
    const float u = glm::clamp((t - s.t[i]) / (s.t[i + 1] - s.t[i]), 0.0f, 1.0f);
    // Catmull-Rom: 키 사이를 멈추지 않고 이어서 휘두른다
    const Pose& p0 = s.key[std::max(0, i - 1)], & p1 = s.key[i], & p2 = s.key[i + 1], & p3 = s.key[std::min(4, i + 2)];
    const auto cr = [u](auto a, auto b, auto c, auto d) {
        return 0.5f * ((2.0f * b) + (c - a) * u + (2.0f * a - 5.0f * b + 4.0f * c - d) * (u * u) + (3.0f * b - a - 3.0f * c + d) * (u * u * u));
    };
    return {cr(p0.hand, p1.hand, p2.hand, p3.hand), cr(p0.yaw, p1.yaw, p2.yaw, p3.yaw), cr(p0.pitch, p1.pitch, p2.pitch, p3.pitch)};
}

bool busy() { return charging || slamAge >= 0 || splitAge >= 0; }

void meleeHit(const Swing& s) {
    const glm::vec3 eye = eyePosition(), fwd = flatForward();
    const bool heavy = s.kind == SMASH;
    lastHits = 0;
    // 휘두른 쪽으로 불똥이 튄다 (가로 베기는 왼쪽, 올려치기는 오른쪽 위, 내려찍기는 앞)
    const glm::vec3 swipe = s.kind == SWEEP ? -sideOf(fwd) : s.kind == RISE ? sideOf(fwd) + glm::vec3(0, 0.6f, 0) : fwd;
    for (auto& enemy : enemies) {
        if (!visibleEnemy(enemy, eye)) continue;
        const glm::vec3 center = enemyCenter(enemy), d = center - eye, flat(d.x, 0, d.z);
        const float distance = glm::length(flat);
        if (distance > s.reach + ENEMY_R || d.y < -2.0f || d.y > 1.6f) continue;
        if (distance > 0.8f && glm::dot(flat / distance, fwd) < cosf(s.arc)) continue;
        const glm::vec3 dir = distance > 0.01f ? flat / distance : fwd;
        damageEnemy(enemy, s.damage, dir);
        ++lastHits;
        impactFx(center - dir * 0.35f, glm::normalize(swipe + dir * 0.5f), heavy ? 1.4f : 1.0f);
        if (enemy.alive && enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime)      // 가벼운 적은 밀려난다
            enemy.pos += clippedEnd(center, center + dir * (heavy ? 1.4f : 0.6f)) - center;
    }
    if (heavy) {      // 내려찍기: 앞 땅에 금빛 고리와 먼지
        glm::vec3 ground = clippedEnd(eye, eye + fwd * 2.4f);
        ground.y = player.pos.y + 0.05f;
        ring(ground, glm::vec3(0, 1, 0), 4.5f, 0.45f, gold * 2.0f, 1.0f);
        ring(ground, glm::vec3(0, 1, 0), 2.2f, 0.25f, glm::vec3(1.0f, 0.9f, 0.7f) * 2.0f, 0.8f);
        flash(ground + glm::vec3(0, 0.3f, 0), 2.5f, 0.22f, gold * 2.0f);
        dust(ground, 10, 0.5f, glm::vec3(0, 0.8f, 0), 1.0f, 1.0f);
        embers(ground, 22, 7.0f, glm::vec3(0, 0.8f, 0));
        rocks(ground, 4, 4.0f);
        kick = std::max(kick, 0.022f);
    }
    if (lastHits) {
        playSound(heavy ? "wukong/hit_heavy" : "wukong/hit", 1.0f, 0.95f + 0.1f * rnd());
        hitStop = heavy ? 0.09f : 0.055f;
        kick = std::max(kick, heavy ? 0.03f : 0.014f);
    }
    mirrorStrike(forwardDir(), s.reach, 0.27f, 0.37f, false);
}

void melee() {
    if (busy() || meleeReady > 0) return;
    if (swingT >= 0 && swingT < Swings[combo].nextT) return;
    combo = swingT >= 0 || comboWindow > 0 ? (combo + 1) % 3 : 0;
    swingT = 0;
    swingHit = false;
    playSound(combo == SMASH ? "wukong/swing_heavy" : "wukong/swing", 0.85f, 0.95f + 0.12f * rnd());
}

void beginThrust() {
    if (busy() || thrustReady > 0) return;
    swingT = -1;
    charge = 0;
    spin = -0.9f;       // 대기 자세의 봉 방향 근처에서 돌기 시작
    charging = true;
}

float thrustReach() { return glm::mix(ShortReach, LongReach, charge / ChargeTime); }

void release(AbilityKey key) {
    if (key != AK_RMB || !charging) return;
    const float ratio = charge / ChargeTime, reach = thrustReach();
    charging = false;
    thrustReady = ThrustCooldown;
    thrustPose = 0.26f;
    thrustStart = eyePosition() - glm::vec3(0, 0.10f, 0);
    thrustEnd = clippedEnd(thrustStart, thrustStart + forwardDir() * reach);
    thrustGrip = clippedEnd(thrustStart, thrustStart + sideOf(flatForward()) * 0.22f +
        forwardDir() * 0.62f - glm::vec3(0, 0.28f, 0));
    const glm::vec3 point = hitLine(thrustStart, thrustEnd, glm::mix(0.85f, 1.37f, ratio), 0.26f);
    thrustHit = lastHits ? point : thrustEnd;
    if (lastHits) {
        playSound(ratio > 0.5f ? "wukong/hit_heavy" : "wukong/hit", 1.0f, 0.9f + 0.1f * rnd());
        hitStop = 0.07f;
    }
    mirrorStrike(forwardDir(), reach, glm::mix(0.32f, 0.46f, ratio), 0.24f, true);
    const glm::vec3 dir = forwardDir();
    // 봉 끝: 금빛 섬광, 봉에 수직인 공기 충격 고리 두 겹, 불똥이 앞으로
    flash(thrustHit, 2.0f + 1.5f * ratio, 0.25f, gold * 2.5f);
    ring(thrustHit, dir, 2.2f + 2.0f * ratio, 0.35f, gold * 2.0f, 1.0f);
    ring(thrustHit - dir * 0.5f, dir, 1.2f + ratio, 0.25f, glm::vec3(1.0f, 0.9f, 0.7f) * 2.0f, 0.8f);
    for (float d = 1.5f; d < glm::distance(thrustStart, thrustHit) - 0.5f; d += 2.5f)      // 봉이 지나간 길에 공기 고리가 줄지어 퍼진다
        ring(thrustStart + dir * d, dir, 0.7f + 0.3f * ratio, 0.25f, gold * 1.4f, 0.5f);
    embers(thrustHit, 24 + (int)(16 * ratio), 10.0f, dir * 0.8f);
    dust(thrustHit, 3, 0.2f, -dir * 1.0f, 0.7f, 0.7f);
    const glm::vec3 side = sideOf(flatForward());      // 봉이 뚫고 간 바람에 먼지가 양옆으로 갈라진다
    for (float d = 2.2f; d < glm::distance(thrustStart, thrustHit) - 0.5f; d += 1.9f)
        for (float s : {-1.0f, 1.0f}) dust(thrustStart + dir * d, 1, 0.1f, side * s * 2.4f, 0.45f, 0.55f, dustColor, 0.45f);
    kick = std::max(kick, 0.012f + 0.012f * ratio);
    playSound("wukong/extend", 0.9f, glm::mix(1.15f, 0.9f, ratio));
    say("vo_extend", 0.3f + 0.5f * ratio);      // 많이 모을수록 자주 외친다
}

// =====================================================================================
// Q: 손에 쥔 봉이 하늘로 커지고(0~RaiseEnd), 뒤로 살짝 젖혔다가, 어깨를 축으로 앞으로 내리찍는다
// =====================================================================================
struct StaffPose { glm::vec3 start, end, grip; float diameter, tilt; };
constexpr float ShrinkEnd = ImpactTime + 0.32f;     // 이때 거대 봉이 다 줄어 손의 봉으로 돌아간다

// 봉이 커지는 동안 화면이 하늘을 올려다보는 각도 (내리찍을 때 같이 내려온다)
float lookUp(float age) {
    return 0.30f * glm::smoothstep(0.0f, RaiseEnd, age) * (1.0f - glm::smoothstep(FallStart, ImpactTime, age));
}

// lift: 화면이 올려다보는 만큼 손을 올리는 높이 (분신은 0)
StaffPose giantPose(float age, glm::vec3 eye, glm::vec3 forward, float floor, float lift) {
    const float growth = glm::smoothstep(0.0f, RaiseEnd, age);
    const float shrink = 1.0f - glm::smoothstep(ImpactTime + 0.12f, ShrinkEnd, age);
    const float size = growth * shrink;
    const float s = glm::clamp((age - FallStart) / (ImpactTime - FallStart), 0.0f, 1.0f);
    const float swing = s * s;                                                  // 무게가 실려 점점 빨라진다
    const float windup = glm::smoothstep(RaiseEnd - 0.1f, FallStart, age) * (1.0f - s);
    const glm::vec3 side = sideOf(forward), up(0, 1, 0);
    const glm::vec3 grip = eye + side * glm::mix(0.6f, SlamSide, swing) + up * (glm::mix(-0.3f, -0.6f, swing) + lift) +
        forward * glm::mix(0.85f, 0.8f, swing);
    const float diameter = glm::mix(StaffDiameter, GiantDiameter, size);
    const float length = glm::mix(1.6f, GiantLength, size);
    // 다 내려오면 먼 끝이 땅에 닿는 각도 (손 높이만큼 앞으로 기운다)
    const float height = grip.y - floor - diameter * 0.5f;
    const float down = PI * 0.5f + asinf(glm::clamp(height / length, -1.0f, 1.0f));
    const float tilt = -0.14f * windup + down * swing;
    const glm::vec3 axis = forward * sinf(tilt) + up * cosf(tilt);
    const glm::vec3 start = grip - axis * (0.3f + length * 0.05f);     // 아래 금테는 손 뒤로 (눈앞을 금덩이로 가리지 않게)
    const glm::vec3 end = clippedEnd(start, start + axis * length);
    return {start, end, grip, diameter, tilt};
}

// 화면이 올려다보는 만큼 손도 올려 화면 안에 둔다 (눈앞 0.85 m 에서 각도 θ ≈ 높이 0.85θ)
StaffPose giantPose(float age) { return giantPose(age, eyePosition(), slamForward, slamFloor, 0.85f * lookUp(age)); }

StaffPose cloneGiantPose(float age, const CloneSlam& clone) {
    return giantPose(age, clone.base + glm::vec3(0, EYE_H, 0), clone.forward, clone.base.y, 0.0f);
}

void giantSlam() {
    if (slamReady > 0 || splitAge >= 0) return;
    charging = false;
    swingT = -1;
    thrustPose = 0;
    slamReady = 11.0f;
    slamAge = 0;
    playSound("wukong/extend", 0.8f, 0.6f);      // 봉이 하늘로 커지는 소리 (늘어나는 소리를 낮게)
    say("vo_q", 1.0f, true);
    slamForward = flatForward();
    cloneSlams.clear();
    if (cloneTime > 0.0f) {
        for (Clone& clone : clones) {      // 내려찍기 클립의 맞는 순간이 거대 봉이 땅에 닿는 때와 맞게
            cloneSlams.push_back({clone.feet, clone.facing});
            playCloneClip(clone, CC_SMASH, std::max(0.0f, cloneRig().clip[CC_SMASH].hitT - ImpactTime), 1.0f);
        }
    }
    slamFloor = player.pos.y;
    const float ground = groundHeightAt(player.pos, 0.18f);
    if (fabsf(ground - slamFloor) < 2.0f) slamFloor = ground;
    const glm::vec3 grip = giantPose(0).grip;
    flash(grip + glm::vec3(0, 2.0f, 0), 1.2f, 0.3f, gold * 1.8f);      // 눈앞에서 터지면 화면을 하얗게 덮는다
    for (int i = 0; i < 30; ++i)      // 금빛이 봉을 타고 하늘로 솟는다
        emit(P_EMBER, grip + glm::vec3(rnd(-0.3f, 0.3f), rnd(0, 1.0f), rnd(-0.3f, 0.3f)), glm::vec3(rnd(-0.5f, 0.5f), rnd(14, 26), rnd(-0.5f, 0.5f)),
            rnd(0.4f, 0.7f), rnd(0.04f, 0.08f), glm::vec4(gold * 2.5f, 1), 0, 0.5f, 0);
}

// 봉 하나가 땅을 친 판정과 효과 (플레이어 봉, 분신 봉 각각)
void applyGiantHit(const StaffPose& pose, glm::vec3 forward, float floor, float damageScale) {
    const glm::vec3 path = pose.end - pose.start;
    const float reach = glm::length(path);
    if (reach < 0.1f) return;
    bool hitAny = false;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 center = enemyCenter(enemy);
        if (glm::dot(center - pose.grip, forward) < 0) continue;                 // 등 뒤는 안 맞는다
        const float along = glm::clamp(glm::dot(center - pose.start, path) / (reach * reach), 0.0f, 1.0f);
        const glm::vec3 nearest = pose.start + path * along;
        const glm::vec3 delta = center - nearest;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float distance = glm::length(flat);
        if (distance > ShockRadius || fabsf(delta.y) > 2.2f || segmentBlocked(nearest, center)) continue;
        const glm::vec3 dir = distance > 0.01f ? flat / distance : forward;
        const bool direct = glm::length(flat) <= pose.diameter * 0.5f + ENEMY_R + 0.3f;      // 땅에 누운 봉 위에 선 적은 키와 상관없이 직격
        const bool lightEnemy = enemy.hp <= 3.0f && enemy.enlargedUntil <= globalTime;
        damageEnemy(enemy, (direct ? 3.35f : 0.85f) * damageScale, dir);
        if (!direct && lightEnemy && enemy.alive) enemy.pos += clippedEnd(center, center + dir * 2.1f) - center;
        impactFx(center, glm::normalize(dir + glm::vec3(0, 0.5f, 0)), direct ? 1.5f : 0.8f);
        hitAny = true;
    }
    if (hitAny) playSound("wukong/hit_heavy", 1.0f, 0.85f);
    // 봉이 떨어진 줄을 따라 흙먼지 벽이 양옆으로 밀려나고, 불똥과 돌 부스러기가 튄다
    const glm::vec3 side = sideOf(forward), up(0, 1, 0);
    const int bursts = std::max(1, (int)ceilf(reach / 1.5f));
    for (int i = 1; i <= bursts; ++i) {
        const float t = float(i) / bursts;
        glm::vec3 at = glm::mix(pose.start, pose.end, t);
        at.y = floor + 0.35f;
        for (float sd : {-1.0f, 1.0f}) dust(at + side * sd * 0.4f, 2, 0.3f, side * sd * rnd(4.0f, 6.5f), 1.3f, 1.5f);
        embers(at, 9, 8.0f, up * 0.6f);
        if (i % 2 == 0) rocks(at, 2, 5.0f);
        if (i % 3 == 0) ring(at, up, 3.0f, 0.5f, gold, 0.5f);
    }
    glm::vec3 tip = pose.end;
    tip.y = floor + 0.3f;
    ring(tip, up, 13.0f, 0.75f, gold * 2.2f, 1.0f);
    ring(tip, up, 7.0f, 0.5f, glm::vec3(1.0f, 0.9f, 0.7f) * 2.5f, 1.0f);
    flash(tip, 9.0f, 0.4f, gold * 2.5f);
    pillar(tip, 14.0f, 1.4f, 0.5f, gold * 2.5f);
    for (int i = 3; i <= bursts; i += 2) {      // 봉 줄을 따라 금빛 섬광이 줄지어 터진다 (발치는 빼고)
        glm::vec3 at = glm::mix(pose.start, pose.end, float(i) / bursts);
        at.y = floor + 0.5f;
        flash(at, 3.0f, 0.3f, gold * 2.0f);
    }
    for (int k = 0; k < 14; ++k) {                                               // 먼 끝: 둥글게 퍼지는 먼지 고리
        const float a = k * 2.0f * PI / 14;
        const glm::vec3 out(cosf(a), 0, sinf(a));
        dust(tip + out * 0.7f, 1, 0.2f, out * rnd(6.0f, 8.0f), 1.6f, 1.6f);
    }
    embers(tip, 60, 13.0f, up * 0.8f);
    rocks(tip, 10, 7.0f);
}

void giantHit() {
    playSound("wukong/slam");
    hitStop = 0.06f;
    applyGiantHit(giantPose(ImpactTime), slamForward, slamFloor, 1.0f);
    for (const CloneSlam& clone : cloneSlams)      // 분신도 제자리에서 같이 내리찍는다 (약하게)
        applyGiantHit(cloneGiantPose(ImpactTime, clone), clone.forward, clone.base.y, 0.45f);
}

// =====================================================================================
// E 분신, Shift 근두운
// =====================================================================================
void split() {
    if (cloneReady > 0 || slamAge >= 0) return;
    cloneReady = 11.0f;
    splitAge = 0;
    say("vo_clone", 1.0f, true);
    charging = false;
    swingT = -1;
    thrustPose = 0;
}

void spawnClones() {
    cloneTime = CloneLife;
    playSound("wukong/clone");
    clones[0] = {cloneFeet(-1.0f), flatForward()};
    clones[1] = {cloneFeet(1.0f), flatForward()};
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet;
        flash(feet + glm::vec3(0, 1.0f, 0), 3.5f, 0.35f, gold * 2.2f);
        ring(feet + glm::vec3(0, 0.06f, 0), glm::vec3(0, 1, 0), 4.0f, 0.5f, gold * 2.0f, 1.0f);
        pillar(feet, 6.0f, 0.9f, 0.45f, gold * 2.2f);
        dust(feet + glm::vec3(0, 0.2f, 0), 8, 0.5f, glm::vec3(0, 0.3f, 0), 0.9f, 0.9f);
        for (int i = 0; i < 18; ++i)      // 털 한 올이 금빛으로 터지며 몸이 된다
            emit(P_EMBER, feet + glm::vec3(rnd(-0.4f, 0.4f), rnd(0.2f, 1.8f), rnd(-0.4f, 0.4f)),
                glm::vec3(rnd(-1.5f, 1.5f), rnd(3, 8), rnd(-1.5f, 1.5f)), rnd(0.4f, 0.8f), rnd(0.035f, 0.06f), glm::vec4(gold * 2.2f, 1), 0, 2.0f, -1.0f);
    }
}

void vanishClones() {
    playSound("wukong/vanish", 0.8f);
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet;
        flash(feet + glm::vec3(0, 1.0f, 0), 2.6f, 0.3f, gold * 2.0f);
        dust(feet + glm::vec3(0, 0.9f, 0), 5, 0.4f, glm::vec3(0, 0.6f, 0), 0.8f, 0.7f, cloudColor, 0.5f);
        for (int i = 0; i < 14; ++i)      // 다시 털 한 올로: 금가루가 흩날린다
            emit(P_EMBER, feet + glm::vec3(rnd(-0.4f, 0.4f), rnd(0.3f, 1.8f), rnd(-0.4f, 0.4f)),
                glm::vec3(rnd(-1, 1), rnd(1, 4), rnd(-1, 1)), rnd(0.5f, 0.9f), rnd(0.03f, 0.05f), glm::vec4(gold * 2.0f, 1), 0, 1.5f, -0.5f);
    }
}

void ride() {
    if (cloudReady > 0) return;
    cloudReady = 7.0f;
    cloudTime = CloudTime;
    swingT = -1;
    playSound("wukong/cloud", 0.9f);
    say("vo_cloud", 0.7f);
    cloudDir = flatForward();
    const glm::vec3 base = player.pos + glm::vec3(0, 0.2f, 0);
    for (int k = 0; k < 12; ++k) {      // 발밑에서 구름이 뭉게뭉게 일어난다
        const float a = k * 2.0f * PI / 12;
        const glm::vec3 out(cosf(a), 0, sinf(a));
        dust(base + out * 0.8f, 1, 0.2f, out * 3.5f + glm::vec3(0, -0.5f, 0), 1.2f, 0.8f, cloudColor, 0.8f);
    }
    ring(player.pos + glm::vec3(0, 0.05f, 0), glm::vec3(0, 1, 0), 5.5f, 0.5f, gold * 2.0f, 1.0f);
    flash(player.pos - glm::vec3(0, 0.4f, 0), 2.0f, 0.35f, gold * 1.8f);
    embers(player.pos + glm::vec3(0, 0.3f, 0), 20, 6.0f, glm::vec3(0, -0.3f, 0), gold);
    trailWait = puffWait = 0;
    slideT = 0;
}

glm::vec3 motion(float dt, glm::vec3 velocity) {
    if (cloudTime <= 0) return velocity;
    const auto pressed = [](int key) { return glfwGetKey(gWindow, key) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 aim = flatForward();
    const glm::vec3 wish = aim * (pressed(GLFW_KEY_W) - pressed(GLFW_KEY_S)) +
        sideOf(aim) * (pressed(GLFW_KEY_D) - pressed(GLFW_KEY_A));
    const glm::vec3 target = glm::length(wish) > 0.01f ? glm::normalize(wish) : aim;
    const glm::vec3 mix = glm::mix(cloudDir, target, std::min(1.0f, dt * 7.0f));
    const glm::vec3 before = cloudDir;
    cloudDir = glm::length(mix) > 0.01f ? glm::normalize(mix) : target;
    const float turn = dt > 0 ? glm::cross(before, cloudDir).y / dt : 0.0f;      // 왼쪽으로 돌면 +
    cloudBank = glm::mix(cloudBank, glm::clamp(-turn * 0.25f, -0.4f, 0.4f), std::min(1.0f, dt * 6.0f));
    const float lift = cloudTime > CloudTime - 0.32f ? 5.4f : 0.0f;
    const float rise = pressed(GLFW_KEY_SPACE) - pressed(GLFW_KEY_LEFT_CONTROL);
    const float fade = glm::smoothstep(0.0f, 0.28f, cloudTime);
    return glm::vec3(cloudDir.x * 17.55f * fade, lift + rise * 4.5f, cloudDir.z * 17.55f * fade);
}

// 근두운이 나타나고 사라지는 정도 (0~1)
float cloudFade() {
    return cloudTime <= 0 ? 0.0f :
        glm::smoothstep(0.0f, 0.28f, cloudTime) * glm::smoothstep(CloudTime, CloudTime - 0.15f, cloudTime);
}

void clearRoom() {
    cloneSlams.clear();
    thrustPose = cloneTime = cloudTime = charge = trailWait = puffWait = hitStop = kick = comboWindow = 0;
    slamAge = splitAge = swingT = -1;
    charging = false;
    particles.clear();
    cloudTrail.clear();
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    lastKills = kills;
    killTimes.clear();
}

void equip() {
    clearRoom();
    say("vo_equip", 1.0f, true);
}

void reset() { clearRoom(); meleeReady = thrustReady = slamReady = cloneReady = cloudReady = 0; }

// 맞음·죽음 소리: 공용 상태를 본다 (hurtPlayer 가 hurtT 를 1 로 올리고, 죽으면 player.dead)
void voice() {
    if (player.dead && !wasDead) playSound("wukong/death");
    else if (!player.dead && player.hurtT > lastHurtT + 0.5f) playSound("wukong/hurt", 0.9f, 0.95f + 0.1f * rnd());
    wasDead = player.dead;
    lastHurtT = player.hurtT;
    if (kills > lastKills) {      // 새 판에서 0 으로 돌아가면 그냥 따라간다
        for (int i = lastKills; i < kills; ++i) killTimes.push_back(globalTime);
        std::erase_if(killTimes, [](float t) { return t < globalTime - 4.0f; });
        if (killTimes.size() >= 3) { say("vo_laugh"); killTimes.clear(); }
        else say("vo_kill", 0.35f);
    }
    lastKills = kills;
}

Pose handPose(glm::vec3 bob);

void tick(float realDt) {
    voice();
    cloneRig();     // 분신 몸·동작은 장착하자마자 읽어 둔다 (처음 소환하는 프레임에 읽으면 그 순간 끊긴다)
    // 맞힌 순간 잠깐 멈춤: 내 동작은 거의 멈추고 적은 enemyTime 으로 같이 멈춘다
    const float dt = hitStop > 0 ? realDt * 0.1f : realDt;
    hitStop = std::max(0.0f, hitStop - realDt);
    kick *= expf(-realDt * 14.0f);
    for (Particle& p : particles) {
        p.age += realDt;
        p.vel.y -= p.gravity * realDt;
        p.vel *= expf(-p.drag * realDt);
        p.pos += p.vel * realDt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.age >= p.life; }), particles.end());
    cloudTrail.erase(std::remove_if(cloudTrail.begin(), cloudTrail.end(),
        [](const glm::vec4& q) { return (float)globalTime - q.w > TrailLife; }), cloudTrail.end());
    const bool hadClones = cloneTime > 0;
    for (float* timer : {&meleeReady, &thrustReady, &slamReady, &cloneReady, &cloudReady,
        &thrustPose, &cloneTime, &comboWindow}) *timer = std::max(0.0f, *timer - dt);
    for (Clone& clone : clones) advanceClone(clone, dt);
    if (hadClones && cloneTime <= 0) vanishClones();
    if (cloneTime > 0 && (slamAge < 0.0f || cloneSlams.empty())) fightWithClones(dt);
    if (charging && abilityHeld(AK_RMB)) {
        charge = std::min(ChargeTime, charge + dt);
        const float ratio = charge / ChargeTime;
        spin += dt * (9.0f + 21.0f * ratio);       // 점점 빨리 돈다
        const glm::vec3 center = camToWorld(twirlCenter());
        for (int i = 0; i < 2; ++i)
            if (rnd() < realDt * (30.0f + 50.0f * ratio)) {      // 금가루가 도는 봉 가운데로 빨려 든다
                const glm::vec3 from = center + randomDir() * rnd(0.6f, 1.0f);
                emit(P_EMBER, from, (center - from) * 4.0f, 0.25f, 0.025f, glm::vec4(gold * 2.0f, 1), 0, 0, 0);
            }
        if (ratio >= 1 && rnd() < realDt * 25.0f) {      // 다 모이면 봉 끝에서 불똥이 원을 그리며 튄다
            const glm::vec3 tip = camToWorld(twirlCenter() + twirlDir(spin) * 0.85f);
            emit(P_EMBER, tip, (tip - center) * 6.0f, 0.3f, 0.035f, glm::vec4(gold * 2.5f, 1), 0, 2.0f, 4.0f);
        }
    }
    if (swingT >= 0) {      // 휘두르는 봉 끝에서 금가루가 흩날린다
        const Swing& s = Swings[combo];
        if (swingT > s.t[1] && swingT < s.t[3]) {
            const Pose p = swingPose(s, swingT);
            const glm::vec3 tip = camToWorld(p.hand + glm::normalize(poseDir(p)) * 0.95f);
            for (int i = 0; i < 2; ++i)
                emit(P_EMBER, tip + randomDir() * 0.05f, randomDir() * 1.5f, rnd(0.15f, 0.3f), 0.025f, glm::vec4(gold * 2.5f, 1), 0, 2.0f, 2.0f);
        }
    }
    if (swingT >= 0) {
        const Swing& s = Swings[combo];
        swingT += dt;
        if (!swingHit && swingT >= s.hitT) { swingHit = true; meleeHit(s); }
        if (swingT >= s.t[4]) { swingT = -1; comboWindow = 0.35f; }
    }
    if (slamAge >= 0) {
        const float prev = slamAge;
        slamAge += dt;
        if (prev < ImpactTime && slamAge >= ImpactTime) giantHit();
        if (slamAge >= SlamEnd) slamAge = -1;
    }
    if (splitAge >= 0) {
        const float prev = splitAge;
        splitAge += dt;
        if (prev < BlowTime && splitAge >= BlowTime) {
            const glm::vec3 mouth = eyePosition() + forwardDir() * 0.55f - glm::vec3(0, 0.15f, 0);
            for (float side : {-1.0f, 1.0f}) {      // 털이 금빛 줄을 그으며 분신 자리로 날아간다
                const glm::vec3 to = cloneFeet(side) + glm::vec3(0, 1.0f, 0);
                for (int i = 0; i < 6; ++i)
                    emit(P_EMBER, mouth + randomDir() * 0.05f, (to - mouth) / (CloneAppear - BlowTime) + randomDir() * 0.6f,
                        CloneAppear - BlowTime, 0.045f, glm::vec4(gold * 2.5f, 1), 0, 0, 0);
            }
            playSound("wukong/blow", 0.85f);
        }
        if (splitAge >= CloneAppear) {
            spawnClones();
            splitAge = -1;
        }
    }
    if (cloudTime > 0) {
        cloudTime = std::max(0.0f, cloudTime - dt);
        trailWait -= dt;
        puffWait -= dt;
        if (trailWait <= 0) {
            trailWait = 0.03f;
            cloudTrail.push_back(glm::vec4(player.pos - cloudDir * 1.4f - glm::vec3(0, 0.15f, 0), (float)globalTime));
        }
        if (puffWait <= 0) {          // 구름이 뒤로 흩날린다
            puffWait = 0.05f;
            dust(player.pos - cloudDir * 1.0f - glm::vec3(0, 0.2f, 0), 1, 0.35f, -cloudDir * 3.0f, 0.9f, 0.6f, cloudColor, 0.55f);
        }
        if (cloudTime <= 0) {           // 다 타면 구름이 흩어진다
            playSound("wukong/land", 0.85f);
            for (int k = 0; k < 8; ++k) {
                const float a = k * 2.0f * PI / 8;
                dust(player.pos + glm::vec3(0, 0.2f, 0), 1, 0.3f, glm::vec3(cosf(a), 0, sinf(a)) * 3.0f, 1.0f, 0.7f, cloudColor, 0.6f);
            }
        }
    }
    if (abilityHeld(AK_LMB)) melee();
}

float enemyTime(glm::vec3) { return hitStop > 0 ? 0.08f : 1.0f; }

// 화면: 맞힐 때 살짝 튀고, Q 는 봉이 커질 때 하늘을 올려다봤다가 같이 내리찍고 크게 흔들린다
float cameraPitch() {
    float pitch = kick * sinf((float)globalTime * 90.0f);
    if (slamAge >= 0) {
        pitch += lookUp(slamAge);
        if (slamAge >= ImpactTime) {
            const float t = slamAge - ImpactTime;
            pitch += 0.045f * expf(-t * 8.0f) * sinf(t * 55.0f);
        }
    }
    return pitch;
}

// =====================================================================================
// 그리기
// =====================================================================================
// from 에서 dir 방향을 모델 +Z 로 삼는 행렬 (모델 +Y 는 되도록 위)
glm::mat4 frame(const glm::mat4& model, glm::vec3 from, glm::vec3 dir, glm::vec3 scale) {
    const glm::vec3 hint = fabsf(dir.y) > 0.95f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::vec3 x = glm::normalize(glm::cross(hint, dir)), y = glm::cross(dir, x);
    return model * glm::mat4(glm::vec4(x * scale.x, 0), glm::vec4(y * scale.y, 0), glm::vec4(dir * scale.z, 0), glm::vec4(from, 1));
}

// 갑옷 팔 모델: 팔꿈치 원점, 주먹 가운데가 -Z 로 1. 왼팔은 X 를 뒤집는다 (면 방향도 같이)
void arm(const glm::mat4& model, glm::vec3 elbow, glm::vec3 grip, bool left) {
    const glm::vec3 d = grip - elbow;
    const float length = glm::length(d);
    if (length < 0.01f) return;
    if (left) glFrontFace(GL_CW);
    drawModel(part("arm"), frame(model, elbow, -d / length, glm::vec3(left ? -length : length, length, length)), armMat);
    if (left) glFrontFace(GL_CCW);
}

// 여의봉 모델: 양끝 금테(staff_cap)는 지름에 맞춰 그대로 키우고, 붉은 몸통(staff_shaft)만 길이로 늘인다
void staff(const glm::mat4& model, glm::vec3 a, glm::vec3 b, float diameter) {
    const glm::vec3 axis = b - a;
    const float length = glm::length(axis);
    if (length < 0.03f) return;
    const glm::vec3 dir = axis / length;
    // 금테는 손에 든 봉 크기 그대로, 거대 봉에서는 길이의 5 % 로 납작하게 (안 그러면 봉 대부분이 금으로 보인다)
    const float cap = std::min(CapLength * diameter, std::max(CapLength * StaffDiameter, length * 0.05f));
    drawModel(part("staff_cap"), frame(model, a, dir, glm::vec3(diameter, diameter, cap / CapLength)), capMat);
    drawModel(part("staff_cap"), frame(model, b, -dir, glm::vec3(diameter, diameter, cap / CapLength)), capMat);
    drawModel(part("staff_shaft"), frame(model, a + dir * cap, dir, glm::vec3(diameter, diameter, length - 2 * cap)), shaftMat);
}

void hairTuft(const glm::mat4& model, glm::vec3 root, float scale) {
    for (int i = -2; i <= 2; ++i) {
        const float spread = float(i);
        const glm::vec3 middle = root + glm::vec3(spread * 0.017f, 0.041f, -0.018f) * scale;
        const glm::vec3 tip = root + glm::vec3(spread * 0.029f + 0.012f, 0.073f - fabsf(spread) * 0.006f, -0.037f) * scale;
        rod(model, root, middle, 0.009f * scale, edge);
        rod(model, middle, tip, 0.006f * scale, bronze);
    }
}

// 1인칭 봉과 두 팔. 팔꿈치는 주먹을 따라 아래 뒤로 붙는다
// 자세의 두 주먹 (0 오른손, 1 왼손)과 팔꿈치
struct Grips { glm::vec3 fist[2], elbow[2]; };
Grips gripsOf(const Pose& p) {
    const glm::vec3 d = glm::normalize(poseDir(p));
    const float grip = 0.33f * (1.0f - 0.5f * std::max(0.0f, d.y));      // 봉을 세우면 두 손을 모아 쥔다 (위 손이 눈앞을 가리지 않게)
    Grips g;
    g.fist[0] = p.hand - d * grip;
    g.fist[1] = p.hand + d * grip;
    g.elbow[0] = glm::mix(glm::vec3(0.49f, -0.67f, -0.28f), g.fist[0] + glm::vec3(0.10f, -0.38f, 0.22f), 0.6f);
    g.elbow[1] = glm::mix(glm::vec3(-0.46f, -0.64f, -0.29f), g.fist[1] + glm::vec3(-0.10f, -0.38f, 0.22f), 0.6f);
    return g;
}

void holdStaff(const glm::mat4& view, const Pose& p, bool withStaff) {
    const Grips g = gripsOf(p);
    arm(view, g.elbow[0], g.fist[0], false);
    arm(view, g.elbow[1], g.fist[1], true);
    const glm::vec3 d = glm::normalize(poseDir(p));
    if (withStaff) staff(view, p.hand - d * 0.70f, p.hand + d * 0.95f, StaffDiameter);
}

void drawBlow(const glm::mat4& view) {
    const float lift = glm::smoothstep(0.02f, 0.26f, splitAge);
    const float blowing = glm::smoothstep(BlowTime, CloneAppear, splitAge);
    const glm::vec3 palm = glm::mix(glm::vec3(-0.32f, -0.44f, -0.48f), glm::vec3(-0.17f, -0.245f, -0.59f), lift);
    arm(view, {-0.46f, -0.64f, -0.29f}, palm, true);
    const glm::vec3 rightGrip(0.33f, -0.52f, -0.63f);
    arm(view, {0.48f, -0.65f, -0.26f}, rightGrip, false);
    staff(view, rightGrip + glm::vec3(0.13f, -0.24f, 0.26f), rightGrip + glm::vec3(0.43f, 0.09f, -0.76f), StaffDiameter);
    const glm::vec3 pinch = palm + glm::vec3(0.03f, 0.045f, -0.03f);      // 주먹 위로 털을 쥐고 있다
    if (blowing < 0.3f)      // 불면 털이 앞으로 날아가며 작아진다 (날아가는 길은 금빛 불똥 줄)
        hairTuft(view, pinch + glm::vec3(0, 0.034f, -0.012f - blowing), 1.05f * (1.0f - blowing * 3.0f));
}

void drawWorld() {
    if (cloudTime > 0) {      // 근두운 3D 모델 (Meshy): 발밑에 떠서 출렁이고, 도는 쪽으로 기울고, 나타날 때 튀어 커진다
        const float fade = cloudFade(), now = (float)globalTime;
        const float pop = glm::mix(0.25f, 1.0f, fade) + 0.15f * sinf(PI * glm::smoothstep(CloudTime, CloudTime - 0.3f, cloudTime));
        static const Material cloudMat = [] { Material m = modelMaterial({1.08f, 0.9f, 0.66f}); m.emissive = 0.24f; return m; }();
        // 몸통을 앞으로 내밀고 발을 0.45 m 묻어, 앞을 볼 때도 소용돌이 앞머리가 화면 아래에 걸린다
        const glm::mat4 m = glm::translate(glm::mat4(1), player.pos + cloudDir * 1.3f + glm::vec3(0, 0.45f + 0.06f * sinf(now * 3.1f), 0)) *
            glm::rotate(glm::mat4(1), atan2f(cloudDir.x, cloudDir.z), glm::vec3(0, 1, 0)) *
            glm::rotate(glm::mat4(1), cloudBank, glm::vec3(0, 0, 1)) *
            glm::rotate(glm::mat4(1), 0.05f * sinf(now * 2.3f), glm::vec3(1, 0, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(CloudLength * pop));
        drawModel(part("cloud"), m, cloudMat);
    }
    if (thrustPose > 0) {
        const float stretch = glm::smoothstep(0.0f, 0.13f, thrustPose) *
            glm::smoothstep(0.0f, 0.055f, 0.26f - thrustPose);
        const glm::vec3 end = clippedEnd(thrustGrip, thrustEnd);
        staff(glm::mat4(1), thrustGrip, glm::mix(thrustGrip, end, std::max(stretch, 0.09f)), StaffDiameter);
    }
    if (slamAge >= 0 && slamAge < ShrinkEnd) {
        const StaffPose pose = giantPose(slamAge);
        staff(glm::mat4(1), pose.start, pose.end, pose.diameter);
        for (const CloneSlam& clone : cloneSlams) {
            const StaffPose copy = cloneGiantPose(slamAge, clone);
            staff(glm::mat4(1), copy.start, copy.end, copy.diameter);
        }
    }
    if (cloneTime <= 0) return;
    for (const Clone& clone : clones) {
        const glm::vec3 feet = clone.feet, forward = clone.facing;
        const glm::mat4 model = glm::translate(glm::mat4(1), feet) *
            glm::rotate(glm::mat4(1), atan2f(forward.x, forward.z), glm::vec3(0, 1, 0));
        // Meshy 전신 (발바닥 0, 깃털 끝까지 키 1). 나타날 때 0.18초에 커지며 살짝 튀고, 사라질 때 줄어든다
        const float born = glm::clamp((CloneLife - cloneTime) / 0.18f, 0.0f, 1.0f);
        const float pop = (glm::mix(0.15f, 1.0f, glm::smoothstep(0.0f, 1.0f, born)) + 0.12f * sinf(PI * born)) *
            glm::mix(0.3f, 1.0f, glm::smoothstep(0.0f, 0.2f, cloneTime));
        if (cloneRig().ok) {      // 뼈대 동작: 클립이 몸을 움직이고, 여의봉은 오른손 뼈를 따라간다
            const glm::mat4 body = model * glm::scale(glm::mat4(1), glm::vec3(CloneHeight * pop));
            const int slot = (int)(&clone - clones);
            const CloneRig::Skin& skin = skinClone(clone, slot, slot ? 0.4f : 0.0f);
            const glm::vec3 a = skin.a, b = skin.b;
            drawModel(&skin.model, body, cloneMat);
            if (slamAge < 0 || slamAge >= ShrinkEnd || cloneSlams.empty())      // 내려찍기 중에는 거대 봉이 대신 그려진다
                staff(glm::mat4(1), glm::vec3(body * glm::vec4(a, 1)), glm::vec3(body * glm::vec4(b, 1)), StaffDiameter * 1.15f);
            continue;
        }
        // 칠 때: 적 쪽으로 몸을 돌리고, 앞으로 내딛으며 상체를 숙인다 (뼈대 동작을 못 읽었을 때: 몸 전체를 기울인다)
        const float strike = clone.attack > 0 ? sinf(PI * glm::clamp(clone.attack / 0.32f, 0.0f, 1.0f)) : 0.0f;
        const glm::vec3 toAim = clone.aim - feet;
        const float turn = strike > 0 && glm::length(glm::vec2(toAim.x, toAim.z)) > 0.1f ?
            atan2f(toAim.x, toAim.z) - atan2f(forward.x, forward.z) : 0.0f;
        const glm::mat4 body = glm::translate(model, glm::vec3(0, 0, 0.35f * strike)) *
            glm::rotate(glm::mat4(1), glm::mix(0.0f, atan2f(sinf(turn), cosf(turn)), strike), glm::vec3(0, 1, 0)) *
            glm::rotate(glm::mat4(1), 0.22f * strike, glm::vec3(1, 0, 0)) *
            glm::scale(glm::mat4(1), glm::vec3(CloneHeight * pop));
        drawModel(part("body"), body, cloneMat);
        if (clone.attack > 0) {
            const glm::vec3 start = feet + forward * 0.38f + glm::vec3(0, 1.0f, 0);
            const float reachBlend = clone.extending ? glm::smoothstep(0.0f, 0.14f, clone.attack) : 0.60f + clone.attack;
            const glm::vec3 end = clippedEnd(start, glm::mix(start, clone.aim, reachBlend));
            staff(glm::mat4(1), start, end, StaffDiameter);
        } else {
            staff(model, {-0.78f, 0.86f, 0.30f}, {0.80f, 1.02f, 0.30f}, StaffDiameter);    // 두 주먹 앞으로 가로질러 든다
        }
    }
}

// 이번 프레임 1인칭 자세 (LMB 휘두르기, RMB 모으기·찌르기, 근두운 타기)
Pose handPose(glm::vec3 bob) {
    Pose p = IdlePose;
    if (swingT >= 0) p = swingPose(Swings[combo], swingT);
    if (thrustPose > 0)
        p = mixPose({{0.10f, -0.34f, -0.80f}, -0.05f, 0.0f}, IdlePose, glm::smoothstep(0.12f, 0.0f, thrustPose));
    if (cloudTime > 0 && swingT < 0 && !charging && thrustPose <= 0)      // 근두운: 봉을 낮게 가로질러 쥔다
        p = mixPose(p, {{0.05f, -0.50f, -0.62f}, -1.35f, 0.10f}, cloudFade());
    p.hand += bob;
    return p;
}

void drawHand(const glm::mat4& view, float bx, float by) {
    const glm::vec3 bob(bx, by, 0);
    if (splitAge >= 0) { drawBlow(view); return; }
    if (slamAge >= ShrinkEnd) {      // 다 줄어든 봉을 앞으로 낮게 든 채 대기 자세로 돌아온다
        Pose low{{0.16f, -0.42f, -0.72f}, -0.2f, -0.25f};
        low.hand += bob;
        Pose idle = IdlePose;
        idle.hand += bob;
        holdStaff(view, mixPose(low, idle, glm::smoothstep(ShrinkEnd, SlamEnd, slamAge)), true);
        return;
    }
    if (slamAge >= 0) {
        // 두 손이 거대 봉의 쥔 곳을 잡는다 (월드 → 카메라 공간). 처음 0.12초는 대기 자세에서 옮겨 쥔다
        const StaffPose pose = giantPose(slamAge);
        const glm::mat4 toView = glm::inverse(view);
        const glm::vec3 axis = glm::normalize(pose.end - pose.start);
        Pose idle = IdlePose;
        idle.hand += bob;
        const Grips from = gripsOf(idle);
        const float take = glm::smoothstep(0.0f, 0.12f, slamAge);
        for (int i = 0; i < 2; ++i) {
            const glm::vec3 onStaff = pose.grip + axis * (i == 1 ? 0.3f : -0.15f);
            const glm::vec3 toEye = glm::normalize(eyePosition() - onStaff);
            const glm::vec3 grip = glm::vec3(toView * glm::vec4(onStaff + toEye * (pose.diameter * 0.5f + 0.02f), 1));
            const glm::vec3 fist = glm::mix(from.fist[i], grip, take);
            arm(view, glm::mix(from.elbow[i], grip + glm::vec3(i ? -0.06f : 0.06f, -0.40f, 0.20f), take), fist, i == 1);
        }
        return;
    }
    if (charging) {      // 오른손이 봉 가운데를 쥐고 돌린다, 왼손은 앞으로 내밀어 겨눈다
        const float in = glm::smoothstep(0.0f, 0.1f, charge);
        const glm::vec3 center = glm::mix(IdlePose.hand, twirlCenter(), in) + bob, d = twirlDir(spin);
        arm(view, center + glm::vec3(0.14f, -0.40f, 0.24f), center, false);
        arm(view, glm::vec3(-0.46f, -0.64f, -0.29f) + bob, bob + glm::vec3(-0.22f, -0.34f, -0.70f), true);
        staff(view, center - d * 0.85f, center + d * 0.85f, StaffDiameter);
        return;
    }
    holdStaff(view, handPose(bob), thrustPose <= 0);
}

// ---------------- 이펙트 쌓기 ----------------
void buildEffects() {
    glowVerts.clear();
    smokeVerts.clear();
    const glm::mat4 cam = camMatrix();
    const glm::vec3 eye = eyePosition(), camRight(cam[0]), camUp(cam[1]);
    const auto toWorld = [&](glm::vec3 p) { return glm::vec3(cam * glm::vec4(p, 1)); };

    // LMB 잔상: 지난 0.09초 동안 봉이 지나간 자리를 띠로 잇는다 (카메라에 붙어 따라온다)
    if (swingT >= 0) {
        const Swing& s = Swings[combo];
        const float start = s.t[1], stop = s.t[3] + 0.1f;
        if (swingT > start && swingT < stop) {
            std::vector<glm::vec3> inner, outer;
            for (int k = 0; k <= 12; ++k) {
                const float t = std::min(swingT, s.t[3]) - k * 0.0075f;
                if (t < start) break;
                const Pose p = swingPose(s, t);
                const glm::vec3 d = glm::normalize(poseDir(p));
                inner.push_back(toWorld(p.hand + d * 0.1f));
                outer.push_back(toWorld(p.hand + d * 1.15f));
            }
            const float fade = 1.0f - glm::smoothstep(s.t[3] - 0.02f, stop, swingT);
            ribbon(inner, outer, (s.kind == SMASH ? glm::vec3(1.0f, 0.5f, 0.12f) : gold) * 2.4f, fade);
        }
    }
    // RMB 모으기: 봉 끝에 금빛이 뭉친다. 다 모이면 고동친다
    // RMB 모으기: 도는 봉 양끝이 금빛 원을 그리고, 가운데에 금빛이 뭉친다. 다 모이면 고동친다
    if (charging) {
        const float ratio = charge / ChargeTime, speed = 9.0f + 21.0f * ratio;
        const glm::vec3 c = twirlCenter();
        for (float end : {1.0f, -1.0f}) {
            std::vector<glm::vec3> inner, outer;
            for (int k = 0; k <= 14; ++k) {
                const glm::vec3 d = twirlDir(spin - k * speed * 0.006f) * end;
                inner.push_back(toWorld(c + d * 0.45f));
                outer.push_back(toWorld(c + d * 0.88f));
            }
            ribbon(inner, outer, gold * (1.2f + 1.3f * ratio), 0.5f + 0.5f * ratio);
        }
        const float size = (0.06f + 0.16f * ratio) * (ratio >= 1 ? 0.8f + 0.25f * sinf((float)globalTime * 25.0f) : 1.0f);
        quad(glowVerts, toWorld(c), camRight * size, camUp * size, glm::vec4(gold * (1.0f + 1.5f * ratio), 0.5f + 0.5f * ratio), 1);
    }
    // RMB 찌른 뒤: 봉이 지나간 길의 금빛 줄
    if (thrustPose > 0) {
        const float t = 1.0f - thrustPose / 0.26f;
        const glm::vec3 a = thrustGrip, b = thrustHit;
        const glm::vec3 across = glm::cross(b - a, eye - (a + b) * 0.5f);
        if (glm::length(across) > 1e-4f) {      // 밝은 심 + 넓게 번지는 금빛
            quad(glowVerts, (a + b) * 0.5f, (b - a) * 0.5f, glm::normalize(across) * (0.07f * (1.0f - t) + 0.01f), glm::vec4(gold * 3.0f, 1.0f - t), 3);
            quad(glowVerts, (a + b) * 0.5f, (b - a) * 0.5f, glm::normalize(across) * (0.4f * (1.0f - t) + 0.05f), glm::vec4(gold * 1.2f, 0.5f * (1.0f - t)), 3);
        }
    }
    // Q: 내리찍는 봉 끝이 그리는 금빛 잔상
    if (slamAge > FallStart && slamAge < ImpactTime + 0.15f) {
        std::vector<glm::vec3> inner, outer;
        for (int k = 0; k <= 10; ++k) {
            const float age = std::min(slamAge, ImpactTime) - k * 0.02f;
            if (age < FallStart) break;
            const StaffPose past = giantPose(age);
            inner.push_back(glm::mix(past.start, past.end, 0.3f));
            outer.push_back(past.end);
        }
        ribbon(inner, outer, gold * 2.5f, 1.0f - glm::smoothstep(ImpactTime, ImpactTime + 0.15f, slamAge));
    }
    // 근두운 금빛 꼬리: 지나간 자리를 이어 가늘어지며 사라지는 띠 (가운데가 밝다)
    if (cloudTrail.size() >= 2) {
        std::vector<glm::vec3> mid, left, right;
        for (size_t i = cloudTrail.size(); i-- > 0;) {
            const glm::vec3 p(cloudTrail[i]);
            if (!mid.empty() && glm::distance(p, mid.back()) > 3.0f) break;      // 방을 옮기거나 순간이동한 틈은 잇지 않는다
            const float life = 1.0f - ((float)globalTime - cloudTrail[i].w) / TrailLife;
            const glm::vec3 side = sideOf(cloudDir) * 0.55f * std::max(0.0f, life);
            mid.push_back(p);
            left.push_back(p - side);
            right.push_back(p + side);
        }
        ribbon(left, mid, gold * 2.0f, 0.9f);
        ribbon(right, mid, gold * 2.0f, 0.9f);
    }
    // 근두운 몸통은 drawWorld 의 3D 모델. 여기서는 그 아래에서 비치는 금빛
    if (cloudTime > 0)
        quad(glowVerts, player.pos + cloudDir * 1.3f - glm::vec3(0, 0.7f, 0), camRight * 2.8f, camUp * 1.5f, glm::vec4(gold * 1.4f, 0.35f * cloudFade()), 1);
    // 파티클
    for (const Particle& p : particles) {
        const float t = p.age / p.life;
        if (p.kind == P_SMOKE) {
            const float size = p.size * (1.0f + p.grow * sqrtf(t));
            const float near = glm::smoothstep(1.2f, 3.5f, glm::distance(eye, p.pos));      // 눈앞 연기는 화면을 덮지 않게 옅게
            const float alpha = p.color.a * glm::smoothstep(0.0f, 0.05f, p.age) * (1.0f - glm::smoothstep(0.7f, 1.0f, t)) * near;
            const float flip = p.seed < 0.5f ? -1.0f : 1.0f;      // 좌우를 뒤집어 같은 구름이 겹쳐 보이지 않게
            if (alpha > 0.004f) quad(smokeVerts, p.pos, camRight * size * 1.15f * flip, camUp * size * 1.15f, glm::vec4(glm::vec3(p.color), alpha * 0.8f), puffMode(t));
        } else if (p.kind == P_EMBER) {
            const float speed = glm::length(p.vel);
            const glm::vec3 dir = speed > 0.01f ? p.vel / speed : glm::vec3(0, 1, 0);
            const glm::vec3 tail = p.pos - dir * std::max(0.06f, speed * 0.035f);
            const glm::vec3 across = glm::cross(dir, eye - p.pos);
            if (glm::length(across) < 1e-4f) continue;
            const float near = glm::smoothstep(0.4f, 1.5f, glm::distance(eye, p.pos));      // 눈앞을 스치는 불똥이 화면을 긋지 않게
            quad(glowVerts, (p.pos + tail) * 0.5f, (p.pos - tail) * 0.5f, glm::normalize(across) * p.size,
                glm::vec4(glm::vec3(p.color), (1.0f - t * t) * near), 3);
        } else if (p.kind == P_FLASH) {
            const float size = p.size * (0.6f + 0.4f * sqrtf(t));
            const float a = p.seed * 6.28f;      // 빛살 방향을 섬광마다 다르게
            const glm::vec3 x = camRight * cosf(a) + camUp * sinf(a), y = -camRight * sinf(a) + camUp * cosf(a);
            quad(glowVerts, p.pos, x * size * 0.6f, y * size * 0.6f, glm::vec4(glm::vec3(p.color), 0.6f * p.color.a * (1.0f - t) * (1.0f - t)), 1);
            quad(glowVerts, p.pos, x * size * 1.3f, y * size * 1.3f, glm::vec4(glm::vec3(p.color), p.color.a), 5.0f + std::min(t, 0.999f));      // 뾰족 섬광 플립북
        } else if (p.kind == P_PILLAR) {
            const glm::vec3 up(0, 1, 0);
            const glm::vec3 across = glm::cross(up, eye - p.pos);
            if (glm::length(across) < 1e-4f) continue;
            const float height = p.size * (0.3f + 0.7f * sqrtf(t)), width = p.grow * (1.0f - t);
            quad(glowVerts, p.pos + up * height * 0.5f, up * height * 0.5f, glm::normalize(across) * width,
                glm::vec4(glm::vec3(p.color), 1.0f - t), 3);
        } else {
            const glm::vec3 n = glm::normalize(p.normal);
            const glm::vec3 x = glm::normalize(glm::cross(n, fabsf(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0))), y = glm::cross(n, x);
            const float radius = p.size * (0.15f + 0.85f * (1.0f - powf(1.0f - t, 3.0f)));
            quad(glowVerts, p.pos, x * radius, y * radius, glm::vec4(glm::vec3(p.color), p.color.a * powf(1.0f - t, 1.5f)), 2);
        }
    }
}

void drawFx(const std::vector<FxVert>& verts) {
    if (verts.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, fxGpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(FxVert), verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
}

void drawEffects() {
    if (shadowPass) return;
    // Q 착지: 땅에 갈라진 금이 불씨처럼 빛나다 식는다 (장면 셰이더 막대)
    if (slamAge >= ImpactTime) {
        const StaffPose impact = giantPose(ImpactTime);
        const float cool = glm::smoothstep(ImpactTime, SlamEnd, slamAge);
        Material crack = goldGlow;
        crack.color = glm::mix(glm::vec3(1.0f, 0.55f, 0.15f) * 1.3f, ember * 0.6f, cool) * (1.0f - cool * cool);
        const glm::vec3 side = sideOf(slamForward);
        const int breaks = std::max(1, (int)ceilf(glm::distance(impact.start, impact.end) / 1.7f));
        for (int i = 1; i <= breaks; ++i) {
            glm::vec3 p = glm::mix(impact.start, impact.end, float(i) / breaks);
            p.y = slamFloor + 0.03f;
            for (float sd : {-1.0f, 1.0f}) {
                glm::vec3 a = p;
                for (int k = 1; k <= 3; ++k) {             // 지그재그 금: 바깥으로 갈수록 가늘다
                    const float wiggle = sinf(i * 12.9f + sd * 7.1f + k * 3.7f);
                    const glm::vec3 b = clippedEnd(a, p + side * sd * (0.9f * k * (0.6f + 0.4f * cool)) + slamForward * (0.45f * wiggle));
                    rod(glm::mat4(1), a, b, 0.07f / k, crack);
                    a = b;
                }
            }
        }
    }
    if (!fxReady()) return;
    buildEffects();
    if (glowVerts.empty() && smokeVerts.empty()) return;
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(fxGpu.prog);
    glUniformMatrix4fv(fxGpu.vp, 1, GL_FALSE, glm::value_ptr(sceneVP));
    glUniform1f(fxGpu.time, (float)globalTime);
    glUniform1i(fxGpu.atlasAt, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fxGpu.atlas);
    glBindVertexArray(fxGpu.vao);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawFx(smokeVerts);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);          // render.cpp 가 넘겨준 가산 상태로 끝낸다
    drawFx(glowVerts);
    glBindVertexArray(0);
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
}

// 근두운: 시야각을 넓혀 속도감 (탈 때 확 넓어지고 내릴 때 돌아온다)
float fovOverride() { return cloudTime > 0 ? gfx.fov + 14.0f * cloudFade() : 0.0f; }

void drawHud(Batch2D& b, int w, int h) {
    const float ui = h / 420.0f;
    drawCooldownRow(b, w, ui, 30, "[RMB] EXTEND", thrustReady, charging ? " CHARGING" : " READY");
    drawCooldownRow(b, w, ui, 44, "[Q] GIANT SLAM", slamReady);
    drawCooldownRow(b, w, ui, 58, "[E] CLONES", cloneReady);
    drawCooldownRow(b, w, ui, 72, cloudTime > 0.0f ? "[SHIFT] CLOUD ACTIVE / CD" : "[SHIFT] CLOUD", cloudReady);
    if (!charging && cloudTime <= 0) return;
    const float ratio = charging ? charge / ChargeTime : cloudTime / CloudTime;
    const float left = w * 0.5f - 54, y = h * 0.37f;
    b.rect(left, y, 108, 4, glm::vec4(0.17f, 0.14f, 0.12f, 0.80f));
    b.rect(left, y, 108 * ratio, 4, glm::vec4(charging ? edge.color : mist.color, 0.92f));
}

void test() {
    const auto check = [](bool ok, const char* name) {
        std::cout << "[test] wukong " << name << (ok ? " ok\n" : " FAIL\n");
    };
    reset();
    boxes.clear(); enemies.clear(); bullets.clear();
    player = Player{};
    player.onGround = true;
    player.hp = stats.maxHp;
    debugGiveItem(12);
    check(std::find(std::begin(invSlots), std::end(invSlots), 12) != std::end(invSlots), "eight-slot debug grant");
    equipItem(12);
    check(part("arm") && part("staff_cap") && part("staff_shaft") && part("body") && part("cloud"), "meshy arm staff body and cloud models load");
    check(cloneRig().ok, "clone rig and five motion clips load");
    check(fxReady(), "effect shader compiles and links");
    testFrame("shot_ability_13_hand.ppm");
    // LMB 3단: 휘두르는 도중에 맞고, 세 번째 내려찍기가 가장 세다
    testTarget({0, 0, -2.6f});
    abilityTestHold[AK_LMB] = true;
    abilityUpdate(0.016f);
    const bool delayed = enemies[0].hp == 10;
    for (int i = 0; i < 9; ++i) abilityUpdate(0.016f);
    testFrame("shot_ability_13_swing.ppm");
    const float first = 10 - enemies[0].hp;
    for (int i = 0; i < 70; ++i) abilityUpdate(0.016f);
    abilityTestHold[AK_LMB] = false;
    for (int i = 0; i < 50; ++i) abilityUpdate(0.016f);
    check(delayed && first > 0.7f && first < 0.9f && enemies[0].hp < 10 - 3.0f && swingT < 0,
        "three hit staff combo lands mid swing and ends with a heavy smash");
    enemies.clear();
    hitStop = 0;
    testTarget({0, 0, -3}); testTarget({0, 0, -9}); testTarget({0, 0, -14}); testTarget({0, 0, -17});
    abilityKey(AK_RMB, true);
    abilityKey(AK_RMB, false);
    const bool tap = enemies[0].hp < 10 && enemies[1].hp == 10 && fabsf(thrustReady - 2) < 0.001f;
    hitStop = 0;
    abilityUpdate(1.99f);
    abilityKey(AK_RMB, true);
    check(tap && !charging, "four meter tap and cooldown from release");
    abilityUpdate(0.02f);
    abilityKey(AK_RMB, true);
    abilityTestHold[AK_RMB] = true;
    abilityUpdate(1.2f);
    testFrame("shot_ability_13_charge.ppm");
    abilityTestHold[AK_RMB] = false;
    abilityKey(AK_RMB, false);
    check(enemies[1].hp < 10 && enemies[2].hp < 10 && enemies[3].hp == 10 &&
        fabsf(glm::distance(thrustStart, thrustEnd) - 15) < 0.01f, "held thrust caps at fifteen meters and pierces");
    abilityUpdate(0.055f);
    testFrame("shot_ability_13_thrust.ppm");
    enemies.clear();
    hitStop = 0;
    testTarget({SlamSide, 0, -7}); testTarget({SlamSide, 0, -22}); testTarget({3.5f, 0, -10});
    testTarget({6.0f, 0, -10}); testTarget({0, 0, 3});
    abilityKey(AK_Q, true);
    abilityUpdate(0.48f);
    const StaffPose raised = giantPose(slamAge);
    const bool looksUp = cameraPitch() > 0.2f;
    testFrame("shot_ability_13_raise.ppm");
    abilityUpdate(0.42f);
    const StaffPose falling = giantPose(slamAge);
    const bool windup = enemies[0].hp == 10 && enemies[1].hp == 10;
    testFrame("shot_ability_13_fall.ppm");
    check(raised.end.y - raised.start.y > 22.0f && raised.diameter >= 0.5f && raised.tilt < 0.02f && looksUp &&
        falling.tilt > 0.60f && falling.tilt < 1.45f, "giant staff grows upright from the hands before swinging down");
    abilityUpdate(0.16f);
    check(windup && enemies[0].hp < 7 && enemies[1].hp < 7 && fabsf(enemies[2].hp - 9.15f) < 0.001f &&
        enemies[3].hp == 10 && enemies[4].hp == 10, "slam damages the path and nearby shockwave only on impact");
    hitStop = 0;
    abilityUpdate(0.05f);
    testFrame("shot_ability_13_slam.ppm");
    reset();
    boxes.push_back({{0, 1.5f, -12}, {9.0f, 3.0f, 0.6f}, M_CRATE, true});
    enemies.clear();
    testTarget({SlamSide, 0, -8}); testTarget({SlamSide, 0, -13.0f});
    abilityKey(AK_Q, true);
    abilityUpdate(ImpactTime + 0.01f);
    check(giantPose(ImpactTime).end.z > -12.0f && enemies[0].hp < 7 && enemies[1].hp == 10,
        "solid walls stop the landing and damage");
    hitStop = 0;
    abilityUpdate(0.50f);
    boxes.clear();
    enemies.clear();
    hitStop = 0;
    testTarget({0, 0, -2.5f});
    abilityKey(AK_E, true);
    abilityUpdate(0.48f);
    const bool blewHair = splitAge > BlowTime && cloneTime == 0;
    testFrame("shot_ability_13_blow.ppm");
    abilityUpdate(0.24f);
    const size_t cloneFx = particles.size();
    const glm::vec3 firstClone = clones[0].feet;
    const bool spawned = blewHair && splitAge < 0 && cloneTime > 4.4f;
    for (int i = 0; i < 8; ++i) abilityUpdate(0.10f);
    check(spawned && enemies[0].hp < 10.0f, "two clones appear and attack without player input");
    player.pos.x += 10.0f;
    check(glm::distance(clones[0].feet, firstClone) < 4.0f, "active clones do not follow the player");
    player.pos.x -= 10.0f;
    testFrame("shot_ability_13_clones.ppm");
    enemies.clear();
    hitStop = 0;
    player.pos.x += 10.0f;
    for (const Clone& clone : clones) testTarget(clone.feet + glm::vec3(0, 0, -2.0f));
    abilityKey(AK_LMB, true);
    abilityUpdate(0.2f);      // 콤보 첫 타는 휘두르는 도중(hitT)에 맞는다
    check(clones[0].attack > 0.0f && clones[1].attack > 0.0f && enemies[0].hp < 10.0f && enemies[1].hp < 10.0f,
        "both clones copy melee from their own positions");
    swingT = -1;
    hitStop = 0;
    enemies.clear();
    for (const Clone& clone : clones) testTarget(clone.feet + glm::vec3(0, 0, -10.0f));
    abilityKey(AK_RMB, true);
    abilityTestHold[AK_RMB] = true;
    abilityUpdate(ChargeTime);
    abilityTestHold[AK_RMB] = false;
    const bool waitsForRelease = enemies[0].hp == 10.0f && enemies[1].hp == 10.0f;
    abilityKey(AK_RMB, false);
    check(waitsForRelease && clones[0].extending && clones[1].extending && enemies[0].hp < 10.0f && enemies[1].hp < 10.0f,
        "both clones copy charged thrust on release");
    player.pos.x -= 10.0f;
    hitStop = 0;
    abilityKey(AK_SHIFT, true);
    const glm::vec3 lift = motion(0.016f, glm::vec3(0));
    player.pitch = -0.31f;
    abilityUpdate(0.1f);
    testFrame("shot_ability_13_cloud.ppm");
    player.pitch = 0;
    for (int i = 0; i < 5; ++i) abilityUpdate(0.10f);
    const glm::vec3 cruise = motion(0.016f, glm::vec3(0));
    const bool trail = !cloudTrail.empty();
    abilityUpdate(CloudTime - 0.59f);
    check(lift.y > 4 && cruise.z < -12 && cruise.y == 0 && motion(0.016f, glm::vec3(0, -2, 0)).y == -2,
        "cloud lifts cruises and returns to normal physics");
    check(cloneFx >= 40 && trail, "clone burst and golden cloud trail spawn");
    slamReady = 0.0f;
    abilityKey(AK_Q, true);
    check(cloneSlams.size() == 2, "both active clones copy the giant slam");
    abilityUpdate(3.0f);
    check(cloneTime == 0 && !particles.empty(), "clones vanish in golden dust");
    revertTransform();
}

} // namespace

REGISTER_ABILITY([] {
    AbilityDef d;
    d.id = 13;
    d.name = "SUN WUKONG";
    d.help = "LMB STAFF COMBO  HOLD RMB EXTEND  Q GIANT SLAM\nE CLONES  SHIFT CLOUD";
    d.ready = true;
    d.lmb = melee; d.rmb = beginThrust; d.release = release; d.q = giantSlam; d.e = split; d.shift = ride;
    d.update = tick; d.reset = reset; d.equip = equip; d.unequip = clearRoom; d.enterRoom = clearRoom; d.motionVelocity = motion;
    d.cameraFovOverride = fovOverride; d.cameraPitchOffset = cameraPitch; d.enemyTimeAt = enemyTime;
    d.drawHand = drawHand; d.drawWorld = drawWorld; d.drawHud = drawHud; d.drawEffects = drawEffects; d.test = test;
    return d;
}());
