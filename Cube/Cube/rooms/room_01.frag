#version 330 core
#include "scene_lib.glsl"
// 1번 방: 우주 함선 격납고 (블록아웃 단계)
//   무늬 8 = 격납고 입구 너머 우주 + 힘장. 벽에 붙은 판이지만 보는 방향으로 별·성운·행성을 그려 멀리 뚫린 것처럼 보인다
//   나머지: 기본 셰이딩에서 밝은 안개를 걷어 내고, 어둡게 한 뒤 푸른 안개로 다시 씌우고, 채도를 낮춰 차가운 제국 회색 쪽으로 민다
//   발광(알약 빛·경고등·노바 띠)은 색 유지

const vec3 HAZE_LO = vec3(0.04, 0.06, 0.10), HAZE_HI = vec3(0.13, 0.19, 0.28);   // 푸른 격납고 안개: 위로 갈수록 밝다 (참고 사진의 천장 빛)

vec3 spaceView(vec3 d)
{
    vec3 c = mix(vec3(0.010, 0.012, 0.035), vec3(0.03, 0.02, 0.07), smoothstep(-0.2, 0.5, d.y));
    // 성운: 자홍·청 노이즈 구름
    vec2 q = vec2(atan(d.x, d.z) * 3.0, d.y * 4.0);
    float n = noise(q * 1.3 + 4.0) * 0.6 + noise(q * 3.1) * 0.4;
    c += mix(vec3(0.54, 0.25, 0.66), vec3(0.23, 0.48, 0.84), noise(q * 0.7 + 9.0)) * smoothstep(0.45, 0.85, n) * 0.35;
    // 별 두 겹
    vec3 s = floor(d * 260.0);
    c += vec3(0.9, 0.93, 1.0) * step(0.997, hash(s.xy + s.z * 7.1)) * 1.6;
    s = floor(d * 90.0);
    c += vec3(1.0, 0.92, 0.85) * step(0.9985, hash(s.yz + s.x * 3.3)) * 2.5;
    // 행성 + 고리 (방 좌표 북동쪽 아래)
    vec3 pc = normalize(vec3(0.42, -0.10, 1.0));
    float pr = 0.20, pd = acos(clamp(dot(d, pc), -1.0, 1.0));
    if (pd < pr) {
        vec3 nrm = normalize(d - pc * cos(pd));
        float lit = clamp(0.25 + 0.9 * dot(nrm, normalize(vec3(-0.8, 0.5, 0.0))), 0.0, 1.0);
        float band = noise(vec2(d.y * 40.0, 1.0)) * 0.5 + 0.5;
        c = mix(vec3(0.79, 0.44, 0.23), vec3(0.95, 0.76, 0.48), band) * lit;
    }
    c += vec3(0.9, 0.55, 0.3) * exp(-max(pd - pr, 0.0) * 30.0) * 0.25;                      // 대기 테
    vec3 pl = d - pc * dot(d, pc);
    float ring = abs(length(pl * vec3(1.0, 6.0, 1.0)) - pr * 1.7);
    if (ring < 0.02 && (pd > pr || dot(d, vec3(0, 1, 0)) < pc.y)) c += vec3(0.9, 0.75, 0.55) * (1.0 - ring / 0.02) * 0.5;
    return c;
}

void main()
{
    if (pattern == 8) {
        vec3 d = normalize(wPos - viewPos);
        vec3 c = spaceView(d);
        // 힘장: 옅은 파랑 + 가로 결 + 육각 격자 + 입구 가장자리 빛
        vec2 p = oPos.xy + vec2(0.0, objScale.y * 0.5);
        float edge = min(min(p.x + objScale.x * 0.5, objScale.x * 0.5 - p.x), min(p.y, objScale.y - p.y));
        vec2 h = vec2(p.x / 1.732, p.y) / 2.5;
        vec2 g = abs(fract(h + vec2(0.5 * floor(mod(h.y, 2.0)), 0.0)) - 0.5);
        float hex = smoothstep(0.46, 0.5, max(g.x, g.y));
        float band = 0.5 + 0.5 * sin(p.y * 0.9 + noise(vec2(p.x * 0.05, p.y * 0.1)) * 6.0);
        c += vec3(0.37, 0.78, 1.0) * (0.04 + 0.05 * band + 0.10 * hex + 0.8 * exp(-edge * 0.6));
        outColor = vec4(c, 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    sceneMain();
    // 기본 안개 걷기 → 옅고 어두운 안개
    float dist = length(viewPos - wPos);
    float f0 = 1.0 - exp(-fogDensity * dist);
    vec3 c = (outColor.rgb - fogColor * f0) / max(1.0 - f0, 0.08);
    c *= 0.75;                                                             // 어둡게: 빛은 등·작업등이 낸다
    // 안개 색: 바닥 높이(지금 중력 기준 위 = 월드 y)로 섞는다. 방이 돌아도 지금 바닥에서 위로 밝아진다
    float hy = clamp((wPos.y - (viewPos.y - 60.0)) / 200.0, 0.0, 1.0);
    c = mix(c, mix(HAZE_LO, HAZE_HI, hy), 1.0 - exp(-fogDensity * 0.7 * dist));
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    // 바깥 벽(무늬 1, addRoomShell)은 엔진이 면마다 다른 색을 섞어서 채도를 다 뺀다
    vec3 cool = mix(vec3(l), c, pattern == 1 ? 0.0 : 0.4) * vec3(0.84, 0.93, 1.08) * 0.85;
    outColor.rgb = mix(cool, c, clamp(emissive, 0.0, 1.0));
}
