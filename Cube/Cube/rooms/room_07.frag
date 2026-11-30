#version 330 core
#include "scene_lib.glsl"
// 7번 방: 끝없는 성. 어두운 목조, 따뜻한 등불, 깊어질수록 붉은 안개.
// 무늬: 1 바닥(검붉게 옻칠한 마루) · 5 모델(밝은 장지 종이는 안에서 등불이 비친다) · 8 벽·천장(끝없이 반복되는 목조 외벽) · 18 하늘(붉은 빛띠가 지나는 끝없는 공간)
uniform float roomTime;

float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { s += a * noise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return s;
}

const vec3 EMBER = vec3(1.0, 0.42, 0.14);       // 등불·빛띠 색
const vec3 HAZE = vec3(0.32, 0.08, 0.04);       // 깊은 곳 안개

// 목조 외벽 한 칸: u 가로(m), v 세로(m). 6m 칸마다 기둥, 4m 층마다 들보와 난간, 칸 안은 장지 (몇 칸은 등불이 켜짐)
vec3 facade(vec2 q, float seed)
{
    // 대부분은 어두운 목조, 불 켜진 창은 드물고 작게 (멀리서 보면 불빛 점이 흩어진 거대한 건물 덩어리)
    vec2 cell = floor(q / vec2(6.0, 4.0));
    vec2 f = fract(q / vec2(6.0, 4.0));
    float h = hash(cell + seed);
    vec3 wood = vec3(0.085, 0.055, 0.045) * (0.8 + 0.4 * noise(q * 0.9));
    float post = step(f.x, 0.06) + step(0.94, f.x);
    float beam = step(f.y, 0.1) + step(0.88, f.y);
    vec3 col = mix(vec3(0.03, 0.022, 0.022), wood, clamp(post + beam, 0.0, 1.0));     // 칸 안은 그늘진 장지
    // 창: 칸의 13% 만 켜짐, 창 크기도 칸 가운데 일부
    vec2 w = abs(f - vec2(0.5, 0.5)) / vec2(0.32, 0.22);
    float win = step(max(w.x, w.y), 1.0);
    float lit = step(0.87, h) * (0.85 + 0.15 * sin(roomTime * (1.0 + 2.0 * h) + h * 40.0));
    col = mix(col, vec3(1.0, 0.58, 0.26) * (1.2 + 1.4 * fract(h * 7.3)), win * lit);
    // 아주 작은 불빛 점 (먼 처마 초롱)
    vec2 g = q / 1.5;
    float dotOn = step(0.992, hash(floor(g) + seed * 3.0)) * step(length(fract(g) - 0.5), 0.12);
    col += vec3(1.0, 0.55, 0.22) * dotOn * 2.0;
    return col;
}

// 하늘: 어두운 붉은 공간, 가운데 높이에 타오르는 빛띠, 위아래로 끝없이 겹친 창 불빛
vec3 skyDome(vec3 d)
{
    float az = atan(d.z, d.x);
    float y = d.y;
    vec3 col = mix(vec3(0.05, 0.015, 0.01), vec3(0.16, 0.04, 0.02), exp(-abs(y) * 3.0));
    float flame = fbm(vec2(az * 6.0 + roomTime * 0.05, y * 30.0));
    float band = exp(-pow(y / (0.035 + 0.02 * flame), 2.0));
    col += EMBER * band * (1.2 + 1.5 * flame);
    // 먼 층층의 창 불빛 (각도·높이 격자)
    for (int l = 0; l < 3; ++l) {
        float s = 40.0 + 30.0 * float(l);
        vec2 g = vec2(az * s, y * s * 1.6);
        vec2 id = floor(g), f = fract(g);
        float on = step(0.82, hash(id + float(l) * 13.0)) * step(abs(f.x - 0.5), 0.25) * step(abs(f.y - 0.5), 0.2);
        col += vec3(1.0, 0.6, 0.3) * on * (0.6 / (1.0 + float(l))) * (1.0 - band);
    }
    return col;
}

void main()
{
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);

    if (pattern == 18) {
        outColor = vec4(skyDome(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }

    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 의 안개를 걷어낸 색
    col *= 0.4;                                                    // 바깥 햇빛은 약하게 (등불이 주인공)

    if (pattern == 8) {
        // 벽·천장 면 위 좌표 (방 좌표 oPos 가 아니라 월드 좌표의 면 방향 두 축)
        vec2 q = abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? vec2(wPos.z, wPos.y) : vec2(wPos.x, wPos.y));
        col = facade(q, floor(dot(N, vec3(1.0, 2.0, 3.0))));
    } else if (pattern == 1 && N.y > 0.5) {
        // 바닥: 평평한 대나무 마루. 가는 대 줄(0.12m) + 1.8m 마다 엇갈린 이음매, 등불이 번지는 윤기
        vec2 q = wPos.xz;
        float strip = floor(q.x / 0.12);
        float joint = step(0.985, fract(q.y / 1.8 + hash(vec2(strip, 3.0))));                         // 판 이음매
        float seam = step(0.9, fract(q.x / 0.12));                                                   // 대 사이 홈
        float node = smoothstep(0.02, 0.0, abs(fract(q.y / 0.45 + hash(vec2(strip, 7.0))) - 0.5) - 0.48); // 대 마디
        float tone = 0.8 + 0.3 * hash(vec2(strip, floor(q.y / 1.8)));
        vec3 bamboo = vec3(0.30, 0.17, 0.08) * tone * (1.0 - 0.6 * seam) * (1.0 - 0.7 * joint) * (1.0 - 0.25 * node);
        float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        col = bamboo * (0.35 + 0.8 * dot(col, vec3(0.333))) + EMBER * fres * 0.18;
    } else if (pattern == 9) {
        // 긴 기둥·들보: 가장 긴 축을 따라 흐르는 굵은 나뭇결 (화면에서 지지직거리지 않게 저주파만)
        vec3 s = objScale, p = oPos;
        float along = s.x > s.y && s.x > s.z ? p.x : (s.y > s.z ? p.y : p.z);
        float across = p.x + p.y + p.z - along;
        float grain = 0.8 + 0.2 * noise(vec2(across * 5.0, along * 0.15)) + 0.08 * sin(across * 9.0 + noise(vec2(along * 0.1, 0.0)) * 6.0);
        col *= grain;
    } else if (pattern == 5) {
        // 모델의 밝은 종이 면: 안에서 등불이 비친다
        // 밝은 종이 면은 방마다 일부만 등불이 켜져 있고(따뜻하게), 나머지는 어둡게 가라앉힌다
        vec3 alb = texture(modelColor, fUV).rgb;
        float paper = smoothstep(0.45, 0.65, dot(alb, vec3(0.333)));
        float on = step(0.8, hash(floor(wPos.xz / 9.0) + floor(wPos.y / 8.0) * 7.0));
        col *= mix(1.0, mix(0.22, 0.0, on), paper);
        col += alb * vec3(1.0, 0.55, 0.25) * paper * on * 1.2;
        col *= vec3(0.85, 0.8, 0.85);
    }
    col += objColor * emissive * 0.5;      // 초롱(발광) 을 sceneMain 보다 조금 더

    // 안개: 멀수록 어둠으로 가라앉고, 방 가운데 높이(빛띠)에 걸친 먼 곳은 불타는 주황빛으로 번진다
    col += vec3(0.022, 0.016, 0.016);                                  // 그늘에서도 건물 윤곽은 보이게
    float haze = 1.0 - exp(-0.005 * dist);
    float yMid = mix(viewPos.y, wPos.y, 0.6);
    float band = max(exp(-pow((wPos.y - 90.0) / 14.0, 2.0)), exp(-pow((yMid - 90.0) / 20.0, 2.0)));
    float glow = band * band * smoothstep(50.0, 170.0, dist);           // 빛띠는 먼 곳에서만 번진다
    vec3 hazeCol = mix(vec3(0.05, 0.035, 0.04), EMBER * 1.3, glow);
    col = mix(col, hazeCol, haze * (0.75 + 0.25 * glow));
    outColor.rgb = col;
}
