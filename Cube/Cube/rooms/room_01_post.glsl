#version 330 core
#include "composite_lib.glsl"
// 1번 방 격납고 후처리: 참고 스틸 (어두운 청회색 격납고, 천장 등에서 내려오는 빛줄기, 깊이 따라 짙어지는 푸른 안개,
//   하얗게 번지는 조명, 주황 작업등만 따뜻하게). ST_REAL 기본 합성을 바탕으로 덧붙였다
//   1) 대기 안개: 선형 깊이로 멀수록 옅은 청회색, 화면 위쪽(천장 빛)일수록 밝게
//   2) 빛줄기: 블룸을 화면 위쪽에서 아래로 끌어내린 세로 흐림 (아래로 조금 퍼짐). 공기 깊이만큼 짙다
//   3) 블룸 크게 + 살짝 청록, 4) 색: 어두운 곳 청록, 중간 청회색, 밝은 곳 거의 흰색. 주황 계열은 채도 유지
//   5) FXAA, 비네트, 아주 옅은 입자. 불릿타임·피격·화면 전환은 기본과 같게

const vec3 HAZE_LO = vec3(0.010, 0.022, 0.040), HAZE_HI = vec3(0.09, 0.14, 0.21);

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

// 빛줄기: 이미 흐린 블룸(반 해상도)을 화면 위쪽에서 아래로 끌어내린다. 블룸이 부드러워 픽셀마다 흔들 필요가 없다 (지글거림 없음)
//   위로 갈수록 가로로 조금씩 벌려 아래로 퍼지는 원뿔처럼 보이게
vec3 shafts(vec2 p)
{
    vec3 acc = vec3(0.0);
    float w = 1.0, wsum = 0.0;
    for (int i = 1; i <= 40; ++i) {
        float t = float(i) * 0.0125;
        vec2 q = vec2(0.5 + (p.x - 0.5) * (1.0 - t * 0.25), p.y + t);   // 위쪽 (uv.y 1 = 화면 위)
        if (q.y > 1.0) break;
        acc += texture(bloomTex, q).rgb * w;
        wsum += w;
        w *= 0.955;
    }
    return acc * 0.06;                                               // 누적 (평균이면 작은 등의 빛이 묽어진다)
}

// FXAA: 장면에 안티에일리어싱이 없어 가는 철골·난간 모서리가 깨진다. 톤 매핑한 밝기로 모서리 방향을 찾아 그 방향으로 섞는다
float tl(vec3 c) { return luma(aces(c)); }
vec3 fxaa(vec2 p)
{
    vec3 cM = texture(sceneTex, p).rgb;
    float lNW = tl(texture(sceneTex, p + vec2(-1.0, -1.0) * texel).rgb), lNE = tl(texture(sceneTex, p + vec2(1.0, -1.0) * texel).rgb);
    float lSW = tl(texture(sceneTex, p + vec2(-1.0, 1.0) * texel).rgb), lSE = tl(texture(sceneTex, p + vec2(1.0, 1.0) * texel).rgb);
    float lM = tl(cM);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE))), lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    if (lMax - lMin < 0.03) return cM;
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
    float red = max((lNW + lNE + lSW + lSE) * 0.03125, 1.0 / 128.0);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + red), -8.0, 8.0) * texel;
    vec3 A = 0.5 * (texture(sceneTex, p + dir * (1.0 / 3.0 - 0.5)).rgb + texture(sceneTex, p + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 B = A * 0.5 + 0.25 * (texture(sceneTex, p - dir * 0.5).rgb + texture(sceneTex, p + dir * 0.5).rgb);
    float lB = tl(B);
    return (lB < lMin || lB > lMax) ? A : B;
}

void main()
{
    vec2 dir = uv - 0.5;
    vec3 col = fxaa(uv);
    float ca = focus * 0.004 + hurt * 0.008;                         // 색수차는 불릿타임·피격 때만 (평소엔 모서리를 더 지글거리게 한다)
    if (ca > 0.0) {
        col.r = texture(sceneTex, uv + dir * ca).r;
        col.b = texture(sceneTex, uv - dir * ca).b;
    }
    float d = texture(normalTex, uv).a;                              // 선형 깊이 / farPlane (우주 판·하늘은 거의 1)

    // 1) 대기 안개
    float air = 1.0 - exp(-d * farPlane * 0.0085);
    vec3 haze = mix(HAZE_LO, HAZE_HI, smoothstep(0.15, 1.0, uv.y));
    col = mix(col, haze, air * 0.3);

    // 2) 빛줄기 (공기 깊이만큼)
    col += shafts(uv) * vec3(0.80, 0.92, 1.05) * (0.3 + 0.7 * air);

    // 3) 블룸: 크게, 살짝 차갑게
    vec3 bloom = texture(bloomTex, uv).rgb;
    col += bloom * vec3(0.9, 1.0, 1.1) * 1.6;

    col = aces(col * 0.85);
    col = pow(col, vec3(1.65));                                       // 검정을 깊게 (참고 스틸의 큰 대비)

    // 4) 색: 따뜻한 색(주황 작업등)은 지키고 나머지는 청회색으로 모은다
    float l = luma(col);
    float warm = smoothstep(0.08, 0.25, col.r - col.b) * smoothstep(0.03, 0.15, l);
    vec3 cool = vec3(l) * mix(vec3(0.42, 0.72, 1.25), vec3(0.85, 0.97, 1.12), smoothstep(0.2, 0.85, l));
    col = mix(cool, mix(vec3(l), col, 1.25), warm);
    col += vec3(0.002, 0.006, 0.012);                                // 검정에 아주 옅은 파랑

    // 5) 불릿타임 흑백, 비네트, 피격, 입자, 화면 전환
    float lum = luma(col);
    col = mix(col, vec3(lum) * vec3(0.82, 0.95, 1.12), focus * 0.6);
    float v = smoothstep(0.9, 0.2, length(dir * vec2(1.0, 0.85)));
    col *= mix(1.0, v, 0.45 + focus * 0.45);
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - v) * 0.9);
    col += (hash(uv * 900.0 + time) - 0.5) * 0.006;                // 필름 입자는 아주 옅게
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    FragColor = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
