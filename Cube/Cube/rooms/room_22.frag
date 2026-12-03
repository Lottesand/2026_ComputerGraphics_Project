#version 330 core
#include "scene_lib.glsl"
// 22번 방: 도심지 마천루, 블루아워 밤. 조명은 이 셰이더가 직접 한다:
//   푸른 달빛(그림자) + 하늘·도시 반구 빛 + 가로등·광고판 점광원 + 창문·가게·광고판 발광. 후처리 STYLE_OW 가 블룸·톤을 마무리.
// 무늬: 5 Meshy 모델 · 8 유리 커튼월 · 9 석조·벽돌 창 · 10 LED 광고판 · 11 아스팔트 · 12 인도 · 13 밤하늘
//   8·9 는 texScale = 상자 바닥 높이(방 좌표, -100 이면 창 없는 콘크리트). 10 은 texScale = 광고 번호. 13 은 texScale = 시간

const vec3 MOON_C = vec3(0.30, 0.38, 0.62) * 0.9;
const vec3 FOG_C = vec3(0.055, 0.06, 0.10);
const float FOG_D = 0.0035;

// 반사·배경용 하늘 그러데이션 (가벼운 것)
vec3 skyGrad(vec3 d)
{
    float h = d.y;
    vec3 c = mix(vec3(0.42, 0.20, 0.16), vec3(0.05, 0.06, 0.15), smoothstep(-0.02, 0.35, h));
    c = mix(c, vec3(0.008, 0.012, 0.035), smoothstep(0.3, 0.9, h));
    return mix(c, vec3(0.10, 0.06, 0.06), smoothstep(0.0, -0.3, h));
}

// 밤하늘: 그러데이션 + 별 + 달 + 지평선 아래 끝없는 도시 스카이라인 (불 켜진 창)
vec3 nightSky(vec3 d)
{
    vec3 c = skyGrad(d);
    float h = d.y;
    vec3 st = floor(d * 300.0);
    c += vec3(0.8, 0.85, 1.0) * step(0.998, hash(st.xy + st.z * 3.7)) * smoothstep(0.2, 0.6, h) * 0.8;
    float md = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(0.5, 0.6, 0.9) * pow(md, 60.0) * 0.4 + vec3(0.95, 0.95, 1.0) * smoothstep(0.9993, 0.9996, md) * 3.0;
    // 먼 스카이라인: 방위각 칸마다 높이가 다른 건물
    float a = atan(d.z, d.x) / 6.2832 + 0.5;
    float col = floor(a * 220.0);
    float bh = -0.02 + pow(hash(vec2(col, 7.0)), 2.5) * 0.16;
    if (h < bh) {     // 아래 반구 전체: 끝없는 도시 불빛 (옥상에서 내려다볼 때)
        vec2 w = vec2(fract(a * 220.0 * 6.0), fract(h * 260.0));
        float lit = step(0.72, hash(vec2(floor(a * 1320.0), floor(h * 260.0)))) * step(0.3, w.x) * step(0.35, w.y);
        c = vec3(0.015, 0.016, 0.03) + vec3(1.0, 0.8, 0.5) * lit * 0.35;
        if (abs(h - bh) < 0.004 && hash(vec2(col, 3.0)) > 0.8) c += vec3(1.0, 0.1, 0.05) * 0.8;   // 꼭대기 빨간 등
    }
    c += vec3(0.5, 0.25, 0.12) * exp(-abs(h + 0.02) * 18.0) * 0.25;      // 지평선 도시 불빛 안개
    return c;
}

// 면 좌표: u 는 가로(면 따라), v 는 상자 바닥에서 높이
void faceUV(out float u, out float v, out bool side)
{
    vec3 an = abs(oNormal);
    side = an.y < 0.5;
    u = an.x > 0.5 ? oPos.z : oPos.x;
    v = oPos.y + objScale.y * 0.5;
}

// 창 하나가 켜졌는지·색: 건물마다 다른 씨앗
vec3 windowLight(vec2 cell, float seed)
{
    float r = hash(cell + vec2(seed * 0.37, seed * 1.71));
    if (r < 0.74) return vec3(0.0);
    float t = hash(cell * 1.3 + seed);
    vec3 c = t < 0.6 ? vec3(1.0, 0.78, 0.5) : (t < 0.9 ? vec3(0.85, 0.92, 1.0) : vec3(0.6, 0.8, 1.0));
    return c * (0.25 + 0.6 * hash(cell * 2.1 + seed));
}

// 1층 가게: 밝은 유리 진열창 + 간판 띠
vec3 storefront(float u, float v, float seed, out bool isShop)
{
    isShop = v < 6.0;
    if (!isShop) return vec3(0.0);
    float bay = floor(u / 6.0);
    float open = step(0.45, hash(vec2(bay, seed + 4.0)));                 // 절반쯤은 문 닫은 가게
    vec3 sc = mix(vec3(1.0, 0.8, 0.55), vec3(0.8, 0.9, 1.0), hash(vec2(bay, seed + 2.0))) * (0.2 + hash(vec2(bay, seed)) * 0.45) * open;
    if (v > 4.6) return mix(vec3(0.9, 0.3, 0.4), vec3(0.3, 0.7, 1.0), hash(vec2(bay, seed + 9.0))) * 0.8;   // 간판 띠
    float mul = step(0.08, abs(fract(u / 2.0) - 0.5)) * step(0.4, v) * step(v, 4.2);
    return sc * mul;
}

// LED 광고판: 두 색 그러데이션 바탕 + 큰 도형 + 글자 줄 + LED 점
vec3 led(vec2 p, float id)
{
    vec3 c1 = objColor, c2 = objColor.gbr;
    vec3 c = mix(c1, c2, p.y + 0.2 * sin(p.x * 6.0 + id));
    float kind = mod(id, 3.0);
    vec2 q = p - vec2(0.28 + 0.44 * hash(vec2(id, 1.0)), 0.55);
    if (kind < 1.0) c = mix(c, vec3(1.0), smoothstep(0.2, 0.19, length(q * vec2(1.6, 1.0))) * 0.85);
    else if (kind < 2.0) c = mix(c, c2 * 0.2, step(abs(q.x) + abs(q.y), 0.22));
    else c = mix(c, vec3(1.0, 0.95, 0.8), step(0.5, fract(p.x * 5.0 + p.y * 2.0)) * 0.25);
    float row = floor(p.y * 7.0);
    if (row < 2.0) {     // 글자 줄 (밝은 네모들)
        float ch = step(0.35, hash(vec2(floor(p.x * 18.0), row + id))) * step(0.2, fract(p.y * 7.0)) * step(0.15, fract(p.x * 18.0));
        c = mix(c * 0.25, vec3(1.0), ch * step(0.08, p.x) * step(p.x, 0.92));
    }
    vec2 dot2 = fract(p * vec2(160.0, 90.0)) - 0.5;
    c *= 0.75 + 0.25 * step(length(dot2), 0.42);
    float frame = step(min(min(p.x, 1.0 - p.x), min(p.y, 1.0 - p.y)), 0.02);
    return mix(c, vec3(0.03), frame);
}

// 아스팔트 표시 (방 좌표 xz): 차선·중앙선·횡단보도·스크램블 대각선·정지선
vec4 roadMark(vec2 p)
{
    vec3 W = vec3(0.85, 0.85, 0.82), Y = vec3(0.95, 0.72, 0.15);
    float ax = abs(p.x), az = abs(p.y);
    // 교차로 안: 스크램블 대각선 횡단보도
    if (ax < 13.0 && az < 15.0) {
        for (int s = -1; s <= 1; s += 2) {
            vec2 dir = normalize(vec2(13.0, 15.0 * float(s)));
            float off = abs(dot(p, vec2(-dir.y, dir.x)));
            if (off < 2.2 && step(0.5, fract(dot(p, dir) / 1.2)) > 0.5) return vec4(W, 1.0);
        }
        return vec4(0.0);
    }
    // 대로 (|z| < 11)
    if (az < 11.0) {
        if (ax > 13.5 && ax < 17.5) return vec4(W, step(0.5, fract(p.y / 1.2)));                    // 횡단보도
        if (ax > 18.0 && ax < 18.5) return vec4(W, 1.0);                                              // 정지선
        if (ax > 18.5) {
            if (abs(az - 0.25) < 0.08) return vec4(Y, 1.0);                                           // 겹 노란 중앙선
            if (abs(az - 5.6) < 0.08) return vec4(W, step(fract(p.x / 6.0), 0.5));                    // 차선
        }
        return vec4(0.0);
    }
    // 큰길 (|x| < 9)
    if (ax < 9.0) {
        if (az > 15.5 && az < 19.5) return vec4(W, step(0.5, fract(p.x / 1.2)));
        if (az > 20.0 && az < 20.5) return vec4(W, 1.0);
        if (az > 20.5 && abs(ax - 0.25) < 0.08) return vec4(Y, 1.0);
        return vec4(0.0);
    }
    // 골목 (폭 8: x 방향 z = ±42, ±68 / z 방향 x = ±41, ±68): 노란 점선 중앙선 + 골목 입구 횡단보도
    float dz = min(abs(az - 42.0), abs(az - 68.0)), dx = min(abs(ax - 41.0), abs(ax - 68.0));
    if (dz < 4.0 && dx > 4.0) {
        if (dz < 0.1) return vec4(Y, step(fract(p.x / 4.0), 0.5));
        if (dx < 7.0) return vec4(W, step(0.5, fract(p.y / 1.0)));
    }
    if (dx < 4.0 && dz > 4.0) {
        if (dx < 0.1) return vec4(Y, step(fract(p.y / 4.0), 0.5));
        if (dz < 7.0) return vec4(W, step(0.5, fract(p.x / 1.0)));
    }
    return vec4(0.0);
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(nightSky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern == 5 || (pattern >= 8 && pattern <= 12) || (pattern == 0 && emissive < 0.5);
    if (!mine) {     // 적·총알·포털·발광 등: 기본 셰이딩 + 이 방 안개
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 base = objColor;
    float ks = Ks, shin = fShin, refl = 0.0;
    vec3 emit = vec3(0.0);

    if (pattern == 5) {
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        ks = mix(0.04, 0.8, orm.b) * (1.0 - 0.5 * orm.g);
        shin = mix(128.0, 10.0, orm.g);
        refl = mix(0.05, 0.6, orm.b) * (1.0 - orm.g);
        if (texScale > 70.0 && abs(N.y) < 0.6) {     // Meshy 빌딩 (texScale 77): 유리처럼 보이는 곳(어둡거나 푸른)에 밤 창불
            float lum = dot(base, vec3(0.3, 0.5, 0.2));
            float glassy = max(smoothstep(0.32, 0.12, lum), smoothstep(0.02, 0.1, base.b - base.r));
            float u = abs(N.x) > abs(N.z) ? wPos.z : wPos.x;
            vec2 cell = vec2(floor(u / 2.0), floor(wPos.y / 3.6));
            float fy = fract(wPos.y / 3.6), fx = fract(u / 2.0);
            float frame = step(0.15, fy) * step(0.08, fx) * step(fx, 0.92);
            emit = windowLight(cell, texScale * 3.7) * glassy * frame * 0.9;
            refl = max(refl, 0.35 * glassy);
        }
    } else if (pattern == 8 || pattern == 9) {
        float u, v; bool side;
        faceUV(u, v, side);
        float roomY = texScale + v, seed = texScale * 1.3 + objScale.x * 7.1 + objScale.z * 3.3;
        bool plain = texScale < -50.0;
        if (!side || plain) {
            base = vec3(0.16, 0.16, 0.17) * (0.85 + noise(oPos.xz * 0.5) * 0.3);
            ks = 0.05;
        } else {
            bool shop;
            vec3 sf = texScale < 1.0 ? storefront(u, v, seed, shop) : vec3(0.0);
            if (texScale >= 1.0) shop = false;
            if (shop) {
                emit = sf;
                base = vec3(0.05);
                refl = 0.3;
            } else if (pattern == 8) {
                // 커튼월: 4m 층, 1.5m 멀리언, 층 사이 어두운 띠. 꺼진 창은 하늘을 비친다
                float fy = fract(roomY / 4.0), fx = fract(u / 1.5);
                float spandrel = step(fy, 0.12), mull = step(fx, 0.05);
                vec2 cell = vec2(floor(u / 1.5), floor(roomY / 4.0));
                vec3 wl = windowLight(cell, seed);
                base = objColor * 0.35;
                refl = 0.55 * (1.0 - spandrel);
                ks = 0.9;
                shin = 200.0;
                emit = wl * (1.0 - spandrel) * (1.0 - mull) * (0.6 + 0.4 * smoothstep(0.12, 0.6, fy));
                base = mix(base, vec3(0.08, 0.09, 0.1), max(spandrel, mull));
            } else {
                // 석조·벽돌: 3m 칸마다 1.6m 창, 층 4m 에서 1.0~3.1m 높이
                float fy = fract(roomY / 4.0) * 4.0, fx = fract(u / 3.0) * 3.0;
                bool win = fx > 0.7 && fx < 2.3 && fy > 1.0 && fy < 3.1;
                bool brick = objColor.r > objColor.g * 1.6;
                base = objColor * (0.85 + noise(vec2(u, roomY) * 0.8) * 0.25);
                if (brick) {
                    float row = floor(roomY / 0.25);
                    float joint = max(step(fract(roomY / 0.25), 0.12), step(fract(u / 0.6 + mod(row, 2.0) * 0.5), 0.06));
                    base *= (1.0 - 0.35 * joint) * (0.9 + 0.2 * hash(vec2(floor(u / 0.6), row)));
                }
                ks = 0.05;
                if (win) {
                    vec2 cell = vec2(floor(u / 3.0), floor(roomY / 4.0));
                    emit = windowLight(cell, seed) * 0.55;
                    base = vec3(0.04, 0.045, 0.05);
                    refl = 0.35;
                    ks = 0.8;
                    shin = 160.0;
                }
            }
        }
    } else if (pattern == 10) {
        vec3 an = abs(oNormal);
        vec2 p = an.x > 0.5 ? oPos.zy / objScale.zy : (an.z > 0.5 ? oPos.xy / objScale.xy : oPos.xz / objScale.xz);
        p += 0.5;
        if (an.x > 0.5 ? oNormal.x < 0.0 : oNormal.z > 0.0) p.x = 1.0 - p.x;
        emit = led(p, texScale) * emissive;
        base = vec3(0.0);
    } else if (pattern == 11) {
        int qd = int(texScale + 0.5);
        vec2 p = oPos.xz + vec2((qd & 1) == 1 ? 0.5 : -0.5, (qd & 2) == 2 ? 0.5 : -0.5) * objScale.x;   // 사분면 → 방 좌표
        float n = noise(p * 0.35) * 0.5 + noise(p * 2.7) * 0.3 + hash(floor(p * 8.0)) * 0.2;
        base = vec3(0.075, 0.075, 0.08) * (0.8 + n * 0.5);
        vec4 mk = roadMark(p);
        base = mix(base, mk.rgb * (0.75 + 0.25 * noise(p * 3.0)), mk.a);
        float wet = smoothstep(0.45, 0.7, noise(p * 0.12 + 3.0)) * (1.0 - mk.a * 0.5);    // 물웅덩이: 반사가 세다
        refl = 0.08 + 0.55 * wet;
        ks = 0.3 + 0.7 * wet;
        shin = mix(40.0, 400.0, wet);
    } else if (pattern == 12) {
        vec3 an = abs(oNormal);
        vec2 p = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 g = fract(p / 1.5);
        float joint = step(min(g.x, g.y), 0.04);
        base = objColor * (0.85 + hash(floor(p / 1.5)) * 0.2) * (1.0 - joint * 0.4);
        if (an.y < 0.5) base = vec3(0.45, 0.44, 0.42);     // 연석 옆면
    } else {
        base = objColor;
    }

    // 달빛 + 그림자
    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, L) : 0.0;
    vec3 Hh = normalize(L + V);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 amb = mix(vec3(0.07, 0.05, 0.045), vec3(0.05, 0.06, 0.10), N.y * 0.5 + 0.5);
    vec3 col = base * amb + (base * NdotL + ks * pow(max(dot(N, Hh), 0.0), shin) * (shin + 8.0) / 25.0) * MOON_C * sh;
    // 하늘 반사 (유리·젖은 길·자동차)
    vec3 R = reflect(-V, N);
    col += skyGrad(R) * refl * (0.4 + 0.6 * fres) * 1.4;

    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        float att = fall * fall / (1.0 + 0.006 * d * d) * 3.0;
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin) * ks * (shin + 8.0) / 25.0 : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    col += emit + objColor * (pattern == 0 ? emissive : 0.0);

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
