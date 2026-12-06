#version 330 core
#include "scene_lib.glsl"
// 24번 방 한국공학대학교 (낮). room_10.frag (성수동) 와 같은 방식
//   땅 메쉬(seongsu, levelmesh 무늬 8~12, objColor.r = 1): level_mesh.frag 조명 방식 0 과 같다 (텍스처 x 정점 음영 x 해·그림자)
//   브이월드 건물·항공사진 땅(objColor.r < 0.5): 실제 사진 그대로 (살짝 언샤프, 해는 약하게)
//   실내(objColor.r = 0, tools/tuk_interiors.py): 사진 그대로, 해·보도블록 없음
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
            bool inside = objColor.r < 0.01;      // 실내 (drawLevelMesh 해 세기 0): 사진의 실내 조명 그대로, 보도블록 없이
            if (!inside && oPos.y < 0.68 && N.y > 0.9) {    // oPos 는 메쉬 최저점(꺼진 광장 -0.6) 기준: 땅 0 = 0.6, 광장 바닥 = 0. 경계석 윗면(0.75)·지붕은 빠진다 (건물 메쉬는 최저점이 땅 아래라 안 걸림)
                // 항공사진 땅을 눈높이에서 보면 뭉개진다 → 가까이는 보도블록(0.3 x 0.15m 엇갈림, 줄눈)을 그 자리 사진 평균색으로 칠해 보이고, 멀면 사진
                float dist = length(viewPos - wPos);
                vec3 avg = textureLod(modelColor, fUV, 5.0).rgb;     // 땅 그림(6px/m) 5단계 = 약 5m 평균: 가까운 보도블록 색이 얼룩지지 않게
                float lum = dot(avg, vec3(0.3, 0.59, 0.11));
                vec3 paveC = mix(vec3(lum), avg, 0.35) * 1.15 + 0.06;              // 초록·그늘 얼룩은 줄이고 밝게
                float green = smoothstep(0.05, 0.11, avg.g - max(avg.r, avg.b));    // 캠퍼스 잔디밭이면 보도블록 대신 잔디 결 (땅 그림의 초록빛 회색 아스팔트·보도는 빼게 문턱을 높임)
                vec2 q = oPos.xz / vec2(0.3, 0.15);
                q.x += mod(floor(q.y), 2.0) * 0.5;
                vec2 f = fract(q);
                float aa = max(fwidth(q.x), fwidth(q.y));
                float joint = 1.0 - smoothstep(0.0, 0.06 + aa, min(min(f.x, 1.0 - f.x) * 2.0, min(f.y, 1.0 - f.y)));
                float tone = 0.92 + 0.12 * hash(floor(q));
                vec3 pave = paveC * tone * (1.0 - 0.35 * joint * clamp(1.0 - aa * 3.0, 0.0, 1.0));
                // 잔디: 큰 얼룩(2m) · 포기(0.3m) · 잎(3cm) 세 겹. 잎 결은 화면에서 한 픽셀보다 촘촘해지면(멀면) 평균으로 바래 반짝이지 않게
                float patchN = noise(oPos.xz * 0.5);
                float clump = noise(oPos.xz * 3.3);
                vec2 bq = oPos.xz * vec2(31.0, 37.0);
                float bw = max(fwidth(bq.x), fwidth(bq.y));
                float bladeN = mix(noise(bq) * 0.7 + hash(floor(bq)) * 0.3, 0.5, clamp(bw * 1.5, 0.0, 1.0));
                vec3 gBase = mix(vec3(0.30, 0.42, 0.17), vec3(0.42, 0.50, 0.22), patchN);       // 사진 땅에서 잰 잔디 밝은·짙은 색
                vec3 grass = gBase * (0.62 + 0.38 * clump) * (0.70 + 0.55 * bladeN);
                pave = mix(pave, grass, green);
                // 땅 그림은 tools/tuk_ground.py 가 종류마다 색을 맞춰 두었다: 아스팔트 = 무채색 어두운 회색 → 차선은 그림 그대로 + 고운 골재 결,
                // 운동장(흙·트랙·코트) = 채도 높은 사진 → 사진 그대로
                float chroma = max(avg.r, max(avg.g, avg.b)) - min(avg.r, min(avg.g, avg.b));
                float asph = (1.0 - smoothstep(0.07, 0.10, chroma)) * (1.0 - smoothstep(0.44, 0.50, lum));   // 노란 중앙선이 5m 평균 채도를 올려도 아스팔트로
                float grit = noise(oPos.xz * 23.0) * 0.6 + noise(oPos.xz * 61.0) * 0.4;
                pave = mix(pave, t.rgb * (0.88 + 0.22 * grit), asph);
                float keep = smoothstep(0.10, 0.16, chroma) * (1.0 - green);
                pave = mix(pave, photo, keep);
                photo = mix(photo, pave, 1.0 - smoothstep(18.0, 70.0, dist));
            }
            vec3 col = toLin(clamp(photo, 0.0, 1.0)) * (inside ? 1.0 : 0.82 + 0.3 * lit);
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
