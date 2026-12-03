#version 330 core
#include "scene_lib.glsl"
// 14번 방: 오징어 게임 계단 아트리움. 렌더 사진처럼 무광 파스텔 석고 + 남색 고무 디딤판, 부드러운 실내광
// 무늬: 8 석고(objColor 그대로) · 9 남색 디딤판 · 1 가벽(분홍 석고)·바닥(남색 고무)

// 세트장 사진 느낌: 위에서 쏟아지는 큰 채광(윗면 밝고 아랫면 어둡게) + 비스듬한 주광으로 면마다 다른 밝기 + 벽등
vec3 softLight(vec3 N)
{
    float hemi = mix(0.40, 1.0, pow(N.y * 0.5 + 0.5, 1.4));       // 위 1.0, 옆 ~0.7, 아래 0.4 (바닥 반사광)
    float key = max(dot(N, normalize(vec3(0.55, 0.75, 0.35))), 0.0);
    float sun = max(dot(N, sunDir), 0.0) * shadowFactor(N, sunDir);
    vec3 l = vec3(0.62 * hemi + 0.28 * key) + vec3(1.0, 0.95, 0.88) * sun * 0.22;
    for (int i = 0; i < numLights; ++i) {
        vec3 d = lightPos[i] - wPos;
        float dist = length(d);
        float fall = clamp(1.0 - pow(dist / lightRange[i], 2.0), 0.0, 1.0);
        l += lightCol[i] * vec3(1.0, 0.92, 0.80) * max(dot(N, d / dist), 0.0) * fall * fall * 0.6;   // 따뜻한 벽등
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
    // 디딤판: 윗면과 챌판(계단 진행 방향 = 상자의 짧은 수평 축)은 회색 고무, 양옆·아랫면은 세트장 계단처럼 분홍 석고
    bool riser = pattern == 9 && abs(N.y) < 0.5 && (abs(N.x) > 0.5 ? objScale.x < objScale.z : objScale.z < objScale.x);
    if ((pattern == 9 || pattern == 1) && N.y > 0.5 || riser) col = rubber(pattern == 9 ? objColor : vec3(0.17, 0.17, 0.19), q, N);
    else if (pattern == 1 || pattern == 9) col = plaster(vec3(0.92, 0.50, 0.56), q);
    else col = plaster(objColor, q);
    col *= softLight(N);
    // 접지 그늘 (디딤판은 칸마다 줄무늬가 생겨 뺀다): 옆면은 상자 아래 모서리(바닥·회랑에 닿는 곳)로 갈수록 어둡게 (값싼 AO)
    if (abs(N.y) < 0.5 && pattern != 9) col *= mix(0.62, 1.0, smoothstep(0.0, 2.2, oPos.y + objScale.y * 0.5));
    // 진한 색감: 채도 올리고 살짝 대비
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(lum), col, 1.15);
    col = pow(max(col, 0.0), vec3(1.1)) * 1.04;
    col += objColor * emissive;

    // 먼 곳만 아주 옅게 바랜다 (안개 거의 없음)
    float fog = 1.0 - exp(-0.0025 * length(viewPos - wPos));
    outColor.rgb = mix(col, vec3(0.80, 0.66, 0.70), fog * 0.15);
}
