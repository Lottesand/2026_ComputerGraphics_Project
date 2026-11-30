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

void main()
{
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
    if (pattern == 8) base *= planks(abs(oNormal));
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
    if (pattern == 5) {      // 금속: 주변의 따뜻한 빛을 비친다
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
