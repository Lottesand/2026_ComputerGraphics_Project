// 오버워치 실제 게임 화면 후처리 (방 12 킹스 로우, 19 일리오스): rooms/room_12_post.glsl, room_19_post.glsl 이 값을 정하고 #include 한다.
// composite_lib.glsl 의 STYLE_OW 기본(FXAA·AO·블룸·ACES) 위에 원작 화면에서 눈에 띄는 것들을 더했다:
//   1) 거리 대기 원근: 멀수록 맵 공기색으로 옅어지고 채도가 빠진다 (원작은 높이 안개 + 대기 산란)
//   2) 넓고 부드러운 블룸: 등불·창·간판·장벽 둘레에 큰 빛무리 (블룸 텍스처를 넓게 한 번 더 모은다)
//   3) 필름 톤: 노출 → ACES → 그늘을 살짝 들어 올리고(검정이 뭉개지지 않게) 대비 S 곡선
//   4) 색 나누기: 그늘은 맵 그늘색, 밝은 곳은 맵 빛색 (킹스 로우 남색·등불 주황, 일리오스 청록·금빛), 채도 올림
//   5) 선명하게: 밝기 언샤프 (원작 TAA 뒤 샤픈), 6) 약한 비네트, 7) 하늘 띠 없애는 디더
// 쓰기 전에 정할 값:
//   PP_EXPOSURE, PP_BLOOM, PP_BLOOM_WIDE, PP_FOG_COL, PP_FOG_DENS, PP_FOG_MAX, PP_LIFT, PP_CONTRAST, PP_SAT,
//   PP_SHADOW_TINT, PP_LIGHT_TINT, PP_SHARP, PP_VIGNETTE
#include "composite_lib.glsl"

vec3 ppFxaa()
{
    vec3 cM = texture(sceneTex, uv).rgb;
    float lNW = owLuma(texture(sceneTex, uv + vec2(-1.0, -1.0) * texel).rgb), lNE = owLuma(texture(sceneTex, uv + vec2(1.0, -1.0) * texel).rgb);
    float lSW = owLuma(texture(sceneTex, uv + vec2(-1.0, 1.0) * texel).rgb), lSE = owLuma(texture(sceneTex, uv + vec2(1.0, 1.0) * texel).rgb);
    float lM = owLuma(cM);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE))), lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    vec3 col = cM;
    if (lMax - lMin > 0.04) {
        vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
        float red = max((lNW + lNE + lSW + lSE) * 0.03125, 1.0 / 128.0);
        dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + red), -8.0, 8.0) * texel;
        vec3 A = 0.5 * (texture(sceneTex, uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(sceneTex, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
        vec3 B = A * 0.5 + 0.25 * (texture(sceneTex, uv - dir * 0.5).rgb + texture(sceneTex, uv + dir * 0.5).rgb);
        float lB = owLuma(B);
        col = (lB < lMin || lB > lMax) ? A : B;
    }
    // 언샤프: 십자 이웃 평균보다 밝으면 더 밝게 (모서리에서만 효과, 평평한 면은 그대로)
    vec3 nb = 0.25 * (texture(sceneTex, uv + vec2(1.0, 0.0) * texel).rgb + texture(sceneTex, uv - vec2(1.0, 0.0) * texel).rgb +
                      texture(sceneTex, uv + vec2(0.0, 1.0) * texel).rgb + texture(sceneTex, uv - vec2(0.0, 1.0) * texel).rgb);
    col = max(col + (col - nb) * PP_SHARP, vec3(0.0));
    return col;
}

// 블룸 텍스처를 넓게 한 번 더 모은다 (8방향 2고리): 원작의 큰 빛무리
vec3 ppWideBloom()
{
    vec3 b = texture(bloomTex, uv).rgb * PP_BLOOM;
    vec3 w = vec3(0.0);
    for (int i = 0; i < 8; ++i) {
        float a = float(i) * 0.785398 + 0.39;
        vec2 d = vec2(cos(a), sin(a) * aspect) * 0.018;
        w += texture(bloomTex, uv + d).rgb + texture(bloomTex, uv + d * 2.2).rgb * 0.6;
    }
    return b + w / 12.8 * PP_BLOOM_WIDE;
}

void main()
{
    vec3 col = ppFxaa();
    vec4 nd = texture(normalTex, uv);
    bool sky = nd.a > 0.99;
    if (!sky) col *= owAO(uv);
    col += ppWideBloom();
    // 1) 대기 원근 (톤 매핑 전, 선형 HDR). 하늘은 하늘 돔이 이미 그렸다
    if (!sky) {
        float dist = nd.a * farPlane;
        float f = (1.0 - exp(-dist * PP_FOG_DENS)) * PP_FOG_MAX;
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col = mix(col, mix(vec3(l), col, 0.75), f);         // 멀면 채도 빠짐
        col = mix(col, PP_FOG_COL, f);
    }
    // 3) 필름 톤
    col = aces(col * PP_EXPOSURE);
    col = PP_LIFT + col * (1.0 - PP_LIFT);
    col = mix(col, col * col * (3.0 - 2.0 * col), PP_CONTRAST);     // S 곡선
    // 4) 색 나누기 + 채도
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col *= mix(PP_SHADOW_TINT, PP_LIGHT_TINT, smoothstep(0.08, 0.7, l));
    l = dot(col, vec3(0.299, 0.587, 0.114));
    col = clamp(mix(vec3(l), col, PP_SAT), 0.0, 1.0);
    // 6) 비네트, 피격, 방 넘어갈 때 덮는 색
    float vf = smoothstep(0.95, 0.3, length((uv - 0.5) * vec2(aspect * 0.75, 1.0)));
    col *= mix(1.0 - PP_VIGNETTE, 1.0, vf);
    col = mix(col, vec3(0.65, 0.02, 0.02), hurt * (1.0 - vf) * 0.9);
    col = mix(col, fadeColor, clamp(fade, 0.0, 1.0));
    col = pow(col, vec3(1.0 / 2.2));
    col += (hash(gl_FragCoord.xy + fract(time) * 61.0) - 0.5) / 255.0;    // 7) 디더
    FragColor = vec4(col, 1.0);
}
