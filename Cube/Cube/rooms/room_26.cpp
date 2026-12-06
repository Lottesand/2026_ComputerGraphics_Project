// 26번 칸: 진구의 방 (도라에몽) — 닫힌 방. 4.5첩 다다미방(실제 2.7m 정사각형)을 약 66배로: 플레이어 1.8m = 실제 2.7cm 소인
// 설계·출처·크기표: assets/rooms/26/LAYOUT.md, 그림: assets/rooms/26/concept.svg
// 축: +z 벽 = 창(초록 커튼) + 책상, +x 벽 = 벽장(오시이레, 가운데 칸 = 도라에몽 잠자리), -x 벽 = 책장, -z 벽 = 미닫이 출입문
// 높이: 밥상 22, 의자 25, 책상 45, 벽장 가운데 칸 54, 창 52~116, 나게시 118~124, 책장 120, 덴부쿠로 124~152, 전등 148~160, 천장 179.4
#include "blockout.h"
#include <array>
#include <map>

static std::mt19937 roomRng;
static float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(roomRng); }

static const float H = bo::H, TOP = bo::TOP;
// 손그림 무늬 번호 (room_26.frag 와 같다)
enum { P_WALL = 20, P_WOOD, P_CEIL, P_CARPET, P_CURT, P_DESK, P_DRAWER, P_FUS, P_BOOK, P_SKY, P_CAL, P_PLAIN, P_DOOR, P_VIEW };
static Material pat(Material m, int p) { m.pattern = p; return m; }
static const Material WALL = pat(bo::mat({ 0.77f, 0.71f, 0.62f }, -1, 3.0f, 0.05f, 8.0f), P_WALL);   // 흙벽 베이지
static const Material WOOD = pat(bo::mat({ 0.74f, 0.60f, 0.43f }, -1, 8.0f), P_WOOD);                     // 기둥·나게시
static const Material DWOOD = pat(bo::mat({ 0.56f, 0.43f, 0.31f }, -1, 8.0f), P_WOOD);
static const Material CEILW = pat(bo::mat({ 0.82f, 0.72f, 0.57f }, -1, 20.0f), P_CEIL);
static const Material TAT = pat(bo::mat({ 0.80f, 0.78f, 0.58f }, -1, 4.0f, 0.05f, 8.0f), P_PLAIN);        // 다다미 (누런 연두)
static const Material CARPET = pat(bo::mat({ 0.66f, 0.80f, 0.52f }, -1, 6.0f, 0.02f, 4.0f), P_CARPET);     // 진한 초록 카펫
static const Material FUS = pat(bo::mat({ 0.93f, 0.91f, 0.86f }, -1), P_FUS);                                   // 후스마 크림
static const Material FUSB = bo::mat({ 0.88f, 0.70f, 0.64f }, -1);                                  // 후스마 아래 붉은 띠
static const Material DESK = pat(bo::mat({ 0.80f, 0.70f, 0.55f }, -1, 10.0f), P_DESK);                     // 연한 원목
static const Material GREEN = bo::mat({ 0.42f, 0.68f, 0.44f }, -1);
static const Material CURT = pat(bo::mat({ 0.60f, 0.80f, 0.56f }, -1), P_CURT);
static const Material BLUE = bo::mat({ 0.55f, 0.66f, 0.80f }, -1);
static const Material WHITE = bo::mat({ 0.96f, 0.96f, 0.94f }, -1);
static const Material PAPER = bo::mat({ 0.98f, 0.97f, 0.93f }, -1);
static const Material FUTON = bo::mat({ 0.96f, 0.92f, 0.82f }, -1);
static const Material PILLOW = bo::mat({ 0.35f, 0.42f, 0.56f }, -1);
static const Material CUSH = bo::mat({ 0.49f, 0.35f, 0.66f }, -1);
static const Material CUSH2 = bo::mat({ 0.78f, 0.29f, 0.42f }, -1);
static const Material BROWN = bo::mat({ 0.55f, 0.30f, 0.12f }, -1);
static const Material YEL = bo::mat({ 0.94f, 0.75f, 0.25f }, -1);
static const Material RED = bo::mat({ 0.88f, 0.29f, 0.23f }, -1);
static const Material BLACK = bo::mat({ 0.10f, 0.10f, 0.12f }, -1, 6.0f, 0.4f, 32.0f);
static const Material GRAYM = bo::metal({ 0.62f, 0.62f, 0.66f });
static const Material HALL = bo::mat({ 0.10f, 0.08f, 0.06f }, -1);                                 // 열린 문 너머 어두운 복도
static const Material SKY = pat(bo::glow({ 1.0f, 0.97f, 0.88f }, 2.2f), P_SKY);                                 // 창 밖 오후 하늘
static const Material LAMPG = bo::glow({ 1.0f, 0.98f, 0.92f }, 3.0f);
static const Material TUNNEL = bo::glow({ 0.62f, 0.35f, 0.95f }, 2.0f);                            // 타임머신 서랍 속
static const Material BOOKS[6] = { pat(bo::mat({ 0.88f, 0.29f, 0.23f }, -1), P_BOOK), pat(bo::mat({ 0.18f, 0.56f, 0.85f }, -1), P_BOOK), pat(bo::mat({ 0.94f, 0.75f, 0.25f }, -1), P_BOOK),
                                   pat(bo::mat({ 0.25f, 0.71f, 0.30f }, -1), P_BOOK), pat(bo::mat({ 0.97f, 0.97f, 0.95f }, -1), P_BOOK), pat(bo::mat({ 0.69f, 0.42f, 0.75f }, -1), P_BOOK) };
static const float CHAIR_YAW = 0.0f, BAG_YAW = 0.0f, DESK_YAW = 0.0f;   // 모델 앞이 방 쪽을 보게 돌리는 각
static const glm::vec3 SUN(2.4f, 2.2f, 1.8f), WARM(2.0f, 1.8f, 1.4f);

// 긴 상자는 조각내 둔다: 포털 자리에 걸린 조각만 빠진다 (a, b = 두 모서리)
static void longBox(glm::vec3 a, glm::vec3 b, const Material& m, float piece = 30.0f, bool solid = true) {
    glm::vec3 d = b - a;
    int ax = (fabsf(d.x) >= fabsf(d.y) && fabsf(d.x) >= fabsf(d.z)) ? 0 : (fabsf(d.y) >= fabsf(d.z) ? 1 : 2);
    int n = std::max(1, (int)ceilf(fabsf(d[ax]) / piece));
    for (int i = 0; i < n; ++i) {
        glm::vec3 p = a, q = b;
        p[ax] = a[ax] + d[ax] * i / n;
        q[ax] = a[ax] + d[ax] * (i + 1) / n;
        bo::span(p, q, m, solid);
    }
}

// 면 하나를 덮는 얇은 판 (그림 전용). 면 가운데 16m 는 포털 자리라 비운다.
// n = 면 법선 축(0 x, 1 y, 2 z), at = 판이 붙는 면 위치, out = 두께를 쌓을 쪽(+1/-1, 방 안쪽), (a0..a1, b0..b1) = 나머지 두 축 범위, (ca, cb) = 구멍 가운데
static void facePlate(int n, float at, float out, float a0, float a1, float b0, float b1, float ca, float cb, const Material& m, float t = 0.4f) {
    int ia = (n + 1) % 3, ib = (n + 2) % 3;
    auto rect = [&](float p0, float p1, float q0, float q1, float tt) {
        if (p1 - p0 < 0.1f || q1 - q0 < 0.1f) return;
        glm::vec3 c, s;
        c[n] = at + out * tt * 0.5f; s[n] = tt;
        c[ia] = (p0 + p1) * 0.5f; s[ia] = p1 - p0;
        c[ib] = (q0 + q1) * 0.5f; s[ib] = q1 - q0;
        addBox(c, s, m, false);
    };
    // ov: 판끼리 살짝 겹쳐 T 이음새 바늘구멍을 막는다. 겹친 곳에서 옆면이 윗면과 같은 높이로 비치는 점은 room_26.frag 가 판의 옆면을 안 그려서 없앤다
    const float r = 8.0f, ov = 0.3f, thin = t;
    rect(a0, a1, b0, cb - r + ov, t);
    rect(a0, a1, cb + r - ov, b1, t);
    rect(a0, ca - r, cb - r, cb + r, thin);
    rect(ca + r, a1, cb - r, cb + r, thin);
}


// ---------- 둥근 물건: 상자 대신 모서리를 굴린 메쉬 (애니 그림처럼 말랑하게) ----------
// 평면은 모서리 반지름 rc 의 둥근 사각형, 위아래 테두리는 반지름 rv 로 굴린다. rc = 반폭이면 원기둥(밥상·찻잔), rc = rv 면 둥근 상자
static std::map<std::array<float, 5>, Mesh> softMeshes;   // 모양마다 한 번만 만들고 방을 다시 지어도 계속 쓴다
struct SoftItem { const Mesh* mesh; glm::mat4 M; Material m; };
static std::vector<SoftItem> softItems;

static const Mesh* softMesh(glm::vec3 h, float rc, float rv) {
    rc = std::min({ rc, h.x, h.z });
    rv = std::min({ rv, rc, h.y });
    std::array<float, 5> key{ h.x, h.y, h.z, rc, rv };
    auto it = softMeshes.find(key);
    if (it != softMeshes.end()) return &it->second;
    const int S = 6;   // 4분의 1 원 하나를 S 조각
    // 경도: 사분면마다 S+1 점 (사분면 경계는 두 번: 그 사이 사각형이 평평한 옆면), 위도: 아래·위 반구마다 S+1 점 (적도 두 번 = 곧은 옆면)
    std::vector<glm::vec3> P, N;
    const int LON = 4 * (S + 1), LAT = 2 * (S + 1);
    for (int i = 0; i < LAT; ++i) {
        int hemi = i / (S + 1), k = i % (S + 1);
        float phi = glm::half_pi<float>() * (hemi == 0 ? (float)k / S - 1.0f : (float)k / S);   // -90 → 0, 0 → 90
        float sy = hemi == 0 ? -1.0f : 1.0f;
        for (int j = 0; j < LON; ++j) {
            int q = j / (S + 1), m = j % (S + 1);
            float th = glm::half_pi<float>() * (q + (float)m / S);
            glm::vec2 d(cosf(th), sinf(th));
            glm::vec2 sg(q == 0 || q == 3 ? 1.0f : -1.0f, q < 2 ? 1.0f : -1.0f);
            glm::vec2 cc = sg * glm::vec2(h.x - rc, h.z - rc);
            float rad = (rc - rv) + rv * cosf(phi);
            P.push_back({ cc.x + d.x * rad, sy * (h.y - rv) + rv * sinf(phi), cc.y + d.y * rad });
            N.push_back(glm::normalize(glm::vec3(d.x * cosf(phi), sinf(phi), d.y * cosf(phi))));
        }
    }
    std::vector<float> v;
    auto vert = [&](int a) { pushVert(v, P[a], N[a]); };
    for (int i = 0; i + 1 < LAT; ++i)
        for (int j = 0; j < LON; ++j) {
            int a = i * LON + j, b = i * LON + (j + 1) % LON, c = a + LON, e = b + LON;
            if (glm::distance(P[a], P[b]) + glm::distance(P[c], P[e]) < 1e-5f) continue;
            vert(a); vert(c); vert(b);
            vert(b); vert(c); vert(e);
        }
    for (int cap = 0; cap < 2; ++cap) {   // 위아래 뚜껑: 가운데에서 부채꼴
        int ring = cap == 0 ? 0 : (LAT - 1) * LON;
        glm::vec3 ctr(0.0f, cap == 0 ? -h.y : h.y, 0.0f), n(0.0f, cap == 0 ? -1.0f : 1.0f, 0.0f);
        for (int j = 0; j < LON; ++j) {
            glm::vec3 p0 = P[ring + j], p1 = P[ring + (j + 1) % LON];
            if (glm::distance(p0, p1) < 1e-5f) continue;
            pushVert(v, ctr, n);
            if (cap == 0) { pushVert(v, p0, n); pushVert(v, p1, n); }
            else { pushVert(v, p1, n); pushVert(v, p0, n); }
        }
    }
    return &(softMeshes[key] = uploadMesh(v));
}

static bool gHide = false;   // 참이면 soft() 는 보이지 않는 충돌만 남긴다 (그 자리에 Meshy 모델을 둘 때)
static const char* DIR = "assets/rooms/26/";
static void hspan(glm::vec3 a, glm::vec3 b) { Box x{ (a + b) * 0.5f, glm::abs(b - a), Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 }, true }; x.hidden = true; localBoxes.push_back(x); }
// 모서리가 둥근 상자 (가운데 cx, cz, 반폭 hx, hz, 모서리 반지름 rc, 높이 y0~y1) 의 충돌. rc = hx = hz 면 원기둥.
// 엔진 충돌은 축 정렬 상자뿐이라 가운데 십자 두 상자 + 둥근 모서리 쪽을 x·z 방향 가는 띠(폭 1.5m 이하)로 채운다.
// 띠 길이는 띠 바깥 가장자리에서 잰 폭: 모양 밖으로 나가는 곳이 없고 (보이지 않는 벽 없음), 두 방향이 서로의 계단 틈을 메운다
static void hrrect(float cx, float cz, float hx, float hz, float rc, float y0, float y1) {
    rc = std::min({ rc, hx, hz });
    if (rc < 0.8f) { hspan({ cx - hx, y0, cz - hz }, { cx + hx, y1, cz + hz }); return; }
    const float ix = hx - rc, iz = hz - rc;
    if (iz > 0.05f) hspan({ cx - hx, y0, cz - iz }, { cx + hx, y1, cz + iz });
    if (ix > 0.05f) hspan({ cx - ix, y0, cz - hz }, { cx + ix, y1, cz + hz });
    const int n = (int)ceilf(rc / 1.5f);
    for (int i = 0; i < n; ++i) {
        float o0 = rc * i / n, o1 = rc * (i + 1) / n;          // 둥근 쪽 안에서 띠의 안·바깥 거리
        float w = sqrtf(std::max(0.0f, rc * rc - o1 * o1));     // 바깥 가장자리에서 원이 남기는 폭
        if (w < 0.2f) continue;
        for (float sg : { -1.0f, 1.0f }) {
            float a0 = sg * (iz + o0), a1 = sg * (iz + o1);
            hspan({ cx - ix - w, y0, cz + std::min(a0, a1) }, { cx + ix + w, y1, cz + std::max(a0, a1) });
            a0 = sg * (ix + o0); a1 = sg * (ix + o1);
            hspan({ cx + std::min(a0, a1), y0, cz - iz - w }, { cx + std::max(a0, a1), y1, cz + iz + w });
        }
    }
}
static void hround(float cx, float cz, float r, float y0, float y1) { hrrect(cx, cz, r, r, r, y0, y1); }
// Meshy 모델 (bake_model --size --ground 로 실제 크기): p = 바닥 가운데, yaw 도. 모델이 없으면 false → 아래 둥근 메쉬가 그대로 보인다
static bool prop(const char* name, glm::vec3 p, float yawDeg) {
    Model* m = loadModel(DIR, name);
    if (m) addModel(m, glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), glm::vec3(0, 1, 0)), modelMaterial(), false);
    return m != nullptr;
}

// 두 모서리 (a, b) 로 둥근 물건. 충돌은 같은 둥근 모서리 모양 (hrrect)
static void soft(glm::vec3 a, glm::vec3 b, const Material& m, float rc, float rv, bool solid = true) {
    glm::vec3 c = (a + b) * 0.5f, s = glm::abs(b - a);
    if (bo::inPortal(c) || bo::inSpawnHole(c, s)) return;
    if (!gHide) softItems.push_back({ softMesh(s * 0.5f, rc, rv), glm::translate(glm::mat4(1.0f), c), m });
    if (solid) hrrect(c.x, c.z, s.x * 0.5f, s.z * 0.5f, rc, c.y - s.y * 0.5f, c.y + s.y * 0.5f);   // 그린 모양대로 모서리를 둥글게 막는다
}
// 돌린 둥근 물건 (충돌 없음): M = 가운데로 옮기고 돌리는 행렬, s = 크기
static void softM(const glm::mat4& M, glm::vec3 s, const Material& m, float rc, float rv) { softItems.push_back({ softMesh(s * 0.5f, rc, rv), M, m }); }
static void softAt(glm::vec3 c, glm::vec3 s, const Material& m, float rc, float rv, bool solid = true) { soft(c - s * 0.5f, c + s * 0.5f, m, rc, rv, solid); }

static void draw() {
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        if ((GLuint)cur == sceneProg) {
            glm::mat3 rr = glm::transpose(worldOrient);
            glUniformMatrix3fv(U(sceneProg, "roomRot"), 1, GL_FALSE, glm::value_ptr(rr));
            glUniform3fv(U(sceneProg, "roomC"), 1, glm::value_ptr(ROOM_C));
        }
    }
    glm::mat4 W = roomToWorld();
    for (const SoftItem& it : softItems)
        if (!(shadowPass && it.m.emissive > 0.0f)) drawMesh(*it.mesh, W * it.M, it.m);
}

static void build() {
    roomRng.seed(26u * 7919u + 11u);
    preloadModels(DIR, { "desk", "chair", "chabudai", "futon", "randoseru", "zabuton", "trashcan", "pencilcup", "teacup" });
    softItems.clear();
    addRoomShell({ 0.85f, 0.72f, 0.49f }, { 0.72f, 0.72f, 0.40f });   // 닫힌 방: 벽 다섯 면 + 바닥. 천장은 엔진이 안 그리므로 아래에서 판으로 덮는다

    // ---------- 면 덮개: 흙벽 넷, 나무 천장 (외벽은 면마다 색이 섞여 있어 덮는다) ----------
    facePlate(0, H, -1.0f, 0.0f, TOP, -H, H, ROOM_HALF, 0.0f, WALL);     // +x (a = y, b = z)
    facePlate(0, -H, 1.0f, 0.0f, TOP, -H, H, ROOM_HALF, 0.0f, WALL);   // -x
    facePlate(2, H, -1.0f, -H, H, 0.0f, TOP, 0.0f, ROOM_HALF, WALL);     // +z (a = x, b = y)
    facePlate(2, -H, 1.0f, -H, H, 0.0f, TOP, 0.0f, ROOM_HALF, WALL);   // -z
    facePlate(1, TOP - 1.5f, 1.0f, -H, H, -H, H, 0.0f, 0.0f, CEILW, 1.5f);   // 천장 (a = z, b = x). 단단하지 않은 판: 그림자는 막는다
    for (float x = -80.0f; x <= 81.0f; x += 20.0f)                                                     // 천장 살 (사오부치)
        if (fabsf(x) > 9.0f) longBox({ x - 1.0f, TOP - 4.0f, -H }, { x + 1.0f, TOP - 1.5f, H }, DWOOD);

    // ---------- 바닥: 진한 초록 카펫 (TV 애니 2005~ 진구 방). 가장자리 6m 는 다다미가 보인다 ----------
    facePlate(1, 0.0f, 1.0f, -H, H, -H, H, 0.0f, 0.0f, TAT, 0.05f);
    facePlate(1, 0.0f, 1.0f, -H + 6.0f, H - 6.0f, -H + 6.0f, H - 6.0f, 0.0f, 0.0f, CARPET, 0.5f);
    // ---------- 뼈대: 네 모서리 기둥, 나게시(118~124), 걸레받이 ----------
    for (int s = 0; s < 4; ++s) bo::column(s & 1 ? H - 4.0f : -H + 4.0f, s & 2 ? H - 4.0f : -H + 4.0f, 0.0f, TOP - 1.5f, 8.0f, WOOD);
    longBox({ -H, 118.0f, H - 3.0f }, { H, 124.0f, H }, WOOD);
    longBox({ -H, 118.0f, -H }, { H, 124.0f, -H + 3.0f }, WOOD);
    longBox({ -H, 118.0f, -H }, { -H + 3.0f, 124.0f, H }, WOOD);
    longBox({ H - 3.0f, 118.0f, -H }, { H, 124.0f, H }, WOOD);
    longBox({ -H, 0.0f, H - 1.5f }, { H, 5.0f, H }, DWOOD);
    longBox({ -H, 0.0f, -H }, { -H + 1.5f, 5.0f, H }, DWOOD);
    longBox({ -H, 0.0f, -H }, { H, 5.0f, -H + 1.5f }, DWOOD);

    // ---------- +z 벽: 창 (x -62~42, 높이 52~116) + 창틀 + 초록 커튼 ----------
    addBox({ -10.0f, 84.0f, H - 0.7f }, { 104.0f, 64.0f, 0.4f }, SKY, false);
    for (float x : { -62.0f, -10.0f, 42.0f }) bo::span({ x - 2.2f, 50.0f, H - 3.0f }, { x + 2.2f, 118.0f, H }, WOOD);
    longBox({ -64.0f, 48.0f, H - 4.0f }, { 44.0f, 52.0f, H }, WOOD);                 // 창턱 (52, 디딜 수 있다)
    longBox({ -64.0f, 82.0f, H - 3.0f }, { 44.0f, 86.0f, H }, WOOD);
    longBox({ -64.0f, 114.0f, H - 3.0f }, { 44.0f, 118.0f, H }, WOOD);
    for (float c0 : { -76.0f, 38.0f }) {                                               // 걷어 둔 커튼 한 폭씩 (주름은 room_26.frag 가 그린다)
        soft({ c0, 46.0f, H - 7.0f }, { c0 + 16.0f, 124.0f, H - 2.5f }, CURT, 2.2f, 0.6f);
        soft({ c0 - 0.5f, 74.0f, H - 7.6f }, { c0 + 16.5f, 78.0f, H - 2.0f }, CURT, 2.4f, 1.5f, false);   // 묶는 끈
    }
    longBox({ -80.0f, 124.0f, H - 5.0f }, { 58.0f, 127.0f, H - 2.0f }, DWOOD);      // 커튼 레일
    for (float x : { -50.0f, -10.0f, 30.0f }) bo::light({ x, 90.0f, H - 14.0f }, SUN, 55.0f);
    bo::light({ -10.0f, 20.0f, 40.0f }, SUN * 0.7f, 50.0f);                          // 창 앞 바닥 햇빛 웅덩이

    // ---------- 책상 (윗면 45, x -48~26, z 46~88, 오른쪽 서랍 3단, 가운데 서랍 = 반쯤 열린 타임머신 서랍) ----------
    const float DT = 45.0f;
    if (prop("desk", { -11.0f, 0.0f, 72.0f }, DESK_YAW)) {                              // Meshy 책상 (66.6 x 45 x 32, 오른쪽 서랍 3단): 충돌만 상자로
        hspan({ -44.3f, DT - 2.5f, 56.0f }, { 22.3f, DT, 88.0f });                    // 윗판
        hspan({ -5.5f, 0.0f, 56.0f }, { 22.3f, DT - 2.5f, 88.0f });                   // 서랍 3단
        hspan({ -44.3f, 0.0f, 56.0f }, { -38.7f, 11.0f, 88.0f });                     // 왼쪽 아래 옆판
        for (float z0 : { 56.0f, 80.0f }) hspan({ -44.3f, 11.0f, z0 }, { -38.7f, DT - 2.5f, z0 + 8.0f });   // 왼쪽 다리 둘
        hspan({ -38.7f, 34.0f, 58.7f }, { -5.5f, DT - 2.5f, 61.3f });                 // 앞 띠판
        hspan({ -38.7f, 34.0f, 82.7f }, { -5.5f, DT - 2.5f, 85.3f });                 // 뒤 띠판
    } else {
        soft({ -48.0f, DT - 2.5f, 46.0f }, { 26.0f, DT, 88.0f }, DESK, 1.5f, 1.0f);
        bo::span({ -48.0f, 0.0f, 48.0f }, { -44.0f, DT - 2.5f, 52.0f }, DESK);
        bo::span({ -48.0f, 0.0f, 82.0f }, { -44.0f, DT - 2.5f, 86.0f }, DESK);
        bo::span({ -48.0f, 0.0f, 84.0f }, { -2.0f, 30.0f, 86.0f }, DESK);                 // 뒤판
        bo::span({ 0.0f, 0.0f, 46.0f }, { 26.0f, DT - 2.5f, 88.0f }, DESK);
        for (float y0 : { 2.0f, 15.5f, 29.0f }) {
            bo::box({ 13.0f, y0 + 6.0f, 45.6f }, { 23.0f, 12.0f, 0.8f }, pat(DESK, P_DRAWER), false);
            bo::box({ 13.0f, y0 + 6.0f, 45.0f }, { 6.0f, 1.0f, 1.0f }, GRAYM, false);
        }
    }
    Material dfront = pat(DESK, P_DRAWER);
    dfront.color *= 0.9f;
    // 타임머신 서랍: 책상 아래로 18m 끌려 나와 있다 (바닥판 위에 설 수 있고, 안에서 보랏빛)
    bo::span({ -40.0f, 36.0f, 28.0f }, { -8.0f, 37.0f, 64.0f }, DESK);
    bo::span({ -40.0f, 37.0f, 28.0f }, { -38.0f, 42.0f, 64.0f }, DESK);
    bo::span({ -10.0f, 37.0f, 28.0f }, { -8.0f, 42.0f, 64.0f }, DESK);
    bo::span({ -40.0f, 37.0f, 28.0f }, { -8.0f, 42.0f, 29.5f }, dfront);
    bo::box({ -24.0f, 39.5f, 27.6f }, { 6.0f, 1.0f, 0.8f }, GRAYM, false);
    bo::box({ -24.0f, 37.05f, 46.0f }, { 30.0f, 0.1f, 32.0f }, TUNNEL, false);
    bo::light({ -23.0f, 39.0f, 40.0f }, { 1.4f, 0.8f, 2.4f }, 30.0f);
    // 책상 위: 파란 스탠드 (받침, 기둥, 팔, 갓), 책, 연필꽂이, 공책
    soft({ -36.0f, DT, 70.0f }, { -24.0f, DT + 2.0f, 82.0f }, BLUE, 6.0f, 0.9f);
    soft({ -31.5f, DT + 2.0f, 74.5f }, { -28.5f, DT + 26.0f, 77.5f }, BLUE, 1.5f, 0.3f);
    soft({ -44.0f, DT + 26.0f, 70.0f }, { -8.0f, DT + 28.5f, 84.0f }, BLUE, 5.0f, 1.2f);
    bo::box({ -26.0f, DT + 25.8f, 77.0f }, { 30.0f, 0.4f, 10.0f }, LAMPG, false);
    bo::light({ -26.0f, DT + 18.0f, 74.0f }, WARM * 1.2f, 40.0f);
    for (int k = 0; k < 5; ++k) bo::span({ 8.0f + k * 3.0f, DT, 72.0f }, { 10.6f + k * 3.0f, DT + 18.0f - (k % 2) * 3.0f, 86.0f }, BOOKS[k]);
    gHide = prop("pencilcup", { -2.0f, DT, 78.0f }, 0.0f);
    soft({ -6.0f, DT, 74.0f }, { 2.0f, DT + 10.0f, 82.0f }, RED, 4.0f, 0.4f);   // 연필꽂이 (원통)
    for (int k = 0; k < 3 && !gHide; ++k) softAt({ -4.5f + k * 2.5f, DT + 14.0f, 77.0f + (k % 2) * 2.0f }, { 0.8f, 9.0f, 0.8f }, k == 1 ? BLUE : YEL, 0.4f, 0.2f);
    gHide = false;
    bo::slab(-14.0f, 66.0f, DT + 0.6f, 20.0f, 14.0f, PAPER, 0.6f);
    if (prop("trashcan", { 34.0f, 0.0f, 74.0f }, 0.0f)) hround(34.0f, 74.0f, 5.9f, 0.0f, 12.6f);   // 책상 옆 휴지통 (원작 장면)

    // ---------- 의자 (좌판 25, 등판 54, 초록, 회색 기둥 + 다리 넷). 책상에서 빼 둔 자리: 열린 서랍(36~42)이 좌판 위로 나와 있다 ----------
    gHide = prop("chair", { -13.0f, 0.0f, 22.0f }, CHAIR_YAW);
    if (gHide) {                                                                            // Meshy 의자 (좌판 31, 등판 51, 바퀴 다리 넷): 모양대로
        // 다리 넷: 가운데 (-12.3, 22.25) 에서 비스듬히 뻗는다. 팔은 바닥에서 3.4m 떠 있고 끝(12~17m)에 바퀴. 팔 방향마다 작은 상자를 늘어놓는다
        hround(-12.3f, 22.25f, 2.5f, 4.0f, 8.0f);
        for (float deg : { -137.0f, -47.0f, 40.0f, 123.0f }) {
            const glm::vec2 c0(-12.3f, 22.25f), d(cosf(glm::radians(deg)), sinf(glm::radians(deg)));
            auto piece = [&](float r0, float r1, float wd, float y0, float y1) {
                glm::vec2 c = c0 + d * ((r0 + r1) * 0.5f), hs = 0.5f * (glm::abs(d) * (r1 - r0) + glm::abs(glm::vec2(d.y, d.x)) * wd);
                hspan({ c.x - hs.x, y0, c.y - hs.y }, { c.x + hs.x, y1, c.y + hs.y });
            };
            for (int k = 0; k < 4; ++k) piece(2.0f + k * 2.5f, 4.5f + k * 2.5f, 2.6f, 4.2f - k * 0.3f, 7.4f - k * 0.5f);   // 팔
            glm::vec2 w = c0 + d * 14.5f;
            hround(w.x, w.y, 2.5f, 0.0f, 5.0f);                                                // 바퀴 (둥글게)
        }
        hround(-12.3f, 22.25f, 1.85f, 4.0f, 20.5f);                                       // 기둥 (둥글게)
        hspan({ -24.2f, 20.5f, 17.0f }, { -7.4f, 25.7f, 28.0f });                           // 좌판 아래 틀
        hspan({ -24.2f, 25.7f, 8.2f }, { -0.8f, 31.0f, 35.1f });                            // 좌판
        hspan({ -16.0f, 31.0f, 7.4f }, { -8.6f, 38.5f, 8.9f });                             // 등판 받침
        hspan({ -23.4f, 38.5f, 7.2f }, { -1.3f, 51.3f, 11.4f });                            // 등판
    } else {
    soft({ -28.0f, 21.0f, 10.0f }, { 2.0f, 25.0f, 36.0f }, GREEN, 5.0f, 2.0f);
    soft({ -26.0f, 27.0f, 7.5f }, { 0.0f, 54.0f, 11.5f }, GREEN, 2.0f, 2.0f);
    softAt({ -13.0f, 45.0f, 7.4f }, { 20.0f, 11.0f, 0.6f }, WHITE, 0.3f, 0.3f, false);
    soft({ -15.0f, 2.5f, 21.0f }, { -11.0f, 21.0f, 25.0f }, GRAYM, 2.0f, 0.2f);
    soft({ -27.0f, 0.0f, 21.5f }, { 1.0f, 2.5f, 24.5f }, BLACK, 1.5f, 1.0f);
    soft({ -14.5f, 0.0f, 11.0f }, { -11.5f, 2.5f, 35.0f }, BLACK, 1.5f, 1.0f);
    }
    gHide = false;

    // ---------- +x 벽: 벽장 (x 44~H, z -54~68). 가운데 칸(54) 위에 도라에몽 이불·베개, 미닫이 한 짝은 열림 ----------
    const float KX = 44.0f, KZ0 = -54.0f, KZ1 = 68.0f, KM = 6.0f;
    bo::span({ KX - 2.0f, 0.0f, KZ0 - 4.0f }, { KX + 4.0f, TOP - 1.5f, KZ0 }, WOOD);     // 양옆 기둥
    bo::span({ KX - 2.0f, 0.0f, KZ1 }, { KX + 4.0f, TOP - 1.5f, KZ1 + 4.0f }, WOOD);
    longBox({ KX, 0.0f, KZ0 }, { H, 3.0f, KZ1 }, WOOD);                                    // 문지방
    longBox({ KX, 50.0f, KZ0 }, { H, 54.0f, KZ1 }, WOOD);                                  // 가운데 칸
    longBox({ KX, 116.0f, KZ0 }, { H, 124.0f, KZ1 }, WOOD);                                // 가모이 (문틀 위) = 덴부쿠로 바닥
    longBox({ KX, 152.0f, KZ0 }, { H, 155.0f, KZ1 }, WOOD);                                // 덴부쿠로 지붕
    bo::span({ KX + 2.0f, 3.0f, KM - 1.0f }, { H, 116.0f, KM }, DWOOD);                   // 가운데 칸막이
    bo::span({ KX, 3.0f, KZ0 }, { KX + 2.0f, 116.0f, KM - 1.0f }, FUS);                     // 닫힌 후스마 (한 판이라야 테가 한 번 둘린다)
    longBox({ KX + 2.2f, 3.0f, KZ0 + 2.0f }, { KX + 4.0f, 116.0f, KM - 1.0f }, FUS, 20.0f); // 그 뒤로 밀어 둔 한 짝
    bo::box({ KX - 0.15f, 9.0f, (KZ0 + KM) * 0.5f }, { 0.3f, 12.0f, KM - KZ0 }, FUSB, false);
    bo::box({ KX - 0.2f, 60.0f, KM - 8.0f }, { 0.4f, 6.0f, 3.0f }, DWOOD, false);          // 문고리 (히키테)
    for (int k = 0; k < 4; ++k) bo::span({ KX, 124.0f, KZ0 + k * 30.5f }, { KX + 2.0f, 152.0f, KZ0 + (k + 1) * 30.5f }, FUS);   // 덴부쿠로 문 넉 짝
    soft({ KX + 4.0f, 54.0f, 10.0f }, { H - 2.0f, 60.0f, 66.0f }, FUTON, 4.0f, 3.0f);             // 도라에몽 이불
    soft({ H - 24.0f, 59.0f, 16.0f }, { H - 6.0f, 67.0f, 40.0f }, PILLOW, 6.0f, 4.0f);           // 베개
    soft({ KX + 6.0f, 59.5f, 42.0f }, { H - 4.0f, 63.0f, 66.0f }, CUSH2, 4.0f, 1.7f);           // 덮는 이불
    gHide = prop("futon", { KX + 24.0f, 3.0f, 38.0f }, 0.0f);
    if (gHide) {                                                                            // Meshy 이불 더미 (40 x 34.8 x 42)
        hspan({ KX + 4.0f, 3.0f, 17.0f }, { KX + 44.0f, 32.0f, 59.0f });
        hspan({ KX + 7.5f, 32.0f, 21.0f }, { KX + 40.8f, 37.8f, 55.0f });
    } else for (int k = 0; k < 4; ++k) soft({ KX + 6.0f, 3.0f + k * 11.0f, 12.0f }, { H - 6.0f - k * 3.0f, 14.0f + k * 11.0f, 64.0f }, k % 2 ? FUTON : CUSH, 5.0f, 5.0f);   // 아래 칸 이불 더미
    gHide = false;
    bo::light({ KX + 20.0f, 85.0f, 38.0f }, { 1.6f, 1.7f, 2.2f }, 40.0f);
    bo::light({ KX + 16.0f, 30.0f, 38.0f }, WARM * 0.8f, 35.0f);

    // ---------- -x 벽: 책장 (x -H~-70, z 8~70, 120, 칸 26m) ----------
    const float BX0 = -H, BX1 = -70.0f, BZ0 = 8.0f, BZ1 = 70.0f;
    bo::span({ BX0, 0.0f, BZ0 }, { BX1, 120.0f, BZ0 + 2.0f }, WOOD);
    bo::span({ BX0, 0.0f, BZ1 - 2.0f }, { BX1, 120.0f, BZ1 }, WOOD);
    bo::span({ BX0, 0.0f, BZ0 }, { BX0 + 1.0f, 120.0f, BZ1 }, DWOOD);
    for (int sh = 0; sh < 5; ++sh) {
        float y = sh * 26.0f + (sh == 4 ? 14.0f : 0.0f);
        bo::span({ BX0, y, BZ0 }, { BX1, y + 1.5f, BZ1 }, WOOD);
        if (sh == 4) break;
        for (float z = BZ0 + 2.5f; z < BZ1 - 5.0f;) {
            float w = rnd(2.5f, 4.5f), h = rnd(15.0f, 22.0f);
            bo::box({ BX0 + 9.0f, y + 1.5f + h * 0.5f, z + w * 0.5f }, { 14.0f, h, w - 0.2f }, BOOKS[(int)rnd(0.0f, 5.99f)]);
            z += w + (rnd(0.0f, 1.0f) < 0.12f ? 6.0f : 0.0f);
        }
    }
    bo::light({ -62.0f, 60.0f, 39.0f }, WARM * 0.8f, 40.0f);
    bo::box({ -H + 0.9f, 84.0f, -30.0f }, { 0.5f, 34.0f, 24.0f }, pat(PAPER, P_CAL), false);   // 벽 달력 (원작 장면)

    // ---------- -z 벽: 미닫이 출입문 (x -64~-2, 높이 0~120). 한 짝은 열려 어두운 복도가 보인다 ----------
    bo::span({ -64.0f, 0.0f, -H }, { -60.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -6.0f, 0.0f, -H }, { -2.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -60.0f, 112.0f, -H }, { -6.0f, 118.0f, -H + 4.0f }, WOOD);
    bo::span({ -60.0f, 0.0f, -H + 1.0f }, { -32.0f, 112.0f, -H + 3.0f }, RED);           // 닫힌 문짝 (재현 사진의 붉은 문)
    bo::span({ -59.0f, 0.0f, -H + 0.4f }, { -31.0f, 112.0f, -H + 1.0f }, RED);           // 그 뒤로 밀어 둔 한 짝
    bo::box({ -19.0f, 56.0f, -H + 0.5f }, { 26.0f, 112.0f, 0.4f }, HALL, false);
    bo::light({ -19.0f, 40.0f, -H + 12.0f }, WARM * 0.5f, 30.0f);

    // ---------- 가운데: 둥근 밥상 (윗면 22, (-20, -22), 지름 50) + 도라야키 접시·찻잔 ----------
    const float TX = -20.0f, TZ = -22.0f, TT = 22.0f;
    gHide = prop("chabudai", { TX, 0.0f, TZ }, 0.0f);
    if (gHide) {                                                                            // Meshy 밥상: 둥근 상판 (반지름 23.7, 14.5~22) + 십자로 선 다리 넷
        hround(TX, TZ, 23.7f, 14.5f, TT);
        for (int s = 0; s < 4; ++s) {
            glm::vec2 d = s == 0 ? glm::vec2(1, 0) : s == 1 ? glm::vec2(-1, 0) : s == 2 ? glm::vec2(0, 1) : glm::vec2(0, -1);
            glm::vec2 w = glm::abs(glm::vec2(d.y, d.x)) * 2.0f;                               // 다리 굵기 4, 아래로 갈수록 바깥으로 벌어진다
            glm::vec2 lo = glm::vec2(TX, TZ) + d * 15.5f, hi = glm::vec2(TX, TZ) + d * 20.8f;
            hspan({ std::min(lo.x, hi.x) - w.x, 0.0f, std::min(lo.y, hi.y) - w.y }, { std::max(lo.x, hi.x) + w.x, 5.0f, std::max(lo.y, hi.y) + w.y });
            lo = glm::vec2(TX, TZ) + d * 13.9f; hi = glm::vec2(TX, TZ) + d * 18.2f;
            hspan({ std::min(lo.x, hi.x) - w.x, 5.0f, std::min(lo.y, hi.y) - w.y }, { std::max(lo.x, hi.x) + w.x, 14.5f, std::max(lo.y, hi.y) + w.y });
        }
    } else {
    soft({ TX - 25.0f, TT - 2.5f, TZ - 25.0f }, { TX + 25.0f, TT, TZ + 25.0f }, BROWN, 25.0f, 1.2f);   // 둥근 상판
    for (int s = 0; s < 4; ++s) soft({ TX + (s & 1 ? 10.5f : -13.5f), 0.0f, TZ + (s & 2 ? 10.5f : -13.5f) }, { TX + (s & 1 ? 13.5f : -10.5f), TT - 2.5f, TZ + (s & 2 ? 13.5f : -10.5f) }, DWOOD, 1.5f, 0.3f);
    }
    gHide = false;
    softAt({ TX + 6.0f, TT + 0.3f, TZ + 6.0f }, { 17.0f, 0.6f, 17.0f }, WHITE, 8.5f, 0.3f);           // 둥근 접시
    for (int k = 0; k < 3; ++k)                                                                       // 도라야키
        softAt({ TX + 2.5f + (k % 2) * 6.0f, TT + 0.6f + 1.0f + k * 0.2f, TZ + 3.0f + k * 3.0f }, { 6.0f, 2.0f, 6.0f }, BROWN, 3.0f, 1.0f);
    gHide = prop("teacup", { TX - 8.0f, TT, TZ - 6.0f }, 0.0f);
    softAt({ TX - 8.0f, TT + 2.0f, TZ - 6.0f }, { 6.0f, 4.0f, 6.0f }, WHITE, 2.75f, 0.6f);            // 찻잔
    gHide = false;

    // ---------- 어디로든 문 (도코데모 도어): 사람 키 문을 66배로 (문틀 안 46 x 116), 벽장 앞 빈 자리에 x 방향을 보고 선다.
    // 방 쪽으로 35° 열려 있고, 문틀 안에는 저편 풍경(풀밭 언덕·하늘)이 빛난다 (room_26.frag P_VIEW)
    {
        const float DX = 24.0f, Z0 = -82.0f, Z1 = -28.0f, DH = 116.0f;
        const Material PINK = pat(bo::mat({ 0.94f, 0.58f, 0.73f }, -1), P_DOOR), PINKF = bo::mat({ 0.88f, 0.50f, 0.66f }, -1);
        soft({ DX - 2.0f, 0.0f, Z0 }, { DX + 2.0f, DH + 5.0f, Z0 + 4.0f }, PINKF, 1.0f, 0.6f);           // 문설주
        soft({ DX - 2.0f, 0.0f, Z1 - 4.0f }, { DX + 2.0f, DH + 5.0f, Z1 }, PINKF, 1.0f, 0.6f);
        soft({ DX - 2.0f, DH, Z0 }, { DX + 2.0f, DH + 5.0f, Z1 }, PINKF, 1.0f, 0.6f);                     // 문 위 가로대
        soft({ DX - 2.0f, 0.0f, Z0 }, { DX + 2.0f, 1.0f, Z1 }, PINKF, 0.4f, 0.3f, false);                  // 문지방
        addBox({ DX, DH * 0.5f, (Z0 + Z1) * 0.5f }, { 0.3f, DH, Z1 - Z0 - 8.0f }, pat(bo::glow({ 1.0f, 1.0f, 1.0f }, 1.0f), P_VIEW), false);   // 저편 풍경
        hspan({ DX - 0.5f, 1.0f, Z0 + 4.0f }, { DX + 0.5f, DH, Z1 - 4.0f });                                  // 그림이라 지나가지 못한다
        const glm::vec3 hinge(DX - 2.0f, 1.0f, Z1 - 4.0f);
        const glm::mat4 R = glm::translate(glm::mat4(1.0f), hinge) * glm::rotate(glm::mat4(1.0f), glm::radians(35.0f), glm::vec3(0, 1, 0));
        softM(R * glm::translate(glm::mat4(1.0f), { -1.25f, (DH - 1.0f) * 0.5f, -23.0f }), { 2.5f, DH - 1.0f, 46.0f }, PINK, 1.2f, 0.8f);   // 문짝
        for (int k = 0; k < 8; ++k) {                                                       // 35° 돌린 문짝 충돌: 축 정렬 상자 8조각을 문짝 따라 늘어놓는다
            const float seg = 46.0f / 8.0f, ca = cosf(glm::radians(35.0f)), sa = sinf(glm::radians(35.0f));
            glm::vec3 c = glm::vec3(R * glm::vec4(-1.25f, 0.0f, -seg * (k + 0.5f), 1.0f));
            glm::vec2 hs(0.5f * (seg * sa + 2.5f * ca), 0.5f * (seg * ca + 2.5f * sa));
            hspan({ c.x - hs.x, 1.0f, c.z - hs.y }, { c.x + hs.x, DH, c.z + hs.y });
        }
        for (float sx : { -3.3f, 0.8f }) softM(R * glm::translate(glm::mat4(1.0f), { sx, 55.0f, -41.0f }), glm::vec3(3.6f), bo::mat({ 0.92f, 0.86f, 0.62f }, -1), 1.8f, 1.8f);   // 손잡이
        bo::light({ DX - 14.0f, 60.0f, (Z0 + Z1) * 0.5f }, { 1.6f, 1.8f, 1.6f }, 50.0f);
    }

    // ---------- 바닥 소품: 방석, 0점 시험지, 만화책 무더기, 연필, 종이 뭉치, 란도셀 ----------
    // Meshy 방석 (33 x 9.9 x 26.6, 가운데가 부풀었다): 돌린 각에 맞춰 안쪽 상자 하나
    if (prop("zabuton", { 46.0f, 0.0f, -70.0f }, 10.0f)) hspan({ 46.0f - 16.0f, 0.0f, -70.0f - 14.0f }, { 46.0f + 16.0f, 8.5f, -70.0f + 14.0f });
    else softAt({ 46.0f, 2.0f, -70.0f }, { 33.0f, 4.0f, 33.0f }, CUSH, 5.0f, 2.0f);
    if (prop("zabuton", { -70.0f, 0.0f, -4.0f }, 80.0f)) hspan({ -70.0f - 14.0f, 0.0f, -4.0f - 16.0f }, { -70.0f + 14.0f, 8.5f, -4.0f + 16.0f });
    else softAt({ -70.0f, 2.0f, -4.0f }, { 33.0f, 4.0f, 33.0f }, CUSH2, 5.0f, 2.0f);
    gHide = false;
    bo::box({ 25.0f, 0.1f, 16.0f }, { 14.0f, 0.2f, 20.0f }, PAPER, false);              // 0점 시험지 (빨간 0)
    bo::box({ 28.0f, 0.22f, 22.0f }, { 4.0f, 0.04f, 4.0f }, bo::glow({ 1.0f, 0.15f, 0.12f }, 1.2f), false);
    for (int b = 0; b < 3; ++b) bo::box({ 14.0f + b * 1.5f, 0.6f + b * 1.2f, -14.0f - b }, { 12.0f, 1.2f, 17.0f }, BOOKS[b + 1]);   // 엄폐물
    for (int b = 0; b < 2; ++b) bo::box({ -14.0f - b * 1.2f, 0.6f + b * 1.2f, 16.0f + b }, { 17.0f, 1.2f, 12.0f }, BOOKS[b + 4]);
    softAt({ 8.0f, 0.6f, -58.0f }, { 24.0f, 1.2f, 1.2f }, YEL, 0.6f, 0.3f);                        // 연필
    bo::box({ 20.6f, 0.6f, -58.0f }, { 1.4f, 0.8f, 0.8f }, BROWN);
    softAt({ 34.0f, 1.5f, 32.0f }, glm::vec3(3.0f), WHITE, 1.5f, 1.5f);                             // 종이 뭉치
    softAt({ 38.0f, 1.2f, 25.0f }, glm::vec3(2.4f), WHITE, 1.2f, 1.2f);
    softAt({ -2.0f, 1.3f, -38.0f }, glm::vec3(2.6f), WHITE, 1.3f, 1.3f);
    gHide = prop("randoseru", { -74.0f, 0.0f, -41.0f }, BAG_YAW);
    if (gHide) {                                                                            // Meshy 란도셀 (19 x 23 x 14.8, 위로 갈수록 좁다)
        hspan({ -83.4f, 0.0f, -48.2f }, { -64.6f, 3.8f, -36.8f });
        hspan({ -81.3f, 3.8f, -48.2f }, { -66.7f, 15.3f, -33.8f });
        hspan({ -79.9f, 15.3f, -46.0f }, { -68.1f, 23.0f, -36.0f });
    } else {
    soft({ -84.0f, 0.0f, -48.0f }, { -64.0f, 22.0f, -34.0f }, BLACK, 3.0f, 3.0f);                // 란도셀
    soft({ -84.5f, 11.0f, -34.5f }, { -63.5f, 23.0f, -31.5f }, BLACK, 1.5f, 1.5f);
    softAt({ -74.0f, 15.0f, -31.3f }, { 3.0f, 3.0f, 0.6f }, YEL, 0.3f, 0.3f, false);
    }
    gHide = false;
    for (int s = 0; s < 4; ++s) bo::light({ s & 1 ? 45.0f : -45.0f, 12.0f, s & 2 ? 45.0f : -45.0f }, WARM * 0.8f, 45.0f);

    // ---------- 천장: 네모 일본식 전등 (갓 36 각, 148~160) + 매단 줄 + 당기는 끈 (끝 92) ----------
    const float LY0 = 148.0f, LY1 = 160.0f;
    for (float a : { -19.0f, 17.0f }) {
        bo::span({ a, LY0, -19.0f }, { a + 2.0f, LY1, 19.0f }, WOOD);
        bo::span({ -19.0f, LY0, a }, { 19.0f, LY1, a + 2.0f }, WOOD);
    }
    bo::span({ -17.0f, LY0 + 1.0f, -17.0f }, { 17.0f, LY1 - 1.0f, 17.0f }, LAMPG);
    bo::span({ -8.0f, LY1, -8.0f }, { 8.0f, LY1 + 2.0f, 8.0f }, WOOD);
    for (float s : { -8.5f, 8.5f }) bo::column(s, s, LY1 + 2.0f, TOP - 4.0f, 0.6f, DWOOD);   // 매단 줄 (가운데 포털 자리를 비켜 둘)
    bo::box({ 13.0f, (92.0f + LY0) * 0.5f, 13.0f }, { 0.5f, LY0 - 92.0f, 0.5f }, PAPER);
    softAt({ 13.0f, 90.5f, 13.0f }, { 2.4f, 3.0f, 2.4f }, BLUE, 1.2f, 1.2f);
    bo::light({ 0.0f, LY0 - 8.0f, 0.0f }, WARM * 1.6f, 90.0f);
    bo::light({ 40.0f, 120.0f, -40.0f }, WARM * 0.8f, 60.0f);
    bo::light({ -40.0f, 120.0f, 40.0f }, WARM * 0.8f, 60.0f);
}

REGISTER_ROOM(RoomDef{ 26, "NOBITA ROOM", "rooms/room_26.frag", build, nullptr, draw, STYLE_FLAT, {}, "rooms/room_26_post.glsl" });   // 칠은 room_26.frag, 잉크 선만 후처리 (엔진 톤 보정 없이)
