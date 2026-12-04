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

const vec3 CANDLE = vec3(1.0, 0.66, 0.34);
const vec3 NIGHT = vec3(0.106, 0.137, 0.25);     // #1B2340

// 면 위 2D 좌표 (법선에 맞는 평면)
vec2 faceUV(vec3 N, vec3 p) { return abs(N.y) > 0.5 ? p.xz : (abs(N.x) > 0.5 ? p.zy : p.xy); }

vec3 skyCeiling(vec3 p, vec3 N)
{
    vec2 q = faceUV(N, p);
    float h = smoothstep(130.0, 179.0, p.y);                       // 벽 띠는 아래로 갈수록 어둡게 (수평선 쪽이 살짝 밝다)
    vec3 col = mix(vec3(0.16, 0.17, 0.32), NIGHT * 0.8, h);
    // 별: 반짝인다
    vec2 g = q / 2.2;
    vec2 gi = floor(g);
    float hs = hash(gi);
    float star = step(0.985, hs) * smoothstep(0.18, 0.0, length(fract(g) - 0.5));
    star *= 0.55 + 0.45 * sin(roomTime * (1.5 + 3.0 * hash(gi + 7.0)) + hs * 60.0);
    col += vec3(1.0, 0.96, 0.85) * star * 1.8;
    // 달 (천장, 방 좌표 (38, -42), 반지름 9): 둥근 판 + 바다 무늬 + 달무리
    if (N.y < -0.5) {
        vec2 m = p.xz - vec2(38.0, -42.0);
        float d = length(m), R = 9.0;
        col += vec3(0.55, 0.6, 0.8) * exp(-max(d - R, 0.0) / 9.0) * 0.45;
        float maria = smoothstep(0.45, 0.7, fbm(m * 0.18 + 4.0));
        float crater = smoothstep(0.12, 0.0, abs(fract(fbm(m * 0.6) * 4.0) - 0.5) - 0.3);
        vec3 moon = vec3(0.95, 0.93, 0.85) * (1.0 - 0.28 * maria - 0.08 * crater) * (0.9 + 0.1 * (1.0 - d / R));
        col = mix(col, moon * 1.6, smoothstep(R, R - 0.35, d));
    }
    // 구름: 천천히 흘러가며 별과 달을 가린다
    float c = fbm(q * 0.035 + vec2(3.0, 7.0) + vec2(roomTime * 0.006, roomTime * 0.002));
    col = mix(col, vec3(0.30, 0.32, 0.46), smoothstep(0.5, 0.8, c) * 0.75);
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

// 둥근 시계판 (무늬 22): 금테, 크림색 판, 시·분 눈금, 도는 바늘. 원 밖은 버린다
vec3 clockFace(vec2 uv)
{
    float r = length(uv);
    float ang = atan(uv.x, uv.y);                                     // 12시 = 0, 시계 방향 +
    vec3 col = mix(vec3(0.96, 0.91, 0.76), vec3(0.78, 0.70, 0.52), r * r);
    col *= 0.92 + 0.08 * noise(uv * 30.0);
    float sec = 3.14159265 / 6.0;
    float dh = abs(mod(ang + sec * 0.5, sec) - sec * 0.5) * r;
    col = mix(col, vec3(0.12, 0.09, 0.06), step(dh, 0.028) * step(0.64, r) * step(r, 0.84));
    float sm = 3.14159265 / 30.0;
    float dm = abs(mod(ang + sm * 0.5, sm) - sm * 0.5) * r;
    col = mix(col, vec3(0.2, 0.15, 0.1), step(dm, 0.007) * step(0.78, r) * step(r, 0.84));
    col = mix(col, vec3(0.45, 0.33, 0.15), smoothstep(0.855, 0.865, r) * (1.0 - smoothstep(0.875, 0.885, r)));
    vec3 gold = vec3(0.78, 0.6, 0.26) * (0.75 + 0.35 * noise(vec2(ang * 20.0, r * 40.0)));
    col = mix(col, gold, smoothstep(0.895, 0.905, r));
    // 바늘: 분침 1분에 한 바퀴, 시침은 그 1/12
    float am = roomTime * 6.2831853 / 60.0 + 1.3, ah = am / 12.0 + 2.1;
    for (int i = 0; i < 2; ++i) {
        float a = i == 0 ? am : ah, L = i == 0 ? 0.72 : 0.48, wd = i == 0 ? 0.022 : 0.036;
        vec2 dir = vec2(sin(a), cos(a));
        float t = clamp(dot(uv, dir), -0.08, L);
        float dist = length(uv - dir * t) - wd * (1.0 - 0.5 * t / L);
        col = mix(col, vec3(0.08, 0.06, 0.05), 1.0 - smoothstep(0.0, 0.006, dist));
    }
    col = mix(col, gold * 1.2, 1.0 - smoothstep(0.045, 0.055, r));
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

    if (pattern == 18) { outColor.rgb = mix(skyCeiling(wPos, N), fogC, fog * 0.3); return; }
    if (pattern == 22 || pattern == 23) {
        vec2 uv = oPos.xy / objScale.xy * 2.0;
        if (pattern == 22) uv.x = -uv.x;                  // +z 벽: 방 안에서 보면 x 가 거꾸로
        if (dot(uv, uv) > 1.0) discard;
        vec3 c = pattern == 22 ? clockFace(uv) * 1.1 : roseWindow(uv) * (0.4 + 0.5 * emissive);
        outColor.rgb = mix(c, fogC, fog * 0.4);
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
