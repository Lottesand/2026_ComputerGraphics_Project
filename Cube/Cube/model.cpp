// 외부 모델: tools/bake_model.py 가 GLB 에서 만든 <이름>.mesh 와 텍스처 3장(<이름>_color.jpg, _orm.jpg, _normal.png)을 읽는다
// 방을 옮길 때마다 새 방이 쓰지 않는 모델은 내린다 (pinned 는 계속 둔다)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "cube.h"
#undef APIENTRY     // GLEW 가 정의한 것과 겹친다
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <map>
#include <memory>
#include <future>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

std::vector<ModelInst> localModels;
static std::map<std::string, std::unique_ptr<Model>> cache;
static int buildGen = 0;
static const int MODEL_UNIT = 4;     // 텍스처 유닛 4, 5, 6 (scene_lib.glsl 의 modelColor, modelOrm, modelNormal)

static std::string findFile(const std::string& path) {
    for (const char* base : { "", "Cube/" }) {
        std::string p = std::string(base) + path;
        if (std::ifstream(p, std::ios::binary).is_open()) return p;
    }
    return "";
}

// JPEG/PNG → RGBA8 (Windows 내장 WIC. 첫 줄이 이미지의 맨 위 = glTF UV 기준 그대로)
static bool loadImage(const std::string& path, std::vector<uint8_t>& px, UINT& w, UINT& h) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);     // 이미 초기화돼 있어도 된다
    IWICImagingFactory* fac = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    std::wstring wp(path.begin(), path.end());      // 에셋 경로는 ASCII 만 쓴다 (ROOMS.md)
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateDecoderFromFilename(wp.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
              SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(fac->CreateFormatConverter(&conv)) &&
              SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
              SUCCEEDED(conv->GetSize(&w, &h));
    if (ok) {
        px.resize((size_t)w * h * 4);
        ok = SUCCEEDED(conv->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data()));
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}

// 이미지 → RGBA8 픽셀만 (GL 을 안 쓰므로 작업 스레드에서 불러도 된다. 레벨 메쉬가 텍스처 수백 장을 나눠 푼다)
bool decodeImageRGBA(const std::string& path, std::vector<uint8_t>& px, unsigned& w, unsigned& h) {
    std::string p = findFile(path);
    UINT W = 0, H = 0;
    if (p.empty() || !loadImage(p, px, W, H)) return false;
    w = W;
    h = H;
    return true;
}

static void uploadRGBA(const uint8_t* px, unsigned w, unsigned h, GLuint& tex) {
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (GLEW_EXT_texture_filter_anisotropic) {
        float maxAniso = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.0f, maxAniso));
    }
}

static bool loadTexture(const std::string& path, GLuint& tex) {
    std::vector<uint8_t> px;
    unsigned w = 0, h = 0;
    if (!decodeImageRGBA(path, px, w, h)) return false;
    uploadRGBA(px.data(), w, h, tex);
    return true;
}

static void texParams2D(bool clamp, bool nearest);

// 미리 푼 픽셀로 텍스처 (모델 텍스처 비동기 디코딩용)
static bool uploadTexture(const std::vector<uint8_t>& px, UINT w, UINT h, GLuint& tex) {
    if (px.empty()) return false;
    uploadRGBA(px.data(), w, h, tex);
    return true;
}

struct DecodedImage { std::vector<uint8_t> px; UINT w = 0, h = 0; bool ok = false; };
static const char* TEX_SUFFIX[3] = { "_color.jpg", "_orm.jpg", "_normal.png" };
static std::future<DecodedImage> decodeAsync(const std::string& path) {
    return std::async(std::launch::async, [p = findFile(path)] {
        DecodedImage im;
        im.ok = !p.empty() && loadImage(p, im.px, im.w, im.h);
        return im;
    });
}


// 방에서 쓰는 낱장 텍스처 (레벨 메쉬 등). clamp 면 가장자리 고정, 아니면 반복. nearest 면 픽셀 그대로(마크 16px). 실패하면 0
GLuint loadTexture2D(const std::string& path, bool clamp, bool nearest) {
    GLuint t = 0;
    if (!loadTexture(path, t)) { std::cerr << "[model] 텍스처를 읽지 못함: " << path << "\n"; return 0; }
    texParams2D(clamp, nearest);
    return t;
}

// 미리 푼 픽셀로 같은 텍스처를 만든다 (decodeImageRGBA 결과)
GLuint uploadTexture2D(const std::vector<uint8_t>& px, unsigned w, unsigned h, bool clamp, bool nearest) {
    if (px.empty()) return 0;
    GLuint t = 0;
    uploadRGBA(px.data(), w, h, t);
    texParams2D(clamp, nearest);
    return t;
}

static void texParams2D(bool clamp, bool nearest) {
    GLint wrap = clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (nearest) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    }
}

// .mesh: 'CUBM', 정점 수, 인덱스 수, 정점(위치3 법선3 UV2), 인덱스(u32)
static bool loadMesh(const std::string& path, Model& m) {
    std::string p = findFile(path);
    std::ifstream f(p, std::ios::binary);
    char magic[4] = {};
    uint32_t nv = 0, ni = 0;
    if (p.empty() || !f.read(magic, 4) || std::string(magic, 4) != "CUBM") return false;
    f.read((char*)&nv, 4);
    f.read((char*)&ni, 4);
    if (!f || nv == 0 || nv > 2000000 || ni == 0 || ni > 12000000) return false;
    std::vector<float> v((size_t)nv * 8);
    std::vector<uint32_t> idx(ni);
    f.read((char*)v.data(), v.size() * sizeof(float));
    f.read((char*)idx.data(), idx.size() * sizeof(uint32_t));
    if (!f) return false;
    // 인덱스 그대로 그린다: 공유 정점은 정점 셰이더를 한 번만 돈다 (풀어 담으면 삼각형마다 3번)
    m.bmin = glm::vec3(1e9f);
    m.bmax = glm::vec3(-1e9f);
    for (uint32_t i : idx) {
        if (i >= nv) return false;
        const float* q = &v[(size_t)i * 8];
        m.bmin = glm::min(m.bmin, glm::vec3(q[0], q[1], q[2]));
        m.bmax = glm::max(m.bmax, glm::vec3(q[0], q[1], q[2]));
    }
    glGenVertexArrays(1, &m.mesh.vao);
    glGenBuffers(1, &m.mesh.vbo);
    glGenBuffers(1, &m.mesh.ebo);
    glBindVertexArray(m.mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    for (int a : { 0, 1, 10 }) glEnableVertexAttribArray(a);
    glBindVertexArray(0);
    m.mesh.count = (GLsizei)ni;
    return true;
}

static void freeModel(Model& m) {
    if (m.mesh.vbo) glDeleteBuffers(1, &m.mesh.vbo);
    if (m.mesh.ebo) glDeleteBuffers(1, &m.mesh.ebo);
    if (m.mesh.vao) glDeleteVertexArrays(1, &m.mesh.vao);
    glDeleteTextures(3, m.tex);
}

Model* loadModel(const std::string& dir, const std::string& name, bool pinned) {
    std::string key = dir + name;
    auto it = cache.find(key);
    if (it != cache.end()) {
        it->second->gen = buildGen;
        it->second->pinned |= pinned;
        return it->second->ok ? it->second.get() : nullptr;
    }
    auto m = std::make_unique<Model>();
    m->gen = buildGen;
    m->pinned = pinned;
    m->ok = loadMesh(key + ".mesh", *m);
    if (m->ok) {
        // 텍스처 3장: 느린 디코딩은 동시에 (스레드마다 WIC), GL 업로드는 이 스레드에서
        std::future<DecodedImage> job[3];
        for (int i = 0; i < 3; ++i) job[i] = decodeAsync(key + TEX_SUFFIX[i]);
        for (int i = 0; i < 3; ++i) {
            DecodedImage im = job[i].get();
            m->ok = m->ok && im.ok && uploadTexture(im.px, im.w, im.h, m->tex[i]);
        }
    }
    if (!m->ok) std::cerr << "[model] 읽지 못함: " << key << " (.mesh / _color.jpg / _orm.jpg / _normal.png)\n";
    Model* out = m->ok ? m.get() : nullptr;
    cache[key] = std::move(m);
    return out;
}

// 방 build 맨 앞에서 쓸 모델을 한꺼번에: 모든 텍스처를 동시에 디코딩한 뒤 하나씩 올린다 (이후 loadModel 은 캐시에서 바로)
void preloadModels(const std::string& dir, const std::vector<std::string>& names) {
    struct Job { std::string key; std::future<DecodedImage> img[3]; };
    std::vector<Job> jobs;
    for (const std::string& n : names) {
        std::string key = dir + n;
        if (cache.count(key)) continue;
        jobs.push_back({ key });
        for (int i = 0; i < 3; ++i) jobs.back().img[i] = decodeAsync(key + TEX_SUFFIX[i]);
    }
    for (Job& j : jobs) {
        auto m = std::make_unique<Model>();
        m->gen = buildGen;
        m->ok = loadMesh(j.key + ".mesh", *m);
        for (int i = 0; i < 3; ++i) {
            DecodedImage im = j.img[i].get();
            m->ok = m->ok && im.ok && uploadTexture(im.px, im.w, im.h, m->tex[i]);
        }
        if (!m->ok) std::cerr << "[model] 읽지 못함: " << j.key << " (.mesh / _color.jpg / _orm.jpg / _normal.png)\n";
        cache[j.key] = std::move(m);
    }
}

void beginModelBuild() { ++buildGen; localModels.clear(); clearRoomBatches(); }

void endModelBuild() {
    for (auto it = cache.begin(); it != cache.end();) {
        if (!it->second->pinned && it->second->gen != buildGen) {
            freeModel(*it->second);
            it = cache.erase(it);
        } else {
            ++it;
        }
    }
}

Material modelMaterial(glm::vec3 tint) { return Material{ tint, 0.9f, 64.0f, 0.0f, PAT_MODEL }; }

void drawModel(const Model* m, const glm::mat4& M, const Material& mat) {
    if (!m) return;
    if (!shadowPass) {
        for (int i = 0; i < 3; ++i) {
            glActiveTexture(GL_TEXTURE0 + MODEL_UNIT + i);
            glBindTexture(GL_TEXTURE_2D, m->tex[i]);
        }
        glActiveTexture(GL_TEXTURE0);
    }
    drawMesh(m->mesh, M, mat);
}

// 방에 모델을 놓는다 (방 좌표계). collide 면 돌린 모델을 감싸는 축 정렬 상자를 보이지 않는 충돌 상자로 넣는다
void addModel(Model* m, const glm::mat4& local, const Material& mat, bool collide) {
    if (!m) return;
    localModels.push_back({ m, local, mat });
    if (!collide) return;
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (int c = 0; c < 8; ++c) {
        glm::vec3 p((c & 1) ? m->bmax.x : m->bmin.x, (c & 2) ? m->bmax.y : m->bmin.y, (c & 4) ? m->bmax.z : m->bmin.z);
        p = glm::vec3(local * glm::vec4(p, 1.0f));
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    Box b{ (lo + hi) * 0.5f, hi - lo, M_DARK, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

void drawRoomModels() {
    glm::mat4 W = roomToWorld();
    for (const auto& mi : localModels) {
        if (shadowPass && mi.mat.emissive > 0.0f) continue;     // 발광 재질은 그림자를 만들지 않는다 (상자·부품과 같은 규칙)
        drawModel(mi.model, W * mi.local, mi.mat);
    }
}

// 장면 셰이더의 모델 텍스처 샘플러를 유닛 4~6 에 묶는다 (프로그램마다 한 번)
void setModelSamplers(GLuint prog) {
    const char* names[3] = { "modelColor", "modelOrm", "modelNormal" };
    for (int i = 0; i < 3; ++i) glUniform1i(glGetUniformLocation(prog, names[i]), MODEL_UNIT + i);
}
