#version 330 core
#include "composite_lib.glsl"
#include "rooms/room_18_sky.glsl"
// 18번 방 후처리 (스파이더맨 같은 도시 화면). 모든 계산을 선형 HDR 에서 한 줄로 한다:
// 화면 공간 AO (가까운 틈 + 건물 사이 큰 그늘) → 화면 공간 반사(SSR) → 깊이 연무 → 블룸 → 노출 → ACES(RRT+ODT 피팅) → 색 보정 → 감마. 그다음 TAA 리졸브(room_18_taa.glsl)

const float R18_EXPOSURE = 2.0;    // 노출 (장면 HDR 에 곱한다)
const float R18_BLOOM = 0.30;
const vec3 R18_HAZE = vec3(0.60, 0.68, 0.80);   // 먼 연무 (room_18.frag FOG_C 보다 조금 밝은 하늘빛)

// ACES 피팅 (Stephen Hill): sRGB → ACES AP1 → RRT+ODT 근사 → sRGB. 밝은 색이 하얗게 빠지는 모양이 원래 ACES 에 가깝다
vec3 acesFitted(vec3 c)
{
    const mat3 IN = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
    const mat3 OUT = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
    c = IN * c;
    c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
    return clamp(OUT * c, 0.0, 1.0);
}

// 픽셀마다 고르게 흩어진 잡음 (Jimenez IGN): 무작위 해시보다 AO 얼룩이 곱다
uniform float noiseFrame;   // 0~63, 프레임마다 바뀐다 (TAA 가 잡음을 평균)
float ign(vec2 px) { px += 5.588238 * noiseFrame; return fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715)))); }

// 반경 rad(m) 안에서 법선 쪽 반구를 가리는 정도 (0 = 안 가림). 샘플 n 개, 나선
float r18Occ(vec2 p, vec3 P, vec3 N, float rad, float n0)
{
    float rpx = clamp(rad * projY * 0.5 / max(-P.z, 0.1) / texel.y, 2.0, 96.0);
    float occ = 0.0;
    for (int i = 0; i < 8; ++i) {
        float t = (float(i) + n0) / 8.0;
        float a = (float(i) + n0) * 2.39996 * 3.0;
        vec2 q = p + vec2(cos(a), sin(a)) * rpx * t * t * texel;    // 가까운 곳을 더 촘촘히
        vec4 s = texture(normalTex, q);
        if (s.a > 0.99) continue;
        vec3 v = owViewPos(q, s.a) - P;
        float L = length(v);
        occ += max(dot(N, v / max(L, 1e-4)) - 0.1, 0.0) * (1.0 - smoothstep(rad, rad * 2.0, L));
    }
    return occ / 8.0;
}

float r18AO(vec2 p)
{
    vec4 c = texture(normalTex, p);
    if (c.a > 0.99) return 1.0;
    vec3 P = owViewPos(p, c.a);
    vec3 N = normalize(c.rgb * 2.0 - 1.0);
    float n0 = ign(p / texel);
    float near = r18Occ(p, P, N, 1.2, n0);
    float far = r18Occ(p, P, N, 9.0, fract(n0 + 0.5));
    return clamp(1.0 - near * 1.3 - far * 0.9, 0.15, 1.0);
}

uniform mat3 viewToWorld;   // 뷰 → 월드 회전 (장면과 같은 하늘 반사를 다시 계산)
uniform vec3 roomUpW;       // 방 위쪽 (월드)
uniform mat4 viewToRoom;    // 뷰 공간 → 방 좌표 (프로브 반사를 장면과 같은 자리에서 읽는다)

vec2 viewToUV(vec3 P) { return vec2(P.x * projY / aspect, P.y * projY) / -P.z * 0.5 + 0.5; }

// 화면 공간 반사: 장면이 노멀 길이에 실어 보낸 무게 w 만큼, 장면이 더한 가짜 하늘 반사를 빼고 실제 화면에서 찾은 반사로 바꾼다.
// 뷰 공간에서 반사 방향으로 점점 길어지는 걸음(40번, 약 300m)으로 걷다가 깊이 버퍼 뒤로 들어가면 이분 탐색으로 맞춘다.
// 못 찾거나(화면 밖·하늘) 화면 끝에 가까우면 하늘 반사를 그대로 둔다
vec3 r18SSR(vec2 p, vec4 nd)
{
    vec3 P = owViewPos(p, nd.a);
    vec3 N = normalize(nd.rgb * 2.0 - 1.0);
    vec3 R = reflect(normalize(P), N);
    float stepL = 0.25 + 0.01 * -P.z;                       // 먼 곳은 큰 걸음 (픽셀 하나가 덮는 길이에 맞춘다)
    float t = stepL * ign(p / texel + 17.0), prevT = 0.0;    // 걸음 시작을 픽셀마다 흩어 띠 무늬 대신 잡음 (TAA 가 지운다)
    vec3 O = P + N * (0.05 + 0.002 * -P.z);                 // 자기 면에 바로 맞지 않게 조금 띄운다
    bool hit = false;
    vec2 q = p;
    for (int i = 0; i < 40; ++i) {
        t += stepL;
        stepL *= 1.12;
        vec3 X = O + R * t;
        if (X.z > -0.1) break;                              // 카메라 뒤로
        q = viewToUV(X);
        if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) break;
        vec4 h = texture(normalTex, q);
        float dz = -X.z - h.a * farPlane;                   // + 면 뒤
        // 맞은 면이 광선 쪽을 봐야 한다 (가는 핀 뒤로 스쳐 들어간 것·뒷면은 버린다). 1.5m 안은 1인칭 무기라 뺀다
        if (h.a < 0.99 && dz > 0.0 && dz < max(stepL * 3.0, 2.0) && h.a * farPlane > 1.5 && dot(h.rgb * 2.0 - 1.0, R) < 0.1) {
            float lo = prevT, hi = t;
            for (int k = 0; k < 6; ++k) {
                float m = (lo + hi) * 0.5;
                vec3 Y = O + R * m;
                vec2 qm = viewToUV(Y);
                if (-Y.z > texture(normalTex, qm).a * farPlane) hi = m; else lo = m;
            }
            q = viewToUV(O + R * hi);
            hit = true;
            break;
        }
        prevT = t;
    }
    if (!hit) return vec3(0.0);
    vec2 e = smoothstep(0.0, 0.1, q) * smoothstep(1.0, 0.9, q);     // 화면 끝에서 부드럽게 하늘 반사로
    float conf = e.x * e.y * smoothstep(1.0, 0.7, R.z);               // 카메라 쪽으로 오는 반사는 화면에 없는 면을 볼 때가 많다
    // 장면이 더한 주변 반사 (프로브는 유리 거칠기쯤의 밉 1.5 로 근사)
    vec3 sky = probeOn == 1 ? r18EnvMix(textureLod(probeTex, probeDir((viewToRoom * vec4(P, 1.0)).xyz, mat3(viewToRoom) * R), 1.5).rgb, viewToWorld * R, roomUpW)
                            : skyGradUp(viewToWorld * R, roomUpW);
    return (texture(sceneTex, q).rgb - sky) * conf;
}

// 볼류메트릭 빛줄기·안개: 카메라 → 이 픽셀 면(하늘이면 180m)까지 그림자 맵을 따라 걸으며 해가 닿는 공기만 빛을 흩뿌린다.
// 건물 사이로 해가 새는 골목에 빛줄기가 서고, 그늘진 공기는 옅은 하늘빛 안개만 남는다. 걸음 시작을 픽셀마다 흩고 TAA 가 평균한다
uniform sampler2D shadowMap;     // 방 전체 그림자 맵 (깊이)
uniform mat4 viewToLight;        // 뷰 공간 → 해 그림자 클립
uniform vec3 sunView;            // 해 쪽 방향 (뷰 공간)
uniform vec3 sunCol;
const float R18_FOG_SIGMA = 0.002;   // 공기 산란 (1/m)

float sunVis(vec3 X)
{
    vec4 c = viewToLight * vec4(X, 1.0);
    vec3 p = c.xyz / c.w * 0.5 + 0.5;
    if (p.z > 1.0 || any(lessThan(p.xy, vec2(0.0))) || any(greaterThan(p.xy, vec2(1.0)))) return 1.0;
    return p.z - 0.0005 > texture(shadowMap, p.xy).r ? 0.0 : 1.0;
}

// rgb = 더할 빛, a = 원래 색이 남는 비율
vec4 r18Volume(vec2 p, float d01)
{
    vec3 P = owViewPos(p, min(d01, 0.999));
    float L = min(length(P), 180.0);
    vec3 V = normalize(P);
    const int N = 24;
    float dt = L / float(N), t = dt * ign(p / texel + 41.0), lit = 0.0;
    for (int i = 0; i < N; ++i) {
        lit += sunVis(V * t) * exp(-R18_FOG_SIGMA * t);
        t += dt;
    }
    float mu = dot(V, sunView), g = 0.6;
    float hg = (1.0 - g * g) / (12.566 * pow(1.0 + g * g - 2.0 * g * mu, 1.5));    // 해 쪽을 볼 때 밝다 (헨예이-그린스타인)
    float phase = hg + 0.04;
    float T = exp(-R18_FOG_SIGMA * L);
    vec3 inS = sunCol * phase * lit * dt * R18_FOG_SIGMA * 4.0 + R18_HAZE * 0.12 * (1.0 - T);
    return vec4(inS, T);
}

vec3 tonemap(vec3 hdr) { return acesFitted(hdr * R18_EXPOSURE); }

void main()
{
    vec3 col = texture(sceneTex, uv).rgb;   // 계단은 TAA(room_18_taa.glsl)가 지운다 (FXAA 와 겹치면 흐려진다)
    float d01 = texture(normalTex, uv).a;
    if (fade < 0.99) {
        col *= r18AO(uv);
        vec4 nd = texture(normalTex, uv);
        float w = clamp((1.0 - length(nd.rgb * 2.0 - 1.0)) * 2.0, 0.0, 1.0);   // 장면이 노멀 길이에 실은 반사 무게
        if (w > 0.02 && d01 < 0.99) col = max(col + w * r18SSR(uv, nd), 0.0);
        // 깊이 연무: 멀수록 하늘빛으로 대비가 빠진다 (하늘 제외). 장면 안개는 아주 옅어서 여기서 더한다
        if (d01 < 0.99) col = mix(col, R18_HAZE, smoothstep(0.2, 0.9, d01) * 0.3);
        vec4 vol = r18Volume(uv, d01);
        col = col * (d01 < 0.99 ? vol.a : 1.0) + vol.rgb;
    }
    col += texture(bloomTex, uv).rgb * R18_BLOOM;
    col = tonemap(col);

    if (fade < 0.99) {
        // 선명하게: 1픽셀 언샤프 (창틀·처마). 이웃은 블룸·AO 없이 톤만 맞춘 근사
        vec3 n1 = (tonemap(texture(sceneTex, uv + vec2(texel.x, 0.0)).rgb) + tonemap(texture(sceneTex, uv - vec2(texel.x, 0.0)).rgb) +
                   tonemap(texture(sceneTex, uv + vec2(0.0, texel.y)).rgb) + tonemap(texture(sceneTex, uv - vec2(0.0, texel.y)).rgb)) * 0.25;
        col = clamp(col + (tonemap(texture(sceneTex, uv).rgb) - n1) * 0.35, 0.0, 1.0);
        // 틸 오렌지: 그늘은 청록, 밝은 곳은 따뜻하게. 채도 조금
        float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
        col *= mix(vec3(0.92, 1.0, 1.06), vec3(1.05, 1.0, 0.92), smoothstep(0.1, 0.8, l));
        col = clamp(mix(vec3(l), col, 1.55), 0.0, 1.0);
        col = mix(col, col * col * (3.0 - 2.0 * col), 0.6);       // 대비 S 곡선 (ACES 피팅은 채도·대비가 얌전하다)
        // 비네트 + 고운 필름 입자
        vec2 vq = (uv - 0.5) * vec2(aspect, 1.0);
        col *= 1.0 - 0.22 * smoothstep(0.4, 1.1, length(vq));
        col += (hash(uv * 977.0 + fract(time) * 31.0) - 0.5) * 0.012;
    }
    float vf = smoothstep(0.95, 0.35, length(uv - 0.5));
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - vf) * 0.9);
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(clamp(col, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
