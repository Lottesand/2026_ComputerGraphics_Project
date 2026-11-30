// 16번 칸: 마리오 64 성 마당. 원작 레벨(성 마당)을 실제 크기(1 = 1m, 164 x 162m) 그대로 하늘에 뜬 섬으로 옮겼다.
//   그림: tools/bake_sm64_room.py 가 OBJ 를 재질별 부분 메쉬(castle.cmesh) + N64 텍스처(castle_tNN.png)로 굽는다.
//         색 = 텍스처 x 원작 정점 음영 그대로, 해·그림자는 살짝 (rooms/room_16.frag, 무늬 8 불투명 / 9 잎·깃발 알파 / 10 반투명 물)
//         후처리는 STYLE_FLAT: 외곽선·블룸·톤 보정·비네트 없음
//   충돌: 위에서 내려다본 높이맵을 같은 높이끼리 합친 보이지 않는 상자(castle_col.bin, 약 6500개) + 나무 줄기 기둥
//   바닥 없음(열린 방): 섬 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다. 섬 아래는 깎인 바위가 받친다.
//   방 가운데(전투) = 성 앞 길과 해자·잔디밭. 성 본체는 -z 쪽, 원작 배치 그대로.
#include "../cube.h"

namespace r16 {

struct Part { Mesh mesh; int tex; unsigned flags; };
const unsigned F_CLAMP = 1, F_ALPHA = 2, F_WATER = 4;
const char* DIR = "assets/rooms/16/";

std::vector<Part> parts;
std::vector<GLuint> texs;
std::vector<Box> colBoxes;
GLuint whiteTex = 0;
Mesh rockMesh;
bool loaded = false, failed = false;

std::string findAsset(const std::string& p) {
    for (const char* base : { "", "Cube/" })
        if (std::ifstream(std::string(base) + p, std::ios::binary).is_open()) return std::string(base) + p;
    return "";
}

// 정점 11개 float (위치3 법선3 정점색3 UV2) → VAO (속성 0, 1, 2, 10)
Mesh uploadPart(const std::vector<float>& d) {
    Mesh m{};
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, d.size() * sizeof(float), d.data(), GL_STATIC_DRAW);
    const GLsizei st = 11 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)(3 * sizeof(float)));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, st, (void*)(6 * sizeof(float)));
    glVertexAttribPointer(10, 2, GL_FLOAT, GL_FALSE, st, (void*)(9 * sizeof(float)));
    for (int a : { 0, 1, 2, 10 }) glEnableVertexAttribArray(a);
    glBindVertexArray(0);
    m.count = (GLsizei)(d.size() / 11);
    return m;
}

// 섬 밑 바위: 위가 열린 깎인 깔때기 (고리를 쌓고 꼭짓점을 흔든다). 정점: 위치, 면 법선, 부드러운 법선
Mesh buildRock() {
    struct Ring { float y, r; };
    const Ring rings[] = { { 36.0f, 96.0f }, { 28.0f, 88.0f }, { 22.0f, 66.0f }, { 18.0f, 38.0f }, { 15.5f, 12.0f } };
    const int R = 5, S = 14;
    std::mt19937 rr(1616u);
    std::uniform_real_distribution<float> j(-1.0f, 1.0f);
    glm::vec3 P[R][S];
    for (int i = 0; i < R; ++i)
        for (int s = 0; s < S; ++s) {
            float a = 2.0f * PI * (s + 0.5f * (i % 2)) / S + j(rr) * 0.08f, k = 1.0f + j(rr) * (i == 0 ? 0.02f : 0.12f);
            P[i][s] = glm::vec3(cosf(a) * rings[i].r * k, rings[i].y + j(rr) * (i == 0 ? 0.5f : 2.0f), sinf(a) * rings[i].r * k);
        }
    std::vector<float> d;
    auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        glm::vec3 n = glm::cross(b - a, c - a);
        if (glm::length(n) < 1e-6f) return;
        n = glm::normalize(n);
        if (glm::dot(n, (a + b + c) / 3.0f - glm::vec3(0, 25, 0)) < 0.0f) n = -n;     // 바깥(아래·옆)을 보게
        for (glm::vec3 p : { a, b, c }) {
            glm::vec3 sn = glm::normalize(p - glm::vec3(0, 30, 0));
            d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, sn.x, sn.y, sn.z });
        }
    };
    for (int i = 0; i + 1 < R; ++i)
        for (int s = 0; s < S; ++s) {
            int t = (s + 1) % S;
            tri(P[i][s], P[i + 1][s], P[i + 1][t]);
            tri(P[i][s], P[i + 1][t], P[i][t]);
        }
    glm::vec3 tip(0.0f, 14.6f, 0.0f);
    for (int s = 0; s < S; ++s) tri(P[R - 1][s], tip, P[R - 1][(s + 1) % S]);
    return uploadMesh(d);
}

// 처음 들어올 때 한 번 읽어 두고 계속 쓴다 (작다: 정점 3400, 텍스처 28장)
void load() {
    loaded = true;
    std::ifstream f(findAsset(std::string(DIR) + "castle.cmesh"), std::ios::binary);
    char magic[4] = {};
    uint32_t n = 0;
    if (!f.read(magic, 4) || std::string(magic, 4) != "CSM1" || !f.read((char*)&n, 4) || n > 256) { failed = true; }
    int maxTex = -1;
    for (uint32_t i = 0; i < n && !failed; ++i) {
        int32_t tex = 0;
        uint32_t flags = 0, nv = 0;
        f.read((char*)&tex, 4);
        f.read((char*)&flags, 4);
        f.read((char*)&nv, 4);
        if (!f || nv > 500000) { failed = true; break; }
        std::vector<float> d((size_t)nv * 11);
        f.read((char*)d.data(), d.size() * sizeof(float));
        if (!f) { failed = true; break; }
        parts.push_back({ uploadPart(d), tex, flags });
        maxTex = std::max(maxTex, (int)tex);
    }
    texs.assign(maxTex + 1, 0);
    for (const auto& p : parts) {
        if (p.tex < 0 || texs[p.tex]) continue;
        char name[64];
        snprintf(name, sizeof(name), "%scastle_t%02d.png", DIR, p.tex);
        texs[p.tex] = loadTexture2D(name, (p.flags & F_CLAMP) != 0);
    }
    std::vector<uint8_t> white(4, 255);
    glGenTextures(1, &whiteTex);
    glBindTexture(GL_TEXTURE_2D, whiteTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    std::ifstream c(findAsset(std::string(DIR) + "castle_col.bin"), std::ios::binary);
    uint32_t nb = 0;
    if (c.read(magic, 4) && std::string(magic, 4) == "CCOL" && c.read((char*)&nb, 4) && nb < 100000) {
        std::vector<float> b((size_t)nb * 6);
        if (c.read((char*)b.data(), b.size() * sizeof(float)))
            for (uint32_t i = 0; i < nb; ++i) {
                Box bx{ glm::vec3(b[i * 6], b[i * 6 + 1], b[i * 6 + 2]), glm::vec3(b[i * 6 + 3], b[i * 6 + 4], b[i * 6 + 5]), M_DARK, true };
                bx.hidden = true;
                colBoxes.push_back(bx);
            }
    }
    rockMesh = buildRock();
    if (failed || colBoxes.empty()) std::cerr << "[room16] 성 마당 파일을 읽지 못함 (python tools/bake_sm64_room.py)\n";
}

void build() {
    if (!loaded) load();
    roomOpen = true;        // 바닥도 없는 열린 방: 사방이 하늘
    localBoxes.insert(localBoxes.end(), colBoxes.begin(), colBoxes.end());
    // 해가 쨍한 바깥이라 조명은 성 문 앞 횃불 느낌 둘만
    localLights.push_back({ glm::vec3(-6.0f, 47.0f, -14.0f), glm::vec3(1.0f, 0.75f, 0.45f) * 1.6f, 14.0f });
    localLights.push_back({ glm::vec3(6.0f, 47.0f, -14.0f), glm::vec3(1.0f, 0.75f, 0.45f) * 1.6f, 14.0f });
}

void draw() {
    if (failed) return;
    glm::mat4 W = roomToWorld();
    Material rock{ glm::vec3(0.50f, 0.36f, 0.24f), 0.05f, 8.0f, 0.0f, PAT_PLAIN };
    drawMesh(rockMesh, W, rock);
    auto drawPart = [&](const Part& p) {
        if (!shadowPass) {
            glActiveTexture(GL_TEXTURE4);       // scene_lib.glsl 의 modelColor
            glBindTexture(GL_TEXTURE_2D, p.tex >= 0 && texs[p.tex] ? texs[p.tex] : whiteTex);
            glActiveTexture(GL_TEXTURE0);
        }
        int pat = (p.flags & F_WATER) ? 10 : ((p.flags & F_ALPHA) ? 9 : 8);
        drawMesh(p.mesh, W, Material{ glm::vec3(1.0f), 0.08f, 12.0f, 0.0f, pat });
    };
    for (const auto& p : parts)
        if (!(p.flags & F_WATER) && !(shadowPass && (p.flags & F_ALPHA))) drawPart(p);     // 잎·깃발은 그림자 없음
    if (shadowPass) return;
    // 해자 물: 원작처럼 반투명 (바닥이 비친다). 깊이는 안 쓰고, 외곽선용 법선 버퍼도 건드리지 않는다
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    for (const auto& p : parts)
        if (p.flags & F_WATER) drawPart(p);
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

}  // namespace r16

REGISTER_ROOM(RoomDef{ 16, "PEACH CASTLE", "rooms/room_16.frag", r16::build, nullptr, r16::draw, STYLE_FLAT });   // 후처리 없이 원작 화면 그대로
