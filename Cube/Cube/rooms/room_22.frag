#version 330 core
#include "scene_lib.glsl"
// 22번 방: 엔진 안개를 걷어 내고(먼 거리 안개는 room_22_post.glsl 이 따로), 바닥(타일 무늬 1 = 이 방에선 바닥뿐)을 잿빛 얕은 바다로
void main()
{
    sceneMain();
    // sceneMain 끝의 안개 mix 를 되돌린다 (같은 식)
    float fogD = fogDensity * (style == ST_NOIR ? 1.6 : (style == ST_NEON ? 0.5 : 1.0));
    vec3 fogC = style == ST_NEON ? vec3(0.02, 0.0, 0.05) : fogColor;
    float fog = 1.0 - exp(-fogD * length(viewPos - wPos));
    outColor.rgb = max((outColor.rgb - fogC * fog) / max(1.0 - fog, 0.05), 0.0);

    if (pattern == 8) {     // 판상 아파트 창: 3.2m x 2.9m 칸, 검은 창, 아주 가끔 하얗게 켜진 창. 윗면·아랫면은 민짜
        vec3 an = abs(oNormal);
        if (an.y > 0.5) return;
        vec2 q = an.x > 0.5 ? oPos.zy : oPos.xy;
        vec2 cell = floor(q / vec2(3.2, 2.9));
        vec2 f = fract(q / vec2(3.2, 2.9));
        float win = step(0.22, f.x) * step(f.x, 0.78) * step(0.3, f.y) * step(f.y, 0.8);
        float slab = 1.0 - smoothstep(0.0, 0.08, f.y);                       // 층 띠 (그늘)
        float h = fract(sin(dot(cell + floor(oPos.zx * 0.01) * 17.0, vec2(12.9898, 78.233))) * 43758.5453);
        vec3 c = outColor.rgb * (1.0 - 0.45 * slab);
        c = mix(c, h > 0.985 ? vec3(1.6) : vec3(0.012), win);
        outColor.rgb = c;
        return;
    }
    if (pattern != 1) return;
    vec3 N = normalize(wNormal);
    vec3 V = normalize(viewPos - wPos);
    vec2 q = wPos.xz + wPos.y;                                       // 큐브가 돌아도 바닥 면 위 좌표가 되게 대충
    float rip = noise(q * 0.18) * 0.6 + noise(q * 0.9) * 0.3 + noise(q * 3.1) * 0.1;
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    float sky = mix(0.01, 0.30, fres) * (0.55 + 0.9 * rip);          // 멀수록 하늘이 비쳐 밝다
    float glint = smoothstep(0.78, 0.95, rip) * (0.04 + 0.3 * fres); // 물결 꼭대기 흰 반사
    outColor.rgb = vec3(sky + glint) * (0.6 + 0.4 * shadowFactor(N, normalize(sunDir)));
}
