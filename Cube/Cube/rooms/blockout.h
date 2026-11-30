// 블록아웃 도우미: 육면체(addBox)만으로 방 안쪽 지형을 빠르게 잡는다. 방 파일에서 #include "blockout.h"
// 좌표는 방 좌표: 바닥 y = 0, 천장 y = bo::TOP(약 179m), x·z 는 -bo::H ~ +bo::H (약 ±90m). 상자는 축 정렬만 된다.
// 지켜야 할 자리 (clearPortalZones 가 마지막에 지우지만, 처음부터 비워 두면 구조가 안 끊긴다):
//   - 벽 6면 가운데 포털: 면에서 13m 안쪽, 면 가운데에서 가로세로 7m 안 → bo::inPortal(c) 로 검사
//   - 바닥 가운데(포털 + 시작 자리): |x|,|z| < 8 은 높이 14m 까지 비움
//   - 적은 바닥 |x|,|z| < 27 에서 나온다 → 그 안에 엄폐물은 두되 빈 바닥도 넉넉히 (절반 이상)
#pragma once
#include "../cube.h"

namespace bo {

const float H = ROOM_HALF;          // 벽까지 거리 (약 89.7)
const float TOP = ROOM_HALF * 2.0f; // 천장 높이 (약 179.4)

// 재질: 색 + 반짝임 + 텍스처(TEX_CONCRETE/TILE/GLASS/METAL/PANEL/CRATE, -1 = 없음) + 텍스처 한 장 길이
inline Material mat(glm::vec3 c, int tex = TEX_CONCRETE, float texScale = 6.0f, float ks = 0.15f, float shin = 16.0f) {
    return Material{ c, ks, shin, 0.0f, tex >= 0 ? PAT_NOISE : PAT_PLAIN, tex, texScale };
}
inline Material metal(glm::vec3 c) { return Material{ c, 0.6f, 48.0f, 0.0f, PAT_BRUSHED, TEX_METAL, 4.0f }; }
inline Material glow(glm::vec3 c, float e = 3.0f) { return Material{ c, 0.0f, 1.0f, e, PAT_PLAIN }; }

// 벽 포털 자리인지 (상자 가운데 기준)
inline bool inPortal(glm::vec3 c) {
    glm::vec3 p = c - ROOM_C;
    for (const auto& d : FACE_DIRS) {
        float along = glm::dot(p, d);
        glm::vec3 lat = glm::abs(p - d * along);
        if (along > H - 13.0f && std::max({ lat.x, lat.y, lat.z }) < 7.0f) return true;
    }
    return false;
}
// 바닥 가운데 비움 자리
inline bool inSpawnHole(glm::vec3 c, glm::vec3 s) {
    return fabsf(c.x) - s.x * 0.5f < 8.0f && fabsf(c.z) - s.z * 0.5f < 8.0f && c.y - s.y * 0.5f < 14.0f;
}

// 상자 하나 (가운데, 크기). 포털·바닥 가운데 자리면 건너뛴다
inline void box(glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true) {
    if (inPortal(c) || inSpawnHole(c, s)) return;
    addBox(c, s, m, solid);
}
// 두 모서리로 상자
inline void span(glm::vec3 a, glm::vec3 b, const Material& m, bool solid = true) {
    box((a + b) * 0.5f, glm::abs(b - a), m, solid);
}
// 발판: 윗면 높이 top, 가운데 (x, z), 가로 w, 세로 d, 두께 t
inline void slab(float x, float z, float top, float w, float d, const Material& m, float t = 1.0f) {
    box({ x, top - t * 0.5f, z }, { w, t, d }, m);
}
// 기둥: 바닥(y0)부터 y1 까지, 굵기 w
inline void column(float x, float z, float y0, float y1, float w, const Material& m) {
    box({ x, (y0 + y1) * 0.5f, z }, { w, y1 - y0, w }, m);
}
// 탑: 기둥 몸통 + 층마다 넓은 발판 (floors 층, 층 높이 step). 오를 수 있게 하려면 stairs 를 같이
inline void tower(float x, float z, float w, float h, const Material& body, const Material& deck, int floors = 0, float lip = 4.0f) {
    column(x, z, 0.0f, h, w, body);
    for (int i = 1; i <= floors; ++i) slab(x, z, h * i / floors, w + lip * 2.0f, w + lip * 2.0f, deck, 0.8f);
}
// 직선 계단: 시작점 from(바닥 높이 포함)에서 dir(±x 또는 ±z) 방향으로 n 칸, 칸마다 rise 오르고 run 나아감
inline void stairs(glm::vec3 from, glm::vec3 dir, int n, float rise, float run, float width, const Material& m) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0, dir.x));
    for (int i = 0; i < n; ++i) {
        float top = from.y + rise * (i + 1);
        glm::vec3 c = from + dir * (run * (i + 0.5f));
        glm::vec3 s = side * width + glm::abs(dir) * run + glm::vec3(0, rise, 0);
        box({ c.x, top - rise * 0.5f, c.z }, s, m);
    }
}
// 나선 계단: 가운데 (x, z) 둘레를 돌며 y0 → y1. 한 바퀴 8칸, 칸마다 0.55m 이하로 올라 걸어서 오른다 (한 바퀴 약 4.4m)
inline void spiral(float x, float z, float r, float y0, float y1, float step, const Material& m, const Material* core = nullptr) {
    int n = std::max(1, (int)ceilf((y1 - y0) / 0.55f));
    for (int i = 0; i < n; ++i) {
        float a = i * (PI / 4.0f), y = y0 + (y1 - y0) * (i + 1) / n;
        box({ x + cosf(a) * r, y - 0.4f, z + sinf(a) * r }, { step, 0.8f, step }, m);
    }
    if (core) column(x, z, y0, y1, std::max(1.0f, r - step * 0.5f), *core);
}
// 다리: a → b (같은 높이, x 또는 z 축 위의 두 점), 폭 w. 난간 높이 rail (0 이면 없음)
inline void bridge(glm::vec3 a, glm::vec3 b, float w, const Material& m, float rail = 1.1f, const Material* railMat = nullptr) {
    glm::vec3 d = b - a;
    bool alongX = fabsf(d.x) >= fabsf(d.z);
    glm::vec3 c = (a + b) * 0.5f;
    float L = alongX ? fabsf(d.x) : fabsf(d.z);
    glm::vec3 s = alongX ? glm::vec3(L, 0.6f, w) : glm::vec3(w, 0.6f, L);
    box({ c.x, a.y - 0.3f, c.z }, s, m);
    if (rail > 0.0f) {
        const Material& rm = railMat ? *railMat : m;
        glm::vec3 off = alongX ? glm::vec3(0, 0, w * 0.5f) : glm::vec3(w * 0.5f, 0, 0);
        glm::vec3 rs = alongX ? glm::vec3(L, rail, 0.15f) : glm::vec3(0.15f, rail, L);
        box({ c.x + off.x, a.y + rail * 0.5f, c.z + off.z }, rs, rm);
        box({ c.x - off.x, a.y + rail * 0.5f, c.z - off.z }, rs, rm);
    }
}
// 점광원 (방 좌표). 방 하나에 많아야 40개 정도 (가까운 24개만 쓰인다)
inline void light(glm::vec3 p, glm::vec3 col, float range) { localLights.push_back({ p, col, range }); }

// 바닥 한 면만 (가벽 없음, 열린 방). 벽 색은 지금 안 쓴다. 닫힌 방이 필요하면 addRoomShell(wall, floor) 를 직접 부른다
inline void shell(glm::vec3 wall, glm::vec3 floor) { addRoomShell(wall, floor, true); }

}  // namespace bo
