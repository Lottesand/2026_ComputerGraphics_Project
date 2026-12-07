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

// 반사 프로브 (render.cpp 가 방에 들어올 때 방 좌표 한 점에서 구운 큐브맵, 방 좌표 방향)
uniform samplerCube probeTex;
uniform int probeOn;                    // 0 = 아직 없음(굽는 중 포함) → 위 가짜 하늘을 쓴다
uniform vec3 probeRoom;                 // 구운 자리 (방 좌표)
uniform vec3 probeBoxMin, probeBoxMax;  // 방 상자 (방 좌표)

// 프로브를 읽는 방향. 방 상자(180m) 시차 보정은 빽빽한 빌딩 숲에선 실제 반사면(바로 옆 건물)과 너무 달라
// 길에서 위로 비춘 반사가 엉뚱한 지붕을 읽었다 → 지붕선 위에서 구운 프로브를 먼 환경으로 읽고(방향 그대로),
// 가까운 건물 반사는 SSR 이 맡는다. 상자 보정은 반사점이 프로브 높이 가까이일 때만 조금 섞는다
vec3 probeDir(vec3 p, vec3 r)
{
    vec3 t = max((probeBoxMax - p) / r, (probeBoxMin - p) / r);
    vec3 boxD = normalize(p + r * max(min(min(t.x, t.y), t.z), 0.0) - probeRoom);
    float near = 1.0 - smoothstep(10.0, 50.0, abs(p.y - probeRoom.y));
    return normalize(mix(r, boxD, near * 0.5));
}

// 프로브와 가짜 스카이라인을 섞는다: 지붕선 위에서 구운 프로브는 하늘이 대부분이라 유리가 어둡고 밋밋했다.
// 수평 쪽(맞은편 건물이 비칠 자리)은 스카이라인을 많이, 위·아래는 프로브를 주로 쓰고 전체를 조금 밝힌다
vec3 r18EnvMix(vec3 probeC, vec3 d, vec3 up)
{
    float h = dot(normalize(d), up);
    float k = mix(0.25, 0.65, 1.0 - smoothstep(0.15, 0.6, abs(h)));
    return mix(probeC, skyGradUp(d, up), k) * 1.2;
}
