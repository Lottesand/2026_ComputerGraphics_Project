// 통째로 가져온 레벨 메쉬 (마리오 64 성, 칼바람 나락 등): tools/bake_level_room.py 가 구운 <이름>.cmesh, 텍스처, <이름>_col.bin 을 읽는다.
//   그리기: 재질별 부분 메쉬 (인덱스, 정점 28바이트). 색 = 텍스처 x 원작 정점 음영 (rooms/level_mesh.frag, 무늬 8~12. 그 셰이더를 쓰는 방에서만)
//     순서: 불투명 → 데칼(같은 면 위에 겹친 무늬, 깊이를 살짝 당김) → 비치는 것(물·반투명·그림자 판, 섞기, 깊이 안 씀)
//   충돌: 보이지 않는 상자 (바닥 판 + 벽 칸). 방 build 에서 addLevelCollision
//   한 번 읽으면 프로그램이 끝날 때까지 둔다 (방을 다시 들어와도 다시 읽지 않는다)
#include "cube.h"
#include <map>
#include <memory>
#include <sstream>
#include <thread>
#include <atomic>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <compressapi.h>
#pragma comment(lib, "Cabinet.lib")

namespace {
const unsigned F_ALPHA = 2, F_WATER = 4, F_BLEND = 8, F_DECAL = 16, F_SHADE = 32, F_SMALL = 64, F_MID = 128;
// 크기 등급이 있는 부분(오버워치)은 멀면 안 그린다: 작은 조각(지름 1.5m 미만)·중간(6m 미만).
// 그림자는 레벨마다 캐시(작은 조각·잎 빼고 전부)를 한 번 그려 두고 프레임마다 합친다
const float SMALL_FAR = 45.0f, MID_FAR = 110.0f;
const unsigned SEE_THROUGH = F_WATER | F_BLEND | F_SHADE;
GLuint whiteTex = 0, flatNormalTex = 0, blackTex = 0;

GLuint solidTex(uint8_t r, uint8_t g, uint8_t b) {
    const uint8_t px[4] = { r, g, b, 255 };
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return t;
}

std::string findAsset(const std::string& p) {
    for (const char* base : { "", "Cube/" })
        if (std::ifstream(std::string(base) + p, std::ios::binary).is_open()) return std::string(base) + p;
    return "";
}

// 정점 28바이트 (위치 f32x3, 법선 i8x4, 정점색 u8x4, UV f32x2) + 인덱스(u32) → VAO (속성 0, 1, 2, 10)
// 작은 형식(CSM4): 정점 20바이트 (위치 u16x4 격자 정수, 법선 i8x4, UV f32x2), 인덱스 u16 또는 u32. 정점색 없음(속성 2 끔 = 0)
Mesh uploadPart(const std::vector<uint8_t>& v, const std::vector<uint8_t>& idx, bool compact, bool idx16) {
    Mesh m{};
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glGenBuffers(1, &m.ebo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size(), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size(), idx.data(), GL_STATIC_DRAW);
    if (compact) {
        const GLsizei st = 20;
        glVertexAttribPointer(0, 3, GL_UNSIGNED_SHORT, GL_FALSE, st, (void*)0);    // 격자 정수 그대로 → 그릴 때 원점 + 칸 크기 행렬
        glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, st, (void*)8);
        glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, st, (void*)12);
        for (int a : { 0, 1, 10 }) glEnableVertexAttribArray(a);
    } else {
        const GLsizei st = 28;
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
        glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, st, (void*)12);
        glVertexAttribPointer(2, 3, GL_UNSIGNED_BYTE, GL_TRUE, st, (void*)16);
        glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, st, (void*)20);
        for (int a : { 0, 1, 2, 10 }) glEnableVertexAttribArray(a);
    }
    glBindVertexArray(0);
    m.idxType = idx16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;
    m.count = (GLsizei)(idx.size() / (idx16 ? 2 : 4));
    return m;
}}

struct LevelMesh {
    struct Part { Mesh mesh; int tex; unsigned flags; glm::vec3 lo, hi; };   // lo, hi: 레벨 좌표 상자 (화면 밖 건너뛰기)
    std::vector<Part> parts;
    std::vector<GLuint> texs;
    std::vector<GLuint> texN, texE;     // 같은 번호의 노멀·발광 (<텍스처>_n.jpg, _e.jpg 가 있을 때만, 오버워치). 없으면 0
    std::vector<Box> col;
    glm::mat4 quant = glm::mat4(1.0f);  // 작은 형식: 격자 정수 → 레벨 좌표 (원점 + 칸 크기)
    // 그림자 캐시: 움직이지 않는 레벨의 그림자 깊이를 한 번 그려 두고 프레임마다 합친다 (빛 행렬이 바뀌면 다시)
    GLuint cacheFbo = 0, cacheTex = 0;
    glm::mat4 cacheVP = glm::mat4(0.0f);
    double cacheUsed = 0.0;
};

static std::map<std::string, std::unique_ptr<LevelMesh>> levelCache;

// 'CSMZ' 로 감싼 파일(LZMS 압축)이면 풀어서 돌려준다
static std::string readMaybeCompressed(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::string d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || d.compare(0, 4, "CSMZ") != 0) return d;
    uint64_t raw = 0;
    memcpy(&raw, d.data() + 4, 8);
    if (raw > (1ull << 31)) return "";
    std::string out((size_t)raw, '\0');
    DECOMPRESSOR_HANDLE h = nullptr;
    SIZE_T got = 0;
    bool ok = CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h) &&
              Decompress(h, d.data() + 12, d.size() - 12, out.data(), out.size(), &got) && got == raw;
    if (h) CloseDecompressor(h);
    return ok ? out : "";
}

static bool readLevel(const std::string& base, LevelMesh& L) {
    std::istringstream f(readMaybeCompressed(findAsset(base + ".cmesh")), std::ios::binary);
    char magic[4] = {};
    uint32_t nt = 0, n = 0;
    if (!f.read(magic, 4) || !f.read((char*)&nt, 4) || nt > 512) return false;
    bool compact = std::string(magic, 4) == "CSM4";
    if (!compact && std::string(magic, 4) != "CSM3") return false;
    std::string dir = base.substr(0, base.find_last_of('/') + 1);
    // 텍스처(알베도 + 있으면 노멀 _n, 발광 _e)는 작업 스레드 여럿이 나눠 풀고(JPG 디코딩이 로딩의 대부분), GL 업로드만 여기서
    struct Img { std::string path; bool clamp, nearest, optional; std::vector<uint8_t> px; unsigned w = 0, h = 0; bool ok = false; };
    std::vector<Img> imgs;
    for (uint32_t i = 0; i < nt; ++i) {
        uint32_t clamp = 0, len = 0;
        if (!f.read((char*)&clamp, 4) || !f.read((char*)&len, 4) || len > 200) return false;
        std::string name(len, '\0');
        if (!f.read(name.data(), len)) return false;
        std::string stem = dir + name.substr(0, name.find_last_of('.'));
        imgs.push_back({ dir + name, (clamp & 1) != 0, (clamp & 2) != 0, false });     // 1 가장자리 고정, 2 픽셀 그대로
        imgs.push_back({ stem + "_n.jpg", (clamp & 1) != 0, false, true });
        imgs.push_back({ stem + "_e.jpg", (clamp & 1) != 0, false, true });
    }
    {
        std::atomic<size_t> next{ 0 };
        unsigned nth = std::max(2u, std::min(16u, std::thread::hardware_concurrency()));
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < nth; ++t)
            pool.emplace_back([&]() {
                for (size_t k; (k = next++) < imgs.size();) {
                    Img& im = imgs[k];
                    if (im.optional && findAsset(im.path).empty()) continue;
                    im.ok = decodeImageRGBA(im.path, im.px, im.w, im.h);
                }
            });
        for (auto& th : pool) th.join();
    }
    for (uint32_t i = 0; i < nt; ++i) {
        Img* im = &imgs[i * 3];
        if (!im[0].ok) std::cerr << "[level] 텍스처를 읽지 못함: " << im[0].path << "\n";
        L.texs.push_back(im[0].ok ? uploadTexture2D(im[0].px, im[0].w, im[0].h, im[0].clamp, im[0].nearest) : 0);
        L.texN.push_back(im[1].ok ? uploadTexture2D(im[1].px, im[1].w, im[1].h, im[1].clamp, false) : 0);
        L.texE.push_back(im[2].ok ? uploadTexture2D(im[2].px, im[2].w, im[2].h, im[2].clamp, false) : 0);
        for (int k = 0; k < 3; ++k) std::vector<uint8_t>().swap(im[k].px);
    }
    if (compact) {
        float q[4];
        if (!f.read((char*)q, sizeof(q))) return false;
        L.quant = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(q[0], q[1], q[2])), glm::vec3(q[3]));
    }
    if (!f.read((char*)&n, 4) || n > 16384) return false;
    for (uint32_t i = 0; i < n; ++i) {
        int32_t tex = 0;
        uint32_t flags = 0, nv = 0, ni = 0;
        f.read((char*)&tex, 4);
        f.read((char*)&flags, 4);
        f.read((char*)&nv, 4);
        f.read((char*)&ni, 4);
        if (!f || nv > 3000000 || ni > 9000000 || tex >= (int)nt) return false;
        bool idx16 = compact && nv <= 65535;
        std::vector<uint8_t> v((size_t)nv * (compact ? 20 : 28));
        std::vector<uint8_t> idx((size_t)ni * (idx16 ? 2 : 4));
        if (!f.read((char*)v.data(), v.size()) || !f.read((char*)idx.data(), idx.size())) return false;
        for (uint32_t i = 0; i < ni; ++i) {
            uint32_t k = idx16 ? ((const uint16_t*)idx.data())[i] : ((const uint32_t*)idx.data())[i];
            if (k >= nv) return false;
        }
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (uint32_t k = 0; k < nv; ++k) {
            glm::vec3 p;
            if (compact) {
                const uint16_t* q = (const uint16_t*)(v.data() + (size_t)k * 20);
                p = glm::vec3(L.quant * glm::vec4(q[0], q[1], q[2], 1.0f));
            } else memcpy(&p, v.data() + (size_t)k * 28, 12);
            lo = glm::min(lo, p); hi = glm::max(hi, p);
        }
        L.parts.push_back({ uploadPart(v, idx, compact, idx16), tex, flags, lo, hi });
    }
    std::istringstream c(readMaybeCompressed(findAsset(base + "_col.bin")), std::ios::binary);
    uint32_t nb = 0;
    if (!c.read(magic, 4) || std::string(magic, 4) != "CCOL" || !c.read((char*)&nb, 4) || nb > 500000) return false;
    std::vector<float> b((size_t)nb * 6);
    if (!c.read((char*)b.data(), b.size() * sizeof(float))) return false;
    for (uint32_t i = 0; i < nb; ++i) {
        Box bx{ glm::vec3(b[i * 6], b[i * 6 + 1], b[i * 6 + 2]), glm::vec3(b[i * 6 + 3], b[i * 6 + 4], b[i * 6 + 5]), M_DARK, true };
        bx.hidden = true;
        L.col.push_back(bx);
    }
    return !L.parts.empty();
}

LevelMesh* loadLevelMesh(const std::string& dir, const std::string& name) {
    std::string base = dir + name;
    auto it = levelCache.find(base);
    if (it != levelCache.end()) return it->second.get();
    glActiveTexture(GL_TEXTURE0);       // 텍스처를 만들며 묶을 때 다른 패스가 쓰는 유닛을 건드리지 않게
    if (!whiteTex) {
        whiteTex = solidTex(255, 255, 255);
        flatNormalTex = solidTex(128, 128, 255);    // 노멀맵이 없는 부분: 면 법선 그대로
        blackTex = solidTex(0, 0, 0);               // 발광 없음
    }
    auto L = std::make_unique<LevelMesh>();
    LevelMesh* out = nullptr;
    if (readLevel(base, *L)) out = L.get();
    else std::cerr << "[level] " << base << " 을 읽지 못함 (python tools/bake_level_room.py --room NN)\n";
    levelCache[base] = out ? std::move(L) : nullptr;
    return out;
}

// 하늘 돔: 카메라를 감싸는 반지름 SKY_R 구. 깊이를 쓰지도 보지도 않고 방 draw 맨 처음에 그려 늘 맨 뒤
// (그 방에 보이는 상자가 없어야 한다. 상자·적은 모아 두었다가 나중에 그린다). 색은 level_mesh.frag 의 무늬
void drawSkyDome(int pattern) {
    if (shadowPass) return;
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto P = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    const float SKY_R = 300.0f;     // 보이는 거리 360m 안
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(SKY_R)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, pattern });
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void addLevelCollision(const LevelMesh* m) {
    if (m) localBoxes.insert(localBoxes.end(), m->col.begin(), m->col.end());
}

// 레벨 좌표 상자가 화면(sceneVP) 밖인지: 여덟 꼭짓점이 모두 한 절두체 면 바깥이면 밖
static bool partOffscreen(const LevelMesh::Part& p, const glm::mat4& W) {
    glm::mat4 M = sceneVP * W;
    glm::vec4 c[8];
    for (int i = 0; i < 8; ++i)
        c[i] = M * glm::vec4(i & 1 ? p.hi.x : p.lo.x, i & 2 ? p.hi.y : p.lo.y, i & 4 ? p.hi.z : p.lo.z, 1.0f);
    for (int axis = 0; axis < 3; ++axis)
        for (float sgn : { -1.0f, 1.0f }) {
            bool allOut = true;
            for (int i = 0; i < 8 && allOut; ++i) allOut = sgn * c[i][axis] > c[i].w;
            if (allOut) return true;
        }
    return false;
}

void addLevelLights(const std::string& dir, const std::string& name) {
    std::ifstream f(findAsset(dir + name + "_lights.bin"), std::ios::binary);
    char magic[4] = {};
    uint32_t n = 0;
    if (!f.read(magic, 4) || std::string(magic, 4) != "CLIT" || !f.read((char*)&n, 4) || n > 10000) return;
    std::vector<float> d((size_t)n * 7);
    if (!f.read((char*)d.data(), d.size() * sizeof(float))) return;
    for (uint32_t i = 0; i < n; ++i)
        localLights.push_back({ glm::vec3(d[i * 7], d[i * 7 + 1], d[i * 7 + 2]), glm::vec3(d[i * 7 + 3], d[i * 7 + 4], d[i * 7 + 5]), d[i * 7 + 6] });
}

// 그림자 캐시 깊이를 지금 그림자 FBO 에 합친다: 화면 전체 삼각형이 캐시 깊이를 gl_FragDepth 로 쓰고 깊이 검사(LESS)로 가까운 것만 남긴다
static void mergeShadowCache(GLuint tex) {
    static GLuint prog = 0, vao = 0;
    if (!prog) {
        const char* vs = "#version 330 core\nout vec2 uv;\nvoid main(){ vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); uv = p; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n";
        const char* fs = "#version 330 core\nin vec2 uv;\nuniform sampler2D cacheDepth;\nvoid main(){ gl_FragDepth = texture(cacheDepth, uv).r; }\n";
        auto sh = [](GLenum t, const char* src) { GLuint s = glCreateShader(t); glShaderSource(s, 1, &src, nullptr); glCompileShader(s); return s; };
        GLuint a = sh(GL_VERTEX_SHADER, vs), b = sh(GL_FRAGMENT_SHADER, fs);
        prog = glCreateProgram();
        glAttachShader(prog, a);
        glAttachShader(prog, b);
        glLinkProgram(prog);
        glDeleteShader(a);
        glDeleteShader(b);
        glGenVertexArrays(1, &vao);
    }
    GLint oldProg = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &oldProg);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(prog, "cacheDepth"), 0);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(oldProg);
    if (cull) glEnable(GL_CULL_FACE);
}

static std::vector<LevelMesh*> cachedMeshes;     // 그림자 캐시를 가진 레벨 (오래 안 쓴 것은 비운다: 4096^2 깊이 = 64MB)

void drawLevelMesh(const LevelMesh* cm, const glm::mat4& W, float sunWeight, int light) {
    if (!cm) return;
    LevelMesh* m = const_cast<LevelMesh*>(cm);
    const glm::mat4 MW = W * m->quant;
    bool first = true;
    int lastPat = -1;
    GLuint bound[3] = { 0, 0, 0 };
    // 첫 부분만 drawMesh 로 행렬·재질 유니폼을 넣고, 나머지는 무늬(pattern)만 바꿔 바로 그린다 (부분이 수천 개라 매번 넣으면 느리다)
    auto drawPart = [&](const LevelMesh::Part& p, bool all) {
        if (!all) {
            if (p.flags & (F_SMALL | F_MID)) {
                glm::vec3 c = glm::vec3(W * glm::vec4((p.lo + p.hi) * 0.5f, 1.0f));
                float d = glm::length(c - eyePosition()) - glm::length(p.hi - p.lo) * 0.5f;     // 부분 상자까지 대략의 거리
                if (d > ((p.flags & F_SMALL) ? SMALL_FAR : MID_FAR)) return;
            }
            if (partOffscreen(p, W)) return;      // 화면 밖 (상자는 레벨 좌표)
        }
        int pat = (p.flags & F_WATER) ? 10 : (p.flags & F_BLEND) ? 11 : (p.flags & F_SHADE) ? 12 : (p.flags & F_ALPHA) ? 9 : 8;
        if (!shadowPass) {
            GLuint t[3] = { p.tex >= 0 && m->texs[p.tex] ? m->texs[p.tex] : whiteTex,          // 유닛 4 modelColor
                            p.tex >= 0 && m->texE[p.tex] ? m->texE[p.tex] : blackTex,          // 유닛 5 modelOrm 자리에 발광
                            p.tex >= 0 && m->texN[p.tex] ? m->texN[p.tex] : flatNormalTex };   // 유닛 6 modelNormal: 노멀맵
            for (int k = 0; k < 3; ++k)
                if (t[k] != bound[k]) {
                    glActiveTexture(GL_TEXTURE4 + k);
                    glBindTexture(GL_TEXTURE_2D, t[k]);
                    bound[k] = t[k];
                }
            glActiveTexture(GL_TEXTURE0);
        }
        if (p.flags & F_DECAL) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.0f, -4.0f);
        }
        if (first) {
            // 색 r = 해 비중, g = 조명 방식 (0 원작 정점 음영, 1 오버워치 밤, 2 오버워치 저녁. level_mesh.frag)
            drawMesh(p.mesh, MW, Material{ glm::vec3(sunWeight, (float)light, 1.0f), 0.08f, 12.0f, 0.0f, pat });
            first = false;
            lastPat = pat;
        } else {
            if (!shadowPass && pat != lastPat) {
                glUniform1i(sl.pattern, pat);
                lastPat = pat;
            }
            glBindVertexArray(p.mesh.vao);
            glDrawElements(GL_TRIANGLES, p.mesh.count, p.mesh.idxType, nullptr);
            ++statDrawCalls;
            statTriangles += p.mesh.count / 3;
        }
        if (p.flags & F_DECAL) glDisable(GL_POLYGON_OFFSET_FILL);
    };
    if (shadowPass) {
        // 움직이지 않는 레벨의 그림자는 한 번만 그려 둔다: 빛 행렬(방이 돌면 바뀐다)이 같으면 캐시를 합치기만 한다
        glm::mat4 vp = shadowLightVP * MW;
        m->cacheUsed = glfwGetTime();
        if (!m->cacheTex || vp != m->cacheVP) {
            for (LevelMesh* o : cachedMeshes)       // 1초 넘게 안 쓴 다른 레벨의 캐시는 비운다
                if (o != m && o->cacheTex && m->cacheUsed - o->cacheUsed > 1.0) {
                    glDeleteFramebuffers(1, &o->cacheFbo);
                    glDeleteTextures(1, &o->cacheTex);
                    o->cacheFbo = o->cacheTex = 0;
                }
            GLint prev = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev);
            if (!m->cacheTex) {
                glActiveTexture(GL_TEXTURE0);
                glGenTextures(1, &m->cacheTex);
                glBindTexture(GL_TEXTURE_2D, m->cacheTex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_SIZE, SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glGenFramebuffers(1, &m->cacheFbo);
                glBindFramebuffer(GL_FRAMEBUFFER, m->cacheFbo);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m->cacheTex, 0);
                glDrawBuffer(GL_NONE);
                glReadBuffer(GL_NONE);
                if (std::find(cachedMeshes.begin(), cachedMeshes.end(), m) == cachedMeshes.end()) cachedMeshes.push_back(m);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, m->cacheFbo);
            glClear(GL_DEPTH_BUFFER_BIT);
            for (int pass = 0; pass < 2; ++pass)      // 캐시에는 잎(알파)·작은 조각을 뺀 전부 (멀어도)
                for (const auto& p : m->parts) {
                    if ((p.flags & (SEE_THROUGH | F_ALPHA | F_SMALL)) || ((p.flags & F_DECAL) != 0) != (pass == 1)) continue;
                    if (std::max({ p.hi.x - p.lo.x, p.hi.y - p.lo.y, p.hi.z - p.lo.z }) < 1.5f) continue;
                    drawPart(p, true);
                }
            glBindFramebuffer(GL_FRAMEBUFFER, prev);
            glBindVertexArray(0);
            m->cacheVP = vp;
        }
        mergeShadowCache(m->cacheTex);
        return;
    }
    for (int pass = 0; pass < 2; ++pass)        // 불투명 → 데칼 (데칼은 밑면이 깊이를 쓴 뒤에)
        for (const auto& p : m->parts) {
            if ((p.flags & SEE_THROUGH) || ((p.flags & F_DECAL) != 0) != (pass == 1)) continue;
            drawPart(p, false);
        }
    glBindVertexArray(0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);   // 외곽선용 법선 버퍼는 건드리지 않는다
    for (const auto& p : m->parts)
        if (p.flags & SEE_THROUGH) drawPart(p, false);
    glBindVertexArray(0);
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
