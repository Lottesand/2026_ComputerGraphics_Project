#version 330 core
#include "composite_lib.glsl"
// 11번 방 충칭 밤 후처리: 해방비 번화가 야경 사진 느낌
//   네온이 넓게 번지는 두 겹 블룸(가까운 블룸 + 넓은 후광), 먼 곳일수록 네온 빛이 연무에 퍼짐,
//   하늘은 깊은 검정, 채도 높은 자홍·주황, 그늘은 푸르게·밝은 곳은 따뜻하게, 비네트, 옅은 색수차·입자

// 넓은 후광: 이미 흐린 bloomTex 를 황금각 나선 20점으로 넓게 한 번 더 모은다 (반경 화면 높이의 7%)
vec3 wideGlow(vec2 p)
{
    vec3 s = vec3(0.0);
    float wsum = 0.0;
    for (int i = 0; i < 20; ++i) {
        float a = float(i) * 2.39996, t = (float(i) + 0.5) / 20.0;
        float r = sqrt(t) * 0.07;
        float w = 1.0 - t * 0.6;
        s += texture(bloomTex, p + vec2(cos(a) / aspect, sin(a)) * r).rgb * w;
        wsum += w;
    }
    return s / wsum;
}

void main()
{
    vec2 dir = uv - 0.5;
    float ca = 0.0012 + focus * 0.004 + hurt * 0.008;
    vec3 col;
    col.r = texture(sceneTex, uv + dir * ca).r;
    col.g = texture(sceneTex, uv).g;
    col.b = texture(sceneTex, uv - dir * ca).b;
    float d = texture(normalTex, uv).a;                 // 선형 깊이 / farPlane (하늘 0.998)

    vec3 bloom = texture(bloomTex, uv).rgb, wide = wideGlow(uv);
    if (d > 0.99) col *= 0.4;                          // 하늘은 더 깊게 (사진의 검은 밤하늘)
    col += bloom * 0.75 + wide * 0.45;
    col += wide * 0.35 * smoothstep(0.04, 0.45, d);     // 먼 곳: 연무에 퍼진 네온 빛

    col = aces(col * 0.78);
    col = pow(col, vec3(1.18));                          // 검정을 조금 더 눌러 대비
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, 1.45);                       // 채도
    col *= mix(vec3(0.88, 0.94, 1.14), vec3(1.07, 0.98, 0.96), smoothstep(0.08, 0.7, l));
    col = clamp(col, 0.0, 1.0);

    col = mix(col, vec3(l) * vec3(0.82, 0.95, 1.12), focus * 0.6);     // 불릿타임
    float v = smoothstep(0.9, 0.25, length(dir));
    col *= mix(1.0, v, 0.42 + focus * 0.45);
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - v) * 0.9);
    col += (hash(uv * 900.0 + time) - 0.5) * 0.012;
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
