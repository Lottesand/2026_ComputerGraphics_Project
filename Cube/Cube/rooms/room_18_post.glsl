#version 330 core
#include "composite_lib.glsl"
// 18번 방 후처리: 기본 OW 합성 위에 영화 색감 (스파이더맨 항공샷처럼 선명·진한 대비·틸 오렌지)
// compositeMain 결과(감마 적용 뒤 화면색)에 덧칠한다

vec3 screenAt(vec2 p) { return pow(owTone(texture(sceneTex, p).rgb), vec3(1.0 / 2.2)); }   // 이웃 화면색 (블룸·AO 없이 근사)

void main()
{
    compositeMain();
    vec3 col = FragColor.rgb;
    if (fade < 0.99) {
        // 언샤프 마스크: 잔결(창틀·처마·차선)을 세운다
        vec3 nb = (screenAt(uv + vec2(texel.x, 0.0)) + screenAt(uv - vec2(texel.x, 0.0)) +
                   screenAt(uv + vec2(0.0, texel.y)) + screenAt(uv - vec2(0.0, texel.y))) * 0.25;
        col = clamp(col + (screenAt(uv) - nb) * 0.6, 0.0, 1.0);
        // AO 를 한 번 더 (기본 합성에서 이미 한 번): 건물 틈·모서리를 깊게
        col *= mix(1.0, owAO(uv), 0.6);
        // 틸 오렌지: 어두운 곳은 청록, 밝은 곳은 주황. 대비 S 곡선
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col *= mix(vec3(0.90, 1.0, 1.06), vec3(1.06, 1.0, 0.90), smoothstep(0.2, 0.85, l));
        col = clamp(col, 0.0, 1.0);
        col = mix(col, col * col * (3.0 - 2.0 * col), 0.4);
    }
    FragColor = vec4(col, 1.0);
}
