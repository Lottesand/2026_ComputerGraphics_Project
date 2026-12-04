// 방 모듈: rooms/room_NN.cpp 가 REGISTER_ROOM 으로 스스로 등록한다 (중앙 목록 없음 → 방끼리 머지 충돌 없음)
// 방마다 장면 셰이더를 따로 둘 수 있고, 방에 들어갈 때 그 프로그램으로 바꾼다
#include "cube.h"
#include <map>

static std::map<int, RoomDef>& registry() {
    static std::map<int, RoomDef> r;    // 정적 초기화 순서와 상관없이 처음 쓸 때 만든다
    return r;
}

bool registerRoom(const RoomDef& d) {
    if (registry().count(d.cell)) std::cerr << "[room] 같은 칸을 두 방이 등록함: " << d.cell << "\n";
    registry()[d.cell] = d;
    return true;
}

const RoomDef* findRoom(int cell) {
    auto it = registry().find(cell);
    return it == registry().end() ? nullptr : &it->second;
}

// 방의 외벽 6면. 면마다 고유색을 섞어 어느 면이 어디인지 보이게 한다 (큐브 화면의 색과 같다)
//   open: 바닥(방 좌표 -y) 한 면만 만든다. 나머지 다섯 면은 하늘 (roomOpen → 경계에서 반대쪽으로 이어진다)
void addRoomShell(glm::vec3 wall, glm::vec3 floor, bool open) {
    if (open) roomOpen = true;
    for (int f = 0; f < 6; ++f) {
        if (open && f != 3) continue;
        glm::vec3 d = FACE_DIRS[f], ad = glm::abs(d);
        Material m{ glm::mix(f == 3 ? floor : wall, FACE_COLORS[f], f == 3 ? 0.18f : 0.42f), 0.2f, 24.0f, 0.0f, PAT_TILE,
                    f == 3 ? TEX_TILE : TEX_PANEL, f == 3 ? 6.0f : 12.0f };
        Box shell{ ROOM_C + d * (ROOM_HALF + 0.5f), ad + (glm::vec3(1.0f) - ad) * (ROOM_HALF * 2.0f + 2.0f), m, true };
        shell.shellDir = d;
        localBoxes.push_back(shell);
    }
}

// ---------------- 방별 장면 셰이더 ----------------
GLuint defaultSceneProg = 0;
static std::map<std::string, GLuint> progCache;

// 지금 sceneProg 의 uniform 위치를 읽는다. 프로그램을 바꿀 때마다 다시 부른다
void loadSceneLocs() {
    GLuint p = sceneProg;
    sl.model = U(p, "model"); sl.view = U(p, "view"); sl.proj = U(p, "proj"); sl.lightVP = U(p, "lightVP");
    sl.normalMat = U(p, "normalMat"); sl.objColor = U(p, "objColor"); sl.Ks = U(p, "Ks"); sl.shininess = U(p, "shininess");
    sl.emissive = U(p, "emissive"); sl.pattern = U(p, "pattern"); sl.sunDir = U(p, "sunDir"); sl.sunColor = U(p, "sunColor");
    sl.skyAmb = U(p, "skyAmb"); sl.groundAmb = U(p, "groundAmb"); sl.viewPos = U(p, "viewPos"); sl.fogColor = U(p, "fogColor");
    sl.fogDensity = U(p, "fogDensity"); sl.farPlane = U(p, "farPlane"); sl.shadowMap = U(p, "shadowMap");
    sl.pointPos = U(p, "pointPos"); sl.pointColor = U(p, "pointColor"); sl.pointPower = U(p, "pointPower"); sl.alpha = U(p, "alpha");
    sl.objScale = U(p, "objScale"); sl.texLayer = U(p, "texLayer"); sl.texScale = U(p, "texScale"); sl.albedoTex = U(p, "albedoTex");
    sl.numLights = U(p, "numLights"); sl.lightPos = U(p, "lightPos"); sl.lightCol = U(p, "lightCol"); sl.lightRange = U(p, "lightRange");
    sl.style = U(p, "style");
    sceneInstancedLoc = U(p, "instanced");
    glUseProgram(p);
    setModelSamplers(p);
    glUseProgram(0);
}

// 방에 들어갈 때: 방 셰이더가 있으면 (처음 한 번 컴파일해 두고) 그것으로, 없거나 컴파일에 실패하면 기본 셰이더로
void useRoomProgram(int cell) {
    GLuint p = defaultSceneProg;
    const RoomDef* d = findRoom(cell);
    if (d && d->frag) {
        auto it = progCache.find(d->frag);
        if (it == progCache.end()) {
            GLuint np = makeProgram("scene_vertex.glsl", d->frag);
            if (!np) std::cerr << "[room] " << d->frag << " 컴파일 실패 → 기본 셰이더로 그립니다\n";
            it = progCache.emplace(d->frag, np).first;
        }
        if (it->second) p = it->second;
    }
    if (p == sceneProg) return;
    sceneProg = p;
    loadSceneLocs();
}

// 합성 패스에서: 방 후처리 셰이더가 있으면 (처음 한 번 컴파일해 두고) 그것, 없거나 컴파일에 실패하면 기본 합성 셰이더
GLuint postProgramFor(int cell) {
    const RoomDef* d = findRoom(cell);
    if (!d || !d->post) return compositeProg;
    auto it = progCache.find(d->post);
    if (it == progCache.end()) {
        GLuint np = makeProgram("post_vertex.glsl", d->post);
        if (!np) std::cerr << "[room] " << d->post << " 컴파일 실패 → 기본 합성 셰이더로 그립니다\n";
        it = progCache.emplace(d->post, np).first;
    }
    return it->second ? it->second : compositeProg;
}
