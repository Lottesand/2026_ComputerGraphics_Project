// 능력 6: 바람 검격, 장막, 공중 연속 베기, 회오리, 대상 돌진 (야스오)
// 손·검 = 원작 모델, 효과 = 원작 VfxSystemDefinitionData 를 그대로 재생 (ABILITIES.md 능력 6 절)
#include "../cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"
#include <map>
#include <set>
#include <sstream>
#include <cstring>
#include <iterator>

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
constexpr float DASH_TARGET_COOLDOWN = 2.0f;
constexpr float DASH_RANGE = 16.2f;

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

// ---------------------------------------------------------------------------
// 원작 파티클 재생기
// tools/lol_vfx_dump.py 가 Yasuo.wad.client 의 VfxSystemDefinitionData 를 읽고, tools/yasuo_bake.py 가
// 쓰는 방출기만 assets/characters/yasuo/vfx/yasuo_fx.txt 로 적는다. 여기서는 그 값을 그대로 돌린다.
//   system <게임 이름> <원작 시스템>
//   emitter <이름> / prim billboard|mesh|quad <메쉬> / tex|ctex|mult <png>
//   v <속성> <차원> 상수[d] 무작위하한[d] 무작위상한[d] 키개수 (t 값[d])*
//   fieldaccel x y z
//   n life .. delay .. single .. blend .. pass .. uniform .. local .. texdivx .. texdivy .. frames .. framerate ..
//     startframe .. randframe .. ctypey ..
// 값 = (곡선이 있으면 곡선(t), 없으면 상수) × [하한, 상한] 무작위 배율 (축마다).
// birth* 는 방출기 시간으로 한 번, scale0·color 는 입자 나이(0~1)로 매 프레임.
// 좌표: LoL (x, y, z) → 엔진 지역 (x, y, -z). 시스템 축 X = 오른쪽, Y = 위, -Z = 시전 방향.
// ---------------------------------------------------------------------------
const char* const ASSET_DIR = "assets/characters/yasuo/";
constexpr float LOL_TO_WORLD = PLAYER_H / 2.35f;   // 원작 챔피언 키 235 단위 = 플레이어 키
constexpr float LOL_UNIT = 0.01f * LOL_TO_WORLD;   // LoL 1 단위 → m
constexpr float WALL_FX_SCALE = 1.1f;              // 원작 장막(폭 ±3.0 m) → 판정 폭 ±3.4 m
constexpr size_t MAX_PARTICLES = 2000;

enum FxProp {
    P_RATE, P_LIFE, P_BIND, P_BSCALE, P_SCALE, P_BROT, P_BROTVEL, P_BVEL, P_BDRAG, P_WACC,
    P_COLOR, P_BCOLOR, P_EPOS, P_UVRATE, P_UVOFF, P_EOFF, P_MULTSCROLL, P_COUNT
};
const char* const PROP_NAMES[P_COUNT] = {
    "rate", "particleLifetime", "bindWeight", "birthScale0", "scale0", "birthRotation0", "birthRotationalVelocity0",
    "birthVelocity", "birthDrag", "worldAcceleration", "color", "birthColor", "emitterPosition",
    "birthUVScrollRate", "birthUVOffset", "emitOffset", "multScroll",
};
const float PROP_DEFAULT[P_COUNT] = { 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0 };

struct FxValue {
    glm::vec4 c{0.0f}, lo{1.0f}, hi{1.0f};
    std::vector<float> t;
    std::vector<glm::vec4> v;
    glm::vec4 at(float time, const glm::vec4& rnd) const {
        glm::vec4 base = c;
        if (!t.empty()) {
            if (time <= t.front()) base = v.front();
            else if (time >= t.back()) base = v.back();
            else for (size_t i = 1; i < t.size(); ++i) {
                if (time > t[i]) continue;
                base = glm::mix(v[i - 1], v[i], (time - t[i - 1]) / std::max(1e-6f, t[i] - t[i - 1]));
                break;
            }
        }
        return base * glm::mix(lo, hi, rnd);
    }
};

enum FxPrim { PRIM_BILLBOARD, PRIM_MESH, PRIM_QUAD };
struct FxEmitter {
    std::string name, mesh, tex, ctex, mult;
    FxPrim prim = PRIM_BILLBOARD;
    FxValue vals[P_COUNT];
    glm::vec3 fieldAccel{0.0f};
    float life = -1.0f, delay = 0.0f, frameRate = 0.0f;
    int single = 0, blend = 0, pass = 0, uniform = 0, local = 1, divX = 1, divY = 1, frames = 0, startFrame = 0, randFrame = 0;
};
struct FxSystem {
    std::string game, source;
    std::vector<FxEmitter> emitters;
    float duration = 0.0f;      // 붙잡지 않은 재생이 방출을 멈추는 시각
    bool frontArcs = false;     // 베기 호를 1인칭 앞쪽으로 (spawn)
};
struct FxInstance {
    int id = 0;
    const FxSystem* sys = nullptr;
    glm::vec3 pos{0.0f};
    glm::mat3 basis{1.0f};
    float scale = 1.0f, age = 0.0f;
    bool hold = false, stopped = false, hand = false;
    std::vector<float> acc;
    std::vector<char> fired;
};
struct Particle {
    const FxEmitter* e = nullptr;
    int inst = 0;
    bool hand = false, untilStop = false, turnFront = false;
    glm::mat3 basis{1.0f};
    glm::vec3 pos{0.0f}, vel{0.0f}, drag{0.0f}, rot{0.0f}, rotVel{0.0f}, bscale{1.0f};
    glm::vec4 bcolor{1.0f}, rnd{0.5f};
    glm::vec2 uvOff{0.0f}, uvRate{0.0f}, multOff{0.0f}, multRate{0.0f};
    float age = 0.0f, life = 1.0f, meshScale = 1.0f, bind = 0.0f;
    int frame0 = 0;
};

std::vector<FxSystem> fxSystems;
std::vector<FxInstance> fxInstances;
std::vector<Particle> particles;
std::set<std::string> repeatTextures;      // UV 를 미는 텍스처는 반복, 나머지는 가장자리 고정
bool fxLoaded = false;
int nextFxId = 1;

glm::mat4 lolRotation(glm::vec3 deg);
glm::vec3 lolToLocal(glm::vec4 v) { return {v.x, v.y, -v.z}; }
glm::vec4 rand4() { return {frand(0, 1), frand(0, 1), frand(0, 1), frand(0, 1)}; }

void loadFxTable() {
    if (fxLoaded) return;
    fxLoaded = true;
    std::ifstream file;
    for (const char* base : {"", "Cube/"}) {
        file.open(std::string(base) + ASSET_DIR + "vfx/yasuo_fx.txt");
        if (file) break;
        file.clear();
    }
    if (!file) { std::cerr << "[yasuo] yasuo_fx.txt 를 읽지 못함\n"; return; }
    std::string line;
    FxSystem* sys = nullptr;
    FxEmitter cur;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string key;
        in >> key;
        if (key == "system") {
            fxSystems.emplace_back();
            sys = &fxSystems.back();
            in >> sys->game >> sys->source;
            sys->frontArcs = (sys->game.rfind("slash", 0) == 0 && sys->game.find("hit") == std::string::npos) || sys->game == "r_cast";
        } else if (key == "emitter") {
            cur = FxEmitter{};
            for (int p = 0; p < P_COUNT; ++p) cur.vals[p].c = glm::vec4(PROP_DEFAULT[p]);
            in >> cur.name;
        } else if (key == "prim") {
            std::string kind;
            in >> kind >> cur.mesh;
            cur.prim = kind == "mesh" ? PRIM_MESH : kind == "quad" ? PRIM_QUAD : PRIM_BILLBOARD;
        } else if (key == "tex") in >> cur.tex;
        else if (key == "ctex") in >> cur.ctex;
        else if (key == "mult") in >> cur.mult;
        else if (key == "fieldaccel") in >> cur.fieldAccel.x >> cur.fieldAccel.y >> cur.fieldAccel.z;
        else if (key == "v") {
            std::string name;
            int dim = 0, keys = 0;
            in >> name >> dim;
            const int p = (int)(std::find(PROP_NAMES, PROP_NAMES + P_COUNT, name) - PROP_NAMES);
            if (p >= P_COUNT || dim < 1 || dim > 4) continue;
            FxValue& value = cur.vals[p];
            value = FxValue{};
            value.c = glm::vec4(1.0f);
            for (int i = 0; i < dim; ++i) in >> value.c[i];
            for (int i = 0; i < dim; ++i) in >> value.lo[i];
            for (int i = 0; i < dim; ++i) in >> value.hi[i];
            in >> keys;
            for (int k = 0; k < keys; ++k) {
                float time;
                glm::vec4 v(1.0f);
                in >> time;
                for (int i = 0; i < dim; ++i) in >> v[i];
                value.t.push_back(time);
                value.v.push_back(v);
            }
            if (dim == 1) {     // 스칼라는 모든 성분에 같은 값 (무작위 배율도 x 하나)
                value.c = glm::vec4(value.c.x);
                for (auto& v : value.v) v = glm::vec4(v.x);
            }
        } else if (key == "n") {
            std::string name;
            while (in >> name) {
                float x;
                in >> x;
                if (name == "life") cur.life = x;
                else if (name == "delay") cur.delay = x;
                else if (name == "single") cur.single = (int)x;
                else if (name == "blend") cur.blend = (int)x;
                else if (name == "pass") cur.pass = (int)x;
                else if (name == "uniform") cur.uniform = (int)x;
                else if (name == "local") cur.local = (int)x;
                else if (name == "texdivx") cur.divX = std::max(1, (int)x);
                else if (name == "texdivy") cur.divY = std::max(1, (int)x);
                else if (name == "frames") cur.frames = (int)x;
                else if (name == "framerate") cur.frameRate = x;
                else if (name == "startframe") cur.startFrame = (int)x;
                else if (name == "randframe") cur.randFrame = (int)x;
            }
        } else if (key == "end" && sys) {
            const auto moving = [](const FxValue& v) { return v.c != glm::vec4(0.0f) || !v.t.empty(); };
            if (moving(cur.vals[P_UVRATE]) || moving(cur.vals[P_UVOFF])) repeatTextures.insert(cur.tex);
            if (!cur.mult.empty()) repeatTextures.insert(cur.mult);
            sys->duration = std::max(sys->duration, cur.delay + (cur.life > 0.0f ? cur.life : 1.0f));
            sys->emitters.push_back(cur);
        }
    }
}

const FxSystem* findSystem(const char* game) {
    loadFxTable();
    for (const auto& sys : fxSystems) if (sys.game == game) return &sys;
    return nullptr;
}

glm::mat3 fxBasis(glm::vec3 forward) {
    forward.y = 0.0f;
    if (glm::dot(forward, forward) < 1e-6f) forward = glm::vec3(0, 0, -1);
    forward = glm::normalize(forward);
    const glm::vec3 up(0, 1, 0);
    return glm::mat3(glm::cross(forward, up), up, -forward);
}

FxInstance* findInstance(int id) {
    for (auto& inst : fxInstances) if (inst.id == id) return &inst;
    return nullptr;
}

// 원작 시스템 하나를 재생한다. hold = 멈출 때까지 방출기를 되풀이, hand = 검 공간에 붙임 (drawHand 에서 그림)
int fxPlay(const char* game, glm::vec3 pos, glm::vec3 forward, float scale = 1.0f, bool hold = false, bool hand = false) {
    const FxSystem* sys = findSystem(game);
    if (!sys || sys->emitters.empty()) return 0;
    FxInstance inst;
    inst.id = nextFxId++;
    inst.sys = sys;
    inst.pos = pos;
    inst.basis = hand ? glm::mat3(1.0f) : fxBasis(forward);
    inst.scale = scale;
    inst.hold = hold;
    inst.hand = hand;
    inst.acc.assign(sys->emitters.size(), 1.0f);    // 첫 프레임에 하나는 바로 나온다
    inst.fired.assign(sys->emitters.size(), 0);
    fxInstances.push_back(inst);
    return inst.id;
}

void fxMove(int id, glm::vec3 pos, glm::vec3 forward) {
    FxInstance* inst = findInstance(id);
    if (!inst) return;
    const glm::vec3 delta = pos - inst->pos;
    for (auto& p : particles) if (p.inst == id) p.pos += delta * p.bind;
    inst->pos = pos;
    inst->basis = fxBasis(forward);
}

void fxStop(int& id) {
    if (FxInstance* inst = findInstance(id)) inst->stopped = true;
    for (auto& p : particles) if (p.inst == id && p.untilStop) p.life = std::min(p.life, p.age);
    id = 0;
}

void fxClear() {
    fxInstances.clear();
    particles.clear();
}

void spawn(const FxInstance& inst, const FxEmitter& e, float emitterTime) {
    if (particles.size() >= MAX_PARTICLES) return;
    const float t = e.life > 0.0f ? glm::clamp(emitterTime / e.life, 0.0f, 1.0f) : 0.0f;
    Particle p;
    p.e = &e;
    p.inst = inst.id;
    p.hand = inst.hand;
    p.basis = inst.basis;
    p.meshScale = inst.hand ? 1.0f : LOL_TO_WORLD * inst.scale;
    const float unit = 0.01f * p.meshScale;
    p.life = e.vals[P_LIFE].at(t, rand4()).x;
    if (p.life <= 0.0f) {
        p.untilStop = inst.hold;
        p.life = inst.hold ? 1e9f : (e.life > 0.0f ? e.life : 1.0f);
    }
    const glm::vec3 offset = lolToLocal(e.vals[P_EPOS].at(t, rand4())) + lolToLocal(e.vals[P_EOFF].at(t, rand4()));
    p.pos = inst.pos + inst.basis * (offset * unit);
    p.vel = inst.basis * (lolToLocal(e.vals[P_BVEL].at(t, rand4())) * unit);
    p.drag = glm::vec3(e.vals[P_BDRAG].at(t, rand4()));
    p.rot = glm::vec3(e.vals[P_BROT].at(t, rand4()));
    // 1인칭 보정: 원작 베기 호(메쉬 +x 가 바깥) 중 회전값으로 뒤(+z)를 향하는 것은 위에서 보는 원작 카메라에선 보이지만
    // 1인칭에선 카메라 뒤라 안 보인다 → 세로축으로 반 바퀴 돌려 앞에 놓는다 (FxSystem::frontArcs)
    if (e.prim == PRIM_MESH && inst.sys->frontArcs && glm::vec3(lolRotation(p.rot) * glm::vec4(1, 0, 0, 0)).z > 0.0f)
        p.turnFront = true;
    p.rotVel = glm::vec3(e.vals[P_BROTVEL].at(t, rand4()));
    p.bscale = glm::vec3(e.vals[P_BSCALE].at(t, rand4()));
    if (e.uniform) p.bscale = glm::vec3(p.bscale.x);
    p.bcolor = e.vals[P_BCOLOR].at(t, rand4());
    p.rnd = rand4();
    p.uvOff = glm::vec2(e.vals[P_UVOFF].at(t, rand4()));
    p.uvRate = glm::vec2(e.vals[P_UVRATE].at(t, rand4()));
    p.multRate = glm::vec2(e.vals[P_MULTSCROLL].at(t, rand4()));
    p.bind = e.vals[P_BIND].at(t, rand4()).x;
    const int frameCount = e.frames > 0 ? e.frames : e.divX * e.divY;
    p.frame0 = e.randFrame && frameCount > 1 ? (int)frand(0.0f, (float)frameCount - 0.001f) : e.startFrame;
    particles.push_back(p);
}

void tickFx(float dt) {
    for (auto& inst : fxInstances) {
        inst.age += dt;
        const bool emitting = !inst.stopped && (inst.hold || inst.age <= inst.sys->duration);
        if (!emitting) continue;
        for (size_t k = 0; k < inst.sys->emitters.size(); ++k) {
            const FxEmitter& e = inst.sys->emitters[k];
            float time = inst.age - e.delay;
            if (time < 0.0f) continue;
            if (e.single) {
                if (!inst.fired[k]) { inst.fired[k] = 1; spawn(inst, e, time); }
                continue;
            }
            if (e.life > 0.0f) {
                if (inst.hold) time = fmodf(time, e.life);
                else if (time > e.life) continue;
            } else if (!inst.hold && time > 1.0f) continue;
            const float t = e.life > 0.0f ? glm::clamp(time / e.life, 0.0f, 1.0f) : 0.0f;
            inst.acc[k] += std::max(0.0f, e.vals[P_RATE].at(t, glm::vec4(0.5f)).x) * dt;
            for (int guard = 0; inst.acc[k] >= 1.0f && guard < 64; ++guard) {
                inst.acc[k] -= 1.0f;
                spawn(inst, e, time);
            }
        }
    }
    for (auto& p : particles) {
        const FxEmitter& e = *p.e;
        const float unit = 0.01f * p.meshScale;
        const glm::vec3 accel = lolToLocal(e.vals[P_WACC].c) + lolToLocal(glm::vec4(e.fieldAccel, 0));
        p.vel += accel * unit * dt;
        p.vel *= glm::max(glm::vec3(0.0f), glm::vec3(1.0f) - p.drag * dt);
        p.pos += p.vel * dt;
        p.rot += p.rotVel * dt;
        p.uvOff += p.uvRate * dt;
        p.multOff += p.multRate * dt;
        p.age += dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
        [](const Particle& p) { return p.age >= p.life; }), particles.end());
    fxInstances.erase(std::remove_if(fxInstances.begin(), fxInstances.end(), [](const FxInstance& inst) {
        const bool emitting = !inst.stopped && (inst.hold || inst.age <= inst.sys->duration);
        if (emitting) return false;
        for (const auto& p : particles) if (p.inst == inst.id) return false;
        return true;
    }), fxInstances.end());
}

// 게임 쪽에서 붙잡고 있는 재생 (멈추거나 따라 옮긴다)
int stormFx = 0, wallFx = 0, dashFx = 0, readyFx = 0, glowFx = 0;
float stormDrop = 0.0f, lastBlockFx = -1.0f;
int slashCycle = 0;

// 1인칭 팔·검 클립 (tools/yasuo_fp.py 의 CLIPS 순서). 원작 클립을 굽은 자세를 시간에 맞춰 넘기고 바뀔 때 섞는다
enum FpClip { FP_IDLE, FP_ATTACK1, FP_ATTACK2, FP_ATTACK3, FP_ATTACK4, FP_Q1, FP_Q2, FP_Q3, FP_W, FP_E, FP_R, FP_COUNT };
const char* const FP_NAMES[FP_COUNT] = { "idle", "attack1", "attack2", "attack3", "attack4", "q1", "q2", "q3", "w", "e", "r" };
constexpr float FP_SPEED[FP_COUNT] = { 1.0f, 1.25f, 1.25f, 1.25f, 1.25f, 1.2f, 1.2f, 1.1f, 1.1f, 1.4f, 1.0f };   // 재생 배속
constexpr float FP_FADE = 0.12f;            // 클립을 바꿀 때 섞는 시간
int fpClip = FP_IDLE;
float fpTime = 0.0f, fpFade = 1.0f;
void playFp(int clip);

glm::vec3 enemyCenter(const Enemy& enemy) { return enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0); }

// ---------------------------------------------------------------------------
// 소리: 원작 효과음과 한국어 보이스 (assets/sounds/yasuo/, tools/sound_convert.py 의 yasuo 줄)
// 보이스는 한 번에 한 줄만: 말하는 중이면 새 대사를 건너뛴다. 변형은 여기서 골라 그 파일 길이만큼 기다린다.
// ---------------------------------------------------------------------------
constexpr float VOICE_GAP = 0.15f;          // 대사 사이 숨
constexpr float KILL_VOICE_CHANCE = 0.35f;  // 원작 기본 스킨엔 처치 대사가 없어 공격 명령 대사를 가끔
constexpr float GRUNT_CHANCE = 0.3f;        // 평타 기합
double voiceUntil = 0.0;
bool wasDead = false;
std::map<std::string, std::vector<float>> voiceLengths;     // "vo_r" → 변형마다 길이 (초)

// PCM WAV 길이: data 크기 / 초당 바이트
float wavSeconds(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    char riff[12];
    if (!file.read(riff, 12) || std::string(riff, 4) != "RIFF") return -1.0f;
    uint32_t byteRate = 0;
    char id[4];
    uint32_t size = 0;
    while (file.read(id, 4) && file.read((char*)&size, 4)) {
        const std::string tag(id, 4);
        if (tag == "fmt ") {
            char fmt[16] = {};
            file.read(fmt, std::min<uint32_t>(size, 16));
            memcpy(&byteRate, fmt + 8, 4);
            file.seekg(size > 16 ? size - 16 : 0, std::ios::cur);
        } else if (tag == "data") {
            return byteRate ? (float)size / byteRate : -1.0f;
        } else file.seekg(size + (size & 1), std::ios::cur);
    }
    return -1.0f;
}

const std::vector<float>& voiceVariants(const std::string& base) {
    auto found = voiceLengths.find(base);
    if (found != voiceLengths.end()) return found->second;
    std::vector<float> lengths;
    for (int i = 1; i < 32; ++i) {
        float seconds = -1.0f;
        for (const char* root : {"", "Cube/"}) {
            seconds = wavSeconds(std::string(root) + "assets/sounds/yasuo/" + base + std::to_string(i) + ".wav");
            if (seconds > 0.0f) break;
        }
        if (seconds <= 0.0f) break;
        lengths.push_back(seconds);
    }
    return voiceLengths[base] = lengths;
}

void voice(const std::string& base) {
    const double now = glfwGetTime();
    if (now < voiceUntil) return;
    const auto& lengths = voiceVariants(base);
    if (lengths.empty()) return;
    const int pick = std::min((int)lengths.size() - 1, (int)frand(0.0f, (float)lengths.size()));
    playSound("yasuo/" + base + std::to_string(pick + 1));
    voiceUntil = now + lengths[pick] + VOICE_GAP;
}

// 피해 + 처치하면 가끔 한마디
void strike(Enemy& enemy, float damage, glm::vec3 dir) {
    const bool wasAlive = enemy.alive;
    damageEnemy(enemy, damage, dir);
    if (wasAlive && !enemy.alive && frand(0.0f, 1.0f) < KILL_VOICE_CHANCE) voice("vo_kill");
}

// ---------------------------------------------------------------------------
// 기술
// ---------------------------------------------------------------------------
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
    slashCycle = slashCycle % 4 + 1;
    playFp(FP_ATTACK1 + slashCycle - 1);
    const std::string trail = "slash" + std::to_string(slashCycle), hitFx = "slash_hit" + std::to_string(slashCycle);
    fxPlay(trail.c_str(), player.pos, forward);
    playSound("yasuo/attack");
    if (frand(0.0f, 1.0f) < GRUNT_CHANCE) voice("vo_attack");
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 delta = enemy.pos - player.pos;
        const glm::vec3 flat(delta.x, 0, delta.z);
        const float dist = glm::length(flat);
        if (dist > 2.95f || fabsf(delta.y) > 1.55f || glm::dot(flat, forward) < 0.62f * dist) continue;
        const glm::vec3 impact = enemy.pos + glm::vec3(0, ENEMY_H * 0.55f, 0);
        if (segmentBlocked(eye, impact)) continue;
        strike(enemy, 0.8f, forward);
        spawnSparks(impact, wind.color, 7, 3.0f);
        fxPlay(hitFx.c_str(), enemyCenter(enemy), forward);
        playSoundAt("yasuo/attack_hit", impact);
    }
}

void castThrust() {
    if (globalTime < thrustReadyAt || finishTime > 0.0f) return;
    thrustReadyAt = globalTime + THRUST_COOLDOWN;
    thrustTime = 0.23f;
    if (globalTime >= stackExpires) stacks = 0;
    if (stacks >= 2) {
        stacks = 0;
        storm = {eyePosition(), flatForward(), 31.2f};
        stormDrop = eyePosition().y - player.pos.y;
        spawnSparks(storm.pos + storm.dir * 0.8f, wind.color, 12, 4.0f);
        if (stormFx) fxStop(stormFx);
        stormFx = fxPlay("tornado", storm.pos - glm::vec3(0, stormDrop, 0), storm.dir, 1.0f, true);
        playFp(FP_Q3);
        playSound("yasuo/q");
        playSound("yasuo/q3_launch");
        voice("vo_q3");
        return;
    }

    const glm::vec3 start = eyePosition(), dir = forwardDir();
    glm::vec3 end = start + dir * 6.76f;
    float stop;
    if (segmentBlocked(start, end, &stop)) end = glm::mix(start, end, stop);
    fxPlay(stacks == 1 ? "thrust2" : "thrust1", player.pos, flatForward());
    playFp(stacks == 1 ? FP_Q2 : FP_Q1);
    playSound("yasuo/q");
    voice(stacks == 1 ? "vo_qb" : "vo_qa");
    bool hit = false;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f ||
            !segHitsCylinder(start, end, enemy.pos, ENEMY_R + 0.11f, ENEMY_H)) continue;
        strike(enemy, 0.65f, dir);
        spawnSparks(enemy.pos + glm::vec3(0, ENEMY_H * 0.6f, 0), wind.color, 8, 3.0f);
        fxPlay("thrust_hit", enemy.pos, flatForward());
        playSoundAt("yasuo/q_hit", enemyCenter(enemy));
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
        strike(enemy, std::min(0.2f, std::max(0.0f, enemy.hp - 0.1f)), storm.dir);
        spawnSparks(enemy.pos + glm::vec3(0, 0.9f, 0), wind.color, 15, 5.8f);
        fxPlay("tornado_hit", enemy.pos, storm.dir);
        playSoundAt("yasuo/q3_hit", enemyCenter(enemy));
    }
    storm.pos = end;
    storm.distance = blocked ? 0.0f : storm.distance - step;
    if (stormFx) {
        fxMove(stormFx, storm.pos - glm::vec3(0, stormDrop, 0), storm.dir);
        if (storm.distance <= 0.0f) fxStop(stormFx);
    }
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
        glm::cross(forward, glm::vec3(0, 1, 0)), specialDuration(WALL_TIME)};
    wallReadyAt = globalTime + specialCooldown(WALL_COOLDOWN);
    spawnSparks(wall.base + glm::vec3(0, 1, 0), wind.color, 20, 3.5f);
    if (wallFx) fxStop(wallFx);
    wallFx = fxPlay("wall", wall.base, forward, WALL_FX_SCALE);
    playFp(FP_W);
    fxPlay("wall_cast", player.pos, forward);
    playSound("yasuo/w");
    voice("vo_w");
}

float intercept(glm::vec3 start, glm::vec3 end) {
    if (wall.time <= 0.0f) return 2.0f;
    const glm::vec3 delta = end - start;
    const float denom = glm::dot(delta, wall.normal);
    if (fabsf(denom) < 1e-5f) return 2.0f;
    const float t = glm::dot(wall.base - start, wall.normal) / denom;
    if (t < 0.0f || t > 1.0f) return 2.0f;
    const glm::vec3 offset = start + delta * t - wall.base;
    const bool blocked = offset.y >= 0.0f && offset.y <= WALL_HEIGHT &&
        fabsf(glm::dot(offset, wall.right)) <= WALL_HALF_WIDTH;
    if (!blocked) return 2.0f;
    if (globalTime - lastBlockFx > 0.05f) {
        lastBlockFx = globalTime;
        fxPlay("wall_block", start + delta * t, wall.normal);
        playSoundAt("yasuo/w_hit", start + delta * t);
    }
    return t;
}

void dash() {
    if (globalTime < dashReadyAt || finishTime > 0.0f) return;
    Enemy* enemy = aimEnemy(specialTravel(DASH_RANGE), false);
    if (!enemy || enemy->windDashUntil > globalTime) return;
    const glm::vec3 horizontal(enemy->pos.x - player.pos.x, 0, enemy->pos.z - player.pos.z);
    if (glm::dot(horizontal, horizontal) < 0.01f) return;
    const glm::vec3 forward = glm::normalize(horizontal);
    const glm::vec3 desired = enemy->pos + forward * 1.55f;
    const glm::vec3 end = slideTo(desired);
    if (glm::distance(end, enemy->pos) > 2.0f || glm::dot(end - enemy->pos, forward) < 0.10f) return;
    dashReadyAt = globalTime + 0.24f;
    enemy->windDashUntil = globalTime + specialCooldown(DASH_TARGET_COOLDOWN);
    dashStart = player.pos + glm::vec3(0, 0.85f, 0);
    dashEnd = end + glm::vec3(0, 0.85f, 0);
    dashTime = DASH_MOTION;
    playFp(FP_E);
    const glm::vec3 from = player.pos;
    movePlayer(end, forward * 2.5f);
    strike(*enemy, 0.45f, forward);
    if (dashFx) fxStop(dashFx);
    dashFx = fxPlay("dash", from, forward, 1.0f, true);
    fxPlay("dash_hit", enemyCenter(*enemy), forward);
    playSound("yasuo/e");
    playSoundAt("yasuo/e_hit", enemyCenter(*enemy));
    voice("vo_e");
    for (int i = 0; i < 5; ++i)
        spawnSparks(glm::mix(from, end, i * 0.25f) + glm::vec3(0, 0.85f, 0), wind.color, 5, 2.8f);
}

void finish() {
    if (globalTime < finishReadyAt || finishTime > 0.0f) return;
    const Enemy* enemy = aimEnemy(23.0f, true);
    if (!enemy) return;
    const glm::vec3 end = slideTo(enemy->pos - flatForward() * 1.25f + glm::vec3(0, 0.28f, 0));
    if (glm::distance(end, enemy->pos) > 2.1f) return;
    finishReadyAt = globalTime + specialCooldown(FINISH_COOLDOWN);
    finishTime = FINISH_TIME;
    playFp(FP_R);
    finishCenter = enemy->pos + glm::vec3(0, ENEMY_H * 0.48f, 0);
    finishCuts = 0;
    const glm::vec3 from = player.pos, forward = flatForward();
    movePlayer(end, glm::vec3(0));
    spawnSparks(finishCenter, wind.color, 19, 5.5f);
    fxPlay("r_dash", from, forward);
    fxPlay("r_cast", end, forward);
    fxPlay("r_tar", enemy->pos, forward);
    if (glowFx) fxStop(glowFx);
    glowFx = fxPlay("r_glow", glm::vec3(0), forward, 1.0f, true, true);
    playSound("yasuo/r");
    playSound("yasuo/r_combo");
    voice("vo_r");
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
            strike(enemy, damage, length > 0.001f ? offset / length : flatForward());
            spawnSparks(impact, wind.color, 12, 4.8f);
            fxPlay("r_hit", enemyCenter(enemy), flatForward());
            if (finishCuts == 3) {
                fxPlay("r_land", enemy.pos, flatForward());
                playSoundAt("yasuo/r_land", enemy.pos);
            }
        }
        spawnSparks(finishCenter, finishCuts == 3 ? bladeEdge.color : wind.color, 13, 6.0f);
    }
    if (finishTime <= 0.0f && glowFx) fxStop(glowFx);
}

void clearRoom() {
    wall = WindWall{};
    storm = Whirlwind{};
    slashTime = thrustTime = finishTime = dashTime = 0.0f;
    stackExpires = 0.0f;
    stacks = finishCuts = 0;
    stormFx = wallFx = dashFx = readyFx = glowFx = 0;
    fxClear();
    fpClip = FP_IDLE;
    fpTime = 0.0f;
    fpFade = 1.0f;
}

void equip() {
    clearRoom();
    wasDead = player.dead;
    voice("vo_equip");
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
    if (wallFx && wall.time <= 0.0f) fxStop(wallFx);
    if (dashFx) {
        const glm::vec3 from = dashStart - glm::vec3(0, 0.85f, 0), to = dashEnd - glm::vec3(0, 0.85f, 0);
        if (dashTime > 0.0f) fxMove(dashFx, glm::mix(from, to, 1.0f - dashTime / DASH_MOTION), to - from);
        else fxStop(dashFx);
    }
    const bool ready = stacks == 2 && finishTime <= 0.0f;
    if (ready && !readyFx) {
        readyFx = fxPlay("q_ready", glm::vec3(0), glm::vec3(0, 0, -1), 1.0f, true, true);
        playSound("yasuo/q3_ready");
    }
    static float lastHurtVo = 0.0f;     // 맞음 신음 (ElevenLabs, tools/mc_death_hit_sounds.py). voice 가 대사 겹침을 막는다
    if (player.dead && !wasDead) voice("vo_death");
    else if (!player.dead && player.hurtT > lastHurtVo + 0.5f) voice("vo_pain");
    wasDead = player.dead;
    lastHurtVo = player.hurtT;
    if (!ready && readyFx) fxStop(readyFx);
    tickFx(dt);
    fpTime += dt * FP_SPEED[fpClip];
    fpFade += dt;
}

// ---------------------------------------------------------------------------
// 그리기
// ---------------------------------------------------------------------------
constexpr double DARK_TEXTURE_LUM = 40.0;   // 0~255, 알파 가중 평균 밝기가 이보다 낮으면 알파 모양 텍스처
constexpr int FX_UNIT = 9, MULT_UNIT = 10, CTEX_UNIT = 11;   // 장면 셰이더가 쓰지 않는 텍스처 유닛

const char* const FX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 10) in vec2 aUv;
uniform mat4 uMVP;
uniform vec2 uScroll;       // UV 밀기 (birthUVOffset + 흐름)
uniform vec4 uUv;           // 플립북 칸: xy 배율, zw 시작
uniform vec2 uMultScroll;
out vec2 vUv;
out vec2 vMultUv;
void main() {
    vUv = (aUv + uScroll) * uUv.xy + uUv.zw;
    vMultUv = aUv + uMultScroll;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";
const char* const FX_FS = R"(#version 330 core
in vec2 vUv;
in vec2 vMultUv;
uniform sampler2D uTex;
uniform sampler2D uMult;
uniform sampler2D uRamp;
uniform vec4 uColor;
uniform float uHasMult;
uniform float uHasRamp;
uniform float uRampU;       // particleColorTexture: 입자 나이로 가로 위치
uniform float uMask;        // 1 = 텍스처 알파만 모양으로 (색 = 입자 색)
layout(location = 0) out vec4 oColor;
void main() {
    vec4 t = texture(uTex, vUv);
    if (uMask > 0.5) t.rgb = vec3(1.0);
    if (uHasMult > 0.5) t *= texture(uMult, vMultUv);
    vec4 c = uColor;
    if (uHasRamp > 0.5) c *= texture(uRamp, vec2(uRampU, 0.5));
    oColor = vec4(t.rgb * c.rgb, t.a * c.a);
}
)";

struct FxMesh { GLuint vao = 0; GLsizei count = 0; };
struct FxGpu {
    bool tried = false;
    GLuint prog = 0;
    GLint mvp = -1, scroll = -1, uv = -1, multScroll = -1, tex = -1, mult = -1, ramp = -1, color = -1,
        hasMult = -1, hasRamp = -1, rampU = -1, mask = -1;
    std::map<std::string, GLuint> textures;
    std::set<std::string> darkTextures;
    std::map<std::string, FxMesh> meshes;
    FxMesh quad;
};
FxGpu gpu;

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

GLuint fxTexture(const std::string& name) {
    if (name.empty()) return 0;
    auto found = gpu.textures.find(name);
    if (found != gpu.textures.end()) return found->second;
    const bool repeat = repeatTextures.count(name) > 0;
    const GLuint tex = loadTexture2D(std::string(ASSET_DIR) + "vfx/" + name + ".png", !repeat);
    // 원작 효과 텍스처 중 다수는 알파가 모양이고 그 자리 RGB 가 거의 검정이다 (색은 입자 색).
    // 알파로 가중한 밝기가 낮으면 기록해 두고, 더하기·빼기 방출기에서는 알파만 쓴다 (drawParticle)
    if (tex) {
        GLint w = 0, h = 0;
        glBindTexture(GL_TEXTURE_2D, tex);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
        std::vector<unsigned char> px((size_t)w * h * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        double lum = 0.0, weight = 0.0;
        for (size_t i = 0; i + 3 < px.size(); i += 4) {
            const double a = px[i + 3] / 255.0;
            lum += a * (px[i] + px[i + 1] + px[i + 2]) / 3.0;
            weight += a;
        }
        if (weight > 0.0 && lum / weight < DARK_TEXTURE_LUM) gpu.darkTextures.insert(name);
    }
    return gpu.textures[name] = tex;
}

const FxMesh& fxMesh(const std::string& name) {
    auto found = gpu.meshes.find(name);
    if (found != gpu.meshes.end()) return found->second;
    return gpu.meshes[name] = loadFxMesh(name);
}

void loadFxGpu() {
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
    gpu.scroll = glGetUniformLocation(gpu.prog, "uScroll");
    gpu.uv = glGetUniformLocation(gpu.prog, "uUv");
    gpu.multScroll = glGetUniformLocation(gpu.prog, "uMultScroll");
    gpu.tex = glGetUniformLocation(gpu.prog, "uTex");
    gpu.mult = glGetUniformLocation(gpu.prog, "uMult");
    gpu.ramp = glGetUniformLocation(gpu.prog, "uRamp");
    gpu.color = glGetUniformLocation(gpu.prog, "uColor");
    gpu.hasMult = glGetUniformLocation(gpu.prog, "uHasMult");
    gpu.hasRamp = glGetUniformLocation(gpu.prog, "uHasRamp");
    gpu.rampU = glGetUniformLocation(gpu.prog, "uRampU");
    gpu.mask = glGetUniformLocation(gpu.prog, "uMask");
    // 빌보드·사각형 입자: x, y -1~1 (크기 = 반지름), UV (0,0) 이 왼쪽 위
    gpu.quad = uploadFx({
        -1, -1, 0, 0, 0, 1, 0, 1,   1, -1, 0, 0, 0, 1, 1, 1,
         1,  1, 0, 0, 0, 1, 1, 0,  -1,  1, 0, 0, 0, 1, 0, 0,
    }, {0, 1, 2, 0, 2, 3});
}

// 원작 blendMode → GL. 4 가산, 1·3 알파, 2 빼기 (이름이 *_sub·shadow 인 어두운 층), 0(기본값) 가산
void setBlend(int mode) {
    if (mode == 1 || mode == 3) {
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else if (mode == 2) {
        glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    } else {
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    }
}

// 원작 회전 (도): 엔진 지역 공간에서 Rx(x)·Ry(y)·Rz(-z)
glm::mat4 lolRotation(glm::vec3 deg) {
    glm::mat4 r = glm::rotate(glm::mat4(1.0f), glm::radians(deg.x), glm::vec3(1, 0, 0));
    r = glm::rotate(r, glm::radians(deg.y), glm::vec3(0, 1, 0));
    return glm::rotate(r, glm::radians(-deg.z), glm::vec3(0, 0, 1));
}

// 입자 한 장. frame = 손 입자의 검 공간 → 월드 (월드 입자는 단위 행렬)
void drawParticle(const Particle& p, const glm::mat4& frame) {
    const FxEmitter& e = *p.e;
    const GLuint tex = fxTexture(e.tex);
    if (!tex) return;
    const float age = glm::clamp(p.age / p.life, 0.0f, 1.0f);
    glm::vec3 scale = p.bscale * glm::vec3(e.vals[P_SCALE].at(age, p.rnd));
    if (e.uniform) scale = glm::vec3(scale.x);
    const glm::vec4 color = e.vals[P_COLOR].at(age, p.rnd) * p.bcolor;
    if (color.a <= 0.002f) return;

    glm::mat4 model;
    const FxMesh* mesh = &gpu.quad;
    const glm::mat4 orient = glm::mat4(e.local ? p.basis : glm::mat3(1.0f));
    if (e.prim == PRIM_MESH) {
        mesh = &fxMesh(e.mesh);
        if (!mesh->vao) return;
        model = frame * glm::translate(glm::mat4(1.0f), p.pos) * orient * (p.turnFront ? glm::rotate(glm::mat4(1.0f), PI, glm::vec3(0, 1, 0)) : glm::mat4(1.0f)) * lolRotation(p.rot) *
            glm::scale(glm::mat4(1.0f), scale * p.meshScale);
    } else if (e.prim == PRIM_QUAD) {
        model = frame * glm::translate(glm::mat4(1.0f), p.pos) * orient * (p.turnFront ? glm::rotate(glm::mat4(1.0f), PI, glm::vec3(0, 1, 0)) : glm::mat4(1.0f)) * lolRotation(p.rot) *
            glm::scale(glm::mat4(1.0f), scale * 0.01f * p.meshScale);
    } else {
        const glm::vec3 center(frame * glm::vec4(p.pos, 1.0f));
        const float unit = 0.01f * p.meshScale * glm::length(glm::vec3(frame[0]));
        const glm::vec3 forward = forwardDir();
        const glm::vec3 side = glm::normalize(glm::cross(forward, fabsf(forward.y) > 0.98f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
        const glm::vec3 up = glm::cross(side, forward);
        const float roll = glm::radians(p.rot.z);
        const glm::vec3 x = (cosf(roll) * side + sinf(roll) * up) * scale.x * unit;
        const glm::vec3 y = (-sinf(roll) * side + cosf(roll) * up) * scale.y * unit;
        model = glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(-forward, 0), glm::vec4(center, 1));
    }

    // 플립북: framerate 가 0 이면 수명 동안 한 바퀴
    glm::vec4 cell(1, 1, 0, 0);
    const int count = e.frames > 0 ? e.frames : e.divX * e.divY;
    if (count > 1) {
        int frame = p.frame0 + (e.frameRate > 0.0f ? (int)(p.age * e.frameRate) : (int)(age * count));
        frame = e.frameRate > 0.0f ? frame % count : std::min(frame, count - 1);
        cell = glm::vec4(1.0f / e.divX, 1.0f / e.divY, (float)(frame % e.divX) / e.divX, (float)(frame / e.divX) / e.divY);
    }

    const glm::mat4 mvp = sceneVP * model;
    glUniformMatrix4fv(gpu.mvp, 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform2fv(gpu.scroll, 1, glm::value_ptr(p.uvOff));
    glUniform4fv(gpu.uv, 1, glm::value_ptr(cell));
    glUniform2fv(gpu.multScroll, 1, glm::value_ptr(p.multOff));
    glUniform4fv(gpu.color, 1, glm::value_ptr(color));
    glActiveTexture(GL_TEXTURE0 + FX_UNIT);
    glBindTexture(GL_TEXTURE_2D, tex);
    const GLuint mult = fxTexture(e.mult), ramp = fxTexture(e.ctex);
    glUniform1f(gpu.hasMult, mult ? 1.0f : 0.0f);
    glUniform1f(gpu.hasRamp, ramp ? 1.0f : 0.0f);
    glUniform1f(gpu.rampU, age);
    glUniform1f(gpu.mask, e.blend != 1 && e.blend != 3 && gpu.darkTextures.count(e.tex) ? 1.0f : 0.0f);
    if (mult) { glActiveTexture(GL_TEXTURE0 + MULT_UNIT); glBindTexture(GL_TEXTURE_2D, mult); }
    if (ramp) { glActiveTexture(GL_TEXTURE0 + CTEX_UNIT); glBindTexture(GL_TEXTURE_2D, ramp); }
    setBlend(e.blend);
    glBindVertexArray(mesh->vao);
    glDrawElements(GL_TRIANGLES, mesh->count, GL_UNSIGNED_INT, nullptr);
}

// 원작 pass 순서로, 같은 pass 안에서는 먼 것부터
void drawParticles(bool hand, const glm::mat4& frame) {
    std::vector<std::pair<std::pair<int, float>, const Particle*>> order;
    const glm::vec3 eye = eyePosition();
    for (const auto& p : particles) {
        if (p.hand != hand) continue;
        const glm::vec3 world(frame * glm::vec4(p.pos, 1.0f));
        order.push_back({{p.e->pass, -glm::distance(world, eye)}, &p});
    }
    if (order.empty()) return;
    loadFxGpu();
    if (!gpu.prog) return;
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    GLint previous = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(gpu.prog);
    glUniform1i(gpu.tex, FX_UNIT);
    glUniform1i(gpu.mult, MULT_UNIT);
    glUniform1i(gpu.ramp, CTEX_UNIT);
    for (const auto& item : order) drawParticle(*item.second, frame);
    glBindVertexArray(0);
    glBlendEquation(GL_FUNC_ADD);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(previous);
    if (cull) glEnable(GL_CULL_FACE);
}

// 반투명 패스 (render.cpp drawTransparent): 블렌딩 켜짐, 깊이 쓰기 꺼짐, 법선 버퍼 막힘
void drawEffects() {
    drawParticles(false, glm::mat4(1.0f));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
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

// ---------------------------------------------------------------------------
// 1인칭 팔·검: tools/yasuo_fp.py 가 원작 skn/skl/anm 을 굽은 것 (bake_genji.py 와 같은 형식, CPU 스키닝)
//   skin_arm.bin, skin_sword.bin  바인드 정점(LoL 단위) + 뼈 4개·가중치
//   yasuo_anim.bin                클립마다 프레임×뼈 3×4 행렬 (바인드 → 1인칭 카메라 공간, m). 마지막 뼈 = 검 틀
// ---------------------------------------------------------------------------
struct FpBone { glm::vec4 row[3]; };
struct FpClipData { float fps = 30.0f; int frames = 0; std::vector<FpBone> bones; };
struct FpPart {
    std::vector<float> bind, posed;     // 위치3 법선3 UV2
    std::vector<uint16_t> joints;
    std::vector<uint8_t> weights;
    Model look;
    bool ok = false;
};
struct FpAssets {
    FpPart part[2];                     // 0 팔, 1 검
    FpClipData clip[FP_COUNT];
    int boneCount = 0;
    bool ok = false;
};
std::vector<FpBone> fpPalette, fpFrom;

bool readFile(const std::string& name, std::vector<char>& data) {
    for (const char* base : { "", "Cube/" }) {
        std::ifstream file(std::string(base) + ASSET_DIR + name, std::ios::binary);
        if (!file.is_open()) continue;
        data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }
    std::cerr << "[yasuo] 읽지 못함: " << ASSET_DIR << name << "\n";
    return false;
}

template <typename T> bool take(const std::vector<char>& data, size_t& at, T* out, size_t count) {
    const size_t bytes = sizeof(T) * count;
    if (at + bytes > data.size()) return false;
    memcpy(out, data.data() + at, bytes);
    at += bytes;
    return true;
}

bool loadFpPart(FpPart& part, const char* textures, const char* file) {
    const Model* look = loadModel(ASSET_DIR, textures, true);
    std::vector<char> data;
    if (!look || !readFile(file, data) || data.size() < 12 || memcmp(data.data(), "CUBK", 4) != 0) return false;
    size_t at = 4;
    uint32_t vertexCount = 0, indexCount = 0;
    if (!take(data, at, &vertexCount, 1) || !take(data, at, &indexCount, 1) || !vertexCount || !indexCount) return false;
    std::vector<uint32_t> indices(indexCount);
    part.bind.resize((size_t)vertexCount * 8);
    part.joints.resize((size_t)vertexCount * 4);
    part.weights.resize((size_t)vertexCount * 4);
    if (!take(data, at, part.bind.data(), part.bind.size()) || !take(data, at, part.joints.data(), part.joints.size()) ||
        !take(data, at, part.weights.data(), part.weights.size()) || !take(data, at, indices.data(), indices.size()) ||
        !std::all_of(indices.begin(), indices.end(), [&](uint32_t i) { return i < vertexCount; })) return false;
    part.posed = part.bind;
    part.look = *look;
    Mesh mesh;                          // 정점은 매 프레임 바꾼다 (model.cpp 와 같은 배치: 0 위치, 1 법선, 10 UV)
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, part.posed.size() * sizeof(float), part.posed.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    for (const int attribute : { 0, 1, 10 }) glEnableVertexAttribArray(attribute);
    glBindVertexArray(0);
    mesh.count = (GLsizei)indices.size();
    part.look.mesh = mesh;
    part.ok = true;
    return true;
}

bool loadFpClips(FpAssets& a) {
    std::vector<char> data;
    if (!readFile("yasuo_anim.bin", data) || data.size() < 12 || memcmp(data.data(), "CUBA", 4) != 0) return false;
    size_t at = 4;
    uint32_t bones = 0, clips = 0;
    if (!take(data, at, &bones, 1) || !take(data, at, &clips, 1) || clips != FP_COUNT || bones < 2) return false;
    a.boneCount = (int)bones;
    for (int c = 0; c < FP_COUNT; ++c) {
        char name[16];
        uint32_t frames = 0;
        FpClipData& clip = a.clip[c];
        if (!take(data, at, name, 16) || !take(data, at, &clip.fps, 1) || !take(data, at, &frames, 1) || frames == 0) return false;
        if (strncmp(name, FP_NAMES[c], 16) != 0) return false;     // 굽기 순서와 enum FpClip 이 어긋남
        clip.frames = (int)frames;
        clip.bones.resize((size_t)frames * bones);
        if (!take(data, at, clip.bones.data(), clip.bones.size())) return false;
    }
    return at == data.size();
}

FpAssets& fpAssets() {
    static FpAssets loaded = [] {
        FpAssets a;
        const bool parts = loadFpPart(a.part[0], "yasuo_hand", "skin_arm.bin") & loadFpPart(a.part[1], "yasuo_sword", "skin_sword.bin");
        a.ok = parts && loadFpClips(a);
        if (!a.ok) std::cerr << "[yasuo] 1인칭 팔·검을 읽지 못함 (tools/yasuo_bake.py)\n";
        return a;
    }();
    return loaded;
}

void playFp(int clip) {
    fpFrom = fpPalette;
    fpClip = clip;
    fpTime = 0.0f;
    fpFade = fpPalette.empty() ? FP_FADE : 0.0f;
}

float fpLength(int clip) {
    const FpClipData& data = fpAssets().clip[clip];
    return data.frames > 1 ? (data.frames - 1) / data.fps : 0.0f;
}

FpBone mixBone(const FpBone& a, const FpBone& b, float t) {
    FpBone out;
    for (int r = 0; r < 3; ++r) out.row[r] = glm::mix(a.row[r], b.row[r], t);
    return out;
}

void sampleFp() {
    const FpAssets& a = fpAssets();
    if (fpClip != FP_IDLE && fpTime >= fpLength(fpClip)) playFp(FP_IDLE);     // 한 번 도는 클립이 끝나면 대기로
    const FpClipData& clip = a.clip[fpClip];
    const float length = fpLength(fpClip);
    float t = fpTime;
    if (fpClip == FP_IDLE && length > 0.0f) {          // 대기는 앞뒤로 오가며 되풀이 (끝과 처음이 이어지지 않아서)
        t = fmodf(t, 2.0f * length);
        if (t > length) t = 2.0f * length - t;
    }
    const float frame = glm::clamp(t * clip.fps, 0.0f, (float)(clip.frames - 1));
    const int f0 = (int)frame, f1 = std::min(f0 + 1, clip.frames - 1);
    const float u = frame - (float)f0;
    fpPalette.resize(a.boneCount);
    const float fade = glm::smoothstep(0.0f, FP_FADE, fpFade);
    const bool fading = fade < 1.0f && fpFrom.size() == fpPalette.size();
    for (int b = 0; b < a.boneCount; ++b) {
        const FpBone bone = mixBone(clip.bones[(size_t)f0 * a.boneCount + b], clip.bones[(size_t)f1 * a.boneCount + b], u);
        fpPalette[b] = fading ? mixBone(fpFrom[b], bone, fade) : bone;
    }
}

void skinFp(FpPart& part) {
    const size_t count = part.bind.size() / 8;
    for (size_t v = 0; v < count; ++v) {
        const float* in = &part.bind[v * 8];
        FpBone m{};
        for (int k = 0; k < 4; ++k) {
            const float w = part.weights[v * 4 + k] * (1.0f / 255.0f);
            if (w <= 0.0f) continue;
            const FpBone& b = fpPalette[part.joints[v * 4 + k]];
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

glm::mat4 boneMatrix(const FpBone& b) {
    glm::mat4 m(1.0f);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c) m[c][r] = b.row[r][c];
    return m;
}

void drawHand(const glm::mat4& view, float bx, float by) {
    FpAssets& a = fpAssets();
    const glm::mat4 handView = glm::translate(view, glm::vec3(bx, -by, 0.0f));
    glm::mat4 sword;
    if (a.ok) {
        sampleFp();
        for (FpPart& part : a.part) {
            skinFp(part);
            drawModel(&part.look, handView, modelMaterial());
        }
        sword = handView * boneMatrix(fpPalette.back());
    } else {                                        // 굽은 팔이 없을 때만 쓰는 대용 칼
        sword = glm::rotate(glm::translate(handView, glm::vec3(0.27f, -0.27f, -0.56f)), 0.4f, glm::vec3(0, 0, 1));
        piece(sword, {0, -0.02f, 0.025f}, {0.11f, 0.13f, 0.10f}, cord);
        drawMesh(swordBlade(), sword, stacks == 2 || finishTime > 0.0f ? bladeEdge : bladeSteel);
    }

    // 검에 붙은 원작 효과 (Q 준비, 공중 베기 검광)
    bool any = false;
    for (const auto& p : particles) if (p.hand) { any = true; break; }
    if (!any) return;
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawParticles(true, sword);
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
    const std::string thrust = stacks == 2 ? "[E] WHIRLWIND" : "[E] THRUST " + std::to_string(stacks) + "/2";
    print(cooldownLabel(thrust, thrustReadyAt - globalTime), 16);
    const int wallWait = (int)ceilf(std::max(0.0f, wallReadyAt - globalTime));
    print(wallWait > 0 ? "[RMB] WALL " + std::to_string(wallWait) : "[RMB] WIND WALL", 30);
    const int finishWait = (int)ceilf(std::max(0.0f, finishReadyAt - globalTime));
    print(finishWait > 0 ? "[Q] " + std::to_string(finishWait) :
        (aimEnemy(23.0f, true) ? "[Q] FINISH READY" : "[Q] AIM AT AIRBORNE ENEMY"), 44);
    const Enemy* dashTarget = aimEnemy(specialTravel(DASH_RANGE), false);
    const float dashUntil = dashTarget ? std::max(dashReadyAt, dashTarget->windDashUntil) : dashReadyAt;
    const float dashWait = dashUntil - globalTime;
    if (dashWait > 0.0f) {
        print(cooldownLabel("[SHIFT] DASH", dashWait), 58);
    } else {
        print(dashTarget && finishTime <= 0.0f ? "[SHIFT] DASH READY" : "[SHIFT] AIM AT ENEMY", 58);
    }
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
    ability.equip = equip;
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
