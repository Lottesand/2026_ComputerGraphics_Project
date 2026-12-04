#version 330 core
#include "composite_lib.glsl"
// 26번 방 후처리: 도라에몽 TV 애니(2005~) 셀화. 사용자가 준 원작 장면 두 장을 재서 맞췄다 (감마 뒤 0~255):
//   흙벽 195,180,159 / 카펫 175,206,139 / 카펫 그늘 166,188,142 (그늘은 밝은 곳보다 5% 남짓만 어둡다)
//   밝기 하위 5% 76 (= 선) / 중간 174 / 상위 5% 220 (순백 없음), 채도 낮은 파스텔, 노란 조명 기운 없음
//   → 쿠와하라 필터로 빛 얼룩을 평평한 칠로 뭉개고, 밝기 폭을 0.30~0.86 으로 눌러 그늘을 얕게, 짙은 갈색 선을 굵게
const vec3 LINE = vec3(0.30, 0.23, 0.19);       // 선 (감마 뒤): 원작은 순검정이 아닌 짙은 밤색
const vec3 WB = vec3(0.96, 0.99, 1.04);         // 방 조명의 주황 기운을 빼서 흙벽이 중립 크림색이 되게
const float G_LO = 0.30, G_HI = 0.86;           // 칠이 들어가는 밝기 폭 (감마 뒤)
const float SAT = 1.15;
const float BANDS = 6.0;
const int R = 3;                                 // 쿠와하라 반경 (픽셀)

// 쿠와하라: 네 사분면 중 색 분산이 가장 작은 쪽의 평균 → 경계는 살리고 면 안의 얼룩은 지운다
vec3 kuwahara(vec2 p)
{
    vec3 m[4] = vec3[4](vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0));
    vec3 s[4] = vec3[4](vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0));
    for (int j = -R; j <= R; ++j)
        for (int i = -R; i <= R; ++i) {
            vec3 c = min(texture(sceneTex, p + vec2(i, j) * texel).rgb, vec3(4.0));
            vec3 c2 = c * c;
            if (i <= 0 && j <= 0) { m[0] += c; s[0] += c2; }
            if (i >= 0 && j <= 0) { m[1] += c; s[1] += c2; }
            if (i <= 0 && j >= 0) { m[2] += c; s[2] += c2; }
            if (i >= 0 && j >= 0) { m[3] += c; s[3] += c2; }
        }
    float n = float((R + 1) * (R + 1));
    vec3 best = vec3(0.0);
    float bestV = 1e9;
    for (int k = 0; k < 4; ++k) {
        vec3 mu = m[k] / n;
        vec3 v = abs(s[k] / n - mu * mu);
        float vs = v.r + v.g + v.b;
        if (vs < bestV) { bestV = vs; best = mu; }
    }
    return best;
}

void main()
{
    suv = uv;
    edgeW = mix(1.6, 0.8, smoothstep(0.02, 0.12, texture(normalTex, uv).a));   // 먼 것은 선을 가늘게 (가는 물건이 선에 묻히지 않게)

    // 외곽선 (composite_lib 와 같은 법선 Sobel + 깊이 라플라시안), 문턱을 낮춰 접힌 곳까지 긋는다
    vec4 c = S(vec2(0.0));
    vec4 gx = -S(vec2(-1, -1)) - 2.0 * S(vec2(-1, 0)) - S(vec2(-1, 1)) + S(vec2(1, -1)) + 2.0 * S(vec2(1, 0)) + S(vec2(1, 1));
    vec4 gy = -S(vec2(-1, -1)) - 2.0 * S(vec2(0, -1)) - S(vec2(1, -1)) + S(vec2(-1, 1)) + 2.0 * S(vec2(0, 1)) + S(vec2(1, 1));
    float lap = S(vec2(1, 0)).a + S(vec2(-1, 0)).a + S(vec2(0, 1)).a + S(vec2(0, -1)).a - 4.0 * c.a;
    float eN = length(vec2(length(gx.xyz), length(gy.xyz)));
    float eD = abs(lap) / max(c.a, 0.002);
    float edge = max(smoothstep(0.45, 0.9, eN), smoothstep(0.02, 0.05, eD));

    vec3 col = kuwahara(uv) * WB;
    col = aces(col * 0.75);
    vec3 g = pow(max(col, 0.0), vec3(1.0 / 2.2));

    // 밝기만 좁은 폭으로 누르고 몇 단으로 끊는다 (색 비율 유지)
    float L = max(dot(g, vec3(0.299, 0.587, 0.114)), 1e-4);
    float Lc = G_LO + (G_HI - G_LO) * clamp(L, 0.0, 1.0);
    float q = (floor(Lc * BANDS) + smoothstep(0.4, 0.6, fract(Lc * BANDS))) / BANDS;
    float Lq = mix(Lc, q, 0.6);
    g *= Lq / L;
    g = mix(vec3(Lq), g, SAT);
    g = clamp(g, 0.0, G_HI + 0.02);
    g = mix(g, LINE, edge * 0.9);

    float v = smoothstep(0.85, 0.25, length(uv - 0.5));
    g = mix(g, vec3(0.83, 0.15, 0.15), hurt * (1.0 - v) * 0.9);
    g = mix(g, pow(fadeColor, vec3(1.0 / 2.2)), clamp(fade, 0.0, 1.0));
    FragColor = vec4(g, 1.0);
}
