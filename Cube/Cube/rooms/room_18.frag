#version 330 core
#include "scene_lib.glsl"
// 18번 방: 스타크 타워 + 맨해튼 미드타운, 2012 뉴욕 전투의 맑은 낮 (쨍한 햇빛, 푸른 그늘, 옅은 연무). 하늘엔 치타우리 포털.
// 도시 메쉬는 방 좌표로 만든 것이라 oPos = 방 좌표, oNormal = 방 법선. 건물 씨앗은 정점 색 길이에 들어 있다 (1 + 씨앗*0.01)
// 무늬: 8 일반 건물 · 9 그랜드 센트럴 · 10 크라이슬러 · 11 유리 탑 · 12 석조 · 13 하늘 · 14 스타크 몸통(세로 핀) · 15 스타크 유리
//       16 STARK 띠(어벤져스 로고) · 17 착륙장·판 · 18 길 · 19 인도 · 20 고가 상판 · 21 길 표시 · 22 연기 · 23 지붕 정원

in vec3 fVColor;
uniform vec3 roomUp;        // 방 위쪽 (월드)
uniform vec3 portalPos;     // 하늘 포털 (월드)
uniform float roomTime;

const vec3 SUN_C = vec3(1.0, 0.88, 0.70) * 1.2;
const vec3 FOG_C = vec3(0.54, 0.61, 0.71);
const float FOG_D = 0.0006;
const vec2 TOWER = vec2(-63.0, -88.0);

// 화면에서 칸이 몇 픽셀 안 되면 무늬를 평균으로 흐린다 (먼 벽 모아레)
float gDU, gDY;     // main 맨 위(갈래 밖)에서 잰 화면 미분
float aaFade(float cw, float ch)
{
    float px = max(gDU / cw, gDY / ch);
    return smoothstep(0.15, 0.45, px);
}

float seedOf() { return floor((length(fVColor) - 1.0) * 100.0 + 0.5); }   // 보간 오차로 픽셀마다 흔들리지 않게 정수로

#include "rooms/room_18_sky.glsl"
vec3 skyGrad(vec3 d) { return skyGradUp(d, normalize(roomUp)); }
uniform mat4 worldToRoom;
// 주변 반사: 구운 프로브(방 상자 시차 보정, 거칠수록 흐린 밉)가 있으면 그것, 없으면 가짜 하늘
vec3 envAt(vec3 R, float rough)
{
    if (probeOn == 0) return skyGrad(R);
    vec3 p = (worldToRoom * vec4(wPos, 1.0)).xyz;
    return r18EnvMix(textureLod(probeTex, probeDir(p, mat3(worldToRoom) * R), rough * 6.0).rgb, R, normalize(roomUp));
}

// 캐스케이드 그림자: 카메라 둘레 가까운 2단(render.cpp csmVP)에 들면 그것, 아니면 방 전체 그림자 맵
uniform int csmOn;
uniform sampler2D csmMap0, csmMap1;
uniform mat4 csmVP[2];
float csmPCF(sampler2D m, vec3 p, float bias)
{
    vec2 ts = 1.0 / vec2(textureSize(m, 0));
    float s = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) s += (p.z - bias > texture(m, p.xy + vec2(x, y) * ts).r) ? 0.0 : 1.0;
    return s / 9.0;
}
bool inCascade(vec3 p) { return all(greaterThan(p.xy, vec2(0.03))) && all(lessThan(p.xy, vec2(0.97))) && p.z < 1.0; }
float r18Shadow(vec3 N, vec3 L)
{
    if (csmOn == 1) {
        float bias = max(0.0004 * (1.0 - dot(N, L)), 0.00008);
        vec4 c0 = csmVP[0] * vec4(wPos, 1.0);
        vec3 p0 = c0.xyz / c0.w * 0.5 + 0.5;
        if (inCascade(p0)) return csmPCF(csmMap0, p0, bias);
        vec4 c1 = csmVP[1] * vec4(wPos, 1.0);
        vec3 p1 = c1.xyz / c1.w * 0.5 + 0.5;
        if (inCascade(p1)) return csmPCF(csmMap1, p1, bias * 2.0);
    }
    return shadowFactor(N, L);
}

// 흐린 하늘 + 지평선 먼 스카이라인 + 연기 + 포털
vec3 sky(vec3 d)
{
    vec3 up = normalize(roomUp);
    float h = dot(d, up);
    vec3 c = mix(vec3(0.62, 0.67, 0.74), vec3(0.50, 0.63, 0.80), smoothstep(0.0, 0.3, h));
    c = mix(c, vec3(0.30, 0.46, 0.70), smoothstep(0.3, 0.95, h));
    // 해 둘레 빛무리
    float sd = max(dot(d, normalize(sunDir)), 0.0);
    c += vec3(1.0, 0.9, 0.7) * (pow(sd, 400.0) * 3.0 + pow(sd, 12.0) * 0.18);
    // 구름 결
    vec3 t1 = normalize(cross(up, abs(up.x) < 0.9 ? vec3(1, 0, 0) : vec3(0, 0, 1)));
    vec3 t2 = cross(up, t1);
    vec2 cp = vec2(dot(d, t1), dot(d, t2)) / max(h + 0.15, 0.05);
    float cl = noise(cp * 1.6 + roomTime * 0.01) * 0.6 + noise(cp * 4.3) * 0.3;
    c = mix(c, vec3(0.92, 0.92, 0.90), smoothstep(0.5, 0.85, cl) * 0.6 * smoothstep(0.0, 0.2, h));
    // 포털: 검은 구멍 + 별 + 파란 테 + 둘레 소용돌이 구름
    vec3 pd = normalize(portalPos - viewPos);
    float ang = acos(clamp(dot(d, pd), -1.0, 1.0));
    vec3 q1 = normalize(cross(pd, t1)), q2 = cross(pd, q1);
    float az = atan(dot(d, q2), dot(d, q1));
    float R = 0.26;
    float swirl = noise(vec2(az * 3.0 + ang * 18.0 - roomTime * 0.15, ang * 10.0));
    c = mix(c, vec3(0.30, 0.33, 0.40), smoothstep(R * 2.6, R * 1.1, ang) * (0.5 + 0.4 * swirl));
    float rim = smoothstep(R * 1.25, R, ang) * smoothstep(R * 0.8, R, ang);
    if (ang < R) {
        vec3 st = floor(d * 400.0);
        c = vec3(0.01, 0.012, 0.03) + vec3(0.05, 0.08, 0.2) * smoothstep(R * 0.3, R, ang);
        c += vec3(0.9, 0.95, 1.0) * step(0.996, hash(st.xy + st.z * 5.1)) * 0.9;
        c += vec3(0.4, 0.3, 0.6) * noise(vec2(az * 2.0, ang * 20.0)) * 0.15;   // 성운
    }
    c += vec3(0.55, 0.85, 1.0) * rim * 2.2;
    // 지평선 스카이라인 (아래 반구 = 끝없는 도시 지붕)
    float a = atan(dot(d, t2), dot(d, t1)) / 6.2832 + 0.5;
    float col = floor(a * 260.0);
    float bh = -0.01 + pow(hash(vec2(col, 3.0)), 2.2) * 0.12;
    if (h < bh) c = mix(vec3(0.48, 0.53, 0.60), vec3(0.42, 0.47, 0.55), hash(vec2(col, 9.0))) * (0.94 + 0.06 * step(0.5, fract(h * 300.0)));
    // 연기 기둥 몇 개
    for (int i = 0; i < 4; ++i) {
        float sa = hash(vec2(float(i), 1.7));
        float dx = abs(fract(a - sa + 0.5) - 0.5) * 6.2832;
        float w = 0.02 + h * 0.08;
        c = mix(c, vec3(0.28, 0.27, 0.26), smoothstep(w, w * 0.3, dx) * smoothstep(0.35, 0.0, h) * 0.7 * noise(vec2(a * 80.0, h * 20.0 - roomTime * 0.2) + float(i)));
    }
    return c;
}

// 창 칸: u 가로, y 높이, 칸 크기
float windowMask(float u, float y, float cw, float ch, float fw, float fh)
{
    float fx = fract(u / cw), fy = fract(y / ch);
    float m = step(fw, fx) * step(fx, 1.0 - fw) * step(fh, fy) * step(fy, 1.0 - fh * 0.6);
    float avg = (1.0 - 2.0 * fw) * (1.0 - 1.6 * fh);
    return mix(m, avg, aaFade(cw, ch));
}

// 실내 매핑: 창 칸 하나 뒤에 깊이 D 의 상자 방이 있다고 치고, 시선이 처음 닿는 안쪽 면(뒷벽·옆벽·바닥·천장)을 칠한다
// p = 칸 안 위치(m), sz = 칸 크기, r = 시선 (x 벽 따라, y 위, z 건물 안쪽), h = 방 씨앗
vec3 gRay;      // main 에서 채운다
vec3 interior(vec2 p, vec2 sz, float D, float h)
{
    vec3 r = gRay;
    r.x = abs(r.x) < 1e-4 ? 1e-4 : r.x;
    r.y = abs(r.y) < 1e-4 ? 1e-4 : r.y;
    float tx = ((r.x > 0.0 ? sz.x : 0.0) - p.x) / r.x;
    float ty = ((r.y > 0.0 ? sz.y : 0.0) - p.y) / r.y;
    float tz = D / max(r.z, 1e-3);
    float t = min(min(tx, ty), tz);
    vec3 hp = vec3(p, 0.0) + r * t;
    vec3 wall = mix(vec3(0.55, 0.52, 0.46), vec3(0.42, 0.46, 0.50), hash(vec2(h, 3.3)));
    vec3 c;
    if (t == tz) {
        c = wall;
        c *= 1.0 - 0.5 * step(hp.y, sz.y * 0.3) * step(0.4, hash(vec2(h, floor(hp.x * 1.3))));   // 책상·서랍 그림자
    } else if (t == ty) c = r.y > 0.0 ? vec3(0.62) * (0.8 + 0.4 * step(0.6, fract(hp.z * 0.5))) : vec3(0.16, 0.14, 0.12);   // 천장 등줄 · 바닥
    else c = wall * 0.75;
    c *= mix(1.0, 0.5, clamp(hp.z / D, 0.0, 1.0));                // 안쪽일수록 어둡다
    float on = step(0.72, hash(vec2(h, 8.8)));                     // 불 켠 방
    return c * mix(0.32, 0.75, on) * mix(vec3(1.0), vec3(1.15, 1.0, 0.8), on);
}

vec3 bldColor(float sd)
{
    vec3 pal[6] = vec3[](vec3(0.62, 0.56, 0.47), vec3(0.50, 0.33, 0.24), vec3(0.56, 0.56, 0.54), vec3(0.44, 0.38, 0.32), vec3(0.68, 0.64, 0.56), vec3(0.33, 0.37, 0.40));
    return pal[int(hash(vec2(sd, 7.1)) * 5.99)];
}

float segDist(vec2 p, vec2 a, vec2 b)
{
    vec2 pa = p - a, ba = b - a;
    return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0));
}

void main()
{
    if (pattern == 13) {
        outColor = vec4(sky(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 22 || pattern == 27) {
        // 불·연기 입자 (room_18.cpp drawFx): oNormal = (사각 안 u, v, 나이), 씨앗 = 정점 색 길이
        vec2 q = oNormal.xy;
        float age = oNormal.z, sdp = seedOf();
        float r = length(q);
        float n = noise(q * 2.3 + vec2(sdp * 1.7, age * 3.0)) * 0.6 + noise(q * 5.1 - vec2(age * 4.0, sdp)) * 0.4;
        float shape = smoothstep(1.0, 0.45, r + (n - 0.5) * 0.7);       // 가장자리가 뭉게뭉게한 둥근 덩어리
        if (shape < 0.01) discard;
        vec3 Vv = normalize(viewPos - wPos), up = normalize(roomUp);
        vec3 Rr = normalize(cross(up, Vv)), Uu = cross(Vv, Rr);
        if (pattern == 27) {
            // 불꽃: 아래 노랑 → 위 빨강, 나이 들수록 어두워지며 사라진다 (더하기 섞기라 알파 대신 밝기)
            vec3 fc = mix(vec3(1.0, 0.85, 0.35), vec3(0.9, 0.25, 0.05), smoothstep(0.0, 0.7, age + q.y * 0.15));
            float k = shape * shape * (1.0 - age) * smoothstep(0.0, 0.08, age) * (0.7 + 0.6 * n);
            outColor = vec4(fc * k * 1.6, 1.0);
            return;
        }
        // 연기: 구처럼 해 쪽이 밝고 반대쪽·속이 어둡다. 처음엔 짙은 검정(불 그을음) → 오르며 옅은 회색으로 퍼진다
        vec3 Ns = normalize(q.x * Rr + q.y * Uu + sqrt(max(1.0 - r * r, 0.05)) * Vv + (vec3(noise(q * 3.0 + sdp), noise(q * 3.0 - sdp), 0.5) - 0.5) * 0.8);
        float lit = max(dot(Ns, normalize(sunDir)), 0.0);
        vec3 sm = mix(vec3(0.05, 0.045, 0.04), vec3(0.34, 0.33, 0.32), smoothstep(0.0, 0.6, age));
        vec3 col = sm * (vec3(0.30, 0.33, 0.38) + SUN_C * lit * 0.9);
        col += vec3(1.0, 0.42, 0.12) * (1.0 - smoothstep(0.0, 0.05, age)) * 0.35 * shape;   // 아래쪽은 불빛을 받는다
        float a = shape * mix(0.92, 0.55, age) * smoothstep(0.0, 0.04, age) * (1.0 - smoothstep(0.75, 1.0, age));
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor = vec4(mix(col, FOG_C, fog), a);
        return;
    }
    bool mine = (pattern >= 8 && pattern <= 26) || pattern == 5;   // 5 = Meshy 모델 (텍스처 sRGB 를 선형으로 풀어 방 조명으로)
    if (!mine) {
        sceneMain();
        float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
        outColor.rgb = mix(outColor.rgb, FOG_C, fog * fog);
        return;
    }

    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec3 on = normalize(oNormal);
    bool side = abs(on.y) < 0.5;
    float u = dot(oPos.xz, vec2(-on.z, on.x));     // 면을 따라 가는 가로 좌표
    float y = oPos.y;
    gDU = fwidth(u); gDY = fwidth(y);
    {
        vec3 upW = normalize(roomUp);
        vec3 Tw = normalize(cross(N, upW) + vec3(1e-5));
        vec3 dv = -V;
        gRay = vec3(dot(dv, Tw), dot(dv, upW), -dot(dv, N));
    }
    float sd = seedOf();
    vec3 base = objColor;
    float ks = Ks, shin = fShin, refl = 0.0;   // ks 반사 세기, shin 하이라이트 날카로움(→ GGX 거칠기), refl 코팅 유리 반사(→ F0)
    float metal = 0.0;                        // 금속도: 금속이면 반사가 바탕색을 띠고 난반사가 없다
    vec3 emit = vec3(0.0);

    if (pattern == 5) {
        // Meshy 모델: 색 텍스처는 sRGB 라 선형으로 풀어야 제 색 (기본 셰이더는 그대로 써서 밝게 바랜다). ORM: R 가림, G 거칠기, B 금속
        vec3 orm = texture(modelOrm, fUV).rgb;
        N = modelNormalAt(N);
        base = pow(texture(modelColor, fUV).rgb, vec3(2.2)) * objColor * mix(1.0, orm.r, 0.6) * 1.8;
        ks = mix(0.12, 0.9, orm.b) * (1.0 - 0.7 * orm.g);
        shin = mix(96.0, 12.0, orm.g);
        metal = orm.b;
    } else if (pattern == 8 || pattern == 12) {
        // 일반 건물: 씨앗으로 석조·벽돌·콘크리트 띠 창·유리 중 하나
        float t = fract(sd * 0.6180339);       // room_18.cpp 의 styleT 와 같다 (기둥·띠·핀 모양과 맞춘다)
        base = bldColor(sd) * (pattern == 12 ? 1.05 : 1.0);
        if (!side) {
            vec2 rp = oPos.xz;
            float big = noise(rp * 0.08 + sd), mid = noise(rp * 0.6), grit = hash(floor(rp * 9.0));
            vec3 tar = mix(vec3(0.20, 0.20, 0.20), vec3(0.42, 0.40, 0.36), hash(vec2(sd, 4.4)));     // 건물마다 타르·자갈·밝은 막
            base = tar * (0.8 + 0.25 * mid + 0.12 * grit);
            vec2 seam = abs(fract(rp / vec2(3.0, 9.0) + hash(vec2(sd, 2.2))) - 0.5);
            base *= 1.0 - 0.25 * (1.0 - aaFade(3.0, 3.0)) * step(0.47, max(seam.x, seam.y));        // 방수막 이음매
            base = mix(base, vec3(0.14, 0.13, 0.12), smoothstep(0.62, 0.72, big) * 0.8);             // 덧칠한 검은 타르 조각
            base = mix(base, base * vec3(0.85, 0.8, 0.7), smoothstep(0.4, 0.8, noise(rp * 0.25 + 9.0)));   // 물 고였던 얼룩
        } else if (t < 0.5 || pattern == 12) {
            // 석조·벽돌: 펀치 창
            float cw = 2.6 + fract(sd * 0.381966) * 1.2, ch = 3.6;   // room_18.cpp 의 bayW (기둥이 창 칸 사이에 선다)
            float w = windowMask(u, y, cw, ch, 0.28, 0.25);
            base *= 0.88 + noise(vec2(u, y) * 0.6) * 0.2;
            if (y < 5.0) w = windowMask(u, y, 6.0, 5.0, 0.1, 0.15);       // 1층 가게 진열창
            vec2 cell = vec2(floor(u / cw), floor(y / ch));
            float hi = hash(cell + sd * 0.37);
            vec3 inner = mix(interior(vec2(fract(u / cw) * cw, fract(y / ch) * ch), vec2(cw, ch), 4.5, hi * 97.0), vec3(0.1), aaFade(cw, ch));   // 창 뒤 방
            inner = mix(inner, vec3(0.50, 0.46, 0.38), step(0.86, hi));                  // 내린 블라인드
            float fy = fract(y / ch), fx = fract(u / cw);
            float lintel = smoothstep(1.0 - 0.15 * 0.6 - 0.2, 1.0 - 0.15 * 0.6 - 0.12, fy);   // 창 위쪽 인방이 드리운 그늘
            inner *= 1.0 - 0.6 * lintel * (1.0 - aaFade(cw, ch));
            float wx = (fx - 0.28) / 0.44;   // 창 안 가로 0~1
            inner *= 1.0 - 0.45 * smoothstep(0.18, 0.0, wx) * (1.0 - aaFade(cw, ch));          // 왼쪽 창 옆 벽 그늘
            inner = mix(inner, vec3(0.55, 0.56, 0.55), 0.25 * step(abs(wx - 0.5), 0.02) * (1.0 - aaFade(cw, ch)));   // 가운데 창살
            float sill = step(fy, 0.25) * step(0.25 - 0.06, fy) * step(0.2, fx) * step(fx, 0.8);   // 창 아래 밝은 창턱
            // 불타는 사무실: 드문 창에 일렁이는 주황 불빛, 그 위 두 층에 그을음 (60m 아래)
            float fire = step(0.985, hash(cell + sd * 1.7)) * step(y, 60.0) * step(5.0, y);   // 1층 진열창은 칸이 달라 뺀다
            float soot = max(step(0.985, hash(cell - vec2(0, 1) + sd * 1.7)), step(0.985, hash(cell - vec2(0, 2) + sd * 1.7)) * 0.6) * step(y, 68.0);
            float flame = smoothstep(0.85, 0.25, fy + 0.35 * noise(vec2(u * 2.5, y * 1.5 - roomTime * 3.0)));   // 아래가 밝고 위로 날름거린다
            inner = mix(inner, mix(vec3(0.08, 0.03, 0.02), vec3(0.75, 0.22, 0.04), flame), fire);
            emit += vec3(1.0, 0.36, 0.07) * fire * w * flame * (0.6 + 0.3 * noise(vec2(roomTime * 5.0, cell.x)));
            base *= 1.0 - 0.7 * soot * smoothstep(0.2, 0.9, noise(vec2(u * 0.7, y * 0.4)) + 0.5 - abs(fract(u / cw) - 0.5));
            base = mix(base, inner, w);
            base *= 1.0 + 0.25 * sill * (1.0 - w) * (1.0 - aaFade(cw, ch));
            refl = 0.18 * w * (1.0 - step(0.86, hi)); ks = mix(0.05, 0.8, w); shin = mix(12.0, 160.0, w);
            if (fract(y / 3.6) < 0.06) base *= 0.85;                          // 층 띠
        } else if (t < 0.72) {
            // 콘크리트 + 띠 창 (전후 오피스)
            float fy = fract(y / 3.8);
            float w = mix(step(0.32, fy) * step(fy, 0.86), 0.54, aaFade(3.8, 3.8));
            float pane = hash(vec2(floor(u / 1.5), floor(y / 3.8)) + sd);
            vec3 room = interior(vec2(fract(u / 6.0) * 6.0, fy * 3.8), vec2(6.0, 3.8), 6.0, hash(vec2(floor(u / 6.0), floor(y / 3.8)) + sd) * 97.0);
            room = mix(room, vec3(0.12), aaFade(1.5, 3.8));
            base = mix(base, mix(vec3(0.13, 0.16, 0.19) * (0.75 + 0.5 * pane), room, 0.7), w);
            refl = 0.45 * w; ks = mix(0.1, 0.9, w); shin = mix(16.0, 200.0, w);
            base *= 1.0 - 0.3 * step(fract(u / 1.5), 0.06) * w;
        } else {
            // 유리 커튼월
            float mull = mix(step(fract(u / 1.5), 0.05), 0.05, aaFade(1.5, 1.5)), spand = mix(step(fract(y / 3.9), 0.14), 0.14, aaFade(3.9, 3.9));
            float pane = hash(vec2(floor(u / 1.5), floor(y / 3.9)) + sd);
            vec3 room = interior(vec2(fract(u / 4.5) * 4.5, fract(y / 3.9) * 3.9), vec2(4.5, 3.9), 7.0, hash(vec2(floor(u / 4.5), floor(y / 3.9)) + sd) * 97.0);
            room = mix(room, vec3(0.1), aaFade(1.5, 3.9));
            vec3 glassC = mix(vec3(0.07, 0.10, 0.12) * (0.8 + 0.4 * pane), room * vec3(0.5, 0.62, 0.7), 0.35);   // 짙은 유리 너머 실내
            base = mix(glassC, vec3(0.40, 0.42, 0.44), mull);
            base = mix(base, vec3(0.16, 0.18, 0.20), spand * (1.0 - mull));
            refl = 0.85 * (1.0 - max(mull, spand)) * (0.8 + 0.3 * pane); ks = 0.9; shin = 220.0;
        }
        if (side) {
            base *= mix(0.72, 1.0, smoothstep(0.0, 14.0, y));                                   // 아래쪽 매연 때
            base *= 1.0 - 0.14 * smoothstep(0.55, 0.9, noise(vec2(u * 0.9, y * 0.03 + sd)));   // 세로 빗물 자국
        }
    } else if (pattern == 11) {
        float mull = mix(step(fract(u / 1.5), 0.05), 0.05, aaFade(1.5, 1.5)), spand = mix(step(fract(y / 3.9), 0.14), 0.14, aaFade(3.9, 3.9));
        base = side ? mix(mix(objColor * 0.35, vec3(0.40, 0.42, 0.44), mull), vec3(0.16, 0.18, 0.20), spand * (1.0 - mull)) : objColor * 0.5;
        refl = side ? 0.85 * (1.0 - max(mull, spand)) : 0.05;
        ks = 0.9; shin = 220.0;
    } else if (pattern == 9) {
        // 그랜드 센트럴: 보자르 석재, 높은 아치 창(폭 9, 8~26m), 처마, 어두운 지붕
        base = objColor * (0.9 + noise(vec2(u, y) * 0.5) * 0.15);
        if (!side) {
            // 지붕: 어두운 슬레이트 판 + 판 이음매 + 길게 난 천창 줄 (짙은 유리)
            vec2 rp = oPos.xz;
            base = vec3(0.14, 0.155, 0.15) * (0.8 + 0.3 * noise(rp * 0.4) + 0.1 * hash(floor(rp * 6.0)));
            base *= 1.0 - 0.3 * step(0.46, abs(fract(rp.x / 2.5) - 0.5)) * (1.0 - aaFade(2.5, 2.5));
            float sky = step(abs(fract(rp.y / 22.0) - 0.5), 0.08);
            base = mix(base, vec3(0.06, 0.08, 0.09), sky);
            refl = 0.12 * sky;
        }
        else {
            // 석재 쌓기: 0.75m 단, 1.6m 블록을 단마다 엇갈려, 블록마다 색이 조금 다르고 이음매는 어둡다 (가까이에서만)
            float fa = 1.0 - aaFade(1.6, 0.75);
            float row = floor(y / 0.75);
            float bx = u / 1.6 + 0.5 * mod(row, 2.0);
            base *= mix(1.0, 0.93 + 0.12 * hash(vec2(floor(bx), row)), fa);
            base *= 1.0 - 0.16 * fa * max(step(fract(y / 0.75), 0.05), step(fract(bx), 0.025));
            base *= 1.0 - 0.18 * smoothstep(0.55, 0.9, noise(vec2(u * 0.8, y * 0.08)));       // 세로로 흘러내린 때
            float cu = fract(u / 15.0) * 15.0 - 7.5;
            float aTop = 22.0 + sqrt(max(0.0, 20.25 - cu * cu));
            float arch = step(abs(cu), 4.5) * step(8.0, y) * step(y, aTop);
            // 아치 테 (쐐기돌 줄) + 꼭대기 이맛돌
            float ringOut = 22.0 + sqrt(max(0.0, 26.0 - cu * cu));
            float ring = (1.0 - arch) * step(abs(cu), 5.1) * step(22.0, y) * step(y, ringOut);
            float vo = step(0.85, fract(atan(y - 22.0, cu) * 8.0)) * fa;
            base = mix(base, objColor * (1.08 - 0.25 * vo), ring);
            base = mix(base, objColor * 1.15, step(abs(cu), 0.55) * step(26.0, y) * step(y, 27.6));
            // 아치 창: 철 창살 (1.5 x 2m, 16m 에 굵은 가로대), 짙은 유리에 칸마다 반사·불빛이 다르다
            float gu = fract(u / 1.5), gy = fract(y / 2.0);
            float grid = mix(max(step(gu, 0.07), step(gy, 0.07)), 0.12, aaFade(1.5, 2.0));
            grid = max(grid, step(abs(y - 16.0), 0.25));
            vec2 pc = vec2(floor(u / 1.5), floor(y / 2.0));
            vec3 glass = vec3(0.07, 0.09, 0.10) * (0.7 + 0.6 * hash(pc)) + vec3(0.12, 0.10, 0.07) * step(0.9, hash(pc + 3.3));
            base = mix(base, mix(glass, vec3(0.20, 0.22, 0.21), grid), arch);
            refl = 0.45 * arch * (1.0 - grid);
            // 기단 화강암 (아래 7m): 어둡고 가로 홈
            if (y < 7.0) base = objColor * 0.62 * (0.9 + 0.15 * noise(vec2(u, y) * 2.0)) * (1.0 - 0.35 * step(fract(y / 0.9), 0.08) * fa);
            // 기둥머리 (25.8~26.8, 잎 장식 결) · 엔타블러처 이빨 장식 (27.4~27.9) · 큰 처마 (28.3~30.4)
            float capital = step(25.8, y) * step(y, 26.8) * (1.0 - arch);
            base *= 1.0 + capital * (0.12 * noise(vec2(u * 6.0, y * 6.0)) - 0.05);
            base *= 1.0 - 0.35 * step(27.4, y) * step(y, 27.9) * step(0.5, fract(u / 0.45)) * fa;
            base *= 1.0 - 0.2 * step(28.3, y) * step(y, 28.7);
            // 다락층 (30.4 위): 15m 칸마다 작은 네모 창 셋
            if (y > 31.5 && y < 37.0) {
                float au = fract((u + 7.5) / 5.0);
                float aw = step(0.32, au) * step(au, 0.68) * step(32.5, y) * step(y, 36.0);
                base = mix(base, vec3(0.08, 0.09, 0.10), aw);
                refl = max(refl, 0.3 * aw);
            }
        }
    } else if (pattern == 10) {
        // 크라이슬러: 아래는 흰 벽돌 + 검은 창 띠, 200m 위 왕관은 스테인리스 아치 + 삼각 창 (낮에도 빛남)
        if (y < 200.0) {
            base = vec3(0.78, 0.77, 0.74);
            float w = windowMask(u, y, 1.9, 3.6, 0.25, 0.25);
            base = mix(base, vec3(0.08), w);
            if (fract(y / 18.0) < 0.05) base = vec3(0.12);
            refl = 0.25 * w;
        } else {
            base = vec3(0.80, 0.82, 0.86);
            ks = 1.0; shin = 300.0; refl = 0.75;
            float fu = fract(u / 3.0), fy = fract((y - 200.0) / 7.0);
            float tri = step(abs(fu - 0.5) * 2.0, 1.0 - fy) * step(0.2, fy) * step(fy, 0.85);
            emit = vec3(1.0, 0.95, 0.8) * tri * 0.6;
            base = mix(base, vec3(0.1), tri);
        }
    } else if (pattern == 14) {
        // 스타크 몸통 (메트라이프식): 세로 핀 1.6m, 사이 어두운 유리 + 띄엄띄엄 켜진 창
        float fu = fract(u / 1.6);
        float finM = mix(step(fu, 0.3), 0.3, aaFade(1.6, 3.8));
        vec2 cell = vec2(floor(u / 1.6), floor(y / 3.8));
        float lit = step(0.8, hash(cell + 3.1)) * step(0.15, fract(y / 3.8)) * (1.0 - aaFade(1.6, 3.8) * 0.7);
        base = mix(vec3(0.07, 0.08, 0.09), objColor * (1.1 + 0.2 * noise(vec2(u * 0.2, y * 0.05))), finM);
        emit = vec3(1.0, 0.85, 0.6) * lit * (1.0 - finM) * 0.25;
        refl = 0.35 * (1.0 - finM);
        ks = mix(0.9, 0.5, finM); shin = mix(200.0, 48.0, finM);
        metal = 0.85 * finM;     // 핀은 칠하지 않은 알루미늄
        if (!side) { base = vec3(0.25); refl = 0.0; emit = vec3(0.0); }
    } else if (pattern == 15) {
        // 스타크 유리 상층·경사 유리: 밝은 반사, 층마다 은색 띠, 실내 불빛
        float spand = step(fract(y / 4.2), 0.1), mull = step(fract(u / 2.4), 0.04);
        base = mix(objColor * 0.5, vec3(0.75, 0.78, 0.8), max(spand, mull));
        refl = 0.85 * (1.0 - spand); ks = 1.0; shin = 300.0;
        emit = vec3(0.9, 0.95, 1.0) * 0.08 * (1.0 - spand) * step(0.5, hash(vec2(floor(u / 2.4), floor(y / 4.2))));
    } else if (pattern == 16) {
        // 띠: 어두운 금속 띠 + 어벤져스 로고 (띠 위 각도로 자리)
        vec2 rp = (oPos.xz - TOWER) / vec2(41.0, 25.0);
        float t = (atan(rp.y, rp.x) - radians(-30.0)) / radians(230.0);
        base = vec3(0.12, 0.13, 0.15);
        ks = 0.6; shin = 64.0;
        if (sd > 998.0) {
            // 어벤져스 로고 판 (지름 20m, 앞면 +z): 원 + A + 원 밖으로 뻗는 가로 화살. 남쪽에서 보면 +x 가 왼쪽
            vec2 q = vec2(-(oPos.x - TOWER.x), oPos.y - 211.0) / 9.0;   // 판 가운데 = SLAB_TOP + 5
            base = vec3(0.05, 0.06, 0.08);
            ks = 0.8; shin = 96.0; refl = 0.2;
            if (on.z > 0.9) {
                float ring = abs(length(q) - 0.86) - 0.07;
                float legL = segDist(q, vec2(-0.56, -0.66), vec2(0.18, 0.80)) - 0.11;
                float legR = segDist(q, vec2(0.18, 0.80), vec2(0.28, -0.66)) - 0.09;
                float bar  = segDist(q, vec2(-0.20, -0.12), vec2(1.06, -0.12)) - 0.07;       // 원 밖으로 뻗는 가로 화살
                float d = min(ring, min(min(legL, legR), bar));
                float px = max(fwidth(q.x), 1e-4);
                float m = smoothstep(px, -px, d);
                emit = vec3(0.55, 0.92, 1.0) * 2.4 * m + vec3(0.3, 0.7, 1.0) * 0.35 * smoothstep(0.25, 0.0, d) * (1.0 - m);
                base = mix(base, vec3(0.0), m);
            } else if (on.z > -0.9) emit = vec3(0.4, 0.8, 1.0) * 0.8;   // 둘레 테가 빛난다
            refl = 0.1;
        }
        if (sd < 998.0 && abs(y - 205.0) > 4.4) emit += vec3(0.5, 0.85, 1.0) * 1.5;   // 띠 위아래 빛 줄
    } else if (pattern == 17) {
        // 착륙장·판: 어두운 판, 착륙장엔 노란 원 + S
        base = objColor * (0.9 + noise(oPos.xz) * 0.1);
        if (length(oPos.xz - TOWER) > 50.0) {
            // 지붕 실외기·기계실: 옆은 가로 루버 + 녹물 자국, 위는 둥근 환풍 팬 (어두운 구멍 + 날개)
            base = mix(vec3(0.46, 0.47, 0.47), vec3(0.58, 0.56, 0.52), hash(vec2(sd, 6.6)));
            if (side) {
                float lv = fract(y / 0.25);
                base *= 1.0 - 0.35 * mix(smoothstep(0.5, 0.9, lv), 0.25, aaFade(0.25, 0.25)) * step(fract(y / 4.0), 0.6);
                base *= 1.0 - 0.3 * smoothstep(0.6, 0.95, noise(vec2(u * 1.5, y * 0.2 + sd)));
            } else {
                vec2 fc = fract(oPos.xz / 2.6) - 0.5;
                float fr = length(fc) * 2.6;
                float fan = step(fr, 0.95);
                float blades = step(0.5, fract(atan(fc.y, fc.x) / 6.2832 * 5.0 + roomTime * 2.0));
                base = mix(base, mix(vec3(0.05), vec3(0.22), blades * step(0.2, fr)), fan * (1.0 - aaFade(2.6, 2.6)));
                base *= 1.0 - 0.4 * step(abs(fr - 1.05), 0.08) * (1.0 - aaFade(2.6, 2.6));   // 팬 테
            }
        }
        vec2 pc = oPos.xz - vec2(-17.0, -84.0);
        float r = length(pc);
        if (!side && r < 13.0) {
            float ring = step(abs(r - 9.0), 0.4) + step(abs(r - 12.3), 0.25);
            base = mix(vec3(0.16, 0.17, 0.18), vec3(0.95, 0.75, 0.15), min(ring, 1.0));
            float sMark = step(abs(abs(pc.y) - 3.0), 0.5) * step(abs(pc.x), 3.0) + step(abs(pc.y), 0.5) * step(abs(pc.x), 3.0)
                        + step(abs(pc.x - 3.0 * sign(pc.y)), 0.5) * step(abs(pc.y), 3.0) * step(0.0, pc.y * sign(pc.y));
            base = mix(base, vec3(0.9), min(sMark, 1.0) * step(r, 6.0));
            emit = vec3(0.3, 0.9, 0.5) * step(abs(r - 12.6), 0.15) * step(0.5, fract(atan(pc.y, pc.x) * 3.0));
        }
    } else if (pattern == 18) {
        vec2 p = oPos.xz;
        float n = noise(p * 0.3) * 0.5 + noise(p * 2.5) * 0.3 + hash(floor(p * 6.0)) * 0.2;
        base = vec3(0.17, 0.17, 0.18) * (0.75 + n * 0.5);
        float wet = smoothstep(0.5, 0.75, noise(p * 0.1 + 7.0));
        float scorch = smoothstep(0.7, 0.9, noise(p * 0.05 + 2.0));
        base *= 1.0 - scorch * 0.6;
        refl = 0.05 + 0.4 * wet; ks = 0.2 + 0.6 * wet; shin = mix(30.0, 300.0, wet);
    } else if (pattern == 19) {
        vec2 p = side ? vec2(u, y) : oPos.xz;
        vec2 g = fract(p / 1.5);
        base = objColor * (0.85 + hash(floor(p / 1.5)) * 0.15) * (1.0 - 0.35 * step(min(g.x, g.y), 0.04));
        if (side) base = vec3(0.55, 0.54, 0.52);
    } else if (pattern == 21) {
        // 길 표시: 닳은 페인트
        float wear = smoothstep(0.35, 0.75, noise(oPos.xz * 1.7) * 0.7 + noise(oPos.xz * 9.0) * 0.3);
        base = mix(objColor, vec3(0.17), wear * 0.55);
        ks = 0.25; shin = 24.0;
    } else if (pattern == 23) {
        // 지붕 정원: 덩어리진 잎 (밝은 잎끝·어두운 속), 위는 해를 받아 연두
        vec3 lp = oPos * 1.4;
        float n = noise(lp.xz + lp.y * 0.7) * 0.6 + noise(lp.xy * 2.3 + lp.z) * 0.4;
        float fine = noise(oPos.xz * 6.0 + oPos.y * 3.0) * 0.5 + noise(oPos.zy * 7.0 + oPos.x * 2.0) * 0.5;
        float leaf = mix(n * 0.7 + fine * 0.3, 0.5, aaFade(0.4, 0.4));
        // 잎 덩어리마다 법선을 흔들어 각진 기둥이 아니라 뭉게뭉게한 수관으로 보이게
        vec3 jit = vec3(noise(lp.xz * 1.3 + 3.1), noise(lp.zy * 1.3 + 7.7), noise(lp.xy * 1.3 + 1.9)) - 0.5;
        N = normalize(N + jit * 1.6 * (1.0 - aaFade(0.8, 0.8)) + normalize(roomUp) * 0.35);
        base = mix(vec3(0.025, 0.06, 0.02), vec3(0.20, 0.33, 0.09), smoothstep(0.25, 0.75, leaf));
        ks = 0.12; shin = 18.0;
    } else if (pattern == 24) {
        // 벽 돌출 (석조 기둥·돌림띠, 띠 창 콘크리트 띠): 건물 색 그대로, 조금 밝은 돌결
        base = bldColor(sd) * 1.06 * (0.9 + noise(vec2(u, y) * 0.5) * 0.2);
        if (!side) base *= 0.75;
        else {
            base *= mix(0.72, 1.0, smoothstep(0.0, 14.0, y));
            base *= 1.0 - 0.18 * smoothstep(0.5, 0.9, noise(vec2(u * 0.9, y * 0.03 + sd)));
        }
        ks = 0.08; shin = 16.0;
    } else if (pattern == 25) {
        // 유리 탑 세로 금속 핀
        base = objColor * (0.9 + 0.15 * noise(vec2(u * 3.0, y * 0.05)));
        metal = 0.9; shin = 120.0;
    } else if (pattern == 20) {
        // 고가 상판: 옆은 녹색 칠 강판 (4m 판 이음·리벳 줄·녹물), 위는 아스팔트, 밑은 격자 리브
        if (side) {
            base = vec3(0.24, 0.29, 0.27) * (0.85 + 0.25 * noise(vec2(u, y) * 0.7));
            float fa = 1.0 - aaFade(0.4, 0.4);
            base *= 1.0 - 0.3 * step(fract(u / 4.0), 0.02) * fa;
            base *= 1.0 - 0.25 * step(0.5, fract(u / 0.35)) * step(abs(fract(y / 0.9 + 0.5) - 0.5), 0.05) * fa;
            base = mix(base, vec3(0.30, 0.17, 0.10), smoothstep(0.6, 0.9, noise(vec2(u * 1.5, y * 0.4))) * 0.5);
            ks = 0.35; shin = 40.0;
        } else if (on.y > 0.0) {
            vec2 p = oPos.xz;
            base = vec3(0.17, 0.17, 0.18) * (0.75 + noise(p * 0.3) * 0.4 + hash(floor(p * 6.0)) * 0.15);
        } else {
            vec2 g = abs(fract(oPos.xz / 1.5) - 0.5);
            base = vec3(0.12, 0.14, 0.13) * (1.0 - 0.45 * step(0.42, max(g.x, g.y)) * (1.0 - aaFade(1.5, 1.5)));
        }
    } else if (pattern == 26) {
        // 고가 철골 (거더·가로보·기둥): 칠한 강철, 리벳 줄, 녹물 자국, 아래는 매연 때
        base = objColor * (0.85 + 0.2 * noise(vec2(u, y) * 0.8));
        if (side) {
            float fa = 1.0 - aaFade(0.4, 0.4);
            base *= 1.0 - 0.3 * step(0.5, fract(u / 0.3)) * step(abs(fract(y / 1.2) - 0.5), 0.04) * fa;
            base = mix(base, vec3(0.30, 0.17, 0.10), smoothstep(0.6, 0.9, noise(vec2(u * 2.0, y * 0.3))) * 0.5);
            base *= mix(0.7, 1.0, smoothstep(0.0, 2.0, y));
        }
        ks = 0.35; shin = 40.0;
    }

    // 흐린 낮 해 + 그림자, 방 위쪽 기준 하늘·땅 반구빛
    vec3 Ld = normalize(sunDir);
    float NdotL = max(dot(N, Ld), 0.0);
    float sh = NdotL > 0.0 ? r18Shadow(N, Ld) * smoothstep(0.03, 0.2, NdotL) : 0.0;   // 해와 거의 나란한 벽의 그림자 여드름
    float hup = dot(N, normalize(roomUp)) * 0.5 + 0.5;
    vec3 amb = mix(vec3(0.10, 0.095, 0.09), vec3(0.17, 0.21, 0.27), hup);      // 그늘은 하늘빛으로 푸르게
    amb += vec3(0.07, 0.05, 0.03) * (1.0 - hup) * 2.0;                       // 해 든 길에서 튀어 오른 따뜻한 빛
    // GGX (Cook-Torrance) PBR. 패턴마다 정한 shin → 거칠기 a = sqrt(2/(shin+2)) (블린-퐁 지수와 같은 퍼짐),
    // 비금속 F0 는 4% 에 코팅 유리(refl)만큼 더한다 (반사 코팅 커튼월 유리는 30~40%). 금속은 바탕색이 F0
    float a = clamp(sqrt(2.0 / (shin + 2.0)), 0.03, 1.0);
    float rough = sqrt(a);                                  // 지각 거칠기 (환경 반사 흐림·근사용)
    vec3 F0 = mix(vec3(0.04 * clamp(ks * 2.0, 0.3, 1.0) + 0.4 * refl), base, metal);
    float NdotV = max(dot(N, V), 1e-3);
    vec3 R = reflect(-V, N);
    if (refl > 0.2 && side) {      // 유리판마다 조금씩 기울어 반사가 어긋난다
        vec2 pc = floor(vec2(u / 1.5, y / 3.9));
        R = normalize(R + (vec3(hash(pc), hash(pc + 5.3), hash(pc + 9.1)) - 0.5) * 0.06 * (1.0 - aaFade(1.5, 3.9)));
    }
    // 해: D(GGX) · Vis(스미스 높이 상관 근사) · F(슐릭). 에너지 보존: 반사된 만큼 난반사를 줄이고, 금속은 난반사 없음
    vec3 Hh = normalize(Ld + V);
    float NdotH = max(dot(N, Hh), 0.0), VdotH = max(dot(V, Hh), 0.0);
    float a2 = a * a, dd = NdotH * NdotH * (a2 - 1.0) + 1.0;
    float D = a2 / (3.14159 * dd * dd);
    float Vis = 0.5 / max(NdotL * (NdotV * (1.0 - a) + a) + NdotV * (NdotL * (1.0 - a) + a), 1e-4);
    vec3 Fs = F0 + (1.0 - F0) * pow(1.0 - VdotH, 5.0);
    vec3 kd = (1.0 - Fs) * (1.0 - metal);
    vec3 col = (kd * base * NdotL + min(D * Vis, 60.0) * Fs * NdotL) * SUN_C * (0.08 + 0.92 * sh);
    // 주변광: 난반사는 반구빛, 반사는 하늘(거칠수록 법선 쪽으로 기울여 흐린 하늘) × 분할합 근사 (Karis 모바일 EnvBRDF)
    vec4 rr = rough * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
    float a004 = min(rr.x * rr.x, exp2(-9.28 * NdotV)) * rr.x + rr.y;
    vec2 AB = vec2(-1.04, 1.04) * a004 + rr.zw;
    vec3 envF = F0 * AB.x + AB.y;
    // 거친 면은 하늘 무늬 대신 고른 빛. 반사 방향은 꺾지 않는다: 스치는 각도의 지붕·길은 맞은편 스카이라인 실루엣을 비춘다
    vec3 env = mix(envAt(R, rough), amb * 2.0, rough * 0.7);
    float specOcc = mix(1.0, 0.45, rough);                   // 거칠수록 넓은 반사 원뿔이 둘레 건물에 가린다 (반사 가림 근사)
    col += base * amb * (1.0 - envF) * (1.0 - metal) + env * envF * specOcc;
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        vec3 Lp = lv / d;
        float fall = 1.0 - d / lightRange[i];
        col += base * max(dot(N, Lp), 0.0) * lightCol[i] * fall * fall * 1.5;
    }
    col += emit + objColor * emissive;
    // 색 보정은 후처리(room_18_post.glsl)에서 톤 매핑 뒤에 한다: 여기 HDR 은 선형 빛 그대로
    float fog = 1.0 - exp(-FOG_D * length(viewPos - wPos));
    col = mix(col, FOG_C, fog);
    // shortcut: 드물게 한 픽셀이 NaN 이 되면 블룸 흐림이 검은 네모로 키운다 (항공 시점에서 봄). 원인은 못 찾았다, 다시 나오면 추적
    if (any(isnan(col))) col = FOG_C;
    outColor = vec4(col, alpha);
    // SSR 무게(하늘 반사 세기, 거친 면은 0)를 노멀 길이에 싣는다: 길이 = 1 - 0.5*무게. 다른 셰이더·방은 노멀을 정규화해 읽어 영향이 없다.
    // 후처리(room_18_post.glsl)가 같은 하늘 반사를 빼고 화면 공간 반사로 바꾼다
    float ssrW = dot(envF, vec3(0.2126, 0.7152, 0.0722)) * specOcc * (1.0 - smoothstep(0.3, 0.55, rough));
    outNormal = vec4(normalize(vNormalView) * (1.0 - 0.5 * clamp(ssrW, 0.0, 1.0)) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
