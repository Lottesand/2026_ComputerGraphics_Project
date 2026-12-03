#version 330 core
#include "scene_lib.glsl"
// 11번 방 충칭, 밤. 조명은 이 셰이더가 한다:
//   푸른 달빛(해 방향 그대로라 그림자 맵을 같이 씀) + 아래에서 올라오는 도시 불빛(주황 반구광) + 점광원(홍야동·가로등·간판)
//   + 탑 창불(무늬 20) + 모델 발광(홍등·홍야동·열차 창). 무늬 13 은 밤하늘 돔.

const vec3 MOON_C = vec3(0.20, 0.26, 0.46);
const vec3 SKY_A = vec3(0.08, 0.09, 0.17);
const vec3 GROUND_A = vec3(0.17, 0.10, 0.07);
const vec3 FOG_C = vec3(0.11, 0.075, 0.10);
const float FOG_D = 0.0042;

// 안개 낀 충칭 밤하늘: 지평선은 도시 불빛에 물든 보라·주황, 위로 갈수록 짙은 남색, 옅은 별과 달
vec3 nightSky(vec3 d)
{
    float h = d.y;
    vec3 c = mix(FOG_C * 1.15, vec3(0.04, 0.045, 0.11), smoothstep(-0.02, 0.4, h));
    c = mix(c, vec3(0.008, 0.012, 0.035), smoothstep(0.4, 0.95, h));
    vec3 st = floor(d * 280.0);
    c += vec3(0.8, 0.85, 1.0) * step(0.9986, hash(st.xy + st.z * 3.7)) * smoothstep(0.3, 0.7, h) * 0.5;
    float md = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(0.4, 0.5, 0.8) * pow(md, 40.0) * 0.25 + vec3(1.0, 0.97, 0.9) * smoothstep(0.9993, 0.9996, md) * 2.5;
    return c;
}

// 탑 창불: 면마다 층(3.2m) × 칸 격자, 칸마다 켜짐·색이 다르다. 멀어서 칸이 픽셀보다 작아지면 평균 밝기로
vec3 windows()
{
    if (abs(oNormal.y) > 0.5) return vec3(0.0);
    bool glassy = Ks > 0.5;
    float u = abs(oNormal.x) > 0.5 ? oPos.z : oPos.x;
    float seed = hash(objScale.xz * 0.37 + oNormal.xz * 5.1);
    vec2 cell = vec2(u / (glassy ? 1.6 : 2.6), oPos.y / 3.2);
    vec2 id = floor(cell), f = fract(cell);
    float on = step(hash(id + seed * 91.0), glassy ? 0.34 : 0.28) * step(0.15, hash(vec2(id.y, seed * 17.0)));   // 몇 층은 통째로 꺼짐
    float win = glassy ? step(0.12, f.y) * step(f.y, 0.88)
                       : step(0.2, f.x) * step(f.x, 0.8) * step(0.28, f.y) * step(f.y, 0.78);
    vec3 wc = mix(vec3(1.0, 0.68, 0.38), vec3(0.8, 0.9, 1.0), step(0.72, hash(id.yx + seed)));
    vec3 near = wc * win * on * (0.55 + 0.6 * hash(id * 1.3 + seed));
    vec3 far = vec3(0.95, 0.75, 0.55) * (glassy ? 0.2 : 0.1);
    float aa = clamp(max(fwidth(cell.x), fwidth(cell.y)) * 4.0 - 0.6, 0.0, 1.0);
    return mix(near, far, aa);
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(nightSky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern <= 5 || pattern == 20;
    if (!mine) {     // 객실 창·결정 같은 특수 무늬: 기본 셰이딩 + 이 방 안개
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - wPos);
    vec3 base;
    float specMask = 1.0, shin = fShin;
    if (pattern == 5) {
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        specMask = mix(0.35, 1.0, orm.b) * (1.0 - 0.75 * orm.g);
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
    float ks = Ks * specMask;

    float sh = shadowFactor(N, L);
    float nl = max(dot(N, L), 0.0);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 H = normalize(L + V);
    float F = mix(0.04, 0.6, clamp(ks, 0.0, 1.0)) + (1.0 - mix(0.04, 0.6, clamp(ks, 0.0, 1.0))) * fres;
    float spec = nl > 0.0 ? pow(max(dot(N, H), 0.0), shin * 2.0) * (shin + 8.0) / 25.0 * F : 0.0;
    vec3 amb = mix(GROUND_A, SKY_A, N.y * 0.5 + 0.5);
    vec3 col = base * (amb + MOON_C * nl * sh) + MOON_C * spec * sh;
    col += nightSky(reflect(-V, N)) * ks * (0.05 + 0.9 * fres);       // 유리·물·금속에 비친 밤하늘

    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        float att = fall * fall / (1.0 + 0.05 * d * d);
        float pl = max(dot(N, Lp), 0.0);
        float sp = pl > 0.0 ? pow(max(dot(V, reflect(-Lp, N)), 0.0), shin) * ks : 0.0;
        col += (base * pl + sp) * lightCol[i] * att;
    }
    if (pointPower > 0.0) {
        vec3 lv = pointPos - wPos;
        float d = length(lv);
        col += base * pointColor * max(dot(N, lv / d), 0.0) * pointPower / (1.0 + 0.5 * d + 0.3 * d * d);
    }

    if (pattern == 20) col += windows();
    if (pattern == 5) col += base * emissive * vec3(1.0, 0.85, 0.6);    // 모델 발광: 제 색으로 (홍등은 빨강, 홍야동은 금빛)
    else col += objColor * emissive;

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    outColor = vec4(mix(col, FOG_C, fog), alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
