#version 330 core
#include "scene_lib.glsl"
// 10번 방 성수동 (낮).
//   땅 메쉬(seongsu, levelmesh 무늬 8~12, objColor.r = 1): level_mesh.frag 조명 방식 0 과 같다 (텍스처 x 정점 음영 x 해·그림자)
//   브이월드 건물·항공사진 땅(objColor.r < 0.5): 실제 사진 그대로 (살짝 언샤프, 해는 약하게)
//   그 밖(모델·상자): sceneMain 의 짙은 기본 안개를 걷어내고 같은 옅은 낮 공기를 씌운다
in vec3 fVColor;

const vec3 HAZE = vec3(0.58, 0.64, 0.74);

vec3 airHaze(vec3 col)
{
    float d = length(wPos - viewPos);
    return mix(col, HAZE, (1.0 - exp(-d * 0.0016)) * 0.85);
}

vec3 toLin(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

void main()
{
    if (pattern >= 8 && pattern <= 12) {
        vec4 t = texture(modelColor, fUV);
        if (pattern == 9 && t.a < 0.5) discard;
        vec3 N = normalize(wNormal);
        if (!gl_FrontFacing) N = -N;
        vec3 L = normalize(sunDir);
        vec3 V = normalize(viewPos - wPos);
        float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
        if (objColor.r > 0.5) {
            // 땅 메쉬 (조명 방식 0)
            vec3 vc = dot(fVColor, fVColor) < 1e-6 ? vec3(1.0) : fVColor;
            vec3 col = toLin(t.rgb * vc) * (0.66 + 0.46 * lit);
            outColor = vec4(airHaze(col), alpha);
        } else {
            // 브이월드 건물·항공사진 땅: 실제 사진 그대로 + 살짝 언샤프 (사진에 그늘이 이미 있어 해는 약하게)
            vec3 photo = t.rgb + (t.rgb - textureLod(modelColor, fUV, 2.0).rgb) * 0.45;
            vec3 col = toLin(clamp(photo, 0.0, 1.0)) * (0.82 + 0.3 * lit);
            outColor = vec4(airHaze(col), alpha);
        }
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 의 안개를 걷어낸 색
    outColor.rgb = airHaze(col);
}
