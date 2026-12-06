#version 330 core
#include "scene_lib.glsl"
// 8번 방(도서관): 유리 지붕(무늬 8)과 위쪽이 유리창인 벽(무늬 9)으로 들어오는 낮빛.
// 무늬 10 = 상자 책 블록의 옆면 책등. 하얗게 뜨지 않도록 안개를 걷어내고 옅게 다시 씌우며, 채도를 조금 올리고 밝기를 낮춘다
vec3 bookColor(float h)
{
    if (h < 0.30) return vec3(0.92, 0.9, 0.84);     // 흰·미색 책이 가장 많다
    if (h < 0.45) return vec3(0.78, 0.16, 0.12);
    if (h < 0.58) return vec3(0.12, 0.3, 0.62);
    if (h < 0.70) return vec3(0.95, 0.72, 0.15);
    if (h < 0.80) return vec3(0.1, 0.55, 0.5);
    if (h < 0.90) return vec3(0.9, 0.45, 0.12);
    return vec3(0.35, 0.22, 0.14);
}

void main()
{
    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 이 씌운 안개를 걷어낸 색
    vec3 sky = vec3(0.86, 0.9, 0.88);       // 유리 지붕 너머 흐린 하늘: 하늘색 대신 흰 확산광
    vec3 frame = vec3(0.36, 0.39, 0.32);    // 올리브 회녹색 철골
    if (pattern == 8) {             // 유리 지붕: 창살 격자 사이로 하늘빛
        vec2 g = abs(fract(oPos.xz / 7.5) - 0.5);
        float mull = smoothstep(0.43, 0.47, max(g.x, g.y));
        col = mix(sky, frame, mull);
    } else if (pattern == 9) {      // 벽: 아래는 콘크리트, 위쪽 절반은 세로 핀이 있는 유리창
        float y = oPos.y / objScale.y + 0.5;
        float u = abs(oNormal.x) > 0.5 ? oPos.z : oPos.x;
        float fin = smoothstep(0.4, 0.46, abs(fract(u / 3.0) - 0.5));
        float band = smoothstep(0.44, 0.48, abs(fract(y * 18.0) - 0.5));
        vec3 win = mix(sky * mix(0.7, 0.95, y), frame, max(fin, band));
        vec3 conc = vec3(dot(col, vec3(0.333))) * vec3(0.92, 0.95, 0.9);    // 아래쪽 콘크리트는 무채색 (주변광의 붉은 기 제거)
        col = mix(conc, win, smoothstep(0.4, 0.41, y));
    } else if (pattern == 10) {     // 책등: 0.9m 칸마다 선반판, 1.65m 마다 칸막이, 책마다 색과 키가 다르다
        if (abs(oNormal.y) < 0.5) {
            float u = abs(oNormal.x) > 0.5 ? oPos.z : oPos.x;
            float v = (oPos.y + objScale.y * 0.5) / 0.9;
            float row = floor(v), fv = fract(v);
            float id = floor(u / 0.11);
            vec3 t = fv > 0.62 + 0.3 * hash(vec2(id, row + 17.0)) ? vec3(0.08) : bookColor(hash(vec2(id, row)));
            t *= 0.8 + 0.2 * step(0.12, fract(u / 0.11));                       // 책 사이 틈
            float board = max(step(fv, 0.08), step(0.47, abs(fract(u / 1.65) - 0.5)));
            col *= mix(t, frame, board);
        } else {
            col *= frame;
        }
    } else {
        col *= vec3(0.98, 1.02, 0.97);     // 유리를 거친 빛: 아주 옅은 연두
    }
    // 천장에서 내려오는 확산광: 위층일수록, 위를 보는 면일수록 밝고 1층 바닥 근처는 그늘진다
    if (pattern != 8 && pattern != 9) {
        float h = clamp(wPos.y / 150.0, 0.0, 1.0);
        col *= mix(0.74, 0.98, h) * (0.92 + 0.12 * max(normalize(wNormal).y, 0.0));
    }
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, wPos.y < 0.3 ? 0.35 : 0.82) * vec3(0.97, 1.0, 0.95) * 0.9;   // 채도 살짝 낮추고 올리브 기운 (1층 돌바닥은 하늘빛 그늘이 파랗지 않게 거의 무채색)
    vec3 haze = vec3(0.66, 0.71, 0.68);                                   // 회녹색 공기 원근
    outColor.rgb = mix(col, haze, 1.0 - exp(-fogDensity * 0.7 * dist));
}
