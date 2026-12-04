#version 330 core
#include "scene_lib.glsl"
// 26번 방 장면 셰이더: 기본 셰이딩 위에 애니 배경처럼 손으로 그린 무늬를 얹는다 (텍스처 이미지 없이)
// 무늬 번호는 room_26.cpp 의 P_* 와 같다. 20 미만은 기본 그대로
uniform mat3 roomRot;       // 월드 → 방 좌표 회전 (방 가운데 roomC 기준), 방 draw() 가 넣는다
uniform vec3 roomC;

const int P_WALL = 20, P_WOOD = 21, P_CEIL = 22, P_CARPET = 23, P_CURT = 24, P_DESK = 25, P_DRAWER = 26,
          P_FUS = 27, P_BOOK = 28, P_SKY = 29, P_CAL = 30;

float line(float d, float w) { return 1.0 - smoothstep(w * 0.6, w, abs(d)); }   // d = 선 중심까지 거리

void main()
{
    sceneMain();
    if (pattern < 20) return;

    vec3 lp = roomC + roomRot * (wPos - roomC);          // 방 좌표 (바닥 0, 천장 179.4, 벽 ±89.7)
    vec3 an = abs(oNormal);
    vec2 uv = an.y > 0.5 ? oPos.xz : (an.x > 0.5 ? oPos.zy : oPos.xy);    // 면 위 좌표 (m, 물체 가운데 0)
    vec2 sz = an.y > 0.5 ? objScale.xz : (an.x > 0.5 ? objScale.zy : objScale.xy);
    vec2 edge = sz * 0.5 - abs(uv);                      // 면 가장자리까지 거리
    float f = 1.0;                                       // 밝기 배율
    vec3 paint = vec3(-1.0);                             // 0 이상이면 이 색으로 칠한다 (조명 비율은 유지)

    if (pattern == P_WALL) {
        // 흙벽: 큰 얼룩 + 잔 얼룩, 천장 가까이 살짝 어둡게
        vec2 q = abs(oNormal.x) > 0.5 ? lp.zy : lp.xy;
        f = 1.0 - 0.06 * smoothstep(0.45, 0.85, noise(q / 22.0)) - 0.03 * noise(q / 4.0) - 0.05 * smoothstep(110.0, 179.0, lp.y);
    } else if (pattern == P_WOOD || pattern == P_DESK) {
        // 나무결: 긴 축을 따라 흐르는 가는 선
        int ax = objScale.x >= objScale.y && objScale.x >= objScale.z ? 0 : (objScale.y >= objScale.z ? 1 : 2);
        float along = oPos[ax];
        float across = ax == 0 ? (an.y > 0.5 ? oPos.z : oPos.y) : (ax == 1 ? (an.x > 0.5 ? oPos.z : oPos.x) : (an.y > 0.5 ? oPos.x : oPos.y));
        float w = across * 0.55 + noise(vec2(along * 0.04, across * 0.3)) * 1.2;
        float grain = line(fract(w) - 0.5, 0.06);
        f = 1.0 - (pattern == P_DESK ? 0.07 : 0.13) * grain - 0.04 * noise(vec2(along * 0.02, across * 1.5));
    } else if (pattern == P_CEIL) {
        // 천장 널: x 방향 판, 12m 마다 이음선 + 결
        float z = lp.z / 12.0;
        f = 1.0 - 0.3 * line(fract(z) - 0.5, 0.025) - 0.08 * line(fract(lp.z * 0.45 + noise(vec2(lp.x * 0.03, lp.z)) * 1.5) - 0.5, 0.06);
    } else if (pattern == P_CARPET) {
        // 카펫: 거의 평평, 벽 가까이 살짝 그늘
        f = 1.0 - 0.04 * noise(lp.xz / 3.0) - 0.07 * smoothstep(68.0, 89.0, max(abs(lp.x), abs(lp.z)));
    } else if (pattern == P_CURT) {
        // 커튼: 연두 바탕에 진초록 사선 격자 (원작 장면)
        float a = (lp.x + lp.y) / 9.0, b = (lp.x - lp.y) / 9.0;
        float l = max(line(fract(a) - 0.5, 0.05), line(fract(b) - 0.5, 0.05));
        float fold = line(fract(lp.x / 4.0) - 0.5, 0.08);   // 세로 주름
        f = (1.0 - 0.3 * l) * (1.0 - 0.18 * fold) * (0.92 + 0.08 * sin(lp.x * 1.57));
    } else if (pattern == P_DRAWER) {
        // 서랍 앞판: 안쪽 테두리 선
        float e = min(edge.x, edge.y);
        f = an.z > 0.5 ? 1.0 - 0.3 * line(e - 1.3, 0.3) : 1.0;
    } else if (pattern == P_FUS) {
        // 후스마: 회색 테 + 종이결
        float e = min(edge.x, edge.y);
        if (an.x > 0.5 && e < 2.0) paint = vec3(0.55, 0.55, 0.58);
        f = 1.0 - 0.03 * noise(uv * 0.8);
    } else if (pattern == P_BOOK) {
        // 책등: 위아래 띠 + 가운데 흰 제목 칸
        if (an.y < 0.5) {
            float t = uv.y / sz.y + 0.5;
            float band = step(0.1, t) * step(t, 0.16) + step(0.84, t) * step(t, 0.9);
            f = 1.0 - 0.4 * band;
            if (t > 0.38 && t < 0.66 && edge.x > sz.x * 0.2) paint = vec3(0.96, 0.95, 0.9);
        }
    } else if (pattern == P_SKY) {
        // 창밖: 하늘 → 구름 → 옆집 기와지붕 (빛나는 판이라 색을 그대로 낸다)
        vec2 t = uv / sz + 0.5;                          // 0~1
        vec3 sky = mix(vec3(0.93, 0.95, 0.97), vec3(0.62, 0.76, 0.95), smoothstep(0.25, 1.0, t.y));
        float cl = smoothstep(0.55, 0.75, noise(vec2(uv.x / 14.0, uv.y / 6.0) + 3.0)) * smoothstep(0.35, 0.6, t.y);
        sky = mix(sky, vec3(1.0), cl * 0.8);
        float roofTop = 0.32 + 0.06 * (1.0 - abs(fract(uv.x / 70.0 + 0.3) - 0.5) * 2.0);   // 완만한 지붕 능선
        if (t.y < roofTop) {
            sky = vec3(0.52, 0.56, 0.64);                // 기와 회청색
            sky *= 1.0 - 0.18 * line(fract((roofTop - t.y) * 18.0) - 0.5, 0.12);
            if (t.y < 0.12) sky = vec3(0.86, 0.84, 0.78); // 아래는 옆집 벽
        }
        outColor.rgb = sky * 1.25;
        return;
    } else if (pattern == P_CAL) {
        // 달력: 위는 그림, 아래는 날짜 칸
        vec2 t = uv / sz + 0.5;
        if (an.x > 0.5) {
            if (t.y > 0.55 && t.y < 0.92 && t.x > 0.1 && t.x < 0.9)
                paint = t.y < 0.68 ? vec3(0.45, 0.68, 0.4) : vec3(0.6, 0.78, 0.92);
            else if (t.y < 0.48 && t.y > 0.08 && t.x > 0.1 && t.x < 0.9) {
                vec2 g = vec2((t.x - 0.1) / 0.8 * 7.0, (t.y - 0.08) / 0.4 * 5.0);
                if (length(fract(g) - 0.5) < 0.18) paint = fract(g.x / 7.0) < 0.14 ? vec3(0.8, 0.2, 0.2) : vec3(0.25);
            } else if (t.y > 0.95) paint = vec3(0.75, 0.2, 0.2);
        }
    }

    if (paint.x >= 0.0) outColor.rgb *= paint / max(objColor, vec3(0.02));
    outColor.rgb *= f;
}
