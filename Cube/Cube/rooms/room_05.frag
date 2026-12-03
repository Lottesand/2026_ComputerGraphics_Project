#version 330 core
#include "scene_lib.glsl"
// 5번 방: 서든어택 웨어하우스. 원작 톤: 어둑한 목조 창고, 트러스 밑 백열등의 따뜻한 빛 웅덩이,
//   회백색 골판 컨테이너, 모래빛 콘크리트 바닥, 황갈색 벽돌 + 회색 루버, 대비 낮은 갈색·회색. 조명은 이 셰이더가 직접 한다:
//   따뜻한 회갈색 주변광 + 채광창으로 드는 흐린 낮빛(그림자 지도) + 등 점광원(넓은 감쇠) + 먼지 안개. 후처리 STYLE_OW 가 블룸·톤.
// 무늬 (room_05.cpp): 8 콘크리트 바닥 · 9 벽돌 · 10 루버 · 11 골판 컨테이너 · 12 목재(트러스·천장 판자) · 13 나무 상자 · 14 채광창 유리
//   모두 물체 공간 좌표(oPos, objScale)로 그려서 돌린 컨테이너에도 골이 긴 축을 따른다.

const vec3 AMB_C = vec3(0.17, 0.17, 0.175);       // 창고 안 되튄 빛 (원작처럼 살짝 차가운 회색)
const vec3 SUN_C = vec3(0.80, 0.88, 1.0) * 0.45;   // 채광창 낮빛 (흐린 날, 약하게: 원작은 등 빛 웅덩이가 주인공)
const vec3 FOG_C = vec3(0.075, 0.062, 0.05);
const float FOG_D = 0.0065;

// 면 좌표: uv (면 가로·세로, m), sz (면 크기), 면 축 번호 (0 = x 면, 1 = y 면, 2 = z 면)
void faceUV(out vec2 uv, out vec2 sz, out int ax)
{
    vec3 an = abs(oNormal);
    ax = an.x > 0.5 ? 0 : (an.y > 0.5 ? 1 : 2);
    uv = ax == 1 ? oPos.xz : (ax == 0 ? oPos.zy : oPos.xy);
    sz = ax == 1 ? objScale.xz : (ax == 0 ? objScale.zy : objScale.xy);
}

float fbm2(vec2 p) { return noise(p) * 0.5 + noise(p * 2.13) * 0.25 + noise(p * 4.7) * 0.125; }

// 사진 텍스처 (무늬 16 바닥 · 17 벽돌 · 19 컨테이너 · 20 목재 = 원래 무늬 + 8, room_05.cpp photo 모델): Poly Haven CC0.
// 사진의 밝기·색 차이만 곱해 섞는다 (평균 = 가장 작은 밉맵) → 지금 맞춘 원작 톤은 그대로, 무늬만 사진처럼
bool PHOTO = false;
vec3 photoDetail(vec2 tc)
{
    vec3 ph = texture(modelColor, tc).rgb;
    vec3 mean = textureLod(modelColor, vec2(0.5), 12.0).rgb;
    return ph / max(mean, vec3(0.04));
}

// 8: 모래빛 콘크리트. 6m 판 이음매, 얼룩, 기름 자국, 바퀴 자국 같은 긴 줄
vec3 concreteFloor(vec2 q)
{
    vec2 f = abs(fract(q / 6.0) - 0.5);
    float seam = smoothstep(0.494, 0.499, max(f.x, f.y));
    float st = fbm2(q * 0.15) * 0.30 + fbm2(q * 1.3) * 0.12 + fbm2(q * 6.0) * 0.06 + hash(floor(q / 6.0)) * 0.06;
    float oil = smoothstep(0.55, 0.8, fbm2(q * 0.09 + 7.0)) * 0.35 + smoothstep(0.6, 0.75, fbm2(q * 0.35 + 3.0)) * 0.18;   // 큰 물·기름 얼룩
    vec3 tint = mix(vec3(1.0), vec3(0.86, 0.92, 1.0), smoothstep(0.3, 0.7, fbm2(q * 0.05 + 11.0)));                    // 회색 판과 누런 판이 섞인다
    float track = (1.0 - smoothstep(0.0, 0.35, abs(fract(q.y / 9.0) - 0.5) * 9.0 - 1.2)) * noise(q * vec2(0.3, 4.0)) * 0.08;
    return objColor * tint * (0.82 + st - oil - track) * (1.0 - 0.35 * seam);
}

// 9: 벽돌 (0.5 x 0.25m, 반 장 엇갈림) + 줄눈 + 아래쪽 때
vec3 brick(vec2 uv, float h)
{
    vec2 b = uv / vec2(0.5, 0.25);
    b.x += step(1.0, mod(floor(b.y), 2.0)) * 0.5;
    vec2 f = fract(b);
    float mortar = max(smoothstep(0.93, 0.97, f.x), smoothstep(0.88, 0.94, f.y));
    float tone = hash(floor(b)) * 0.18 - 0.09 + noise(uv * 3.0) * 0.08;
    vec3 c = objColor * (1.0 + tone);
    c = mix(c, vec3(0.62, 0.58, 0.52), mortar * 0.8);
    c *= 1.0 - 0.25 * (1.0 - smoothstep(0.0, 2.5, h)) * fbm2(uv * vec2(0.6, 2.0));       // 바닥 가까이 때
    return c;
}

// 10: 회색 환기 루버 (가로 날개 0.4m, 4m 마다 세로 틀)
vec3 louver(vec2 uv)
{
    float s = fract(uv.y / 0.4);
    float slat = smoothstep(0.0, 0.15, s) * (1.0 - smoothstep(0.75, 1.0, s));   // 날개 위는 밝고 사이는 어둡다
    float mull = step(fract(uv.x / 4.0), 0.03);
    vec3 c = objColor * mix(0.35, 1.05, slat) * (0.92 + noise(uv * vec2(0.5, 6.0)) * 0.16);
    return mix(c, objColor * 0.6, mull);
}

// 11: 골판 컨테이너. 긴 옆면은 세로 골, 끝면은 문 두 짝 + 잠금 막대, 윗면은 가로 골. 녹물·때, 주황 표식
vec3 container(out float ridge)
{
    vec2 uv, sz; int ax;
    faceUV(uv, sz, ax);
    vec2 p = uv + sz * 0.5;                     // 면 왼쪽 아래 = 0
    vec3 c = objColor;
    ridge = 0.0;
    float seed = hash(objColor.xy * 91.0 + objScale.xz);
    if (ax == 2) {                              // 긴 옆면
        float f = fract(p.x / 0.45);
        float r = smoothstep(0.05, 0.2, f) - smoothstep(0.55, 0.7, f);         // 사다리꼴 골: 1 = 튀어나온 면, 0 = 골 바닥
        ridge = (smoothstep(0.05, 0.2, f) * (1.0 - smoothstep(0.2, 0.25, f)) - smoothstep(0.55, 0.7, f) * (1.0 - smoothstep(0.7, 0.75, f))) * 2.0;   // 경사면: 한쪽 밝고 한쪽 어둡다
        c *= 0.78 + 0.22 * r;
        vec2 id = p - vec2(1.0, sz.y - 1.0);                                       // 검은 번호 글자 (문 반대쪽 끝 위)
        vec2 cell = floor(id / vec2(0.22, 0.3));
        if (id.x > 0.0 && id.x < 1.3 && id.y > 0.0 && id.y < 0.6 && hash(cell + seed * 17.0) > 0.35 && fract(id.x / 0.22) < 0.7)
            c = mix(c, vec3(0.08), 0.85);
        c *= 1.0 - 0.4 * step(fract(p.x / 3.0), 0.012);                         // 판 이음
        float rail = step(p.y, 0.25) + step(sz.y - 0.25, p.y);
        c = mix(c, objColor * 0.55, rail);
        vec2 mk = p - vec2(sz.x - 2.2, sz.y - 1.4);                                // 주황 표식 (끝 가까이 위)
        if (abs(mk.x) < 0.5 && abs(mk.y) < 0.18) c = vec3(0.85, 0.42, 0.18);
        if (abs(mk.x + 0.9) < 0.25 && abs(mk.y) < 0.18) c = vec3(0.85, 0.42, 0.18) * 0.9;
    } else if (ax == 0) {                       // 끝면 (문)
        float door = step(abs(p.x - sz.x * 0.5), 0.03);
        float bars = 0.0;
        for (int i = 0; i < 4; ++i) bars += step(abs(p.x - sz.x * (0.14 + 0.24 * float(i))), 0.04);
        float frame = step(p.x, 0.15) + step(sz.x - 0.15, p.x) + step(p.y, 0.2) + step(sz.y - 0.2, p.y);
        c *= (0.86 + 0.14 * smoothstep(0.2, 0.4, abs(fract(p.y / 0.5) - 0.5) * 2.0)) * (1.0 - 0.6 * door) * (1.0 - 0.35 * min(frame, 1.0));
        c = mix(c, vec3(0.55, 0.56, 0.55), min(bars, 1.0) * step(0.25, p.y) * step(p.y, sz.y - 0.25));       // 잠금대 (맨 철)
        for (int i = 0; i < 4; ++i) {                                              // 손잡이
            vec2 h = p - vec2(sz.x * (0.14 + 0.24 * float(i)), 1.4 + 0.5 * float(i & 1));
            if (abs(h.x) < 0.12 && abs(h.y) < 0.06) c = vec3(0.12);
        }
    } else {                                    // 윗면
        float r = sin(p.x / 0.6 * 6.2832);
        ridge = r * 0.5;
        c *= (0.86 + 0.08 * r) * (0.9 + fbm2(p * 0.8 + seed * 10.0) * 0.2);
    }
    // 녹물 줄 (위에서 아래로), 아래 때, 칠 얼룩
    if (ax != 1) {
        float streak = smoothstep(0.5, 0.95, noise(vec2(p.x * 2.5 + seed * 30.0, 0.5))) * smoothstep(0.0, sz.y, p.y) * 0.45;
        c = mix(c, vec3(0.40, 0.28, 0.20), streak * fbm2(p * vec2(3.0, 0.4)));
        c = mix(c, vec3(0.45, 0.30, 0.20), smoothstep(0.72, 0.85, fbm2(p * 1.7 + seed * 9.0)) * 0.6);                  // 녹 반점
        c *= 1.0 - 0.45 * (1.0 - smoothstep(0.0, 1.6, p.y)) * fbm2(p * 2.0);
    }
    c *= 0.86 + 0.22 * fbm2(p * 0.35 + seed * 5.0);                               // 칠 바램
    return c;
}

// 12: 어두운 목재. 긴 축을 따라 나뭇결, 넓은 면은 0.35m 판자
vec3 wood(vec2 uv, vec2 sz)
{
    bool alongU = sz.x >= sz.y;
    vec2 q = alongU ? uv : uv.yx;
    vec2 s = alongU ? sz : sz.yx;
    float board = s.y > 1.5 ? floor(q.y / 0.35) : 0.0;
    float gap = s.y > 1.5 ? smoothstep(0.9, 0.97, fract(q.y / 0.35)) : 0.0;
    float grain = noise(vec2(q.x * 0.4, q.y * 6.0 + board * 7.0)) * 0.22 + noise(vec2(q.x * 1.5, q.y * 14.0)) * 0.08;
    return objColor * (0.85 + grain + hash(vec2(board, 3.0)) * 0.15) * (1.0 - 0.6 * gap);
}

// 13: 나무 상자: 테두리 각목 + 가로 판자
vec3 crate(vec2 uv, vec2 sz)
{
    vec2 p = uv + sz * 0.5;
    float fr = step(p.x, 0.16) + step(sz.x - 0.16, p.x) + step(p.y, 0.16) + step(sz.y - 0.16, p.y);
    float diag = step(abs(p.x / sz.x - p.y / sz.y), 0.05);
    float board = floor(p.y / 0.3);
    float gap = smoothstep(0.9, 0.97, fract(p.y / 0.3));
    vec3 c = objColor * (0.88 + hash(vec2(board, objScale.x)) * 0.2 + noise(vec2(p.x * 2.0, p.y * 40.0)) * 0.15) * (1.0 - 0.5 * gap);
    return mix(c, objColor * 0.82, min(fr + diag, 1.0));
}

vec3 pointLights(vec3 N, vec3 V, vec3 base, float ks, float shin)
{
    vec3 col = vec3(0.0);
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        float att = fall * fall / (1.0 + 0.008 * d * d) * 1.3;
        att *= 0.06 + 0.94 * pow(clamp(Lp.y + 0.1, 0.0, 1.0), 1.5);  // 갓 씌운 등: 바로 밑이 가장 밝고 천장은 어둡다
        float nl = max(dot(N, Lp), 0.0);
        float sp = nl > 0.0 ? pow(max(dot(N, normalize(Lp + V)), 0.0), shin) * ks * (shin + 8.0) / 25.0 : 0.0;
        col += (base * nl + sp) * lightCol[i] * att;
    }
    return col;
}

void main()
{
    bool mine = alpha > 0.99 && ((pattern >= 8 && pattern <= 13) || (pattern >= 16 && pattern <= 20) || pattern == 5 || (pattern == 0 && emissive < 0.5) || pattern == 2 || pattern == 4);   // 반투명(포털 막)은 기본
    if (pattern == 14) {             // 채광창: 흐린 하늘빛 + 틀 사이 얼룩
        vec2 uv, sz; int ax;
        faceUV(uv, sz, ax);
        float dirt = fbm2(uv * 0.4) * 0.35;
        outColor = vec4(vec3(0.62, 0.68, 0.74) * (0.9 - dirt), 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    if (!mine) {                     // 등·포털·적·총알 등은 기본 셰이딩에 이 방 안개만
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog * 0.6);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec2 uv, sz; int ax;
    faceUV(uv, sz, ax);
    vec3 base = objColor;
    float ks = Ks, shin = fShin, ridge = 0.0;
    PHOTO = pattern >= 16 && pattern <= 20;
    int pat = PHOTO ? pattern - 8 : pattern;
    if (pattern == 5) {                                          // Meshy 모델: 색·ORM·노멀 텍스처
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = texture(modelColor, fUV).rgb * objColor;
        ks = mix(0.1, 0.8, orm.b) * (1.0 - 0.7 * orm.g);
        shin = mix(64.0, 8.0, orm.g);
    }
    else if (pat == 8) {
        base = concreteFloor(uv);
        if (PHOTO) base *= mix(vec3(1.0), photoDetail(uv / 6.0), 0.9);               // 사진 2m → 게임 크기 6m
    }
    else if (pat == 9) {
        if (PHOTO) {                                                               // 사진 벽돌 (1m → 2m, 줄눈까지 사진), 아래쪽 때만 덧칠
            float h = oPos.y + objScale.y * 0.5;
            base = objColor * photoDetail(uv / 2.0);
            base *= 1.0 - 0.25 * (1.0 - smoothstep(0.0, 2.5, h)) * fbm2(uv * vec2(0.6, 2.0));
        } else base = brick(uv, oPos.y + objScale.y * 0.5);
    }
    else if (pat == 10) base = louver(uv);
    else if (pat == 11) {
        base = container(ridge);
        if (PHOTO) {                                                               // 사진 골판 (28 골 / 2.7m → 골 0.45m 가 되게 12.6m)
            vec2 p = uv + sz * 0.5;
            base *= mix(vec3(1.0), photoDetail(p / 12.6), ax == 0 ? 0.35 : 0.6);   // 셰이더 골과 같은 주기라 겹쳐도 어긋나지 않는다. 끝면(문)은 약하게
        }
    }
    else if (pat == 12) {
        if (PHOTO) {                                                               // 사진 판자: 판자 결이 긴 축을 따른다 (2m → 2.8m)
            vec2 q = sz.x >= sz.y ? uv : uv.yx;
            base = objColor * photoDetail(q / 2.8);
        } else base = wood(uv, sz);
    }
    else if (pat == 13) base = crate(uv, sz);
    else base = objColor * (0.9 + fbm2(uv * 0.5) * 0.2);       // 칠한 판·덕트·문

    // 골 법선: 골 기울기로 빛을 받는 쪽이 번갈아 밝다 (짧게 흉내)
    float ridgeShade = 1.0 + 0.3 * ridge;

    vec3 L = normalize(sunDir);
    float NdotL = max(dot(N, L), 0.0);
    float sh = NdotL > 0.0 ? shadowFactor(N, L) : 0.0;
    vec3 H = normalize(L + V);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    float up = N.y * 0.5 + 0.5;
    vec3 amb = AMB_C * mix(1.0, 0.5, max(N.y, 0.0)) * (1.0 - 0.3 * max(-N.y, 0.0));   // 되튄 빛: 옆면(컨테이너)이 밝고 바닥·천장은 어둡다 (원작 톤)
    vec3 col = base * amb * (0.85 + 0.3 * fres) * ridgeShade;
    float sunSpec = NdotL > 0.0 ? ks * pow(max(dot(N, H), 1e-4), max(shin, 1.0)) * (shin + 8.0) / 25.0 : 0.0;
    col += (base * NdotL + sunSpec) * SUN_C * sh;
    col += pointLights(N, V, base, ks, shin) * ridgeShade;
    col += objColor * emissive;

    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    outColor = vec4(col, alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
