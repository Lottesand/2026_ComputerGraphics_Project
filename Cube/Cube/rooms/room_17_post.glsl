#version 330 core
#include "composite_lib.glsl"
// 17번 방 느와르 후처리: 씬 시티식 흑백 + 빨강
//   1 빨강만 색을 남기고 나머지는 휘도 흑백  2 잉크 곡선 (검정은 뭉개고 밝은 곳은 날림, 살짝 계조 줄임)
//   3 네온·가로등만 번지는 블룸  4 화면 공간 흰 빗줄기 두 겹 (밝은 곳 앞에서 더 보임)  5 잉크 외곽선  6 필름 입자·비네트·가끔 깜빡임

// 빨간 정도: 빨강이 다른 두 채널보다 얼마나 센가 (0~1). 가로등 받은 벽돌(0.5 아래)은 빼고 네온·드레스·빨간 반사(0.75 이상)만
float redness(vec3 c) { return smoothstep(0.58, 0.72, (c.r - max(c.g, c.b)) / max(c.r, 1e-3)) * smoothstep(0.02, 0.12, c.r); }

// 빗줄기 한 겹: 기울인 세로 칸마다 다른 속도·위치의 짧은 흰 선
float rainLayer(vec2 uv0, float cols, float len, float speed, float width, float seed)
{
    vec2 p = vec2(uv0.x * aspect + uv0.y * 0.16, uv0.y);
    float c = floor(p.x * cols);
    float r = hash(vec2(c, seed));
    float y = fract(p.y * (0.8 + r * 0.6) + time * speed * (0.8 + r * 0.5) + r * 7.0);
    float x = abs(fract(p.x * cols) - 0.5 - (r - 0.5) * 0.6);
    float drop = smoothstep(width, 0.0, x) * smoothstep(0.0, 0.02, y) * smoothstep(len, len * 0.3, y);
    return drop * step(0.45, hash(vec2(c, seed + 3.0)));
}

void main()
{
    suv = uv;
    edgeW = 1.5;
    vec3 hdr = texture(sceneTex, uv).rgb;
    vec3 bloom = texture(bloomTex, uv).rgb;
    float d = texture(normalTex, uv).a;

    // 잉크 외곽선 (Sobel 법선 + 깊이 라플라시안). 깊이 문턱은 기본보다 높게: 비스듬한 젖은 바닥에서 점선이 생기지 않게
    vec4 c0 = S(vec2(0.0));
    vec4 gx = -S(vec2(-1, -1)) - 2.0 * S(vec2(-1, 0)) - S(vec2(-1, 1)) + S(vec2(1, -1)) + 2.0 * S(vec2(1, 0)) + S(vec2(1, 1));
    vec4 gy = -S(vec2(-1, -1)) - 2.0 * S(vec2(0, -1)) - S(vec2(1, -1)) + S(vec2(-1, 1)) + 2.0 * S(vec2(0, 1)) + S(vec2(1, 1));
    float lap = S(vec2(1, 0)).a + S(vec2(-1, 0)).a + S(vec2(0, 1)).a + S(vec2(0, -1)).a - 4.0 * c0.a;
    float edge = max(smoothstep(0.9, 1.6, length(vec2(length(gx.xyz), length(gy.xyz)))), smoothstep(0.012, 0.03, abs(lap) / max(c0.a, 0.02) * 0.05));
    edge *= 1.0 - step(0.99, c0.a);

    vec3 col = hdr + bloom * 0.9;
    float red = max(redness(hdr), redness(bloom) * smoothstep(0.05, 0.3, bloom.r));
    // 원래 느와르 판정 (기본 합성 셰이더 그대로): 기본 톤에서 빨강이 0.35 넘고 초록·파랑의 1.8 배를 넘으면 딱 잘라 빨강.
    // 가로등 받은 붉은 벽돌이 빨간 원이 되고, 흰 반사광 자리는 회색 구멍으로 남아 보는 각도를 따라 옮겨 가며, 경계는 작은 도트로 깜빡인다
    vec3 o = aces((hdr + bloom * 0.7) * 1.1);
    float oldRed = (o.r > 0.35 && hdr.r > hdr.g * 1.45 && hdr.r > hdr.b * 1.6) ? 1.0 : 0.0;     // 색 비율은 톤 보정 전 값으로 (밝은 가운데가 하얗게 타도 빨강 유지)
    float oldInk = smoothstep(0.1, 0.75, dot(o, vec3(0.299, 0.587, 0.114)));
    col = aces(col * 2.0);
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    // 잉크 곡선: 0.012 아래는 검정, 위쪽은 빨리 하얗게. 4 단계 계조를 35% 섞어 만화 느낌
    float ink = smoothstep(0.012, 0.6, l);
    ink = mix(ink, floor(ink * 4.0 + 0.5) / 4.0, 0.35);
    vec3 outc = vec3(ink);
    vec3 redC = vec3(1.0, 0.06, 0.05) * clamp(ink * 1.5 + 0.12, 0.0, 1.0);
    outc = mix(outc, redC, red);
    outc = mix(outc, vec3(oldInk * 1.1, oldInk * 0.15, oldInk * 0.12), oldRed * (1.0 - red));

    // 빗줄기: 가까운 굵은 것 + 먼 가는 것. 어두운 곳에선 희미하고 빛 앞에서 밝다
    float rain = rainLayer(uv, 70.0, 0.09, 1.9, 0.10, 1.0) * 0.55 + rainLayer(uv, 160.0, 0.05, 1.4, 0.14, 9.0) * 0.35;
    float lightBehind = clamp(dot(bloom, vec3(0.33)) * 2.5 + l * 0.6, 0.0, 1.0);
    outc += rain * (0.08 + 0.6 * lightBehind) * (1.0 - red * 0.5);

    outc = mix(outc, vec3(0.0), edge * 0.85);
    outc = mix(outc, vec3(dot(outc, vec3(0.333))) * vec3(0.8, 0.9, 1.1), focus * 0.5);     // 불릿타임: 차가운 흑백

    vec2 dir = uv - 0.5;
    float v = smoothstep(0.85, 0.2, length(dir));
    outc *= mix(1.0, v, 0.62 + focus * 0.3);
    outc = mix(outc, vec3(0.7, 0.0, 0.0), hurt * (1.0 - v) * 0.9);
    outc *= 0.9 + 0.2 * hash(floor(uv / texel / 2.0) + floor(time * 14.0));               // 필름 입자
    outc *= 1.0 - 0.06 * step(0.985, hash(vec2(floor(time * 9.0), 1.0)));                 // 오래된 필름 깜빡임
    outc = mix(outc, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(max(outc, 0.0), vec3(1.0 / 2.2)), 1.0);
}
