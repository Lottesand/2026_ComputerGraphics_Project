#version 330 core
// 애니풍 포털 막 (원판 하나로 고리 바깥까지 그린다. 고리 반지름 = 1, 원판은 RIM 배 크기)
//   안쪽: 중심에서 멀수록 더 비튼 소용돌이 + 흐르는 노이즈를 색 5단계로 끊는다. 가운데에 건너편 방 그림
//   고리 바깥: 서로 다른 속도로 도는 얇은 호 3겹 + 제각각 출렁이는 뾰족한 불꽃 혀 30개
//   잠김: 호와 혀가 멈추고 어두워지며, 안쪽은 멈춘 육각 결계
// 합성(후처리) 뒤 화면에 바로 그리므로 색은 화면색(0~1) 그대로다. 방 후처리·블룸을 타지 않는다
// 섞기는 미리 곱한 알파 (GL_ONE, GL_ONE_MINUS_SRC_ALPHA): rgb 는 더해지는 빛, a 는 뒤를 가리는 정도
in vec2 lp;
in vec3 wPos;
in vec3 wNormal;
uniform sampler2D sceneDepth;   // hdrNormal: a = 선형 깊이 / farPlane (하늘 0.998)
uniform vec2 viewSize;
uniform float farPlane;
uniform vec3 eye;
uniform int ring;               // 1 고리(토러스), 0 막
layout (location = 0) out vec4 outColor;
uniform vec3 color;     // 테두리 고리와 같은 큐브 면 색
uniform float open;     // 0 잠김, 1 열림
uniform float flash;    // 열리는 순간 1 → 0
uniform float time;
uniform sampler2DArray thumbs;
uniform float layer;    // 건너편 칸 번호 (썸네일이 없으면 -1)
const float RIM = 1.45; // render.cpp PORTAL_FILM 과 같다
const float TAU = 6.2831853;

float hash1(float n) { return fract(sin(n * 127.1) * 43758.5453); }
float hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1, 0)), f.x), mix(hash2(i + vec2(0, 1)), hash2(i + vec2(1, 1)), f.x), f.y);
}

// 색 5단계: 어두운 면 색 → 면 색 → 밝은 면 색 → 흰빛
vec3 ramp(float v)
{
    float s = floor(clamp(v, 0.0, 0.999) * 5.0) / 4.0;
    vec3 c = mix(color * 0.15, color, smoothstep(0.0, 0.5, s));
    c = mix(c, mix(color, vec3(1.0), 0.3), smoothstep(0.5, 0.75, s));
    return mix(c, mix(color, vec3(1.0), 0.65), smoothstep(0.75, 1.0, s));
}

void main()
{
    // 장면이 더 가까이 있으면 가려진다 (16비트 깊이라 거리에 비례한 여유를 둔다)
    float my = 1.0 / gl_FragCoord.w;
    float sd = texture(sceneDepth, gl_FragCoord.xy / viewSize).a;
    if (sd < 0.997 && sd * farPlane < my - (0.15 + 0.004 * my)) discard;

    if (ring == 1) {
        // 굵은 빛 고리: 보는 쪽을 향한 면이 밝고 가운데 줄에 하이라이트
        vec3 N = normalize(wNormal), V = normalize(eye - wPos);
        float ndv = abs(dot(N, V));
        vec3 lit = color * (0.55 + 0.45 * ndv) + vec3(1.0) * pow(ndv, 24.0) * 0.55;
        vec3 col = mix(color * 0.35 * (0.6 + 0.4 * ndv), lit, open) + vec3(flash * 0.6);
        outColor = vec4(min(col, vec3(1.0)), 1.0);
        return;
    }

    vec2 q = lp * RIM;
    float r = length(q), a = atan(q.y, q.x);
    if (r > RIM) discard;
    float run = open;                       // 잠기면 멈춘다
    float t = time * run;

    vec4 c = vec4(0.0);
    if (r < 1.0) {
        float edge = smoothstep(1.0, 0.94, r);
        // 소용돌이: 멀수록 더 돌린 극좌표에 노이즈를 흘린다
        float tw = a + r * 4.5 - t * 2.2;
        vec2 pc = vec2(cos(tw), sin(tw)) * r;
        float n = vnoise(pc * 3.5 + vec2(0.0, -t * 1.5)) * 0.6 + vnoise(pc * 7.0 - vec2(t * 2.0, 0.0)) * 0.4;
        float arms = 0.5 + 0.5 * sin(tw * 3.0 + n * 3.0);
        float v = clamp(arms * 0.55 + n * 0.45 + (1.0 - r) * 0.35, 0.0, 1.0);
        vec3 swirlCol = ramp(v);

        // 건너편 방 그림: 가운데에 비틀려 비친다. 보는 쪽에서 오른쪽이 -x 라 좌우를 뒤집는다
        float twist = (0.6 + 0.15 * sin(time * 1.3)) * r * r;
        vec2 tq = mat2(cos(twist), sin(twist), -sin(twist), cos(twist)) * q;
        vec3 thumb = layer >= 0.0 ? texture(thumbs, vec3(0.5 - 0.5 * tq.x, 0.5 - 0.5 * tq.y, layer)).rgb : vec3(0.0);
        float showThumb = layer >= 0.0 ? 1.0 - smoothstep(0.35, 0.62, r) : 0.0;
        vec4 o = vec4(mix(swirlCol, thumb, showThumb) * edge, mix(0.6, 0.95, showThumb) * edge);

        // 잠김: 육각 격자 결계, 아주 느리게 숨쉰다. 뒤로 건너편 방이 어둡게 비친다
        vec2 h = q * 6.0;
        h.x *= 1.1547;
        h.y += mod(floor(h.x), 2.0) * 0.5;
        vec2 f = abs(fract(h) - 0.5);
        float line = smoothstep(0.9, 0.98, max(f.x * 1.5 + f.y, f.y * 2.0));
        float breathe = 0.75 + 0.25 * sin(time * 1.2);
        vec3 lockCol = color * (0.08 + 0.5 * line * breathe) + vec3(dot(thumb, vec3(0.3, 0.59, 0.11))) * 0.18 * (1.0 - line);
        vec4 l = vec4(lockCol * edge, 0.78 * edge);
        c = mix(l, o, open);
    }

    // 고리 바깥 (r 1 ~ RIM): 더하기만 한다 (a = 0)
    float u = a / TAU + 0.5;
    // 얇은 호 3겹: 반지름·개수·속도·방향이 다르다
    vec3 add = vec3(0.0);
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float rr = 1.07 + fi * 0.09;
        float band = 1.0 - smoothstep(0.008, 0.02, abs(r - rr));
        float segs = 2.0 + fi * 2.0;
        float spin = (fi == 1.0 ? -1.0 : 1.0) * (0.25 + fi * 0.18);
        float on = step(fract(u * segs + time * spin * run + fi * 0.37), 0.55 - fi * 0.08);
        add += mix(color * 0.45, mix(color, vec3(1.0), 0.5), open) * band * on;
    }
    // 불꽃 혀 30개: 고리에서 뾰족하게 솟고 길이가 제각각 출렁인다
    float k = floor(u * 30.0), w = fract(u * 30.0) - 0.5;
    float len = (0.2 + 0.16 * hash1(k)) * (0.8 + 0.35 * sin(time * (3.0 + 4.0 * hash1(k + 7.0)) + hash1(k + 3.0) * TAU));
    len = mix(0.1 + 0.04 * hash1(k), len, open);              // 잠기면 짧게 멈춘다
    float d = r - 1.0;
    float tongue = step(0.0, d) * (1.0 - smoothstep(len * (1.0 - 2.0 * abs(w)) - 0.01, len * (1.0 - 2.0 * abs(w)), d));
    float heat = 1.0 - clamp(d / max(len, 1e-3), 0.0, 1.0);   // 뿌리는 희고 끝은 면 색
    add += mix(color * 0.3, mix(color, vec3(1.0), heat * 0.6), open) * tongue;
    // 블룸 대신 고리 바깥 은은한 빛무리
    add += color * step(1.0, r) * exp(-(r - 1.0) * 9.0) * mix(0.08, 0.35, open);

    c.rgb += add;
    c.rgb += vec3(1.0) * flash * 0.6 * (1.0 - smoothstep(0.9, 1.1, r));
    outColor = c;
}
