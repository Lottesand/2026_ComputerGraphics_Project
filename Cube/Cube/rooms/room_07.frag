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
    vec2 cell = floor(q / vec2(6.0, 4.0));
    vec2 f = fract(q / vec2(6.0, 4.0));
    float h = hash(cell + seed);
    vec3 wood = vec3(0.16, 0.07, 0.035) * (0.8 + 0.4 * noise(q * 1.7));
    float post = step(f.x, 0.06) + step(0.94, f.x);
    float beam = step(f.y, 0.08) + step(0.9, f.y) * step(f.y, 0.95);
    // 장지: 가는 격자, 켜진 칸은 따뜻하게 빛나고 깜빡인다
    vec2 lat = abs(fract(q * vec2(1.6, 1.4)) - 0.5);
    float grid = step(0.44, max(lat.x, lat.y));
    float lit = step(0.72, h) * (0.75 + 0.25 * sin(roomTime * (1.5 + 3.0 * h) + h * 40.0));
    vec3 paper = mix(vec3(0.07, 0.04, 0.025), vec3(1.0, 0.62, 0.3) * 1.5, lit);
    vec3 col = mix(paper, wood, grid * 0.85);
    if (h < 0.12) col = vec3(0.02, 0.01, 0.008);          // 어두운 구멍 (안쪽으로 더 이어지는 방)
    col = mix(col, wood, clamp(post + beam, 0.0, 1.0));
    if (f.y > 0.12 && f.y < 0.2) col = mix(col, wood * 1.4, step(0.5, fract(q.x * 2.0)));   // 난간 살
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
    col *= 0.35;                                                       // 바깥 햇빛은 약하게 (등불이 주인공)

    if (pattern == 8) {
        // 벽·천장 면 위 좌표 (방 좌표 oPos 가 아니라 월드 좌표의 면 방향 두 축)
        vec2 q = abs(N.y) > 0.5 ? wPos.xz : (abs(N.x) > 0.5 ? vec2(wPos.z, wPos.y) : vec2(wPos.x, wPos.y));
        col = facade(q, floor(dot(N, vec3(1.0, 2.0, 3.0))));
    } else if (pattern == 1 && N.y > 0.5) {
        // 바닥: 지붕 사이로 보이는 더 아래층 기와 지붕 (골기와 줄 + 줄마다 엇갈린 기와 끝)
        vec2 q = wPos.xz;
        float row = floor(q.y / 0.45);
        float ridge = abs(sin((q.x + row * 0.17) * 9.0));                // 골기와 둥근 줄
        float tileEnd = smoothstep(0.85, 1.0, fract(q.y / 0.45));       // 줄 끝의 그림자
        float blk = noise(floor(q / 6.0) * 3.1);                          // 지붕 덩어리마다 조금 다른 색
        col = vec3(0.07, 0.06, 0.06) * (0.55 + 0.45 * ridge) * (1.0 - 0.5 * tileEnd) * (0.7 + 0.6 * blk) * (0.6 + 0.6 * dot(col, vec3(0.333)))
            + EMBER * pow(1.0 - max(dot(N, V), 0.0), 4.0) * 0.04;
    } else if (pattern == 5) {
        // 모델의 밝은 종이 면: 안에서 등불이 비친다
        vec3 alb = texture(modelColor, fUV).rgb;
        float paper = smoothstep(0.62, 0.8, dot(alb, vec3(0.333)));
        col += alb * vec3(1.0, 0.62, 0.32) * paper * 0.9;
        col *= vec3(1.08, 0.92, 0.8);
    }
    col += objColor * emissive * 0.5;      // 초롱(발광) 을 sceneMain 보다 조금 더

    // 깊은 곳은 붉은 안개 (멀리 갈수록 짙게, 가까운 등불·나무의 명암은 살린다)
    float haze = 1.0 - exp(-0.0035 * dist);
    col = mix(col, HAZE * 0.6 + EMBER * 0.05, haze * haze);
    outColor.rgb = col;
}
