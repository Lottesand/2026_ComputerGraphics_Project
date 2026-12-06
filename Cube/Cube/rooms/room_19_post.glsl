#version 330 core
// 19번 방 후처리: 오버워치 일리오스 (저녁). 금빛 햇빛, 청록 그늘, 먼 곳은 바다빛 옅은 대기 (rooms/ow_post.glsl)
const float PP_EXPOSURE = 1.08;
const float PP_BLOOM = 0.4;
const float PP_BLOOM_WIDE = 0.45;
const vec3  PP_FOG_COL = vec3(0.62, 0.66, 0.78);
const float PP_FOG_DENS = 0.004;
const float PP_FOG_MAX = 0.35;
const float PP_LIFT = 0.02;
const float PP_CONTRAST = 0.45;
const float PP_SAT = 1.3;
const vec3  PP_SHADOW_TINT = vec3(0.90, 0.99, 1.10);
const vec3  PP_LIGHT_TINT = vec3(1.10, 1.02, 0.86);
const float PP_SHARP = 0.6;
const float PP_VIGNETTE = 0.12;
#include "rooms/ow_post.glsl"
