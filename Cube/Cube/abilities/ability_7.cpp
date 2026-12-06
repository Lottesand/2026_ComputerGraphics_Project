// 능력 7: 마리오 (슈퍼 마리오 갤럭시 원작 에셋). 파이어볼, 엉덩이 찍기, 거대화 버섯, 슈퍼 스타, 멀리뛰기
//
// 에셋 (tools/smg_extract.py → tools/smg_bake.py, ABILITIES.md "능력 7 마리오"): assets/characters/mario/
//   arm_<r|l>, hand_<r|l>_<fist|relax|grip|open>   파이어 마리오 아래팔·장갑 (1인칭 팔 공간: 팔꿈치 원점, 팔 -Z, 손바닥 아래)
//   kinoko                                          슈퍼 버섯 (Q 먹기)
//   fireball, star                                  자기 셰이더로 그림 (원작 TEV 식, 아래 MARIO_FS)
//   fx/*.png, mario_fx.txt                          원작 JPA 파티클 텍스처·방출기 값, 무지개·파이어볼 색 애니메이션
// 원작 이펙트는 mario_fx.txt 의 emitter 줄을 그대로 재생한다 (fxPlay). 값을 바꾸려면 smg_bake.py 를 다시 돌린다
#include "../cube.h"
#include "cooldown_hud.h"
#include "../special_augments.h"
#include <fstream>
#include <map>
#include <sstream>

namespace {

constexpr float MEGA_SCALE = 2.30f;
constexpr float MEGA_TIME = 8.0f;
constexpr float MEGA_BITE_TIME = 0.42f;
constexpr float MEGA_GROW_TIME = 0.64f;
constexpr float MEGA_SHRINK_TIME = 0.65f;
constexpr float STAR_TIME = 8.0f;
constexpr float STAR_RAISE_TIME = 0.45f;
constexpr float POUND_FALL_SPEED = 24.0f;
constexpr float POUND_RADIUS = 6.0f;
constexpr float MEGA_POUND_RADIUS = 12.0f;
constexpr float BOUNCE_SPEED = 8.6f;
constexpr float FIRE_POSE_TIME = 0.24f;
constexpr float FIREBALL_SCALE = 0.75f;      // 원작 지름 53cm → 40cm (우리 방이 크다)
constexpr float EFFECT_UNIT = 0.01f;         // 원작 1 = 1cm

const char* DIR = "assets/characters/mario/";

// 1인칭 팔 자리 (카메라 공간 m): 팔꿈치 위치, 팔 방향(아래·안쪽으로 돌림, 라디안), 크기
const glm::vec3 ELBOW_R(0.30f, -0.36f, -0.24f);   // 손이 화면 아래 양 끝에만 오게
constexpr float ARM_PITCH = 0.50f, ARM_YAW = 0.30f, ARM_ROLL = 0.35f, ARM_SCALE = 0.55f;

const Material ember{glm::vec3(1.0f, 0.42f, 0.06f), 0.24f, 19.0f, 1.8f, PAT_PLAIN};

enum class Pound { None, Roll, Drop };
struct Fireball { glm::vec3 pos, vel; float life; int bounces; int fx; float damage = 0.78f; };

std::vector<Fireball> fireballs;
Pound pound = Pound::None;
glm::vec3 previousFeet{};
glm::mat3 orientation{1.0f};
float flipDuration = 0.0f, flipElapsed = 0.0f;
float megaTime = 0.0f, starTime = 0.0f, throwPose = 0.0f, powerPose = 0.0f, jumpPose = 0.0f;
float megaBite = 0.0f, growth = 0.0f;
float megaReadyAt = 0.0f, starReadyAt = 0.0f, fireReadyAt = 0.0f, jumpReadyAt = 0.0f;
float contactReadyAt = 0.0f;
int starFx = 0, glowFx = 0;
int starBgm = 0;                // 무적 스타 음악 (원작 시퀀스 smg_ev_mutekistar_a 를 tools/smg_music.py 로 연주해 구움)
constexpr float STAR_BGM_VOLUME = 0.55f, STAR_BGM_FADE = 0.6f;
bool throwLeft = false;
// 걸음·점프·착지 소리 (원작 SE_PM_FOOTNOTE / SE_PM_JUMP_M + SE_PV_JUMP_S / SE_PM_LAND)
bool wasGround = true, stepLeft = false;
Pound prevPound = Pound::None;
int stepIndex = 0;
float airTime = 0.0f;

// =====================================================================================
// 원작 에셋 읽기 (mario_fx.txt)
// =====================================================================================
struct ColorKey { float t; glm::vec4 c; };
struct Field { int type; glm::vec3 dis; float p1; };
struct EmitterDef {
    std::string game, name;
    float scale = 1.0f;
    std::vector<GLuint> tex;
    GLuint tex2 = 0;
    bool texRnd = false;
    float life = 30, lifeRnd = 0, rate = 1, rateRnd = 0;
    int step = 0, maxf = 0, startf = 0, volume = 4;
    float volSize = 0, minRad = 0, sweep = 1;
    glm::vec3 scl{1}, trs{0}, dir{0, 1, 0};
    float omni = 0, axis = 0, rndm = 0, spread = 0, ratio = 0, air = 1;
    int shape = 2, cin = 3;
    bool add = false;
    glm::vec2 size{1};
    int cmax = 30;
    bool cloop = false;
    glm::vec4 prm{1}, env{1};
    std::vector<ColorKey> prmAnim, envAnim;
    bool sc = false; float scin = 0, scout = 1, scinx = 1, scoutx = 1;
    bool al = false; float alin = 0, alout = 1, alinv = 1, albase = 1, aloutv = 1;
    bool rot = false; float rotang = 0, rotrnd = 0, rotspd = 0, rotspdrnd = 0;
    std::vector<Field> fields;
};
struct ColorAnim { float fps = 60.0f; std::vector<glm::vec3> keys; };

struct Assets {
    bool tried = false, ok = false;
    std::vector<EmitterDef> emitters;
    std::map<std::string, ColorAnim> anims;
    float scroll = 0.8f;
    glm::vec3 ind{3.98f, 0.996f, 0.4f};
    glm::vec3 wrist[2]{};
    std::map<std::string, GLuint> textures;
} res;

GLuint fxTexture(const std::string& name, bool clamp = true) {
    auto it = res.textures.find(name);
    if (it != res.textures.end()) return it->second;
    const GLuint t = loadTexture2D(std::string(DIR) + "fx/" + name + ".png", clamp);
    res.textures[name] = t;
    return t;
}

std::vector<float> numbers(const std::string& s, char sep = ',') {
    std::vector<float> out;
    std::stringstream in(s);
    std::string item;
    while (std::getline(in, item, sep)) if (!item.empty()) out.push_back(std::stof(item));
    return out;
}

glm::vec4 rgba(const std::string& s) {
    const auto v = numbers(s);
    return v.size() >= 4 ? glm::vec4(v[0], v[1], v[2], v[3]) / 255.0f : glm::vec4(1.0f);
}

std::vector<ColorKey> colorKeys(const std::string& s) {
    std::vector<ColorKey> out;
    std::stringstream in(s);
    std::string item;
    while (std::getline(in, item, ';')) {
        const size_t colon = item.find(':');
        if (colon == std::string::npos) continue;
        out.push_back({std::stof(item.substr(0, colon)), rgba(item.substr(colon + 1))});
    }
    return out;
}

void parseEmitter(std::istringstream& line) {
    EmitterDef d;
    line >> d.game >> d.name;
    std::string kv;
    while (line >> kv) {
        const size_t eq = kv.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
        const auto vec3 = [&] { const auto n = numbers(v); return n.size() >= 3 ? glm::vec3(n[0], n[1], n[2]) : glm::vec3(0); };
        if (k == "scale") d.scale = std::stof(v);
        else if (k == "tex") { std::stringstream in(v); std::string t; while (std::getline(in, t, ',')) d.tex.push_back(fxTexture(t)); }
        else if (k == "tex2") d.tex2 = fxTexture(v);
        else if (k == "texrnd") d.texRnd = v == "1";
        else if (k == "life") d.life = std::stof(v);
        else if (k == "liferndm") d.lifeRnd = std::stof(v);
        else if (k == "rate") d.rate = std::stof(v);
        else if (k == "raterndm") d.rateRnd = std::stof(v);
        else if (k == "step") d.step = std::stoi(v);
        else if (k == "maxf") d.maxf = std::stoi(v);
        else if (k == "startf") d.startf = std::stoi(v);
        else if (k == "volume") d.volume = std::stoi(v);
        else if (k == "volsize") d.volSize = std::stof(v);
        else if (k == "minrad") d.minRad = std::stof(v);
        else if (k == "sweep") d.sweep = std::stof(v);
        else if (k == "scl") d.scl = vec3();
        else if (k == "trs") d.trs = vec3();
        else if (k == "dir") { const glm::vec3 a = vec3(); d.dir = glm::length(a) > 0 ? glm::normalize(a) : glm::vec3(0, 1, 0); }
        else if (k == "omni") d.omni = std::stof(v);
        else if (k == "axis") d.axis = std::stof(v);
        else if (k == "rndm") d.rndm = std::stof(v);
        else if (k == "spread") d.spread = std::stof(v);
        else if (k == "ratio") d.ratio = std::stof(v);
        else if (k == "air") d.air = std::stof(v);
        else if (k == "shape") d.shape = std::stoi(v);
        else if (k == "add") d.add = v == "1";
        else if (k == "cin") d.cin = std::stoi(v);
        else if (k == "size") { const auto n = numbers(v); if (n.size() >= 2) d.size = {n[0], n[1]}; }
        else if (k == "cmax") d.cmax = std::stoi(v);
        else if (k == "cloop") d.cloop = v == "1";
        else if (k == "prm") d.prm = rgba(v);
        else if (k == "env") d.env = rgba(v);
        else if (k == "prmanim") d.prmAnim = colorKeys(v);
        else if (k == "envanim") d.envAnim = colorKeys(v);
        else if (k == "sc") d.sc = v == "1";
        else if (k == "scin") d.scin = std::stof(v);
        else if (k == "scout") d.scout = std::stof(v);
        else if (k == "scinx") d.scinx = std::stof(v);
        else if (k == "scoutx") d.scoutx = std::stof(v);
        else if (k == "al") d.al = v == "1";
        else if (k == "alin") d.alin = std::stof(v);
        else if (k == "alout") d.alout = std::stof(v);
        else if (k == "alinv") d.alinv = std::stof(v);
        else if (k == "albase") d.albase = std::stof(v);
        else if (k == "aloutv") d.aloutv = std::stof(v);
        else if (k == "rot") d.rot = v == "1";
        else if (k == "rotang") d.rotang = std::stof(v);
        else if (k == "rotrnd") d.rotrnd = std::stof(v);
        else if (k == "rotspd") d.rotspd = std::stof(v);
        else if (k == "rotspdrnd") d.rotspdrnd = std::stof(v);
        else if (k.rfind("fld", 0) == 0) {
            const auto n = numbers(v);
            if (n.size() >= 5) d.fields.push_back({(int)n[0], glm::vec3(n[1], n[2], n[3]), n[4]});
        }
    }
    if (!d.tex.empty()) res.emitters.push_back(std::move(d));
}

bool assetsReady() {
    if (res.tried) return res.ok;
    res.tried = true;
    std::ifstream file(std::string(DIR) + "mario_fx.txt");
    if (!file) file.open(std::string("Cube/") + DIR + "mario_fx.txt");
    if (!file) { std::cerr << "[mario] mario_fx.txt 없음\n"; return false; }
    std::string text;
    while (std::getline(file, text)) {
        std::istringstream line(text);
        std::string kind;
        line >> kind;
        if (kind == "emitter") parseEmitter(line);
        else if (kind == "anim") {
            std::string name;
            ColorAnim a;
            int n = 0;
            line >> name >> a.fps >> n;
            for (int i = 0; i < n; ++i) { glm::vec3 c; line >> c.r >> c.g >> c.b; a.keys.push_back(c); }
            res.anims[name] = a;
        } else if (kind == "fireball_scroll") line >> res.scroll;
        else if (kind == "fireball_ind") line >> res.ind.x >> res.ind.y >> res.ind.z;
        else if (kind == "wrist_r") line >> res.wrist[0].x >> res.wrist[0].y >> res.wrist[0].z;
        else if (kind == "wrist_l") line >> res.wrist[1].x >> res.wrist[1].y >> res.wrist[1].z;
    }
    res.ok = !res.emitters.empty();
    return res.ok;
}

glm::vec3 animColor(const char* name, float time) {
    const auto it = res.anims.find(name);
    if (it == res.anims.end() || it->second.keys.empty()) return glm::vec3(1.0f);
    const auto& k = it->second.keys;
    const float f = fmodf(std::max(0.0f, time) * it->second.fps, (float)(k.size() - 1));
    const int i = (int)f;
    return glm::mix(k[i], k[std::min(i + 1, (int)k.size() - 1)], f - i);
}

Model* part(const char* name) { return loadModel(DIR, name, true); }

// =====================================================================================
// 자기 셰이더: 파티클(JPA 색 선택식), 파이어볼(램프 + 간접 노이즈), 무지개 반사(스타·무적 팔)
// =====================================================================================
const char* MARIO_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
uniform mat4 uMVP, uModelView;
out vec2 vUV;
out vec3 vViewNormal;
void main() {
    vUV = aUV;
    vViewNormal = mat3(uModelView) * aNormal;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";
const char* MARIO_FS = R"(#version 330 core
in vec2 vUV;
in vec3 vViewNormal;
uniform int uMode, uCin;
uniform sampler2D uTex0, uTex1;
uniform bool uUseTex1;
uniform vec4 uPrm, uEnv;
uniform vec4 uParam;    // 파이어볼: 노이즈 스크롤, 간접 u·v 배율, 기본 v 이동 / 반사: 환경맵 배율, 조명 비중
out vec4 frag;
void main() {
    if (uMode == 0) {
        // 파티클: JPA colorInSelect (C0 = prm, C1 = env, TEXC = 텍스처)
        vec4 t = texture(uTex0, vUV);
        vec3 c;
        if (uCin == 0) c = t.rgb * uPrm.rgb;
        else if (uCin == 1) c = mix(uPrm.rgb, uEnv.rgb, t.rgb);
        else if (uCin == 2) c = mix(uPrm.rgb, vec3(1.0), t.rgb);
        else if (uCin == 4) c = t.rgb * uPrm.rgb + uEnv.rgb;
        else if (uCin == 5) c = uPrm.rgb;
        else c = mix(uEnv.rgb, uPrm.rgb, t.rgb);
        float a = uPrm.a * t.a;
        if (uUseTex1) { vec4 t2 = texture(uTex1, vUV); c *= t2.rgb; a *= t2.a; }
        frag = vec4(c, a);
    } else if (uMode == 1) {
        // 파이어볼 (mariofireball.bdl TEV): C0 × 램프(uv + 간접 노이즈 오프셋)
        float n = texture(uTex1, vUV + vec2(0.0, uParam.x)).r;
        vec2 uv = vUV + vec2(0.0, uParam.w) + (n - 0.5) * uParam.yz;
        frag = vec4(uPrm.rgb * texture(uTex0, uv).rgb, 1.0);
    } else {
        // 무지개 반사: C0(무지개) × uEnv.a + 환경맵(보기 공간 법선) × 조명
        vec3 N = normalize(vViewNormal);
        vec2 env = N.xy * 0.5 * uParam.x + 0.5;
        float light = mix(1.0, 0.35 + 0.65 * max(dot(N, normalize(vec3(0.3, 0.8, 0.6))), 0.0), uParam.y);
        frag = vec4(uPrm.rgb * uEnv.a + uEnv.rgb * texture(uTex0, env).rgb * light, 1.0);
    }
}
)";

constexpr int FX_UNIT = 13;      // 장면 셰이더·다른 능력이 쓰지 않는 텍스처 유닛
struct GpuMesh { GLuint vao = 0; GLsizei count = 0; };
struct Gpu {
    bool tried = false;
    GLuint prog = 0;
    GLint mvp = -1, mv = -1, mode = -1, cin = -1, tex0 = -1, tex1 = -1, use1 = -1, prm = -1, env = -1, param = -1;
    GpuMesh quad, fireball, star, arm[2], hand[2][4];
} gpu;

GpuMesh uploadGpu(const std::vector<float>& v, const std::vector<uint32_t>& idx) {
    GpuMesh m;
    GLuint vbo = 0, ebo = 0;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    for (int a = 0; a < 3; ++a) glEnableVertexAttribArray(a);
    glBindVertexArray(0);
    m.count = (GLsizei)idx.size();
    return m;
}

GpuMesh loadGpuMesh(const std::string& name) {
    std::ifstream file(std::string(DIR) + name + ".mesh", std::ios::binary);
    if (!file) file.open(std::string("Cube/") + DIR + name + ".mesh", std::ios::binary);
    char magic[4] = {};
    uint32_t nv = 0, ni = 0;
    if (!file.read(magic, 4) || std::string(magic, 4) != "CUBM") return {};
    file.read((char*)&nv, 4);
    file.read((char*)&ni, 4);
    if (!file || nv == 0 || nv > 200000 || ni == 0 || ni > 600000) return {};
    std::vector<float> v((size_t)nv * 8);
    std::vector<uint32_t> idx(ni);
    file.read((char*)v.data(), v.size() * sizeof(float));
    file.read((char*)idx.data(), idx.size() * sizeof(uint32_t));
    if (!file) return {};
    for (uint32_t i : idx) if (i >= nv) return {};
    return uploadGpu(v, idx);
}

GLuint compile(GLenum type, const char* src) {
    const GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::cerr << "[mario] 셰이더 컴파일 실패: " << log << "\n";
    }
    return s;
}

const char* HAND_NAMES[4] = {"fist", "relax", "grip", "open"};
enum HandPose { FIST, RELAX, GRIP, OPEN };

bool gpuReady() {
    if (gpu.tried) return gpu.prog != 0;
    gpu.tried = true;
    if (!assetsReady()) return false;
    const GLuint vs = compile(GL_VERTEX_SHADER, MARIO_VS), fs = compile(GL_FRAGMENT_SHADER, MARIO_FS);
    gpu.prog = glCreateProgram();
    glAttachShader(gpu.prog, vs);
    glAttachShader(gpu.prog, fs);
    glLinkProgram(gpu.prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(gpu.prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cerr << "[mario] 셰이더 링크 실패\n";
        glDeleteProgram(gpu.prog);
        gpu.prog = 0;
        return false;
    }
    const auto loc = [](const char* n) { return glGetUniformLocation(gpu.prog, n); };
    gpu.mvp = loc("uMVP"); gpu.mv = loc("uModelView"); gpu.mode = loc("uMode"); gpu.cin = loc("uCin");
    gpu.tex0 = loc("uTex0"); gpu.tex1 = loc("uTex1"); gpu.use1 = loc("uUseTex1");
    gpu.prm = loc("uPrm"); gpu.env = loc("uEnv"); gpu.param = loc("uParam");
    gpu.quad = uploadGpu({-1, -1, 0, 0, 0, 1, 0, 1,   1, -1, 0, 0, 0, 1, 1, 1,
                           1,  1, 0, 0, 0, 1, 1, 0,  -1,  1, 0, 0, 0, 1, 0, 0}, {0, 1, 2, 0, 2, 3});
    gpu.fireball = loadGpuMesh("fireball");
    gpu.star = loadGpuMesh("star");
    for (int s = 0; s < 2; ++s) {
        gpu.arm[s] = loadGpuMesh(std::string("arm_") + (s ? "l" : "r"));
        for (int h = 0; h < 4; ++h) gpu.hand[s][h] = loadGpuMesh(std::string("hand_") + (s ? "l_" : "r_") + HAND_NAMES[h]);
    }
    return true;
}

// 자기 셰이더로 그리기 시작/끝 (장면 셰이더 상태를 되돌린다)
struct ShaderScope {
    GLint previous = 0;
    ShaderScope() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        glUseProgram(gpu.prog);
        glUniform1i(gpu.tex0, FX_UNIT);
        glUniform1i(gpu.tex1, FX_UNIT + 1);
    }
    ~ShaderScope() {
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(previous);
    }
};

void bindTex(GLuint t0, GLuint t1) {
    glActiveTexture(GL_TEXTURE0 + FX_UNIT);
    glBindTexture(GL_TEXTURE_2D, t0);
    glActiveTexture(GL_TEXTURE0 + FX_UNIT + 1);
    glBindTexture(GL_TEXTURE_2D, t1);
    glUniform1i(gpu.use1, t1 ? 1 : 0);
}

void drawGpu(const GpuMesh& m, const glm::mat4& model, const glm::mat4& view) {
    if (!m.vao) return;
    glUniformMatrix4fv(gpu.mvp, 1, GL_FALSE, glm::value_ptr(sceneVP * model));
    glUniformMatrix4fv(gpu.mv, 1, GL_FALSE, glm::value_ptr(view * model));
    glBindVertexArray(m.vao);
    glDrawElements(GL_TRIANGLES, m.count, GL_UNSIGNED_INT, nullptr);
}

// 무지개 반사 재질 (InvincibleMarioHand: C0 × (1 + 텍스처) + 환경맵 MutekiKankyo2 ×0.57, 조명 없음 /
//                  PowerUpInvincible: C0 + 2 × HighLight × 조명)
void rainbowMaterial(bool item) {
    glUniform1i(gpu.mode, 2);
    const glm::vec3 c = animColor(item ? "star_rainbow" : "rainbow", globalTime);
    glUniform4f(gpu.prm, c.r, c.g, c.b, 1.0f);
    glUniform4f(gpu.env, item ? 2.0f : 1.0f, item ? 2.0f : 1.0f, item ? 2.0f : 1.0f, item ? 1.0f : 1.5f);
    glUniform4f(gpu.param, item ? 1.0f : 0.57f, item ? 1.0f : 0.0f, 0, 0);
    bindTex(fxTexture(item ? "star_highlight" : "muteki_env"), 0);
}

// =====================================================================================
// JPA 파티클 재생 (원작 방출기 값 그대로, 60fps 프레임 단위)
// =====================================================================================
struct Particle {
    glm::vec3 pos, vel;
    float age, life, angle, spin, colorOffset;
    int texIndex;
};
struct EmitterInst {
    const EmitterDef* def;
    int id;
    glm::vec3 pos;
    float scale, frame = 0.0f, carry = 0.0f, stepWait = 0.0f, spinAngle = 0.0f;
    bool hold, alive = true;
    std::vector<Particle> particles;
};
std::vector<EmitterInst> emitters;
int nextFx = 1;
float fxClock = 0.0f;

float rnd() { return (float)rand() / (float)RAND_MAX; }
float rnd2() { return rnd() * 2.0f - 1.0f; }
glm::vec3 randomDir() {
    const float z = rnd2(), a = rnd() * 2.0f * PI, r = sqrtf(std::max(0.0f, 1.0f - z * z));
    return {r * cosf(a), z, r * sinf(a)};
}

// 게임 이름의 방출기를 모두 켠다. hold = 멈출 때까지 (원작 maxf 0 방출기). 돌려준 번호로 fxMove / fxStop
int fxPlay(const std::string& game, glm::vec3 pos, float scale = 1.0f, bool hold = false) {
    if (!assetsReady()) return 0;
    const int id = nextFx++;
    for (const auto& d : res.emitters)
        if (d.game == game) emitters.push_back({&d, id, pos, scale * d.scale, -(float)d.startf, 0, 0, 0, hold});
    return id;
}
void fxMove(int id, glm::vec3 pos) { for (auto& e : emitters) if (e.id == id) e.pos = pos; }
void fxStop(int id) { for (auto& e : emitters) if (e.id == id) e.hold = false; }

void spawnParticle(EmitterInst& e) {
    const EmitterDef& d = *e.def;
    glm::vec3 local(0.0f), out(0.0f);
    const float radius = d.volSize * glm::mix(d.minRad, 1.0f, rnd());
    switch (d.volume) {
    case 0: local = glm::vec3(rnd2(), rnd2(), rnd2()) * 0.5f * d.volSize; out = local; break;           // 상자
    case 1: out = randomDir(); local = out * radius; break;                                             // 구
    case 2: { const float a = rnd() * 2 * PI * d.sweep; out = {cosf(a), 0, sinf(a)};                    // 원기둥
              local = out * radius + glm::vec3(0, rnd() * d.volSize, 0); break; }
    case 5: { const float a = rnd() * 2 * PI * d.sweep; out = {cosf(a), 0, sinf(a)};                    // 원
              local = out * radius; break; }
    case 6: local = {rnd2() * 0.5f * d.volSize, 0, 0}; out = {1, 0, 0}; break;                          // 선
    default: out = randomDir(); break;                                                                  // 점
    }
    local = local * d.scl + d.trs;
    glm::vec3 axisDir = d.dir;
    if (d.spread > 0.0f) axisDir = glm::normalize(axisDir + randomDir() * d.spread);
    glm::vec3 vel = out * d.omni + axisDir * d.axis + glm::vec3(rnd2(), rnd2(), rnd2()) * d.rndm;
    vel *= 1.0f + d.ratio * rnd2();
    Particle p;
    p.pos = e.pos + local * EFFECT_UNIT * e.scale;
    p.vel = vel * EFFECT_UNIT * e.scale;
    p.age = 0.0f;
    p.life = std::max(1.0f, d.life * (1.0f - d.lifeRnd * rnd()));
    const float turn = 2.0f * PI / 65536.0f;          // 원작 회전 값은 한 바퀴 = 65536
    p.angle = d.rot ? (d.rotang + d.rotrnd * rnd()) * turn : 0.0f;
    p.spin = d.rot ? d.rotspd * (1.0f + d.rotspdrnd * rnd2()) * turn * (rnd() < 0.5f ? -1.0f : 1.0f) : 0.0f;
    p.colorOffset = d.cloop ? (float)(rand() % (d.cmax + 1)) : 0.0f;
    p.texIndex = d.texRnd ? rand() % (int)d.tex.size() : 0;
    e.particles.push_back(p);
}

void stepEmitter(EmitterInst& e) {
    const EmitterDef& d = *e.def;
    e.frame += 1.0f;
    const bool emitting = e.frame >= 0.0f && (d.maxf > 0 ? e.frame <= d.maxf : e.hold);
    if (emitting && (e.stepWait -= 1.0f) <= 0.0f) {
        e.stepWait = (float)d.step + 1.0f;
        e.carry += d.rate * (1.0f + d.rateRnd * rnd2());
        while (e.carry >= 1.0f) { spawnParticle(e); e.carry -= 1.0f; }
    }
    for (auto& p : e.particles) {
        for (const Field& f : d.fields) {
            switch (f.type) {
            case 0: case 1: p.vel += f.dis * f.p1 * EFFECT_UNIT * e.scale; break;           // 중력·바람: 방향으로 가속
            case 2: { const glm::vec3 to = e.pos - p.pos; const float L = glm::length(to);  // 자석
                      if (L > 1e-4f) p.vel += to / L * f.p1 * EFFECT_UNIT * e.scale; break; }
            case 6: p.vel *= f.p1; break;                                                    // 끌림
            case 8: { const glm::vec3 r = p.pos - e.pos;                                     // 회전 (위 축 둘레)
                      const float c = cosf(f.p1), s = sinf(f.p1);
                      p.pos = e.pos + glm::vec3(r.x * c - r.z * s, r.y, r.x * s + r.z * c); break; }
            default: break;
            }
        }
        p.vel *= d.air;
        p.pos += p.vel;
        p.angle += p.spin;
        p.age += 1.0f;
    }
    e.particles.erase(std::remove_if(e.particles.begin(), e.particles.end(),
        [](const Particle& p) { return p.age >= p.life; }), e.particles.end());
    if (!emitting && e.frame > (d.maxf > 0 ? d.maxf : 0) && e.particles.empty() && !e.hold) e.alive = false;
}

void tickFx(float dt) {
    fxClock += dt * 60.0f;
    int steps = 0;
    while (fxClock >= 1.0f && steps < 8) {
        fxClock -= 1.0f;
        ++steps;
        for (auto& e : emitters) stepEmitter(e);
    }
    if (fxClock > 1.0f) fxClock = 0.0f;
    emitters.erase(std::remove_if(emitters.begin(), emitters.end(), [](const EmitterInst& e) { return !e.alive; }), emitters.end());
}

glm::vec4 keyColor(const std::vector<ColorKey>& keys, float frame, glm::vec4 fallback) {
    if (keys.empty()) return fallback;
    if (frame <= keys.front().t) return keys.front().c;
    for (size_t i = 0; i + 1 < keys.size(); ++i)
        if (frame <= keys[i + 1].t) {
            const float span = keys[i + 1].t - keys[i].t;
            return glm::mix(keys[i].c, keys[i + 1].c, span > 0 ? (frame - keys[i].t) / span : 1.0f);
        }
    return keys.back().c;
}

float inOut(float t, float inT, float outT, float inV, float base, float outV) {
    if (t < inT && inT > 0.0f) return glm::mix(inV, base, t / inT);
    if (t > outT && outT < 1.0f) return glm::mix(base, outV, (t - outT) / (1.0f - outT));
    return base;
}

void drawParticles() {
    const glm::vec3 eye = eyePosition();
    const glm::mat4 view(1.0f);
    for (int pass = 0; pass < 2; ++pass) {          // 0: 알파 섞기, 1: 더하기
        glBlendFunc(GL_SRC_ALPHA, pass ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        for (const auto& e : emitters) {
            const EmitterDef& d = *e.def;
            if (d.add != (pass == 1)) continue;
            glUniform1i(gpu.cin, d.cin);
            for (const auto& p : e.particles) {
                const float t = p.age / p.life;
                float frame = p.age + p.colorOffset;
                if (d.cloop) frame = fmodf(frame, (float)d.cmax + 1.0f);
                glm::vec4 prm = keyColor(d.prmAnim, frame, d.prm), env = keyColor(d.envAnim, frame, d.env);
                if (d.al) prm.a *= inOut(t, d.alin, d.alout, d.alinv, d.albase, d.aloutv);
                if (prm.a <= 0.004f) continue;
                const float s = d.sc ? inOut(t, d.scin, d.scout, d.scinx, 1.0f, d.scoutx) : 1.0f;
                const glm::vec2 half = d.size * s * 25.0f * EFFECT_UNIT * e.scale;   // JPA 사각형 = 크기 1 당 50
                const int ti = d.tex.size() > 1 && !d.texRnd ? std::min((int)d.tex.size() - 1, (int)(t * d.tex.size())) : p.texIndex;
                bindTex(d.tex[ti], d.tex2);
                glUniform4fv(gpu.prm, 1, glm::value_ptr(prm));
                glUniform4fv(gpu.env, 1, glm::value_ptr(env));
                glm::vec3 x, y, z;
                const glm::vec3 toEye = glm::normalize(eye - p.pos);
                if (d.shape == 3 && glm::length(p.vel) > 1e-5f) {          // 진행 방향으로 선 사각형
                    y = glm::normalize(p.vel);
                    x = glm::cross(y, toEye);
                    if (glm::length(x) < 1e-4f) continue;
                    x = glm::normalize(x);
                    z = glm::cross(x, y);
                } else {
                    glm::vec3 up = d.shape == 10 ? glm::vec3(0, 1, 0) : glm::vec3(0, 1, 0);
                    x = glm::cross(up, toEye);
                    if (glm::length(x) < 1e-4f) x = glm::vec3(1, 0, 0);
                    x = glm::normalize(x);
                    y = d.shape == 10 ? up : glm::cross(toEye, x);
                    z = toEye;
                    const float c = cosf(p.angle), sn = sinf(p.angle);
                    const glm::vec3 rx = c * x + sn * y, ry = -sn * x + c * y;
                    x = rx; y = ry;
                }
                const glm::mat4 M(glm::vec4(x * half.x, 0), glm::vec4(y * half.y, 0), glm::vec4(z, 0), glm::vec4(p.pos, 1));
                drawGpu(gpu.quad, M, view);
            }
        }
    }
}

// =====================================================================================
// 게임 동작 (원래 능력 그대로)
// =====================================================================================
float growthAmount(float progress) { return glm::smoothstep(0.0f, MEGA_GROW_TIME, progress); }
float megaAmount() { return growthAmount(growth) * glm::smoothstep(0.0f, MEGA_SHRINK_TIME, megaTime); }
float bodyScale() { return glm::mix(1.0f, MEGA_SCALE, megaAmount()); }
float jumpMul() { return 1.37f; }
float moveMul() { return starTime > 0.0f ? 2.28f : 1.0f; }

glm::vec3 flatForward() { return {sinf(player.yaw), 0.0f, -cosf(player.yaw)}; }

glm::vec3 moveWish() {
    const auto pressed = [](int key) { return glfwGetKey(gWindow, key) == GLFW_PRESS ? 1.0f : 0.0f; };
    const glm::vec3 forward = flatForward();
    const glm::vec3 right = glm::cross(forward, glm::vec3(0, 1, 0));
    const glm::vec3 wish = forward * (pressed(GLFW_KEY_W) - pressed(GLFW_KEY_S)) +
        right * (pressed(GLFW_KEY_D) - pressed(GLFW_KEY_A));
    return glm::length(wish) > 0.01f ? glm::normalize(wish) : forward;
}

// 1인칭 팔 행렬 (카메라 공간). side 0 오른팔, 1 왼팔. 동작 값은 아래 armPose 가 정한다
struct ArmPose { glm::vec3 elbow; float pitch, yaw, roll; HandPose hand; };

float throwAmount() { return throwPose > 0.0f ? sinf(PI * (1.0f - throwPose / FIRE_POSE_TIME)) : 0.0f; }
float biteAmount() { return megaBite > 0.0f ? 1.0f - megaBite / MEGA_BITE_TIME : 0.0f; }
float raiseAmount() { return powerPose > 0.0f ? sinf(PI * std::min(1.0f, (1.0f - powerPose / STAR_RAISE_TIME) * 1.4f)) : 0.0f; }
float tuckAmount() {
    if (pound == Pound::None) return 0.0f;
    if (pound == Pound::Drop) return 1.0f;
    return flipDuration > 0.0f ? sinf(0.5f * PI * glm::clamp(flipElapsed / flipDuration, 0.0f, 1.0f)) : 1.0f;
}

ArmPose armPose(int side) {
    const float sx = side == 0 ? 1.0f : -1.0f;
    ArmPose a{glm::vec3(ELBOW_R.x * sx, ELBOW_R.y, ELBOW_R.z), ARM_PITCH, ARM_YAW * sx, ARM_ROLL * sx, RELAX};
    const bool thrower = (side == 1) == throwLeft;
    if (thrower && throwPose > 0.0f) {           // 파이어볼: 편 손을 앞으로 내던진다
        const float k = throwAmount();
        a.elbow += glm::vec3(-0.08f * sx, 0.10f, -0.20f) * k;
        a.pitch += 0.25f * k;
        a.hand = OPEN;
    }
    if (side == 0 && megaBite > 0.0f) {         // 버섯을 쥐고 입으로
        const float k = glm::smoothstep(0.0f, 0.6f, biteAmount());
        a.elbow += glm::vec3(-0.18f, 0.16f, 0.02f) * k;
        a.yaw += 0.55f * k;
        a.pitch += 0.35f * k;
        a.hand = GRIP;
    }
    if (side == 0 && powerPose > 0.0f) {        // 스타를 높이 든다
        const float k = raiseAmount();
        a.elbow += glm::vec3(-0.06f, 0.20f, -0.04f) * k;
        a.pitch += 0.75f * k;
        a.hand = GRIP;
    }
    const float tuck = tuckAmount();
    if (tuck > 0.0f) {                          // 엉덩이 찍기: 주먹을 모아 가슴 앞으로
        a.elbow += glm::vec3(-0.12f * sx, 0.06f, 0.03f) * tuck;
        a.yaw += 0.35f * sx * tuck;
        a.pitch -= 0.20f * tuck;
        a.hand = FIST;
    }
    if (jumpPose > 0.0f) {                      // 멀리뛰기: 팔을 뒤로 젖힌 채 편 손
        const float k = sinf(PI * std::min(1.0f, jumpPose / 0.5f));
        a.elbow += glm::vec3(0.04f * sx, -0.05f, 0.10f) * k;
        a.pitch -= 0.35f * k;
        a.hand = OPEN;
    }
    return a;
}

glm::mat4 armMatrix(int side, float bx, float by) {
    const ArmPose a = armPose(side);
    const float grown = glm::mix(1.0f, 1.10f, megaAmount());
    glm::mat4 m = glm::translate(glm::mat4(1.0f), a.elbow * grown + glm::vec3(bx, -by, 0));
    m = glm::rotate(m, a.yaw, glm::vec3(0, 1, 0));
    m = glm::rotate(m, a.pitch, glm::vec3(1, 0, 0));
    m = glm::rotate(m, a.roll, glm::vec3(0, 0, 1));
    return glm::scale(m, glm::vec3(ARM_SCALE * grown));
}

// 손바닥 자리 (카메라 공간): 손목에서 손가락 쪽 10cm
glm::vec3 palmCamera(int side, float bx = 0.0f, float by = 0.0f) {
    return glm::vec3(armMatrix(side, bx, by) * glm::vec4(res.wrist[side] + glm::vec3(0, -0.03f, -0.10f), 1.0f));
}
glm::vec3 cameraToWorld(glm::vec3 p) {
    const glm::vec3 eye = eyePosition(), fwd = forwardDir();
    const glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
    const glm::vec3 up = glm::cross(right, fwd);
    return eye + right * p.x + up * p.y - fwd * p.z;
}

void breakFireball(Fireball& shot, glm::vec3 at) {
    fxStop(shot.fx);
    fxPlay("fire_break", at, FIREBALL_SCALE);
    playSoundAt("mario/fire_bound", at, 0.45f, 0.85f);     // 원작 BREAK 는 부서지는 잡음이라 튕김 소리를 낮게
    shot.life = 0.0f;
}

void fire() {
    if (globalTime < fireReadyAt || pound != Pound::None) return;
    fireReadyAt = globalTime + 0.40f;
    throwPose = FIRE_POSE_TIME;
    throwLeft = !throwLeft;      // 원작 파이어 마리오처럼 좌우 번갈아
    const glm::vec3 eye = eyePosition(), aim = forwardDir();
    assetsReady();
    glm::vec3 pos = cameraToWorld(palmCamera(throwLeft ? 1 : 0) + glm::vec3(0, 0, -0.15f));
    float stop;
    if (segmentBlocked(eye, pos, &stop)) pos = glm::mix(eye, pos, std::max(0.0f, stop - 0.03f));
    Fireball shot{pos, glm::normalize(eye + aim * 22.0f - pos) * 24.7f, 2.5f, 2, 0};
    shot.fx = fxPlay("fire_trail", pos, FIREBALL_SCALE, true);
    fireballs.push_back(shot);
    if (hasSpecialAugment(SpecialAugment::TwinShot)) {
        shot.vel = twinShotDirection(glm::normalize(shot.vel)) * glm::length(shot.vel);
        shot.damage *= 0.5f;
        shot.fx = fxPlay("fire_trail", pos, FIREBALL_SCALE, true);
        fireballs.push_back(shot);
    }
    playSound("mario/fire", 0.9f, 0.95f + 0.1f * rnd());
}

void tickFire(float dt) {
    for (auto& shot : fireballs) {
        const glm::vec3 start = shot.pos;
        const glm::vec3 next = start + shot.vel * dt;
        shot.vel.y -= 15.0f * dt;
        float stop;
        const bool blocked = segmentBlocked(start, next, &stop);
        const glm::vec3 end = glm::mix(start, next, std::min(1.0f, stop));
        Enemy* target = nullptr;
        float nearest = 1e8f;
        for (auto& enemy : enemies) {
            if (!enemy.alive || enemy.spawnT < 0.5f ||
                !segHitsCylinder(start, end, enemy.pos, ENEMY_R + 0.11f, ENEMY_H)) continue;
            const float depth = glm::dot(enemy.pos - start, end - start);
            if (depth >= nearest) continue;
            target = &enemy;
            nearest = depth;
        }
        if (target) {
            damageEnemy(*target, shot.damage, glm::normalize(shot.vel));
            breakFireball(shot, end);
            continue;
        }
        shot.pos = end;
        fxMove(shot.fx, shot.pos);
        shot.life -= dt;
        if (shot.life <= 0.0f) { breakFireball(shot, end); continue; }
        if (!blocked) continue;
        const float ground = groundHeightAt(end + glm::vec3(0, 0.03f, 0), 0.04f);
        if (shot.bounces > 0 && shot.vel.y < 0.0f && fabsf(end.y - ground) < 0.05f) {
            --shot.bounces;
            shot.pos.y = ground + 0.05f;
            shot.vel.y = 4.5f;
            playSoundAt("mario/fire_bound", end, 0.7f);
        } else {
            breakFireball(shot, end);
        }
    }
    fireballs.erase(std::remove_if(fireballs.begin(), fireballs.end(),
        [](const Fireball& shot) { return shot.life <= 0.0f; }), fireballs.end());
}

void impact(Enemy* landedOn) {
    const bool mega = bodyScale() > 1.01f;
    const float radius = specialRadius(mega ? MEGA_POUND_RADIUS : POUND_RADIUS);
    const glm::vec3 center = player.pos + glm::vec3(0, 0.12f, 0);
    fxPlay("hipdrop_land", player.pos, bodyScale());
    playSound("mario/hipdrop_land", 1.0f, mega ? 0.8f : 1.0f);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, 0.65f, 0);
        const glm::vec3 delta = target - center;
        const float distance = glm::length(delta);
        if (&enemy != landedOn && (distance > radius || segmentBlocked(center, target))) continue;
        const float damage = &enemy == landedOn ? (mega ? 2.5f : 1.5f) : (mega ? 1.0f : 0.5f);
        damageEnemy(enemy, damage, distance > 0.01f ? delta / distance : flatForward());
    }
    player.landDip = mega ? 0.27f : 0.14f;
    if (mega) player.camRoll = 0.025f;
    pound = Pound::None;
}

void startPound() {
    if (player.onGround || pound != Pound::None) return;
    const float ground = groundHeightAt(player.pos, PLAYER_R * bodyScale() * 0.7f);
    const float height = std::max(0.0f, player.pos.y - ground);
    flipDuration = std::min(0.30f, height * 0.30f);
    flipElapsed = 0.0f;
    pound = flipDuration < 0.09f ? Pound::Drop : Pound::Roll;
    releaseGrapple();
    slideT = 0.0f;
    player.vel = glm::vec3(0, pound == Pound::Roll ? glm::clamp(player.vel.y, -0.6f, 1.5f) : -POUND_FALL_SPEED, 0);
    previousFeet = player.pos;
    playSound("mario/hipdrop");
    playSound("mario/v_hipdrop", 0.9f);
}

float cameraPitchOffset() {
    if (pound != Pound::Roll || flipDuration <= 0.0f) return 0.0f;
    const float progress = glm::clamp(flipElapsed / flipDuration, 0.0f, 1.0f);
    return -0.20f * sinf(PI * progress);
}

Enemy* stompTarget() {
    if (player.pos.y >= previousFeet.y - 0.001f) return nullptr;
    Enemy* target = nullptr;
    float topHit = -1e8f;
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const float top = enemy.pos.y + ENEMY_H;
        if (top <= topHit || previousFeet.y < top - 0.07f || player.pos.y > top + 0.04f) continue;
        const float t = glm::clamp((previousFeet.y - top) / (previousFeet.y - player.pos.y), 0.0f, 1.0f);
        const glm::vec3 crossing = glm::mix(previousFeet, player.pos, t);
        const float radius = PLAYER_R * bodyScale() + ENEMY_R;
        if (glm::length(glm::vec2(crossing.x - enemy.pos.x, crossing.z - enemy.pos.z)) > radius) continue;
        if (segmentBlocked(crossing + glm::vec3(0, 0.08f, 0), enemy.pos + glm::vec3(0, ENEMY_H - 0.1f, 0))) continue;
        target = &enemy;
        topHit = top;
    }
    return target;
}

void tickPoundAndStomp(float dt) {
    if (pound != Pound::Roll) {
        if (Enemy* target = stompTarget()) {
            player.pos.y = target->pos.y + ENEMY_H + 0.03f;
            if (pound == Pound::Drop) impact(target);
            else {
                damageEnemy(*target, 1.0f, glm::vec3(0, -1, 0));
                playSound("mario/stomp");
            }
            player.vel.y = BOUNCE_SPEED;
            player.onGround = false;
            return;
        }
    }
    if (pound == Pound::None) return;
    if (player.onGround) {
        impact(nullptr);
        return;
    }
    if (pound == Pound::Roll) {
        flipElapsed += dt;
        if (flipElapsed >= flipDuration) pound = Pound::Drop;
    }
    player.vel.x = player.vel.z = 0.0f;
    player.vel.y = pound == Pound::Drop ? -POUND_FALL_SPEED : glm::clamp(player.vel.y, -0.6f, 1.5f);
}

bool canGrow(float scale) {
    const float radius = PLAYER_R * scale;
    const glm::vec3 feet = player.pos;
    const float edge = ROOM_HALF - radius;
    if (fabsf(feet.x) > edge || fabsf(feet.z) > edge || feet.y + PLAYER_H * scale >= 2.0f * ROOM_HALF)
        return false;
    const glm::vec3 mn = feet - glm::vec3(radius, 0, radius);
    const glm::vec3 mx = feet + glm::vec3(radius, PLAYER_H * scale, radius);
    for (const auto& box : boxes) {
        if (box.solid && glm::all(glm::lessThan(mn, box.bmax() - glm::vec3(0.004f))) &&
            glm::all(glm::greaterThan(mx, box.bmin() + glm::vec3(0.004f)))) return false;
    }
    return true;
}

void startMega() {
    if (globalTime < megaReadyAt || !canGrow(MEGA_SCALE)) return;
    megaTime = MEGA_TIME;
    megaBite = MEGA_BITE_TIME;
    growth = 0.0f;
    megaReadyAt = globalTime + specialCooldown(18.0f);
    playSound("mario/mushroom_get");
}

void startStar() {
    if (globalTime < starReadyAt) return;
    starTime = STAR_TIME;
    starReadyAt = globalTime + specialCooldown(20.0f);
    powerPose = STAR_RAISE_TIME;
    glowFx = fxPlay("star_glow", cameraToWorld(palmCamera(0)), 0.5f, true);
    playSound("mario/star_get");
    playSound("mario/v_star", 0.9f);
    if (starBgm) stopSound(starBgm);
    starBgm = loopSound("mario/star_bgm", STAR_BGM_VOLUME);
}

bool blocksDamage(glm::vec3, Bullet*) { return starTime > 0.0f; }

void longJump() {
    if (!player.onGround || globalTime < jumpReadyAt || pound != Pound::None || grap.active) return;
    jumpReadyAt = globalTime + 0.65f;
    slideT = 0.0f;
    player.onGround = false;
    player.vel = moveWish() * specialTravel(13.0f) + glm::vec3(0, 5.6f, 0);
    jumpPose = 0.5f;
    fxPlay("smoke_circle", player.pos, bodyScale());
    playSound("mario/jump_broad");
    playSound("mario/v_jump_broad", 0.9f);
}

void tickContact() {
    if ((bodyScale() <= 1.01f && starTime <= 0.0f) || globalTime < contactReadyAt) return;
    bool hit = false;
    const glm::vec3 center = player.pos + glm::vec3(0, PLAYER_H * bodyScale() * 0.5f, 0);
    for (auto& enemy : enemies) {
        if (!enemy.alive || enemy.spawnT < 0.5f) continue;
        const glm::vec3 target = enemy.pos + glm::vec3(0, ENEMY_H * 0.5f, 0);
        const glm::vec3 offset = target - center;
        const glm::vec3 flat(offset.x, 0, offset.z);
        const float distance = glm::length(flat);
        if (distance > PLAYER_R * bodyScale() + ENEMY_R + 0.18f ||
            fabsf(offset.y) > (PLAYER_H * bodyScale() + ENEMY_H) * 0.5f || segmentBlocked(center, target)) continue;
        const glm::vec3 direction = distance > 0.01f ? flat / distance : flatForward();
        damageEnemy(enemy, starTime > 0.0f ? 1.2f : 0.8f, direction);
        if (enemy.alive) {
            const glm::vec3 knock = direction * specialPush(0.8f);
            if (!segmentBlocked(target, target + knock)) enemy.pos += knock;
            enemy.vy = std::max(enemy.vy, 3.5f);
        }
        hit = true;
    }
    if (hit) {
        contactReadyAt = globalTime + 0.32f;
        playSound("mario/stomp", 0.8f);
    }
}

void clearRoom() {
    if (starBgm) { stopSound(starBgm); starBgm = 0; }
    fireballs.clear();
    emitters.clear();
    pound = Pound::None;
    megaTime = starTime = throwPose = powerPose = jumpPose = 0.0f;
    megaBite = growth = 0.0f;
    starFx = glowFx = 0;
    orientation = worldOrient;
    previousFeet = player.pos;
}

void reset() {
    clearRoom();
    megaReadyAt = starReadyAt = fireReadyAt = jumpReadyAt = contactReadyAt = 0.0f;
}

void tickMoveSounds(float dt) {
    const float pitch = bodyScale() > 1.01f ? 0.8f : 1.0f;
    if (player.onGround) {
        const int step = (int)floorf(player.bobPhase / PI);      // game.cpp 의 걸음 흔들림 반 주기 = 한 걸음
        if (!wasGround) {
            stepIndex = step;
            if (airTime > 0.25f && prevPound == Pound::None && pound == Pound::None) playSound("mario/land", 0.45f, pitch);
        } else if (step != stepIndex) {
            stepIndex = step;
            stepLeft = !stepLeft;
            playSound(stepLeft ? "mario/step_l" : "mario/step_r", 0.30f, pitch * (0.95f + 0.1f * rnd()));
        }
        airTime = 0.0f;
    } else {
        if (wasGround && player.vel.y > 1.0f && jumpPose <= 0.0f && !grap.active) {    // 보통 점프 (멀리뛰기는 longJump 가 따로 낸다)
            playSound("mario/jump", 0.5f, pitch);
            playSound("mario/v_jump", 0.6f, pitch);
        }
        airTime += dt;
    }
    wasGround = player.onGround;
    prevPound = pound;
}

void tick(float dt) {
    static bool wasDeadSnd = false;     // 죽음 "Mamma mia!", 맞음 마리오 64 신음 (tools/mc_death_hit_sounds.py 의 웹 클립)
    static float lastHurtSnd = 0.0f, hurtReady = 0.0f, killReady = 0.0f;
    static int lastKillsSnd = -1;
    if (player.dead && !wasDeadSnd) playSound("mario/v_death", 1.0f);
    else if (!player.dead && player.hurtT > lastHurtSnd + 0.5f && globalTime >= hurtReady) {
        playSound("mario/v_hurt", 0.9f);
        hurtReady = globalTime + 1.0f;
    } else if (!player.dead && lastKillsSnd >= 0 && ::kills > lastKillsSnd && globalTime >= killReady && frand(0.0f, 1.0f) < 0.4f) {
        playSound("mario/v_kill", 0.9f);       // 처치 "Yahoo!" "Wahoo!" "Here we go!" (마리오 64 웹 클립)
        killReady = globalTime + 3.0f;
    }
    wasDeadSnd = player.dead;
    lastHurtSnd = player.hurtT;
    lastKillsSnd = ::kills;
    if (orientation != worldOrient) clearRoom();
    tickMoveSounds(dt);
    megaTime = std::max(0.0f, megaTime - dt);
    if (megaTime > 0.0f && growth < MEGA_GROW_TIME) {
        const float chewing = megaBite;
        megaBite = std::max(0.0f, megaBite - dt);
        if (chewing > 0.0f && megaBite <= 0.0f) {
            fxPlay("morph", player.pos + glm::vec3(0, 0.25f, 0));       // 원작 변신 (Metamorphosis) 빛
            playSound("mario/power_up");
        }
        const float next = std::min(MEGA_GROW_TIME, growth + std::max(0.0f, dt - chewing));
        if (next > growth && canGrow(glm::mix(1.0f, MEGA_SCALE, growthAmount(next)))) growth = next;
    }
    const bool starWas = starTime > 0.0f;
    starTime = std::max(0.0f, starTime - dt);
    throwPose = std::max(0.0f, throwPose - dt);
    jumpPose = std::max(0.0f, jumpPose - dt);
    if (powerPose > 0.0f) {
        powerPose = std::max(0.0f, powerPose - dt);
        fxMove(glowFx, cameraToWorld(palmCamera(0)));
        if (powerPose <= 0.0f) { fxStop(glowFx); glowFx = 0; }
    }
    if (starTime > 0.0f && !starFx && powerPose <= 0.0f) starFx = fxPlay("invincible", player.pos, bodyScale(), true);
    if (starFx) fxMove(starFx, player.pos + glm::vec3(0, 0.7f * bodyScale(), 0));
    if (starWas && starTime <= 0.0f) { fxStop(starFx); starFx = 0; }
    if (starBgm) {                                   // 스타가 끝나 갈 때 음악을 줄이고, 끝나면 멈춘다
        if (starTime <= 0.0f) { stopSound(starBgm); starBgm = 0; }
        else if (starTime < STAR_BGM_FADE) setSoundVolume(starBgm, STAR_BGM_VOLUME * starTime / STAR_BGM_FADE);
    }
    tickPoundAndStomp(dt);
    previousFeet = player.pos;
    tickFire(dt);
    tickContact();
    tickFx(dt);
}

// =====================================================================================
// 그리기
// =====================================================================================
void drawWorld() {
    if (shadowPass || fireballs.empty() || !gpuReady()) return;
    ShaderScope scope;
    glUniform1i(gpu.mode, 1);
    const glm::vec3 c = animColor("fireball_color", globalTime);
    glUniform4f(gpu.prm, c.r, c.g, c.b, 1.0f);
    glUniform4f(gpu.param, -res.scroll * globalTime, res.ind.x, res.ind.y, res.ind.z);
    bindTex(fxTexture("fireball_ramp"), fxTexture("fireball_noise", false));
    const glm::mat4 view = glm::lookAt(eyePosition(), eyePosition() + forwardDir(), glm::vec3(0, 1, 0));
    for (const auto& shot : fireballs) {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), shot.pos);
        const glm::vec3 axis = glm::cross(glm::vec3(0, 1, 0), shot.vel);      // 원작 roll.bck: 굴러가듯 돈다
        if (glm::length(axis) > 1e-4f) m = glm::rotate(m, -globalTime * 14.0f, glm::normalize(axis));
        drawGpu(gpu.fireball, glm::scale(m, glm::vec3(FIREBALL_SCALE)), view);
    }
}

void drawEffects() {
    if (emitters.empty() || !gpuReady()) return;
    ShaderScope scope;
    glUniform1i(gpu.mode, 0);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    drawParticles();
    if (cull) glEnable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);      // render.cpp 가 넘겨준 상태로
}

void drawHand(const glm::mat4& invView, float bx, float by) {
    const bool rainbow = starTime > 0.0f && powerPose <= 0.0f;
    const bool ready = gpuReady();
    const glm::mat4 view = glm::inverse(invView);
    for (int side = 0; side < 2; ++side) {
        const glm::mat4 arm = invView * armMatrix(side, bx, by);
        const HandPose pose = armPose(side).hand;
        const std::string s = side ? "l" : "r";
        if (rainbow && ready) {
            ShaderScope scope;
            rainbowMaterial(false);
            drawGpu(gpu.arm[side], arm, view);
            drawGpu(gpu.hand[side][pose], arm, view);
            continue;
        }
        const Material mat = modelMaterial();
        drawModel(part(("arm_" + s).c_str()), arm, mat);
        drawModel(part(("hand_" + s + "_" + HAND_NAMES[pose]).c_str()), arm, mat);
    }
    // 손에 든 것: 버섯(Q 먹기 전), 스타(E 든 순간). 손바닥 자리에 원작 모델
    if (megaBite > 0.0f) {
        const float k = biteAmount();
        const glm::vec3 at = palmCamera(0, bx, by) + glm::vec3(-0.02f, 0.06f, 0.0f);
        glm::mat4 m = invView * glm::translate(glm::mat4(1.0f), at);
        m = glm::rotate(m, -0.5f + 0.4f * k, glm::vec3(1, 0, 0));
        drawModel(part("kinoko"), glm::scale(m, glm::vec3(0.0011f * (1.0f - 0.6f * glm::smoothstep(0.7f, 1.0f, k)))), modelMaterial());
    } else if (powerPose > 0.0f && ready) {
        const glm::vec3 at = palmCamera(0, bx, by) + glm::vec3(0.0f, 0.07f, 0.0f);
        glm::mat4 m = invView * glm::translate(glm::mat4(1.0f), at);
        m = glm::rotate(m, globalTime * 5.0f, glm::vec3(0, 1, 0));
        ShaderScope scope;
        rainbowMaterial(true);
        drawGpu(gpu.star, glm::scale(m, glm::vec3(0.0012f)), view);
    }
}

void drawHud(Batch2D& batch, int w, int h) {
    const float scale = h / 360.0f;
    const auto label = [&](const std::string& text, int y) {
        drawText(batch, w - textWidth(text, scale) - 12.0f * scale, y * scale, scale, text, glm::vec4(0.95f));
    };
    label(cooldownLabel(megaTime > 0.0f ? "[Q] MEGA ACTIVE / CD" : "[Q] MEGA", megaReadyAt - globalTime), 16);
    label(cooldownLabel(starTime > 0.0f ? "[E] STAR ACTIVE / CD" : "[E] STAR", starReadyAt - globalTime), 30);
    label(cooldownLabel("[SHIFT] LONG JUMP", jumpReadyAt - globalTime), 58);
}

void equip() {
    clearRoom();
    gpuReady();
    for (const char* n : {"arm_r", "arm_l", "kinoko"}) part(n);
    for (const char* s : {"r_", "l_"}) for (const char* h : HAND_NAMES) part((std::string("hand_") + s + h).c_str());
    for (const char* n : {"mario/fire", "mario/fire_bound", "mario/hipdrop", "mario/hipdrop_land", "mario/star_get",
                          "mario/jump", "mario/v_jump", "mario/land", "mario/step_l", "mario/step_r", "mario/star_bgm"}) preloadSound(n);
    wasGround = player.onGround;
    stepIndex = (int)floorf(player.bobPhase / PI);
    playSound("mario/v_itsame", 0.9f);          // 장착 목소리 "It's-a me, Mario!" (슈퍼 마리오 64 타이틀, tools/sm64_voice.py)
}

AbilityDef definition() {
    AbilityDef ability;
    ability.id = 7;
    ability.name = "MARIO";
    ability.help = "LMB FIREBALL   RMB GROUND POUND   SHIFT LONG JUMP\nQ MEGA MUSHROOM   E SUPER STAR";
    ability.lmb = fire;
    ability.rmb = startPound;
    ability.q = startMega;
    ability.e = startStar;
    ability.shift = longJump;
    ability.onHit = blocksDamage;
    ability.moveMul = moveMul;
    ability.bodyScale = bodyScale;
    ability.jumpMul = jumpMul;
    ability.cameraPitchOffset = cameraPitchOffset;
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
