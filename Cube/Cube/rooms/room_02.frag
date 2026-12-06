#version 330 core
#include "scene_lib.glsl"
// 2번 방(시계태엽): sceneMain 대신 직접 조명한다 (실사풍 고정).
//   어두운 홀: 하늘 주변광·햇빛을 크게 줄이고, 점광원(창 앞, 샹들리에, 바닥 등)이 주인공.
//   나무 마루(무늬 8), 빛나는 창 유리·전구(ks 0.96 / 0.97 표시), 점광원 주위로 먼지에 번지는 빛, 어두운 갈색 안개

const vec3 HAZE = vec3(0.075, 0.052, 0.032);

// 시선(viewPos → wPos) 위에서 점광원이 먼지에 흩어진 빛의 합 (역제곱 감쇠의 닫힌 적분)
vec3 inScatter(float len, vec3 rd)
{
    vec3 sum = vec3(0.0);
    for (int i = 0; i < numLights; ++i) {
        vec3 q = lightPos[i] - viewPos;
        float b = dot(q, rd);
        float h = sqrt(max(dot(q, q) - b * b, 4.0));
        sum += lightCol[i] * (atan((len - b) / h) - atan(-b / h)) / h;
    }
    return sum;
}

float planks(vec3 an)
{
    vec2 q = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
    float row = floor(q.y / 0.5);
    float u = q.x / 4.0 + hash(vec2(row, 3.1));
    float seam = max(smoothstep(0.46, 0.5, abs(fract(q.y / 0.5) - 0.5)), smoothstep(0.494, 0.5, abs(fract(u) - 0.5)));
    float plank = hash(vec2(row, floor(u)));
    float grain = noise(vec2(q.x * 0.8, q.y * 30.0)) * 0.25 + noise(vec2(q.x * 6.0, q.y * 90.0)) * 0.1;
    return (0.75 + 0.45 * plank) * (0.85 + grain) * (1.0 - 0.65 * seam);
}

float fbm(vec2 p) { return noise(p) * 0.5 + noise(p * 2.03 + 7.1) * 0.25 + noise(p * 4.1 + 3.7) * 0.125 + noise(p * 8.3 + 1.3) * 0.0625; }

// 상자 모서리 베벨: 면의 두 접선 축에서 모서리까지 거리가 b 안이면 법선을 모서리 쪽으로 눕힌다 (둥근 모서리처럼 빛을 받는다)
// 상자는 축 정렬이라 물체 축의 월드 방향을 화면 미분(oPos ↔ wPos)으로 풀어 낸다. edge = 모서리 가까움 0~1
vec3 boxBevel(vec3 N, vec3 dOx, vec3 dOy, vec3 dWx, vec3 dWy, out float edge)
{
    edge = 0.0;
    vec3 an = abs(oNormal);
    int k = an.x > 0.5 ? 0 : (an.y > 0.5 ? 1 : 2);
    int i = k == 0 ? 1 : 0, j = k == 2 ? 1 : 2;
    vec3 e3 = 0.5 * objScale - abs(oPos);
    float b = clamp(0.22 * min(objScale[i], objScale[j]), 0.015, 0.14);
    b = max(b, min(2.0 * length(dOx), 0.4 * min(objScale[i], objScale[j])));     // 멀리서는 화소보다 넓게 (반짝임 방지)
    float wi = clamp(1.0 - e3[i] / b, 0.0, 1.0), wj = clamp(1.0 - e3[j] / b, 0.0, 1.0);
    edge = max(wi, wj);
    if (edge <= 0.0) return N;
    float det = dOx[i] * dOy[j] - dOx[j] * dOy[i];
    if (abs(det) < 1e-14) return N;
    vec3 Ti = (dOy[j] * dWx - dOx[j] * dWy) / det, Tj = (dOx[i] * dWy - dOy[i] * dWx) / det;
    vec3 Nb = N + sign(oPos[i]) * wi * normalize(Ti) + sign(oPos[j]) * wj * normalize(Tj);
    return any(isnan(Nb)) ? N : normalize(Nb);
}

// 무늬 9 놋쇠 / 10 주철 / 11 나무 상자 / 8 마루 (+10 은 둥근 메쉬: 옆면은 둘레를 따라 펼친 좌표). metal 금속 정도, rough 거칠기
vec3 clockSurface(int fam, bool mesh, float edge, out float metal, out float rough)
{
    vec3 an = abs(oNormal);
    vec2 q, sz;
    if (mesh && an.y < 0.6) {
        q = vec2(atan(oPos.z, oPos.x) * max(length(oPos.xz), 0.3), oPos.y);
        sz = vec2(1e4);
    } else {
        q = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        sz = mesh ? vec2(1e4) : (an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy));
    }
    vec2 e2 = 0.5 * sz - abs(q);
    float aa = max(fwidth(q.x), fwidth(q.y));
    vec3 base = objColor;
    metal = 0.0;
    rough = 0.6;
    if (fam == 9) {             // 놋쇠: 솔질 결, 갈색 때(얼룩), 녹청 반점, 닳은 모서리는 밝게
        float streak = noise(vec2(q.x * 0.5, q.y * 22.0)) * 0.6 + noise(vec2(q.x * 3.0, q.y * 70.0)) * 0.4;
        float tarn = smoothstep(0.38, 0.72, fbm(q * 0.22 + 3.0));
        float verd = smoothstep(0.6, 0.82, fbm(q * 0.55 + 11.0));
        base = objColor * (0.8 + 0.35 * streak);
        base = mix(base, vec3(0.24, 0.17, 0.08), tarn * 0.6);
        base = mix(base, vec3(0.16, 0.30, 0.22), verd * 0.5);
        base = mix(base, vec3(1.0, 0.82, 0.5), edge * 0.45);
        metal = 1.0 - 0.45 * tarn - 0.7 * verd;
        rough = 0.18 + 0.45 * tarn + 0.5 * verd - 0.15 * edge;
    } else if (fam == 10) {     // 주철: 얼룩진 검은 쇠, 3m 패널 이음, 이음 안쪽 리벳 줄, 아래로 흐른 녹, 닳은 모서리
        base = objColor * (0.7 + 0.6 * fbm(q * 0.45));
        if (min(sz.x, sz.y) > 1.2 && !(mesh && an.y > 0.6)) {      // 둥근 메쉬 윗면(디딤판·데크)은 판 이음 없이
            vec2 p = q + 0.5 * sz, m = mod(p, 3.0), ds = min(m, 3.0 - m);
            float seam = 1.0 - smoothstep(0.015, 0.04 + aa, min(ds.x, ds.y));
            float rv = 1.0;
            for (int a = 0; a < 2; ++a) {
                float along = mod(p[1 - a], 0.45) - 0.225;
                rv = min(rv, length(vec2(abs(ds[a] - 0.2), along)));
            }
            float rivet = (1.0 - smoothstep(0.03, 0.05 + aa, rv)) * (1.0 - smoothstep(0.5, 2.0, aa * 40.0));
            float ring = smoothstep(0.03, 0.045, rv) * (1.0 - smoothstep(0.045, 0.06 + aa, rv));
            base *= (1.0 - 0.65 * seam) * (1.0 - 0.4 * ring);
            base = mix(base, vec3(0.42, 0.36, 0.28), rivet * 0.8);
            rough -= rivet * 0.35;
            metal += rivet * 0.5;
        }
        float vert = an.y < 0.5 ? 1.0 : 0.0;
        float rust = smoothstep(0.56, 0.82, fbm(q * 0.3 + 5.0)) + vert * smoothstep(0.62, 0.9, noise(vec2(q.x * 1.6, q.y * 0.12 + 2.0))) * 0.8;
        rust = clamp(rust, 0.0, 1.0);
        base = mix(base, vec3(0.26, 0.13, 0.06) * (0.7 + 0.6 * noise(q * 3.0)), rust * 0.6);
        base = mix(base, vec3(0.40, 0.37, 0.33), edge * 0.6);
        metal = clamp(metal + 0.55 - 0.5 * rust + 0.3 * edge, 0.0, 1.0);
        rough = clamp(rough - 0.05 + 0.35 * rust - 0.25 * edge, 0.1, 1.0);
    } else if (fam == 11) {     // 나무 상자: 테두리 틀 + 가로 판자 + 모서리 못
        vec2 p = q + 0.5 * sz;
        float fr = min(e2.x, e2.y);
        float grain = noise(vec2(p.x * 1.3, p.y * 28.0)) * 0.3 + noise(vec2(p.x * 7.0, p.y * 90.0)) * 0.12;
        if (fr < 0.2) {
            base = objColor * 0.72 * (0.85 + grain) * (1.0 - 0.5 * (1.0 - smoothstep(0.0, 0.025 + aa, abs(fr - 0.2))));
            float nail = 1.0 - smoothstep(0.025, 0.04 + aa, length(e2 - vec2(0.1)));
            base = mix(base, vec3(0.1, 0.09, 0.08), nail);
        } else {
            float row = floor(p.y / 0.32);
            float gap = smoothstep(0.44, 0.5, abs(fract(p.y / 0.32) - 0.5));
            base = objColor * (0.78 + 0.4 * hash(vec2(row, floor(p.x / 1.9) + 4.0))) * (0.85 + grain) * (1.0 - 0.6 * gap);
        }
        base *= 1.0 - 0.25 * smoothstep(0.55, 0.85, fbm(q * 0.8));     // 때
        rough = 0.75;
    } else if (fam == 8) {
        base = objColor * planks(an);
        rough = 0.5;
    }
    // 바닥에 닿은 아래쪽은 그을음·먼지 (키 큰 상자)
    if (!mesh && an.y < 0.5 && objScale.y > 1.5) base *= mix(0.55, 1.0, smoothstep(0.0, 1.4, oPos.y + 0.5 * objScale.y));
    return base;
}

// 외벽(무늬 1, 패널 텍스처 층) → 석회암 마름돌: 4.2m × 1.7m 엇갈려 쌓기, 돌마다 색, 줄눈
vec3 ashlar(vec3 c)
{
    vec3 an = abs(oNormal);
    vec2 q = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
    float row = floor(q.y / 1.7);
    float u = q.x / 4.2 + 0.5 * mod(row, 2.0);
    vec2 f = vec2(fract(u), fract(q.y / 1.7));
    float d = min(min(f.x, 1.0 - f.x) * 4.2, min(f.y, 1.0 - f.y) * 1.7);
    float aa = max(fwidth(q.x), fwidth(q.y));
    float mortar = 1.0 - smoothstep(0.025, 0.05 + aa, d);
    float tone = 0.78 + 0.4 * hash(vec2(floor(u), row));
    return c * 1.25 * tone * (0.78 + 0.45 * fbm(q * 0.6)) * (1.0 - 0.6 * mortar) * (1.0 - 0.18 * (1.0 - smoothstep(0.05, 0.25, d)));
}

void main()
{
    vec3 dOx = dFdx(oPos), dOy = dFdy(oPos), dWx = dFdx(wPos), dWy = dFdy(wPos);     // 분기 밖에서 (베벨용)
    bool meshPiece = pattern >= 18 && pattern <= 21;
    int fam = meshPiece ? pattern - 10 : pattern;
    vec3 N = normalize(wNormal);
    if (any(isnan(N))) N = vec3(0.0, 1.0, 0.0);          // AI 모델의 퇴화 삼각형
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - wPos);
    vec3 base;
    float specMask = 1.0, shin = fShin, metalness = 0.0;
    if (pattern == 5) {
        vec3 orm = texture(modelOrm, fUV).rgb;
        vec3 Nm = modelNormalAt(N);
        if (!any(isnan(Nm))) N = Nm;
        base = texture(modelColor, fUV).rgb * objColor;
        metalness = orm.b;
        specMask = mix(0.35, 1.0, metalness) * (1.0 - 0.75 * orm.g);
        shin = mix(96.0, 10.0, orm.g);
    } else if (fam >= 8 && fam <= 11) {
        float edge = 0.0, rough;
        if (!meshPiece) N = boxBevel(N, dOx, dOy, dWx, dWy, edge);
        base = clockSurface(fam, meshPiece, edge, metalness, rough);
        specMask = mix(0.35, 1.0, metalness) * (1.0 - 0.75 * rough);
        shin = mix(96.0, 10.0, rough);
    } else if (pattern == 1 && texLayer == 4) {
        base = ashlar(objColor);
        specMask = 0.15;
        shin = 12.0;
    } else if (texLayer >= 0) {
        vec3 an = abs(oNormal);
        vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);
        vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
        vec2 tc = texScale > 0.0 ? uv / texScale : uv / sz + 0.5;
        vec4 t = texture(albedoTex, vec3(tc, float(texLayer)));
        base = objColor * t.rgb;
        specMask = t.a;
    } else {
        base = surface(objColor, N);
    }
    float ks = (pattern == 5 && Ks > 0.955 && Ks < 0.975 ? 0.9 : Ks) * specMask;

    float sh = shadowFactor(N, L);
    float NdotL = max(dot(N, L), 0.0);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 amb = mix(groundAmb, skyAmb, N.y * 0.5 + 0.5) * vec3(0.30, 0.22, 0.15) + vec3(0.035, 0.026, 0.018);
    vec3 sun = sunColor * vec3(1.0, 0.8, 0.55) * 0.6;     // 천창으로만 드는 해
    float f0 = mix(0.04, 0.6, clamp(ks, 0.0, 1.0));
    float F = f0 + (1.0 - f0) * fres;
    vec3 H = normalize(L + V);
    float spec = NdotL > 0.0 ? pow(max(dot(N, H), 0.0), shin * 2.0) * (shin + 8.0) / 25.0 * F : 0.0;

    vec3 col = base * (amb + sun * NdotL * sh) + sun * spec * sh;
    if (metalness > 0.0) {   // 금속: 주변의 따뜻한 빛을 비친다
        vec3 E = reflect(-V, N);
        col += mix(vec3(0.05, 0.035, 0.02), vec3(0.35, 0.25, 0.14), smoothstep(-0.3, 0.6, E.y)) * base * metalness * (0.5 + fres);
    }
    if (pattern == 7) {      // 적(유리 결정): 기본 셰이더와 같은 느낌
        float facet = 0.78 + 0.44 * hash(oNormal.xy * 13.7 + vec2(oNormal.z * 5.3, 0.0));
        float edge = 1.0 - max(dot(N, V), 0.0);
        col = col * facet + base * (0.22 + 1.3 * edge * edge);
    }

    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        float att = fall * fall / (1.0 + 0.002 * d * d);
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin * 2.0) * (shin + 8.0) / 25.0 * (f0 + (1.0 - f0) * fres) : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    if (pointPower > 0.0) {
        vec3 lv = pointPos - wPos;
        float d = length(lv);
        col += base * pointColor * max(dot(N, lv / d), 0.0) * pointPower / (1.0 + 0.5 * d + 0.3 * d * d);
    }
    col += objColor * emissive;
    if (pattern == 5 && Ks > 0.955 && Ks < 0.975) {
        // 텍스처가 밝은 곳(창 유리, 전구)이 스스로 빛난다
        vec3 t = texture(modelColor, fUV).rgb;
        float l = dot(t, vec3(0.3, 0.55, 0.15));
        col += vec3(1.0, 0.75, 0.42) * pow(smoothstep(0.5, 0.95, l), 2.0) * (Ks < 0.965 ? 4.5 : 5.0);
    }

    float dist = length(wPos - viewPos);
    float fog = 1.0 - exp(-0.0045 * dist);
    col = mix(col, HAZE, fog);
    col += inScatter(dist, (wPos - viewPos) / max(dist, 1e-3)) * 0.06;

    outColor = vec4(col, alpha);
    vec3 nv = pattern == 7 ? smoothNView : vNormalView;
    outNormal = vec4(normalize(nv) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
