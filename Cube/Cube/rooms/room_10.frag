#version 330 core
#include "scene_lib.glsl"
// 10번 방: 호그와트 밤. 바깥 해 대신 약한 달빛(그림자는 해 그림자 지도), 아래는 촛불·벽난로의 주황, 위로 갈수록 남색.
// 무늬: 20 촛불 불꽃(흔들림) · 18 마법 천장(밤하늘·구름·별) · 19 스테인드글라스 창(달빛) · 외벽 큰 상자(objScale > 150)는 사암 벽돌·요크석 판석

float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { s += a * noise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return s;
}

uniform float roomTime;
uniform mat3 worldToRoom;   // 월드 방향 → 방 방향 (큐브가 돌아간 만큼 되돌림)

const vec3 CANDLE = vec3(1.0, 0.66, 0.34);
const vec3 NIGHT = vec3(0.106, 0.137, 0.25);     // #1B2340

// 면 위 2D 좌표 (법선에 맞는 평면)
vec2 faceUV(vec3 N, vec3 p) { return abs(N.y) > 0.5 ? p.xz : (abs(N.x) > 0.5 ? p.zy : p.xy); }

// 마법 천장: 눈에서 본 방향으로 칠한 하늘 (스카이박스처럼 천장과 벽 띠가 이음새 없이 이어진다)
float hash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
vec3 skyDome(vec3 d)
{
    float up = abs(d.y);            // 방이 돌아가므로 위아래 없는 파란 돔: 어느 쪽을 봐도 같은 밤하늘
    vec3 col = mix(vec3(0.10, 0.12, 0.26), vec3(0.035, 0.05, 0.13), pow(up, 0.6));    // 수평선 쪽이 밝은 남색 → 꼭대기는 짙은 밤
    // 별: 방향을 3D 격자로 나눠 칸마다 하나 (어느 면에서 봐도 같은 하늘)
    for (int l = 0; l < 2; ++l) {
        float N = l == 0 ? 70.0 : 140.0;
        vec3 c = d * N, id = floor(c);
        float h = hash3(id + float(l) * 31.0);
        vec3 sp = id + 0.5 + (vec3(hash3(id + 1.3), hash3(id + 2.7), hash3(id + 4.1)) - 0.5) * 0.6;
        float dist = length(c - sp);
        float on = step(l == 0 ? 0.93 : 0.85, h) * smoothstep(0.16, 0.0, dist);
        on *= 0.6 + 0.4 * sin(roomTime * (1.0 + 3.0 * hash3(id + 9.0)) + h * 50.0);
        col += mix(vec3(0.8, 0.85, 1.0), vec3(1.0, 0.9, 0.75), hash3(id + 5.5)) * on * (l == 0 ? 2.2 : 1.0);
    }
    // 은하수 띠
    float band = exp(-pow(dot(d, normalize(vec3(0.6, 0.2, -0.77))) / 0.16, 2.0));
    vec2 bq = vec2(dot(d, vec3(0.77, 0.0, 0.6)), d.y) * 7.0;   // 각도(atan) 대신 직교 좌표: 꼭대기에서 방사형 줄이 안 생긴다
    col += vec3(0.22, 0.22, 0.32) * band * smoothstep(0.35, 0.8, fbm(bq)) * up;
    // 달 + 달무리
    vec3 md = normalize(vec3(38.0, 119.0, -42.0));
    float ca = dot(d, md), ang = acos(clamp(ca, -1.0, 1.0)), R = 0.05;
    col += vec3(0.5, 0.56, 0.78) * exp(-max(ang - R, 0.0) / 0.1) * 0.35;
    if (ang < R + 0.01) {
        vec3 tx = normalize(cross(md, vec3(0, 1, 0))), ty = cross(tx, md);
        vec2 m = vec2(dot(d, tx), dot(d, ty)) / R;
        float maria = smoothstep(0.45, 0.7, fbm(m * 2.2 + 4.0));
        float crater = smoothstep(0.5, 0.75, fbm(m * 6.0 + 9.0));
        vec3 moon = vec3(0.97, 0.95, 0.86) * (1.0 - 0.3 * maria - 0.1 * crater) * (0.85 + 0.15 * sqrt(max(1.0 - dot(m, m), 0.0)));
        col = mix(col, moon * 1.15, smoothstep(R, R - 0.003, ang));
    }
    // 구름: 하늘 평면에 투영한 fbm 이 천천히 흐른다. 달빛을 받은 가장자리가 밝다
    vec2 cq = d.xz / (abs(d.y) + 0.25) * 1.6 + vec2(roomTime * 0.01, roomTime * 0.004);
    float cl = fbm(cq + vec2(3.0, 7.0));
    float cover = smoothstep(0.48, 0.78, cl);
    vec3 cloudCol = mix(vec3(0.13, 0.14, 0.25), vec3(0.42, 0.45, 0.62), smoothstep(0.55, 0.9, cl) * (0.5 + 0.5 * max(dot(d, md), 0.0)));
    col = mix(col, cloudCol, cover * 0.85);
    return col;
}

// 요크석 판석: 줄마다 높이가 다르고, 판마다 폭·색·얼룩이 다르다. 모서리는 닳아 어둡고 줄눈은 깊다. 가끔 금
vec3 flagstone(vec2 q)
{
    float rowH = 2.1;
    float r = floor(q.y / rowH);
    float w = 2.0 + 1.4 * hash(vec2(r, 9.7));
    float x = q.x + hash(vec2(r, 3.1)) * 7.0;
    vec2 id = vec2(floor(x / w), r);
    vec2 f = vec2(fract(x / w), fract(q.y / rowH));
    float h1 = hash(id), h2 = hash(id + 17.3);
    vec3 col = mix(vec3(0.50, 0.45, 0.37), vec3(0.70, 0.64, 0.53), h1);
    col = mix(col, vec3(0.58, 0.56, 0.52), h2 * 0.45);
    col *= 0.82 + 0.3 * fbm(q * 0.9 + id * 3.1);
    col *= 1.0 - 0.2 * smoothstep(0.55, 0.8, fbm(q * 0.22 + id));
    col *= 0.94 + 0.12 * noise(q * 9.0);                             // 잔 결
    vec2 e = min(f, 1.0 - f) * vec2(w, rowH);
    float ed = min(e.x, e.y) + 0.04 * (noise(q * 5.0) - 0.5);
    col *= 1.0 - 0.28 * (1.0 - smoothstep(0.0, 0.35, ed));            // 닳은 모서리
    col = mix(col, vec3(0.10, 0.085, 0.07), 1.0 - smoothstep(0.025, 0.07, ed));   // 줄눈
    float cr = abs(noise(q * 1.1 + id * 5.0) - 0.5);
    col *= 1.0 - 0.4 * (1.0 - smoothstep(0.0, 0.018, cr)) * step(0.65, h2);    // 금
    return col;
}

// 시계탑 천문시계 (무늬 22): 『아즈카반의 죄수』 시계탑처럼 뒤에서 빛이 비치는 청록 유리 판 + 여러 겹 쇠 테,
// 바깥 띠의 로마 숫자, 칸살, 작은 보조 문자판 둘, 가운데 별 장식, 쇠 바늘. uv 는 -1~1 (원 밖은 버린다)
float sdSeg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)); }
float romanGlyph(vec2 p, int code, float w, float h)     // code 1 I, 2 V, 3 X
{
    if (code == 1) return sdSeg(p, vec2(0, -h), vec2(0, h));
    if (code == 2) return min(sdSeg(p, vec2(-w, h), vec2(0, -h)), sdSeg(p, vec2(w, h), vec2(0, -h)));
    return min(sdSeg(p, vec2(-w, h), vec2(w, -h)), sdSeg(p, vec2(w, h), vec2(-w, -h)));
}
int romanCode(int hour, int k)   // hour 1~12 의 k 번째 글자 (0 이면 없음)
{
    int c0 = 0, c1 = 0, c2 = 0, c3 = 0;
    if (hour == 1) c0 = 1; else if (hour == 2) { c0 = 1; c1 = 1; } else if (hour == 3) { c0 = 1; c1 = 1; c2 = 1; }
    else if (hour == 4) { c0 = 1; c1 = 2; } else if (hour == 5) c0 = 2; else if (hour == 6) { c0 = 2; c1 = 1; }
    else if (hour == 7) { c0 = 2; c1 = 1; c2 = 1; } else if (hour == 8) { c0 = 2; c1 = 1; c2 = 1; c3 = 1; }
    else if (hour == 9) { c0 = 1; c1 = 3; } else if (hour == 10) c0 = 3; else if (hour == 11) { c0 = 3; c1 = 1; } else { c0 = 3; c1 = 1; c2 = 1; }
    return k == 0 ? c0 : (k == 1 ? c1 : (k == 2 ? c2 : c3));
}
float ringLine(float r, float rc, float w) { return 1.0 - smoothstep(w, w + 0.004, abs(r - rc)); }
vec3 clockFace(vec2 uv, vec3 glass)
{
    const float PI2 = 6.2831853;
    float r = length(uv);
    float ang = atan(uv.x, uv.y);                                        // 12시 = 0, 시계 방향 +
    glass *= 0.9 + 0.2 * hash(vec2(floor(ang / (PI2 / 12.0)), floor(r * 4.0)));      // 유리 칸마다 두께가 달라 밝기가 조금씩 다르다
    // 유리 뒤 톱니바퀴 그림자 (영화처럼 안에서 보면 기계가 비친다): 흐릿하게, 이웃끼리 반대로 돈다
    for (int g = 0; g < 4; ++g) {
        vec2 gc = g == 0 ? vec2(-0.32, 0.28) : (g == 1 ? vec2(0.36, 0.22) : (g == 2 ? vec2(0.05, -0.36) : vec2(-0.30, -0.42)));
        float gr = g == 0 ? 0.3 : (g == 1 ? 0.24 : (g == 2 ? 0.34 : 0.18));
        float teeth = g == 1 ? 14.0 : (g == 3 ? 10.0 : 18.0);
        vec2 q = uv - gc;
        float a = atan(q.y, q.x) + roomTime * (g % 2 == 0 ? 0.25 : -0.31) * (0.3 / gr);
        float rq = length(q);
        float rim = gr + 0.035 * step(0.0, cos(a * teeth));
        float body = 1.0 - smoothstep(rim - 0.02, rim + 0.02, rq);
        float hole = smoothstep(gr * 0.55, gr * 0.62, rq) + (1.0 - smoothstep(0.03, 0.05, abs(mod(a, PI2 / 5.0) - PI2 / 10.0) * rq)) * step(rq, gr * 0.6);
        body *= clamp(hole, 0.0, 1.0) + (1.0 - smoothstep(0.05, 0.07, rq));
        glass *= 1.0 - 0.45 * clamp(body, 0.0, 1.0);
    }
    vec3 col = glass;
    vec3 iron = vec3(0.07, 0.09, 0.11), bronze = vec3(0.62, 0.44, 0.22);
    float bevel = 0.75 + 0.5 * dot(normalize(uv + 1e-4), vec2(-0.55, 0.83));   // 테의 볼록한 면: 왼쪽 위가 밝다
    // 칸살: 안쪽 원 사이를 12 갈래 쇠 살이 나눈다
    float sec = PI2 / 12.0;
    float da = abs(mod(ang + sec * 0.5, sec) - sec * 0.5) * r;
    col = mix(col, iron, (1.0 - smoothstep(0.012, 0.018, da)) * step(0.3, r) * step(r, 0.7));
    // 쇠 테 여러 겹 (일부는 청동)
    float rings = max(max(ringLine(r, 0.3, 0.012), ringLine(r, 0.52, 0.008)), max(ringLine(r, 0.7, 0.014), ringLine(r, 0.985, 0.02)));
    col = mix(col, iron * bevel * 1.6, rings);
    col = mix(col, bronze * bevel * (0.8 + 0.4 * noise(uv * 40.0)), max(ringLine(r, 0.86, 0.012), ringLine(r, 0.955, 0.006)));
    // 바깥 청동 테 + 리벳 (10도마다)
    if (r > 0.965) {
        col = bronze * 0.7 * bevel * (0.85 + 0.3 * noise(uv * 50.0));
        float sr = PI2 / 36.0;
        float dr = length(vec2((mod(ang + sr * 0.5, sr) - sr * 0.5) * r, r - 0.983));
        col = mix(col, bronze * 1.5, 1.0 - smoothstep(0.006, 0.009, dr));
    }
    // 바깥 띠 (0.86~0.95): 짙은 쇠 바탕에 청동 로마 숫자
    if (r > 0.872 && r < 0.948) {
        col = mix(iron * 1.4, col, 0.25);
        float best = 1e3;
        for (int i = 1; i <= 12; ++i) {
            float a = float(i) * sec;
            float d = mod(ang - a + PI2 * 1.5, PI2) - PI2 * 0.5;
            if (abs(d) > sec * 0.5) continue;
            vec2 p = vec2(d * 0.91, r - 0.91);                          // 글자 좌표: 가로 = 둘레, 세로 = 바깥쪽
            int n = 0;
            for (int k = 0; k < 4; ++k) if (romanCode(i, k) > 0) n++;
            float W = 0.026;
            for (int k = 0; k < 4; ++k) {
                int c = romanCode(i, k);
                if (c == 0) continue;
                best = min(best, romanGlyph(p - vec2((float(k) - float(n - 1) * 0.5) * W * 1.15, 0.0), c, W * 0.42, 0.026));
            }
            float hw = float(n) * W * 0.6;                              // half 는 GLSL 예약어 (AMD·Intel 은 컴파일 실패)
            best = min(best, min(sdSeg(p, vec2(-hw, 0.03), vec2(hw, 0.03)), sdSeg(p, vec2(-hw, -0.03), vec2(hw, -0.03))));
        }
        col = mix(col, bronze * 1.3, 1.0 - smoothstep(0.0045, 0.0075, best));
    }
    // 분 눈금 (0.70~0.86 띠 바깥쪽)
    float sm = PI2 / 60.0;
    float dm = abs(mod(ang + sm * 0.5, sm) - sm * 0.5) * r;
    col = mix(col, iron, (1.0 - smoothstep(0.003, 0.006, dm)) * step(0.80, r) * step(r, 0.855));
    col = mix(col, bronze, (1.0 - smoothstep(0.006, 0.01, da)) * step(0.74, r) * step(r, 0.855));
    // 보조 문자판 둘 (천문시계): 자기 눈금과 빨리 도는 바늘
    for (int j = 0; j < 2; ++j) {
        vec2 c = j == 0 ? vec2(0.0, -0.42) : vec2(0.0, 0.41);
        float R = j == 0 ? 0.15 : 0.1;
        vec2 q = uv - c;
        float rq = length(q), aq = atan(q.x, q.y);
        if (rq < R + 0.015) {
            col = mix(col, vec3(0.05, 0.10, 0.14), step(rq, R) * 0.6);
            float s2 = PI2 / 24.0;
            float d2 = abs(mod(aq + s2 * 0.5, s2) - s2 * 0.5) * rq;
            col = mix(col, bronze, (1.0 - smoothstep(0.003, 0.005, d2)) * step(R * 0.78, rq) * step(rq, R));
            col = mix(col, iron, ringLine(rq, R, 0.008));
            float ah = roomTime * (j == 0 ? 0.9 : -0.5);
            col = mix(col, bronze * 1.2, 1.0 - smoothstep(0.004, 0.007, sdSeg(q, vec2(0), vec2(sin(ah), cos(ah)) * R * 0.85)));
        }
    }
    // 가운데 8 갈래 별 장식
    float star = 0.13 * (0.55 + 0.45 * pow(abs(cos(ang * 4.0)), 6.0));
    col = mix(col, bronze * (0.9 + 0.3 * noise(uv * 60.0)), 1.0 - smoothstep(star, star + 0.006, r));
    // 바늘: 분침 1분에 한 바퀴, 시침은 그 1/12. 끝이 마름모, 반대쪽에 균형추
    float am = roomTime * PI2 / 60.0 + 1.3, ah = am / 12.0 + 2.1;
    for (int i = 0; i < 2; ++i) {
        float a = i == 0 ? am : ah, L = i == 0 ? 0.82 : 0.58, wd = i == 0 ? 0.012 : 0.02;
        vec2 dir = vec2(sin(a), cos(a)), nrm = vec2(dir.y, -dir.x);
        vec2 p = vec2(dot(uv, nrm), dot(uv, dir));
        float shaft = sdSeg(p, vec2(0, -0.14), vec2(0, L)) - wd;
        vec2 tp = p - vec2(0, L * 0.86);
        float diamond = (abs(tp.x) / 0.05 + abs(tp.y) / 0.09) - 1.0;
        float weight = length(p - vec2(0, -0.14)) - 0.04;
        float hand = min(min(shaft, diamond * 0.04), weight);
        col = mix(col, iron * 0.6, 1.0 - smoothstep(0.0, 0.005, hand));
    }
    col = mix(col, bronze * 1.4, 1.0 - smoothstep(0.03, 0.036, r));
    return col;
}

// 둥근 장미창 (무늬 23): 돌 테, 12장 꽃잎 칸살, 칸마다 색유리
vec3 roseWindow(vec2 uv)
{
    float r = length(uv);
    float ang = atan(uv.y, uv.x);
    float seg = 6.2831853 / 12.0;
    float a = mod(ang, seg) - seg * 0.5;
    float k = floor(ang / seg);
    float ring = r < 0.3 ? 0.0 : (r < 0.62 ? 1.0 : 2.0);
    float h = hash(vec2(k + ring * 3.0, ring));
    vec3 glass = h > 0.75 ? vec3(0.65, 0.14, 0.18) : (h > 0.5 ? vec3(0.15, 0.25, 0.7) : (h > 0.25 ? vec3(0.75, 0.6, 0.2) : vec3(0.4, 0.2, 0.55)));
    glass *= 0.75 + 0.35 * hash(floor(uv * 14.0));                       // 유리 조각마다 밝기
    float lead = step(abs(fract(uv.x * 7.0 + uv.y * 7.0) - 0.5), 0.03) + step(abs(fract(uv.x * 7.0 - uv.y * 7.0) - 0.5), 0.03);
    float spoke = step(abs(a) * r, 0.018) * step(0.3, r);
    float petal = step(abs(r - (0.62 + 0.06 * cos(a * 12.0 / 6.2831853 * 6.2831853))), 0.015);
    float circ = step(abs(r - 0.3), 0.02) + step(abs(r - 0.62), 0.018);
    float stone = max(max(spoke, petal), max(circ, step(0.9, r)));
    vec3 col = glass * (1.0 - 0.8 * clamp(lead, 0.0, 1.0));
    return mix(col, vec3(0.22, 0.2, 0.17) * (0.8 + 0.3 * noise(uv * 20.0)), clamp(stone, 0.0, 1.0));
}

vec3 stainedGlass(vec3 N)
{
    vec2 q = faceUV(N, oPos) / 3.0;
    vec2 d = vec2(q.x + q.y, q.x - q.y);                             // 마름모 납틀
    vec2 f = abs(fract(d) - 0.5);
    float lead = smoothstep(0.42, 0.47, max(f.x, f.y));
    float pane = hash(floor(d));
    vec3 tint = pane > 0.85 ? vec3(0.5, 0.16, 0.2) : (pane > 0.7 ? vec3(0.62, 0.5, 0.22) : (pane > 0.5 ? vec3(0.16, 0.24, 0.55) : objColor * vec3(0.6, 0.7, 1.0)));
    return mix(tint * (0.8 + 0.4 * pane), vec3(0.03), lead);
}

void main()
{
    sceneMain();                    // outNormal(외곽선)만 쓰고, 색은 아래에서 다시 칠한다
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    float dist = length(viewPos - wPos);
    float fog = 1.0 - exp(-0.0045 * dist);
    vec3 fogC = mix(vec3(0.07, 0.05, 0.045), vec3(0.04, 0.05, 0.1), smoothstep(30.0, 150.0, mix(viewPos.y, wPos.y, 0.5)));

    if (pattern == 24) {       // 유리 돔: 가는 납살 사이 유리 너머 밤하늘. 밑 두 줄은 기숙사 색 스테인드글라스, 꼭대기는 장미창, 판마다 유리 두께가 달라 밝기가 다르다
        vec3 u = oPos / objScale;                                  // 단위 돔 위 점
        float el = asin(clamp(u.y, 0.0, 1.0)), az = atan(u.x, u.z);
        vec3 v = wPos - viewPos, d = worldToRoom * v;
        vec3 c = skyDome(normalize(dot(d, d) > 1e-6 ? d : v)) * 0.8 + vec3(0.015, 0.03, 0.05);
        float s32 = 6.2831853 / 32.0, eh = 0.08;
        vec2 cell = vec2(floor(az / s32), floor(el / eh));
        vec2 f = vec2(fract(az / s32), fract(el / eh));
        float ph = hash(cell);
        c *= 0.88 + 0.24 * ph;                                     // 판마다 유리 두께
        c += vec3(0.05, 0.07, 0.1) * pow(1.0 - min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y)) * 2.0, 6.0);   // 판 가장자리 굴절 빛
        if (el < 0.16) {                                           // 밑 두 줄: 기숙사 넷의 색 (방위마다 한 기숙사)
            int q = int(mod(floor((az + 3.14159265) / 1.5707963 + 0.5), 4.0));
            vec3 hc = q == 0 ? vec3(0.62, 0.1, 0.12) : (q == 1 ? vec3(0.1, 0.42, 0.2) : (q == 2 ? vec3(0.14, 0.24, 0.62) : vec3(0.75, 0.58, 0.14)));
            vec2 dq = vec2(f.x * 4.0 + f.y * 2.0, f.x * 4.0 - f.y * 2.0);
            vec2 df = abs(fract(dq) - 0.5);
            float lead = smoothstep(0.42, 0.47, max(df.x, df.y));
            vec3 sg = mix(hc, vec3(0.75, 0.6, 0.25), step(0.82, hash(floor(dq) + cell))) * (0.55 + 0.5 * hash(floor(dq) - cell));
            c = mix(sg * (0.7 + 0.3 * sin(roomTime * 0.7 + ph * 6.0) * 0.2), vec3(0.03), lead);
        }
        float crown = 1.36;
        if (el > crown) {                                          // 꼭대기 장미창
            vec2 ruv = normalize(vec2(u.x, u.z) + 1e-5) * (1.5707963 - el) / (1.5707963 - crown);
            c = mix(roseWindow(ruv) * 0.9, c, smoothstep(0.92, 1.0, length(ruv)));
        }
        // 가는 납살: 자오선 32 + 위도 고리
        float bar = max(1.0 - smoothstep(0.0, 0.012, min(f.x, 1.0 - f.x) * s32 * cos(el)), 1.0 - smoothstep(0.0, 0.012, min(f.y, 1.0 - f.y) * eh));
        bar *= step(el, crown);
        float fres = pow(1.0 - abs(dot(normalize(-v), normalize(wNormal))), 3.0);
        c += vec3(0.08, 0.1, 0.16) * fres;
        c += vec3(0.22, 0.13, 0.05) * (1.0 - smoothstep(0.0, 0.6, el)) * 0.35;   // 아래 촛불이 유리에 비친 따뜻한 빛
        c = mix(c, vec3(0.04, 0.045, 0.06) + vec3(0.1, 0.08, 0.06) * fres, bar);
        outColor.rgb = mix(c, fogC, fog * 0.25);
        return;
    }
    if (pattern == 22) {       // 시계판: 뒤에서 비치는 청록 유리
        vec2 uv = oPos.xy / objScale.xy * 2.0;
        uv.x = -uv.x;                                     // +z 벽: 방 안에서 보면 x 가 거꾸로
        float r = dot(uv, uv);
        if (r > 1.0) discard;
        vec3 glass = mix(vec3(0.30, 0.62, 0.66), vec3(0.07, 0.20, 0.27), smoothstep(0.0, 1.0, sqrt(r)));
        glass *= 0.75 + 0.4 * fbm(uv * 4.0 + 2.0);
        outColor.rgb = mix(clockFace(uv, glass) * 1.25, fogC, fog * 0.4);
        return;
    }
    if (pattern == 23) {
        vec2 uv = oPos.xy / objScale.xy * 2.0;
        if (dot(uv, uv) > 1.0) discard;
        outColor.rgb = mix(roseWindow(uv) * (0.4 + 0.5 * emissive), fogC, fog * 0.4);
        return;
    }
    if (pattern == 19) { outColor.rgb = mix(stainedGlass(N) * (0.3 + 0.5 * emissive), fogC, fog * 0.6); return; }

    vec3 base;
    bool shell = max(objScale.x, max(objScale.y, objScale.z)) > 150.0;
    if (shell) {
        vec2 q = faceUV(N, wPos);
        if (N.y > 0.5) {
            base = flagstone(q);
        } else {                    // 사암 벽돌: 1.8×0.9m 줄눈
            vec2 g = vec2(q.x / 1.8 + 0.5 * floor(q.y / 0.9), q.y / 0.9);
            vec2 f = abs(fract(g) - 0.5);
            float joint = smoothstep(0.44, 0.48, max(f.x * 1.0, f.y));
            base = vec3(0.54, 0.49, 0.42) * (0.85 + 0.2 * hash(floor(g))) * (1.0 - 0.12 * noise(q * 0.8)) * (1.0 - 0.45 * joint);
        }
    } else if (pattern == 21) {     // 회랑·계단·단: 같은 판석, 옆면은 더 잘게
        vec2 q = faceUV(N, wPos);
        base = abs(N.y) > 0.5 ? flagstone(q) : flagstone(q * 1.6 + 11.0) * 0.85;
    } else if (pattern == 5) {      // Meshy 모델: 색 텍스처 + 노멀 맵
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
    } else if (texLayer >= 0) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        base = objColor * texture(albedoTex, vec3(uv / texScale, float(texLayer))).rgb;
    } else {
        base = surface(objColor, N);
    }

    // 주변광: 아래는 촛불에 물든 따뜻한 어둠, 위는 달빛 남색
    float up = smoothstep(20.0, 150.0, wPos.y);
    vec3 amb = mix(vec3(0.16, 0.11, 0.07), vec3(0.07, 0.09, 0.17), up) * (0.75 + 0.25 * N.y) * 1.6;
    // 달빛: 해 방향·해 그림자 그대로, 차가운 색으로 약하게
    vec3 L = normalize(sunDir);
    float moon = max(dot(N, L), 0.0) * shadowFactor(N, L);
    vec3 col = base * (amb + vec3(0.22, 0.27, 0.45) * moon * 0.45);

    // 점광원 (촛불·벽난로·횃불): sceneMain 과 같은 감쇠를 쓰되 세게
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        float att = fall * fall / (1.0 + 0.012 * d * d);
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(V, reflect(-Lp, N)), 0.0), fShin) * Ks : 0.0;
        float flick = lightCol[i].r > lightCol[i].b * 1.5 ? 0.86 + 0.14 * sin(roomTime * 9.0 + float(i) * 2.1) * sin(roomTime * 5.3 + float(i)) : 1.0;
        col += (base * nl + sp) * lightCol[i] * att * 2.2 * flick;
    }
    float e = emissive;
    if (pattern == 20) {        // 불꽃마다 다른 박자로 흔들린다 (상자 가운데 = wPos - oPos)
        float h = hash(floor((wPos - oPos).xz * 4.0));
        e *= 0.7 + 0.45 * noise(vec2(roomTime * (5.0 + 4.0 * h), h * 50.0));
    }
    col += objColor * e;
    col = mix(col, fogC, fog);
    outColor.rgb = col;
}
