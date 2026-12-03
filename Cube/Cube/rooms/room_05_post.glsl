#version 330 core
#include "composite_lib.glsl"
// 5번 방 후처리: 서든어택 웨어하우스 원작 스크린샷 톤 (assets/rooms/05/raw/refs, 사용자 제공 원작 실내 사진).
// 원작과 우리 화면(같은 구도)을 재서 맞췄다 (화면색, 감마 뒤):
//   밝기 하위 5% 0.05 / 중간 0.31 / 상위 5% 0.79 (우리 0.17 / 0.40 / 0.55 → 검정이 떠서 뿌옇다)
//   색: 그늘은 갈색(R 1.27 : B 0.75), 중간·밝은 곳은 누런 빛 (R 1.07 : B 0.88), 채도 0.08 (우리 0.05)
const float CURVE_G = 2.6;          // y = A x^G + B : (0.17 → 0.06), (0.40 → 0.33), (0.55 → 0.70)
const float CURVE_A = 3.27;
const float CURVE_B = 0.026;
const vec3 SHADOW_TINT = vec3(1.08, 0.99, 0.88);     // 잰 값(1.27 : 0.75)은 갈색 상자·지붕 몫이라 절반쯤만
const vec3 LIGHT_TINT = vec3(1.07, 1.03, 0.88);
const float SAT = 1.1;

void main()
{
    compositeMain();                                     // STYLE_OW 기본 (FXAA·AO·블룸·ACES) → 감마 뒤 화면색
    vec3 c = FragColor.rgb;
    float l0 = max(dot(c, vec3(0.299, 0.587, 0.114)), 1e-4);
    float l = CURVE_A * pow(l0, CURVE_G) + CURVE_B;          // 곡선은 밝기에만 (채널마다 걸면 색 차이가 2.6 제곱으로 커져 바닥이 주황이 된다)
    if (l > 0.8) l = 0.8 + 0.2 * (1.0 - exp(-(l - 0.8) / 0.2));   // 0.8 위는 부드럽게 눌러 날아가지 않게
    vec3 y = c * (l / l0);
    y *= mix(SHADOW_TINT, LIGHT_TINT, smoothstep(0.08, 0.6, l));
    y = mix(vec3(dot(y, vec3(0.299, 0.587, 0.114))), y, SAT);
    FragColor.rgb = mix(clamp(y, 0.0, 1.0), c, clamp(fade, 0.0, 1.0));   // 방 넘어갈 때 덮는 색은 그대로
}
