#version 330 core
#include "scene_lib.glsl"
// 21번 방 진격거 거목숲
//   무늬 8 = 잎 판: 얇은 상자(윗면·아랫면)에 잎 수십 장을 그리고 잎 바깥은 오려낸다 (discard).
//     objColor.r = 판마다 다른 씨앗, objColor.g = 뭉치 안쪽·아래쪽 그늘 (0.35 ~ 1)
//     해를 등진 쪽에서 보면 잎을 뚫고 나온 빛으로 노랗게 비친다
//   그 밖은 기본 장면 셰이더

vec2 hash2(vec2 p)
{
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return fract(sin(p) * 43758.5453);
}

void leaf()
{
    if (abs(oNormal.y) < 0.5) discard;                 // 판 옆면은 안 그린다
    vec2 q = oPos.xz;                                   // 판 위 좌표 (m. oPos 는 이미 크기를 곱한 값)
    vec2 half_ = objScale.xz * 0.5;
    float seed = objColor.r * 91.7;
    const float CELL = 1.1;                             // 잎 자리 (m). 거목 숲이라 잎을 크게: 수십 m 밖에서도 잎으로 읽힌다
    vec2 cell = floor(q / CELL);
    float best = -1.0, leafId = 0.0, along = 0.0, across = 0.0, width = 1.0;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i)
        for (int k = 0; k < 2; ++k) {                   // 한 자리에 잎 두 장
            vec2 c = cell + vec2(i, j);
            vec2 h = hash2(c + seed + float(k) * 17.3);
            vec2 h2 = hash2(c * 1.7 + seed + 3.1 + float(k) * 5.9);
            vec2 ctr = (c + 0.2 + 0.6 * h) * CELL;
            // 판 가장자리로 갈수록 잎이 드물어져 뭉치 윤곽이 들쭉날쭉하다
            vec2 rn = ctr / half_;
            float edge = dot(rn, rn) + 0.35 * (h2.y - 0.5);
            if (edge > 0.8) continue;
            float ang = h.x * 6.2832;
            vec2 d = q - ctr;
            float u = dot(d, vec2(cos(ang), sin(ang))), v = dot(d, vec2(-sin(ang), cos(ang)));
            float L = mix(1.6, 2.4, h2.x) * 0.5;           // 잎 길이의 절반 (잎 1.6~2.4m)
            float t = u / L;
            if (abs(t) > 1.0) continue;
            float w = 0.42 * L * pow(max(1.0 - t * t, 0.0), 0.75) * (1.0 - 0.25 * t);   // 잎 모양: 끝이 뾰족한 타원
            if (abs(v) > w) continue;
            float depth = h2.y;                             // 겹치면 위에 온 잎
            if (depth > best) { best = depth; leafId = h.y; along = t; across = v / max(w, 1e-3); width = w; }
        }
    if (best < 0.0) discard;

    // 잎 색: 잎마다 짙은 초록 ~ 노란 연두, 잎맥과 가장자리는 어둡게
    vec3 dark = vec3(0.07, 0.16, 0.05), mid = vec3(0.16, 0.30, 0.07), light = vec3(0.36, 0.48, 0.10);
    vec3 base = leafId < 0.5 ? mix(dark, mid, leafId * 2.0) : mix(mid, light, leafId * 2.0 - 1.0);
    base *= 1.0 - 0.35 * smoothstep(0.08, 0.0, abs(across)) * step(abs(along), 0.9);   // 가운데 잎맥
    base *= 1.0 - 0.3 * smoothstep(0.6, 1.0, abs(across));                             // 가장자리
    base *= 0.85 + 0.3 * noise(q * 9.0 + seed);
    float ao = objColor.g;

    vec3 N = normalize(wNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - wPos);
    float sh = shadowFactor(N, L);
    float wrap = clamp(dot(N, L) * 0.6 + 0.4, 0.0, 1.0);                 // 잎은 얇아 뒤쪽도 조금 밝다
    float back = pow(clamp(dot(-V, L), 0.0, 1.0), 3.0) * (1.0 - max(dot(N, V), 0.0) * 0.3);   // 역광에 비치는 빛
    vec3 amb = mix(groundAmb, skyAmb, N.y * 0.5 + 0.5);
    vec3 col = base * (amb * 0.9 + sunColor * wrap * sh) * ao;
    col += base * vec3(1.1, 1.25, 0.45) * sunColor * back * sh * 1.6 * mix(0.5, 1.0, ao);
    vec3 H = normalize(L + V);
    col += sunColor * pow(max(dot(N, H), 0.0), 40.0) * 0.12 * sh * ao;    // 잎 표면 윤기

    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        col += base * lightCol[i] * fall * fall / (1.0 + 0.05 * d * d) * (0.5 + 0.5 * abs(dot(N, lv / d)));
    }

    float fog = 1.0 - exp(-fogDensity * length(viewPos - wPos));
    col = mix(col, fogColor, fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}

// ---- 숲 공기: 높이 안개 + 덮개 틈으로 내리꽂는 빛줄기 + 바닥 얼룩빛 ----
// 방은 큐브 안에서 돌아가 있을 수 있어 wPos 대신 방 좌표(roomInv 로 되돌린 값)로 높이를 잰다
uniform mat4 roomInv;            // r21::draw() 가 넣는다: inverse(roomToWorld())
const float CANOPY = 128.0;      // 이 높이에서 해 쪽으로 덮개 틈을 찾는다

float gapAt(vec3 p, vec3 sun)    // 1 = 이 점까지 해가 덮개 틈으로 들어온다
{
    if (p.y > CANOPY - 10.0) return 1.0;
    vec2 q = p.xz + sun.xz * ((CANOPY - p.y) / max(sun.y, 0.25));
    float n = noise(q / 15.0) * 0.65 + noise(q / 5.5 + 7.3) * 0.35;
    return smoothstep(0.6, 0.74, n);
}

const float FOG0 = 0.0055, FOGH = 35.0, FOGMIN = 0.0007;   // 바닥 안개 농도, 옅어지는 높이(m), 위쪽 최소 농도
const vec3 HAZE = vec3(0.20, 0.25, 0.18);                    // 그늘진 초록 회색 안개

void atmosphere()
{
    vec3 rp = (roomInv * vec4(wPos, 1.0)).xyz;
    vec3 rv = (roomInv * vec4(viewPos, 1.0)).xyz;
    vec3 sun = normalize(mat3(roomInv) * sunDir);
    vec3 col = outColor.rgb;
    vec3 ray = rp - rv;
    float len = min(length(ray), 260.0);
    vec3 dir = ray / max(length(ray), 1e-3);

    if (pattern == 8) {
        // 잎 판은 여러 겹 겹쳐 그려져 비싸다: 빛줄기 없이 높이 안개만 식으로 (농도를 높이로 적분)
        float y0 = max(rv.y, 0.0), y1 = max(rv.y + dir.y * len, 0.0);
        float e = abs(y1 - y0) < 0.5 ? exp(-0.5 * (y0 + y1) / FOGH)
                                     : FOGH * (exp(-y0 / FOGH) - exp(-y1 / FOGH)) / (y1 - y0);
        float T = exp(-(FOG0 * e + FOGMIN) * len);
        outColor.rgb = col * T + HAZE * (1.0 - T);
        return;
    }

    col *= mix(0.5, 1.12, gapAt(rp + vec3(0.0, 0.3, 0.0), sun));       // 땅·줄기의 햇빛 얼룩

    const int N = 12;
    float ds = len / float(N);
    float phase = 0.25 + 1.0 * pow(max(dot(dir, sun), 0.0), 8.0);      // 해 쪽을 볼수록 빛줄기가 환하다
    float T = 1.0;
    vec3 scat = vec3(0.0);
    float jit = hash(gl_FragCoord.xy);
    for (int i = 0; i < N; ++i) {
        vec3 s = rv + dir * (ds * (float(i) + jit));
        float a = 1.0 - exp(-(FOG0 * exp(-max(s.y, 0.0) / FOGH) + FOGMIN) * ds);
        scat += T * a * (HAZE + sunColor * gapAt(s, sun) * phase * 1.3);
        T *= 1.0 - a;
    }
    outColor.rgb = col * T + scat;
}

void main()
{
    if (pattern == 8) leaf(); else sceneMain();
    if (alpha >= 1.0) atmosphere();
}
