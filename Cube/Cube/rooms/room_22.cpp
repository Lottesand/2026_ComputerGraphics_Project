// 22번 칸: 도심지 마천루 (강남 테헤란로 + 뉴욕 5번가 느낌), 블루아워 밤.
//   가운데 대로(x 방향, 폭 30m)와 큰길(z 방향, 폭 26m)이 만나는 스크램블 교차로가 전투 자리. 양쪽에 폭 8m 골목이 둘씩 더 있어
//   길이 모두 10 줄, 블록 36 개에 폭 13~20m 빌딩 40 여 채 (가운데 넷은 150~172m, 바깥으로 갈수록 낮게). 건물 종류:
//     유리 커튼월 타워(강남), 단을 두고 물러나는 석조 아르데코 + 첨탑(뉴욕), 벽돌 중층 + 물탱크·비상계단.
//   창문·1층 가게 불빛·LED 광고판·차선·횡단보도·젖은 아스팔트는 room_22.frag 가 그린다 (상자는 색·무늬 번호·바닥 높이만).
//   z = +68 골목 위엔 뉴욕식 고가 철도(10m), 차·택시·버스(Meshy)가 길을 막아 엄폐물, 가로수·신호등·버스 정류장·지하철 입구.
//   포털: 벽 가운데(대로·큰길 끝 공중), 천장 가운데, 바닥 가운데(교차로) 모두 비워 둔다.
#include "blockout.h"

namespace r22 {

const char* DIR = "assets/rooms/22/";
std::mt19937 rng;
float rf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

// 무늬 (room_22.frag): 8 유리 커튼월 · 9 석조·벽돌 창 · 10 LED 광고판 · 11 아스팔트(차선·횡단보도) · 12 인도 · 13 밤하늘
// texScale 에 상자 바닥 높이(방 좌표)를 넣는다: 셰이더가 1층(가게)을 알아본다
Material M(glm::vec3 c, int pat, float bottom, float ks = 0.2f, float shin = 24.0f, float emis = 0.0f) {
    return Material{ c, ks, shin, emis, pat, -1, bottom };
}
void box(glm::vec3 lo, glm::vec3 hi, const Material& m, bool solid = true) {
    Material mm = m;
    if (mm.pattern >= 8 && mm.pattern <= 9 && mm.texScale > -50.0f) mm.texScale = lo.y;   // -100 은 창 없는 콘크리트
    addBox((lo + hi) * 0.5f, hi - lo, mm, solid);
}

const Material STEEL{ { 0.16f, 0.17f, 0.19f }, 0.5f, 48.0f, 0.0f, PAT_PLAIN };
const Material DARK{ { 0.05f, 0.05f, 0.06f }, 0.3f, 32.0f, 0.0f, PAT_PLAIN };
const Material CONCRETE{ { 0.42f, 0.42f, 0.41f }, 0.1f, 12.0f, 0.0f, 9, -1, -100.0f };   // 창 없는 콘크리트 (바닥 높이 -100: 가게·창 없음)
const Material RED_LAMP = bo::glow({ 1.0f, 0.1f, 0.06f }, 4.0f);
const Material WARM_LAMP = bo::glow({ 1.0f, 0.82f, 0.55f }, 5.0f);
const Material GREEN_RAIL{ { 0.12f, 0.30f, 0.20f }, 0.4f, 32.0f, 0.0f, PAT_PLAIN };

const glm::vec3 GLASS_TINT[5] = { { 0.20f, 0.32f, 0.40f }, { 0.16f, 0.30f, 0.30f }, { 0.36f, 0.38f, 0.42f }, { 0.34f, 0.27f, 0.20f }, { 0.12f, 0.14f, 0.18f } };
const glm::vec3 STONE_COL[3] = { { 0.72f, 0.66f, 0.56f }, { 0.60f, 0.60f, 0.58f }, { 0.78f, 0.74f, 0.66f } };
const glm::vec3 BRICK_COL[3] = { { 0.50f, 0.24f, 0.17f }, { 0.42f, 0.22f, 0.18f }, { 0.58f, 0.36f, 0.24f } };
const glm::vec3 LED_COL[6] = { { 1.0f, 0.2f, 0.5f }, { 0.2f, 0.7f, 1.0f }, { 1.0f, 0.6f, 0.1f }, { 0.5f, 0.3f, 1.0f }, { 0.2f, 1.0f, 0.6f }, { 1.0f, 0.9f, 0.3f } };
const float TOPY = 176.0f;     // 천장(약 179m) 아래 끝
Model* waterTank = nullptr;    // 뉴욕 지붕 나무 물탱크 (Meshy)
Model* acUnit = nullptr;       // 지붕 실외기 (Meshy)
void put(Model* m, glm::vec3 p, float yaw, bool solid = true) {
    if (!m) return;
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                    glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), modelMaterial(glm::vec3(1.0f)), solid);
}

// 지붕: 기계실, 안테나(빨간 등), 가끔 헬기장 표시
void roof(float x0, float x1, float z0, float z1, float y) {
    float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, w = x1 - x0, d = z1 - z0;
    box({ cx - w * 0.2f, y, cz - d * 0.2f }, { cx + w * 0.15f, y + 4.0f, cz + d * 0.1f }, CONCRETE);
    if (w > 10.0f && d > 10.0f)
        for (int k = 0; k < 2; ++k) put(acUnit, { cx - w * 0.3f + k * 3.4f, y, cz + d * 0.3f }, 0.0f);
    if (y < TOPY - 14.0f) {
        float ah = std::min(rf(8, 18), TOPY - y - 2.0f);
        box({ cx + w * 0.25f - 0.4f, y, cz + d * 0.25f - 0.4f }, { cx + w * 0.25f + 0.4f, y + ah, cz + d * 0.25f + 0.4f }, STEEL);
        box({ cx + w * 0.25f - 0.5f, y + ah, cz + d * 0.25f - 0.5f }, { cx + w * 0.25f + 0.5f, y + ah + 1.0f, cz + d * 0.25f + 0.5f }, RED_LAMP);
    }
}

// 유리 커튼월 타워 (강남): 몸통 + 꼭대기 빛 띠 + 살짝 물러난 왕관
void glassTower(float x0, float x1, float z0, float z1, float h) {
    Material g = M(GLASS_TINT[rng() % 5], 8, 0.0f, 0.7f, 96.0f);
    box({ x0, 0, z0 }, { x1, h, z1 }, g);
    Material ring = bo::glow(rng() % 2 ? glm::vec3(0.6f, 0.85f, 1.0f) : glm::vec3(1.0f, 0.9f, 0.7f), 3.0f);
    box({ x0 - 0.15f, h - 1.2f, z0 - 0.15f }, { x1 + 0.15f, h - 0.6f, z1 + 0.15f }, ring, false);
    float i = 2.5f, ch = std::min(8.0f, TOPY - h);
    if (ch > 2.0f) {
        box({ x0 + i, h, z0 + i }, { x1 - i, h + ch, z1 - i }, g);
        roof(x0 + i, x1 - i, z0 + i, z1 - i, h + ch);
    } else roof(x0, x1, z0, z1, h);
}

// 석조 아르데코 (뉴욕): 단마다 물러나고 꼭대기는 금빛 왕관 + 첨탑
void decoTower(float x0, float x1, float z0, float z1, float h) {
    Material s = M(STONE_COL[rng() % 3], 9, 0.0f, 0.15f, 16.0f);
    const float f[4] = { 0.42f, 0.68f, 0.86f, 1.0f };
    float y = 0.0f, in = 0.0f;
    for (int t = 0; t < 4; ++t) {
        float y1 = h * f[t];
        box({ x0 + in, y, z0 + in }, { x1 - in, y1, z1 - in }, s);
        box({ x0 + in - 0.4f, y1 - 0.8f, z0 + in - 0.4f }, { x1 - in + 0.4f, y1, z1 - in + 0.4f }, CONCRETE);   // 처마 띠
        y = y1;
        in += std::min(x1 - x0, z1 - z0) * 0.11f;
    }
    float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f;
    box({ x0 + in - 1.0f, y - 6.0f, z0 + in - 1.0f }, { x1 - in + 1.0f, y - 5.4f, z1 - in + 1.0f }, bo::glow({ 1.0f, 0.78f, 0.4f }, 2.5f), false);
    float sp = std::min(22.0f, TOPY - y);
    if (sp > 3.0f) {
        box({ cx - 1.2f, y, cz - 1.2f }, { cx + 1.2f, y + sp * 0.6f, cz + 1.2f }, STEEL);
        box({ cx - 0.4f, y + sp * 0.6f, cz - 0.4f }, { cx + 0.4f, y + sp, cz + 0.4f }, STEEL);
        box({ cx - 0.5f, y + sp - 0.6f, cz - 0.5f }, { cx + 0.5f, y + sp + 0.4f, cz + 0.5f }, RED_LAMP);
    }
}

// 포디움 + 타워 (강남 오피스): 돌 저층부가 땅을 덮고 유리 타워는 한 모서리로 붙어 오른다. 중간 스카이로비 빛 띠, 톱니 지붕
void podiumTower(float x0, float x1, float z0, float z1, float h) {
    float ph = rf(16, 26);
    box({ x0, 0, z0 }, { x1, ph, z1 }, M(STONE_COL[rng() % 3], 9, 0.0f, 0.15f, 16.0f));
    box({ x0 - 0.5f, ph - 0.7f, z0 - 0.5f }, { x1 + 0.5f, ph, z1 + 0.5f }, CONCRETE);
    float w = (x1 - x0) * 0.66f, d = (z1 - z0) * 0.66f;
    float tx = rng() % 2 ? x0 + 1.5f : x1 - 1.5f - w, tz = rng() % 2 ? z0 + 1.5f : z1 - 1.5f - d;
    Material g = M(GLASS_TINT[rng() % 5], 8, 0.0f, 0.7f, 96.0f);
    box({ tx, ph, tz }, { tx + w, h, tz + d }, g);
    float yb = ph + (h - ph) * 0.6f;
    box({ tx - 0.2f, yb, tz - 0.2f }, { tx + w + 0.2f, yb + 2.0f, tz + d + 0.2f }, bo::glow({ 0.55f, 0.8f, 1.0f }, 2.0f), false);
    float sh = std::min(14.0f, TOPY - h);     // 한쪽으로 올라가는 3단 톱니 = 비스듬한 지붕
    for (int k = 0; k < 3 && sh > 3.0f; ++k) box({ tx + w * k / 3.0f, h, tz }, { tx + w * (k + 1) / 3.0f, h + sh * (k + 1) / 3.0f, tz + d }, g);
}

// 쌍둥이 타워: 긴 쪽으로 둘로 갈라 높이를 달리하고 높은 곳에 스카이브리지
void twinTowers(float x0, float x1, float z0, float z1, float h) {
    bool sx = (x1 - x0) >= (z1 - z0);
    auto B = [&](float a0, float a1, float y0, float y1, float b0, float b1, const Material& m, bool solid = true) {
        if (sx) box({ a0, y0, b0 }, { a1, y1, b1 }, m, solid); else box({ b0, y0, a0 }, { b1, y1, a1 }, m, solid);
    };
    float a0 = sx ? x0 : z0, a1 = sx ? x1 : z1, b0 = sx ? z0 : x0, b1 = sx ? z1 : x1;
    float m = (a0 + a1) * 0.5f, gap = 3.5f, h2 = h * rf(0.8f, 0.92f);
    Material g = M(GLASS_TINT[rng() % 5], 8, 0.0f, 0.7f, 96.0f);
    Material ring = bo::glow({ 1.0f, 0.85f, 0.6f }, 2.5f);
    B(a0, m - gap, 0, h, b0 + 1, b1 - 1, g);
    B(m + gap, a1, 0, h2, b0 + 1, b1 - 1, g);
    B(a0 - 0.15f, m - gap + 0.15f, h - 1.2f, h - 0.6f, b0 + 0.85f, b1 - 0.85f, ring, false);
    B(m + gap - 0.15f, a1 + 0.15f, h2 - 1.2f, h2 - 0.6f, b0 + 0.85f, b1 - 0.85f, ring, false);
    float yb = h2 * 0.55f, bm = (b0 + b1) * 0.5f;
    B(m - gap, m + gap, yb, yb + 5.0f, bm - 3.0f, bm + 3.0f, g);
    B(m - gap, m + gap, yb - 0.4f, yb, bm - 3.2f, bm + 3.2f, ring, false);
    if (sx) { roof(a0, m - gap, b0 + 1, b1 - 1, h); roof(m + gap, a1, b0 + 1, b1 - 1, h2); }
    else { roof(b0 + 1, b1 - 1, a0, m - gap, h); roof(b0 + 1, b1 - 1, m + gap, a1, h2); }
}

// 다발 튜브 (시카고식): 3×3 칸 기둥이 저마다 다른 높이에서 끝난다. 가운데가 제일 높고 첨탑 둘
void bundledTower(float x0, float x1, float z0, float z1, float h) {
    Material g = M(rng() % 2 ? GLASS_TINT[4] : GLASS_TINT[2], 8, 0.0f, 0.6f, 80.0f);
    const float LV[4] = { 0.5f, 0.66f, 0.82f, 0.92f };
    float cw = (x1 - x0) / 3.0f, cd = (z1 - z0) / 3.0f;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            float hh = (i == 1 && j == 1) ? h : h * LV[rng() % 4];
            float a = x0 + cw * i, b = z0 + cd * j;
            box({ a, 0, b }, { a + cw, hh, b + cd }, g);
            box({ a - 0.2f, hh - 1.5f, b - 0.2f }, { a + cw + 0.2f, hh, b + cd + 0.2f }, DARK);
        }
    float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, ah = std::min(20.0f, TOPY - h - 1.0f);
    for (int s = -1; s <= 1 && ah > 3.0f; s += 2) {
        box({ cx + s * cw * 0.25f - 0.35f, h, cz - 0.35f }, { cx + s * cw * 0.25f + 0.35f, h + ah, cz + 0.35f }, STEEL);
        box({ cx + s * cw * 0.25f - 0.5f, h + ah, cz - 0.5f }, { cx + s * cw * 0.25f + 0.5f, h + ah + 0.8f, cz + 0.5f }, RED_LAMP, false);
    }
}

// 쌓은 상자 (젠가식): 덩어리마다 모서리 쪽으로 엇갈려 얹히고 사이엔 어두운 틈 + 빛 줄
void stackTower(float x0, float x1, float z0, float z1, float h) {
    int n = 4 + rng() % 3;
    float seg = h / n, w = (x1 - x0) * 0.8f, d = (z1 - z0) * 0.8f;
    Material g = M(GLASS_TINT[rng() % 5], 8, 0.0f, 0.7f, 96.0f);
    Material line = bo::glow({ 1.0f, 0.9f, 0.75f }, 2.0f);
    for (int k = 0; k < n; ++k) {
        float ox = (rng() % 2) ? x0 : x1 - w, oz = (rng() % 2) ? z0 : z1 - d;
        float y0 = seg * k, y1 = seg * (k + 1) - 1.4f;
        box({ ox, y0, oz }, { ox + w, y1, oz + d }, g);
        box({ ox + 2.0f, y1, oz + 2.0f }, { ox + w - 2.0f, y1 + 1.4f, oz + d - 2.0f }, DARK);
        box({ ox + 1.9f, y1 + 0.5f, oz + 1.9f }, { ox + w - 1.9f, y1 + 0.8f, oz + d - 1.9f }, line, false);
        if (k == n - 1) roof(ox, ox + w, oz, oz + d, y1 + 1.4f);
    }
}

// Meshy 빌딩: 땅 칸에 맞게 늘려 세운다 (가로세로 따로, 높이 h). texScale 77.x = 셰이더가 밤 창불을 켠다
void meshyTower(Model* m, float x0, float x1, float z0, float z1, float h) {
    if (!m) { glassTower(x0, x1, z0, z1, h); return; }
    glm::vec3 e = m->bmax - m->bmin, c = (m->bmin + m->bmax) * 0.5f;
    bool rot = (e.x >= e.z) != ((x1 - x0) >= (z1 - z0));
    float lx = rot ? e.z : e.x, lz = rot ? e.x : e.z;
    glm::vec3 s((x1 - x0) / lx, h / e.y, (z1 - z0) / lz);
    Material mm = modelMaterial(glm::vec3(1.0f));
    mm.texScale = 77.0f + rf(0.0f, 0.9f);
    glm::mat4 T = glm::translate(glm::mat4(1.0f), { (x0 + x1) * 0.5f, 0.0f, (z0 + z1) * 0.5f }) * glm::scale(glm::mat4(1.0f), s) *
                  glm::rotate(glm::mat4(1.0f), rot ? PI * 0.5f : 0.0f, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z));
    addModel(m, T, mm, true);
}

// 벽돌 중층 (뉴욕): 처마, 지붕 물탱크, 길 쪽 면에 비상계단 (face: 길 쪽 방향 +x -x +z -z = 0..3)
void brickBuilding(float x0, float x1, float z0, float z1, float h, int face) {
    Material b = M(BRICK_COL[rng() % 3], 9, 0.0f, 0.1f, 12.0f);
    box({ x0, 0, z0 }, { x1, h, z1 }, b);
    box({ x0 - 0.6f, h - 1.2f, z0 - 0.6f }, { x1 + 0.6f, h, z1 + 0.6f }, CONCRETE);
    float tx = x0 + (x1 - x0) * 0.3f, tz = z0 + (z1 - z0) * 0.65f;
    if (waterTank) put(waterTank, { tx, h, tz }, rf(0, 6.28f));
    else {
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) box({ tx + sx * 1.6f - 0.15f, h, tz + sz * 1.6f - 0.15f }, { tx + sx * 1.6f + 0.15f, h + 4.0f, tz + sz * 1.6f + 0.15f }, STEEL);
        box({ tx - 2.0f, h + 4.0f, tz - 2.0f }, { tx + 2.0f, h + 8.5f, tz + 2.0f }, M({ 0.32f, 0.22f, 0.15f }, 0, 0.0f, 0.05f, 8.0f));
    }
    // 비상계단: 4m 마다 철 발코니 + 비스듬한 사다리 대신 세로 띠
    bool ax = face < 2;
    float fs = face == 0 ? x1 : face == 1 ? x0 : face == 2 ? z1 : z0, out = (face % 2 == 0) ? 1.0f : -1.0f;
    float c0 = ax ? z0 + (z1 - z0) * 0.25f : x0 + (x1 - x0) * 0.25f, c1 = c0 + 7.0f;
    for (float y = 8.0f; y < h - 2.0f; y += 4.0f) {
        if (ax) box({ std::min(fs, fs + out * 1.4f), y, c0 }, { std::max(fs, fs + out * 1.4f), y + 0.15f, c1 }, DARK);
        else box({ c0, y, std::min(fs, fs + out * 1.4f) }, { c1, y + 0.15f, std::max(fs, fs + out * 1.4f) }, DARK);
    }
    if (ax) box({ std::min(fs, fs + out * 1.4f), 8.0f, c0 + 3.3f }, { std::max(fs, fs + out * 1.4f), h - 2.0f, c0 + 3.7f }, DARK, false);
    else box({ c0 + 3.3f, 8.0f, std::min(fs, fs + out * 1.4f) }, { c0 + 3.7f, h - 2.0f, std::max(fs, fs + out * 1.4f) }, DARK, false);
}

// LED 광고판: 건물 면에 붙는 얇은 판 (face 방향으로 0.4m) + 같은 색 점광원
int ledLights = 0;
void billboard(glm::vec3 c, float w, float h, int face) {
    glm::vec3 col = LED_COL[rng() % 6];
    Material m{ col, 0.0f, 1.0f, 2.2f, 10, -1, (float)(rng() % 1000) };   // texScale: 광고 그림 번호
    glm::vec3 n = face == 0 ? glm::vec3(1, 0, 0) : face == 1 ? glm::vec3(-1, 0, 0) : face == 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1);
    glm::vec3 s = face < 2 ? glm::vec3(0.4f, h, w) : glm::vec3(w, h, 0.4f);
    addBox(c + n * 0.2f, s, m, false);
    if (ledLights < 10) { bo::light(c + n * 6.0f, col * 1.6f, 34.0f); ++ledLights; }
}

// Meshy 모델을 바닥에 놓는다: 긴 축을 alongX 쪽으로, flip 이면 반대로
void place(Model* m, float x, float z, bool alongX, bool flip, glm::vec3 tint = glm::vec3(1.0f), bool solid = true) {
    if (!m) return;
    glm::vec3 e = m->bmax - m->bmin, c = (m->bmin + m->bmax) * 0.5f;
    float yaw = ((e.x >= e.z) == alongX ? 0.0f : PI * 0.5f) + (flip ? PI : 0.0f);
    addModel(m, glm::translate(glm::mat4(1.0f), { x, 0.02f, z }) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                    glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z)), modelMaterial(tint), solid);
}

void build() {
    rng.seed(22022u);
    ledLights = 0;
    bo::shell({ 0.3f, 0.3f, 0.35f }, { 0.08f, 0.08f, 0.09f });
    const float H = bo::H;

    preloadModels(DIR, { "taxi", "sedan", "bus", "signal", "tree", "twist", "deco", "taper", "cylinder", "slant", "terrace", "prism",
                         "foodtruck", "kiosk", "watertank", "acunit", "hydrant", "bench" });
    waterTank = loadModel(DIR, "watertank");
    acUnit = loadModel(DIR, "acunit");
    const char* MESHY_TOWER[7] = { "twist", "deco", "taper", "cylinder", "slant", "terrace", "prism" };
    int meshyNext = (int)(rng() % 7);

    // ---------- 땅: 아스팔트 한 장 + 블록마다 인도 턱 ----------
    // 사분면 넷으로 (한 장이면 가운데가 바닥 포털 자리라 clearPortalZones 가 지운다). texScale = 사분면 번호 → 셰이더가 방 좌표로
    for (int q = 0; q < 4; ++q)
        addBox({ (q & 1 ? 0.5f : -0.5f) * H, 0.01f, (q & 2 ? 0.5f : -0.5f) * H }, { H, 0.02f, H },
               Material{ { 0.09f, 0.09f, 0.10f }, 0.6f, 64.0f, 0.0f, 11, -1, (float)q }, false);
    // 블록 6×6 = 36 개. 길은 가운데 대로(z, 폭 30)·큰길(x, 폭 26) + 양쪽에 폭 8 골목 둘씩 → 축마다 5 줄, 모두 10 줄
    //   x 골목 중심 ±41, ±68 / z 골목 중심 ±42, ±68 (room_22.frag roadMark 와 같은 값)
    const glm::vec2 XS[6] = { { -H, -72 }, { -64, -45 }, { -37, -13 }, { 13, 37 }, { 45, 64 }, { 72, H } };
    const glm::vec2 ZS[6] = { { -H, -72 }, { -64, -46 }, { -38, -15 }, { 15, 38 }, { 46, 64 }, { 72, H } };
    const Material WALK{ { 0.36f, 0.35f, 0.34f }, 0.2f, 24.0f, 0.0f, 12 };
    const float SW = 3.0f;    // 인도 폭
    // 한 땅에 건물 하나: Meshy 빌딩이 절반쯤, 나머지는 절차 건물 여러 종
    auto tower = [&](float x0, float x1, float z0, float z1, float h) {
        float lw = std::max(x1 - x0, z1 - z0);
        int r = (int)(rng() % 20);
        if (r < 9) meshyTower(loadModel(DIR, MESHY_TOWER[meshyNext++ % 7]), x0, x1, z0, z1, h);
        else if (r < 12) glassTower(x0, x1, z0, z1, h);
        else if (r < 14) decoTower(x0, x1, z0, z1, h);
        else if (r < 15) podiumTower(x0, x1, z0, z1, h);
        else if (r < 16 && lw >= 17.0f) twinTowers(x0, x1, z0, z1, h);
        else if (r < 18) bundledTower(x0, x1, z0, z1, h);
        else stackTower(x0, x1, z0, z1, h);
    };
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 6; ++j) {
            glm::vec2 X = XS[i], Z = ZS[j];
            addBox({ (X.x + X.y) * 0.5f, 0.1f, (Z.x + Z.y) * 0.5f }, { X.y - X.x, 0.2f, Z.y - Z.x }, WALK);
            float x0 = X.x + SW, x1 = X.y - SW, z0 = Z.x + SW, z1 = Z.y - SW;
            if (i == 0) x0 = X.x + 1.0f;
            if (i == 5) x1 = X.y - 1.0f;
            if (j == 0) z0 = Z.x + 1.0f;
            if (j == 5) z1 = Z.y - 1.0f;
            bool inner = (i == 2 || i == 3) && (j == 2 || j == 3);
            int faceX = i < 3 ? 0 : 1, faceZ = j < 3 ? 2 : 3;     // 가운데 쪽 면
            if (inner) {
                float h = rf(150, 172);
                int kind = (i - 2) * 2 + (j - 2);     // 넷 다 다르게: 유리 · 다발 튜브 · 아르데코 · 유리
                if (kind == 1) bundledTower(x0, x1, z0, z1, h);
                else if (kind == 2) decoTower(x0, x1, z0, z1, h);
                else glassTower(x0, x1, z0, z1, h);
                // 교차로를 보는 두 면에 LED 광고판 (타임스스퀘어·강남역)
                float fx = faceX == 0 ? x1 : x0, fz = faceZ == 2 ? z1 : z0;
                billboard({ fx, rf(12, 22), (z0 + z1) * 0.5f }, (z1 - z0) * 0.7f, rf(9, 14), faceX);
                billboard({ (x0 + x1) * 0.5f, rf(14, 26), fz }, (x1 - x0) * 0.7f, rf(9, 14), faceZ);
                if (kind != 1 && rng() % 2) billboard({ fx, rf(34, 50), (z0 + z1) * 0.5f }, (z1 - z0) * 0.45f, rf(14, 20), faceX);
                continue;
            }
            // 나머지 32 블록: 가운데에서 멀수록 조금 낮게. 긴 블록은 셋 중 하나꼴로 둘로 갈라 (벽돌 중층 + 타워 / 타워 둘)
            float ring = std::max(fabsf(i - 2.5f), fabsf(j - 2.5f));     // 1.5 또는 2.5
            float hmin = ring < 2.0f ? 110.0f : 60.0f, hmax = ring < 2.0f ? 172.0f : 150.0f;
            bool splitX = (x1 - x0) >= (z1 - z0);
            float lw = splitX ? x1 - x0 : z1 - z0;
            if (lw >= 16.0f && rng() % 3 == 0) {
                float m = splitX ? (x0 + x1) * 0.5f : (z0 + z1) * 0.5f;
                bool brick = rng() % 2;
                for (int half = 0; half < 2; ++half) {
                    float a0 = half ? m + 1.0f : (splitX ? x0 : z0), a1 = half ? (splitX ? x1 : z1) : m - 1.0f;
                    float bx0 = splitX ? a0 : x0, bx1 = splitX ? a1 : x1, bz0 = splitX ? z0 : a0, bz1 = splitX ? z1 : a1;
                    if (brick && half == 0) brickBuilding(bx0, bx1, bz0, bz1, rf(28, 60), splitX ? faceZ : faceX);
                    else tower(bx0, bx1, bz0, bz1, rf(hmin, hmax));
                }
            } else tower(x0, x1, z0, z1, rf(hmin, hmax));
        }

    // ---------- 길 위: 가로등, 버스 정류장, 지하철 입구, 고가 철도 ----------
    int lamps = 0;
    for (float x = -84.0f; x <= 84.0f; x += 24.0f)
        for (int s = -1; s <= 1; s += 2) {
            if (fabsf(x) < 14.0f) continue;
            float z = s * 13.6f;
            box({ x - 0.15f, 0.2f, z - 0.15f }, { x + 0.15f, 9.0f, z + 0.15f }, STEEL);
            box({ x - 0.15f, 8.8f, z - s * 3.0f - 0.15f }, { x + 0.15f, 9.0f, z + 0.15f }, STEEL);
            box({ x - 0.5f, 8.5f, z - s * 3.0f - 0.4f }, { x + 0.5f, 8.8f, z - s * 3.0f + 0.4f }, WARM_LAMP, false);
            if (lamps < 14) { bo::light({ x, 7.5f, z - s * 3.0f }, glm::vec3(1.0f, 0.8f, 0.55f) * 1.4f, 26.0f); ++lamps; }
        }
    for (float z = -84.0f; z <= 84.0f; z += 24.0f)
        for (int s = -1; s <= 1; s += 2) {
            if (fabsf(z) < 16.0f) continue;
            float x = s * 11.6f;
            box({ x - 0.15f, 0.2f, z - 0.15f }, { x + 0.15f, 9.0f, z + 0.15f }, STEEL);
            box({ x - s * 2.5f - 0.4f, 8.5f, z - 0.5f }, { x - s * 2.5f + 0.4f, 8.8f, z + 0.5f }, WARM_LAMP, false);
            box({ x - s * 2.5f - 0.15f, 8.8f, z - 0.15f }, { x + 0.15f, 9.0f, z + 0.15f }, STEEL);
        }
    // 버스 정류장 (대로 인도, 유리 벽 + 빛나는 광고)
    for (float x : { -52.0f, 52.0f }) {
        float z = x < 0 ? 13.0f : -13.0f, s = x < 0 ? 1.0f : -1.0f;
        box({ x - 4.0f, 2.8f, z - 1.0f }, { x + 4.0f, 3.0f, z + 1.0f }, STEEL);
        addBox({ x, 1.5f, z + s * 0.9f }, { 8.0f, 2.6f, 0.08f }, Material{ { 0.5f, 0.6f, 0.7f }, 0.8f, 96.0f, 0.15f, PAT_PLAIN }, true);
        billboard({ x + 4.0f, 1.6f, z }, 1.8f, 2.4f, 0);
    }
    // 지하철 입구 (초록 난간 + 내려가는 어두운 계단 입구)
    for (glm::vec2 p : { glm::vec2(-22, -13), glm::vec2(22, 13) }) {
        float x = p.x, z = p.y;
        for (int s = -1; s <= 1; s += 2) box({ x - 3.0f, 0.2f, z + s * 1.4f - 0.1f }, { x + 3.0f, 1.3f, z + s * 1.4f + 0.1f }, GREEN_RAIL);
        box({ x + 2.9f, 0.2f, z - 1.4f }, { x + 3.1f, 1.3f, z + 1.4f }, GREEN_RAIL);
        addBox({ x - 0.5f, 0.21f, z }, { 5.0f, 0.02f, 2.6f }, DARK, false);
        box({ x - 3.2f, 0.2f, z - 0.15f }, { x - 2.9f, 2.6f, z + 0.15f }, GREEN_RAIL);
        addBox({ x - 3.05f, 2.8f, z }, { 0.5f, 0.5f, 0.5f }, bo::glow({ 0.3f, 1.0f, 0.4f }, 3.0f), false);
    }
    // 고가 철도 (z = +68 골목 위 10m, 기둥 12m 마다, 철로 + 가장자리 보)
    {
        const float zc = 68.0f, y = 10.0f;
        box({ -H, y - 0.8f, zc - 4.0f }, { H, y, zc + 4.0f }, STEEL);
        for (int s = -1; s <= 1; s += 2) {
            box({ -H, y, zc + s * 3.9f - 0.2f }, { H, y + 1.6f, zc + s * 3.9f + 0.2f }, STEEL);
            box({ -H, y, zc + s * 1.4f - 0.1f }, { H, y + 0.25f, zc + s * 1.4f + 0.1f }, DARK);
        }
        for (float x = -84.0f; x <= 84.0f; x += 12.0f)
            for (int s = -1; s <= 1; s += 2) box({ x - 0.35f, 0.2f, zc + s * 3.4f - 0.35f }, { x + 0.35f, y - 0.8f, zc + s * 3.4f + 0.35f }, STEEL);
        bo::light({ -40, y - 1.5f, zc }, glm::vec3(0.6f, 0.75f, 1.0f) * 1.2f, 22.0f);
        bo::light({ 40, y - 1.5f, zc }, glm::vec3(0.6f, 0.75f, 1.0f) * 1.2f, 22.0f);
    }

    // ---------- Meshy: 차·택시·버스(엄폐물), 신호등, 가로수 ----------
    Model* taxi = loadModel(DIR, "taxi");
    Model* sedan = loadModel(DIR, "sedan");
    Model* bus = loadModel(DIR, "bus");
    Model* signal = loadModel(DIR, "signal");
    Model* tree = loadModel(DIR, "tree");
    const glm::vec3 CAR_TINT[5] = { { 1, 1, 1 }, { 0.25f, 0.25f, 0.28f }, { 0.7f, 0.15f, 0.12f }, { 0.2f, 0.3f, 0.6f }, { 0.55f, 0.55f, 0.6f } };
    auto car = [&](float x, float z, bool alongX, bool flip) {
        int r = (int)(rng() % 10);
        if (r < 4) place(taxi, x, z, alongX, flip);
        else place(sedan, x, z, alongX, flip, CAR_TINT[rng() % 5]);
    };
    // 대로 4 차선 (z = ±2.9, ±8.3): 교차로·포털 아래는 비운다
    for (float lz : { -8.3f, -2.9f, 2.9f, 8.3f })
        for (float x = -84.0f; x <= 84.0f; x += rf(9.0f, 16.0f)) {
            if (fabsf(x) < 22.0f || rng() % 3 == 0) continue;
            car(x, lz, true, lz < 0);
        }
    for (float lx : { -4.4f, 4.4f })
        for (float z = -84.0f; z <= 84.0f; z += rf(10.0f, 18.0f)) {
            if (fabsf(z) < 24.0f || rng() % 3 == 0) continue;
            car(lx, z, false, lx > 0);
        }
    // 골목: x 방향 (z = ±42, ±68), z 방향 (x = ±41). x = ±68 골목엔 푸드트럭
    for (float zc : { -68.0f, -42.0f, 42.0f })     // +68 은 고가 철도 기둥 사이라 비움
        for (float x = -84.0f; x <= 84.0f; x += rf(12.0f, 22.0f)) {
            if (fabsf(x) < 18.0f || fabsf(fabsf(x) - 41.0f) < 6.0f || fabsf(fabsf(x) - 68.0f) < 6.0f || rng() % 2) continue;
            bool d = rng() % 2;
            car(x, zc + (d ? 2.0f : -2.0f), true, d);
        }
    for (float xc : { -41.0f, 41.0f })
        for (float z = -84.0f; z <= 84.0f; z += rf(12.0f, 22.0f)) {
            if (fabsf(z) < 20.0f || fabsf(fabsf(z) - 42.0f) < 6.0f || fabsf(fabsf(z) - 68.0f) < 6.0f || rng() % 2) continue;
            bool d = rng() % 2;
            car(xc + (d ? 2.0f : -2.0f), z, false, d);
        }
    place(bus, -36.0f, 8.3f, true, false);
    place(bus, 36.0f, -8.3f, true, true);
    place(bus, 4.4f, -50.0f, false, false);
    // 교차로 네 모서리 신호등 (팔이 길 쪽으로)
    if (signal) {
        glm::vec3 e = signal->bmax - signal->bmin;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) {
                float x = sx * 12.0f, z = sz * 14.0f;
                float yaw = (e.x >= e.z ? 0.0f : PI * 0.5f) + (sx * sz > 0 ? 0.0f : PI);
                glm::vec3 c = (signal->bmin + signal->bmax) * 0.5f;
                addModel(signal, glm::translate(glm::mat4(1.0f), { x, 0.2f, z }) * glm::rotate(glm::mat4(1.0f), yaw + (sz < 0 ? PI : 0.0f), glm::vec3(0, 1, 0)) *
                                     glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, signal->bmin.y, c.z)), modelMaterial(), false);
            }
    }
    // 가로수: 대로 양쪽 인도 (가로등 사이)
    for (float x = -72.0f; x <= 72.0f; x += 24.0f)
        for (int s = -1; s <= 1; s += 2)
            if (fabsf(x) > 14.0f) place(tree, x, s * 13.4f, true, rng() % 2, glm::vec3(1.0f), false);

    // 길거리 소품 (Meshy): 바깥 길에 푸드트럭, 인도에 가판대·소화전·벤치
    Model* truck = loadModel(DIR, "foodtruck");
    Model* kiosk = loadModel(DIR, "kiosk");
    Model* hydrant = loadModel(DIR, "hydrant");
    Model* bench = loadModel(DIR, "bench");
    for (glm::vec2 p : { glm::vec2(-66.0f, -28), glm::vec2(66.0f, 28), glm::vec2(-66.0f, 80), glm::vec2(66.0f, -54) }) {
        put(truck, { p.x, 0.02f, p.y }, PI * 0.5f + (p.x > 0 ? PI : 0.0f));
        bo::light({ p.x + (p.x > 0 ? -3.0f : 3.0f), 3.5f, p.y }, glm::vec3(1.0f, 0.7f, 0.4f), 12.0f);
    }
    for (glm::vec3 p : { glm::vec3(-29, 17, 0), glm::vec3(29, -17, 0), glm::vec3(15, 31, 1), glm::vec3(-15, -31, 1) })
        put(kiosk, { p.x, 0.2f, p.y }, p.z > 0.5f ? PI * 0.5f : 0.0f);
    for (float x : { -60.0f, -20.0f, 20.0f, 60.0f })
        for (int s = -1; s <= 1; s += 2) put(hydrant, { x + s * 2.0f, 0.2f, s * 15.8f }, 0.0f, false);
    for (float x : { -54.0f, 54.0f, -80.0f, 80.0f })
        for (int s = -1; s <= 1; s += 2) put(bench, { x, 0.2f, s * 16.4f }, s > 0 ? PI : 0.0f);

    // ---------- 빛: 교차로 위, 달빛 보조 ----------
    bo::light({ 0, 14, 0 }, glm::vec3(0.9f, 0.85f, 1.0f) * 1.2f, 40.0f);
}

// 밤하늘 돔 (room_22.frag 무늬 13). 방 draw 는 구조물 다음이라 깊이 검사를 켠 채 빈 곳만 채운다
void draw() {
    if (shadowPass) return;
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto P = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(300.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 13, -1, globalTime });
    glDepthMask(GL_TRUE);
}

}  // namespace r22

REGISTER_ROOM(RoomDef{ 22, "DOWNTOWN", "rooms/room_22.frag", r22::build, nullptr, r22::draw, STYLE_OW });   // 후처리: AO·블룸·ACES·FXAA·색 보정
