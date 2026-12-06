// 오버워치 맵 창 너머 건물 속 가리기 (방 12 킹스 로우): 원작은 창 뒤에 검은 가림판(00000000000B 등)을 두는데
// ow_map_export.py 가 그 판을 빼서 창이 뚫리고 엉성한 건물 속이 보였다. 원본 덤프 없이 고치려고 충돌 상자로 1m 칸 점유 격자(3D 텍스처)를
// 만들어 rooms/level_mesh.frag 에 넘긴다. 셰이더는 면에서 조금 나간 자리에서 위·동서남북 다섯 방향으로 8m 안에 모두 막히면
// (사방과 천장이 닫힌 방) 건물 속으로 보고 어둡게, 몇 칸은 불 켠 방처럼 따뜻하게 칠한다. 거리·골목은 어느 한쪽이 트여 있어 그대로
#pragma once
#include "../cube.h"

namespace owi {

struct Grid { GLuint tex = 0; glm::vec3 lo{ 0.0f }; glm::ivec3 n{ 0 }; };

// build 에서 addLevelCollision 바로 뒤에 (localBoxes = 레벨 충돌만 있을 때). 한 번만 만든다. lo~hi = 방 좌표 범위
inline void build(Grid& g, glm::vec3 lo, glm::vec3 hi) {
    if (g.tex) return;
    g.lo = lo;
    g.n = glm::ivec3(glm::ceil(hi - lo));
    std::vector<uint8_t> v((size_t)g.n.x * g.n.y * g.n.z, 0);
    for (const Box& b : localBoxes) {
        if (!b.solid) continue;
        glm::ivec3 a = glm::max(glm::ivec3(glm::floor(b.bmin() - lo)), glm::ivec3(0));
        glm::ivec3 c = glm::min(glm::ivec3(glm::ceil(b.bmax() - lo)), g.n);
        for (int z = a.z; z < c.z; ++z)
            for (int y = a.y; y < c.y; ++y)
                for (int x = a.x; x < c.x; ++x) v[((size_t)z * g.n.y + y) * g.n.x + x] = 255;
    }
    glGenTextures(1, &g.tex);
    glBindTexture(GL_TEXTURE_3D, g.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, g.n.x, g.n.y, g.n.z, 0, GL_RED, GL_UNSIGNED_BYTE, v.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (GLenum p : { GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER }) glTexParameteri(GL_TEXTURE_3D, p, GL_NEAREST);
    for (GLenum p : { GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R }) glTexParameteri(GL_TEXTURE_3D, p, GL_CLAMP_TO_BORDER);
    glBindTexture(GL_TEXTURE_3D, 0);
}

// draw 에서 레벨 메쉬 그리기 앞뒤로 (on true → 그리기 → on false)
inline void bind(const Grid& g, bool on) {
    if (shadowPass || !g.tex) return;
    GLint prog = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glUniform1i(glGetUniformLocation(prog, "interiorOn"), on ? 1 : 0);
    if (!on) return;
    const int UNIT = 9;
    glActiveTexture(GL_TEXTURE0 + UNIT);
    glBindTexture(GL_TEXTURE_3D, g.tex);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(prog, "interiorVox"), UNIT);
    glUniformMatrix4fv(glGetUniformLocation(prog, "interiorXf"), 1, GL_FALSE, glm::value_ptr(glm::inverse(roomToWorld())));
    glUniform3fv(glGetUniformLocation(prog, "interiorLo"), 1, glm::value_ptr(g.lo));
    glUniform3fv(glGetUniformLocation(prog, "interiorN"), 1, glm::value_ptr(glm::vec3(g.n)));
}

}  // namespace owi
