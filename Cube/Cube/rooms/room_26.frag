#version 330 core
#include "scene_lib.glsl"
// 26번 방 진구의 방: 도라에몽 TV 애니(2005~) 배경 그림처럼 여기서 다 칠한다 (방 스타일 FLAT: 엔진 외곽선·톤 보정 없음, 마지막에 pow(1/2.2) 만)
//  - 색은 화면 색으로 고르고 끝에 toLinear 로 되돌린다 (재질 색 = 원작 장면에서 잰 색)
//  - 빛은 두 단: 창(+z) 쪽 위에서 오는 밝은 면 / 옅은 보랏빛 그늘. 원작처럼 그늘은 5~15% 만 어둡다
//  - 잉크 선: room_26_post.glsl 이 깊이·법선 경계에 그 물체 색을 짙게 한 밤색으로 (모델 실루엣을 법선으로 잡으면 넓은 면이 통째로 검게 됐다)
//  - 손그림 무늬: 흙벽 얼룩·나무결·천장 널·커튼 격자와 주름·서랍 테·후스마 테·책등·창밖·달력 (번호 = room_26.cpp 의 P_*)
uniform mat3 roomRot;       // 월드 → 방 좌표 회전 (방 가운데 roomC 기준), 방 draw() 가 넣는다
uniform vec3 roomC;

const int P_WALL = 20, P_WOOD = 21, P_CEIL = 22, P_CARPET = 23, P_CURT = 24, P_DESK = 25, P_DRAWER = 26,
          P_FUS = 27, P_BOOK = 28, P_SKY = 29, P_CAL = 30, P_PLAIN = 31, P_DOOR = 32, P_VIEW = 33;
const vec3 KEY = vec3(0.25, 0.80, 0.55);                 // 방 좌표: 표면 → 빛 (창 쪽 위)
const vec3 SHADE = vec3(0.84, 0.84, 0.93);               // 그늘 배율 (살짝 보랏빛)

vec3 toLinear(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }
vec3 saturateCol(vec3 c, float k) { float l = dot(c, vec3(0.299, 0.587, 0.114)); return max(mix(vec3(l), c, k), 0.0); }
float line(float d, float w) { return 1.0 - smoothstep(w * 0.6, w, abs(d)); }   // d = 선 중심까지 거리

void main()
{
    if (alpha < 0.99) { sceneMain(); return; }           // 포털 막은 엔진 그대로
    vec3 V = normalize(viewPos - wPos);
    vec3 N = normalize(wNormal);
    vec3 lp = roomC + roomRot * (wPos - roomC);          // 방 좌표 (바닥 0, 천장 179.4, 벽 ±89.7)
    float dist = length(wPos - viewPos);
    bool isModel = pattern == 5;

    vec3 an = abs(oNormal);
    vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);    // 면 위 좌표 (m, 물체 가운데 0)
    vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
    vec2 edge = sz * 0.5 - abs(uv);                      // 면 가장자리까지 거리

    if (pattern == P_WALL || pattern == P_CEIL || pattern == P_CARPET || pattern == P_PLAIN) {
        // 면 덮개 판: 옆면은 그리지 않는다 (겹친 판의 옆면이 이웃 판 윗면과 같은 높이라 점·점선으로 비쳤다)
        int th = objScale.x <= objScale.y && objScale.x <= objScale.z ? 0 : (objScale.y <= objScale.z ? 1 : 2);
        if (abs(oNormal[th]) < 0.5) discard;
    }
    vec3 base = objColor;
    if (isModel) {
        N = modelNormalAt(N);
        base = mix(texture(modelColor, fUV).rgb, textureLod(modelColor, fUV, 3.0).rgb, 0.5) * objColor;   // 구운 그늘·잡티를 주변 평균으로 눌러 평평한 칠로
    }
    vec3 ln = roomRot * N;

    // ---- 창밖: 빛나는 판이라 그림 그대로 ----
    if (pattern == P_SKY) {
        vec2 t = uv / sz + 0.5;
        vec3 sky = mix(vec3(0.90, 0.92, 0.95), vec3(0.66, 0.78, 0.94), smoothstep(0.25, 1.0, t.y));
        float cl = smoothstep(0.55, 0.75, noise(vec2(uv.x / 14.0, uv.y / 6.0) + 3.0)) * smoothstep(0.35, 0.6, t.y);
        sky = mix(sky, vec3(0.97), cl * 0.8);
        float roofTop = 0.32 + 0.06 * (1.0 - abs(fract(uv.x / 70.0 + 0.3) - 0.5) * 2.0);
        if (t.y < roofTop) {
            sky = vec3(0.56, 0.60, 0.68) * (1.0 - 0.15 * line(fract((roofTop - t.y) * 18.0) - 0.5, 0.12));   // 옆집 기와
            if (t.y < 0.12) sky = vec3(0.84, 0.82, 0.76);
        }
        outColor = vec4(toLinear(sky), 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }

    // ---- 어디로든 문 저편: 풀밭 언덕과 하늘 (빛나는 판) ----
    if (pattern == P_VIEW) {
        vec2 t = uv / sz + 0.5;
        vec3 c = mix(vec3(0.86, 0.93, 0.98), vec3(0.45, 0.68, 0.95), smoothstep(0.35, 1.0, t.y));
        c = mix(c, vec3(1.0), smoothstep(0.6, 0.75, noise(vec2(uv.x / 9.0, uv.y / 4.0) + 7.0)) * smoothstep(0.45, 0.7, t.y) * 0.9);
        float hill = 0.30 + 0.06 * sin(uv.x * 0.09 + 1.0) + 0.03 * sin(uv.x * 0.23);
        float far = 0.38 + 0.05 * sin(uv.x * 0.05 + 2.5);
        if (t.y < far) c = vec3(0.62, 0.78, 0.62);
        if (t.y < hill) c = mix(vec3(0.42, 0.72, 0.36), vec3(0.55, 0.82, 0.42), smoothstep(0.0, hill, t.y));
        if (abs(t.y - hill) < 0.006 || abs(t.y - far) < 0.005) c *= 0.7;   // 능선 선
        outColor = vec4(toLinear(c), 1.0);
        outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
        return;
    }

    // ---- 손그림 무늬 (바탕색에 곱한다) ----
    float f = 1.0;
    if (pattern == P_WALL) {
        vec2 q = abs(ln.x) > 0.5 ? lp.zy : lp.xy;
        f = 1.0 - 0.05 * smoothstep(0.45, 0.85, noise(q / 22.0)) - 0.025 * noise(q / 4.0) - 0.04 * smoothstep(110.0, 179.0, lp.y);
    } else if (pattern == P_WOOD || pattern == P_DESK) {
        int ax = objScale.x >= objScale.y && objScale.x >= objScale.z ? 0 : (objScale.y >= objScale.z ? 1 : 2);
        float along = oPos[ax];
        float across = ax == 0 ? (an.y > 0.5 ? oPos.z : oPos.y) : (ax == 1 ? (an.x > 0.5 ? oPos.z : oPos.x) : (an.y > 0.5 ? oPos.x : oPos.y));
        float w = across * 0.55 + noise(vec2(along * 0.04, across * 0.3)) * 1.2;
        f = 1.0 - (pattern == P_DESK ? 0.06 : 0.10) * line(fract(w) - 0.5, 0.06) - 0.03 * noise(vec2(along * 0.02, across * 1.5));
    } else if (pattern == P_CEIL) {
        f = 1.0 - 0.25 * line(fract(lp.z / 12.0) - 0.5, 0.025) - 0.06 * line(fract(lp.z * 0.45 + noise(vec2(lp.x * 0.03, lp.z)) * 1.5) - 0.5, 0.06);
    } else if (pattern == P_CARPET) {
        f = 1.0 - 0.03 * noise(lp.xz / 3.0) - 0.06 * smoothstep(68.0, 89.0, max(abs(lp.x), abs(lp.z)));
    } else if (pattern == P_CURT) {
        float a = (lp.x + lp.y) / 9.0, b = (lp.x - lp.y) / 9.0;
        float l = max(line(fract(a) - 0.5, 0.05), line(fract(b) - 0.5, 0.05));
        f = (1.0 - 0.25 * l) * (1.0 - 0.15 * line(fract(lp.x / 4.0) - 0.5, 0.08)) * (0.94 + 0.06 * sin(lp.x * 1.57));
    } else if (pattern == P_DRAWER) {
        if (an.z > 0.5) f = 1.0 - 0.3 * line(min(edge.x, edge.y) - 1.3, 0.3);
    } else if (pattern == P_FUS) {
        if (an.x > 0.5 && min(edge.x, edge.y) < 2.0) base = vec3(0.58, 0.58, 0.62);
        f = 1.0 - 0.03 * noise(uv * 0.8);
    } else if (pattern == P_BOOK) {
        if (an.y < 0.5) {
            float t = uv.y / sz.y + 0.5;
            f = 1.0 - 0.35 * (step(0.1, t) * step(t, 0.16) + step(0.84, t) * step(t, 0.9));
            if (t > 0.38 && t < 0.66 && edge.x > sz.x * 0.2) base = vec3(0.95, 0.94, 0.89);
        }
    } else if (pattern == P_CAL) {
        vec2 t = uv / sz + 0.5;
        if (an.x > 0.5) {
            if (t.y > 0.55 && t.y < 0.92 && t.x > 0.1 && t.x < 0.9) base = t.y < 0.68 ? vec3(0.52, 0.70, 0.46) : vec3(0.66, 0.80, 0.92);
            else if (t.y < 0.48 && t.y > 0.08 && t.x > 0.1 && t.x < 0.9) {
                vec2 g = vec2((t.x - 0.1) / 0.8 * 7.0, (t.y - 0.08) / 0.4 * 5.0);
                if (length(fract(g) - 0.5) < 0.18) base = fract(g.x / 7.0) < 0.14 ? vec3(0.8, 0.25, 0.22) : vec3(0.3);
            } else if (t.y > 0.95) base = vec3(0.78, 0.25, 0.22);
        }
    } else if (pattern == P_DOOR) {
        // 문짝 (둥근 메쉬라 크기 = 1): 앞뒤 면에 안쪽 테 선 하나. 반크기 1.25 x 57.5 x 23
        if (abs(oNormal.x) > 0.7) f = 1.0 - 0.25 * line(min(23.0 - abs(oPos.z), 57.5 - abs(oPos.y)) - 4.0, 0.5);
    }
    base *= f;
    base = mix(saturateCol(base, 0.8), vec3(0.93, 0.91, 0.86), 0.1);   // 원작 칠처럼 파스텔로 (원색 책·방석·문이 튀지 않게)

    // 붓결: 아주 옅게 (원작 배경 칠의 얼룩)
    vec2 bq = isModel ? fUV * 40.0 : (abs(ln.y) > 0.5 ? lp.xz : (abs(ln.x) > 0.5 ? lp.zy : lp.xy));
    base *= 0.975 + 0.035 * noise(vec2(dot(bq, vec2(0.8, 0.6)) * 0.08, dot(bq, vec2(-0.6, 0.8)) * 0.7));

    // ---- 빛: 두 단 + 점광원 한 단 ----
    float k = dot(ln, normalize(KEY));
    vec3 col = base * mix(SHADE, vec3(1.0), smoothstep(0.0, 0.12, k));
    for (int i = 0; i < numLights; ++i) {
        vec3 lv = lightPos[i] - wPos;
        float d = length(lv);
        if (d > lightRange[i]) continue;
        float nl = max(dot(N, lv / d), 0.0) * clamp(1.0 - pow(d / lightRange[i], 2.0), 0.0, 1.0);
        col += base * normalize(lightCol[i] + 1e-3) * step(0.35, nl) * 0.05;
    }
    if (emissive > 0.0) col = mix(col, objColor, clamp(emissive * 0.4, 0.0, 1.0));   // 전등 갓·타임머신 서랍: 밝은 색 그대로

    // 잉크 선은 rooms/room_26_post.glsl 이 화면에서 긋는다 (깊이·법선 경계, 물체 색을 짙게)

    outColor = vec4(toLinear(clamp(col, 0.0, 1.0)), 1.0);
    outNormal = vec4(normalize(vNormalView) * 0.5 + 0.5, clamp(viewDepth / farPlane, 0.0, 0.998));
}
