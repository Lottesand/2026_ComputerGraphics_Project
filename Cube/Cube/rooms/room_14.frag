#version 330 core
#include "scene_lib.glsl"
// 14번 방: 오징어 게임 계단 미로. 무광 파스텔 칠 석고, 계단은 한 줄 한 색 (디딤판도 같은 색), 부드러운 실내광
// 무늬: 8 석고(objColor 그대로) · 9 디딤판(계단 색, 챌판은 조금 어둡게) · 10 문 번호판 (층 + 두 자리 숫자) · 1 가벽(분홍 석고)·바닥(남색 고무)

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

// 7획 숫자 d 를 칸 p (0~1) 에: 획이 있으면 1
float digit7(vec2 p, int d)
{
    const int SEGS[10] = int[10](0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F);   // 비트: a b c d e f g
    int m = SEGS[clamp(d, 0, 9)];
    float w = 0.16, on = 0.0;
    vec2 q = (p - vec2(0.2, 0.1)) / vec2(0.6, 0.8);           // 칸 안쪽 여백
    if (q.x < -w || q.x > 1.0 + w || q.y < -w || q.y > 1.0 + w) return 0.0;
    bool hx = q.x > 0.0 && q.x < 1.0;
    if ((m & 1) != 0 && hx && abs(q.y - 1.0) < w) on = 1.0;    // a 위
    if ((m & 8) != 0 && hx && abs(q.y) < w) on = 1.0;          // d 아래
    if ((m & 64) != 0 && hx && abs(q.y - 0.5) < w * 0.8) on = 1.0;   // g 가운데
    bool up = q.y > 0.5 && q.y < 1.0, lo = q.y > 0.0 && q.y < 0.5;
    if ((m & 2) != 0 && up && abs(q.x - 1.0) < w) on = 1.0;   // b
    if ((m & 4) != 0 && lo && abs(q.x - 1.0) < w) on = 1.0;   // c
    if ((m & 16) != 0 && lo && abs(q.x) < w) on = 1.0;        // e
    if ((m & 32) != 0 && up && abs(q.x) < w) on = 1.0;        // f
    return on;
}

void main()
{
    sceneMain();
    if (pattern != 8 && pattern != 9 && pattern != 10 && pattern != 1) return;   // 등·포털 막 등은 엔진 그대로

    vec3 N = normalize(wNormal);
    vec2 q = planar(N);
    vec3 col;
    // 디딤판: 계단 색 석고. 챌판(진행 방향 = 짧은 수평 축)·아랫면은 어둡게, 디딤 앞 모서리에 옅은 줄
    bool riser = pattern == 9 && abs(N.y) < 0.5 && (abs(N.x) > 0.5 ? objScale.x < objScale.z : objScale.z < objScale.x);
    if (pattern == 1 && N.y > 0.5) col = rubber(vec3(0.17, 0.17, 0.19), q, N);
    else if (pattern == 1) col = plaster(vec3(0.92, 0.50, 0.56), q);
    else if (pattern == 9) col = plaster(objColor, q) * (N.y > 0.5 ? 1.0 : (riser ? 0.80 : 0.88));
    else col = plaster(objColor, q);
    if (pattern == 10 && abs(N.y) < 0.5) {
        // 문 번호판: 층(높이로) + 자리 두 자리 (번호판 가운데로 정한 값). 앞면만
        vec3 c = wPos - oPos;
        vec3 right = vec3(N.z, 0.0, -N.x);
        float wd = dot(objScale, abs(right));
        vec2 uv = vec2(dot(oPos, right) / wd + 0.5, oPos.y / objScale.y + 0.5);
        int lv = int(floor((c.y + 2.0) / 12.0)) + 1;
        int num = int(floor(fract(sin(dot(floor(c.xz), vec2(12.9898, 78.233))) * 43758.5453) * 60.0));
        int ds[3] = int[3](lv, num / 10, num - (num / 10) * 10);
        float cell = uv.x * 3.0;
        int ci = int(clamp(floor(cell), 0.0, 2.0));
        float ink = digit7(vec2(fract(cell), uv.y), ds[ci]);
        col = mix(col, vec3(0.10, 0.10, 0.12), ink);
    }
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
