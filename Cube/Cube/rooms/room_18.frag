#version 330 core
#include "scene_lib.glsl"
// 18번 방: 스타크 타워 + 맨해튼 미드타운, 2012 뉴욕 전투의 흐린 낮. 하늘엔 치타우리 포털.
// 도시 메쉬는 방 좌표로 만든 것이라 oPos = 방 좌표, oNormal = 방 법선. 건물 씨앗은 정점 색 길이에 들어 있다 (1 + 씨앗*0.01)
// 무늬: 8 일반 건물 · 9 그랜드 센트럴 · 10 크라이슬러 · 11 유리 탑 · 12 석조 · 13 하늘 · 14 스타크 몸통(세로 핀) · 15 스타크 유리
//       16 STARK 띠 · 17 착륙장·판 · 18 길 · 19 인도 · 20 고가 상판

in vec3 fVColor;
uniform vec3 roomUp;        // 방 위쪽 (월드)
uniform vec3 portalPos;     // 하늘 포털 (월드)
uniform float roomTime;

const vec3 SUN_C = vec3(1.0, 0.95, 0.88) * 0.55;
const vec3 FOG_C = vec3(0.40, 0.43, 0.47);
const float FOG_D = 0.0015;
const vec2 TOWER = vec2(-63.0, -88.0);

// 화면에서 칸이 몇 픽셀 안 되면 무늬를 평균으로 흐린다 (먼 벽 모아레)
float gDU, gDY;     // main 맨 위(갈래 밖)에서 잰 화면 미분
float aaFade(float cw, float ch)
{
    float px = max(gDU / cw, gDY / ch);
    return smoothstep(0.15, 0.45, px);
}

float seedOf() { return floor((length(fVColor) - 1.0) * 100.0 + 0.5); }   // 보간 오차로 픽셀마다 흔들리지 않게 정수로

// 반사용 가벼운 하늘
vec3 skyGrad(vec3 d)
{
    float h = dot(d, normalize(roomUp));
    vec3 c = mix(vec3(0.46, 0.46, 0.45), vec3(0.42, 0.47, 0.53), smoothstep(-0.05, 0.35, h));
    return mix(c, vec3(0.26, 0.30, 0.36), smoothstep(0.35, 0.95, h));
}

// 흐린 하늘 + 지평선 먼 스카이라인 + 연기 + 포털
vec3 sky(vec3 d)
{
    vec3 up = normalize(roomUp);
    float h = dot(d, up);
    vec3 c = mix(vec3(0.52, 0.51, 0.49), vec3(0.40, 0.45, 0.51), smoothstep(0.0, 0.35, h));
    c = mix(c, vec3(0.24, 0.28, 0.34), smoothstep(0.35, 0.95, h));
    // 구름 결
    vec3 t1 = normalize(cross(up, abs(up.x) < 0.9 ? vec3(1, 0, 0) : vec3(0, 0, 1)));
    vec3 t2 = cross(up, t1);
    vec2 cp = vec2(dot(d, t1), dot(d, t2)) / max(h + 0.15, 0.05);
    float cl = noise(cp * 1.6 + roomTime * 0.01) * 0.6 + noise(cp * 4.3) * 0.3;
    c = mix(c, vec3(0.50, 0.52, 0.54), smoothstep(0.45, 0.85, cl) * 0.5 * smoothstep(0.0, 0.2, h));
    // 포털: 검은 구멍 + 별 + 파란 테 + 둘레 소용돌이 구름
    vec3 pd = normalize(portalPos - viewPos);
    float ang = acos(clamp(dot(d, pd), -1.0, 1.0));
    vec3 q1 = normalize(cross(pd, t1)), q2 = cross(pd, q1);
    float az = atan(dot(d, q2), dot(d, q1));
    float R = 0.26;
    float swirl = noise(vec2(az * 3.0 + ang * 18.0 - roomTime * 0.15, ang * 10.0));
    c = mix(c, vec3(0.22, 0.24, 0.30), smoothstep(R * 2.6, R * 1.1, ang) * (0.5 + 0.4 * swirl));
    float rim = smoothstep(R * 1.25, R, ang) * smoothstep(R * 0.8, R, ang);
    if (ang < R) {
        vec3 st = floor(d * 400.0);
        c = vec3(0.01, 0.012, 0.03) + vec3(0.05, 0.08, 0.2) * smoothstep(R * 0.3, R, ang);
        c += vec3(0.9, 0.95, 1.0) * step(0.996, hash(st.xy + st.z * 5.1)) * 0.9;
        c += vec3(0.4, 0.3, 0.6) * noise(vec2(az * 2.0, ang * 20.0)) * 0.15;   // 성운
    }
    c += vec3(0.55, 0.85, 1.0) * rim * 2.2;
    // 지평선 스카이라인 (아래 반구 = 끝없는 도시 지붕)
    float a = atan(dot(d, t2), dot(d, t1)) / 6.2832 + 0.5;
    float col = floor(a * 260.0);
    float bh = -0.01 + pow(hash(vec2(col, 3.0)), 2.2) * 0.12;
    if (h < bh) c = mix(vec3(0.36, 0.38, 0.40), vec3(0.30, 0.31, 0.33), hash(vec2(col, 9.0))) * (0.9 + 0.1 * step(0.5, fract(h * 300.0)));
    // 연기 기둥 몇 개
    for (int i = 0; i < 4; ++i) {
        float sa = hash(vec2(float(i), 1.7));
        float dx = abs(fract(a - sa + 0.5) - 0.5) * 6.2832;
        float w = 0.02 + h * 0.08;
        c = mix(c, vec3(0.25, 0.25, 0.26), smoothstep(w, w * 0.3, dx) * smoothstep(0.35, 0.0, h) * 0.7 * noise(vec2(a * 80.0, h * 20.0 - roomTime * 0.2) + float(i)));
    }
    return c;
}

// 창 칸: u 가로, y 높이, 칸 크기
float windowMask(float u, float y, float cw, float ch, float fw, float fh)
{
    float fx = fract(u / cw), fy = fract(y / ch);
    float m = step(fw, fx) * step(fx, 1.0 - fw) * step(fh, fy) * step(fy, 1.0 - fh * 0.6);
    float avg = (1.0 - 2.0 * fw) * (1.0 - 1.6 * fh);
    return mix(m, avg, aaFade(cw, ch));
}

// 5x7 글자 (STARK): 줄마다 5비트
int glyphRow(int ch, int r)
{
    // S
    if (ch == 0) { int g[7] = int[](14, 17, 16, 14, 1, 17, 14); return g[r]; }
    // T
    if (ch == 1) { int g[7] = int[](31, 4, 4, 4, 4, 4, 4); return g[r]; }
    // A
    if (ch == 2) { int g[7] = int[](14, 17, 17, 31, 17, 17, 17); return g[r]; }
    // R
    if (ch == 3) { int g[7] = int[](30, 17, 17, 30, 20, 18, 17); return g[r]; }
    // K
    int g[7] = int[](17, 18, 20, 24, 20, 18, 17); return g[r];
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(sky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern >= 8 && pattern <= 21;
    if (!mine) {
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog * fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 on = normalize(oNormal);
    bool side = abs(on.y) < 0.5;
    float u = dot(oPos.xz, vec2(-on.z, on.x));     // 면을 따라 가는 가로 좌표
    float y = oPos.y;
    gDU = fwidth(u); gDY = fwidth(y);
    float sd = seedOf();
    vec3 base = objColor;
    float ks = Ks, shin = fShin, refl = 0.0;
    vec3 emit = vec3(0.0);

    if (pattern == 8 || pattern == 12) {
        // 일반 건물: 씨앗으로 석조·벽돌·콘크리트 띠 창·유리 중 하나
        float t = hash(vec2(sd, 1.3));
        vec3 pal[6] = vec3[](vec3(0.70, 0.64, 0.54), vec3(0.55, 0.36, 0.26), vec3(0.62, 0.62, 0.60), vec3(0.48, 0.44, 0.40), vec3(0.78, 0.74, 0.66), vec3(0.35, 0.40, 0.44));
        base = pal[int(hash(vec2(sd, 7.1)) * 5.99)] * (pattern == 12 ? 1.05 : 1.0);
        if (!side) {
            base *= 0.55;
            base += vec3(0.02) * noise(oPos.xz * 0.7);
        } else if (t < 0.6 || pattern == 12) {
            // 석조·벽돌: 펀치 창
            float cw = 2.6 + hash(vec2(sd, 2.0)) * 1.2, ch = 3.6;
            float w = windowMask(u, y, cw, ch, 0.28, 0.25);
            base *= 0.88 + noise(vec2(u, y) * 0.6) * 0.2;
            if (y < 5.0) w = windowMask(u, y, 6.0, 5.0, 0.1, 0.15);       // 1층 가게 진열창
            base = mix(base, vec3(0.10, 0.11, 0.12), w);
            refl = 0.3 * w; ks = mix(0.05, 0.8, w); shin = mix(12.0, 160.0, w);
            if (fract(y / 3.6) < 0.06) base *= 0.85;                          // 층 띠
        } else if (t < 0.85) {
            // 콘크리트 + 띠 창 (전후 오피스)
            float fy = fract(y / 3.8);
            float w = mix(step(0.32, fy) * step(fy, 0.86), 0.54, aaFade(3.8, 3.8));
            base = mix(base, vec3(0.16, 0.19, 0.22), w);
            refl = 0.45 * w; ks = mix(0.1, 0.9, w); shin = mix(16.0, 200.0, w);
            base *= 1.0 - 0.3 * step(fract(u / 1.5), 0.06) * w;
        } else {
            // 유리 커튼월
            float mull = mix(step(fract(u / 1.5), 0.05), 0.05, aaFade(1.5, 1.5)), spand = mix(step(fract(y / 3.9), 0.14), 0.14, aaFade(3.9, 3.9));
            base = mix(vec3(0.20, 0.27, 0.32), vec3(0.12, 0.13, 0.14), max(mull, spand));
            refl = 0.6 * (1.0 - spand); ks = 0.9; shin = 220.0;
        }
    } else if (pattern == 11) {
        float mull = mix(step(fract(u / 1.5), 0.05), 0.05, aaFade(1.5, 1.5)), spand = mix(step(fract(y / 3.9), 0.14), 0.14, aaFade(3.9, 3.9));
        base = side ? mix(objColor, vec3(0.12, 0.13, 0.14), max(mull, spand)) : objColor * 0.5;
        refl = side ? 0.6 * (1.0 - spand) : 0.05;
        ks = 0.9; shin = 220.0;
    } else if (pattern == 9) {
        // 그랜드 센트럴: 보자르 석재, 높은 아치 창(폭 9, 8~26m), 처마, 어두운 지붕
        base = objColor * (0.9 + noise(vec2(u, y) * 0.5) * 0.15);
        if (!side) base = vec3(0.30, 0.33, 0.31);
        else {
            float cu = fract(u / 15.0) * 15.0 - 7.5;
            float arch = step(abs(cu), 4.5) * step(8.0, y) * step(y, 22.0 + sqrt(max(0.0, 20.25 - cu * cu)));
            float grid = max(step(fract(u / 1.5), 0.08), step(fract(y / 2.0), 0.08));
            base = mix(base, mix(vec3(0.12, 0.13, 0.14), vec3(0.3, 0.3, 0.28), grid), arch);
            refl = 0.3 * arch;
            if (abs(y - 30.0) < 1.2 || abs(y - 7.0) < 0.6) base *= 0.75;      // 처마·띠
            float col = step(abs(fract(u / 15.0 + 0.5) - 0.5) * 15.0, 1.0) * step(y, 30.0) * step(7.0, y);
            base *= 1.0 + 0.15 * col;                                         // 쌍기둥
        }
    } else if (pattern == 10) {
        // 크라이슬러: 아래는 흰 벽돌 + 검은 창 띠, 200m 위 왕관은 스테인리스 아치 + 삼각 창 (낮에도 빛남)
        if (y < 200.0) {
            base = vec3(0.78, 0.77, 0.74);
            float w = windowMask(u, y, 1.9, 3.6, 0.25, 0.25);
            base = mix(base, vec3(0.08), w);
            if (fract(y / 18.0) < 0.05) base = vec3(0.12);
            refl = 0.25 * w;
        } else {
            base = vec3(0.80, 0.82, 0.86);
            ks = 1.0; shin = 300.0; refl = 0.75;
            float fu = fract(u / 3.0), fy = fract((y - 200.0) / 7.0);
            float tri = step(abs(fu - 0.5) * 2.0, 1.0 - fy) * step(0.2, fy) * step(fy, 0.85);
            emit = vec3(1.0, 0.95, 0.8) * tri * 0.6;
            base = mix(base, vec3(0.1), tri);
        }
    } else if (pattern == 14) {
        // 스타크 몸통 (메트라이프식): 세로 핀 1.6m, 사이 어두운 유리 + 띄엄띄엄 켜진 창
        float fu = fract(u / 1.6);
        float finM = mix(step(fu, 0.3), 0.3, aaFade(1.6, 3.8));
        vec2 cell = vec2(floor(u / 1.6), floor(y / 3.8));
        float lit = step(0.8, hash(cell + 3.1)) * step(0.15, fract(y / 3.8)) * (1.0 - aaFade(1.6, 3.8) * 0.7);
        base = mix(vec3(0.07, 0.08, 0.09), objColor * (1.1 + 0.2 * noise(vec2(u * 0.2, y * 0.05))), finM);
        emit = vec3(1.0, 0.85, 0.6) * lit * (1.0 - finM) * 0.25;
        refl = 0.35 * (1.0 - finM);
        ks = mix(0.9, 0.5, finM); shin = mix(200.0, 48.0, finM);
        if (!side) { base = vec3(0.25); refl = 0.0; emit = vec3(0.0); }
    } else if (pattern == 15) {
        // 스타크 유리 상층·경사 유리: 밝은 반사, 층마다 은색 띠, 실내 불빛
        float spand = step(fract(y / 4.2), 0.1), mull = step(fract(u / 2.4), 0.04);
        base = mix(objColor * 0.5, vec3(0.75, 0.78, 0.8), max(spand, mull));
        refl = 0.85 * (1.0 - spand); ks = 1.0; shin = 300.0;
        emit = vec3(0.9, 0.95, 1.0) * 0.08 * (1.0 - spand) * step(0.5, hash(vec2(floor(u / 2.4), floor(y / 4.2))));
    } else if (pattern == 16) {
        // STARK 띠: 어두운 금속 띠 + 흰빛 글자 (띠 위 각도로 자리)
        vec2 rp = (oPos.xz - TOWER) / vec2(41.0, 25.0);
        float t = (atan(rp.y, rp.x) - radians(-30.0)) / radians(230.0);
        base = vec3(0.12, 0.13, 0.15);
        ks = 0.6; shin = 64.0;
        float L0 = 0.30, L1 = 0.72;                 // 글자가 놓이는 띠 구간 (남쪽, 42번가 쪽)
        float lu = (t - L0) / (L1 - L0);
        float lv = 1.0 - (y - 200.5) / 7.5;          // 위가 0
        if (lu > 0.0 && lu < 1.0 && lv > 0.0 && lv < 1.0 && on.y == 0.0) {
            float fl = lu * 5.0;
            int ch = int(fl);
            float lx = (fract(fl) - 0.1) / 0.8;      // 글자 사이 틈
            // 바깥에서 보면 글자 순서가 뒤집힌다 (각도는 반시계로 늘어난다)
            ch = 4 - ch; lx = 1.0 - lx;
            if (lx > 0.0 && lx < 1.0) {
                int cx = int(lx * 5.0), cy = int(lv * 7.0);
                int row = glyphRow(ch, cy);
                if (((row >> (4 - cx)) & 1) == 1) { emit = vec3(0.85, 0.97, 1.0) * 2.4; base = vec3(0.0); }
            }
        }
        if (abs(y - 205.0) > 4.4) emit += vec3(0.5, 0.85, 1.0) * 1.5;   // 띠 위아래 빛 줄
    } else if (pattern == 17) {
        // 착륙장·판: 어두운 판, 착륙장엔 노란 원 + S
        base = objColor * (0.9 + noise(oPos.xz) * 0.1);
        vec2 pc = oPos.xz - vec2(-17.0, -84.0);
        float r = length(pc);
        if (!side && r < 13.0) {
            float ring = step(abs(r - 9.0), 0.4) + step(abs(r - 12.3), 0.25);
            base = mix(vec3(0.16, 0.17, 0.18), vec3(0.95, 0.75, 0.15), min(ring, 1.0));
            float sMark = step(abs(abs(pc.y) - 3.0), 0.5) * step(abs(pc.x), 3.0) + step(abs(pc.y), 0.5) * step(abs(pc.x), 3.0)
                        + step(abs(pc.x - 3.0 * sign(pc.y)), 0.5) * step(abs(pc.y), 3.0) * step(0.0, pc.y * sign(pc.y));
            base = mix(base, vec3(0.9), min(sMark, 1.0) * step(r, 6.0));
            emit = vec3(0.3, 0.9, 0.5) * step(abs(r - 12.6), 0.15) * step(0.5, fract(atan(pc.y, pc.x) * 3.0));
        }
    } else if (pattern == 18) {
        vec2 p = oPos.xz;
        float n = noise(p * 0.3) * 0.5 + noise(p * 2.5) * 0.3 + hash(floor(p * 6.0)) * 0.2;
        base = vec3(0.17, 0.17, 0.18) * (0.75 + n * 0.5);
        float wet = smoothstep(0.5, 0.75, noise(p * 0.1 + 7.0));
        float scorch = smoothstep(0.7, 0.9, noise(p * 0.05 + 2.0));
        base *= 1.0 - scorch * 0.6;
        refl = 0.05 + 0.4 * wet; ks = 0.2 + 0.6 * wet; shin = mix(30.0, 300.0, wet);
    } else if (pattern == 19) {
        vec2 p = side ? vec2(u, y) : oPos.xz;
        vec2 g = fract(p / 1.5);
        base = objColor * (0.85 + hash(floor(p / 1.5)) * 0.15) * (1.0 - 0.35 * step(min(g.x, g.y), 0.04));
        if (side) base = vec3(0.55, 0.54, 0.52);
    } else if (pattern == 21) {
        // 길 표시: 닳은 페인트
        float wear = smoothstep(0.35, 0.75, noise(oPos.xz * 1.7) * 0.7 + noise(oPos.xz * 9.0) * 0.3);
        base = mix(objColor, vec3(0.17), wear * 0.55);
        ks = 0.25; shin = 24.0;
    } else if (pattern == 20) {
        base = side ? vec3(0.32, 0.26, 0.20) * (0.8 + 0.4 * step(0.5, fract(u / 4.0))) : vec3(0.16, 0.16, 0.17) * (0.8 + noise(oPos.xz * 2.0) * 0.3);
    }

    // 흐린 낮 해 + 그림자, 방 위쪽 기준 하늘·땅 반구빛
    vec3 Ld = normalize(sunDir);
    float NdotL = max(dot(N, Ld), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, Ld) * smoothstep(0.03, 0.2, NdotL) : 0.0;   // 해와 거의 나란한 벽의 그림자 여드름
    vec3 Hh = normalize(Ld + V);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    float hup = dot(N, normalize(roomUp)) * 0.5 + 0.5;
    vec3 amb = mix(vec3(0.16, 0.155, 0.15), vec3(0.34, 0.37, 0.42), hup);
    vec3 col = base * amb + (base * NdotL + ks * pow(max(dot(N, Hh), 0.0), shin) * (shin + 8.0) / 40.0) * SUN_C * (0.35 + 0.65 * sh);
    vec3 R = reflect(-V, N);
    col += skyGrad(R) * refl * (0.3 + 0.7 * fres);
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        col += base * max(dot(N, Lp), 0.0) * lightCol[i] * fall * fall * 1.5;
    }
    col += emit + objColor * emissive;
    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    // shortcut: 드물게 한 픽셀이 NaN 이 되면 블룸 흐림이 검은 네모로 키운다 (항공 시점에서 봄). 원인은 못 찾았다, 다시 나오면 추적
    if (any(isnan(col))) col = FOG_C;
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
