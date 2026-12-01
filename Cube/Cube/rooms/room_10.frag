#version 330 core
#include "scene_lib.glsl"
// 10번 방 성수동 (낮).
//   땅 메쉬(seongsu, levelmesh 무늬 8~12, objColor.r = 1): level_mesh.frag 조명 방식 0 과 같다 (텍스처 x 정점 음영 x 해·그림자)
//   브이월드 건물(objColor.r < 0.5): 항공사진 텍스처라 가까이서 흐릿하다 → 벽은 사진의 동네 평균색으로 재질(벽돌·칠한 벽/콘크리트·유리 커튼월)을
//     골라 또렷한 절차 앞면(층마다 창·창틀·창턱, 1층 가게 통유리·간판 띠, 벽돌·판 이음매)을 그리고, 멀수록 사진으로 넘긴다.
//     지붕은 사진을 날카롭게(언샤프) + 잔 무늬. 실제 모양·색은 그대로, 가까이 보이는 결만 새로 만든다
//   그 밖(모델·상자): sceneMain 의 짙은 기본 안개를 걷어내고 같은 옅은 낮 공기를 씌운다
in vec3 fVColor;

const vec3 HAZE = vec3(0.58, 0.64, 0.74);

vec3 airHaze(vec3 col)
{
    float d = length(wPos - viewPos);
    return mix(col, HAZE, (1.0 - exp(-d * 0.0016)) * 0.85);
}

// 0~1 사각 펄스를 화면 크기에 맞춰 부드럽게 (멀리서 지글거리지 않게)
float box1(float x, float a, float b, float w) { return smoothstep(a - w, a + w, x) - smoothstep(b - w, b + w, x); }

vec3 toLin(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

// 브이월드 벽 한 점의 절차 앞면 (감마 공간 색). P 방 좌표, u 벽을 따라가는 거리, avg 사진 동네 평균색
vec3 facade(vec3 P, float u, vec3 avg, vec3 Nw, vec3 V, float seed, out float glassMask)
{
    float y = P.y;
    float lum = dot(avg, vec3(0.3, 0.59, 0.11));
    float mx = max(avg.r, max(avg.g, avg.b)), mn = min(avg.r, min(avg.g, avg.b));
    bool brick = avg.r > avg.g * 1.12 && avg.r > avg.b * 1.22 && lum < 0.62;
    bool curtain = avg.b > avg.r * 1.06 && lum < 0.5 && (mx - mn) > 0.04;
    float aa = max(fwidth(u), fwidth(y));
    float bayW = 2.8 + 1.4 * fract(seed * 7.13);
    float floorH = curtain ? 3.8 : 3.3;
    const float GF = 4.2;
    glassMask = 0.0;
    vec3 wallC;
    if (brick) {
        // 벽돌: 줄 0.075m, 장 0.23m, 엇갈림. 가까울 때만 이음매
        vec3 b0 = mix(vec3(0.50, 0.24, 0.17), avg * 1.05, 0.35);
        float row = floor(y / 0.075);
        float bx = fract((u + 0.115 * mod(row, 2.0)) / 0.23), by = fract(y / 0.075);
        float tone = 0.85 + 0.3 * hash(vec2(floor((u + 0.115 * mod(row, 2.0)) / 0.23), row));
        float mortar = (1.0 - box1(bx, 0.04, 0.96, aa * 6.0) * box1(by, 0.1, 0.9, aa * 18.0)) * clamp(1.0 - aa * 25.0, 0.0, 1.0);
        wallC = mix(b0 * tone, vec3(0.62, 0.58, 0.52), mortar * 0.8);
    } else if (curtain) {
        wallC = avg;
    } else {
        // 칠한 벽·콘크리트: 사진 색을 조금 밝게, 판 이음매(가로 층마다·세로 1.2m) + 얼룩
        vec3 p0 = clamp(avg * 1.12 + 0.03, 0.0, 1.0);
        float seam = (1.0 - box1(fract(u / 1.2), 0.012, 0.988, aa * 2.0)) * clamp(1.0 - aa * 12.0, 0.0, 1.0);
        float stain = noise(vec2(u, y) * 0.35) * 0.12 + noise(vec2(u, y) * 3.0) * 0.05;
        wallC = p0 * (0.94 + stain) * (1.0 - 0.18 * seam);
    }
    vec3 col = wallC;
    float fresnel = 0.15 + 0.85 * pow(1.0 - abs(dot(Nw, V)), 4.0);
    vec3 sky = mix(vec3(0.42, 0.46, 0.5), vec3(0.62, 0.72, 0.86), clamp(reflect(-V, Nw).y * 0.5 + 0.5, 0.0, 1.0));
    if (y < GF && !curtain) {
        // 1층 가게: 0.3~3.4m 통유리(검은 틀, 칸 나눔), 3.45~4.15m 간판 띠
        float fx = fract(u / (bayW * 0.5));
        float gl = box1(y, 0.3, 3.4, aa) * box1(fx, 0.04, 0.96, aa);
        float sh = hash(vec2(floor(u / bayW), seed));
        vec3 inside = mix(vec3(0.20, 0.17, 0.14), vec3(0.62, 0.50, 0.34), sh) * (0.7 + 0.3 * smoothstep(0.3, 3.0, y));
        vec3 glass = mix(inside, sky, fresnel * 0.6);
        col = mix(vec3(0.07, 0.07, 0.08), glass, gl);
        glassMask = gl;
        float sign = box1(y, 3.45, 4.15, aa);
        vec3 signC = vec3[6](vec3(0.08), vec3(0.85, 0.82, 0.76), vec3(0.62, 0.18, 0.14), vec3(0.16, 0.32, 0.24), vec3(0.88, 0.70, 0.18), vec3(0.14, 0.18, 0.34))[int(hash(vec2(seed, floor(u / (bayW * 3.0)))) * 5.99)];
        // 간판 글자 줄 (가운데 흰 점선 느낌)
        float txt = box1(fract(y * 1.6 - 5.6), 0.3, 0.7, aa * 2.0) * step(0.45, hash(floor(vec2(u * 3.0, y * 2.0))));
        col = mix(col, mix(signC, vec3(0.95), txt * 0.6 * clamp(1.0 - aa * 10.0, 0.0, 1.0)), sign);
        return col;
    }
    float fy = (y - GF) / floorH;
    float fl = floor(fy);
    fy = fract(fy);
    float fx = fract(u / bayW);
    float bay = floor(u / bayW);
    if (curtain) {
        // 유리 커튼월: 1.5m 세로 멀리언, 층마다 불투명 띠
        float mull = 1.0 - box1(fract(u / 1.5), 0.03, 0.97, aa);
        float span = 1.0 - box1(fy, 0.08, 0.86, aa / floorH);
        vec3 glass = mix(avg * 0.55, sky, fresnel);
        col = mix(glass, vec3(0.16, 0.17, 0.19), max(mull, span * 0.8));
        glassMask = (1.0 - mull) * (1.0 - span);
        return col;
    }
    // 창: 칸 가운데 (폭 56%, 높이 25~84%), 바깥 틀 + 창턱 + 가운데 창살. 몇 칸은 블라인드·불 켜짐
    float ax = aa / bayW, ay = aa / floorH;
    float win = box1(fx, 0.22, 0.78, ax) * box1(fy, 0.25, 0.84, ay);
    float frame = box1(fx, 0.2, 0.8, ax) * box1(fy, 0.22, 0.87, ay) - win;
    float sill = box1(fx, 0.18, 0.82, ax) * box1(fy, 0.19, 0.23, ay);
    float bar = box1(fx, 0.495, 0.505, ax) * win;
    float h = hash(vec2(bay, fl + seed * 13.0));
    vec3 interior = h > 0.85 ? vec3(0.75, 0.62, 0.42) : vec3(0.05, 0.055, 0.06);
    vec3 glass = mix(interior, sky, fresnel * 0.85);
    if (h > 0.55 && h < 0.7) glass = mix(glass, vec3(0.78, 0.76, 0.7), step(fy, 0.25 + 0.59 * (h - 0.55) / 0.15));   // 블라인드
    vec3 frameC = brick ? vec3(0.12, 0.12, 0.13) : mix(vec3(0.85), vec3(0.15), step(0.5, fract(seed * 3.7)));
    col = mix(col, frameC, clamp(frame, 0.0, 1.0));
    col = mix(col, vec3(0.7, 0.68, 0.64), clamp(sill, 0.0, 1.0));
    col = mix(col, glass, win);
    col = mix(col, frameC, bar);
    glassMask = win * (1.0 - bar);
    return col;
}

void main()
{
    if (pattern >= 8 && pattern <= 12) {
        vec4 t = texture(modelColor, fUV);
        if (pattern == 9 && t.a < 0.5) discard;
        vec3 N = normalize(wNormal);
        if (!gl_FrontFacing) N = -N;
        vec3 L = normalize(sunDir);
        vec3 V = normalize(viewPos - wPos);
        float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
        if (objColor.r > 0.5) {
            // 땅 메쉬 (조명 방식 0)
            vec3 vc = dot(fVColor, fVColor) < 1e-6 ? vec3(1.0) : fVColor;
            vec3 col = toLin(t.rgb * vc) * (0.66 + 0.46 * lit);
            outColor = vec4(airHaze(col), alpha);
        } else {
            // 브이월드 건물
            float dist = length(viewPos - wPos);
            // 방 좌표 벽 방향: 정점 법선의 수평 방향을 3도 단위로 끊는다. 삼각형마다 조금씩 다른 법선을 그대로 쓰면
            // 방 가운데에서 수백 m 떨어진 벽에서 u(벽을 따라간 거리)가 크게 흔들려 창이 지글거리거나 비뚤어진다
            vec3 Nr = normalize(oNormal);
            float ang = round(atan(Nr.z, Nr.x) / radians(3.0)) * radians(3.0);
            vec2 nh = vec2(cos(ang), sin(ang));
            vec3 photoSharp = t.rgb + (t.rgb - textureLod(modelColor, fUV, 2.5).rgb) * 0.7;   // 언샤프
            vec3 avg = textureLod(modelColor, fUV, 6.5).rgb;        // 동네 평균색 (재질 고르기·칠 색)
            vec3 base;
            float glassMask = 0.0;
            if (abs(Nr.y) < 0.45) {
                float u = dot(oPos.xz, vec2(-nh.y, nh.x));
                float seed = hash(vec2(floor(dot(oPos.xz, nh) / 3.0), ang));     // 벽 평면마다 하나
                vec3 proc = facade(oPos, u, avg, N, V, seed, glassMask);
                // 사진의 결(벽화·간판·얼룩)을 벽 부분에 반쯤 곱해 동네마다 다른 맛을 남긴다 (유리는 그대로)
                vec3 detail = clamp(textureLod(modelColor, fUV, 1.5).rgb / max(avg, vec3(0.04)), vec3(0.6), vec3(1.5));
                proc *= mix(vec3(1.0), detail, 0.5 * (1.0 - glassMask));
                float w = 1.0 - smoothstep(110.0, 240.0, dist);         // 가까울수록 절차 앞면, 멀면 사진
                base = mix(photoSharp, proc, w);
                glassMask *= w;
            } else {
                // 지붕: 날카롭게 한 사진 + 콘크리트 잔무늬
                float g = noise(oPos.xz * 2.5) * 0.08 + noise(oPos.xz * 11.0) * 0.05;
                base = photoSharp * (0.95 + g);
            }
            vec3 lin = toLin(clamp(base, 0.0, 1.0));
            vec3 col = lin * mix(0.62 + 0.55 * lit, 1.0, glassMask * 0.6);
            col += vec3(1.0, 0.95, 0.85) * pow(max(dot(reflect(-L, N), V), 0.0), 60.0) * lit * glassMask * 0.6;   // 유리 해 반짝임
            outColor = vec4(airHaze(col), alpha);
        }
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 의 안개를 걷어낸 색
    outColor.rgb = airHaze(col);
}
