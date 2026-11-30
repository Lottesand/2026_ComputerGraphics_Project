#version 330 core
#include "scene_lib.glsl"
// 16번 방(마리오 64 성 마당): 무늬 8~10 은 원작 레벨 메쉬. 원작 화면 그대로 보이게:
//   색 = N64 텍스처(modelColor, fUV) x 원작 정점 음영(fVColor). 텍스처는 sRGB 값 그대로라 선형으로 바꿔 두면
//   마지막 감마(1/2.2)를 거쳐 원래 색이 된다. 우리 해는 그림자와 면 방향 음영만 살짝 (안개·툰·외곽선 없음, 방 스타일 FLAT)
// 8 불투명, 9 잎·깃발(알파 잘라냄), 10 해자 물(반투명, room_16.cpp 가 섞어서 그린다). 그 밖의 물체는 기본 셰이더 그대로
in vec3 fVColor;

void main()
{
    if (pattern < 8 || pattern > 10) { sceneMain(); return; }
    vec4 t = texture(modelColor, fUV);
    if (pattern == 9 && t.a < 0.5) discard;
    vec3 N = normalize(wNormal);
    if (!gl_FrontFacing) N = -N;            // 나무 판처럼 양면으로 보이는 면
    vec3 L = normalize(sunDir);
    vec3 base = pow(t.rgb * fVColor, vec3(2.2));
    float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
    vec3 col = base * (0.66 + 0.46 * lit);  // 해를 받는 평평한 땅 ≈ 1 (원래 밝기), 그림자 속 0.66
    outColor = vec4(col, pattern == 10 ? 0.6 : alpha);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
