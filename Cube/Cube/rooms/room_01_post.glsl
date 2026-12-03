#version 330 core
#include "composite_lib.glsl"
// 1번 방 격납고 후처리: 참고 스틸 (어두운 청회색 격납고, 천장 등에서 내려오는 빛줄기, 깊이 따라 짙어지는 푸른 안개,
//   하얗게 번지는 조명, 주황 작업등만 따뜻하게). ST_REAL 기본 합성을 바탕으로 덧붙였다
//   1) 대기 안개: 선형 깊이로 멀수록 옅은 청회색, 화면 위쪽(천장 빛)일수록 밝게
//   2) 빛줄기: 밝은 점(천장 등·알약 빛)을 화면 위쪽에서 아래로 끌어내린 세로 흐림. 공기 깊이만큼만 보인다
//   3) 블룸 크게 + 살짝 청록, 4) 색: 어두운 곳 청록, 중간 청회색, 밝은 곳 거의 흰색. 주황 계열은 채도 유지
//   5) 비네트·입자·색수차 약하게. 불릿타임·피격·화면 전환은 기본과 같게

const vec3 HAZE_LO = vec3(0.010, 0.022, 0.040), HAZE_HI = vec3(0.09, 0.14, 0.21);

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec3 shafts(vec2 p)
{
    vec3 acc = vec3(0.0);
    float jit = hash(floor(p / texel) + fract(time) * 37.0);
    float w = 1.0;
    for (int i = 1; i <= 28; ++i) {
        vec2 q = p + vec2(0.0, (float(i) + jit) * 0.011);           // 위쪽 (uv.y 1 = 화면 위)
        if (q.y > 1.0) break;
        vec3 s = texture(sceneTex, q).rgb;
        float b = max(luma(s) - 1.1, 0.0);
        float far = texture(normalTex, q).a;                         // 가까운 물체 위 반사광은 빼고 공중의 등만
        acc += s / max(luma(s), 1e-3) * b * w * smoothstep(0.01, 0.06, far);
        w *= 0.93;
    }
    return acc * 0.12;
}

void main()
{
    vec2 dir = uv - 0.5;
    float ca = focus * 0.004 + hurt * 0.008 + 0.0012;
    vec3 col;
    col.r = texture(sceneTex, uv + dir * ca).r;
    col.g = texture(sceneTex, uv).g;
    col.b = texture(sceneTex, uv - dir * ca).b;
    float d = texture(normalTex, uv).a;                              // 선형 깊이 / farPlane (우주 판·하늘은 거의 1)

    // 1) 대기 안개
    float air = 1.0 - exp(-d * farPlane * 0.0085);
    vec3 haze = mix(HAZE_LO, HAZE_HI, smoothstep(0.15, 1.0, uv.y));
    col = mix(col, haze, air * 0.3);

    // 2) 빛줄기 (공기 깊이만큼)
    col += shafts(uv) * mix(vec3(0.75, 0.88, 1.0), vec3(1.0), 0.3) * (0.35 + 0.65 * air);

    // 3) 블룸: 크게, 살짝 차갑게
    vec3 bloom = texture(bloomTex, uv).rgb;
    col += bloom * vec3(0.9, 1.0, 1.1) * 1.6;

    col = aces(col * 0.85);
    col = pow(col, vec3(1.65));                                       // 검정을 깊게 (참고 스틸의 큰 대비)

    // 4) 색: 따뜻한 색(주황 작업등)은 지키고 나머지는 청회색으로 모은다
    float l = luma(col);
    float warm = smoothstep(0.08, 0.25, col.r - col.b) * smoothstep(0.03, 0.15, l);
    vec3 cool = vec3(l) * mix(vec3(0.42, 0.72, 1.25), vec3(0.85, 0.97, 1.12), smoothstep(0.2, 0.85, l));
    col = mix(cool, mix(vec3(l), col, 1.25), warm);
    col += vec3(0.002, 0.006, 0.012);                                // 검정에 아주 옅은 파랑

    // 5) 불릿타임 흑백, 비네트, 피격, 입자, 화면 전환
    float lum = luma(col);
    col = mix(col, vec3(lum) * vec3(0.82, 0.95, 1.12), focus * 0.6);
    float v = smoothstep(0.9, 0.2, length(dir * vec2(1.0, 0.85)));
    col *= mix(1.0, v, 0.45 + focus * 0.45);
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - v) * 0.9);
    col += (hash(uv * 900.0 + time) - 0.5) * 0.022;
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
