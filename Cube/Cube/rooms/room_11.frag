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
vec3 skyGrad(vec3 d)       // 반사용: 별·달 없는 그러데이션 (스치는 각도에서 별이 자글거리지 않게)
{
    float h = d.y;
    vec3 c = mix(FOG_C * 1.15, vec3(0.04, 0.045, 0.11), smoothstep(-0.02, 0.4, h));
    return mix(c, vec3(0.008, 0.012, 0.035), smoothstep(0.4, 0.95, h));
}
vec3 nightSky(vec3 d)
{
    float h = d.y;
    vec3 c = skyGrad(d);
    vec3 st = floor(d * 280.0);
    c += vec3(0.8, 0.85, 1.0) * step(0.9986, hash(st.xy + st.z * 3.7)) * smoothstep(0.3, 0.7, h) * 0.5;
    float md = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(0.4, 0.5, 0.8) * pow(md, 40.0) * 0.25 + vec3(1.0, 0.97, 0.9) * smoothstep(0.9993, 0.9996, md) * 1.1;
    return c;
}

// 탑 창불: 면마다 층(3.2m) × 칸 격자, 칸마다 켜짐·색이 다르다. 멀어서 칸이 픽셀보다 작아지면 평균 밝기로
vec3 windows()
{
    if (abs(oNormal.y) > 0.5) return vec3(0.0);
    bool glassy = Ks > 0.5;
    float u = abs(oNormal.x) > 0.5 ? oPos.z : oPos.x;
    float seed = hash(objScale.xz * 0.37 + floor(oNormal.xz + 0.5) * 5.1);   // 법선을 반올림: 보간 오차를 hash 가 키워 픽셀마다 달라지지 않게
    vec2 cell = vec2(u / (glassy ? 4.0 : 2.6), oPos.y / 3.2);
    vec2 id = floor(cell), f = fract(cell);
    float on = step(hash(id + seed * 91.0), glassy ? 0.34 : 0.28) * step(0.15, hash(vec2(id.y, seed * 17.0)));   // 몇 층은 통째로 꺼짐
    vec2 pw = fwidth(cell);
    float lx = glassy ? 0.04 : 0.2, hx = glassy ? 0.96 : 0.8, ly = glassy ? 0.12 : 0.28, hy = glassy ? 0.88 : 0.78;
    float win = smoothstep(lx - pw.x, lx + pw.x, f.x) * (1.0 - smoothstep(hx - pw.x, hx + pw.x, f.x))
              * smoothstep(ly - pw.y, ly + pw.y, f.y) * (1.0 - smoothstep(hy - pw.y, hy + pw.y, f.y));
    vec3 wc = mix(vec3(1.0, 0.68, 0.38), vec3(0.8, 0.9, 1.0), step(0.72, hash(glassy ? vec2(id.y, seed) : id.yx + seed)));
    vec3 near = wc * win * on * (0.55 + 0.6 * hash(id * 1.3 + seed));
    vec3 far = vec3(0.95, 0.75, 0.55) * (glassy ? 0.2 : 0.1);
    float aa = smoothstep(0.06, 0.16, max(pw.x, pw.y));      // 창이 6~16 픽셀보다 작아지면 평균 밝기로
    return mix(near, far, aa);
}

// ---------- 네온 간판 (무늬 21) ----------
// 재질: objColor 주색, Ks*10 = 종류 (0 어두운 판 + 밝은 글자 + 네온 테두리, 1 불 켜진 라이트박스 + 흰 글자, 2 네온 글자만),
//       emissive = 밝기, texScale = 간판 번호 (글자 모양 난수). 간판 면 = 상자의 가장 얇은 축 쪽 두 면
const vec3 NEON_C[6] = vec3[6](vec3(1.0, 0.12, 0.4), vec3(0.2, 0.65, 1.0), vec3(1.0, 0.6, 0.1), vec3(0.25, 1.0, 0.7), vec3(0.75, 0.3, 1.0), vec3(1.0, 0.9, 0.25));

// 한자 같은 글자: 4x4 격자 위에 가로·세로 획 4~7개 (+ 가끔 점). q 는 글자 칸 안 0~1. 반환 (획 거리 기반 세기, 후광)
vec2 glyph(vec2 q, float id, float fw)
{
    float g = 0.0, halo = 0.0;
    for (int k = 0; k < 7; ++k) {
        float h1 = hash(vec2(id, float(k) * 1.7)), h2 = hash(vec2(id * 1.3 + float(k), 5.1)), h3 = hash(vec2(float(k) * 2.9, id * 0.7));
        if (k >= 4 && h1 > 0.75) continue;
        bool horiz = h1 < 0.55;
        float pos = 0.12 + 0.76 * floor(h2 * 4.99) / 4.0;
        float a = 0.1 + 0.6 * floor(h3 * 3.99) / 4.0;
        float b = min(a + 0.3 + 0.6 * hash(vec2(h3, h2)), 0.9);
        float d = horiz ? max(abs(q.y - pos) - 0.055, max(a - q.x, q.x - b)) : max(abs(q.x - pos) - 0.055, max(a - q.y, q.y - b));
        g = max(g, 1.0 - smoothstep(0.0, fw, d));
        halo = max(halo, exp(-max(d, 0.0) * 14.0));
    }
    return vec2(g, halo);
}

vec3 neonSign()
{
    vec3 sz = objScale, an = abs(oNormal);
    int thin = (sz.x < sz.y && sz.x < sz.z) ? 0 : (sz.y < sz.z ? 1 : 2);
    if (an[thin] < 0.5) return vec3(0.035, 0.03, 0.035) + objColor * 0.08;     // 옆 테두리: 어두운 함석
    vec2 q = thin == 0 ? oPos.zy : (thin == 2 ? oPos.xy : oPos.xz);
    vec2 S2 = thin == 0 ? sz.zy : (thin == 2 ? sz.xy : sz.xz);
    int kind = int(Ks * 10.0 + 0.5);
    float E = emissive, seed = texScale;
    vec3 colA = objColor, colB = NEON_C[int(hash(vec2(seed, 3.3)) * 5.99)];
    // 테두리 네온관: 가장자리에서 안쪽 inset 위치의 선
    float m = min(S2.x, S2.y);
    vec2 e = S2 * 0.5 - abs(q);
    float ed = thin == 1 ? m * 0.5 - length(q) : min(e.x, e.y);     // 얇은 축이 y 면 둥근 라이트박스 (원통): 테두리도 원
    float pfw = fwidth(ed) + 0.004;
    float tubeD = abs(ed - m * 0.07) - m * 0.018;
    float tube = 1.0 - smoothstep(0.0, pfw, tubeD);
    float tubeHalo = exp(-max(tubeD, 0.0) / (m * 0.05));
    // 글자 칸
    bool vert = S2.y > S2.x * 1.3;
    float cs = vert ? S2.x * 0.7 : S2.y * 0.66;
    float pitch = cs * 1.15;
    float n = max(1.0, floor((vert ? S2.y : S2.x) * 0.88 / pitch));
    float t = vert ? n * pitch * 0.5 - q.y : q.x + n * pitch * 0.5;
    float i = floor(t / pitch);
    float al = (fract(t / pitch) * pitch - (pitch - cs) * 0.5) / cs;
    float ac = (vert ? q.x : -q.y) / cs + 0.5;
    vec2 cq = vert ? vec2(ac, al) : vec2(al, ac);
    float fw = fwidth(cq.x) * 1.5 + 0.01;
    vec2 gl = vec2(0.0);
    if (i >= 0.0 && i < n && all(greaterThan(cq, vec2(0.0))) && all(lessThan(cq, vec2(1.0)))) gl = glyph(cq, seed * 13.0 + i, fw);
    float far = smoothstep(0.035, 0.09, fw);                  // 글자가 픽셀만 해지면 평균                  // 글자가 픽셀만 해지면 평균
    gl = mix(gl, vec2(0.3, 0.45), far);
    vec3 c;
    if (kind == 1) {            // 라이트박스: 주색으로 밝은 판 + 흰(또는 노란) 글자
        vec3 ink = hash(vec2(seed, 9.1)) < 0.5 ? vec3(1.0, 0.97, 0.9) : vec3(1.0, 0.92, 0.35);
        c = mix(colA * (0.55 + 0.25 * (1.0 - abs(q.y / S2.y) * 2.0)), ink * 1.3, gl.x) * E;
        c = mix(c, vec3(0.03), step(ed, m * 0.04));         // 얇은 검은 틀
    } else if (kind == 2) {     // 네온 글자만: 어두운 판, 글자와 후광이 주색
        c = vec3(0.012, 0.01, 0.018) + colA * E * (gl.x * 1.6 + gl.y * 0.25) + colB * E * (tube * 1.2 + tubeHalo * 0.15);
    } else {                    // 어두운 판 + 밝은 글자 + 네온 테두리
        vec3 ink = mix(vec3(1.0, 0.95, 0.85), colA, 0.35);
        c = colA * 0.06 + ink * E * gl.x * 1.3 + colA * E * gl.y * 0.15 + colA * E * (tube * 1.3 + tubeHalo * 0.18);
    }
    return c;
}

// ---------- 둥근 탑 (무늬 23, 원통 메쉬): 층마다 유리 띠 창 + 세로 LED 줄. texScale = LED 색 번호 ----------
vec3 roundFacade()
{
    if (abs(oNormal.y) > 0.5) return vec3(0.0);
    float Rr = objScale.x * 0.5;
    float u = atan(oPos.z, oPos.x) * Rr;
    vec2 cell = vec2(u / 2.4, oPos.y / 3.4), id = floor(cell), f = fract(cell), pw = fwidth(cell);
    float seed = hash(objScale.xy * 0.31);
    float rib = smoothstep(0.42 - pw.y, 0.42 + pw.y, f.y) * (1.0 - smoothstep(0.78 - pw.y, 0.78 + pw.y, f.y));
    float on = step(hash(vec2(floor(id.x / 3.0), id.y) + seed * 37.0), 0.4);
    vec3 wc = mix(vec3(1.0, 0.7, 0.42), vec3(0.75, 0.85, 1.0), step(0.6, hash(vec2(id.y, seed))));
    vec3 led = NEON_C[int(mod(texScale, 6.0))];
    float pin = (1.0 - smoothstep(0.0, pw.x * 1.5 + 0.01, abs(f.x - 0.5) - 0.02)) * step(0.5, fract(id.x * 0.5));
    vec3 nearC = wc * rib * on * 0.45 + led * pin * 1.5;
    vec3 farC = wc * 0.36 * 0.4 * 0.45 + led * 0.04 * 1.5;
    return mix(nearC, farC, smoothstep(0.08, 0.22, max(pw.x, pw.y)));
}

// ---------- 광고 화면 (무늬 24): LED 판 광고 + 전구 테두리. texScale = 번호, emissive = 밝기 ----------
vec3 billboard()
{
    vec3 sz = objScale, an = abs(oNormal);
    int thin = (sz.x < sz.y && sz.x < sz.z) ? 0 : (sz.y < sz.z ? 1 : 2);
    if (an[thin] < 0.5) return vec3(0.03);
    vec2 q = thin == 0 ? oPos.zy : (thin == 2 ? oPos.xy : oPos.xz);
    vec2 S2 = thin == 0 ? sz.zy : (thin == 2 ? sz.xy : sz.xz);
    vec2 t = q / S2 + 0.5;
    float seed = texScale, E = emissive;
    vec3 cA = objColor, cB = NEON_C[int(hash(vec2(seed, 1.1)) * 5.99)], cC = NEON_C[int(hash(vec2(seed, 2.2)) * 5.99)];
    int k = int(hash(vec2(seed, 1.7)) * 2.99);
    vec3 c;
    float fw = fwidth(t.x) * S2.x;
    if (k == 0) {           // 비스듬한 그러데이션 + 빛나는 큰 원 (상품)
        c = mix(cA, cB, clamp(t.x * 0.7 + t.y * 0.5, 0.0, 1.0)) * 0.55;
        vec2 o = (t - vec2(0.68, 0.5)) * vec2(S2.x / S2.y, 1.0);
        float r = length(o);
        c = mix(c, cC * 1.2 + 0.25, 1.0 - smoothstep(0.3, 0.3 + fw * 0.2, r)) + cC * exp(-max(r - 0.3, 0.0) * 8.0) * 0.4;
    } else if (k == 1) {    // 세 줄 색 띠 + 가운데 큰 글자
        float b = floor(t.y * 3.0);
        c = (b < 0.5 ? cA : (b < 1.5 ? vec3(0.06) : cB)) * 0.7;
        if (b > 0.5 && b < 1.5) {
            float cs = S2.y / 3.0 * 0.8, pitch = cs * 1.15, n = max(1.0, floor(S2.x * 0.85 / pitch));
            float tt = q.x + n * pitch * 0.5, i = floor(tt / pitch);
            vec2 cq = vec2((fract(tt / pitch) * pitch - (pitch - cs) * 0.5) / cs, 0.5 - (fract(t.y * 3.0) - 0.5) * 1.25);
            vec2 g = (i >= 0.0 && i < n && cq.x > 0.0 && cq.x < 1.0 && cq.y > 0.0 && cq.y < 1.0) ? glyph(cq, seed * 7.0 + i, fwidth(cq.x) * 1.5 + 0.01) : vec2(0.0);
            c += mix(vec3(1.0, 0.95, 0.8) * g.x * 1.4, vec3(0.35), smoothstep(0.035, 0.09, fwidth(cq.x)));
        }
    } else {                // 어두운 바탕 + 사선 줄무늬 + 반짝이는 별 모양
        c = vec3(0.03, 0.02, 0.06) + cA * 0.25 * step(0.5, fract((t.x + t.y) * 6.0));
        vec2 o = (t - 0.5) * vec2(S2.x / S2.y, 1.0);
        float star = max(1.0 - smoothstep(0.0, 0.03 + fw * 0.1, abs(o.x * o.y) * 8.0 - 0.0) , 0.0) * (1.0 - smoothstep(0.1, 0.45, length(o)));
        c += cB * star * 1.6 + cB * exp(-length(o) * 6.0) * 0.6;
    }
    // LED 화소 격자 (가까울 때만)
    vec2 px = q / 0.12;
    float pix = 0.82 + 0.18 * step(0.3, fract(px.x)) * step(0.3, fract(px.y));
    c *= mix(pix, 0.95, smoothstep(0.2, 0.6, fwidth(px.x)));
    // 전구 테두리: 안쪽 0.25m 선 위에 0.5m 마다 전구
    vec2 e = S2 * 0.5 - abs(q);
    float ed = min(e.x, e.y);
    float along = e.x < e.y ? q.y : q.x;
    float bulb = 1.0 - smoothstep(0.08, 0.08 + fw * 0.02 + 0.03, length(vec2(ed - 0.25, (fract(along / 0.5) - 0.5) * 0.5)));
    c = mix(c, vec3(1.0, 0.85, 0.5) * 1.8, bulb * (1.0 - smoothstep(0.03, 0.08, fwidth(along / 0.5))));
    return c * E;
}

// ---------- 둥근 차양 (무늬 25, 눕힌 원통): 주색 띠 + 둘레를 도는 글자 줄 ----------
vec3 marquee()
{
    if (abs(oNormal.y) > 0.5) return objColor * emissive * 0.3;      // 양 끝 마구리
    float Rr = objScale.x * 0.5;
    float s = atan(oPos.z, oPos.x) * Rr;
    vec3 c = objColor * emissive * 0.75;
    float cs = 0.85, pitch = cs * 1.15;
    float tt = oPos.y + 50.0 * pitch, i = floor(tt / pitch);
    vec2 cq = vec2((fract(tt / pitch) * pitch - (pitch - cs) * 0.5) / cs, fract(s / 1.4) * 1.4 / cs - 0.15);
    vec2 g = (cq.x > 0.0 && cq.x < 1.0 && cq.y > 0.0 && cq.y < 1.0) ? glyph(cq, texScale * 5.0 + i + floor(s / 1.4) * 31.0, fwidth(cq.x) * 1.5 + 0.01) : vec2(0.0);
    vec3 ink = vec3(1.0, 0.9, 0.35) * emissive * 1.2;
    return mix(c + ink * g.x, c + ink * 0.25, smoothstep(0.035, 0.09, fwidth(cq.x)));
}

// ---------- 세로 LED 살 (무늬 22): 건물 벽을 덮는 무지개 세로 막대 ----------
vec3 ledSlats()
{
    vec3 an = abs(oNormal);
    if (an.y > 0.5) return vec3(0.02);
    float u = an.x > 0.5 ? oPos.z : oPos.x;
    float c = u / 0.75, id = floor(c), f = fract(c);
    float bar = smoothstep(0.18, 0.3, f) * smoothstep(0.82, 0.7, f);
    float band = floor((oPos.y / objScale.y + 0.5) * 3.0 + hash(vec2(id, texScale)) * 0.6);
    vec3 col = NEON_C[int(mod(id * 0.5 + band + texScale, 6.0))];
    float fwv = fwidth(c);
    bar = mix(bar, 0.5, smoothstep(0.3, 0.8, fwv));
    return col * bar * emissive * (0.7 + 0.3 * hash(vec2(id, 2.0))) + vec3(0.02);
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(nightSky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern >= 21 && pattern <= 25 && pattern != 23) {   // 간판·LED 살·광고 화면·차양: 스스로 빛나는 면 (조명 대신 발광 + 안개)
        vec3 c = pattern == 21 ? neonSign() : (pattern == 22 ? ledSlats() : (pattern == 24 ? billboard() : marquee()));
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor = vec4(mix(c, FOG_C, fog * 0.85), alpha);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    bool mine = pattern <= 5 || pattern == 20 || pattern == 23;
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
        float tf = pattern == 20 ? 1.0 : smoothstep(0.25, 0.9, length(fwidth(tc)));     // 멀어서 텍스처가 픽셀보다 잘면 평균색 (자글거림 방지)
        base = objColor * mix(t.rgb, vec3(0.75), tf);
        specMask = mix(t.a, 0.5, tf);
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
    col += skyGrad(reflect(-V, N)) * ks * (0.05 + 0.9 * fres);       // 유리·물·금속에 비친 밤하늘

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
    if (pattern == 23) col += roundFacade();
    if (pattern == 5) col += base * emissive * vec3(1.0, 0.85, 0.6);    // 모델 발광: 제 색으로 (홍등은 빨강, 홍야동은 금빛)
    else col += objColor * emissive;

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    outColor = vec4(mix(col, FOG_C, fog), alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
