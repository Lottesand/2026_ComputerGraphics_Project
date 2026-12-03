#version 330 core
#include "composite_lib.glsl"
// 18번 방 후처리: 기본 OW 합성 위에 영화 색감 (스파이더맨 항공샷처럼 선명·진한 대비·깊이 연무·틸 오렌지)
// compositeMain 결과(감마 적용 뒤 화면색)에 덧칠한다

vec3 screenAt(vec2 p) { return pow(owTone(texture(sceneTex, p).rgb), vec3(1.0 / 2.2)); }   // 이웃 화면색 (블룸·AO 없이 근사)

void main()
{
    compositeMain();
    vec3 col = FragColor.rgb;
    if (fade < 0.99) {
        vec3 c0 = screenAt(uv);
        // 언샤프 마스크 두 겹: 1픽셀(창틀·처마) + 5픽셀(면 사이 명암, "clarity")
        vec3 n1 = (screenAt(uv + vec2(texel.x, 0.0)) + screenAt(uv - vec2(texel.x, 0.0)) +
                   screenAt(uv + vec2(0.0, texel.y)) + screenAt(uv - vec2(0.0, texel.y))) * 0.25;
        vec2 t5 = texel * 5.0;
        vec3 n5 = (screenAt(uv + vec2(t5.x, t5.y)) + screenAt(uv - vec2(t5.x, t5.y)) +
                   screenAt(uv + vec2(t5.x, -t5.y)) + screenAt(uv - vec2(t5.x, -t5.y))) * 0.25;
        col = clamp(col + (c0 - n1) * 0.4 + (c0 - n5) * 0.3, 0.0, 1.0);
        // AO 를 한 번 더 (기본 합성에서 이미 한 번): 건물 틈·모서리를 깊게
        col *= mix(1.0, owAO(uv), 0.6);
        // 깊이 연무: 멀수록 푸른 회색으로 대비가 빠진다 (하늘 제외)
        float d01 = texture(normalTex, uv).a;
        if (d01 < 0.99) col = mix(col, vec3(0.60, 0.68, 0.78), smoothstep(0.08, 0.9, d01) * 0.35);
        // 틸 오렌지: 어두운 곳은 청록, 밝은 곳은 주황. 대비 S 곡선
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col *= mix(vec3(0.88, 1.0, 1.06), vec3(1.07, 1.0, 0.88), smoothstep(0.15, 0.85, l));
        col = clamp(col, 0.0, 1.0);
        col = mix(col, col * col * (3.0 - 2.0 * col), 0.5);
        col = mix(vec3(dot(col, vec3(0.299, 0.587, 0.114))), col, 1.08);   // 채도 조금
        // 비네트 + 고운 필름 입자
        vec2 vq = (uv - 0.5) * vec2(aspect, 1.0);
        col *= 1.0 - 0.28 * smoothstep(0.35, 1.05, length(vq));
        col += (hash(uv * 977.0 + fract(time) * 31.0) - 0.5) * 0.02;
    }
    FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
