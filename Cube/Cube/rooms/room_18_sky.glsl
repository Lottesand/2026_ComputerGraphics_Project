// 방 18 반사용 가벼운 하늘: 장면(room_18.frag)과 SSR 후처리(room_18_post.glsl)가 같이 쓴다.
// 후처리가 장면이 더한 하늘 반사를 똑같이 다시 계산해 빼고 화면 공간 반사로 바꾸므로 둘이 같은 함수여야 한다
float skyHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

vec3 skyGradUp(vec3 d, vec3 up)
{
    float h = dot(d, up);
    vec3 c = mix(vec3(0.30, 0.31, 0.33), vec3(0.72, 0.76, 0.80), smoothstep(-0.1, 0.05, h));
    c = mix(c, vec3(0.36, 0.52, 0.74), smoothstep(0.1, 0.9, h));
    // 맞은편 도시 실루엣이 유리에 비친다 (방향마다 높이가 다른 건물 + 창 점)
    vec3 t1 = normalize(cross(up, abs(up.x) < 0.9 ? vec3(1, 0, 0) : vec3(0, 0, 1)));
    float az = atan(dot(d, cross(up, t1)), dot(d, t1)) / 6.2832 + 0.5;
    // 먼 줄 (좁고 낮고 연무에 흐린) → 가까운 줄 (넓고 높고 짙은) 순서로 덮는다
    for (int L = 0; L < 2; ++L) {
        float nc = L == 0 ? 170.0 : 70.0;
        float cb = floor(az * nc + float(L) * 0.37);
        float bh = L == 0 ? 0.02 + pow(skyHash(vec2(cb, 7.7)), 1.5) * 0.22 : 0.03 + pow(skyHash(vec2(cb, 4.2)), 1.5) * 0.5;
        bh -= step(0.7, skyHash(vec2(cb, 2.6))) * step(bh * 0.8, h) * bh * 0.15;     // 꼭대기 셋백 한 단
        if (h < bh) {
            vec3 bc = mix(vec3(0.20, 0.19, 0.18), vec3(0.42, 0.44, 0.46), skyHash(vec2(cb, 1.9 + float(L))));
            bc *= mix(1.25, 0.7, smoothstep(0.0, bh, h));                                    // 아래(해 든 길 쪽)가 밝다
            bc *= 1.0 - 0.3 * smoothstep(0.85, 1.0, fract(az * nc + float(L) * 0.37));     // 건물 옆면 그늘
            float win = step(0.5, fract(az * nc * 10.0)) * step(0.45, fract(h * 60.0));
            bc *= 1.0 - 0.45 * win;
            c = L == 0 ? mix(bc, c, 0.45) : bc;
        }
    }
    return c;
}
