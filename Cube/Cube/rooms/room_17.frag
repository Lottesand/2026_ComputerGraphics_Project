#version 330 core
#include "scene_lib.glsl"
// 17번 방: 필름 느와르, 비 오는 1940년대 밤. 색은 그대로 칠하고 흑백 + 빨강은 room_17_post.glsl 이 만든다.
//   로우키: 환경광은 거의 없고 빛은 가로등·창·네온 점광원뿐. 달빛은 약한 윤곽광.
//   젖은 아스팔트는 거의 검은 거울: 빛마다 세로로 길게 번진 반사. 비 안개 속 빛은 둥근 번짐(빛 산란 적분)으로 보인다.
// 무늬: 8 벽돌 공동주택(창 격자, texScale = 상자 바닥 높이) · 10 젖은 아스팔트(texScale = 사분면) · 11 인도 · 13 밤하늘(texScale = 시간)

const vec3 MOON_C = vec3(0.55, 0.6, 0.75) * 0.22;
const vec3 FOG_C = vec3(0.020, 0.021, 0.024);
const float FOG_D = 0.010;

// 낮은 비구름 하늘 + 지평선 아래 먼 도시 불빛
vec3 nightSky(vec3 d, float t)
{
    float h = d.y;
    vec2 q = d.xz / max(h + 0.25, 0.08);
    float cl = noise(q * 1.3 + vec2(t * 0.02, 0.0)) * 0.6 + noise(q * 3.7 - vec2(0.0, t * 0.03)) * 0.4;
    vec3 c = vec3(0.010) + vec3(0.022) * cl * smoothstep(-0.05, 0.4, h);
    c += vec3(0.10, 0.09, 0.08) * exp(-abs(h) * 9.0);                     // 지평선 도시 불빛 안개
    float a = atan(d.z, d.x) / 6.2832 + 0.5;
    float bh = -0.01 + pow(hash(vec2(floor(a * 180.0), 7.0)), 2.5) * 0.12;
    if (h < bh) {
        float lit = step(0.8, hash(vec2(floor(a * 1080.0), floor(h * 220.0))));
        c = vec3(0.006) + vec3(0.5) * lit * 0.25;
    }
    return c;
}

// 켜진 창: 셋 중 하나꼴, 블라인드 가로줄
float windowLit(vec2 cell, float seed) { return step(0.72, hash(cell + vec2(seed * 0.37, seed * 1.71))); }

// 빛 산란: 눈 → 표면 광선이 점광원 곁을 지날 때 안개가 받는 빛 (1/(h²+s²) 의 해석 적분)
vec3 inScatter(vec3 eye, vec3 dir, float dist)
{
    vec3 s = vec3(0.0);
    for (int i = 0; i < numLights; ++i) {
        vec3 e = lightPos[i] - eye;
        float t = dot(e, dir);
        float h = max(length(e - dir * t), 0.35);
        float I = (atan((dist - t) / h) - atan(-t / h)) / h;
        float fade = 1.0 - smoothstep(lightRange[i] * 0.25, lightRange[i] * 0.9, h);
        s += lightCol[i] * I * fade;
    }
    return s * 0.10;
}

void main()
{
    vec3 eye = viewPos;
    vec3 toP = wPos - eye;
    float dist = length(toP);
    vec3 dir = toP / dist;

    if (pattern == 13) {
        vec3 c = nightSky(dir, texScale) + inScatter(eye, dir, 260.0) * 0.6;
        outColor = vec4(c, 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = !(pattern == 7 || emissive > 0.5 || alpha < 0.999);
    if (!mine) {     // 적·발광·포털: 기본 셰이딩 + 이 방 안개
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * dist);
        outColor.rgb = mix(outColor.rgb, FOG_C, fog) + inScatter(eye, dir, dist) * (emissive > 0.5 ? 0.3 : 1.0);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = -dir;
    vec3 base = objColor;
    float ks = Ks, shin = max(fShin, 4.0), wet = 0.15;
    vec3 emit = vec3(0.0);

    if (pattern == 5) {
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        ks = mix(0.1, 0.9, orm.b) * (1.0 - 0.5 * orm.g);
        shin = mix(128.0, 12.0, orm.g);
        wet = 0.3;
    } else if (pattern == 8) {
        vec3 an = abs(oNormal);
        float u = an.x > 0.5 ? oPos.z : oPos.x, v = oPos.y + objScale.y * 0.5;
        float roomY = texScale + v, seed = objScale.x * 7.1 + objScale.z * 3.3;
        if (an.y > 0.5) {     // 타르 지붕 (빗물 고임)
            base = vec3(0.06) * (0.8 + noise(oPos.xz * 0.4) * 0.4);
            wet = 0.6;
        } else {
            float row = floor(roomY / 0.25);
            float joint = max(step(fract(roomY / 0.25), 0.12), step(fract(u / 0.6 + mod(row, 2.0) * 0.5), 0.06));
            base = objColor * (0.85 + noise(vec2(u, roomY) * 0.8) * 0.25) * (1.0 - 0.4 * joint) * (0.9 + 0.2 * hash(vec2(floor(u / 0.6), row)));
            base *= 1.0 - 0.35 * smoothstep(3.0, 0.0, v) - 0.25 * noise(vec2(u * 0.3, roomY * 0.05));   // 아래 빗물 얼룩
            ks = 0.08;
            shin = 20.0;
            // 창: 3m 칸마다 1.5m, 층 4m 에서 1.0~3.0m. 1층(가게)은 비움
            float fy = fract(roomY / 4.0) * 4.0, fx = fract(u / 3.0) * 3.0;
            if (roomY > 4.5 && fx > 0.75 && fx < 2.25 && fy > 1.0 && fy < 3.0) {
                vec2 cell = vec2(floor(u / 3.0), floor(roomY / 4.0));
                float lit = windowLit(cell, seed);
                float slat = step(0.35, fract(fy * 5.0));                  // 블라인드 살
                float half_ = step(hash(cell + seed + 5.0) * 1.2 + 1.4, fy); // 반쯤 올린 블라인드: 위만 줄무늬
                emit = vec3(1.0, 0.85, 0.65) * lit * mix(slat, 1.0, 1.0 - half_) * (0.7 + 0.5 * hash(cell * 2.1 + seed));
                base = vec3(0.02);
                ks = 0.9;
                shin = 220.0;
                wet = 0.5;
            } else if (fy > 0.75 && fy < 1.0 && fx > 0.6 && fx < 2.4 && roomY > 4.5) {
                base = vec3(0.32);     // 창턱 돌
            }
        }
    } else if (pattern == 10) {
        int qd = int(texScale + 0.5);
        vec2 p = oPos.xz + vec2((qd & 1) == 1 ? 0.5 : -0.5, (qd & 2) == 2 ? 0.5 : -0.5) * objScale.x;
        float n = noise(p * 0.35) * 0.5 + noise(p * 2.7) * 0.3 + hash(floor(p * 8.0)) * 0.2;
        base = vec3(0.07) * (0.8 + n * 0.5);
        float puddle = smoothstep(0.42, 0.62, noise(p * 0.11 + 3.0) * 0.7 + noise(p * 0.5) * 0.3);
        // 전차 레일 (고가철도 아래 x 방향 두 줄)
        float rail = step(abs(abs(p.y + 18.0) - 2.0), 0.08) * step(-60.0, p.x) * step(p.x, 78.0);
        base = mix(base, vec3(0.35), rail);
        wet = mix(0.5, 0.8, puddle);
        ks = 1.0;
        shin = mix(60.0, 500.0, puddle);
    } else if (pattern == 11) {
        vec3 an = abs(oNormal);
        vec2 p = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 g = fract(p / 1.5);
        base = objColor * (0.85 + hash(floor(p / 1.5)) * 0.2) * (1.0 - step(min(g.x, g.y), 0.04) * 0.5);
        if (an.y < 0.5) base = vec3(0.3);
        wet = 0.5;
        ks = 0.6;
        shin = 120.0;
    } else if (texLayer >= 0) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        vec2 tc = texScale > 0.0 ? uv / texScale : uv / sz + 0.5;
        base = objColor * texture(albedoTex, vec3(tc, float(texLayer))).rgb;
    } else {
        base = surface(objColor, N);
    }
    wet *= smoothstep(-0.2, 0.9, N.y) * 0.8 + 0.2;     // 위를 보는 면일수록 젖었다

    // 달빛: 약한 윤곽광 + 그림자
    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, L) : 0.0;
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 col = base * vec3(0.03, 0.03, 0.034) + base * NdotL * MOON_C * sh;
    vec3 R = reflect(-V, N);
    col += nightSky(R, 0.0) * wet * (0.25 + 0.75 * fres) * 0.6;     // 젖은 면에 비친 구름 하늘

    vec3 side = normalize(cross(V, N) + vec3(1e-4));
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        float att = fall * fall / (1.0 + 0.03 * d * d) * 3.0;
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin) * ks * (shin + 8.0) / 40.0 : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    // 젖은 길의 세로 번짐 반사: 반사 광선과 빛 방향 차이를 옆으로는 좁게, 세로로는 길게 본다 (빛 범위 두 배까지)
    if (wet > 0.3) {
        for (int i = 0; i < numLights; ++i) {
            vec3 lv = lightPos[i] - wPos;
            float d = length(lv);
            if (d > lightRange[i] * 2.5) continue;
            vec3 df = lv / d - R;
            float a = dot(df, side), b = length(df - side * a);
            float streak = exp(-a * a * 420.0 - b * b * 2.2);
            col += lightCol[i] * streak * wet * (1.0 - d / (lightRange[i] * 2.5)) * 1.6;
        }
    }
    col += emit;

    float fog = 1.0 - exp(-FOG_D * dist);
    col = mix(col, FOG_C, fog) + inScatter(eye, dir, dist);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
