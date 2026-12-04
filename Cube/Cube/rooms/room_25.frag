#version 330 core
#include "scene_lib.glsl"
// 25번 방 잼못타: 로블록스 파스텔 플라스틱. 밝은 반구 빛 + 해 그림자 + 점광원, 복숭아→회보라 안개
// 무늬: 1 방 바닥(분홍 체크 격자) · 5 Meshy 젤리 타일(윗면 검은 별) · 8 스터드 플라스틱 · 10 하얀 네온 · 11 킬 브릭 · 12 하늘 돔 · 13 왁스 버터(글씨, shininess = 금)
//       19 잼못타 벽(스터드 + 네모 돌기) · 20 흰 격자 트러스(빈 칸은 discard) · 14 대각 체크(지금 안 씀) · 15 키캡(texScale = 글자 번호) · 16 말랑 사탕 플라스틱(texScale 1 사선 줄, 2 가운데 띠) · 17 루빅 큐브 · 18 팝잇

const float STUD = 0.4;          // 스터드 간격 (로블록스 1 스터드)
const float FOG_D = 0.0025;

vec3 fogCol(vec3 d) { return mix(vec3(0.56, 0.52, 0.60), vec3(0.98, 0.80, 0.68), smoothstep(-0.2, 0.5, d.y)); }

// 상자 면의 2D 좌표 (모서리에서 m 단위) → 스터드가 부품마다 모서리에 맞춰 놓인다
vec2 faceCoord()
{
    vec3 p = oPos + objScale * 0.5, an = abs(oNormal);
    return an.y > 0.5 ? p.xz : (an.x > 0.5 ? p.zy : p.xy);
}

// 스터드: 원판 가장자리에서 법선이 바깥으로 기울고, 둘레에 옅은 그늘. 멀면 흐려서 반짝임을 막는다
vec3 studNormal(vec3 N, out float ao)
{
    vec2 q = faceCoord() / STUD;
    vec2 f = fract(q) - 0.5;
    float r = length(f), R = 0.3;
    float fade = 1.0 - smoothstep(0.25, 0.6, length(fwidth(q)));
    float rim = smoothstep(R - 0.07, R, r) * (1.0 - smoothstep(R, R + 0.04, r));
    ao = 1.0 - fade * 0.18 * smoothstep(R + 0.02, R + 0.06, r) * (1.0 - smoothstep(R + 0.06, R + 0.16, r));
    vec3 an = abs(oNormal);
    vec3 t = an.y > 0.5 ? vec3(1, 0, 0) : (an.x > 0.5 ? vec3(0, 0, 1) : vec3(1, 0, 0));
    vec3 b = an.y > 0.5 ? vec3(0, 0, 1) : vec3(0, 1, 0);
    vec2 g = r > 1e-4 ? f / r : vec2(0.0);
    vec3 on = normalize(oNormal + (t * g.x + b * g.y) * rim * fade * 0.9);
    // 물체 공간 → 월드: 상자는 돌지 않으니 축만 맞춘다
    return normalize(N + (on - oNormal));
}

// 왁뿌타 바닥: 4m 칸 두 톤 체크 + 0.5m 가는 격자
vec3 checkerFloor(vec3 base)
{
    vec2 p = wPos.xz;
    float big = mod(floor(p.x / 4.0) + floor(p.y / 4.0), 2.0);
    vec2 g = abs(fract(p / 0.5) - 0.5);
    float fine = (1.0 - smoothstep(0.44, 0.48, max(g.x, g.y))) ;
    vec2 G = abs(fract(p / 4.0) - 0.5);
    float joint = smoothstep(0.485, 0.497, max(G.x, G.y));
    vec3 c = base * mix(0.92, 1.08, big);
    c = mix(c * 0.93, c, fine);
    return mix(c, base * 0.8, joint);
}

// 검은 트라이벌 별: 휘어진 가시 8개 + 짧은 가시 8개 + 고리. 1 = 검정
float tribalSun(vec2 p)
{
    float r = length(p), a = atan(p.y, p.x);
    float ring = 1.0 - smoothstep(0.05, 0.065, abs(r - 0.30)) * 1.0;
    float k = a / 6.2832 * 8.0 + (r - 0.33) * 1.6;                      // 바깥으로 갈수록 휘어짐
    float d = abs(fract(k) - 0.5);
    float t = clamp((r - 0.33) / 0.6, 0.0, 1.0);
    float big = step(0.33, r) * (1.0 - step(0.93, r)) * (1.0 - smoothstep(0.3 * (1.0 - t) - 0.01, 0.3 * (1.0 - t), d));
    float d2 = abs(fract(k + 0.5) - 0.5);
    float t2 = clamp((r - 0.33) / 0.28, 0.0, 1.0);
    float small = step(0.33, r) * (1.0 - step(0.61, r)) * (1.0 - smoothstep(0.2 * (1.0 - t2) - 0.01, 0.2 * (1.0 - t2), d2));
    return max(ring, max(big, small));
}

// ---------- 왁스 버터 (무늬 13) ----------
// 5x6 글자: 줄마다 5비트, 맨 윗줄이 높은 비트 (0 B 1 U 2 T 3 E 4 R 5 '4' 6 o 7 z 8 A 9 J 10 M 11 O 12 S 13 W 14 K 15 D)
int glyph(int c)
{
    if (c == 8) return 488177201;    // A
    if (c == 9) return 237046348;    // J
    if (c == 10) return 599442993;   // M
    if (c == 11) return 488162862;   // O
    if (c == 12) return 520553534;   // S
    if (c == 13) return 588830577;   // W
    if (c == 14) return 590236209;   // K
    if (c == 15) return 1025033790;  // D
    if (c == 0) return 1025459774;   // B
    if (c == 1) return 588826158;    // U
    if (c == 2) return 1044516996;   // T
    if (c == 3) return 1057964575;   // E
    if (c == 4) return 1025462865;   // R
    if (c == 5) return 73759810;     // 4
    if (c == 6) return 15255086;     // o
    return 32575775;                 // z
}
// p = 글자 단위 좌표 (글자 하나 5x6 + 간격 1). s 는 글자 번호 배열 대신 문자열 번호 (0 BUTTER, 1 4oz)
float textInk(vec2 p, int s)
{
    int n = s == 0 ? 6 : 3;
    if (p.x < 0.0 || p.y < 0.0 || p.y >= 6.0 || p.x >= float(n * 6 - 1)) return 0.0;
    int i = int(p.x / 6.0);
    float cx = p.x - float(i) * 6.0;
    if (cx >= 5.0) return 0.0;
    int c = s == 0 ? (i == 0 ? 0 : i == 1 ? 1 : i <= 3 ? 2 : i == 4 ? 3 : 4) : 5 + i;
    int bit = 29 - (int(p.y) * 5 + int(cx));            // 맨 윗줄이 v 작은 쪽 (카메라 +z 에서 똑바로)
    return float((glyph(c) >> bit) & 1);
}
// 윗면 "4oz BUTTER": u 긴 축, v 짧은 축 (m)
float butterLabel(vec2 q, float L, float W)
{
    float unit = min(0.55 * L / 35.0, 0.42 * W / 6.0);
    float ink = textInk((q - vec2(L * 0.6 - 17.5 * unit, W * 0.5 - 3.0 * unit)) / unit, 0);
    float u2 = unit * 0.55;
    ink = max(ink, textInk((q - vec2(L * 0.08, W * 0.5 - 3.0 * u2)) / u2, 1));
    return ink;
}
// 글자 하나 (p = 글자 단위, 5x6 안)
float glyphInk(vec2 p, int c)
{
    if (p.x < 0.0 || p.y < 0.0 || p.x >= 5.0 || p.y >= 6.0) return 0.0;
    return float((glyph(c) >> (29 - (int(p.y) * 5 + int(p.x)))) & 1);
}

// 둥근 모서리: 면 가장자리 r 안에서 법선을 바깥으로 눕힌다 (q 면 좌표, sz 면 크기). edge 0~1
vec3 roundN(vec3 N, vec2 q, vec2 sz, float r, out float edge)
{
    vec3 an = abs(oNormal);
    vec2 e = min(q, sz - q);
    edge = 1.0 - smoothstep(0.0, r, min(e.x, e.y));
    vec3 t = an.y > 0.5 ? vec3(1, 0, 0) : (an.x > 0.5 ? vec3(0, 0, 1) : vec3(1, 0, 0));
    vec3 b2 = an.y > 0.5 ? vec3(0, 0, 1) : vec3(0, 1, 0);
    vec2 dir = vec2(q.x < sz.x * 0.5 ? -1.0 : 1.0, q.y < sz.y * 0.5 ? -1.0 : 1.0) * step(e, vec2(min(e.x, e.y) + 1e-4));
    return normalize(N + (t * dir.x + b2 * dir.y) * edge * 0.8);
}
vec2 faceSize() { vec3 an = abs(oNormal); return an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy); }
vec3 rainbow(float t) { return mix(0.5 + 0.5 * cos(6.2832 * (t + vec3(0.0, 0.33, 0.67))), vec3(1.0), 0.25); }

// 금: 셀 경계(F2-F1)가 가는 선. 셀마다 문턱이 달라 c 가 커질수록 금이 늘고 굵어진다
float waxCrack(vec2 p, float c)
{
    if (c <= 0.001) return 0.0;
    vec2 g = floor(p), f = fract(p);
    float d1 = 9.0, d2 = 9.0; vec2 id1 = vec2(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 o = vec2(x, y);
            vec2 h = vec2(hash(g + o), hash(g + o + 17.3));
            float d = length(o + h - f);
            if (d < d1) { d2 = d1; d1 = d; id1 = g + o; } else if (d < d2) d2 = d;
        }
    float show = step(hash(id1 + 3.1), c * 1.15);
    float w = 0.02 + 0.05 * c;
    return show * (1.0 - smoothstep(w * 0.5, w, d2 - d1));
}

void main()
{
    if (pattern == 12) {
        outColor = vec4(fogCol(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern == 1 || pattern == 5 || (pattern >= 13 && pattern <= 20) || (pattern >= 8 && pattern <= 11 && pattern != 9);   // 1 = 방 바닥(shell)
    vec3 V = normalize(viewPos - wPos);
    float dist = length(viewPos - wPos);
    float fog = 1.0 - exp(-FOG_D * dist);
    if (!mine) {
        sceneMain();
        outColor.rgb = mix(outColor.rgb, fogCol(-V), fog);
        return;
    }
    if (pattern == 10 || pattern == 11) {     // 네온·킬 브릭: 빛 그 자체 (블룸이 번지게)
        vec3 c = objColor * emissive;
        if (pattern == 11) c *= 0.8 + 0.2 * noise(wPos.xz * 1.5);
        outColor = vec4(mix(c, fogCol(-V), fog * 0.5), alpha);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 base = objColor;
    float ks = Ks, shin = fShin, ao = 1.0, jelly = 0.0, ink = 0.0;

    if (pattern == 5) {
        N = modelNormalAt(N);
        vec3 tex = texture(modelColor, fUV).rgb;
        base = mix(vec3(0.95), tex, 0.35) * objColor;                    // Meshy 회색 → 분홍 젤리
        if (oNormal.y > 0.5 && oPos.y > 0.5) ink = tribalSun(oPos.xz / 1.25);
        base = mix(base, vec3(0.02), ink);
        ks = mix(0.7, 0.15, ink); shin = 90.0; jelly = 1.0 - ink;
    } else if (pattern == 8) {
        N = studNormal(N, ao);
        shin = 24.0;                         // shininess 는 금 자리 (부서지는 스터드 판은 0~1)
    } else if (pattern == 1) {
        base = checkerFloor(objColor);
        ks = 0.15; shin = 30.0;
    } else if (pattern == 13) {
        vec2 q = faceCoord(), sz = faceSize();
        float edge;
        N = roundN(N, q, sz, 0.12, edge);
        base = objColor * (0.96 + 0.06 * noise(q * 3.0)) * (1.0 - 0.08 * edge);
        float Lx = max(objScale.x, objScale.z), Wx = min(objScale.x, objScale.z);
        if (oNormal.y > 0.5 && Lx >= 2.0 * Wx) {          // 막대 모양만 "4oz BUTTER" (초코 판·왁스 덩어리는 글씨 없음)
            bool alongX = objScale.x >= objScale.z;
            vec2 qq = alongX ? q : vec2(q.y, Wx - q.x);      // z 로 긴 막대는 돌려서 (뒤집으면 거울 글씨)
            ink = butterLabel(qq, Lx, Wx);
            base = mix(base, vec3(0.16, 0.30, 0.78), ink);
        }
        ks = 0.35; shin = 40.0; jelly = 0.35 * (1.0 - ink);                      // 왁스: 가장자리가 살짝 비친다
    } else if (pattern == 14) {              // 탑 벽: 큰 대각 체크 (3m) + 가는 이음선
        vec2 q = faceCoord();
        vec2 d = vec2(q.x + q.y, q.x - q.y) / 3.0;
        float k = mod(floor(d.x) + floor(d.y), 2.0);
        vec2 g = abs(fract(d) - 0.5);
        base = mix(objColor, mix(objColor, vec3(1.0), 0.5), k);
        base *= 1.0 - 0.12 * smoothstep(0.47, 0.495, max(g.x, g.y));
        ks = 0.12; shin = 24.0;
    } else if (pattern == 15) {              // 키캡: 둥근 모서리, 윗면 가운데 글자, 옆면(치마)은 살짝 어둡게
        vec2 q = faceCoord(), sz = faceSize();
        float edge;
        N = roundN(N, q, sz, 0.28, edge);
        base = objColor * (oNormal.y > 0.5 ? 1.0 : 0.82) * (1.0 - 0.1 * edge);
        if (oNormal.y > 0.5) {
            float u = min(sz.x, sz.y) * 0.1;
            ink = glyphInk((q - sz * 0.5) / u + vec2(2.5, 3.0), int(texScale + 0.5));
            vec3 inkCol = dot(objColor, vec3(0.3, 0.59, 0.11)) > 0.45 ? vec3(0.08) : vec3(0.97);
            base = mix(base, inkCol, ink);
        }
        ks = 0.45; shin = 70.0; jelly = 0.12;
    } else if (pattern == 16) {              // 말랑 사탕 플라스틱
        vec2 q = faceCoord(), sz = faceSize();
        float edge;
        N = roundN(N, q, sz, min(0.3, 0.2 * min(sz.x, sz.y)), edge);
        base = objColor * (1.0 - 0.06 * edge);
        if (texScale > 0.5 && texScale < 1.5)                     // 사선 흰 줄 (사탕 지팡이·빨대)
            base = mix(base, vec3(0.98), step(0.5, fract((wPos.x + wPos.y + wPos.z) / 0.9)));
        if (texScale > 1.5 && texScale < 2.5 && abs(oNormal.y) < 0.5) {   // 가운데 흰 띠 (콜라 캔·병 라벨)
            float v = (oPos.y / objScale.y) + 0.5;
            float w = 0.5 + 0.12 * sin(q.x * 2.5);
            base = mix(base, vec3(0.97), (1.0 - smoothstep(0.0, 0.02, abs(v - w) - 0.07)));
        }
        ks = 0.6; shin = 90.0; jelly = 0.45;
    } else if (pattern == 17) {              // 루빅 큐브: 면마다 3x3, 검은 틈
        vec2 q = faceCoord(), sz = faceSize();
        vec2 c3 = q / (sz / 3.0);
        vec2 f = fract(c3) - 0.5;
        float inside = 1.0 - smoothstep(0.38, 0.42, max(abs(f.x), abs(f.y)));
        vec3 C[6] = vec3[6](vec3(0.95, 0.15, 0.15), vec3(0.15, 0.75, 0.3), vec3(0.15, 0.35, 0.95),
                            vec3(1.0, 0.85, 0.1), vec3(1.0, 0.5, 0.05), vec3(0.97));
        int id = int(hash(floor(c3) + oNormal.xz * 7.0 + oNormal.y * 13.0 + floor(objColor.r * 50.0)) * 5.999);
        float edge;
        N = roundN(N, q, sz, 0.1, edge);
        base = mix(vec3(0.04), C[id], inside);
        ks = 0.5; shin = 80.0;
    } else if (pattern == 18) {              // 팝잇: 윗면 0.8m 칸마다 볼록 반구, 줄마다 무지개
        vec2 q = faceCoord(), sz = faceSize();
        float edge;
        N = roundN(N, q, sz, 0.2, edge);
        vec2 cell = q / 0.8;
        vec2 f = fract(cell) - 0.5;
        float row = floor(oNormal.y > 0.5 ? cell.y : cell.x);
        base = rainbow(row / 6.0);
        if (oNormal.y > 0.5) {
            float r = length(f);
            if (r < 0.36) N = normalize(N + vec3(f.x, 0.0, f.y) * 2.2 * (r / 0.36));
            ao = 1.0 - 0.25 * smoothstep(0.34, 0.38, r) * (1.0 - smoothstep(0.38, 0.46, r));
        }
        ks = 0.5; shin = 60.0; jelly = 0.3;
    } else if (pattern == 19) {              // 잼못타 벽: 스터드 + 2.4m 칸마다 1.4m 네모 돌기 (빗면 법선)
        N = studNormal(N, ao);
        vec2 q = faceCoord();
        vec2 f = (fract(q / 2.4) - 0.5) * 2.4;
        vec2 a = abs(f);
        float d = max(a.x, a.y);
        float bev = smoothstep(0.58, 0.7, d) * (1.0 - smoothstep(0.7, 0.8, d));
        vec3 an = abs(oNormal);
        vec3 t = an.y > 0.5 ? vec3(1, 0, 0) : (an.x > 0.5 ? vec3(0, 0, 1) : vec3(1, 0, 0));
        vec3 b2 = an.y > 0.5 ? vec3(0, 0, 1) : vec3(0, 1, 0);
        vec2 g = a.x > a.y ? vec2(sign(f.x), 0.0) : vec2(0.0, sign(f.y));
        N = normalize(N + (t * g.x + b2 * g.y) * bev * 0.9);
        base = objColor * (d < 0.7 ? 1.05 : 0.93);
        ks = 0.15; shin = 24.0;
    } else if (pattern == 20) {              // 트러스: 테두리·가로대·사선 막대만 남기고 버린다 (윗면·아랫면은 막힘)
        vec2 q = faceCoord(), sz = faceSize();
        const float W = 0.1;
        float bar = 1.0;
        if (abs(oNormal.y) < 0.5) {
            float edge = min(q.x, sz.x - q.x);
            float seg = sz.x, v = q.y / seg, fv = fract(v);
            float hb = min(fv, 1.0 - fv) * seg;
            float u = q.x / sz.x;
            float dg = abs((mod(floor(v), 2.0) < 0.5 ? u : 1.0 - u) - fv) * seg * 0.7071;
            bar = step(min(min(edge, hb), dg), W);
        }
        if (bar < 0.5) discard;
        ks = 0.3; shin = 30.0;
    }

    if (pattern == 8 || pattern == 13 || (pattern >= 15 && pattern <= 18)) {   // 왁뿌 금: shininess 0~1 (1 넘으면 부서지지 않는 소품)
        float ck = fShin <= 1.0 ? fShin : 0.0;
        vec2 q = faceCoord();
        float c = waxCrack(q / 0.45, ck) + 0.6 * waxCrack(q / 0.17 + 5.0, ck * ck);
        base = mix(base, base * vec3(0.5, 0.55, 0.7), clamp(c, 0.0, 1.0));       // 금: 어둡고 푸르스름
    }

    shin = max(shin, 1.0);                   // pow(0, 0) 은 NaN (블룸이 검은 네모로 번진다)
    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(normalize(wNormal), L) : 0.0;
    vec3 Hh = normalize(L + V);
    float spec = ks * pow(max(dot(N, Hh), 0.0), shin) * (shin + 8.0) / 25.0;
    // 로블록스 느낌: 그늘도 밝은 파스텔 (반구 빛이 세다)
    vec3 amb = mix(vec3(0.36, 0.31, 0.38), vec3(0.56, 0.52, 0.60), N.y * 0.5 + 0.5);
    vec3 col = base * amb * ao + (base * NdotL * 0.5 + spec) * vec3(1.0, 0.95, 0.9) * sh;
    {      // 젤리: 가장자리가 밝게 비치고 안쪽은 살짝 속이 비친다
        float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        col += (objColor * fres * 0.35 + base * 0.08) * jelly;
    }
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        col += base * max(dot(N, Lp), 0.0) * lightCol[i] * fall * fall * 0.6;
    }
    col = mix(col, fogCol(-V), fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
