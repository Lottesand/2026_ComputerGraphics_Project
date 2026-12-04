#version 330 core
// 포털 막. 열림: 가운데에 건너편 방 그림(썸네일)이 비치고 둘레는 면 색 소용돌이가 돈다. 잠김: 멈춘 어두운 결계(육각 격자)
// 섞기는 미리 곱한 알파 (GL_ONE, GL_ONE_MINUS_SRC_ALPHA): rgb 는 더해지는 빛, a 는 뒤를 가리는 정도
in vec2 lp;
layout (location = 0) out vec4 outColor;
uniform vec3 color;     // 테두리와 같은 큐브 면 색
uniform float open;     // 0 잠김, 1 열림
uniform float flash;    // 열리는 순간 1 → 0
uniform float time;
uniform sampler2DArray thumbs;
uniform float layer;    // 건너편 칸 번호 (썸네일이 없으면 -1)

void main()
{
    float r = length(lp), a = atan(lp.y, lp.x);
    if (r > 1.0) discard;
    float edge = smoothstep(1.0, 0.9, r);

    // 건너편 방 그림: 가장자리로 갈수록 소용돌이 쪽으로 비틀린다. 보는 쪽에서 오른쪽이 -x 라 좌우를 뒤집는다
    float twist = (0.6 + 0.15 * sin(time * 1.3)) * r * r;
    vec2 tw = mat2(cos(twist), sin(twist), -sin(twist), cos(twist)) * lp;
    vec3 thumb = layer >= 0.0 ? texture(thumbs, vec3(0.5 - 0.5 * tw.x, 0.5 - 0.5 * tw.y, layer)).rgb : vec3(0.0);
    thumb = pow(thumb, vec3(2.2));      // 찍은 화면색(감마 뒤) → 장면 버퍼의 선형 값. 안 바꾸면 감마가 두 번 걸려 허옇게 뜬다
    float hasThumb = layer >= 0.0 ? 1.0 : 0.0;

    // 열림: 로그 나선 두 겹이 반대로 돈다. 썸네일이 있으면 가운데는 그림, 둘레만 소용돌이
    float s1 = sin(a * 3.0 + log(r + 0.02) * 6.0 - time * 4.0);
    float s2 = sin(a * 5.0 - log(r + 0.02) * 9.0 + time * 2.5);
    float swirl = 0.5 + 0.35 * s1 + 0.15 * s2;
    float core = exp(-r * r * 5.0);
    vec3 swirlCol = color * (0.1 + 0.8 * swirl * swirl) + vec3(1.0) * core * 0.45;
    float rim = mix(1.0, smoothstep(0.55, 0.95, r), hasThumb);
    vec3 openCol = mix(thumb * 0.95, swirlCol, rim);
    vec4 o = vec4(openCol * edge, mix(0.95, 0.55, rim) * edge);    // 그림은 뒤를 거의 가리고, 소용돌이는 반만

    // 잠김: 육각 격자 결계, 멈춰 있고 아주 느리게 숨쉰다. 뒤로 건너편 방이 어둡게 비친다
    vec2 q = lp * 6.0;
    q.x *= 1.1547;
    q.y += mod(floor(q.x), 2.0) * 0.5;
    vec2 f = abs(fract(q) - 0.5);
    float cell = max(f.x * 1.5 + f.y, f.y * 2.0);
    float line = smoothstep(0.9, 0.98, cell);
    float breathe = 0.75 + 0.25 * sin(time * 1.2);
    vec3 lockCol = color * (0.08 + 0.5 * line * breathe) + vec3(0.6, 0.05, 0.05) * 0.15 * smoothstep(0.6, 1.0, r)
                 + vec3(dot(thumb, vec3(0.3, 0.59, 0.11))) * 0.18 * (1.0 - line);
    vec4 l = vec4(lockCol * edge, 0.78 * edge);

    vec4 c = mix(l, o, open);
    c.rgb += vec3(1.0) * flash * 4.0 * edge;
    outColor = c;
}
