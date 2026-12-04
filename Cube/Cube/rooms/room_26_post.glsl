#version 330 core
#include "composite_lib.glsl"
// 26번 방 후처리: 도라에몽 TV 애니(2005~) 셀화 느낌
//   가는 짙은 갈색 외곽선, 밝기를 몇 단으로 끊은 평평한 칠, 그늘은 검정이 아니라 푸른 보랏빛으로 들뜬 파스텔,
//   번짐·입자·색수차·비네트 없음 (방송 화면처럼 깨끗하게). 장면 쪽 빛 계단은 STYLE_TOON 이 한다
const vec3 LINE = vec3(0.16, 0.11, 0.09);     // 선: 순검정보다 살짝 갈색
const float BANDS = 5.0;                      // 감마 공간 밝기 단 수
const vec3 SHADOW_TINT = vec3(0.86, 0.87, 1.0);
const float LIFT = 0.03;                      // 검정을 들어 올려 애니처럼 밝은 그늘

void main()
{
    suv = uv;
    edgeW = 1.25;
    vec3 col = texture(sceneTex, uv).rgb;

    // 외곽선 (composite_lib 와 같은 법선 Sobel + 깊이 라플라시안)
    vec4 c = S(vec2(0.0));
    vec4 gx = -S(vec2(-1, -1)) - 2.0 * S(vec2(-1, 0)) - S(vec2(-1, 1)) + S(vec2(1, -1)) + 2.0 * S(vec2(1, 0)) + S(vec2(1, 1));
    vec4 gy = -S(vec2(-1, -1)) - 2.0 * S(vec2(0, -1)) - S(vec2(1, -1)) + S(vec2(-1, 1)) + 2.0 * S(vec2(0, 1)) + S(vec2(1, 1));
    float lap = S(vec2(1, 0)).a + S(vec2(-1, 0)).a + S(vec2(0, 1)).a + S(vec2(0, -1)).a - 4.0 * c.a;
    float eN = length(vec2(length(gx.xyz), length(gy.xyz)));
    float eD = abs(lap) / max(c.a, 0.002);
    float edge = max(smoothstep(0.6, 1.2, eN), smoothstep(0.03, 0.08, eD));

    col += texture(bloomTex, uv).rgb * 0.2;            // 창·타임머신 빛만 살짝
    col = aces(col * 0.8);

    // 셀 칠: 밝기만 감마 공간에서 단으로 끊고 색 비율은 그대로
    float l = max(dot(col, vec3(0.299, 0.587, 0.114)), 1e-4);
    float g = pow(l, 1.0 / 2.2) * BANDS;
    float q = (floor(g) + smoothstep(0.42, 0.58, fract(g))) / BANDS;   // 단 경계만 1픽셀쯤 부드럽게
    float lq = pow(mix(pow(l, 1.0 / 2.2), q, 0.75), 2.2);
    col *= lq / l;

    col *= mix(SHADOW_TINT, vec3(1.0), smoothstep(0.08, 0.45, lq));
    col = mix(vec3(dot(col, vec3(0.299, 0.587, 0.114))), col, 1.45);   // 원작 칠은 채도가 꽤 있다
    col = LIFT + (1.0 - LIFT) * clamp(col, 0.0, 1.0);
    col = mix(col, LINE, edge * 0.9);

    float v = smoothstep(0.85, 0.25, length(uv - 0.5));
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - v) * 0.9);
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
