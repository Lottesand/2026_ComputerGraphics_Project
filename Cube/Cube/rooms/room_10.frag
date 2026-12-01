#version 330 core
#include "scene_lib.glsl"
// 10번 방 성수동 (낮): 지도 메쉬(levelmesh 무늬 8~12)와 Meshy 모델(건물 프리팹·소품)이 같은 공기 속에 보이게.
//   지도 메쉬: rooms/level_mesh.frag 조명 방식 0 과 같다 (텍스처 x 정점 음영 x 해·그림자)
//   그 밖(모델·상자): sceneMain 의 짙은 기본 안개(324m 방에서 300m 면 70%)를 걷어내고
//   둘 다 같은 옅은 낮 공기(먼 곳이 하늘빛으로 흐려짐)를 씌운다. 안개 색 차이로 모델만 분홍빛으로 뜨던 것을 막는다
in vec3 fVColor;

const vec3 HAZE = vec3(0.58, 0.64, 0.74);

vec3 airHaze(vec3 col)
{
    float d = length(wPos - viewPos);
    return mix(col, HAZE, (1.0 - exp(-d * 0.0016)) * 0.85);
}

void main()
{
    if (pattern >= 8 && pattern <= 12) {
        vec4 t = texture(modelColor, fUV);
        if (pattern == 9 && t.a < 0.5) discard;
        vec3 N = normalize(wNormal);
        if (!gl_FrontFacing) N = -N;
        vec3 L = normalize(sunDir);
        vec3 vc = dot(fVColor, fVColor) < 1e-6 ? vec3(1.0) : fVColor;     // 작은 형식(정점색 없음, 브이월드 건물)은 0 으로 온다
        vec3 base = pow(t.rgb * vc, vec3(2.2));
        float lit = max(dot(N, L), 0.0) * shadowFactor(N, L);
        vec3 col = base * mix(1.0, 0.66 + 0.46 * lit, objColor.r);
        outColor = vec4(airHaze(col), alpha);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }
    sceneMain();
    float dist = length(viewPos - wPos);
    float f = 1.0 - exp(-fogDensity * dist);
    vec3 col = (outColor.rgb - fogColor * f) / max(1.0 - f, 0.1);     // sceneMain 의 안개를 걷어낸 색
    outColor.rgb = airHaze(col);
}
