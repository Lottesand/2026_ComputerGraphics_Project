#version 330 core
#include "composite_lib.glsl"
// 18번 방 후처리 (스파이더맨 같은 도시 화면). 모든 계산을 선형 HDR 에서 한 줄로 한다:
// FXAA → 화면 공간 AO (가까운 틈 + 건물 사이 큰 그늘) → 깊이 연무 → 블룸 → 노출 → ACES(RRT+ODT 피팅) → 색 보정 → 감마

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
float ign(vec2 px) { return fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715)))); }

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

vec3 tonemap(vec3 hdr) { return acesFitted(hdr * R18_EXPOSURE); }

void main()
{
    vec3 col = owFxaa();
    float d01 = texture(normalTex, uv).a;
    if (fade < 0.99) {
        col *= r18AO(uv);
        // 깊이 연무: 멀수록 하늘빛으로 대비가 빠진다 (하늘 제외). 장면 안개는 아주 옅어서 여기서 더한다
        if (d01 < 0.99) col = mix(col, R18_HAZE, smoothstep(0.2, 0.9, d01) * 0.3);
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
