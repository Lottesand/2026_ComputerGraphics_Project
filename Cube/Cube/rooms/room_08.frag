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
    vec3 sky = vec3(0.78, 0.9, 0.97);
    vec3 frame = vec3(0.3, 0.44, 0.34);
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
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, 1.2) * 0.86;                                 // 채도 조금 올리고 밝기 낮춤
    outColor.rgb = mix(col, fogColor * 0.75, 1.0 - exp(-fogDensity * 0.4 * dist));   // 안개는 원래의 40%, 더 어둡게
}
