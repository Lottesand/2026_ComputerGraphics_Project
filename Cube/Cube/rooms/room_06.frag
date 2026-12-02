#version 330 core
#include "scene_lib.glsl"
// 6번 방: 구멍 뚫린 콘크리트 홀. 조명은 이 셰이더가 직접 한다:
//   어두운 실내 + 구멍으로 들어오는 공허의 차가운 빛(그림자 지도로 구멍 모양 빛 조각) + 흰 빛 틀·벽등 점광원 + 어두운 먼지 안개.
//   HDR 그대로 내보내고 후처리 STYLE_OW (AO·블룸·ACES·FXAA·색 보정) 가 마무리한다.
// 무늬: 5 Meshy 모델 · 8 노출 콘크리트 판 · 9 주황 바탕 흰 사선 · 10 어두운 나무 갱도 · 20 공허 (구멍 너머)

const vec3 SUN_C = vec3(0.72, 0.78, 1.0) * 3.2;      // 공허의 차가운 빛 (구멍으로만 든다)
const vec3 AMB_C = vec3(0.15, 0.15, 0.165);          // 닫힌 홀의 주변광 (콘크리트끼리 되튄 빛)
const vec3 FOG_C = vec3(0.045, 0.040, 0.036);
const float FOG_D = 0.0055;

vec2 planeUV(vec3 N) { return abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? wPos.zy : wPos.xy); }

// 노출 콘크리트 알베도: 3 x 1.5m 판 이음매 + 거푸집 구멍 + 얼룩
vec3 concrete(vec2 q)
{
    vec2 cell = q / vec2(3.0, 1.5);
    vec2 f = fract(cell);
    float seam = max(step(f.x, 0.01), step(f.y, 0.02));
    vec2 tf = fract(q / 0.75) - 0.5;
    float tie = step(length(tf), 0.03) * step(0.5, fract((floor(q.x / 0.75) + floor(q.y / 0.75)) * 0.5));
    float stain = noise(q * 0.3) * 0.16 + noise(q * 2.3) * 0.07 + hash(floor(cell)) * 0.07;
    return vec3(0.50, 0.49, 0.47) * (0.85 + stain) * (1.0 - 0.45 * seam) * (1.0 - 0.5 * tie);
}

// 방향 노이즈 (세 평면에 투영해 섞어 이음매가 없다)
float dnoise(vec3 d, float f, vec2 off)
{
    vec3 w = abs(d) / (abs(d.x) + abs(d.y) + abs(d.z));
    return noise(d.yz * f + off) * w.x + noise(d.xz * f + off * 1.3) * w.y + noise(d.xy * f + off * 0.7) * w.z;
}
float dfbm(vec3 d, float f, vec2 off)
{
    float n = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { n += dnoise(d, f, off) * a; f *= 2.1; a *= 0.5; off += vec2(5.2, 1.3); }
    return n;
}

// 구멍 너머 공허: 거의 검은 바탕에 천천히 흐르는 검보라 안개, 드문 주황 불씨 띠, 먼지, 차가운 빛 한 점 (햇빛 자리)
vec3 sky(vec3 d, float t)
{
    vec3 c = vec3(0.004, 0.003, 0.008);
    float w = dfbm(d, 2.2, vec2(t * 0.012, -t * 0.008));
    float w2 = dfbm(d + vec3(3.1), 4.5, vec2(-t * 0.02, t * 0.015));
    c += vec3(0.10, 0.03, 0.16) * smoothstep(0.45, 0.85, w) * 0.9;
    c += vec3(0.28, 0.09, 0.03) * smoothstep(0.62, 0.9, w2) * smoothstep(0.4, 0.7, w) * 0.8;
    float sd = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(0.45, 0.5, 0.8) * (pow(sd, 18.0) * 0.35 + pow(sd, 400.0) * 3.0);
    vec3 st = floor(d * 220.0);
    float mote = step(0.9975, hash(st.xy + st.z * 7.13));
    c += vec3(0.7, 0.72, 0.9) * mote * (0.3 + 0.7 * hash(st.zx)) * 0.6;
    return c;
}

void main()
{
    if (pattern == 20) {
        outColor = vec4(sky(normalize(wPos - viewPos), texScale), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    bool mine = pattern == 5 || pattern == 8 || pattern == 9 || pattern == 10 || (pattern == 0 && emissive < 0.5);
    if (!mine) {     // 적·총알·포털·빛 틀 등은 기본 셰이딩에 이 방 안개만
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec2 q = planeUV(N);
    vec3 base = objColor;
    float ks = Ks, shin = fShin;
    if (pattern == 5) {
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        ks = mix(0.04, 0.6, orm.b) * (1.0 - 0.6 * orm.g);
        shin = mix(96.0, 10.0, orm.g);
    } else if (pattern == 8) {
        base = concrete(q);
    } else if (pattern == 9) {
        base = mix(objColor, vec3(0.86, 0.84, 0.80), step(0.5, fract((q.x + q.y) * 0.35)) * 0.85);
    } else if (pattern == 10) {
        vec2 g = q / vec2(0.25, 2.4);    // 세로 널빤지
        float plank = hash(vec2(floor(g.x), floor(g.y + hash(vec2(floor(g.x), 0.0)))));
        base = objColor * (0.7 + plank * 0.4 + noise(vec2(q.x * 30.0, q.y * 1.5)) * 0.3) * (1.0 - step(fract(g.x), 0.06) * 0.6);
    } else {
        base = objColor * (1.0 - noise(q * 3.0) * 0.12);      // 칠한 주황 테: 얼룩 조금
    }

    // 햇빛: 구멍으로만 들어온다 (방 밖에 둔 판이 그림자 지도를 막는다)
    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, L) : 0.0;
    vec3 H = normalize(L + V);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 col = base * AMB_C * (0.8 + 0.4 * fres);
    col += (base * NdotL + ks * pow(max(dot(N, H), 0.0), shin) * (shin + 8.0) / 25.0) * SUN_C * sh;

    // 점광원: 넓게 퍼지는 감쇠 (방이 커서 기본 감쇠는 너무 빨리 꺼진다)
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        float att = fall * fall / (1.0 + 0.004 * d * d) * 2.5;
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin) * ks * (shin + 8.0) / 25.0 : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    col += objColor * emissive;

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
