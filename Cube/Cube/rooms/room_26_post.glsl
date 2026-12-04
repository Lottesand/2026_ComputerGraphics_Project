#version 330 core
#include "composite_lib.glsl"
// 26번 방 후처리: 방 스타일 FLAT 그대로 (색은 room_26.frag 가 다 칠했다) + 화면 공간 잉크 선.
// 선 = 깊이 라플라시안(실루엣·앞뒤 경계) + 법선 Sobel(모서리), 색 = 그 자리 물체 색을 짙게 한 밤색 (원작처럼 검정이 아님)
// 먼 것은 선을 가늘게 해 작은 물건이 선에 묻히지 않게 한다

vec3 saturateCol(vec3 c, float k) { float l = dot(c, vec3(0.299, 0.587, 0.114)); return max(mix(vec3(l), c, k), 0.0); }

void main()
{
    suv = uv;
    float d0 = texture(normalTex, uv).a;
    edgeW = mix(1.3, 0.75, smoothstep(0.02, 0.15, d0));
    vec4 c = S(vec2(0.0));
    vec4 gx = -S(vec2(-1, -1)) - 2.0 * S(vec2(-1, 0)) - S(vec2(-1, 1)) + S(vec2(1, -1)) + 2.0 * S(vec2(1, 0)) + S(vec2(1, 1));
    vec4 gy = -S(vec2(-1, -1)) - 2.0 * S(vec2(0, -1)) - S(vec2(1, -1)) + S(vec2(-1, 1)) + 2.0 * S(vec2(0, 1)) + S(vec2(1, 1));
    float lap = S(vec2(1, 0)).a + S(vec2(-1, 0)).a + S(vec2(0, 1)).a + S(vec2(0, -1)).a - 4.0 * c.a;
    float eN = length(vec2(length(gx.xyz), length(gy.xyz)));
    float eD = abs(lap) / max(c.a, 0.002);
    float edge = max(smoothstep(0.9, 1.5, eN), smoothstep(0.04, 0.09, eD));

    vec3 col = clamp(texture(sceneTex, uv).rgb, 0.0, 1.0);          // 선형 (frag 가 toLinear 로 넣었다)
    // 선 색: 주변에서 가장 어두운(= 앞쪽 물체일 가능성이 큰) 색을 짙게. 깊이가 가까운 쪽 색을 쓴다
    vec2 o = texel * edgeW;
    vec3 near = col; float nd = c.a;
    for (int k = 0; k < 4; ++k) {
        vec2 p = uv + (k == 0 ? vec2(o.x, 0) : k == 1 ? vec2(-o.x, 0) : k == 2 ? vec2(0, o.y) : vec2(0, -o.y));
        float d = texture(normalTex, p).a;
        if (d < nd) { nd = d; near = texture(sceneTex, p).rgb; }
    }
    vec3 g = pow(near, vec3(1.0 / 2.2));
    vec3 ink = pow(saturateCol(g * vec3(0.40, 0.30, 0.26), 1.2), vec3(2.2));
    col = mix(col, ink, edge * 0.9);

    float vf = smoothstep(0.85, 0.25, length(uv - 0.5));
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - vf) * 0.9);
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(col, vec3(1.0 / 2.2)), 1.0);
}
