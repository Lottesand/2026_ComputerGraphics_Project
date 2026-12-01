// 3번 칸: 엘리베이터 홀. 사방이 막힌 거대한 콘크리트 홀 안에 여러 방향(세로·가로)의 승강로가 서 있고,
// 칸은 층마다 멈추며 오르내리거나(움직임) 멈춰 서 있다. 칸 바닥·지붕은 밟고 탈 수 있고 줄도 걸린다 (타고 가고, 매달린 채 끌려간다).
//   승강로: 짙은 강철 기둥 넷 + 24m 마다 테, 꼭대기에 권상기. 층(24m 마다)에 노란 난간 승강장, 이웃 승강로를 잇는 다리
//   가로 승강로: 벽에서 가운데 쪽으로 누운 승강로, 칸이 옆으로 오간다
//   벽: 콘크리트 판, 세로 조명 줄, 층마다 노란 사선 띠(셰이더). 벽 승강장엔 엘리베이터 문과 호출 버튼
// 비워 둘 자리: 가운데 기둥 공간(바닥·천장 포털, 시작 자리)과 벽 포털에서 가운데로 이어지는 길
// 모델(Meshy): car, doors, panel, pulley
#include "blockout.h"

static const char* DIR = "assets/rooms/03/";
static const float H = ROOM_HALF, TOP = ROOM_HALF * 2.0f;
static const float SH = 11.0f;      // 승강로 너비
static const float LV = 24.0f;      // 층 간격

static const Material WALL{ glm::vec3(0.55f), 0.15f, 16.0f, 0.01f, 8 };         // 무늬 8: 콘크리트 벽 (발광 > 0: 그림자 패스에서 빠짐)
static const Material VOID{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 18 };           // 포털 구멍 너머
static const Material HAZARD{ glm::vec3(1.0f), 0.3f, 24.0f, 0.0f, 11 };        // 무늬 11: 검정·노랑 사선
static const Material HIDDEN{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 };

static bool keepClear(glm::vec3 p, float r) {
    if (std::max(fabsf(p.x), fabsf(p.z)) < 12.0f + r) return true;            // 가운데 (바닥·천장 포털)
    for (const glm::vec3& d : FACE_DIRS) {
        if (d.y != 0.0f) continue;
        glm::vec3 portal = ROOM_C + d * (H - 2.0f), inner = ROOM_C + d * 12.0f, ab = inner - portal;
        if (glm::length(p - portal) < 14.0f + r) return true;
        float t = glm::clamp(glm::dot(p - portal, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        if (glm::length(p - (portal + ab * t)) < 8.0f + r) return true;
    }
    return false;
}

// ---- 칸: 방향 dir(세로·가로·대각선) 위의 멈춤 자리들을 오가며 자리마다 잠깐 선다. 칸은 늘 똑바로 서 있다 ----
struct Car {
    glm::vec3 base, dir;        // 칸 바닥 = base + dir * s
    std::vector<float> stops;   // 축 위 멈춤 자리 (칸 바닥/뒤끝 기준)
    float speed, phase, yaw;
    bool moving;
};
static std::vector<Car> cars;
static Model *carM = nullptr, *doorsM = nullptr, *panelM = nullptr, *pulleyM = nullptr;
static float t3 = 0.0f;
static std::vector<glm::mat4> beams;      // 대각선 승강로 레일 (축 정렬 상자로 못 만들어 매 프레임 돌린 상자로 그린다, 충돌 없음)
static const Material STEEL{ glm::vec3(0.07f, 0.075f, 0.085f), 0.5f, 32.0f, 0.0f, PAT_PLAIN };     // 짙은 강철 (녹 텍스처 없이)
static const float CABIN_W = 5.0f, CABIN_H = 6.0f, PAUSE = 2.5f;     // 구운 칸 4.35 x 6 x 6m: 바닥·지붕 충돌은 5m 정사각

static float carS(const Car& c) {
    if (!c.moving || c.stops.size() < 2) return c.stops.empty() ? 0.0f : c.stops[0];
    // 앞으로 갔다가 되돌아오는 한 바퀴: 구간마다 (거리/속도 + 멈춤)
    float total = 0.0f;
    for (size_t i = 0; i + 1 < c.stops.size(); ++i) total += fabsf(c.stops[i + 1] - c.stops[i]) / c.speed + PAUSE;
    float t = fmodf(t3 + c.phase, total * 2.0f);
    bool back = t >= total;
    if (back) t -= total;
    int n = (int)c.stops.size();
    for (int i = 0; i + 1 < n; ++i) {
        float a = c.stops[back ? n - 1 - i : i], b = c.stops[back ? n - 2 - i : i + 1];
        float leg = fabsf(b - a) / c.speed;
        if (t < PAUSE) return a;
        t -= PAUSE;
        if (t < leg) return glm::mix(a, b, glm::smoothstep(0.0f, 1.0f, t / leg));
        t -= leg;
    }
    return c.stops[back ? 0 : n - 1];
}
static glm::vec3 carPos(const Car& c) {     // 칸 바닥 가운데
    return c.base + c.dir * carS(c);
}

// 칸 바닥·지붕: 보이지 않는 움직이는 상자 (번호표 = 칸 번호*2 + 0 바닥 / 1 지붕)
static const float TAG = 1000.0f;
static void movingBox(int id, glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, HIDDEN, true };
    b.hidden = true;
    b.moving = true;
    b.mat.texScale = TAG + (float)id;
    localBoxes.push_back(b);
}
static glm::vec3 carPart(int id) {
    glm::vec3 p = carPos(cars[id / 2]);
    return p + glm::vec3(0, id % 2 ? CABIN_H - 0.25f : 0.25f, 0);
}

static void build() {
    preloadModels(DIR, { "car", "doors", "panel", "pulley" });
    carM = loadModel(DIR, "car");
    doorsM = loadModel(DIR, "doors");
    panelM = loadModel(DIR, "panel");
    pulleyM = loadModel(DIR, "pulley");
    cars.clear();
    beams.clear();
    bo::shell({ 0.5f, 0.5f, 0.5f }, { 0.42f, 0.41f, 0.40f });
    std::mt19937 r(3u * 7919u + 17u);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    auto U = [&](float a, float b) { return a + (b - a) * u(r); };

    const Material& steel = STEEL;
    const Material yellow = bo::mat({ 0.95f, 0.62f, 0.12f }, TEX_METAL, 2.0f, 0.4f, 32.0f);
    const Material conc{ glm::vec3(0.55f), 0.15f, 16.0f, 0.0f, 8 };     // 발판·다리: 벽과 같은 콘크리트 셰이더 (그림자는 드리운다)
    const Material lamp = bo::glow({ 1.0f, 0.86f, 0.62f }, 2.6f);
    const glm::vec3 warmL{ 2.2f, 1.8f, 1.2f };

    // ===== 벽·천장: 콘크리트 (셰이더). 면마다 가운데 포털 자리 14m 를 비운 네 조각 + 구멍 너머 어두운 판 =====
    const float h = 7.0f, T = 2.0f;
    for (int f = 0; f < 6; ++f) {
        glm::vec3 d = FACE_DIRS[f];
        if (d.y < -0.5f) continue;
        glm::vec3 ad = glm::abs(d), c = ROOM_C + d * (H - T * 0.5f);
        int a = ad.x > 0.5f ? 1 : 0, b = ad.z > 0.5f ? 1 : 2;
        if (ad.y > 0.5f) { a = 0; b = 2; }
        for (int k = 0; k < 4; ++k) {
            glm::vec3 lo = c - ad * (T * 0.5f), hi = c + ad * (T * 0.5f);
            float lo0 = -H, hi0 = H, lo1 = -H, hi1 = H;
            if (k == 0) hi0 = -h; else if (k == 1) lo0 = h; else { lo0 = -h; hi0 = h; if (k == 2) hi1 = -h; else lo1 = h; }
            lo[a] = ROOM_C[a] + lo0; hi[a] = ROOM_C[a] + hi0;
            lo[b] = ROOM_C[b] + lo1; hi[b] = ROOM_C[b] + hi1;
            addBox((lo + hi) * 0.5f, hi - lo, WALL);
        }
        addBox(ROOM_C + d * (H + 3.0f), glm::mix(glm::vec3(20.0f), glm::vec3(1.0f), ad), VOID, false);
    }

    // 노란 난간: 발판 가장자리 (열린 변만). dir = 바깥쪽
    auto railing = [&](glm::vec3 c, glm::vec3 along, float len) {
        glm::vec3 ad = glm::abs(along);
        glm::vec3 thin = (glm::vec3(1.0f) - ad) * 0.12f;
        addBox(c + glm::vec3(0, 1.1f, 0), ad * len + thin + glm::vec3(0, 0.12f, 0), yellow);                // 손잡이
        addBox(c + glm::vec3(0, 0.55f, 0), ad * len + thin + glm::vec3(0, 0.06f, 0), yellow, false);       // 중간 살
        for (float s = -len * 0.5f; s <= len * 0.5f + 0.01f; s += len / std::max(1.0f, floorf(len / 2.5f)))
            addBox(c + along * s + glm::vec3(0, 0.55f, 0), glm::vec3(0.12f, 1.1f, 0.12f), yellow, false);
    };
    // 승강장 발판: 윗면 y, 가운데 c, 크기 (w, d). 가장자리에 노란 줄 + 열린 세 변 난간 (open 쪽 = 승강로 쪽은 비움)
    auto landing = [&](glm::vec3 c, float w, float d, glm::vec3 toShaft) {
        if (keepClear(c, std::max(w, d) * 0.5f)) return false;
        addBox(c - glm::vec3(0, 0.4f, 0), glm::vec3(w, 0.8f, d), conc);
        glm::vec3 side(toShaft.z, 0, -toShaft.x);
        float along = fabsf(side.x) > 0.5f ? w : d, deep = fabsf(side.x) > 0.5f ? d : w;
        addBox(c + toShaft * (deep * 0.5f - 0.3f) + glm::vec3(0, 0.02f, 0), glm::abs(side) * along + glm::abs(toShaft) * 0.6f + glm::vec3(0, 0.04f, 0), HAZARD, false);
        railing(c - toShaft * (deep * 0.5f - 0.1f), side, along);
        railing(c + side * (along * 0.5f - 0.1f), toShaft, deep);
        railing(c - side * (along * 0.5f - 0.1f), toShaft, deep);
        return true;
    };

    // ===== 세로 승강로 =====
    struct Shaft { float x, z; };
    std::vector<Shaft> shafts;
    std::vector<glm::vec2> grid;
    for (int i = -3; i <= 3; ++i)
        for (int j = -3; j <= 3; ++j) grid.push_back({ i * 22.0f, j * 22.0f });
    std::shuffle(grid.begin(), grid.end(), r);
    const int TOPLV = (int)((TOP - 14.0f) / LV);     // 맨 위 층 번호 (권상기 밑)
    for (glm::vec2 g : grid) {
        if (shafts.size() >= 40) break;
        float x = g.x, z = g.y;
        if (keepClear({ x, H, z }, SH * 0.5f) || keepClear({ x, 5.0f, z }, SH * 0.5f)) continue;     // 벽 포털 높이에서도 비켜 선다
        shafts.push_back({ x, z });
        float hs = SH * 0.5f;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                addBox({ x + sx * (hs - 0.35f), TOP * 0.5f, z + sz * (hs - 0.35f) }, { 0.7f, TOP, 0.7f }, steel);
        // 승강로 한 변(가끔 두 변)은 콘크리트 뒷벽, 칸이 미끄러지는 가이드 레일 둘
        int backSide = (int)(r() % 4);
        for (int k = 0; k < 4; ++k) {
            if (k != backSide && !(k == (backSide + 1) % 4 && u(r) < 0.25f)) continue;
            glm::vec3 d = FACE_DIRS[k == 0 ? 0 : (k == 1 ? 1 : (k == 2 ? 4 : 5))];
            glm::vec3 ad = glm::abs(d);
            addBox(glm::vec3(x, TOP * 0.5f, z) + d * (hs - 0.25f), ad * 0.5f + (glm::vec3(1.0f) - ad) * (SH - 1.4f) * glm::vec3(1, 0, 1) + glm::vec3(0, TOP, 0), WALL);
            glm::vec3 sd(d.z, 0, -d.x);
            for (int s2 = -1; s2 <= 1; s2 += 2)
                addBox(glm::vec3(x, TOP * 0.5f, z) + d * (hs - 0.8f) + sd * (s2 * 2.6f), glm::vec3(0.25f, TOP, 0.25f) + ad * 0.25f, steel, false);
        }
        for (int l = 1; l <= TOPLV + 1; ++l) {          // 층마다 테 (네 변 들보)
            float y = l * LV - 0.3f;
            addBox({ x, y, z + hs - 0.3f }, { SH, 0.6f, 0.6f }, steel);
            addBox({ x, y, z - hs + 0.3f }, { SH, 0.6f, 0.6f }, steel);
            addBox({ x + hs - 0.3f, y, z }, { 0.6f, 0.6f, SH }, steel);
            addBox({ x - hs + 0.3f, y, z }, { 0.6f, 0.6f, SH }, steel);
        }
        if (pulleyM) addModel(pulleyM, glm::translate(glm::mat4(1.0f), glm::vec3(x, TOP - 2.0f - 9.0f, z)), modelMaterial(), true);   // 꼭대기 권상기

        // 칸: 1~2대 (2대면 아래·위 구간을 나눠 맡아 부딪히지 않는다), 85% 는 움직인다. 멈춤 자리 = 층 높이들
        int nCars = u(r) < 0.55f ? 2 : 1, split = TOPLV / 2;
        for (int k = 0; k < nCars; ++k) {
            Car c;
            c.base = { x, 0.0f, z };
            c.dir = { 0, 1, 0 };
            int lo = nCars == 1 ? (int)(r() % 3) : (k == 0 ? 0 : split + 1);
            int hi = nCars == 1 ? TOPLV - (int)(r() % 3) : (k == 0 ? split - 1 : TOPLV);
            for (int l = lo; l <= hi; ++l) if (u(r) < 0.5f || l == lo || l == hi) c.stops.push_back(l * LV);
            c.moving = u(r) < 0.85f;
            if (!c.moving) { float s = c.stops[r() % c.stops.size()] + (u(r) < 0.3f ? U(4.0f, 14.0f) : 0.0f); c.stops = { s }; }   // 몇 대는 층 사이에 멈춰 섰다
            c.speed = U(6.0f, 16.0f);
            c.phase = U(0.0f, 100.0f);
            c.yaw = 90.0f * (float)(r() % 4);
            cars.push_back(c);
        }

        // 승강장: 층 몇 곳에 한 변으로 붙은 발판
        for (int l = 1; l <= TOPLV; ++l) {
            if (u(r) > 0.35f) continue;
            glm::vec3 dir = FACE_DIRS[r() % 4 == 0 ? 0 : (r() % 2 ? 1 : (r() % 2 ? 4 : 5))];
            if (dir.y != 0.0f) dir = glm::vec3(1, 0, 0);
            glm::vec3 c2 = glm::vec3(x, l * LV, z) + dir * (hs + 3.5f);
            if (landing(c2, fabsf(dir.x) > 0.5f ? 7.0f : SH, fabsf(dir.x) > 0.5f ? SH : 7.0f, -dir) && u(r) < 0.4f) {
                addBox(c2 + glm::vec3(0, 3.2f, 0) + dir * 3.0f, glm::vec3(fabsf(dir.x) > 0.5f ? 0.3f : 1.6f, 0.15f, fabsf(dir.x) > 0.5f ? 1.6f : 0.3f), lamp, false);
                bo::light(c2 + glm::vec3(0, 3.0f, 0), warmL * 0.8f, 14.0f);
            }
        }
    }

    // ===== 가로·대각선 승강로: 세로 승강로 사이 골목(좌표 ±11, ±33, ±55, ±77)을 따라 눕거나 비스듬히 선다 =====
    // 이미 놓은 승강로 길 위 점들과 7m 안으로 겹치지 않게 (골목끼리 엇갈리는 자리)
    std::vector<glm::vec3> used;
    auto clearPath = [&](glm::vec3 p0, glm::vec3 p1, float rad) {
        float L = glm::length(p1 - p0);
        for (float t = 0.0f; t <= L; t += 3.0f) {
            glm::vec3 p = p0 + (p1 - p0) * (t / L);
            if (keepClear(p + glm::vec3(0, CABIN_H * 0.5f, 0), rad) || p.y < 2.0f || p.y > TOP - 14.0f) return false;
            for (const glm::vec3& q : used) if (glm::length(p - q) < 8.0f) return false;
        }
        return true;
    };
    auto markPath = [&](glm::vec3 p0, glm::vec3 p1) {
        float L = glm::length(p1 - p0);
        for (float t = 0.0f; t <= L; t += 3.0f) used.push_back(p0 + (p1 - p0) * (t / L));
    };
    // 돌린 상자 (가운데 c, 긴 축 a 길이 len, 굵기 w) → 대각선 레일
    auto beam = [&](glm::vec3 c, glm::vec3 a, float len, float w) {
        glm::vec3 n1 = glm::normalize(glm::cross(a, glm::vec3(0, 1, 0))), n2 = glm::cross(n1, a);
        glm::mat4 M(glm::vec4(a, 0), glm::vec4(n2, 0), glm::vec4(n1, 0), glm::vec4(c, 1));
        beams.push_back(M * glm::scale(glm::mat4(1.0f), glm::vec3(len, w, w)));
    };
    auto addCar = [&](glm::vec3 p0, glm::vec3 p1, float yaw, float movingP) {
        Car c;
        c.base = p0;
        float L = glm::length(p1 - p0);
        c.dir = (p1 - p0) / L;
        c.stops = { 0.0f };
        if (L > 40.0f && u(r) < 0.5f) c.stops.push_back(L * 0.5f);
        c.stops.push_back(L);
        c.moving = u(r) < movingP;
        if (!c.moving) c.stops = { c.stops[r() % c.stops.size()] };
        c.speed = U(5.0f, 13.0f);
        c.phase = U(0.0f, 100.0f);
        c.yaw = yaw;
        cars.push_back(c);
    };
    const float LANES[8] = { -77, -55, -33, -11, 11, 33, 55, 77 };
    for (int n = 0, horiz = 0, diag = 0; n < 400 && (horiz < 12 || diag < 14); ++n) {
        bool alongX = r() % 2;
        glm::vec3 axisV = alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1), side(axisV.z, 0, axisV.x);
        float lat = LANES[r() % 8], sgn = r() % 2 ? 1.0f : -1.0f;
        bool isDiag = diag < 14 && (horiz >= 12 || u(r) < 0.55f);
        float a0 = U(16.0f, 30.0f), a1 = H - 5.0f;                 // 골목 위 범위 (가운데 쪽 ~ 벽)
        float y0 = U(4.0f, TOP - 60.0f);
        float rise = isDiag ? (a1 - a0) * (u(r) < 0.5f ? 1.0f : 0.6f) * (u(r) < 0.5f ? 1.0f : -1.0f) : 0.0f;   // 45° 또는 31°, 오르거나 내리거나
        if (y0 + rise < 4.0f || y0 + rise > TOP - 16.0f) continue;
        glm::vec3 p0 = axisV * (sgn * a0) + side * lat + glm::vec3(0, y0, 0);
        glm::vec3 p1 = axisV * (sgn * a1) + side * lat + glm::vec3(0, y0 + rise, 0);
        if (!clearPath(p0, p1, 4.0f)) continue;
        markPath(p0, p1);
        float hs = 4.2f, L = glm::length(p1 - p0);
        glm::vec3 a = (p1 - p0) / L, mid = (p0 + p1) * 0.5f;
        float yaw = alongX ? 90.0f : 0.0f;
        if (!isDiag) {
            ++horiz;
            for (int sy = 0; sy <= 1; ++sy)                          // 네 모서리 긴 레일 (밟고 줄도 건다)
                for (int ss = -1; ss <= 1; ss += 2)
                    addBox(mid + glm::vec3(0, sy ? CABIN_H + 1.0f : -0.4f, 0) + side * (ss * hs), axisV * L + (glm::vec3(1.0f) - axisV) * 0.6f, steel);
            for (float t = 0.0f; t <= L + 0.1f; t += 12.0f)          // 12m 마다 문틀 테
                for (int ss = -1; ss <= 1; ss += 2)
                    addBox(p0 + a * t + glm::vec3(0, CABIN_H * 0.5f + 0.3f, 0) + side * (ss * hs), glm::vec3(0.6f, CABIN_H + 1.4f, 0.6f), steel);
            landing(p0 - axisV * sgn * 4.5f, alongX ? 7.0f : 9.0f, alongX ? 9.0f : 7.0f, axisV * sgn);
            addCar(p0 + a * (CABIN_W * 0.5f), p1 - a * (CABIN_W * 0.5f), yaw, 0.85f);
        } else {
            ++diag;
            for (int sy = 0; sy <= 1; ++sy)                          // 비스듬한 레일 넷 (그리기만)
                for (int ss = -1; ss <= 1; ss += 2)
                    beam(mid + glm::vec3(0, sy ? CABIN_H + 1.0f : -0.4f, 0) + side * (ss * hs), a, L, 0.6f);
            for (float t = 0.0f; t <= L + 0.1f; t += 10.0f) {        // 10m 마다 침목 + 세운 기둥
                glm::vec3 p = p0 + a * t;
                addBox(p + glm::vec3(0, -0.4f, 0), side * (2.0f * hs + 0.6f) + glm::abs(axisV) * 0.6f + glm::vec3(0, 0.5f, 0), steel);
                for (int ss = -1; ss <= 1; ss += 2) addBox(p + glm::vec3(0, CABIN_H * 0.5f + 0.3f, 0) + side * (ss * hs), glm::vec3(0.5f, CABIN_H + 1.4f, 0.5f), steel, false);
            }
            landing(p0 - axisV * sgn * 4.5f, alongX ? 7.0f : 9.0f, alongX ? 9.0f : 7.0f, axisV * sgn);
            landing(p1 + axisV * sgn * 0.5f + glm::vec3(0, 0, 0), alongX ? 6.0f : 9.0f, alongX ? 9.0f : 6.0f, -axisV * sgn);
            addCar(p0 + a * (CABIN_W * 0.5f), p1 - a * (CABIN_W * 0.5f), yaw, 0.95f);
        }
    }
    // ===== 이웃 승강로를 잇는 다리 (같은 층, 22m 이웃) =====
    for (size_t i = 0; i < shafts.size(); ++i)
        for (size_t j = i + 1; j < shafts.size(); ++j) {
            glm::vec2 a(shafts[i].x, shafts[i].z), b(shafts[j].x, shafts[j].z);
            if (fabsf(glm::length(a - b) - 22.0f) > 0.5f || u(r) > 0.45f) continue;
            float y = (float)(1 + r() % TOPLV) * LV;
            glm::vec2 dir = glm::normalize(b - a);
            glm::vec3 p0(a.x + dir.x * SH * 0.5f, y, a.y + dir.y * SH * 0.5f), p1(b.x - dir.x * SH * 0.5f, y, b.y - dir.y * SH * 0.5f);
            if (keepClear((p0 + p1) * 0.5f, 3.0f)) continue;
            bool hit = false;                                // 가로·대각선 승강로 길을 막지 않게
            for (const glm::vec3& q : used) hit |= glm::length(q - (p0 + p1) * 0.5f) < 9.0f;
            if (hit) continue;
            bo::bridge(p0, p1, 3.0f, conc, 1.1f, &yellow);
        }

    // ===== 벽 승강장: 엘리베이터 문 + 호출 버튼 + 난간 + 등 (그림 속 벽처럼) =====
    for (int n = 0, placed = 0; n < 200 && placed < 18; ++n) {
        glm::vec3 d = FACE_DIRS[r() % 6];
        if (d.y != 0.0f) continue;
        glm::vec3 side(d.z, 0, -d.x);
        float y = (float)(r() % (TOPLV + 1)) * LV, s = U(-70.0f, 70.0f);
        glm::vec3 c = d * (H - T - 4.0f) + side * s + glm::vec3(0, y, 0);
        if (keepClear(c, 6.0f)) continue;
        bool nearShaft = false;
        for (const Shaft& sh : shafts) nearShaft |= std::max(fabsf(c.x - sh.x), fabsf(c.z - sh.z)) < SH * 0.5f + 7.0f;
        if (nearShaft) continue;
        ++placed;
        if (y > 0.5f) {
            addBox(c - glm::vec3(0, 0.4f, 0), glm::abs(side) * 14.0f + glm::abs(d) * 8.0f + glm::vec3(0, 0.8f, 0), conc);
            addBox(c - d * 3.7f + glm::vec3(0, 0.02f, 0), glm::abs(side) * 14.0f + glm::abs(d) * 0.6f + glm::vec3(0, 0.04f, 0), HAZARD, false);
            railing(c - d * 3.9f, side, 14.0f);
            railing(c + side * 6.9f, d, 8.0f);
            railing(c - side * 6.9f, d, 8.0f);
        }
        float yaw = glm::degrees(atan2f(-d.x, -d.z));
        glm::vec3 wall = d * (H - T) + side * s + glm::vec3(0, y, 0);     // 벽 안쪽 면
        glm::mat4 rot = glm::rotate(glm::mat4(1.0f), glm::radians(yaw), glm::vec3(0, 1, 0));
        if (doorsM) addModel(doorsM, glm::translate(glm::mat4(1.0f), wall - d * 1.07f) * rot, modelMaterial(), false);    // 문 모델 깊이 2.13m
        if (panelM) addModel(panelM, glm::translate(glm::mat4(1.0f), wall - d * 0.05f + side * 3.9f + glm::vec3(0, 1.3f, 0)) * rot, modelMaterial(), false);
        addBox(wall - d * 0.15f + glm::vec3(0, 5.8f, 0), glm::abs(side) * 3.5f + glm::vec3(0, 0.25f, 0) + glm::abs(d) * 0.2f, lamp, false);
        bo::light(c + glm::vec3(0, 4.0f, 0), warmL, 16.0f);
    }

    // ===== 바닥: 가운데 둘레 낮은 승강장 몇 개 (엄폐) + 천장 등 줄 =====
    for (int n = 0, placed = 0; n < 60 && placed < 6; ++n) {
        glm::vec3 c(U(-60, 60), 1.2f, U(-60, 60));
        if (keepClear(c, 6.0f)) continue;
        bool hit = false;
        for (const Shaft& sh : shafts) hit |= std::max(fabsf(c.x - sh.x), fabsf(c.z - sh.z)) < SH * 0.5f + 6.0f;
        if (hit) continue;
        ++placed;
        landing(c, 10.0f, 8.0f, glm::vec3(1, 0, 0));
    }
    for (float x = -66.0f; x <= 66.0f; x += 33.0f)
        for (float z = -66.0f; z <= 66.0f; z += 33.0f) {
            glm::vec3 p(x, TOP - T - 0.3f, z);
            if (keepClear(p, 2.0f)) continue;
            addBox(p, glm::vec3(8.0f, 0.3f, 0.8f), lamp, false);
            bo::light(p - glm::vec3(0, 6.0f, 0), warmL * 1.2f, 40.0f);
        }

    // 칸 바닥·지붕 충돌 (움직이면 매 프레임 옮긴다)
    for (size_t i = 0; i < cars.size(); ++i) {
        movingBox((int)i * 2, carPart((int)i * 2), { CABIN_W, 0.5f, CABIN_W });
        movingBox((int)i * 2 + 1, carPart((int)i * 2 + 1), { CABIN_W, 0.5f, CABIN_W });
    }
    registerInstanced(&carM->mesh, carM->tex);
    for (Model* m : { doorsM, panelM, pulleyM }) if (m) registerInstanced(&m->mesh, m->tex);
}

static void update(float dt) {
    t3 += dt;
    // 칸 충돌 상자를 따라 옮기고, 그 위에 선 플레이어와 거기 걸린 줄 끝도 같이 옮긴다 (방 9 와 같은 방식)
    bool carried = false, hookMoved = false;
    for (Box& b : boxes) {
        if (!b.moving) continue;
        int id = (int)(b.mat.texScale - TAG + 0.5f);
        if (id < 0 || id / 2 >= (int)cars.size()) continue;
        glm::vec3 lo = b.bmin(), hi = b.bmax();
        glm::vec3 d = ROOM_C + worldOrient * (carPart(id) - ROOM_C) - b.center;
        b.center += d;
        if (!carried && !player.dead && fabsf(player.pos.y - hi.y) < 0.4f &&
            player.pos.x > lo.x - PLAYER_R && player.pos.x < hi.x + PLAYER_R && player.pos.z > lo.z - PLAYER_R && player.pos.z < hi.z + PLAYER_R) {
            player.pos += d;
            carried = true;
        }
        if (!hookMoved && grap.active && !grap.onTrain && !grap.portal &&
            glm::all(glm::greaterThan(grap.anchor, lo - 0.6f)) && glm::all(glm::lessThan(grap.anchor, hi + 0.6f))) {
            grap.anchor += d;
            hookMoved = true;
        }
    }
}

static void draw() {
    if (!carM) return;
    glm::mat4 W = roomToWorld();
    const Material m = modelMaterial();
    for (const glm::mat4& b : beams) drawMesh(cubeMesh, W * b, STEEL);
    for (const Car& c : cars)
        drawModel(carM, W * glm::translate(glm::mat4(1.0f), carPos(c)) * glm::rotate(glm::mat4(1.0f), glm::radians(c.yaw), glm::vec3(0, 1, 0)), m);
}

REGISTER_ROOM(RoomDef{ 3, "ELEVATOR HALL", "rooms/room_03.frag", build, update, draw, STYLE_REAL });
