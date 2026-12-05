#version 330 core
#include "composite_lib.glsl"
// 22번 방 후처리: Fallgrade 식 흑백 아날로그 (assets/rooms/22/RESEARCH.md 2절)
//   1 저해상도 격자 + 줄마다 가로로 어긋남  2 흑백 + 깊이 흰 안개  3 계조 압축(0.16~0.74)
//   4 4x4 Bayer 디더 9단계  5 입자 · 밝은 곳 가로 번짐 · 비네트
//   눈 피로 줄임: 매 프레임 바뀌던 입자·줄 흔들림을 느리고 약하게, 대비·밝은 하늘을 낮춤, 디더 단계를 늘려 점이 덜 튐

const float LINES = 360.0;      // 내부 세로 해상도
const float LEVELS = 8.0;       // 디더 계조 (단계 수 - 1)

float luma(vec2 p)
{
    vec3 c = texture(sceneTex, p).rgb + texture(bloomTex, p).rgb * 0.6;
    float l = pow(dot(aces(c * 0.9), vec3(0.299, 0.587, 0.114)), 1.0 / 2.2);   // 화면 밝기로
    float d = texture(normalTex, p).a * farPlane;                  // 하늘은 멀리 → 흰 안개
    float fog = 1.0 - exp(-max(d - 60.0, 0.0) * 0.0028);
    return mix(l, 0.72, fog * fog * (3.0 - 2.0 * fog));
}

void main()
{
    vec2 grid = vec2(LINES * aspect, LINES);
    vec2 px = floor(uv * grid);
    // 아날로그 신호: 줄마다 조금씩, 가끔 한 띠가 크게 밀린다
    float row = px.y;
    float jitter = (hash(vec2(row, floor(time * 3.0))) - 0.5) * 0.3
                 + step(0.997, hash(vec2(floor(row / 6.0), floor(time * 1.5)))) * 1.5;
    vec2 p = (px + 0.5 + vec2(jitter, 0.0)) / grid;

    float l = luma(p);
    // 밝은 곳이 오른쪽으로 끌리는 번짐 (왼쪽 픽셀 몇 개를 섞는다)
    float smear = max(luma(p - vec2(2.0, 0.0) / grid), luma(p - vec2(4.0, 0.0) / grid) * 0.9);
    l = max(l, mix(l, smear, 0.2));

    l = smoothstep(0.04, 1.0, l);                                  // 대비
    l += (hash(px + floor(time * 6.0) * 7.31) - 0.5) * 0.05;        // 입자 (약하게, 초당 6번만 바뀜)
    l = floor(l * LEVELS + bayer4(px) + 0.5) / LEVELS;              // 순서 디더
    l = mix(0.16, 0.74, clamp(l, 0.0, 1.0));                        // 진짜 검정·흰색 없음

    vec2 dir = uv - 0.5;
    l *= mix(1.0, smoothstep(0.95, 0.25, length(dir)), 0.3);
    vec3 outc = vec3(l);
    outc = mix(outc, vec3(0.55, 0.05, 0.05), hurt * 0.6 * (1.0 - smoothstep(0.9, 0.3, length(dir))));
    outc = mix(outc, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(outc, 1.0);                                    // 이미 화면 밝기라 감마 안 씀
}
