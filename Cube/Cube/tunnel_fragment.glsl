#version 330 core
// 포털로 넘어온 직후 0.4초: 장면(HDR)을 화면 가운데 쪽으로 방사형으로 흐리고 가장자리를 포털 색으로 물들인다.
// 합성 전에 장면 텍스처를 바꿔 끼우므로 방 전용 후처리(RoomDef.post)도 모두 이 흐린 장면을 받는다
in vec2 uv;
layout (location = 0) out vec4 FragColor;
uniform sampler2D src;
uniform float amount;   // 1 → 0
uniform vec3 color;     // 지나온 포털의 테두리 색

void main()
{
    vec2 d = uv - 0.5;
    float k = amount * amount;
    vec3 s = vec3(0.0);
    for (int i = 0; i < 12; ++i)
        s += texture(src, 0.5 + d * (1.0 - k * 0.45 * float(i) / 11.0)).rgb;
    s /= 12.0;
    float ring = smoothstep(0.2, 0.75, length(d));
    FragColor = vec4(mix(s, color * 1.5, amount * ring), 1.0);
}
