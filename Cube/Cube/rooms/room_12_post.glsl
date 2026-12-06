#version 330 core
// 12번 방 후처리: 오버워치 킹스 로우 (밤). 짙은 남색 그늘, 등불·창문의 주황 빛무리, 먼 곳은 남보라 안개 (rooms/ow_post.glsl)
const float PP_EXPOSURE = 1.4;
const float PP_BLOOM = 0.8;
const float PP_BLOOM_WIDE = 1.6;
const vec3  PP_FOG_COL = vec3(0.035, 0.045, 0.10);
const float PP_FOG_DENS = 0.006;
const float PP_FOG_MAX = 0.7;
const float PP_LIFT = 0.025;
const float PP_CONTRAST = 0.7;
const float PP_SAT = 1.45;
const vec3  PP_SHADOW_TINT = vec3(0.88, 0.96, 1.16);
const vec3  PP_LIGHT_TINT = vec3(1.20, 1.00, 0.76);
const float PP_SHARP = 0.9;
const float PP_VIGNETTE = 0.22;
#include "rooms/ow_post.glsl"
