#version 330 core
#include "scene_lib.glsl"
// 20번 방: 비키니 시티 물속. 방 전체가 물이다.
// 엔진 안개를 걷어 내고 물빛 안개(깊이에 따라 짙은 파랑 → 위는 밝은 청록) + 위에서 비치는 빛줄기로 다시 덮는다.
// 위를 보는 면에 흐르는 코스틱, 천장(수면)은 물결 무늬. 무늬 8 = 떠오르는 거품 (가장자리만 밝은 투명한 공)

uniform float roomTime;     // 방 draw() 가 매 프레임 넣는다
uniform mat3 roomRot;       // 월드 → 방 좌표 회전 (방 가운데 roomC 기준)
uniform vec3 roomC;

const float TAU = 6.2831853;

// 물결 코스틱: 4번 접은 사인 격자. 밝은 그물 줄이 시간에 따라 흐른다 (12.5m 마다 되풀이)
float caustic(vec2 xz, float t)
{
    vec2 p = mod(xz * 0.08 * TAU, TAU) - 250.0;
    vec2 i = p;
    float c = 1.0, inten = 0.005;
    for (int n = 0; n < 4; ++n) {
        float tt = t * (1.0 - 3.5 / float(n + 1));
        i = p + vec2(cos(tt - i.x) + sin(tt + i.y), sin(tt - i.y) + cos(tt + i.x));
        c += 1.0 / length(vec2(p.x / (sin(i.x + tt) / inten), p.y / (cos(i.y + tt) / inten)));
    }
    c /= 4.0;
    c = 1.17 - pow(c, 1.4);
    return clamp(pow(abs(c), 8.0), 0.0, 1.5);
}

float bayer(vec2 f)
{
    ivec2 p = ivec2(mod(f, 4.0));
    int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (float(m[p.y * 4 + p.x]) + 0.5) / 16.0;
}

// 물의 색 (방 좌표 보는 방향 d, 높이 0~1 의 h): 아래는 짙은 파랑, 위는 밝은 청록
vec3 waterColor(vec3 d, float h)
{
    vec3 c = mix(vec3(0.04, 0.30, 0.52), vec3(0.22, 0.72, 0.84), h);
    return c + vec3(0.10, 0.22, 0.20) * max(d.y, 0.0);
}

void main()
{
    if (pattern == 9) {
        // 열린 방 밖 = 끝없는 물. 위쪽엔 흔들리는 수면 빛. 외곽선이 안 생기게 가장 먼 깊이로 적는다
        vec3 d = roomRot * normalize(wPos - viewPos);
        vec3 le = roomC + roomRot * (viewPos - roomC);
        vec3 c = waterColor(d, clamp(0.5 + d.y * 0.6, 0.0, 1.0));
        if (d.y > 0.0) {
            vec2 sp = d.xz / (d.y + 0.15) * 60.0 + le.xz * 0.3;
            c += vec3(0.35, 0.45, 0.40) * caustic(sp * 0.25 + roomTime * 0.4, roomTime * 0.8) * smoothstep(0.1, 0.7, d.y) * 0.6;
        }
        outColor = vec4(c, 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    sceneMain();
    if (alpha < 0.99) return;                 // 포털 막은 엔진 그대로

    vec3 N = normalize(wNormal);
    vec3 lp = roomC + roomRot * (wPos - roomC);         // 방 좌표 (바닥 y = 0, 수면 ≈ 179)
    vec3 le = roomC + roomRot * (viewPos - roomC);
    vec3 ln = roomRot * N;
    float d = length(wPos - viewPos);
    float t = roomTime;

    // 엔진 안개를 걷어 낸다 (sceneMain 과 같은 식)
    float f0 = 1.0 - exp(-fogDensity * d);
    vec3 col = f0 < 0.97 ? (outColor.rgb - fogColor * f0) / (1.0 - f0) : objColor * 0.5;

    if (pattern == 8) {
        // 거품: 가운데는 물빛이 비치고 가장자리·윗쪽 반짝이만 밝다
        vec3 V = normalize(viewPos - wPos);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 2.0);
        float keep = 0.25 + 0.75 * rim;           // 가운데는 디더로 비워 뒤가 비친다
        if (bayer(gl_FragCoord.xy) > keep) discard;
        float glint = pow(max(dot(reflect(-V, N), transpose(roomRot) * vec3(0.0, 1.0, 0.0)), 0.0), 40.0);   // 방 위쪽(수면)에서 오는 빛
        col = mix(vec3(0.20, 0.62, 0.80), vec3(0.92, 1.0, 1.0), 0.15 + rim * 0.85) + glint * 1.2;
    } else if (ln.y < -0.5 && lp.y > 170.0) {
        // 수면 (천장 아래쪽): 흔들리는 밝은 물결
        float c = caustic(lp.xz * 0.6 + vec2(t * 0.6, t * 0.3), t * 0.8);
        float n = noise(lp.xz * 0.05 + t * 0.05);
        col = mix(vec3(0.35, 0.80, 0.92), vec3(0.85, 1.0, 1.0), 0.35 * n + 0.6 * c);
    } else {
        // 코스틱: 위를 보는 면에 진하게, 옆면은 세로로 눌린 무늬를 옅게. 깊을수록(아래일수록) 약간 흐려진다
        float up = clamp(ln.y, 0.0, 1.0);
        float cTop = caustic(lp.xz + vec2(t * 0.7, t * 0.4), t * 0.9);
        float cSide = caustic(vec2(lp.x + lp.z, lp.y * 0.6) + vec2(t * 0.5, 0.0), t * 0.9);
        float depthK = 0.75 + 0.25 * clamp(lp.y / 120.0, 0.0, 1.0);
        float c = mix(cSide * 0.35, cTop, up) * depthK;
        col += vec3(0.55, 0.95, 1.0) * c * 0.22;
    }

    // 물이 빨강부터 먹는다: 멀수록 청록으로 기운다
    col *= mix(vec3(1.0), vec3(0.75, 0.93, 1.0), clamp(d / 130.0, 0.0, 1.0));

    // 물빛 안개: 아래·멀리는 짙은 파랑, 위는 밝은 청록. 위를 볼수록 밝고, 가운데쯤에 내려오는 빛줄기
    vec3 dir = normalize(lp - le);
    float h = clamp((lp.y + le.y) * 0.5 / 175.0, 0.0, 1.0);
    vec3 fogC = waterColor(dir, h);
    vec3 mid = mix(le, lp, 0.5);
    float shaft = noise(vec2(mid.x * 0.045 + mid.z * 0.03 + t * 0.025, mid.z * 0.012 - mid.x * 0.006));
    fogC += vec3(0.18, 0.30, 0.28) * smoothstep(0.55, 0.85, shaft) * h;
    float fog = 1.0 - exp(-0.0075 * d);
    col = mix(col, fogC, fog);

    outColor.rgb = col;
}
