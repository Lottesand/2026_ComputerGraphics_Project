#version 330 core
#include "scene_lib.glsl"
// 21번 방 진격거 거목숲: 애니 배경 그림처럼 칠한다 (방 스타일 FLAT = 엔진 후처리 없음. 방 20 과 같은 방식)
//   - 빛은 부드러운 두 단: 해 드는 면은 노란 카키, 그늘은 청록 (애니 배경의 차가운 그늘)
//   - 무늬 11 = 거목 껍질: 깊고 긴 세로 골이 굽이치며 갈라졌다 합쳐진다. 골은 어둡게, 등은 밝게 (화면 미분으로 요철)
//   - 무늬 8 = 잎 판: 잎을 그리고 잎 바깥은 오려낸다. 역광이면 연두로 비친다
//   - 무늬 9 = 방 밖 배경: 청록 안개 속 먼 거목 기둥 세 겹, 위는 잎 덮개와 빛 틈
//   - 공기: 바닥에 깔리는 청록 안개 + 덮개 틈으로 내리꽂는 빛줄기, 땅·줄기에 햇빛 얼룩
//   모든 색은 화면 색으로 고르고 마지막에 toLinear (FLAT 은 끝에 pow(1/2.2))

in vec3 fVColor;                 // 무늬 12 (줄기 관): 줄기 축 기준 좌표
uniform mat4 roomInv;            // r21::draw() 가 넣는다: inverse(roomToWorld()). 방이 큐브 안에서 돌아가 있어도 방 좌표로 칠한다
const float PIX = 0.0028;         // 1m 앞 픽셀 하나의 크기 (m). 시야 90도·세로 720 기준
vec3 toLinear(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }
vec3 roomPos(vec3 w) { return (roomInv * vec4(w, 1.0)).xyz; }
vec3 roomDir(vec3 w) { return normalize(mat3(roomInv) * w); }

const vec3 SHADE = vec3(0.40, 0.52, 0.52);     // 그늘 빛 (청록)
const vec3 LIT = vec3(1.12, 1.04, 0.80);       // 해 드는 빛 (노란 카키)
const vec3 HAZE = vec3(0.23, 0.33, 0.29);      // 숲 공기 (청록 안개)
const vec3 SHAFT = vec3(1.0, 0.94, 0.66);      // 빛줄기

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
    float wrap = clamp(dot(N, L) * 0.6 + 0.4, 0.0, 1.0) * sh;
    float back = pow(clamp(dot(-V, L), 0.0, 1.0), 3.0) * sh;       // 역광에 비치는 빛
    vec3 col = base * mix(SHADE * 0.8, LIT, smoothstep(0.25, 0.45, wrap)) * mix(0.55, 1.0, ao);
    col += base * vec3(1.2, 1.4, 0.4) * step(0.35, back) * 0.9 * ao;
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        col += base * lightCol[i] * clamp(1.0 - d / lightRange[i], 0.0, 1.0) * 0.25;
    }
    outColor = vec4(col, 1.0);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}

// ---- 숲 공기: 높이 안개 + 덮개 틈으로 내리꽂는 빛줄기 + 바닥 얼룩빛 ----
const float CANOPY = 128.0;      // 이 높이에서 해 쪽으로 덮개 틈을 찾는다

float gapAt(vec3 p, vec3 sun)    // 1 = 이 점까지 해가 덮개 틈으로 들어온다
{
    if (p.y > CANOPY - 10.0) return 1.0;
    vec2 q = p.xz + sun.xz * ((CANOPY - p.y) / max(sun.y, 0.25));
    return smoothstep(0.6, 0.72, noise(q / 11.0));
}

const float FOG0 = 0.0055, FOGH = 35.0, FOGMIN = 0.0007;   // 바닥 안개 농도, 옅어지는 높이(m), 위쪽 최소 농도

// 안개·빛줄기: outColor.rgb (화면 색) 위에 덮는다
void atmosphere()
{
    vec3 rp = roomPos(wPos), rv = roomPos(viewPos);
    vec3 sun = roomDir(sunDir);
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

    const int N = 8;
    float ds = len / float(N);
    float phase = 0.25 + 1.0 * pow(max(dot(dir, sun), 0.0), 8.0);      // 해 쪽을 볼수록 빛줄기가 환하다
    float T = 1.0;
    vec3 scat = vec3(0.0);
    float jit = hash(gl_FragCoord.xy);
    for (int i = 0; i < N; ++i) {
        vec3 s = rv + dir * (ds * (float(i) + jit));
        float a = 1.0 - exp(-(FOG0 * exp(-max(s.y, 0.0) / FOGH) + FOGMIN) * ds);
        scat += T * a * (HAZE + SHAFT * gapAt(s, sun) * phase * 0.9);
        T *= 1.0 - a;
    }
    outColor.rgb = col * T + scat;
}

vec3 saturateCol(vec3 c, float k) { float l = dot(c, vec3(0.299, 0.587, 0.114)); return max(mix(vec3(l), c, k), 0.0); }

// 높이 h 로 법선을 흔든다 (탄젠트 없이 화면 미분으로)
vec3 bump(vec3 N, float h)
{
    vec3 dpx = dFdx(wPos), dpy = dFdy(wPos);
    vec3 r1 = cross(dpy, N), r2 = cross(N, dpx);
    float det = dot(dpx, r1);
    vec3 g = sign(det) * (dFdx(h) * r1 + dFdy(h) * r2);
    return normalize(abs(det) * N - g);
}

// 거목 껍질: lp = 줄기 축 기준 좌표 (x, z 둘레, y 높이 m). 둘레당 골 수가 정수라 이음매가 없다
//   굵은 골(26) → 가는 골(71) → 섬유 결(240) → 가로 잔금·이끼 점. 가는 무늬는 화면에서 한 픽셀보다 촘촘해지면 흐려 깜빡이지 않게
vec3 barkColor(inout vec3 N, vec3 lp)
{
    float r = max(length(lp.xz), 0.1);
    float th = atan(lp.z, lp.x);
    float y = lp.y;
    float dth = length(viewPos - wPos) * PIX / r;                                     // 픽셀 하나가 덮는 각 (거리로 셈: fwidth 보다 훨씬 싸다)
    vec2 cs = vec2(cos(th), sin(th)) * 6.0;                                            // 둘레를 도는 이음매 없는 좌표
    float warp = noise(cs * 0.35 + vec2(y * 0.035, 0.0)) * 9.0 + noise(cs * 1.2 + vec2(0.0, y * 0.11)) * 2.5;   // 높이 따라 골이 굽이치고 꼬인다
    float s1 = 0.5 + 0.5 * sin(th * 26.0 + warp + 0.8 * sin(y * 0.07 + th * 3.0));
    float s2 = 0.5 + 0.5 * sin(th * 71.0 + warp * 2.1 + noise(vec2(th * 12.0, y * 0.2)) * 2.0);
    float f2 = 1.0 - smoothstep(0.5, 1.2, dth * 71.0);
    float s3 = 0.5 + 0.5 * sin(th * 240.0 + warp * 3.3 + noise(vec2(th * 40.0, y * 0.4)) * 3.0);
    float f3 = 1.0 - smoothstep(0.5, 1.2, dth * 240.0);
    float wid = 0.78 + 0.16 * noise(cs * 2.0 + vec2(y * 0.04, 1.0));
    float crev = smoothstep(wid, 0.99, s1) + smoothstep(0.88, 1.0, s2) * 0.45 * noise(cs * 3.0 + vec2(0.0, y * 0.1)) * f2;
    crev = min(crev, 1.0);
    float ridge = 1.0 - s1;
    float crack = smoothstep(0.78, 0.86, noise(vec2(th * 90.0, y * 1.2))) * (1.0 - crev) * f3;   // 등 위 가로 잔금
    float fiber = (s3 - 0.5) * f3;
    N = bump(N, (ridge * 0.3 - crev * 0.7 + fiber * 0.12 - crack * 0.1) * 0.6);

    vec3 body = vec3(0.40, 0.36, 0.22), dark = vec3(0.09, 0.08, 0.05), top = vec3(0.58, 0.53, 0.32);
    vec3 c = mix(body, top, ridge * ridge * 0.7);
    c *= 1.0 + fiber * 0.22;
    c = mix(c, vec3(0.30, 0.38, 0.17), smoothstep(0.55, 0.8, noise(cs * 0.6 + vec2(0.0, y * 0.03) + 3.0)) * 0.6);   // 이끼 띠
    float spot = smoothstep(0.72, 0.8, noise(vec2(th * 30.0, y * 0.9) + 11.0)) * f2;  // 지의류 점
    c = mix(c, vec3(0.62, 0.64, 0.48), spot * 0.5 * (1.0 - crev));
    c = mix(c, dark * 1.4, crack * 0.6);
    return mix(c, dark, crev);
}

// 방 밖 배경 (무늬 9): 보는 방향 d (방 좌표)
vec3 backdrop(vec3 d)
{
    if (d.y < -0.02) return mix(vec3(0.14, 0.16, 0.10), vec3(0.08, 0.10, 0.07), smoothstep(-0.02, -0.3, d.y));
    float az = atan(d.z, d.x) / 6.2832 + 0.5;
    vec3 c = mix(HAZE * 1.05, vec3(0.16, 0.24, 0.20), smoothstep(0.0, 0.4, d.y));
    // 먼 거목 기둥 세 겹: 멀수록 안개색에 가깝고 가늘다
    for (int k = 0; k < 3; ++k) {
        float K = float(18 + k * 11);
        float a = az * K;
        float cell = mod(floor(a), K);
        float h = hash(vec2(cell, float(k) * 7.3));
        if (h > 0.7) continue;
        float w = 0.10 + 0.22 * hash(vec2(cell + 3.1, float(k)));
        float x = abs(fract(a) - 0.5 + (hash(vec2(cell, 9.0)) - 0.5) * 0.4);
        float m = 1.0 - smoothstep(w - 0.02, w, x);
        vec3 tc = k == 0 ? HAZE * 0.82 : (k == 1 ? HAZE * 0.6 : vec3(0.08, 0.12, 0.09));
        tc *= 1.0 + 0.6 * (fract(a) - 0.5);                                               // 한쪽이 조금 밝은 둥근 기둥
        c = mix(c, tc, m * (1.0 - smoothstep(0.25, 0.6, d.y)));
    }
    // 위: 잎 덮개 덩어리와 빛 틈
    if (d.y > 0.2) {
        vec2 q = d.xz / d.y * 4.0;
        float n = noise(q) * 0.65 + noise(q * 2.7 + 5.0) * 0.35;
        vec3 can = mix(vec3(0.10, 0.16, 0.08), vec3(0.22, 0.32, 0.13), smoothstep(0.35, 0.6, n));
        can = mix(can, vec3(0.80, 0.84, 0.58), smoothstep(0.7, 0.78, n));
        c = mix(c, can, smoothstep(0.2, 0.45, d.y));
    }
    return c;
}

// 땅 (방 바닥 윗면): 짙은 흙과 이끼 풀
vec3 groundColor(vec2 xz)
{
    float n = noise(xz * 0.07) * 0.6 + noise(xz * 0.3) * 0.4;
    vec3 c = mix(vec3(0.20, 0.17, 0.10), vec3(0.24, 0.31, 0.14), smoothstep(0.35, 0.65, n));
    float f = 1.0 - smoothstep(0.15, 0.4, length(viewPos - wPos) * PIX * 4.0);         // 가까울 때만 잔무늬
    float litter = smoothstep(0.62, 0.7, noise(xz * 3.1));                             // 마른 잎·잔가지
    float blade = noise(vec2(xz.x * 14.0, xz.y * 3.0)) * noise(vec2(xz.y * 14.0, xz.x * 3.0));   // 풀잎 결
    c = mix(c, vec3(0.36, 0.28, 0.14), litter * 0.5 * f);
    c *= 0.85 + 0.3 * mix(0.5, blade * 2.0, f);
    return c * (0.9 + 0.2 * noise(xz * 0.9));
}

void paint()
{
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 rp = roomPos(wPos);
    vec3 rn = roomDir(N);
    vec3 sun = roomDir(sunDir);
    vec3 base;
    vec2 q = abs(rn.y) > 0.5 ? rp.xz : (abs(rn.x) > 0.5 ? rp.zy : rp.xy);
    if (pattern == 11 || pattern == 12) {
        vec3 lp = pattern == 12 ? fVColor : vec3(oPos.x, rp.y, oPos.z);
        base = barkColor(N, lp);
        q = vec2(atan(oPos.z, oPos.x) * 8.0, oPos.y);
    } else if (pattern == 5) {
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        base = saturateCol(base * vec3(0.95, 1.0, 0.82), 0.9);
    } else if (texLayer >= 0) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        vec2 tc = texScale > 0.0 ? uv / texScale : uv / sz + 0.5;
        base = mix(objColor, objColor * texture(albedoTex, vec3(tc, float(texLayer))).rgb, 0.4);
    } else {
        base = objColor;
    }
    if (pattern < 11 && pattern != 5 && rn.y > 0.5 && rp.y < 0.3 && objScale.x > 60.0) base = groundColor(rp.xz);

    // 붓결: 긴 붓 자국 얼룩
    float stroke = noise(vec2(dot(q, vec2(0.8, 0.6)) * 0.3, dot(q, vec2(-0.6, 0.8)) * 2.2));
    base *= 0.9 + 0.18 * stroke;

    // 빛: 부드러운 두 단. 덮개 밑은 틈으로 든 햇빛만 (얼룩)
    vec3 L = normalize(sunDir);
    float lit = max(dot(N, L), 0.0) * shadowFactor(N, L) * gapAt(rp + rn * 0.3, sun);
    vec3 light = mix(SHADE, LIT, smoothstep(0.15, 0.32, lit));
    light *= 0.88 + 0.16 * clamp(rn.y, 0.0, 1.0);
    vec3 col = base * light;
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        col += base * lightCol[i] * fall * max(dot(N, lv / d), 0.0) * 0.35;
    }
    col += objColor * emissive;
    outColor = vec4(col, 1.0);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}

void main()
{
    if (alpha < 0.99 || pattern == 6 || pattern == 7) { sceneMain(); return; }   // 포털 막·특수 무늬는 엔진 그대로
    if (pattern == 9) {
        outColor = vec4(backdrop(roomDir(-normalize(viewPos - wPos))), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
    } else if (pattern == 8) leaf();
    else paint();
    atmosphere();
    outColor.rgb = toLinear(outColor.rgb);
}
