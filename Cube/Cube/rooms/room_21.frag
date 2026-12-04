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
    float len = min(length(ray), pattern == 9 ? 140.0 : 260.0);   // 방 밖 배경은 안개를 덜 (거인 실루엣이 안개에 다 묻히지 않게)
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
    const float jit = 0.5;   // 픽셀마다 흔들면 먼 줄기가 모래알처럼 지글거린다: 고정 (빛줄기 경계가 약간 계단져도 그림체엔 낫다)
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

// ---- 거목 껍질: 텍스처 4장 (bark1~4.jpg) 을 줄기에 둘러 반복 ----
//   줄기마다 주 텍스처(1 깊은 골 / 4 꼬인 섬유)와 자리(엇갈림)를 고르고, 군데군데 이끼 껍질(2)·밝은 껍질(3) 조각을 덧입힌다
uniform sampler2DArray barkArr;  // bark1~4.jpg, ground.jpg(4), road.jpg(5), planks.jpg(6), crate.jpg(7) (r21::draw 가 10번 자리에 묶는다)
const float TILE = 7.0;          // 텍스처 한 장이 덮는 크기 (m)

vec3 barkTex(int i, vec2 uv)
{
    return texture(barkArr, vec3(uv, float(i))).rgb;
}
float luma(vec3 c) { return dot(c, vec3(0.3, 0.55, 0.15)); }
// th = 줄기 둘레 각, y = 높이 (m), R0 = 줄기 고정 반지름 (줄기마다 하나: 씨앗으로도 쓴다)
vec3 barkColor(float th, float y, float R0)
{
    float K = max(1.0, floor(6.2832 * R0 / TILE + 0.5));                              // 둘레에 정수 장: 이음매 없음
    vec2 uv = vec2(th / 6.2832 * K, y / TILE);
    float seed = fract(sin(floor(R0 * 100.0 + 0.5) * 12.9898) * 43758.5);            // 줄기마다 다른 값 (픽셀마다 흔들리지 않게 반지름을 끊어 쓴다)
    int midx = seed < 0.55 ? 0 : 3;
    int pidx = fract(seed * 7.3) < 0.5 ? 1 : 2;
    vec2 off = vec2(floor(seed * 13.0), floor(seed * 37.0) * 0.37);
    vec2 cs = vec2(cos(th), sin(th)) * R0;
    vec2 nq = vec2(cs.x * 0.09 + y * 0.021, cs.y * 0.09 - y * 0.017);               // 둘레를 도는 이음매 없는 잡음 좌표 (조각 자리)

    vec3 c = barkTex(midx, uv + off);
    // 군데군데 다른 껍질 조각 (아래쪽일수록 잦다). 경계는 결의 밝기로 조금 흔들어 붓으로 덧칠한 듯
    float pn = noise(nq * 1.6 + 4.0 + seed * 3.0) + 0.25 * smoothstep(60.0, 0.0, y);
    vec3 b = barkTex(pidx, uv * 1.1 + off.yx);                                         // 미분이 갈리지 않게 분기 밖에서 읽는다
    if (pidx == 2) b *= vec3(0.9, 0.93, 0.8);                                          // 밝은 껍질은 숲 색으로 살짝
    c = mix(c, b, smoothstep(0.62, 0.72, pn + (luma(b) - luma(c)) * 0.15));
    return c * 1.05;
}

// ---- 먼 거인 실루엣: 숲 너머 안개 속에 선 거인 (몸 높이 1 기준 2D 거리) ----
float capsule(vec2 p, vec2 a, vec2 b, float r)
{
    vec2 pa = p - a, ba = b - a;
    return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)) - r;
}
// 굵기가 a 에서 ra, b 에서 rb 로 변하는 막대 (팔다리: 허벅지 굵고 종아리 가늘게)
float limb(vec2 p, vec2 a, vec2 b, float ra, float rb)
{
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h) - mix(ra, rb, h);
}
float smin(float a, float b, float k) { float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
// 거인 한 명 (2D 거리). p: 발 = (0, 0), 머리 꼭대기 = 1
//   W 몸 너비 (1 보통, 1.5 뚱뚱), st 걸음 (-1~1: 앞으로 내민 다리·반대로 흔드는 팔), raise 한 팔 들기, beast 긴 팔 짐승형, lean 숙임
float titanSd(vec2 p, float W, float st, float raise, float beast, float lean)
{
    p.x -= lean * p.y * p.y;                                                         // 위로 갈수록 숙인다
    float hr = mix(0.062, 0.075, step(1.3, W));                                      // 머리 (뚱뚱하면 크게)
    float d = length((p - vec2(0.012, 1.0 - hr * 1.15)) / vec2(hr * 0.92, hr * 1.15)) - 1.0;
    d *= hr;
    d = smin(d, limb(p, vec2(0.0, 0.79), vec2(0.008, 0.87), 0.034, 0.03), 0.015);     // 목
    // 몸통: 넓은 가슴 → 잘록한 허리 → 골반. 뚱뚱하면 배가 나온다
    float t = limb(p, vec2(0.0, 0.735), vec2(0.0, 0.64), 0.125 * W, 0.10 * W);
    t = smin(t, limb(p, vec2(-0.12 * W, 0.755), vec2(0.12 * W, 0.755), 0.045, 0.045), 0.04);   // 어깨
    t = smin(t, limb(p, vec2(0.0, 0.64), vec2(0.0, 0.52), 0.10 * W, 0.082 * W), 0.03);
    t = smin(t, limb(p, vec2(-0.045 * W, 0.49), vec2(0.045 * W, 0.49), 0.072 * W, 0.072 * W), 0.03);
    if (W > 1.3) t = smin(t, length(p - vec2(0.03, 0.56)) - 0.15, 0.04);
    d = smin(d, t, 0.02);
    // 다리 둘: 엉덩이 → 무릎 → 발목 (+발). 걸음 st 만큼 한쪽은 앞, 한쪽은 뒤
    for (int s = 0; s < 2; ++s) {
        float sg = s == 0 ? -1.0 : 1.0, sw = st * sg;
        vec2 hip = vec2(sg * 0.055 * W, 0.47), knee = vec2(sg * 0.06 * W + sw * 0.07, 0.25), ank = vec2(sg * 0.065 * W + sw * 0.13, 0.03);
        knee.x += sw > 0.0 ? 0.03 * sw : 0.0;                                          // 앞다리 무릎이 살짝 굽는다
        d = smin(d, limb(p, hip, knee, 0.068 * sqrt(W), 0.042 * sqrt(W)), 0.02);
        d = smin(d, limb(p, knee, ank, 0.042 * sqrt(W), 0.026), 0.015);
        d = min(d, limb(p, ank, ank + vec2(0.05, -0.02), 0.024, 0.018));               // 발
    }
    // 팔 둘: 어깨 → 팔꿈치 → 손목 (+손). 다리와 반대로 흔든다. 짐승형은 무릎 아래까지
    float reach = mix(1.0, 1.75, beast);
    for (int s = 0; s < 2; ++s) {
        float sg = s == 0 ? -1.0 : 1.0, sw = -st * sg;
        vec2 sh = vec2(sg * 0.15 * W, 0.74);
        vec2 el = sh + vec2(sg * 0.035 + sw * 0.05, -0.2 * reach);
        vec2 wr = el + vec2(sg * 0.01 + sw * 0.07, -0.18 * reach);
        if (s == 1 && raise > 0.5) { el = sh + vec2(0.1, 0.13); wr = el + vec2(0.07, 0.16); }   // 한 팔을 쳐든다
        d = smin(d, limb(p, sh, el, 0.044 * sqrt(W), 0.033 * sqrt(W)), 0.02);
        d = smin(d, limb(p, el, wr, 0.033 * sqrt(W), 0.024), 0.01);
        d = min(d, length((p - (wr + normalize(wr - el) * 0.035)) / vec2(0.028, 0.04)) * 0.028 - 0.028);   // 손
    }
    return d;
}
// 방향 d 의 거인: x = 덮임 (0~1), y = 테두리 (뒤 하늘빛이 비치는 가장자리). 숲 너머 지평선 둔덕 위에 선 무리 스물여섯
vec2 titans(vec3 d)
{
    float az = atan(d.z, d.x), el = asin(clamp(d.y, -1.0, 1.0));
    float m = 0.0, rim = 0.0;
    for (int i = 0; i < 26; ++i) {
        float fi = float(i);
        vec2 h = hash2(vec2(fi, 3.7)), h2 = hash2(vec2(fi, 9.1));
        float x0 = (fi + 0.5 + (h.x - 0.5) * 0.7) / 26.0 * 6.28318;
        float beast = (i == 7 || i == 20) ? 1.0 : 0.0;                                  // 긴 팔 짐승형 (무리에서 가장 크다)
        float H = beast > 0.5 ? 0.27 : mix(0.09, 0.19, h.y);
        float dx = mod(az - x0 + 3.14159, 6.28318) - 3.14159;
        if (abs(dx) > H * 0.6) continue;
        float W = beast > 0.5 ? 0.85 : (h2.x < 0.2 ? 1.5 : mix(0.85, 1.12, h2.y));
        float raise = beast < 0.5 && fract(h2.y * 7.0) < 0.15 ? 1.0 : 0.0;
        float lean = beast > 0.5 ? 0.2 : (h2.y - 0.5) * 0.25;
        float st = (fract(h2.x * 13.0) - 0.5) * 1.6;
        float ground = -0.012 + 0.01 * sin(x0 * 3.0);                                   // 지평선 둔덕
        vec2 p = vec2(dx * (h.x < 0.5 ? 1.0 : -1.0), el - ground) / H;
        float sd = titanSd(p, W, st, raise, beast, lean) * H;
        float c = 1.0 - smoothstep(-0.0012, 0.0018, sd);
        if (c > m) { m = c; rim = smoothstep(-0.006 * H / 0.15, 0.0, sd); }
    }
    return vec2(m, rim);
}

const vec3 TITANCOL = vec3(0.09, 0.08, 0.075);   // 짙은 그림자: 안개(atmosphere)를 지나면 회청록 실루엣이 된다
vec3 backdrop(vec3 d)
{
    if (d.y < -0.02) return mix(vec3(0.14, 0.16, 0.10), vec3(0.08, 0.10, 0.07), smoothstep(-0.02, -0.3, d.y));
    float az = atan(d.z, d.x) / 6.2832 + 0.5;
    vec3 c = mix(HAZE * 1.05, vec3(0.16, 0.24, 0.20), smoothstep(0.0, 0.4, d.y));
    vec2 tm = titans(d);
    // 먼 거목 기둥 세 겹: 멀수록 안개색에 가깝고 가늘다
    for (int k = 0; k < 3; ++k) {
        if (k == 2) c = mix(c, mix(TITANCOL, HAZE * 0.75, tm.y * 0.6), tm.x);   // 거인은 먼 기둥 두 겹 앞, 가장 가까운 기둥 뒤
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

// 땅 (방 바닥 윗면): 숲 바닥 텍스처(층 4) + 굽은 흙길(층 5). 길 모양은 room_21.cpp 의 roadX·roadHW 와 같다
float roadX(float z) { return 9.0 * sin(z / 38.0 + 0.4); }
float roadHW(float z) { return 5.5 + 9.0 * exp(-(z / 22.0) * (z / 22.0)); }
vec3 groundColor(vec2 xz)
{
    const float TG = 5.0;                                                              // 바닥 텍스처 한 장 = 5m
    float big = noise(xz * 0.045) * 0.6 + noise(xz * 0.13 + 7.0) * 0.4;                // 큰 얼룩 (반복 티를 가린다)
    vec2 rot = vec2(xz.x * 0.8 - xz.y * 0.6, xz.x * 0.6 + xz.y * 0.8);
    vec3 g = texture(barkArr, vec3(xz / TG, 4.0)).rgb;
    vec3 g2 = texture(barkArr, vec3(rot / (TG * 1.7) + 0.37, 4.0)).rgb;               // 돌려 크게 깐 한 장을 섞어 격자 반복을 흐린다
    g = mix(g, g2, smoothstep(0.4, 0.6, big));
    g *= mix(vec3(0.85, 0.9, 0.8), vec3(1.1, 1.05, 0.9), smoothstep(0.3, 0.7, noise(xz * 0.02 + 3.0)));   // 이끼 많은 곳 / 마른 곳
    // 흙길: 길 가운데 기준 좌표라 바퀴 자국이 길을 따라 굽는다. 가장자리는 잡음으로 풀에 번진다
    float rx = xz.x - roadX(xz.y);
    vec3 r = texture(barkArr, vec3(rx / 9.0 + 0.5, xz.y / 9.0, 5.0)).rgb * vec3(0.9, 0.92, 0.88);
    float edge = abs(rx) - roadHW(xz.y) + (noise(xz * 0.35) - 0.5) * 3.0;
    float onR = 1.0 - smoothstep(-1.2, 1.2, edge);
    return mix(g, r, onR) * 1.15;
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
        // 밑동(11)은 둘레 각도와 높이만 써서 골이 판뿌리를 따라 바깥으로 뻗게 한다 (반지름은 밑동 윗면 줄기 굵기로 고정: 위 줄기 관과 이어진다)
        // 판뿌리에서는 바깥으로 갈수록 높이를 깎아 (뿌리 길이를 따라) 무늬가 뿌리를 타고 흐른다
        float R0s = 0.2 * objScale.x;
        base = pattern == 12 ? barkColor(fVColor.x, fVColor.y, fVColor.z)
                             : barkColor(atan(oPos.z, oPos.x), rp.y - max(length(oPos.xz) - R0s, 0.0), R0s);
        q = vec2(atan(oPos.z, oPos.x) * 8.0, oPos.y);
    } else if (pattern == 15) {
        base = groundColor(rp.xz);                                                    // 둔덕 메쉬 = 땅
    } else if (pattern == 13 || pattern == 14) {
        // 널판(13): 면마다 긴 쪽으로 나뭇결이 가게 2.4m 한 장. 상자(14): 면 하나 = 상자 그림 한 장
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        if (pattern == 14) base = texture(barkArr, vec3(uv / sz + 0.5, 7.0)).rgb;
        else {
            if (sz.y > sz.x) uv = uv.yx;                                                // 결은 긴 쪽으로 (기둥은 세로 결)
            uv += vec2(fract(objScale.x * 7.31 + objScale.z * 3.17), fract(objScale.y * 5.13)) * 2.4;   // 판마다 다른 자리
            base = texture(barkArr, vec3(uv / 2.4, 6.0)).rgb;
        }
        base *= objColor;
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
    if (alpha < 0.99 || pattern == 6 || pattern == 7) { sceneMain(); return; }
    // 증강 물체 (모든 방 공용, render.cpp drawAugmentPickup): 받침 (0.16, 0.17, 0.2)·금빛 (1, 0.78, 0.3) 무늬 0. 다른 방과 똑같이 보이게 엔진 그대로
    if (pattern == 0 && (distance(objColor, vec3(0.16, 0.17, 0.2)) < 0.003 || distance(objColor, vec3(1.0, 0.78, 0.3)) < 0.003)) { sceneMain(); return; }   // 포털 막·특수 무늬는 엔진 그대로
    if (pattern == 9) {
        outColor = vec4(backdrop(roomDir(-normalize(viewPos - wPos))), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
    } else if (pattern == 8) leaf();
    else paint();
    atmosphere();
    outColor.rgb = toLinear(outColor.rgb);
}
