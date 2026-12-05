#version 330 core
#include "scene_lib.glsl"
// 11번 방: 드림코어 "꿈의 들판". 노을 하늘 돔(분홍·보라, 무지개, 그려진 적운, 낮은 해), XP 같은 잔디 언덕과 라벤더,
// 산울타리 잎, 풀룸스 흰 타일과 물결빛, 젖은 아스팔트의 하늘 반사, 문틀 너머 노을 바다, 네온 간판 글자, 베개 천, 구름, 커다란 눈.
// 무늬: 1 외벽 바닥 · 18 하늘 돔 · 19 지형 · 20 구름 · 21 눈 · 22 산울타리 · 23 타일(texScale 1 = 실내) · 24 물 · 25 젖은 아스팔트
//       26 문 너머 풍경 · 27 네온 간판 (texScale = 글자 줄) · 28 베개 · 29 광택 플라스틱
uniform float roomTime;
uniform vec2 roomRes;

float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) { s += a * noise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return s;
}

// 노을 해: 실제 빛 방향과 같은 쪽 지평선 바로 위
vec3 sunLow() { vec3 s = normalize(sunDir); return normalize(vec3(s.x, 0.07, s.z)); }

vec3 skyGrad(vec3 d)
{
    vec3 S = sunLow();
    float toward = max(dot(normalize(vec3(d.x, 0.0, d.z) + 1e-4), normalize(vec3(S.x, 0.0, S.z))), 0.0);
    vec3 zen = vec3(0.08, 0.10, 0.42), mid = vec3(0.46, 0.30, 0.78), low = vec3(0.98, 0.42, 0.62), hor = mix(vec3(1.0, 0.55, 0.58), vec3(1.0, 0.62, 0.32), toward);
    float y = max(d.y, 0.0);
    vec3 col = mix(hor, low, smoothstep(0.0, 0.08, y));
    col = mix(col, mid, smoothstep(0.06, 0.35, y));
    col = mix(col, zen, smoothstep(0.3, 0.95, y));
    return col;
}

// 하늘 돔: 그라데이션 + 해 + 노을빛 적운 + 무지개 + 지평선 언덕
vec3 skyDome(vec3 d)
{
    vec3 S = sunLow();
    vec3 col = skyGrad(d);
    float s = max(dot(d, S), 0.0);
    col += vec3(1.0, 0.8, 0.5) * (pow(s, 900.0) * 5.0 + pow(s, 30.0) * 0.45 + pow(s, 4.0) * 0.12);
    // 무지개: 해 반대쪽 42도 고리
    float ang = degrees(acos(clamp(dot(d, -S), -1.0, 1.0)));
    float rb = (ang - 40.0) / 3.0;
    if (rb > 0.0 && rb < 1.0 && d.y > 0.0) {
        vec3 rc = clamp(abs(fract(vec3(rb) * 0.9 + vec3(0.0, 0.33, 0.67)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
        float fade = smoothstep(0.0, 0.2, rb) * smoothstep(1.0, 0.8, rb) * smoothstep(0.0, 0.12, d.y) * 0.45;
        col = mix(col, col + rc * 0.6, fade);
    }
    // 적운: 하늘 위쪽에 크게 뭉친 구름. 해 쪽 아랫면이 분홍·주황으로 빛난다
    if (d.y > 0.0) {
        vec2 p = d.xz / (d.y + 0.12) * 0.55 + vec2(roomTime * 0.006, 0.0);
        float c = fbm(p) + 0.25 * fbm(p * 2.7 + 3.0);
        float m = smoothstep(0.62, 0.85, c) * smoothstep(0.03, 0.25, d.y);
        float lit = smoothstep(0.62, 1.0, c);
        vec3 cloudCol = mix(vec3(1.0, 0.55, 0.62), vec3(1.0, 0.93, 0.88), lit);
        cloudCol = mix(cloudCol, vec3(1.0, 0.75, 0.5), pow(s, 3.0) * 0.6);
        col = mix(col, cloudCol, m * 0.92);
    }
    float az = atan(d.z, d.x);
    // 지평선: 멀리 겹친 초록 언덕 두 띠 (노을빛 안개에 묻힌다)
    float h1 = 0.012 + 0.03 * noise(vec2(az * 3.0, 1.0)) + 0.01 * noise(vec2(az * 11.0, 4.0));
    float h2 = 0.004 + 0.016 * noise(vec2(az * 6.0, 7.0));
    if (d.y < h1) col = mix(vec3(0.42, 0.52, 0.42), skyGrad(vec3(d.x, 0.02, d.z)), 0.55);
    if (d.y < h2) col = mix(vec3(0.30, 0.52, 0.26), skyGrad(vec3(d.x, 0.02, d.z)), 0.35);
    if (d.y < 0.0) {
        vec2 q = d.xz / max(-d.y, 0.02);
        vec3 field = mix(vec3(0.22, 0.52, 0.16), vec3(0.42, 0.72, 0.24), fbm(q * 0.25));
        field = mix(field, vec3(0.62, 0.48, 0.86), smoothstep(0.64, 0.7, fbm(q * 0.08 + 5.0)) * 0.7);
        col = mix(field, skyGrad(vec3(d.x, 0.01, d.z)), exp(d.y * 18.0) * 0.8);
    }
    return col;
}

// 잎 뭉치: 칸마다 둥근 덩어리 (가장 가까운 점까지 거리, 그 칸 번호)
vec2 leafCell(vec2 p, out vec2 id)
{
    vec2 ip = floor(p), fp = fract(p);
    float d1 = 9.0, d2 = 9.0;
    id = ip;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 g = vec2(x, y);
            vec2 o = vec2(hash(ip + g), hash(ip + g + 19.7)) * 0.8 + 0.1;
            float d = length(g + o - fp);
            if (d < d1) { d2 = d1; d1 = d; id = ip + g; }
            else if (d < d2) d2 = d;
        }
    return vec2(d1, d2);
}

float caustic(vec2 p, float t)
{
    float c = 0.0;
    for (int i = 0; i < 3; ++i) {
        vec2 q = p * (0.9 + 0.55 * float(i)) + vec2(t * (0.35 + 0.1 * float(i)), -t * 0.27);
        c += pow(abs(sin(q.x + sin(q.y * 1.3 + t)) * sin(q.y + sin(q.x * 1.1 - t * 0.8))), 6.0);
    }
    return c;
}

// 5x5 글자 (위 줄부터, 왼쪽이 큰 비트): E X I T G A S B R O D F M ' '
const int GLYPH[14] = int[14](33061407, 18157905, 32641183, 32641156, 16272943, 15269425, 16267326, 32045630, 32045649, 15255086, 32032318, 33061392, 18732593, 0);
const int TXT_EXIT[4] = int[4](0, 1, 2, 3);
const int TXT_GAS[3] = int[3](4, 5, 6);
const int TXT_BAR[13] = int[13](7, 5, 8, 13, 9, 11, 13, 10, 8, 0, 5, 12, 6);
int glyphAt(int line, int i)
{
    if (line == 0) return TXT_EXIT[i];
    if (line == 1) return TXT_GAS[i];
    return TXT_BAR[i];
}
// 간판 글자: 칸 안에서 켜진 점까지의 거리 (네온관처럼 둥글게)
float signText(int line, vec2 uv, vec2 size)
{
    int n = line == 0 ? 4 : (line == 1 ? 3 : 13);
    float cell = min(size.y * 0.62 / 5.0, size.x * 0.88 / (float(n) * 6.0 - 1.0));
    vec2 p = vec2(uv.x * size.x / cell + (float(n) * 6.0 - 1.0) * 0.5, uv.y * size.y / cell + 2.5);
    float best = 0.0;
    int ci = int(floor(p.x / 6.0));
    if (ci < 0 || ci >= n || p.y < -0.5 || p.y > 5.5) return 0.0;
    int g = GLYPH[glyphAt(line, ci)];
    vec2 lp = vec2(p.x - float(ci) * 6.0, 5.0 - p.y);      // 글자 안 좌표 (x 0~5, y 0~5 위에서부터)
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            ivec2 c = ivec2(floor(lp)) + ivec2(dx, dy);
            if (c.x < 0 || c.x > 4 || c.y < 0 || c.y > 4) continue;
            int bit = (4 - c.y) * 5 + (4 - c.x);
            if (((g >> bit) & 1) == 0) continue;
            float d = length(lp - (vec2(c) + 0.5));
            best = max(best, 1.0 - smoothstep(0.35, 0.75, d));
        }
    return best;
}

// 문 너머 노을 바다: 보는 방향 d, 문이 보는 쪽 f (해가 정면)
vec3 dreamSea(vec3 d, vec3 f)
{
    vec3 S = normalize(f + vec3(0.0, 0.05, 0.0));
    float s = max(dot(d, S), 0.0);
    vec3 col;
    if (d.y > 0.0) {
        col = mix(vec3(1.0, 0.68, 0.45), vec3(0.95, 0.45, 0.62), smoothstep(0.0, 0.12, d.y));
        col = mix(col, vec3(0.38, 0.3, 0.72), smoothstep(0.1, 0.5, d.y));
        vec2 p = d.xz / (d.y + 0.15) * 1.4;
        float c = smoothstep(0.55, 0.8, fbm(p + 9.0)) * smoothstep(0.02, 0.2, d.y);
        col = mix(col, vec3(0.55, 0.32, 0.62), c * 0.7);
        col += vec3(1.0, 0.85, 0.55) * (pow(s, 600.0) * 6.0 + pow(s, 20.0) * 0.5);
    } else {
        vec2 q = d.xz / max(-d.y, 0.01);
        float wave = noise(q * 3.0 + vec2(roomTime * 0.6, 0.0)) * noise(q * 7.0 - roomTime * 0.4);
        col = mix(vec3(0.28, 0.2, 0.5), vec3(0.75, 0.45, 0.6), exp(d.y * 14.0));
        float path = pow(max(dot(normalize(vec3(d.x, -d.y, d.z)), S), 0.0), 40.0);
        col += vec3(1.0, 0.75, 0.45) * path * (0.6 + 1.4 * wave);
    }
    return col * 0.85;
}

void main()
{
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 E = reflect(-V, N);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec4 nrmOut = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));

    if (pattern == 18) {
        outColor = vec4(skyDome(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 26) {     // 문틀 안: 빛 없이 다른 곳의 풍경
        vec3 f = -N * sign(dot(N, V));
        outColor = vec4(dreamSea(normalize(wPos - viewPos), f), 1.0);
        outNormal = nrmOut;
        return;
    }
    if (pattern == 27) {     // 네온 간판: 어두운 판 위에 빛나는 글자
        vec3 an = abs(oNormal);
        vec2 uv, sz;
        if (an.x > 0.5) { uv = vec2(-oPos.z * sign(oNormal.x), oPos.y); sz = objScale.zy; }
        else if (an.z > 0.5) { uv = vec2(oPos.x * sign(oNormal.z), oPos.y); sz = objScale.xy; }
        else { outColor = vec4(objColor * 0.15, 1.0); outNormal = nrmOut; return; }
        float t = signText(int(texScale + 0.5), uv, sz);
        float flick = 0.92 + 0.08 * sin(roomTime * 23.0 + texScale * 3.0) * step(0.97, fract(roomTime * 0.13 + texScale * 0.3));
        vec3 col = mix(vec3(0.05, 0.04, 0.07) + objColor * 0.06, objColor * (1.0 + emissive * 0.4) * flick, t);
        outColor = vec4(col, 1.0);
        outNormal = nrmOut;
        return;
    }
    if (pattern == 21) {     // 눈: 물체 +z 가 앞. 흰자·홍채·동공, 가끔 눈꺼풀이 감긴다
        vec3 s = normalize(oPos);
        float a = acos(clamp(s.z, -1.0, 1.0));
        float blinkT = fract(roomTime / 5.7 + 0.5);
        float open = 1.0 - smoothstep(0.0, 0.025, blinkT) * (1.0 - smoothstep(0.03, 0.07, blinkT));
        vec3 col;
        if (abs(s.y) > mix(0.02, 0.62, open) && s.z > -0.2) {
            col = mix(vec3(0.95, 0.55, 0.65), vec3(1.0, 0.75, 0.8), s.y * 0.5 + 0.5) * (0.6 + 0.4 * max(dot(N, normalize(sunDir)), 0.0));
        } else {
            float ph = atan(s.y, s.x);
            vec3 sclera = mix(vec3(1.0, 0.97, 0.96), vec3(1.0, 0.75, 0.8), smoothstep(0.6, 1.4, a));
            sclera += vec3(0.4, 0.0, 0.05) * smoothstep(0.85, 1.0, noise(vec2(ph * 14.0, a * 6.0))) * smoothstep(0.7, 1.2, a);
            vec3 iris = mix(vec3(0.45, 0.35, 0.85), vec3(0.4, 0.75, 0.95), smoothstep(0.1, 0.38, a));
            iris *= 0.75 + 0.35 * noise(vec2(ph * 18.0, a * 3.0));
            col = mix(iris, sclera, smoothstep(0.4, 0.43, a));
            col = mix(col, vec3(0.12, 0.08, 0.25), smoothstep(0.43, 0.38, a) * smoothstep(0.32, 0.4, a) * 0.8);   // 홍채 테
            col = mix(vec3(0.02, 0.01, 0.04), col, smoothstep(0.15, 0.17, a));
            vec3 H = normalize(normalize(sunDir) + V);
            col += vec3(1.0) * pow(max(dot(N, H), 0.0), 300.0) * 2.0 + vec3(1.0) * smoothstep(0.06, 0.03, length(s.xy - vec2(-0.12, 0.14))) * 1.5;
            col *= 0.85;
        }
        outColor = vec4(col, 1.0);
        outNormal = nrmOut;
        return;
    }

    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);
    vec3 lightK = col / max(dot(objColor, vec3(0.333)), 0.05);      // 빛만 (색을 나눠 낸 값)

    if (pattern == 1 || pattern == 19) {
        // XP 잔디: 짙고 옅은 초록 얼룩 + 라벤더·분홍 들꽃 무리
        vec2 q = pattern == 19 ? oPos.xz : wPos.xz;
        float g = fbm(q * 0.05);
        vec3 alb = mix(vec3(0.09, 0.30, 0.06), vec3(0.30, 0.56, 0.12), g);
        alb = mix(alb, alb * vec3(0.9, 1.05, 0.8), smoothstep(0.4, 0.7, noise(q * 0.4)));
        float lav = smoothstep(0.58, 0.68, fbm(q * 0.03 + 11.0));
        lav = max(lav, 1.0 - smoothstep(10.0, 26.0, length(q - vec2(-54.0, 54.0))));     // 바 둘레는 라벤더 밭
        vec2 fc = floor(q * 4.0);
        float h = hash(fc);
        float dotm = 1.0 - smoothstep(0.18, 0.32, length(fract(q * 4.0) - 0.5));
        float dens = mix(0.997, 0.5, lav);
        if (h > dens) {
            vec3 fl = h > 0.5 + 0.5 * dens + 0.2 ? vec3(1.0, 0.6, 0.82) : vec3(0.66, 0.5, 0.95);
            if (lav < 0.5 && hash(fc + 3.1) > 0.5) fl = vec3(1.0, 0.98, 0.92);
            alb = mix(alb, fl, dotm * 0.9);
        }
        alb = mix(alb, mix(alb, vec3(0.55, 0.45, 0.8), 0.35), lav * 0.6);
        col = alb * lightK * 0.36 + skyGrad(E) * fres * 0.1;
    } else if (pattern == 22) {
        // 산울타리: 둥근 잎 뭉치 두 겹 (큰 뭉치 위에 작은 잎). 뭉치 위쪽은 밝고 사이 틈은 어둡다. 멀면 고르게 흐려진다
        vec3 an = abs(oNormal);
        vec3 m = oPos * objScale;
        vec2 uv = an.y > 0.5 ? m.xz : (an.x > 0.5 ? m.zy : m.xy);
        float fw = clamp((fwidth(uv.x) + fwidth(uv.y)) * 1.6, 0.0, 1.0);
        vec2 id1, id2;
        vec2 c1 = leafCell(uv / 1.4, id1);
        vec2 c2 = leafCell(uv / 0.45 + 3.7, id2);
        float clump = 1.0 - smoothstep(0.0, 0.75, c1.x);                // 큰 뭉치 둥근 볼록
        float edge1 = smoothstep(0.0, 0.18, c1.y - c1.x);               // 뭉치 사이 틈
        float leaf = 1.0 - smoothstep(0.1, 0.6, c2.x);
        float edge2 = smoothstep(0.0, 0.1, c2.y - c2.x);
        float tone = hash(id1) * 0.5 + hash(id2) * 0.5;
        vec3 alb = mix(vec3(0.08, 0.22, 0.05), vec3(0.30, 0.52, 0.13), tone);
        float sh = mix(0.45, 1.1, clump) * mix(0.55, 1.0, edge1) * mix(0.75, 1.05, leaf * edge2);
        sh = mix(sh, 0.82, fw);
        alb *= sh;
        alb = mix(alb, alb * vec3(1.12, 1.05, 0.72), smoothstep(0.6, 0.8, noise(uv * 0.08 + 2.0)) * 0.5);   // 햇빛에 바랜 연두
        float hy = (oPos.y + 0.5) * objScale.y;
        if (an.y < 0.5) alb *= mix(0.5, 1.0, smoothstep(0.0, 14.0, hy));
        col = alb * lightK * 0.55;
    } else if (pattern == 23) {
        // 흰 타일 (0.5m), 연한 줄눈. 실내는 바닥·벽·천장에 물결빛
        vec3 an = abs(oNormal);
        vec3 m = oPos * objScale;
        vec2 uv = an.y > 0.5 ? m.xz : (an.x > 0.5 ? m.zy : m.xy);
        vec2 g = abs(fract(uv / 0.5) - 0.5);
        float grout = smoothstep(0.455, 0.49, max(g.x, g.y));
        vec3 alb = mix(vec3(0.93, 0.96, 1.0), vec3(0.7, 0.82, 0.9), grout);
        col = alb * lightK * 0.7 + skyGrad(E) * fres * 0.3;
        if (texScale > 0.5) {
            float c = caustic(wPos.xz * 0.5 + wPos.y * 0.3, roomTime * 1.2);
            col = col * vec3(0.9, 0.97, 1.02) + vec3(0.35, 0.85, 1.0) * c * 0.1;
        }
    } else if (pattern == 24) {
        float c = caustic(wPos.xz * 0.45, roomTime * 1.3);
        vec3 water = mix(vec3(0.05, 0.6, 0.85), vec3(0.4, 0.95, 1.0), 0.5 + 0.5 * noise(wPos.xz * 0.2 + roomTime * 0.2));
        col = mix(water * (0.55 + 0.45 * c), skyDome(E), 0.08 + 0.45 * fres) + vec3(0.8, 1.0, 1.0) * c * 0.2;
    } else if (pattern == 25) {
        // 젖은 아스팔트: 물웅덩이가 하늘을 비춘다 (물결로 살짝 흔들림)
        vec2 q = wPos.xz;
        float puddle = smoothstep(0.47, 0.53, fbm(q * 0.08));
        vec2 rip = vec2(noise(q * 2.0 + roomTime * 0.5), noise(q * 2.0 - roomTime * 0.4)) - 0.5;
        vec3 Er = normalize(vec3(E.x + rip.x * 0.04, abs(E.y), E.z + rip.y * 0.04));
        vec3 asph = vec3(0.12, 0.11, 0.14) * (0.8 + 0.4 * noise(q * 3.0));
        vec3 base = asph * lightK * 0.8;
        col = mix(base + skyDome(Er) * 0.2 * fres, skyDome(Er) * 0.6, puddle);
        col += (lightK - vec3(0.6)) * 0.05;
    } else if (pattern == 28) {
        // 베개 천: 아주 고운 결 + 그늘은 분홍빛, 빛 받는 쪽은 크림색
        float weave = 0.96 + 0.04 * noise(oPos.xz * 60.0);
        float wrap = dot(N, normalize(sunDir)) * 0.5 + 0.5;
        vec3 alb = objColor * weave;
        col = alb * (lightK * 0.45 + mix(vec3(0.42, 0.36, 0.46), vec3(0.62, 0.56, 0.52), wrap));     // 천이 빛을 머금어 그늘도 밝다
    } else if (pattern == 20) {
        // 구름: 위는 크림빛 흰색, 아래는 노을 분홍·주황. 둥근 결
        float up = N.y * 0.5 + 0.5;
        float wrap = max(dot(N, normalize(sunDir)) * 0.5 + 0.5, 0.0);
        vec3 top = vec3(1.0, 0.96, 0.93), bot = mix(vec3(1.0, 0.55, 0.68), vec3(1.0, 0.7, 0.45), wrap);
        vec3 alb = mix(bot, top, smoothstep(0.25, 0.85, up));
        alb *= objColor;
        alb *= 0.88 + 0.12 * noise(oPos.xz * 3.0 + oPos.y * 2.0);
        col = alb * (0.55 + 0.6 * wrap) + vec3(1.0, 0.9, 0.95) * fres * 0.25;
    } else if (pattern == 29) {
        col = col + skyDome(E) * (0.15 + 0.6 * fres);
    } else if (pattern == 5) {
        col += skyGrad(E) * fres * 0.3;
    }

    // 노을 색감: 따뜻하게, 그늘은 보랏빛, 채도 살짝 올림. 안개는 분홍 라벤더
    if (pattern != 20) {
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col *= vec3(1.06, 0.93, 0.95);
        col += vec3(0.05, 0.02, 0.09) * (1.0 - smoothstep(0.0, 0.45, l));
        col = mix(vec3(l), col, 1.15);
    }
    vec3 haze = mix(vec3(0.95, 0.55, 0.68), vec3(0.55, 0.45, 0.85), clamp(wPos.y / 180.0, 0.0, 1.0));
    col = mix(col, haze, (1.0 - exp(-fogDensity * 0.4 * dist)) * 0.6);

    // 화면: 가장자리 부드러운 분홍 비네트 (꿈속처럼)
    if (roomRes.x > 0.0) {
        vec2 sc = gl_FragCoord.xy / roomRes;
        float vig = length((sc - 0.5) * vec2(1.0, 0.85));
        col = mix(col, col * vec3(1.02, 0.86, 0.98) + vec3(0.06, 0.02, 0.06), smoothstep(0.4, 0.85, vig));
    }
    outColor.rgb = col;
}
