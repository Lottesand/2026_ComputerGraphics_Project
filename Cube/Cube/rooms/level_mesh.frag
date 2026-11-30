#version 330 core
#include "scene_lib.glsl"
// 통째로 가져온 레벨 메쉬(levelmesh.cpp, 방 15 칼바람·16 마리오 64 성)의 장면 셰이더: 무늬 8~12. 원작 화면 그대로 보이게:
//   색 = N64 텍스처(modelColor, fUV) x 원작 정점 음영(fVColor). 텍스처는 sRGB 값 그대로라 선형으로 바꿔 두면
//   마지막 감마(1/2.2)를 거쳐 원래 색이 된다. 우리 해는 그림자와 면 방향 음영만 살짝 (안개·툰·외곽선 없음, 방 스타일 FLAT)
// 8 불투명, 9 잎·깃발(알파 잘라냄), 10 물, 11 반투명(빛줄기), 12 그림자 판 (10~12 는 levelmesh.cpp 가 섞어서 그린다). 그 밖의 물체는 기본 셰이더 그대로
in vec3 fVColor;

void main()
{
    if (pattern < 8 || pattern > 12) { sceneMain(); return; }
    vec4 t = texture(modelColor, fUV);
    if (pattern == 9 && t.a < 0.5) discard;
    vec3 N = normalize(wNormal);
    if (!gl_FrontFacing) N = -N;            // 나무 판처럼 양면으로 보이는 면
    vec3 L = normalize(sunDir);
    vec3 base = pow(t.rgb * fVColor, vec3(2.2));
    float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
    // objColor.r = 해를 얼마나 쓸지 (마당 1, 성 안 0: 지붕 그림자에 묻히지 않게 원작 음영만)
    vec3 col = base * mix(1.0, 0.66 + 0.46 * lit, objColor.r);   // 해를 받는 평평한 땅 ≈ 1 (원래 밝기), 그림자 속 0.66
    float a = alpha;
    if (pattern == 10) a = 0.6;                     // 물
    if (pattern == 11) a = t.a;                     // 창 빛줄기 등: 텍스처 알파 그대로
    if (pattern == 12) { col *= 0.2; a = 0.45; }    // 물체 밑 그림자 판 (원작은 정점 알파)
    outColor = vec4(col, a);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
