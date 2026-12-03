#version 330 core
#include "scene_lib.glsl"
// 14번 방: 오징어 게임 계단 아트리움. 렌더 사진처럼 무광 파스텔 석고 + 남색 고무 디딤판, 부드러운 실내광
// 무늬: 8 석고(objColor 그대로) · 9 남색 디딤판 · 1 가벽(분홍 석고)·바닥(남색 고무)

// 렌더 느낌의 부드러운 빛: 큰 하늘 채광 + 약한 햇빛 그림자 + 등
vec3 softLight(vec3 N)
{
    float sky = 0.50 + 0.18 * N.y + 0.08 * abs(N.x);           // 벽마다 조금씩 다른 밝기 (렌더의 면 구분)
    float sun = max(dot(N, sunDir), 0.0) * shadowFactor(N, sunDir);
    vec3 l = vec3(sky) + vec3(1.0, 0.96, 0.92) * sun * 0.28;
    for (int i = 0; i < numLights; ++i) {
        vec3 d = lightPos[i] - wPos;
        float dist = length(d);
        float fall = clamp(1.0 - pow(dist / lightRange[i], 2.0), 0.0, 1.0);
        l += lightCol[i] * max(dot(N, d / dist), 0.0) * fall * fall * 0.35;
    }
    return l;
}

vec2 planar(vec3 N) { return abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? wPos.zy : wPos.xy); }

// 석고: 아주 고운 얼룩 + 롤러 자국, 큰 판 이음매는 희미하게
vec3 plaster(vec3 c, vec2 q)
{
    float n = noise(q * 0.8) * 0.05 + noise(q * 6.0) * 0.03 + noise(q * 40.0) * 0.025;
    vec2 f = fract(q / 6.0);
    float seam = max(step(f.x, 0.006), step(f.y, 0.006)) * 0.06;
    return c * (0.95 + n - seam);
}

// 남색 고무: 잔 점 돌기 + 살짝 윤기
vec3 rubber(vec3 c, vec2 q, vec3 N)
{
    vec2 g = fract(q * 4.0) - 0.5;
    float dot_ = smoothstep(0.16, 0.12, length(g)) * 0.05;
    float n = noise(q * 3.0) * 0.05;
    float rim = pow(1.0 - max(dot(N, normalize(viewPos - wPos)), 0.0), 4.0) * 0.08;
    return c * (0.70 + n + dot_) + rim;
}

void main()
{
    sceneMain();
    if (pattern != 8 && pattern != 9 && pattern != 1) return;   // 등·포털 막 등은 엔진 그대로

    vec3 N = normalize(wNormal);
    vec2 q = planar(N);
    vec3 col;
    if (pattern == 9 || (pattern == 1 && N.y > 0.5)) col = rubber(pattern == 9 ? objColor : vec3(0.17, 0.16, 0.26), q, N);
    else if (pattern == 1) col = plaster(vec3(0.86, 0.40, 0.62), q);
    else col = plaster(objColor, q);
    col *= softLight(N);
    col += objColor * emissive;

    // 아주 옅은 분홍 공기 (먼 벽이 살짝 바래 보이게)
    float fog = 1.0 - exp(-0.0025 * length(viewPos - wPos));
    outColor.rgb = mix(col, vec3(0.93, 0.80, 0.86), fog * 0.3);
}
