#version 330 core
// 18번 방 TAA 리졸브: 이번 합성 결과(투영을 픽셀 아래로 흔들어 그린 것)와 지난 프레임 결과를 섞는다.
// 지난 결과는 깊이로 재투영해서 가져오고, 이번 프레임 3x3 이웃 색 범위(YCoCg 상자) 안으로 잘라 유령(잔상)을 막는다
in vec2 uv;
out vec4 FragColor;

uniform sampler2D curTex;       // 이번 합성 결과 (화면 해상도, 감마 적용된 색)
uniform sampler2D histTex;      // 지난 프레임 리졸브 결과
uniform sampler2D normalTex;    // a = 선형 깊이 / farPlane (장면 해상도)
uniform vec2 texel;             // 화면 텍셀
uniform vec2 jitterUV;          // 이번 지터 (uv)
uniform float projY, aspect, farPlane;
uniform mat4 reproj;            // 이번 뷰 공간 → 지난 프레임 클립 (둘 다 지터 없음)
uniform float historyValid;

vec3 toYCoCg(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 fromYCoCg(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

// 이력은 Catmull-Rom 9탭을 5번 읽기로 (Jimenez): 매 프레임 선형 보간으로 다시 읽으면 점점 흐려진다
vec3 histSample(vec2 p)
{
    vec2 sz = 1.0 / texel, sp = p * sz, tc = floor(sp - 0.5) + 0.5, f = sp - tc;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2, t12 = (tc + w2 / w12) * texel, t0 = (tc - 1.0) * texel, t3 = (tc + 2.0) * texel;
    vec3 c = texture(histTex, vec2(t12.x, t0.y)).rgb * w12.x * w0.y
           + texture(histTex, vec2(t0.x, t12.y)).rgb * w0.x * w12.y + texture(histTex, t12).rgb * w12.x * w12.y + texture(histTex, vec2(t3.x, t12.y)).rgb * w3.x * w12.y
           + texture(histTex, vec2(t12.x, t3.y)).rgb * w12.x * w3.y;
    float wsum = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(c / wsum, 0.0);
}

void main()
{
    vec3 cur = texture(curTex, uv).rgb;
    // 이웃 3x3 상자 (+ 평균): 지난 색을 이 범위로 자른다
    vec3 mn = vec3(1e9), mx = vec3(-1e9), m1 = vec3(0.0), m2 = vec3(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec3 c = toYCoCg(texture(curTex, uv + vec2(x, y) * texel).rgb);
            mn = min(mn, c);
            mx = max(mx, c);
            m1 += c;
            m2 += c * c;
        }
    // 분산으로 상자를 좁힌다 (Salvi): 가장자리 한두 픽셀 튀는 색 때문에 상자가 커져 잔상이 남지 않게
    m1 /= 9.0;
    vec3 sd = sqrt(max(m2 / 9.0 - m1 * m1, 0.0));
    mn = max(mn, m1 - 1.25 * sd);
    mx = min(mx, m1 + 1.25 * sd);

    // 재투영: 이 픽셀의 깊이 → 뷰 공간 위치 (지터를 빼고) → 지난 프레임 화면 위치
    float d01 = texture(normalTex, uv).a;           // 이 픽셀에 보이는 면 (지터된 그림)
    vec2 ndc = (uv - jitterUV) * 2.0 - 1.0;
    float z = d01 * farPlane;
    vec4 pc = reproj * vec4(ndc.x * aspect / projY * z, ndc.y / projY * z, -z, 1.0);
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    bool inside = pc.w > 0.0 && all(greaterThanEqual(puv, vec2(0.0))) && all(lessThanEqual(puv, vec2(1.0)));

    vec3 outC = cur;
    if (historyValid > 0.5 && inside) {
        vec3 h = toYCoCg(histSample(puv));
        // 상자 가운데로 향해 자른다 (모서리 쪽으로 자르면 색이 틀어진다)
        vec3 c0 = (mx + mn) * 0.5, e = (mx - mn) * 0.5 + 1e-4;
        vec3 v = h - c0;
        vec3 a = abs(v / e);
        float k = max(a.x, max(a.y, a.z));
        if (k > 1.0) h = c0 + v / k;
        // 빠르게 움직인 픽셀은 이번 색 비중을 키운다 (흐림 줄임)
        float motion = length((puv - uv) / texel);
        float alpha = mix(0.1, 0.35, clamp(motion / 16.0, 0.0, 1.0));
        outC = mix(fromYCoCg(h), cur, alpha);
    }
    FragColor = vec4(max(outC, 0.0), 1.0);
}
