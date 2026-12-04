#version 330 core
#include "scene_lib.glsl"
// 1번 방: 우주 함선 격납고 (블록아웃 단계)
//   무늬 8 = 격납고 입구 너머 우주 + 힘장. 벽에 붙은 판이지만 보는 방향으로 별·성운·행성을 그려 멀리 뚫린 것처럼 보인다
//   나머지: 기본 셰이딩에서 밝은 안개를 걷어 내고, 어둡게 한 뒤 푸른 안개로 다시 씌우고, 채도를 낮춰 차가운 제국 회색 쪽으로 민다
//   발광(알약 빛·경고등·노바 띠)은 색 유지

const vec3 HAZE_LO = vec3(0.04, 0.06, 0.10), HAZE_HI = vec3(0.13, 0.19, 0.28);   // 푸른 격납고 안개: 위로 갈수록 밝다 (참고 사진의 천장 빛)

vec3 spaceView(vec3 d)
{
    vec3 c = mix(vec3(0.010, 0.012, 0.035), vec3(0.03, 0.02, 0.07), smoothstep(-0.2, 0.5, d.y));
    // 성운: 자홍·청 노이즈 구름
    vec2 q = vec2(atan(d.x, d.z) * 3.0, d.y * 4.0);
    float n = noise(q * 1.3 + 4.0) * 0.6 + noise(q * 3.1) * 0.4;
    c += mix(vec3(0.54, 0.25, 0.66), vec3(0.23, 0.48, 0.84), noise(q * 0.7 + 9.0)) * smoothstep(0.45, 0.85, n) * 0.35;
    // 별 두 겹
    vec3 s = floor(d * 260.0);
    c += vec3(0.9, 0.93, 1.0) * step(0.997, hash(s.xy + s.z * 7.1)) * 1.6;
    s = floor(d * 90.0);
    c += vec3(1.0, 0.92, 0.85) * step(0.9985, hash(s.yz + s.x * 3.3)) * 2.5;
    // 행성 + 고리 (방 좌표 북동쪽 아래)
    vec3 pc = normalize(vec3(0.42, -0.10, 1.0));
    float pr = 0.20, pd = acos(clamp(dot(d, pc), -1.0, 1.0));
    if (pd < pr) {
        vec3 nrm = normalize(d - pc * cos(pd));
        float lit = clamp(0.25 + 0.9 * dot(nrm, normalize(vec3(-0.8, 0.5, 0.0))), 0.0, 1.0);
        float band = noise(vec2(d.y * 40.0, 1.0)) * 0.5 + 0.5;
        c = mix(vec3(0.79, 0.44, 0.23), vec3(0.95, 0.76, 0.48), band) * lit;
    }
    c += vec3(0.9, 0.55, 0.3) * exp(-max(pd - pr, 0.0) * 30.0) * 0.25;                      // 대기 테
    vec3 pl = d - pc * dot(d, pc);
    float ring = abs(length(pl * vec3(1.0, 6.0, 1.0)) - pr * 1.7);
    if (ring < 0.02 && (pd > pr || dot(d, vec3(0, 1, 0)) < pc.y)) c += vec3(0.9, 0.75, 0.55) * (1.0 - ring / 0.02) * 0.5;
    return c;
}

// 격납고 갑판 (바닥 상자 윗면, 무늬 11: build 가 바닥 외벽에 준다): p = 방 좌표 xz (m). 밝기 배율을 돌려주고, 칠한 표시는 mark·mcol 로
//   4m 강판 + 이음매 + 모서리 볼트, 16m 마다 신축 이음 띠, 미끄럼 방지 마름모, 때·기름 얼룩, 입구에서 들어오는 바퀴 자국,
//   가끔 점검 뚜껑, 입구 앞 노랑·검정 경고 띠
float deckDetail(vec2 p, out float mark, out vec3 mcol)
{
    mark = 0.0;
    mcol = vec3(0.0);
    vec2 g = p / 4.0, id = floor(g), f = fract(g);
    vec2 e = min(f, 1.0 - f) * 4.0;                                       // 판 가장자리까지 (m)
    float fw = length(fwidth(p));                                          // 픽셀 하나가 덮는 길이: 멀면 잔무늬를 지운다 (지글거림 방지)
    float fine = 1.0 - smoothstep(0.012, 0.05, fw);
    float d = 0.85 + 0.25 * hash(id);
    float sw = max(0.035, fw * 1.5);
    d *= mix(1.0, mix(0.3, 1.0, smoothstep(sw - 0.023, sw, min(e.x, e.y))), mix(0.4, 1.0, fine));   // 이음매 (멀면 넓고 옅게)
    vec2 q = abs(f - 0.5) * 4.0 - 1.72;
    float bolt = length(q);
    d *= 1.0 + fine * (0.7 * smoothstep(0.055, 0.035, bolt) - 0.4 * smoothstep(0.075, 0.06, bolt) * smoothstep(0.05, 0.065, bolt));
    vec2 t = p * 5.0;                                                      // 마름모 무늬 (옅게)
    float dia = abs(fract(t.x + t.y) - 0.5) + abs(fract(t.x - t.y) - 0.5);
    d *= 1.0 + fine * (0.07 * smoothstep(0.55, 0.75, dia) - 0.04);
    if (hash(id + 17.3) > 0.93) {                                          // 점검 뚜껑: 안쪽 테 + 노랑 모서리
        float in0 = min(e.x, e.y);
        d *= mix(1.0, 0.45, smoothstep(0.30, 0.32, in0) * smoothstep(0.36, 0.34, in0));
        vec2 c = abs(f - 0.5) * 4.0;
        if (in0 > 0.18 && in0 < 0.28 && (c.x > 1.3 && c.y > 1.3)) { mark = 0.9; mcol = vec3(0.86, 0.66, 0.14); }
    }
    vec2 j = abs(fract(p / 16.0 + 0.5) - 0.5) * 16.0;                       // 신축 이음 띠 (밝은 솔질 금속)
    float jm = smoothstep(0.17, 0.13, min(j.x, j.y));
    d = mix(d, 1.45 * (0.85 + 0.15 * noise(p * vec2(30.0, 1.0) + p.yx * vec2(1.0, 30.0))), jm);
    float gr = noise(p * 0.07) * 0.55 + noise(p * 0.45) * 0.3 + noise(p * 3.1) * 0.15;
    d *= 0.62 + 0.6 * gr;                                                  // 때
    d *= 1.0 - 0.5 * smoothstep(0.64, 0.74, noise(p * 0.11 + 31.0));       // 기름 얼룩
    float tr = 0.0;                                                        // 바퀴 자국: 입구 유도로 안쪽 두 줄씩
    for (int k = 0; k < 4; ++k) {
        float x0 = (k < 2 ? -3.6 : 3.6) + (k % 2 == 0 ? -0.9 : 0.9);
        tr = max(tr, smoothstep(0.28, 0.08, abs(p.x - x0 - 0.6 * sin(p.y * 0.03 + float(k)))));
    }
    tr *= smoothstep(-30.0, 0.0, p.y) * (0.4 + 0.6 * noise(vec2(p.x * 6.0, p.y * 0.4)));
    d *= 1.0 - 0.45 * tr;
    const float HW = 89.7;                                                 // 입구 앞 경고 띠 (z 82~86, x ±60)
    if (p.y > HW - 7.7 && p.y < HW - 3.7 && abs(p.x) < 60.0) {
        mark = 0.85 * (0.7 + 0.3 * gr);
        mcol = fract((p.x + p.y) / 2.4) < 0.5 ? vec3(0.86, 0.66, 0.14) : vec3(0.05);
    }
    return d;
}


// 함선 선체 (모델 + tex 표시, room_01.cpp put 의 hull): 메쉬 텍스처 위에 물체 좌표(oPos = 모델 좌표 × 배율, 미터)로
//   엇갈린 선체 판 + 판마다 밝기 차 + 이음선, 큰 함선은 옆면에 불 켜진 창 줄, 고물(+x 끝)은 파란 엔진 빛.
//   kind 1 = 큰 함선, 2 = 작은 배. sx = 고물 끝 x. 돌려주는 값 = 곱할 색, glow = 더할 빛
vec3 hullDetail(int kind, float sx, out vec3 glow)
{
    glow = vec3(0.0);
    vec3 n = normalize(oNormal), an = abs(n);
    vec2 p = an.y > 0.6 ? oPos.xz : (an.z > 0.6 ? oPos.xy : oPos.zy);
    float sc = kind == 1 ? 1.0 : 0.45;                                   // 작은 배는 판도 작게
    vec2 cell = vec2(4.0, 1.6) * sc;
    float row = floor(p.y / cell.y);
    vec2 q = vec2(p.x / cell.x + hash(vec2(row, 3.7)) * 0.9, p.y / cell.y);
    vec2 id = floor(q), f = fract(q);
    float fw = length(fwidth(p)) / sc;
    float fine = 1.0 - smoothstep(0.03, 0.12, fw);                       // 멀면 잔무늬를 지운다 (지글거림 방지)
    vec2 e = min(f, 1.0 - f) * cell;
    float seam = 1.0 - smoothstep(0.02, 0.07 * sc, min(e.x, e.y));
    float tone = 0.82 + 0.34 * hash(id + row * 1.3);
    float big = 1.0 - (1.0 - smoothstep(0.05, 0.2 * sc, min(fract(p.x / (cell.x * 4.0)), 1.0 - fract(p.x / (cell.x * 4.0))) * cell.x * 4.0)) * 0.5;
    vec3 m = vec3(mix(1.0, tone * (1.0 - 0.55 * seam) * big, fine));
    // 고물 쪽: 그을음
    float aft = smoothstep(sx * 0.6, sx, oPos.x);
    m *= 1.0 - 0.35 * aft;
    // 창 줄 (큰 함선 옆면): 3m 줄마다 3m 간격 큰 창 (약 2.2×1.4m), 켜진 것만. 뱃머리·고물 끝은 비운다. 멀리서도 보이게 크게
    if (kind == 1 && an.z > 0.35 && n.y < 0.5 && abs(oPos.x) < sx * 0.8) {
        vec2 w = vec2(oPos.x / 3.0, oPos.y / 3.0);
        vec2 wid = floor(w), wf = fract(w);
        float onRow = step(0.4, hash(vec2(wid.y, 11.0)));
        float lit = step(0.2, hash(wid + 5.1)) * onRow;
        float box = smoothstep(0.39, 0.33, abs(wf.x - 0.5)) * smoothstep(0.26, 0.2, abs(wf.y - 0.5));
        vec3 wc = mix(vec3(0.75, 0.88, 1.0), vec3(1.0, 0.72, 0.4), step(0.8, hash(wid + 9.3)));
        glow += wc * box * lit * 3.2;
        m *= 1.0 - box * (1.0 - lit) * 0.6;
    }
    // 엔진: 뒤를 향한 면의 맨 끝만 파랗게 탄다 (번져 하얗게 날아가지 않게 세기를 낮게)
    float stern = smoothstep(sx * 0.86, sx * 0.98, oPos.x);
    glow += vec3(0.25, 0.55, 1.3) * stern * smoothstep(0.3, 0.8, n.x) * 3.5;
    return m;
}

void main()
{
    if (pattern == 8) {
        vec3 d = normalize(wPos - viewPos);
        vec3 c = spaceView(d);
        // 힘장: 옅은 파랑 + 가로 결 + 육각 격자 + 입구 가장자리 빛
        vec2 p = oPos.xy + vec2(0.0, objScale.y * 0.5);
        float edge = min(min(p.x + objScale.x * 0.5, objScale.x * 0.5 - p.x), min(p.y, objScale.y - p.y));
        vec2 h = vec2(p.x / 1.732, p.y) / 2.5;
        vec2 g = abs(fract(h + vec2(0.5 * floor(mod(h.y, 2.0)), 0.0)) - 0.5);
        float hex = smoothstep(0.46, 0.5, max(g.x, g.y));
        float band = 0.5 + 0.5 * sin(p.y * 0.9 + noise(vec2(p.x * 0.05, p.y * 0.1)) * 6.0);
        float field = clamp(texScale, 0.0, 1.0);                           // room_01.cpp: 입구를 열면 0 (힘장 꺼짐)
        c += vec3(0.37, 0.78, 1.0) * (0.04 + 0.05 * band + 0.10 * hex) * field + vec3(0.37, 0.78, 1.0) * 0.8 * exp(-edge * 0.6) * field;
        c += vec3(1.0, 0.15, 0.08) * 0.9 * exp(-edge * 0.4) * (1.0 - field);   // 열림: 가장자리 빨간 경고 빛
        outColor = vec4(c, 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    if (pattern == 12) {
        // 빛줄기 판 (반투명 패스, 셰이더 알파로 섞인다): h 1 = 위(등). 위는 좁고 밝게, 아래로 넓고 옅게, 판 가장자리는 부드럽게
        //   판을 옆에서 보면(시선과 나란) 지우고, 카메라가 빛줄기 안에 들어가면 가까운 부분은 지운다
        float h = clamp(oPos.y / objScale.y + 0.5, 0.0, 1.0);
        float lat = objScale.x > objScale.z ? oPos.x / (objScale.x * 0.5) : oPos.z / (objScale.z * 0.5);
        float r = abs(lat) / mix(1.0, 0.15, h);
        float core = pow(max(1.0 - r * r, 0.0), 2.0);
        float vert = pow(h, 1.8) * smoothstep(0.0, 0.25, h) * smoothstep(1.0, 0.985, h);
        vec3 N = normalize(wNormal), V = normalize(viewPos - wPos);
        float face = smoothstep(0.1, 0.5, abs(dot(N, V)));
        float near = smoothstep(4.0, 20.0, length(viewPos - wPos));
        float drift = 0.85 + 0.15 * noise(vec2(lat * 3.0, oPos.y * 0.05 - viewPos.y * 0.0));   // 먼지 결
        outColor = vec4(objColor * 2.2, clamp(core * vert * face * near * drift * 0.09, 0.0, 1.0));
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    sceneMain();
    // 기본 안개 걷기 → 옅고 어두운 안개
    float dist = length(viewPos - wPos);
    float f0 = 1.0 - exp(-fogDensity * dist);
    vec3 c = (outColor.rgb - fogColor * f0) / max(1.0 - f0, 0.08);
    c *= 0.75;                                                             // 어둡게: 빛은 등·작업등이 낸다
    float em = emissive;
    if (pattern == 5 && texLayer > 0) {                                     // 함선 선체
        vec3 hg;
        c *= hullDetail(texLayer, texScale, hg) * 1.25;                    // 회색 선체를 조금 밝게 (판 무늬가 보이게)
        c += hg;
        em = max(em, clamp(max(hg.r, max(hg.g, hg.b)) * 0.8, 0.0, 1.0));
    }
    float mark = 0.0;
    if (pattern == 11 && oNormal.y > 0.5) {                                 // 갑판: 강판 무늬 + 칠한 표시 (빛 세기는 바닥 밝기에서)
        vec3 mcol;
        float lit = dot(c, vec3(0.299, 0.587, 0.114)) / 0.08;
        c *= deckDetail(oPos.xz, mark, mcol);
        c = mix(c, mcol * lit * 0.08 * 2.5, mark);
    }
    // 안개 색: 바닥 높이(지금 중력 기준 위 = 월드 y)로 섞는다. 방이 돌아도 지금 바닥에서 위로 밝아진다
    float hy = clamp((wPos.y - (viewPos.y - 60.0)) / 200.0, 0.0, 1.0);
    c = mix(c, mix(HAZE_LO, HAZE_HI, hy), 1.0 - exp(-fogDensity * 0.7 * dist));
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    // 바깥 벽(무늬 1, addRoomShell)은 엔진이 면마다 다른 색을 섞어서 채도를 다 뺀다
    vec3 cool = mix(vec3(l), c, pattern == 1 ? 0.0 : pattern == 11 ? 0.8 * mark : 0.4) * vec3(0.84, 0.93, 1.08) * 0.85;
    outColor.rgb = mix(cool, c, clamp(em, 0.0, 1.0));
}
