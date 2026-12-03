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

// 탑 벽면 (무늬 20 상자, 23 원통): 층(3.2m) × 칸 격자 위에
//   벽: 층 슬래브 띠, 3칸 묶음 패널마다 다른 톤, 창 아래 빗물 얼룩 / 창: 창틀 + 가운데 창살 + 위쪽 가로살,
//   불 꺼진 창은 어두운 유리(밤하늘 반사), 켜진 창은 천장 쪽이 밝고 블라인드·커튼·TV 빛이 섞인다.
//   칸이 몇 픽셀보다 작아지면 평균으로 (자글거림 방지). 반환: 창불, base·ks 는 바꿔 준다
vec3 NEON_PAL(float h) { return h < 0.4 ? vec3(0.8, 0.2, 0.3) : vec3(0.2, 0.4, 0.8); }
float vnoise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y); }
float fbm(vec2 p) { return vnoise(p) * 0.55 + vnoise(p * 2.13 + 7.1) * 0.3 + vnoise(p * 4.7 + 3.3) * 0.15; }
float bandS(float x, float a, float b, float w) { return smoothstep(a - w, a + w, x) * (1.0 - smoothstep(b - w, b + w, x)); }
// 창 안 방 (interior mapping): 창 칸 하나 = 폭 bw, 높이 3.2, 깊이 4m 방. 눈에서 들어온 선이 처음 닿는 면(뒷벽·옆벽·천장·바닥)을 칠한다
//   p: 창 면 위 점 (칸 안 미터), d: 면 기준 시선 (x 면 따라, y 위, z 안쪽), wc: 불빛 색, k: 방 난수
vec3 roomInterior(vec3 p, vec3 d, float bw, float fh, vec3 wc, float k)
{
    d.z = max(d.z, 0.04);
    vec3 hi = vec3(bw, fh, 4.0);
    vec3 tt = (mix(vec3(0.0), hi, step(0.0, d)) - p) / d;
    float t = min(min(tt.x, tt.y), tt.z);
    vec3 h = p + d * t;
    vec3 c;
    if (t == tt.z) {                                    // 뒷벽: 아래 1m 는 가구(책상·소파) 그림자, 가끔 액자·TV
        c = wc * (0.5 + 0.15 * k) * mix(0.45, 1.0, step(1.0, h.y));
        vec2 fr = abs(h.xy - vec2(bw * (0.3 + 0.4 * k), 1.8)) - vec2(0.35, 0.25);
        if (k > 0.5 && max(fr.x, fr.y) < 0.0) c = k > 0.8 ? vec3(0.25, 0.45, 1.0) * 0.9 : c * 0.4;
    } else if (t == tt.y) {
        if (d.y > 0.0) c = wc * (0.75 + 0.9 * exp(-length(h.xz - vec2(bw * 0.5, 2.0)) * 1.6));     // 천장 등 (fh 높이)
        else c = wc * 0.22 * (0.8 + 0.2 * step(0.5, fract(h.z * 1.5 + h.x * 0.2)));                // 바닥 (마루)
    } else c = wc * (0.36 + 0.08 * k);                  // 옆벽
    return c * (1.0 - 0.4 * h.z / 4.0);
}

// 탑마다 외벽 양식·색이 다르다 (seed 로 고른다)
//   콘크리트 0 뚫린 창 1 띠 창 2 좁고 긴 창 3 발코니 아파트 4 큰 격자 + 4층마다 색 타일 띠
//   유리 0 커튼월 1 층마다 유리·어두운 띠 번갈아 2 세로 지느러미
vec3 facade(float u, bool glassy, float seed, vec3 vT, inout vec3 base, inout float ks)
{
    if (abs(oNormal.y) > 0.5) return vec3(0.0);
    int st = glassy ? int(hash(vec2(seed, 7.7)) * 2.99) : int(hash(vec2(seed, 3.3)) * 4.99);
    float bw = glassy ? (st == 1 ? 3.0 : 2.0) : (st == 2 ? 1.25 : (st == 4 ? 2.4 : 1.8));
    float fh = (!glassy && st == 4) ? 3.6 : 3.2;
    vec2 cell = vec2(u / bw, oPos.y / fh);
    vec2 id = floor(cell), f = fract(cell), pw = fwidth(cell) + 1e-4;
    float aa = smoothstep(0.07, 0.2, max(pw.x, pw.y));          // 칸이 5~14 픽셀보다 작으면 평균
    vec3 L = glassy ? (st == 1 ? vec3(0.006, 0.45, 0.95) : vec3(0.05, 0.16, 0.93))
                    : (st == 1 ? vec3(0.02, 0.38, 0.84) : st == 2 ? vec3(0.3, 0.12, 0.9) : st == 3 ? vec3(0.14, 0.4, 0.92) : st == 4 ? vec3(0.12, 0.2, 0.86) : vec3(0.17, 0.3, 0.86));
    float lx = L.x, ly = L.y, hy = L.z;
    float win = bandS(f.x, lx, 1.0 - lx, pw.x) * bandS(f.y, ly, hy, pw.y);
    float wx = (f.x - lx) / (1.0 - 2.0 * lx), wy = (f.y - ly) / (hy - ly);
    float lw = 0.025;
    float mul = 1.0 - smoothstep(lw, lw + pw.x * 1.5, abs(f.x - 0.5));          // 가운데 창살
    float tr = 1.0 - smoothstep(lw, lw + pw.y * 1.5, abs(f.y - (ly + (hy - ly) * 0.75)));   // 위쪽 가로살
    float pane = win * (1.0 - max(mul * ((glassy || st == 2) ? 0.0 : 1.0), tr));
    // 불: 콘크리트는 칸마다, 유리 사무동은 3칸 묶음. 몇 층은 통째로 꺼짐
    vec2 gid = glassy ? vec2(floor(id.x / 3.0), id.y) : id;
    float on = step(hash(gid + seed * 91.0), glassy ? 0.36 : 0.3) * step(0.14, hash(vec2(id.y, seed * 17.0)));
    float r = hash(id * 1.7 + seed), r2 = hash(id * 2.3 + seed * 5.0);
    vec3 wc = r2 < 0.55 ? vec3(1.0, 0.64, 0.34) : (r2 < 0.85 ? vec3(0.82, 0.9, 1.0) : (r2 < 0.94 ? vec3(1.0, 0.45, 0.3) : vec3(0.35, 0.5, 1.0)));
    vec3 room = roomInterior(vec3(f.x * bw, f.y * fh, 0.0), vT, bw, fh, wc, hash(id * 3.7 + seed));
    float inter = 1.0;
    float fine = smoothstep(0.25, 0.5, pw.y * 8.0);              // 블라인드 살이 픽셀만 해지면 평균
    if (r < 0.3) inter *= mix(0.55 + 0.45 * smoothstep(0.35, 0.65, fract(wy * 8.0)), 0.8, fine);      // 블라인드
    else if (r < 0.55) inter *= mix(0.3, 1.0, bandS(wx, 0.2, 0.8, 0.05));                              // 양쪽 커튼
    else if (r < 0.65) inter *= mix(0.35, 1.0, step(wx, 0.5));                                        // 반쪽만 켜짐
    vec3 dark = roomInterior(vec3(f.x * bw, f.y * fh, 0.0), vT, bw, fh, vec3(0.05, 0.06, 0.09), hash(id * 3.7 + seed)) * 0.5;
    vec3 glowN = pane * mix(dark, room * inter * (0.6 + 0.5 * hash(id * 1.3 + seed)), on);
    // 벽 색: 탑마다 (흰 타일·분홍·청회·베이지·붉은 벽돌), 3칸×2층 패널 톤, 층 슬래브, 창 아래 얼룩
    int ti = int(hash(vec2(seed, 9.9)) * 4.99);
    vec3 tint = glassy ? vec3(1.0) : (ti == 0 ? vec3(1.3, 1.25, 1.15) : ti == 1 ? vec3(1.2, 0.9, 0.9) : ti == 2 ? vec3(0.85, 1.0, 1.08) : ti == 3 ? vec3(1.15, 1.03, 0.82) : vec3(0.85, 0.6, 0.5));
    float panel = 0.82 + 0.36 * hash(vec2(floor(id.x / 3.0), floor(id.y / 2.0)) + seed * 3.0);
    float slab = bandS(f.y, 0.0, 0.07, pw.y);
    float dirt = 1.0 - 0.22 * bandS(f.x, lx + 0.05, 1.0 - lx - 0.05, pw.x) * (1.0 - smoothstep(0.0, ly, f.y)) * hash(id + 3.1);
    vec3 wall = base * tint * panel * dirt * (1.0 + 0.35 * slab);
    if (!glassy && st == 3) {           // 발코니: 아래 40% 가 밝은 난간벽, 위 끝 손잡이, 칸마다 가끔 실외기·빨래(색 덩어리)
        float bal = 1.0 - smoothstep(0.38 - pw.y, 0.38 + pw.y, f.y);
        float bars = mix(step(0.5, fract(f.x * bw / 0.14)), 0.5, smoothstep(0.2, 0.5, pw.x * bw / 0.14));
        vec3 balc = base * tint * 1.25 * mix(1.0, 0.8, bars * bandS(f.y, 0.12, 0.34, pw.y));
        float hb = hash(id * 5.1 + seed);
        if (hb < 0.3) balc = mix(balc, vec3(0.55, 0.56, 0.58), bandS(f.x, 0.08, 0.38, pw.x) * bandS(f.y, 0.06, 0.3, pw.y));                    // 실외기
        else if (hb < 0.5) balc = mix(balc, NEON_PAL(hb), bandS(f.x, 0.5, 0.9, pw.x) * bandS(f.y, 0.2, 0.36, pw.y) * 0.8);                // 빨래
        wall = mix(wall, balc, bal);
    }
    if (!glassy && st == 4 && mod(id.y, 4.0) < 1.0) wall = mix(wall, (hash(vec2(seed, 4.4)) < 0.5 ? vec3(0.12, 0.25, 0.5) : vec3(0.5, 0.12, 0.1)) * 1.2, 1.0 - win);   // 색 타일 띠
    vec3 glassA = glassy ? vec3(0.04, 0.06, 0.08) : vec3(0.035, 0.04, 0.05);
    if (glassy && st == 1) glassA = mix(glassA, vec3(0.02), 0.0);
    vec3 nb = mix(wall, glassA, pane);
    if (glassy && st == 2) {            // 세로 지느러미: 칸 경계마다 밝은 금속 띠
        float fin = 1.0 - smoothstep(0.03, 0.03 + pw.x * 1.5, min(f.x, 1.0 - f.x));
        nb = mix(nb, vec3(0.5, 0.52, 0.56), fin);
    }
    float nk = mix(ks, 0.6, pane);
    float cov = (1.0 - 2.0 * lx) * (hy - ly);                    // 창이 차지하는 비율 (평균용)
    base = mix(nb, mix(base * tint, glassA, cov), aa);
    ks = mix(nk, mix(ks, 0.6, cov), aa);
    return mix(glowN, vec3(0.95, 0.72, 0.5) * cov * (glassy ? 0.22 : 0.17) * 0.7, aa);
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
    float far = smoothstep(0.035, 0.09, fw);                  // 글자 획이 픽셀만 해지면: 글자 칸마다 흐린 덩어리
    float fc = fwidth(cq.x) + 1e-4;
    float blob = (i >= 0.0 && i < n) ? bandS(cq.x, 0.12, 0.88, fc) * bandS(cq.y, 0.12, 0.88, fc) : 0.0;
    vec2 farG = mix(vec2(blob * 0.5, blob * 0.7), vec2(0.3, 0.45), smoothstep(0.25, 0.5, fc));   // 칸도 픽셀만 하면 평균
    gl = mix(gl, farG, far);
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

// ---------- 둥근 탑 (무늬 23, 원통 메쉬): 탑 벽면(facade) + 세로 LED 줄. texScale = LED 색 번호 ----------
vec3 roundPins()
{
    if (abs(oNormal.y) > 0.5) return vec3(0.0);
    float u = atan(oPos.z, oPos.x) * objScale.x * 0.5;
    float c = u / 4.0, pw = fwidth(c) + 1e-4;
    float pin = 1.0 - smoothstep(0.008, 0.008 + pw * 1.5, abs(fract(c) - 0.5));
    return NEON_C[int(mod(texScale, 6.0))] * mix(pin * 1.5, 0.03, smoothstep(0.05, 0.15, pw));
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

// ---------- 1층 진열창 (무늬 26): 1.8m 마다 창살, 안쪽 진열대 두 줄과 물건, 위가 밝은 실내, 아래 걸레받이 ----------
vec3 shopfront()
{
    vec3 sz = objScale, an = abs(oNormal);
    int thin = (sz.x < sz.y && sz.x < sz.z) ? 0 : (sz.y < sz.z ? 1 : 2);
    if (an[thin] < 0.5) return vec3(0.03);
    vec2 q = thin == 0 ? oPos.zy : oPos.xy;
    vec2 S2 = thin == 0 ? sz.zy : sz.xy;
    vec2 t = q / S2 + 0.5;
    float seed = texScale, E = emissive;
    vec2 pw = fwidth(q) + 1e-4;
    float aa = smoothstep(0.05, 0.15, max(pw.x, pw.y));          // 0.05m 가 픽셀보다 작으면 평균
    vec3 c = objColor * (0.35 + 0.75 * t.y * t.y);               // 천장 등
    // 진열대 두 줄 (높이 0.9m, 1.7m): 선반 그림자 + 물건 상자
    for (int k = 0; k < 2; ++k) {
        float y0 = 0.9 + float(k) * 0.8, y = q.y + S2.y * 0.5;
        float sh = bandS(y, y0 - 0.04, y0, pw.y);
        float ix = floor(q.x / 0.35), fx = fract(q.x / 0.35);
        float hgt = 0.15 + 0.4 * hash(vec2(ix, seed + float(k)));
        float item = bandS(fx, 0.12, 0.88, pw.x / 0.35) * bandS(y, y0, y0 + hgt, pw.y) * step(0.3, hash(vec2(ix * 1.3, seed * 2.0 + float(k))));
        c = mix(c, vec3(0.06), sh);
        c = mix(c, NEON_C[int(hash(vec2(ix, seed * 3.0 + float(k))) * 5.99)] * 0.55 + 0.1, item);
    }
    c = mix(c, vec3(0.04), bandS(t.y, -0.1, 0.07, pw.y / S2.y));                   // 걸레받이
    float mx = abs(fract(q.x / 1.8 + 0.5) - 0.5) * 1.8;                          // 창살 (1.8m 마다)
    float e = min(S2.x * 0.5 - abs(q.x), S2.y * 0.5 - abs(q.y));
    float frame = max(1.0 - smoothstep(0.04, 0.04 + pw.x, mx), 1.0 - smoothstep(0.07, 0.07 + max(pw.x, pw.y), e));
    c = mix(c, vec3(0.05, 0.05, 0.06), frame);
    c += vec3(0.25) * bandS(t.x - t.y * 0.4, 0.15, 0.22, pw.x / S2.x) * (1.0 - frame);   // 유리에 비낀 빛줄기
    return mix(c, objColor * 0.42, aa) * E;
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
    if (pattern >= 21 && pattern <= 26 && pattern != 23) {   // 간판·LED 살·광고 화면·차양: 스스로 빛나는 면 (조명 대신 발광 + 안개)
        vec3 c = pattern == 21 ? neonSign() : (pattern == 22 ? ledSlats() : (pattern == 24 ? billboard() : (pattern == 25 ? marquee() : shopfront())));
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
    float specMask = 1.0, shin = fShin, puddle = 0.0;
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
        float tf = smoothstep(0.25, 0.9, length(fwidth(tc)));     // 멀어서 텍스처가 픽셀보다 잘면 평균색 (자글거림 방지)
        base = objColor * mix(t.rgb, vec3(0.75), tf);
        specMask = mix(t.a, 0.5, tf);
        // 반복 무늬 깨기: 물체마다 다른 넓은 얼룩(6m·20m), 세로면은 아래 3m 가 때로 어둡다
        float oseed = hash(objScale.xz * 0.21 + objScale.y * 0.07);
        base *= 0.72 + 0.5 * fbm(uv / 6.0 + oseed * 31.0) * (0.75 + 0.5 * vnoise(uv / 20.0 + oseed * 7.0));
        if (an.y < 0.5) base *= mix(0.7, 1.0, smoothstep(0.0, 3.0, oPos.y + objScale.y * 0.5));
        // 젖은 바닥: 윗면 타일·포석에 물웅덩이 (어둡고 거울처럼 → 네온·가로등이 길게 비친다)
        if (an.y > 0.5 && oNormal.y > 0.0 && texLayer == 1) {
            float wet = smoothstep(0.52, 0.56, fbm(uv / 3.5 + oseed * 13.0));
            base *= mix(1.0, 0.3, wet);
            specMask = mix(specMask, 1.6, wet);
            shin = mix(shin, 220.0, wet);
            puddle = wet;
        }
    } else {
        base = surface(objColor, N);
    }
    float ks = Ks * specMask;
    vec3 winGlow = vec3(0.0);
    if (pattern == 20 || pattern == 23) {
        float u = pattern == 23 ? atan(oPos.z, oPos.x) * objScale.x * 0.5 : (abs(oNormal.x) > 0.5 ? oPos.z : oPos.x);
        float seed = hash(objScale.xz * 0.37 + floor(oNormal.xz + 0.5) * 5.1);   // 법선을 반올림: 보간 오차를 hash 가 키워 픽셀마다 달라지지 않게
        // 물체 → 월드 회전: 화면 미분 두 개 + 법선으로 (방이 큐브와 같이 돌아도 맞다)
        mat3 Rw = mat3(dFdx(wPos), dFdy(wPos), normalize(wNormal)) * inverse(mat3(dFdx(oPos), dFdy(oPos), normalize(oNormal)));
        vec3 oV = normalize(transpose(Rw) * (wPos - viewPos));
        vec3 on = normalize(oNormal);
        vec3 tU = pattern == 23 ? vec3(-on.z, 0.0, on.x) : (abs(on.x) > 0.5 ? vec3(0, 0, 1) : vec3(1, 0, 0));
        winGlow = facade(u, Ks > 0.5, seed, vec3(dot(oV, tU), oV.y, -dot(oV, on)), base, ks);
    }

    float sh = shadowFactor(N, L);
    float nl = max(dot(N, L), 0.0);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 H = normalize(L + V);
    float F = mix(0.04, 0.6, clamp(ks, 0.0, 1.0)) + (1.0 - mix(0.04, 0.6, clamp(ks, 0.0, 1.0))) * fres;
    float spec = nl > 0.0 ? pow(max(dot(N, H), 0.0), shin * 2.0) * (shin + 8.0) / 25.0 * F : 0.0;
    vec3 amb = mix(GROUND_A, SKY_A, N.y * 0.5 + 0.5);
    vec3 col = base * (amb + MOON_C * nl * sh) + MOON_C * min(spec, mix(1.2, 4.0, puddle)) * sh;     // 유리 면을 스치는 달빛이 판 전체를 하얗게 태우지 않게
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
        col += (base * pl + min(sp, mix(0.6, 3.0, puddle))) * lightCol[i] * att;
    }
    if (pointPower > 0.0) {
        vec3 lv = pointPos - wPos;
        float d = length(lv);
        col += base * pointColor * max(dot(N, lv / d), 0.0) * pointPower / (1.0 + 0.5 * d + 0.3 * d * d);
    }

    col += winGlow;
    if (pattern == 23) col += roundPins();
    if (pattern == 5) col += base * emissive * vec3(1.0, 0.85, 0.6);    // 모델 발광: 제 색으로 (홍등은 빨강, 홍야동은 금빛)
    else col += objColor * emissive;

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    outColor = vec4(mix(col, FOG_C, fog), alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
