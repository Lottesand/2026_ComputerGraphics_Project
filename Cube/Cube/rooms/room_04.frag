#version 330 core
#include "scene_lib.glsl"
// 4번 방(인셉션, 큐브 도시): 해 질 녘 꿈속 파리. 무늬는 room_04.cpp initMats 가 정한다.
//   1 방 바닥(shell) → 포석   8 오스만 석회석 (texScale = 건물이 선 면 번호 0~5: 그 면의 '위' 축으로 층·창을 그린다)
//   9 아연 지붕  10 호텔 카펫  11 호텔 벽 패널  12 포석  18 인도 판석
//   19 에셔 건물 사암 (texScale = 면 번호)  14 림보 콘크리트 (texScale = 면 번호)  15 대리석  16 림보 바다  17 눈  13 하늘 돔 (room_04.cpp draw, texScale = 시간)
// 나머지(모델·적·발광·포털)는 sceneMain 그대로 + 이 방 안개

const vec3 HAZE = vec3(0.80, 0.70, 0.62);
const float FOG_D = 0.0026;

// 면 번호 → 그 면 건물의 위 축 (방 좌표 = 상자 물체 좌표). A +y, B -z, C -y, D +z, E -x, F +x
vec3 faceUp(float idx)
{
    int i = int(idx + 0.5);
    if (i == 1) return vec3(0, 0, -1);
    if (i == 2) return vec3(0, -1, 0);
    if (i == 3) return vec3(0, 0, 1);
    if (i == 4) return vec3(-1, 0, 0);
    if (i == 5) return vec3(1, 0, 0);
    return vec3(0, 1, 0);
}

// 면 평면 좌표 (법선 축을 뺀 두 축)
vec2 planeUV()
{
    vec3 an = abs(oNormal);
    return an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
}

// ---------- 하늘: 해 질 녘 + 머리 위로 뒤집혀 걸린 먼 파리 (접힌 도시) ----------
vec3 skyGrad(vec3 d)
{
    float h = d.y;
    vec3 c = mix(vec3(1.00, 0.76, 0.56), vec3(0.62, 0.66, 0.76), smoothstep(0.0, 0.35, h));
    c = mix(c, vec3(0.30, 0.38, 0.55), smoothstep(0.35, 0.95, h));
    return mix(c, vec3(0.55, 0.46, 0.42), smoothstep(0.0, -0.25, h));
}

vec3 dreamSky(vec3 d)
{
    vec3 c = skyGrad(d);
    float sd = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(1.0, 0.62, 0.32) * (pow(sd, 8.0) * 0.35 + pow(sd, 120.0) * 0.8) + vec3(1.0, 0.9, 0.75) * smoothstep(0.9985, 0.9992, sd) * 2.5;
    // 엷은 구름 띠 (천천히 흐른다)
    vec2 cp = d.xz / max(d.y + 0.25, 0.05) * 2.0 + vec2(texScale * 0.01, 0.0);
    float cl = smoothstep(0.55, 0.85, noise(cp) * 0.65 + noise(cp * 3.1) * 0.35) * smoothstep(-0.05, 0.25, d.y);
    c = mix(c, vec3(1.0, 0.86, 0.74), cl * 0.35);
    // 접혀 하늘을 덮은 도시: 머리 위 420m 에 거꾸로 매달린 파리. 블록마다 높이가 다른 건물을 짧게 광선 추적
    //   (밑면 = 아연 지붕·굴뚝, 옆면 = 석회석 정면·창불, 그 사이 거리 = 어두운 길·가로등). 멀수록 하늘 안개에 묻힌다
    if (d.y > 0.08) {
        const float Y0 = 420.0, MAXH = 70.0, CELL = 38.0;
        float t0 = (Y0 - MAXH) / d.y, t1 = Y0 / d.y;
        vec3 city = vec3(0.0);
        float th = t1;
        bool hit = false;
        vec2 prevCell = vec2(1e9);
        bool prevIn = false;
        for (int i = 0; i < 40; ++i) {
            float t = mix(t0, t1, (float(i) + 0.5) / 40.0);
            vec3 p = d * t;
            vec2 id = floor(p.xz / CELL), f = fract(p.xz / CELL);
            bool foot = min(min(f.x, f.y), min(1.0 - f.x, 1.0 - f.y)) > 0.11;
            float h = 18.0 + MAXH * 0.75 * pow(hash(id + 3.1), 1.5);
            if (foot && p.y > Y0 - h) {
                hit = true;
                th = t;
                bool roof = prevIn && prevCell == id;           // 같은 칸 안에서 위로 들어감 = 밑면(지붕)
                if (i == 0 || roof) {
                    city = mix(vec3(0.30, 0.34, 0.40), vec3(0.44, 0.48, 0.54), hash(id));
                    vec2 ch = fract(p.xz / 6.0) - 0.5;
                    city *= 1.0 - 0.4 * step(length(ch), 0.14) * step(0.6, hash(floor(p.xz / 6.0))) * smoothstep(800.0, 450.0, t);
                } else {
                    float hh = p.y - (Y0 - h), u = p.x + p.z;
                    float win = step(0.35, fract(hh / 3.4)) * step(0.3, fract(u / 3.0)) * step(fract(u / 3.0), 0.75);
                    float lit = step(0.8, hash(vec2(floor(u / 3.0), floor(hh / 3.4)) + id));
                    float det = smoothstep(800.0, 450.0, t);      // 멀면 창이 픽셀보다 작아 물결무늬 → 평균 색으로
                    win = mix(0.3, win, det);
                    lit = mix(0.2, lit, det);
                    city = mix(vec3(0.82, 0.74, 0.62), vec3(0.10, 0.11, 0.14), win) + vec3(1.0, 0.7, 0.35) * win * lit * 0.9;
                    city *= 0.75 + 0.25 * smoothstep(0.0, 8.0, hh);
                }
                break;
            }
            prevCell = id;
            prevIn = foot;
        }
        if (!hit) {     // 건물 사이: 거꾸로 된 길 + 가로등
            vec2 p = (d * t1).xz;
            city = vec3(0.16, 0.15, 0.16) + vec3(1.0, 0.75, 0.4) * mix(0.05, step(0.95, hash(floor(p / 4.0))), smoothstep(800.0, 450.0, t1)) * 0.8;
        }
        float haze = 1.0 - exp(-th * 0.0011);
        c = mix(city, c, clamp(haze, 0.15, 1.0));
    }
    return c;
}

// ---------- 오스만 석회석 정면 ----------
vec3 limestone(vec3 base, inout float ks, inout float refl, inout vec3 emit)
{
    vec3 U = faceUp(texScale);
    vec3 an = abs(oNormal);
    float h = dot(oPos, U) + dot(abs(U), objScale) * 0.5;          // 건물 밑에서 높이
    vec3 Hax = abs(cross(U, oNormal));                              // 정면 가로 축
    float u = dot(oPos, Hax);
    float n = noise(vec2(u, h) * 0.6) * 0.18 + noise(vec2(u, h) * 4.0) * 0.06;
    vec3 c = base * (0.9 + n);
    if (abs(dot(oNormal, U)) > 0.5) return c * 0.95;               // 옥상·밑면
    // 석재 줄눈: 0.55m 단, 1.1m 블록 엇갈림
    float row = floor(h / 0.55);
    float joint = max(step(fract(h / 0.55), 0.05), step(fract(u / 1.1 + mod(row, 2.0) * 0.5), 0.03));
    c *= 1.0 - 0.22 * joint;
    // 1층(0~4.5m): 두꺼운 석재 띠 (가게 정면 모델이 붙는 자리)
    if (h < 4.5) return c * (0.92 - 0.12 * step(fract(h / 0.9), 0.08));
    // 위층: 층 3.4m, 칸 3m 마다 프랑스 창 (1.3 × 2.3) + 덧창 그림자 + 처마 쪽 맨 위 층은 빼고
    float fy = fract((h - 4.5) / 3.4) * 3.4, fx = fract(u / 3.0) * 3.0;
    bool win = fx > 0.85 && fx < 2.15 && fy > 0.45 && fy < 2.75 && h < objScale.y + 100.0;
    bool sill = fx > 0.7 && fx < 2.3 && fy > 0.3 && fy < 0.45;
    if (sill) c *= 1.12;
    if (win) {
        vec2 cell = vec2(floor(u / 3.0), floor((h - 4.5) / 3.4));
        float lit = step(0.78, hash(cell + texScale * 7.0));
        bool bar = abs(fx - 1.5) < 0.035 || abs(fy - 1.9) < 0.03;       // 창살
        c = bar ? vec3(0.85, 0.82, 0.76) : vec3(0.07, 0.08, 0.10);
        ks = bar ? ks : 0.9;
        refl = bar ? 0.0 : 0.45;
        emit = bar ? vec3(0.0) : vec3(1.0, 0.72, 0.42) * lit * 0.55 * smoothstep(0.45, 1.2, fy);
    }
    return c;
}

// 호텔 카펫: 적갈 바탕 + 금색 마름모 격자 + 가장자리 띠
vec3 carpet(vec3 base)
{
    vec2 q = planeUV();
    vec2 r = vec2(q.x + q.y, q.x - q.y) / 1.4;
    vec2 g = abs(fract(r) - 0.5);
    float line = smoothstep(0.05, 0.02, min(g.x, g.y));
    float dotc = smoothstep(0.13, 0.09, length(fract(r) - 0.5));
    vec3 c = base * (0.85 + noise(q * 9.0) * 0.25);
    c = mix(c, vec3(0.62, 0.45, 0.18), line * 0.8);
    c = mix(c, vec3(0.75, 0.58, 0.25), dotc * 0.7);
    return c;
}

// 호텔 벽: 몰딩 테 패널 (3 × 2.4m) + 은은한 세로 무늬
vec3 hotelPanel(vec3 base)
{
    vec2 q = planeUV();
    vec2 g = vec2(fract(q.x / 3.0) * 3.0, fract(q.y / 2.4) * 2.4);
    float edge = min(min(g.x, 3.0 - g.x), min(g.y, 2.4 - g.y));
    float mould = smoothstep(0.22, 0.18, edge) - smoothstep(0.12, 0.08, edge) * 0.6;
    float stripe = 0.5 + 0.5 * sin(q.x * 18.0);
    return base * (0.96 + stripe * 0.04 - mould * 0.14 + noise(q * 3.0) * 0.04);
}

// 파리 포석 (작은 돌 엇갈림) / 인도 판석
vec3 cobbles(vec3 base)
{
    vec2 q = planeUV();
    float row = floor(q.y / 0.22);
    vec2 s = vec2(q.x / 0.3 + mod(row, 2.0) * 0.5, q.y / 0.22);
    vec2 f = abs(fract(s) - 0.5);
    float gap = smoothstep(0.38, 0.48, max(f.x, f.y));
    float stone = hash(floor(s));
    return base * (0.75 + 0.4 * stone) * (1.0 - 0.6 * gap) * (0.85 + noise(q * 0.3) * 0.3);
}
vec3 slabs(vec3 base)
{
    vec2 q = planeUV();
    vec2 f = abs(fract(q / 1.2) - 0.5);
    float joint = smoothstep(0.46, 0.49, max(f.x, f.y));
    return base * (0.9 + hash(floor(q / 1.2)) * 0.12 + noise(q * 2.0) * 0.08) * (1.0 - 0.35 * joint);
}

// 림보 콘크리트: 위 축 따라 층 띠 + 빗물 얼룩(세로) + 깨진 면
vec3 limbo(vec3 base)
{
    vec3 U = faceUp(texScale);
    float h = dot(oPos, U);
    vec3 Hax = abs(cross(U, oNormal));
    float u = dot(oPos, Hax);
    float strata = 0.5 + 0.5 * sin(h * 2.2 + noise(vec2(u * 0.1, h * 0.3)) * 3.0);
    float streak = noise(vec2(u * 1.7, h * 0.08)) * smoothstep(0.3, 0.8, noise(vec2(u * 0.4, 3.0)));
    vec3 c = base * (0.88 + strata * 0.1 - streak * 0.22 + noise(vec2(u, h) * 5.0) * 0.06);
    return mix(c, c * vec3(0.92, 0.98, 1.04), 0.5);
}

// 에셔 건물 사암: 마름돌 줄눈 + 층 띠 + 반원 아치 창 줄 (상자 높이 4m 넘는 벽에만. 계단 몸은 줄눈만)
vec3 escherWall(vec3 base, inout float ks, inout float refl, inout vec3 emit)
{
    vec3 U = faceUp(texScale);
    float H = dot(abs(U), objScale);
    float h = dot(oPos, U) + H * 0.5;
    vec3 Hax = abs(cross(U, oNormal));
    float u = dot(oPos, Hax);
    float row = floor(h / 0.5);
    float joint = max(step(fract(h / 0.5), 0.06), step(fract(u / 0.9 + mod(row, 2.0) * 0.5), 0.04));
    vec3 c = base * (0.86 + noise(vec2(u, h) * 0.7) * 0.18 + hash(vec2(floor(u / 0.9 + mod(row, 2.0) * 0.5), row)) * 0.08);
    c *= 1.0 - 0.2 * joint;
    if (abs(dot(oNormal, U)) > 0.5 || H < 4.0) return c;
    // 층 4m: 0.9m 위에서 창 (폭 1.2, 기둥부 2.0 + 반원 지붕 반지름 0.6), 칸 3.5m. 띠 돌림은 층 바닥
    float fl = floor(h / 4.0), fy = fract(h / 4.0) * 4.0;
    if (fy < 0.22 && fl > 0.0) return c * 0.72;
    float fx = fract(u / 3.5 + 0.5) * 3.5 - 1.75;
    float y = fy - 0.9;
    bool fits = (fl + 1.0) * 4.0 < H + 0.3;
    float inWin = (abs(fx) < 0.6 && y > 0.0 && y < 2.0) || length(vec2(fx, y - 2.0)) < 0.6 ? 1.0 : 0.0;
    float surround = (abs(fx) < 0.78 && y > -0.12 && y < 2.0) || (length(vec2(fx, y - 2.0)) < 0.78 && y >= 2.0) ? 1.0 : 0.0;
    if (fits && surround > 0.5) c *= 1.12;                         // 창 둘레 밝은 돌 테
    if (fits && inWin > 0.5) {
        vec2 cell = vec2(floor(u / 3.5 + 0.5), fl);
        c = vec3(0.06, 0.05, 0.05);
        refl = 0.25; ks = 0.6;
        emit = vec3(1.0, 0.68, 0.35) * step(0.72, hash(cell + 11.0)) * 0.5 * smoothstep(0.0, 1.5, y);
    }
    return c;
}

// 대리석: 흰 바탕 + 회청 결
vec3 marble(vec3 base)
{
    vec2 q = planeUV();
    float t = q.x * 0.35 + q.y * 0.2 + noise(q * 0.5) * 3.0 + noise(q * 2.0) * 0.8;
    float vein = pow(1.0 - abs(sin(t * 3.1416)), 12.0);
    return mix(base * (0.95 + noise(q * 6.0) * 0.06), vec3(0.45, 0.50, 0.56), vein * 0.55);
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(dreamSky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern == 1 || (pattern >= 8 && pattern <= 12) || (pattern >= 14 && pattern <= 19);   // 1 = 방 바닥(shell)
    float dist = length(viewPos - wPos);
    float fog = 1.0 - exp(-FOG_D * dist);
    // 안개는 그 방향 하늘색으로: 열린 방이 끝없이 이어 그리는 먼 도시 사본이 해 질 녘 하늘에 녹아든다
    vec3 fogC = mix(HAZE, skyGrad(normalize(wPos - viewPos)), 0.75);
    if (!mine) {
        sceneMain();
        outColor.rgb = mix(outColor.rgb, fogC, fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 base = objColor;
    float ks = Ks, shin = fShin, refl = 0.0;
    vec3 emit = vec3(0.0);
    if (pattern == 1) base = cobbles(vec3(0.50, 0.47, 0.43));
    else if (pattern == 8) base = limestone(objColor, ks, refl, emit);
    else if (pattern == 9) {
        float u = planeUV().x;
        float seam = smoothstep(0.03, 0.0, abs(fract(u / 0.55) - 0.5) - 0.47);   // 세로 이음 (서 있는 이음매)
        base = objColor * (0.9 + noise(planeUV() * 1.5) * 0.15) * (1.0 + seam * 0.25);
        ks = 0.45; shin = 40.0; refl = 0.12;
    }
    else if (pattern == 10) { base = carpet(objColor); ks = 0.02; }
    else if (pattern == 11) base = hotelPanel(objColor);
    else if (pattern == 12) base = cobbles(objColor);
    else if (pattern == 18) base = slabs(objColor);
    else if (pattern == 14) base = limbo(objColor);
    else if (pattern == 19) base = escherWall(objColor, ks, refl, emit);
    else if (pattern == 15) { base = marble(objColor); ks = 0.6; shin = 90.0; refl = 0.18; }
    else if (pattern == 16) {      // 림보 바다: 물결 법선 + 하늘 반사
        vec2 q = planeUV();
        const float t = 0.0;     // 바다 상자 재질은 고정이라 시간 없음 (물결 모양만)
        vec2 w = vec2(sin(q.x * 0.35 + t * 0.9) + sin(q.y * 0.6 - t * 1.3) * 0.6, cos(q.y * 0.4 + t * 0.7) + sin((q.x + q.y) * 0.9 + t * 1.7) * 0.4);
        N = normalize(N + (abs(N.y) > 0.5 ? vec3(w.x, 0.0, w.y) : (abs(N.x) > 0.5 ? vec3(0.0, w.x, w.y) : vec3(w.x, w.y, 0.0))) * 0.08);
        base = objColor * 0.55;
        ks = 0.9; shin = 160.0; refl = 0.7;
    }
    else if (pattern == 17) {      // 눈: 반짝이
        vec2 q = planeUV();
        base = objColor * (0.92 + noise(q * 1.3) * 0.08);
        emit = vec3(1.0) * step(0.997, hash(floor(q * 40.0))) * 0.6;
    }

    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, L) : 0.0;
    vec3 Hh = normalize(L + V);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 sun = sunColor * vec3(1.0, 0.85, 0.7);
    vec3 amb = mix(groundAmb, skyAmb, N.y * 0.5 + 0.5) * vec3(1.05, 0.95, 0.9);
    vec3 col = base * (amb + sun * NdotL * sh) + ks * pow(max(dot(N, Hh), 0.0), shin) * (shin + 8.0) / 25.0 * sun * sh;
    vec3 R = reflect(-V, N);
    col += skyGrad(R) * refl * (0.35 + 0.65 * fres);

    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        float att = fall * fall / (1.0 + 0.004 * d * d) * 1.6;
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin) * ks * (shin + 8.0) / 25.0 : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    col += emit;

    col = mix(col, fogC, fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
