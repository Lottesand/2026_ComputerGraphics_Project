#version 330 core
#include "scene_lib.glsl"
// 23번 방: 롯데월드 어드벤처 실내. 코드 텍스처 대신 재질마다 이 셰이더가 무늬를 그린다 (상자가 상자처럼 안 보이게):
//   TEX_TILE   바닥 = 테라코타 판석 (돌마다 색, 줄눈, 6m 마다 밝은 띠) / 옆면 = 벽돌·기와 줄
//   TEX_PANEL  페인트칠한 판재 (옅은 이음매, 아래쪽 때)       TEX_CONCRETE 회벽 (큰 얼룩 + 고운 결)
//   TEX_GLASS  유리 (창살 격자 + 하늘 반사)                    TEX_METAL    칠한 강철 (광택)
//   무늬 13~16 = 사진 텍스처 (room_23.cpp 가 유닛 8~11 에 묶음): 13 파란 슬레이트 지붕 · 14 돌 판석 바닥 · 15 사암 벽 · 16 회벽
//   무늬 8 나뭇잎 · 9 물 · 10 얼음 · 11 바위 · 12 링크 둘레 고리의 가게 창 줄 (켜진 창·꺼진 창 번갈아) (room_23.cpp 의 PT)
//   상자 면 (법선이 축과 나란한 것) 은 테두리에 밝은 모따기 선. 모델 (5)·솔질 금속 (4)·발광체는 기본 셰이딩 그대로

const int TEX_CONCRETE_L = 0, TEX_TILE_L = 1, TEX_GLASS_L = 2, TEX_METAL_L = 3, TEX_PANEL_L = 4;   // cube.h TexLayer

uniform sampler2D r23Roof, r23Floor, r23Stone, r23Plaster;

// 사진 텍스처: 밝기 결은 텍스처, 색은 재질 색 (keep 만큼 텍스처 자체 색도 남긴다). jpg 는 sRGB → 선형으로
vec3 photo(sampler2D t, vec2 q, float keep)
{
    vec3 c = pow(texture(t, q).rgb, vec3(2.2)), m = pow(textureLod(t, vec2(0.5), 12.0).rgb, vec3(2.2));
    float lm = max(dot(m, vec3(0.2126, 0.7152, 0.0722)), 0.02);
    return objColor * mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c * (dot(m, vec3(0.333)) / max(m, vec3(0.02))), keep) / lm;
}

float fbm(vec2 p) { return noise(p) * 0.5 + noise(p * 2.03) * 0.25 + noise(p * 4.01) * 0.125 + noise(p * 8.0) * 0.0625; }

// 바닥 판석: 0.75m 돌, 2줄마다 반 칸 어긋남, 줄눈, 돌마다 색·닳음
vec3 pavers(vec3 c, vec2 q, float s)
{
    vec2 g = q / s;
    g.x += step(1.0, mod(floor(g.y), 2.0)) * 0.5;
    vec2 id = floor(g), f = abs(fract(g) - 0.5);
    float grout = smoothstep(0.455, 0.49, max(f.x, f.y));
    float h = hash(id);
    vec3 stone = c * (0.86 + 0.22 * h) * vec3(1.0, 0.97 + 0.06 * hash(id + 3.1), 0.95 + 0.08 * hash(id + 7.3));
    stone *= 1.0 - 0.10 * fbm(q * 1.3) - 0.05 * noise(q * 11.0);
    vec2 band = abs(fract(q / 6.0) - 0.5);                         // 6m 마다 밝은 돌 띠
    stone = mix(stone, c * 1.25 + 0.05, smoothstep(0.455, 0.47, max(band.x, band.y)) * 0.6);
    return mix(stone, c * 0.45, grout);
}

// 벽돌·기와: 높이 s 줄, 줄마다 반 칸 어긋남
vec3 bricks(vec3 c, vec2 q, float s)
{
    vec2 g = vec2(q.x / (s * 2.2), q.y / s);
    g.x += step(1.0, mod(floor(g.y), 2.0)) * 0.5;
    vec2 id = floor(g), f = fract(g);
    float mortar = max(smoothstep(0.92, 0.97, f.y), smoothstep(0.95, 0.99, abs(f.x - 0.5) * 2.0));
    vec3 b = c * (0.82 + 0.3 * hash(id)) * (1.0 - 0.08 * noise(q * 9.0));
    b *= 1.0 - 0.25 * (1.0 - f.y) * (1.0 - f.y) * 0.4;           // 기와 아랫단 그늘
    return mix(b, c * 0.5 + 0.12, mortar);
}

// 방 스타일 OW 후처리 (AO·블룸·ACES·채도·FXAA) 가 톤을 끝낸다. 여기선 HDR 그대로 채도만 미리 올린다 (사진의 쨍한 파랑·빨강)
vec3 grade(vec3 c)
{
    c *= 0.62;                                                       // 노출: 흰 회랑이 하얗게 날아가지 않게
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(mix(vec3(l), c, 1.38), 0.0);
    return c * pow(max(l, 1e-4) / 0.35, 0.12) * vec3(1.03, 1.0, 0.95);   // 살짝 대비 (밝은 곳 더 밝게) + 따뜻하게
}
const float FOG_MUL = 0.22;
const vec3 FOG_C = vec3(0.86, 0.84, 0.78);                       // 실내 공기: 옅은 크림 (기본 주황 하늘 안개 대신)

void main()
{
    if (pattern == 4 || pattern == 5 || emissive > 0.3) {
        sceneMain();
        // sceneMain 은 짙은 안개를 이미 섞었다: 옅은 안개 몫만 남기도록 되돌린다
        float dist = length(viewPos - wPos);
        float f1 = 1.0 - exp(-fogDensity * dist), f2 = 1.0 - exp(-fogDensity * FOG_MUL * dist);
        vec3 c = f1 < 0.999 ? (outColor.rgb - fogColor * f1) / (1.0 - f1) : outColor.rgb;
        outColor.rgb = grade(mix(c, FOG_C, f2));
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - wPos);
    vec3 an = abs(oNormal);
    bool top = an.y > 0.5;
    bool flatFace = max(an.x, max(an.y, an.z)) > 0.999;           // 상자 면 (곡면 도형은 아님)
    vec2 uv = top ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
    vec2 sz = top ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
    float vUp = oPos.y + objScale.y * 0.5;                           // 상자 바닥에서 높이
    float sc = texScale > 0.0 ? texScale : 4.0;

    vec3 base = objColor;
    float ks = Ks, shin = fShin;
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 glowAdd = vec3(0.0);

    if (pattern == 8) {                                   // 나뭇잎: 덩어리 + 틈 그늘 + 끝 햇빛
        vec3 p = oPos * 2.2;
        float n = noise(p.xy) * 0.34 + noise(p.yz * 1.3) * 0.33 + noise(p.zx * 1.7 + 3.0) * 0.33;
        float m = noise(p.xy * 3.1 + p.z) * 0.5 + noise(p.zy * 3.7) * 0.5;
        base = objColor * mix(0.45, 1.25, n) * mix(vec3(0.85, 1.0, 0.8), vec3(1.15, 1.08, 0.7), smoothstep(0.55, 0.8, m));
        ks = 0.05; shin = 8.0;
    } else if (pattern == 9) {                            // 물: 물결 무늬 + 하늘 반사
        vec2 q = uv * 0.9;
        float r = abs(noise(q * 2.0 + vec2(0.0, 3.0)) - 0.5) + abs(noise(q * 3.3 + 7.0) - 0.5);
        float caustic = pow(1.0 - clamp(r * 1.6, 0.0, 1.0), 4.0);
        base = objColor * (0.75 + 0.2 * fbm(q)) + vec3(0.55, 0.8, 0.9) * caustic * 0.35;
        base = mix(base, vec3(0.75, 0.88, 1.0), fres * 0.6);
        ks = 1.0; shin = 120.0;
    } else if (pattern == 10) {                           // 얼음: 뿌연 결 + 스케이트 긁힘 (휘는 선) + 강한 광택
        vec2 q = uv;
        float cloud = fbm(q * 0.35);
        float scr = 0.0;
        for (int i = 0; i < 3; ++i) {
            float a = float(i) * 2.1;
            vec2 r = mat2(cos(a), -sin(a), sin(a), cos(a)) * q;
            float l = abs(fract(r.y * 0.7 + 0.6 * sin(r.x * 0.15 + a)) - 0.5);
            scr += (1.0 - smoothstep(0.0, 0.02, l)) * step(0.45, noise(r * 0.3 + a));
        }
        base = objColor * (0.9 + 0.12 * cloud) - vec3(0.04, 0.02, 0.0) * cloud + vec3(0.08) * min(scr, 1.0);
        ks = 1.2; shin = 140.0;
    } else if (pattern == 11) {                           // 바위: 층 + 금 + 이끼 낀 윗면
        vec2 q = uv / sc * 2.0;
        float n = fbm(q * 1.5 + vec2(0.0, oPos.y * 0.2));
        float strata = 0.5 + 0.5 * sin(oPos.y * 3.0 + n * 6.0);
        float crack = 1.0 - smoothstep(0.0, 0.035, abs(noise(q * 2.5) - 0.5));
        base = objColor * (0.7 + 0.45 * n) * (0.9 + 0.12 * strata) * (1.0 - 0.45 * crack);
        if (top) base = mix(base, vec3(0.28, 0.42, 0.22), smoothstep(0.45, 0.7, noise(q * 3.0)) * 0.7);
        ks = 0.05; shin = 8.0;
    } else if (pattern == 12) {                           // 고리 둘레 가게 창: 40 칸, 칸 앞 절반은 불 켜진 진열창 (창살 셋), 뒤 절반은 어두운 유리
        float ang = atan(oPos.z / objScale.z, oPos.x / objScale.x) / 6.28318 + 0.5;
        float seg = ang * 40.0, f = fract(seg), vv = oPos.y / objScale.y + 0.5;
        float id = floor(seg);
        float frame = max(step(vv, 0.06), step(0.9, vv));
        if (f < 0.5 && frame < 0.5) {
            float mull = step(abs(fract(f * 6.0) - 0.5), 0.06);
            vec3 warm = mix(vec3(1.0, 0.86, 0.62), vec3(0.95, 0.92, 1.0), hash(vec2(id, 4.0)));
            base = mix(warm * (0.75 + 0.3 * hash(vec2(id, 2.0))), vec3(0.2), mull);
            glowAdd = base * (1.0 - mull) * 0.9;
        } else {
            base = frame > 0.5 ? vec3(0.85, 0.82, 0.76) : objColor * (0.8 + 0.3 * fres);
        }
        ks = 0.6; shin = 64.0;
    } else if (pattern == 17) {                           // 천창 유리 (c053): 안에서 보면 낮빛으로 빛나는 민트·흰 유리 + 흰 창살, 반돔은 방사 격자. 밖에서 보면 하늘 비친 유리
        vec2 p = wPos.xz;
        float ex = abs(p.x) - 75.0;                       // 반돔 중심 x = ±75 (room_23.cpp VL)
        vec2 g = ex > 0.0 ? vec2(atan(p.y, ex) * 33.0 / 1.6, length(vec2(ex, p.y)) / 2.2)   // 반돔: 호 길이 1.6m · 반지름 2.2m 칸
                          : vec2(p.x / 2.5, p.y / 1.6);   // 볼트: 축 2.5m · 둘레 1.6m 칸
        vec2 f = abs(fract(g) - 0.5);
        float mull = max(smoothstep(0.40, 0.44, f.x), smoothstep(0.40, 0.44, f.y));
        vec2 big = abs(fract(g / vec2(3.0, 5.0)) - 0.5);  // 굵은 철골 (3칸·5칸마다)
        mull = max(mull, max(smoothstep(0.46, 0.47, big.x), smoothstep(0.46, 0.47, big.y)));
        float h = hash(floor(g));
        float dc = abs(viewPos.x) < 75.0 ? abs(viewPos.z) : length(vec2(abs(viewPos.x) - 75.0, viewPos.z));
        if (viewPos.y > 35.0 && (dc > 33.0 || viewPos.y > 53.0)) {   // 지붕 위 (방 밖) 에서 본 바깥면
            vec3 sky = mix(vec3(0.42, 0.55, 0.62), vec3(0.85, 0.9, 0.92), fres);
            base = mix(sky * (0.85 + 0.2 * h), vec3(0.88), mull);
            ks = 1.0; shin = 128.0;
        } else {                                          // 안: 빛나는 판 (가운데가 더 밝게)
            if (an.y < 0.5) mull = 0.0;                   // 계단 판 옆면: 창살이 한 줄로 번지지 않게 판만
            vec3 pane = mix(vec3(0.55, 0.86, 0.84), vec3(0.90, 0.97, 0.92), 0.5 + 0.5 * noise(p * 0.05)) * (0.88 + 0.14 * h);
            pane *= an.y < 0.5 ? 0.8 : 1.0;
            base = mix(pane * 0.25, vec3(0.93, 0.95, 0.96), mull);
            glowAdd = pane * (1.0 - mull) * 1.25 + vec3(0.72, 0.78, 0.80) * mull * 0.42;   // 창살도 역광에 흰빛 (안 그러면 갈색 줄)
            ks = 0.3; shin = 32.0;
        }
    } else if (pattern == 18) {                           // 평지붕: 안은 짙은 청록 칠 천장 (c053) + 우물 격자, 밖 (윗면) 은 초록 평지붕
        if (top && N.y > 0.0) {
            vec2 g = abs(fract(wPos.xz / 6.0) - 0.5);
            base = vec3(0.22, 0.42, 0.30) * (0.85 + 0.15 * fbm(wPos.xz * 0.05)) * (1.0 - 0.25 * smoothstep(0.47, 0.49, max(g.x, g.y)));
        } else {
            vec2 g = abs(fract(wPos.xz / 5.0) - 0.5);
            float coffer = smoothstep(0.38, 0.42, max(g.x, g.y));
            base = mix(vec3(0.07, 0.24, 0.28), vec3(0.11, 0.33, 0.36), coffer) * (1.0 - 0.1 * fbm(wPos.xz * 0.08));
            float star = step(0.985, hash(floor(wPos.xz * 1.3))) * (1.0 - smoothstep(0.12, 0.2, length(fract(wPos.xz * 1.3) - 0.5))) * (1.0 - coffer);   // 점점이 박힌 작은 등
            glowAdd = vec3(1.0, 0.9, 0.7) * star * 3.0;
        }
        ks = 0.2; shin = 16.0;
    } else if (pattern >= 13 && pattern <= 16) {          // 사진 텍스처
        if (pattern == 13) base = photo(r23Roof, uv / 2.5, 0.0);
        else if (pattern == 14 && top) base = photo(r23Floor, uv / 4.0, 0.5);
        else if (pattern == 16) base = photo(r23Plaster, uv / 5.0, 0.3);
        else base = photo(r23Stone, uv / 4.0, 0.5);
        ks = pattern == 13 ? 0.5 : 0.15; shin = pattern == 13 ? 48.0 : 24.0;
    } else if (texLayer == TEX_TILE_L) {
        base = top ? pavers(objColor, uv, 0.25 * sc) : bricks(objColor, uv, 0.12 * sc);
    } else if (texLayer == TEX_PANEL_L) {                 // 칠한 판재: 옅은 세로 이음매 + 고운 결 + 아래 때
        float seam = 1.0 - smoothstep(0.0, 0.012, abs(fract(uv.x / (sc * 0.25)) - 0.5) - 0.488);
        base = objColor * (1.0 - 0.05 * fbm(uv * vec2(0.6, 4.0)) - 0.03 * noise(uv * 20.0)) * (1.0 - 0.12 * seam * float(!top));
        if (!top) base *= 1.0 - 0.18 * (1.0 - smoothstep(0.0, 0.5, vUp)) * step(1.5, objScale.y);
        ks = max(ks, 0.25); shin = max(shin, 32.0);
    } else if (texLayer == TEX_CONCRETE_L) {              // 회벽: 큰 얼룩 + 고운 결
        base = objColor * (1.0 - 0.08 * fbm(uv * 0.15) - 0.05 * noise(uv * 3.0) - 0.03 * noise(uv * 17.0));
    } else if (texLayer == TEX_GLASS_L) {                 // 유리: 창살 + 판마다 밝기 + 하늘 반사
        vec2 g = uv / (sc * 0.5);
        vec2 f = abs(fract(g) - 0.5);
        float mull = smoothstep(0.47, 0.485, max(f.x, f.y));
        vec3 sky = mix(vec3(0.75, 0.85, 0.95), vec3(1.0, 0.97, 0.9), clamp(reflect(-V, N).y, 0.0, 1.0));
        vec3 glass = mix(objColor * (0.75 + 0.2 * hash(floor(g))), sky, 0.35 + 0.5 * fres);
        base = mix(glass, vec3(0.92, 0.93, 0.95), mull);
        ks = 1.0; shin = 128.0;
    } else if (texLayer == TEX_METAL_L) {                 // 칠한 강철
        base = objColor * (1.0 - 0.04 * noise(uv * 6.0));
        ks = max(ks, 0.6); shin = max(shin, 64.0);
    } else {                                              // 단색: 아주 옅은 결만
        base = objColor * (1.0 - 0.035 * noise(uv * 3.0) - 0.02 * noise(uv * 13.0));
    }

    // 상자 모서리 모따기: 테두리 3cm 가 빛을 받아 밝다 (각진 상자가 깎아 만든 물건처럼 보이게)
    if (flatFace && min(sz.x, sz.y) > 0.25) {
        vec2 e = sz * 0.5 - abs(uv);
        float d = min(e.x, e.y);
        float w = fwidth(d) * 1.5 + 0.03;
        base *= 1.0 + 0.22 * (1.0 - smoothstep(0.0, w, d));
    }

    // ---- 조명 (sceneMain 의 실사풍과 같은 식) ----
    float sh = shadowFactor(N, L);
    float NdotL = max(dot(N, L), 0.0);
    vec3 amb = mix(groundAmb, skyAmb, N.y * 0.5 + 0.5);
    float f0 = mix(0.04, 0.6, clamp(ks, 0.0, 1.0));
    float F = f0 + (1.0 - f0) * fres;
    vec3 H = normalize(L + V);
    float spec = NdotL > 0.0 ? pow(max(dot(N, H), 0.0), shin * 2.0) * (shin + 8.0) / 25.0 * F : 0.0;
    amb *= (0.85 + 0.3 * F) * 0.6;                                   // 실내 그늘은 더 어둡게 (대비)
    float dv = abs(wPos.x) < 75.0 ? abs(wPos.z) : length(vec2(abs(wPos.x) - 75.0, wPos.z));
    float under = (1.0 - smoothstep(26.0, 40.0, dv)) * step(wPos.y, 34.0);   // 천창 바로 아래 (광장) 는 하늘빛을 더 받는다
    vec3 skyl = vec3(1.0, 0.98, 0.92) * (0.25 + 0.4 * under) * max(N.y, 0.0) + vec3(0.9, 0.97, 1.0) * 0.12 * under;   // 천창 유리로 내려오는 하늘빛
    vec3 col = base * (amb + skyl + sunColor * NdotL * sh * (1.0 + 0.35 * max(N.y, 0.0))) + sunColor * spec * sh;   // 해는 바닥에 세게, 벽엔 덜 (층 사이로 든 햇빛이 하얀 띠가 되지 않게)
    col += skyAmb * fres * ks * 0.9;
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        float att = fall * fall / (1.0 + 0.05 * d * d);
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(V, reflect(-Lp, N)), 0.0), shin) * ks : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    if (pointPower > 0.0) {
        vec3 lv = pointPos - wPos;
        float d = length(lv);
        col += base * pointColor * max(dot(N, lv / d), 0.0) * pointPower / (1.0 + 0.5 * d + 0.3 * d * d);
    }
    col += objColor * emissive + glowAdd;
    float fog = 1.0 - exp(-fogDensity * FOG_MUL * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    outColor = vec4(grade(col), alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
