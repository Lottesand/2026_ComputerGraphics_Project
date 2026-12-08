// 오버워치 출발 지점 문의 에너지 장벽 (방 12 킹스 로우, 19 일리오스): 원작 맵을 잘라 와서 거리·광장 끝이 허공으로 뚫린 곳을 막는다.
//   막: 세로로 선 반투명 판. 육각 무늬 + 가장자리 빛 + 위로 흐르는 느린 일렁임 (rooms/level_mesh.frag 무늬 18, 색 = 진영색)
//   충돌: 판을 따라 1m 마다 숨은 충돌 상자 (상자는 축 정렬이라 비스듬한 판은 계단처럼 잘게). 플레이어·적·총알·웹 줄이 다 막힌다
//   자리는 충돌 상자를 위에서 본 높이 지도에서 "걸을 수 있는 바닥 바로 옆이 허공" 인 가장자리를 따라 잡았다 (방 좌표 x, z)
#pragma once
#include "../cube.h"

namespace owb {

struct Wall { glm::vec2 a, b; float base, height; };    // 방 좌표 (x, z) 두 점, 판 아래 높이(y), 판 높이 (0 이면 방 천장까지)
// 천장까지 세워서 웹스윙으로도 못 넘는다. 방 천장 = ROOM_C.y + roomExtent (방 build 에서 roomExtent 를 먼저 정한다)
inline float height(const Wall& w) { return w.height > 0.0f ? w.height : ROOM_C.y + roomExtent - w.base; }

inline void build(const std::vector<Wall>& walls) {
    Material none{ glm::vec3(0.0f), 0.0f, 1.0f, 0.0f, PAT_PLAIN };
    for (const Wall& w : walls) {
        glm::vec2 d = w.b - w.a;
        int n = std::max(1, (int)ceilf(glm::length(d)));          // 1m 조각
        for (int i = 0; i < n; ++i) {
            glm::vec2 p = w.a + d * ((float)i / n), q = w.a + d * ((float)(i + 1) / n);
            glm::vec2 lo = glm::min(p, q) - 0.35f, hi = glm::max(p, q) + 0.35f;
            glm::vec2 c = (lo + hi) * 0.5f, s = hi - lo;
            localBoxes.push_back({ glm::vec3(c.x, w.base + height(w) * 0.5f, c.y), glm::vec3(s.x, height(w), s.y), none, true });
            localBoxes.back().hidden = true;
        }
    }
}

// 맵을 통째로 담는 직육면체 (방 12): 네 벽은 바닥 높이부터 방 천장까지, 바닥·천장 판은 caps 로 따로
struct Cage { glm::vec2 lo, hi; float floorY; };       // 방 좌표 x,z 범위, 바닥 판 윗면 y
inline std::vector<Wall> cageWalls(const Cage& c) {
    return { { { c.lo.x, c.lo.y }, { c.hi.x, c.lo.y }, c.floorY, 0 }, { { c.hi.x, c.lo.y }, { c.hi.x, c.hi.y }, c.floorY, 0 },
             { { c.hi.x, c.hi.y }, { c.lo.x, c.hi.y }, c.floorY, 0 }, { { c.lo.x, c.hi.y }, { c.lo.x, c.lo.y }, c.floorY, 0 } };
}
inline float cageTop() { return ROOM_C.y + roomExtent - 1.0f; }
// 바닥·천장 충돌 (두께 2m: 빨리 떨어져도 뚫지 않게)
inline void buildCaps(const Cage& c) {
    Material none{ glm::vec3(0.0f), 0.0f, 1.0f, 0.0f, PAT_PLAIN };
    glm::vec2 m = (c.lo + c.hi) * 0.5f, s = c.hi - c.lo;
    for (float y : { c.floorY - 1.0f, cageTop() + 1.0f }) {
        localBoxes.push_back({ glm::vec3(m.x, y, m.y), glm::vec3(s.x, 2.0f, s.y), none, true });
        localBoxes.back().hidden = true;
    }
}

// 방 draw 에서 (불투명 장면 중간). 깊이는 쓰지 않고 섞어 그린다: 뒤에 있는 것은 판 너머로 비쳐 보인다. caps 가 있으면 바닥·천장 판도
inline void draw(const std::vector<Wall>& walls, glm::vec3 teamColor, const Cage* caps = nullptr) {
    if (shadowPass) return;
    flushBatches();                 // 지금까지 모인 불투명 묶음을 먼저 그리고, 판은 하나씩 바로 그린다
    batching = false;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);     // 외곽선용 법선 버퍼는 건드리지 않는다
    Material m{ teamColor, 0.0f, 1.0f, 0.0f, 18, -1, globalTime };  // 무늬 18 은 texScale 자리로 시간을 받는다
    glm::mat4 W = roomToWorld();
    for (const Wall& w : walls) {
        glm::vec2 d = w.b - w.a, c = (w.a + w.b) * 0.5f;
        glm::mat4 M = glm::translate(W, glm::vec3(c.x, w.base + height(w) * 0.5f, c.y)) *
                      glm::rotate(glm::mat4(1.0f), -atan2f(d.y, d.x), glm::vec3(0, 1, 0));
        drawMesh(cubeMesh, M * glm::scale(glm::mat4(1.0f), glm::vec3(glm::length(d), height(w), 0.08f)), m);
    }
    if (caps) {     // 눕힌 판: 판의 x,y 가 방의 x,z 가 되게 x 축으로 90도
        glm::vec2 c = (caps->lo + caps->hi) * 0.5f, s = caps->hi - caps->lo;
        for (float y : { caps->floorY, cageTop() })
            drawMesh(cubeMesh, glm::translate(W, glm::vec3(c.x, y, c.y)) * glm::rotate(glm::mat4(1.0f), 1.5707963f, glm::vec3(1, 0, 0)) *
                               glm::scale(glm::mat4(1.0f), glm::vec3(s.x, s.y, 0.08f)), m);
    }
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    batching = true;
}

}  // namespace owb
