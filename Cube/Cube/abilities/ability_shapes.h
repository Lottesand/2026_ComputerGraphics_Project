#pragma once

#include "../cube.h"

namespace abilityShapes {

inline const Mesh& sphere() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int rings = 8, sides = 16;
        const auto normal = [](int ring, int side) {
            const float lat = PI * ring / rings, lon = 2.0f * PI * side / sides;
            return glm::vec3(sinf(lat) * cosf(lon), cosf(lat), sinf(lat) * sinf(lon));
        };
        const auto triangle = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            for (glm::vec3 p : {a, b, c}) pushVert(vertices, p * 0.5f, p);
        };
        for (int i = 0; i < rings; ++i) {
            for (int j = 0; j < sides; ++j) {
                const glm::vec3 a = normal(i, j), b = normal(i, j + 1);
                const glm::vec3 c = normal(i + 1, j + 1), d = normal(i + 1, j);
                if (i > 0) triangle(a, b, c);
                if (i < rings - 1) triangle(a, c, d);
            }
        }
        return uploadMesh(vertices);
    }();
    return mesh;
}

inline const Mesh& cylinder() {
    static const Mesh mesh = [] {
        std::vector<float> vertices;
        constexpr int sides = 16;
        const glm::vec3 depth(0, 0, 1), front(0, 0, 0.5f);
        const auto normal = [](int side) {
            const float theta = 2.0f * PI * side / sides;
            return glm::vec3(cosf(theta), sinf(theta), 0);
        };
        for (int i = 0; i < sides; ++i) {
            const auto a = normal(i), b = normal(i + 1);
            const auto p = a * 0.5f + front, q = b * 0.5f + front;
            pushVert(vertices, p, a); pushVert(vertices, p - depth, a); pushVert(vertices, q - depth, b);
            pushVert(vertices, p, a); pushVert(vertices, q - depth, b); pushVert(vertices, q, b);
            for (glm::vec3 v : {front, p, q}) pushVert(vertices, v, depth);
            for (glm::vec3 v : {front - depth, q - depth, p - depth}) pushVert(vertices, v, -depth);
        }
        return uploadMesh(vertices);
    }();
    return mesh;
}

inline void oval(const glm::mat4& model, glm::vec3 pos, glm::vec3 size, const Material& material) {
    drawMesh(sphere(), model * TRS(pos, size), material);
}

inline void rod(const glm::mat4& model, glm::vec3 a, glm::vec3 b, float diameter, const Material& material) {
    const glm::vec3 axis = b - a;
    const float length = glm::length(axis);
    if (length < 0.001f) return;
    drawMesh(cylinder(), model * glm::translate(glm::mat4(1), (a + b) * 0.5f) * orientTo(axis) *
        glm::scale(glm::mat4(1), glm::vec3(diameter, diameter, length)), material);
}

inline glm::vec3 flatForward() { return {sinf(player.yaw), 0, -cosf(player.yaw)}; }

inline glm::vec3 clippedEnd(glm::vec3 start, glm::vec3 end) {
    float wall;
    return segmentBlocked(start, end, &wall) ? glm::mix(start, end, std::max(0.0f, wall - 0.002f)) : end;
}

inline glm::vec3 enemyCenter(const Enemy& e) {
    const float scale = e.enlargedUntil > globalTime ? 1.6f : 1.0f;
    return e.pos + glm::vec3(0, e.drone ? DRONE_Y : ENEMY_H * 0.55f * scale, 0);
}

inline bool visibleEnemy(const Enemy& e, glm::vec3 origin) {
    return e.alive && e.spawnT >= 0.5f && !segmentBlocked(origin, enemyCenter(e));
}

inline void testTarget(glm::vec3 pos, float hp = 10.0f) {
    Enemy enemy{};
    enemy.pos = pos;
    enemy.alive = true;
    enemy.spawnT = 1.0f;
    enemy.hp = hp;
    enemy.shootCd = 1000.0f;
    enemies.push_back(enemy);
}

inline void testFrame(const char* path) {
    int width, height;
    glfwGetFramebufferSize(gWindow, &width, &height);
    if (width <= 0 || height <= 0) return;
    renderFrame(width, height);
    saveScreenshot(width, height, path);
}

} // namespace abilityShapes
