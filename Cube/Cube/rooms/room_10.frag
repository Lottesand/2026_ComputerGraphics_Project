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
    float c = fbm(q * 0.035 + vec2(3.0, 7.0));
    col = mix(col, vec3(0.30, 0.32, 0.46), smoothstep(0.5, 0.8, c) * 0.7);    // 구름
    vec2 g = q / 2.2;
    float star = step(0.985, hash(floor(g))) * smoothstep(0.18, 0.0, length(fract(g) - 0.5));
    col += vec3(1.0, 0.96, 0.85) * star * 1.6 * (1.0 - smoothstep(0.55, 0.75, c));
    return col;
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
    if (pattern == 19) { outColor.rgb = mix(stainedGlass(N) * (0.3 + 0.5 * emissive), fogC, fog * 0.6); return; }

    vec3 base;
    bool shell = max(objScale.x, max(objScale.y, objScale.z)) > 150.0;
    if (shell) {
        vec2 q = faceUV(N, wPos);
        if (N.y > 0.5) {            // 요크석 판석: 엇갈린 3×2m 판, 판마다 색이 조금씩
            vec2 g = vec2(q.x / 3.0 + 0.5 * floor(q.y / 2.0), q.y / 2.0);
            vec2 f = abs(fract(g) - 0.5);
            float joint = smoothstep(0.47, 0.49, max(f.x, f.y));
            base = mix(vec3(0.61, 0.56, 0.47), vec3(0.71, 0.66, 0.56), hash(floor(g))) * (1.0 - 0.1 * noise(q * 1.3)) * (1.0 - 0.55 * joint);
        } else {                    // 사암 벽돌: 1.8×0.9m 줄눈
            vec2 g = vec2(q.x / 1.8 + 0.5 * floor(q.y / 0.9), q.y / 0.9);
            vec2 f = abs(fract(g) - 0.5);
            float joint = smoothstep(0.44, 0.48, max(f.x * 1.0, f.y));
            base = vec3(0.54, 0.49, 0.42) * (0.85 + 0.2 * hash(floor(g))) * (1.0 - 0.12 * noise(q * 0.8)) * (1.0 - 0.45 * joint);
        }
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
