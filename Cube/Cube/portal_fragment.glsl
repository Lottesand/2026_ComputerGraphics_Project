#version 330 core
// 포털 막. 열림: 면 색 소용돌이가 돌며 가운데가 하얗게 빛난다. 잠김: 멈춘 어두운 결계(육각 격자)
// 섞기는 미리 곱한 알파 (GL_ONE, GL_ONE_MINUS_SRC_ALPHA): rgb 는 더해지는 빛, a 는 뒤를 어둡게 가리는 정도
in vec2 lp;
layout (location = 0) out vec4 outColor;
uniform vec3 color;     // 테두리와 같은 큐브 면 색
uniform float open;     // 0 잠김, 1 열림
uniform float flash;    // 열리는 순간 1 → 0
uniform float time;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main()
{
    float r = length(lp), a = atan(lp.y, lp.x);
    if (r > 1.0) discard;
    float edge = smoothstep(1.0, 0.9, r);

    // 열림: 로그 나선 두 겹이 반대로 돈다
    float s1 = sin(a * 3.0 + log(r + 0.02) * 6.0 - time * 4.0);
    float s2 = sin(a * 5.0 - log(r + 0.02) * 9.0 + time * 2.5);
    float swirl = 0.5 + 0.35 * s1 + 0.15 * s2;
    float core = exp(-r * r * 5.0);
    vec3 openCol = color * (0.1 + 0.8 * swirl * swirl) + vec3(1.0) * core * 0.45;
    vec4 o = vec4(openCol * edge, 0.55 * edge);     // 뒤를 반쯤 가려야 밝은 배경에서도 소용돌이가 보인다

    // 잠김: 육각 격자 결계, 멈춰 있고 아주 느리게 숨쉰다
    vec2 q = lp * 6.0;
    q.x *= 1.1547;
    q.y += mod(floor(q.x), 2.0) * 0.5;
    vec2 f = abs(fract(q) - 0.5);
    float cell = max(f.x * 1.5 + f.y, f.y * 2.0);
    float line = smoothstep(0.9, 0.98, cell);
    float breathe = 0.75 + 0.25 * sin(time * 1.2);
    vec3 lockCol = color * (0.08 + 0.5 * line * breathe) + vec3(0.6, 0.05, 0.05) * 0.15 * smoothstep(0.6, 1.0, r);
    vec4 l = vec4(lockCol * edge, 0.72 * edge);

    vec4 c = mix(l, o, open);
    c.rgb += vec3(1.0) * flash * 4.0 * edge;
    outColor = c;
}
