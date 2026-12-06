#version 330 core
#include "composite_lib.glsl"
// 8번 방 후처리: 바스콘셀로스 도서관 사진 톤. 기본 합성 위에
//   1 약한 AO (서가 격자 사이 깊이)  2 깊이 안개 (먼 서가가 회녹색 공기 속으로)
//   3 그늘은 청록, 밝은 곳은 올리브·미색, 채도 살짝 낮춤  4 화면 위쪽이 조금 밝게 (천장 자연광)  5 비네트

void main()
{
    compositeMain();
    vec3 col = FragColor.rgb;
    if (fade < 0.99) {
        col *= mix(1.0, owAO(uv), 0.45);
        float d01 = texture(normalTex, uv).a;
        if (d01 < 0.99) col = mix(col, vec3(0.70, 0.75, 0.72), smoothstep(0.03, 0.6, d01) * 0.4);
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col *= mix(vec3(0.9, 1.0, 1.02), vec3(1.0, 1.02, 0.93), smoothstep(0.2, 0.8, l)) * 0.94;
        col = mix(vec3(l), col, 0.88);
        col = mix(col, col * col * (3.0 - 2.0 * col), 0.25);               // 부드러운 S 곡선
        col *= 0.95 + 0.1 * uv.y;
        vec2 vq = (uv - 0.5) * vec2(aspect, 1.0);
        col *= 1.0 - 0.22 * smoothstep(0.4, 1.1, length(vq));
    }
    FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
