#version 330 core
#include "scene_lib.glsl"
// 9번 방: 프루티거 에어로. 하늘 벽화(파란 하늘·뭉게구름·먼 곡선 도시), 윤기 나는 잔디, 물웅덩이 물결빛,
// 비눗방울(무지갯빛 테두리, 가운데는 비쳐 보임), 초록 유리 지구본, 수족관, 반짝이는 흰 곡면. 화면 전체를 맑고 채도 높게
// 무늬: 1 외벽(벽 = 하늘 벽화, 바닥 = 잔디) · 11 비눗방울 · 12 수족관 유리 · 13 지구본 · 15 광택 흰 곡면 · 16 물 · 17 수족관 뒷벽
uniform float roomTime;     // 방 draw() 가 매 프레임 넣는다 (물결·비눗방울 무지개가 흐른다)
uniform vec2 roomRes;       // 화면 크기 (화면 위쪽 반사광·가장자리 하늘빛)
uniform mat3 worldToRoom;   // 월드 방향 → 방 방향. 큐브가 돌면 하늘도 방과 같이 돈다 (room_10 과 같은 방식)

float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) { s += a * noise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return s;
}

// 위로 갈수록 짙어지는 파란 하늘 (d = 월드 방향)
vec3 skyCol(vec3 d)
{
    float t = clamp((worldToRoom * d).y * 0.5 + 0.5, 0.0, 1.0);
    return mix(vec3(0.4, 0.68, 0.92), vec3(0.08, 0.36, 0.86), smoothstep(0.4, 1.0, t));
}

// 물결빛: 겹친 사인파의 날카로운 마루
float caustic(vec2 p, float t)
{
    float c = 0.0;
    for (int i = 0; i < 3; ++i) {
        vec2 q = p * (0.9 + 0.55 * float(i)) + vec2(t * (0.35 + 0.1 * float(i)), -t * 0.27);
        c += pow(abs(sin(q.x + sin(q.y * 1.3 + t)) * sin(q.y + sin(q.x * 1.1 - t * 0.8))), 6.0);
    }
    return c;
}

// 4x4 순서 디더 (반투명 흉내: 불투명 패스에서 픽셀을 일부 버린다)
float bayer(vec2 f)
{
    ivec2 p = ivec2(mod(f, 4.0));
    int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (float(m[p.y * 4 + p.x]) + 0.5) / 16.0;
}

// 하늘 돔 (열린 방): 보는 방향 d 로 하늘·해·뭉게구름·지평선의 둥근 흰 도시·아래 초록 들판.
// 밝은 하늘색은 실사 스타일의 톤매핑·따뜻한 하이라이트 보정에서 베이지로 바래므로, 채도를 높이고 밝기를 낮춰 둔다
vec3 skyDome(vec3 wd)
{
    vec3 d = worldToRoom * wd;      // 방 좌표 방향. 해 반짝임만 조명과 맞게 월드 방향(wd)으로 본다
    vec3 horizon = vec3(0.4, 0.68, 0.92);
    vec3 col = mix(horizon, vec3(0.05, 0.3, 0.84), smoothstep(0.0, 0.7, d.y));
    vec3 L = normalize(sunDir);
    float s = max(dot(wd, L), 0.0);
    col += vec3(1.0, 0.95, 0.8) * (pow(s, 600.0) * 4.0 + pow(s, 12.0) * 0.25);
    if (d.y > 0.0) {
        vec2 p = d.xz / (d.y + 0.08) * 0.9 + vec2(roomTime * 0.01, 0.0);
        float c = fbm(p);
        float cloud = smoothstep(0.5, 0.7, c) * smoothstep(0.02, 0.2, d.y);
        col = mix(col, mix(vec3(0.62, 0.74, 0.88), vec3(0.9, 0.94, 0.97), smoothstep(0.55, 0.8, c)), cloud * 0.9);
    }
    if (d.y < 0.0) {     // 아래: 초록 들판과 호수가 멀리서 안개로 흐려진다
        vec2 q = d.xz / max(-d.y, 0.02);
        vec3 field = mix(vec3(0.16, 0.5, 0.12), vec3(0.32, 0.68, 0.2), fbm(q * 0.3));     // 지형 잔디와 비슷한 밝기
        field = mix(field, vec3(0.15, 0.45, 0.85), smoothstep(0.66, 0.7, fbm(q * 0.06 + 7.0)));
        col = mix(field, horizon, exp(d.y * 25.0));
    }
    // 지평선의 푸른 유리 빌딩 숲: 두 방향에 큰 도시, 나머지는 드문드문
    float az = atan(d.z, d.x);
    float dens = max(exp(-pow((az - 2.3) / 0.55, 2.0)), 0.8 * exp(-pow((az + 0.9) / 0.4, 2.0))) + 0.3;
    float k = az * 70.0;
    float id = floor(k), fu = fract(k);
    float bw = 0.4 + 0.5 * hash(vec2(id, 2.0));
    float bh = (0.01 + 0.26 * pow(hash(vec2(id, 4.0)), 2.0)) * dens;
    if (d.y > -0.004 && d.y < bh && abs(fu - 0.5) < bw * 0.5) {
        float t = d.y / max(bh, 1e-4);
        vec3 glass = mix(vec3(0.07, 0.22, 0.52), vec3(0.45, 0.76, 0.96), t);
        float win = step(0.55, fract(d.y * 600.0)) * step(0.35, fract(fu * 7.0));
        glass = mix(glass, glass * 1.3 + 0.04, win * 0.5) + vec3(0.12) * smoothstep(0.25, 0.5, fu);
        col = mix(glass, horizon, 0.15);
    }
    // 앞쪽 낮은 초록 언덕 띠
    float hillY = 0.004 + 0.012 * noise(vec2(az * 9.0, 1.0)) + 0.006 * noise(vec2(az * 31.0, 5.0));
    if (d.y < hillY && d.y > -0.03) col = mix(vec3(0.26, 0.62, 0.2), vec3(0.42, 0.78, 0.28), noise(vec2(az * 60.0, d.y * 400.0)));
    return col;
}

void main()
{
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 E = reflect(-V, N);

    if (pattern == 18) {     // 하늘 돔: 빛·안개 없이 그대로. 외곽선이 생기지 않게 가장 먼 깊이로 적는다
        outColor = vec4(skyDome(normalize(wPos - viewPos)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    // 비눗방울: 무지갯빛 얇은 막. 가운데로 갈수록 디더로 비워 뒤가 보인다
    if (pattern == 11) {
        float edge = 1.0 - max(dot(N, V), 0.0);
        float keep = 0.12 + 0.88 * pow(edge, 1.6);
        vec3 H = normalize(normalize(sunDir) + V);
        float glint = pow(max(dot(N, H), 0.0), 220.0);
        if (bayer(gl_FragCoord.xy) > keep && glint < 0.3) discard;
        float film = edge * 2.2 + roomTime * 0.15 + oPos.y * 0.6;
        vec3 irid = 0.55 + 0.45 * cos(6.2831 * (film + vec3(0.0, 0.33, 0.67)));
        vec3 col = mix(vec3(0.85, 0.97, 1.0), irid, 0.55) * (0.7 + 0.6 * edge) + vec3(1.0) * glint * 3.0;
        outColor = vec4(col, 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    // 타워 유리 외벽(22): 푸른 유리가 반쯤 비치고, 4m 마다 가로 흰 창살·세로 가는 창살은 늘 보인다
    if (pattern == 22) {
        float ang = atan(oPos.z, oPos.x);
        float hy = oPos.y * objScale.y;                 // 원통은 높이 0~1 → 월드 높이
        bool frame = abs(fract(hy / 4.0) - 0.5) > 0.485 || abs(fract(ang * 40.0 / 6.2832) - 0.5) > 0.49;
        float edge = 1.0 - abs(dot(N, V));
        vec3 H = normalize(normalize(sunDir) + V);
        float glint = pow(max(dot(N, H), 0.0), 120.0);
        if (!frame && bayer(gl_FragCoord.xy) > 0.28 + 0.5 * edge && glint < 0.3) discard;
        vec3 col = frame ? vec3(0.85, 0.9, 0.95) : mix(vec3(0.2, 0.5, 0.85), skyCol(E), 0.35 + 0.4 * edge) + vec3(1.0) * glint * 2.0;
        outColor = vec4(col, 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    // 색 유리 구슬(20)과 수족관 유리(21): 디더로 반쯤 비친다
    if (pattern == 20 || pattern == 21) {
        float edge = 1.0 - abs(dot(N, V));
        float keep = pattern == 20 ? 0.5 + 0.5 * edge : 0.3 + 0.45 * edge;
        vec3 H = normalize(normalize(sunDir) + V);
        float glint = pow(max(dot(N, H), 0.0), 160.0);
        if (bayer(gl_FragCoord.xy) > keep && glint < 0.3) discard;
        vec3 col;
        if (pattern == 20) {
            float swirl = noise(oPos.xy * 3.0 + roomTime * 0.4);
            col = objColor * (0.55 + 0.5 * swirl) + vec3(0.9, 1.0, 1.0) * pow(edge, 2.0) * 0.8 + vec3(1.0) * glint * 3.0 + objColor * emissive;
        } else {
            float c = caustic(vec2(wPos.x + wPos.z, wPos.y) * 0.6, roomTime);
            col = mix(vec3(0.25, 0.85, 0.95) * (0.75 + 0.4 * c), skyCol(E), edge * 0.5) + vec3(1.0) * glint * 2.0;
        }
        outColor = vec4(col, 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }

    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 의 안개를 걷어낸 색

    if (pattern == 1) {     // 열린 방이라 외벽은 바닥 하나뿐 (위를 향한 면 = 잔디)
        if (N.y > 0.5) {
            // 잔디: 두 초록이 섞이고 깎은 줄무늬, 위에서 본 윤기
            vec2 q = wPos.xz;
            float g = fbm(q * 0.08);
            vec3 grass = mix(vec3(0.24, 0.66, 0.16), vec3(0.5, 0.86, 0.28), g);
            grass *= 0.92 + 0.08 * step(0.5, fract(q.x / 12.0));
            col = grass * (col / max(dot(objColor, vec3(0.333)), 0.05)) * 0.55 + skyCol(E) * fres * 0.25;
        }
    } else if (pattern == 19) {
        // 지형(방 좌표 oPos): 잔디 + 작은 꽃 + 가운데 원형 돌길과 바깥으로 굽이치는 네 갈래 길
        vec2 q = oPos.xz;
        float g = fbm(q * 0.08);
        vec3 alb = mix(vec3(0.24, 0.66, 0.16), vec3(0.5, 0.86, 0.28), g);
        alb *= 0.92 + 0.08 * step(0.5, fract((q.x + q.y) / 14.0));
        float fl = hash(floor(q * 2.0));
        float dot0 = length(fract(q * 2.0) - 0.5);                        // 칸 안의 둥근 점 (네모가 보이지 않게)
        if (fl > 0.985) alb = mix(alb, fl > 0.993 ? vec3(1.0, 0.95, 0.4) : vec3(1.0), 0.85 * (1.0 - smoothstep(0.12, 0.18, dot0)));
        float L = length(q), a = atan(q.y, q.x);
        float path = abs(L - 38.0);
        for (int i = 0; i < 4; ++i) {
            float a0 = 0.45 + 1.5708 * float(i) + 0.18 * sin(L * 0.08 + float(i));
            float da = abs(mod(a - a0 + 3.14159, 6.28318) - 3.14159);
            if (L > 38.0 && L < 86.0) path = min(path, L * sin(min(da, 1.5)));
        }
        float onPath = 1.0 - smoothstep(1.3, 1.7, path);
        vec2 st = q * 1.4 + 0.3 * vec2(noise(q * 0.7), noise(q * 0.7 + 3.0));
        vec2 sf = abs(fract(st) - 0.5);
        vec3 stone = vec3(0.78, 0.8, 0.82) * (0.85 + 0.15 * hash(floor(st))) * (1.0 - 0.35 * smoothstep(0.38, 0.48, max(sf.x, sf.y)));
        alb = mix(alb, stone, onPath);
        col = alb * (col / max(dot(objColor, vec3(0.333)), 0.05)) * 0.55 + skyCol(E) * fres * 0.25;
    } else if (pattern == 16) {
        // 물: 하늘 반사 + 흐르는 물결빛
        float c = caustic(wPos.xz * 0.45, roomTime * 1.3);
        vec3 water = mix(vec3(0.05, 0.55, 0.85), vec3(0.3, 0.85, 1.0), 0.5 + 0.5 * noise(wPos.xz * 0.2 + roomTime * 0.2));
        col = mix(water * (0.6 + 0.5 * c), skyCol(E), 0.25 + 0.6 * fres) + vec3(0.9, 1.0, 1.0) * c * 0.35;
    } else if (pattern == 17) {
        // 수족관 뒷벽: 위가 밝은 청록 물속, 흔들리는 해초 그림자, 빛줄기
        float u = abs(N.x) > 0.5 ? wPos.z : wPos.x;
        float y = oPos.y / objScale.y + 0.5;
        vec3 deep = mix(vec3(0.0, 0.32, 0.6), vec3(0.2, 0.85, 0.95), y);
        float sway = sin(y * 6.0 + roomTime * 1.4 + u) * 0.35;
        float kelp = smoothstep(0.42, 0.5, abs(fract((u + sway) / 2.3) - 0.5)) * step(hash(vec2(floor((u + sway) / 2.3), 1.0)), 0.6) * (1.0 - y * 0.7);
        deep = mix(deep, vec3(0.1, 0.55, 0.2), kelp * 0.8);
        float ray = pow(max(sin(u * 0.7 + y * 2.0 + roomTime * 0.3), 0.0), 8.0) * y;
        col = deep + vec3(0.6, 1.0, 1.0) * (ray * 0.35 + caustic(vec2(u, y * 8.0) * 0.7, roomTime) * 0.08 * y);
    } else if (pattern == 12) {
        // 수족관 유리: 옅은 청록 + 물결빛 + 비스듬하면 하늘 반사. 반투명 패스에서 그려진다
        float c = caustic(vec2(wPos.x + wPos.z, wPos.y) * 0.6, roomTime);
        col = mix(vec3(0.25, 0.85, 0.95) * (0.8 + 0.4 * c), skyCol(E), fres * 0.6);
        outColor.a = 0.38 + 0.4 * fres;
    } else if (pattern == 13) {
        // 지구본: 물체 공간 구 좌표로 대륙(밝은 초록)·바다(옅은 유리빛)·위경선, 테두리는 흰 빛
        vec3 s = normalize(oPos);
        float lat = asin(clamp(s.y, -1.0, 1.0)), lon = atan(s.z, s.x) + roomTime * 0.05;
        float land = smoothstep(0.5, 0.56, fbm(vec2(lon * 1.6, lat * 2.2) + 3.0));
        vec3 base = mix(vec3(0.75, 0.95, 0.8), vec3(0.2, 0.78, 0.25), land);
        float grid = max(smoothstep(0.96, 0.99, abs(cos(lat * 9.0))), smoothstep(0.97, 0.995, abs(cos(lon * 6.0))));
        base = mix(base, vec3(1.0), grid * 0.6);
        col = base * (0.55 + 0.6 * max(dot(N, normalize(sunDir)), 0.0)) + vec3(1.0) * pow(fres, 1.5) * 0.9 + skyCol(E) * 0.2;
    } else if (pattern == 15) {
        // 광택 흰 곡면: 하늘을 비추는 매끈한 플라스틱
        col = col * 0.82 + skyCol(E) * (0.1 + 0.55 * fres) + vec3(0.0, 0.03, 0.04);
    } else if (pattern == 5) {
        col += skyCol(E) * fres * 0.35;                         // 생성 모델에도 하늘 반사 윤기
    }

    // 전체 색감: 채도 올림, 그늘은 하늘빛, 안개는 옅은 하늘색
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, 1.18);
    col += vec3(0.02, 0.05, 0.07) * (1.0 - smoothstep(0.0, 0.5, l));
    vec3 haze = vec3(0.42, 0.66, 0.9);
    col = mix(col, haze, 1.0 - exp(-fogDensity * 0.55 * dist));

    // 화면 효과: 위쪽은 맑은 반사광, 가장자리는 하늘빛 (프루티거 에어로의 유리 같은 화면)
    if (roomRes.x > 0.0) {
        vec2 sc = gl_FragCoord.xy / roomRes;
        col += vec3(0.1, 0.16, 0.18) * smoothstep(0.65, 1.0, sc.y) * (1.0 - 0.6 * sc.x);
        float vig = length((sc - 0.5) * vec2(1.0, 0.8));
        col = mix(col, col * vec3(0.86, 1.0, 1.06) + vec3(0.0, 0.03, 0.06), smoothstep(0.45, 0.8, vig));
    }
    outColor.rgb = col;
}
