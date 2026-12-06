#version 330 core
#include "scene_lib.glsl"
// 통째로 가져온 레벨 메쉬(levelmesh.cpp, 방 15 칼바람·16 마리오 64 성)의 장면 셰이더: 무늬 8~12. 원작 화면 그대로 보이게:
//   색 = N64 텍스처(modelColor, fUV) x 원작 정점 음영(fVColor). 텍스처는 sRGB 값 그대로라 선형으로 바꿔 두면
//   마지막 감마(1/2.2)를 거쳐 원래 색이 된다. 우리 해는 그림자와 면 방향 음영만 살짝 (안개·툰·외곽선 없음, 방 스타일 FLAT)
// 8 불투명, 9 잎·깃발(알파 잘라냄), 10 물, 11 반투명(빛줄기), 12 그림자 판, 13 칼바람 하늘 돔, 14 지옥 하늘 돔,
// 15 킹스 로우 밤 하늘 돔, 16 일리오스 저녁 하늘 돔 (10~12 는 levelmesh.cpp 가 섞어서 그린다). 그 밖의 물체는 기본 셰이더 그대로
// objColor.g = 조명 방식: 0 원작 정점 음영, 1 오버워치 밤, 2 오버워치 저녁 (노멀맵 modelNormal, 발광 modelOrm 자리)
in vec3 fVColor;
uniform bool interiorOn = false;     // 건물 속 가리기 (rooms/ow_interior.h, 방 12)
uniform sampler3D interiorVox;       // 방 좌표 1m 칸 충돌 점유
uniform mat4 interiorXf;             // 월드 → 방 좌표
uniform vec3 interiorLo, interiorN;  // 격자 시작(방 좌표)·칸 수
float vox(vec3 rp) { return texture(interiorVox, (rp - interiorLo) / interiorN).r; }
bool voxHit(vec3 p, vec3 d) { for (int i = 1; i <= 6; ++i) if (vox(p + d * (float(i) * 1.35)) > 0.5) return true; return false; }

void main()
{
    if (pattern == 13) {
        // 칼바람 하늘 돔 (room_15.cpp): 보는 방향으로 색을 정한다. 차가운 남색 하늘, 눈구름, 옅은 오로라, 지평선 아래는 어두운 나락
        vec3 d = normalize(wPos - viewPos);
        float h = d.y;
        vec3 zen = vec3(0.05, 0.09, 0.20), hor = vec3(0.42, 0.58, 0.70), abyssC = vec3(0.03, 0.05, 0.09);
        vec3 c = h > 0.0 ? mix(hor, zen, pow(h, 0.55)) : mix(hor * 0.55, abyssC, pow(-h, 0.5));
        vec2 q = d.xz / max(h + 0.25, 0.08) * 1.6;      // 하늘을 평면에 펼쳐 구름 무늬 (지평선 쪽은 길게 늘어남)
        float n = 0.0, amp = 0.5;
        for (int i = 0; i < 5; ++i) { n += noise(q) * amp; q = q * 2.03 + vec2(1.7, 9.2); amp *= 0.5; }
        float cloud = smoothstep(0.45, 0.85, n) * smoothstep(-0.1, 0.25, h);
        c = mix(c, vec3(0.78, 0.86, 0.94), cloud * 0.75);
        float band = sin(atan(d.z, d.x) * 3.0 + n * 4.0) * 0.5 + 0.5;
        float aur = smoothstep(0.25, 0.45, h) * smoothstep(0.75, 0.5, h) * pow(band, 6.0) * (1.0 - cloud);
        c += vec3(0.15, 0.75, 0.6) * aur * 0.35;
        outColor = vec4(pow(c, vec3(2.2)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 14) {
        // 지옥 하늘 돔 (room_00.cpp): 검붉은 하늘에 붉은 연기가 소용돌이치고, 작은 불티가 점점이 빛난다
        vec3 d = normalize(wPos - viewPos);
        float h = d.y;
        vec3 c = mix(vec3(0.55, 0.12, 0.04), vec3(0.16, 0.02, 0.02), smoothstep(-0.2, 0.8, h));
        c = mix(c, vec3(0.08, 0.01, 0.01), smoothstep(-0.1, -0.7, h));
        vec2 q = vec2(atan(d.z, d.x) * 2.0, h * 4.0);
        float n = 0.0, amp = 0.5;
        for (int i = 0; i < 5; ++i) { n += noise(q * 1.7) * amp; q = q * 2.1 + vec2(3.1, 1.3); amp *= 0.5; }
        c = mix(c, vec3(0.75, 0.22, 0.06), smoothstep(0.5, 0.9, n) * 0.6);
        vec2 g = vec2(atan(d.z, d.x), asin(clamp(h, -1.0, 1.0))) * 60.0;
        float ember = step(0.985, hash(floor(g))) * smoothstep(0.35, 0.0, length(fract(g) - 0.5));
        c += vec3(1.0, 0.55, 0.15) * ember * 1.5;
        outColor = vec4(pow(c, vec3(2.2)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 15) {
        // 킹스 로우 밤 하늘 돔 (room_12.cpp): 짙은 남색, 지평선은 도시 불빛에 물든 보라·주황 안개, 별, 달 둘레의 흐린 빛, 옅은 구름
        vec3 d = normalize(wPos - viewPos);
        float h = d.y;
        vec3 c = mix(vec3(0.16, 0.13, 0.20), vec3(0.015, 0.025, 0.07), smoothstep(-0.05, 0.6, h));
        c += vec3(0.35, 0.18, 0.08) * exp(-max(h, 0.0) * 14.0) * 0.5;      // 도시 불빛 안개
        if (h < 0.0) c = mix(c, vec3(0.02, 0.02, 0.035), smoothstep(0.0, -0.4, h));
        vec2 g = vec2(atan(d.z, d.x), asin(clamp(h, -1.0, 1.0))) * 90.0;
        float star = step(0.992, hash(floor(g))) * smoothstep(0.4, 0.0, length(fract(g) - 0.5)) * smoothstep(0.05, 0.3, h);
        c += vec3(0.8, 0.85, 1.0) * star;
        vec3 moon = normalize(sunDir);
        float md = dot(d, moon);
        c += vec3(0.25, 0.3, 0.45) * pow(max(md, 0.0), 40.0) + vec3(0.9, 0.92, 1.0) * smoothstep(0.9993, 0.9996, md);
        vec2 q = d.xz / max(h + 0.2, 0.08) * 1.3 + vec2(0.0, 4.0);
        float n = 0.0, amp = 0.5;
        for (int i = 0; i < 5; ++i) { n += noise(q) * amp; q = q * 2.03 + vec2(1.7, 9.2); amp *= 0.5; }
        c = mix(c, vec3(0.09, 0.09, 0.13), smoothstep(0.5, 0.85, n) * smoothstep(-0.05, 0.2, h) * 0.8);
        outColor = vec4(pow(c, vec3(2.2)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 16) {
        // 일리오스 저녁 하늘 돔 (room_19.cpp): 위는 맑은 파랑, 지평선은 주황·분홍 노을, 해 둘레 금빛, 높은 새털구름, 아래는 짙은 바다빛
        vec3 d = normalize(wPos - viewPos);
        float h = d.y;
        vec3 sunD = normalize(sunDir);
        float sd = max(dot(d, sunD), 0.0);
        vec3 c = mix(vec3(0.98, 0.62, 0.42), vec3(0.22, 0.42, 0.72), smoothstep(-0.02, 0.55, h));
        c = mix(c, vec3(0.95, 0.55, 0.55), exp(-abs(h) * 9.0) * 0.35 * (1.0 - sd));
        c += vec3(1.0, 0.7, 0.35) * pow(sd, 8.0) * 0.6 + vec3(1.0, 0.95, 0.8) * smoothstep(0.9985, 0.9992, sd) * 2.0;
        if (h < 0.0) c = mix(c, vec3(0.12, 0.28, 0.42), smoothstep(0.0, -0.25, h));      // 에게해
        vec2 q = d.xz / max(h + 0.15, 0.06) * vec2(0.8, 2.4);
        float n = 0.0, amp = 0.5;
        for (int i = 0; i < 5; ++i) { n += noise(q) * amp; q = q * 2.07 + vec2(5.3, 2.1); amp *= 0.5; }
        float cl = smoothstep(0.55, 0.9, n) * smoothstep(0.0, 0.2, h);
        c = mix(c, mix(vec3(1.0, 0.78, 0.65), vec3(1.0, 0.9, 0.75), pow(sd, 4.0)), cl * 0.7);
        outColor = vec4(pow(c, vec3(2.2)), 1.0);
        outNormal = vec4(0.5, 0.5, 1.0, 0.998);
        return;
    }
    if (pattern == 18) {
        // 오버워치 출발 지점 문 장벽 (rooms/ow_barrier.h): 진영색 반투명 막에 육각 격자, 가장자리 빛, 위로 흐르는 일렁임.
        // oPos = 판 안의 미터 좌표 (x 길이, y 높이), objScale = 판 크기, texScale 자리 = 시간
        float t = texScale;
        vec2 uv = oPos.xy / 1.6;
        vec2 r = vec2(1.0, 1.7320508), h = r * 0.5;
        vec2 ga = mod(uv, r) - h, gb = mod(uv - h, r) - h;
        vec2 gv = dot(ga, ga) < dot(gb, gb) ? ga : gb;
        vec2 ap = abs(gv);
        float hd = max(dot(ap, vec2(0.5, 0.8660254)), ap.x);       // 육각 중심에서 거리 (가장자리 0.5)
        float w = fwidth(hd);
        float line = smoothstep(0.5 - max(0.05, 2.0 * w), 0.5 - 0.5 * w, hd) / (1.0 + w * 25.0);   // 멀면 선을 흐리게 (계단·물결 무늬 방지)
        float cellPulse = pow(0.5 + 0.5 * sin(t * 1.3 + hash(floor(uv - gv + 0.5)) * 6.283), 6.0);
        float wave = 0.5 + 0.5 * sin(oPos.y * 0.55 - t * 1.6 + oPos.x * 0.12);
        vec2 toEdge = objScale.xy * 0.5 - abs(oPos.xy);
        float edge = exp(-toEdge.y * 1.4) + 0.2 * exp(-toEdge.x * 2.0);    // 판 이음매(세로 가장자리)는 약하게: 이어진 판이 한 장으로 보이게
        float fade = smoothstep(0.0, 2.5, objScale.y * 0.5 - oPos.y + 0.0) * 0.6 + 0.4;   // 위쪽 끝은 살짝 흐리게
        vec3 V = normalize(viewPos - wPos);
        float fr = pow(1.0 - abs(dot(normalize(wNormal), V)), 2.0);
        vec3 tc = objColor;
        vec3 col = tc * (0.15 + line * (0.9 + 0.6 * wave) + cellPulse * 0.35 + fr * 0.4) + mix(tc, vec3(1.0), 0.5) * edge * 1.6;
        float a = clamp((0.06 + line * (0.28 + 0.18 * wave) + cellPulse * 0.08 + fr * 0.2) * fade + edge * 0.55, 0.0, 0.85);
        outColor = vec4(col, a);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    if ((pattern < 8 || pattern > 12) && pattern != 17) { sceneMain(); return; }
    vec4 t = texture(modelColor, fUV);
    if (pattern == 9 && t.a < 0.5) discard;
    vec3 N = normalize(wNormal);
    if (!gl_FrontFacing) N = -N;            // 나무 판처럼 양면으로 보이는 면
    vec3 L = normalize(sunDir);
    if (objColor.g > 0.5) {
        // 오버워치 (방 12 밤, 19 저녁): 구운 조명이 없어 우리가 비춘다. 해(달) + 그림자 + 하늘·땅 반구 빛 + 노멀맵 + 발광 + 가까운 등불.
        //   AO 텍스처는 두 번째 UV 용이라 쓰지 않는다. 밝은 곳이 하얗게 날지 않게 부드러운 톤 곡선 (방 스타일 FLAT 은 톤 보정이 없다)
        bool night = objColor.g < 1.5;
        // 원작 킹스 로우 밤은 꽤 밝은 푸른 달빛 + 주황 가로등, 일리오스 저녁은 따뜻한 노을빛 + 푸른 하늘빛
        vec3 sunC = night ? vec3(0.5, 0.62, 1.0) * 1.1 : vec3(1.0, 0.74, 0.5) * 2.3;
        vec3 skyC = night ? vec3(0.16, 0.2, 0.34) : vec3(0.36, 0.42, 0.58);
        vec3 gndC = night ? vec3(0.09, 0.08, 0.08) : vec3(0.34, 0.25, 0.17);
        vec3 tn = texture(modelNormal, fUV).xyz * 2.0 - 1.0;
        tn.y = -tn.y;           // 굽는 도구가 v 를 뒤집었다 (OpenGL 노멀은 원래 v 위쪽이 +y)
        tn.xy *= 0.55;          // 노멀맵을 약하게: 멀리서 벽돌·돌 무늬가 점점이 반짝이는 노이즈처럼 보인다 (원작은 TAA 로 뭉갠다)
        tn = normalize(tn);
        // 접선 틀은 화면 미분으로 (정점에 접선이 없다)
        vec3 dp1 = dFdx(wPos), dp2 = dFdy(wPos);
        vec2 du1 = dFdx(fUV), du2 = dFdy(fUV);
        vec3 p2 = cross(dp2, N), p1 = cross(N, dp1);
        vec3 Tg = p2 * du1.x + p1 * du2.x, Bg = p2 * du1.y + p1 * du2.y;
        float im = inversesqrt(max(max(dot(Tg, Tg), dot(Bg, Bg)), 1e-20));
        vec3 Nm = normalize(mat3(Tg * im, Bg * im, N) * tn);
        if (dot(Nm, Nm) < 0.5 || any(isnan(Nm))) Nm = N;
        vec3 base = pow(t.rgb, vec3(2.2));
        float sh = shadowFactor(N, L);
        float nl = max(dot(Nm, L), 0.0) * sh;
        vec3 col = base * (sunC * nl + mix(gndC, skyC, Nm.y * 0.5 + 0.5));
        vec3 V = normalize(viewPos - wPos);
        col += sunC * pow(max(dot(Nm, normalize(L + V)), 0.0), 24.0) * 0.04 * sh;     // 반짝임은 약하게 (노멀맵과 겹쳐 지글거림)
        for (int i = 0; i < numLights; ++i) {
            vec3 dl = lightPos[i] - wPos;
            float dd = length(dl);
            if (dd > lightRange[i]) continue;
            float fall = clamp(1.0 - pow(dd / lightRange[i], 2.0), 0.0, 1.0);
            col += base * lightCol[i] * fall * fall / (1.0 + 0.02 * dd * dd) * max(dot(Nm, dl / dd), 0.0);
        }
        col += pow(texture(modelOrm, fUV).rgb, vec3(2.2)) * (night ? 3.0 : 1.6);     // 발광 (창문, 등불, 간판)
        if (interiorOn) {
            // 창 너머 건물 속 (rooms/ow_interior.h): 원작은 창 뒤에 검은 가림판을 두는데 뽑을 때 빠져서 엉성한 속이 보인다.
            // 면에서 법선 쪽으로 0.6m 나간 자리가 천장 아래이고, 카메라와의 사이에 벽이 있으면(창 구멍 너머) 건물 속 → 어둡게, 몇 칸은 불 켠 방처럼
            vec3 rp = vec3(interiorXf * vec4(wPos, 1.0));
            vec3 rn = normalize(mat3(interiorXf) * N);
            vec3 p0 = rp + rn * 0.6;
            // 카메라 쪽으로 되짚어 가다 벽(막힌 칸)을 지나면 창 구멍 너머로 보이는 면이다. 천장까지 있으면 건물 속
            vec3 cam = vec3(interiorXf * vec4(viewPos, 1.0));
            vec3 toCam = cam - p0;
            float camD = length(toCam);
            toCam /= max(camD, 1e-3);
            bool behindWall = false;
            for (int i = 1; i <= 16 && !behindWall; ++i) {
                float d = float(i) * 0.7;
                if (d > camD - 0.5) break;
                behindWall = vox(p0 + toCam * d) > 0.5;
            }
            bool inside = vox(p0) < 0.5 && behindWall && voxHit(p0, vec3(0, 1, 0));
            if (inside) {
                vec3 cell = floor(rp / vec3(6.0, 4.0, 6.0));
                float lit = step(0.75, hash(cell.xz + cell.y * 7.13));                // 넷에 하나쯤은 불 켠 방
                vec3 warm = vec3(1.0, 0.6, 0.28) * (0.08 + 0.06 * hash(cell.zx + 3.1));
                col = col * 0.22 + base * warm * lit * 2.0 + warm * lit * 0.12;     // 잘못 잡힌 바깥 구석도 너무 튀지 않게 0.22
            }
        }
        float fogT = 1.0 - exp(-length(wPos - viewPos) * (night ? 0.004 : 0.003));
        col = mix(col, night ? vec3(0.025, 0.03, 0.06) : vec3(0.75, 0.58, 0.48), fogT * 0.6);
        if (style != ST_OW) col = col * (2.51 * col + 0.03) / (col * (2.43 * col + 0.59) + 0.14);     // ACES 근사 (OW 스타일은 합성에서 톤 매핑)
        float a = alpha;
        if (pattern == 11) a = t.a;
        if (pattern == 10) a = 0.6;
        if (pattern == 17) {
            // 유리 (오버워치 셰이더 38): 비스듬히 볼수록 하늘을 더 비추고(프레넬), 해 반짝임. 나머지는 뒤가 비친다
            float fr = 0.12 + 0.88 * pow(1.0 - abs(dot(N, V)), 4.0);
            vec3 refl = mix(gndC, skyC, reflect(-V, N).y * 0.5 + 0.5) * 1.6 + sunC * pow(max(dot(reflect(-L, N), V), 0.0), 120.0) * 2.0 * sh;
            col = mix(col * 0.35, refl, fr);
            a = clamp(0.22 + 0.6 * fr, 0.0, 0.9);
        }
        outColor = vec4(col, a);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    vec3 base = pow(t.rgb * fVColor, vec3(2.2));
    float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
    // objColor.r = 해를 얼마나 쓸지 (마당 1, 성 안 0: 지붕 그림자에 묻히지 않게 원작 음영만)
    vec3 col = base * mix(1.0, 0.66 + 0.46 * lit, objColor.r);   // 해를 받는 평평한 땅 ≈ 1 (원래 밝기), 그림자 속 0.66
    float a = alpha;
    if (pattern == 10) a = 0.6;                     // 물
    if (pattern == 11) a = t.a;                     // 창 빛줄기 등: 텍스처 알파 그대로
    if (pattern == 12) { col *= 0.2; a = 0.45; }    // 물체 밑 그림자 판 (원작은 정점 알파)
    if (pattern == 17) a = 0.3;                     // 유리
    outColor = vec4(col, a);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
