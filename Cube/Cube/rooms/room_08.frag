#version 330 core
#include "scene_lib.glsl"
// 8번 방(도서관): 유리 지붕(무늬 8)과 위쪽이 유리창인 벽(무늬 9)으로 들어오는 부드러운 낮빛, 옅은 연두빛
void main()
{
    sceneMain();
    vec3 sky = vec3(0.86, 0.95, 1.0) * 1.15;
    vec3 frame = vec3(0.42, 0.5, 0.43);
    if (pattern == 8) {             // 유리 지붕: 창살 격자 사이로 하늘빛
        vec2 g = abs(fract(oPos.xz / 7.5) - 0.5);
        float mull = smoothstep(0.43, 0.47, max(g.x, g.y));
        outColor.rgb = mix(sky, frame, mull);
    } else if (pattern == 9) {      // 벽: 아래는 콘크리트, 위쪽 절반은 세로 핀이 있는 유리창
        float y = oPos.y / objScale.y + 0.5;
        float u = abs(oNormal.x) > 0.5 ? oPos.z : oPos.x;
        float fin = smoothstep(0.4, 0.46, abs(fract(u / 3.0) - 0.5));
        float band = smoothstep(0.44, 0.48, abs(fract(y * 18.0) - 0.5));
        vec3 win = mix(sky * mix(0.75, 1.0, y), frame, max(fin, band));
        vec3 conc = vec3(dot(outColor.rgb, vec3(0.333))) * vec3(0.95, 0.97, 0.92);    // 아래쪽 콘크리트는 무채색 (주변광의 붉은 기 제거)
        outColor.rgb = mix(conc, win, smoothstep(0.4, 0.41, y));
    } else {
        outColor.rgb *= vec3(0.98, 1.02, 0.97);     // 유리를 거친 빛: 아주 옅은 연두
    }
}
