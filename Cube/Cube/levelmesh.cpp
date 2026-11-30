// 통째로 가져온 레벨 메쉬 (마리오 64 성, 칼바람 나락 등): tools/bake_level_room.py 가 구운 <이름>.cmesh, 텍스처, <이름>_col.bin 을 읽는다.
//   그리기: 재질별 부분 메쉬 (인덱스, 정점 28바이트). 색 = 텍스처 x 원작 정점 음영 (rooms/level_mesh.frag, 무늬 8~12. 그 셰이더를 쓰는 방에서만)
//     순서: 불투명 → 데칼(같은 면 위에 겹친 무늬, 깊이를 살짝 당김) → 비치는 것(물·반투명·그림자 판, 섞기, 깊이 안 씀)
//   충돌: 보이지 않는 상자 (바닥 판 + 벽 칸). 방 build 에서 addLevelCollision
//   한 번 읽으면 프로그램이 끝날 때까지 둔다 (방을 다시 들어와도 다시 읽지 않는다)
#include "cube.h"
#include <map>
#include <memory>

namespace {
const unsigned F_ALPHA = 2, F_WATER = 4, F_BLEND = 8, F_DECAL = 16, F_SHADE = 32;
const unsigned SEE_THROUGH = F_WATER | F_BLEND | F_SHADE;
GLuint whiteTex = 0;

std::string findAsset(const std::string& p) {
    for (const char* base : { "", "Cube/" })
        if (std::ifstream(std::string(base) + p, std::ios::binary).is_open()) return std::string(base) + p;
    return "";
}

// 정점 28바이트 (위치 f32x3, 법선 i8x4, 정점색 u8x4, UV f32x2) + 인덱스(u32) → VAO (속성 0, 1, 2, 10)
Mesh uploadPart(const std::vector<uint8_t>& v, const std::vector<uint32_t>& idx) {
    Mesh m{};
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glGenBuffers(1, &m.ebo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size(), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);
    const GLsizei st = 28;
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
    glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, st, (void*)12);
    glVertexAttribPointer(2, 3, GL_UNSIGNED_BYTE, GL_TRUE, st, (void*)16);
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, st, (void*)20);
    for (int a : { 0, 1, 2, 10 }) glEnableVertexAttribArray(a);
    glBindVertexArray(0);
    m.count = (GLsizei)idx.size();
    return m;
}}

struct LevelMesh {
    struct Part { Mesh mesh; int tex; unsigned flags; };
    std::vector<Part> parts;
    std::vector<GLuint> texs;
    std::vector<Box> col;
};

static std::map<std::string, std::unique_ptr<LevelMesh>> levelCache;

static bool readLevel(const std::string& base, LevelMesh& L) {
    std::ifstream f(findAsset(base + ".cmesh"), std::ios::binary);
    char magic[4] = {};
    uint32_t nt = 0, n = 0;
    if (!f.read(magic, 4) || std::string(magic, 4) != "CSM3" || !f.read((char*)&nt, 4) || nt > 512) return false;
    std::string dir = base.substr(0, base.find_last_of('/') + 1);
    for (uint32_t i = 0; i < nt; ++i) {
        uint32_t clamp = 0, len = 0;
        if (!f.read((char*)&clamp, 4) || !f.read((char*)&len, 4) || len > 200) return false;
        std::string name(len, '\0');
        if (!f.read(name.data(), len)) return false;
        L.texs.push_back(loadTexture2D(dir + name, (clamp & 1) != 0, (clamp & 2) != 0));   // 1 가장자리 고정, 2 픽셀 그대로
    }
    if (!f.read((char*)&n, 4) || n > 1024) return false;
    for (uint32_t i = 0; i < n; ++i) {
        int32_t tex = 0;
        uint32_t flags = 0, nv = 0, ni = 0;
        f.read((char*)&tex, 4);
        f.read((char*)&flags, 4);
        f.read((char*)&nv, 4);
        f.read((char*)&ni, 4);
        if (!f || nv > 3000000 || ni > 9000000 || tex >= (int)nt) return false;
        std::vector<uint8_t> v((size_t)nv * 28);
        std::vector<uint32_t> idx(ni);
        if (!f.read((char*)v.data(), v.size()) || !f.read((char*)idx.data(), idx.size() * sizeof(uint32_t))) return false;
        for (uint32_t k : idx) if (k >= nv) return false;
        L.parts.push_back({ uploadPart(v, idx), tex, flags });
    }
    std::ifstream c(findAsset(base + "_col.bin"), std::ios::binary);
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
    if (!whiteTex) {
        const uint8_t white[4] = { 255, 255, 255, 255 };
        glGenTextures(1, &whiteTex);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glActiveTexture(GL_TEXTURE0);       // 텍스처를 만들며 묶을 때 다른 패스가 쓰는 유닛을 건드리지 않게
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

void drawLevelMesh(const LevelMesh* m, const glm::mat4& W, float sunWeight) {
    if (!m) return;
    auto drawPart = [&](const LevelMesh::Part& p) {
        if (!shadowPass) {
            glActiveTexture(GL_TEXTURE4);       // scene_lib.glsl 의 modelColor
            glBindTexture(GL_TEXTURE_2D, p.tex >= 0 && m->texs[p.tex] ? m->texs[p.tex] : whiteTex);
            glActiveTexture(GL_TEXTURE0);
        }
        int pat = (p.flags & F_WATER) ? 10 : (p.flags & F_BLEND) ? 11 : (p.flags & F_SHADE) ? 12 : (p.flags & F_ALPHA) ? 9 : 8;
        if (p.flags & F_DECAL) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.0f, -4.0f);
        }
        // 색 r = 해 비중 (level_mesh.frag)
        drawMesh(p.mesh, W, Material{ glm::vec3(sunWeight, 1.0f, 1.0f), 0.08f, 12.0f, 0.0f, pat });
        if (p.flags & F_DECAL) glDisable(GL_POLYGON_OFFSET_FILL);
    };
    for (int pass = 0; pass < 2; ++pass)        // 불투명 → 데칼 (데칼은 밑면이 깊이를 쓴 뒤에)
        for (const auto& p : m->parts) {
            if ((p.flags & SEE_THROUGH) || ((p.flags & F_DECAL) != 0) != (pass == 1)) continue;
            if (shadowPass && (p.flags & F_ALPHA)) continue;     // 잎·깃발은 그림자 없음
            drawPart(p);
        }
    if (shadowPass) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);   // 외곽선용 법선 버퍼는 건드리지 않는다
    for (const auto& p : m->parts)
        if (p.flags & SEE_THROUGH) drawPart(p);
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
