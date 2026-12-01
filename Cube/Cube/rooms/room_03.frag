#version 330 core
#include "scene_lib.glsl"
// 3번 방: 엘리베이터 홀. 회색 콘크리트 + 짙은 강철 + 주황·노랑 표시, 따뜻한 등
// 무늬: 1 바닥(광낸 콘크리트 판, 노란 선) · 8 벽·천장(콘크리트 판, 세로 조명 줄, 층마다 노란 사선 띠) · 11 검정·노랑 사선 · 18 포털 구멍 너머

const vec3 AMBER = vec3(1.0, 0.62, 0.14);

// 콘크리트 판: 판 이음매 + 거푸집 구멍 점 + 얼룩
vec3 concrete(vec2 q, vec3 lit)
{
    vec2 cell = q / vec2(4.0, 3.0);
    vec2 f = fract(cell);
    float seam = max(step(f.x, 0.012), step(f.y, 0.016));
    vec2 tf = fract(q / vec2(1.0, 0.75)) - 0.5;
    float tie = step(length(tf), 0.035) * step(0.5, fract((floor(q.x) + floor(q.y / 0.75)) * 0.5));
    float stain = noise(q * 0.35) * 0.18 + noise(q * 2.1) * 0.06 + hash(floor(cell)) * 0.08;
    vec3 base = vec3(0.47, 0.46, 0.44) * (0.85 + stain);
    return base * lit * (1.0 - 0.45 * seam) * (1.0 - 0.5 * tie);
}

float stripes(vec2 q) { return step(0.5, fract((q.x + q.y) * 1.2)); }   // 사선

void main()
{
    vec3 N = normalize(wNormal);
    if (pattern == 18) {     // 포털 구멍 너머: 어두운 승강로 속
        float y = normalize(wPos - viewPos).y;
        outColor = vec4(mix(vec3(0.02), vec3(0.08, 0.07, 0.06), 0.5 + 0.5 * y), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    sceneMain();
    vec3 col = outColor.rgb * 0.5;                 // 닫힌 실내: 바깥 햇빛은 약하게, 등이 주인공
    vec3 lit = vec3(dot(col, vec3(0.333)));     // sceneMain 이 계산한 밝기 (조명·그림자 포함)
    if (pattern == 0 && emissive <= 0.0) col = mix(col, lit * vec3(0.9, 0.95, 1.05), 0.75);    // 강철 틀: 따뜻한 햇빛 색을 빼고 차가운 회색으로
    col += objColor * emissive * 0.5;

    if (pattern == 8) {
        vec2 q = abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? vec2(wPos.z, wPos.y) : vec2(wPos.x, wPos.y));
        col = concrete(q, 0.12 + lit * 1.1);
        if (abs(N.y) < 0.5) {
            // 층(24m)마다 무릎 높이의 노란 사선 띠
            float ly = mod(wPos.y, 24.0);
            if (ly > 1.2 && ly < 2.2) col = mix(vec3(0.03), AMBER * (0.15 + lit), stripes(q * 0.9)) ;
            // 20m 마다 세로 조명 줄 (위아래 끝이 층마다 끊긴다)
            float lx = abs(mod(q.x + 10.0, 20.0) - 10.0);
            if (lx < 0.18 && ly > 4.0 && ly < 20.0) col = vec3(1.0, 0.9, 0.75) * 2.2;
        }
    } else if (pattern == 11) {
        vec2 q = abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? wPos.zy : wPos.xy);
        col = mix(vec3(0.03), AMBER * (0.2 + lit), stripes(q));
    } else if (pattern == 1 && N.y > 0.5) {
        // 바닥: 광낸 콘크리트 큰 판 + 판 사이 홈 + 6m 판마다 노란 테두리 선 (몇 칸만)
        vec2 q = wPos.xz;
        col = concrete(q * vec2(0.75, 1.0), 0.1 + lit * 1.1) * 0.8;
        vec2 g = fract(q / 12.0);
        float edge = step(0.985, max(abs(g.x - 0.5), abs(g.y - 0.5)) * 2.0) * step(0.6, hash(floor(q / 12.0)));
        col = mix(col, AMBER * (0.15 + lit), edge);
        col += AMBER * pow(1.0 - max(dot(N, normalize(viewPos - wPos)), 0.0), 5.0) * 0.06;    // 비스듬히 보면 등빛 윤기
    }
    outColor.rgb = col;
}
