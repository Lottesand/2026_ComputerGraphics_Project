#version 330 core
#include "scene_lib.glsl"
// 20번 방: 비키니 시티 물속, 원작 배경 그림 같은 카툰 (방 스타일 FLAT: 후처리 없이 여기서 다 칠한다).
//  - 빛은 두 단 (밝은 면 / 보랏빛 그늘), 채도 높게
//  - 붓질: 면마다 비스듬한 붓결 얼룩
//  - 잉크 선: 모델은 실루엣 쪽(가장자리)을, 상자는 모서리를 그 물체 색을 어둡게 한 색으로 (검정이 아니라 원작처럼 짙은 갈색·남색)
//  - 바닥 모래: 회백 모래 + 빨강·파랑·초록·노랑 잔점
//  - 하늘(열린 방 밖): 위는 청록, 아래로 갈수록 파랑. 꽃구름 테두리가 떠 있다
//  - 물: 옅은 물빛 안개, 윗면에 살짝 코스틱. 무늬 8 = 거품, 9 = 하늘 돔

uniform float roomTime;     // 방 draw() 가 매 프레임 넣는다
uniform mat3 roomRot;       // 월드 → 방 좌표 회전 (방 가운데 roomC 기준)
uniform vec3 roomC;

const float TAU = 6.2831853;
// 이 방은 FLAT (마지막에 pow(1/2.2)) 이라, 여기서 고른 색(화면 색)을 미리 되돌려 바래지 않게 한다
vec3 toLinear(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }

float caustic(vec2 xz, float t)
{
    vec2 p = mod(xz * 0.08 * TAU, TAU) - 250.0;
    vec2 i = p;
    float c = 1.0, inten = 0.005;
    for (int n = 0; n < 4; ++n) {
        float tt = t * (1.0 - 3.5 / float(n + 1));
        i = p + vec2(cos(tt - i.x) + sin(tt + i.y), sin(tt - i.y) + cos(tt + i.x));
        c += 1.0 / length(vec2(p.x / (sin(i.x + tt) / inten), p.y / (cos(i.y + tt) / inten)));
    }
    c /= 4.0;
    c = 1.17 - pow(c, 1.4);
    return clamp(pow(abs(c), 8.0), 0.0, 1.5);
}

float bayer(vec2 f)
{
    ivec2 p = ivec2(mod(f, 4.0));
    int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (float(m[p.y * 4 + p.x]) + 0.5) / 16.0;
}

vec3 saturateCol(vec3 c, float k) { float l = dot(c, vec3(0.299, 0.587, 0.114)); return max(mix(vec3(l), c, k), 0.0); }

// 꽃구름 하나: 가운데 c, 반지름 r 인 꽃잎 다섯 장 윤곽. 선 위면 1
float flowerLine(vec2 p, vec2 c, float r, float rot, float w)
{
    vec2 d = p - c;
    float a = atan(d.y, d.x) + rot;
    float R = r * (0.62 + 0.38 * abs(cos(a * 2.5)));       // 둥근 꽃잎 5장
    float inner = r * 0.22;                                  // 가운데 작은 동그라미
    float l = length(d);
    return max(1.0 - smoothstep(w * 0.5, w, abs(l - R)), 1.0 - smoothstep(w * 0.5, w, abs(l - inner)));
}

// 하늘 (방 좌표 보는 방향 d): 위 청록 → 수평선 파랑, 아래는 먼 모래 바닥
vec3 skyColor(vec3 d)
{
    vec3 top = vec3(0.16, 0.66, 0.66), mid = vec3(0.05, 0.42, 0.78), sand = vec3(0.66, 0.70, 0.58);
    if (d.y < 0.0) return mix(mid, sand, smoothstep(0.0, 0.08, -d.y));
    return mix(mid, top, smoothstep(0.0, 0.55, d.y));
}

void main()
{
    vec3 V = normalize(viewPos - wPos);
    if (pattern == 9) {
        vec3 d = roomRot * -V;
        vec3 c = skyColor(d);
        if (d.y > 0.04) {
            // 꽃구름: 하늘 평면에 띄엄띄엄. 칸마다 하나, 색 넷 (주황 · 보라 · 연두 · 하늘)
            vec2 sp = d.xz / d.y * 3.0;
            vec2 cell = floor(sp / 1.6);
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i) {
                    vec2 cc = cell + vec2(i, j);
                    float h = hash(cc);
                    if (h > 0.28) continue;
                    vec2 ctr = (cc + vec2(0.3 + 0.4 * hash(cc + 3.1), 0.3 + 0.4 * hash(cc + 7.7))) * 1.6;
                    float r = 0.35 + 0.3 * hash(cc + 1.7);
                    float line = flowerLine(sp, ctr, r, hash(cc + 5.0) * 6.0 + roomTime * 0.02, 0.045 / max(d.y, 0.2));
                    int k = int(hash(cc + 9.3) * 4.0);
                    vec3 fc = k == 0 ? vec3(0.95, 0.45, 0.10) : k == 1 ? vec3(0.45, 0.30, 0.85) : k == 2 ? vec3(0.55, 0.85, 0.20) : vec3(0.55, 0.85, 1.0);
                    c = mix(c, fc, line * smoothstep(0.12, 0.35, d.y));
                }
        }
        outColor = vec4(toLinear(c), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (alpha < 0.99 || pattern == 6 || pattern == 7) { sceneMain(); return; }   // 포털 막·특수 무늬는 엔진 그대로

    vec3 N = normalize(wNormal);
    vec3 lp = roomC + roomRot * (wPos - roomC);         // 방 좌표 (바닥 y = 0, 수면 ≈ 179)
    vec3 ln = roomRot * N;
    float dist = length(wPos - viewPos);
    float t = roomTime;

    // ---- 바탕색 (엔진과 같은 방식: 모델 텍스처 / 상자 텍스처 / 단색) ----
    vec3 base;
    bool isModel = pattern == 5;
    vec2 q = abs(ln.y) > 0.5 ? lp.xz : (abs(ln.x) > 0.5 ? lp.zy : lp.xy);   // 면에 맞는 평면 좌표 (m)
    if (isModel) {
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
    } else if (texLayer >= 0) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        vec2 tc = texScale > 0.0 ? uv / texScale : uv / sz + 0.5;
        base = mix(objColor, objColor * texture(albedoTex, vec3(tc, float(texLayer))).rgb, 0.35);   // 무늬는 옅게, 색은 그대로
    } else {
        base = objColor;
    }

    if (pattern == 10) {
        // 나무 돔 유리: 가운데는 비쳐 보이고(디더), 가장자리로 갈수록 하늘빛 유리 + 흰 반사 줄, 테두리는 남색 잉크
        float rim = 1.0 - abs(dot(N, V));
        if (bayer(gl_FragCoord.xy) > 0.18 + 0.82 * pow(rim, 1.5)) discard;
        float glint = smoothstep(0.92, 0.97, abs(dot(reflect(-V, N), normalize(sunDir))));
        vec3 g = mix(vec3(0.70, 0.92, 1.0), vec3(0.95, 1.0, 1.0), rim) + glint * 0.6;
        g = mix(g, vec3(0.18, 0.32, 0.62), smoothstep(0.88, 0.95, rim));
        outColor = vec4(toLinear(g), 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    if (pattern == 8) {
        // 거품: 가운데는 디더로 비우고, 가장자리 하늘빛 + 위쪽 반짝
        float rim = pow(1.0 - max(dot(N, V), 0.0), 2.0);
        if (bayer(gl_FragCoord.xy) > 0.25 + 0.75 * rim) discard;
        float glint = pow(max(dot(reflect(-V, N), transpose(roomRot) * vec3(0.0, 1.0, 0.0)), 0.0), 40.0);
        base = mix(vec3(0.30, 0.70, 0.95), vec3(0.95, 1.0, 1.0), 0.2 + rim * 0.8) + glint;
        outColor = vec4(toLinear(base), 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }

    // ---- 바닥 모래: 회백 + 색 잔점 (원작 바닥 그림) ----
    bool floorTop = !isModel && ln.y > 0.5 && lp.y < 0.3 && objScale.x > 60.0;
    if (floorTop) {
        base = vec3(0.70, 0.74, 0.62) * (0.92 + 0.12 * noise(lp.xz * 0.08));
        vec2 g = lp.xz / 0.55;
        vec2 cid = floor(g);
        float h = hash(cid);
        if (h < 0.06) {
            float r = length(fract(g) - 0.5 - (vec2(hash(cid + 2.3), hash(cid + 4.1)) - 0.5) * 0.4);
            int k = int(hash(cid + 8.8) * 4.0);
            vec3 dc = k == 0 ? vec3(0.85, 0.25, 0.20) : k == 1 ? vec3(0.25, 0.45, 0.90) : k == 2 ? vec3(0.35, 0.70, 0.30) : vec3(0.95, 0.80, 0.25);
            base = mix(base, dc, 1.0 - smoothstep(0.08, 0.13, r));
        }
    }

    // ---- 붓결: 비스듬한 긴 붓 자국 얼룩 + 아주 고운 결 ----
    vec2 bq = isModel ? fUV * 40.0 : q;
    float stroke = noise(vec2(dot(bq, vec2(0.8, 0.6)) * 0.35, dot(bq, vec2(-0.6, 0.8)) * 3.0));
    float fine = noise(bq * 9.0);
    base *= 0.90 + 0.16 * stroke + 0.05 * fine;
    base = saturateCol(base, 1.25);

    // ---- 빛: 두 단 (밝은 면 / 보랏빛 그늘). 그림자도 그늘로 ----
    vec3 L = normalize(sunDir);
    float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
    float b = smoothstep(0.18, 0.26, lit);
    vec3 light = mix(vec3(0.66, 0.66, 0.86), vec3(1.08, 1.04, 0.98), b);
    light *= 0.92 + 0.10 * clamp(ln.y, 0.0, 1.0);        // 윗면이 조금 더 밝다
    vec3 col = base * light;
    // 점광원은 한 단으로 (따뜻한 창빛·해파리 분홍)
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        float nl = max(dot(N, lv / d), 0.0) * fall;
        col += base * lightCol[i] * step(0.25, nl) * 0.18;
    }
    // 반짝 하이라이트 (모델의 둥근 면에 흰 붓 한 번)
    if (isModel) col += vec3(1.0) * step(0.93, pow(max(dot(reflect(-L, N), V), 0.0), 8.0)) * 0.18;

    // ---- 잉크 선: 물체 색을 짙게 한 색 ----
    vec3 ink = saturateCol(base * vec3(0.35, 0.22, 0.30), 1.4);
    float inkA = 0.0;
    if (isModel) {
        float rim = 1.0 - max(dot(normalize(wNormal), V), 0.0);
        inkA = smoothstep(0.70, 0.80, rim);
    } else if (!floorTop) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        vec2 e = sz * 0.5 - abs(uv);
        float w = 0.05 + dist * 0.0018;                  // 멀어도 선이 남게
        inkA = 1.0 - smoothstep(w * 0.6, w, min(e.x, e.y));
    }
    col = mix(col, ink, inkA * 0.85);

    // 윗면에 아주 옅은 물결 빛
    if (ln.y > 0.5) col += vec3(0.6, 0.95, 1.0) * caustic(lp.xz + vec2(t * 0.7, t * 0.4), t * 0.9) * 0.06;

    col += objColor * emissive;

    // ---- 물빛 안개: 옅게, 하늘과 같은 색으로 (멀리 것이 하늘에 녹는다) ----
    vec3 fogC = skyColor(normalize(lp - (roomC + roomRot * (viewPos - roomC))));
    float fog = 1.0 - exp(-0.0042 * dist);
    col = mix(col, fogC, fog * 0.85);

    outColor = vec4(toLinear(col), 1.0);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
