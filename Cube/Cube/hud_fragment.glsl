#version 330 core
in vec4 outColor;
in vec2 uv;
uniform sampler2D atlas;    // 아이콘 (흰색 + 알파)
uniform float holo;         // 1 = 게임 HUD: 홀로그램 (가로 주사선, 청록 기운, 아주 약한 깜빡임)
uniform float time;
uniform float uiScale;      // 화면 높이 / 720
out vec4 FragColor;
void main()
{
    vec4 c = uv.x < 0.0 ? outColor : outColor * texture(atlas, uv);
    float scan = 0.78 + 0.22 * sin(gl_FragCoord.y * 3.14159 / max(1.0, 1.5 * uiScale));
    float flick = 0.96 + 0.04 * sin(time * 53.0) * sin(time * 7.3);
    // 아래로 천천히 흐르는 밝은 띠
    float band = 1.0 + 0.18 * smoothstep(0.92, 1.0, sin(gl_FragCoord.y * 0.012 / uiScale + time * 1.6));
    c.rgb = mix(c.rgb, c.rgb * vec3(0.82, 0.97, 1.0) + vec3(0.0, 0.02, 0.04), holo);
    c.a *= mix(1.0, scan * flick * band, holo);
    FragColor = c;
}
