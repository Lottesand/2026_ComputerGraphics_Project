#version 330 core
#include "scene_lib.glsl"
// 6번 방: 구멍 뚫린 콘크리트 홀. 무늬: 8 노출 콘크리트 판 · 9 주황 바탕 흰 사선 · 10 어두운 나무 갱도

vec2 planeUV(vec3 N) { return abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? wPos.zy : wPos.xy); }

// 노출 콘크리트: 3 x 1.5m 판 이음매 + 거푸집 구멍 + 얼룩
vec3 concrete(vec2 q, vec3 lit)
{
    vec2 cell = q / vec2(3.0, 1.5);
    vec2 f = fract(cell);
    float seam = max(step(f.x, 0.01), step(f.y, 0.02));
    vec2 tf = fract(q / vec2(0.75, 0.75)) - 0.5;
    float tie = step(length(tf), 0.03) * step(0.5, fract((floor(q.x / 0.75) + floor(q.y / 0.75)) * 0.5));
    float stain = noise(q * 0.3) * 0.16 + noise(q * 2.3) * 0.07 + hash(floor(cell)) * 0.07;
    vec3 base = vec3(0.56, 0.55, 0.53) * (0.85 + stain);
    return base * lit * (1.0 - 0.4 * seam) * (1.0 - 0.45 * tie);
}

void main()
{
    vec3 N = normalize(wNormal);
    sceneMain();
    vec3 col = outColor.rgb;
    vec3 lit = vec3(dot(col, vec3(0.333))) / max(dot(objColor, vec3(0.333)), 0.05) * 0.5;   // 바탕색을 뺀 밝기 (닫힌 홀이라 반으로)
    if (pattern == 0 && emissive < 0.5) col = objColor * (0.1 + lit) + objColor * emissive;     // 주황 테: 색을 진하게
    vec2 q = planeUV(N);
    if (pattern == 5) {
        col *= 0.6;                  // Meshy 모델: 어두운 홀에 맞춤
    } else if (pattern == 8) {
        col = concrete(q, 0.08 + lit);
    } else if (pattern == 9) {
        float s = step(0.5, fract((q.x + q.y) * 0.35));
        col = mix(objColor, vec3(0.86, 0.84, 0.80), s * 0.85) * (0.08 + lit);
    } else if (pattern == 10) {
        vec2 g = q / vec2(0.25, 2.4);    // 세로 널빤지
        float plank = hash(vec2(floor(g.x), floor(g.y + hash(vec2(floor(g.x), 0.0)))));
        float grain = noise(vec2(q.x * 30.0, q.y * 1.5)) * 0.3;
        float gap = step(fract(g.x), 0.06);
        col = objColor * (0.7 + plank * 0.4 + grain) * (1.0 - gap * 0.6) * (0.02 + lit * 0.35);
    }
    outColor.rgb = col;
}
